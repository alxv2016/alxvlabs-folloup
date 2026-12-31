// The buttons' rules that need no hardware: when a held UP or DOWN steps again, when a held OK is a hold, which presses
// nothing — it begins a recording and its release ends it (FOLLOUP_UI_PORT §14) — and when an OK is a second one, pressed before
// the last OK's frame was drawn, and dropped; when two OKs are a double press, which locks and unlocks; and which
// presses a hold on input drops, and which one control it lets through. Pure and constexpr, as glass_rules.h
// is, so tests/host checks them on the computer with no board (DESIGN → Focus and input; DESIGN → Motion → Press;
// INPUT §11.1). input.cpp's keypad read is their one caller.

#pragma once

#include <cstdint>

#include "design_tokens.h"

namespace lvgl_display {

// The three buttons, as the rules name them.
enum class Key : uint8_t { kUp, kDown, kOk };

// Whether a held key steps again: UP and DOWN do, OK never — a held OK is a hold (OkHold).
constexpr bool KeyRepeats(Key key)
{
    return key != Key::kOk;
}

// A held UP or DOWN steps again once held this long, then this often (`motion.key-repeat-delay`, `motion.key-repeat-period`).
inline constexpr int64_t kKeyRepeatDelayUs = int64_t{design_tokens::kMotionKeyRepeatDelayMs} * 1000;
inline constexpr int64_t kKeyRepeatPeriodUs = int64_t{design_tokens::kMotionKeyRepeatPeriodMs} * 1000;
// Holding OK this long is a hold, not a press (DESIGN → Focus and input). The length is open (DESIGN → Open items → The AI button).
inline constexpr int64_t kOkHoldUs = 1000 * 1000;

// A held UP or DOWN, as the keypad read replays it. `Press` when the press reaches LVGL — `since_us` when the watcher saw the
// key go down, `at_us` when LVGL acted on it — and `Release` when its release does: a release stops the stepping at once,
// and nothing is queued, so a step is never sent after the key came up. OK is never given to it: OK never repeats.
struct KeyRepeat {
    bool held = false;
    int64_t since_us = 0;      // when the key went down: the hold's length is measured from here
    int64_t last_step_us = 0;  // when LVGL acted on the last step — the press, then each repeat

    constexpr void Press(int64_t since, int64_t at)
    {
        held = true;
        since_us = since;
        last_step_us = at;
    }
    constexpr void Release() { held = false; }

    // Whether the next step is due at `now_us`, and if it is, takes it (the step is now the last). Due once the key has been
    // held kKeyRepeatDelayUs, kKeyRepeatPeriodUs after the last step, with the glass not still driving a frame
    // (`refresh_busy`: the SSD1677's scans), and the last step's frame on the glass — a refresh ended after it
    // (`last_frame_end_us`) — or, for a step that drew nothing, once kKeyRepeatDelayUs has passed since it. So the walk never
    // runs ahead of the glass.
    constexpr bool Step(int64_t now_us, int64_t last_frame_end_us, bool refresh_busy)
    {
        if (!held || refresh_busy) {
            return false;
        }
        if (now_us - since_us < kKeyRepeatDelayUs || now_us - last_step_us < kKeyRepeatPeriodUs) {
            return false;
        }
        const bool landed = last_frame_end_us > last_step_us;
        if (!landed && now_us - last_step_us < kKeyRepeatDelayUs) {
            return false;
        }
        last_step_us = now_us;
        return true;
    }
};

// A held OK: taken once, when the hold has lasted kOkHoldUs, whether LVGL saw it begin or only its release, so the release
// that ends it presses nothing. A press is named by when it began (`since_us`), so one hold is taken once however many reads see it.
struct OkHold {
    int64_t used_since_us = -1;  // the press a hold has already taken

    constexpr bool Used(int64_t since_us) const { return since_us == used_since_us; }

    // While OK is still down: true once, the read the hold reaches kOkHoldUs.
    constexpr bool WhileDown(bool held, int64_t since_us, int64_t now_us)
    {
        if (!held || Used(since_us) || now_us - since_us < kOkHoldUs) {
            return false;
        }
        used_since_us = since_us;
        return true;
    }

    // At OK's release (`at_us`): true when the press lasted kOkHoldUs and has not been taken already — a hold that ended
    // before LVGL could see it. False is a press, which acts.
    constexpr bool AtRelease(int64_t since_us, int64_t at_us)
    {
        if (Used(since_us) || at_us - since_us < kOkHoldUs) {
            return false;
        }
        used_since_us = since_us;
        return true;
    }

    // At OK's release (`at_us`): whether the release ends a hold, and whether this release is the first that saw the hold, which then
    // began and ended in one read. A hold taken while OK was down (WhileDown) ends here with `began_here` false; one that ended before
    // LVGL could see it begin (AtRelease) has it true. A press is neither.
    struct Ending {
        bool ended = false;
        bool began_here = false;
    };
    constexpr Ending EndsAt(int64_t since_us, int64_t at_us)
    {
        if (Used(since_us)) {
            return {true, false};
        }
        return AtRelease(since_us, at_us) ? Ending{true, true} : Ending{};
    }
};

// An OK that causes no frame has none to wait for: the way opens again this long after it reached LVGL, longer than LVGL's
// render period.
inline constexpr int64_t kOkNoFrameUs = 100 * 1000;

// The way for the next OK (DESIGN → Motion → Press): an OK pressed before the frame the last OK caused has been drawn — a
// second OK during a refresh — is dropped. `Sent` when an OK reaches LVGL; `Update` on every read, which opens the way once a
// refresh has ended after that OK (`last_frame_end_us`), from that refresh's end, or kOkNoFrameUs after it with none.
struct OkGate {
    int64_t sent_at_us = 0;  // when the last OK reached LVGL
    int64_t open_us = 0;     // an OK pressed before this is a second one, and dropped
    bool awaiting = false;   // the last OK's frame has not been drawn yet

    constexpr void Sent(int64_t at_us)
    {
        sent_at_us = at_us;
        awaiting = true;
    }

    constexpr void Update(int64_t last_frame_end_us, int64_t now_us)
    {
        if (!awaiting) {
            return;
        }
        if (last_frame_end_us > sent_at_us) {
            open_us = last_frame_end_us;  // the frame landed: an OK pressed from now on acts on it
            awaiting = false;
        } else if (now_us - sent_at_us > kOkNoFrameUs) {
            open_us = sent_at_us;
            awaiting = false;
        }
    }

    // Whether an OK whose press began at `since_us` may act.
    constexpr bool Admits(int64_t since_us) const { return !awaiting && since_us >= open_us; }
};

// OK pressed twice (FOLLOUP_UI_PORT §19, slice 8): the earlier firmware's double click of POWER_OK, whose `button_service` window was
// `kShortPressMs`, 180 ms. A second press that begins within that long of the first's release, and is itself let go inside it, is a
// double press; a press with none after it for that long is a single one. As the earlier firmware's `iot_button` told them, a single
// press acts only once the window has run out — the first OK of a pair presses nothing — so while a double press means something (`live`,
// the registering feature's answer) every OK waits the window out; with none it acts at its release, at once. Pure and constexpr, so
// tests/host checks it on the computer; input.cpp's keypad read is its one caller.
inline constexpr int64_t kOkDoublePressUs = 180 * 1000;

// Whether an OK press beginning at `down_us` is the second of a pair: a short OK came up at `last_up_us` (-1 for none), no longer ago than the window. The watcher asks it at the
// press, so the second OK's tick can give way to the lock or unlock sound (DESIGN → Motion → Sound), as `sound.at-end` answers a step's.
constexpr bool OkSecondOfPair(int64_t last_up_us, int64_t down_us)
{
    return last_up_us >= 0 && down_us - last_up_us <= kOkDoublePressUs;
}

// Who ticks at an OK press, for the watcher's (and the bench's) presses. Every press ticks at its press, except the second of a pair: that tick is held back, since the lock or
// unlock sound answers it (DESIGN → Motion → Sound) — until it is known not to be a pair, when the press has been held as long as the window and `Due` gives the tick late.
// The window opens only where the keypad's own (`OkDoublePress`) opens one: after a short OK, released while a double press means something, that was no chord's OK and no
// second of a pair. An OK that answered a dialog or a sheet, came where no double press is live, was the power chord's (it begins while UP is held) or ended a pair opens
// none, so the next quick OK ticks at its press: on the keypad's side it is a first press, which acts alone.
struct OkPairTick {
    int64_t last_up_us = -1;     // when a short OK came up and opened the window, or -1
    int64_t owed_since_us = -1;  // when the press whose tick is held back began, still down, or -1
    bool chord = false;          // the press now down began while UP was held

    // An OK press begins at `now_us`: true when it ticks now. `live`: a double press means something now; `chord_now`: UP is held.
    constexpr bool Down(int64_t now_us, bool live, bool chord_now)
    {
        const bool second = live && !chord_now && OkSecondOfPair(last_up_us, now_us);
        last_up_us = -1;
        owed_since_us = second ? now_us : -1;
        chord = chord_now;
        return !second;
    }

    // The OK came up at `now_us`, its press begun at `since_us`; `live`: a double press means something now. A short one opens the window when `live`, it was no chord's OK and
    // no second; one that was the second ends the pair. True when its held-back tick is still owed: the press ran as long as the window before a poll noticed.
    constexpr bool Up(int64_t since_us, int64_t now_us, bool live)
    {
        const bool was_second = owed_since_us >= 0;
        const bool short_press = now_us - since_us < kOkDoublePressUs;
        owed_since_us = -1;
        last_up_us = live && !chord && !was_second && short_press ? now_us : -1;
        chord = false;
        return was_second && !short_press;
    }

    // Each poll while OK is held: true once when the held-back tick is due, the press having outlasted the window — it is no pair.
    constexpr bool Due(int64_t now_us)
    {
        if (owed_since_us < 0 || now_us - owed_since_us < kOkDoublePressUs) {
            return false;
        }
        owed_since_us = -1;
        return true;
    }
};

struct OkDoublePress {
    int64_t first_up_us = -1;  // when the OK that waits for a second came up, or -1 when none waits
    int64_t second_since_us = -1;  // when a press began inside that window, still down, or -1
    int64_t first_since_us = -1;   // when the waiting OK's press began
    int64_t acts_since_us = -1;    // when the press of the OK that acts now began (DropStalePresses judges by it)

    constexpr bool Waiting() const { return first_up_us >= 0; }

    // What an OK that came up is, once told (`Up`).
    enum class Take : uint8_t {
        kWait,        // it waits for a second: nothing acts yet
        kPress,       // it acts now, as a press: nothing waits
        kDouble,      // it was the second of a double press: the lock toggles, and neither press acts
        kPressFirst,  // the OK that waited acts now, a press that came too late to be its second; this one waits in its place
    };

    // An OK press begins (`since_us`): a second one when a first waits and it began inside the window.
    constexpr void Down(int64_t since_us)
    {
        if (Waiting() && since_us - first_up_us <= kOkDoublePressUs) {
            second_since_us = since_us;
        }
    }

    // An OK that is no hold comes up at `at_us`, its press begun at `since_us`; `live` says whether a double press means anything now.
    constexpr Take Up(int64_t since_us, int64_t at_us, bool live)
    {
        const bool second = Waiting() && second_since_us == since_us;
        second_since_us = -1;
        if (!live) {
            *this = {};
            acts_since_us = since_us;
            return Take::kPress;
        }
        if (second && at_us - since_us < kOkDoublePressUs) {
            *this = {};
            return Take::kDouble;
        }
        const bool first_waits = Waiting();  // a second held as long as the window, or begun after it: not a second
        acts_since_us = first_since_us;
        first_up_us = at_us;
        first_since_us = since_us;
        return first_waits ? Take::kPressFirst : Take::kWait;
    }

    // The waiting OK presses now: another key came before its window ran out.
    constexpr void Flush()
    {
        const int64_t since = first_since_us;
        *this = {};
        acts_since_us = since;
    }

    // An OK came up as the end of a hold or the chord's, or was dropped by the OK gate: no press waits on it as a second.
    constexpr void Dropped(int64_t since_us)
    {
        if (second_since_us == since_us) {
            second_since_us = -1;
        }
    }

    // On a read with no event waiting, at `now_us`: true when the OK that waited has run its window out with no second begun, or one begun
    // is held as long as the window — a single press, which acts now. Nothing waits after it.
    constexpr bool Expired(int64_t now_us)
    {
        if (!Waiting()) {
            return false;
        }
        const int64_t from = second_since_us >= 0 ? second_since_us : first_up_us;
        if (now_us - from < kOkDoublePressUs) {
            return false;
        }
        Flush();
        return true;
    }
};

// One button's or the touch panel's presses while input may be held (HoldInput): a press that begins while `held` is
// dropped, and so is everything after it up to its release; a press that began before the hold passes to its end. The
// watcher asks it at each change: `Begins` at a press, `Continues` at a touch's move, `Ends` at a release.
struct PressDrop {
    bool dropping = false;

    // Whether the press that begins now passes.
    constexpr bool Begins(bool held)
    {
        dropping = held;
        return !dropping;
    }
    constexpr bool Continues() const { return !dropping; }
    // Whether the release passes; the next press is judged afresh.
    constexpr bool Ends()
    {
        const bool passes = !dropping;
        dropping = false;
        return passes;
    }
};

// The one control input held still lets through (lvgl_display::HoldInput), as the screen holding it tells it: where a
// finger finds it, and whether the focus ring shows on it. Settings' Stop, while Scan files runs, is the one such
// control (DESIGN → Focus and input). One with no area lets nothing through.
struct HeldControl {
    int32_t x1 = 0, y1 = 0, x2 = -1, y2 = -1;  // screen px, inclusive: where a finger finds it
    bool ringed = false;

    constexpr bool Empty() const { return x2 < x1 || y2 < y1; }
    constexpr bool TakesTouch(int32_t x, int32_t y) const { return x >= x1 && x <= x2 && y >= y1 && y <= y2; }
    // With no ring UP, DOWN and OK pass, for the router's first press, which shows the ring and presses nothing. With
    // it OK alone passes, and presses. OK with UP down is the power chord, which never passes.
    constexpr bool TakesKey(Key key, bool up_down) const
    {
        return !Empty() && !(key == Key::kOk && up_down) && (!ringed || key == Key::kOk);
    }
};

// Whether input is held, and the control it lets through: asked of each press as it begins.
struct InputHold {
    bool held = false;
    HeldControl through = {};

    constexpr bool DropsTouch(int32_t x, int32_t y) const { return held && !through.TakesTouch(x, y); }
    // An UP or DOWN that passes is taken to ring the control, so a quick second one is dropped before LVGL has shown
    // the ring. OK is not: held, it presses nothing and rings nothing, and UP and DOWN must still reach the router.
    // The screen's next word on the ring stands over this.
    constexpr bool DropsKey(Key key, bool up_down)
    {
        if (!held) {
            return false;
        }
        if (!through.TakesKey(key, up_down)) {
            return true;
        }
        through.ringed = through.ringed || key != Key::kOk;
        return false;
    }
};

// The power chord: OK pressed while UP is held, in the order the watcher saw them (FOLLOUP_UI_PORT §19). The keypad read
// gives it every press and release, before anything else sees them. The OK it took is spent: that press neither presses
// nor holds, and its release does nothing, so the dialog the chord opens is not answered by the chord's own OK. UP alone, OK
// alone, and OK pressed first with UP after are no chord.
struct UpOkChord {
    bool up_down = false;
    int64_t spent_since_us = -1;  // the OK press the chord took, named by when it began

    // One press or release; true when it completes the chord.
    constexpr bool Take(Key key, bool pressed, int64_t since_us)
    {
        if (key == Key::kUp) {
            up_down = pressed;
            return false;
        }
        if (key != Key::kOk || !pressed || !up_down) {
            return false;
        }
        spent_since_us = since_us;
        return true;
    }
    // Whether the OK press that began at `since_us` was the chord's.
    constexpr bool Spent(int64_t since_us) const { return since_us == spent_since_us; }
};

}  // namespace lvgl_display
