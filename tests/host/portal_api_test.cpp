// The setup page's routes (components/web_portal/portal_api.cpp) on the host: the real handlers, registered through
// RegisterApi and called with a fake request — its Host, type, body and query — over stand-ins of wifi_service's
// public calls and of the server's answers (portal_internal.h), so what each write asks of the service and what it
// answers is seen (APP_ARCHITECTURE §10; FOLLOUP_UI_PORT §19, The setup page's server: writes). It checks that every
// route registered is one of web/portal/contract.json's; a write's refusals before its body is read close the
// connection, and after it keep it; the scan's 202 and its refusals, the page's own ask busy while the saved network is
// rejoined; a join's three steps and the password handed on unchanged and never logged; the disconnect's and the
// forget's wait for the service, bounded at half a second; the forget's name decoded from the query; and the Gemini
// key's save and delete run on a task of their own (portal_flash.cpp, real), the key handed on and never logged, with
// their refusals.
// host-sources: components/web_portal/portal_api.cpp components/web_portal/portal_flash.cpp managed_components/espressif__cjson/cJSON/cJSON.c
// Run: bash tests/host/run.sh portal_api

#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "../../components/web_portal/portal_internal.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "freertos/task.h"
#include "gemini_service.h"
#include "wifi_service.h"

namespace ws = wifi_service;

namespace {

int failures = 0;
int checks = 0;

void Check(bool ok, const std::string &what)
{
    ++checks;
    if (!ok) {
        ++failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}

// --- The request -------------------------------------------------------------------------------------------------------

struct Request {
    std::map<std::string, std::string> headers;
    std::string body;
    std::string query;  // without its "?"; empty for none
    size_t sent = 0;     // of the body, given to recv
    bool recv_fails = false;
};
Request s_request;

// --- What the server answered (portal_internal.h's answers) -----------------------------------------------------------

struct Answer {
    uint16_t status = 0;      // the state's, 200 or 202
    std::string error;        // the contract's code, for a refusal
    bool closed = false;      // RefuseAndClose
};
Answer s_answer;

// --- The Wi-Fi service ---------------------------------------------------------------------------------------------------

struct Service {
    ws::UiState ui;
    ws::ScanSnapshot scan;
    bool queue_ok = true;
    int scans = 0;
    std::string joined_ssid, joined_password;
    ws::JoinStart join_start = ws::JoinStart::kNow;  // the last join's
    int saved_joins = 0;
    int disconnects = 0;
    std::string forgot;
    int settle_after = 0;  // delays before the service's worker has done what was asked; -1 never
    int delays = 0;
    enum class Pending { kNone, kLeave, kForget } pending = Pending::kNone;
};
Service s;

void Worker(TickType_t)
{
    ++s.delays;
    if (s.settle_after < 0 || s.delays < s.settle_after) {
        return;
    }
    if (s.pending == Service::Pending::kLeave) {
        s.ui.connected = false;
        s.ui.ssid.clear();
    } else if (s.pending == Service::Pending::kForget) {
        s.ui.saved_ssid.clear();
        s.ui.connected = false;
        s.ui.ssid.clear();
    }
    s.pending = Service::Pending::kNone;
}

// --- The Gemini service, and the save's own task -------------------------------------------------------------------

struct Gemini {
    bool key = false;  // one is stored
    std::string stored;
    gemini_service::KeyResult result = gemini_service::KeyResult::kStored;
    bool clear_ok = true;
    int saves = 0;
    int clears = 0;
    bool on_save_task = true;  // every save and clear ran on the task portal_flash.cpp made
};
Gemini g;

bool s_task_fails = false;
std::string s_running;  // the task running now, "" for the server's
BaseType_t RunTask(void (*task)(void *), const char *name, void *arg)
{
    if (s_task_fails) {
        return pdFAIL;
    }
    s_running = name;
    task(arg);  // to its end: the host runs one thread
    s_running.clear();
    return pdPASS;
}

std::vector<std::string> s_log;
void Heard(const char *, const char *line) { s_log.emplace_back(line); }

// --- The routes, as RegisterApi gives them ---------------------------------------------------------------------------

struct Route {
    std::string uri;
    int method;
    esp_err_t (*handler)(httpd_req_t *);
};
std::vector<Route> s_routes;

}  // namespace

// --- The stand-ins' definitions -----------------------------------------------------------------------------------------

size_t httpd_req_get_hdr_value_len(httpd_req_t *, const char *field)
{
    const auto found = s_request.headers.find(field);
    return found == s_request.headers.end() ? 0 : found->second.size();
}
esp_err_t httpd_req_get_hdr_value_str(httpd_req_t *, const char *field, char *val, size_t val_size)
{
    const auto found = s_request.headers.find(field);
    if (found == s_request.headers.end() || found->second.size() + 1 > val_size) {
        return ESP_FAIL;
    }
    std::memcpy(val, found->second.c_str(), found->second.size() + 1);
    return ESP_OK;
}
int httpd_req_recv(httpd_req_t *, char *buf, size_t buf_len)
{
    if (s_request.recv_fails) {
        return -3;  // HTTPD_SOCK_ERR_TIMEOUT
    }
    const size_t n = std::min(buf_len, s_request.body.size() - s_request.sent);
    std::memcpy(buf, s_request.body.data() + s_request.sent, n);
    s_request.sent += n;
    return static_cast<int>(n);
}
esp_err_t httpd_req_get_url_query_str(httpd_req_t *, char *buf, size_t buf_len)
{
    if (s_request.query.empty()) {
        return ESP_ERR_NOT_FOUND;
    }
    if (s_request.query.size() + 1 > buf_len) {
        return ESP_FAIL;
    }
    std::memcpy(buf, s_request.query.c_str(), s_request.query.size() + 1);
    return ESP_OK;
}
esp_err_t httpd_query_key_value(const char *qry, const char *key, char *val, size_t val_size)
{
    const std::string query = qry, want = std::string(key) + "=";
    const size_t at = query.find(want);
    if (at == std::string::npos || (at > 0 && query[at - 1] != '&')) {
        return ESP_ERR_NOT_FOUND;
    }
    const size_t from = at + want.size();
    const std::string value = query.substr(from, query.find('&', from) - from);
    if (value.size() + 1 > val_size) {
        return ESP_FAIL;
    }
    std::memcpy(val, value.c_str(), value.size() + 1);
    return ESP_OK;
}
esp_err_t httpd_register_uri_handler(httpd_handle_t, const httpd_uri_t *route)
{
    s_routes.push_back({route->uri, route->method, route->handler});
    return ESP_OK;
}

namespace web_portal {
const char *ApIp() { return "192.168.4.1"; }
esp_err_t ReplyError(httpd_req_t *, const char *code)
{
    s_answer.error = code;
    return ESP_OK;
}
esp_err_t ReplyState(httpd_req_t *, uint16_t status)
{
    s_answer.status = status;
    return ESP_OK;
}
esp_err_t RefuseAndClose(httpd_req_t *, const char *code)
{
    s_answer.error = code;
    s_answer.closed = true;
    return ESP_FAIL;
}
bool HostIsPortal(httpd_req_t *) { return s_request.headers["Host"] == "192.168.4.1"; }
void NoteServerStack() {}
}  // namespace web_portal

namespace wifi_service {
UiState GetUiState() { return s.ui; }
ScanSnapshot GetScanSnapshot() { return s.scan; }
bool StartNetworkScan()
{
    ++s.scans;
    return s.queue_ok;
}
bool ConnectToNetwork(const std::string &ssid, const std::string &password, bool, JoinStart start)
{
    s.joined_ssid = ssid;
    s.joined_password = password;
    s.join_start = start;
    return s.queue_ok;
}
bool ConnectToSavedNetwork(const std::string &ssid, JoinStart start)
{
    ++s.saved_joins;
    s.joined_ssid = ssid;
    s.join_start = start;
    return s.queue_ok;
}
bool DisconnectFromNetwork(bool)
{
    ++s.disconnects;
    s.pending = Service::Pending::kLeave;
    return s.queue_ok;
}
bool ForgetNetwork(const std::string &ssid)
{
    s.forgot = ssid;
    s.pending = Service::Pending::kForget;
    return s.queue_ok;
}
}  // namespace wifi_service

namespace gemini_service {
// The service's own rule, restated: 1 to kApiKeyMax characters of printable ASCII with no space, once trimmed.
bool IsApiKeyText(const char *text)
{
    std::string t = text;
    t.erase(0, t.find_first_not_of(' '));
    t.erase(t.find_last_not_of(' ') + 1);
    bool printable = !t.empty() && t.size() <= kApiKeyMax;
    for (const char c : t) {
        printable = printable && c > ' ' && c < 0x7f;
    }
    return printable;
}
KeyResult SetApiKey(const char *api_key)
{
    ++g.saves;
    g.on_save_task = g.on_save_task && s_running == "portal_save";
    if (g.result == KeyResult::kStored) {
        g.stored = api_key;
        g.key = true;
    }
    return g.result;
}
bool ClearStoredApiKey()
{
    ++g.clears;
    g.on_save_task = g.on_save_task && s_running == "portal_save";
    if (g.clear_ok) {
        g.stored.clear();
        g.key = false;
    }
    return g.clear_ok;
}
}  // namespace gemini_service

namespace {

// A Sticky joined to its saved network, "Home", after a scan that heard it, a WPA network and an open one.
void Reset()
{
    s = Service{};
    s.ui.connected = true;
    s.ui.ssid = "Home";
    s.ui.saved_ssid = "Home";
    s.ui.has_saved_credentials = true;
    s.scan.state = ws::ScanState::kComplete;
    s.scan.networks = {{"Home", -55, WIFI_AUTH_WPA2_PSK}, {"Studio", -65, WIFI_AUTH_WPA2_PSK},
                       {"Cafe", -70, WIFI_AUTH_OPEN}};
    s.settle_after = 3;
    s_log.clear();
}

// The route at `uri` and `method` called with a fresh request from the access point's address; JSON when it has a body.
void Call(const char *uri, int method, const std::string &body = "", const std::string &query = "")
{
    s_request = Request{};
    s_request.headers["Host"] = "192.168.4.1";
    if (method != HTTP_DELETE) {
        s_request.headers["Content-Type"] = "application/json";
    }
    s_request.body = body;
    s_request.query = query;
    s_answer = Answer{};
    s.delays = 0;
    for (const Route &route : s_routes) {
        if (route.uri == uri && route.method == method) {
            httpd_req_t req = {};
            req.method = method;
            req.uri = uri;
            req.content_len = body.size();
            route.handler(&req);
            return;
        }
    }
    s_answer.error = "no route";
}

// The same, the request edited before the call: a header changed or dropped, the read made to time out.
template <typename Edit>
void CallWith(const char *uri, int method, const std::string &body, Edit edit)
{
    s_request = Request{};
    s_request.headers["Host"] = "192.168.4.1";
    s_request.headers["Content-Type"] = "application/json";
    s_request.body = body;
    edit(s_request);
    s_answer = Answer{};
    for (const Route &route : s_routes) {
        if (route.uri == uri && route.method == method) {
            httpd_req_t req = {};
            req.method = method;
            req.content_len = body.size();
            route.handler(&req);
        }
    }
}

bool Refused(const char *code, bool closed) { return s_answer.error == code && s_answer.closed == closed; }
bool Answered(uint16_t status) { return s_answer.error.empty() && s_answer.status == status; }

// Every route registered is one of the contract's endpoints, by method and path.
void TestRoutes()
{
    Check(web_portal::RegisterApi(nullptr) == ESP_OK && s_routes.size() == web_portal::kApiRoutes,
          "every route registered, as many as kApiRoutes counts");
    std::ifstream f("web/portal/contract.json");
    std::stringstream all;
    all << f.rdbuf();
    const std::string contract = all.str();
    const char *names[] = {"DELETE", "GET", "HEAD", "POST", "PUT"};
    bool listed = true;
    for (const Route &route : s_routes) {
        const std::string pair = std::string("\"method\": \"") + names[route.method] + "\",\n      \"path\": \"" +
                                 route.uri + "\"";
        listed = listed && contract.find(pair) != std::string::npos;
    }
    Check(listed, "each is a contract endpoint, with its method");
}

// The checks before a body is read close the connection; a body read and refused keeps it.
void TestWriteRefusals()
{
    Reset();
    CallWith("/api/wifi/join", HTTP_POST, "{\"ssid\":\"Studio\"}", [](Request &r) { r.headers["Host"] = "evil.example"; });
    Check(Refused("not_found", true), "another Host: not_found, closed");
    CallWith("/api/wifi/join", HTTP_POST, std::string(1025, ' '), [](Request &) {});
    Check(Refused("too_large", true), "a body over the join's 1,024 bytes: too_large, closed");
    CallWith("/api/wifi/scan", HTTP_POST, "{}", [](Request &r) { r.headers["Content-Type"] = "text/plain"; });
    Check(Refused("not_json", true), "not JSON: not_json, closed");
    CallWith("/api/wifi/join", HTTP_POST, "{\"ssid\":\"Studio\"}", [](Request &r) { r.recv_fails = true; });
    Check(Refused("timeout", true), "a body that never comes: timeout, closed");
    Call("/api/wifi/join", HTTP_POST, "{\"ssid\":");
    Check(Refused("bad_value", false), "a body that does not parse: bad_value, the connection kept");
    Call("/api/wifi/join", HTTP_POST, "[[[[[[1]]]]]]");
    Check(Refused("bad_value", false), "a body nested past the contract's depth: bad_value");
    Call("/api/wifi/join", HTTP_POST, "[\"Studio\"]");
    Check(Refused("bad_value", false), "a body that is no object: bad_value");
    Check(s.joined_ssid.empty(), "none of them reached the service");
}

// A scan: 202, and its refusals.
void TestScan()
{
    Reset();
    Call("/api/wifi/scan", HTTP_POST);
    Check(Answered(202) && s.scans == 1, "a scan: 202, the service asked");
    s.ui.joining = true;
    Call("/api/wifi/scan", HTTP_POST, "{}");
    Check(Refused("busy", false) && s.scans == 1, "a join in flight: busy, the service not asked");
    s.ui.joining = false;
    s.ui.connected = false;
    s.ui.reconnecting = true;
    Call("/api/wifi/scan", HTTP_POST, "", "auto=1");
    Check(Refused("busy", false) && s.scans == 1, "the page's own ask while the saved network is rejoined: busy");
    Call("/api/wifi/scan", HTTP_POST, "", "auto");
    Check(Refused("busy", false), "`auto` with no value is the page's own ask too");
    Call("/api/wifi/scan", HTTP_POST);
    Check(Answered(202) && s.scans == 2, "the person's scan while rejoining: 202");
    s.ui.wifi_enabled = false;
    Call("/api/wifi/scan", HTTP_POST);
    Check(Refused("unavailable", false), "the radio off: unavailable");
    s.ui.wifi_enabled = true;
    s.queue_ok = false;
    Call("/api/wifi/scan", HTTP_POST);
    Check(Refused("unavailable", false), "the service's queue full: unavailable");
}

// A join's three steps, and the password handed on and never logged.
void TestJoin()
{
    Reset();
    host_stub::g_log_hook = Heard;
    Call("/api/wifi/join", HTTP_POST, "{\"ssid\":\"Studio\",\"password\":\"studio-pass-1\"}");
    const auto after_reply = [] { return s.join_start == ws::JoinStart::kAfterReply; };
    Check(Answered(202) && s.joined_ssid == "Studio" && s.joined_password == "studio-pass-1" && after_reply(),
          "a password sent to a network heard: joined with it after the reply, 202");
    s.join_start = ws::JoinStart::kNow;
    Call("/api/wifi/join", HTTP_POST, "{\"ssid\":\"Home\"}");
    Check(Answered(202) && s.saved_joins == 1 && after_reply(), "the saved network with no password: its own, after");
    s.join_start = ws::JoinStart::kNow;
    Call("/api/wifi/join", HTTP_POST, "{\"ssid\":\"Cafe\"}");
    Check(Answered(202) && s.joined_ssid == "Cafe" && s.joined_password.empty() && after_reply(),
          "an open network: joined with none, after");
    Call("/api/wifi/join", HTTP_POST, "{\"ssid\":\"Studio\",\"password\":\"short\"}");
    Check(Refused("bad_value", false), "a password under WPA's floor: bad_value");
    Call("/api/wifi/join", HTTP_POST, "{\"ssid\":\"Studio\",\"password\":12345678}");
    Check(Refused("bad_value", false), "a password that is not a string: bad_value");
    Call("/api/wifi/join", HTTP_POST, "{\"ssid\":\"Elsewhere\",\"password\":\"elsewhere-1\"}");
    Check(Refused("bad_value", false), "a network neither saved nor heard: bad_value");
    s.queue_ok = false;
    Call("/api/wifi/join", HTTP_POST, "{\"ssid\":\"Studio\",\"password\":\"refused-pass\"}");
    Check(Refused("unavailable", false), "the service's queue full: unavailable");
    bool quiet = true;
    for (const std::string &line : s_log) {
        quiet = quiet && line.find("pass") == std::string::npos;
    }
    Check(!s_log.empty() && quiet, "the log names the refusal's code, and no password");
    host_stub::g_log_hook = nullptr;
}

// The disconnect waits for the service, bounded; and its refusals.
void TestDisconnect()
{
    Reset();
    host_stub::g_task_delay = Worker;
    Call("/api/wifi/disconnect", HTTP_POST, "{}");
    Check(Answered(200) && s.disconnects == 1 && !s.ui.connected && s.delays == 3,
          "left: answered once the service has left, a few steps in");
    Call("/api/wifi/disconnect", HTTP_POST, "{}");
    Check(Refused("not_found", false) && s.disconnects == 1, "nothing joined: not_found");
    Reset();
    s.settle_after = -1;
    Call("/api/wifi/disconnect", HTTP_POST, "{}");
    Check(Answered(200) && s.delays == 50, "a service that never answers: the state after half a second, 50 steps");
    Reset();
    s.ui.wifi_enabled = false;
    Call("/api/wifi/disconnect", HTTP_POST, "{}");
    Check(Refused("unavailable", false), "the radio off: unavailable");
    host_stub::g_task_delay = nullptr;
}

// The forget: the name decoded from the query, the service's worker waited for, and its refusals.
void TestForget()
{
    Reset();
    host_stub::g_task_delay = Worker;
    s.ui.saved_ssid = s.ui.ssid = "Home Studio";
    Call("/api/wifi/saved", HTTP_DELETE, "", "ssid=Home%20Studio");
    Check(Answered(200) && s.forgot == "Home Studio" && s.ui.saved_ssid.empty() && s.delays == 3,
          "the saved network: its name decoded, forgotten, answered once the worker has done it");
    Call("/api/wifi/saved", HTTP_DELETE, "", "ssid=Home%20Studio");
    Check(Refused("not_found", false), "forgotten already: not_found");
    Call("/api/wifi/saved", HTTP_DELETE);
    Check(Refused("bad_value", false), "no name: bad_value");
    Call("/api/wifi/saved", HTTP_DELETE, "", "ssid=bad%2");
    Check(Refused("bad_value", false), "a name badly escaped: bad_value");
    Reset();
    s.queue_ok = false;
    Call("/api/wifi/saved", HTTP_DELETE, "", "ssid=Home");
    Check(Refused("busy", false), "the service's queue full: busy");
    CallWith("/api/wifi/saved", HTTP_DELETE, "x", [](Request &r) { r.query = "ssid=Home"; });
    Check(Refused("too_large", true), "a DELETE with a body: too_large, closed");
    host_stub::g_task_delay = nullptr;
}

// The key's save: on the save's own task, the key handed on unchanged and never logged; its refusals before the
// service, and the service's own answers.
void TestKey()
{
    Reset();
    g = Gemini{};
    host_stub::g_task_create = RunTask;
    host_stub::g_log_hook = Heard;
    Call("/api/key", HTTP_PUT, "{\"agent\":\"gemini\",\"key\":\"secret-key-0123456789\"}");
    Check(Answered(200) && g.stored == "secret-key-0123456789" && g.saves == 1, "a key: stored as sent, 200");
    Call("/api/key", HTTP_PUT, "{\"agent\":\"openai\",\"key\":\"secret-key-0123456789\"}");
    Check(Refused("bad_value", false), "another agent: bad_value");
    Call("/api/key", HTTP_PUT, "{\"agent\":\"gemini\",\"key\":\"\"}");
    Check(Refused("bad_value", false), "an empty key: bad_value");
    Call("/api/key", HTTP_PUT, "{\"agent\":\"gemini\",\"key\":42}");
    Check(Refused("bad_value", false), "a key that is not a string: bad_value");
    Call("/api/key", HTTP_PUT, "{\"agent\":\"gemini\",\"key\":\"secret key with spaces\"}");
    Check(Refused("bad_shape", false), "a key with a space in it: bad_shape");
    Call("/api/key", HTTP_PUT, "{\"agent\":\"gemini\",\"key\":\"" + std::string(129, 'k') + "\"}");
    Check(Refused("too_long", false), "a key past kApiKeyMax: too_long");
    Check(g.saves == 1, "none of them reached the service");
    Call("/api/key", HTTP_PUT, "{\"agent\":\"gemini\",\"key\":\"  secret-key-trimmed  \"}");
    Check(Answered(200) && g.saves == 2 && g.stored == "  secret-key-trimmed  ",
          "spaces round a key: handed on as sent, for the service to trim");
    g.result = gemini_service::KeyResult::kNotStored;
    Call("/api/key", HTTP_PUT, "{\"agent\":\"gemini\",\"key\":\"secret-key-refused-by-nvs\"}");
    Check(Refused("save_failed", false), "NVS refused: save_failed");
    g.result = gemini_service::KeyResult::kStored;
    s_task_fails = true;
    Call("/api/key", HTTP_PUT, "{\"agent\":\"gemini\",\"key\":\"secret-key-no-task\"}");
    Check(Refused("save_failed", false) && g.saves == 3, "no task for the save: save_failed, nothing saved");
    s_task_fails = false;
    Check(g.on_save_task, "every save ran on the save's own task, never the server's");
    bool quiet = true;
    for (const std::string &line : s_log) {
        quiet = quiet && line.find("secret") == std::string::npos;
    }
    Check(quiet, "no key in the log");
    host_stub::g_log_hook = nullptr;
    host_stub::g_task_create = nullptr;
}

// The key's delete: ?agent=gemini, on the save's own task; none saved is no refusal; NVS's refusal told.
void TestKeyDelete()
{
    Reset();
    g = Gemini{};
    g.key = true;
    host_stub::g_task_create = RunTask;
    Call("/api/key", HTTP_DELETE, "", "agent=gemini");
    Check(Answered(200) && !g.key && g.clears == 1 && g.on_save_task, "deleted on the save's own task: 200");
    Call("/api/key", HTTP_DELETE, "", "agent=gemini");
    Check(Answered(200) && g.clears == 2, "none saved: 200, the state shows none");
    Call("/api/key", HTTP_DELETE);
    Check(Refused("bad_value", false), "no agent: bad_value");
    Call("/api/key", HTTP_DELETE, "", "agent=openai");
    Check(Refused("bad_value", false) && g.clears == 2, "another agent: bad_value, nothing cleared");
    g.clear_ok = false;
    Call("/api/key", HTTP_DELETE, "", "agent=gemini");
    Check(Refused("save_failed", false), "NVS refused: save_failed");
    g.clear_ok = true;
    s_task_fails = true;
    Call("/api/key", HTTP_DELETE, "", "agent=gemini");
    Check(Refused("save_failed", false) && g.clears == 3, "no task for it: save_failed");
    s_task_fails = false;
    host_stub::g_task_create = nullptr;
}

}  // namespace

int main()
{
    TestRoutes();
    TestWriteRefusals();
    TestScan();
    TestJoin();
    TestDisconnect();
    TestForget();
    TestKey();
    TestKeyDelete();
    std::printf("portal_api: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
