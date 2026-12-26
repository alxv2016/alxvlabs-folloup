// Host test of the Gemini service (components/gemini_service/gemini_service.cpp), slice 5 of the port, on the computer
// with no board and no network: NVS, the HTTP client and the check's task are stand-ins the test sets, and the task is
// held until the test runs it. It checks that a stored key is loaded at boot, in any form, and one with a space inside,
// too long or missing counts as none (each boot in a child process, the service's state being one per process); that a
// key of any form is stored, trimmed, under the old's namespace and key, while text no key could be — empty, a space
// or a control or non-ASCII character inside, past kApiKeyMax — is refused with nothing written; that NVS refusing a
// write keeps the key stored before; that a join starts one check, a GET of the old's model with the key in
// `x-goog-api-key` alone and the certificate bundle attached, and the key's copy for the task is wiped; that Google's
// yes makes Gemini ready and its no keeps it not, with Google's status as the error; that a key Google refused is not
// sent again at every Wi-Fi event, but is at a rejoin, while a check that got no answer is tried at a Wi-Fi event a
// minute on and not before; that an answer for a key since changed is dropped; that a task that cannot start leaves no
// check running and its key wiped; that forgetting erases NVS and memory, and NVS refusing keeps the key; and that
// every change is told to the handler, Wi-Fi's included (FOLLOUP_UI_PORT §19, slice 5).
// host-sources: components/gemini_service/gemini_service.cpp managed_components/espressif__cjson/cJSON/cJSON.c
// host-sources: components/recording_service/recording_service.cpp
// Build and run: bash tests/host/run.sh gemini_service

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "gemini_service.h"
#include "mbedtls/platform_util.h"
#include "nvs.h"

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

// Keys made up for the test: no real key is ever in the repo (SECRETS §11). One of the 39 characters Google's keys
// have long had, and one of 53 in another form, as BYTE-90 measured a working AI Studio key: neither form is judged.
const std::string kKey = "AIza" + std::string(35, 'x');
const std::string kOtherKey = "Ab3." + std::string(48, 'y') + "_";

// NVS, as namespace/key → value.
std::map<std::string, std::string> s_nvs;
esp_err_t s_nvs_open_err = ESP_OK;
esp_err_t s_nvs_set_err = ESP_OK;
esp_err_t s_nvs_erase_err = ESP_OK;
int s_nvs_writes = 0;
std::string s_open_namespace;

// The HTTP client.
std::string s_url;
bool s_bundle_attached = false;
std::map<std::string, std::string> s_headers;
int s_requests = 0;
int s_http_status = 200;
esp_err_t s_perform_err = ESP_OK;
std::string s_http_body = R"({"name":"models/gemini-2.5-flash-lite","displayName":"Gemini 2.5 Flash-Lite"})";

// The check's task, held until the test runs it.
struct Held {
    void (*task)(void *);
    void *arg;
};
std::vector<Held> s_held;
std::vector<std::string> s_task_names;
bool s_task_refused = false;

// What was wiped that held a key.
int s_key_wipes = 0;

// The handler's events.
int s_events = 0;
gs::Snapshot s_last;

// Every line the service logged, as the board would print it.
std::vector<std::string> s_log;

}  // namespace

// --- Stand-ins ---------------------------------------------------------------------------------------------------------

esp_err_t nvs_open(const char *name_space, nvs_open_mode_t, nvs_handle_t *out_handle)
{
    s_open_namespace = name_space;
    *out_handle = 1;
    return s_nvs_open_err;
}

esp_err_t nvs_get_str(nvs_handle_t, const char *key, char *out_value, size_t *length)
{
    const auto it = s_nvs.find(s_open_namespace + "/" + key);
    if (it == s_nvs.end()) {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    if (out_value == nullptr) {
        *length = it->second.size() + 1;
        return ESP_OK;
    }
    if (*length < it->second.size() + 1) {
        return ESP_ERR_NVS_BASE + 0x0c;  // ESP_ERR_NVS_INVALID_LENGTH
    }
    std::memcpy(out_value, it->second.c_str(), it->second.size() + 1);
    *length = it->second.size() + 1;
    return ESP_OK;
}

esp_err_t nvs_set_str(nvs_handle_t, const char *key, const char *value)
{
    if (s_nvs_set_err != ESP_OK) {
        return s_nvs_set_err;
    }
    ++s_nvs_writes;
    s_nvs[s_open_namespace + "/" + key] = value;
    return ESP_OK;
}

esp_err_t nvs_erase_key(nvs_handle_t, const char *key)
{
    if (s_nvs_erase_err != ESP_OK) {
        return s_nvs_erase_err;
    }
    return s_nvs.erase(s_open_namespace + "/" + key) == 1 ? ESP_OK : ESP_ERR_NVS_NOT_FOUND;
}

esp_err_t nvs_commit(nvs_handle_t) { return ESP_OK; }
void nvs_close(nvs_handle_t) {}

esp_err_t esp_crt_bundle_attach(void *) { return ESP_OK; }

namespace {
esp_http_client_config_t s_config = {};
int s_client = 0;
}  // namespace

esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t *config)
{
    s_config = *config;
    s_url = config->url;
    s_bundle_attached = config->crt_bundle_attach == esp_crt_bundle_attach;
    s_headers.clear();
    return reinterpret_cast<esp_http_client_handle_t>(&s_client);
}

esp_err_t esp_http_client_set_header(esp_http_client_handle_t, const char *key, const char *value)
{
    s_headers[key] = value;
    return ESP_OK;
}

esp_err_t esp_http_client_perform(esp_http_client_handle_t)
{
    ++s_requests;
    if (s_perform_err != ESP_OK) {
        return s_perform_err;
    }
    esp_http_client_event_t event = {};
    event.event_id = HTTP_EVENT_ON_DATA;
    event.user_data = s_config.user_data;
    event.data = s_http_body.data();
    event.data_len = static_cast<int>(s_http_body.size());
    s_config.event_handler(&event);
    return ESP_OK;
}

int esp_http_client_get_status_code(esp_http_client_handle_t) { return s_perform_err != ESP_OK ? 0 : s_http_status; }
esp_err_t esp_http_client_cleanup(esp_http_client_handle_t) { return ESP_OK; }
// The transcription's calls, which this test never reaches: gemini_transcribe_test drives them.
esp_err_t esp_http_client_set_post_field(esp_http_client_handle_t, const char *, int) { return ESP_OK; }
esp_err_t esp_http_client_open(esp_http_client_handle_t, int) { return ESP_FAIL; }
int esp_http_client_write(esp_http_client_handle_t, const char *, int) { return -1; }
int64_t esp_http_client_fetch_headers(esp_http_client_handle_t) { return -1; }
int esp_http_client_read(esp_http_client_handle_t, char *, int) { return -1; }
esp_err_t esp_http_client_close(esp_http_client_handle_t) { return ESP_OK; }

namespace {

BaseType_t HoldTask(void (*task)(void *), const char *name, void *arg)
{
    s_task_names.push_back(name);
    if (s_task_refused) {
        return pdFAIL;
    }
    s_held.push_back({task, arg});
    return pdPASS;
}

// Runs the oldest held check to its end, as its task would.
void RunHeld()
{
    if (s_held.empty()) {
        return;
    }
    const Held held = s_held.front();
    s_held.erase(s_held.begin());
    held.task(held.arg);
}

void SpyWipe(void *buf, size_t len)
{
    const char *text = static_cast<const char *>(buf);
    const std::string held(text, std::find(text, text + len, '\0'));
    if (held == kKey || held == kOtherKey) {
        ++s_key_wipes;
    }
}

void OnEvent(const gs::Event &event, void *)
{
    ++s_events;
    s_last = event.snapshot;
}

void Logged(const char *tag, const char *line)
{
    s_log.push_back(std::string(tag) + ": " + line);
}

void Boot(const std::string *stored)
{
    s_nvs.clear();
    if (stored != nullptr) {
        s_nvs["gemini/api_key"] = *stored;
    }
    host_stub::g_task_create = HoldTask;
    host_stub::g_log_hook = Logged;
    mbedtls_test_zeroize_spy = SpyWipe;
    gs::SetEventHandler(OnEvent, nullptr);
    gs::Init();
}

// Runs `test` in a child process, whose failures fail this one: each boot needs a service never started.
void InChild(void (*test)(), const char *what)
{
    std::fflush(stdout);
    const pid_t pid = fork();
    if (pid == 0) {
        test();
        std::fflush(stdout);
        _exit(s_failures == 0 ? 0 : 1);
    }
    int status = 0;
    waitpid(pid, &status, 0);
    Check(WIFEXITED(status) && WEXITSTATUS(status) == 0, what);
}

void BootNoKey()
{
    Boot(nullptr);
    Check(!gs::HasApiKey() && !gs::GetSnapshot().settings.configured, "no stored key: none");
    gs::SetNetworkState(true);
    Check(s_task_names.empty() && s_requests == 0, "no stored key: a join checks nothing");
    Check(!gs::GetSnapshot().runtime.ready, "no stored key: not ready");
}

void BootNotKeyText()
{
    const std::string wrong = "two words";
    Boot(&wrong);
    Check(!gs::HasApiKey(), "a stored value with a space inside counts as no key");
    gs::SetNetworkState(true);
    Check(s_task_names.empty(), "and a join sends it nowhere");
}

void BootTooLong()
{
    const std::string longer(gs::kApiKeyMax + 1, 'x');
    Boot(&longer);
    Check(!gs::HasApiKey(), "a stored value longer than kApiKeyMax counts as no key");
}

void BootOtherForm()
{
    Boot(&kOtherKey);
    Check(gs::HasApiKey(), "a stored key of 53 characters, not AIza, is loaded at boot");
}

void BootNvsClosed()
{
    s_nvs_open_err = ESP_FAIL;
    Boot(&kKey);
    Check(!gs::HasApiKey(), "a store that does not open counts as no key");
}

}  // namespace

// --- The boot, in one process from here on -----------------------------------------------------------------------------

namespace {

void TestBootLoads()
{
    InChild(BootNoKey, "boot with no stored key");
    InChild(BootNotKeyText, "boot with a stored value that is no key's text");
    InChild(BootTooLong, "boot with a stored value too long");
    InChild(BootOtherForm, "boot with a stored key in another form");
    InChild(BootNvsClosed, "boot with NVS refusing to open");

    Boot(&kKey);
    Check(gs::HasApiKey() && gs::GetSnapshot().settings.configured, "a stored key is loaded at boot");
    Check(s_events >= 1 && s_last.runtime.initialized, "the boot is told");
    Check(s_task_names.empty(), "no check before Wi-Fi joins");
    Check(!gs::GetSnapshot().runtime.ready, "not ready before Google says so");
    Check(gs::GetEffectiveModelName() == "models/gemini-2.5-flash-lite", "the old's model");
}

void TestJoinChecks()
{
    const int events = s_events;
    gs::SetNetworkState(true);
    Check(s_events > events && s_last.runtime.network_connected, "the join is told");
    Check(s_task_names.size() == 1 && s_task_names[0] == "gemini_auth", "a join starts one check, on its own task");
    Check(gs::GetSnapshot().runtime.request_in_flight, "the check is running");
    gs::SetNetworkState(true);
    Check(s_task_names.size() == 1, "another Wi-Fi event while it runs starts none");
    Check(!gs::BeginAuthentication(), "nor does asking for one");

    const int wipes = s_key_wipes;
    RunHeld();
    Check(s_url == "https://generativelanguage.googleapis.com/v1beta/models/gemini-2.5-flash-lite",
          "a GET of the old's model");
    Check(s_bundle_attached, "with the certificate bundle");
    Check(s_headers["x-goog-api-key"] == kKey, "the key in its header");
    bool key_elsewhere = s_url.find(kKey) != std::string::npos;
    for (const auto &[name, value] : s_headers) {
        key_elsewhere = key_elsewhere || (name != "x-goog-api-key" && value.find(kKey) != std::string::npos);
    }
    Check(!key_elsewhere, "and nowhere else in the request");
    Check(s_key_wipes == wipes + 1, "the task's copy of the key is wiped");

    const gs::Snapshot after = gs::GetSnapshot();
    Check(after.runtime.ready && after.runtime.authenticated && after.runtime.auth_checked, "Google's yes: ready");
    Check(after.runtime.last_http_status == 200 && after.runtime.last_model_display_name == "Gemini 2.5 Flash-Lite",
          "its status and the model's name kept");
    Check(s_last.runtime.ready, "and told");
    gs::SetNetworkState(true);
    Check(s_task_names.size() == 1, "a key accepted is not checked again at the next Wi-Fi event");
    gs::SetNetworkState(false);
    Check(!s_last.runtime.network_connected && gs::GetSnapshot().runtime.ready, "Wi-Fi left is told; the key stays good");
}

void TestStoreKey()
{
    const int writes = s_nvs_writes;
    const std::string too_long(gs::kApiKeyMax + 1, 'x');
    const char *wrong[] = {nullptr,      "",         "   \r\n",     "two words",
                           "tab\tinside", "bell\x07", "caf\xC3\xA9", too_long.c_str()};
    for (const char *text : wrong) {
        Check(gs::SetApiKey(text) == gs::KeyResult::kRefused,
              std::string("no key's text is refused: ") + (text != nullptr ? text : "(none)"));
        Check(!gs::IsApiKeyText(text), "and is no key's text");
    }
    Check(s_nvs_writes == writes && s_nvs["gemini/api_key"] == kKey, "a refused key writes nothing");
    const std::string longest(gs::kApiKeyMax, 'x');
    const char *right[] = {"k", "AIzb" "xxxx", "ab.cd_ef-gh~!", longest.c_str()};
    for (const char *text : right) {
        Check(gs::IsApiKeyText(text), std::string("any printable ASCII with no space is a key's text: ") + text);
    }
    Check(gs::IsApiKeyText(("  " + kOtherKey + "\r\n").c_str()), "a key with spaces round it is a key's text");

    // Wi-Fi is not joined here: a new key is stored and waits for a join.
    const int checks = static_cast<int>(s_task_names.size());
    const int wipes = s_key_wipes;
    const uint32_t stores = gs::GetSnapshot().settings.stores;
    Check(gs::SetApiKey(("  " + kOtherKey + " ").c_str()) == gs::KeyResult::kStored,
          "a 53-character key, not AIza, is stored");
    Check(s_nvs["gemini/api_key"] == kOtherKey, "trimmed, under the old's namespace and key");
    Check(!gs::GetSnapshot().runtime.ready && !s_last.runtime.ready, "a new key is not ready until Google says so");
    // The live Gemini takes a key stored over a key stored by the count of stores moving, the one mark the event carries.
    Check(s_last.settings.stores == stores + 1 && !s_last.runtime.key_refused,
          "the event of a key stored counts one store more, and carries no refusal");
    Check(static_cast<int>(s_task_names.size()) == checks, "with no Wi-Fi it waits");
    Check(s_key_wipes == wipes + 1, "the trimmed copy is wiped");

    s_nvs_set_err = ESP_FAIL;
    Check(gs::SetApiKey(kKey.c_str()) == gs::KeyResult::kNotStored, "NVS refusing the write: not stored");
    Check(s_nvs["gemini/api_key"] == kOtherKey && gs::HasApiKey(), "the key stored before is kept");
    Check(s_last.runtime.last_error_code == "nvs_write_failed", "and the failure told");
    s_nvs_set_err = ESP_OK;
}

void TestRefusedKey()
{
    s_http_status = 400;
    s_http_body = R"({"error":{"code":400,"message":"API key not valid. Please pass a valid API key.",)"
                  R"("status":"INVALID_ARGUMENT"}})";
    const size_t checks = s_task_names.size();
    gs::SetNetworkState(true);
    Check(s_task_names.size() == checks + 1, "a join checks the new key");
    RunHeld();
    const gs::Snapshot refused = gs::GetSnapshot();
    Check(!refused.runtime.ready && refused.runtime.auth_checked && !refused.runtime.authenticated,
          "Google's no: not ready");
    Check(refused.runtime.last_http_status == 400 && refused.runtime.last_error_code == "INVALID_ARGUMENT",
          "Google's status kept as the error");
    Check(refused.runtime.last_error_message.find(kOtherKey) == std::string::npos, "the error holds no key");

    gs::SetNetworkState(true);
    gs::SetNetworkState(true);
    Check(s_task_names.size() == checks + 1, "a refused key is not sent again at every Wi-Fi event");
    gs::SetNetworkState(false);
    gs::SetNetworkState(true);
    Check(s_task_names.size() == checks + 2, "but is at a rejoin");

    // No answer: tried again at a Wi-Fi event a minute on, and not before.
    s_perform_err = ESP_FAIL;
    RunHeld();
    const gs::Snapshot lost = gs::GetSnapshot();
    Check(!lost.runtime.ready && lost.runtime.last_http_status == 0 && lost.runtime.last_error_code == "transport_error",
          "no answer: not ready, no status");
    gs::SetNetworkState(true);
    Check(s_task_names.size() == checks + 2, "a check that got no answer is not tried at once");
    host_stub::g_now_us += 61LL * 1000 * 1000;
    gs::SetNetworkState(true);
    Check(s_task_names.size() == checks + 3, "a check that got no answer is tried at a Wi-Fi event a minute on");
    s_perform_err = ESP_OK;
    s_http_status = 200;
    s_http_body = R"({"name":"models/gemini-2.5-flash-lite"})";
    RunHeld();
    Check(gs::GetSnapshot().runtime.ready && gs::GetSnapshot().runtime.last_status_message == "Authenticated with Gemini",
          "and Google's yes then makes it ready, with no model name");
}

void TestStaleAnswer()
{
    // A check for the key starts, the key changes before it ends: its answer is dropped, the new key's counts.
    gs::SetNetworkState(false);
    gs::SetNetworkState(true);  // ready already: nothing starts
    Check(s_held.empty(), "nothing held");
    Check(gs::BeginAuthentication(), "a check asked for starts");
    Check(gs::SetApiKey(kKey.c_str()) == gs::KeyResult::kStored, "the key changes while it runs");
    Check(s_held.size() == 2, "the new key's check starts beside it");
    s_http_status = 401;
    s_http_body = "{}";
    RunHeld();  // the old key's, refused
    Check(gs::GetSnapshot().runtime.request_in_flight && !gs::GetSnapshot().runtime.auth_checked,
          "the answer for the key since changed is dropped");
    s_http_status = 200;
    RunHeld();
    Check(gs::GetSnapshot().runtime.ready, "the new key's answer counts");
}

void TestTaskRefused()
{
    s_task_refused = true;
    const int wipes = s_key_wipes;
    Check(!gs::BeginAuthentication(), "a check whose task cannot start does not start");
    const gs::Snapshot after = gs::GetSnapshot();
    Check(!after.runtime.request_in_flight && after.runtime.last_error_code == "task_start_failed",
          "no check left running, the failure told");
    Check(s_key_wipes == wipes + 1, "its copy of the key wiped");
    s_task_refused = false;
}

// Only 400, 401 and 403 are Google refusing the key; a timeout, the quota or a server's fault is checked again at the
// first Wi-Fi event a minute on, and a rejoin, a new key or `gemini check` goes at once.
void TestStatusCodes()
{
    constexpr int64_t kMinuteOn = 61LL * 1000 * 1000;
    s_http_body = "{}";
    for (const int status : {408, 429, 500, 503}) {
        const std::string name = std::to_string(status);
        s_http_status = status;
        host_stub::g_now_us += kMinuteOn;
        const size_t before = s_task_names.size();
        gs::SetNetworkState(true);
        Check(s_task_names.size() == before + 1, name + ": a Wi-Fi event a minute on checks the key");
        RunHeld();
        const gs::Snapshot after = gs::GetSnapshot();
        Check(!after.runtime.ready && after.runtime.last_http_status == status, name + ": not ready, its status kept");
        host_stub::g_now_us += 59LL * 1000 * 1000;
        gs::SetNetworkState(true);
        Check(s_task_names.size() == before + 1, name + ": a Wi-Fi event within the minute checks nothing");
    }
    size_t before = s_task_names.size();
    gs::SetNetworkState(false);
    gs::SetNetworkState(true);
    Check(s_task_names.size() == before + 1, "a rejoin within the minute checks at once");
    RunHeld();
    Check(gs::BeginAuthentication() && s_task_names.size() == before + 2, "gemini check within the minute checks");
    RunHeld();
    Check(gs::SetApiKey(kOtherKey.c_str()) == gs::KeyResult::kStored && s_task_names.size() == before + 3,
          "a new key within the minute checks at once");
    RunHeld();
    Check(gs::SetApiKey(kKey.c_str()) == gs::KeyResult::kStored && s_task_names.size() == before + 4,
          "and the key back, at once too");
    RunHeld();
    for (const int status : {401, 403}) {
        const std::string name = std::to_string(status);
        s_http_status = status;
        before = s_task_names.size();
        gs::SetNetworkState(false);
        gs::SetNetworkState(true);
        Check(s_task_names.size() == before + 1, name + ": a join checks the key");
        RunHeld();
        host_stub::g_now_us += kMinuteOn;
        gs::SetNetworkState(true);
        Check(s_task_names.size() == before + 1, name + ": the key refused, not sent again a minute on");
    }
    s_http_status = 200;
}

// Every line the service logged through the whole run — boots, stores, checks, refusals, forgetting — holds no key.
void TestLogHoldsNoKey()
{
    Check(s_log.size() > 10, "the service's lines were heard");
    bool key_logged = false;
    for (const std::string &line : s_log) {
        key_logged = key_logged || line.find(kKey.substr(0, 8)) != std::string::npos ||
                     line.find(kOtherKey.substr(0, 8)) != std::string::npos;
    }
    Check(!key_logged, "no line logged holds a key or any part of its start");
    bool length_logged = false;
    for (const std::string &line : s_log) {
        length_logged = length_logged || line == "gemini: key stored: 53 characters";
    }
    Check(length_logged, "a stored key's length is logged, and only its length");
}

void TestForget()
{
    s_nvs_erase_err = ESP_FAIL;
    Check(!gs::ClearStoredApiKey(), "NVS refusing the erase: not forgotten");
    Check(gs::HasApiKey() && s_nvs.count("gemini/api_key") == 1, "the key is kept");
    s_nvs_erase_err = ESP_OK;
    const int wipes = s_key_wipes;
    Check(gs::ClearStoredApiKey(), "forget");
    Check(s_nvs.count("gemini/api_key") == 0 && !gs::HasApiKey(), "the key is erased from NVS and memory");
    Check(s_key_wipes == wipes + 1, "its buffer wiped");
    Check(!s_last.runtime.ready && !s_last.settings.configured, "not ready, and told");
    Check(gs::ClearStoredApiKey(), "forgetting with no key stored is no failure");
    Check(!gs::BeginAuthentication() && s_last.runtime.last_error_code == "not_configured",
          "a check asked for with no key says none is configured");
}

}  // namespace

int main()
{
    TestBootLoads();
    TestJoinChecks();
    TestStoreKey();
    TestRefusedKey();
    TestStaleAnswer();
    TestTaskRefused();
    TestStatusCodes();
    TestForget();
    TestLogHoldsNoKey();
    std::printf("gemini_service: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
