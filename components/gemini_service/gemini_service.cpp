// The Gemini service (gemini_service.h): the earlier firmware's key store and its check with Google, ported with their
// names, NVS keys, model and request kept (FOLLOUP_UI_PORT §19, slice 5). What changed from the old's, and why: the
// key lives in one fixed buffer wiped where it stands, never a std::string (SECRETS §5); text no key could be is
// refused before it is stored, and Google judges the rest (SECRETS §4); the old's Kconfig key, its last four
// characters and the setup page's routes are gone (SECRETS §1, §3; the portal is deferred); and a key Google refused
// is not sent again at every Wi-Fi event.

#include "gemini_service.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <new>
#include <strings.h>

#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/platform_util.h"
#include "nvs.h"
#include "recording_service.h"

namespace gemini_service {
namespace {

constexpr const char *kTag = "gemini";
constexpr const char *kStorageNamespace = "gemini";
constexpr const char *kStorageApiKey = "api_key";
constexpr const char *kDefaultModelName = "models/gemini-2.5-flash-lite";
constexpr const char *kGeminiApiBaseUrl = "https://generativelanguage.googleapis.com/v1beta/";
constexpr int kAuthTimeoutMs = 15000;
// A minute between checks Google turned away for no fault of the key.
constexpr int64_t kRetryFloorUs = 60LL * 1000 * 1000;
// The check's task runs one TLS handshake with the certificate bundle and parses a short answer: the old's 8192 bytes,
// its room never used logged at each check (FOLLOUP_UI_PORT §19).
constexpr uint32_t kAuthStackBytes = 8192;
constexpr UBaseType_t kAuthPriority = 2;  // under LVGL's task and the input watcher, as the time sync's
constexpr size_t kKeyBytes = kApiKeyMax + 1;
// A model's description is under 1 KB; an answer longer than this is cut, so a wrong server cannot fill the heap.
constexpr size_t kMaxBodyBytes = 4096;
constexpr size_t kMaxLoggedMessage = 96;

// Audio transcription, the old's: a resumable upload of the clip as a WAV, then generateContent naming the uploaded
// file. Google keeps the file 48 hours, as it did the old's.
constexpr const char *kUploadUrl = "https://generativelanguage.googleapis.com/upload/v1beta/files";
constexpr const char *kAudioMimeType = "audio/wav";
// In the language spoken, whichever FolloUp is set to; Simplified, as the glass's font has no other Chinese
// (TYPOGRAPHY §18).
constexpr const char *kTranscriptPrompt =
    "Generate a verbatim transcript of the speech in this audio. Respond with transcript text only. Do not add "
    "commentary or formatting. Keep the language spoken, and write any Chinese in Simplified characters.";
constexpr int kTranscribeTimeoutMs = 30000;
constexpr int kGenerateTimeoutMs = 60000;  // the old's: text generation can be slow
constexpr size_t kHttpUploadChunkSamples = 2048;  // only counts the upload's chunks for the log, as the old's did
// A 10 s clip's transcript is a few hundred characters, and Google's answer around it a few KB: a longer answer is
// cut, so a wrong server cannot fill the heap.
constexpr size_t kMaxTranscriptBodyBytes = 32768;

struct AuthResult {
    bool success = false;
    int http_status = 0;
    std::string model_display_name;
    std::string error_code;
    std::string error_message;
};

struct HttpResponse {
    int status_code = 0;
    std::string body;
    std::string error_code;
    std::string error_message;
    std::string upload_url;              // the upload's start: where the clip goes, from `x-goog-upload-url`
    size_t max_body = kMaxBodyBytes;     // the body is cut past this
};

struct AuthTaskContext {
    char api_key[kKeyBytes];
    uint32_t generation;
};

std::mutex s_mutex;
// Held across a write or an erase of the key in NVS, which can take a flash page's erase: the state's lock is taken
// only to swap the key in, so GetSnapshot never waits on flash.
std::mutex s_store_mutex;
EventHandler s_event_handler = nullptr;
void *s_event_context = nullptr;
bool s_initialized = false;
bool s_network_connected = false;
bool s_request_in_flight = false;
bool s_auth_checked = false;
bool s_authenticated = false;
uint32_t s_key_stores = 0;  // keys stored since boot (SettingsSnapshot::stores)
bool s_key_refused = false;  // Google answered 400, 401 or 403 for this key since it was stored or Wi-Fi last joined
// After any other failed answer, the time before which a Wi-Fi event starts no check: scans and other events while
// joined do not repeat a check Google just turned away for its quota or its own fault. 0 with none.
int64_t s_retry_after_us = 0;
uint32_t s_auth_generation = 0;
int s_last_http_status = 0;
char s_api_key[kKeyBytes] = "";  // the stored key, or "" with none
std::string s_last_status_message;
std::string s_last_model_display_name;
std::string s_last_error_code;
std::string s_last_error_message;

void Wipe(char (&key)[kKeyBytes])
{
    mbedtls_platform_zeroize(key, sizeof key);
}

std::string TrimForLog(std::string value)
{
    if (value.size() > kMaxLoggedMessage) {
        value.resize(kMaxLoggedMessage);
    }
    return value;
}

// The key in `text`, the spaces round it trimmed, when it could be one: 1 to kApiKeyMax characters of printable ASCII
// with no space, as BYTE-90's ai_keys takes. Its shape is never judged — Google says whether it is a key (SECRETS §4).
// Its start and length. Reads `text` only.
bool FindKey(const char *text, const char **start, size_t *length)
{
    if (text == nullptr) {
        return false;
    }
    while (*text != '\0' && std::isspace(static_cast<unsigned char>(*text))) {
        ++text;
    }
    size_t n = std::strlen(text);
    while (n > 0 && std::isspace(static_cast<unsigned char>(text[n - 1]))) {
        --n;
    }
    if (n == 0 || n > kApiKeyMax) {
        return false;
    }
    for (size_t i = 0; i < n; ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c < 0x21 || c > 0x7E) {
            return false;
        }
    }
    *start = text;
    *length = n;
    return true;
}

// --- NVS: the old's namespace and key --------------------------------------------------------------------------------

// The stored key into `out`, or "" with none, one NVS refused, or one that is no key's text.
void LoadStoredApiKey(char (&out)[kKeyBytes])
{
    out[0] = '\0';
    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open(kStorageNamespace, NVS_READONLY, &handle);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        return;
    }
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "the key's store did not open: %s", esp_err_to_name(err));
        return;
    }
    char stored[kKeyBytes + 1] = "";  // one more, so a longer value is refused by NVS rather than cut to fit
    size_t size = sizeof stored;
    err = nvs_get_str(handle, kStorageApiKey, stored, &size);
    nvs_close(handle);
    const char *start = nullptr;
    size_t length = 0;
    if (err == ESP_OK && FindKey(stored, &start, &length)) {
        std::memcpy(out, start, length);
        out[length] = '\0';
    } else if (err != ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGW(kTag, "the stored key was not read or is no key's text: no key");
    }
    mbedtls_platform_zeroize(stored, sizeof stored);
}

esp_err_t SaveStoredApiKey(const char *api_key)
{
    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open(kStorageNamespace, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_set_str(handle, kStorageApiKey, api_key);
    if (err == ESP_OK) {
        err = nvs_commit(handle);
    }
    nvs_close(handle);
    return err;
}

esp_err_t ClearStoredApiKeyFromNvs()
{
    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open(kStorageNamespace, NVS_READWRITE, &handle);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        return ESP_OK;
    }
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_erase_key(handle, kStorageApiKey);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        err = ESP_OK;
    }
    if (err == ESP_OK) {
        err = nvs_commit(handle);
    }
    nvs_close(handle);
    return err;
}

// --- State and events ------------------------------------------------------------------------------------------------

void SetLastErrorLocked(const std::string &code, const std::string &message)
{
    s_last_error_code = code;
    s_last_error_message = message;
}

void ClearLastErrorLocked()
{
    s_last_error_code.clear();
    s_last_error_message.clear();
}

// A new key, a cleared one or a join: the check starts again from nothing, and a running one's answer is dropped.
void ResetAuthenticationLocked(const char *status)
{
    ++s_auth_generation;
    s_request_in_flight = false;
    s_auth_checked = false;
    s_authenticated = false;
    s_key_refused = false;
    s_retry_after_us = 0;
    s_last_http_status = 0;
    s_last_status_message = status;
    s_last_model_display_name.clear();
    ClearLastErrorLocked();
}

Snapshot BuildSnapshotLocked()
{
    Snapshot snapshot;
    snapshot.settings.configured = s_api_key[0] != '\0';
    snapshot.settings.stores = s_key_stores;
    snapshot.settings.model_name = kDefaultModelName;
    snapshot.runtime.initialized = s_initialized;
    snapshot.runtime.ready = snapshot.settings.configured && s_authenticated;
    snapshot.runtime.network_connected = s_network_connected;
    snapshot.runtime.request_in_flight = s_request_in_flight;
    snapshot.runtime.auth_checked = s_auth_checked;
    snapshot.runtime.authenticated = s_authenticated;
    snapshot.runtime.key_refused = s_key_refused;
    snapshot.runtime.last_http_status = s_last_http_status;
    snapshot.runtime.last_status_message = s_last_status_message;
    snapshot.runtime.last_model_display_name = s_last_model_display_name;
    snapshot.runtime.last_error_code = s_last_error_code;
    snapshot.runtime.last_error_message = s_last_error_message;
    return snapshot;
}

void Notify()
{
    EventHandler handler = nullptr;
    void *context = nullptr;
    Event event;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        handler = s_event_handler;
        context = s_event_context;
        event.snapshot = BuildSnapshotLocked();
    }
    if (handler != nullptr) {
        handler(event, context);
    }
}

// Google's answers about the key itself: a malformed or invalid key (400), none it accepts (401), or one not allowed
// this API (403). Any other answer — 408, 429 (the quota), a 5xx — or none says nothing of the key, and a Wi-Fi event
// at least kRetryFloorUs later checks it again.
bool IsKeyRefusal(int http_status)
{
    return http_status == 400 || http_status == 401 || http_status == 403;
}

bool ShouldStartAuthenticationLocked()
{
    return s_initialized && s_network_connected && !s_request_in_flight && !s_authenticated && !s_key_refused &&
           s_api_key[0] != '\0' && esp_timer_get_time() >= s_retry_after_us;
}

// --- The check with Google -------------------------------------------------------------------------------------------

esp_err_t HttpEventHandler(esp_http_client_event_t *event)
{
    if (event == nullptr) {
        return ESP_FAIL;
    }
    auto *response = static_cast<HttpResponse *>(event->user_data);
    if (event->event_id == HTTP_EVENT_ON_DATA && response != nullptr && event->data != nullptr &&
        event->data_len > 0) {
        const size_t room = response->max_body - std::min(response->max_body, response->body.size());
        response->body.append(static_cast<const char *>(event->data),
                              std::min(room, static_cast<size_t>(event->data_len)));
    } else if (event->event_id == HTTP_EVENT_ON_HEADER && response != nullptr && event->header_key != nullptr &&
               event->header_value != nullptr && strcasecmp(event->header_key, "x-goog-upload-url") == 0) {
        response->upload_url = event->header_value;
    }
    return ESP_OK;
}

std::string JsonStringField(cJSON *root, const char *key)
{
    cJSON *item = root != nullptr ? cJSON_GetObjectItemCaseSensitive(root, key) : nullptr;
    return cJSON_IsString(item) && item->valuestring != nullptr ? item->valuestring : "";
}

// Google's error: its `status` and `message`, or the body's start when it sent no JSON.
void PopulateHttpError(cJSON *root, const HttpResponse &response, std::string *error_code, std::string *error_message)
{
    *error_code = "http_error";
    cJSON *error = root != nullptr ? cJSON_GetObjectItemCaseSensitive(root, "error") : nullptr;
    if (cJSON_IsObject(error)) {
        const std::string status = JsonStringField(error, "status");
        if (!status.empty()) {
            *error_code = status;
        }
        *error_message = JsonStringField(error, "message");
    }
    if (error_message->empty()) {
        *error_message = response.body.empty() ? "Gemini request failed" : response.body;
    }
    *error_message = TrimForLog(*error_message);
}

// GET the model with the key in its header, the old's request: the key goes nowhere else, and neither the request nor
// its headers are logged (SECRETS §8). The HTTP client keeps its own copy of the header until cleanup.
HttpResponse PerformGeminiModelGet(const char *api_key)
{
    HttpResponse response;
    const std::string url = std::string(kGeminiApiBaseUrl) + kDefaultModelName;
    esp_http_client_config_t config = {};
    config.url = url.c_str();
    config.method = HTTP_METHOD_GET;
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.timeout_ms = kAuthTimeoutMs;
    config.event_handler = &HttpEventHandler;
    config.user_data = &response;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == nullptr) {
        response.error_code = "http_client_init_failed";
        response.error_message = "Failed to initialize Gemini HTTP client";
        return response;
    }
    esp_http_client_set_header(client, "x-goog-api-key", api_key);
    esp_http_client_set_header(client, "Accept", "application/json");
    esp_http_client_set_header(client, "User-Agent", "folloup-sticky");
    const esp_err_t err = esp_http_client_perform(client);
    response.status_code = esp_http_client_get_status_code(client);
    esp_http_client_cleanup(client);
    if (err != ESP_OK) {
        response.error_code = "transport_error";
        response.error_message = esp_err_to_name(err);
    }
    return response;
}

AuthResult Authenticate(const char *api_key)
{
    AuthResult result;
    const HttpResponse http = PerformGeminiModelGet(api_key);
    result.http_status = http.status_code;
    if (!http.error_code.empty()) {
        result.http_status = 0;  // no answer to read, whatever the client last held
        result.error_code = http.error_code;
        result.error_message = TrimForLog(http.error_message);
        return result;
    }
    cJSON *root = cJSON_ParseWithLength(http.body.c_str(), http.body.size());
    if (http.status_code >= 200 && http.status_code < 300) {
        result.success = true;
        result.model_display_name = JsonStringField(root, "displayName");
    } else {
        PopulateHttpError(root, http, &result.error_code, &result.error_message);
    }
    cJSON_Delete(root);
    return result;
}

void CompleteAuthentication(uint32_t generation, const AuthResult &result)
{
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (generation != s_auth_generation) {
            ESP_LOGI(kTag, "a check for a key since changed ended: its answer is dropped");
            return;
        }
        s_request_in_flight = false;
        s_auth_checked = true;
        s_last_http_status = result.http_status;
        s_authenticated = result.success;
        s_key_refused = !result.success && IsKeyRefusal(result.http_status);
        s_retry_after_us = result.success || s_key_refused ? 0 : esp_timer_get_time() + kRetryFloorUs;
        if (result.success) {
            s_last_model_display_name = result.model_display_name;
            s_last_status_message = s_last_model_display_name.empty()
                                        ? "Authenticated with Gemini"
                                        : "Authenticated with " + s_last_model_display_name;
            ClearLastErrorLocked();
        } else {
            s_last_model_display_name.clear();
            s_last_status_message = "Authentication failed";
            SetLastErrorLocked(result.error_code, result.error_message);
        }
    }
    if (result.success) {
        ESP_LOGI(kTag, "key accepted: model %s, http %d",
                 result.model_display_name.empty() ? "unknown" : result.model_display_name.c_str(), result.http_status);
    } else {
        ESP_LOGW(kTag, "key not accepted: http %d %s: %s", result.http_status, result.error_code.c_str(),
                 result.error_message.c_str());
    }
    Notify();
}

void AuthenticationTask(void *arg)
{
    auto *context = static_cast<AuthTaskContext *>(arg);
    const AuthResult result = Authenticate(context->api_key);
    const uint32_t generation = context->generation;
    Wipe(context->api_key);
    delete context;
    ESP_LOGI(kTag, "gemini_auth: %u bytes of its stack never used",
             static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
    CompleteAuthentication(generation, result);
    vTaskDeleteWithCaps(nullptr);
}

// --- Audio transcription: the old's upload and request ---------------------------------------------------------------

// The stored key, copied for one request; false with none. The caller wipes `out`.
bool CopyApiKey(char (&out)[kKeyBytes])
{
    std::lock_guard<std::mutex> lock(s_mutex);
    std::memcpy(out, s_api_key, sizeof out);
    return out[0] != '\0';
}

std::string TrimCopy(std::string value)
{
    const auto not_space = [](unsigned char c) { return !std::isspace(c); };
    value.erase(value.begin(), std::find_if(value.begin(), value.end(), not_space));
    value.erase(std::find_if(value.rbegin(), value.rend(), not_space).base(), value.end());
    return value;
}

void PutLe(uint32_t value, int bytes, std::array<uint8_t, 44> &out, size_t &offset)
{
    for (int i = 0; i < bytes; ++i) {
        out[offset++] = static_cast<uint8_t>((value >> (8 * i)) & 0xFF);
    }
}

void PutTag(const char (&tag)[5], std::array<uint8_t, 44> &out, size_t &offset)
{
    std::memcpy(&out[offset], tag, 4);
    offset += 4;
}

// The old's 44-byte header of a PCM WAV, 16-bit mono, before the clip's samples.
std::array<uint8_t, 44> BuildWavHeaderPcm16Mono(size_t sample_count, uint32_t sample_rate_hz)
{
    constexpr uint16_t kBlockAlign = sizeof(int16_t);
    const uint32_t data_bytes = static_cast<uint32_t>(sample_count * sizeof(int16_t));
    std::array<uint8_t, 44> header = {};
    size_t offset = 0;
    PutTag("RIFF", header, offset);
    PutLe(36U + data_bytes, 4, header, offset);
    PutTag("WAVE", header, offset);
    PutTag("fmt ", header, offset);
    PutLe(16U, 4, header, offset);  // the format chunk's size
    PutLe(1U, 2, header, offset);   // PCM
    PutLe(1U, 2, header, offset);   // one channel
    PutLe(sample_rate_hz, 4, header, offset);
    PutLe(sample_rate_hz * kBlockAlign, 4, header, offset);
    PutLe(kBlockAlign, 2, header, offset);
    PutLe(16U, 2, header, offset);  // bits a sample
    PutTag("data", header, offset);
    PutLe(data_bytes, 4, header, offset);
    return header;
}

bool ReadHttpResponseBody(esp_http_client_handle_t client, HttpResponse *response)
{
    char buffer[512];
    for (;;) {
        const int read = esp_http_client_read(client, buffer, sizeof buffer);
        if (read < 0) {
            response->error_code = "transport_error";
            response->error_message = "Failed reading HTTP response body";
            return false;
        }
        if (read == 0) {
            return true;
        }
        const size_t room = response->max_body - std::min(response->max_body, response->body.size());
        response->body.append(buffer, std::min(room, static_cast<size_t>(read)));
    }
}

// The upload's start: the clip's size and type, and Google's answer names where it goes in `x-goog-upload-url`.
HttpResponse PerformUploadStart(const char *api_key, size_t num_bytes)
{
    HttpResponse response;
    esp_http_client_config_t config = {};
    config.url = kUploadUrl;
    config.method = HTTP_METHOD_POST;
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.timeout_ms = kTranscribeTimeoutMs;
    config.event_handler = &HttpEventHandler;
    config.user_data = &response;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == nullptr) {
        response.error_code = "http_client_init_failed";
        response.error_message = "Failed to initialize Gemini upload client";
        return response;
    }
    char content_length[24];
    std::snprintf(content_length, sizeof content_length, "%u", static_cast<unsigned>(num_bytes));
    static constexpr const char *kMetadata = "{\"file\":{\"display_name\":\"STICKY_NOTE\"}}";
    // The HTTP client keeps its own copy of the header until cleanup.
    esp_http_client_set_header(client, "x-goog-api-key", api_key);
    esp_http_client_set_header(client, "X-Goog-Upload-Protocol", "resumable");
    esp_http_client_set_header(client, "X-Goog-Upload-Command", "start");
    esp_http_client_set_header(client, "X-Goog-Upload-Header-Content-Length", content_length);
    esp_http_client_set_header(client, "X-Goog-Upload-Header-Content-Type", kAudioMimeType);
    esp_http_client_set_header(client, "Content-Type", "application/json");
    esp_http_client_set_post_field(client, kMetadata, static_cast<int>(std::strlen(kMetadata)));
    const esp_err_t err = esp_http_client_perform(client);
    response.status_code = esp_http_client_get_status_code(client);
    esp_http_client_cleanup(client);
    if (err != ESP_OK) {
        response.error_code = "transport_error";
        response.error_message = esp_err_to_name(err);
    }
    return response;
}

// Writes `bytes` to the open request; false when the client took fewer.
bool WriteAll(esp_http_client_handle_t client, const void *data, size_t bytes)
{
    return esp_http_client_write(client, static_cast<const char *>(data), static_cast<int>(bytes)) ==
           static_cast<int>(bytes);
}

// The clip streamed to the upload's address, the header first and then its chunks as the capture kept them, with no
// copy of the whole WAV; the upload is finalized and Google answers with the file's description.
HttpResponse PerformUploadFinalizePcmWav(const std::string &upload_url, const recording_service::RecordedClip &clip)
{
    HttpResponse response;
    esp_http_client_config_t config = {};
    config.url = upload_url.c_str();
    config.method = HTTP_METHOD_POST;
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.timeout_ms = kTranscribeTimeoutMs;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == nullptr) {
        response.error_code = "http_client_init_failed";
        response.error_message = "Failed to initialize Gemini upload finalize client";
        return response;
    }
    const size_t total_bytes = clip.wav_byte_count();
    char content_length[24];
    std::snprintf(content_length, sizeof content_length, "%u", static_cast<unsigned>(total_bytes));
    esp_http_client_set_header(client, "Content-Length", content_length);
    esp_http_client_set_header(client, "Accept", "application/json");
    esp_http_client_set_header(client, "X-Goog-Upload-Offset", "0");
    esp_http_client_set_header(client, "X-Goog-Upload-Command", "upload, finalize");
    const esp_err_t err = esp_http_client_open(client, static_cast<int>(total_bytes));
    if (err != ESP_OK) {
        response.error_code = "transport_error";
        response.error_message = esp_err_to_name(err);
        esp_http_client_cleanup(client);
        return response;
    }
    const std::array<uint8_t, 44> header = BuildWavHeaderPcm16Mono(clip.sample_count(), clip.sample_rate_hz());
    bool written = WriteAll(client, header.data(), header.size());
    clip.ForEachChunk([&](const int16_t *chunk, size_t samples) {
        if (written && chunk != nullptr && samples > 0) {
            written = WriteAll(client, chunk, samples * sizeof(int16_t));
        }
    });
    if (!written) {
        response.error_code = "transport_error";
        response.error_message = "Failed streaming Gemini audio upload";
    } else if (esp_http_client_fetch_headers(client) < 0 && esp_http_client_get_status_code(client) <= 0) {
        response.error_code = "transport_error";
        response.error_message = "Failed fetching Gemini upload response headers";
    } else {
        response.status_code = esp_http_client_get_status_code(client);
        ReadHttpResponseBody(client, &response);
    }
    esp_http_client_close(client);
    esp_http_client_cleanup(client);
    return response;
}

std::string PrintAndDelete(cJSON *root)
{
    char *raw = cJSON_PrintUnformatted(root);
    std::string json = raw != nullptr ? raw : "";
    cJSON_free(raw);
    cJSON_Delete(root);
    return json;
}

// The old's request: the prompt, the uploaded file by its URI, and temperature 0.
std::string BuildTranscriptRequestJson(const std::string &file_uri)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *contents = cJSON_AddArrayToObject(root, "contents");
    cJSON *content = cJSON_CreateObject();
    cJSON_AddItemToArray(contents, content);
    cJSON *parts = cJSON_AddArrayToObject(content, "parts");
    cJSON *prompt_part = cJSON_CreateObject();
    cJSON_AddStringToObject(prompt_part, "text", kTranscriptPrompt);
    cJSON_AddItemToArray(parts, prompt_part);
    cJSON *audio_part = cJSON_CreateObject();
    cJSON *file_data = cJSON_AddObjectToObject(audio_part, "fileData");
    cJSON_AddStringToObject(file_data, "mimeType", kAudioMimeType);
    cJSON_AddStringToObject(file_data, "fileUri", file_uri.c_str());
    cJSON_AddItemToArray(parts, audio_part);
    cJSON *generation_config = cJSON_AddObjectToObject(root, "generationConfig");
    cJSON_AddNumberToObject(generation_config, "temperature", 0);
    return PrintAndDelete(root);
}

// A POST of `body` to the model's `method` (generateContent or countTokens), the old's PerformGeminiPost.
HttpResponse PerformModelPost(const char *api_key, const char *method, const std::string &body)
{
    HttpResponse response;
    response.max_body = kMaxTranscriptBodyBytes;
    const std::string url = std::string(kGeminiApiBaseUrl) + kDefaultModelName + ":" + method;
    esp_http_client_config_t config = {};
    config.url = url.c_str();
    config.method = HTTP_METHOD_POST;
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.timeout_ms = kGenerateTimeoutMs;
    config.event_handler = &HttpEventHandler;
    config.user_data = &response;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == nullptr) {
        response.error_code = "http_client_init_failed";
        response.error_message = "Failed to initialize Gemini HTTP client";
        return response;
    }
    // The HTTP client keeps its own copy of the header until cleanup.
    esp_http_client_set_header(client, "x-goog-api-key", api_key);
    esp_http_client_set_header(client, "Content-Type", "application/json");
    esp_http_client_set_header(client, "Accept", "application/json");
    esp_http_client_set_header(client, "User-Agent", "folloup-sticky");
    esp_http_client_set_post_field(client, body.c_str(), static_cast<int>(body.size()));
    const esp_err_t err = esp_http_client_perform(client);
    response.status_code = esp_http_client_get_status_code(client);
    esp_http_client_cleanup(client);
    if (err != ESP_OK) {
        response.error_code = "transport_error";
        response.error_message = esp_err_to_name(err);
    }
    return response;
}

// The text of every part of the first candidate, joined, as the old's ExtractCandidateText.
std::string ExtractCandidateText(cJSON *root)
{
    cJSON *candidates = root != nullptr ? cJSON_GetObjectItemCaseSensitive(root, "candidates") : nullptr;
    cJSON *candidate = cJSON_IsArray(candidates) ? cJSON_GetArrayItem(candidates, 0) : nullptr;
    cJSON *content = cJSON_IsObject(candidate) ? cJSON_GetObjectItemCaseSensitive(candidate, "content") : nullptr;
    cJSON *parts = cJSON_IsObject(content) ? cJSON_GetObjectItemCaseSensitive(content, "parts") : nullptr;
    std::string text;
    if (cJSON_IsArray(parts)) {
        cJSON *part = nullptr;
        cJSON_ArrayForEach(part, parts)
        {
            text += JsonStringField(part, "text");
        }
    }
    return text;
}

// A step that failed: its status, and the client's error or Google's, or `fallback` when neither says.
void FailStep(const HttpResponse &http, const char *fallback_code, const char *fallback_message,
              TranscriptionResult *result)
{
    result->http_status = http.status_code;
    result->error_code = http.error_code.empty() ? fallback_code : http.error_code;
    result->error_message = TrimForLog(TrimCopy(
        !http.error_message.empty() ? http.error_message : !http.body.empty() ? http.body : fallback_message));
}

bool Answered2xx(const HttpResponse &http)
{
    return http.error_code.empty() && http.status_code >= 200 && http.status_code < 300;
}

// The old's three steps with the key copied for them: the upload's start, the clip streamed and finalized, and the
// request naming the file. Fills `result`.
void TranscribeWithKey(const char *api_key, const recording_service::RecordedClip &clip, TranscriptionResult *result)
{
    const int64_t started_us = esp_timer_get_time();
    const HttpResponse start = PerformUploadStart(api_key, clip.wav_byte_count());
    if (!Answered2xx(start) || start.upload_url.empty()) {
        FailStep(start, "upload_start_failed", "Failed to start Gemini file upload", result);
        return;
    }
    const int64_t upload_started_us = esp_timer_get_time();
    const HttpResponse finalize = PerformUploadFinalizePcmWav(start.upload_url, clip);
    result->upload_elapsed_ms = static_cast<uint64_t>((esp_timer_get_time() - upload_started_us) / 1000);
    if (!Answered2xx(finalize)) {
        FailStep(finalize, "upload_finalize_failed", "Failed to upload Gemini audio file", result);
        return;
    }
    cJSON *file_root = cJSON_ParseWithLength(finalize.body.c_str(), finalize.body.size());
    cJSON *file = file_root != nullptr ? cJSON_GetObjectItemCaseSensitive(file_root, "file") : nullptr;
    const std::string file_uri = cJSON_IsObject(file) ? JsonStringField(file, "uri") : "";
    cJSON_Delete(file_root);
    if (file_uri.empty()) {
        result->http_status = finalize.status_code;
        result->error_code = "file_uri_missing";
        result->error_message = "Gemini upload did not return a file URI";
        return;
    }
    const HttpResponse http = PerformModelPost(api_key, "generateContent", BuildTranscriptRequestJson(file_uri));
    result->http_status = http.status_code;
    result->total_elapsed_ms = static_cast<uint64_t>((esp_timer_get_time() - started_us) / 1000);
    if (!http.error_code.empty()) {
        FailStep(http, "transport_error", "Gemini request failed", result);
        return;
    }
    cJSON *root = cJSON_ParseWithLength(http.body.c_str(), http.body.size());
    if (http.status_code >= 200 && http.status_code < 300) {
        result->transcript = TrimCopy(ExtractCandidateText(root));
        result->success = !result->transcript.empty();
        if (!result->success) {
            result->error_code = "empty_transcript";
            result->error_message = "Gemini returned no transcript text";
        }
    } else {
        PopulateHttpError(root, http, &result->error_code, &result->error_message);
    }
    cJSON_Delete(root);
}

// The old's BuildTextRequestBody: the prompt as the one part, and temperature 0 when `generation_config`.
std::string BuildTextRequestJson(const std::string &prompt, bool generation_config)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *contents = cJSON_AddArrayToObject(root, "contents");
    cJSON *content = cJSON_CreateObject();
    cJSON_AddItemToArray(contents, content);
    cJSON *parts = cJSON_AddArrayToObject(content, "parts");
    cJSON *prompt_part = cJSON_CreateObject();
    cJSON_AddStringToObject(prompt_part, "text", prompt.c_str());
    cJSON_AddItemToArray(parts, prompt_part);
    if (generation_config) {
        cJSON *config = cJSON_AddObjectToObject(root, "generationConfig");
        cJSON_AddNumberToObject(config, "temperature", 0);
    }
    return PrintAndDelete(root);
}

// The old's GenerateText with the key copied for it. Fills `result`.
void GenerateWithKey(const char *api_key, const std::string &prompt, TextResult *result)
{
    const HttpResponse http = PerformModelPost(api_key, "generateContent", BuildTextRequestJson(prompt, true));
    result->http_status = http.status_code;
    if (!http.error_code.empty()) {
        result->error_code = http.error_code;
        result->error_message = TrimForLog(http.error_message);
        return;
    }
    cJSON *root = cJSON_ParseWithLength(http.body.c_str(), http.body.size());
    if (http.status_code >= 200 && http.status_code < 300) {
        result->text = ExtractCandidateText(root);
        result->success = !result->text.empty();
        if (!result->success) {
            result->error_code = "empty_response";
            result->error_message = "Gemini returned no text";
        }
    } else {
        PopulateHttpError(root, http, &result->error_code, &result->error_message);
    }
    cJSON_Delete(root);
}

// The old's CountTokens with the key copied for it. Fills `result`.
void CountWithKey(const char *api_key, const std::string &prompt, TokenCountResult *result)
{
    const HttpResponse http = PerformModelPost(api_key, "countTokens", BuildTextRequestJson(prompt, false));
    result->http_status = http.status_code;
    if (!http.error_code.empty()) {
        result->error_code = http.error_code;
        result->error_message = TrimForLog(http.error_message);
        return;
    }
    cJSON *root = cJSON_ParseWithLength(http.body.c_str(), http.body.size());
    if (http.status_code >= 200 && http.status_code < 300) {
        cJSON *total = root != nullptr ? cJSON_GetObjectItemCaseSensitive(root, "totalTokens") : nullptr;
        if (cJSON_IsNumber(total)) {
            result->total_tokens = total->valueint;
            result->success = true;
        } else {
            result->error_code = "empty_response";
            result->error_message = "Gemini returned no token count";
        }
    } else {
        PopulateHttpError(root, http, &result->error_code, &result->error_message);
    }
    cJSON_Delete(root);
}

void MaybeBeginAuthentication()
{
    bool should_start = false;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        should_start = ShouldStartAuthenticationLocked();
    }
    if (should_start) {
        (void)BeginAuthentication();
    }
}

}  // namespace

esp_err_t Init()
{
    bool configured = false;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (s_initialized) {
            return ESP_OK;
        }
        LoadStoredApiKey(s_api_key);
        configured = s_api_key[0] != '\0';
        s_last_status_message = configured ? "Gemini API key available" : "No Gemini API key configured";
        ClearLastErrorLocked();
        s_initialized = true;
    }
    // The HTTP client and TLS print headers at debug: kept at warning, so no build prints the key's header
    // (SECRETS §8).
    esp_log_level_set("HTTP_CLIENT", ESP_LOG_WARN);
    esp_log_level_set("esp-tls", ESP_LOG_WARN);
    ESP_LOGI(kTag, "started: key %s", configured ? "stored" : "none");
    Notify();
    MaybeBeginAuthentication();
    return ESP_OK;
}

void SetEventHandler(EventHandler handler, void *context)
{
    std::lock_guard<std::mutex> lock(s_mutex);
    s_event_handler = handler;
    s_event_context = context;
}

Snapshot GetSnapshot()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return BuildSnapshotLocked();
}

bool IsApiKeyText(const char *text)
{
    const char *start = nullptr;
    size_t length = 0;
    return FindKey(text, &start, &length);
}

KeyResult SetApiKey(const char *api_key)
{
    const char *start = nullptr;
    size_t length = 0;
    if (!FindKey(api_key, &start, &length)) {
        ESP_LOGW(kTag, "key refused: not 1 to %u characters of printable ASCII with no space",
                 static_cast<unsigned>(kApiKeyMax));
        return KeyResult::kRefused;
    }
    char trimmed[kKeyBytes] = "";
    std::memcpy(trimmed, start, length);
    trimmed[length] = '\0';
    esp_err_t err = ESP_OK;
    bool should_start = false;
    {
        std::lock_guard<std::mutex> store(s_store_mutex);
        err = SaveStoredApiKey(trimmed);  // the flash write, with the state's lock free
        std::lock_guard<std::mutex> lock(s_mutex);
        if (err == ESP_OK) {
            std::memcpy(s_api_key, trimmed, sizeof s_api_key);
            ++s_key_stores;
            ResetAuthenticationLocked("Gemini API key stored");
            should_start = ShouldStartAuthenticationLocked();
        } else {
            SetLastErrorLocked("nvs_write_failed", "Failed to store Gemini API key");
        }
    }
    Wipe(trimmed);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "key not stored: %s", esp_err_to_name(err));
        Notify();
        return KeyResult::kNotStored;
    }
    ESP_LOGI(kTag, "key stored: %u characters", static_cast<unsigned>(length));  // its length only, as BYTE-90's
    Notify();
    if (should_start) {
        (void)BeginAuthentication();
    }
    return KeyResult::kStored;
}

bool ClearStoredApiKey()
{
    esp_err_t err = ESP_OK;
    {
        std::lock_guard<std::mutex> store(s_store_mutex);
        err = ClearStoredApiKeyFromNvs();  // the flash erase, with the state's lock free
        std::lock_guard<std::mutex> lock(s_mutex);
        if (err == ESP_OK) {
            Wipe(s_api_key);
            ResetAuthenticationLocked("Gemini API key cleared");
        } else {
            SetLastErrorLocked("nvs_clear_failed", "Failed to clear Gemini API key");
        }
    }
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "key not cleared: %s", esp_err_to_name(err));
    } else {
        ESP_LOGI(kTag, "key cleared");
    }
    Notify();
    return err == ESP_OK;
}

bool HasApiKey()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_api_key[0] != '\0';
}

std::string GetEffectiveModelName()
{
    return kDefaultModelName;
}

namespace {

// The check's task did not start: the key's copy wiped, and the failure told if this check is still the latest.
void AuthenticationNotStarted(AuthTaskContext *context, uint32_t generation)
{
    Wipe(context->api_key);
    delete context;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (generation == s_auth_generation) {
            s_request_in_flight = false;
            s_last_status_message = "Failed to start Gemini authentication";
            SetLastErrorLocked("task_start_failed", "Failed to start Gemini authentication task");
        }
    }
    ESP_LOGE(kTag, "the check did not start: no task");
    Notify();
}

}  // namespace

bool BeginAuthentication()
{
    auto *context = new (std::nothrow) AuthTaskContext{};
    if (context == nullptr) {
        ESP_LOGE(kTag, "the check did not start: no memory");
        return false;
    }
    bool missing_api_key = false;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (!s_initialized || s_request_in_flight || (s_api_key[0] != '\0' && !s_network_connected)) {
            delete context;
            return false;
        }
        if (s_api_key[0] == '\0') {
            s_auth_checked = false;
            s_authenticated = false;
            s_last_http_status = 0;
            s_last_status_message = "Authentication skipped";
            s_last_model_display_name.clear();
            SetLastErrorLocked("not_configured", "No Gemini API key configured");
            missing_api_key = true;
        } else {
            s_request_in_flight = true;
            s_auth_checked = false;
            s_authenticated = false;
            s_last_http_status = 0;
            s_last_status_message = "Authenticating with Gemini";
            s_last_model_display_name.clear();
            ClearLastErrorLocked();
            std::memcpy(context->api_key, s_api_key, sizeof context->api_key);
            context->generation = ++s_auth_generation;
        }
    }
    if (missing_api_key) {
        delete context;
        Notify();
        return false;
    }
    Notify();
    ESP_LOGI(kTag, "checking the key with Google");
    const uint32_t generation = context->generation;
    // Its stack in PSRAM: the check reads the key from the context's RAM copy and never touches flash
    // (APP_ARCHITECTURE §11).
    if (xTaskCreateWithCaps(AuthenticationTask, "gemini_auth", kAuthStackBytes, context, kAuthPriority, nullptr,
                            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        AuthenticationNotStarted(context, generation);
        return false;
    }
    return true;
}

TranscriptionResult Transcribe(const recording_service::RecordedClip &clip)
{
    TranscriptionResult result;
    result.clip_duration_ms = clip.duration_ms();
    result.wav_bytes = clip.wav_byte_count();
    result.upload_chunk_count =
        static_cast<uint32_t>((clip.sample_count() + kHttpUploadChunkSamples - 1) / kHttpUploadChunkSamples);
    char api_key[kKeyBytes] = "";
    if (!CopyApiKey(api_key)) {
        result.error_code = "not_configured";
        result.error_message = "No Gemini API key configured";
    } else if (clip.empty()) {
        result.error_code = "empty_audio";
        result.error_message = "No recorded audio available";
    } else {
        TranscribeWithKey(api_key, clip, &result);
    }
    Wipe(api_key);
    return result;
}

TextResult GenerateText(const std::string &prompt)
{
    TextResult result;
    char api_key[kKeyBytes] = "";
    if (!CopyApiKey(api_key)) {
        result.error_code = "not_configured";
        result.error_message = "No Gemini API key configured";
    } else if (prompt.empty()) {
        result.error_code = "empty_prompt";
        result.error_message = "Prompt was empty";
    } else {
        GenerateWithKey(api_key, prompt, &result);
    }
    Wipe(api_key);
    if (result.success) {
        ESP_LOGI(kTag, "generateContent: http %d, %u characters", result.http_status,
                 static_cast<unsigned>(result.text.size()));
    } else {
        ESP_LOGW(kTag, "generateContent failed: http %d, %s: %s", result.http_status, result.error_code.c_str(),
                 result.error_message.c_str());
    }
    return result;
}

TokenCountResult CountTokens(const std::string &prompt)
{
    TokenCountResult result;
    char api_key[kKeyBytes] = "";
    if (!CopyApiKey(api_key)) {
        result.error_code = "not_configured";
        result.error_message = "No Gemini API key configured";
    } else if (prompt.empty()) {
        result.success = true;  // the old's: an empty prompt is no tokens
    } else {
        CountWithKey(api_key, prompt, &result);
    }
    Wipe(api_key);
    if (!result.success) {
        // The caller falls back to an estimate, so a debug line, as the old's.
        ESP_LOGD(kTag, "countTokens failed: http %d, %s", result.http_status, result.error_code.c_str());
    }
    return result;
}

void SetNetworkState(bool connected)
{
    bool changed = false;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        changed = connected != s_network_connected;
        if (changed && connected) {
            s_key_refused = false;  // a join checks the key again, refused or turned away before or not
            s_retry_after_us = 0;
        }
        s_network_connected = connected;
    }
    if (changed) {
        Notify();
    }
    MaybeBeginAuthentication();
}

}  // namespace gemini_service
