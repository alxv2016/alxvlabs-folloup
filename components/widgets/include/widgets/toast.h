// The Toast: news a screen gets, as a white card that floats over the page without taking it over — an outline, a light offset, a mark and its words —
// standing just above the screen's lowest controls (DESIGN → Components → The kit → Toast; Elevation & Depth, level 1). A wait says a thing is
// happening and stays until its outcome replaces it; an outcome — done, or an error — stays until the next press or touch, which does its own job as well,
// or until the screen changes. Nothing times out. It is no stop, takes no focus and no press, and it covers what is under it — content and controls —
// until its outcome or the next press (DESIGN → Exceptions → The toast covers what is under it).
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
// `raised_by` is the control whose press raised it, when one did (Summarize's cause toast): a button pressed on it while it has the focus leaves the toast
// standing, since its own job says the same news again, which draws nothing; and the focus moving off it takes the toast away at once. nullptr: any press
// takes an outcome away. Under the LVGL lock.
void ShowToast(lv_obj_t *screen, ToastKind kind, const char *words, int32_t lowest_top, lv_obj_t *raised_by = nullptr);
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
// How many times a toast's box has been built, for a test to count redraws: the same news again, or a press on the raiser, builds none.
int ToastDraws();
// How many lines the words would take at the toast's width, not clamped to the three: a caller asks before it shows words of its own.
int ToastLinesFor(const char *words);

}  // namespace widgets
