// The setup page's state (components/web_portal/portal_state.cpp) on the host, built from stand-ins of the three
// services it reads — wifi_service, gemini_service and timezone_service — and held against web/portal/contract.json's
// "state" shape: every key the contract names, of its type, a value the page branches on from its $enum, and no key the
// contract does not name, so nothing more — a secret least of all — reaches the page (APP_ARCHITECTURE §10). It checks
// the Wi-Fi a joined, a joining, an idle and a radio-off Sticky shows; the network joined listed in nearby with the
// link's bars whether or not the scan found it, each name once, hidden ones left out, and the list bounded; a join's
// failure in the contract's words, and the saved network rejected only when its own password was refused; the Gemini
// key as saved or not and nothing else; the language chosen, by its code; the clock in the page's form, and the zones
// by timezone_service's names alone, each named by the page (web/portal/src/words.ts) with the word the glass's Time
// dropdown gives it (read from the folloup feature's model.cpp), and the years of the glass's Year roller; and memory
// running out at any allocation gives no state, so the page is told the contract's error.
// host-sources: components/web_portal/portal_state.cpp managed_components/espressif__cjson/cJSON/cJSON.c
// Run: bash tests/host/run.sh portal_state

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "../../components/folloup/time_rules.h"
#include "../../components/web_portal/portal_state.h"
#include "cJSON.h"
#include "gemini_service.h"
#include "language/language.h"
#include "timezone_service.h"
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

std::string ReadFile(const char *path)
{
    std::ifstream f(path);
    std::stringstream all;
    all << f.rdbuf();
    return all.str();
}

// Every quoted string between `marker` and the next "};" of the file at `path`, in order.
std::vector<std::string> QuotedAfter(const char *path, const char *marker)
{
    const std::string text = ReadFile(path);
    std::vector<std::string> out;
    const size_t at = text.find(marker);
    if (at == std::string::npos) {
        return out;
    }
    const size_t end = text.find("};", at);
    for (size_t open = text.find('"', at); open != std::string::npos && open < end;) {
        const size_t close = text.find('"', open + 1);
        out.push_back(text.substr(open + 1, close - open - 1));
        open = text.find('"', close + 1);
    }
    return out;
}

// The key the page's zone table (web/portal/src/words.ts) gives `name`; "" when it gives none.
std::string PageZoneKey(const std::string &words, const std::string &name)
{
    const size_t table = words.find("const ZONES");
    const size_t at = words.find("\n  " + name + ": \"", table);
    if (table == std::string::npos || at == std::string::npos || at > words.find('}', table)) {
        return "";
    }
    const size_t open = words.find('"', at);
    return words.substr(open + 1, words.find('"', open + 1) - open - 1);
}

// A key of strings.json as the glass's code names it: "zone.au_east" is tr::kZoneAuEast (language/generate.py).
std::string GlassName(const std::string &key)
{
    std::string out = "tr::k";
    bool upper = true;
    for (const char ch : key) {
        if (ch == '.' || ch == '_') {
            upper = true;
            continue;
        }
        out += upper ? static_cast<char>(std::toupper(static_cast<unsigned char>(ch))) : ch;
        upper = false;
    }
    return out;
}

// The words of Time's dropdown on the glass, in its order, as its code names them.
std::vector<std::string> GlassZones()
{
    const std::string text = ReadFile("components/folloup/model.cpp");
    std::vector<std::string> out;
    const size_t at = text.find("kZones[kTimeZoneCount] = {");
    if (at == std::string::npos) {
        return out;
    }
    const size_t end = text.find("};", at);
    for (size_t name = text.find("&tr::", at); name < end; name = text.find("&tr::", name + 1)) {  // npos ends it too
        out.push_back(text.substr(name + 1, text.find_first_of(",\n }", name) - name - 1));
    }
    return out;
}

// --- The services' stand-ins -------------------------------------------------------------------------------------------

struct World {
    ws::UiState ui;
    ws::ScanSnapshot scan;
    bool key = true;
    gemini_service::RuntimeSnapshot gemini;  // the check's facts; the key saved is `key`
    bool clock_set = true;
    std::tm local = {};
    int zone = 3;
    std::vector<std::string> zone_names;  // timezone_service's catalogue, read from its source
};
World s;

ws::ScannedNetwork Net(const char *ssid, int rssi, bool secure = true)
{
    return ws::ScannedNetwork{ssid, rssi, secure ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN};
}

// Joined to Home at -55 dBm, Home saved, a scan done that heard Home twice, Studio, an open Cafe and a hidden network;
// a key saved; the clock set to Sunday 20 December 2026, 14:32:05, in the Pacific zone.
void Reset()
{
    s.ui = {};
    s.ui.wifi_enabled = true;
    s.ui.connected = true;
    s.ui.ssid = "Home";
    s.ui.saved_ssid = "Home";
    s.ui.has_saved_credentials = true;
    s.ui.ip_address = "10.0.0.7";
    s.ui.rssi = -55;
    s.scan = {};
    s.scan.state = ws::ScanState::kComplete;
    s.scan.networks = {Net("Home", -48), Net("Studio", -65), Net("Cafe", -72, false), Net("Home", -80), Net("", -40)};
    s.key = true;
    s.gemini = {};
    s.gemini.authenticated = true;
    s.clock_set = true;
    s.local = {};
    s.local.tm_year = 2026 - 1900;
    s.local.tm_mon = 11;
    s.local.tm_mday = 20;
    s.local.tm_hour = 14;
    s.local.tm_min = 32;
    s.local.tm_sec = 5;
    s.local.tm_wday = 0;
    s.zone = 3;
}

}  // namespace

namespace wifi_service {
UiState GetUiState() { return s.ui; }
ScanSnapshot GetScanSnapshot() { return s.scan; }
}  // namespace wifi_service

namespace gemini_service {
bool HasApiKey() { return s.key; }
Snapshot GetSnapshot()
{
    Snapshot snapshot;
    snapshot.settings.configured = s.key;
    snapshot.runtime = s.gemini;
    return snapshot;
}
}  // namespace gemini_service

namespace timezone_service {
bool ReadLocalTime(std::tm *out)
{
    if (s.clock_set) {
        *out = s.local;
    }
    return s.clock_set;
}
int ZoneIndex() { return s.zone; }
const char *ZoneName(int index)
{
    return index >= 0 && index < static_cast<int>(s.zone_names.size()) ? s.zone_names[index].c_str() : nullptr;
}
}  // namespace timezone_service

namespace {

// --- The contract's shape ------------------------------------------------------------------------------------------

cJSON *ContractState()
{
    static cJSON *root = nullptr;
    if (root == nullptr) {
        root = cJSON_Parse(ReadFile("web/portal/contract.json").c_str());
    }
    return cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(root, "shapes"), "state");
}

bool Shaped(const cJSON *want, const cJSON *got, const std::string &path, std::string *why);

// An object's shape: every key of `want`, each of its shape, and no other.
bool ObjectShaped(const cJSON *want, const cJSON *got, const std::string &path, std::string *why)
{
    const cJSON *item = nullptr;
    cJSON_ArrayForEach(item, want)
    {
        const cJSON *mine = cJSON_GetObjectItemCaseSensitive(got, item->string);
        if (mine == nullptr) {
            *why = path + "." + item->string + ": missing";
            return false;
        }
        if (!Shaped(item, mine, path + "." + item->string, why)) {
            return false;
        }
    }
    cJSON_ArrayForEach(item, got)
    {
        if (cJSON_GetObjectItemCaseSensitive(want, item->string) == nullptr) {
            *why = path + "." + item->string + ": a key the contract does not name";
            return false;
        }
    }
    return true;
}

// Whether `got` has `want`'s shape: an object with every key of `want` and no other, each of its shape; an array whose
// every element has the shape of `want`'s first; a string from an $enum; a null in the contract, a string or null (a
// text not always there); any other value, the same type. The first difference is written to `why`.
bool Shaped(const cJSON *want, const cJSON *got, const std::string &path, std::string *why)
{
    const cJSON *values = cJSON_IsObject(want) ? cJSON_GetObjectItemCaseSensitive(want, "$enum") : nullptr;
    if (values != nullptr) {
        const cJSON *v = nullptr;
        cJSON_ArrayForEach(v, values)
        {
            if (cJSON_IsString(got) && std::strcmp(v->valuestring, got->valuestring) == 0) {
                return true;
            }
        }
        *why = path + ": not one of the contract's values";
        return false;
    }
    if (cJSON_IsNull(want)) {
        if (cJSON_IsNull(got) || cJSON_IsString(got)) {
            return true;
        }
        *why = path + ": neither a string nor null";
        return false;
    }
    // The moment is null while the clock is not set: the contract's example shows it set, and the page's own type
    // takes either (web/portal/src/api.ts, `local: string | null`).
    if (path == "state.time.local" && cJSON_IsNull(got)) {
        return true;
    }
    if ((want->type & 0xFF) != (got->type & 0xFF) && !(cJSON_IsBool(want) && cJSON_IsBool(got))) {
        *why = path + ": of another type";
        return false;
    }
    if (cJSON_IsObject(want)) {
        return ObjectShaped(want, got, path, why);
    }
    if (cJSON_IsArray(want) && cJSON_GetArraySize(want) > 0) {
        int i = 0;
        const cJSON *item = nullptr;
        cJSON_ArrayForEach(item, got)
        {
            if (!Shaped(cJSON_GetArrayItem(want, 0), item, path + "[" + std::to_string(i++) + "]", why)) {
                return false;
            }
        }
    }
    return true;
}

// The state built now, checked against the contract's shape under `when`. The caller frees it.
cJSON *Built(const char *when)
{
    cJSON *state = web_portal::BuildState();
    std::string why;
    Check(state != nullptr && Shaped(ContractState(), state, "state", &why),
          std::string(when) + ": the state has the contract's shape" + (why.empty() ? "" : " — " + why));
    return state;
}

const cJSON *At(const cJSON *obj, const char *a, const char *b = nullptr)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(obj, a);
    return b != nullptr ? cJSON_GetObjectItemCaseSensitive(item, b) : item;
}

std::string Text(const cJSON *item)
{
    return cJSON_IsString(item) ? item->valuestring : cJSON_IsNull(item) ? "null" : "?";
}

int Number(const cJSON *item)
{
    return cJSON_IsNumber(item) ? item->valueint : -999;
}

// The nearby list as "ssid:signal:secure" words.
std::vector<std::string> Nearby(const cJSON *state)
{
    std::vector<std::string> out;
    const cJSON *one = nullptr;
    cJSON_ArrayForEach(one, At(state, "wifi", "nearby"))
    {
        out.push_back(Text(At(one, "ssid")) + ":" + std::to_string(Number(At(one, "signal"))) + ":" +
                      (cJSON_IsTrue(At(one, "secure")) ? "s" : "o"));
    }
    return out;
}

// --- The tests ---------------------------------------------------------------------------------------------------------

void TestContractRead()
{
    Check(ContractState() != nullptr && cJSON_IsObject(ContractState()), "the contract's state shape is read");
}

// Joined to the saved network: the contract's every key, the link's bars, each name once, the clock, the key.
void TestJoined()
{
    Reset();
    cJSON *state = Built("joined");
    Check(Number(At(state, "api")) == web_portal::kApiVersion && web_portal::kApiVersion == 2, "the API's version, 2");
    Check(Text(At(state, "language")) == "en", "the language chosen, English at first, by its code");
    const cJSON *wifi = At(state, "wifi");
    Check(Text(At(wifi, "state")) == "connected" && Text(At(wifi, "ssid")) == "Home", "joined to Home");
    Check(Text(At(wifi, "failure")) == "none", "no failure of a join the page started");
    Check(cJSON_IsFalse(At(wifi, "scanning")) && cJSON_IsTrue(At(wifi, "scanned")), "a scan done, none running");
    const cJSON *saved = cJSON_GetArrayItem(At(wifi, "saved"), 0);
    Check(cJSON_GetArraySize(At(wifi, "saved")) == 1 && Text(At(saved, "ssid")) == "Home", "the one saved network");
    Check(cJSON_IsTrue(At(saved, "connected")) && Text(At(saved, "ip")) == "10.0.0.7" &&
              Number(At(saved, "signal")) == 2 && cJSON_IsTrue(At(saved, "in_range")) &&
              cJSON_IsTrue(At(saved, "secure")) && cJSON_IsFalse(At(saved, "rejected")),
          "it is joined, with its address and the link's own bars at -55 dBm, not the scan's");
    Check(Nearby(state) == std::vector<std::string>{"Home:2:s", "Studio:1:s", "Cafe:0:o"},
          "nearby: each name once at its strongest, the joined one with the link's bars, the hidden one left out");

    const cJSON *time = At(state, "time");
    Check(cJSON_IsTrue(At(time, "known")) && Text(At(time, "local")) == "2026-12-20T14:32:05" &&
              Number(At(time, "weekday")) == 0,
          "the clock in the page's form, and its weekday");
    Check(Text(At(time, "zone")) == "North_America_Pacific", "the zone by its catalogue name");
    Check(Number(At(time, "earliest_year")) == folloup::time_rules::kFirstYear &&
              Number(At(time, "latest_year")) == folloup::time_rules::kLastYear,
          "the years are the glass's Year roller's");
    Check(cJSON_IsTrue(At(At(state, "agents"), "keys", "gemini")), "a key saved: true, and nothing of it");
    Check(Text(At(At(state, "agents"), "checks", "gemini")) == "accepted", "Google accepted it: accepted");
    cJSON_Delete(state);
}

// Google's answer to the key, each value from the service's snapshot in KeyCheck's order.
void TestKeyCheck()
{
    struct Case {
        bool key, in_flight, authenticated, refused;
        const char *want, *what;
    };
    const Case cases[] = {
        {false, false, false, false, "none", "no key: none"},
        {false, true, true, true, "none", "no key, whatever the runtime says: none"},
        {true, false, false, false, "unchecked", "a key with no answer yet: unchecked"},
        {true, true, false, false, "checking", "a request in flight: checking"},
        {true, true, false, true, "checking", "a refused key checked again on a join: checking"},
        {true, false, true, false, "accepted", "accepted"},
        {true, false, false, true, "refused", "Google answered 400, 401 or 403: refused"},
    };
    for (const Case &c : cases) {
        Reset();
        s.key = c.key;
        s.gemini = {};
        s.gemini.request_in_flight = c.in_flight;
        s.gemini.authenticated = c.authenticated;
        s.gemini.key_refused = c.refused;
        cJSON *state = Built(c.what);
        Check(Text(At(At(state, "agents"), "checks", "gemini")) == c.want, c.what);
        cJSON_Delete(state);
    }
}

// The language chosen is the state's, whether or not the glass shows it yet.
void TestLanguage()
{
    Reset();
    Check(language::Choose(language::Language::kChinese), "Chinese chosen");
    cJSON *state = Built("Chinese chosen");
    Check(Text(At(state, "language")) == "zh_CN", "the state says zh_CN");
    cJSON_Delete(state);
    language::Choose(language::Language::kEnglish);
}

// The zones: timezone_service's 15 names, in its order, and no words; the page names each with the key the glass's
// Time dropdown draws for it.
void TestZones()
{
    Reset();
    const std::vector<std::string> glass = GlassZones();
    const std::string words = ReadFile("web/portal/src/words.ts");
    Check(static_cast<int>(s.zone_names.size()) == timezone_service::kZoneCount &&
              static_cast<int>(glass.size()) == timezone_service::kZoneCount,
          "the service's catalogue and the glass's dropdown are read, 15 each");
    cJSON *state = Built("zones");
    const cJSON *zones = At(state, "time", "zones");
    bool same = cJSON_GetArraySize(zones) == timezone_service::kZoneCount;
    for (int i = 0; same && i < timezone_service::kZoneCount; ++i) {
        same = Text(At(cJSON_GetArrayItem(zones, i), "name")) == s.zone_names[i];
    }
    Check(same, "each zone's name is the service's, in the same order");
    std::string unlike;
    for (size_t i = 0; i < s.zone_names.size() && i < glass.size(); ++i) {
        if (GlassName(PageZoneKey(words, s.zone_names[i])) != glass[i]) {
            unlike += " " + s.zone_names[i];
        }
    }
    Check(unlike.empty(), "the page names each zone as the glass does:" + unlike);
    cJSON_Delete(state);
}

// The network joined, missed by the scan or past the list's room, is still listed, last, with the link's bars.
void TestJoinedUnlisted()
{
    Reset();
    s.scan.networks = {Net("Studio", -65), Net("Cafe", -72, false)};
    cJSON *state = Built("joined, the scan missed it");
    Check(Nearby(state) == std::vector<std::string>{"Studio:1:s", "Cafe:0:o", "Home:2:s"},
          "the joined network the scan missed is listed last, with the link's bars, taken as secure");
    cJSON_Delete(state);

    Reset();
    s.scan.networks.clear();
    for (int i = 0; i < 30; ++i) {
        s.scan.networks.push_back(Net(("Net" + std::to_string(i)).c_str(), -40 - i));
    }
    s.scan.networks.push_back(Net("Home", -90, false));
    state = Built("joined, past the list's room");
    const std::vector<std::string> nearby = Nearby(state);
    Check(nearby.size() == web_portal::kMaxNearby && nearby.back() == "Home:2:o" && nearby.front() == "Net0:3:s",
          "thirty networks heard: the list holds its bound, the strongest first, and the joined one last, as the scan "
          "heard its security");
    cJSON_Delete(state);
}

// Joining, idle and the radio off.
void TestNotJoined()
{
    Reset();
    s.ui.connected = false;
    s.ui.joining = true;
    s.ui.ssid = "Studio";
    s.ui.ip_address.clear();
    cJSON *state = Built("joining");
    const cJSON *wifi = At(state, "wifi");
    const cJSON *saved = cJSON_GetArrayItem(At(wifi, "saved"), 0);
    Check(Text(At(wifi, "state")) == "connecting" && Text(At(wifi, "ssid")) == "Studio", "a join under way to Studio");
    Check(cJSON_IsFalse(At(saved, "connected")) && cJSON_IsNull(At(saved, "ip")) && Number(At(saved, "signal")) == 3,
          "the saved network not joined: no address, the scan's bars");
    cJSON_Delete(state);

    s.ui.joining = false;
    s.ui.reconnecting = true;
    state = Built("rejoining");
    Check(Text(At(state, "wifi", "state")) == "connecting", "a saved network's rejoin is a join under way too");
    cJSON_Delete(state);

    s.ui.reconnecting = false;
    s.ui.ssid.clear();
    state = Built("idle");
    Check(Text(At(state, "wifi", "state")) == "idle" && cJSON_IsNull(At(state, "wifi", "ssid")), "idle: no network");
    cJSON_Delete(state);

    Reset();
    s.ui.wifi_enabled = false;
    state = Built("radio off");
    Check(Text(At(state, "wifi", "state")) == "idle" && cJSON_IsNull(At(state, "wifi", "ssid")) &&
              cJSON_IsFalse(At(cJSON_GetArrayItem(At(state, "wifi", "saved"), 0), "connected")),
          "the radio off: idle, nothing joined, whatever the service last held");
    cJSON_Delete(state);
}

// A join that failed: the service's words in the contract's, and the saved network marked when its password was the
// one refused.
void TestFailure()
{
    Reset();
    s.ui.connected = false;
    s.ui.ssid.clear();
    s.ui.ip_address.clear();
    s.ui.failure = "AUTH FAILED";
    s.ui.failure_ssid = "Home";
    cJSON *state = Built("the saved password refused");
    Check(Text(At(state, "wifi", "failure")) == "wrong_password" &&
              cJSON_IsTrue(At(cJSON_GetArrayItem(At(state, "wifi", "saved"), 0), "rejected")),
          "a refused password: wrong_password, and the saved network rejected");
    cJSON_Delete(state);

    s.ui.failure_ssid = "Studio";
    state = Built("another network's password refused");
    Check(Text(At(state, "wifi", "failure")) == "wrong_password" &&
              cJSON_IsFalse(At(cJSON_GetArrayItem(At(state, "wifi", "saved"), 0), "rejected")),
          "another network's password refused: the saved one is not rejected");
    cJSON_Delete(state);

    const std::vector<std::pair<std::string, std::string>> named = {
        {"AP NOT FOUND", "not_found"}, {"RECONNECT_EXHAUSTED", "lost"}, {"CONNECT TIMEOUT", "other"}, {"", "none"}};
    bool all = true;
    for (const auto &[detail, name] : named) {
        s.ui.failure = detail;
        s.ui.failure_ssid = detail.empty() ? "" : "Home";
        state = Built("a failure");
        all = all && Text(At(state, "wifi", "failure")) == name &&
              cJSON_IsFalse(At(cJSON_GetArrayItem(At(state, "wifi", "saved"), 0), "rejected"));
        cJSON_Delete(state);
    }
    Check(all, "not found, lost, any other failure and none, each in the contract's word, none of them rejected");
}

// Nothing saved, no key, the clock not set, a scan running.
void TestEmpty()
{
    Reset();
    s.ui = {};
    s.ui.wifi_enabled = true;
    s.scan = {};
    s.scan.state = ws::ScanState::kRunning;
    s.key = false;
    s.clock_set = false;
    s.zone = 0;
    cJSON *state = Built("first boot");
    Check(cJSON_GetArraySize(At(state, "wifi", "saved")) == 0 && cJSON_GetArraySize(At(state, "wifi", "nearby")) == 0,
          "nothing saved, nothing heard");
    Check(cJSON_IsTrue(At(state, "wifi", "scanning")) && cJSON_IsFalse(At(state, "wifi", "scanned")),
          "a scan running");
    Check(cJSON_IsFalse(At(At(state, "agents"), "keys", "gemini")), "no key: false");
    Check(cJSON_IsFalse(At(state, "time", "known")) && cJSON_IsNull(At(state, "time", "local")) &&
              Number(At(state, "time", "weekday")) == 0 && Text(At(state, "time", "zone")) == "North_America_Eastern",
          "the clock not set: unknown, no moment, the zone still given");
    cJSON_Delete(state);
}

// cJSON's allocations counted, and the one numbered s_fail_at refused: memory running out at that point of the build.
int s_allocations = 0;
int s_live = 0;
int s_fail_at = -1;
void *CountedMalloc(size_t size)
{
    if (s_allocations++ == s_fail_at) {
        return nullptr;
    }
    void *p = std::malloc(size);
    s_live += p != nullptr ? 1 : 0;
    return p;
}
void CountedFree(void *p)
{
    s_live -= p != nullptr ? 1 : 0;
    std::free(p);
}

// Memory running out at any one of the build's allocations gives null, never a state with keys missing, and frees
// all it made.
void TestOutOfMemory()
{
    Reset();
    cJSON_Hooks hooks = {CountedMalloc, CountedFree};
    cJSON_InitHooks(&hooks);
    s_allocations = 0;
    s_fail_at = -1;
    cJSON *whole = web_portal::BuildState();
    const int total = s_allocations;
    cJSON_Delete(whole);
    Check(whole != nullptr && total > 50 && s_live == 0, "a whole state is built, and freed to the last allocation");
    int partial = 0;
    for (int n = 0; n < total; ++n) {
        s_allocations = 0;
        s_fail_at = n;
        cJSON *state = web_portal::BuildState();
        partial += state != nullptr ? 1 : 0;
        cJSON_Delete(state);
    }
    Check(partial == 0, "any one allocation refused: null, " + std::to_string(partial) + " of " +
                            std::to_string(total) + " gave a state");
    Check(s_live == 0, "and nothing it made is left");
    cJSON_InitHooks(nullptr);
}

}  // namespace

int main()
{
    s.zone_names.clear();
    const std::vector<std::string> pairs =
        QuotedAfter("components/timezone_service/timezone_service.cpp", "constexpr Zone kZones[kZoneCount]");
    for (size_t i = 0; i < pairs.size(); i += 2) {
        s.zone_names.push_back(pairs[i]);  // the name, then its POSIX TZ string
    }
    TestContractRead();
    TestJoined();
    TestZones();
    TestLanguage();
    TestKeyCheck();
    TestJoinedUnlisted();
    TestNotJoined();
    TestFailure();
    TestEmpty();
    TestOutOfMemory();
    std::printf("portal_state: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
