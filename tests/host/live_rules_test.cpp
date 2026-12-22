// Host test of the live model's rules (components/folloup/live_rules.h), on the computer with no board and no LVGL:
// how the card's state and the archive's counts become Home's banner, badges and tracker (FOLLOUP_UI_PORT §19). No
// card is the No SD card banner and no badges; a read archive with no recordings invites the first capture; a count
// above 0 is a badge and 0 shows none; the tracker counts the To-dos done of all; a mounted card whose archive was not
// read shows no banner; 10 mA flowing in or more shows charging. Slice 2: every hour goes the 12-hour way and back,
// 12 AM just past midnight; Home's date line is "Sunday" and "Nov 29, 2026", no leading zero on the day. The lists: a
// local date reads only as "YYYY-MM-DD"; days count across years and leap days; the day headers are Today, Yesterday,
// "Thu 26 Nov" and "Wed 26 Nov 2025", every day with its year while the clock is not set; a length is "1 s" at least.
// Settings' storage: the free space is "28.4 GB free" in 1024s, down to whole bytes.
// Build and run: bash tests/host/run.sh live_rules

#include <cstdio>
#include <cstring>
#include <ctime>

#include "../../components/folloup/live_rules.h"

using folloup::Banner;
using folloup::live_rules::Charging;
using folloup::live_rules::FromArchive;
using folloup::live_rules::HomeCounts;

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const char *what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what);
    }
}

bool NoBadges(const HomeCounts &home)
{
    return home.followups == -1 && home.notes == -1 && home.todos == -1;
}

void TestNoCard()
{
    // The counts an earlier scan left are not shown once the card is gone.
    const HomeCounts home = FromArchive(false, true, 9, 4, 3, 2, 1);
    Check(home.banner == Banner::kNoCard, "no card: the No SD card banner");
    Check(NoBadges(home), "no card: no badges");
    Check(home.todos_done == 0 && home.todos_total == 0, "no card: the tracker counts nothing");
}

void TestFirstCapture()
{
    const HomeCounts home = FromArchive(true, true, 0, 0, 0, 0, 0);
    Check(home.banner == Banner::kFirstCapture, "a read archive with no recordings: the first-capture banner");
    Check(NoBadges(home), "an empty archive: no badges");
    Check(home.todos_done == 0 && home.todos_total == 0, "an empty archive: no to-dos yet");
}

void TestBadges()
{
    const HomeCounts home = FromArchive(true, true, 12, 7, 5, 2, 3);
    Check(home.banner == Banner::kNone, "recordings on the card: no banner, the tracker shows");
    Check(home.followups == 3 && home.notes == 7 && home.todos == 5, "a count above 0 is its badge");
    const HomeCounts some = FromArchive(true, true, 4, 4, 0, 0, 0);
    Check(some.notes == 4 && some.todos == -1 && some.followups == -1, "a count of 0 shows no badge");
}

void TestTracker()
{
    const HomeCounts home = FromArchive(true, true, 9, 1, 8, 3, 0);
    Check(home.todos_done == 3 && home.todos_total == 8, "the tracker: 3 of 8 to-dos done");
    const HomeCounts all = FromArchive(true, true, 5, 0, 5, 5, 0);
    Check(all.todos_done == 5 && all.todos_total == 5, "the tracker: every to-do done");
}

void TestUnread()
{
    // A scan that failed on a mounted card: the glass shows neither banner nor counts (the log says why).
    const HomeCounts home = FromArchive(true, false, 0, 0, 0, 0, 0);
    Check(home.banner == Banner::kNone, "a mounted card whose archive was not read: no banner");
    Check(NoBadges(home), "a mounted card whose archive was not read: no badges");
    // Counts kept from an earlier scan, as the archive keeps them through a failed one: still none shown.
    const HomeCounts kept = FromArchive(true, false, 25, 17, 8, 2, 7);
    Check(kept.banner == Banner::kNone && NoBadges(kept), "counts kept from an earlier scan: no banner, no badges");
    Check(kept.todos_total == 0 && kept.todos_done == 0, "counts kept from an earlier scan: no tracker");
}

void TestCharging()
{
    // The gauge's current is positive charging: 10 mA in or more shows the bolt; a full battery on USB, near 0, not.
    Check(!Charging(-120), "discharging: no bolt");
    Check(!Charging(0), "no current: no bolt");
    Check(!Charging(9), "9 mA in: under the threshold, no bolt");
    Check(Charging(10), "10 mA in: the bolt");
    Check(Charging(500), "500 mA in: the bolt");
}

}  // namespace

void TestHours()
{
    using folloup::live_rules::Hour12;
    using folloup::live_rules::Hour24;
    using folloup::live_rules::IsPm;
    Check(Hour12(0) == 12 && !IsPm(0), "0:00 is 12 AM");
    Check(Hour12(11) == 11 && !IsPm(11), "11:00 is 11 AM");
    Check(Hour12(12) == 12 && IsPm(12), "12:00 is 12 PM");
    Check(Hour12(23) == 11 && IsPm(23), "23:00 is 11 PM");
    bool round_trip = true;
    for (int h = 0; h < 24; ++h) {
        round_trip = round_trip && Hour24(Hour12(h), IsPm(h)) == h;
    }
    Check(round_trip, "every hour of the day goes the 12-hour way and back");
}

void TestDateWords()
{
    std::tm t = {};
    t.tm_year = 2026 - 1900;
    t.tm_mon = 10;
    t.tm_mday = 29;
    t.tm_wday = 0;
    char weekday[12];
    char date[20];
    folloup::live_rules::DateWords(t, weekday, sizeof weekday, date, sizeof date);
    Check(std::strcmp(weekday, "Sunday") == 0 && std::strcmp(date, "Nov 29, 2026") == 0, "Sunday, Nov 29, 2026");
    t.tm_mon = 8;
    t.tm_mday = 3;
    t.tm_wday = 3;
    folloup::live_rules::DateWords(t, weekday, sizeof weekday, date, sizeof date);
    Check(std::strcmp(weekday, "Wednesday") == 0 && std::strcmp(date, "Sep 3, 2026") == 0,
          "no leading zero on the day: Wednesday, Sep 3, 2026");
    t.tm_mon = 11;
    t.tm_mday = 31;
    t.tm_year = 2079 - 1900;
    t.tm_wday = 7;  // out of range: held to Sunday, never read past the table
    folloup::live_rules::DateWords(t, weekday, sizeof weekday, date, sizeof date);
    Check(std::strcmp(weekday, "Sunday") == 0 && std::strcmp(date, "Dec 31, 2079") == 0,
          "the last day the rollers reach, and a weekday out of range");
}

// --- The timeline's words (slice 1's lists) ---

using folloup::live_rules::CivilDay;
using folloup::live_rules::DaysFromCivil;
using folloup::live_rules::ParseCivilDay;
using folloup::live_rules::Weekday;

void TestCivilDays()
{
    CivilDay day;
    Check(ParseCivilDay("2026-11-28", &day) && day.year == 2026 && day.month == 11 && day.day == 28,
          "a local date reads whole");
    Check(!ParseCivilDay("", &day), "an empty date, a recording saved with no clock, is none");
    Check(!ParseCivilDay("2026-13-01", &day) && !ParseCivilDay("2026-1-1", &day) &&
              !ParseCivilDay("2026-11-28x", &day) && !ParseCivilDay(nullptr, &day),
          "a month out of range, a short form, trailing words and no text are none");
    Check(!ParseCivilDay("2026-02-31", &day) && !ParseCivilDay("2026-02-29", &day) &&
              !ParseCivilDay("+026-11-28", &day) && !ParseCivilDay("2026-+1-28", &day) &&
              !ParseCivilDay("2026-11- 8", &day),
          "a day its month lacks, a sign or a space in place of a digit is none");
    Check(ParseCivilDay("2028-02-29", &day) && day.day == 29, "a leap year's 29 February is a day");
    Check(ParseCivilDay("2026-11-27 09:15", &day) && day.day == 27,
          "a date before a space reads its day, as the old's DateKey cut it");
    Check(DaysFromCivil({1970, 1, 1}) == 0 && DaysFromCivil({2000, 3, 1}) == 11017, "days count from 1970-01-01");
    Check(DaysFromCivil({2025, 1, 1}) - DaysFromCivil({2024, 12, 31}) == 1 &&
              DaysFromCivil({2024, 3, 1}) - DaysFromCivil({2024, 2, 28}) == 2,
          "a year's turn and a leap day are counted");
    Check(Weekday({1970, 1, 1}) == 4 && Weekday({2026, 11, 28}) == 6 && Weekday({1969, 12, 28}) == 0,
          "the weekday: a Thursday, a Saturday and a Sunday before 1970");
}

bool Label(const CivilDay &day, const CivilDay *today, const char *want)
{
    char out[24];
    folloup::live_rules::DayLabel(day, today, out, sizeof out);
    if (std::strcmp(out, want) != 0) {
        std::printf("      got \"%s\", want \"%s\"\n", out, want);
        return false;
    }
    return true;
}

void TestDayLabels()
{
    const CivilDay today = {2026, 11, 29};
    Check(Label({2026, 11, 29}, &today, "Today"), "today is Today");
    Check(Label({2026, 11, 28}, &today, "Yesterday"), "the day before is Yesterday");
    Check(Label({2026, 11, 26}, &today, "Thu 26 Nov"), "this year: the weekday, the day, the month");
    Check(Label({2025, 11, 26}, &today, "Wed 26 Nov 2025"), "another year adds the year");
    const CivilDay new_year = {2027, 1, 1};
    Check(Label({2026, 12, 31}, &new_year, "Yesterday"), "Yesterday across the year's turn");
    Check(Label({2026, 12, 30}, &new_year, "Wed 30 Dec 2026"), "a day of last year has its year");
    Check(Label({2026, 11, 30}, &today, "Mon 30 Nov"), "a day after today, a clock set back, is no Tomorrow");
    Check(Label({2026, 11, 29}, nullptr, "Sun 29 Nov 2026"), "with no clock, every day has its year and no Today");
}

bool Length(uint32_t ms, const char *want)
{
    char out[16];
    folloup::live_rules::DurationWords(ms, out, sizeof out);
    return std::strcmp(out, want) == 0;
}

void TestDurations()
{
    Check(Length(0, "1 s") && Length(400, "1 s"), "under a second is 1 s");
    Check(Length(1499, "1 s") && Length(1500, "2 s"), "rounded to the nearest second");
    Check(Length(8000, "8 s") && Length(10000, "10 s"), "the mocks' lengths");
    Check(Length(125000, "125 s"), "a longer clip says what it holds");
    Check(Length(4294967295u, "4294967 s"), "the longest a metadata holds does not wrap");
}

bool Free(uint64_t bytes, const char *want)
{
    char out[24];
    folloup::live_rules::FreeWords(bytes, out, sizeof out);
    return std::strcmp(out, want) == 0;
}

void TestFreeWords()
{
    constexpr uint64_t kGb = 1024ULL * 1024 * 1024;
    Check(Free(30494613504ULL, "28.4 GB free"), "a roomy card in GB, one decimal (G1's words)");
    Check(Free(kGb, "1.0 GB free") && Free(kGb - 1, "1024.0 MB free"), "a GB is 1024 MB, one byte under it is MB");
    Check(Free(512ULL * 1024 * 1024, "512.0 MB free"), "a nearly full card in MB (G7's words)");
    Check(Free(1536, "1.5 KB free") && Free(1024, "1.0 KB free"), "KB from 1024 bytes");
    Check(Free(1023, "1023 B free") && Free(0, "0 B free"), "whole bytes under a KB, a full card 0");
    Check(Free(2048ULL * kGb, "2048.0 GB free"), "no unit past GB, as the old's");
}

// Format SD's wait from the card's size: 760 ms a GiB, rounded up to the next 5 s, between 5 and 995.
void TestFormatWait()
{
    using folloup::live_rules::FormatWaitSeconds;
    constexpr uint64_t kMib = 1024ULL * 1024;
    constexpr uint64_t kGib = 1024 * kMib;
    Check(FormatWaitSeconds(30421 * kMib) == 25, "the walked card, 22.6 s: about 25");
    Check(FormatWaitSeconds(8 * kGib) == 10 && FormatWaitSeconds(16 * kGib) == 15, "8 GiB about 10, 16 GiB about 15");
    Check(FormatWaitSeconds(64 * kGib) == 50 && FormatWaitSeconds(128 * kGib) == 100, "64 GiB about 50, 128 about 100");
    Check(FormatWaitSeconds(0) == 5 && FormatWaitSeconds(kGib) == 5, "never below 5");
    Check(FormatWaitSeconds(2048 * kGib) == 995, "never past three digits");
    static_assert(FormatWaitSeconds(30421 * kMib) == 25, "a constant expression");
}

int main()
{
    TestCivilDays();
    TestDayLabels();
    TestDurations();
    TestFreeWords();
    TestFormatWait();
    TestNoCard();
    TestFirstCapture();
    TestBadges();
    TestTracker();
    TestUnread();
    TestCharging();
    TestHours();
    TestDateWords();
    std::printf("live rules test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
