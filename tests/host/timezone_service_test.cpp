// Host test of the time service (components/timezone_service/timezone_service.cpp), slice 2 of the port, on the
// computer with no board: the RTC (devices::ReadClock, devices::SetClock) and the system clock's write (settimeofday,
// turned into host_settimeofday by tests/host/stubs/services/sys/time.h) are stand-ins the test sets. It checks that a
// never-set or pre-2020 RTC leaves the clock unset; that a set one sets the system clock to its time, read as UTC, from
// source `rtc`; that a manual time writes the RTC first, with its seconds kept and its weekday set, then the system
// clock, from source `manual`; that 2020-01-01, where Time's rollers start, saves; and that a time before it, or one
// the RTC refuses, writes nothing to the system clock. The zone (NVS stand-ins here): the kept one is applied at boot
// before the RTC is read, the old's default when none is kept or its name is unknown; the floor is the local date, so
// 2020-01-01 saves east of UTC; a zone change is kept by name and moves the system clock so the wall clock stays,
// writing no RTC; the same zone, one out of range or NVS refusing changes nothing (FOLLOUP_UI_PORT §19, The clock).
// The network's time (SNTP stand-ins here, the sync's task held and run by the test): a join starts one sync and Sync
// joins it, Sync is refused with no network, an answer writes the RTC from source `ntp`, SNTP is stopped after each
// sync answered or not, China asks cn.pool.ntp.org, and a task that cannot start leaves nothing running. The override
// (NVS stand-in "time_override"): a time set by hand turns it on, a restart reads it back, a join asks nothing while it
// holds, Sync's answer ends it and a failed one keeps it, a time set by hand while a join's sync waits beats its answer
// with the RTC read back, and Sync pressed after that time is the later word. The phone's clock sets the time and ends
// the override, and a Sync waiting as it lands still succeeds.
// host-sources: components/timezone_service/timezone_service.cpp
// Build and run: bash tests/host/run.sh timezone_service

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>
#include <sys/time.h>

#include "devices.h"
#include "esp_netif_sntp.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "timezone_service.h"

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

// The RTC.
esp_err_t s_read_err = ESP_OK;
std::tm s_rtc = {};
esp_err_t s_write_err = ESP_OK;
int s_rtc_writes = 0;
int s_rtc_reads = 0;
std::tm s_rtc_written = {};

// The system clock.
int s_system_sets = 0;
time_t s_system_epoch = 0;
int s_system_result = 0;
int s_rtc_writes_at_system_set = -1;  // how many RTC writes had happened when the system clock was set

std::tm At(int year, int month, int day, int hour, int minute, int second = 0)
{
    std::tm t = {};
    t.tm_year = year - 1900;
    t.tm_mon = month - 1;
    t.tm_mday = day;
    t.tm_hour = hour;
    t.tm_min = minute;
    t.tm_sec = second;
    return t;
}

// The epoch of a UTC date, which the service's mktime gives with TZ at UTC.
time_t Utc(int year, int month, int day, int hour, int minute)
{
    std::tm t = At(year, month, day, hour, minute);
    return timegm(&t);
}

}  // namespace

int host_settimeofday(const struct timeval *tv, const void *)
{
    ++s_system_sets;
    s_system_epoch = tv->tv_sec;
    s_rtc_writes_at_system_set = s_rtc_writes;
    return s_system_result;
}

// NVS: the one key the service keeps, "tz_name" in namespace "timezone".
bool s_nvs_has = true;
std::string s_nvs_name = "UTC";  // the tests before the zone's read the clock in UTC
esp_err_t s_nvs_set_err = ESP_OK;
int s_nvs_writes = 0;
std::string s_nvs_namespace;

esp_err_t nvs_open(const char *name_space, nvs_open_mode_t mode, nvs_handle_t *out)
{
    s_nvs_namespace = name_space;
    *out = 1;
    return mode == NVS_READONLY && !s_nvs_has ? ESP_ERR_NVS_NOT_FOUND : ESP_OK;
}
esp_err_t nvs_get_str(nvs_handle_t, const char *key, char *out, size_t *length)
{
    if (!s_nvs_has || std::string(key) != "tz_name" || s_nvs_name.size() + 1 > *length) {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    std::snprintf(out, *length, "%s", s_nvs_name.c_str());
    *length = s_nvs_name.size() + 1;
    return ESP_OK;
}
esp_err_t nvs_set_str(nvs_handle_t, const char *key, const char *value)
{
    if (s_nvs_set_err != ESP_OK) {
        return s_nvs_set_err;
    }
    ++s_nvs_writes;
    s_nvs_has = std::string(key) == "tz_name";
    s_nvs_name = value;
    return ESP_OK;
}
// The override, "time_override" beside it.
bool s_override_kept = false;
uint8_t s_override_value = 0;
int s_override_writes = 0;
esp_err_t nvs_get_u8(nvs_handle_t, const char *key, uint8_t *out)
{
    if (!s_override_kept || std::string(key) != "time_override") {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    *out = s_override_value;
    return ESP_OK;
}
esp_err_t nvs_set_u8(nvs_handle_t, const char *key, uint8_t value)
{
    if (s_nvs_set_err != ESP_OK) {
        return s_nvs_set_err;
    }
    ++s_override_writes;
    s_override_kept = std::string(key) == "time_override";
    s_override_value = value;
    return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t) { return ESP_OK; }
void nvs_close(nvs_handle_t) {}

namespace devices {
esp_err_t ReadClock(std::tm *out)
{
    ++s_rtc_reads;
    *out = s_rtc;
    return s_read_err;
}
esp_err_t SetClock(const std::tm &when)
{
    ++s_rtc_writes;
    s_rtc_written = when;
    return s_write_err;
}
}  // namespace devices

// SNTP: the server asked, the answer (or none), and the stop after each sync.
std::string s_sntp_server;
esp_err_t s_sntp_init_err = ESP_OK;
esp_err_t s_sntp_wait_err = ESP_OK;
TickType_t s_sntp_wait_ticks = 0;
int s_sntp_inits = 0;
int s_sntp_deinits = 0;

esp_err_t esp_netif_sntp_init(const esp_sntp_config_t *config)
{
    ++s_sntp_inits;
    s_sntp_server = config->server;
    return s_sntp_init_err;
}
esp_err_t esp_netif_sntp_sync_wait(TickType_t ticks)
{
    s_sntp_wait_ticks = ticks;
    return s_sntp_wait_err;
}
void esp_netif_sntp_deinit(void)
{
    ++s_sntp_deinits;
}

namespace {

namespace tz = timezone_service;

// The sync's task: held until the test runs it, so a second ask can land while one is running.
void (*s_held_task)(void *) = nullptr;
int s_tasks_made = 0;
int s_tasks_deleted = 0;
BaseType_t s_task_result = pdPASS;

BaseType_t HoldTask(void (*task)(void *), const char *name, void *)
{
    if (s_task_result != pdPASS) {
        return s_task_result;
    }
    ++s_tasks_made;
    Check(std::string(name) == "time_sync", "the sync's task is time_sync");
    s_held_task = task;
    return pdPASS;
}

void RunHeldTask()
{
    void (*task)(void *) = s_held_task;
    s_held_task = nullptr;
    if (task != nullptr) {
        task(nullptr);
    }
}

// What the handler heard.
int s_handled = 0;
bool s_handled_succeeded = false;
bool s_handled_asked = false;

void OnSync(bool succeeded, bool asked)
{
    ++s_handled;
    s_handled_succeeded = succeeded;
    s_handled_asked = asked;
}

void TestBoot()
{
    // A clock never set: the RTC's oscillator-stop flag fails the read.
    s_read_err = ESP_FAIL;
    Check(tz::Init() == ESP_ERR_INVALID_STATE, "an RTC never set: Init says so");
    Check(!tz::GetSnapshot().time_valid && s_system_sets == 0, "an RTC never set: the clock is not set");
    std::tm local = {};
    Check(!tz::ReadLocalTime(&local), "an RTC never set: no local time");
    Check(tz::GetSnapshot().current_date.empty(), "an RTC never set: no date");

    // An RTC before 2020: unset too.
    s_read_err = ESP_OK;
    s_rtc = At(2019, 12, 31, 23, 59);
    Check(tz::Init() == ESP_ERR_INVALID_STATE && s_system_sets == 0, "an RTC on 2019-12-31: the clock is not set");

    // A set RTC: its local time becomes the system clock, read as UTC.
    s_rtc = At(2026, 11, 29, 10, 42, 30);
    Check(tz::Init() == ESP_OK, "a set RTC: Init sets the clock");
    Check(s_system_sets == 1 && s_system_epoch == Utc(2026, 11, 29, 10, 42) + 30,
          "the system clock is the RTC's time read as UTC");
    const tz::RuntimeSnapshot snapshot = tz::GetSnapshot();
    Check(snapshot.time_valid && snapshot.time_source == tz::TimeSource::kRtc, "the source is the RTC");
    Check(std::string(tz::TimeSourceName(snapshot.time_source)) == "rtc", "the source's name is rtc");
    Check(!tz::IsOverridden(), "none kept: no override");
}

void TestManual()
{
    // A manual time: the RTC first, its seconds kept and its weekday set, then the system clock.
    s_write_err = ESP_OK;
    s_system_result = 0;
    int rtc_writes = s_rtc_writes;
    int system_sets = s_system_sets;
    Check(tz::SetManualDateTime(At(2027, 2, 3, 16, 5, 44)), "2027-02-03 16:05:44 saves");
    Check(s_rtc_writes == rtc_writes + 1 && s_rtc_written.tm_sec == 44 && s_rtc_written.tm_hour == 16 &&
              s_rtc_written.tm_wday == 3,
          "the RTC is written 16:05:44, a Wednesday");
    Check(s_system_sets == system_sets + 1 && s_system_epoch == Utc(2027, 2, 3, 16, 5) + 44,
          "then the system clock, at 16:05:44 UTC");
    Check(s_rtc_writes_at_system_set == s_rtc_writes, "the RTC is written before the system clock");
    Check(tz::GetSnapshot().time_source == tz::TimeSource::kManual, "the source is manual");
    Check(tz::IsOverridden() && s_override_kept && s_override_value == 1,
          "a time set by hand overrides the network, kept in NVS as time_override");

    // The rollers' start on a clock never set saves: the floor is 2020-01-01.
    Check(tz::SetManualDateTime(At(2020, 1, 1, 0, 0)), "2020-01-01 00:00, where the rollers start, saves");
    Check(s_system_epoch == Utc(2020, 1, 1, 0, 0) && s_rtc_written.tm_wday == 3,
          "2020-01-01 is a Wednesday, set to the minute");

    // Before the floor: nothing is written.
    rtc_writes = s_rtc_writes;
    system_sets = s_system_sets;
    Check(!tz::SetManualDateTime(At(2019, 12, 31, 23, 59)), "2019-12-31 23:59 is refused");
    Check(s_rtc_writes == rtc_writes && s_system_sets == system_sets, "a refused time writes neither clock");

    // The RTC refuses the write: the system clock is not touched, and the source stays.
    s_write_err = ESP_FAIL;
    Check(!tz::SetManualDateTime(At(2028, 6, 1, 8, 0)), "a write the RTC refuses fails");
    Check(s_system_sets == system_sets && s_system_epoch == Utc(2020, 1, 1, 0, 0),
          "a write the RTC refuses leaves the system clock as it was");
    s_write_err = ESP_OK;
}

void TestZone()
{
    s_read_err = ESP_OK;
    s_rtc = At(2026, 11, 29, 10, 42);

    // The kept zone is applied at boot, before the RTC is read: its wall time is read in the zone.
    s_nvs_has = true;
    s_nvs_name = "Japan";
    Check(tz::Init() == ESP_OK && tz::ZoneIndex() == 10 && std::string(std::getenv("TZ")) == "JST-9",
          "the kept zone, Japan, is applied at boot");
    Check(s_nvs_namespace == "timezone", "the zone is read from the old's namespace, timezone");
    Check(s_system_epoch == Utc(2026, 11, 29, 1, 42), "the RTC's 10:42 is read as 10:42 in Japan, 01:42 UTC");

    // None kept, or a name not in the catalogue: North_America_Eastern, the old's default, and nothing written.
    s_nvs_has = false;
    const int nvs_writes = s_nvs_writes;
    tz::Init();
    Check(tz::ZoneIndex() == tz::kDefaultZone &&
              std::string(tz::ZoneName(tz::ZoneIndex())) == "North_America_Eastern" &&
              std::string(std::getenv("TZ")) == "EST5EDT,M3.2.0,M11.1.0",
          "no zone kept: North_America_Eastern, the old's default");
    s_nvs_has = true;
    s_nvs_name = "Atlantis";
    tz::Init();
    Check(tz::ZoneIndex() == tz::kDefaultZone && s_nvs_writes == nvs_writes, "an unknown name: the default, unwritten");

    // The floor is the local date: 2020-01-01 00:00 saves in Japan, though it is 2019 in UTC.
    s_nvs_name = "Japan";
    tz::Init();
    Check(tz::SetManualDateTime(At(2020, 1, 1, 0, 0)), "2020-01-01 00:00 in Japan saves");
}

void TestZoneChange()
{
    s_read_err = ESP_OK;
    s_nvs_has = true;

    // A zone change keeps it in NVS and keeps the wall clock: no RTC write, the system clock moved by the offset.
    s_nvs_name = "UTC";
    tz::Init();
    Check(tz::ZoneIndex() == 6, "UTC is applied");
    const int nvs_writes = s_nvs_writes;
    const int rtc_writes = s_rtc_writes;
    const time_t before = time(nullptr);
    Check(tz::SetZone(10), "the zone becomes Japan");
    Check(s_nvs_name == "Japan" && s_nvs_writes == nvs_writes + 1 && std::string(std::getenv("TZ")) == "JST-9",
          "Japan is kept by name in NVS and applied");
    const time_t moved = before - 9 * 3600;
    Check(s_rtc_writes == rtc_writes && s_system_epoch >= moved - 2 && s_system_epoch <= moved + 2,
          "the wall clock stays: no RTC write, and the system clock is 9 hours earlier in UTC");
    Check(tz::GetSnapshot().time_source == tz::TimeSource::kRtc, "the clock's source stays");

    // The same zone writes nothing; out of range, or NVS refusing, changes nothing.
    int sets = s_system_sets;
    Check(tz::SetZone(10) && s_nvs_writes == nvs_writes + 1 && s_system_sets == sets, "the same zone writes nothing");
    Check(!tz::SetZone(tz::kZoneCount) && !tz::SetZone(-1) && tz::ZoneIndex() == 10, "a zone out of range is refused");
    s_nvs_set_err = ESP_FAIL;
    Check(!tz::SetZone(3) && tz::ZoneIndex() == 10 && std::string(std::getenv("TZ")) == "JST-9" &&
              s_system_sets == sets,
          "NVS refusing: the zone and the clock as they were");
    s_nvs_set_err = ESP_OK;
    Check(tz::ZoneName(tz::kZoneCount) == nullptr && std::string(tz::ZoneName(3)) == "North_America_Pacific",
          "the zones' names are the old's");

    // A recording's instant in the zone applied: 2026-11-29 09:15 UTC is 18:15 in Japan, with or without a clock set.
    std::tm local = {};
    Check(tz::LocalTimeOf(1795943700, &local) && local.tm_hour == 18 && local.tm_min == 15 && local.tm_mday == 29,
          "an instant read in Japan's zone");
    Check(!tz::LocalTimeOf(1795943700, nullptr), "no place to put it: false");

    // A clock never set: the zone is kept and applied, and no clock is set.
    s_read_err = ESP_FAIL;
    s_nvs_name = "UTC";
    sets = s_system_sets;
    Check(tz::Init() == ESP_ERR_INVALID_STATE && tz::ZoneIndex() == 6 && s_system_sets == sets,
          "an RTC never set: the zone is applied all the same, and no clock is set");
    s_read_err = ESP_OK;
}

// A join starts one sync and Sync joins it; the answer sets the clock and the RTC from source ntp.
void TestSyncJoin()
{
    host_stub::g_task_create = HoldTask;
    host_stub::g_task_delete = [](TaskHandle_t) { ++s_tasks_deleted; };
    tz::SetSyncHandler(OnSync);
    s_nvs_name = "UTC";
    s_override_kept = false;  // the tests before set times by hand: this one starts with the network in charge
    tz::Init();
    Check(!tz::IsOverridden(), "no override kept: none at boot");

    // No network: Sync's ask is refused and nothing starts.
    Check(!tz::RequestSync() && s_tasks_made == 0 && !tz::IsSyncInProgress(), "no network: no sync is asked");

    // A join starts one sync; another "joined" while it runs starts none.
    tz::SetNetworkConnected(true);
    Check(s_tasks_made == 1 && tz::IsSyncInProgress(), "a join starts a sync");
    tz::SetNetworkConnected(true);
    Check(s_tasks_made == 1, "still joined: no second sync");

    // Sync asks while the join's sync runs: it joins that sync, and the outcome is told as Sync's.
    Check(tz::RequestSync() && s_tasks_made == 1, "Sync joins the sync already running");

    // A drop and a rejoin while it runs: the rejoin joins it too, and Sync's ask is kept.
    tz::SetNetworkConnected(false);
    tz::SetNetworkConnected(true);
    Check(s_tasks_made == 1, "a rejoin during the sync starts no second one");

    // The network answers: the RTC takes the local time, the source is ntp, SNTP is stopped and the task ends.
    const int rtc_writes = s_rtc_writes;
    RunHeldTask();
    Check(s_sntp_server == "pool.ntp.org", "outside China the server is pool.ntp.org");
    Check(s_sntp_wait_ticks == pdMS_TO_TICKS(15000), "the sync waits 15 s for the answer");
    Check(s_sntp_inits == 1 && s_sntp_deinits == 1, "SNTP is stopped after its answer");
    Check(s_rtc_writes == rtc_writes + 1 && s_rtc_written.tm_year + 1900 >= 2020, "the RTC is written with the time");
    Check(tz::GetSnapshot().time_source == tz::TimeSource::kNtp && tz::GetSnapshot().time_valid,
          "the clock is set, from source ntp");
    Check(std::string(tz::TimeSourceName(tz::TimeSource::kNtp)) == "ntp", "the source's name is ntp");
    Check(s_handled == 1 && s_handled_succeeded && s_handled_asked, "the handler hears a success Sync asked for");
    Check(!tz::IsSyncInProgress() && s_tasks_deleted == 1, "the sync's task ends");
    tz::SetNetworkConnected(true);
    Check(s_tasks_made == 1 && !tz::IsSyncInProgress(), "still joined after the sync: no new one");
}

// No answer, SNTP that will not start, and an RTC that refuses the answer's write.
void TestSyncFailures()
{
    const int rtc_writes = s_rtc_writes;

    // Sync asks alone, and the network does not answer: SNTP is stopped all the same, and no RTC write.
    s_sntp_wait_err = ESP_ERR_TIMEOUT;
    Check(tz::RequestSync() && s_tasks_made == 2, "Sync asks the network");
    RunHeldTask();
    Check(s_sntp_deinits == 2 && s_rtc_writes == rtc_writes, "no answer: SNTP stopped, the RTC not written");
    Check(s_handled == 2 && !s_handled_succeeded && s_handled_asked, "the handler hears Sync's sync fail");

    // SNTP refuses to start: no wait, no stop, and the handler hears a failure.
    s_sntp_init_err = ESP_FAIL;
    Check(tz::RequestSync(), "Sync asks again, SNTP refusing");
    RunHeldTask();
    Check(s_sntp_inits == 3 && s_sntp_deinits == 2 && s_handled == 3 && !s_handled_succeeded,
          "SNTP not started: the sync fails");
    s_sntp_init_err = ESP_OK;
    s_sntp_wait_err = ESP_OK;

    // The RTC refuses the answer's write: the system clock is the network's all the same, from source ntp.
    Check(tz::SetManualDateTime(At(2027, 2, 3, 16, 5)) && tz::GetSnapshot().time_source == tz::TimeSource::kManual,
          "a manual time first");
    s_write_err = ESP_FAIL;
    Check(tz::RequestSync(), "Sync asks with an RTC that will refuse");
    RunHeldTask();
    Check(s_handled == 4 && s_handled_succeeded && tz::GetSnapshot().time_source == tz::TimeSource::kNtp,
          "the RTC refused: the sync still succeeds, from source ntp");
    s_write_err = ESP_OK;
}

// A drop refuses Sync; a join in China asks China's server; a task that cannot start leaves nothing running.
void TestSyncRejoin()
{
    // A drop, then a join in China: the next sync asks cn.pool.ntp.org, and is not Sync's.
    tz::SetNetworkConnected(false);
    Check(!tz::RequestSync(), "dropped: Sync's ask is refused");
    Check(tz::SetZone(11), "the zone becomes China");
    tz::SetNetworkConnected(true);
    RunHeldTask();
    Check(s_sntp_server == "cn.pool.ntp.org", "in China the server is cn.pool.ntp.org");
    Check(s_handled == 5 && s_handled_succeeded && !s_handled_asked, "a join's sync is not told as Sync's");

    // The task cannot start: the ask fails, and nothing is left running.
    tz::SetNetworkConnected(false);
    s_task_result = pdFAIL;
    tz::SetNetworkConnected(true);
    Check(!tz::IsSyncInProgress(), "a join whose task cannot start leaves no sync running");
    Check(!tz::RequestSync() && !tz::IsSyncInProgress(), "a sync whose task cannot start fails");
    s_task_result = pdPASS;
    Check(tz::RequestSync() && s_held_task != nullptr, "the next ask starts one");
    RunHeldTask();
}

// The tasks made and the outcomes heard before TestOverride, which TestOverrideRace counts from.
int s_override_tasks = 0;
int s_override_handled = 0;

// A time set by hand holds against the network through a restart and later joins, until Sync's answer ends it.
void TestOverride()
{
    tz::SetNetworkConnected(false);
    Check(tz::SetZone(6), "the zone is UTC again");
    s_sntp_wait_err = ESP_OK;
    s_write_err = ESP_OK;

    // Set by hand: kept in NVS, and a join asks nothing.
    Check(tz::SetManualDateTime(At(2027, 3, 1, 9, 0)) && tz::IsOverridden(), "an hour set by hand: the override is on");
    const int tasks = s_tasks_made;
    tz::SetNetworkConnected(true);
    Check(s_tasks_made == tasks && !tz::IsSyncInProgress(), "overridden: a join asks the network nothing");

    // A restart reads the override back, and the next join still asks nothing.
    tz::SetNetworkConnected(false);
    s_rtc = At(2027, 3, 1, 9, 0);
    Check(tz::Init() == ESP_OK && tz::IsOverridden(), "a restart: the override is read back from NVS");
    tz::SetNetworkConnected(true);
    Check(s_tasks_made == tasks, "after the restart a join still asks nothing");

    // Sync asks while overridden; a failed answer keeps the override.
    s_sntp_wait_err = ESP_ERR_TIMEOUT;
    Check(tz::RequestSync() && s_tasks_made == tasks + 1, "Sync asks the network though overridden");
    RunHeldTask();
    Check(tz::IsOverridden() && s_override_value == 1, "no answer: the time set by hand still holds");
    s_sntp_wait_err = ESP_OK;

    // Sync answered: the network's time, and the override ends in NVS too.
    const int handled = s_handled;
    Check(tz::RequestSync(), "Sync asks again");
    RunHeldTask();
    Check(s_handled == handled + 1 && s_handled_succeeded && s_handled_asked, "Sync's answer is told as a success");
    Check(!tz::IsOverridden() && s_override_kept && s_override_value == 0, "Sync's answer ends the override, in NVS");
    Check(tz::GetSnapshot().time_source == tz::TimeSource::kNtp, "the clock is the network's");
    s_override_tasks = tasks;
    s_override_handled = handled;
}

// With no override, a time set by hand while a join's sync waits beats its answer; Sync pressed after it is the later
// word; NVS refusing keeps the override in memory.
void TestOverrideRace()
{
    const int tasks = s_override_tasks;
    const int handled = s_override_handled;

    // A rejoin asks again, and a time set by hand lands while it waits.
    tz::SetNetworkConnected(false);
    tz::SetNetworkConnected(true);
    Check(s_tasks_made == tasks + 3 && tz::IsSyncInProgress(), "not overridden: a join asks the network");
    host_stub::g_now_us = 1000000000;
    Check(tz::SetManualDateTime(At(2027, 3, 1, 10, 0)), "an hour set by hand while the join's sync waits");
    host_stub::g_now_us += 20500000;  // 20.5 s pass before the answer
    const int rtc_writes = s_rtc_writes;
    const int reads = s_rtc_reads;
    RunHeldTask();
    Check(s_handled == handled + 2 && !s_handled_succeeded && !s_handled_asked, "the join's sync is told as failed");
    Check(s_rtc_writes == rtc_writes && s_rtc_reads == reads && s_system_epoch == Utc(2027, 3, 1, 10, 0) + 20,
          "the RTC is neither written nor read: the hand-set time goes back, run on 20 s by esp_timer");
    Check(tz::IsOverridden() && tz::GetSnapshot().time_source == tz::TimeSource::kManual,
          "the override holds, from source manual");

    // A time set by hand, then Sync pressed while the sync waits: Sync is the later word, and its answer stands.
    Check(tz::RequestSync(), "Sync asks the network");
    Check(tz::SetManualDateTime(At(2027, 3, 1, 11, 0)) && tz::RequestSync(), "a time set by hand, then Sync again");
    RunHeldTask();
    Check(s_handled == handled + 3 && s_handled_succeeded && s_handled_asked && !tz::IsOverridden(),
          "Sync pressed after the time set by hand: the network's time, and the override ends");

}

// The phone's clock, the setup page's Sync time: the clock set, its seconds kept, and network time left on. It ends an
// override, a join after it asks the network, and a Sync waiting when it lands still takes the network's answer as its
// own (FOLLOUP_UI_PORT §19, The time set by hand).
void TestPhoneTime()
{
    Check(tz::SetManualDateTime(At(2027, 3, 3, 8, 0)) && tz::IsOverridden(), "a time set by hand: the override on");
    const int rtc_writes = s_rtc_writes;
    Check(tz::SetPhoneDateTime(At(2027, 3, 3, 9, 15, 27)), "the phone's 09:15:27 saves");
    Check(s_rtc_writes == rtc_writes + 1 && s_rtc_written.tm_sec == 27 &&
              s_system_epoch == Utc(2027, 3, 3, 9, 15) + 27 && s_rtc_writes_at_system_set == s_rtc_writes,
          "the RTC, then the system clock, its seconds kept");
    Check(!tz::IsOverridden() && s_override_value == 0 && tz::GetSnapshot().time_source == tz::TimeSource::kManual,
          "the override ends, in NVS too; the source is manual");
    tz::SetNetworkConnected(false);
    const int tasks = s_tasks_made;
    tz::SetNetworkConnected(true);
    Check(s_tasks_made == tasks + 1 && tz::IsSyncInProgress(), "network time on: the next join asks the network");
    RunHeldTask();

    // Sync pressed on Time, then the phone's clock while it waits: the answer stands, told as Sync's success.
    const int handled = s_handled;
    Check(tz::RequestSync() && tz::SetPhoneDateTime(At(2027, 3, 3, 10, 0)), "Sync, then the phone's clock lands");
    RunHeldTask();
    Check(s_handled == handled + 1 && s_handled_succeeded && s_handled_asked &&
              tz::GetSnapshot().time_source == tz::TimeSource::kNtp,
          "Sync's answer lands as its success, from source ntp");

    // Set by hand, Sync pressed, then the phone's clock: the override ends at once, and Sync's answer still lands.
    Check(tz::SetManualDateTime(At(2027, 3, 3, 11, 0)) && tz::RequestSync(), "a time set by hand, then Sync");
    Check(tz::SetPhoneDateTime(At(2027, 3, 3, 11, 5)) && !tz::IsOverridden() && s_override_value == 0,
          "the phone's clock while Sync waits: the override ends at once");
    RunHeldTask();
    Check(s_handled == handled + 2 && s_handled_succeeded && s_handled_asked, "and Sync's answer still lands");

    // Refused: nothing changes, the override included.
    Check(tz::SetManualDateTime(At(2027, 3, 3, 12, 0)), "a time set by hand");
    s_write_err = ESP_FAIL;
    Check(!tz::SetPhoneDateTime(At(2027, 3, 3, 12, 5)) && tz::IsOverridden(), "the RTC refuses: the override holds");
    s_write_err = ESP_OK;
    Check(!tz::SetPhoneDateTime(At(2019, 12, 31, 23, 0)) && tz::IsOverridden(), "before the floor: refused");
    Check(tz::SetPhoneDateTime(At(2027, 3, 3, 12, 10)) && !tz::IsOverridden(), "the phone's clock: network time on");
}

// NVS is written only when it holds otherwise, and again after a refusal, so a refused clear is kept at the next end;
// a restart whose RTC lost the time ends the override; a join's sync that finds the override on when its answer lands
// drops it.
void TestOverrideStore()
{
    // Set by hand twice: one NVS write.
    int writes = s_override_writes;
    Check(tz::SetManualDateTime(At(2027, 3, 2, 8, 0)) && tz::SetManualDateTime(At(2027, 3, 2, 8, 5)),
          "two times set by hand");
    Check(s_override_writes == writes + 1 && s_override_value == 1, "the override is written to NVS once");

    // Sync answered with NVS refusing: off in memory, NVS still on; the next end writes it again.
    s_nvs_set_err = ESP_FAIL;
    Check(tz::RequestSync(), "Sync with NVS refusing");
    RunHeldTask();
    Check(!tz::IsOverridden() && s_override_value == 1, "a refused clear: off in memory, NVS still holds it");
    s_nvs_set_err = ESP_OK;
    writes = s_override_writes;
    Check(tz::SetManualDateTime(At(2027, 3, 2, 9, 0)), "a time set by hand");
    Check(s_override_writes == writes, "NVS already holds it on: no write");
    Check(tz::RequestSync(), "Sync with NVS taking writes");
    RunHeldTask();
    Check(!tz::IsOverridden() && s_override_value == 0 && s_override_writes == writes + 1, "the clear is kept");

    // A restart whose RTC lost the time: the override ends, in NVS too, and a join asks again.
    Check(tz::SetManualDateTime(At(2027, 3, 2, 10, 0)) && s_override_value == 1, "a time set by hand");
    tz::SetNetworkConnected(false);
    s_read_err = ESP_FAIL;
    Check(tz::Init() == ESP_ERR_INVALID_STATE && !tz::IsOverridden() && s_override_value == 0,
          "the RTC lost the time at a restart: the override ends in NVS");
    s_read_err = ESP_OK;
    const int tasks = s_tasks_made;
    tz::SetNetworkConnected(true);
    Check(s_tasks_made == tasks + 1, "the next join asks the network");

    // The override found on when a join's answer lands, with no time set since the ask: dropped all the same.
    s_override_kept = true;
    s_override_value = 1;
    s_rtc = At(2027, 3, 2, 11, 0);
    host_stub::g_now_us = 2000000000;
    Check(tz::Init() == ESP_OK && tz::IsOverridden(), "a restart reads an override while the join's sync waits");
    host_stub::g_now_us += 5000000;
    RunHeldTask();
    Check(!s_handled_succeeded && s_system_epoch == Utc(2027, 3, 2, 11, 0) + 5 && tz::IsOverridden(),
          "a join's answer that finds the override on is dropped, the clock as last set run on");

    tz::SetSyncHandler(nullptr);
    host_stub::g_task_create = nullptr;
    host_stub::g_task_delete = nullptr;
}

}  // namespace

int main()
{
    setenv("TZ", "UTC", 1);
    tzset();
    TestBoot();
    TestManual();
    TestZone();
    TestZoneChange();
    TestSyncJoin();
    TestSyncFailures();
    TestSyncRejoin();
    TestOverride();
    TestOverrideRace();
    TestPhoneTime();
    TestOverrideStore();
    std::printf("timezone service test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
