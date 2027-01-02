// Host test of the Gemini service's transcription (components/gemini_service/gemini_service.cpp, Transcribe), slice 5
// part 2 of the port, on the computer with no board and no network: NVS and the HTTP client are stand-ins, and each of
// Google's three answers — the upload's start, the upload finalized, generateContent — is scripted. It checks the
// old's requests: the start with the key in `x-goog-api-key`, the clip's WAV size and type; the clip streamed to the
// address Google named, a 44-byte PCM header then every sample, with no key; the request naming the uploaded file with
// the old's prompt and temperature 0. It checks the transcript, trimmed and its parts joined; each step's failure with
// its own error and the last step's status, Google's RESOURCE_EXHAUSTED kept as the code; no request with no key or an
// empty clip; the key's copy wiped on every path; and that no line logged holds the key (FOLLOUP_UI_PORT §19). Part 3's
// GenerateText and CountTokens, which the summaries ask: each one request of the old's model with the prompt as its one
// part, the key in its header, temperature 0 for the generation alone; the words and the count read back, Google's
// errors kept, an empty prompt and no key asking nothing, and no line logged holding the prompt's or the answer's words.
// host-sources: components/gemini_service/gemini_service.cpp managed_components/espressif__cjson/cJSON/cJSON.c
// host-sources: components/recording_service/recording_service.cpp
// Build and run: bash tests/host/run.sh gemini_transcribe

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "gemini_service.h"
#include "mbedtls/platform_util.h"
#include "nvs.h"
#include "recording_service.h"

namespace gs = gemini_service;

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what.c_str());
        std::fflush(stdout);
    }
}

// A key made up for the test, of 53 characters in no fixed form: no real key is ever in the repo (SECRETS §11).
const std::string kKey = "Tk9." + std::string(48, 'q') + "_";
const std::string kUploadAddress = "https://upload.example/session-1";
const std::string kFileUri = "https://generativelanguage.googleapis.com/v1beta/files/abc123";

std::map<std::string, std::string> s_nvs;

// One request the client was asked for: where, how, what it carried.
struct Request {
    std::string url;
    esp_http_client_method_t method = HTTP_METHOD_GET;
    bool bundle = false;
    std::map<std::string, std::string> headers;
    std::string post;
    std::string written;  // what an open request wrote
    int open_length = -1;
    http_event_handle_cb handler = nullptr;
    void *user_data = nullptr;
};
std::vector<Request> s_requests;

// Google's answers, as a case scripts them.
struct Script {
    esp_err_t start_err = ESP_OK;
    int start_status = 200;
    std::string start_upload_url = kUploadAddress;
    std::string start_body = "{}";
    esp_err_t open_err = ESP_OK;
    bool write_fails = false;
    int finalize_status = 200;
    std::string finalize_body = R"({"file":{"name":"files/abc123","uri":")" + kFileUri + R"(","mimeType":"audio/wav"}})";
    esp_err_t generate_err = ESP_OK;
    int generate_status = 200;
    std::string generate_body =
        R"({"candidates":[{"content":{"parts":[{"text":"  Buy milk"},{"text":" and eggs.\n"}],"role":"model"}}]})";
    esp_err_t count_err = ESP_OK;
    int count_status = 200;
    std::string count_body = R"({"totalTokens":1234,"promptTokensDetails":[{"modality":"TEXT","tokenCount":1234}]})";
};
Script s_script;
size_t s_read_at = 0;  // how far the finalize's body has been read

int s_key_wipes = 0;
std::vector<std::string> s_log;

Request &Current(esp_http_client_handle_t client)
{
    return s_requests[static_cast<size_t>(reinterpret_cast<intptr_t>(client)) - 1];
}

bool IsStart(const Request &r)
{
    return r.url == "https://generativelanguage.googleapis.com/upload/v1beta/files";
}

bool IsCount(const Request &r)
{
    return r.url.size() > 12 && r.url.compare(r.url.size() - 12, 12, ":countTokens") == 0;
}

bool IsGenerate(const Request &r)
{
    return r.url.size() > 16 && r.url.compare(r.url.size() - 16, 16, ":generateContent") == 0;
}

void Emit(const Request &r, esp_http_client_event_id_t id, const std::string &a, const std::string &b = "")
{
    esp_http_client_event_t event = {};
    event.event_id = id;
    event.user_data = r.user_data;
    if (id == HTTP_EVENT_ON_HEADER) {
        event.header_key = const_cast<char *>(a.c_str());
        event.header_value = const_cast<char *>(b.c_str());
    } else {
        event.data = const_cast<char *>(a.data());
        event.data_len = static_cast<int>(a.size());
    }
    r.handler(&event);
}

}  // namespace

// --- Stand-ins ---------------------------------------------------------------------------------------------------------

esp_err_t nvs_open(const char *, nvs_open_mode_t, nvs_handle_t *out_handle)
{
    *out_handle = 1;
    return ESP_OK;
}

esp_err_t nvs_get_str(nvs_handle_t, const char *key, char *out_value, size_t *length)
{
    const auto it = s_nvs.find(std::string("gemini/") + key);
    if (it == s_nvs.end()) {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    if (out_value == nullptr) {
        *length = it->second.size() + 1;
        return ESP_OK;
    }
    std::memcpy(out_value, it->second.c_str(), it->second.size() + 1);
    *length = it->second.size() + 1;
    return ESP_OK;
}

esp_err_t nvs_set_str(nvs_handle_t, const char *key, const char *value)
{
    s_nvs[std::string("gemini/") + key] = value;
    return ESP_OK;
}

esp_err_t nvs_erase_key(nvs_handle_t, const char *key)
{
    s_nvs.erase(std::string("gemini/") + key);
    return ESP_OK;
}

esp_err_t nvs_commit(nvs_handle_t) { return ESP_OK; }
void nvs_close(nvs_handle_t) {}
esp_err_t esp_crt_bundle_attach(void *) { return ESP_OK; }

esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t *config)
{
    Request r;
    r.url = config->url;
    r.method = config->method;
    r.bundle = config->crt_bundle_attach == esp_crt_bundle_attach;
    r.handler = config->event_handler;
    r.user_data = config->user_data;
    s_requests.push_back(r);
    return reinterpret_cast<esp_http_client_handle_t>(static_cast<intptr_t>(s_requests.size()));
}

esp_err_t esp_http_client_set_header(esp_http_client_handle_t client, const char *key, const char *value)
{
    Current(client).headers[key] = value;
    return ESP_OK;
}

esp_err_t esp_http_client_set_post_field(esp_http_client_handle_t client, const char *data, int len)
{
    Current(client).post.assign(data, static_cast<size_t>(len));
    return ESP_OK;
}

esp_err_t esp_http_client_perform(esp_http_client_handle_t client)
{
    const Request &r = Current(client);
    if (IsStart(r)) {
        if (s_script.start_err != ESP_OK) {
            return s_script.start_err;
        }
        if (!s_script.start_upload_url.empty()) {
            Emit(r, HTTP_EVENT_ON_HEADER, "X-Goog-Upload-URL", s_script.start_upload_url);
        }
        Emit(r, HTTP_EVENT_ON_DATA, s_script.start_body);
        return ESP_OK;
    }
    if (IsCount(r)) {
        if (s_script.count_err == ESP_OK) {
            Emit(r, HTTP_EVENT_ON_DATA, s_script.count_body);
        }
        return s_script.count_err;
    }
    if (s_script.generate_err != ESP_OK) {
        return s_script.generate_err;
    }
    // In two pieces, as a TLS read hands them: the body is appended.
    const std::string &body = s_script.generate_body;
    Emit(r, HTTP_EVENT_ON_DATA, body.substr(0, body.size() / 2));
    Emit(r, HTTP_EVENT_ON_DATA, body.substr(body.size() / 2));
    return ESP_OK;
}

esp_err_t esp_http_client_open(esp_http_client_handle_t client, int write_len)
{
    Current(client).open_length = write_len;
    s_read_at = 0;
    return s_script.open_err;
}

int esp_http_client_write(esp_http_client_handle_t client, const char *buffer, int len)
{
    if (s_script.write_fails && !Current(client).written.empty()) {
        return len / 2;  // the header goes, then a chunk is cut short
    }
    Current(client).written.append(buffer, static_cast<size_t>(len));
    return len;
}

int64_t esp_http_client_fetch_headers(esp_http_client_handle_t) { return 0; }

int esp_http_client_read(esp_http_client_handle_t, char *buffer, int len)
{
    const std::string &body = s_script.finalize_body;
    const size_t n = std::min(static_cast<size_t>(len), body.size() - s_read_at);
    std::memcpy(buffer, body.data() + s_read_at, n);
    s_read_at += n;
    return static_cast<int>(n);
}

esp_err_t esp_http_client_close(esp_http_client_handle_t) { return ESP_OK; }

int esp_http_client_get_status_code(esp_http_client_handle_t client)
{
    const Request &r = Current(client);
    if (IsStart(r)) {
        return s_script.start_err != ESP_OK ? 0 : s_script.start_status;
    }
    if (IsGenerate(r)) {
        return s_script.generate_err != ESP_OK ? 0 : s_script.generate_status;
    }
    if (IsCount(r)) {
        return s_script.count_err != ESP_OK ? 0 : s_script.count_status;
    }
    return s_script.finalize_status;
}

esp_err_t esp_http_client_cleanup(esp_http_client_handle_t) { return ESP_OK; }

namespace {

void SpyWipe(void *buf, size_t len)
{
    const char *text = static_cast<const char *>(buf);
    if (std::string(text, std::find(text, text + len, '\0')) == kKey) {
        ++s_key_wipes;
    }
}

void Logged(const char *tag, const char *line)
{
    s_log.push_back(std::string(tag) + ": " + line);
}

// A clip of `samples` samples counting up from 1, in chunks of `chunk`, as the capture keeps them.
recording_service::RecordedClip MakeClip(size_t samples, size_t chunk = 4096)
{
    recording_service::RecordedClip::ChunkList chunks;
    for (size_t at = 0; at < samples; at += chunk) {
        recording_service::RecordedClip::Chunk part;
        for (size_t i = at; i < std::min(samples, at + chunk); ++i) {
            part.push_back(static_cast<int16_t>(i + 1));
        }
        chunks.push_back(std::move(part));
    }
    return recording_service::RecordedClip(16000, samples, std::move(chunks));
}

uint32_t Le32(const std::string &s, size_t at)
{
    uint32_t v = 0;
    for (int i = 3; i >= 0; --i) {
        v = (v << 8) | static_cast<uint8_t>(s[at + static_cast<size_t>(i)]);
    }
    return v;
}

uint16_t Le16(const std::string &s, size_t at)
{
    return static_cast<uint16_t>(static_cast<uint8_t>(s[at]) | (static_cast<uint8_t>(s[at + 1]) << 8));
}

// A case starts from Google answering every step, no request made and no wipe seen.
gs::TranscriptionResult Run(const recording_service::RecordedClip &clip)
{
    s_requests.clear();
    s_key_wipes = 0;
    return gs::Transcribe(clip);
}

void TestRequests()
{
    s_script = {};
    const recording_service::RecordedClip clip = MakeClip(10000);
    const gs::TranscriptionResult r = Run(clip);
    Check(r.success && r.transcript == "Buy milk and eggs.", "the parts are joined and trimmed: " + r.transcript);
    Check(r.http_status == 200 && r.error_code.empty(), "a transcript has its 200 and no error");
    Check(r.wav_bytes == 44 + 20000 && r.clip_duration_ms == 625, "the WAV's size and the clip's length are told");
    Check(r.upload_chunk_count == 5, "the upload's chunks are counted at the old's 2048 samples");
    Check(s_requests.size() == 3, "three requests: the start, the upload, the transcript");
    if (s_requests.size() != 3) {
        return;
    }
    Request start = s_requests[0];  // copies: a missing header reads as ""
    Check(IsStart(start) && start.method == HTTP_METHOD_POST && start.bundle, "the start posts to Google's upload, TLS");
    Check(start.headers["x-goog-api-key"] == kKey, "the start carries the key in x-goog-api-key");
    Check(start.headers["X-Goog-Upload-Protocol"] == "resumable" && start.headers["X-Goog-Upload-Command"] == "start",
          "the start asks for a resumable upload");
    Check(start.headers["X-Goog-Upload-Header-Content-Length"] == "20044" &&
              start.headers["X-Goog-Upload-Header-Content-Type"] == "audio/wav",
          "the start names the WAV's size and type");
    Check(start.post == R"({"file":{"display_name":"STICKY_NOTE"}})", "the start's metadata is the old's");

    Request upload = s_requests[1];
    Check(upload.url == kUploadAddress && upload.bundle, "the clip goes to the address Google named, over TLS");
    Check(upload.headers.count("x-goog-api-key") == 0, "the upload carries no key: its address is the session");
    Check(upload.headers["X-Goog-Upload-Command"] == "upload, finalize" && upload.headers["X-Goog-Upload-Offset"] == "0",
          "the upload sends it all and finalizes");
    Check(upload.open_length == 20044 && upload.headers["Content-Length"] == "20044", "the upload's length is the WAV's");
    const std::string &w = upload.written;
    Check(w.size() == 20044, "the header and every sample are written");
    Check(w.size() >= 44 && w.compare(0, 4, "RIFF") == 0 && w.compare(8, 8, "WAVEfmt ") == 0 &&
              w.compare(36, 4, "data") == 0,
          "the header is a WAV's");
    Check(w.size() >= 44 && Le32(w, 4) == 36 + 20000 && Le16(w, 20) == 1 && Le16(w, 22) == 1 && Le32(w, 24) == 16000 &&
              Le32(w, 28) == 32000 && Le16(w, 32) == 2 && Le16(w, 34) == 16 && Le32(w, 40) == 20000,
          "the header says PCM, mono, 16 kHz, 16-bit, and the data's length");
    bool samples_match = w.size() == 20044;
    for (size_t i = 0; samples_match && i < 10000; ++i) {
        samples_match = static_cast<int16_t>(Le16(w, 44 + 2 * i)) == static_cast<int16_t>(i + 1);
    }
    Check(samples_match, "the samples follow in order, across the chunks");

    Request gen = s_requests[2];
    Check(gen.url == "https://generativelanguage.googleapis.com/v1beta/models/gemini-2.5-flash-lite:generateContent" &&
              gen.method == HTTP_METHOD_POST && gen.bundle,
          "the transcript is asked of the old's model");
    Check(gen.headers["x-goog-api-key"] == kKey && gen.headers["Content-Type"] == "application/json",
          "the request carries the key and is JSON");
    Check(gen.post.find("Generate a verbatim transcript of the speech in this audio.") != std::string::npos,
          "the request has the old's prompt");
    Check(gen.post.find("Keep the language spoken, and write any Chinese in Simplified characters.") != std::string::npos,
          "and asks for the characters the glass can draw");
    Check(gen.post.find(R"("fileData":{"mimeType":"audio/wav","fileUri":")" + kFileUri + "\"") != std::string::npos,
          "the request names the uploaded file");
    Check(gen.post.find(R"("generationConfig":{"temperature":0})") != std::string::npos, "temperature 0, as the old's");
    Check(s_key_wipes == 1, "the key's copy is wiped");
}

void TestNothingAsked()
{
    s_script = {};
    const gs::TranscriptionResult empty = Run(recording_service::RecordedClip(16000, 0, {}));
    Check(!empty.success && empty.error_code == "empty_audio" && s_requests.empty(), "an empty clip asks nothing");
    Check(s_key_wipes == 1, "the key's copy is wiped with an empty clip");
}

void TestNoKey()
{
    gs::ClearStoredApiKey();
    const gs::TranscriptionResult r = Run(MakeClip(100));
    Check(!r.success && r.error_code == "not_configured" && s_requests.empty(), "with no key nothing is asked");
    const gs::TextResult text = gs::GenerateText("A prompt.");
    const gs::TokenCountResult count = gs::CountTokens("A prompt.");
    Check(!text.success && text.error_code == "not_configured" && !count.success &&
              count.error_code == "not_configured" && s_requests.empty(),
          "with no key no text is generated and nothing counted");
    gs::SetApiKey(kKey.c_str());
}

void TestStartFailures()
{
    const recording_service::RecordedClip clip = MakeClip(3000);

    s_script = {};
    s_script.start_status = 403;
    s_script.start_body = R"({"error":{"code":403,"status":"PERMISSION_DENIED"}})";
    gs::TranscriptionResult r = Run(clip);
    Check(!r.success && r.http_status == 403 && r.error_code == "upload_start_failed" && s_requests.size() == 1,
          "a refused start ends there with its status");
    Check(s_key_wipes == 1, "the key's copy is wiped after a refused start");

    s_script = {};
    s_script.start_upload_url.clear();
    r = Run(clip);
    Check(!r.success && r.error_code == "upload_start_failed" && s_requests.size() == 1,
          "a start with no address ends there");

    s_script = {};
    s_script.start_err = ESP_FAIL;
    r = Run(clip);
    Check(!r.success && r.http_status == 0 && r.error_code == "transport_error", "no answer at the start: transport");
}

void TestUploadFailures()
{
    const recording_service::RecordedClip clip = MakeClip(3000);

    s_script = {};
    s_script.open_err = ESP_FAIL;
    gs::TranscriptionResult r = Run(clip);
    Check(!r.success && r.error_code == "transport_error" && s_requests.size() == 2, "an upload that cannot open ends");

    s_script = {};
    s_script.write_fails = true;
    r = Run(clip);
    Check(!r.success && r.error_code == "transport_error" &&
              r.error_message == "Failed streaming Gemini audio upload" && s_requests.size() == 2,
          "a chunk cut short ends the upload");

    s_script = {};
    s_script.finalize_status = 500;
    s_script.finalize_body = "backend error";
    r = Run(clip);
    Check(!r.success && r.http_status == 500 && r.error_code == "upload_finalize_failed" &&
              r.error_message == "backend error",
          "a refused upload ends with its status and Google's words");

    s_script = {};
    s_script.finalize_body = R"({"file":{"name":"files/abc123"}})";
    r = Run(clip);
    Check(!r.success && r.error_code == "file_uri_missing" && s_requests.size() == 2, "an upload with no URI ends");
}

void TestGenerateFailures()
{
    const recording_service::RecordedClip clip = MakeClip(3000);

    s_script = {};
    s_script.generate_status = 429;
    s_script.generate_body =
        R"({"error":{"code":429,"message":"You exceeded your current quota.","status":"RESOURCE_EXHAUSTED"}})";
    gs::TranscriptionResult r = Run(clip);
    Check(!r.success && r.http_status == 429 && r.error_code == "RESOURCE_EXHAUSTED" &&
              r.error_message == "You exceeded your current quota.",
          "Google's limit keeps its status as the code, as the old's toast read it");
    Check(s_key_wipes == 1, "the key's copy is wiped after Google's no");

    s_script = {};
    s_script.generate_body = R"({"candidates":[{"content":{"parts":[{"text":"   "}]}}]})";
    r = Run(clip);
    Check(!r.success && r.http_status == 200 && r.error_code == "empty_transcript", "blank words are no transcript");

    s_script = {};
    s_script.generate_body = R"({"promptFeedback":{"blockReason":"OTHER"}})";
    r = Run(clip);
    Check(!r.success && r.error_code == "empty_transcript", "no candidate is no transcript");

    s_script = {};
    s_script.generate_err = ESP_FAIL;
    r = Run(clip);
    Check(!r.success && r.http_status == 0 && r.error_code == "transport_error", "no answer to the request: transport");

    s_script = {};
    s_script.generate_body = R"({"candidates":[{"content":{"parts":[{"text":")" + std::string(40000, 'w') + "\"}]}}]}";
    r = Run(clip);
    Check(!r.success && r.error_code == "empty_transcript", "an answer past 32 KB is cut, never kept whole");
}

// The prompt the summaries' requests carry, with words no line logged may hold.
const std::string kPrompt = "Summarize the notes.\n\nTranscript:\nMeet Priya at the harbour.";

// Part 3's two requests: each its own, of the old's model, the prompt its one part and the key in its header.
void TestTextRequests()
{
    s_script = {};
    s_requests.clear();
    s_key_wipes = 0;
    const gs::TextResult text = gs::GenerateText(kPrompt);
    Check(text.success && text.http_status == 200 && text.text == "  Buy milk and eggs.\n",
          "the generation's parts are joined, as the old's: the caller trims them");
    Check(s_requests.size() == 1, "one request for the words");
    if (s_requests.size() == 1) {
        Request gen = s_requests[0];
        Check(IsGenerate(gen) && gen.method == HTTP_METHOD_POST && gen.bundle &&
                  gen.url.find("/models/gemini-2.5-flash-lite:") != std::string::npos,
              "the words are asked of the old's model, over TLS");
        Check(gen.headers["x-goog-api-key"] == kKey && gen.headers["Content-Type"] == "application/json",
              "the request carries the key and is JSON");
        cJSON *root = cJSON_Parse(gen.post.c_str());
        cJSON *part = cJSON_GetArrayItem(
            cJSON_GetObjectItem(cJSON_GetArrayItem(cJSON_GetObjectItem(root, "contents"), 0), "parts"), 0);
        cJSON *temperature = cJSON_GetObjectItem(cJSON_GetObjectItem(root, "generationConfig"), "temperature");
        Check(cJSON_IsString(cJSON_GetObjectItem(part, "text")) &&
                  std::string(cJSON_GetObjectItem(part, "text")->valuestring) == kPrompt &&
                  cJSON_IsNumber(temperature) && temperature->valuedouble == 0,
              "the prompt is the one part, at temperature 0");
        cJSON_Delete(root);
    }
    s_requests.clear();
    const gs::TokenCountResult count = gs::CountTokens(kPrompt);
    Check(count.success && count.total_tokens == 1234 && s_requests.size() == 1 && IsCount(s_requests[0]),
          "the count is Google's totalTokens, from countTokens");
    Check(s_requests.size() == 1 && s_requests[0].headers["x-goog-api-key"] == kKey &&
              s_requests[0].post.find("generationConfig") == std::string::npos &&
              s_requests[0].post.find("harbour") != std::string::npos,
          "the count carries the key and the prompt, and no generation settings");
    Check(s_key_wipes == 2, "the key's copy is wiped after each");
}

void TestTextFailures()
{
    s_script = {};
    s_script.generate_status = 429;
    s_script.generate_body = R"({"error":{"code":429,"message":"Quota exceeded.","status":"RESOURCE_EXHAUSTED"}})";
    gs::TextResult text = gs::GenerateText(kPrompt);
    Check(!text.success && text.http_status == 429 && text.error_code == "RESOURCE_EXHAUSTED",
          "Google's limit keeps its status as the code, for the summaries' limit sentence");
    s_script = {};
    s_script.generate_body = R"({"candidates":[]})";
    text = gs::GenerateText(kPrompt);
    Check(!text.success && text.error_code == "empty_response", "no words is an empty response");
    s_script = {};
    s_script.generate_err = ESP_FAIL;
    text = gs::GenerateText(kPrompt);
    Check(!text.success && text.http_status == 0 && text.error_code == "transport_error", "no answer: transport");
    s_requests.clear();
    text = gs::GenerateText("");
    Check(!text.success && text.error_code == "empty_prompt" && s_requests.empty(), "an empty prompt asks nothing");

    s_script = {};
    s_script.count_status = 503;
    s_script.count_body = R"({"error":{"code":503,"message":"Busy.","status":"UNAVAILABLE"}})";
    gs::TokenCountResult count = gs::CountTokens(kPrompt);
    Check(!count.success && count.http_status == 503 && count.error_code == "UNAVAILABLE",
          "a count Google refused fails with its status, and the caller estimates");
    s_script = {};
    s_script.count_body = "{}";
    count = gs::CountTokens(kPrompt);
    Check(!count.success && count.error_code == "empty_response", "an answer with no total is no count");
    s_requests.clear();
    count = gs::CountTokens("");
    Check(count.success && count.total_tokens == 0 && s_requests.empty(), "an empty prompt is no tokens, asked of no one");
}

void TestLogHoldsNoKey()
{
    bool clean = true;
    for (const std::string &line : s_log) {
        clean = clean && line.find(kKey.substr(0, 12)) == std::string::npos &&
                line.find(kUploadAddress) == std::string::npos;
    }
    Check(clean, "no line logged holds the key or the upload's address");
    bool no_words = true;
    for (const std::string &line : s_log) {
        no_words = no_words && line.find("harbour") == std::string::npos && line.find("Buy milk") == std::string::npos;
    }
    Check(no_words, "no line logged holds a prompt's or an answer's words");
}

}  // namespace

int main()
{
    host_stub::g_log_hook = Logged;
    mbedtls_test_zeroize_spy = SpyWipe;
    s_nvs["gemini/api_key"] = kKey;
    gs::Init();  // no Wi-Fi: no check starts, and the key is loaded
    TestRequests();
    TestNothingAsked();
    TestStartFailures();
    TestUploadFailures();
    TestGenerateFailures();
    TestTextRequests();
    TestTextFailures();
    TestNoKey();
    TestLogHoldsNoKey();
    std::printf("gemini transcribe: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
