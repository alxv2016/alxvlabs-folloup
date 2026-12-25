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
// before it ever starts, so the driver never broadcasts its own open default (Byte 90's PreloadApConfig).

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
// Joins `ssid` with `password` (each under 65 bytes), and on success keeps both in NVS when `save_on_success`. False
// when refused, or when the worker's queue is full.
bool ConnectToNetwork(const std::string &ssid, const std::string &password, bool save_on_success = true);
// Joins the saved network with its saved password, when it is `ssid`; false otherwise.
bool ConnectToSavedNetwork(const std::string &ssid);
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
