// The live model's rules that need no board: how the card's state and the archive's counts become Home's banner,
// badges and tracker, and how the clock becomes the 12-hour way and Home's date line. Pure, so tests/host checks
// them on the computer (FOLLOUP_UI_PORT §19); live_model.cpp fills HomeData from it, and mock_model.h takes the
// banner from here.

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <ctime>

namespace folloup {

// The banner that takes the tracker's place.
enum class Banner : uint8_t { kNone, kFirstCapture, kNoCard };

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

// The least current flowing in, in mA, that shows charging. The gauge's current is positive charging and negative
// discharging; 10 mA is the person's yes of 2026-12-21, chosen to sit above a full battery on USB, and not yet measured
// (FOLLOUP_UI_PORT §19). Slice 6 replaces it with the charger's own status.
constexpr int kChargingMinMa = 10;

constexpr bool Charging(int current_ma)
{
    return current_ma >= kChargingMinMa;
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

// Home's date line, the old's form (FOLLOUP_UI_PORT §5): the weekday, "Sunday", and the date, "Nov 29, 2026", with no
// leading zero on the day. Written by hand, not by strftime, so no locale can change the words.
inline void DateWords(const std::tm &local, char *weekday, size_t weekday_size, char *date, size_t date_size)
{
    static constexpr const char *kWeekdays[] = {"Sunday",   "Monday", "Tuesday", "Wednesday",
                                                "Thursday", "Friday", "Saturday"};
    static constexpr const char *kMonths[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                              "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    const int day = local.tm_wday >= 0 && local.tm_wday < 7 ? local.tm_wday : 0;
    const int month = local.tm_mon >= 0 && local.tm_mon < 12 ? local.tm_mon : 0;
    std::snprintf(weekday, weekday_size, "%s", kWeekdays[day]);
    std::snprintf(date, date_size, "%s %d, %d", kMonths[month], local.tm_mday, local.tm_year + 1900);
}

}  // namespace live_rules
}  // namespace folloup
