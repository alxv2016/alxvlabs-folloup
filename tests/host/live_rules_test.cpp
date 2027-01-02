// Host test of the live model's rules (components/folloup/live_rules.h), on the computer with no board and no LVGL:
// how the card's state and the archive's counts become Home's banner, badges and tracker (FOLLOUP_UI_PORT §19). No
// card is the No SD card banner and no badges; a read archive with no recordings invites the first capture; a count
// above 0 is a badge and 0 shows none; the tracker counts the To-dos done of all; a mounted card whose archive was not
// read shows no banner. Slice 2: every hour goes the 12-hour way and back,
// 12 AM just past midnight; Home's date line is "Sunday" and "Nov 29, 2026", no leading zero on the day. The lists: a
// local date reads only as "YYYY-MM-DD"; days count across years and leap days; the day headers are Today, Yesterday,
// "Thu 26 Nov" and "Wed 26 Nov 2025", every day with its year while the clock is not set; a length is "1 s" at least.
// Settings' storage: the free space is "28.4 GB free" in 1024s, down to whole bytes. Slice 4: a signal's bars, a
// failed join's reason, the scan's rows as listed, and which service event is a join's outcome.
// Build and run: bash tests/host/run.sh live_rules

#include <cstdio>
#include <cstring>
#include <ctime>

#include "../../components/folloup/live_rules.h"
#include "language/language.h"

using folloup::Banner;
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

// Slice 4: a signal's bars at the old portal's -50, -60 and -70 dBm, each step's edge on the stronger side.
void TestSignalBars()
{
    using folloup::live_rules::SignalBars;
    Check(SignalBars(-30) == 3 && SignalBars(-50) == 3, "-50 dBm and stronger: three bars");
    Check(SignalBars(-51) == 2 && SignalBars(-60) == 2, "-51 to -60: two");
    Check(SignalBars(-61) == 1 && SignalBars(-70) == 1, "-61 to -70: one");
    Check(SignalBars(-71) == 0 && SignalBars(-95) == 0, "weaker than -70: none");
}

// A failed join's reason as the screen's three outcomes.
void TestFailureOf()
{
    using folloup::ConnectFailure;
    using folloup::live_rules::FailureOf;
    Check(FailureOf("AUTH FAILED") == ConnectFailure::kPassword, "a refused password");
    Check(FailureOf("HANDSHAKE TIMEOUT") == ConnectFailure::kPassword, "a handshake that timed out is a wrong password");
    Check(FailureOf("AP NOT FOUND") == ConnectFailure::kNotFound, "a network not in range");
    Check(FailureOf("CONNECT TIMEOUT") == ConnectFailure::kGeneric && FailureOf("ASSOC FAILED") == ConnectFailure::kGeneric &&
              FailureOf("REASON 2") == ConnectFailure::kGeneric && FailureOf("START FAILED") == ConnectFailure::kGeneric,
          "any other reason is generic");
    Check(FailureOf("") == ConnectFailure::kGeneric && FailureOf(nullptr) == ConnectFailure::kGeneric, "no reason");
}

// The scan's rows as the screen lists them: hidden names out, a name twice once at its first, no more than `max`.
void TestListScan()
{
    using folloup::live_rules::ListScan;
    using folloup::live_rules::ScanRow;
    const ScanRow found[] = {{"Home", -40, true},  {"", -45, true},     {"Cafe", -55, false},
                             {"Home", -60, true},  {nullptr, -62, true}, {"Office", -70, true}};
    ScanRow out[4];
    const int n = ListScan(found, 6, out, 4);
    Check(n == 3, "a hidden name and a repeated one are left out");
    Check(n == 3 && std::strcmp(out[0].ssid, "Home") == 0 && out[0].rssi == -40 && std::strcmp(out[1].ssid, "Cafe") == 0 &&
              !out[1].secured && std::strcmp(out[2].ssid, "Office") == 0,
          "the scan's order, a repeated name at its first and strongest");
    Check(ListScan(found, 6, out, 2) == 2 && std::strcmp(out[1].ssid, "Cafe") == 0, "no more than max");
    Check(ListScan(found, 0, out, 4) == 0, "none found lists none");
    // The saved network is always listed when heard (the person, 2026-12-22, "Always list the saved one").
    Check(ListScan(found, 6, out, 2, "Office") == 2 && std::strcmp(out[0].ssid, "Home") == 0 &&
              std::strcmp(out[1].ssid, "Office") == 0,
          "the saved network beyond max takes the last place");
    Check(ListScan(found, 6, out, 2, "Home") == 2 && std::strcmp(out[1].ssid, "Cafe") == 0,
          "the saved network within max changes nothing");
    Check(ListScan(found, 6, out, 2, "Elsewhere") == 2 && std::strcmp(out[1].ssid, "Cafe") == 0,
          "a saved network not heard is not listed");
    Check(ListScan(found, 6, out, 4, "Office") == 3, "with room, the saved network is listed in its own place");
}

// A service event as the join's outcome: only for a join still told as running, from its own count, once the service
// has stopped joining.
void TestJoinNews()
{
    using folloup::live_rules::JoinNews;
    using folloup::live_rules::JoinNewsOf;
    Check(JoinNewsOf(true, 4, 4, false, true, false) == JoinNews::kJoined, "joined at its own count");
    Check(JoinNewsOf(true, 4, 4, false, false, true) == JoinNews::kFailed, "a disconnect at its own count fails it");
    Check(JoinNewsOf(true, 4, 3, false, true, false) == JoinNews::kNone, "an event from before the join is not its outcome");
    Check(JoinNewsOf(true, 4, 4, true, false, true) == JoinNews::kNone, "nothing while the service still joins");
    Check(JoinNewsOf(false, 4, 4, false, true, false) == JoinNews::kNone, "a rejoin with no join running tells nothing");
    Check(JoinNewsOf(true, 4, 4, false, false, false) == JoinNews::kNone, "a scan's event tells nothing");
}

// The setup page's own join: its outcome at its own count; ended untold by a later join, the radio off, or a
// disconnect that noted no failure; nothing from an event older than it or while it runs (FOLLOUP_UI_PORT §19, The
// setup page's cue).
void TestPageJoinNews()
{
    using folloup::live_rules::PageJoinNews;
    using folloup::live_rules::PageJoinNewsOf;
    // ours, theirs, joining, radio on, connected event, disconnected event, a failure noted
    Check(PageJoinNewsOf(4, 4, false, true, true, false, false) == PageJoinNews::kJoined, "joined at its own count");
    Check(PageJoinNewsOf(4, 4, false, true, false, true, true) == PageJoinNews::kFailed,
          "a disconnect with a failure noted fails it");
    Check(PageJoinNewsOf(4, 4, false, true, false, true, false) == PageJoinNews::kEnded,
          "a disconnect with no failure (Disconnect, Forget) ends it untold");
    Check(PageJoinNewsOf(4, 5, true, true, false, false, false) == PageJoinNews::kEnded, "a later join ends it untold");
    Check(PageJoinNewsOf(4, 4, false, false, false, false, false) == PageJoinNews::kEnded, "the radio off ends it untold");
    Check(PageJoinNewsOf(4, 3, false, false, true, false, false) == PageJoinNews::kNone,
          "an event from before the join is not its news, the radio's included");
    Check(PageJoinNewsOf(4, 4, true, true, false, true, true) == PageJoinNews::kNone, "nothing while it runs");
    Check(PageJoinNewsOf(4, 4, false, true, false, false, false) == PageJoinNews::kNone, "a scan's event tells nothing");
    Check(PageJoinNewsOf(0xFFFFFFFFu, 0, true, true, false, false, false) == PageJoinNews::kEnded,
          "the count wraps: the next join past the last count still ends it");
}

// The access point's name as the old's BuildApSsid made it: "Followup", a hyphen, the MAC's last three bytes in
// upper-case hex, each two digits; and its setup address.
void TestAccessPointName()
{
    using namespace folloup::live_rules;
    char name[kAccessPointNameBytes];
    const uint8_t mac[6] = {0x24, 0x0A, 0xC4, 0xA1, 0xB2, 0xC3};
    AccessPointName(name, sizeof name, mac);
    Check(std::strcmp(name, "Followup-A1B2C3") == 0, "the prefix and the last three bytes, upper case");
    const uint8_t low[6] = {0xFF, 0xFF, 0xFF, 0x00, 0x0a, 0xff};
    AccessPointName(name, sizeof name, low);
    Check(std::strcmp(name, "Followup-000AFF") == 0, "each byte two digits; the first three never shown");
    Check(std::strcmp(kAccessPointAddress, "192.168.4.1") == 0, "the setup address, the old's ap_url less http://");
}

// The same rules in Chinese, from the table's formats: the date, the day headers, a length and the free space
// (APP_ARCHITECTURE §13). Each fits its buffer whole.
void TestChinese()
{
    language::Show(language::Language::kChinese);
    std::tm t = {};
    t.tm_year = 2026 - 1900;
    t.tm_mon = 10;
    t.tm_mday = 29;
    t.tm_wday = 0;
    char weekday[16];
    char date[24];
    folloup::live_rules::DateWords(t, weekday, sizeof weekday, date, sizeof date);
    Check(std::strcmp(weekday, "星期日") == 0 && std::strcmp(date, "2026年11月29日") == 0, "星期日, 2026年11月29日");

    const CivilDay today = {2026, 11, 29};
    const auto header = [](const CivilDay &day, const CivilDay *now, const char *want) {
        char out[folloup::live_rules::kDayLabelSize];
        folloup::live_rules::DayLabel(day, now, out, sizeof out);
        if (std::strcmp(out, want) != 0) {
            std::printf("      got \"%s\", want \"%s\"\n", out, want);
            return false;
        }
        return true;
    };
    Check(header({2026, 11, 29}, &today, "今天") && header({2026, 11, 28}, &today, "昨天"), "今天 and 昨天");
    Check(header({2026, 11, 26}, &today, "11月26日 周四"), "this year: the month, the day, the weekday");
    Check(header({2025, 11, 26}, &today, "2025年11月26日 周三"), "another year: the year first, the longest header");
    Check(header({2026, 11, 29}, nullptr, "2026年11月29日 周日"), "with no clock, every day has its year");
    Check(Length(8000, "8 秒") && Length(125000, "125 秒"), "a length in seconds");
    Check(Free(30494613504ULL, "剩余 28.4 GB") && Free(1023, "剩余 1023 B"), "the free space");
    language::Show(language::Language::kEnglish);
}

int main()
{
    TestAccessPointName();
    TestSignalBars();
    TestFailureOf();
    TestListScan();
    TestJoinNews();
    TestPageJoinNews();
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
    TestHours();
    TestDateWords();
    TestChinese();
    std::printf("live rules test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
