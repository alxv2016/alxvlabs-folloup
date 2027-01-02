// The Wi-Fi service's station side, ported from the earlier firmware's wifi_service.cpp with its names and logic kept
// (FOLLOUP_APP §19, Wi-Fi), and its access point, Byte 90's (FOLLOUP_APP §19, The access point). What changes is in the header.

#include "wifi_service.h"

#include <atomic>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <utility>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "mbedtls/platform_util.h"
#include "nvs.h"
#include "wifi_rules.h"

namespace wifi_service {
namespace {

constexpr const char *kTag = "WifiService";
// The old's namespace and keys, so a board the earlier firmware joined rejoins at once (the person's decision,
// 2026-12-22: plain NVS, APP_ARCHITECTURE §8).
constexpr const char *kNvsNamespace = "wifi";
constexpr const char *kSsidKey = "ssid";
constexpr const char *kPasswordKey = "password";
// The access point's password, Byte 90's key in the same namespace: a Forget erases the two keys above, never this one.
constexpr const char *kApPasswordKey = "ap_password";
static_assert(kAccessPointPasswordLength == rules::kApPasswordLength);
// Byte 90's: phones on the access point at once, each holding driver buffers in internal RAM, and the channel it starts
// on before the station joins anything; joined, the driver moves it to the station's channel (one radio, one channel).
constexpr uint8_t kApMaxClients = 4;
constexpr uint8_t kApChannel = 1;
constexpr int kConnectTimeoutSec = 60;
// Automatic reconnects to a saved network that dropped, before the loop stands down and waits for the person: each is
// a full stop, start and connect (the station moved alone while the access point is up), which out of range only
// spends the battery.
constexpr int kMaxReconnectAttempts = rules::kMaxReconnects;
// A scan that never reports: esp_wifi_stop() and esp_wifi_connect() abort one with no WIFI_EVENT_SCAN_DONE.
constexpr int64_t kScanTimeoutUs = 12 * 1000 * 1000;
// esp_wifi_scan_start() refuses with ESP_ERR_WIFI_STATE while the station is still leaving an association.
constexpr int kScanStartAttempts = 5;
constexpr uint32_t kScanStartRetryDelayMs = 100;
// The old's sizes, in bytes as xTaskCreate counts them. The worker writes NVS, so its stack is in internal RAM, as
// xTaskCreate puts it (secrets-handling, SECRETS §6).
constexpr uint32_t kTransitionTaskStackBytes = 8192;
constexpr UBaseType_t kTransitionQueueDepth = 4;
constexpr uint32_t kCallbackTaskStackBytes = 6144;
constexpr size_t kMaxPendingCallbacks = 16;
constexpr UBaseType_t kTaskPriority = 3;  // the old's kPriorityWifi*: under LVGL's task and the input watcher
constexpr size_t kMaxSsidBytes = 32;
constexpr size_t kMaxPasswordBytes = 64;
// JoinStart::kAfterReply's wait, on its own timer so the worker stays free: the setup page's answer is out of the
// radio well within it.
constexpr uint64_t kJoinAfterReplyUs = 300 * 1000;
// The station's config refused while it is still leaving its network (ESP_ERR_WIFI_STATE): tried this many times, a
// disconnect and this wait before each, then the join takes the radio's full restart.
constexpr int kStationConfigTries = 3;
constexpr uint32_t kStationConfigRetryDelayMs = 100;

enum class TransitionRequest : uint8_t {
    kStart,
    kStartStation,
    kDisconnectStation,  // leave the network, keep it saved
    kForgetStation,      // leave it, and clear it from NVS
    kStopWifi,
    kStartScan,
    kSaveCredentials,
    kStartAccessPoint,
    kStopAccessPoint,
    kForgetNetwork,      // ForgetNetwork's: s_forget_ssid's password, and the station off it
};

struct Credentials {
    std::string ssid;
    std::string password;

    bool valid() const { return !ssid.empty(); }
};

// A password's copy is wiped before its memory goes back (SECRETS §5).
void Wipe(std::string *text)
{
    if (text != nullptr && !text->empty()) {
        mbedtls_platform_zeroize(text->data(), text->size());
        text->clear();
    }
}

void Wipe(Credentials *credentials)
{
    if (credentials != nullptr) {
        Wipe(&credentials->password);
        credentials->ssid.clear();
    }
}

bool s_initialized = false;
bool s_stack_initialized = false;
bool s_wifi_enabled = true;
bool s_connected = false;
bool s_suppress_disconnect_event = false;
bool s_reconnecting = false;
// A join the person started: it ends at its first failure, with no reconnect (the person, 2026-12-22).
bool s_join_pending = false;
uint32_t s_join_generation = 0;
// The join s_join_timer is armed for; kNoAfterReply once its start is queued or a disconnect ends it. Join
// generations start at 1, so 0 never matches a live join.
constexpr uint32_t kNoAfterReply = 0;
uint32_t s_after_reply_generation = kNoAfterReply;
// Consecutive failed reconnects, and whether the loop stood down. Reset by the person's intent (a join, a scan, the
// radio's toggle) or a join that lands.
int s_reconnect_attempts = 0;
bool s_reconnect_suspended = false;
bool s_persist_active_credentials_on_success = false;
int s_rssi = 0;
std::string s_current_ssid;
std::string s_ip_address;
std::string s_netmask;
Credentials s_saved_credentials;
Credentials s_active_credentials;
Credentials s_credentials_to_save;
std::string s_forget_ssid;  // ForgetNetwork's network, until the worker takes it
std::string s_failure;      // UiState's failure and failure_ssid
std::string s_failure_ssid;
ScanSnapshot s_scan_snapshot = {};
std::mutex s_state_mutex;
std::mutex s_callback_mutex;
std::mutex s_store_mutex;  // a join's save and a Forget, one at a time; taken before s_state_mutex, never inside it
std::deque<Event> s_pending_events;
EventHandler s_event_handler = nullptr;
void *s_event_context = nullptr;
QueueHandle_t s_transition_queue = nullptr;
TaskHandle_t s_callback_task = nullptr;
esp_timer_handle_t s_connect_timer = nullptr;
esp_timer_handle_t s_scan_timeout_timer = nullptr;
esp_timer_handle_t s_join_timer = nullptr;  // JoinStart::kAfterReply's wait
esp_netif_t *s_sta_netif = nullptr;
// The access point: asked on (the toggle's, which UiState reports), and up (the driver in AP+STA, which every start of the
// radio keeps). Its netif is made the first time it is turned on, then kept. Its name and password are under the state
// lock; the password is NVS's from Init, or made at the radio's first start (MakeApPasswordEarly).
bool s_ap_wanted = false;
bool s_ap_up = false;
char s_ap_name[kMaxSsidBytes + 1] = "";
char s_ap_password[kAccessPointPasswordLength + 1] = "";
esp_netif_t *s_ap_netif = nullptr;
bool s_ap_dns_offered = false;  // its DHCP server offers the access point's own address as the DNS (OfferApDns)

// Logs a radio call that failed; the old aborted the board here. ESP_ERR_INVALID_STATE is a call already done.
bool Ok(esp_err_t err, const char *operation)
{
    if (err == ESP_OK || err == ESP_ERR_INVALID_STATE) {
        return true;
    }
    ESP_LOGE(kTag, "%s failed: %s", operation, esp_err_to_name(err));
    return false;
}

// esp_wifi_stop()'s answers that mean the radio is already stopped.
bool Stopped(esp_err_t err)
{
    return err == ESP_OK || err == ESP_ERR_WIFI_NOT_INIT || err == ESP_ERR_WIFI_NOT_STARTED;
}

UiState BuildUiStateLocked()
{
    return UiState{
        .wifi_enabled = s_wifi_enabled,
        .connected = s_connected,
        .reconnecting = s_reconnecting,
        .joining = s_join_pending,
        .join_generation = s_join_generation,
        .has_saved_credentials = s_saved_credentials.valid(),
        .ssid = s_current_ssid,
        .saved_ssid = s_saved_credentials.ssid,
        .ip_address = s_ip_address,
        .netmask = s_netmask,
        .rssi = s_rssi,
        .access_point = s_ap_wanted,
        .access_point_up = s_ap_up,
        .failure = s_failure,
        .failure_ssid = s_failure_ssid,
    };
}

// A failure for UiState, or none with an empty `detail`. Under the state lock.
void NoteFailureLocked(const std::string &detail, const std::string &ssid)
{
    s_failure = detail;
    s_failure_ssid = detail.empty() ? std::string() : ssid;
}

// The driver's mode for every start of the radio: AP+STA while the access point is up, so a rejoin or a scan keeps it.
wifi_mode_t StationMode()
{
    std::lock_guard<std::mutex> lock(s_state_mutex);
    return s_ap_up ? WIFI_MODE_APSTA : WIFI_MODE_STA;
}

// Not joined: no address, mask or signal. Under the state lock.
void ClearAddressLocked()
{
    s_ip_address.clear();
    s_netmask.clear();
    s_rssi = 0;
}

void CallbackTask(void *)
{
    while (true) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        while (true) {
            Event event = {};
            EventHandler handler = nullptr;
            void *context = nullptr;
            {
                std::lock_guard<std::mutex> lock(s_callback_mutex);
                if (s_pending_events.empty()) {
                    break;
                }
                event = std::move(s_pending_events.front());
                s_pending_events.pop_front();
                handler = s_event_handler;
                context = s_event_context;
            }
            if (handler != nullptr) {
                handler(event, context);
            }
        }
    }
}

void Notify(State state, const std::string &detail = {})
{
    if (s_callback_task == nullptr) {
        return;
    }
    Event event = {};
    event.state = state;
    event.detail = detail;
    {
        std::lock_guard<std::mutex> state_lock(s_state_mutex);
        event.ui_state = BuildUiStateLocked();
    }
    {
        std::lock_guard<std::mutex> lock(s_callback_mutex);
        if (s_pending_events.size() >= kMaxPendingCallbacks) {
            s_pending_events.pop_front();
        }
        s_pending_events.push_back(std::move(event));
    }
    xTaskNotifyGive(s_callback_task);
}

// The old's words for a disconnect's reason, with the newer driver's reasons for the same causes: a refused password
// can end the four-way handshake, and a network the scan missed can be any of the NO_AP_FOUND reasons.
std::string DisconnectReasonToString(uint8_t reason)
{
    switch (static_cast<wifi_err_reason_t>(reason)) {
    case WIFI_REASON_AUTH_FAIL:
        return "AUTH FAILED";
    case WIFI_REASON_NO_AP_FOUND:
    case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY:
    case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD:
    case WIFI_REASON_NO_AP_FOUND_IN_RSSI_THRESHOLD:
        return "AP NOT FOUND";
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
        return "HANDSHAKE TIMEOUT";
    case WIFI_REASON_ASSOC_FAIL:
        return "ASSOC FAILED";
    case WIFI_REASON_BEACON_TIMEOUT:
        return "BEACON TIMEOUT";
    default:
        break;
    }
    char detail[24] = {};
    std::snprintf(detail, sizeof(detail), "REASON %d", reason);
    return detail;
}

// The station's config; the caller wipes it once the driver has its copy. A `channel` the network was heard on starts
// the search there and ends it at the first match (WIFI_FAST_SCAN), so the radio leaves the access point's channel
// least; a network gone from it is still found on the others. 0 searches every channel for the strongest.
void ConfigureStationConfig(const Credentials &credentials, uint8_t channel, wifi_config_t *config)
{
    *config = {};
    std::strncpy(reinterpret_cast<char *>(config->sta.ssid), credentials.ssid.c_str(), sizeof(config->sta.ssid));
    std::strncpy(reinterpret_cast<char *>(config->sta.password), credentials.password.c_str(),
                 sizeof(config->sta.password));
    config->sta.scan_method = channel != 0 ? WIFI_FAST_SCAN : WIFI_ALL_CHANNEL_SCAN;
    config->sta.channel = channel;
    config->sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
    config->sta.failure_retry_cnt = 0;
    config->sta.pmf_cfg.capable = true;
    config->sta.pmf_cfg.required = false;
}

bool LoadString(nvs_handle_t handle, const char *key, std::string *out)
{
    size_t size = 0;
    esp_err_t err = nvs_get_str(handle, key, nullptr, &size);
    if (err != ESP_OK || size <= 1) {
        out->clear();
        return false;
    }
    std::string value(size, '\0');
    err = nvs_get_str(handle, key, value.data(), &size);
    if (err != ESP_OK) {
        Wipe(&value);
        out->clear();
        return false;
    }
    if (!value.empty() && value.back() == '\0') {
        value.pop_back();
    }
    Wipe(out);
    *out = std::move(value);
    return true;
}

// NVS's network, or none: the old's built-in Kconfig network is not ported (SECRETS §2).
void ReloadSavedCredentials()
{
    Credentials credentials = {};
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READONLY, &handle) == ESP_OK) {
        LoadString(handle, kSsidKey, &credentials.ssid);
        LoadString(handle, kPasswordKey, &credentials.password);
        nvs_close(handle);
    }
    std::lock_guard<std::mutex> lock(s_state_mutex);
    Wipe(&s_saved_credentials);
    s_saved_credentials = std::move(credentials);
    if (!s_active_credentials.valid()) {
        s_active_credentials = s_saved_credentials;
    }
}

// On the worker, whose stack is in internal RAM, after a join landed (SECRETS §6).
bool SaveCredentials(const Credentials &credentials)
{
    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open(kNvsNamespace, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "Failed to open NVS for Wi-Fi credentials: %s", esp_err_to_name(err));
        return false;
    }
    err = nvs_set_str(handle, kSsidKey, credentials.ssid.c_str());
    if (err == ESP_OK) {
        err = nvs_set_str(handle, kPasswordKey, credentials.password.c_str());
    }
    if (err == ESP_OK) {
        err = nvs_commit(handle);
    }
    nvs_close(handle);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "Failed to save Wi-Fi credentials: %s", esp_err_to_name(err));
        return false;
    }
    std::lock_guard<std::mutex> lock(s_state_mutex);
    Wipe(&s_saved_credentials);
    s_saved_credentials = credentials;
    return true;
}

bool ClearCredentialsFromNvs()
{
    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open(kNvsNamespace, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "Failed to open NVS to clear Wi-Fi credentials: %s", esp_err_to_name(err));
        return false;
    }
    err = nvs_erase_key(handle, kSsidKey);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        err = ESP_OK;
    }
    if (err == ESP_OK) {
        const esp_err_t password_err = nvs_erase_key(handle, kPasswordKey);
        if (password_err != ESP_OK && password_err != ESP_ERR_NVS_NOT_FOUND) {
            err = password_err;
        }
    }
    if (err == ESP_OK) {
        err = nvs_commit(handle);
    }
    nvs_close(handle);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "Failed to clear Wi-Fi credentials: %s", esp_err_to_name(err));
        return false;
    }
    std::lock_guard<std::mutex> lock(s_state_mutex);
    Wipe(&s_saved_credentials);
    return true;
}

// The network the station joins: the one being joined, else the saved one.
Credentials ResolveStationCredentialsLocked()
{
    return s_active_credentials.valid() ? s_active_credentials : s_saved_credentials;
}

bool QueueTransition(TransitionRequest request)
{
    if (s_transition_queue == nullptr) {
        return false;
    }
    if (xQueueSend(s_transition_queue, &request, 0) != pdPASS) {
        ESP_LOGW(kTag, "Wi-Fi transition queue full");
        return false;
    }
    return true;
}

void HandleWifiEvent(int32_t event_id, void *event_data);
void HandleIpEvent(int32_t event_id, void *event_data);

void OnWifiEvent(void *, esp_event_base_t, int32_t event_id, void *event_data)
{
    HandleWifiEvent(event_id, event_data);
}

void OnIpEvent(void *, esp_event_base_t, int32_t event_id, void *event_data)
{
    HandleIpEvent(event_id, event_data);
}

// A join the person started ends: the loop stands down and the saved network stays the one the station would rejoin.
// Under the state lock.
void EndJoinLocked()
{
    s_join_pending = false;
    s_reconnect_suspended = true;
    s_persist_active_credentials_on_success = false;
    Wipe(&s_active_credentials);
}

void OnWifiConnectTimeout(void *)
{
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        s_reconnecting = false;
        s_connected = false;
        ClearAddressLocked();
        if (s_join_pending) {
            NoteFailureLocked("CONNECT TIMEOUT", s_current_ssid);
            EndJoinLocked();
        }
    }
    const esp_err_t err = esp_wifi_disconnect();
    if (err != ESP_OK && err != ESP_ERR_WIFI_NOT_INIT && err != ESP_ERR_WIFI_NOT_STARTED && err != ESP_ERR_WIFI_CONN) {
        ESP_LOGW(kTag, "esp_wifi_disconnect after timeout failed: %s", esp_err_to_name(err));
    }
    ESP_LOGW(kTag, "Wi-Fi connect timeout");
    Notify(State::kDisconnected, "CONNECT TIMEOUT");
}

// --- The access point (Byte 90's, the person, 2026-12-24) --------------------------------------------------------------

bool InitializeStack();

// NVS's password, at Init, so the glass can show it the moment the toggle turns on. One that is not ApPasswordOf's
// shape is left: the radio's first start makes another (MakeApPasswordEarly).
void LoadApPassword()
{
    char stored[kAccessPointPasswordLength + 2] = {};  // one more than a password, so a longer value is refused whole
    size_t size = sizeof stored;
    nvs_handle_t handle = 0;
    bool loaded = false;
    if (nvs_open(kNvsNamespace, NVS_READONLY, &handle) == ESP_OK) {
        loaded = nvs_get_str(handle, kApPasswordKey, stored, &size) == ESP_OK && rules::ApPasswordValid(stored);
        nvs_close(handle);
    }
    std::lock_guard<std::mutex> lock(s_state_mutex);
    std::memcpy(s_ap_password, loaded ? stored : "", loaded ? sizeof s_ap_password : 1);  // a valid one is 12 long
    mbedtls_platform_zeroize(stored, sizeof stored);
}

// A password from the chip's random numbers: true ones only while the radio runs (Byte 90's EnsureApPassword), so
// the worker calls this after the radio has started, and the preload's stand-in, made with it down, is never told.
void MakeApPassword(char (&out)[kAccessPointPasswordLength + 1])
{
    unsigned char random[kAccessPointPasswordLength];
    esp_fill_random(random, sizeof random);
    rules::ApPasswordOf(random, out);
    mbedtls_platform_zeroize(random, sizeof random);
}

// The stored password, or a new one made and stored, into `out`. A save that fails keeps the new one for this session,
// and the next boot makes another, which the glass then shows. On the worker, whose stack is in internal RAM (SECRETS §6).
void EnsureApPassword(char (&out)[kAccessPointPasswordLength + 1])
{
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        if (s_ap_password[0] != '\0') {
            std::memcpy(out, s_ap_password, sizeof out);
            return;
        }
    }
    MakeApPassword(out);
    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open(kNvsNamespace, NVS_READWRITE, &handle);
    if (err == ESP_OK) {
        err = nvs_set_str(handle, kApPasswordKey, out);
        if (err == ESP_OK) {
            err = nvs_commit(handle);
        }
        nvs_close(handle);
    }
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "the access point's password was not saved: %s", esp_err_to_name(err));
    } else {
        ESP_LOGI(kTag, "made the access point's password");
    }
    std::lock_guard<std::mutex> lock(s_state_mutex);
    std::memcpy(s_ap_password, out, sizeof s_ap_password);
}

// The password made as soon as the radio first runs, on the worker, so the first turn-on of the access point shows it
// at once on Settings rather than an empty line until the worker has made it. Nothing once one is stored.
void MakeApPasswordEarly()
{
    char password[kAccessPointPasswordLength + 1] = {};
    EnsureApPassword(password);
    mbedtls_platform_zeroize(password, sizeof password);
}

// The access point's whole config, WPA2 always; the caller wipes it once the driver has its copy (SECRETS §5).
void MakeApConfig(const char *ssid, const char *password, wifi_config_t *config)
{
    *config = {};
    const size_t ssid_len = strnlen(ssid, sizeof config->ap.ssid);  // 32 bytes, with no terminator when full
    std::memcpy(config->ap.ssid, ssid, ssid_len);
    config->ap.ssid_len = static_cast<uint8_t>(ssid_len);
    std::snprintf(reinterpret_cast<char *>(config->ap.password), sizeof config->ap.password, "%s", password);
    config->ap.channel = kApChannel;
    config->ap.authmode = WIFI_AUTH_WPA2_PSK;
    config->ap.max_connection = kApMaxClients;
    config->ap.pmf_cfg.required = false;
}

// What a phone sees of the access point: name, password, security, room. Not the channel, which the driver moves to the
// station's after a join, so comparing it would restart the access point each time (Byte 90's SameApConfig).
bool SameApConfig(const wifi_config_t &a, const wifi_config_t &b)
{
    return a.ap.ssid_len == b.ap.ssid_len && std::memcmp(a.ap.ssid, b.ap.ssid, a.ap.ssid_len) == 0 &&
           std::strncmp(reinterpret_cast<const char *>(a.ap.password), reinterpret_cast<const char *>(b.ap.password),
                        sizeof a.ap.password) == 0 &&
           a.ap.authmode == b.ap.authmode && a.ap.max_connection == b.ap.max_connection &&
           a.ap.pmf_cfg.required == b.ap.pmf_cfg.required;
}

// THE ACCESS POINT'S CONFIG IS IN THE DRIVER BEFORE IT EVER STARTS. Putting AP in the mode while the radio runs starts
// it at once on whatever config the driver holds, which with nothing set is the driver's open "ESP_xxxxxx" (Byte 90
// measured 7 ms of it). So, with the radio still down, the mode goes to AP+STA, takes our config, and goes back to
// STA, which starts nothing. With no password made yet the config carries a stand-in nobody is told, which the first
// turn-on replaces: WPA2 either way, never open. False only when the mode did not come back to STA: the radio's start
// would then raise an access point nobody asked for.
bool PreloadApConfig()
{
    char name[kMaxSsidBytes + 1] = {};
    char password[kAccessPointPasswordLength + 1] = {};
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        std::memcpy(name, s_ap_name, sizeof name);
        std::memcpy(password, s_ap_password, sizeof password);
    }
    if (password[0] == '\0') {
        MakeApPassword(password);
    }
    wifi_config_t config;
    MakeApConfig(name, password, &config);
    mbedtls_platform_zeroize(password, sizeof password);
    esp_err_t err = name[0] == '\0' ? ESP_ERR_INVALID_STATE : esp_wifi_set_mode(WIFI_MODE_APSTA);
    if (err == ESP_OK) {
        err = esp_wifi_set_config(WIFI_IF_AP, &config);
    }
    mbedtls_platform_zeroize(&config, sizeof config);
    wifi_mode_t mode = WIFI_MODE_NULL;
    if (!Ok(esp_wifi_set_mode(WIFI_MODE_STA), "esp_wifi_set_mode") || esp_wifi_get_mode(&mode) != ESP_OK ||
        mode != WIFI_MODE_STA) {
        ESP_LOGE(kTag, "the access point's preload left the driver out of station mode");
        return false;
    }
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "the access point's config was not preloaded: %s", esp_err_to_name(err));
    }
    return true;
}

// lwIP's DHCP server adds the DNS option to its offers only with this bit set (OFFER_DNS in dhcpserver.h).
constexpr uint8_t kOfferDns = 0x02;

// The access point's DHCP server offers its own address as the DNS, so a phone that joins asks the setup page's DNS
// and its captive check lands on the page (FOLLOUP_APP §19, The setup page's server). The option is set only with
// the server stopped, and the server is started again whatever else failed, or no phone gets an address. Once a netif.
void OfferApDns(esp_netif_t *netif)
{
    esp_netif_ip_info_t info = {};
    if (!Ok(esp_netif_get_ip_info(netif, &info), "esp_netif_get_ip_info")) {
        return;
    }
    const esp_err_t stopped = esp_netif_dhcps_stop(netif);
    bool ok = stopped == ESP_OK || stopped == ESP_ERR_ESP_NETIF_DHCP_ALREADY_STOPPED;
    uint8_t offer = kOfferDns;
    ok = ok && Ok(esp_netif_dhcps_option(netif, ESP_NETIF_OP_SET, ESP_NETIF_DOMAIN_NAME_SERVER, &offer, sizeof offer),
                  "esp_netif_dhcps_option");
    esp_netif_dns_info_t dns = {};
    dns.ip.type = ESP_IPADDR_TYPE_V4;
    dns.ip.u_addr.ip4.addr = info.ip.addr;
    ok = ok && Ok(esp_netif_set_dns_info(netif, ESP_NETIF_DNS_MAIN, &dns), "esp_netif_set_dns_info");
    const esp_err_t started = esp_netif_dhcps_start(netif);
    if (started != ESP_OK && started != ESP_ERR_ESP_NETIF_DHCP_ALREADY_STARTED) {
        ESP_LOGE(kTag, "the access point's DHCP server did not start: %s", esp_err_to_name(started));
        ok = false;
    }
    s_ap_dns_offered = ok;
}

// The toggle's on, on the worker: the radio running first (the password needs its random numbers), the netif and its
// DNS offer, the password, then the driver's mode switched live, so the station stays joined. The config is set only
// when it differs from the preloaded one, so with a password stored the access point starts once.
esp_err_t RaiseAccessPoint()
{
    if (!Ok(esp_wifi_start(), "esp_wifi_start")) {
        return ESP_FAIL;
    }
    if (s_ap_netif == nullptr && (s_ap_netif = esp_netif_create_default_wifi_ap()) == nullptr) {
        return ESP_ERR_NO_MEM;
    }
    if (!s_ap_dns_offered) {
        OfferApDns(s_ap_netif);
    }
    char password[kAccessPointPasswordLength + 1] = {};
    EnsureApPassword(password);
    char name[kMaxSsidBytes + 1] = {};
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        std::memcpy(name, s_ap_name, sizeof name);
    }
    wifi_config_t config;
    MakeApConfig(name, password, &config);
    mbedtls_platform_zeroize(password, sizeof password);
    esp_err_t err = esp_wifi_set_mode(WIFI_MODE_APSTA);
    if (err == ESP_OK) {
        wifi_config_t current = {};
        const bool same = esp_wifi_get_config(WIFI_IF_AP, &current) == ESP_OK && SameApConfig(config, current);
        mbedtls_platform_zeroize(&current, sizeof current);
        err = same ? ESP_OK : esp_wifi_set_config(WIFI_IF_AP, &config);
    }
    mbedtls_platform_zeroize(&config, sizeof config);
    return err;
}

void StartAccessPointNow()
{
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        if (!s_ap_wanted || s_ap_up) {
            return;  // turned off again since it was asked, or already up
        }
    }
    const esp_err_t err = !InitializeStack()             ? ESP_FAIL
                          : !GetUiState().wifi_enabled ? ESP_ERR_INVALID_STATE
                                                       : RaiseAccessPoint();
    char name[kMaxSsidBytes + 1] = {};
    {
        // An off asked while it rose is still queued, and takes it down: only a failure ends the toggle here.
        std::lock_guard<std::mutex> lock(s_state_mutex);
        s_ap_up = err == ESP_OK;
        s_ap_wanted = s_ap_wanted && s_ap_up;
        std::memcpy(name, s_ap_name, sizeof name);
    }
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "the access point did not start: %s", esp_err_to_name(err));
        (void)esp_wifi_set_mode(WIFI_MODE_STA);
        Notify(State::kIdle, "ACCESS_POINT_FAILED");
        return;
    }
    ESP_LOGI(kTag, "access point \"%s\" on", name);
    Notify(State::kIdle, "ACCESS_POINT_ON");
}

// The toggle's off, on the worker: the driver leaves AP+STA live, and the station carries on.
void StopAccessPointNow()
{
    bool up = false;
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        if (s_ap_wanted) {
            return;  // turned on again since it was asked
        }
        up = s_ap_up;
        s_ap_up = false;
    }
    if (up) {
        (void)Ok(esp_wifi_set_mode(WIFI_MODE_STA), "esp_wifi_set_mode");
        ESP_LOGI(kTag, "access point off");
    }
    Notify(State::kIdle, "ACCESS_POINT_OFF");
}

// The netif, the driver and the event handlers, once, on the worker. False when any of it failed: the station stays
// down and says so, and the next request tries again.
bool InitializeStack()
{
    if (s_stack_initialized) {
        return true;
    }
    if (!Ok(esp_netif_init(), "esp_netif_init") ||
        !Ok(esp_event_loop_create_default(), "esp_event_loop_create_default")) {
        return false;
    }
    if (s_sta_netif == nullptr) {
        s_sta_netif = esp_netif_create_default_wifi_sta();
        if (s_sta_netif == nullptr) {
            ESP_LOGE(kTag, "esp_netif_create_default_wifi_sta failed");
            return false;
        }
    }
    wifi_init_config_t wifi_init = WIFI_INIT_CONFIG_DEFAULT();
    if (!Ok(esp_wifi_init(&wifi_init), "esp_wifi_init") ||
        !Ok(esp_wifi_set_storage(WIFI_STORAGE_RAM), "esp_wifi_set_storage") ||  // the service keeps the network (SECRETS §13)
        !Ok(esp_wifi_set_ps(WIFI_PS_NONE), "esp_wifi_set_ps") ||               // the old's: power save off
        !PreloadApConfig() ||  // before the handlers: a retry after it fails would register them twice
        !Ok(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, OnWifiEvent, nullptr, nullptr),
            "register WIFI_EVENT") ||
        !Ok(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, OnIpEvent, nullptr, nullptr),
            "register IP_EVENT")) {
        return false;
    }
    s_stack_initialized = true;
    return true;
}

// Ends a scan the driver will never report on, and returns whether there was one: every path that stops the station
// resolves it, or StartNetworkScan's "already running" would drop every later scan.
bool ResolveInFlightScan(esp_err_t reason)
{
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        if (s_scan_snapshot.state != ScanState::kRunning) {
            return false;
        }
        s_scan_snapshot.state = ScanState::kFailed;
        s_scan_snapshot.last_error = reason;
        s_scan_snapshot.networks.clear();
    }
    if (s_scan_timeout_timer != nullptr) {
        (void)esp_timer_stop(s_scan_timeout_timer);
    }
    ESP_LOGW(kTag, "Network scan aborted: %s", esp_err_to_name(reason));
    Notify(State::kScanFailed, "SCAN_FAILED");
    return true;
}

void OnScanTimeout(void *)
{
    if (ResolveInFlightScan(ESP_ERR_TIMEOUT)) {
        ESP_LOGW(kTag, "Network scan timed out without a SCAN_DONE event");
    }
}

void StopWifiNow()
{
    ResolveInFlightScan(ESP_ERR_INVALID_STATE);
    (void)esp_timer_stop(s_connect_timer);
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        s_suppress_disconnect_event = true;
        s_reconnecting = false;
        s_connected = false;
        s_current_ssid.clear();
        ClearAddressLocked();
        if (s_join_pending) {
            EndJoinLocked();  // the radio's toggle ends a join with it
        }
        // And the access point: the next start of the radio is the station's alone, unless the radio was turned on
        // again and the access point asked since, both still queued behind this stop.
        s_ap_wanted = s_ap_wanted && s_wifi_enabled;
        s_ap_up = false;
    }
    if (s_stack_initialized) {
        const esp_err_t err = esp_wifi_stop();
        if (!Stopped(err)) {
            ESP_LOGE(kTag, "esp_wifi_stop failed: %s", esp_err_to_name(err));
        }
    }
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        s_suppress_disconnect_event = false;
    }
    Notify(State::kIdle);
}

// The station brought down and up again with no network to join: it waits.
void WaitWithNoNetwork()
{
    (void)esp_timer_stop(s_connect_timer);
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        s_suppress_disconnect_event = true;
        s_reconnecting = false;
        s_connected = false;
        s_current_ssid.clear();
        ClearAddressLocked();
    }
    const esp_err_t stop = esp_wifi_stop();
    if (!Stopped(stop)) {
        ESP_LOGE(kTag, "esp_wifi_stop failed: %s", esp_err_to_name(stop));
    }
    const bool started =
        Ok(esp_wifi_set_mode(StationMode()), "esp_wifi_set_mode") && Ok(esp_wifi_start(), "esp_wifi_start");
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        s_suppress_disconnect_event = false;
    }
    Notify(State::kDisconnected, started ? "NO_CREDENTIALS" : "START FAILED");
    if (started) {
        MakeApPasswordEarly();
    }
}

// A join failed before it reached the radio: told as a disconnect, and a person's join ends.
void FailStart(const char *what)
{
    (void)esp_timer_stop(s_connect_timer);
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        s_suppress_disconnect_event = false;
        s_reconnecting = false;
        s_connected = false;
        if (s_join_pending) {
            NoteFailureLocked("START FAILED", s_current_ssid);
            EndJoinLocked();
        }
    }
    ESP_LOGE(kTag, "Wi-Fi join did not start: %s", what);
    Notify(State::kDisconnected, "START FAILED");
}

// The channel the last scan heard `ssid` on, the strongest first; 0 when it did not hear it. Under the state lock.
uint8_t HeardChannelLocked(const std::string &ssid)
{
    for (const ScannedNetwork &network : s_scan_snapshot.networks) {
        if (network.ssid == ssid) {
            return network.channel;
        }
    }
    return 0;
}

// The station off its network and given `config` with the radio left running in AP+STA, so the devices on the access
// point stay joined (a stop would drop them all). False, for the radio's full restart, when the radio is not in AP+STA
// or the driver still refuses the config after kStationConfigTries.
// `linked`: the station was joined or mid-attempt, so it leaves first; a rejoin after a drop finds it idle and sends
// nothing, as a disconnect then could post a DISCONNECTED the retry loop would count as another drop.
bool MoveStationOnly(wifi_config_t *config, bool linked)
{
    wifi_mode_t mode = WIFI_MODE_NULL;
    if (esp_wifi_get_mode(&mode) != ESP_OK || mode != WIFI_MODE_APSTA) {
        return false;
    }
    for (int attempt = 0; attempt < kStationConfigTries; ++attempt) {
        if (attempt > 0) {
            vTaskDelay(pdMS_TO_TICKS(kStationConfigRetryDelayMs));
        }
        // Its DISCONNECTED arrives later as ASSOC_LEAVE, which the join's drop rule does not count (wifi_rules.h). A
        // refusal means the station is still busy, so a retry leaves first whatever `linked` said.
        if (linked || attempt > 0) {
            const esp_err_t leave = esp_wifi_disconnect();
            if (leave != ESP_OK && leave != ESP_ERR_WIFI_CONN) {
                ESP_LOGW(kTag, "esp_wifi_disconnect failed: %s", esp_err_to_name(leave));
            }
        }
        const esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, config);
        if (err == ESP_OK) {
            return true;
        }
        if (err != ESP_ERR_WIFI_STATE) {
            ESP_LOGW(kTag, "esp_wifi_set_config failed: %s", esp_err_to_name(err));
            return false;
        }
    }
    ESP_LOGW(kTag, "The station's config is still refused; the radio restarts for the join");
    return false;
}

// The driver given the station's config for `credentials`, its own DISCONNECTED told quiet until the caller lifts it.
// With the access point up the station moves alone (MoveStationOnly); otherwise, or when that is refused or a scan is
// still running, the radio restarts. False when the driver refused, for FailStart.
bool PrepareStation(const Credentials &credentials, bool scan_was_running)
{
    const bool attempt_in_flight = esp_timer_is_active(s_connect_timer);  // armed from esp_wifi_connect to its outcome
    (void)esp_timer_stop(s_connect_timer);
    bool ap_up = false;
    bool linked = false;
    uint8_t channel = 0;
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        linked = s_connected || attempt_in_flight;
        s_suppress_disconnect_event = true;
        s_reconnecting = false;
        s_connected = false;
        s_active_credentials = credentials;
        s_current_ssid = credentials.ssid;
        ClearAddressLocked();
        ap_up = s_ap_up;
        channel = ap_up ? HeardChannelLocked(credentials.ssid) : 0;  // with no access point, every channel as before
    }
    wifi_config_t station_config = {};
    ConfigureStationConfig(credentials, channel, &station_config);
    const bool moved = ap_up && !scan_was_running && MoveStationOnly(&station_config, linked);
    bool configured = moved;
    if (!moved) {
        const esp_err_t stop = esp_wifi_stop();
        if (!Stopped(stop)) {
            ESP_LOGE(kTag, "esp_wifi_stop failed: %s", esp_err_to_name(stop));
        }
        configured = Ok(esp_wifi_set_mode(StationMode()), "esp_wifi_set_mode") &&
                     Ok(esp_wifi_set_config(WIFI_IF_STA, &station_config), "esp_wifi_set_config");
    }
    mbedtls_platform_zeroize(&station_config, sizeof station_config);  // the driver keeps its own copy (SECRETS §5)
    return configured && (moved || Ok(esp_wifi_start(), "esp_wifi_start"));
}

void StartStationAttempt()
{
    // A scan the driver is still running: only the radio's restart ends it with no SCAN_DONE to come.
    const bool scan_was_running = ResolveInFlightScan(ESP_ERR_INVALID_STATE);
    if (!InitializeStack()) {
        FailStart("the stack");
        return;
    }
    ReloadSavedCredentials();
    if (!GetUiState().wifi_enabled) {
        StopWifiNow();
        return;
    }
    Credentials credentials;
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        credentials = ResolveStationCredentialsLocked();
    }
    if (!credentials.valid()) {
        WaitWithNoNetwork();  // the old started its access point here; it waits for a scan and a join instead
        return;
    }
    const bool prepared = PrepareStation(credentials, scan_was_running);
    Wipe(&credentials.password);
    if (!prepared) {
        FailStart("the radio");
        return;
    }
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        s_suppress_disconnect_event = false;
    }
    Notify(State::kConnecting, credentials.ssid);
    if (!Ok(esp_timer_start_once(s_connect_timer, kConnectTimeoutSec * 1000000ULL), "esp_timer_start_once") ||
        !Ok(esp_wifi_connect(), "esp_wifi_connect")) {
        FailStart("esp_wifi_connect");
        return;
    }
    MakeApPasswordEarly();  // after the join is under way, which it does not delay
}

void DisconnectStationNow(bool clear_saved_credentials)
{
    ResolveInFlightScan(ESP_ERR_INVALID_STATE);
    (void)esp_timer_stop(s_connect_timer);
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        s_suppress_disconnect_event = true;
        s_reconnecting = false;
        // A disconnect the person asked for is not undone by the reconnect loop: STA_DISCONNECTED arrives later, on
        // the event loop's task, so the loop stands down here.
        s_reconnect_suspended = true;
        s_reconnect_attempts = 0;
        s_join_pending = false;
    }
    const esp_err_t err = esp_wifi_disconnect();
    if (err != ESP_OK && err != ESP_ERR_WIFI_NOT_INIT && err != ESP_ERR_WIFI_NOT_STARTED && err != ESP_ERR_WIFI_CONN) {
        ESP_LOGW(kTag, "esp_wifi_disconnect failed: %s", esp_err_to_name(err));
    }
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        s_connected = false;
        s_current_ssid.clear();
        ClearAddressLocked();
        Wipe(&s_active_credentials);
        s_persist_active_credentials_on_success = false;
        s_suppress_disconnect_event = false;
    }
    if (clear_saved_credentials) {
        std::lock_guard<std::mutex> store(s_store_mutex);
        ClearCredentialsFromNvs();  // its result unread: the app forgets with ForgetSavedNetwork, which reports it
    }
    Notify(State::kDisconnected, clear_saved_credentials ? "DISCONNECTED" : "DISCONNECTED_TEMP");
}

// The station up for a scan, beside the access point when it is up. A join in flight is ended first, a network joined
// is kept: the driver refuses a scan while connecting, not while connected, and the screen scans each time it opens.
esp_err_t PrepareStationForScan()
{
    if (!GetUiState().connected) {
        const esp_err_t err = esp_wifi_disconnect();
        if (err != ESP_OK && err != ESP_ERR_WIFI_NOT_INIT && err != ESP_ERR_WIFI_NOT_STARTED && err != ESP_ERR_WIFI_CONN) {
            ESP_LOGW(kTag, "esp_wifi_disconnect before scan failed: %s", esp_err_to_name(err));
        }
    }
    wifi_mode_t current_mode = WIFI_MODE_NULL;
    esp_err_t err = esp_wifi_get_mode(&current_mode);
    if (err != ESP_OK) {
        return err;
    }
    const wifi_mode_t mode = StationMode();
    if (current_mode != mode) {
        err = esp_wifi_stop();
        if (!Stopped(err)) {
            return err;
        }
        err = esp_wifi_set_mode(mode);
        if (err != ESP_OK) {
            return err;
        }
    }
    err = esp_wifi_start();
    return err == ESP_ERR_INVALID_STATE ? ESP_OK : err;
}

// An active scan of every channel, the hidden networks left out; tried again while the station is still leaving.
esp_err_t StartScanRetrying()
{
    wifi_scan_config_t scan_config = {};
    scan_config.show_hidden = false;
    scan_config.scan_type = WIFI_SCAN_TYPE_ACTIVE;
    scan_config.scan_time.active.min = 30;
    scan_config.scan_time.active.max = 80;
    scan_config.home_chan_dwell_time = 30;
    esp_err_t err = ESP_OK;
    for (int attempt = 0; attempt < kScanStartAttempts; ++attempt) {
        err = esp_wifi_scan_start(&scan_config, false);
        if (err != ESP_ERR_WIFI_STATE) {
            break;
        }
        ESP_LOGI(kTag, "Scan start deferred; station still busy (attempt %d/%d)", attempt + 1, kScanStartAttempts);
        vTaskDelay(pdMS_TO_TICKS(kScanStartRetryDelayMs));
    }
    return err;
}

// On the worker, so a scan never interleaves with a reconnect's stop, start and connect. StartNetworkScan has put the
// snapshot in kRunning and stood the loop down when not joined; this does the radio's work.
void StartNetworkScanNow()
{
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        if (s_scan_snapshot.state != ScanState::kRunning) {
            ESP_LOGI(kTag, "Queued network scan is stale; skipping");
            return;
        }
    }
    if (!InitializeStack()) {
        ResolveInFlightScan(ESP_FAIL);
        return;
    }
    esp_err_t err = PrepareStationForScan();
    if (err == ESP_OK) {
        err = StartScanRetrying();
    }
    if (err != ESP_OK) {
        ResolveInFlightScan(err);
        return;
    }
    ESP_LOGI(kTag, "Network scan started");
}

void SaveJoinedCredentials()
{
    Credentials credentials;
    {
        // Held through the write, so a Forget on another task waits for it, or drops it before it starts.
        std::lock_guard<std::mutex> store(s_store_mutex);
        {
            std::lock_guard<std::mutex> lock(s_state_mutex);
            credentials = s_credentials_to_save;  // copied, then wiped (SECRETS §5)
            Wipe(&s_credentials_to_save);
        }
        if (credentials.valid() && !SaveCredentials(credentials)) {
            ESP_LOGW(kTag, "Connected but failed to persist Wi-Fi credentials");
        }
    }
    Wipe(&credentials);
    Notify(State::kConnected, GetUiState().ip_address);
}

// ForgetNetwork's work, on the worker, whose stack is in internal RAM (SECRETS §6): ForgetSavedNetwork's drop and
// erase, then the station off the network when it is the one joined, being joined or retried — told by the leave's
// event, else by one of its own, so the saved network's change reaches the handler either way.
void ForgetNetworkNow()
{
    std::string ssid;
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        ssid.swap(s_forget_ssid);
    }
    if (ssid.empty()) {
        return;  // a second ForgetNetwork's request: the first took its network
    }
    if (!ForgetSavedNetwork(ssid)) {
        ESP_LOGW(kTag, "Forget: the saved network was not erased");
    }
    bool leave = false;
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        leave = (s_connected || s_join_pending || s_reconnecting) && s_current_ssid == ssid;
        if (s_failure_ssid == ssid) {
            NoteFailureLocked({}, {});  // a forgotten network's failure is no longer news
        }
    }
    if (leave) {
        DisconnectStationNow(false);
        return;
    }
    Notify(State::kIdle, "FORGOTTEN");
}

void HandleTransitionRequest(TransitionRequest request)
{
    switch (request) {
    case TransitionRequest::kStartScan:
        StartNetworkScanNow();
        break;
    case TransitionRequest::kStart:
    case TransitionRequest::kStartStation:
        StartStationAttempt();
        break;
    case TransitionRequest::kDisconnectStation:
        DisconnectStationNow(false);
        break;
    case TransitionRequest::kForgetStation:
        DisconnectStationNow(true);
        break;
    case TransitionRequest::kStopWifi:
        StopWifiNow();
        break;
    case TransitionRequest::kSaveCredentials:
        SaveJoinedCredentials();
        break;
    case TransitionRequest::kStartAccessPoint:
        StartAccessPointNow();
        break;
    case TransitionRequest::kStopAccessPoint:
        StopAccessPointNow();
        break;
    case TransitionRequest::kForgetNetwork:
        ForgetNetworkNow();
        break;
    }
}

void TransitionWorker(void *)
{
    TransitionRequest request = TransitionRequest::kStopWifi;
    while (true) {
        if (xQueueReceive(s_transition_queue, &request, portMAX_DELAY) == pdTRUE) {
            HandleTransitionRequest(request);
        }
    }
}

void FailScanLocked(esp_err_t status)
{
    s_scan_snapshot.state = ScanState::kFailed;
    s_scan_snapshot.last_error = status;
    s_scan_snapshot.networks.clear();
}

void HandleScanDoneEvent(void *event_data)
{
    if (s_scan_timeout_timer != nullptr) {
        (void)esp_timer_stop(s_scan_timeout_timer);
    }
    const auto *event = static_cast<wifi_event_sta_scan_done_t *>(event_data);
    uint16_t ap_count = 0;
    esp_err_t status = esp_wifi_scan_get_ap_num(&ap_count);
    std::vector<wifi_ap_record_t> raw_records;
    if (status == ESP_OK && ap_count > 0) {
        raw_records.resize(ap_count);
        uint16_t count_to_copy = ap_count;
        status = esp_wifi_scan_get_ap_records(&count_to_copy, raw_records.data());
        ap_count = count_to_copy;
    }
    if (status != ESP_OK) {
        {
            std::lock_guard<std::mutex> lock(s_state_mutex);
            FailScanLocked(status);
        }
        Notify(State::kScanFailed, "SCAN_FAILED");
        return;
    }
    std::vector<ScannedNetwork> networks;
    networks.reserve(ap_count);
    for (uint16_t index = 0; index < ap_count; ++index) {
        const wifi_ap_record_t &record = raw_records[index];
        if (record.ssid[0] == '\0') {
            continue;
        }
        networks.push_back({
            .ssid = std::string(reinterpret_cast<const char *>(record.ssid),
                                strnlen(reinterpret_cast<const char *>(record.ssid), sizeof(record.ssid))),
            .rssi = record.rssi,
            .auth_mode = record.authmode,
            .channel = record.primary,
        });
    }
    const bool success = event != nullptr && event->status == 0;
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        s_scan_snapshot.state = success ? ScanState::kComplete : ScanState::kFailed;
        s_scan_snapshot.last_error = success ? ESP_OK : ESP_FAIL;
        s_scan_snapshot.networks = std::move(networks);
    }
    Notify(success ? State::kScanCompleted : State::kScanFailed, success ? "NETWORK_SCAN_COMPLETE" : "SCAN_FAILED");
}

// What a drop decided, under the state lock, for the telling after it.
struct DropOutcome {
    rules::DropAction action = rules::DropAction::kIgnore;
    int attempt = 0;
    std::string ssid;
};

// The drop's rule applied to the state, under the state lock (wifi_rules.h). The station leaving the network it was
// on, to join another, posts ASSOC_LEAVE on the event loop's task, which can land after the join lifted the
// suppression: it is not the join's failure.
DropOutcome ApplyDropLocked(const wifi_event_sta_disconnected_t *event)
{
    Credentials credentials = ResolveStationCredentialsLocked();
    DropOutcome drop;
    drop.action = rules::OnDrop({
        .told_quiet = s_suppress_disconnect_event,
        .join_pending = s_join_pending,
        .assoc_leave = event != nullptr && event->reason == WIFI_REASON_ASSOC_LEAVE,
        .radio_on = s_wifi_enabled,
        .has_network = credentials.valid(),
        .reconnecting = s_reconnecting,
        .stood_down = s_reconnect_suspended,
        .attempts = s_reconnect_attempts,
    });
    drop.ssid = credentials.ssid;
    Wipe(&credentials);
    if (drop.action == rules::DropAction::kIgnore) {
        return drop;
    }
    s_connected = false;
    ClearAddressLocked();
    // The drop is the attempt's outcome: its timer stops whatever comes next, so a retry's start reads the station as
    // idle (no leave sent, PrepareStation) and a give-up hears no timeout a minute later.
    (void)esp_timer_stop(s_connect_timer);
    // The failure under the same lock as the drop, so a join begun after it cannot be stamped with it.
    if (drop.action == rules::DropAction::kJoinEnded) {
        EndJoinLocked();
        NoteFailureLocked(event != nullptr ? DisconnectReasonToString(event->reason) : "DISCONNECTED", drop.ssid);
    } else if (drop.action == rules::DropAction::kGiveUp) {
        s_reconnect_suspended = true;
        NoteFailureLocked("RECONNECT_EXHAUSTED", drop.ssid);
    } else if (drop.action == rules::DropAction::kRetry) {
        ++s_reconnect_attempts;
        s_reconnecting = true;
    }
    drop.attempt = s_reconnect_attempts;
    return drop;
}

void HandleDisconnectedEvent(void *event_data)
{
    const auto *event = static_cast<wifi_event_sta_disconnected_t *>(event_data);
    DropOutcome drop;
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        drop = ApplyDropLocked(event);
    }
    if (drop.action == rules::DropAction::kIgnore) {
        return;
    }
    const std::string reason = event != nullptr ? DisconnectReasonToString(event->reason) : "DISCONNECTED";
    const char *ssid = drop.ssid.empty() ? "<unknown>" : drop.ssid.c_str();
    Notify(State::kDisconnected, drop.action == rules::DropAction::kGiveUp ? "RECONNECT_EXHAUSTED" : reason);
    if (drop.action == rules::DropAction::kJoinEnded) {
        ESP_LOGW(kTag, "Wi-Fi join to ssid=%s failed: %s", drop.ssid.c_str(), reason.c_str());
    } else if (drop.action == rules::DropAction::kGiveUp) {
        ESP_LOGW(kTag, "Wi-Fi reconnect gave up after %d attempts to ssid=%s; waiting for a scan, join or Wi-Fi toggle",
                 kMaxReconnectAttempts, ssid);
    } else if (drop.action == rules::DropAction::kRetry) {
        ESP_LOGI(kTag, "Wi-Fi disconnected; scheduling reconnect %d/%d to ssid=%s", drop.attempt, kMaxReconnectAttempts,
                 ssid);
        if (!QueueTransition(TransitionRequest::kStartStation)) {
            std::lock_guard<std::mutex> lock(s_state_mutex);
            s_reconnecting = false;
            ESP_LOGW(kTag, "Wi-Fi reconnect queue request failed");
        }
    }
}

void HandleWifiEvent(int32_t event_id, void *event_data)
{
    if (event_id == WIFI_EVENT_SCAN_DONE) {
        HandleScanDoneEvent(event_data);
    } else if (event_id == WIFI_EVENT_STA_DISCONNECTED) {
        HandleDisconnectedEvent(event_data);
    } else if (event_id == WIFI_EVENT_AP_STACONNECTED && event_data != nullptr) {
        // A device on the access point, by its association id only: its MAC names a person's phone (SECRETS §8).
        ESP_LOGI(kTag, "access point: a device joined (aid %u)",
                 static_cast<unsigned>(static_cast<const wifi_event_ap_staconnected_t *>(event_data)->aid));
    } else if (event_id == WIFI_EVENT_AP_STADISCONNECTED && event_data != nullptr) {
        ESP_LOGI(kTag, "access point: a device left (aid %u)",
                 static_cast<unsigned>(static_cast<const wifi_event_ap_stadisconnected_t *>(event_data)->aid));
    }
}

// Joined: the timer stops, the loop resets, and a join the person started is saved on the worker, which then tells
// kConnected; a rejoin tells it here.
void HandleIpEvent(int32_t event_id, void *event_data)
{
    if (event_id != IP_EVENT_STA_GOT_IP || event_data == nullptr) {
        return;
    }
    const auto *event = static_cast<ip_event_got_ip_t *>(event_data);
    char ip_address[32] = {};
    std::snprintf(ip_address, sizeof(ip_address), IPSTR, IP2STR(&event->ip_info.ip));
    char netmask[32] = {};
    std::snprintf(netmask, sizeof(netmask), IPSTR, IP2STR(&event->ip_info.netmask));
    int rssi = 0;
    wifi_ap_record_t ap_info = {};
    if (esp_wifi_sta_get_ap_info(&ap_info) == ESP_OK) {
        rssi = ap_info.rssi;
    }
    (void)esp_timer_stop(s_connect_timer);
    bool persist = false;
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        s_reconnecting = false;
        s_reconnect_attempts = 0;
        s_reconnect_suspended = false;
        s_join_pending = false;
        s_connected = true;
        NoteFailureLocked({}, {});
        s_ip_address = ip_address;
        s_netmask = netmask;
        s_rssi = rssi;
        if (s_persist_active_credentials_on_success && s_active_credentials.valid()) {
            Wipe(&s_credentials_to_save);
            s_credentials_to_save = s_active_credentials;
            persist = true;
            s_persist_active_credentials_on_success = false;
        }
    }
    if (persist) {
        if (QueueTransition(TransitionRequest::kSaveCredentials)) {
            return;
        }
        std::lock_guard<std::mutex> lock(s_state_mutex);
        Wipe(&s_credentials_to_save);
        ESP_LOGW(kTag, "Connected, but the save was not queued; the network is not saved");
    }
    Notify(State::kConnected, ip_address);
}

esp_err_t CreateTimer(esp_timer_cb_t callback, const char *name, esp_timer_handle_t *out)
{
    const esp_timer_create_args_t args = {
        .callback = callback,
        .arg = nullptr,
        .dispatch_method = ESP_TIMER_TASK,
        .name = name,
        .skip_unhandled_events = true,
    };
    return esp_timer_create(&args, out);
}

// A join asked for by the person, under the state lock: the radio comes on, the loop resets, and its first failure
// ends it.
void BeginJoinLocked(Credentials credentials, bool save_on_success)
{
    s_wifi_enabled = true;
    Wipe(&s_active_credentials);
    s_current_ssid = credentials.ssid;
    // Copied, then wiped: a short password moved would leave its bytes in the moved-from string (SECRETS §5).
    s_active_credentials = credentials;
    Wipe(&credentials);
    s_persist_active_credentials_on_success = save_on_success;
    s_reconnect_attempts = 0;
    s_reconnect_suspended = false;
    s_join_pending = true;
    NoteFailureLocked({}, {});
    ++s_join_generation;
}

// A kAfterReply join marks itself as the one s_join_timer is armed for; a join started now leaves the mark, so the
// timer of an earlier one it replaced finds a later generation and stands down. Under the state lock.
void NoteStartLocked(JoinStart start)
{
    if (start == JoinStart::kAfterReply) {
        s_after_reply_generation = s_join_generation;
    }
}

// s_join_timer, on the esp_timer task: the kAfterReply join's radio work goes to the worker, unless the join ended, a
// disconnect cleared the mark, or a later join took its place in the wait. The mark is spent on the start it queues,
// so a fire that straddles a second page join's re-arm starts the join once. A full queue ends it as a start that
// failed, told.
void OnJoinAfterReply(void *)
{
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        if (!s_join_pending || s_join_generation != s_after_reply_generation) {
            return;
        }
        s_after_reply_generation = kNoAfterReply;
        if (QueueTransition(TransitionRequest::kStartStation)) {
            return;
        }
        NoteFailureLocked("START FAILED", s_current_ssid);
        EndJoinLocked();
    }
    ESP_LOGE(kTag, "Wi-Fi join did not start: the queue");
    Notify(State::kDisconnected, "START FAILED");
}

// The join just begun goes to the worker, at once or when s_join_timer fires; a second kAfterReply re-arms the one
// timer, so only the latest starts. A full queue, or a timer that will not arm, ends it at once, its password wiped,
// and tells the caller.
bool QueueJoin(JoinStart start)
{
    if (start == JoinStart::kAfterReply) {
        (void)esp_timer_stop(s_join_timer);
        if (esp_timer_start_once(s_join_timer, kJoinAfterReplyUs) == ESP_OK) {
            return true;
        }
    } else if (QueueTransition(TransitionRequest::kStartStation)) {
        return true;
    }
    std::lock_guard<std::mutex> lock(s_state_mutex);
    EndJoinLocked();
    return false;
}

// What a failed Init made is given back, so a later Init starts clean.
esp_err_t UndoInit(esp_err_t err, TaskHandle_t worker)
{
    if (worker != nullptr) {
        vTaskDelete(worker);
    }
    if (s_transition_queue != nullptr) {
        vQueueDelete(s_transition_queue);
        s_transition_queue = nullptr;
    }
    for (esp_timer_handle_t *timer : {&s_connect_timer, &s_scan_timeout_timer, &s_join_timer}) {
        if (*timer != nullptr) {
            (void)esp_timer_delete(*timer);
            *timer = nullptr;
        }
    }
    return err;
}

}  // namespace

esp_err_t Init()
{
    if (s_initialized) {
        return ESP_OK;
    }
    if (const esp_err_t err = CreateTimer(OnWifiConnectTimeout, "wifi_connect_timer", &s_connect_timer); err != ESP_OK) {
        return UndoInit(err, nullptr);
    }
    if (const esp_err_t err = CreateTimer(OnScanTimeout, "wifi_scan_timer", &s_scan_timeout_timer); err != ESP_OK) {
        return UndoInit(err, nullptr);
    }
    if (const esp_err_t err = CreateTimer(OnJoinAfterReply, "wifi_join_timer", &s_join_timer); err != ESP_OK) {
        return UndoInit(err, nullptr);
    }
    s_transition_queue = xQueueCreate(kTransitionQueueDepth, sizeof(TransitionRequest));
    if (s_transition_queue == nullptr) {
        return UndoInit(ESP_ERR_NO_MEM, nullptr);
    }
    // Unpinned, as every task of this firmware is; the old pinned both to its system core. Both stacks internal: the
    // worker saves and forgets networks in NVS, and the callbacks run the listeners' code: none writes NVS today, and
    // internal keeps a listener free to save (APP_ARCHITECTURE §11).
    TaskHandle_t worker = nullptr;
    if (xTaskCreate(TransitionWorker, "wifi_transition", kTransitionTaskStackBytes, nullptr, kTaskPriority, &worker) !=
        pdPASS) {
        return UndoInit(ESP_ERR_NO_MEM, nullptr);
    }
    if (xTaskCreate(CallbackTask, "wifi_callbacks", kCallbackTaskStackBytes, nullptr, kTaskPriority, &s_callback_task) !=
        pdPASS) {
        s_callback_task = nullptr;
        return UndoInit(ESP_ERR_NO_MEM, worker);
    }
    ReloadSavedCredentials();
    LoadApPassword();
    s_initialized = true;
    ESP_LOGI(kTag, "Wi-Fi service initialized; %s", HasSavedCredentials() ? "a network is saved" : "no network saved");
    return ESP_OK;
}

void Start()
{
    if (!s_initialized && Init() != ESP_OK) {
        return;
    }
    if (!QueueTransition(TransitionRequest::kStart)) {
        ESP_LOGE(kTag, "Wi-Fi start was not queued");
    }
}

void SetEventHandler(EventHandler handler, void *context)
{
    std::lock_guard<std::mutex> lock(s_callback_mutex);
    s_event_handler = handler;
    s_event_context = context;
}

// A toggle the worker never hears is undone, so the switch and the radio never disagree. Off ends the access point.
bool SetWifiEnabled(bool enabled)
{
    bool was_enabled = false;
    bool was_ap = false;
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        was_enabled = s_wifi_enabled;
        was_ap = s_ap_wanted;
        s_wifi_enabled = enabled;
        s_ap_wanted = s_ap_wanted && enabled;
        s_reconnect_attempts = 0;
        s_reconnect_suspended = false;
    }
    if (QueueTransition(enabled ? TransitionRequest::kStart : TransitionRequest::kStopWifi)) {
        return true;
    }
    std::lock_guard<std::mutex> lock(s_state_mutex);
    s_wifi_enabled = was_enabled;
    s_ap_wanted = was_ap;
    return false;
}

void SetAccessPointName(const char *ssid)
{
    std::lock_guard<std::mutex> lock(s_state_mutex);
    std::snprintf(s_ap_name, sizeof s_ap_name, "%s", ssid != nullptr ? ssid : "");
}

// The toggle is asked here, so UiState reads it at once; the worker raises it or takes it down in order, after a start of
// the radio queued before it. A request the worker never hears is undone.
bool SetAccessPointEnabled(bool on)
{
    bool was = false;
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        if (on && !s_wifi_enabled) {
            return false;
        }
        was = s_ap_wanted;
        s_ap_wanted = on;
    }
    if (QueueTransition(on ? TransitionRequest::kStartAccessPoint : TransitionRequest::kStopAccessPoint)) {
        return true;
    }
    std::lock_guard<std::mutex> lock(s_state_mutex);
    s_ap_wanted = was;
    return false;
}

bool IsAccessPointOn()
{
    std::lock_guard<std::mutex> lock(s_state_mutex);
    return s_ap_wanted;
}

bool ReadAccessPointPassword(char *out, size_t size)
{
    if (out == nullptr || size == 0) {
        return false;
    }
    std::lock_guard<std::mutex> lock(s_state_mutex);
    if (s_ap_password[0] == '\0' || size <= kAccessPointPasswordLength) {
        out[0] = '\0';
        return false;
    }
    std::memcpy(out, s_ap_password, kAccessPointPasswordLength + 1);
    return true;
}

bool ConnectToNetwork(const std::string &ssid, const std::string &password, bool save_on_success, JoinStart start)
{
    if (ssid.empty() || ssid.size() > kMaxSsidBytes || password.size() >= kMaxPasswordBytes + 1) {
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        BeginJoinLocked({.ssid = ssid, .password = password}, save_on_success);
        NoteStartLocked(start);
    }
    return QueueJoin(start);
}

bool ConnectToSavedNetwork(const std::string &ssid, JoinStart start)
{
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        if (!s_saved_credentials.valid() || s_saved_credentials.ssid != ssid) {
            return false;
        }
        BeginJoinLocked(s_saved_credentials, false);  // already saved
        NoteStartLocked(start);
    }
    return QueueJoin(start);
}

// The retrying stands down here, as the person asks, not when the worker gets to it: a drop handled on the event
// loop's task in between would otherwise queue a rejoin behind the Disconnect. A page join still in its wait stands
// down here too, so its timer, firing while the worker is busy, queues no start behind the Disconnect.
bool DisconnectFromNetwork(bool clear_saved_credentials)
{
    bool was_suspended = false;
    bool was_reconnecting = false;
    uint32_t was_after_reply = kNoAfterReply;
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        was_suspended = s_reconnect_suspended;
        was_reconnecting = s_reconnecting;
        was_after_reply = s_after_reply_generation;
        s_reconnect_suspended = true;
        s_reconnecting = false;
        s_after_reply_generation = kNoAfterReply;
    }
    if (QueueTransition(clear_saved_credentials ? TransitionRequest::kForgetStation
                                                : TransitionRequest::kDisconnectStation)) {
        return true;
    }
    std::lock_guard<std::mutex> lock(s_state_mutex);
    s_reconnect_suspended = was_suspended;
    s_reconnecting = was_reconnecting;
    if (s_after_reply_generation == kNoAfterReply) {  // a page join begun in between keeps its own mark
        s_after_reply_generation = was_after_reply;
    }
    return false;
}

bool StartNetworkScan()
{
    bool preempt_connection = false;
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        if (!s_wifi_enabled) {
            return false;
        }
        if (s_scan_snapshot.state == ScanState::kRunning) {
            return true;  // that scan answers this request
        }
        // Not joined, the scan leaves the join in flight, which would abort the scan with no SCAN_DONE: the loop
        // stands down until the person joins or turns the radio on; a join landing re-arms it. Joined, nothing stops.
        preempt_connection = !s_connected;
        if (preempt_connection) {
            s_reconnect_suspended = true;
            s_reconnecting = false;
            if (s_join_pending) {
                EndJoinLocked();
            }
        }
        s_scan_snapshot.state = ScanState::kRunning;
        s_scan_snapshot.last_error = ESP_OK;
        s_scan_snapshot.networks.clear();
    }
    if (preempt_connection) {
        (void)esp_timer_stop(s_connect_timer);
    }
    if (s_scan_timeout_timer != nullptr) {
        (void)esp_timer_stop(s_scan_timeout_timer);
        if (const esp_err_t err = esp_timer_start_once(s_scan_timeout_timer, kScanTimeoutUs); err != ESP_OK) {
            ESP_LOGW(kTag, "Scan watchdog arm failed: %s", esp_err_to_name(err));
        }
    }
    if (!QueueTransition(TransitionRequest::kStartScan)) {
        ResolveInFlightScan(ESP_ERR_NO_MEM);
        return false;
    }
    Notify(State::kScanning, "NETWORK_SCAN");
    return true;
}

bool ClearSavedCredentials()
{
    std::lock_guard<std::mutex> store(s_store_mutex);
    return ClearCredentialsFromNvs();
}

bool ForgetSavedNetwork(const std::string &ssid)
{
    std::lock_guard<std::mutex> store(s_store_mutex);
    bool saved = false;
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        if (s_credentials_to_save.ssid == ssid) {
            Wipe(&s_credentials_to_save);  // a join's save still queued: it finds nothing to write
        }
        saved = s_saved_credentials.valid() && s_saved_credentials.ssid == ssid;
    }
    return !saved || ClearCredentialsFromNvs();
}

bool ForgetNetwork(const std::string &ssid)
{
    if (ssid.empty()) {
        return false;
    }
    std::string before;
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        before = s_forget_ssid;  // an earlier ask still queued, which a refusal here must not drop
        s_forget_ssid = ssid;
    }
    if (QueueTransition(TransitionRequest::kForgetNetwork)) {
        return true;
    }
    std::lock_guard<std::mutex> lock(s_state_mutex);
    if (s_forget_ssid == ssid) {
        s_forget_ssid = before;
    }
    return false;
}

UiState GetUiState()
{
    std::lock_guard<std::mutex> lock(s_state_mutex);
    return BuildUiStateLocked();
}

ScanSnapshot GetScanSnapshot()
{
    std::lock_guard<std::mutex> lock(s_state_mutex);
    return s_scan_snapshot;
}

bool IsConnected()
{
    std::lock_guard<std::mutex> lock(s_state_mutex);
    return s_connected;
}

bool IsBusy()
{
    std::lock_guard<std::mutex> lock(s_state_mutex);
    return s_scan_snapshot.state == ScanState::kRunning || s_join_pending || s_reconnecting;
}

bool HasSavedCredentials()
{
    std::lock_guard<std::mutex> lock(s_state_mutex);
    return s_saved_credentials.valid();
}

esp_err_t ReadStationMac(uint8_t (&mac)[6])
{
    return esp_read_mac(mac, ESP_MAC_WIFI_STA);
}

const char *StateName(State state)
{
    switch (state) {
    case State::kIdle:
        return "idle";
    case State::kScanning:
        return "scanning";
    case State::kScanCompleted:
        return "scan_completed";
    case State::kScanFailed:
        return "scan_failed";
    case State::kConnecting:
        return "connecting";
    case State::kConnected:
        return "connected";
    case State::kDisconnected:
        return "disconnected";
    }
    return "unknown";
}

}  // namespace wifi_service
