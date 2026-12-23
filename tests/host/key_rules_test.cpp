// Host tests of the buttons' rules (components/lvgl_display/include/key_rules.h), on the computer with no board: a held UP or
// DOWN steps again after `motion.key-repeat-delay` (600 ms), then every `motion.key-repeat-period` (500 ms), only with no refresh
// running and the last step's frame on the glass — or, for a step that drew nothing, once 600 ms have passed since it; a release
// stops it at once and nothing is queued; OK never repeats, and a held OK is taken once however long it is held and presses
// nothing at its release — a hold begins a recording and its release ends it (`EndsAt`); and an OK pressed before the last OK's frame was drawn is dropped, the way
// opening when a refresh ends after that OK, or 100 ms after it with none (DESIGN → Focus and input; DESIGN → Motion → Press;
// STICKY_DESIGN_TOKENS §5). While input is held, a press begun meanwhile is dropped to its release, and one begun before
// passes to its end (FOLLOUP_UI_PORT §19). OK pressed while UP is held is the power chord, and that OK presses nothing
// (`UpOkChord`, FOLLOUP_UI_PORT §19).
// Build and run: bash tests/host/run.sh

#include <cstdio>

#include "design_tokens.h"
#include "key_rules.h"

using namespace lvgl_display;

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

constexpr int64_t Ms(int64_t ms)
{
    return ms * 1000;
}

void TestTokens()
{
    Check(design_tokens::kMotionKeyRepeatDelayMs == 600 && kKeyRepeatDelayUs == Ms(600), "the delay is the token's 600 ms");
    Check(design_tokens::kMotionKeyRepeatPeriodMs == 500 && kKeyRepeatPeriodUs == Ms(500), "the period is the token's 500 ms");
}

void TestDelay()
{
    KeyRepeat r;
    r.Press(0, 0);
    Check(!r.Step(Ms(599), Ms(100), false), "no step before the key has been held 600 ms");
    Check(r.Step(Ms(600), Ms(100), false), "the first step at 600 ms");
    Check(r.last_step_us == Ms(600), "the step taken is the last one");

    // The press reached LVGL late — queued behind a refresh — and the refresh that ended after it is not its frame.
    KeyRepeat late;
    late.Press(0, Ms(900));
    Check(!late.Step(Ms(1000), Ms(950), false), "a press LVGL acted on late waits a period from when it acted");
    Check(late.Step(Ms(1400), Ms(1300), false), "and steps once its frame has landed and the period passed");
}

void TestPeriod()
{
    KeyRepeat r;
    r.Press(0, 0);
    Check(r.Step(Ms(600), Ms(100), false), "the first step");
    Check(!r.Step(Ms(1099), Ms(700), false), "no second step before 500 ms after the first");
    Check(r.Step(Ms(1100), Ms(700), false), "the second step 500 ms after the first, its frame landed");
    Check(!r.Step(Ms(1100), Ms(1200), false), "never two steps in one read");
    Check(r.Step(Ms(1600), Ms(1200), false), "the third 500 ms after the second");
}

void TestFrameGate()
{
    KeyRepeat r;
    r.Press(0, 0);
    Check(r.Step(Ms(600), Ms(100), false), "the first step");
    // The step's frame has not landed: the last refresh ended before it.
    Check(!r.Step(Ms(1100), Ms(500), false), "no step while the last step's frame is not on the glass");
    Check(!r.Step(Ms(1199), Ms(500), false), "still none before the no-frame wait");
    Check(r.Step(Ms(1200), Ms(500), false), "a step that drew nothing lets the next go 600 ms after it");
}

void TestBusyGate()
{
    KeyRepeat r;
    r.Press(0, 0);
    Check(!r.Step(Ms(600), Ms(100), true), "no step while a refresh runs");
    Check(!r.Step(Ms(5000), Ms(100), true), "however long the refresh runs");
    Check(r.Step(Ms(5010), Ms(5005), false), "the step comes once the refresh ends");
    Check(!r.Step(Ms(5510), Ms(5400), true), "and the next waits on the next refresh too");
}

void TestRelease()
{
    KeyRepeat r;
    r.Press(0, 0);
    Check(r.Step(Ms(600), Ms(100), false), "the first step");
    r.Release();
    Check(!r.Step(Ms(1100), Ms(700), false), "a release stops the stepping at once");
    Check(!r.Step(Ms(9000), Ms(700), false), "and nothing is queued for later");
    r.Press(Ms(9000), Ms(9000));
    Check(!r.Step(Ms(9100), Ms(9050), false), "a new press starts the delay again: no catching up");
    Check(r.Step(Ms(9600), Ms(9050), false), "its first step at 600 ms");
}

void TestOkNeverRepeats()
{
    Check(KeyRepeats(Key::kUp) && KeyRepeats(Key::kDown), "UP and DOWN step when held");
    Check(!KeyRepeats(Key::kOk), "OK never does");

    // A held OK, read every 10 ms for 2 s, as LVGL's keypad read sees it: taken once, at 1 s, and its release presses nothing. A
    // hold never goes back: it begins a recording, and its release ends it (FOLLOUP_UI_PORT §14).
    OkHold hold;
    int takes = 0;
    int64_t first = -1;
    for (int64_t t = 0; t <= Ms(2000); t += Ms(10)) {
        if (hold.WhileDown(true, 0, t)) {
            ++takes;
            if (first < 0) {
                first = t;
            }
        }
    }
    Check(takes == 1, "a held OK is taken once, however long it is held");
    Check(first == kOkHoldUs, "at 1 s");
    Check(hold.Used(0), "at its release the hold is already taken");
    Check(hold.EndsAt(0, Ms(2000)).ended, "so its release ends it and presses nothing");

    // A hold LVGL saw only at its release — it ended during a refresh — is taken then, once, and presses nothing.
    OkHold unseen;
    Check(unseen.AtRelease(Ms(100), Ms(1200)), "a hold seen only at its release is taken");
    Check(!unseen.AtRelease(Ms(100), Ms(1200)), "once");
    Check(!unseen.AtRelease(Ms(3000), Ms(3300)), "a short OK is a press");
    Check(!unseen.WhileDown(false, Ms(3000), Ms(4500)), "nothing is taken once OK is up");

    // What the keypad read does at OK's release (input.cpp): a press, unless the release ends a hold.
    OkHold read;
    Check(!read.EndsAt(Ms(0), Ms(80)).ended, "a short OK's release ends no hold: it presses");
    Check(!read.EndsAt(Ms(500), Ms(500) + kOkHoldUs - 1).ended, "one just short of kOkHoldUs presses too");
    Check(read.EndsAt(Ms(2000), Ms(2000) + kOkHoldUs).ended, "a hold seen only at its release ends there and presses nothing");
    Check(read.Used(Ms(2000)), "and is taken there");
    Check(read.EndsAt(Ms(2000), Ms(2000) + kOkHoldUs).ended, "the same release read again ends it the same way");
    OkHold seen;
    Check(seen.WhileDown(true, Ms(0), kOkHoldUs), "a hold taken while OK is down");
    Check(seen.EndsAt(Ms(0), kOkHoldUs + Ms(500)).ended, "ends at its release and presses nothing");
    Check(!seen.EndsAt(Ms(3000), Ms(3080)).ended, "and the next short OK presses");
}

void TestOkEnds()
{
    // What a release tells the recording (input.cpp): it ends, and whether the hold began only now — a hold LVGL saw only at its release has begun nothing yet.
    OkHold ends;
    OkHold::Ending short_ok = ends.EndsAt(Ms(0), Ms(80));
    Check(!short_ok.ended && !short_ok.began_here, "a short OK ends no recording and begins none");
    OkHold::Ending after_taken = ends.EndsAt(Ms(500), Ms(500) + kOkHoldUs - 1);
    Check(!after_taken.ended, "one just short of kOkHoldUs ends none either");
    OkHold watched;
    Check(watched.WhileDown(true, Ms(0), kOkHoldUs), "a hold taken while OK is down began its recording there");
    OkHold::Ending watched_end = watched.EndsAt(Ms(0), kOkHoldUs + Ms(2000));
    Check(watched_end.ended && !watched_end.began_here, "its release only ends it");
    OkHold::Ending again = watched.EndsAt(Ms(0), kOkHoldUs + Ms(2000));
    Check(again.ended && !again.began_here, "the same release read again ends it the same way, never a second beginning");
    OkHold missed;
    OkHold::Ending at_release = missed.EndsAt(Ms(2000), Ms(2000) + kOkHoldUs);
    Check(at_release.ended && at_release.began_here, "a hold seen only at its release begins and ends there, once");
    OkHold::Ending twice = missed.EndsAt(Ms(2000), Ms(2000) + kOkHoldUs);
    Check(twice.ended && !twice.began_here, "and never begins twice");
    Check(!missed.EndsAt(Ms(3000), Ms(3080)).ended, "the next short OK ends none");
}

void TestOkGate()
{
    OkGate gate;
    Check(gate.Admits(0) && gate.Admits(Ms(5)), "before any OK, every OK acts");
    gate.Sent(Ms(1000));
    Check(!gate.Admits(Ms(1200)), "an OK while the last OK's frame is not drawn is a second one: dropped");
    gate.Update(Ms(900), Ms(1050));
    Check(gate.awaiting && !gate.Admits(Ms(1200)), "a refresh that ended before the OK is not its frame");
    gate.Update(Ms(1600), Ms(1610));
    Check(!gate.awaiting && gate.open_us == Ms(1600), "the frame landed: the way opens from its end");
    Check(!gate.Admits(Ms(1599)), "an OK pressed during that refresh stays dropped");
    Check(gate.Admits(Ms(1600)) && gate.Admits(Ms(2000)), "one pressed from its end on acts on it");

    // An OK that causes no frame: the way opens again kOkNoFrameUs after it, from when it was sent.
    gate.Sent(Ms(3000));
    gate.Update(Ms(1600), Ms(3000) + kOkNoFrameUs);
    Check(gate.awaiting, "still waiting at kOkNoFrameUs");
    gate.Update(Ms(1600), Ms(3001) + kOkNoFrameUs);
    Check(!gate.awaiting && gate.open_us == Ms(3000), "past it, the way opens from the OK itself");
    Check(!gate.Admits(Ms(2999)) && gate.Admits(Ms(3000)), "an OK pressed before it is still a second one; one after acts");
    Check(kOkNoFrameUs == Ms(100), "the no-frame wait is 100 ms, longer than LVGL's render period");
}

// A hold on input (HoldInput): a press begun while held is dropped to its release, a touch's moves with it; one begun
// before the hold passes to its end; the next press after the release is judged afresh.
void TestPressDrop()
{
    PressDrop drop;
    Check(drop.Begins(false) && drop.Continues() && drop.Ends(), "with no hold, a press, its moves and release pass");
    Check(!drop.Begins(true) && !drop.Continues(), "a press begun while held is dropped, its moves too");
    Check(!drop.Ends(), "and its release");
    Check(drop.Begins(false) && drop.Ends(), "the next press with no hold passes");
    Check(drop.Begins(false), "a press begun before the hold");
    Check(drop.Continues() && drop.Ends(), "passes to its end while held: LVGL sees it come up");
    Check(!drop.Begins(true), "a press while held is dropped");
    Check(!drop.Ends(), "its release, after the hold lifted, is dropped too: no release with no press");
    Check(drop.Begins(false) && drop.Ends(), "and the press after it acts");
}

void TestUpOkChord()
{
    UpOkChord chord;
    Check(!chord.Take(Key::kOk, true, 100) && !chord.Take(Key::kOk, false, 100), "OK alone is no chord");
    Check(!chord.Spent(100), "and its press is not spent: it presses");
    Check(!chord.Take(Key::kUp, true, 200), "UP's press alone is no chord");
    Check(chord.Take(Key::kOk, true, 300), "OK pressed while UP is held is the chord");
    Check(chord.Spent(300), "and that OK is spent");
    Check(!chord.Take(Key::kOk, false, 300) && chord.Spent(300), "its release takes nothing, and stays spent");
    Check(!chord.Take(Key::kDown, true, 350), "DOWN is never part of it");
    Check(chord.Take(Key::kOk, true, 400), "a second OK while UP is still held is the chord again");
    Check(!chord.Take(Key::kUp, false, 200), "UP's release");
    Check(!chord.Take(Key::kOk, true, 500) && !chord.Spent(500), "then OK alone presses again");
    UpOkChord late;
    Check(!late.Take(Key::kOk, true, 100), "OK first");
    Check(!late.Take(Key::kUp, true, 150) && !late.Spent(100), "then UP: no chord, and that OK still presses");
}

}  // namespace

int main()
{
    TestTokens();
    TestDelay();
    TestPeriod();
    TestFrameGate();
    TestBusyGate();
    TestRelease();
    TestOkNeverRepeats();
    TestOkEnds();
    TestOkGate();
    TestPressDrop();
    TestUpOkChord();
    std::printf("key rules: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
