// The Wi-Fi service, the earlier firmware's station side ported with its names and logic kept (FOLLOUP_UI_PORT §19,
// slice 4). Public calls set what they ask for under a lock and queue it; one worker task does the radio's work in
// order, and a second hands each change to the one event handler, so a handler never runs on the driver's task.
//
// What changes from the old: a join the person starts ends at its first failure, and only a saved network that drops
// enters the reconnect loop (the person, 2026-12-22); a radio call that fails is logged and returned, never an abort;
// with no saved network the station waits, and no access point starts by itself. The Kconfig's built-in network is
// not ported.
//
// THE ACCESS POINT is Byte 90's, in AP+STA beside the station (the person, 2026-12-24): only Settings' toggle turns it
// on, and never across a reboot. WPA2, named by the caller (SetAccessPointName), with a twelve-character password made
// the first time the radio starts, so the chip's random numbers are true ones, and kept in NVS
// beside the saved network, so a phone that joined once joins again (wifi_rules.h). Turning it on or off switches the
// driver's mode live and leaves the station joined; the radio off ends it. Its config is loaded with the radio down
// before it ever starts, so the driver never broadcasts its own open default (Byte 90's PreloadApConfig). While it is
// up, a join moves the station alone and keeps the radio running, so the devices on it stay joined, and looks for a
// network the last scan heard on that network's channel first (FOLLOUP_UI_PORT §19, The access point: a join beside
// it).

#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "esp_err.h"
#include "esp_wifi_types.h"

namespace wifi_service {

enum class State {
    kIdle,
    kScanning,
    kScanCompleted,
    kScanFailed,
    kConnecting,
    kConnected,
    kDisconnected,
};

enum class ScanState : uint8_t {
    kIdle = 0,
    kRunning,
    kComplete,
    kFailed,
};

struct ScannedNetwork {
    std::string ssid;
    int rssi = 0;
    wifi_auth_mode_t auth_mode = WIFI_AUTH_OPEN;
    uint8_t channel = 0;  // the primary channel it was heard on

    bool IsOpen() const { return auth_mode == WIFI_AUTH_OPEN; }
};

// The scan's networks as the driver lists them, strongest first, hidden ones left out.
struct ScanSnapshot {
    ScanState state = ScanState::kIdle;
    std::vector<ScannedNetwork> networks = {};
    esp_err_t last_error = ESP_OK;
};

struct UiState {
    bool wifi_enabled = true;
    bool connected = false;       // joined and given an address
    bool reconnecting = false;
    bool joining = false;         // a join the person started is running: it ends at its first failure
    uint32_t join_generation = 0; // bumps as each join the person starts begins: an event older than a join is not its outcome
    bool has_saved_credentials = false;
    std::string ssid;             // the network joined, or being joined
    std::string saved_ssid;       // the network NVS keeps, or empty; its password never leaves the service
    std::string ip_address;
    std::string netmask;          // the subnet mask the network gave with the address, dotted; empty when not joined
    int rssi = 0;
    bool access_point = false;    // asked on and not ended: by the toggle off, the radio off or a start that failed
    bool access_point_up = false; // up in the driver, AP+STA with its config set: what a server on it may bind to
    // How the last join the person started failed, or how the network in use was lost once its retries ran out
    // ("RECONNECT_EXHAUSTED"): the Event's detail, and the network it named. Empty once a join begins or one lands, or
    // ForgetNetwork forgets that network;
    // the setup page's wifi.failure and a saved network's rejected are read from it (APP_ARCHITECTURE §10).
    std::string failure;
    std::string failure_ssid;
};

// A change, with why in `detail`: a disconnect's reason ("AUTH FAILED", "AP NOT FOUND", "HANDSHAKE TIMEOUT",
// "CONNECT TIMEOUT", "REASON <n>", ...), the address on kConnected, the network on kConnecting.
struct Event {
    State state = State::kIdle;
    std::string detail;
    UiState ui_state = {};
};

using EventHandler = void (*)(const Event &event, void *context);

// Starts the worker and the handler's task and reads the saved network; touches no radio. Start brings the station up
// and joins the saved network, or waits with none. Both at the firmware's ready step.
esp_err_t Init();
void Start();
void SetEventHandler(EventHandler handler, void *context);
// The radio's toggle: off stops the station and a join; on starts it again and rejoins the saved network. Not kept
// across a reboot, as the old's was not: the radio is on at every boot. False, and nothing changed, when the worker's
// queue is full.
bool SetWifiEnabled(bool enabled);
// When a join's radio work starts. kAfterReply is the setup page's: a timer waits 300 ms first, so the page's answer
// leaves before the station can take the radio off the access point's channel, and starts it only if the join still
// runs and no later one took its place (a second kAfterReply re-arms the timer). The join is running, `joining`, from
// the call either way.
enum class JoinStart : uint8_t { kNow, kAfterReply };
// Joins `ssid` with `password` (each under 65 bytes), and on success keeps both in NVS when `save_on_success`. False
// when refused, or when the worker's queue is full.
bool ConnectToNetwork(const std::string &ssid, const std::string &password, bool save_on_success = true,
                      JoinStart start = JoinStart::kNow);
// Joins the saved network with its saved password, when it is `ssid`; false otherwise.
bool ConnectToSavedNetwork(const std::string &ssid, JoinStart start = JoinStart::kNow);
// Leaves the network; the saved one is forgotten only with `clear_saved_credentials`. The reconnect loop stands down
// until the person joins, scans or turns the radio on again.
bool DisconnectFromNetwork(bool clear_saved_credentials = true);
// Scans every channel; true when a scan starts or one is already running.
bool StartNetworkScan();
// Erases the saved network from NVS now, on the caller's task, which must have an internal-RAM stack (SECRETS §6);
// false when the erase failed, and the network is still saved.
bool ClearSavedCredentials();
// Forgets `ssid`'s password now, on the caller's task, which must have an internal-RAM stack (SECRETS §6): a join's
// save still queued for it is dropped, and when it is the saved network it is erased from NVS. True when nothing of it
// is kept; false when the erase failed and it is still saved. It leaves no network: DisconnectFromNetwork does.
bool ForgetSavedNetwork(const std::string &ssid);
// Forgets `ssid` on the worker, for a caller whose stack is in PSRAM (the setup page's server): its password goes as
// ForgetSavedNetwork's does, and the station leaves it when it is the network joined, being joined or retried. An event
// tells the change. False when the worker's queue is full, and an earlier call still queued keeps its network; a second
// call before the worker runs replaces the first.
bool ForgetNetwork(const std::string &ssid);

// The access point's network name, at most 32 bytes, given before Start: the config loaded with the radio down carries it.
void SetAccessPointName(const char *ssid);
// Settings' Access point toggle. On turns it on beside the station, the radio being on; off leaves AP+STA. Not kept
// across a reboot. False, and nothing changed, when the radio is off for an on, or the worker's queue is full.
bool SetAccessPointEnabled(bool on);
// Whether the access point is asked on: the board stays awake while it is (the earlier firmware's kWifiAccessPoint).
bool IsAccessPointOn();
inline constexpr size_t kAccessPointPasswordLength = 12;  // characters, without the terminator
// The access point's password into `out` (kAccessPointPasswordLength + 1 bytes or more), for the glass, which
// shows it while the access point is on (the person, 2026-12-24; SECRETS §3). False, and `out` empty, until one is
// made: the first time the radio starts.
bool ReadAccessPointPassword(char *out, size_t size);

UiState GetUiState();
ScanSnapshot GetScanSnapshot();
bool IsConnected();
bool IsBusy();
bool HasSavedCredentials();
// The station's MAC, which the earlier firmware's `BuildApSsid` named the access point by (`esp_read_mac`,
// `ESP_MAC_WIFI_STA`): read from the chip, with no radio, so it answers before Init too.
esp_err_t ReadStationMac(uint8_t (&mac)[6]);

const char *StateName(State state);

}  // namespace wifi_service
