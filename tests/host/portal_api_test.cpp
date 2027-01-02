// The setup page's routes (components/web_portal/portal_api.cpp) on the host: the real handlers, registered through
// RegisterApi and called with a fake request — its Host, type, body and query — over stand-ins of wifi_service's
// public calls and of the server's answers (portal_internal.h), so what each write asks of the service and what it
// answers is seen (APP_ARCHITECTURE §10; FOLLOUP_UI_PORT §19, The setup page's server: writes). It checks that every
// route registered is one of web/portal/contract.json's; a write's refusals before its body is read close the
// connection, and after it keep it; the scan's 202 and its refusals, the page's own ask busy while the saved network is
// rejoined; a join's three steps and the password handed on unchanged and never logged; the disconnect's and the
// forget's wait for the service, bounded at half a second; the forget's name decoded from the query; and the Gemini
// key's save and delete run on a task of their own (portal_flash.cpp, real), the key handed on and never logged, with
// their refusals; and the time's zone and moment, over a stand-in of timezone_service, on that same task, the zone
// first, a refusal leaving the zone as it was; and the language, kept on that same task, anything but en or zh_CN
// refused (TestLanguage, over stand_ins/language_choice). Every write but a scan tells its outcome through
// SetWriteHandler, on the server's task, once the route decided it — done, a join started with its count, or failed —
// and a request refused before the route read it tells nothing (TestOutcomes).
// host-sources: components/web_portal/portal_api.cpp components/web_portal/portal_flash.cpp managed_components/espressif__cjson/cJSON/cJSON.c
// Run: bash tests/host/run.sh portal_api

#include <cstdio>
#include <cstring>
#include <ctime>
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
#include "language/language.h"
#include "stand_ins/language_choice.h"
#include "timezone_service.h"
#include "web_portal.h"
#include "wifi_service.h"
#ifdef PORTAL_API_BENCH_TEST
#include <functional>
#include <unistd.h>

#include "../../components/folloup/page_bench.h"
#include "../../components/web_portal/portal_logic.h"
#include "app_hooks.h"
#endif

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

// --- The time service, and who hears the page's time -----------------------------------------------------------------

struct Clock {
    int zone = 0;              // North_America_Eastern
    int zone_writes_ok = 99;   // how many more zone writes NVS takes
    int zone_writes = 0;
    bool clock_ok = true;      // the RTC and NVS take a time set by hand
    int clock_writes = 0;
    std::tm set = {};          // the last time set, as handed on
    bool from_phone = false;   // and whether it went as the phone's clock (SetPhoneDateTime), else by hand
    std::string steps;         // "zone " and "clock " in the order they were asked
    bool on_save_task = true;  // every write ran on the task portal_flash.cpp made
    std::vector<bool> told;    // each time write told that moved the zone or set the clock: whether the zone moved
    bool told_on_server = true;  // and each on the server's task, after the save's task ended
};
Clock c;

// Every write's outcome the handler was told, in order, whether each came on the server's task, and whether its
// answer had already gone when it was told.
std::vector<web_portal::WriteOutcome> s_outcomes;
bool s_outcomes_on_server = true;
std::vector<bool> s_told_after_answer;

void Told(const web_portal::WriteOutcome &outcome)
{
    s_outcomes.push_back(outcome);
    s_outcomes_on_server = s_outcomes_on_server && s_running.empty();
    s_told_after_answer.push_back(s_answer.status != 0 || !s_answer.error.empty());
    if (outcome.write == web_portal::PageWrite::kTime && (outcome.zone_moved || outcome.clock_set)) {
        c.told.push_back(outcome.zone_moved);
        c.told_on_server = c.told_on_server && s_running.empty();
    }
}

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

namespace timezone_service {
// The service's catalogue, in its order (timezone_service.cpp's kZones).
const char *ZoneName(int index)
{
    static const char *const kNames[kZoneCount] = {
        "North_America_Eastern", "North_America_Central", "North_America_Mountain", "North_America_Pacific",
        "North_America_Alaska",  "North_America_Hawaii",  "UTC",                    "UK",
        "Central_Europe",        "Eastern_Europe",        "Japan",                  "China",
        "Australia_Eastern",     "Australia_Central",     "Australia_Western",
    };
    return index >= 0 && index < kZoneCount ? kNames[index] : nullptr;
}
int ZoneIndex() { return c.zone; }
bool SetZone(int index)
{
    ++c.zone_writes;
    c.steps += "zone ";
    c.on_save_task = c.on_save_task && s_running == "portal_save";
    if (index == c.zone) {
        return true;  // already the zone: no write, as the service
    }
    if (c.zone_writes_ok-- <= 0) {
        return false;
    }
    c.zone = index;
    return true;
}
namespace {
bool SetClock(const std::tm &local, bool from_phone)
{
    ++c.clock_writes;
    c.steps += "clock ";
    c.on_save_task = c.on_save_task && s_running == "portal_save";
    c.from_phone = from_phone;
    if (!c.clock_ok) {
        return false;
    }
    c.set = local;
    return true;
}
}  // namespace
bool SetManualDateTime(const std::tm &local) { return SetClock(local, false); }
bool SetPhoneDateTime(const std::tm &local) { return SetClock(local, true); }
}  // namespace timezone_service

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
    Check(Refused("busy", false) && s.delays == 50,
          "a station still joined after half a second, 50 steps: busy, never a success");
    Reset();
    s.settle_after = -1;
    s.ui.connected = false;
    s.ui.joining = true;
    Call("/api/wifi/disconnect", HTTP_POST, "{}");
    Check(Refused("busy", false), "a join still running after half a second: busy");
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
    s.settle_after = -1;  // the erase failed: the service keeps the name saved
    Call("/api/wifi/saved", HTTP_DELETE, "", "ssid=Home");
    Check(Refused("save_failed", false) && s.forgot == "Home" && s.delays == 50,
          "still saved after half a second: save_failed, never a success");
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

// The glass was told these zone moves, in order, each on the server's task.
bool ToldOnServer(const std::vector<bool> &want)
{
    return c.told == want && c.told_on_server;
}

// The time: a zone, a moment set by hand, or both, the zone first, on the save's own task, as Time's Save does; the
// glass told once on the server's task when the clock was set or the zone moved.
void TestTime()
{
    Reset();
    c = Clock{};
    host_stub::g_task_create = RunTask;
    web_portal::SetWriteHandler(Told);
    const auto told = ToldOnServer;

    Call("/api/time", HTTP_PUT, "{\"zone\":\"North_America_Pacific\"}");
    Check(Answered(200) && c.zone == 3 && c.clock_writes == 0 && told({true}),
          "a zone alone: kept, the clock left running, the glass told the zone moved, 200");
    Call("/api/time", HTTP_PUT, "{\"zone\":\"North_America_Pacific\"}");
    Check(Answered(200) && c.zone == 3 && told({true}), "the zone it already is: 200, nothing to tell");

    c.told.clear();
    Call("/api/time", HTTP_PUT, "{\"local\":\"2026-12-20T14:32:07\"}");
    Check(Answered(200) && c.clock_writes == 1 && c.set.tm_year == 126 && c.set.tm_mon == 11 &&
              c.set.tm_mday == 20 && c.set.tm_hour == 14 && c.set.tm_min == 32 && c.set.tm_sec == 7 &&
              c.zone == 3 && !c.from_phone && told({false}),
          "a moment alone, no source: set by hand as the wall time sent, the zone kept, the glass told, 200");
    Call("/api/time", HTTP_PUT, "{\"local\":\"2026-12-20T14:33:08\",\"source\":\"phone\"}");
    Check(Answered(200) && c.clock_writes == 2 && c.from_phone && c.set.tm_sec == 8 && told({false, false}),
          "source phone: the phone's clock, network time left on, the glass told, 200");
    Call("/api/time", HTTP_PUT, "{\"local\":\"2026-12-20T14:34:00\",\"source\":\"hand\"}");
    Check(Answered(200) && c.clock_writes == 3 && !c.from_phone, "source hand: set by hand, 200");

    c = Clock{};
    Call("/api/time", HTTP_PUT, "{\"local\":\"2027-01-02T03:04:05\",\"zone\":\"Japan\"}");
    Check(Answered(200) && c.steps == "zone clock " && c.zone == 10 && c.set.tm_year == 127 && told({true}),
          "both: the zone first, then the moment read in it, told once, 200");
    Check(c.on_save_task, "every write ran on the save's own task, never the server's");

    web_portal::SetWriteHandler(nullptr);
    c = Clock{};
    Call("/api/time", HTTP_PUT, "{\"zone\":\"UK\"}");
    Check(Answered(200) && c.zone == 7, "with no one to tell: kept all the same");
    host_stub::g_task_create = nullptr;
}

// PUT /api/time's refusals: each malformed body refused before the service, and a body over its limit.
void TestTimeRefused()
{
    Reset();
    host_stub::g_task_create = RunTask;
    web_portal::SetWriteHandler(Told);

    c = Clock{};
    const char *refused[] = {
        "{}",
        "{\"agent\":\"gemini\"}",
        "{\"zone\":\"Mars\"}",
        "{\"zone\":3}",
        "{\"zone\":null}",
        "{\"local\":\"2019-12-31T23:59:59\"}",
        "{\"local\":\"2080-01-01T00:00:00\"}",
        "{\"local\":\"2026-02-29T10:00:00\"}",
        "{\"local\":\"2026-12-20T14:32\"}",
        "{\"local\":20261220}",
        "{\"zone\":\"Japan\",\"local\":\"2026-12-20 14:32:00\"}",
        "{\"zone\":\"Atlantis\",\"local\":\"2026-12-20T14:32:00\"}",
        "{\"local\":\"2026-12-20T14:32:00\",\"source\":\"network\"}",
        "{\"local\":\"2026-12-20T14:32:00\",\"source\":1}",
        "{\"local\":\"2026-12-20T14:32:00\",\"source\":null}",
        "{\"zone\":\"Japan\",\"source\":\"phone\"}",
    };
    bool all_bad = true;
    for (const char *body : refused) {
        Call("/api/time", HTTP_PUT, body);
        all_bad = all_bad && Refused("bad_value", false);
    }
    Check(all_bad, "no member, another member only, a zone not listed or not text, a moment out of form, of the "
                   "years or of the calendar, one of two bad, or a source not phone or hand or with no moment: "
                   "bad_value");
    Check(c.zone_writes == 0 && c.clock_writes == 0 && c.told.empty(), "none of them reached the service");
    Call("/api/time", HTTP_PUT, "{\"zone\":\"" + std::string(260, 'z') + "\"}");
    Check(Refused("too_large", true), "a body over the time's 256 bytes: too_large, closed");
    web_portal::SetWriteHandler(nullptr);
    host_stub::g_task_create = nullptr;
}

// PUT /api/time's failed saves: NVS's, the RTC's and a missing task's, which leave the zone as it was or tell the glass
// the one it moved.
void TestTimeFailed()
{
    Reset();
    host_stub::g_task_create = RunTask;
    web_portal::SetWriteHandler(Told);
    const auto told = ToldOnServer;

    c = Clock{};
    c.zone_writes_ok = 0;
    Call("/api/time", HTTP_PUT, "{\"zone\":\"UK\",\"local\":\"2026-12-20T14:32:00\"}");
    Check(Refused("save_failed", false) && c.zone == 0 && c.clock_writes == 0 && c.told.empty(),
          "NVS refused the zone: save_failed, nothing changed, nothing told");
    c = Clock{};
    c.clock_ok = false;
    Call("/api/time", HTTP_PUT, "{\"local\":\"2026-12-20T14:32:00\"}");
    Check(Refused("save_failed", false) && c.told.empty(), "the RTC refused the moment: save_failed, nothing told");
    Call("/api/time", HTTP_PUT, "{\"zone\":\"UK\",\"local\":\"2026-12-20T14:32:00\"}");
    Check(Refused("save_failed", false) && c.zone == 0 && c.steps == "clock zone clock zone " && c.told.empty(),
          "both, the moment refused: the zone put back as it was, save_failed, nothing told");
    c = Clock{};
    c.clock_ok = false;
    c.zone_writes_ok = 1;
    Call("/api/time", HTTP_PUT, "{\"zone\":\"UK\",\"local\":\"2026-12-20T14:32:00\"}");
    Check(Refused("save_failed", false) && c.zone == 7 && told({true}),
          "both, the moment refused and the zone not put back: save_failed, the glass told the zone moved");

    c = Clock{};
    s_task_fails = true;
    Call("/api/time", HTTP_PUT, "{\"zone\":\"UK\"}");
    Check(Refused("save_failed", false) && c.zone_writes == 0 && c.told.empty(),
          "no task for the save: save_failed, nothing written, nothing told");
    s_task_fails = false;

    web_portal::SetWriteHandler(nullptr);
    host_stub::g_task_create = nullptr;
}

// Exactly one outcome was told since `from`: `write`'s, as `result`.
bool ToldOne(size_t from, web_portal::PageWrite write, web_portal::WriteResult result)
{
    return s_outcomes.size() == from + 1 && s_outcomes.back().write == write && s_outcomes.back().result == result;
}

// The outcomes' tests over a fresh Sticky, each heard by Told; OutcomesEnd puts the stand-ins back.
void OutcomesBegin()
{
    Reset();
    g = Gemini{};
    c = Clock{};
    host_stub::g_task_create = RunTask;
    host_stub::g_task_delay = Worker;
    s_outcomes.clear();
    s_told_after_answer.clear();
    s_outcomes_on_server = true;
    web_portal::SetWriteHandler(Told);
}
void OutcomesEnd()
{
    web_portal::SetWriteHandler(nullptr);
    host_stub::g_task_create = nullptr;
    host_stub::g_task_delay = nullptr;
}

// A request the route never read — another Host, too large, not JSON, never sent, no object — tells nothing, and
// neither does a scan.
void TestOutcomesUntold()
{
    OutcomesBegin();
    Call("/api/wifi/scan", HTTP_POST, "{}");
    Call("/api/wifi/scan", HTTP_POST, "{}", "auto=1");
    s.ui.wifi_enabled = false;
    Call("/api/wifi/scan", HTTP_POST, "{}");
    s.ui.wifi_enabled = true;
    Check(s_outcomes.empty(), "a scan, the page's own or the person's, started or refused: never told");

    CallWith("/api/wifi/join", HTTP_POST, "{\"ssid\":\"Studio\"}", [](Request &r) { r.headers["Host"] = "evil.example"; });
    CallWith("/api/wifi/join", HTTP_POST, std::string(1025, ' '), [](Request &) {});
    CallWith("/api/key", HTTP_PUT, "{}", [](Request &r) { r.headers["Content-Type"] = "text/plain"; });
    CallWith("/api/time", HTTP_PUT, "{\"zone\":\"UK\"}", [](Request &r) { r.recv_fails = true; });
    Call("/api/wifi/disconnect", HTTP_POST, "[1]");
    Check(s_outcomes.empty() && c.zone_writes == 0, "a request the route never read: nothing told");
    OutcomesEnd();
}

// Wi-Fi's writes: a join started is told with the service's count once its 202 has gone; a disconnect only once the
// station has left, and a forget only once the network is no longer saved; every refusal is a failure.
void TestOutcomesWifi()
{
    using web_portal::PageWrite;
    using web_portal::WriteResult;
    OutcomesBegin();
    size_t n = s_outcomes.size();
    s.ui.join_generation = 6;
    Call("/api/wifi/join", HTTP_POST, "{\"ssid\":\"Studio\",\"password\":\"hunter22\"}");
    Check(Answered(202) && ToldOne(n, PageWrite::kJoin, WriteResult::kStarted) &&
              s_outcomes.back().join_generation == 6,
          "a join started: told as started, with the service's count for it, and no outcome yet");
    Check(s_told_after_answer.back(), "and told after its 202 went, so the display's lock never holds the reply");
    n = s_outcomes.size();
    s.ui.joining = true;
    Call("/api/wifi/join", HTTP_POST, "{\"ssid\":\"Studio\",\"password\":\"hunter22\"}");
    s.ui.joining = false;
    Check(Refused("busy", false) && ToldOne(n, PageWrite::kJoin, WriteResult::kFailed), "a join refused busy: failed");
    Check(!s_told_after_answer.back(), "a refusal is told before its answer");
    n = s_outcomes.size();
    Call("/api/wifi/join", HTTP_POST, "{\"ssid\":\"Nowhere\"}");
    Check(ToldOne(n, PageWrite::kJoin, WriteResult::kFailed), "a join to a network neither saved nor heard: failed");

    n = s_outcomes.size();
    Call("/api/wifi/disconnect", HTTP_POST, "{}");
    Check(Answered(200) && ToldOne(n, PageWrite::kDisconnect, WriteResult::kDone) && !s_told_after_answer.back(),
          "a disconnect: done, told before its answer");
    n = s_outcomes.size();
    Call("/api/wifi/disconnect", HTTP_POST, "{}");
    Check(Refused("not_found", false) && ToldOne(n, PageWrite::kDisconnect, WriteResult::kFailed),
          "a disconnect with nothing joined: failed");
    Reset();
    s.settle_after = -1;
    n = s_outcomes.size();
    Call("/api/wifi/disconnect", HTTP_POST, "{}");
    Check(ToldOne(n, PageWrite::kDisconnect, WriteResult::kFailed), "a station still joined at the wait's end: failed");

    Reset();
    n = s_outcomes.size();
    Call("/api/wifi/saved", HTTP_DELETE, "", "ssid=Home");
    Check(Answered(200) && ToldOne(n, PageWrite::kForget, WriteResult::kDone), "a forget: done");
    n = s_outcomes.size();
    Call("/api/wifi/saved", HTTP_DELETE, "", "ssid=Elsewhere");
    Check(ToldOne(n, PageWrite::kForget, WriteResult::kFailed), "a forget of a network not saved: failed");
    Reset();
    s.settle_after = -1;
    n = s_outcomes.size();
    Call("/api/wifi/saved", HTTP_DELETE, "", "ssid=Home");
    Check(ToldOne(n, PageWrite::kForget, WriteResult::kFailed), "a network still saved at the wait's end: failed");
    OutcomesEnd();
}

// The key's and the time's writes: done when stored, erased or kept, failed for any refusal; the time's tells what
// moved. Each on the server's task, never the save's.
void TestOutcomesKeyAndTime()
{
    using web_portal::PageWrite;
    using web_portal::WriteResult;
    OutcomesBegin();
    size_t n = s_outcomes.size();
    Call("/api/key", HTTP_PUT, "{\"agent\":\"gemini\",\"key\":\"AIzaKey\"}");
    Check(Answered(200) && ToldOne(n, PageWrite::kKeySave, WriteResult::kDone), "a key stored: done");
    n = s_outcomes.size();
    g.result = gemini_service::KeyResult::kNotStored;
    Call("/api/key", HTTP_PUT, "{\"agent\":\"gemini\",\"key\":\"AIzaKey\"}");
    g.result = gemini_service::KeyResult::kStored;
    Check(ToldOne(n, PageWrite::kKeySave, WriteResult::kFailed), "a key NVS refused: failed");
    n = s_outcomes.size();
    Call("/api/key", HTTP_PUT, "{\"agent\":\"gemini\",\"key\":\"has space\"}");
    Check(ToldOne(n, PageWrite::kKeySave, WriteResult::kFailed), "a key no key could be: failed");
    n = s_outcomes.size();
    Call("/api/key", HTTP_DELETE, "", "agent=gemini");
    Check(Answered(200) && ToldOne(n, PageWrite::kKeyDelete, WriteResult::kDone), "a key erased: done");

    n = s_outcomes.size();
    Call("/api/time", HTTP_PUT, "{\"zone\":\"UK\"}");
    Check(ToldOne(n, PageWrite::kTime, WriteResult::kDone) && s_outcomes.back().zone_moved &&
              !s_outcomes.back().clock_set,
          "a zone moved: done, the zone moved and no clock set");
    n = s_outcomes.size();
    Call("/api/time", HTTP_PUT, "{\"zone\":\"UK\"}");
    Check(ToldOne(n, PageWrite::kTime, WriteResult::kDone) && !s_outcomes.back().zone_moved,
          "the zone it already is: done, nothing moved");
    n = s_outcomes.size();
    Call("/api/time", HTTP_PUT, "{\"local\":\"2026-12-20T14:32:07\"}");
    Check(ToldOne(n, PageWrite::kTime, WriteResult::kDone) && s_outcomes.back().clock_set,
          "a moment: done, the clock set");
    n = s_outcomes.size();
    Call("/api/time", HTTP_PUT, "{\"zone\":\"Mars\"}");
    Check(ToldOne(n, PageWrite::kTime, WriteResult::kFailed) && !s_outcomes.back().zone_moved,
          "a zone not listed: failed, nothing moved");
    Check(s_outcomes_on_server, "each told on the server's task, never the save's");
    OutcomesEnd();
}

// The language: "en" or "zh_CN" kept, on the save's own task as the flash write needs, told once on the server's task
// before the answer; anything else bad_value and nothing kept; a refused NVS write, or no task for it, save_failed.
void TestLanguage()
{
    using web_portal::PageWrite;
    using web_portal::WriteResult;
    OutcomesBegin();
    language::Choose(language::Language::kEnglish);
    size_t n = s_outcomes.size();
    Call("/api/language", HTTP_PUT, "{\"language\":\"zh_CN\"}");
    Check(Answered(200) && language::Chosen() == language::Language::kChinese &&
              ToldOne(n, PageWrite::kLanguage, WriteResult::kDone) && !s_told_after_answer.back() &&
              s_outcomes_on_server,
          "zh_CN: kept, 200, told as done on the server's task before the answer");
    n = s_outcomes.size();
    Call("/api/language", HTTP_PUT, "{\"language\":\"en\"}");
    Check(Answered(200) && language::Chosen() == language::Language::kEnglish &&
              ToldOne(n, PageWrite::kLanguage, WriteResult::kDone),
          "en: kept, 200, told as done");

    bool refused = true;
    for (const char *body : {"{}", "{\"language\":\"zh\"}", "{\"language\":\"zh-Hans\"}", "{\"language\":\"fr\"}",
                             "{\"language\":3}", "{\"language\":null}"}) {
        n = s_outcomes.size();
        Call("/api/language", HTTP_PUT, body);
        refused = refused && Refused("bad_value", false) && ToldOne(n, PageWrite::kLanguage, WriteResult::kFailed);
    }
    Check(refused && language::Chosen() == language::Language::kEnglish,
          "none of a language the Sticky speaks: bad_value, told as failed, the language left as it was");

    n = s_outcomes.size();
    CallWith("/api/language", HTTP_PUT, std::string(65, ' '), [](Request &) {});
    Check(Refused("too_large", true) && s_outcomes.size() == n, "a body over 64 bytes: too_large, closed, not told");

    host_language::refuse = true;
    Call("/api/language", HTTP_PUT, "{\"language\":\"zh_CN\"}");
    host_language::refuse = false;
    Check(Refused("save_failed", false) && language::Chosen() == language::Language::kEnglish &&
              ToldOne(n, PageWrite::kLanguage, WriteResult::kFailed),
          "NVS refused: save_failed, told as failed, the language left as it was");

    s_task_fails = true;
    Call("/api/language", HTTP_PUT, "{\"language\":\"zh_CN\"}");
    s_task_fails = false;
    Check(Refused("save_failed", false) && language::Chosen() == language::Language::kEnglish,
          "no task for the save: save_failed, and nothing kept from the server's task");
    OutcomesEnd();
}

// Every write but a scan tells the Sticky its outcome once the route decided it, on the server's task: done, a join
// started with the service's count, or failed for any refusal the route made (FOLLOUP_UI_PORT §19, The setup page's
// cue).
void TestOutcomes()
{
    TestOutcomesUntold();
    TestOutcomesWifi();
    TestOutcomesKeyAndTime();
}

#ifdef PORTAL_API_BENCH_TEST
// --- The bench build's time write and its word ------------------------------------------------------------------------

// What one write did, through the route or the bench's way in: its answer, what it told, and what the clock took.
struct Effect {
    uint16_t status = 0;
    std::string refusal;
    std::vector<web_portal::WriteOutcome> told;
    Clock clock;
};
bool Same(const Effect &a, const Effect &b)
{
    bool same = a.status == b.status && a.refusal == b.refusal && a.told.size() == b.told.size() &&
                a.clock.zone == b.clock.zone && a.clock.steps == b.clock.steps &&
                a.clock.from_phone == b.clock.from_phone && a.clock.clock_writes == b.clock.clock_writes &&
                a.clock.on_save_task == b.clock.on_save_task && a.clock.set.tm_year == b.clock.set.tm_year &&
                a.clock.set.tm_mon == b.clock.set.tm_mon && a.clock.set.tm_mday == b.clock.set.tm_mday &&
                a.clock.set.tm_hour == b.clock.set.tm_hour && a.clock.set.tm_min == b.clock.set.tm_min &&
                a.clock.set.tm_sec == b.clock.set.tm_sec;
    for (size_t i = 0; same && i < a.told.size(); ++i) {
        same = a.told[i].write == b.told[i].write && a.told[i].result == b.told[i].result &&
               a.told[i].zone_moved == b.told[i].zone_moved && a.told[i].clock_set == b.told[i].clock_set;
    }
    return same;
}

// The clock and the outcomes as `start` leaves them, then `write` run.
template <typename Write>
Effect Run(const Clock &start, Write write)
{
    c = start;
    s_outcomes.clear();
    Effect e;
    write(e);
    e.told = s_outcomes;
    e.clock = c;
    return e;
}
Effect ByRoute(const Clock &start, const std::string &body)
{
    return Run(start, [&body](Effect &e) {
        Call("/api/time", HTTP_PUT, body);
        e.status = s_answer.error.empty() ? s_answer.status : web_portal::StatusOf(s_answer.error.c_str());
        e.refusal = s_answer.error;
    });
}
Effect ByBench(const Clock &start, const std::string &body)
{
    return Run(start, [&body](Effect &e) {
        const web_portal::BenchAnswer answer = web_portal::BenchTimeWrite(body.c_str());
        e.status = answer.status;
        e.refusal = answer.refusal != nullptr ? answer.refusal : "";
    });
}

// Every body, the route's and the bench's way in run from the same clock: answered, saved and told the same.
void TestBenchTimeSameAsRoute()
{
    Clock refusing_zone;
    refusing_zone.zone_writes_ok = 0;
    Clock refusing_clock;
    refusing_clock.clock_ok = false;
    Clock half;
    half.clock_ok = false;
    half.zone_writes_ok = 1;
    const struct {
        const char *body;
        Clock start;
    } cases[] = {
        {"{\"zone\":\"Japan\"}", Clock{}},
        {"{\"zone\":\"North_America_Eastern\"}", Clock{}},
        {"{\"local\":\"2026-12-20T14:32:07\",\"source\":\"phone\"}", Clock{}},
        {"{\"local\":\"2026-12-20T14:32:07\",\"source\":\"hand\"}", Clock{}},
        {"{\"local\":\"2026-12-20T14:32:07\"}", Clock{}},
        {"{\"zone\":\"UK\",\"local\":\"2027-01-02T03:04:05\",\"source\":\"phone\"}", Clock{}},
        {"{}", Clock{}},
        {"{\"zone\":\"Mars\"}", Clock{}},
        {"{\"local\":\"bad\",\"source\":\"phone\"}", Clock{}},
        {"{\"local\":\"2026-02-29T10:00:00\",\"source\":\"hand\"}", Clock{}},
        {"{\"local\":\"2026-12-20T14:32:00\",\"source\":\"network\"}", Clock{}},
        {"[1]", Clock{}},
        {"{\"zone\":", Clock{}},
        {"{\"a\":{\"b\":{\"c\":{\"d\":{}}}}}", Clock{}},
        {"{\"zone\":\"UK\",\"local\":\"2026-12-20T14:32:00\"}", refusing_zone},
        {"{\"local\":\"2026-12-20T14:32:00\"}", refusing_clock},
        {"{\"zone\":\"UK\",\"local\":\"2026-12-20T14:32:00\"}", half},
    };
    bool all_same = true;
    for (const auto &k : cases) {
        const Effect route = ByRoute(k.start, k.body);
        const Effect bench = ByBench(k.start, k.body);
        if (!Same(route, bench)) {
            all_same = false;
            std::printf("      differs: %s (route %u %s, bench %u %s)\n", k.body, route.status, route.refusal.c_str(),
                        bench.status, bench.refusal.c_str());
        }
    }
    Check(all_same, "every body: answered, saved and told as PUT /api/time answers, saves and tells it");
}

// The bench's way in by itself: the size cap, a body no object, both writes in order, the task it tells on, no save
// task, and no one to tell.
void TestBenchTimeAnswers()
{
    const std::string over = "{\"zone\":\"" + std::string(260, 'z') + "\"}";
    Effect e = ByBench(Clock{}, over);
    Check(e.status == 413 && e.refusal == "too_large" && e.told.empty() && e.clock.zone_writes == 0,
          "a body over the time's 256 bytes: 413 too_large, nothing written or told, as the route's");
    e = ByBench(Clock{}, "[1]");
    Check(e.status == 400 && e.refusal == "bad_value" && e.told.empty(), "a body no object: bad_value, never told");
    e = ByBench(Clock{}, "{\"zone\":\"Japan\",\"local\":\"2027-01-02T03:04:05\",\"source\":\"hand\"}");
    Check(e.status == 200 && e.refusal.empty() && e.clock.steps == "zone clock " && e.clock.on_save_task &&
              e.told.size() == 1 && e.told[0].zone_moved && e.told[0].clock_set,
          "both: the zone first, then the moment, each on portal_save, told once");
    Check(s_outcomes_on_server, "every outcome told on the caller's task, never portal_save's");
    s_task_fails = true;
    e = ByBench(Clock{}, "{\"zone\":\"UK\"}");
    s_task_fails = false;
    Check(e.status == 500 && e.refusal == "save_failed" && e.clock.zone_writes == 0 && e.told.size() == 1 &&
              e.told[0].result == web_portal::WriteResult::kFailed,
          "no task for the save: 500 save_failed, nothing written, told as failed");
    web_portal::SetWriteHandler(nullptr);
    e = ByBench(Clock{}, "{\"zone\":\"UK\"}");
    Check(e.status == 200 && e.clock.zone == 7, "with no one to tell: kept all the same");
}

// BenchTimeWrite is PUT /api/time with the HTTP hop skipped: every body the route reads answers, saves and tells the
// same from the same clock, on portal_save, told on its caller's task. One OutcomesBegin spans both parts, so the
// check of the caller's task covers every case's outcome.
void TestBenchTime()
{
    OutcomesBegin();
    TestBenchTimeSameAsRoute();
    TestBenchTimeAnswers();
    OutcomesEnd();
}

// Runs `what` and returns what it printed to stdout.
std::string Capture(const std::function<void()> &what)
{
    std::fflush(stdout);
    char path[] = "/tmp/portal_api_bench_test_XXXXXX";
    const int fd = mkstemp(path);
    const int saved = dup(STDOUT_FILENO);
    dup2(fd, STDOUT_FILENO);
    what();
    std::fflush(stdout);
    dup2(saved, STDOUT_FILENO);
    close(saved);
    std::string out;
    char buf[1024];
    lseek(fd, 0, SEEK_SET);
    for (ssize_t n; (n = read(fd, buf, sizeof buf)) > 0;) {
        out.append(buf, static_cast<size_t>(n));
    }
    close(fd);
    unlink(path);
    return out;
}
std::string Word(const char *line)
{
    return Capture([line] { app_hooks::RunConsoleWord(line); });
}

void InstallPageWord()
{
    static bool installed = false;
    if (!installed) {
        folloup::page_bench::Install();
        app_hooks::Seal();
        installed = true;
    }
}

// `page …`: each write it takes is the page's body run through the route's work, answered in one line.
void TestPageWord()
{
    InstallPageWord();
    OutcomesBegin();
    using web_portal::PageWrite;
    using web_portal::WriteResult;

    Check(Word("page zone 3") == "@page 200\n" && c.zone == 3 && c.clock_writes == 0 &&
              ToldOne(0, PageWrite::kTime, WriteResult::kDone) && s_outcomes.back().zone_moved,
          "page zone 3: North_America_Pacific kept, the clock left running, told the zone moved, @page 200");
    Check(Word("page time phone 2026-12-20T14:32:07") == "@page 200\n" && c.from_phone && c.set.tm_year == 126 &&
              c.set.tm_mon == 11 && c.set.tm_mday == 20 && c.set.tm_hour == 14 && c.set.tm_min == 32 &&
              c.set.tm_sec == 7 && s_outcomes.back().clock_set,
          "page time phone: Sync time's write, the phone's clock with its seconds, network time left on");
    Check(Word("page time hand 2026-12-20T14:33:08") == "@page 200\n" && !c.from_phone && c.set.tm_sec == 8,
          "page time hand: Set by hand's write, a time set by hand");
    c = Clock{};
    Check(Word("page zone 10 time phone 2027-01-02T03:04:05") == "@page 200\n" && c.steps == "zone clock " &&
              c.zone == 10 && c.from_phone && c.set.tm_year == 127 && c.on_save_task,
          "page zone 10 time phone: one write, the zone first, then the moment, on portal_save");
    Check(Word("page  zone   7 ") == "@page 200\n" && c.zone == 7, "spaces between the words are one");

    size_t n = s_outcomes.size();
    c = Clock{};
    Check(Word("page time bad") == "@page 400 bad_value\n" && c.zone_writes == 0 && c.clock_writes == 0 &&
              ToldOne(n, PageWrite::kTime, WriteResult::kFailed),
          "page time bad: the route refuses it, 400 bad_value, nothing written, told as failed for the error cue");
    n = s_outcomes.size();
    Check(Word("page time hand 2026-02-30T10:00:00") == "@page 400 bad_value\n" && c.clock_writes == 0 &&
              ToldOne(n, PageWrite::kTime, WriteResult::kFailed),
          "a moment not in the calendar: the route judges it, 400 bad_value, told as failed");
    n = s_outcomes.size();
    Check(Word("page time phone 2026-12-20T14:32") == "@page 400 bad_value\n" &&
              ToldOne(n, PageWrite::kTime, WriteResult::kFailed),
          "a moment out of the page's form: the route judges it, 400 bad_value");
    c.clock_ok = false;
    n = s_outcomes.size();
    Check(Word("page time hand 2026-12-20T14:32:00") == "@page 500 save_failed\n" &&
              ToldOne(n, PageWrite::kTime, WriteResult::kFailed),
          "the RTC refused the moment: 500 save_failed, told as failed");
    c.clock_ok = true;
    Check(s_outcomes_on_server, "every outcome told on the console's task, never portal_save's");
    Check(s.scans == 0 && s.joined_ssid.empty() && s.saved_joins == 0 && s.disconnects == 0 && s.forgot.empty() &&
              g.saves == 0 && g.clears == 0,
          "never a scan, a join, a disconnect, a forget or a key write");
    OutcomesEnd();
}

// `page …` lines it cannot read: refused in one line, nothing written, nothing told; and no word for the network's or
// the key's writes.
void TestPageWordRefused()
{
    InstallPageWord();
    OutcomesBegin();
    const char *refused[] = {
        "page",
        "page zone",
        "page zone 15",
        "page zone 99",
        "page zone 007",
        "page zone -1",
        "page zone x",
        "page zone 3 time bad",
        "page zone 3 time",
        "page zone 3 time phone",
        "page zone 3 hand 2026-12-20T14:32:07",
        "page zone 3 time phone 2026-12-20T14:32:07 extra",
        "page time",
        "page time phone",
        "page time now 2026-12-20T14:32:07",
        "page time phone 2026-12-20T14:32:07 extra",
        "page time phone 2026-12-20\"T14:32:07",
        "page time phone 2026-12-20T14:32:07\\",
        "page time phone 2026-12-20T14:32:07,\"zone\":\"UK\"",
        "page time bad extra",
        "page time phone 2026-12-20T14:32:07-2026-12-20T14:32:07-2026",
        "page join Home",
        "page disconnect",
        "page forget Home",
        "page scan",
        "page key AIzaKey",
        "page key",
        "page wifi join Home hunter22",
        "page zone 1 time phone a b c d",
    };
    bool all_refused = true;
    for (const char *line : refused) {
        const std::string out = Word(line);
        const bool one_line = !out.empty() && out.find('\n') == out.size() - 1;
        if (out.rfind("@page error ", 0) != 0 || !one_line || out.find("(try: ") == std::string::npos) {
            all_refused = false;
            std::printf("      not refused: \"%s\" -> %s", line, out.c_str());
        }
    }
    Check(all_refused, "each line it cannot read: one line, @page error <why> (try: …)");
    Check(s_outcomes.empty() && c.zone_writes == 0 && c.clock_writes == 0,
          "none of them reached the route's work or the clock, and nothing was told");
    Check(s.scans == 0 && s.joined_ssid.empty() && s.saved_joins == 0 && s.disconnects == 0 && s.forgot.empty() &&
              g.saves == 0 && g.clears == 0,
          "no word reaches Wi-Fi's writes or the key's");
    OutcomesEnd();
}
#endif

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
    TestTime();
    TestTimeRefused();
    TestTimeFailed();
    TestOutcomes();
    TestLanguage();
#ifdef PORTAL_API_BENCH_TEST
    TestBenchTime();
    TestPageWord();
    TestPageWordRefused();
    std::printf("portal_api_bench: %d checks, %d failed\n", checks, failures);
#else
    std::printf("portal_api: %d checks, %d failed\n", checks, failures);
#endif
    return failures == 0 ? 0 : 1;
}
