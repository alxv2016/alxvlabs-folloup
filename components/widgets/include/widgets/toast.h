// The Toast: news a screen gets, as a white card that floats over the page without taking it over — an outline, a light offset, a mark and its words —
// standing just above the screen's lowest controls (DESIGN → Components → The kit → Toast; Elevation & Depth, level 1). A wait says a thing is
// happening and stays until its outcome replaces it; an outcome — done, or an error — stays until the next press or touch, which does its own job as well,
// but a press on the control that raised it, or until the screen changes. Nothing times out. It is no stop and takes no focus, and it covers what is under it — content and controls —
// until its outcome or the next press (DESIGN → Exceptions → The toast covers what is under it).
//
// A finger that lands on the card itself only takes an outcome away, as a button's press does: nothing under it is pressed or swiped. A wait's
// card stays, and the finger still reaches nothing under it (DESIGN → Components → The kit → Toast).
//
// A focused control the toast stands over is not focused while it stands: the toast takes its ring off as it comes, and the same control has it
// back when the toast goes. The group goes on naming it, so the place is kept. A button's press takes an outcome down, shows that ring and
// presses nothing, on the raiser too; a finger on the raiser still leaves the toast up. A wait stays through a press, which rings over it.
//
// It is the kit's news for FolloUp's screens; the status line (widgets/status_line.h) is the flat band a screen reserves under its title, and a screen
// that gets news uses one or the other, never both.

#pragma once

#include <cstdint>

#include "lvgl.h"
#include "widgets/toast_rules.h"

namespace widgets {

// Shows `words` as a toast of `kind` on `screen`, its foot `lg` above `lowest_top`, the top of the screen's lowest controls (the button on Summary, the
// footer's tiles on Home), `md` in from the glass's sides, replacing the toast showing. The mark follows the kind: the info mark for a wait and for an info,
// the task mark for a done, the warning for an error. The words wrap to three lines at most for any approved string, and the toast grows to hold them, never cut (a
// fourth line gets its room and the log says so); it is 64 px high on one line, 96 on two and 128 on three. Done and info sound `sound.success` and an error
// `sound.error` as the words are drawn; a wait is silent. The same kind and words again redraw nothing and sound again. The words are copied.
//
// `raised_by` is the control whose press raised it, when one did (Summarize's cause toast): a button pressed on it while it has the focus and the
// toast does not stand over it, or a finger landing on what shows of it, leaves the toast standing, since its own job says the same news again, which draws nothing; and the focus moving off it takes the toast
// away at once. A screen whose raiser's press now does a different job clears the toast itself (ClearToast). `tap_target` is what a finger presses to press `raised_by` when that is more than the control the keys stop on — a toggle's whole row;
// nullptr: `raised_by` itself. `raised_by` nullptr: any press takes an outcome away. Under the LVGL lock.
void ShowToast(lv_obj_t *screen, ToastKind kind, const char *words, int32_t lowest_top, lv_obj_t *raised_by = nullptr,
               lv_obj_t *tap_target = nullptr);
// `gone` is called after a press, or the focus leaving the control that raised it, takes an outcome away, so a screen can show again what that outcome
// replaced (Vibe check's wait). It is not called when a screen replaces or clears a toast itself. nullptr: none.
void SetToastGone(void (*gone)());
// A screen's own way to let go of `gone`: clears the callback only while it is still `gone`. The router deletes a retired screen late, after the next screen has set
// its own, and that late delete must not take the new screen's callback away.
void ClearToastGone(void (*gone)());
// Takes the toast away, drawn in one partial refresh; a screen calls it when it changes what a toast was about. Nothing when none is up.
void ClearToast();
bool ToastShowing();
// A wait stands: the toast showing says a thing is happening. A hold of OK clears an outcome and leaves a wait, which is a disabled control's reason.
bool ToastWaiting();

// The parts of the toast that is up, for a test and for the screen audit's measures: nullptrs when none is.
struct ToastParts {
    lv_obj_t *box = nullptr;
    lv_obj_t *mark = nullptr;
    lv_obj_t *words = nullptr;
};
ToastParts ToastNow();
// Whether the toast holds `control`'s ring: it took it off as it came to stand over it, and gives it back as it goes, the buttons being the input.
// A screen that moved the focus to `control` to wait counts it as ringed still.
bool ToastHoldsRing(const lv_obj_t *control);
// How many times a toast's box has been built, for a test to count redraws: the same news again, or a press on the raiser, builds none.
int ToastDraws();
// How many lines the words would take at the toast's width, not clamped to the three: a caller asks before it shows words of its own.
int ToastLinesFor(const char *words);

}  // namespace widgets
