// Host test of the live model's rules (components/folloup/live_rules.h), on the computer with no board and no LVGL:
// how the card's state and the archive's counts become Home's banner, badges and tracker (FOLLOUP_UI_PORT §19). No
// card is the No SD card banner and no badges; a read archive with no recordings invites the first capture; a count
// above 0 is a badge and 0 shows none; the tracker counts the To-dos done of all; a mounted card whose archive was not
// read shows no banner; 10 mA flowing in or more shows charging. Slice 2: every hour goes the 12-hour way and back,
// 12 AM just past midnight; Home's date line is "Sunday" and "Nov 29, 2026", no leading zero on the day.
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

int main()
{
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
