// Host test of auto-sleep's rules (components/folloup/sleep_rules.h), on the computer with no board and no LVGL
// (FOLLOUP_UI_PORT §19, Auto-sleep). The classifier: the first sample only sets the base; a change of 60 mg summed or
// 25 mg on one axis is motion, once; under 20 mg and 8 mg for 2 s is settled, once; a sample between the two ends a
// stillness but keeps settled. The clock: the panel sleeps 3 min after the board settled and was left untouched, the chip
// at 30; a press, a touch or motion starts it again and wakes a sleeping panel; anything holding sleep off, or USB, keeps
// it from counting; USB wakes a sleeping panel; a press on a board lying still counts again from the press.
// Build and run: bash tests/host/run.sh sleep_rules

#include <cstdio>

#include "../../components/folloup/sleep_rules.h"

using folloup::sleep_rules::Clock;
using folloup::sleep_rules::kChipSleepUs;
using folloup::sleep_rules::kPanelSleepUs;
using folloup::sleep_rules::kPollMs;
using folloup::sleep_rules::kStillWindowUs;
using folloup::sleep_rules::Stage;
using folloup::sleep_rules::Step;
using folloup::sleep_rules::Stillness;
using Change = folloup::sleep_rules::Stillness::Change;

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

constexpr int64_t kPollUs = static_cast<int64_t>(kPollMs) * 1000;

// Feeds the same sample every poll from `from_us` for `for_us`; returns the changes seen, as a count of each.
struct Seen {
    int moved = 0;
    int settled = 0;
};
Seen Feed(Stillness &s, const float mg[3], int64_t from_us, int64_t for_us)
{
    Seen seen;
    for (int64_t t = from_us; t < from_us + for_us; t += kPollUs) {
        const Change c = s.Take(mg, t);
        seen.moved += c == Change::kMoved;
        seen.settled += c == Change::kSettled;
    }
    return seen;
}

void TestStillness()
{
    Stillness s;
    const float flat[3] = {0, 0, 1000};
    Check(s.Take(flat, 0) == Change::kNone && !s.settled, "the first sample only sets the base");
    Seen seen = Feed(s, flat, kPollUs, kStillWindowUs - kPollUs);
    Check(seen.settled == 0 && !s.still, "not settled before 2 s of quiet");
    Check(s.Take(flat, kStillWindowUs) == Change::kSettled && s.still && s.settled, "settled at 2 s of quiet, once");
    Check(s.Take(flat, kStillWindowUs + kPollUs) == Change::kNone, "and only once");

    const float bumped[3] = {0, 30, 1000};  // 30 mg on one axis: motion
    Check(s.Take(bumped, kStillWindowUs + 2 * kPollUs) == Change::kMoved && !s.settled, "25 mg on an axis is motion");
    const float again[3] = {0, 0, 1000};
    Check(s.Take(again, kStillWindowUs + 3 * kPollUs) == Change::kNone, "motion again while moving says nothing");

    Stillness sum;
    const float a[3] = {0, 0, 1000};
    const float b[3] = {20, 20, 1020};  // 60 mg summed, under 25 on each
    sum.Take(a, 0);
    Check(sum.Take(b, kPollUs) == Change::kMoved, "60 mg summed is motion");

    Stillness between;
    between.Take(a, 0);
    Feed(between, a, kPollUs, kStillWindowUs);
    Check(between.settled, "settled");
    const float nudge[3] = {0, 10, 1000};  // 10 mg on an axis: neither still nor motion
    Check(between.Take(nudge, kStillWindowUs + kPollUs) == Change::kNone && !between.still && between.settled,
          "a sample between still and motion ends the stillness but keeps settled");
    const float fine[3] = {0, 0, 1000};
    between.Take(fine, kStillWindowUs + 2 * kPollUs);  // 10 mg back: still between
    seen = Feed(between, fine, kStillWindowUs + 3 * kPollUs, kStillWindowUs + kPollUs);
    Check(seen.settled == 1 && between.still, "still again 2 s later settles again");

    Stillness noisy;
    noisy.Take(a, 0);
    const float hum[3] = {0, 0, 1007};  // 7 mg on one axis: still
    float now[3] = {0, 0, 1000};
    int settled = 0;
    for (int i = 1; i <= 20; ++i) {
        const float *x = (i % 2 != 0) ? hum : now;
        settled += noisy.Take(x, i * kPollUs) == Change::kSettled;
    }
    Check(settled == 1, "under 8 mg a sample is still: a humming desk settles");
}

void TestStages()
{
    Clock c;
    int64_t t = 0;
    c.Activity(t);
    Check(c.Poll(t + kPanelSleepUs, false, false, false) == Step::kNone && c.stage == Stage::kAwake,
          "never sleeps before the board settled");
    t += kPanelSleepUs;
    Check(c.Poll(t + kPanelSleepUs - 1, true, false, false) == Step::kNone, "settled, not yet 3 min");
    Check(c.Poll(t + kPanelSleepUs, true, false, false) == Step::kSleepPanel && c.stage == Stage::kPanelAsleep,
          "3 min settled and untouched: the panel sleeps");
    Check(c.Poll(t + kPanelSleepUs + 1, true, false, false) == Step::kNone, "the panel sleeps once");
    Check(c.Poll(t + kChipSleepUs - 1, true, false, false) == Step::kNone, "not yet 30 min");
    Check(c.Poll(t + kChipSleepUs, true, false, false) == Step::kSleepChip && c.stage == Stage::kChipAsleep,
          "30 min from the same start: the chip sleeps");
    c.Woke(t + kChipSleepUs + 5);
    Check(c.stage == Stage::kAwake && c.since_us == t + kChipSleepUs + 5, "the chip's wake counts from then");
}

void TestActivity()
{
    Clock c;
    Check(c.Poll(0, true, false, false) == Step::kNone, "counting");
    Check(c.Activity(60'000'000) == Step::kNone && c.since_us == 60'000'000, "a press awake starts it again");
    Check(c.Poll(60'000'000 + kPanelSleepUs - 1, true, false, false) == Step::kNone,
          "a press on a board lying still: 3 min from the press, not from the stillness");
    Check(c.Poll(60'000'000 + kPanelSleepUs, true, false, false) == Step::kSleepPanel, "then the panel sleeps");
    Check(c.Activity(60'000'000 + kPanelSleepUs + 10) == Step::kWake && c.stage == Stage::kAwake,
          "a press, a touch or motion wakes the sleeping panel");
    Check(c.Poll(60'000'000 + 2 * kPanelSleepUs + 9, true, false, false) == Step::kNone,
          "and counts 3 min again from the wake");
}

void TestHeldOff()
{
    Clock c;
    Check(c.Poll(0, true, true, false) == Step::kNone, "held off");
    Check(c.Poll(kPanelSleepUs * 2, true, true, false) == Step::kNone, "held off never sleeps");
    Check(c.Poll(kPanelSleepUs * 2 + 1, true, false, false) == Step::kNone && c.since_us == kPanelSleepUs * 2,
          "the count starts when the hold ends");
    Check(c.Poll(kPanelSleepUs * 3, true, false, false) == Step::kSleepPanel, "3 min after the hold ended");
    Check(c.Poll(kPanelSleepUs * 3 + 1, true, true, false) == Step::kNone && c.stage == Stage::kPanelAsleep,
          "a hold while the panel sleeps keeps it asleep");
    Check(c.Poll(kPanelSleepUs * 3 + kChipSleepUs, true, false, false) == Step::kNone,
          "and the chip's 30 min count from the hold's end");
    Check(c.Poll(kPanelSleepUs * 3 + 1 + kChipSleepUs, true, false, false) == Step::kSleepChip, "then the chip sleeps");
}

void TestUsb()
{
    Clock c;
    Check(c.Poll(0, true, false, true) == Step::kNone, "on USB");
    Check(c.Poll(kChipSleepUs * 2, true, false, true) == Step::kNone && c.stage == Stage::kAwake,
          "on USB it never sleeps");
    Clock asleep;
    asleep.Poll(0, true, false, false);
    Check(asleep.Poll(kPanelSleepUs, true, false, false) == Step::kSleepPanel, "asleep on battery");
    Check(asleep.Poll(kPanelSleepUs + 1, true, false, true) == Step::kWake && asleep.stage == Stage::kAwake,
          "plugged in, the sleeping panel wakes");
    Check(asleep.Poll(kPanelSleepUs * 2, true, false, false) == Step::kNone,
          "and pulled out, it counts from the last poll on USB");
    Check(asleep.Poll(kPanelSleepUs * 2 + 1, true, false, false) == Step::kSleepPanel, "3 min after it");
}

}  // namespace

int main()
{
    TestStillness();
    TestStages();
    TestActivity();
    TestHeldOff();
    TestUsb();
    std::printf("sleep rules test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
