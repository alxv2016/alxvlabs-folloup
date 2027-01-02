// Time's rules that need no LVGL: the years the Year roller holds, leap years, how many days a month has, and the status bar's clock in words. Pure, so tests/host checks them on the
// computer with no board (FOLLOUP_UI_PORT §17).

#pragma once

#include <cstddef>

#include "language/strings.h"

namespace folloup::time_rules {

// The years the Year roller holds: the earlier firmware refuses a year under 2020 (`ParseLocalDateTime` in its `timezone_service.cpp`), and the roller's list ends at 2079.
inline constexpr int kFirstYear = 2020;
inline constexpr int kLastYear = 2079;

// A leap year: every fourth, but not a century that is not a fourth century (the Gregorian rule).
constexpr bool IsLeap(int year)
{
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

// The days in `month` (1 to 12) of `year`: the Day roller stops here (the person's ruling, FOLLOUP_UI_PORT §5). A month outside 1 to 12 has 31, as the earlier firmware's check allows.
constexpr int DaysInMonth(int year, int month)
{
    switch (month) {
    case 2:
        return IsLeap(year) ? 29 : 28;
    case 4:
    case 6:
    case 9:
    case 11:
        return 30;
    default:
        return 31;
    }
}

// The bytes the clock's words take at their longest, "下午12:59", with room to spare.
inline constexpr size_t kClockWordsSize = 16;

// The clock as the status bar says it in the 12-hour setting, "10:42 AM" or "上午10:42": the hour with no leading zero,
// in the language shown, under LVGL's lock (APP_ARCHITECTURE §13).
inline void ClockWords(char *out, size_t size, int hour12, int minute, bool pm)
{
    const int h = hour12 < 1 ? 1 : hour12 > 12 ? 12 : hour12;
    const int m = minute < 0 ? 0 : minute > 59 ? 59 : minute;
    language::Format(out, size, tr::kTimeClock, {{"hour", h}, {"minute", m, 2}, {"ampm", pm ? tr::kTimePm : tr::kTimeAm}});
}

}  // namespace folloup::time_rules
