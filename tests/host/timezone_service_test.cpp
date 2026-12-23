// Host test of the time service (components/timezone_service/timezone_service.cpp), slice 2 of the port, on the
// computer with no board: the RTC (devices::ReadClock, devices::SetClock) and the system clock's write (settimeofday,
// turned into host_settimeofday by tests/host/stubs/services/sys/time.h) are stand-ins the test sets. It checks that a
// never-set or pre-2020 RTC leaves the clock unset; that a set one sets the system clock to its time, read as UTC, from
// source `rtc`; that a manual time writes the RTC first, with its seconds at 0 and its weekday set, then the system
// clock, from source `manual`; that 2020-01-01, where Time's rollers start, saves; and that a time before it, or one
// the RTC refuses, writes nothing to the system clock. The zone (NVS stand-ins here): the kept one is applied at boot
// before the RTC is read, the old's default when none is kept or its name is unknown; the floor is the local date, so
// 2020-01-01 saves east of UTC; a zone change is kept by name and moves the system clock so the wall clock stays,
// writing no RTC; the same zone, one out of range or NVS refusing changes nothing (FOLLOUP_UI_PORT §19, The clock).
// The network's time (SNTP stand-ins here, the sync's task held and run by the test): a join starts one sync and Save
// joins it, Save is refused with no network, an answer writes the RTC from source `ntp`, SNTP is stopped after each
// sync answered or not, China asks cn.pool.ntp.org, and a task that cannot start leaves nothing running.
// host-sources: components/timezone_service/timezone_service.cpp
// Build and run: bash tests/host/run.sh timezone_service

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>
#include <sys/time.h>

#include "devices.h"
#include "esp_netif_sntp.h"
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
esp_err_t nvs_commit(nvs_handle_t) { return ESP_OK; }
void nvs_close(nvs_handle_t) {}

namespace devices {
esp_err_t ReadClock(std::tm *out)
{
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
}

void TestManual()
{
    // A manual time: the RTC first, its seconds at 0 and its weekday set, then the system clock.
    s_write_err = ESP_OK;
    s_system_result = 0;
    int rtc_writes = s_rtc_writes;
    int system_sets = s_system_sets;
    Check(tz::SetManualDateTime(At(2027, 2, 3, 16, 5, 44)), "2027-02-03 16:05 saves");
    Check(s_rtc_writes == rtc_writes + 1 && s_rtc_written.tm_sec == 0 && s_rtc_written.tm_hour == 16 &&
              s_rtc_written.tm_wday == 3,
          "the RTC is written 16:05:00, a Wednesday");
    Check(s_system_sets == system_sets + 1 && s_system_epoch == Utc(2027, 2, 3, 16, 5),
          "then the system clock, at 16:05:00 UTC");
    Check(s_rtc_writes_at_system_set == s_rtc_writes, "the RTC is written before the system clock");
    Check(tz::GetSnapshot().time_source == tz::TimeSource::kManual, "the source is manual");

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

// A join starts one sync and Save joins it; the answer sets the clock and the RTC from source ntp.
void TestSyncJoin()
{
    host_stub::g_task_create = HoldTask;
    host_stub::g_task_delete = [](TaskHandle_t) { ++s_tasks_deleted; };
    tz::SetSyncHandler(OnSync);
    s_nvs_name = "UTC";
    tz::Init();

    // No network: Save's ask is refused and nothing starts.
    Check(!tz::RequestSync() && s_tasks_made == 0 && !tz::IsSyncInProgress(), "no network: no sync is asked");

    // A join starts one sync; another "joined" while it runs starts none.
    tz::SetNetworkConnected(true);
    Check(s_tasks_made == 1 && tz::IsSyncInProgress(), "a join starts a sync");
    tz::SetNetworkConnected(true);
    Check(s_tasks_made == 1, "still joined: no second sync");

    // Save asks while the join's sync runs: it joins that sync, and the outcome is told as the save's.
    Check(tz::RequestSync() && s_tasks_made == 1, "Save joins the sync already running");

    // A drop and a rejoin while it runs: the rejoin joins it too, and Save's ask is kept.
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
    Check(s_handled == 1 && s_handled_succeeded && s_handled_asked, "the handler hears a success Save asked for");
    Check(!tz::IsSyncInProgress() && s_tasks_deleted == 1, "the sync's task ends");
    tz::SetNetworkConnected(true);
    Check(s_tasks_made == 1 && !tz::IsSyncInProgress(), "still joined after the sync: no new one");
}

// No answer, SNTP that will not start, and an RTC that refuses the answer's write.
void TestSyncFailures()
{
    const int rtc_writes = s_rtc_writes;

    // Save asks alone, and the network does not answer: SNTP is stopped all the same, and no RTC write.
    s_sntp_wait_err = ESP_ERR_TIMEOUT;
    Check(tz::RequestSync() && s_tasks_made == 2, "Save asks the network");
    RunHeldTask();
    Check(s_sntp_deinits == 2 && s_rtc_writes == rtc_writes, "no answer: SNTP stopped, the RTC not written");
    Check(s_handled == 2 && !s_handled_succeeded && s_handled_asked, "the handler hears Save's sync fail");

    // SNTP refuses to start: no wait, no stop, and the handler hears a failure.
    s_sntp_init_err = ESP_FAIL;
    Check(tz::RequestSync(), "Save asks again");
    RunHeldTask();
    Check(s_sntp_inits == 3 && s_sntp_deinits == 2 && s_handled == 3 && !s_handled_succeeded,
          "SNTP not started: the sync fails");
    s_sntp_init_err = ESP_OK;
    s_sntp_wait_err = ESP_OK;

    // The RTC refuses the answer's write: the system clock is the network's all the same, from source ntp.
    Check(tz::SetManualDateTime(At(2027, 2, 3, 16, 5)) && tz::GetSnapshot().time_source == tz::TimeSource::kManual,
          "a manual time first");
    s_write_err = ESP_FAIL;
    Check(tz::RequestSync(), "Save asks with an RTC that will refuse");
    RunHeldTask();
    Check(s_handled == 4 && s_handled_succeeded && tz::GetSnapshot().time_source == tz::TimeSource::kNtp,
          "the RTC refused: the sync still succeeds, from source ntp");
    s_write_err = ESP_OK;
}

// A drop refuses Save; a join in China asks China's server; a task that cannot start leaves nothing running.
void TestSyncRejoin()
{
    // A drop, then a join in China: the next sync asks cn.pool.ntp.org, and is not Save's.
    tz::SetNetworkConnected(false);
    Check(!tz::RequestSync(), "dropped: Save's ask is refused");
    Check(tz::SetZone(11), "the zone becomes China");
    tz::SetNetworkConnected(true);
    RunHeldTask();
    Check(s_sntp_server == "cn.pool.ntp.org", "in China the server is cn.pool.ntp.org");
    Check(s_handled == 5 && s_handled_succeeded && !s_handled_asked, "a join's sync is not told as Save's");

    // The task cannot start: the ask fails, and nothing is left running.
    tz::SetNetworkConnected(false);
    s_task_result = pdFAIL;
    tz::SetNetworkConnected(true);
    Check(!tz::IsSyncInProgress(), "a join whose task cannot start leaves no sync running");
    Check(!tz::RequestSync() && !tz::IsSyncInProgress(), "a sync whose task cannot start fails");
    s_task_result = pdPASS;
    Check(tz::RequestSync() && s_held_task != nullptr, "the next ask starts one");
    RunHeldTask();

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
    std::printf("timezone service test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
