// The live Wi-Fi (FOLLOUP_UI_PORT §19, slice 4): the Wi-Fi screen's WifiData, Settings' Wi-Fi toggle and the access
// point's name and address, from wifi_service. Ported from the earlier firmware's Wi-Fi page coordinator: the scan's
// networks, then the one joined when the scan missed it; a join told as it starts and as it lands; a Disconnect that
// keeps the saved network. The setup page's own join is followed to its outcome too, for its sound (NotePageJoin).
//
// Every field here is read and written under the display's lock: the screen's calls arrive on LVGL's task, which holds
// it, and the service's events take it on the service's handler task. The handler draws only the status bars, and Time's
// Sync with them (ShowBar); the screens' drawing goes to LVGL's next pass (lv_async_call), on LVGL's own stack.

#include "live_wifi.h"

#include <cstdio>
#include <cstring>
#include <string>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "gemini_service.h"
#include "live_rules.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "mbedtls/platform_util.h"
#include "model.h"
#include "sdkconfig.h"
#include "settings.h"
#include "time_page.h"
#include "timezone_service.h"
#include "web_portal.h"
#include "wifi.h"
#include "wifi_service.h"

namespace folloup::live_wifi {
namespace {

constexpr const char *kTag = "live_wifi";
constexpr size_t kNameBytes = 33;  // an SSID is at most 32 bytes

// The scan's networks as last listed, with their names kept here: the service's snapshot is a copy that goes.
struct Found {
    char ssid[kNameBytes];
    int rssi;
    bool secured;
};
Found s_found[kMaxListedNetworks];
int s_found_count = 0;
ScanPhase s_scan = ScanPhase::kDone;

// The network joined, from the service's last event.
bool s_connected = false;
char s_joined[kNameBytes] = "";
int s_joined_rssi = 0;
char s_joined_ip[kNameBytes] = "";  // dotted, as the service gives them: at most 15 characters
char s_joined_netmask[kNameBytes] = "";
bool s_joined_secured = true;  // until a scan lists it: most networks are
char s_saved[kNameBytes] = "";
bool s_saved_refused = false;  // its saved password refused since: Connect asks for one again (the person, 2026-12-22)
char s_leave_owed[kNameBytes] = "";  // a Forget whose password went but whose leave the service refused

// What the screen lists: the scan's networks, then the one joined when the scan missed it.
WifiNetwork s_list[kMaxListedNetworks];
int s_list_count = 0;
int s_in_use = -1;
uint32_t s_revision = 0;

bool s_radio = true;  // on at every boot, as the old's was
char s_ap_name[live_rules::kAccessPointNameBytes] = "";  // the access point's network, named from the MAC at Start
// The access point's toggle, as the service last said or as the person just asked, and its password while it is on,
// for Settings' row; wiped when it goes off (SECRETS §5).
bool s_ap_on = false;
char s_ap_password[wifi_service::kAccessPointPasswordLength + 1] = "";
bool s_settings_due = false;  // the access point changed under Settings: drawn on LVGL's next pass
// What the person last asked of the access point, by its toggle or the radio's, held until the service's state agrees
// or it says the start failed: an event sent before the press still carries the old state, and would flick it back.
bool s_ap_asked_pending = false;
bool s_ap_asked = false;
// The start the person asked failed, and the toggle is back Off: Settings tells it with its words and sound in the
// same pass that draws the toggle (FOLLOUP_UI_PORT §19, The access point).
bool s_ap_failed_due = false;
ConnectRequest s_connect = {ConnectPhase::kIdle, ConnectFailure::kGeneric, nullptr, 0, false};
char s_connect_ssid[kNameBytes] = "";
uint32_t s_join_generation = 0;  // the service's count for the join s_connect stands for
DisconnectNews s_disconnect = {nullptr, 0, false, false};
char s_disconnect_ssid[kNameBytes] = "";
WifiData s_view;

// The setup page's own join, while its outcome is owed: the service's count it began with. Its outcome waits for
// LVGL's next pass, which tells it to `s_page_join_cue` (FOLLOUP_UI_PORT §19, The setup page's cue).
bool s_page_join = false;
uint32_t s_page_join_generation = 0;
enum class PageJoinDue : uint8_t { kNone, kJoined, kFailed };
PageJoinDue s_page_join_due = PageJoinDue::kNone;
void (*s_page_join_cue)(bool joined) = nullptr;

void (*s_bar)(widgets::WifiState) = nullptr;
widgets::WifiState s_bar_state = widgets::WifiState::kNotConnected;
bool s_draw_due = false;
bool s_time_connected = false;  // the joined state Time's Sync last followed from Draw

void Copy(char (&to)[kNameBytes], const std::string &from)
{
    std::snprintf(to, sizeof to, "%s", from.c_str());
}

void RebuildList()
{
    s_list_count = 0;
    s_in_use = -1;
    for (int i = 0; i < s_found_count; ++i) {
        s_list[s_list_count] = {s_found[i].ssid, s_found[i].secured, live_rules::SignalBars(s_found[i].rssi)};
        if (s_connected && std::strcmp(s_found[i].ssid, s_joined) == 0) {
            s_in_use = s_list_count;
            s_joined_secured = s_found[i].secured;
        }
        ++s_list_count;
    }
    if (s_connected && s_joined[0] != '\0' && s_in_use < 0) {
        const int at = s_list_count < kMaxListedNetworks ? s_list_count++ : kMaxListedNetworks - 1;
        s_list[at] = {s_joined, s_joined_secured, live_rules::SignalBars(s_joined_rssi)};
        s_in_use = at;
    }
    ++s_revision;
}

// The bar's glyph: the access point's toggle, then the radio, then the join.
widgets::WifiState BarState()
{
    return s_ap_on                 ? widgets::WifiState::kPhoneSetup
           : !s_radio              ? widgets::WifiState::kOff
           : s_connected           ? widgets::WifiState::kConnected
                                   : widgets::WifiState::kNotConnected;
}

void ShowBar()
{
    const widgets::WifiState state = BarState();
    if (state != s_bar_state) {
        s_bar_state = state;
        if (s_bar != nullptr) {
            s_bar(state);
        }
    }
}

// On LVGL's task: the screen shows the model again, when it is up, and Settings when the access point changed under it.
void Draw(void *)
{
    s_draw_due = false;
    if (wifi::Root() != nullptr) {
        wifi::Apply(Wifi(), Status());
    }
    // Time's Sync follows the joined network: this covers a join or a loss that leaves the bar's glyph as it was (the access point's on).
    // Only a change is applied, since setting Time's bar draws it (widgets::SetStatusBars).
    const TimeData &time = Time();
    if (time.connected != s_time_connected) {
        s_time_connected = time.connected;
        time_page::Apply(time, Status());
    }
    if (s_ap_failed_due) {
        // One call draws the toggle Off and tells the failure, so the display's one frame holds both (MOTION §5).
        s_ap_failed_due = false;
        s_settings_due = false;
        (void)settings::AccessPointFailed();
    } else if (s_settings_due) {
        s_settings_due = false;
        (void)settings::StorageChanged();
    }
    if (s_page_join_due != PageJoinDue::kNone) {
        const bool joined = s_page_join_due == PageJoinDue::kJoined;
        s_page_join_due = PageJoinDue::kNone;
        if (s_page_join_cue != nullptr) {
            s_page_join_cue(joined);
        }
    }
}

// The page's join as the service now tells it: its outcome kept for LVGL's next pass, or its end untold. Under the
// display's lock.
void TakePageJoin(live_rules::PageJoinNews news)
{
    if (!s_page_join || news == live_rules::PageJoinNews::kNone) {
        return;
    }
    s_page_join = false;
    if (news == live_rules::PageJoinNews::kJoined || news == live_rules::PageJoinNews::kFailed) {
        s_page_join_due = news == live_rules::PageJoinNews::kJoined ? PageJoinDue::kJoined : PageJoinDue::kFailed;
    }
}

// The access point's toggle as it now stands, with its password read while it is on and wiped when it goes off.
// Settings is drawn again when the toggle or the password changed under it.
void TakeAccessPoint(bool on)
{
    char password[sizeof s_ap_password] = "";
    if (on) {
        (void)wifi_service::ReadAccessPointPassword(password, sizeof password);
    }
    if (on != s_ap_on || std::strcmp(password, s_ap_password) != 0) {
        s_settings_due = true;
    }
    s_ap_on = on;
    std::memcpy(s_ap_password, password, sizeof s_ap_password);
    mbedtls_platform_zeroize(password, sizeof password);
}

// The access point as an event tells it, taken once the service agrees with the person's last ask or says the start
// failed; until then the ask stands.
void TakeAccessPointEvent(bool on, const std::string &detail)
{
    const bool failed = detail == "ACCESS_POINT_FAILED";
    // Told only when the service's word of failure takes a toggle that stood On back Off; an older event never is.
    s_ap_failed_due = s_ap_failed_due || (failed && !on && s_ap_on);
    if (s_ap_asked_pending && (on == s_ap_asked || failed)) {
        s_ap_asked_pending = false;
    }
    if (!s_ap_asked_pending) {
        TakeAccessPoint(on);
    }
}

void DrawSoon()
{
    if (!s_draw_due && lv_async_call(Draw, nullptr) == LV_RESULT_OK) {
        s_draw_due = true;
    }
}

void ListSnapshot(const wifi_service::ScanSnapshot &snapshot)
{
    live_rules::ScanRow rows[kMaxListedNetworks * 4];
    int n = 0;
    for (const wifi_service::ScannedNetwork &network : snapshot.networks) {
        if (n == static_cast<int>(sizeof rows / sizeof rows[0])) {
            break;
        }
        rows[n++] = {network.ssid.c_str(), network.rssi, !network.IsOpen()};
    }
    live_rules::ScanRow kept[kMaxListedNetworks];
    s_found_count = live_rules::ListScan(rows, n, kept, kMaxListedNetworks, s_saved);
    for (int i = 0; i < s_found_count; ++i) {
        std::snprintf(s_found[i].ssid, kNameBytes, "%s", kept[i].ssid);
        s_found[i].rssi = kept[i].rssi;
        s_found[i].secured = kept[i].secured;
    }
}

// A scan's news, under the lock: running, its list kept from `snapshot`, or failed with nothing listed.
void TakeScan(wifi_service::State state, const wifi_service::ScanSnapshot &snapshot)
{
    using wifi_service::State;
    switch (state) {
    case State::kScanning:
        s_scan = ScanPhase::kRunning;
        break;
    case State::kScanCompleted:
        ListSnapshot(snapshot);
        s_scan = ScanPhase::kDone;
        break;
    case State::kScanFailed:
        s_found_count = 0;
        s_scan = ScanPhase::kFailed;
        break;
    default:
        break;
    }
}

// The setup page follows the access point as the service holds it, with no lock: served once it is up in the driver
// with the radio on, stopped when the toggle, the radio's off or a failed start ends it. A half that failed is retried
// by the page's own timer (FOLLOUP_UI_PORT §19, The setup page's server).
void FollowSetupPage(const wifi_service::UiState &ui)
{
    if (ui.wifi_enabled && ui.access_point_up) {
        (void)web_portal::Start();
    } else {
        web_portal::Stop();
    }
}

void OnEvent(const wifi_service::Event &event, void *)
{
    using wifi_service::State;
    wifi_service::ScanSnapshot snapshot;
    if (event.state == State::kScanCompleted) {
        snapshot = wifi_service::GetScanSnapshot();  // before the lock: it copies every name
    }
    const wifi_service::UiState &ui = event.ui_state;
    // Before the lock, as the old's app_shell told them: a join asks the network for the time and Google to check the
    // Gemini key (FOLLOUP_UI_PORT §19).
    timezone_service::SetNetworkConnected(ui.connected);
    gemini_service::SetNetworkState(ui.connected);
    FollowSetupPage(ui);
    if (!lvgl_display::Lock()) {
        return;
    }
    // The saved network first, so the list this event builds keeps the one saved now.
    if (ui.saved_ssid != s_saved || (ui.connected && ui.ssid == ui.saved_ssid)) {
        s_saved_refused = false;  // another network saved, or the saved one joined: its password works
    }
    Copy(s_saved, ui.saved_ssid);
    TakeScan(event.state, snapshot);
    s_connected = ui.connected;
    Copy(s_joined, ui.connected ? ui.ssid : std::string());
    Copy(s_joined_ip, ui.connected ? ui.ip_address : std::string());
    Copy(s_joined_netmask, ui.connected ? ui.netmask : std::string());
    s_joined_rssi = ui.rssi;
    TakeAccessPointEvent(ui.access_point, event.detail);
    const live_rules::JoinNews news = live_rules::JoinNewsOf(
        s_connect.phase == ConnectPhase::kStarted, s_join_generation, ui.join_generation, ui.joining,
        event.state == State::kConnected, event.state == State::kDisconnected);
    if (news != live_rules::JoinNews::kNone) {
        const bool joined = news == live_rules::JoinNews::kJoined;
        s_connect.phase = joined ? ConnectPhase::kSucceeded : ConnectPhase::kFailed;
        s_connect.failure = joined ? ConnectFailure::kGeneric : live_rules::FailureOf(event.detail.c_str());
        if (std::strcmp(s_connect_ssid, s_saved) == 0) {
            s_saved_refused = !joined && s_connect.failure == ConnectFailure::kPassword;
        }
        ++s_connect.generation;
        s_connect.told = false;
        ESP_LOGI(kTag, "join %s: %s", joined ? "landed" : "failed", event.detail.c_str());
    }
    TakePageJoin(live_rules::PageJoinNewsOf(s_page_join_generation, ui.join_generation, ui.joining, ui.wifi_enabled,
                                            event.state == State::kConnected, event.state == State::kDisconnected,
                                            !ui.failure.empty()));
    RebuildList();
    ShowBar();
    DrawSoon();
    lvgl_display::Unlock();
}

// --- LiveWifi, on LVGL's task -----------------------------------------------------------------------------------------

const WifiData &Read()
{
    const bool joined = s_radio && s_connected;
    s_view = {s_radio,
              s_scan,
              s_list,
              s_radio ? s_list_count : 0,
              s_radio ? s_in_use : -1,
              (s_revision << 1) | (s_radio ? 1u : 0u),
              s_connect,
              s_disconnect,
              joined ? s_joined_ip : "",
              joined ? s_joined_netmask : ""};
    return s_view;
}

bool Radio()
{
    return s_radio;
}

// Settings' toggle: the service hears only a change, since turning on what is on would restart the station and drop
// the network joined. Off ends the access point with it.
void SetRadio(bool on)
{
    if (on != s_radio && wifi_service::SetWifiEnabled(on)) {
        s_radio = on;
        if (!on) {
            TakeAccessPoint(false);
            s_settings_due = false;  // the toggle's own press draws Settings
            s_ap_failed_due = false;
            s_ap_asked_pending = true;
            s_ap_asked = false;
            s_connected = false;
            s_found_count = 0;
            s_scan = ScanPhase::kDone;
            if (s_connect.phase == ConnectPhase::kStarted) {
                s_connect.phase = ConnectPhase::kIdle;  // the radio's toggle ends a join, untold
            }
            s_page_join = false;  // the page's too
            RebuildList();
        }
    }
    ShowBar();
}

// A scan while a join runs would end the join: it waits for the join's outcome, as the old's page never scanned over
// one.
bool Scan()
{
    if (!s_radio || s_scan == ScanPhase::kRunning || s_connect.phase == ConnectPhase::kStarted) {
        return false;
    }
    if (!wifi_service::StartNetworkScan()) {
        return false;
    }
    // The service ends a join in flight for the scan, with no failure and no event of its end: the page's join, if it
    // was the one, ends silent here (FOLLOUP_UI_PORT §19, The setup page's cue). One that already landed or failed,
    // its event still on the way, is kept: a join's begin clears the failure, so one noted now is its own.
    const wifi_service::UiState ui = wifi_service::GetUiState();
    if (!ui.joining && !ui.connected && ui.failure.empty()) {
        s_page_join = false;
    }
    s_scan = ScanPhase::kRunning;
    s_found_count = 0;
    RebuildList();
    return true;
}

const Found *FoundNamed(const char *ssid)
{
    for (int i = 0; i < s_found_count; ++i) {
        if (std::strcmp(s_found[i].ssid, ssid) == 0) {
            return &s_found[i];
        }
    }
    return nullptr;
}

// The saved network, whose saved password Connect may use: not once it was refused.
bool Saved(const char *ssid)
{
    return ssid != nullptr && s_saved[0] != '\0' && std::strcmp(s_saved, ssid) == 0 && !s_saved_refused;
}

// A typed password joins and is saved on success; none joins the saved network with its own, or an open one with
// none. The copy made for the service is wiped here, the service wipes its own (SECRETS §5).
bool Connect(const char *ssid, const char *password)
{
    if (!s_radio || ssid == nullptr || ssid[0] == '\0' || s_connect.phase == ConnectPhase::kStarted) {
        return false;
    }
    const Found *found = FoundNamed(ssid);
    const bool typed = password != nullptr && password[0] != '\0';
    bool started = false;
    if (typed) {
        std::string secret(password);
        started = wifi_service::ConnectToNetwork(ssid, secret, true);
        mbedtls_platform_zeroize(secret.data(), secret.size());
    } else if (Saved(ssid)) {
        started = wifi_service::ConnectToSavedNetwork(ssid);
    } else if (found != nullptr && !found->secured) {
        started = wifi_service::ConnectToNetwork(ssid, std::string(), true);
    }
    if (!started) {
        ESP_LOGW(kTag, "join not started");
        return false;
    }
    s_join_generation = wifi_service::GetUiState().join_generation;
    Copy(s_connect_ssid, ssid);
    s_connect = {ConnectPhase::kStarted, ConnectFailure::kGeneric, s_connect_ssid, s_connect.generation + 1, false};
    s_connected = false;  // the old leaves the network it was on to join another
    RebuildList();
    ShowBar();
    return true;
}

// The network left, for its one toast.
void NoteLeft(const char *ssid, bool forgot)
{
    std::snprintf(s_disconnect_ssid, sizeof s_disconnect_ssid, "%s", ssid);
    s_disconnect = {s_disconnect_ssid, s_disconnect.generation + 1, false, forgot};
}

// Leaves the network, keeping the saved one: the next boot joins it again.
bool Disconnect()
{
    if (!s_radio || !s_connected || !wifi_service::DisconnectFromNetwork(false)) {
        return false;
    }
    NoteLeft(s_joined, false);
    s_connected = false;
    RebuildList();
    ShowBar();
    return true;
}

// Forgets `ssid` (SECRETS §13). Its password goes first, here: the service drops a save still queued for it and erases
// it when it is the saved network, by the service's own record, not this file's copy. One bounded erase on the
// person's confirm, on LVGL's internal-RAM stack (SECRETS §6), so an erase that fails is told on the page instead of
// "Forgot". Then the service leaves it, or stands a dropped network's retrying down. A network joined whose save
// failed leaves the saved one alone; one neither joined nor saved has nothing kept. The saved name goes at once, so
// Connect asks for a password before the service's event says so.
bool Forget(const char *ssid)
{
    if (ssid == nullptr || ssid[0] == '\0') {
        return false;
    }
    const bool joined = s_connected && std::strcmp(s_joined, ssid) == 0;
    const bool saved = std::strcmp(s_saved, ssid) == 0;
    const bool owed = std::strcmp(s_leave_owed, ssid) == 0;
    if ((joined || saved) && !wifi_service::ForgetSavedNetwork(ssid)) {
        return false;
    }
    if (saved) {
        s_saved[0] = '\0';
        s_saved_refused = false;
    }
    if ((joined || saved || owed) && !wifi_service::DisconnectFromNetwork(false)) {
        // Its password is gone and s_saved is clear; the leave is still owed, joined or dropped, so the next Forget
        // asks for it again and a dropped network's retrying stands down.
        Copy(s_leave_owed, ssid);
        RebuildList();
        return false;
    }
    s_leave_owed[0] = '\0';
    NoteLeft(ssid, true);
    if (joined) {
        s_connected = false;
    }
    RebuildList();
    ShowBar();
    return true;
}

void ConnectTold()
{
    s_connect.told = true;
}

void DisconnectTold()
{
    s_disconnect.told = true;
}

// Settings' access point row: its toggle, the network named at Start, the setup page's address and, while it is on,
// its password, shown in clear (the person, 2026-12-24: a written exception to SECRETS §3).
void AccessPoint(SettingsData *data)
{
    data->access_point = s_ap_on;
    data->ap_name = s_ap_name;
    data->ap_address = live_rules::kAccessPointAddress;
    data->ap_password = s_ap_on ? s_ap_password : "";
}

// Settings' Access point toggle: the service hears only a change. The password is the service's, made when the radio
// first ran; "" only if the toggle beats that, until the service's event brings it.
void SetAccessPoint(bool on)
{
    if (on != s_ap_on && wifi_service::SetAccessPointEnabled(on)) {
        TakeAccessPoint(on);
        s_settings_due = false;  // the toggle's own press draws Settings
        s_ap_failed_due = false;  // and a failure not yet drawn is an older ask's
        s_ap_asked_pending = true;
        s_ap_asked = on;
    }
    ShowBar();
}

// The old's BuildApSsid, from the station's MAC. A MAC that cannot be read leaves the prefix alone, and the log says so.
void NameAccessPoint()
{
    uint8_t mac[6] = {};
    if (const esp_err_t err = wifi_service::ReadStationMac(mac); err != ESP_OK) {
        ESP_LOGE(kTag, "the MAC was not read: %s; the access point is named by its prefix alone", esp_err_to_name(err));
        std::snprintf(s_ap_name, sizeof s_ap_name, "%s", live_rules::kAccessPointPrefix);
        return;
    }
    live_rules::AccessPointName(s_ap_name, sizeof s_ap_name, mac);
}

constexpr LiveWifi kLiveWifi = {
    .read = Read,
    .radio = Radio,
    .set_radio = SetRadio,
    .scan = Scan,
    .connect = Connect,
    .disconnect = Disconnect,
    .forget = Forget,
    .connect_told = ConnectTold,
    .disconnect_told = DisconnectTold,
    .saved = Saved,
    .access_point = AccessPoint,
    .set_access_point = SetAccessPoint,
};

const char *PhaseName(ConnectPhase phase)
{
    switch (phase) {
    case ConnectPhase::kIdle:
        return "idle";
    case ConnectPhase::kStarted:
        return "joining";
    case ConnectPhase::kSucceeded:
        return "joined";
    case ConnectPhase::kFailed:
        return "failed";
    }
    return "?";
}

}  // namespace

void NotePageJoin(uint32_t generation)
{
    s_page_join = true;
    s_page_join_generation = generation;
    // Its outcome may have come before this: read as the service holds it now, as if its last event were told again.
    const wifi_service::UiState ui = wifi_service::GetUiState();
    TakePageJoin(live_rules::PageJoinNewsOf(generation, ui.join_generation, ui.joining, ui.wifi_enabled, ui.connected,
                                            !ui.connected, !ui.failure.empty()));
    if (s_page_join_due != PageJoinDue::kNone) {
        DrawSoon();
    }
}

void Start(void (*bar)(widgets::WifiState state), void (*page_join)(bool joined))
{
    // A service that did not start leaves the radio off on every screen, with no network listed: the toggle then turns
    // nothing on, since the service refuses it.
    const esp_err_t err = wifi_service::Init();
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "the Wi-Fi service did not start: %s", esp_err_to_name(err));
    }
    if (lvgl_display::Lock()) {
        NameAccessPoint();
        wifi_service::SetAccessPointName(s_ap_name);  // before Start: the config loaded with the radio down carries it
        s_radio = err == ESP_OK;
        Copy(s_saved, wifi_service::GetUiState().saved_ssid);
        s_bar = bar;
        s_page_join_cue = page_join;
        s_bar_state = BarState();
        if (s_bar != nullptr) {
            s_bar(s_bar_state);
        }
        SetLiveWifi(&kLiveWifi);
        // Settings and Wi-Fi opened before the table said the radio off and the access point unnamed: drawn again.
        (void)settings::StorageChanged();
        DrawSoon();
        lvgl_display::Unlock();
    }
    if (err != ESP_OK) {
        return;
    }
    wifi_service::SetEventHandler(OnEvent, nullptr);
    wifi_service::Start();
    // Wi-Fi opened before the table asked for a scan that went nowhere: asked now, as opening it now would.
    if (lvgl_display::Lock()) {
        if (wifi::Root() != nullptr && Scan()) {
            DrawSoon();
        }
        lvgl_display::Unlock();
    }
}

void Console(const char *arg)
{
#ifdef CONFIG_FOLLOUP_BENCH_AP_WORD
    // `wifi ap on|off` asks the Wi-Fi service to turn the access point on or off, for the stress walk's cycles
    // (RENDER_PERF §9), and answers `@wifi ap on|off asked|refused` so the walk can tell the two apart; the service's
    // event then brings the screen's switch in line. Its password stays the glass's, never the log's (SECRETS §8).
    // The bench build's alone: in a shipped image only Settings sets the person's switch (the person's choice,
    // 2026-12-25).
    if (arg != nullptr && (std::strcmp(arg, "ap on") == 0 || std::strcmp(arg, "ap off") == 0)) {
        const bool on = std::strcmp(arg, "ap on") == 0;
        std::printf("@wifi ap %s %s\n", on ? "on" : "off", wifi_service::SetAccessPointEnabled(on) ? "asked" : "refused");
        return;
    }
#endif
    if (arg != nullptr) {
        ESP_LOGW(kTag, "wifi: unknown \"%s\" (try: wifi)", arg);
        return;
    }
    const wifi_service::UiState ui = wifi_service::GetUiState();
    ConnectPhase phase = ConnectPhase::kIdle;
    int listed = 0;
    const char *scan = "?";
    if (lvgl_display::Lock()) {
        phase = s_connect.phase;
        listed = s_list_count;
        scan = s_scan == ScanPhase::kRunning ? "running" : s_scan == ScanPhase::kFailed ? "failed" : "done";
        lvgl_display::Unlock();
    }
    // The service's drop and scan handlers run on ESP-IDF's event loop task, at its default stack: its least room left.
    TaskHandle_t event_task = xTaskGetHandle("sys_evt");
    const unsigned event_stack_left = event_task != nullptr ? uxTaskGetStackHighWaterMark(event_task) : 0;
    // The access point by its toggle alone: its password is the glass's to show, never the log's (SECRETS §8).
    ESP_LOGI(kTag, "wifi: radio=%d ap=%d connected=%d ssid=\"%s\" ip=%s rssi=%d saved=\"%s\" join=%s listed=%d scan=%s "
                   "reconnecting=%d internal_free=%u internal_largest=%u internal_least=%u event_stack_left=%u",
             ui.wifi_enabled ? 1 : 0, ui.access_point ? 1 : 0, ui.connected ? 1 : 0, ui.ssid.c_str(),
             ui.ip_address.empty() ? "-" : ui.ip_address.c_str(), ui.rssi, ui.saved_ssid.c_str(), PhaseName(phase),
             listed, scan, ui.reconnecting ? 1 : 0,
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
             static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
             static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
             event_stack_left);
}

}  // namespace folloup::live_wifi
