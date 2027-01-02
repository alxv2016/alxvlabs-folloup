// The device's clock and zone as FolloUp uses them: the zone NVS keeps is applied, the RTC read at boot sets the
// system clock, and a date and time the person saves on Time or the setup page is written to both. Ported from the
// earlier firmware's timezone_service with its names kept (FOLLOUP_APP §19, The clock). The RTC holds
// local wall time, as the old's did, and the system clock is that wall time in the applied zone, so a zone change
// moves no clock on the glass. The network's time (FOLLOUP_APP §19, The clock from the network) is asked once at each Wi-Fi join and at Time's Sync, on
// a task of its own for one sync's length, and the RTC follows its answer. A time set by hand overrides the network
// until Sync: NVS keeps the override, and a join asks nothing while it holds (FOLLOUP_APP §19, The time set by
// hand).
//
// Threads: Init() once at boot, before anything is saved; the rest from any task but an interrupt. A call that touches
// the RTC is one I2C transaction on the sensor bus (devices::ReadClock, devices::SetClock); SetZone writes NVS. One
// lock covers the writes and every read of the local time: a caller may hold the display's lock, never the reverse.

#pragma once

#include <cstdint>
#include <ctime>
#include <string>

#include "esp_err.h"

namespace timezone_service {

// The zones, in the earlier firmware's order (`kTimezones`): Time's dropdown lists the same 15 in this order, so an
// index is the same zone in both.
inline constexpr int kZoneCount = 15;
// The zone when NVS keeps none: North_America_Eastern, the old's default (CONFIG_FOLLOWUP_DEFAULT_TIMEZONE_NAME).
inline constexpr int kDefaultZone = 0;

// Where the clock's time came from.
enum class TimeSource : uint8_t {
    kUnknown = 0,
    kRtc,
    kManual,
    kNtp,
};

struct RuntimeSnapshot {
    bool time_valid = false;  // the clock was set, from the RTC or by a save
    TimeSource time_source = TimeSource::kUnknown;
    std::string current_date = {};  // "YYYY-MM-DD", local; empty while the clock is not set
    std::string current_time = {};  // "HH:MM", 24-hour, local; empty while the clock is not set
};

// Applies the zone NVS keeps (namespace "timezone", key "tz_name", the old's), or the default, and reads the override
// NVS keeps beside it (key "time_override"), then reads the RTC and sets the system clock from it. ESP_ERR_INVALID_STATE when the RTC is absent, was never set (its oscillator-stop
// flag) or reads before the floor, a local date before 2020 (the rollers' first year); the clock is then not set until
// a save. The zone is applied either way.
esp_err_t Init();
RuntimeSnapshot GetSnapshot();
// The local time now, as std::tm; false while the clock is not set.
bool ReadLocalTime(std::tm *out);
// The instant `when` as local time in the applied zone, under the same lock, so a zone change never lands halfway: a
// recording's time on the timeline. False when `out` is null or the conversion fails.
bool LocalTimeOf(std::time_t when, std::tm *out);
// The old's ApplySettingsPatch with a manual date and time and no network: `local`, a wall time in the applied zone,
// becomes the RTC's time and then the system's, its seconds kept. False, and nothing changes, for a date before that
// floor or one the RTC refuses. Unlike the old, the RTC is written first, so a refused write leaves the system clock as
// it was. A time kept turns the override on, in NVS too: the network moves the clock again only after RequestSync or
// SetPhoneDateTime, and a
// join's sync already running when it lands puts this time back, run on, rather than the network's. NVS is written only
// when it holds otherwise. A restart whose RTC lost the time ends the override.
bool SetManualDateTime(const std::tm &local);
// The setup page's Sync time: `local`, the phone's clock read as a wall time in the applied zone, is written as
// SetManualDateTime writes it, from source kManual, its seconds kept, but the network keeps its say. The override
// ends, in NVS too, so the next join asks the network again; a sync waiting when it lands still takes its answer,
// unless a SetManualDateTime has landed since it was last asked, and one Sync asked is told as Sync's. False, and
// nothing changes, the override included, for a date before the floor or one the RTC refuses.
bool SetPhoneDateTime(const std::tm &local);
// A time set by hand holds against the network: true from SetManualDateTime until a RequestSync the network answers
// or a SetPhoneDateTime.
bool IsOverridden();

// The applied zone, an index below kZoneCount.
int ZoneIndex();
// The catalogue's name for a zone, as NVS keeps it ("North_America_Eastern"); nullptr out of range.
const char *ZoneName(int index);
// Keeps `index` in NVS and applies it. The wall clock stays: the RTC is not written, and the system clock moves so the
// same local time reads in the new zone. False, and nothing changes, out of range or when NVS refuses the write; true
// with no write when it is already the zone.
bool SetZone(int index);

// --- The network's time ------------------------------------------------------------------------------------------------
// The old's SyncNow, one sync at a time: SNTP asks pool.ntp.org (cn.pool.ntp.org in China's zone) and waits up to 15 s.
// The answer sets the system clock and then the RTC, from source kNtp; SNTP stops after it, so nothing moves the clock
// unasked. A sync is "succeeded" only when the network answered, not when the clock already reads past 2020 as the
// old's did (FOLLOUP_APP §5).

// A sync's end, on its own task with a small stack: `succeeded` when the network answered and the clock follows it,
// `asked` when Time's Sync asked for it (RequestSync) rather than a join. A time set by hand while it ran wins: the
// sync then fails, and the clock keeps the hand-set time. Hand any drawing to LVGL's task.
using SyncHandler = void (*)(bool succeeded, bool asked);
void SetSyncHandler(SyncHandler handler);
// Wi-Fi joined (true) or left (false), as the Wi-Fi service tells it. Each join, a left-to-joined change, asks the
// network once, as the old's did at each reconnect, unless a time set by hand overrides it; another "joined" while
// joined asks nothing.
void SetNetworkConnected(bool connected);
// Time's Sync with Wi-Fi joined: asks the network now, or joins the sync already running, which is then told as asked.
// Its answer ends the override. False, and nothing starts, while no network is joined or when the sync's task cannot
// start.
bool RequestSync();
bool IsSyncInProgress();

const char *TimeSourceName(TimeSource source);

}  // namespace timezone_service
