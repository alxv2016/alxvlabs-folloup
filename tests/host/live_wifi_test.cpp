// Host test of the live Wi-Fi (components/folloup/live_wifi.cpp), slice 4, on the computer with no radio: wifi_service is
// a stand-in the test sets and whose events it sends, as the service's handlers' task does; the display's lock, LVGL's
// async call, the Wi-Fi screen and the model's Settings are stand-ins too, and nothing of LVGL is linked
// (FOLLOUP_UI_PORT §19, Wi-Fi). It checks that a service that did not start leaves the radio off and nothing listed;
// that the scan's networks become the screen's list, the saved one kept in the tenth place, and the network
// joined listed and marked in use; that the bar's glyph follows the access point, the radio and the join; that a typed
// password is handed on and its copy wiped, the saved network joins with no password and an open one with none; that a
// join's outcome is read only from an event of its own join, and a refused saved password makes Connect ask again
// until the saved network joins or another is saved; that Disconnect is noted for its toast; that the radio's toggle
// reaches the service only as a change, and a refused toggle leaves it as it was; that the screen is drawn again once
// per pass, only while it is up; that the time and Gemini services hear each event's connection,
// even when the display's lock is refused, so a join asks the network for the time and Google to check the key; that
// the access point is named from the station's MAC, as the old named it, its toggle reaches the service only as a change,
// its password is on Settings' row only while it is on, and the service's event brings a password made since; that a
// start that failed is handed to Settings once, in the one pass that draws the toggle Off, and an older event, a toggle
// already Off, a press before the pass and the radio's off hand it nothing; that the setup page's server starts once
// the access point is up and stops with it, outside the display's lock; and that every lock is released.
// host-sources: components/folloup/live_wifi.cpp
// Build and run: bash tests/host/run.sh live_wifi

#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../../components/folloup/live_wifi.h"
#include "../../components/folloup/model.h"
#include "../../components/folloup/time_page.h"
#include "../../components/folloup/wifi.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "mbedtls/platform_util.h"
#include "web_portal.h"
#include "wifi_service.h"

namespace ws = wifi_service;
using folloup::ConnectFailure;
using folloup::ConnectPhase;
using folloup::ScanPhase;
using widgets::WifiState;

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}

#ifdef LIVE_WIFI_BENCH_TEST
// What one console word prints to stdout, read back through a temporary file in its place.
std::string ConsoleAnswer(const char *arg)
{
    std::fflush(stdout);
    const int saved = dup(fileno(stdout));
    FILE *capture = std::tmpfile();
    dup2(fileno(capture), fileno(stdout));
    folloup::live_wifi::Console(arg);
    std::fflush(stdout);
    dup2(saved, fileno(stdout));
    close(saved);
    std::rewind(capture);
    std::string out;
    for (int c = std::fgetc(capture); c != EOF; c = std::fgetc(capture)) {
        out += static_cast<char>(c);
    }
    std::fclose(capture);
    return out;
}
#endif

// --- The service's stand-in: what it answers, and what it was asked ---------------------------------------------------

constexpr char kStandInAp[] = "k7m2x9pq4rtn";  // a made-up access point key, the stand-in's own

struct Service {
    esp_err_t init_err = ESP_OK;
    int starts = 0;
    ws::EventHandler handler = nullptr;
    bool accept = true;  // every request is taken; false, each is refused (the worker's queue full)
    std::vector<bool> toggles;
    int scans = 0;
    std::string joined_ssid;
    std::string joined_password;  // the password as the service was handed it
    bool joined_save = false;
    int saved_joins = 0;
    int disconnects = 0;
    bool disconnect_forgets = true;
    bool erase_ok = true;  // false, the NVS erase fails
    int forgets = 0;       // ForgetSavedNetwork asked
    int erases = 0;        // of those, the saved network's erases
    ws::UiState ui;
    ws::ScanSnapshot snapshot;
    esp_err_t mac_err = ESP_OK;  // what ReadStationMac answers
    int mac_reads = 0;
    std::string ap_name;              // as SetAccessPointName was given it
    std::vector<bool> ap_toggles;     // SetAccessPointEnabled asked
    std::string ap_password = kStandInAp;  // what ReadAccessPointPassword answers; "" before one is made
};
Service s_service;

// --- The other stand-ins ------------------------------------------------------------------------------------------------

bool s_lock_ok = true;
int s_locks = 0;
int s_unlocks = 0;
lv_async_cb_t s_async = nullptr;
int s_async_calls = 0;
lv_obj_t *s_root = nullptr;  // the Wi-Fi screen, up while set
int s_applies = 0;
int s_time_applies = 0;      // Time's Sync told the network it stands on, in the same pass (Time is a no-op while it is not up)
int s_settings_changed = 0; // Settings told its data changed under it
int s_ap_failed = 0;         // Settings told the access point's start failed (it draws the toggle Off and tells the toast in the one call)
folloup::SettingsData s_settings = {};
folloup::TimeData s_time = {};
widgets::DeviceStatus s_status = {};
const folloup::LiveWifi *s_live = nullptr;
std::vector<WifiState> s_bar;
std::vector<std::string> s_wiped;
std::vector<bool> s_network_told;  // what the time service heard of the connection, each event
std::vector<bool> s_gemini_told;   // what the Gemini service heard of it
bool s_portal = false;             // the setup page's server runs
int s_portal_starts = 0;
int s_portal_stops = 0;
bool s_portal_locked = false;      // a start or stop was asked with the display's lock held
esp_err_t s_portal_start_err = ESP_OK;

void OnBar(WifiState state) { s_bar.push_back(state); }
void NoteWiped(void *buf, size_t len) { s_wiped.emplace_back(static_cast<const char *>(buf), len); }

bool Wiped(const std::string &secret)
{
    for (const std::string &bytes : s_wiped) {
        if (bytes.find(secret) != std::string::npos) {
            return true;
        }
    }
    return false;
}

}  // namespace

// --- The stand-ins' definitions -----------------------------------------------------------------------------------------

namespace wifi_service {
esp_err_t Init() { return s_service.init_err; }
void Start() { ++s_service.starts; }
void SetEventHandler(EventHandler handler, void *) { s_service.handler = handler; }
bool SetWifiEnabled(bool enabled)
{
    s_service.toggles.push_back(enabled);
    if (s_service.accept) {
        s_service.ui.wifi_enabled = enabled;
        s_service.ui.access_point = s_service.ui.access_point && enabled;  // the radio off ends the access point
    }
    return s_service.accept;
}
bool ConnectToNetwork(const std::string &ssid, const std::string &password, bool save_on_success, JoinStart)
{
    s_service.joined_ssid = ssid;
    s_service.joined_password = password;
    s_service.joined_save = save_on_success;
    if (s_service.accept) {
        ++s_service.ui.join_generation;
        s_service.ui.joining = true;
    }
    return s_service.accept;
}
bool ConnectToSavedNetwork(const std::string &ssid, JoinStart)
{
    if (!s_service.accept || ssid != s_service.ui.saved_ssid) {
        return false;
    }
    ++s_service.saved_joins;
    ++s_service.ui.join_generation;
    s_service.ui.joining = true;
    return true;
}
bool DisconnectFromNetwork(bool clear_saved_credentials)
{
    ++s_service.disconnects;
    s_service.disconnect_forgets = clear_saved_credentials;
    return s_service.accept;
}
bool ForgetSavedNetwork(const std::string &ssid)
{
    ++s_service.forgets;
    if (ssid != s_service.ui.saved_ssid) {
        return true;  // not the saved one: nothing to erase
    }
    ++s_service.erases;
    if (s_service.erase_ok) {
        s_service.ui.saved_ssid.clear();
    }
    return s_service.erase_ok;
}
bool StartNetworkScan()
{
    ++s_service.scans;
    return s_service.accept;
}
UiState GetUiState() { return s_service.ui; }
ScanSnapshot GetScanSnapshot() { return s_service.snapshot; }
esp_err_t ReadStationMac(uint8_t (&mac)[6])
{
    ++s_service.mac_reads;
    const uint8_t chip[6] = {0x24, 0x0A, 0xC4, 0x0F, 0x5e, 0x09};
    std::memcpy(mac, chip, sizeof chip);
    return s_service.mac_err;
}
void SetAccessPointName(const char *ssid) { s_service.ap_name = ssid; }
bool SetAccessPointEnabled(bool on)
{
    s_service.ap_toggles.push_back(on);
    if (!s_service.accept || (on && !s_service.ui.wifi_enabled)) {
        return false;
    }
    s_service.ui.access_point = on;
    return true;
}
bool ReadAccessPointPassword(char *out, size_t size)
{
    std::snprintf(out, size, "%s", s_service.ap_password.c_str());
    return !s_service.ap_password.empty();
}
}  // namespace wifi_service

namespace lvgl_display {
bool Lock(uint32_t)
{
    if (!s_lock_ok) {
        return false;
    }
    ++s_locks;
    return true;
}
void Unlock() { ++s_unlocks; }
}  // namespace lvgl_display

namespace timezone_service {
void SetNetworkConnected(bool connected) { s_network_told.push_back(connected); }
}  // namespace timezone_service

namespace gemini_service {
void SetNetworkState(bool connected) { s_gemini_told.push_back(connected); }
}  // namespace gemini_service

// The setup page's server: whether it runs, and each start and stop asked, with whether the display's lock was held.
namespace web_portal {
esp_err_t Start()
{
    ++s_portal_starts;
    s_portal_locked = s_portal_locked || s_locks != s_unlocks;
    s_portal = s_portal_start_err == ESP_OK;
    return s_portal_start_err;
}
void Stop()
{
    ++s_portal_stops;
    s_portal_locked = s_portal_locked || s_locks != s_unlocks;
    s_portal = false;
}
bool Running() { return s_portal; }
}  // namespace web_portal

extern "C" lv_result_t lv_async_call(lv_async_cb_t cb, void *)
{
    s_async = cb;
    ++s_async_calls;
    return LV_RESULT_OK;
}

namespace folloup {
const SettingsData &Settings() { return s_settings; }
const widgets::DeviceStatus &Status() { return s_status; }
const WifiData &Wifi() { return s_live->read(); }
const TimeData &Time() { return s_time; }
void SetLiveWifi(const LiveWifi *live) { s_live = live; }
namespace time_page {
void Apply(const TimeData &, const widgets::DeviceStatus &) { ++s_time_applies; }
}  // namespace time_page
namespace wifi {
lv_obj_t *Root() { return s_root; }
void Apply(const WifiData &, const widgets::DeviceStatus &) { ++s_applies; }
}  // namespace wifi
namespace settings {
bool StorageChanged()
{
    ++s_settings_changed;
    return false;
}
bool AccessPointFailed()
{
    ++s_ap_failed;
    return true;
}
}  // namespace settings
}  // namespace folloup

namespace {

// --- Helpers ----------------------------------------------------------------------------------------------------------

// The service tells a change, as its handlers' task does, with the state it holds now.
void Tell(ws::State state, const char *detail = "")
{
    s_service.handler(ws::Event{state, detail, s_service.ui}, nullptr);
}

// LVGL's next pass: the drawing handed to it runs.
void Pass()
{
    lv_async_cb_t run = s_async;
    s_async = nullptr;
    if (run != nullptr) {
        run(nullptr);
    }
}

void Joined(const char *ssid, int rssi)
{
    s_service.ui.connected = true;
    s_service.ui.joining = false;
    s_service.ui.ssid = ssid;
    s_service.ui.rssi = rssi;
    s_service.ui.ip_address = "10.0.0.7";
    s_service.ui.netmask = "255.255.255.0";
    Tell(ws::State::kConnected, "10.0.0.7");
}

void JoinFailed(const char *reason)
{
    s_service.ui.connected = false;
    s_service.ui.joining = false;
    s_service.ui.ssid.clear();
    s_service.ui.ip_address.clear();
    s_service.ui.netmask.clear();
    Tell(ws::State::kDisconnected, reason);
}

ws::ScannedNetwork Network(const char *ssid, int rssi, bool secured = true)
{
    return ws::ScannedNetwork{ssid, rssi, secured ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN};
}

std::string Listed(const folloup::WifiData &data, int at)
{
    return at >= 0 && at < data.count ? data.networks[at].ssid : "";
}

// --- The tests --------------------------------------------------------------------------------------------------------

// A service that did not start: the radio off on every screen, and the toggle turns nothing on.
void TestServiceDidNotStart()
{
    s_service.init_err = ESP_ERR_NO_MEM;
    folloup::live_wifi::Start(OnBar);
    Check(s_live != nullptr && !s_live->radio() && !s_live->read().wifi, "a service that did not start: the radio off");
    Check(s_bar.size() == 1 && s_bar.back() == WifiState::kOff, "the bar told off, once");
    Check(s_service.handler == nullptr && s_service.starts == 0, "no handler set, nothing started");
    s_service.accept = false;
    s_live->set_radio(true);
    Check(!s_live->radio() && s_service.toggles.size() == 1, "the toggle asks, the service refuses, the radio stays off");
    Check(!s_live->scan() && !s_live->connect("cafe", "secret12"), "no scan and no join with the radio off");
    s_service.accept = true;
    s_service.toggles.clear();
}

// Started with a saved network: the handler set, the service started, the bar not connected.
void TestStart()
{
    s_service.init_err = ESP_OK;
    s_service.ui.saved_ssid = "home";
    s_service.ui.has_saved_credentials = true;
    s_bar.clear();
    Pass();  // the drawing the start before handed LVGL
    const int settings_changed = s_settings_changed, async_calls = s_async_calls;
    folloup::live_wifi::Start(OnBar);
    Check(s_live->radio() && s_service.handler != nullptr && s_service.starts == 1, "started: the radio on");
    Check(s_settings_changed == settings_changed + 1 && s_async_calls > async_calls,
          "the table installed, Settings and Wi-Fi are told to draw again from it");
    Check(s_bar.size() == 1 && s_bar.back() == WifiState::kNotConnected, "the bar told not connected");
    Check(s_live->saved("home") && !s_live->saved("cafe") && !s_live->saved(nullptr), "the saved network is home");
}

// The scan's networks become the list: no more than ten, the saved one kept, the one joined marked in use.
void TestScanAndList()
{
    Check(s_live->scan() && s_service.scans == 1 && s_live->read().scan == ScanPhase::kRunning, "a scan starts");
    Check(!s_live->scan() && s_service.scans == 1, "a second scan waits for the first");
    std::vector<ws::ScannedNetwork> found;
    const char *names[] = {"n1", "n2", "n3", "n4", "n5", "n6", "n7", "n8", "n9", "n10", "n11"};
    for (int i = 0; i < 11; ++i) {
        found.push_back(Network(names[i], -40 - 3 * i, i != 4));
    }
    found.push_back(Network("home", -85));
    s_service.snapshot = {ws::ScanState::kComplete, found, ESP_OK};
    const uint32_t revision = s_live->read().revision;
    Tell(ws::State::kScanCompleted, "NETWORK_SCAN_COMPLETE");
    const folloup::WifiData listed = s_live->read();
    Check(listed.scan == ScanPhase::kDone && listed.count == 10, "the scan done: ten listed");
    Check(Listed(listed, 0) == "n1" && Listed(listed, 8) == "n9" && Listed(listed, 9) == "home",
          "the saved network takes the tenth place");
    Check(listed.networks[0].signal == 3 && listed.networks[9].signal == 0 && !listed.networks[4].secured,
          "each row's signal and padlock from the scan");
    Check(listed.revision != revision && listed.in_use == -1, "the list's revision moves; none in use");

    Joined("home", -62);
    const folloup::WifiData joined = s_live->read();
    Check(joined.in_use == 9 && s_bar.back() == WifiState::kConnected, "home joined: in use, the bar connected");
    Check(!s_network_told.empty() && s_network_told.back(), "the time service told the network is joined");
    Check(!s_gemini_told.empty() && s_gemini_told.back(), "the Gemini service told so too");
    Joined("hidden", -45);
    const folloup::WifiData hidden = s_live->read();
    Check(Listed(hidden, hidden.in_use) == "hidden" && hidden.in_use == 9 && hidden.networks[9].signal == 3,
          "a network the scan missed is listed in use, in the last place");

    s_service.snapshot = {ws::ScanState::kFailed, {}, ESP_FAIL};
    Check(s_live->scan(), "another scan");
    Tell(ws::State::kScanFailed, "SCAN_FAILED");
    const folloup::WifiData failed = s_live->read();
    Check(failed.scan == ScanPhase::kFailed && failed.count == 1 && Listed(failed, 0) == "hidden",
          "a failed scan lists only the network joined");
}

// A typed password is handed on and its copy wiped; no password joins the saved network, or an open one.
void TestConnect()
{
    s_service.snapshot = {ws::ScanState::kComplete, {Network("cafe", -50), Network("open", -60, false)}, ESP_OK};
    Tell(ws::State::kScanCompleted);
    Check(s_live->connect("cafe", "secret12"), "a join with a typed password");
    Check(s_service.joined_ssid == "cafe" && s_service.joined_password == "secret12" && s_service.joined_save,
          "handed to the service, to be saved on success");
    Check(Wiped("secret12"), "and live_wifi's copy wiped");
    const folloup::WifiData joining = s_live->read();
    Check(joining.connect.phase == ConnectPhase::kStarted && std::strcmp(joining.connect.ssid, "cafe") == 0 &&
              joining.in_use == -1 && s_bar.back() == WifiState::kNotConnected,
          "joining: the request started, the old network left");
    Check(!s_live->connect("open", nullptr) && !s_live->scan(), "no second join and no scan while one runs");

    // An event from before this join is not its outcome; one from it is.
    --s_service.ui.join_generation;
    JoinFailed("AUTH FAILED");
    Check(s_live->read().connect.phase == ConnectPhase::kStarted, "an older join's failure is not this one's");
    ++s_service.ui.join_generation;
    const uint32_t generation = s_live->read().connect.generation;
    JoinFailed("AUTH FAILED");
    const folloup::WifiData failed = s_live->read();
    Check(failed.connect.phase == ConnectPhase::kFailed && failed.connect.failure == ConnectFailure::kPassword &&
              failed.connect.generation == generation + 1 && !failed.connect.told,
          "the join's own failure: the password refused, news to tell");
    Check(!s_network_told.empty() && !s_network_told.back(), "the time service told no network is joined");
    Check(!s_gemini_told.empty() && !s_gemini_told.back(), "the Gemini service told so too");
    s_live->connect_told();
    Check(s_live->read().connect.told, "told once");

    const std::string handed = s_service.joined_password;
    Check(s_live->connect("open", nullptr) && s_service.joined_ssid == "open" && s_service.joined_password.empty() &&
              handed == "secret12",
          "an open network joins with no password");
    Joined("open", -60);
    Check(s_live->read().connect.phase == ConnectPhase::kSucceeded && s_bar.back() == WifiState::kConnected,
          "joined: succeeded, the bar connected");
    Check(!s_live->connect("cafe", nullptr), "a secured network not saved, with no password, does not start");
}

// A refused saved password makes Connect ask for one, until the saved network joins or another is saved.
void TestSavedRefused()
{
    s_service.snapshot = {ws::ScanState::kComplete, {Network("home", -50)}, ESP_OK};
    Tell(ws::State::kScanCompleted);
    const int saved_joins = s_service.saved_joins;
    Check(s_live->connect("home", "") && s_service.saved_joins == saved_joins + 1, "the saved network joins as saved");
    JoinFailed("HANDSHAKE TIMEOUT");
    Check(!s_live->saved("home") && !s_live->connect("home", nullptr) && s_service.saved_joins == saved_joins + 1,
          "its password refused: Connect no longer uses it");
    JoinFailed("BEACON TIMEOUT");
    Check(!s_live->saved("home"), "a later event keeps it refused");
    Check(s_live->connect("home", nullptr) == false && s_live->connect("home", "newpass1"),
          "a typed password joins it");
    Joined("home", -50);
    Check(s_live->saved("home"), "joined, its saved password works again");

    Check(s_live->connect("home", nullptr), "the saved network once more");
    JoinFailed("AUTH FAILED");
    Check(!s_live->saved("home"), "refused again");
    s_service.ui.saved_ssid = "cafe";
    Tell(ws::State::kIdle);
    Check(s_live->saved("cafe"), "another network saved: its password is not taken as refused");
    s_service.ui.saved_ssid = "home";
    Tell(ws::State::kIdle);
}

// Disconnect leaves the network joined, keeps it saved, and is noted for its toast.
void TestDisconnect()
{
    Joined("home", -50);
    const uint32_t generation = s_live->read().disconnect.generation;
    Check(s_live->disconnect() && s_service.disconnects == 1 && !s_service.disconnect_forgets,
          "Disconnect asks the service, keeping the saved network");
    const folloup::WifiData left = s_live->read();
    Check(std::strcmp(left.disconnect.ssid, "home") == 0 && left.disconnect.generation == generation + 1 &&
              !left.disconnect.told && left.in_use == -1 && s_bar.back() == WifiState::kNotConnected,
          "noted for the toast, nothing in use, the bar not connected");
    s_live->disconnect_told();
    Check(s_live->read().disconnect.told, "told once");
    Check(!s_live->disconnect() && s_service.disconnects == 1, "nothing joined: nothing to leave");
    Joined("home", -50);
    s_service.accept = false;
    Check(!s_live->disconnect() && s_live->read().in_use >= 0, "a Disconnect the service refuses changes nothing");
    s_service.accept = true;
}

// What Forget keeps when a step fails: an erase that fails is no Forget, and neither is a leave the service refuses
// after the erase, though the password is gone then; a joined network whose save failed keeps the saved one.
void TestForgetErase()
{
    s_service.ui.saved_ssid = "home";
    Joined("home", -50);
    const uint32_t generation = s_live->read().disconnect.generation;
    const int asked = s_service.disconnects;
    const int erased = s_service.erases;
    s_service.erase_ok = false;
    Check(!s_live->forget("home") && s_service.erases == erased + 1 && s_service.disconnects == asked &&
              s_live->read().in_use >= 0 && s_live->saved("home") &&
              s_live->read().disconnect.generation == generation,
          "an erase that fails: no Forget, still joined and saved, nothing left, no news");
    s_service.erase_ok = true;
    s_service.accept = false;
    Check(!s_live->forget("home") && s_service.erases == erased + 2 && s_service.disconnects == asked + 1 &&
              s_live->read().in_use >= 0 && !s_live->saved("home"),
          "erased, but the leave refused: no Forget, still joined, no longer saved");
    s_service.accept = true;
    Check(s_live->forget("home") && s_service.erases == erased + 2 && !s_service.disconnect_forgets,
          "the next Forget only leaves it: nothing left to erase, the service is not asked to erase on leaving");
    s_service.ui.saved_ssid = "office";  // the join's save failed: another network is still the saved one
    Joined("cafe", -60);
    const int forgets = s_service.forgets;
    Check(s_live->forget("cafe") && s_service.forgets == forgets + 1 && s_service.erases == erased + 2 &&
              !s_service.disconnect_forgets && s_live->saved("office"),
          "a joined network whose save failed: the service is asked, erases nothing, and the saved one is kept");
    s_service.ui.saved_ssid = "home";
    Joined("home", -50);
    JoinFailed("BEACON TIMEOUT");
    s_service.accept = false;
    const int leaves = s_service.disconnects;
    Check(!s_live->forget("home") && s_service.disconnects == leaves + 1 && !s_live->saved("home"),
          "dropped, erased, and the leave refused: no Forget");
    s_service.accept = true;
    Check(s_live->forget("home") && s_service.disconnects == leaves + 2 && s_live->read().disconnect.forgot,
          "the next Forget asks for the leave again, so the dropped network's retrying stands down");
    s_service.ui.saved_ssid = "home";
    Joined("home", -50);
}

// The network in use carries its address and mask for the details page; Forget erases its password, leaves it,
// forgets it at once, and is one news marked as a Forget.
void TestForget()
{
    Joined("home", -50);
    const folloup::WifiData joined = s_live->read();
    Check(std::strcmp(joined.ip_address, "10.0.0.7") == 0 && std::strcmp(joined.netmask, "255.255.255.0") == 0,
          "the network in use: its address and mask");
    Check(s_live->saved("home"), "saved before the Forget");
    const uint32_t generation = joined.disconnect.generation;
    const int erased = s_service.erases;
    Check(s_live->forget("home") && s_service.erases == erased + 1 && !s_service.disconnect_forgets,
          "Forget erases the saved network, then leaves it");
    const folloup::WifiData left = s_live->read();
    Check(std::strcmp(left.disconnect.ssid, "home") == 0 && left.disconnect.generation == generation + 1 &&
              left.disconnect.forgot && !left.disconnect.told,
          "one news, marked as a Forget");
    Check(left.in_use == -1 && left.ip_address[0] == '\0' && left.netmask[0] == '\0' &&
              s_bar.back() == WifiState::kNotConnected,
          "nothing in use: no address, no mask, the bar not connected");
    Check(!s_live->saved("home"), "forgotten at once: Connect asks for a password");
    const int before = s_service.disconnects;
    const int forgets = s_service.forgets;
    Check(s_live->forget("home") && s_service.disconnects == before && s_service.forgets == forgets &&
              s_live->read().disconnect.generation == generation + 2,
          "neither joined nor saved: nothing is kept, the service is not asked, and it is told as forgotten");
    Check(!s_live->forget("") && !s_live->forget(nullptr), "no name: no Forget");
    Check(!s_live->disconnect() && s_live->read().disconnect.forgot &&
              s_live->read().disconnect.generation == generation + 2,
          "nothing joined: Disconnect leaves the Forget's news as it was");
    // A saved network that dropped is still forgotten: it is erased, and its retrying stands down.
    s_service.ui.saved_ssid = "home";
    Joined("home", -50);
    JoinFailed("BEACON TIMEOUT");
    Check(s_live->saved("home") && s_live->read().in_use == -1, "dropped, and still saved");
    Check(s_live->forget("home") && s_service.erases == erased + 2 && s_service.disconnects == before + 1 &&
              !s_service.disconnect_forgets && !s_live->saved("home") && s_live->read().disconnect.forgot,
          "Forget on the dropped network erases it and stands its retrying down; Connect asks for a password");
    // Forget with the radio off still clears the saved network.
    s_service.ui.saved_ssid = "home";
    Joined("home", -50);
    s_live->set_radio(false);
    Check(s_live->forget("home") && s_service.erases == erased + 3 && s_service.disconnects == before + 2 &&
              !s_live->saved("home"),
          "the radio off: Forget still clears the saved network");
    s_live->set_radio(true);
    Joined("home", -50);
    Check(s_live->disconnect() && !s_live->read().disconnect.forgot, "a Disconnect is not a Forget");
    s_service.ui.saved_ssid = "home";
    Joined("home", -50);
}

// The radio's toggle reaches the service only as a change; off lists nothing and ends a join; the access point's
// toggle shows on the bar.
void TestRadio()
{
    s_service.toggles.clear();
    s_live->set_radio(true);
    Check(s_service.toggles.empty(), "on while on: the service is not asked");
    Check(s_live->connect("cafe", "secret12"), "a join");
    s_live->set_radio(false);
    const folloup::WifiData off = s_live->read();
    Check(s_service.toggles.size() == 1 && !off.wifi && off.count == 0 && off.in_use == -1, "off: nothing listed");
    Check(off.connect.phase == ConnectPhase::kIdle && s_bar.back() == WifiState::kOff, "the join ended, the bar off");
    s_service.accept = false;
    s_live->set_radio(true);
    Check(!s_live->radio() && s_service.toggles.size() == 2, "a refused toggle leaves the radio off");
    s_service.accept = true;
    s_live->set_radio(true);
    Check(s_live->radio() && s_bar.back() == WifiState::kNotConnected, "on: the bar not connected");
    s_live->set_access_point(true);
    Check(s_bar.back() == WifiState::kPhoneSetup, "the access point on: the bar shows it");
    const int changed = s_settings_changed;
    s_live->set_radio(false);
    folloup::SettingsData data = {};
    s_live->access_point(&data);
    Check(s_bar.back() == WifiState::kOff && !data.access_point && data.ap_password[0] == '\0',
          "the radio off ends the access point, its password gone from the row");
    Tell(ws::State::kIdle);
    Pass();
    Check(s_settings_changed == changed, "the press drew Settings: the next event does not draw it again");
    s_live->set_radio(true);
}

// Settings' access point row: the network named from the station's MAC at Start, as the old's BuildApSsid named it,
// handed to the service before it starts; the setup page's address; the toggle, asked of the service only as a change,
// held against an older event, and the password shown while it is on (the person, 2026-12-24).
void TestAccessPoint()
{
    folloup::SettingsData data = {};
    s_live->access_point(&data);
    Check(s_service.mac_reads > 0 && std::strcmp(data.ap_name, "Followup-0F5E09") == 0,
          "the access point's name: the prefix and the MAC's last three bytes in upper-case hex");
    Check(s_service.ap_name == "Followup-0F5E09", "and the service is given it");
    Check(std::strcmp(data.ap_address, "192.168.4.1") == 0, "its setup address, the old's ap_url less http://");
    Check(!data.access_point && data.ap_password[0] == '\0', "off: no password on the row");

    s_service.ap_toggles.clear();
    s_live->set_access_point(true);
    s_live->access_point(&data);
    Check(s_service.ap_toggles == std::vector<bool>{true} && data.access_point &&
              std::strcmp(data.ap_password, kStandInAp) == 0,
          "on: the service asked once, the toggle on, the password on the row");
    const int before = s_settings_changed;
    s_service.ui.access_point = false;  // an event the service sent before the press
    Tell(ws::State::kIdle);
    Pass();
    s_live->access_point(&data);
    Check(data.access_point && std::strcmp(data.ap_password, kStandInAp) == 0 && s_settings_changed == before,
          "an event older than the press does not flick the toggle back, nor draw Settings");
    s_service.ui.access_point = true;
    Tell(ws::State::kIdle, "ACCESS_POINT_ON");
    Pass();
    Check(s_settings_changed == before, "the service's on agrees: nothing to draw");
    s_live->set_access_point(true);
    Check(s_service.ap_toggles.size() == 1, "on while on: the service is not asked again");
    s_live->set_access_point(false);
    s_live->access_point(&data);
    Check(!data.access_point && data.ap_password[0] == '\0' && s_bar.back() != WifiState::kPhoneSetup,
          "off: the password gone, the bar back");
}

// A toggle that beats the radio's first start: the service makes the password on its worker, and its event brings it
// to the row; a start that failed turns the toggle back; a refused toggle stays off; a MAC not read leaves the prefix.
void TestAccessPointLate()
{
    folloup::SettingsData data = {};
    s_service.ap_password.clear();
    s_live->set_access_point(true);
    s_live->access_point(&data);
    Check(data.access_point && data.ap_password[0] == '\0', "no password made yet: the row's is empty");
    s_service.ap_password = kStandInAp;
    const int changed = s_settings_changed;
    Tell(ws::State::kIdle, "ACCESS_POINT_ON");
    Pass();
    s_live->access_point(&data);
    Check(std::strcmp(data.ap_password, kStandInAp) == 0 && s_settings_changed == changed + 1,
          "its event lands: the password on the row, and Settings drawn again");
    s_service.ui.access_point = false;
    Tell(ws::State::kIdle, "ACCESS_POINT_FAILED");
    Pass();
    s_live->access_point(&data);
    Check(!data.access_point && data.ap_password[0] == '\0' && s_settings_changed == changed + 1 && s_ap_failed == 1,
          "a start that failed: the toggle back off, Settings drawn again, by the failure's own call and not StorageChanged's");

    s_service.accept = false;
    s_live->set_access_point(true);
    s_live->access_point(&data);
    Check(!data.access_point, "a refused toggle leaves the access point off");
    s_service.accept = true;
    s_service.mac_err = ESP_FAIL;
    folloup::live_wifi::Start(OnBar);
    s_live->access_point(&data);
    Check(std::strcmp(data.ap_name, "Followup") == 0, "a MAC not read: the prefix alone");
    s_service.mac_err = ESP_OK;
    folloup::live_wifi::Start(OnBar);
    s_live->access_point(&data);
    Check(std::strcmp(data.ap_name, "Followup-0F5E09") == 0, "read again at the next start");
}

// A start the person asked that fails is told to Settings once, by the one call that draws the toggle back Off, in the one pass LVGL is handed (MOTION §5);
// an event older than the press, a failure after a newer ask, a toggle that stood Off, and the radio's off tell nothing. Whether Settings tells it or stays silent is settings_lvgl_test's.
void TestAccessPointFailure()
{
    folloup::SettingsData data = {};
    s_service.accept = true;
    s_service.ui.wifi_enabled = true;
    s_live->set_access_point(false);  // the earlier tests' toggle, put Off
    s_service.ui.access_point = false;
    Tell(ws::State::kIdle);
    Pass();

    // The person turns it on and the service says the start failed: one pass, one call, the toggle Off.
    s_live->set_access_point(true);
    s_live->access_point(&data);
    Check(data.access_point, "asked on: the toggle reads On while the ask stands");
    s_service.ui.access_point = false;
    int failed = s_ap_failed, changed = s_settings_changed, calls = s_async_calls;
    Tell(ws::State::kIdle, "ACCESS_POINT_FAILED");
    Check(s_ap_failed == failed && s_async_calls == calls + 1, "the event draws nothing itself: it hands LVGL one drawing");
    Pass();
    s_live->access_point(&data);
    Check(!data.access_point && data.ap_password[0] == '\0', "the failure: the toggle Off, the password gone from the row");
    Check(s_ap_failed == failed + 1 && s_settings_changed == changed,
          "the failure is told to Settings once, in the pass that draws the toggle: no StorageChanged beside it, no second draw");
    Pass();
    Check(s_ap_failed == failed + 1 && s_async == nullptr, "nothing is left for a later pass");

    // Two failure events before LVGL's pass: still one telling.
    s_live->set_access_point(true);
    s_service.ui.access_point = false;
    failed = s_ap_failed;
    Tell(ws::State::kIdle, "ACCESS_POINT_FAILED");
    Tell(ws::State::kIdle, "ACCESS_POINT_FAILED");
    Pass();
    Check(s_ap_failed == failed + 1, "two failure events before one pass: told once");

    // A failure for a toggle that stands Off, a later event of the same kind: nothing to tell.
    Tell(ws::State::kIdle, "ACCESS_POINT_FAILED");
    Pass();
    Check(s_ap_failed == failed + 1, "a failure with the toggle already Off tells nothing");

    // An event older than the press: no failure word, so the ask stands and nothing is told.
    s_live->set_access_point(true);
    s_service.ui.access_point = false;
    failed = s_ap_failed;
    changed = s_settings_changed;
    Tell(ws::State::kIdle);
    Pass();
    s_live->access_point(&data);
    Check(data.access_point && s_ap_failed == failed && s_settings_changed == changed, "an event older than the press: the ask stands, nothing told, nothing drawn");

    // The failure is not yet drawn when the person asks again: the new ask is theirs, and the older failure is not told over it.
    Tell(ws::State::kIdle, "ACCESS_POINT_FAILED");
    s_live->set_access_point(true);
    s_service.ui.access_point = true;
    Pass();
    s_live->access_point(&data);
    Check(data.access_point && s_ap_failed == failed, "a press before the pass takes the failure's telling with it: its own press draws Settings");
    Tell(ws::State::kIdle, "ACCESS_POINT_ON");
    Pass();

    // The radio's off ends the access point: that is the person's own, never a failure. A failure not yet drawn when
    // the person turns the radio off is not told after it.
    failed = s_ap_failed;
    s_live->set_access_point(false);
    s_service.ui.access_point = false;
    Tell(ws::State::kIdle);
    Pass();
    s_live->set_access_point(true);
    s_service.ui.access_point = false;
    Tell(ws::State::kIdle, "ACCESS_POINT_FAILED");
    s_live->set_radio(false);
    Pass();
    Check(s_ap_failed == failed, "a failure still to be drawn when the radio goes off: nothing told");
    s_live->set_radio(true);
    Tell(ws::State::kIdle);
    Pass();
    s_live->set_access_point(true);
    s_service.ui.access_point = true;
    Tell(ws::State::kIdle, "ACCESS_POINT_ON");
    Pass();
    s_live->set_radio(false);
    s_service.ui.access_point = false;
    Tell(ws::State::kIdle);
    Pass();
    Check(s_ap_failed == failed, "the radio off ends the access point: nothing told");
    s_live->set_radio(true);
    Tell(ws::State::kIdle);
    Pass();
}

// The screen is drawn once per pass, only while it is up; a lock not had changes nothing.
void TestDrawing()
{
    Pass();
    const int calls = s_async_calls;
    Tell(ws::State::kIdle);
    Tell(ws::State::kIdle);
    Check(s_async_calls == calls + 1, "two events before a pass hand one drawing to LVGL");
    Pass();
    Check(s_applies == 0, "with the screen down, nothing is drawn");
    int screen = 0;  // LVGL's objects are opaque here: any address stands for the screen's root
    s_root = reinterpret_cast<lv_obj_t *>(&screen);
    Tell(ws::State::kIdle);
    Pass();
    Check(s_applies == 1, "with the screen up, it is drawn");
    s_root = nullptr;
    const int time_before = s_time_applies;
    s_time.connected = !s_time.connected;
    Tell(ws::State::kIdle);
    Tell(ws::State::kIdle);
    Pass();
    Check(s_time_applies == time_before + 1, "Time's Sync follows a change of network in the same pass, once");
    Tell(ws::State::kIdle);
    Pass();
    Check(s_time_applies == time_before + 1, "an event that leaves the network as it was applies nothing to Time");
    s_time.connected = !s_time.connected;
    Tell(ws::State::kIdle);
    Pass();
    Check(s_time_applies == time_before + 2, "the change back is applied too");

    s_lock_ok = false;
    const uint32_t revision = s_live->read().revision;
    s_network_told.clear();
    s_gemini_told.clear();
    Joined("elsewhere", -40);
    s_lock_ok = true;
    Check(s_live->read().revision == revision && s_async == nullptr, "no lock: the event changes nothing");
    Check(s_network_told.size() == 1 && s_network_told.front(), "but the time service still hears the join");
    Check(s_gemini_told.size() == 1 && s_gemini_told.front(), "and so does the Gemini service");
    folloup::live_wifi::Console(nullptr);
    folloup::live_wifi::Console("x");
    Check(s_locks == s_unlocks, "every lock is released");
}

// The stress walk's `wifi ap on|off` is the bench build's alone: in the shipped build only Settings sets the switch.
void TestAccessPointWord()
{
    s_service.ap_toggles.clear();
#ifdef LIVE_WIFI_BENCH_TEST
    // The bench build's: each word asks the service once and answers `@wifi ap <state> asked|refused`, never the
    // access point's password (SECRETS §8).
    const bool radio = s_service.ui.wifi_enabled;
    s_service.ui.wifi_enabled = true;
    const std::string on = ConsoleAnswer("ap on");
    const std::string off = ConsoleAnswer("ap off");
    Check(s_service.ap_toggles == std::vector<bool>({true, false}), "bench: wifi ap on then off ask the service once each");
    Check(on == "@wifi ap on asked\n" && off == "@wifi ap off asked\n", "bench: each word answers asked");
    s_service.ui.wifi_enabled = false;
    const std::string refused = ConsoleAnswer("ap on");
    Check(refused == "@wifi ap on refused\n", "bench: with the radio off, wifi ap on answers refused");
    Check((on + off + refused).find(s_service.ap_password) == std::string::npos || s_service.ap_password.empty(),
          "bench: no answer holds the access point's password");
    s_service.ui.wifi_enabled = radio;
    s_service.ui.access_point = false;
#else
    folloup::live_wifi::Console("ap on");
    folloup::live_wifi::Console("ap off");
    Check(s_service.ap_toggles.empty(), "without CONFIG_FOLLOUP_BENCH_AP_WORD, wifi ap on and off leave the switch alone");
#endif
}

}  // namespace

// The setup page's server follows the access point as each of the service's events holds it, with the radio on: not
// started while it is only asked, started once it is up, asked again by a later event when a start failed (its own
// timer retries between), stopped when the toggle or the radio ends it, and asked with the display's lock never held,
// even when the lock is refused (FOLLOUP_UI_PORT §19, The setup page's server).
void TestSetupPage()
{
    const auto access_point = [](bool asked, bool up) {
        s_service.ui.access_point = asked;
        s_service.ui.access_point_up = up;
    };
    s_service.accept = true;
    s_service.ui.wifi_enabled = true;
    access_point(false, false);
    Tell(ws::State::kIdle, "ACCESS_POINT_OFF");
    s_portal_starts = s_portal_stops = 0;
    s_portal_locked = false;

    access_point(true, false);
    Tell(ws::State::kIdle);
    Check(!s_portal && s_portal_starts == 0, "asked but not up yet: the setup page not started");
    s_portal_stops = 0;
    access_point(true, true);
    Tell(ws::State::kIdle, "ACCESS_POINT_ON");
    Check(s_portal && s_portal_starts == 1, "the access point up: the setup page started");
    Tell(ws::State::kConnected, "10.0.0.7");
    Check(s_portal && s_portal_stops == 0, "a later event while it is up keeps it up");

    web_portal::Stop();
    s_portal_stops = 0;
    s_portal_start_err = ESP_ERR_NO_MEM;
    Tell(ws::State::kIdle);
    Check(!s_portal, "a start that failed leaves it down");
    s_portal_start_err = ESP_OK;
    Tell(ws::State::kIdle);
    Check(s_portal, "and the next event asks again");

    access_point(false, false);
    Tell(ws::State::kIdle, "ACCESS_POINT_OFF");
    Check(!s_portal && s_portal_stops == 1, "the toggle off: the setup page stopped");

    access_point(true, true);
    Tell(ws::State::kIdle, "ACCESS_POINT_ON");
    s_service.ui.wifi_enabled = false;
    Tell(ws::State::kIdle);
    Check(!s_portal, "the radio off, though the access point was up: stopped");

    s_service.ui.wifi_enabled = true;
    s_lock_ok = false;
    Tell(ws::State::kIdle, "ACCESS_POINT_ON");
    Check(s_portal, "the display's lock refused: started all the same");
    access_point(false, false);
    Tell(ws::State::kIdle, "ACCESS_POINT_OFF");
    Check(!s_portal, "and stopped all the same");
    s_lock_ok = true;
    Check(!s_portal_locked, "never asked with the display's lock held");
    Check(s_locks == s_unlocks, "every lock released");
    Pass();
}

int main()
{
    mbedtls_test_zeroize_spy = NoteWiped;
    TestServiceDidNotStart();
    TestStart();
    TestScanAndList();
    TestConnect();
    TestSavedRefused();
    TestDisconnect();
    TestForgetErase();
    TestForget();
    TestRadio();
    TestDrawing();
    TestAccessPointWord();
    TestAccessPoint();
    TestAccessPointLate();
    TestAccessPointFailure();
    TestSetupPage();
    std::printf("live_wifi: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
