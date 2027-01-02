// The live model's rules that need no board: how the card's state and the archive's counts become Home's banner,
// badges and tracker, and how the clock becomes the 12-hour way and Home's date line. Pure, so tests/host checks
// them on the computer (FOLLOUP_UI_PORT §19); live_model.cpp fills HomeData from it, and model.h takes the
// banner from here.

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>

#include "language/strings.h"

namespace folloup {

// The banner that takes the tracker's place.
enum class Banner : uint8_t { kNone, kFirstCapture, kNoCard };

// Why a join failed: for no reason the logic knows, because the password was refused (`AUTH FAILED`), or because the
// network was not found (`AP NOT FOUND`).
enum class ConnectFailure : uint8_t { kGeneric, kPassword, kNotFound };

namespace live_rules {

// Home's counted part, as HomeData holds it: a badge of -1 shows none.
struct HomeCounts {
    Banner banner = Banner::kNone;
    int16_t followups = -1, notes = -1, todos = -1;
    int16_t todos_done = 0, todos_total = 0;
};

// A badge shows a count above 0.
constexpr int16_t Badge(int count)
{
    return static_cast<int16_t>(count > 0 ? count : -1);
}

// The old's mapping (dashboard_page_coordinator): an empty archive invites the first capture, else the tracker counts
// the To-dos done; a badge shows a count above 0. No card is the port's own banner (FOLLOUP_UI_PORT §5). A mounted card
// whose archive was not read shows no banner and no counts.
constexpr HomeCounts FromArchive(bool card_mounted, bool archive_available, int recordings, int notes, int todos,
                                 int done, int followups)
{
    HomeCounts home;
    if (!card_mounted) {
        home.banner = Banner::kNoCard;
        return home;
    }
    if (!archive_available) {
        return home;  // counts kept from an earlier scan, or another card's, are not this card's
    }
    home.banner = recordings == 0 ? Banner::kFirstCapture : Banner::kNone;
    home.followups = Badge(followups);
    home.notes = Badge(notes);
    home.todos = Badge(todos);
    home.todos_total = static_cast<int16_t>(todos);
    home.todos_done = static_cast<int16_t>(done);
    return home;
}

// --- The clock (slice 2) --------------------------------------------------------------------------------------------
// The system clock keeps 0 to 23; the bar, Home and Time's rollers speak the 12-hour way, 12 AM being just past
// midnight (FOLLOUP_UI_PORT §17).

constexpr int Hour12(int hour24)
{
    const int h = hour24 % 12;
    return h == 0 ? 12 : h;
}

constexpr bool IsPm(int hour24)
{
    return hour24 >= 12;
}

constexpr int Hour24(int hour12, bool pm)
{
    return hour12 % 12 + (pm ? 12 : 0);
}

// The words below are the shown language's, from the table's formats, so they are read under LVGL's lock
// (APP_ARCHITECTURE §13): never strftime, so no locale can change them.

// The months as a date names them, "Nov" or "11月", January first.
inline constexpr const language::Text *kMonthWords[12] = {
    &tr::kDateMonthJan, &tr::kDateMonthFeb, &tr::kDateMonthMar, &tr::kDateMonthApr, &tr::kDateMonthMay, &tr::kDateMonthJun,
    &tr::kDateMonthJul, &tr::kDateMonthAug, &tr::kDateMonthSep, &tr::kDateMonthOct, &tr::kDateMonthNov, &tr::kDateMonthDec};

// Home's date line, the old's form (FOLLOUP_UI_PORT §5): the weekday, "Sunday" or "星期日", and the date, "Nov 29, 2026"
// or "2026年11月29日", with no leading zero on the day. Home says which comes first.
inline void DateWords(const std::tm &local, char *weekday, size_t weekday_size, char *date, size_t date_size)
{
    static constexpr const language::Text *kWeekdays[] = {
        &tr::kDateWeekdaySun, &tr::kDateWeekdayMon, &tr::kDateWeekdayTue, &tr::kDateWeekdayWed,
        &tr::kDateWeekdayThu, &tr::kDateWeekdayFri, &tr::kDateWeekdaySat};
    const int day = local.tm_wday >= 0 && local.tm_wday < 7 ? local.tm_wday : 0;
    const int month = local.tm_mon >= 0 && local.tm_mon < 12 ? local.tm_mon : 0;
    language::Format(weekday, weekday_size, *kWeekdays[day], {});
    language::Format(date, date_size, tr::kDateLong,
                     {{"month", *kMonthWords[month]}, {"day", local.tm_mday}, {"year", local.tm_year + 1900}});
}

// --- The timeline's words (slice 1's lists) --------------------------------------------------------------------------
// A recording's day header, time and length, as the mocks have them (FOLLOUP_UI_PORT §5, §19): written by hand, so no
// locale changes them, and pure, so the host checks them.

// A day of the civil calendar, as the archive keeps it ("YYYY-MM-DD", the local date at the save).
struct CivilDay {
    int year = 0, month = 0, day = 0;  // month 1 to 12, day 1 to 31
};

// The days in `month` of `year`, by the Gregorian rule.
constexpr int DaysInMonth(int year, int month)
{
    constexpr int kDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    return month == 2 && leap ? 29 : kDays[month - 1];
}

// "YYYY-MM-DD", ten characters, alone or before a space: digits where the digits go, a day its month has; false for
// anything else, a recording saved with no clock among them.
inline bool ParseCivilDay(const char *text, CivilDay *out)
{
    if (text == nullptr || out == nullptr) {
        return false;
    }
    int digits[8] = {};
    int n = 0;
    for (int i = 0; i < 10; ++i) {
        const char c = text[i];
        if (i == 4 || i == 7) {
            if (c != '-') {
                return false;
            }
        } else if (c < '0' || c > '9') {
            return false;  // also the end of a shorter text
        } else {
            digits[n++] = c - '0';
        }
    }
    if (text[10] != '\0' && text[10] != ' ') {
        return false;  // a space ends the date, as the old's DateKey cut it, so "YYYY-MM-DD HH:MM" reads its day
    }
    const CivilDay day = {digits[0] * 1000 + digits[1] * 100 + digits[2] * 10 + digits[3], digits[4] * 10 + digits[5],
                          digits[6] * 10 + digits[7]};
    if (day.month < 1 || day.month > 12 || day.day < 1 || day.day > DaysInMonth(day.year, day.month)) {
        return false;
    }
    *out = day;
    return true;
}

// Days since 1970-01-01, by Howard Hinnant's days_from_civil, valid for every Gregorian date.
constexpr int64_t DaysFromCivil(CivilDay civil)
{
    const int y = civil.year - (civil.month <= 2 ? 1 : 0);
    const int era = (y >= 0 ? y : y - 399) / 400;
    const int yoe = y - era * 400;
    const int mp = (civil.month + 9) % 12;
    const int doy = (153 * mp + 2) / 5 + civil.day - 1;
    const int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return static_cast<int64_t>(era) * 146097 + doe - 719468;
}

// The weekday, 0 Sunday to 6 Saturday: 1970-01-01 was a Thursday.
constexpr int Weekday(CivilDay civil)
{
    const int64_t days = DaysFromCivil(civil);
    return static_cast<int>(((days + 4) % 7 + 7) % 7);
}

// How a day's header reads: "Today", "Yesterday", "Sat 28 Nov" in today's year, "Wed 26 Nov 2025" in another, and the
// year too for every day while the clock is not set (`today` null), since no year is known to leave out. A day after
// today, a clock set back, takes the plain form: there is no "Tomorrow".
enum class DayForm : uint8_t { kToday, kYesterday, kThisYear, kWithYear };

constexpr DayForm FormOfDay(const CivilDay &day, const CivilDay *today)
{
    if (today != nullptr) {
        const int64_t ago = DaysFromCivil(*today) - DaysFromCivil(day);
        if (ago == 0 || ago == 1) {
            return ago == 0 ? DayForm::kToday : DayForm::kYesterday;
        }
    }
    return today != nullptr && today->year == day.year ? DayForm::kThisYear : DayForm::kWithYear;
}

// The bytes a day's header takes at its longest, "2025年11月26日 周三", with room to spare.
inline constexpr size_t kDayLabelSize = 32;

// The day header in those forms; in Chinese "今天", "昨天", "11月28日 周六", "2025年11月26日 周三". Undated recordings take
// tr::kCommonDateNotSet, not this.
inline void DayLabel(const CivilDay &day, const CivilDay *today, char *out, size_t size)
{
    static constexpr const language::Text *kDays[] = {&tr::kDateWdSun, &tr::kDateWdMon, &tr::kDateWdTue, &tr::kDateWdWed,
                                                      &tr::kDateWdThu, &tr::kDateWdFri, &tr::kDateWdSat};
    const DayForm form = FormOfDay(day, today);
    if (form == DayForm::kToday || form == DayForm::kYesterday) {
        language::Format(out, size, form == DayForm::kToday ? tr::kDateToday : tr::kDateYesterday, {});
        return;
    }
    language::Format(out, size, form == DayForm::kThisYear ? tr::kDateDay : tr::kDateDayYear,
                     {{"weekday", *kDays[Weekday(day)]},
                      {"day", day.day},
                      {"month", *kMonthWords[(day.month - 1) % 12]},
                      {"year", day.year}});
}

// The length in whole seconds, rounded to the nearest, 1 at least, as a recording of under half a second still is one;
// no upper clamp, so a card the old wrote longer clips on still says what it holds.
constexpr long long DurationSeconds(uint32_t duration_ms)
{
    const long long seconds = (static_cast<long long>(duration_ms) + 500) / 1000;
    return seconds < 1 ? 1 : seconds;
}

// The length, "8 s" or "8 秒".
inline void DurationWords(uint32_t duration_ms, char *out, size_t size)
{
    language::Format(out, size, tr::kDurationSeconds, {{"seconds", DurationSeconds(duration_ms)}});
}

// --- Settings' storage (slice 1) ------------------------------------------------------------------------------------
// The card's free space under Settings' bar, the old's FormatStorageBytes: one decimal of the largest unit it fills,
// in 1024s, "28.4 GB free" or "剩余 28.4 GB", and whole bytes under a kilobyte (FOLLOUP_UI_PORT §15, §19).
//
// The figure and its unit with no words in them, so the status task can work them out with no lock.
struct FreeAmount {
    const language::Text *words = &tr::kFreeB;  // the words the figure goes in, "{size} B free"
    const char *unit = "B";                     // the unit alone, for the log
    char figure[32] = "0";
};

inline FreeAmount AmountOf(uint64_t bytes)
{
    constexpr uint64_t kKilobyte = 1024ULL;
    constexpr uint64_t kMegabyte = 1024ULL * kKilobyte;
    constexpr uint64_t kGigabyte = 1024ULL * kMegabyte;
    FreeAmount free;
    uint64_t whole = 1;
    if (bytes >= kGigabyte) {
        free = {&tr::kFreeGb, "GB", ""};
        whole = kGigabyte;
    } else if (bytes >= kMegabyte) {
        free = {&tr::kFreeMb, "MB", ""};
        whole = kMegabyte;
    } else if (bytes >= kKilobyte) {
        free = {&tr::kFreeKb, "KB", ""};
        whole = kKilobyte;
    }
    const int written = whole == 1 ? std::snprintf(free.figure, sizeof free.figure, "%llu", static_cast<unsigned long long>(bytes))
                                   : std::snprintf(free.figure, sizeof free.figure, "%.1f",
                                                   static_cast<double>(bytes) / static_cast<double>(whole));
    static_cast<void>(written);  // the figure always fits
    return free;
}

inline void FreeWords(const FreeAmount &free, char *out, size_t size)
{
    language::Format(out, size, *free.words, {{"size", free.figure}});
}

inline void FreeWords(uint64_t bytes, char *out, size_t size)
{
    FreeWords(AmountOf(bytes), out, size);
}

// Format SD's wait, in whole seconds, from the card's size, for the wait's words (FOLLOUP_UI_PORT §19): the slowest
// request of the V1.0 walks, 22558 ms for a 30421 MiB card (2026-12-22, `[MEAS]`), is 760 ms a GiB. Rounded up to the
// next 5 s, never below 5, so it errs long.
inline constexpr uint64_t kFormatMsPerGib = 760;
inline constexpr uint16_t kFormatWaitStepS = 5;
inline constexpr uint16_t kFormatWaitMostS = 995;  // three digits: the wait's words keep their three lines

constexpr uint16_t FormatWaitSeconds(uint64_t card_bytes)
{
    const uint64_t ms = (card_bytes >> 20) * kFormatMsPerGib / 1024;
    const uint64_t seconds = (ms + 999) / 1000;
    const uint64_t stepped = (seconds + kFormatWaitStepS - 1) / kFormatWaitStepS * kFormatWaitStepS;
    return static_cast<uint16_t>(stepped < kFormatWaitStepS   ? kFormatWaitStepS
                                 : stepped > kFormatWaitMostS ? kFormatWaitMostS
                                                              : stepped);
}

// --- Wi-Fi (slice 4) -------------------------------------------------------------------------------------------------

// A network's signal as the Wi-Fi screen's 0 to 3 bars: the earlier firmware's setup page's four steps
// (`getSignalIcon` in its portal's wifi.ts: -50, -60 and -70 dBm, `[SRC]`), one bar fewer each, since the screen draws
// no bar for the weakest.
constexpr int8_t SignalBars(int rssi)
{
    return static_cast<int8_t>(rssi >= -50 ? 3 : rssi >= -60 ? 2 : rssi >= -70 ? 1 : 0);
}

// A failed join's reason, in the service's words (wifi_service.h, Event), as the screen's three outcomes: the password
// refused, the network not found, or anything else.
inline ConnectFailure FailureOf(const char *detail)
{
    if (detail == nullptr) {
        return ConnectFailure::kGeneric;
    }
    if (std::strcmp(detail, "AUTH FAILED") == 0 || std::strcmp(detail, "HANDSHAKE TIMEOUT") == 0) {
        return ConnectFailure::kPassword;
    }
    if (std::strcmp(detail, "AP NOT FOUND") == 0) {
        return ConnectFailure::kNotFound;
    }
    return ConnectFailure::kGeneric;
}

// The access point's network and its setup page's address, as Settings' access point row shows them. The name is the
// earlier firmware's `BuildApSsid` (its wifi_service.cpp, `[SRC]`): the prefix, its `CONFIG_FOLLOWUP_WIFI_AP_PREFIX`
// "Followup", a hyphen and the last three bytes of the station's MAC in upper-case hex. The address is its `kApUrl`,
// "http://192.168.4.1", less "http://", as the row has always shown it.
inline constexpr const char *kAccessPointPrefix = "Followup";
inline constexpr const char *kAccessPointAddress = "192.168.4.1";
inline constexpr size_t kAccessPointNameBytes = 16;  // "Followup-A1B2C3" and its end
inline void AccessPointName(char *out, size_t size, const uint8_t (&mac)[6])
{
    std::snprintf(out, size, "%s-%02X%02X%02X", kAccessPointPrefix, mac[3], mac[4], mac[5]);
}

// One network the scan found, as the service lists it: strongest first.
struct ScanRow {
    const char *ssid;
    int rssi;
    bool secured;
};

// The rows the Wi-Fi screen lists, from the scan's, in the scan's order: a name with no letters is left out, as the
// old's scan left out hidden networks, a name heard again from another access point is listed once, at its first and
// strongest, and no more than `max` are kept, as many as the screen has rows for. The old listed every one; a name
// twice could not be told apart, since the screen chooses a network by its name. Returns how many were kept.
// `keep`, the saved network, is always listed when heard: beyond the `max` strongest it takes the last place (the
// person, 2026-12-22, "Always list the saved one").
inline int ListScan(const ScanRow *found, int found_count, ScanRow *out, int max, const char *keep = nullptr)
{
    int count = 0;
    bool kept = keep == nullptr || keep[0] == '\0';
    for (int i = 0; i < found_count && count < max; ++i) {
        if (found[i].ssid == nullptr || found[i].ssid[0] == '\0') {
            continue;
        }
        bool seen = false;
        for (int j = 0; j < count && !seen; ++j) {
            seen = std::strcmp(out[j].ssid, found[i].ssid) == 0;
        }
        if (!seen) {
            kept = kept || std::strcmp(found[i].ssid, keep) == 0;
            out[count++] = found[i];
        }
    }
    for (int i = 0; !kept && count == max && max > 0 && i < found_count; ++i) {
        if (found[i].ssid != nullptr && std::strcmp(found[i].ssid, keep) == 0) {
            out[max - 1] = found[i];  // its first, so strongest, sighting
            kept = true;
        }
    }
    return count;
}

// What one of the service's events means for the join the person started: none, joined or failed. `waiting` is a join
// still told as running; `ours` is the service's join count when it began, `theirs` the event's. An event from before
// the join (an older count), or one while the service still joins, is not its outcome.
enum class JoinNews : uint8_t { kNone, kJoined, kFailed };
constexpr JoinNews JoinNewsOf(bool waiting, uint32_t ours, uint32_t theirs, bool joining, bool connected_event,
                              bool disconnected_event)
{
    if (!waiting || ours != theirs || joining) {
        return JoinNews::kNone;
    }
    return connected_event ? JoinNews::kJoined : disconnected_event ? JoinNews::kFailed : JoinNews::kNone;
}

// What one of the service's events means for the setup page's own join (FOLLOUP_UI_PORT §19, The setup page's cue):
// none yet, joined, failed, or ended with no outcome of its own — replaced by a later join (`theirs` past `ours`), or
// ended by a disconnect, a forget or the radio turned off, none of which notes a failure. `ours` is the service's join
// count the page's join began with, `theirs` the event's; an event from before it (an older count) is not its news.
// `failed` is the event's failure (UiState::failure) noted.
enum class PageJoinNews : uint8_t { kNone, kJoined, kFailed, kEnded };
constexpr PageJoinNews PageJoinNewsOf(uint32_t ours, uint32_t theirs, bool joining, bool radio_on,
                                      bool connected_event, bool disconnected_event, bool failed)
{
    const int32_t ahead = static_cast<int32_t>(theirs - ours);  // the count wraps: only its distance counts
    if (ahead < 0) {
        return PageJoinNews::kNone;
    }
    if (ahead > 0 || !radio_on) {
        return PageJoinNews::kEnded;
    }
    if (joining) {
        return PageJoinNews::kNone;
    }
    if (connected_event) {
        return PageJoinNews::kJoined;
    }
    if (disconnected_event) {
        return failed ? PageJoinNews::kFailed : PageJoinNews::kEnded;
    }
    return PageJoinNews::kNone;
}

}  // namespace live_rules
}  // namespace folloup
