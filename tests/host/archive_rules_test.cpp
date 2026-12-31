// Host test of when the Sticky says "Archive older recordings in Settings." (components/folloup/archive_rules.h), on
// the computer with no board and no LVGL (APP_ARCHITECTURE §12): once 25 recordings can be archived, then once at each
// 25 more; a count that falls a full 25 under the last mark told brings the mark down with it. What the glass must be
// free of first is settings_lvgl_test's (TestArchiveNews).
// Build and run: bash tests/host/run.sh archive_rules

#include <cstdio>

#include "../../components/folloup/archive_rules.h"

namespace rules = folloup::archive_rules;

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

// One look, as archive_news::Poll takes it with the glass free: the mark lowered, then told and raised when due.
bool Look(int count, int &mark)
{
    mark = rules::Lowered(count, mark);
    if (!rules::Due(count, mark)) {
        return false;
    }
    mark = rules::Reached(count);
    return true;
}

void TestMarks()
{
    int mark = 0;
    Check(!Look(0, mark) && !Look(24, mark) && mark == 0, "under 25 nothing is told");
    Check(Look(25, mark) && mark == 25, "25 is told");
    Check(!Look(25, mark) && !Look(49, mark) && mark == 25, "and not again before 50");
    Check(Look(50, mark) && mark == 50, "50 is told");
    Check(Look(130, mark) && mark == 125, "a jump past several marks is told once, at the largest reached");
    Check(!Look(149, mark) && Look(150, mark), "then at the next");
}

void TestLowered()
{
    int mark = 100;
    Check(!Look(5, mark) && mark == 0, "an Archive brings the count under 25: the mark is none");
    Check(Look(25, mark), "and 25 again is told");
    mark = 50;
    Check(!Look(49, mark) && mark == 50, "one deleted under the mark keeps it");
    Check(!Look(50, mark) && !Look(74, mark) && mark == 50, "so one saved again tells nothing");
    Check(!Look(26, mark) && mark == 50, "nor does a drop short of a full 25");
    Check(Look(75, mark) && mark == 75, "the next mark is told");
    Check(!Look(50, mark) && mark == 50, "a full 25 drop lowers the mark to the largest still reached");
    Check(!Look(74, mark) && Look(75, mark), "and the next is told at 75");
}

}  // namespace

int main()
{
    TestMarks();
    TestLowered();
    std::printf("archive rules: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
