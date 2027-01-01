// Host tests of the Toast's rules (components/widgets/include/widgets/toast_rules.h), on the computer with no board and no LVGL: a wait says a thing is
// happening and sounds nothing, a done sounds success and an error sounds error; only an outcome leaves on a press and
// by itself after 5 s, a wait stays until its outcome replaces it; the newest replaces the one showing and the same
// kind and words again draw nothing and still sound; a retraction or a change of screen leaves nothing; no words show
// nothing; the box is `md` of room all round, a 32 px mark and `step-gap` before the words, 64 high on one line, 96 on
// two and 128 on three, and grows for more, never cut (DESIGN → Components → The kit → Toast; Elevation & Depth). Build
// and run: bash tests/host/run.sh toast_rules

#include <cstdio>

#include "../../components/widgets/include/widgets/toast_rules.h"

using namespace widgets;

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

void TestSounds()
{
    Check(ToastSoundOf(ToastKind::kWait) == ToastSound::kNone, "a wait is silent");
    Check(ToastSoundOf(ToastKind::kDone) == ToastSound::kSuccess, "a done sounds success");
    Check(ToastSoundOf(ToastKind::kError) == ToastSound::kError, "an error sounds error");
    Check(ToastSoundOf(ToastKind::kInfo) == ToastSound::kSuccess, "an info sounds success (the person, 2026-12-25: \"Info icon, success sound\")");
}

void TestLeaving()
{
    Check(!ToastLeavesOnPress(ToastKind::kWait), "a wait does not leave on a press");
    Check(ToastLeavesOnPress(ToastKind::kDone) && ToastLeavesOnPress(ToastKind::kError) && ToastLeavesOnPress(ToastKind::kInfo),
          "a done, an info and an error leave on the next press or touch");
    Check(ToastDwellMs(ToastKind::kWait) == 0, "a wait never leaves by itself");
    for (const ToastKind kind : {ToastKind::kDone, ToastKind::kError, ToastKind::kInfo}) {
        Check(ToastDwellMs(kind) == 5000, "a done, an info and an error leave by themselves after 5 s");
    }
    ToastState state;
    Check(!state.Showing(), "nothing is up at first");
    Check(state.Press().draw == ToastDraw::kNothing, "a press with nothing up draws nothing");
    state.Show(ToastKind::kWait, "Summarizing");
    Check(state.Press().draw == ToastDraw::kNothing && state.Showing(), "a press leaves a wait where it is");
    state.Show(ToastKind::kDone, "Done");
    Check(state.Press().draw == ToastDraw::kRemove && !state.Showing(), "a press takes a done away");
    state.Show(ToastKind::kError, "Failed");
    Check(state.Press().draw == ToastDraw::kRemove && !state.Showing(), "a press takes an error away");
    Check(state.Press().draw == ToastDraw::kNothing, "and the next has nothing to take");
    // A button on the control that raised it: the toast stands through the key-down, so a press that says the same news again draws nothing.
    state.Show(ToastKind::kError, "Failed");
    Check(state.Press(true).draw == ToastDraw::kNothing && state.Showing(), "a button on the control that raised an outcome leaves it standing");
    Check(state.Press(false).draw == ToastDraw::kRemove && !state.Showing(), "any other press still takes it away");
}

void TestShow()
{
    ToastState state;
    ToastStep step = state.Show(ToastKind::kWait, "Summarizing");
    Check(step.draw == ToastDraw::kShow && step.sound == ToastSound::kNone, "a wait is drawn and silent");
    step = state.Show(ToastKind::kInfo, "Recording discarded");
    Check(step.draw == ToastDraw::kShow && step.sound == ToastSound::kSuccess && state.Kind() == ToastKind::kInfo, "an info is drawn and sounds success");
    step = state.Show(ToastKind::kInfo, "Recording discarded");
    Check(step.draw == ToastDraw::kNothing && step.sound == ToastSound::kSuccess, "the same info again draws nothing and still sounds");
    step = state.Show(ToastKind::kDone, "Recording discarded");
    Check(step.draw == ToastDraw::kShow && step.sound == ToastSound::kSuccess, "a done with an info's words is another kind and redraws");
    state.Retract();
    state.Show(ToastKind::kWait, "Summarizing");
    step = state.Show(ToastKind::kDone, "Summarized");
    Check(step.draw == ToastDraw::kShow && step.sound == ToastSound::kSuccess && state.Kind() == ToastKind::kDone, "the outcome replaces the wait and sounds as it is drawn");
    Check(state.Words() == "Summarized", "the words are kept");
    step = state.Show(ToastKind::kDone, "Summarized");
    Check(step.draw == ToastDraw::kNothing && step.sound == ToastSound::kSuccess, "the same kind and words again draw nothing and still sound");
    step = state.Show(ToastKind::kDone, "Marked complete", ToastSound::kComplete);
    Check(step.draw == ToastDraw::kShow && step.sound == ToastSound::kComplete, "a done whose sound the caller names sounds that one alone");
    step = state.Show(ToastKind::kDone, "Marked complete", ToastSound::kComplete);
    Check(step.draw == ToastDraw::kNothing && step.sound == ToastSound::kComplete, "and again for the same news again");
    step = state.Show(ToastKind::kDone, "Marked incomplete");
    Check(step.sound == ToastSound::kSuccess, "the next done sounds its kind's: a named sound is one call's");
    step = state.Show(ToastKind::kDone, "Summarized again");
    Check(step.draw == ToastDraw::kShow, "other words redraw");
    step = state.Show(ToastKind::kError, "Summarized again");
    Check(step.draw == ToastDraw::kShow && step.sound == ToastSound::kError, "another kind with the same words redraws");
    step = state.Show(ToastKind::kError, "");
    Check(step.draw == ToastDraw::kNothing && step.sound == ToastSound::kNone && state.Showing(), "no words show nothing and leave what is up");
    step = state.Show(ToastKind::kError, nullptr);
    Check(step.draw == ToastDraw::kNothing && step.sound == ToastSound::kNone, "no text at all shows nothing");
}

void TestRetract()
{
    ToastState state;
    Check(state.Retract().draw == ToastDraw::kNothing, "retracting with nothing up draws nothing");
    state.Show(ToastKind::kWait, "Waiting");
    Check(state.Retract().draw == ToastDraw::kRemove && !state.Showing(), "a retraction takes even a wait away");
    state.Show(ToastKind::kWait, "Waiting");
    state.Gone();
    Check(!state.Showing() && state.Words().empty(), "a toast whose screen went is gone with nothing to draw");
    Check(state.Show(ToastKind::kWait, "Waiting").draw == ToastDraw::kShow, "and the same words on the next screen are drawn afresh");
}

void TestBox()
{
    constexpr int32_t kGlass = 480, kLine = 32;
    Check(ToastWidth(kGlass) == 448, "the toast is the glass less `md` either side: 448");
    Check(kToastGap == design_tokens::kSpacingStepGap && kToastGap == 12, "the mark's slot stands `step-gap`, 12 px, before the words (the person's A, 2026-12-25)");
    Check(ToastWordsWidth(ToastWidth(kGlass)) == 372, "the words get 372 of it: the padding, the 32 px mark and `step-gap` take 76");
    Check(ToastHeight(1, kLine) == 64, "one line is 64 high");
    Check(ToastHeight(2, kLine) == 96, "two lines are 96 high");
    Check(ToastHeight(3, kLine) == 128, "three lines are 128 high: 2 x 16 + 3 x 32");
    Check(ToastHeight(4, kLine) == 160, "a fourth line is given its room, never cut: 160");
    Check(ToastHeight(0, kLine) == 64, "the mark alone is as high as one line");
    Check(kToastMaxLines == 3 && kToastAbove == 24, "three lines, and the foot `lg` above the lowest control");
}

}  // namespace

int main()
{
    TestSounds();
    TestLeaving();
    TestShow();
    TestRetract();
    TestBox();
    std::printf("toast rules test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
