// The state the setup page shows (web/portal/contract.json's "state" shape): Byte 90's state read, trimmed to the
// three parts FolloUp's page has, Wi-Fi, the Gemini key and the time (APP_ARCHITECTURE §10). One GET answers it, and
// every write answers the same object. It reads only the services' public calls, each safe
// from any task, so it runs on the server's task with no lock of its own.

#include "portal_state.h"

#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>

#include "gemini_service.h"
#include "portal_logic.h"
#include "timezone_service.h"
#include "wifi_service.h"

namespace web_portal {
namespace {

// The glass's words for the zones, in timezone_service's order: Time's dropdown's (the folloup feature's model, which
// this restates as a feature's own; tests/host/portal_state_test holds the two together).
constexpr const char *kZoneLabels[timezone_service::kZoneCount] = {
    "Eastern Time",        "Central Time",        "Mountain Time", "Pacific Time", "Alaska Time",
    "Hawaii Time",         "UTC",                 "UK Time",       "Central Europe Time",
    "Eastern Europe Time", "Japan Time",          "China Time",    "Australia Eastern",
    "Australia Central",   "Australia Western",
};

// Every add checked: one that fails, internal RAM short, marks the answer failed, so BuildState gives null and the
// page is told the contract's error rather than a state with keys missing. An item that could not be added is freed.
struct Builder {
    bool ok = true;

    void Item(cJSON *obj, const char *key, cJSON *item)
    {
        if (item == nullptr || !cJSON_AddItemToObject(obj, key, item)) {
            cJSON_Delete(item);
            ok = false;
        }
    }
    void Push(cJSON *array, cJSON *item)
    {
        if (item == nullptr || !cJSON_AddItemToArray(array, item)) {
            cJSON_Delete(item);
            ok = false;
        }
    }
    void Text(cJSON *obj, const char *key, const char *text)
    {
        ok = cJSON_AddStringToObject(obj, key, text) != nullptr && ok;
    }
    void Number(cJSON *obj, const char *key, double number)
    {
        ok = cJSON_AddNumberToObject(obj, key, number) != nullptr && ok;
    }
    void Flag(cJSON *obj, const char *key, bool on) { ok = cJSON_AddBoolToObject(obj, key, on) != nullptr && ok; }
    // null for an empty text, else the text.
    void TextOrNull(cJSON *obj, const char *key, const std::string &text)
    {
        Item(obj, key, text.empty() ? cJSON_CreateNull() : cJSON_CreateString(text.c_str()));
    }
    cJSON *Object(cJSON *obj, const char *key)
    {
        cJSON *made = cJSON_AddObjectToObject(obj, key);
        ok = made != nullptr && ok;
        return made;
    }
    cJSON *Array(cJSON *obj, const char *key)
    {
        cJSON *made = cJSON_AddArrayToObject(obj, key);
        ok = made != nullptr && ok;
        return made;
    }
};

void AddTime(Builder &b, cJSON *state)
{
    cJSON *obj = b.Object(state, "time");
    std::tm local{};
    const bool known = timezone_service::ReadLocalTime(&local);
    b.Flag(obj, "known", known);
    char moment[72] = "";  // 19 characters; the room is the compiler's worst case for six ints
    if (known) {
        std::snprintf(moment, sizeof moment, "%04d-%02d-%02dT%02d:%02d:%02d", local.tm_year + 1900, local.tm_mon + 1,
                      local.tm_mday, local.tm_hour, local.tm_min, local.tm_sec);
    }
    b.TextOrNull(obj, "local", moment);
    b.Number(obj, "weekday", known ? local.tm_wday : 0);
    const char *zone = timezone_service::ZoneName(timezone_service::ZoneIndex());
    b.Text(obj, "zone", zone != nullptr ? zone : "");
    cJSON *zones = b.Array(obj, "zones");
    for (int i = 0; i < timezone_service::kZoneCount; ++i) {
        const char *name = timezone_service::ZoneName(i);
        cJSON *one = cJSON_CreateObject();
        b.Text(one, "name", name != nullptr ? name : "");
        b.Text(one, "label", kZoneLabels[i]);
        b.Push(zones, one);
    }
    b.Number(obj, "earliest_year", kEarliestYear);
    b.Number(obj, "latest_year", kLatestYear);
}

// The scan's reading of `ssid`, the first and so strongest sighting; null when the scan did not find it.
const wifi_service::ScannedNetwork *Scanned(const wifi_service::ScanSnapshot &scan, const std::string &ssid)
{
    for (const wifi_service::ScannedNetwork &network : scan.networks) {
        if (network.ssid == ssid) {
            return &network;
        }
    }
    return nullptr;
}

// FolloUp keeps one network, the one NVS holds.
void AddSaved(Builder &b, cJSON *obj, const wifi_service::UiState &ui, const wifi_service::ScanSnapshot &scan,
              bool connected, int link_bars)
{
    cJSON *saved = b.Array(obj, "saved");
    if (ui.saved_ssid.empty()) {
        return;
    }
    const wifi_service::ScannedNetwork *seen = Scanned(scan, ui.saved_ssid);
    const bool joined = connected && ui.ssid == ui.saved_ssid;
    const int bars = SignalFor(joined, link_bars, seen != nullptr ? Bars(seen->rssi) : 0);
    cJSON *one = cJSON_CreateObject();
    b.Text(one, "ssid", ui.saved_ssid.c_str());
    b.Flag(one, "secure", seen == nullptr || !seen->IsOpen());  // most networks are
    b.Number(one, "signal", bars);
    b.Flag(one, "in_range", bars > 0);
    b.Flag(one, "connected", joined);
    b.Flag(one, "rejected", Rejected(ui.saved_ssid.c_str(), ui.failure.c_str(), ui.failure_ssid.c_str()));
    b.TextOrNull(one, "ip", joined ? ui.ip_address : std::string());
    b.Push(saved, one);
}

// The scan's networks, each name once at its strongest, hidden ones left out; then the network joined when the scan
// missed it, so the page can mark it and offer Disconnect.
void AddNearby(Builder &b, cJSON *obj, const wifi_service::UiState &ui, const wifi_service::ScanSnapshot &scan,
               bool connected, int link_bars)
{
    cJSON *nearby = b.Array(obj, "nearby");
    size_t listed = 0;
    bool joined_listed = false;
    for (const wifi_service::ScannedNetwork &network : scan.networks) {
        if (listed == kMaxNearby - (connected && !joined_listed ? 1 : 0)) {
            break;
        }
        if (network.ssid.empty() || Scanned(scan, network.ssid) != &network) {
            continue;
        }
        const bool joined = connected && network.ssid == ui.ssid;
        joined_listed = joined_listed || joined;
        cJSON *one = cJSON_CreateObject();
        b.Text(one, "ssid", network.ssid.c_str());
        b.Flag(one, "secure", !network.IsOpen());
        b.Number(one, "signal", SignalFor(joined, link_bars, Bars(network.rssi)));
        b.Push(nearby, one);
        ++listed;
    }
    if (connected && !joined_listed && !ui.ssid.empty()) {
        // Missed by the scan, or past the list's room: a network the scan did not see is taken as secure, as most are.
        const wifi_service::ScannedNetwork *seen = Scanned(scan, ui.ssid);
        cJSON *one = cJSON_CreateObject();
        b.Text(one, "ssid", ui.ssid.c_str());
        b.Flag(one, "secure", seen == nullptr || !seen->IsOpen());
        b.Number(one, "signal", SignalFor(true, link_bars, seen != nullptr ? Bars(seen->rssi) : 0));
        b.Push(nearby, one);
    }
}

void AddWifi(Builder &b, cJSON *state)
{
    const wifi_service::UiState ui = wifi_service::GetUiState();
    const wifi_service::ScanSnapshot scan = wifi_service::GetScanSnapshot();
    const bool connected = ui.wifi_enabled && ui.connected;
    const bool joining = ui.wifi_enabled && !connected && (ui.joining || ui.reconnecting);
    cJSON *obj = b.Object(state, "wifi");
    b.Text(obj, "state", WifiStateName(connected, joining));
    b.TextOrNull(obj, "ssid", connected || joining ? ui.ssid : std::string());
    // How the last join failed, whoever started it, the glass or the page; none once one begins or lands.
    b.Text(obj, "failure", FailureName(ui.failure.c_str()));
    b.Flag(obj, "scanning", scan.state == wifi_service::ScanState::kRunning);
    b.Flag(obj, "scanned", scan.state == wifi_service::ScanState::kComplete);
    // The link's own bars for the network joined, read from the service's last signal.
    const int link_bars = connected ? Bars(ui.rssi) : 0;
    AddSaved(b, obj, ui, scan, connected, link_bars);
    AddNearby(b, obj, ui, scan, connected, link_bars);
}

void AddKeys(Builder &b, cJSON *state)
{
    cJSON *agents = b.Object(state, "agents");
    cJSON *keys = b.Object(agents, "keys");
    // Whether one is saved, never any of it (SECRETS §5), and Google's answer to it: one snapshot, so the two agree.
    const gemini_service::Snapshot gemini = gemini_service::GetSnapshot();
    b.Flag(keys, "gemini", gemini.settings.configured);
    cJSON *checks = b.Object(agents, "checks");
    b.Text(checks, "gemini",
           KeyCheck(gemini.settings.configured, gemini.runtime.request_in_flight, gemini.runtime.authenticated,
                    gemini.runtime.key_refused));
}

}  // namespace

cJSON *BuildState()
{
    cJSON *state = cJSON_CreateObject();
    if (state == nullptr) {
        return nullptr;
    }
    Builder b;
    b.Number(state, "api", kApiVersion);
    AddTime(b, state);
    AddWifi(b, state);
    AddKeys(b, state);
    if (!b.ok) {
        cJSON_Delete(state);
        return nullptr;
    }
    return state;
}

}  // namespace web_portal
