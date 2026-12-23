#include "timezone_service.h"

#include <atomic>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <sys/time.h>

#include "devices.h"
#include "esp_log.h"
#include "esp_netif_sntp.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"

namespace timezone_service {
namespace {

constexpr const char *kTag = "TimezoneService";
// A clock before it was never set: a local date before 2020, the first year Time's rollers offer and where they start
// on a clock never set (FOLLOUP_UI_PORT §5), so that start saves in every zone. The old's floor was an epoch,
// 2020-09-13 (1600000000), which refused it; an epoch would also refuse 2020-01-01 in a zone east of UTC.
constexpr int kMinYear = 2020;

// Where the zone is kept: the old's namespace and key, so the name is the old's catalogue name.
constexpr const char *kNvsNamespace = "timezone";
constexpr const char *kTimezoneNameKey = "tz_name";

struct Zone {
    const char *name;       // the old's catalogue name, kept in NVS
    const char *tz_string;  // POSIX TZ, with its daylight-saving rule
};
// The earlier firmware's `kTimezones`, in its order: Time's dropdown lists the same 15 in this order.
constexpr Zone kZones[kZoneCount] = {
    {"North_America_Eastern", "EST5EDT,M3.2.0,M11.1.0"},
    {"North_America_Central", "CST6CDT,M3.2.0,M11.1.0"},
    {"North_America_Mountain", "MST7MDT,M3.2.0,M11.1.0"},
    {"North_America_Pacific", "PST8PDT,M3.2.0,M11.1.0"},
    {"North_America_Alaska", "AKST9AKDT,M3.2.0,M11.1.0"},
    {"North_America_Hawaii", "HST10"},
    {"UTC", "UTC0"},
    {"UK", "GMT0BST,M3.5.0,M10.5.0"},
    {"Central_Europe", "CET-1CEST,M3.5.0,M10.5.0"},
    {"Eastern_Europe", "EET-2EEST,M3.5.0,M10.5.0"},
    {"Japan", "JST-9"},
    {"China", "CST-8"},
    {"Australia_Eastern", "AEST-10AEDT,M10.1.0,M4.1.0"},
    {"Australia_Central", "ACST-9:30ACDT,M10.1.0,M4.1.0"},
    {"Australia_Western", "AWST-8"},
};

// The network's time (slice 4): the old's servers, chosen by the zone as its PickDefaultNtpServer did.
constexpr const char *kDefaultNtpServer = "pool.ntp.org";
constexpr const char *kChinaNtpServer = "cn.pool.ntp.org";
// How long a sync waits for the network's answer. The old waited 2 s, but lwIP's SNTP sends its first request after a
// random delay of up to 5 s (CONFIG_LWIP_SNTP_MAXIMUM_STARTUP_DELAY), so most of its syncs ended unanswered while the
// answer still set the clock later; 15 s covers that delay, the server's name and the answer (FOLLOUP_UI_PORT §19).
constexpr uint32_t kSyncTimeoutMs = 15000;
// The old's sync worker's 6 KB: its note says SNTP's path overflowed a 4 KB task. In internal RAM for a sync's length
// only, as the task ends with it; the handler draws nothing on it, so the stack holds SNTP, the RTC write and the log.
constexpr uint32_t kSyncStackBytes = 6144;
constexpr UBaseType_t kSyncPriority = 2;  // under LVGL's task and the input watcher, beside the status task

std::atomic<bool> s_time_valid = false;
// A manual time's two writes, the RTC's and the system's, as one, and a zone's NVS write, its TZ and the system clock
// it moves: Time's Save on LVGL's task and the bench's `clock set` on the console's could otherwise interleave and
// leave the clocks apart until the next boot. A read of the local time takes it too, so the status task never reads
// the old instant in the new zone, a wall time off by the zones' offset. Lock order: the display's lock, then this.
std::mutex s_write_mutex;
std::atomic<TimeSource> s_time_source = TimeSource::kUnknown;
std::atomic<int> s_zone = kDefaultZone;

// One sync at a time. s_sync_mutex covers the four below and is never held with s_write_mutex or across a task's start.
std::mutex s_sync_mutex;
bool s_network_connected = false;
bool s_sync_running = false;
bool s_sync_asked = false;  // Time's Save asked for the running sync: its outcome is told as the save's
std::atomic<SyncHandler> s_sync_handler = nullptr;

bool BeforeFloor(const std::tm &local)
{
    return local.tm_year + 1900 < kMinYear;
}

// The local time now, with s_write_mutex held by the caller.
bool LocalNow(std::tm *out)
{
    if (!s_time_valid || out == nullptr) {
        return false;
    }
    const time_t now = time(nullptr);
    return localtime_r(&now, out) != nullptr;
}

// The local time now in `pattern`; empty while the clock is not set.
std::string Format(const char *pattern)
{
    std::tm local_tm = {};
    char buffer[16] = {};
    if (!ReadLocalTime(&local_tm) || strftime(buffer, sizeof buffer, pattern, &local_tm) == 0) {
        return {};
    }
    return buffer;
}

bool SetSystemEpoch(time_t epoch_seconds, TimeSource source)
{
    timeval tv = {
        .tv_sec = epoch_seconds,
        .tv_usec = 0,
    };
    if (settimeofday(&tv, nullptr) != 0) {
        ESP_LOGE(kTag, "Failed to set system time");
        return false;
    }
    s_time_source = source;
    s_time_valid = true;
    return true;
}

bool SetSystemTimeFromRtc()
{
    std::tm local_tm = {};
    if (devices::ReadClock(&local_tm) != ESP_OK || BeforeFloor(local_tm)) {
        return false;
    }
    local_tm.tm_isdst = -1;
    return SetSystemEpoch(mktime(&local_tm), TimeSource::kRtc);
}

// The old's `ApplyTimezoneByName`: the zone's rule becomes the C library's, so localtime and mktime read it.
void ApplyZone(int index)
{
    setenv("TZ", kZones[index].tz_string, 1);
    tzset();
    s_zone = index;
}

// The zone NVS keeps, or the default when none is kept or the name is not in the catalogue.
int LoadZone()
{
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READONLY, &handle) != ESP_OK) {
        return kDefaultZone;  // never saved: the namespace does not exist yet
    }
    char name[32] = {};
    size_t size = sizeof name;
    const esp_err_t err = nvs_get_str(handle, kTimezoneNameKey, name, &size);
    nvs_close(handle);
    if (err != ESP_OK) {
        return kDefaultZone;
    }
    for (int i = 0; i < kZoneCount; ++i) {
        if (std::strcmp(name, kZones[i].name) == 0) {
            return i;
        }
    }
    ESP_LOGW(kTag, "kept zone '%s' is not in the catalogue: %s", name, kZones[kDefaultZone].name);
    return kDefaultZone;
}

bool StoreZone(int index)
{
    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open(kNvsNamespace, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "zone not kept: %s", esp_err_to_name(err));
        return false;
    }
    err = nvs_set_str(handle, kTimezoneNameKey, kZones[index].name);
    if (err == ESP_OK) {
        err = nvs_commit(handle);
    }
    nvs_close(handle);
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "zone not kept: %s", esp_err_to_name(err));
    }
    return err == ESP_OK;
}

// Asks the network once and waits for its answer. SNTP sets the system clock itself as the answer lands; the RTC holds
// local wall time, so it follows. Stopped after one answer, or none, so no later answer moves the clock unasked.
bool SyncOnce()
{
    const bool china = std::strcmp(kZones[s_zone].tz_string, "CST-8") == 0;
    esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG(china ? kChinaNtpServer : kDefaultNtpServer);
    esp_err_t err = esp_netif_sntp_init(&config);
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "network time not asked: %s", esp_err_to_name(err));
        return false;
    }
    err = esp_netif_sntp_sync_wait(pdMS_TO_TICKS(kSyncTimeoutMs));
    esp_netif_sntp_deinit();
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "network time: no answer in %u ms", static_cast<unsigned>(kSyncTimeoutMs));
        return false;
    }
    const std::lock_guard<std::mutex> lock(s_write_mutex);
    const time_t now = time(nullptr);
    std::tm local = {};
    if (localtime_r(&now, &local) == nullptr || BeforeFloor(local)) {
        ESP_LOGW(kTag, "network time refused: before the clock's floor");
        return false;
    }
    if (devices::SetClock(local) != ESP_OK) {
        ESP_LOGW(kTag, "network time set the clock, but not the RTC: the next boot reads the RTC's");
    }
    s_time_source = TimeSource::kNtp;
    s_time_valid = true;
    ESP_LOGI(kTag, "clock set from the network");
    return true;
}

void SyncTask(void *)
{
    const bool succeeded = SyncOnce();
    bool asked = false;
    {
        const std::lock_guard<std::mutex> lock(s_sync_mutex);
        asked = s_sync_asked;
        s_sync_asked = false;
        s_sync_running = false;
    }
    if (const SyncHandler handler = s_sync_handler.load(); handler != nullptr) {
        handler(succeeded, asked);
    }
    ESP_LOGI(kTag, "time_sync: %u bytes of its stack never used", static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
    vTaskDelete(nullptr);
}

// Starts a sync, or joins the one running: a Save's ask then takes that sync's outcome.
bool StartSync(bool asked)
{
    {
        const std::lock_guard<std::mutex> lock(s_sync_mutex);
        if (s_sync_running) {
            s_sync_asked = s_sync_asked || asked;
            return true;
        }
        s_sync_running = true;
        s_sync_asked = asked;
    }
    if (xTaskCreate(SyncTask, "time_sync", kSyncStackBytes, nullptr, kSyncPriority, nullptr) == pdPASS) {
        return true;
    }
    ESP_LOGW(kTag, "network time not asked: its task did not start");
    const std::lock_guard<std::mutex> lock(s_sync_mutex);
    s_sync_running = false;
    s_sync_asked = false;
    return false;
}

}  // namespace

esp_err_t Init()
{
    ApplyZone(LoadZone());  // before the RTC is read, so its local time is read in the zone
    ESP_LOGI(kTag, "zone: %s", kZones[s_zone].name);
    if (!SetSystemTimeFromRtc()) {
        ESP_LOGW(kTag, "RTC time unavailable or invalid at startup: the clock is not set");
        return ESP_ERR_INVALID_STATE;
    }
    const RuntimeSnapshot snapshot = GetSnapshot();
    ESP_LOGI(kTag, "clock set from the RTC: %s %s", snapshot.current_date.c_str(), snapshot.current_time.c_str());
    return ESP_OK;
}

RuntimeSnapshot GetSnapshot()
{
    RuntimeSnapshot snapshot;
    snapshot.time_valid = s_time_valid;
    snapshot.time_source = s_time_source;
    snapshot.current_date = Format("%Y-%m-%d");
    snapshot.current_time = Format("%H:%M");
    return snapshot;
}

bool ReadLocalTime(std::tm *out)
{
    const std::lock_guard<std::mutex> lock(s_write_mutex);
    return LocalNow(out);
}

bool LocalTimeOf(std::time_t when, std::tm *out)
{
    if (out == nullptr) {
        return false;
    }
    const std::lock_guard<std::mutex> lock(s_write_mutex);
    return localtime_r(&when, out) != nullptr;
}

bool SetManualDateTime(const std::tm &local)
{
    std::tm value = local;
    value.tm_sec = 0;
    value.tm_isdst = -1;
    const std::lock_guard<std::mutex> lock(s_write_mutex);  // before mktime, so a zone change cannot land between
    const time_t epoch = mktime(&value);  // normalises `value` too: its weekday is set for the RTC
    if (BeforeFloor(value)) {
        ESP_LOGW(kTag, "manual time refused: before the clock's floor");
        return false;
    }
    if (devices::SetClock(value) != ESP_OK) {
        ESP_LOGW(kTag, "manual time refused: the RTC was not written");
        return false;
    }
    return SetSystemEpoch(epoch, TimeSource::kManual);
}

int ZoneIndex()
{
    return s_zone;
}

const char *ZoneName(int index)
{
    return index >= 0 && index < kZoneCount ? kZones[index].name : nullptr;
}

bool SetZone(int index)
{
    if (index < 0 || index >= kZoneCount) {
        return false;
    }
    const std::lock_guard<std::mutex> lock(s_write_mutex);
    if (index == s_zone) {
        return true;
    }
    if (!StoreZone(index)) {
        return false;
    }
    // The wall clock stays: the RTC holds local time and is not written, and the system clock moves so the same wall
    // time reads in the new zone.
    std::tm wall = {};
    const bool set = LocalNow(&wall);
    ApplyZone(index);
    if (set) {
        wall.tm_isdst = -1;
        if (!SetSystemEpoch(mktime(&wall), s_time_source)) {
            ESP_LOGW(kTag, "zone applied, but the clock did not move with it: off by the offset until the next boot");
        }
    }
    ESP_LOGI(kTag, "zone: %s", kZones[index].name);
    return true;
}

void SetSyncHandler(SyncHandler handler)
{
    s_sync_handler = handler;
}

void SetNetworkConnected(bool connected)
{
    bool joined = false;
    {
        const std::lock_guard<std::mutex> lock(s_sync_mutex);
        joined = connected && !s_network_connected;
        s_network_connected = connected;
    }
    if (joined) {
        StartSync(false);
    }
}

bool RequestSync()
{
    {
        const std::lock_guard<std::mutex> lock(s_sync_mutex);
        if (!s_network_connected) {
            return false;
        }
    }
    return StartSync(true);
}

bool IsSyncInProgress()
{
    const std::lock_guard<std::mutex> lock(s_sync_mutex);
    return s_sync_running;
}

const char *TimeSourceName(TimeSource source)
{
    switch (source) {
    case TimeSource::kRtc:    return "rtc";
    case TimeSource::kManual: return "manual";
    case TimeSource::kNtp:    return "ntp";
    case TimeSource::kUnknown: break;
    }
    return "unknown";
}

}  // namespace timezone_service
