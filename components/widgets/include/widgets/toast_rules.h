// The Toast's rules, with no LVGL in them so the computer tests them alone (tests/host/toast_rules_test.cpp): what a toast is made of and how tall it
// stands, which kind sounds and which kind leaves on a press, and the one thing that is up — its state, as a status line's is (router/status_rules.h).
// DESIGN → Components → The kit → Toast.

#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>

#include "design_tokens.h"

namespace widgets {

// A wait says a thing is happening; a done, an info and an error say how it ended: a done that it worked, an info that it was done as asked (a network
// left or forgotten, a recording discarded), an error that it failed. The mark follows the kind, the sound too: a wait and an info draw the info
// mark, a done the task mark and an error the warning (DESIGN → Exceptions → The toast's marks).
enum class ToastKind : uint8_t { kWait, kDone, kError, kInfo };

// The sound a kind is set with, as its words are drawn: `sound.success` once a thing has succeeded and for an info (the person: "Info icon, success
// sound", 2026-12-25), `sound.error` when it failed, and none for a wait (DESIGN → Motion → Sound: never for a request merely sent). A caller may name
// another for its own news: `sound.complete` for a done that is a Mark complete.
enum class ToastSound : uint8_t { kNone, kSuccess, kError, kComplete };
constexpr ToastSound ToastSoundOf(ToastKind kind)
{
    return kind == ToastKind::kDone || kind == ToastKind::kInfo ? ToastSound::kSuccess
           : kind == ToastKind::kError                           ? ToastSound::kError
                                                                 : ToastSound::kNone;
}

// Whether the next press or touch takes it away: an outcome does, and the press does its own job as well; a wait stays until its outcome replaces it.
constexpr bool ToastLeavesOnPress(ToastKind kind)
{
    return kind != ToastKind::kWait;
}

// How long it stands before it leaves by itself, `motion.toast-dwell`; 0 for a wait, which only its outcome replaces
// (DESIGN → Components → The kit → Toast).
constexpr uint32_t ToastDwellMs(ToastKind kind)
{
    return kind != ToastKind::kWait ? design_tokens::kMotionToastDwellDelayMs : 0;
}

// The words wrap to three lines, and the box grows to hold them (FOLLOUP_UI_PORT §5): nothing is cut with dots. A fourth line, which no approved string
// takes, still gets its room, and the log says the toast went past the three it is drawn for.
inline constexpr int kToastMaxLines = 3;

// Its box, in px, from DESIGN's tokens: `md` of room all round (the `stroke.strong` outline inside it), a 32 px mark (`xl`) `step-gap` before the words,
// which wrap in what is left of the width (the person's A, 2026-12-25: 12 px, from 8). 64 high on one line, 96 on two and 128 on three at `caption`'s
// 32 px line.
inline constexpr int32_t kToastPad = design_tokens::kSpacingMd;
inline constexpr int32_t kToastMark = design_tokens::kSpacingXl;
inline constexpr int32_t kToastGap = design_tokens::kSpacingStepGap;
// How far its foot stands above the screen's lowest controls: `lg`, so its offset (6 px and a 2 px keyline) ends 8 px short of their rings (8 px out).
inline constexpr int32_t kToastAbove = design_tokens::kSpacingLg;

constexpr int32_t ToastWidth(int32_t glass_width)
{
    return glass_width - 2 * design_tokens::kSpacingMd;
}
constexpr int32_t ToastWordsWidth(int32_t toast_width)
{
    return toast_width - 2 * kToastPad - kToastMark - kToastGap;
}
constexpr int32_t ToastHeight(int lines, int32_t line_px)
{
    return 2 * kToastPad + std::max(kToastMark, lines * line_px);
}

// What a step of the state asks the widget to do, in this order: the sound, then the drawing.
enum class ToastDraw : uint8_t { kNothing, kShow, kRemove };
struct ToastStep {
    ToastDraw draw = ToastDraw::kNothing;
    ToastSound sound = ToastSound::kNone;
};

// The one toast that is up. Pure: the widget draws what a step says.
class ToastState {
public:
    // `kind` and `words` are shown. The newest replaces the one showing (a wait's outcome stands in the wait's place); the same kind and words again
    // draw nothing but still sound their kind, so a press hears its outcome. No words, nothing. `named` is this call's sound in place of the kind's;
    // kNone: the kind's.
    ToastStep Show(ToastKind kind, const char *words, ToastSound named = ToastSound::kNone)
    {
        if (words == nullptr || words[0] == '\0') {
            return {};
        }
        ToastStep step{};
        step.sound = named != ToastSound::kNone ? named : ToastSoundOf(kind);
        if (showing_ && kind == kind_ && words_ == words) {
            return step;
        }
        showing_ = true;
        kind_ = kind;
        words_ = words;
        step.draw = ToastDraw::kShow;
        return step;
    }
    // A button went down or a finger landed: an outcome goes, a wait stays. `on_raiser` is a press on the control that raised the toast — a button
    // while it has the focus, or a finger on it: its own job says the same news again, or moves the focus off it (which retracts the toast
    // then), so the toast stands and is neither taken away nor drawn again — no refresh, no blink.
    ToastStep Press(bool on_raiser = false)
    {
        if (showing_ && ToastLeavesOnPress(kind_) && !on_raiser) {
            return Retract();
        }
        return {};
    }
    // The caller takes it away, or its screen changed: gone whatever it was.
    ToastStep Retract()
    {
        if (!showing_) {
            return {};
        }
        Gone();
        return {ToastDraw::kRemove, ToastSound::kNone};
    }
    // Its box went with the screen it stood on: nothing to draw.
    void Gone()
    {
        showing_ = false;
        words_.clear();
    }
    bool Showing() const { return showing_; }
    ToastKind Kind() const { return kind_; }
    const std::string &Words() const { return words_; }

private:
    bool showing_ = false;
    ToastKind kind_ = ToastKind::kWait;
    std::string words_;
};

}  // namespace widgets
