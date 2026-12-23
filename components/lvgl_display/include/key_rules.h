// The buttons' rules that need no hardware: when a held UP or DOWN steps again, when a held OK is a hold, which presses
// nothing — it begins a recording and its release ends it (FOLLOUP_UI_PORT §14) — and when an OK is a second one, pressed before
// the last OK's frame was drawn, and dropped; and which presses a hold on input drops. Pure and constexpr, as glass_rules.h
// is, so tests/host checks them on the computer with no board (DESIGN → Focus and input; DESIGN → Motion → Press;
// STICKY_DESIGN_TOKENS §5). input.cpp's keypad read is their one caller.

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
