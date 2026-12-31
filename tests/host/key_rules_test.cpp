// Host tests of the buttons' rules (components/lvgl_display/include/key_rules.h), on the computer with no board: a held UP or
// DOWN steps again after `motion.key-repeat-delay` (600 ms), then every `motion.key-repeat-period` (500 ms), only with no refresh
// running and the last step's frame on the glass — or, for a step that drew nothing, once 600 ms have passed since it; a release
// stops it at once and nothing is queued; OK never repeats, and a held OK is taken once however long it is held and presses
// nothing at its release — a hold begins a recording and its release ends it (`EndsAt`); and an OK pressed before the last OK's frame was drawn is dropped, the way
// opening when a refresh ends after that OK, or 100 ms after it with none (DESIGN → Focus and input; DESIGN → Motion → Press;
// INPUT §11.1). While input is held, a press begun meanwhile is dropped to its release, and one begun before
// passes to its end (FOLLOUP_UI_PORT §19). OK pressed while UP is held is the power chord, and that OK presses nothing
// (`UpOkChord`, FOLLOUP_UI_PORT §19). Two OKs within the earlier firmware's 180 ms are a double press, which locks and unlocks: a single press waits
// the window out where a double press means something, the second begins inside the window and is let go inside it, and a press held as long
// as the window is no second (`OkDoublePress`, FOLLOUP_UI_PORT §19, slice 8).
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

// A hold with one control let through (Settings' Stop): a finger inside it passes; a key only as the router would use
// it, to ring an unringed control, or OK to press a ringed one. The power chord never passes.
void TestInputHold()
{
    InputHold hold;
    Check(!hold.DropsKey(Key::kOk, false) && !hold.DropsTouch(0, 0), "not held: every press passes");
    hold.held = true;
    Check(hold.DropsKey(Key::kOk, false) && hold.DropsKey(Key::kUp, false) && hold.DropsKey(Key::kDown, false) &&
              hold.DropsTouch(24, 400),
          "held with no control: every key and touch is dropped");

    hold.through = {24, 400, 455, 463, false};
    Check(!hold.DropsTouch(24, 400) && !hold.DropsTouch(455, 463),
          "a finger inside the control, to its last pixel, passes");
    Check(hold.DropsTouch(23, 400) && hold.DropsTouch(456, 400) && hold.DropsTouch(240, 399) &&
              hold.DropsTouch(240, 464),
          "a finger beside it is dropped");
    Check(hold.DropsKey(Key::kOk, true), "OK with UP down, the power chord, never passes");
    Check(!hold.DropsKey(Key::kDown, false) && hold.through.ringed, "with no ring DOWN passes, to ring the control");
    Check(hold.DropsKey(Key::kDown, false) && hold.DropsKey(Key::kUp, false),
          "a quick second DOWN or UP is dropped before the ring shows");
    Check(!hold.DropsKey(Key::kOk, false), "with the ring, OK passes");

    hold.through.ringed = false;
    Check(!hold.DropsKey(Key::kUp, false) && hold.through.ringed, "with no ring UP passes too");
    hold.through.ringed = false;
    Check(!hold.DropsKey(Key::kOk, false) && !hold.through.ringed,
          "and OK, which held rings nothing: it marks nothing");
    Check(!hold.DropsKey(Key::kUp, false) && hold.through.ringed, "so UP still reaches the router after it, to ring");
    hold.through.ringed = false;
    Check(!hold.DropsKey(Key::kOk, false) && !hold.DropsKey(Key::kDown, false) && hold.through.ringed,
          "and DOWN");
    hold.held = false;
    Check(!hold.DropsKey(Key::kUp, false) && !hold.DropsTouch(0, 0), "let go: every press passes again");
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

// OK pressed twice (`OkDoublePress`, FOLLOUP_UI_PORT §19, slice 8): the earlier firmware's 180 ms window.
void TestOkDoublePress()
{
    constexpr int64_t kMs = 1000;
    Check(kOkDoublePressUs == 180 * kMs, "the window is the earlier firmware's `kShortPressMs`, 180 ms");
    Check(!OkSecondOfPair(-1, 50 * kMs) && OkSecondOfPair(100 * kMs, 100 * kMs + 180 * kMs) && !OkSecondOfPair(100 * kMs, 100 * kMs + 181 * kMs),
          "a press is the second of a pair only within 180 ms of a short OK's release (the watcher's tick gives way to the lock sound there)");
}

// A single press waits the window out; a second inside it is the double press.
void TestOkSingleAndDouble()
{
    using Take = OkDoublePress::Take;
    constexpr int64_t kMs = 1000;

    // A single press waits the window out, and acts once it has: the first OK of a pair presses nothing.
    OkDoublePress single;
    single.Down(0);
    Check(single.Up(0, 80 * kMs, true) == Take::kWait && single.Waiting(), "a first OK, let go, waits for a second");
    Check(!single.Expired(80 * kMs + 179 * kMs), "and still waits 179 ms after its release");
    Check(single.Expired(80 * kMs + 180 * kMs) && !single.Waiting(), "a single press acts once 180 ms have run out");
    Check(!single.Expired(1000 * kMs), "and acts once");

    // A second that begins inside the window and is short is the double press; neither press acts.
    OkDoublePress twice;
    twice.Down(0);
    Check(twice.Up(0, 80 * kMs, true) == Take::kWait, "the first waits");
    twice.Down(160 * kMs);  // 80 ms after the first's release
    Check(!twice.Expired(200 * kMs), "a second begun inside the window keeps the first waiting while it is down");
    Check(twice.Up(160 * kMs, 240 * kMs, true) == Take::kDouble, "and its release is the double press");
    Check(!twice.Waiting() && !twice.Expired(1000 * kMs), "nothing waits after it, so no press acts");

    // The second may begin right at the window's edge, not past it.
    OkDoublePress edge;
    edge.Down(0);
    (void)edge.Up(0, 80 * kMs, true);
    edge.Down(80 * kMs + kOkDoublePressUs);
    Check(edge.Up(80 * kMs + kOkDoublePressUs, 80 * kMs + kOkDoublePressUs + 60 * kMs, true) == Take::kDouble, "a second pressed 180 ms after the first came up still counts");
    OkDoublePress late;
    late.Down(0);
    (void)late.Up(0, 80 * kMs, true);
    late.Down(80 * kMs + kOkDoublePressUs + 1);
    Check(late.Up(80 * kMs + kOkDoublePressUs + 1, 80 * kMs + kOkDoublePressUs + 61 * kMs, true) == Take::kPressFirst,
          "one pressed 181 ms after is no second: the first acts, and this one waits");
    Check(late.Waiting() && late.Expired(80 * kMs + kOkDoublePressUs + 61 * kMs + kOkDoublePressUs) && !late.Waiting(), "and acts in its turn");

}

// A second held as long as the window, a hold, a dead window and the press after a pair.
void TestOkHeldAndDead()
{
    using Take = OkDoublePress::Take;
    constexpr int64_t kMs = 1000;

    // A second that is held as long as the window is no double press: the first acts when it has been held that long, and the second stands alone.
    OkDoublePress held;
    held.Down(0);
    (void)held.Up(0, 80 * kMs, true);
    held.Down(120 * kMs);
    Check(!held.Expired(120 * kMs + 179 * kMs), "a second held 179 ms still keeps the first waiting");
    Check(held.Expired(120 * kMs + 180 * kMs), "held 180 ms, the first acts: it is a single press");
    Check(held.Up(120 * kMs, 120 * kMs + 400 * kMs, true) == Take::kWait && held.Waiting(), "and the long press, let go, waits as a first of its own");
    OkDoublePress blocked;  // the glass held the read: the long second's release is read before any expiry
    blocked.Down(0);
    (void)blocked.Up(0, 80 * kMs, true);
    blocked.Down(120 * kMs);
    Check(blocked.Up(120 * kMs, 120 * kMs + 400 * kMs, true) == Take::kPressFirst && blocked.Waiting(),
          "read at its release, a long second still lets the first act, and waits itself");

    // A hold of the second press never completes a double press.
    OkDoublePress hold;
    hold.Down(0);
    (void)hold.Up(0, 80 * kMs, true);
    hold.Down(120 * kMs);
    hold.Dropped(120 * kMs);
    Check(hold.Expired(80 * kMs + kOkDoublePressUs), "a second that turned into a hold or the chord's OK leaves the first to act on its own");

    // Where a double press means nothing — a dialog, a sheet or the keyboard stands over the screen — OK acts at its release, at once.
    OkDoublePress dead;
    dead.Down(0);
    Check(dead.Up(0, 80 * kMs, false) == Take::kPress && !dead.Waiting(), "with no double press in play an OK acts at once");
    OkDoublePress turned;
    turned.Down(0);
    (void)turned.Up(0, 80 * kMs, true);
    turned.Down(100 * kMs);
    Check(turned.Up(100 * kMs, 160 * kMs, false) == Take::kPress && !turned.Waiting(), "and one that finds it gone acts, leaving nothing waiting");

    // Nothing is carried from a pair to the next press.
    OkDoublePress next;
    next.Down(0);
    (void)next.Up(0, 50 * kMs, true);
    next.Down(100 * kMs);
    Check(next.Up(100 * kMs, 150 * kMs, true) == Take::kDouble, "a pair");
    next.Down(200 * kMs);
    Check(next.Up(200 * kMs, 250 * kMs, true) == Take::kWait, "the press after a pair is a first again");
    Check(next.Expired(250 * kMs + kOkDoublePressUs), "which acts alone");
}

// Whichever way an OK acts — at once, after the pair's window, or as another key flushes it — the press it is judged by
// is its own (`acts_since_us`, DropStalePresses).
void TestOkActsSince()
{
    using Take = OkDoublePress::Take;
    constexpr int64_t kMs = 1000;
    OkDoublePress alone;
    Check(alone.Up(10 * kMs, 80 * kMs, false) == Take::kPress && alone.acts_since_us == 10 * kMs,
          "an OK that acts at once is judged by its own press");
    OkDoublePress waited;
    waited.Down(20 * kMs);
    (void)waited.Up(20 * kMs, 90 * kMs, true);
    Check(waited.Expired(90 * kMs + kOkDoublePressUs) && waited.acts_since_us == 20 * kMs,
          "one that waited out the window, by when it began, not when the window ran out");
    OkDoublePress flushed;
    flushed.Down(30 * kMs);
    (void)flushed.Up(30 * kMs, 90 * kMs, true);
    flushed.Flush();
    Check(!flushed.Waiting() && flushed.acts_since_us == 30 * kMs, "one another key flushed, by when it began");
    OkDoublePress late;
    late.Down(40 * kMs);
    (void)late.Up(40 * kMs, 90 * kMs, true);
    late.Down(500 * kMs);
    Check(late.Up(500 * kMs, 560 * kMs, true) == Take::kPressFirst && late.acts_since_us == 40 * kMs,
          "the first of two too far apart acts by its own press, not the second's");
    Check(late.Expired(560 * kMs + kOkDoublePressUs) && late.acts_since_us == 500 * kMs, "and the second by its own");
}

// The watcher's tick for an OK (`OkPairTick`, FOLLOUP_UI_PORT §19): the second of a pair gives its tick to the lock sound, unless it turns out no pair.
void TestOkPairTick()
{
    constexpr int64_t kMs = 1000;

    // A first OK ticks at its press; a second inside the window holds its tick back, and a short one never gives it.
    OkPairTick pair;
    Check(pair.Down(0, true, false), "a first OK ticks at its press");
    Check(!pair.Up(0, 80 * kMs, true), "and its release owes nothing");
    Check(!pair.Down(160 * kMs, true, false), "a second inside the window holds its tick back");
    Check(!pair.Due(160 * kMs + 179 * kMs), "it is not yet due 179 ms into the press");
    Check(!pair.Up(160 * kMs, 240 * kMs, true), "and a second let go inside the window is a pair: its tick is never owed");
    Check(!pair.Due(1000 * kMs), "nothing falls due after it");

    // The pair is spent: a third quick OK is a first again and ticks.
    Check(pair.Down(300 * kMs, true, false), "a third quick OK ticks, the pair having spent the window");
    (void)pair.Up(300 * kMs, 360 * kMs, true);
    Check(!pair.Down(400 * kMs, true, false), "and it starts a new window of its own");

    // A second that is held as long as the window is no pair: its tick is given, once, at 180 ms or at its release.
    OkPairTick held;
    (void)held.Down(0, true, false);
    (void)held.Up(0, 80 * kMs, true);
    Check(!held.Down(120 * kMs, true, false), "a second begins with its tick held back");
    Check(!held.Due(120 * kMs + 179 * kMs) && held.Due(120 * kMs + 180 * kMs), "it is due 180 ms into the press");
    Check(!held.Due(120 * kMs + 200 * kMs), "and given once");
    Check(!held.Up(120 * kMs, 120 * kMs + 400 * kMs, true), "so its release owes nothing");
    Check(held.Down(120 * kMs + 450 * kMs, true, false), "a long OK starts no window: the next press is a first");
    OkPairTick late;  // a poll that never saw the press outlast the window
    (void)late.Down(0, true, false);
    (void)late.Up(0, 80 * kMs, true);
    (void)late.Down(120 * kMs, true, false);
    Check(late.Up(120 * kMs, 120 * kMs + 400 * kMs, true), "a second that is read only at its release, long, still owes its tick");
    Check(late.Down(120 * kMs + 450 * kMs, true, false), "and starts no window");
}

// The window opens only where the keypad's does (OkDoublePress): a short OK released while a double press is live, no chord's and no second. Any other OK is a first press
// on the keypad's side and acts alone, so the next quick OK must tick at its press.
void TestOkPairWindow()
{
    constexpr int64_t kMs = 1000;
    OkPairTick answered;  // an OK that answered a dialog: no double press was live at its release
    Check(answered.Down(0, false, false), "an OK where a double press means nothing ticks");
    (void)answered.Up(0, 50 * kMs, false);
    Check(answered.Down(100 * kMs, true, false), "and the quick OK after it, live again, ticks at its press: no window opened");
    OkPairTick opened;  // live at its press, a dialog open at its release
    (void)opened.Down(0, true, false);
    (void)opened.Up(0, 50 * kMs, false);
    Check(opened.Down(100 * kMs, true, false), "a double press that stopped meaning anything by the release opens no window either");
    OkPairTick chord;  // the power chord's OK: UP is held
    Check(chord.Down(0, true, true), "an OK pressed with UP held ticks: it is the chord's");
    (void)chord.Up(0, 50 * kMs, true);
    Check(chord.Down(100 * kMs, true, false), "and the quick OK after the chord's ticks at its press: the chord opens no window");
    OkPairTick plain;  // the ordinary first, for contrast
    (void)plain.Down(0, true, false);
    (void)plain.Up(0, 50 * kMs, true);
    Check(!plain.Down(100 * kMs, true, false), "while a short first OK, live, chord-free, opens it: the next holds its tick back");
    OkPairTick edge;
    (void)edge.Down(0, true, false);
    (void)edge.Up(0, 50 * kMs, true);
    Check(!edge.Down(50 * kMs + kOkDoublePressUs, true, false), "a second 180 ms after the first came up holds its tick back");
    OkPairTick past;
    (void)past.Down(0, true, false);
    (void)past.Up(0, 50 * kMs, true);
    Check(past.Down(50 * kMs + kOkDoublePressUs + 1, true, false), "one 181 ms after is no second and ticks");
    OkPairTick again;  // a chord's OK is spent at its release: the next plain pair works as ever
    (void)again.Down(0, true, true);
    (void)again.Up(0, 50 * kMs, true);
    (void)again.Down(100 * kMs, true, false);
    (void)again.Up(100 * kMs, 150 * kMs, true);
    Check(!again.Down(200 * kMs, true, false), "after a chord, a plain short OK opens the window as before");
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
    TestInputHold();
    TestUpOkChord();
    TestOkDoublePress();
    TestOkSingleAndDouble();
    TestOkHeldAndDead();
    TestOkActsSince();
    TestOkPairTick();
    TestOkPairWindow();
    std::printf("key rules: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
