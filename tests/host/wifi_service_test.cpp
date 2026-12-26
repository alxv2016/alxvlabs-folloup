// Host test of the Wi-Fi service (components/wifi_service/wifi_service.cpp), slice 4 of the port, on the computer with
// no radio: the driver, the netif, the event loop, the timers, NVS and the two tasks are stand-ins the test drives. The
// worker and the handlers' task run when the test runs them, in turn, as on the device; the driver's events are the
// test's calls to the handlers the service registered (FOLLOUP_UI_PORT §19, Wi-Fi). It checks that a failed Init gives
// back what it made; that Init reads the saved network from NVS (namespace wifi, keys ssid and password) and touches
// no radio; that Start joins it, and a stack that will not start is told; that a rejoin is told and not saved again; that
// a saved network that drops is retried ten times and then left; that the person's join stops at its first failure,
// ignores its leave of the network it was on, keeps the saved network and wipes the refused password; that a join
// that lands is saved on the worker before it is told, and a save that fails is told as joined and logged; that a
// saved join uses the saved password and saves nothing; that Disconnect keeps the network and no rejoin follows it,
// and Forget clears NVS; that the setup page's ForgetNetwork erases and leaves on the worker, never on its caller's
// task; that the last join's failure, or a saved network lost, is kept with the network it named until a join begins
// or lands; that a full queue undoes every request; that a scan retries a busy station, leaves out hidden
// networks, and fails on its timer; that the radio off ends a scan and a join; that a join's 60 s timer ends it; and
// that the access point reads up only once raised, its DHCP server set once to offer its own address as the DNS.
// host-sources: components/wifi_service/wifi_service.cpp
// Build and run: bash tests/host/run.sh wifi_service

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "esp_event.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "mbedtls/platform_util.h"
#include "nvs.h"
#include "wifi_service.h"

namespace ws = wifi_service;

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

// Thrown from a task's wait when there is nothing left: it ends the task's endless loop.
struct StopTask {};

// --- The tasks and the worker's queue ----------------------------------------------------------------------------------

void (*s_worker)(void *) = nullptr;
void (*s_callbacks)(void *) = nullptr;
const char *s_task_fails = nullptr;  // the task whose creation fails
int s_tasks_deleted = 0;
int s_handle_tag = 0;  // a handle's storage: its address is the handle
std::deque<std::vector<unsigned char>> s_queue;
size_t s_item_size = 0;
bool s_queue_create_fails = false;
bool s_queue_full = false;
int s_queues_deleted = 0;
unsigned s_notified = 0;
int s_delays = 0;

BaseType_t NoteTask(void (*task)(void *), const char *name, void *)
{
    if (s_task_fails != nullptr && std::strcmp(name, s_task_fails) == 0) {
        return pdFAIL;
    }
    (std::strcmp(name, "wifi_transition") == 0 ? s_worker : s_callbacks) = task;
    return pdPASS;
}
TaskHandle_t HandleOf(const char *) { return &s_handle_tag; }
void NoteTaskDeleted(TaskHandle_t) { ++s_tasks_deleted; }
QueueHandle_t MakeQueue(UBaseType_t, UBaseType_t item_size)
{
    s_item_size = item_size;
    return s_queue_create_fails ? nullptr : &s_queue;
}
BaseType_t Enqueue(QueueHandle_t, const void *item)
{
    if (s_queue_full) {
        return pdFALSE;
    }
    const auto *bytes = static_cast<const unsigned char *>(item);
    s_queue.emplace_back(bytes, bytes + s_item_size);
    return pdTRUE;
}
BaseType_t Dequeue(QueueHandle_t, void *item)
{
    if (s_queue.empty()) {
        throw StopTask{};
    }
    std::memcpy(item, s_queue.front().data(), s_item_size);
    s_queue.pop_front();
    return pdTRUE;
}
void NoteQueueDeleted(QueueHandle_t) { ++s_queues_deleted; }
void Notified(TaskHandle_t) { ++s_notified; }
uint32_t TakeNotified()
{
    if (s_notified == 0) {
        throw StopTask{};
    }
    const uint32_t n = s_notified;
    s_notified = 0;
    return n;
}
void NoteDelay(TickType_t) { ++s_delays; }

void RunWorker()
{
    try {
        s_worker(nullptr);
    } catch (const StopTask &) {
    }
}

// --- The events the handler is told -------------------------------------------------------------------------------------

std::vector<ws::Event> s_told;

void OnEvent(const ws::Event &event, void *) { s_told.push_back(event); }

// What the handlers' task tells now, in order, and forgets.
std::vector<ws::Event> Told()
{
    try {
        s_callbacks(nullptr);
    } catch (const StopTask &) {
    }
    std::vector<ws::Event> told;
    told.swap(s_told);
    return told;
}

bool ToldOnly(const std::vector<ws::Event> &told, ws::State state, const std::string &detail)
{
    return told.size() == 1 && told[0].state == state && told[0].detail == detail;
}

// --- The radio -----------------------------------------------------------------------------------------------------------

struct Radio {
    esp_err_t netif_init = ESP_OK;
    esp_err_t connect_err = ESP_OK;
    wifi_mode_t mode = WIFI_MODE_NULL;
    int starts = 0;
    int stops = 0;
    int connects = 0;
    int disconnects = 0;
    int configs = 0;
    int scan_starts = 0;
    int scan_busy = 0;  // scan starts refused with ESP_ERR_WIFI_STATE before one starts
    std::string ssid;      // the last station config's
    std::string password;  // the last station config's, as the driver keeps its copy
    wifi_scan_method_t sta_scan = WIFI_ALL_CHANNEL_SCAN;  // the last station config's search
    uint8_t sta_channel = 0;                              // and the channel it starts on
    int sta_config_busy = 0;  // station configs refused with ESP_ERR_WIFI_STATE, as while the station is still leaving
    std::vector<wifi_ap_record_t> found;
    int8_t rssi = -55;
    std::vector<wifi_mode_t> modes;  // every mode set, in order
    wifi_ap_config_t ap = {};        // the access point's config, as the driver keeps its copy
    int ap_configs = 0;
    int ap_netifs = 0;
    esp_err_t ap_config_err = ESP_OK;
    int starts_at_first_ap_config = -1;  // the radio's starts when the access point's config was first set
    int registrations = 0;               // the event handlers registered
    int mode_lies = 0;                   // get_mode answers that will report AP+STA, as a driver stuck out of STA
};
Radio s_radio;
esp_event_handler_t s_wifi_handler = nullptr;
esp_event_handler_t s_ip_handler = nullptr;
int s_netif_tag = 0;

// --- The timers --------------------------------------------------------------------------------------------------------

struct Timer {
    esp_timer_cb_t callback;
    std::string name;
    bool armed;
    uint64_t us;
};
std::vector<Timer> s_timers;
int s_timer_creates = 0;
int s_timer_fails_at = 0;  // the create (1 on) that fails; 0 never
int s_timers_deleted = 0;
bool s_timer_start_fails = false;  // every start_once refused

Timer *TimerOf(esp_timer_handle_t handle)
{
    const size_t at = reinterpret_cast<size_t>(handle);
    return at >= 1 && at <= s_timers.size() ? &s_timers[at - 1] : nullptr;
}

// The newest timer by that name: a failed Init's are given back, and the next Init makes new ones.
Timer *TimerNamed(const char *name)
{
    for (size_t i = s_timers.size(); i > 0; --i) {
        if (s_timers[i - 1].name == name) {
            return &s_timers[i - 1];
        }
    }
    return nullptr;
}

void Fire(const char *name)
{
    Timer *timer = TimerNamed(name);
    timer->armed = false;
    timer->callback(nullptr);
}

// --- NVS ---------------------------------------------------------------------------------------------------------------

std::map<std::string, std::string> s_nvs;  // "namespace/key" → value
std::string s_nvs_namespace;
esp_err_t s_nvs_set_err = ESP_OK;
esp_err_t s_nvs_erase_err = ESP_OK;  // not ESP_OK, every erase fails with it
int s_nvs_commits = 0;

std::string Key(const char *key) { return s_nvs_namespace + "/" + key; }

// --- What the service wiped ---------------------------------------------------------------------------------------------

std::vector<std::string> s_wiped;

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

// --- The driver's events -----------------------------------------------------------------------------------------------

void Drop(uint8_t reason)
{
    wifi_event_sta_disconnected_t event = {};
    event.reason = reason;
    s_wifi_handler(nullptr, WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, &event);
}

void GotAddress()
{
    ip_event_got_ip_t event = {};
    const uint8_t address[4] = {10, 0, 0, 7};
    const uint8_t netmask[4] = {255, 255, 255, 0};
    std::memcpy(&event.ip_info.ip.addr, address, sizeof address);
    std::memcpy(&event.ip_info.netmask.addr, netmask, sizeof netmask);
    s_ip_handler(nullptr, IP_EVENT, IP_EVENT_STA_GOT_IP, &event);
}

void ScanDone(uint32_t status)
{
    wifi_event_sta_scan_done_t event = {};
    event.status = status;
    s_wifi_handler(nullptr, WIFI_EVENT, WIFI_EVENT_SCAN_DONE, &event);
}

wifi_ap_record_t Record(const char *ssid, int8_t rssi, wifi_auth_mode_t auth, uint8_t channel = 1)
{
    wifi_ap_record_t record = {};
    std::snprintf(reinterpret_cast<char *>(record.ssid), sizeof record.ssid, "%s", ssid);
    record.rssi = rssi;
    record.authmode = auth;
    record.primary = channel;
    return record;
}

}  // namespace

// --- The stand-ins' definitions, with ESP-IDF's signatures -------------------------------------------------------------

esp_err_t esp_timer_create(const esp_timer_create_args_t *args, esp_timer_handle_t *out)
{
    if (++s_timer_creates == s_timer_fails_at) {
        return ESP_ERR_NO_MEM;
    }
    s_timers.push_back({args->callback, args->name, false, 0});
    *out = reinterpret_cast<esp_timer_handle_t>(s_timers.size());
    return ESP_OK;
}
esp_err_t esp_timer_start_once(esp_timer_handle_t handle, uint64_t timeout_us)
{
    if (s_timer_start_fails) {
        return ESP_ERR_NO_MEM;
    }
    Timer *timer = TimerOf(handle);
    timer->armed = true;
    timer->us = timeout_us;
    return ESP_OK;
}
esp_err_t esp_timer_stop(esp_timer_handle_t handle)
{
    Timer *timer = TimerOf(handle);
    if (timer == nullptr || !timer->armed) {
        return ESP_ERR_INVALID_STATE;
    }
    timer->armed = false;
    return ESP_OK;
}
bool esp_timer_is_active(esp_timer_handle_t handle)
{
    const Timer *timer = TimerOf(handle);
    return timer != nullptr && timer->armed;
}
esp_err_t esp_timer_delete(esp_timer_handle_t)
{
    ++s_timers_deleted;
    return ESP_OK;
}

esp_err_t nvs_open(const char *name_space, nvs_open_mode_t, nvs_handle_t *out_handle)
{
    s_nvs_namespace = name_space;
    *out_handle = 1;
    return ESP_OK;
}
esp_err_t nvs_get_str(nvs_handle_t, const char *key, char *out_value, size_t *length)
{
    const auto found = s_nvs.find(Key(key));
    if (found == s_nvs.end()) {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    const size_t needed = found->second.size() + 1;
    if (out_value != nullptr) {
        if (*length < needed) {
            return ESP_FAIL;
        }
        std::memcpy(out_value, found->second.c_str(), needed);
    }
    *length = needed;
    return ESP_OK;
}
esp_err_t nvs_set_str(nvs_handle_t, const char *key, const char *value)
{
    if (s_nvs_set_err != ESP_OK) {
        return s_nvs_set_err;
    }
    s_nvs[Key(key)] = value;
    return ESP_OK;
}
esp_err_t nvs_erase_key(nvs_handle_t, const char *key)
{
    if (s_nvs_erase_err != ESP_OK) {
        return s_nvs_erase_err;
    }
    return s_nvs.erase(Key(key)) == 1 ? ESP_OK : ESP_ERR_NVS_NOT_FOUND;
}
esp_err_t nvs_commit(nvs_handle_t)
{
    ++s_nvs_commits;
    return ESP_OK;
}
void nvs_close(nvs_handle_t) {}

esp_err_t s_mac_answer = ESP_OK;
esp_mac_type_t s_mac_type = ESP_MAC_ETH;
esp_err_t esp_read_mac(uint8_t *mac, esp_mac_type_t type)
{
    s_mac_type = type;
    const uint8_t chip[6] = {0x24, 0x0A, 0xC4, 0xA1, 0xB2, 0xC3};
    std::memcpy(mac, chip, sizeof chip);
    return s_mac_answer;
}

esp_err_t esp_netif_init() { return s_radio.netif_init; }
esp_netif_t *esp_netif_create_default_wifi_sta() { return reinterpret_cast<esp_netif_t *>(&s_netif_tag); }
esp_netif_t *esp_netif_create_default_wifi_ap()
{
    ++s_radio.ap_netifs;
    return reinterpret_cast<esp_netif_t *>(&s_netif_tag);
}

// The access point's DHCP server: each call, in order, as words the test reads; its address 192.168.4.1.
std::vector<std::string> s_dhcps;
esp_err_t esp_netif_get_ip_info(esp_netif_t *, esp_netif_ip_info_t *info)
{
    const uint8_t ip[4] = {192, 168, 4, 1};
    std::memcpy(&info->ip.addr, ip, sizeof ip);
    return ESP_OK;
}
esp_err_t esp_netif_dhcps_stop(esp_netif_t *)
{
    s_dhcps.push_back("stop");
    return ESP_ERR_ESP_NETIF_DHCP_ALREADY_STOPPED;  // a netif not up yet
}
esp_err_t esp_netif_dhcps_start(esp_netif_t *)
{
    s_dhcps.push_back("start");
    return ESP_OK;
}
esp_err_t esp_netif_dhcps_option(esp_netif_t *, esp_netif_dhcp_option_mode_t op, esp_netif_dhcp_option_id_t id,
                                 void *value, uint32_t len)
{
    const bool offer = op == ESP_NETIF_OP_SET && id == ESP_NETIF_DOMAIN_NAME_SERVER && len == 1 &&
                       *static_cast<uint8_t *>(value) == 0x02;
    s_dhcps.push_back(offer ? "offer dns" : "another option");
    return ESP_OK;
}
esp_err_t esp_netif_set_dns_info(esp_netif_t *, esp_netif_dns_type_t type, esp_netif_dns_info_t *dns)
{
    char words[48];
    std::snprintf(words, sizeof words, "dns %s " IPSTR, type == ESP_NETIF_DNS_MAIN ? "main" : "other",
                  IP2STR(&dns->ip.u_addr.ip4));
    s_dhcps.push_back(dns->ip.type == ESP_IPADDR_TYPE_V4 ? words : "dns not v4");
    return ESP_OK;
}

// The chip's random bytes: a counting run, so the password they make is known.
unsigned char s_random_next = 0;
void esp_fill_random(void *buf, size_t len)
{
    auto *bytes = static_cast<unsigned char *>(buf);
    for (size_t i = 0; i < len; ++i) {
        bytes[i] = s_random_next++;
    }
}
esp_err_t esp_event_loop_create_default() { return ESP_OK; }
esp_err_t esp_event_handler_instance_register(esp_event_base_t base, int32_t, esp_event_handler_t handler, void *,
                                              esp_event_handler_instance_t *)
{
    (base == WIFI_EVENT ? s_wifi_handler : s_ip_handler) = handler;
    ++s_radio.registrations;
    return ESP_OK;
}

esp_err_t esp_wifi_init(const wifi_init_config_t *) { return ESP_OK; }
esp_err_t esp_wifi_set_storage(wifi_storage_t) { return ESP_OK; }
esp_err_t esp_wifi_set_ps(wifi_ps_type_t) { return ESP_OK; }
esp_err_t esp_wifi_set_mode(wifi_mode_t mode)
{
    s_radio.mode = mode;
    s_radio.modes.push_back(mode);
    return ESP_OK;
}
esp_err_t esp_wifi_get_mode(wifi_mode_t *mode)
{
    *mode = s_radio.mode;
    if (s_radio.mode_lies > 0) {
        --s_radio.mode_lies;
        *mode = WIFI_MODE_APSTA;
    }
    return ESP_OK;
}
esp_err_t esp_wifi_set_config(wifi_interface_t interface, wifi_config_t *conf)
{
    if (interface == WIFI_IF_AP) {
        if (s_radio.mode != WIFI_MODE_APSTA && s_radio.mode != WIFI_MODE_AP) {
            return ESP_FAIL;  // the driver's ESP_ERR_WIFI_MODE: AP not in the mode
        }
        ++s_radio.ap_configs;
        if (s_radio.starts_at_first_ap_config < 0) {
            s_radio.starts_at_first_ap_config = s_radio.starts;
        }
        if (s_radio.ap_config_err == ESP_OK) {
            s_radio.ap = conf->ap;
        }
        return s_radio.ap_config_err;
    }
    if (s_radio.sta_config_busy > 0) {
        --s_radio.sta_config_busy;
        return ESP_ERR_WIFI_STATE;
    }
    ++s_radio.configs;
    s_radio.sta_scan = conf->sta.scan_method;
    s_radio.sta_channel = conf->sta.channel;
    const char *ssid = reinterpret_cast<const char *>(conf->sta.ssid);
    const char *password = reinterpret_cast<const char *>(conf->sta.password);
    s_radio.ssid.assign(ssid, strnlen(ssid, sizeof conf->sta.ssid));
    s_radio.password.assign(password, strnlen(password, sizeof conf->sta.password));
    return ESP_OK;
}
esp_err_t esp_wifi_get_config(wifi_interface_t interface, wifi_config_t *conf)
{
    *conf = {};
    if (interface == WIFI_IF_AP) {
        conf->ap = s_radio.ap;
    }
    return ESP_OK;
}
esp_err_t esp_wifi_start()
{
    ++s_radio.starts;
    return ESP_OK;
}
esp_err_t esp_wifi_stop()
{
    ++s_radio.stops;
    return ESP_OK;
}
esp_err_t esp_wifi_connect()
{
    ++s_radio.connects;
    return s_radio.connect_err;
}
esp_err_t esp_wifi_disconnect()
{
    ++s_radio.disconnects;
    return ESP_OK;
}
esp_err_t esp_wifi_scan_start(const wifi_scan_config_t *config, bool block)
{
    ++s_radio.scan_starts;
    if (config->show_hidden || block) {
        return ESP_ERR_INVALID_ARG;  // the service asks for neither
    }
    if (s_radio.scan_busy > 0) {
        --s_radio.scan_busy;
        return ESP_ERR_WIFI_STATE;
    }
    return ESP_OK;
}
esp_err_t esp_wifi_scan_get_ap_num(uint16_t *number)
{
    *number = static_cast<uint16_t>(s_radio.found.size());
    return ESP_OK;
}
esp_err_t esp_wifi_scan_get_ap_records(uint16_t *number, wifi_ap_record_t *ap_records)
{
    const size_t n = std::min<size_t>(*number, s_radio.found.size());
    std::memcpy(ap_records, s_radio.found.data(), n * sizeof(wifi_ap_record_t));
    *number = static_cast<uint16_t>(n);
    return ESP_OK;
}
esp_err_t esp_wifi_sta_get_ap_info(wifi_ap_record_t *ap_info)
{
    *ap_info = {};
    ap_info->rssi = s_radio.rssi;
    return ESP_OK;
}

namespace {

// --- The tests ---------------------------------------------------------------------------------------------------------

// Each failed step of Init gives back what the steps before it made, and a later Init starts clean.
void TestInitFailures()
{
    s_timer_fails_at = 2;
    Check(ws::Init() == ESP_ERR_NO_MEM && s_timers_deleted == 1, "the scan timer not made: the connect timer given back");
    s_timer_fails_at = s_timer_creates + 3;
    Check(ws::Init() == ESP_ERR_NO_MEM && s_timers_deleted == 3, "the join timer not made: the other two given back");
    s_timer_fails_at = 0;
    s_queue_create_fails = true;
    Check(ws::Init() == ESP_ERR_NO_MEM && s_timers_deleted == 6, "no queue: the three timers given back");
    s_queue_create_fails = false;
    s_task_fails = "wifi_callbacks";
    Check(ws::Init() == ESP_ERR_NO_MEM && s_tasks_deleted == 1 && s_queues_deleted == 1 && s_timers_deleted == 9,
          "no handlers' task: the worker, the queue and the timers given back");
    s_task_fails = nullptr;
    Check(!ws::ConnectToNetwork("cafe", "anything1") && !ws::GetUiState().joining,
          "with no service, a join is refused and nothing is left joining");
}

// Init reads NVS and nothing else; Start joins the saved network, and a stack that will not start is told.
void TestBootRejoin()
{
    s_nvs["wifi/ssid"] = "home";
    s_nvs["wifi/password"] = "homepass1";
    s_nvs["wifi/ap_password"] = "not-one-of-ours";  // not ApPasswordOf's shape: left, and the radio's first start makes one
    Check(ws::Init() == ESP_OK, "Init");
    Check(ws::HasSavedCredentials() && ws::GetUiState().saved_ssid == "home", "Init reads the saved network");
    Check(s_radio.starts == 0 && s_radio.configs == 0, "Init touches no radio");
    char password[16] = "x";
    Check(!ws::ReadAccessPointPassword(password, sizeof password) && password[0] == '\0',
          "an access point password not of the rule's shape is not taken");
    ws::SetEventHandler(OnEvent, nullptr);
    ws::SetAccessPointName("Followup-A1B2C3");

    s_radio.netif_init = ESP_FAIL;
    ws::Start();
    RunWorker();
    Check(ToldOnly(Told(), ws::State::kDisconnected, "START FAILED") && s_radio.configs == 0,
          "a stack that will not start is told, and the radio is left alone");
    s_radio.netif_init = ESP_OK;

    s_radio.mode_lies = 1;
    ws::Start();
    RunWorker();
    Check(ToldOnly(Told(), ws::State::kDisconnected, "START FAILED") && s_radio.starts == 0 &&
              s_radio.registrations == 0,
          "a preload that leaves the driver out of STA fails the stack before its handlers are registered");

    ws::Start();
    RunWorker();
    Check(s_radio.registrations == 2, "the retry registers each handler once");
    Check(s_radio.ssid == "home" && s_radio.password == "homepass1" && s_radio.mode == WIFI_MODE_STA,
          "Start joins the saved network, as a station");
    Check(s_radio.ap_configs == 2 && s_radio.starts_at_first_ap_config == 0 &&
              s_radio.ap.authmode == WIFI_AUTH_WPA2_PSK && s_radio.ap.ssid_len == 15 &&
              std::memcmp(s_radio.ap.ssid, "Followup-A1B2C3", 15) == 0 &&
              std::find(s_radio.modes.begin(), s_radio.modes.end(), WIFI_MODE_APSTA) != s_radio.modes.end(),
          "the access point's config is loaded before the radio ever starts, WPA2 under its name: the driver never "
          "holds its open default");
    char made[16] = {};
    Check(ws::ReadAccessPointPassword(made, sizeof made) && std::strlen(made) == 12 && s_nvs["wifi/ap_password"] == made &&
              s_nvs["wifi/ap_password"] != "not-one-of-ours",
          "the radio's first start makes the access point's password and keeps it: the first turn-on shows it at once");
    Check(s_radio.connects == 1 && TimerNamed("wifi_connect_timer")->armed &&
              TimerNamed("wifi_connect_timer")->us == 60ull * 1000 * 1000,
          "and gives the join 60 s");
    Check(ToldOnly(Told(), ws::State::kConnecting, "home"), "told as connecting to the saved network");

    const int commits = s_nvs_commits;
    GotAddress();
    const std::vector<ws::Event> told = Told();
    Check(ToldOnly(told, ws::State::kConnected, "10.0.0.7") && told[0].ui_state.connected &&
              told[0].ui_state.rssi == -55,
          "a rejoin is told at once, with its address and signal");
    Check(s_nvs_commits == commits && !TimerNamed("wifi_connect_timer")->armed,
          "a rejoin is not saved again, and its timer stops");
}

// A saved network that drops is tried again ten times in a row, then left until the person acts.
void TestReconnectLoop()
{
    for (int attempt = 1; attempt <= 10; ++attempt) {
        const int connects = s_radio.connects;
        Drop(WIFI_REASON_BEACON_TIMEOUT);
        const std::vector<ws::Event> told = Told();
        Check(ToldOnly(told, ws::State::kDisconnected, "BEACON TIMEOUT") && told[0].ui_state.reconnecting &&
                  s_queue.size() == 1,
              "a drop of the saved network is told and retried, " + std::to_string(attempt));
        RunWorker();
        Check(s_radio.connects == connects + 1 && s_radio.ssid == "home", "the retry joins the saved network again");
        (void)Told();
    }
    const int connects = s_radio.connects;
    Drop(WIFI_REASON_BEACON_TIMEOUT);
    Check(ToldOnly(Told(), ws::State::kDisconnected, "RECONNECT_EXHAUSTED") && s_queue.empty(),
          "the eleventh drop gives up, told as such");
    Drop(WIFI_REASON_BEACON_TIMEOUT);
    RunWorker();
    Check(ToldOnly(Told(), ws::State::kDisconnected, "BEACON TIMEOUT") && s_radio.connects == connects,
          "stood down, a drop is told and not retried");
}

// The person's join stops at its first failure, keeps the saved network, and wipes the password it was given.
void TestJoinRefused()
{
    const uint32_t generation = ws::GetUiState().join_generation;
    Check(ws::ConnectToNetwork("cafe", "wrongpass"), "a join the person starts is queued");
    Check(ws::GetUiState().joining && ws::GetUiState().join_generation == generation + 1,
          "it is joining, under a new generation");
    RunWorker();
    Check(s_radio.ssid == "cafe" && s_radio.password == "wrongpass", "the driver is given the typed password");
    Check(ToldOnly(Told(), ws::State::kConnecting, "cafe"), "told as connecting to it");
    s_wiped.clear();  // the station config's copy is wiped once the driver has it: what follows is the join's own

    Drop(WIFI_REASON_ASSOC_LEAVE);
    Check(Told().empty() && s_queue.empty() && ws::GetUiState().joining,
          "leaving the network it was on is no failure of the join");

    const int commits = s_nvs_commits;
    Drop(WIFI_REASON_AUTH_FAIL);
    const std::vector<ws::Event> told = Told();
    Check(ToldOnly(told, ws::State::kDisconnected, "AUTH FAILED") && !told[0].ui_state.joining,
          "a refused password ends the join, told");
    Check(s_queue.empty() && !TimerNamed("wifi_connect_timer")->armed, "and nothing retries it");
    Check(s_nvs_commits == commits && s_nvs["wifi/ssid"] == "home" && ws::GetUiState().saved_ssid == "home",
          "the saved network is kept");
    Check(Wiped("wrongpass"), "the refused password is wiped");

    // Stood down after the join, each later drop is told by its reason.
    const std::vector<std::pair<uint8_t, std::string>> reasons = {
        {WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT, "HANDSHAKE TIMEOUT"},
        {WIFI_REASON_NO_AP_FOUND_IN_RSSI_THRESHOLD, "AP NOT FOUND"},
        {WIFI_REASON_ASSOC_FAIL, "ASSOC FAILED"},
        {99, "REASON 99"},
    };
    for (const auto &[reason, words] : reasons) {
        Drop(reason);
        Check(ToldOnly(Told(), ws::State::kDisconnected, words) && s_queue.empty(), "a drop told as " + words);
    }
}

// A join that lands is saved on the worker, then told; a save that fails is told as joined, the old network kept.
void TestJoinSaved()
{
    Check(ws::ConnectToNetwork("cafe", "rightpass1"), "a second try");
    RunWorker();
    (void)Told();
    s_wiped.clear();
    GotAddress();
    Check(Told().empty() && s_queue.size() == 1, "joined: the save goes to the worker before anything is told");
    RunWorker();
    Check(s_nvs["wifi/ssid"] == "cafe" && s_nvs["wifi/password"] == "rightpass1", "the network is saved in NVS");
    const std::vector<ws::Event> told = Told();
    Check(ToldOnly(told, ws::State::kConnected, "10.0.0.7") && told[0].ui_state.saved_ssid == "cafe",
          "then told joined, the saved network now this one");
    Check(Wiped("rightpass1"), "the save's copy of the password is wiped");

    s_nvs_set_err = ESP_FAIL;
    Check(ws::ConnectToNetwork("annex", "annexpass"), "another network");
    RunWorker();
    GotAddress();
    RunWorker();
    const std::vector<ws::Event> after = Told();
    Check(!after.empty() && after.back().state == ws::State::kConnected && after.back().ui_state.saved_ssid == "cafe",
          "a save that fails is told as joined, the saved network unchanged");
    Check(s_nvs["wifi/ssid"] == "cafe", "and NVS keeps the old network");
    s_nvs_set_err = ESP_OK;
}

// Connect with no password on the saved network uses its saved password and saves nothing.
void TestSavedJoin()
{
    Check(!ws::ConnectToSavedNetwork("elsewhere"), "only the saved network joins with a saved password");
    Check(ws::ConnectToSavedNetwork("cafe"), "the saved network");
    RunWorker();
    Check(s_radio.ssid == "cafe" && s_radio.password == "rightpass1", "joins with the saved password");
    const int commits = s_nvs_commits;
    GotAddress();
    const std::vector<ws::Event> told = Told();
    Check(!told.empty() && told.back().state == ws::State::kConnected && s_queue.empty() && s_nvs_commits == commits,
          "told joined at once, and nothing saved");
}

// A full queue undoes every request, so the switch, the join and the scan never disagree with the radio.
void TestQueueFull()
{
    s_queue_full = true;
    Check(!ws::SetWifiEnabled(false) && ws::GetUiState().wifi_enabled, "the radio's toggle is refused and undone");
    Check(!ws::ConnectToNetwork("cafe", "fullqueue1") && !ws::GetUiState().joining, "a join is refused and ended");
    Check(Wiped("fullqueue1"), "its password wiped");
    Check(!ws::DisconnectFromNetwork(false) && ws::IsConnected(), "a Disconnect is refused");
    Check(!ws::StartNetworkScan() && ws::GetScanSnapshot().state == ws::ScanState::kFailed &&
              ws::GetScanSnapshot().last_error == ESP_ERR_NO_MEM,
          "a scan is refused, and fails rather than run forever");
    Check(ToldOnly(Told(), ws::State::kScanFailed, "SCAN_FAILED"), "told as a failed scan");
    s_queue_full = false;
    Check(ws::StartNetworkScan() && s_queue.size() == 1, "with room again, a scan is queued");
    s_queue.clear();
    Fire("wifi_scan_timer");  // the queued scan never runs here: its timer ends it
    (void)Told();
}

// A scan tries again while the station is busy, leaves out hidden networks, and keeps the network joined.
void TestScan()
{
    const int disconnects = s_radio.disconnects;
    Check(ws::StartNetworkScan() && ws::IsBusy(), "a scan starts");
    Check(ws::StartNetworkScan() && s_queue.size() == 1, "a second scan joins the first");
    Check(ToldOnly(Told(), ws::State::kScanning, "NETWORK_SCAN"), "told as scanning");
    Check(TimerNamed("wifi_scan_timer")->armed && TimerNamed("wifi_scan_timer")->us == 12ull * 1000 * 1000,
          "with a 12 s watch on it");
    s_radio.scan_busy = 2;
    s_radio.found = {Record("cafe", -40, WIFI_AUTH_WPA2_PSK), Record("", -50, WIFI_AUTH_WPA2_PSK),
                     Record("open net", -70, WIFI_AUTH_OPEN)};
    const int scans = s_radio.scan_starts;
    s_delays = 0;
    RunWorker();
    Check(s_radio.scan_starts == scans + 3 && s_delays == 2, "a busy station is tried again, with a wait between");
    Check(s_radio.disconnects == disconnects, "joined, the scan leaves the network alone");
    ScanDone(0);
    const ws::ScanSnapshot snapshot = ws::GetScanSnapshot();
    Check(snapshot.state == ws::ScanState::kComplete && snapshot.networks.size() == 2, "the scan completes");
    Check(snapshot.networks[0].ssid == "cafe" && snapshot.networks[1].IsOpen(), "the hidden network left out");
    Check(ToldOnly(Told(), ws::State::kScanCompleted, "NETWORK_SCAN_COMPLETE") &&
              !TimerNamed("wifi_scan_timer")->armed,
          "told complete, its watch stopped");

    Check(ws::StartNetworkScan(), "another scan");
    RunWorker();
    (void)Told();
    Fire("wifi_scan_timer");
    Check(ws::GetScanSnapshot().state == ws::ScanState::kFailed &&
              ToldOnly(Told(), ws::State::kScanFailed, "SCAN_FAILED"),
          "a scan the driver never reports fails on its watch");
    Check(ws::StartNetworkScan() && s_queue.size() == 1, "and the next scan is not taken as already running");
    RunWorker();
    ScanDone(1);
    Check(ws::GetScanSnapshot().state == ws::ScanState::kFailed, "a scan the driver reports failed is failed");
    (void)Told();
}

// Disconnect keeps the network saved and no rejoin follows it; Forget clears it; with none, the station waits.
void TestDisconnectAndForget()
{
    // Joined afresh, so the retrying is armed: only the Disconnect itself stands it down.
    Check(ws::ConnectToSavedNetwork("cafe"), "joined again");
    RunWorker();
    GotAddress();
    (void)Told();
    Check(ws::GetUiState().ip_address == "10.0.0.7" && ws::GetUiState().netmask == "255.255.255.0",
          "joined: the address and its subnet mask");
    Check(ws::DisconnectFromNetwork(false) && !ws::GetUiState().reconnecting, "Disconnect is queued");
    Drop(WIFI_REASON_BEACON_TIMEOUT);  // a drop handled on the event loop's task before the worker reaches the Disconnect
    Check(s_queue.size() == 1, "a drop before the Disconnect runs queues no rejoin behind it");
    (void)Told();
    RunWorker();
    Check(ToldOnly(Told(), ws::State::kDisconnected, "DISCONNECTED_TEMP") && !ws::IsConnected(), "told disconnected");
    Check(ws::GetUiState().ip_address.empty() && ws::GetUiState().netmask.empty(), "left: no address, no mask");
    Check(s_nvs["wifi/ssid"] == "cafe" && ws::GetUiState().saved_ssid == "cafe", "the network stays saved");
    Drop(WIFI_REASON_ASSOC_LEAVE);
    RunWorker();
    Check(s_queue.empty() && Told().size() == 1, "the driver's late drop is told, and no rejoin follows");

    Check(ws::DisconnectFromNetwork(true), "Forget");
    RunWorker();
    Check(ToldOnly(Told(), ws::State::kDisconnected, "DISCONNECTED"), "told disconnected");
    Check(s_nvs.count("wifi/ssid") == 0 && s_nvs.count("wifi/password") == 0 && !ws::HasSavedCredentials(),
          "the network cleared from NVS");
    const int configs = s_radio.configs;
    ws::Start();
    RunWorker();
    Check(ToldOnly(Told(), ws::State::kDisconnected, "NO_CREDENTIALS") && s_radio.configs == configs,
          "with no network the station waits, joining nothing");
}

// ForgetSavedNetwork erases the saved network at once, says when the erase failed, leaves another network's alone, and
// drops a join's save still queued for it.
void TestForgetSavedNetwork()
{
    Check(ws::ConnectToNetwork("cafe", "rightpass1"), "a join");
    RunWorker();
    GotAddress();
    RunWorker();
    (void)Told();
    Check(s_nvs["wifi/ssid"] == "cafe", "the join saved it");
    Check(ws::ForgetSavedNetwork("annex") && s_nvs["wifi/ssid"] == "cafe" && ws::HasSavedCredentials(),
          "another network's name: nothing erased");
    s_nvs_erase_err = ESP_FAIL;
    Check(!ws::ForgetSavedNetwork("cafe") && s_nvs["wifi/ssid"] == "cafe" && ws::GetUiState().saved_ssid == "cafe",
          "an erase that fails: false, and the network still saved");
    s_nvs_erase_err = ESP_OK;
    Check(ws::ForgetSavedNetwork("cafe") && s_queue.empty() && s_nvs.count("wifi/ssid") == 0 &&
              s_nvs.count("wifi/password") == 0 && !ws::HasSavedCredentials(),
          "erased at once, with nothing queued: the network is left by DisconnectFromNetwork");
    Check(ws::ConnectToNetwork("annex", "annexpass"), "another join");
    RunWorker();
    GotAddress();
    Check(s_queue.size() == 1, "joined: its save queued");
    Check(ws::ForgetSavedNetwork("annex"), "forgotten before the save runs");
    RunWorker();
    Check(s_nvs.count("wifi/ssid") == 0 && !ws::HasSavedCredentials(), "the queued save writes nothing");
    Check(ws::DisconnectFromNetwork(false), "then left");
    RunWorker();
    (void)Told();
}

// ForgetNetwork, the setup page's: nothing erased on the caller's task; on the worker the password goes, the station
// leaves the network when it is the one joined, and the change is told either way. A full queue leaves nothing behind.
void TestForgetNetwork()
{
    Check(ws::ConnectToNetwork("cafe", "rightpass1"), "a join");
    RunWorker();
    GotAddress();
    RunWorker();
    (void)Told();
    Check(ws::ForgetNetwork("cafe") && s_queue.size() == 1 && s_nvs["wifi/ssid"] == "cafe",
          "queued: nothing erased on the caller's task, whose stack may be PSRAM");
    RunWorker();
    std::vector<ws::Event> told = Told();
    Check(ToldOnly(told, ws::State::kDisconnected, "DISCONNECTED_TEMP") && told[0].ui_state.saved_ssid.empty() &&
              !told[0].ui_state.connected,
          "the network joined is erased and left, told once");
    Check(s_nvs.count("wifi/ssid") == 0 && s_nvs.count("wifi/password") == 0, "and gone from NVS");

    Check(ws::ConnectToNetwork("cafe", "rightpass1"), "joined and saved again");
    RunWorker();
    GotAddress();
    RunWorker();
    Check(ws::DisconnectFromNetwork(false), "then left, kept saved");
    RunWorker();
    (void)Told();
    const int disconnects = s_radio.disconnects;
    Check(ws::ForgetNetwork("cafe"), "a saved network not in use");
    RunWorker();
    told = Told();
    Check(ToldOnly(told, ws::State::kIdle, "FORGOTTEN") && told[0].ui_state.saved_ssid.empty() &&
              s_nvs.count("wifi/ssid") == 0 && s_radio.disconnects == disconnects,
          "erased and told, the station left alone");

    Check(ws::ForgetNetwork("elsewhere"), "a network never saved");
    RunWorker();
    Check(ToldOnly(Told(), ws::State::kIdle, "FORGOTTEN"), "told, nothing to erase");
    Check(!ws::ForgetNetwork(""), "no name: refused");
    Check(ws::ConnectToNetwork("cafe", "rightpass1"), "cafe joined and saved once more");
    RunWorker();
    GotAddress();
    RunWorker();
    (void)Told();
    Check(ws::ForgetNetwork("annex"), "an ask queued");
    s_queue_full = true;
    Check(!ws::ForgetNetwork("cafe"), "a full queue: refused");
    s_queue_full = false;
    RunWorker();
    Check(Told().size() == 1 && s_nvs["wifi/ssid"] == "cafe" && ws::IsConnected(),
          "the refused ask leaves nothing behind: the earlier ask runs with its own network, told once, and cafe "
          "stays saved and joined");
    Check(ws::ForgetNetwork("annex") && ws::ForgetNetwork("annex"), "two asks before the worker runs");
    RunWorker();
    Check(Told().size() == 1, "the second finds its network taken by the first: one change, told once");
}

// UiState's failure: how the last join the person started failed, or the network in use lost after its retries, with
// the network it named; empty once a join begins or one lands.
void TestFailure()
{
    Check(ws::ConnectToNetwork("cafe", "wrongpass"), "a join");
    RunWorker();
    (void)Told();
    Drop(WIFI_REASON_AUTH_FAIL);
    std::vector<ws::Event> told = Told();
    Check(told.size() == 1 && told[0].ui_state.failure == "AUTH FAILED" && told[0].ui_state.failure_ssid == "cafe",
          "a refused password is the failure, of the network it named");
    Drop(WIFI_REASON_BEACON_TIMEOUT);
    Check(Told()[0].ui_state.failure == "AUTH FAILED", "a later drop, stood down, keeps the join's failure");
    Check(ws::ConnectToNetwork("cafe", "rightpass1") && ws::GetUiState().failure.empty() &&
              ws::GetUiState().failure_ssid.empty(),
          "a join begun clears it");
    RunWorker();
    Fire("wifi_connect_timer");
    told = Told();
    Check(!told.empty() && told.back().ui_state.failure == "CONNECT TIMEOUT" && told.back().ui_state.failure_ssid == "cafe",
          "a join with no answer fails by its timer");
    Check(ws::ConnectToNetwork("cafe", "rightpass1"), "again");
    RunWorker();
    GotAddress();
    RunWorker();
    told = Told();
    Check(!told.empty() && told.back().ui_state.failure.empty(), "a join that lands has none");
    for (int attempt = 0; attempt < 10; ++attempt) {
        Drop(WIFI_REASON_BEACON_TIMEOUT);
        RunWorker();
    }
    (void)Told();
    Drop(WIFI_REASON_BEACON_TIMEOUT);
    told = Told();
    Check(told.size() == 1 && told[0].ui_state.failure == "RECONNECT_EXHAUSTED" && told[0].ui_state.failure_ssid == "cafe",
          "the saved network lost after its retries is the failure");
    Check(ws::ForgetNetwork("cafe"), "forgotten, for the tests after");
    RunWorker();
    told = Told();
    Check(!told.empty() && told.back().ui_state.failure.empty() && told.back().ui_state.failure_ssid.empty(),
          "a forgotten network's failure goes with it");
}

// The radio off ends a scan and a join, and on again it waits or rejoins; a join's 60 s timer ends it.
void TestRadioAndTimeout()
{
    Check(ws::ConnectToNetwork("slow", "slowpass1"), "a join");
    RunWorker();
    (void)Told();
    Fire("wifi_connect_timer");
    const std::vector<ws::Event> told = Told();
    Check(ToldOnly(told, ws::State::kDisconnected, "CONNECT TIMEOUT") && !told[0].ui_state.joining,
          "a join with no answer in 60 s ends, told");

    Check(ws::StartNetworkScan(), "a scan");
    Check(ws::ConnectToNetwork("slow", "slowpass1"), "and a join behind it");
    (void)Told();
    const int stops = s_radio.stops;
    Check(ws::SetWifiEnabled(false) && !ws::GetUiState().wifi_enabled, "the radio off");
    RunWorker();
    Check(!ws::GetUiState().joining && ws::GetScanSnapshot().state == ws::ScanState::kFailed, "ends the join and the scan");
    Check(s_radio.stops > stops && !ws::StartNetworkScan(), "the radio stops, and no scan starts");
    const std::vector<ws::Event> off = Told();
    Check(!off.empty() && off.back().state == ws::State::kIdle && !off.back().ui_state.wifi_enabled, "told idle");
    Drop(WIFI_REASON_BEACON_TIMEOUT);
    Check(s_queue.empty(), "off, a drop is not retried");
    (void)Told();
    Check(ws::SetWifiEnabled(true), "the radio on");
    RunWorker();
    Check(ToldOnly(Told(), ws::State::kDisconnected, "NO_CREDENTIALS"), "on again with no network saved, it waits");
}

// The access point, Byte 90's (the person, 2026-12-24). Its password, made when the radio first ran (TestBootRejoin).
std::string s_made_ap;

// Refused with the radio off; on, the driver switched live to AP+STA with no stop of the station, WPA2 under its name
// with the password kept in NVS, read for the glass and wiped from the configs handed over.
void TestAccessPointOn()
{
    s_made_ap = s_nvs["wifi/ap_password"];
    (void)Told();
    Check(ws::SetWifiEnabled(false), "the radio off");
    RunWorker();
    (void)Told();
    Check(!ws::SetAccessPointEnabled(true) && !ws::GetUiState().access_point, "the radio off: the access point refused");
    Check(ws::SetWifiEnabled(true), "the radio on");
    RunWorker();
    (void)Told();

    const int stops = s_radio.stops;
    Check(ws::SetAccessPointEnabled(true) && ws::GetUiState().access_point && ws::IsAccessPointOn(),
          "on: the toggle reads on at once");
    Check(!ws::GetUiState().access_point_up, "but it is not up until the worker raises it");
    RunWorker();
    const std::vector<ws::Event> on = Told();
    Check(!on.empty() && on.back().state == ws::State::kIdle && on.back().detail == "ACCESS_POINT_ON" &&
              on.back().ui_state.access_point && on.back().ui_state.access_point_up,
          "told on, and up");
    Check(s_radio.mode == WIFI_MODE_APSTA && s_radio.stops == stops && s_radio.ap_netifs == 1,
          "the driver switched to AP+STA live, the station not stopped, the netif made");
    const std::vector<std::string> offer = {"stop", "offer dns", "dns main 192.168.4.1", "start"};
    Check(s_dhcps == offer, "its DHCP server stopped, set to offer its own address as the DNS, and started again");
    Check(s_made_ap.size() == 12 && std::memcmp(s_radio.ap.password, s_made_ap.c_str(), 13) == 0 &&
              s_radio.ap.authmode == WIFI_AUTH_WPA2_PSK && s_radio.ap.max_connection == 4 && s_radio.ap.ssid_len == 15,
          "WPA2, four phones, the password the radio's first start made");
    char password[16] = {};
    Check(ws::ReadAccessPointPassword(password, sizeof password) && s_made_ap == password, "read for the glass");
    Check(!ws::ReadAccessPointPassword(password, 12) && password[0] == '\0', "a buffer too small is given nothing");
    Check(Wiped(s_made_ap.c_str()), "the configs that carried it are wiped");
}

// A rejoin keeps it; on while on changes nothing; off, back to STA; on again, the same password and no restart.
void TestAccessPointKept()
{
    const int stops = s_radio.stops;
    Check(ws::ConnectToNetwork("cafe", "cafepass1"), "a join");
    RunWorker();
    (void)Told();
    Check(s_radio.mode == WIFI_MODE_APSTA && s_radio.stops == stops && s_radio.ssid == "cafe",
          "the join moves the station alone, the radio and the access point left up");

    const int configs = s_radio.ap_configs;
    Check(ws::SetAccessPointEnabled(true), "on while on");
    RunWorker();
    Check(s_radio.ap_configs == configs && s_radio.ap_netifs == 1, "changes nothing");

    Check(ws::SetAccessPointEnabled(false) && !ws::GetUiState().access_point, "off");
    RunWorker();
    const std::vector<ws::Event> off = Told();
    Check(!off.empty() && off.back().detail == "ACCESS_POINT_OFF" && s_radio.mode == WIFI_MODE_STA &&
              s_radio.stops == stops,
          "told off, the driver back to STA live, the radio never stopped");

    s_random_next = 100;
    Check(ws::SetAccessPointEnabled(true), "on again");
    RunWorker();
    (void)Told();
    Check(s_radio.mode == WIFI_MODE_APSTA && s_radio.ap_configs == configs && s_radio.ap_netifs == 1 &&
              s_nvs["wifi/ap_password"] == s_made_ap,
          "the same password, its config already the driver's: no restart, no second netif");
    Check(s_dhcps.size() == 4, "the DNS offer set once for the netif");
}

// With the access point up, a join moves the station alone: a network the last scan heard is looked for on its channel
// first, one it did not on every channel.
void TestJoinBesideAccessPoint()
{
    (void)Told();
    s_radio.found = {Record("cafe", -45, WIFI_AUTH_WPA2_PSK, 6), Record("annex", -60, WIFI_AUTH_WPA2_PSK, 11)};
    Check(ws::StartNetworkScan(), "a scan beside the access point");
    RunWorker();
    ScanDone(0);
    (void)Told();
    const ws::ScanSnapshot snapshot = ws::GetScanSnapshot();
    Check(snapshot.networks.size() == 2 && snapshot.networks[0].channel == 6 && snapshot.networks[1].channel == 11,
          "the scan keeps the channel each network was heard on");

    const int stops = s_radio.stops;
    Check(ws::ConnectToNetwork("annex", "annexpass"), "a join to the network heard on channel 11");
    RunWorker();
    (void)Told();
    Check(s_radio.stops == stops && s_radio.ssid == "annex" && s_radio.sta_channel == 11 &&
              s_radio.sta_scan == WIFI_FAST_SCAN,
          "the station alone, looking on channel 11 first");
    const int disconnects = s_radio.disconnects;
    Check(ws::ConnectToNetwork("elsewhere", "elsewhere1"), "a join to a network the scan did not hear");
    RunWorker();
    (void)Told();
    Check(s_radio.stops == stops && s_radio.sta_channel == 0 && s_radio.sta_scan == WIFI_ALL_CHANNEL_SCAN &&
              s_radio.disconnects == disconnects + 1,
          "every channel, for the strongest; the attempt in flight told to leave first");
    GotAddress();
    RunWorker();
    (void)Told();
    Check(ws::ConnectToNetwork("annex", "annexpass"), "a join from a joined station");
    RunWorker();
    (void)Told();
    Check(s_radio.disconnects == disconnects + 2 && s_radio.ssid == "annex", "the joined station leaves first");
}

// With the access point up: a config refused while the station leaves is tried again after a wait, and refused
// throughout, or a scan still running, takes the radio's restart; a rejoin after a drop finds the station idle and
// sends it no disconnect.
void TestJoinBesideAccessPointFallbacks()
{
    const int stops = s_radio.stops;
    const int left = s_radio.disconnects;
    s_radio.sta_config_busy = 1;
    s_delays = 0;
    Check(ws::ConnectToNetwork("cafe", "cafepass1"), "a join while the station is still leaving");
    RunWorker();
    (void)Told();
    Check(s_radio.stops == stops && s_radio.ssid == "cafe" && s_radio.sta_channel == 6 && s_delays == 1 &&
              s_radio.disconnects == left + 2,
          "its config refused once, set after one wait and a second leave: still the station alone");
    s_radio.sta_config_busy = 3;
    Check(ws::ConnectToNetwork("annex", "annexpass"), "a join whose config the driver keeps refusing");
    RunWorker();
    (void)Told();
    Check(s_radio.stops == stops + 1 && s_radio.ssid == "annex" && s_radio.mode == WIFI_MODE_APSTA,
          "three refusals: the radio restarts for it, in AP+STA");

    Check(ws::StartNetworkScan(), "a scan");
    RunWorker();  // started; its SCAN_DONE not yet come
    const int before = s_radio.stops;
    Check(ws::ConnectToNetwork("cafe", "cafepass1"), "a join while it runs");
    RunWorker();
    (void)Told();
    Check(s_radio.stops == before + 1 && s_radio.ssid == "cafe", "a scan still running: the radio restarts, ending it");

    GotAddress();
    RunWorker();
    (void)Told();
    const int disconnects = s_radio.disconnects;
    const int connects = s_radio.connects;
    Drop(WIFI_REASON_BEACON_TIMEOUT);
    RunWorker();
    (void)Told();
    Check(s_radio.connects == connects + 1 && s_radio.disconnects == disconnects && s_radio.stops == before + 1,
          "a rejoin after a drop: the station alone, sent no disconnect");
    Drop(WIFI_REASON_NO_AP_FOUND);
    RunWorker();
    (void)Told();
    Check(s_radio.connects == connects + 2 && s_radio.disconnects == disconnects,
          "the rejoin itself dropped: the next one still sends the idle station no disconnect");
    GotAddress();
    RunWorker();
    (void)Told();
}

// A join from the setup page is running from the call, and its radio work waits on its own timer, the worker free:
// a second page join re-arms it and starts once; a join started after it, or a disconnect in the wait, stands it down;
// a full queue as it fires ends it, told; a timer that will not arm refuses the join.
void TestJoinAfterReply()
{
    const int connects = s_radio.connects;
    Check(ws::ConnectToNetwork("annex", "annexpass", true, ws::JoinStart::kAfterReply) && ws::GetUiState().joining &&
              s_queue.empty() && TimerNamed("wifi_join_timer")->armed && TimerNamed("wifi_join_timer")->us == 300000,
          "a page join: joining at once, nothing queued, its 300 ms timer armed");
    Fire("wifi_join_timer");
    RunWorker();
    (void)Told();
    Check(s_radio.connects == connects + 1 && s_radio.ssid == "annex", "fired: the worker joins it");

    Check(ws::ConnectToNetwork("cafe", "cafepass1", true, ws::JoinStart::kAfterReply) &&
              ws::ConnectToNetwork("annex", "annexpass", true, ws::JoinStart::kAfterReply),
          "two page joins in the wait");
    Fire("wifi_join_timer");
    Fire("wifi_join_timer");  // a fire that straddled the second join's re-arm
    RunWorker();
    (void)Told();
    Check(s_radio.connects == connects + 2 && s_radio.ssid == "annex", "one start: the later join's, once");

    Check(ws::ConnectToNetwork("annex", "annexpass", true, ws::JoinStart::kAfterReply) &&
              ws::ConnectToNetwork("cafe", "cafepass1"),
          "a page join, then the glass's in the wait");
    RunWorker();
    Fire("wifi_join_timer");
    Check(s_queue.empty() && s_radio.connects == connects + 3 && s_radio.ssid == "cafe",
          "the glass's joined; the page's timer stood down");

    Check(ws::ConnectToNetwork("annex", "annexpass", true, ws::JoinStart::kAfterReply) &&
              ws::DisconnectFromNetwork(false),
          "a page join, then a disconnect in the wait");
    Fire("wifi_join_timer");  // before the worker reaches the disconnect
    Check(s_queue.size() == 1, "the disconnect stood it down at once: nothing queued behind it");
    RunWorker();
    Check(s_queue.empty() && s_radio.connects == connects + 3, "the disconnect ended it: nothing started");
    (void)Told();

    Check(ws::ConnectToNetwork("cafe", "cafepass1", true, ws::JoinStart::kAfterReply), "a page join");
    s_queue_full = true;
    Fire("wifi_join_timer");
    s_queue_full = false;
    const std::vector<ws::Event> failed = Told();
    Check(!failed.empty() && failed.back().detail == "START FAILED" && !ws::GetUiState().joining &&
              ws::GetUiState().failure == "START FAILED",
          "a full queue as it fires: ended, told as a start that failed");

    s_timer_start_fails = true;
    Check(!ws::ConnectToNetwork("cafe", "cafepass1", true, ws::JoinStart::kAfterReply) && !ws::GetUiState().joining,
          "a timer that will not arm: the join refused and ended");
    s_timer_start_fails = false;

    Check(ws::ConnectToNetwork("cafe", "cafepass1"), "joined again for the tests after");
    RunWorker();
    GotAddress();
    RunWorker();
    (void)Told();
}

// The radio off ends it; a config refused ends the toggle, told; an off asked while it rose takes it down; a full
// queue undoes the request.
void TestAccessPointEnds()
{
    Check(ws::SetWifiEnabled(false) && !ws::GetUiState().access_point && !ws::IsAccessPointOn(),
          "the radio off ends the access point at once");
    RunWorker();
    (void)Told();
    Check(!ws::GetUiState().access_point_up, "and it is down once the worker stops the radio");
    Check(ws::SetWifiEnabled(true), "the radio on");
    RunWorker();
    (void)Told();
    Check(s_radio.mode == WIFI_MODE_STA && !ws::GetUiState().access_point, "and it starts as a station alone");

    ws::SetAccessPointName("Followup-D4E5F6");
    s_radio.ap_config_err = ESP_FAIL;
    Check(ws::SetAccessPointEnabled(true), "on, with a config the driver refuses");
    RunWorker();
    const std::vector<ws::Event> failed = Told();
    Check(!failed.empty() && failed.back().detail == "ACCESS_POINT_FAILED" && !failed.back().ui_state.access_point &&
              s_radio.mode == WIFI_MODE_STA,
          "a start that failed ends the toggle, told, the driver back to STA");
    s_radio.ap_config_err = ESP_OK;

    Check(ws::SetAccessPointEnabled(true) && ws::SetAccessPointEnabled(false), "on, then off before the worker runs");
    RunWorker();
    (void)Told();
    Check(s_radio.mode == WIFI_MODE_STA && !ws::IsAccessPointOn(), "the off takes it down");

    s_queue_full = true;
    Check(!ws::SetAccessPointEnabled(true) && !ws::GetUiState().access_point, "a full queue undoes the request");
    s_queue_full = false;
}

// The radio off and on again, and the access point asked, all before the worker runs: the stop still queued keeps
// the newer ask, and the access point comes up behind the station's start.
void TestAccessPointAskedBehindAStop()
{
    (void)Told();
    Check(ws::SetWifiEnabled(false) && ws::SetWifiEnabled(true) && ws::SetAccessPointEnabled(true),
          "the radio off, on, and the access point asked");
    RunWorker();
    const std::vector<ws::Event> told = Told();
    Check(!told.empty() && told.back().detail == "ACCESS_POINT_ON" && told.back().ui_state.access_point &&
              s_radio.mode == WIFI_MODE_APSTA && ws::IsAccessPointOn(),
          "the access point is up, not lost to the earlier stop");
    Check(ws::SetAccessPointEnabled(false), "off");
    RunWorker();
    (void)Told();
}

// The station's MAC, as the old's BuildApSsid read it: the chip's ESP_MAC_WIFI_STA, and the chip's error passed on.
void TestStationMac()
{
    uint8_t mac[6] = {};
    s_mac_answer = ESP_OK;
    Check(ws::ReadStationMac(mac) == ESP_OK && s_mac_type == ESP_MAC_WIFI_STA, "the station's MAC is read");
    Check(mac[0] == 0x24 && mac[3] == 0xA1 && mac[4] == 0xB2 && mac[5] == 0xC3, "as the chip gives it");
    s_mac_answer = ESP_FAIL;
    Check(ws::ReadStationMac(mac) == ESP_FAIL, "a read that fails says so");
    s_mac_answer = ESP_OK;
}

}  // namespace

int main()
{
    host_stub::g_task_create = NoteTask;
    host_stub::g_task_handle = HandleOf;
    host_stub::g_task_delete = NoteTaskDeleted;
    host_stub::g_task_delay = NoteDelay;
    host_stub::g_task_notify = Notified;
    host_stub::g_task_notify_take = TakeNotified;
    host_stub::g_queue_create = MakeQueue;
    host_stub::g_queue_send = Enqueue;
    host_stub::g_queue_receive = Dequeue;
    host_stub::g_queue_delete = NoteQueueDeleted;
    mbedtls_test_zeroize_spy = NoteWiped;

    TestInitFailures();
    TestBootRejoin();
    TestReconnectLoop();
    TestJoinRefused();
    TestJoinSaved();
    TestSavedJoin();
    TestQueueFull();
    TestScan();
    TestDisconnectAndForget();
    TestForgetSavedNetwork();
    TestForgetNetwork();
    TestFailure();
    TestRadioAndTimeout();
    TestAccessPointOn();
    TestAccessPointKept();
    TestJoinBesideAccessPoint();
    TestJoinBesideAccessPointFallbacks();
    TestJoinAfterReply();
    TestAccessPointEnds();
    TestAccessPointAskedBehindAStop();
    TestStationMac();

    std::printf("wifi_service: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
