// The setup page's start and stop (APP_ARCHITECTURE §10; FOLLOUP_UI_PORT §19, The setup page's server). Byte 90's
// web_portal.cpp ran a watcher task that polled the access point every 500 ms; FolloUp's Wi-Fi service tells each
// change by an event, so the folloup feature calls Start and Stop from that event's task. An idle access point tells no
// event, so a half that failed to start is tried again by one periodic timer, armed only while the page is wanted and
// a half is down. Each half is tracked on its own, and both stop together.

#include "web_portal.h"

#include <cstdio>
#include <mutex>

#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "portal_internal.h"
#include "portal_logic.h"

namespace web_portal {
namespace {

constexpr const char *kTag = "web_portal";
constexpr uint64_t kRetryPeriodUs = 2'000'000;  // FOLLOUP_UI_PORT §19, The setup page's server

// Start and Stop run on the Wi-Fi service's handler task, the retry on esp_timer's task: one mutex holds what they
// share. Nothing under it waits on either task — the halves' starts and stops wait only on the portal's own tasks.
std::mutex s_mutex;
bool s_wanted = false;  // between a Start and the next Stop
Told s_told;
esp_timer_handle_t s_retry = nullptr;  // made at the first Start, kept

// A Start's halves on the device, for StartHalves: Find reads the access point's address as text and its lwIP
// interface's name, and fails while the interface is not made yet (the Wi-Fi service makes it the first time the
// access point turns on, then keeps it).
struct DeviceHalves {
    char ip[16] = "";
    char if_name[8] = "";

    bool Find()
    {
        esp_netif_t *ap = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
        esp_netif_ip_info_t info = {};
        if (ap == nullptr || esp_netif_get_ip_info(ap, &info) != ESP_OK || info.ip.addr == 0 ||
            esp_netif_get_netif_impl_name(ap, if_name) != ESP_OK) {
            return false;
        }
        std::snprintf(ip, sizeof ip, IPSTR, IP2STR(&info.ip));
        return true;
    }
    bool DnsUp() { return DnsRunning(); }
    bool ServerUp() { return ServerRunning(); }
    int DnsStart() { return web_portal::DnsStart(ip, if_name); }
    int ServerStart() { return web_portal::ServerStart(ip, if_name); }
    void Tell(const char *half, int err)
    {
        ESP_LOGE(kTag, "%s not started: %s; tried again every %u s", half, esp_err_to_name(err),
                 static_cast<unsigned>(kRetryPeriodUs / 1'000'000));
    }
};

// One Start's attempt, then the retry armed or disarmed by what it left. Under s_mutex.
esp_err_t StartLocked()
{
    DeviceHalves halves;
    const esp_err_t err = StartHalves(halves, s_told, ESP_ERR_NOT_FOUND);
    if (s_retry == nullptr) {
        return err;
    }
    const bool keep = KeepRetrying(s_wanted, DnsRunning(), ServerRunning());
    if (keep && !esp_timer_is_active(s_retry)) {
        (void)esp_timer_start_periodic(s_retry, kRetryPeriodUs);
    } else if (!keep && esp_timer_is_active(s_retry)) {
        (void)esp_timer_stop(s_retry);
    }
    return err;
}

// The retry, on esp_timer's task. A Start or Stop under way holds the mutex and is left to finish: this tick is
// skipped rather than block the task every other timer runs on, and Stop's DNS wait can take two seconds.
void Retry(void *)
{
    std::unique_lock<std::mutex> lock(s_mutex, std::try_to_lock);
    if (lock.owns_lock() && s_wanted) {
        (void)StartLocked();
    }
}

}  // namespace

esp_err_t Start()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    s_wanted = true;
    if (s_retry == nullptr) {
        const esp_timer_create_args_t args = {.callback = Retry,
                                              .arg = nullptr,
                                              .dispatch_method = ESP_TIMER_TASK,
                                              .name = "portal_retry",
                                              .skip_unhandled_events = true};
        if (esp_timer_create(&args, &s_retry) != ESP_OK) {
            s_retry = nullptr;
            ESP_LOGE(kTag, "the retry timer was not made: a half that fails waits for the next Wi-Fi event");
        }
    }
    return StartLocked();
}

void Stop()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    s_wanted = false;
    if (s_retry != nullptr && esp_timer_is_active(s_retry)) {
        (void)esp_timer_stop(s_retry);
    }
    ServerStop();
    DnsStop();
    s_told = Told{};
}

bool Running()
{
    return ServerRunning();
}

}  // namespace web_portal
