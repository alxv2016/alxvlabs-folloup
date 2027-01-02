// The Toast: news a screen gets, as a white card that floats over the page without taking it over — an outline, a light offset, a mark and its words —
// standing just above the screen's lowest controls (DESIGN → Components → The kit → Toast; Elevation & Depth, level 1). A wait says a thing is
// happening and stays until its outcome replaces it; an outcome — done, info or error — leaves by itself
// `motion.toast-dwell` (5 s) after it shows, and sooner at the next press or touch, which does its own job as well,
// but a press on the control that raised it, which starts the 5 s again; or when the screen changes. It is no stop and
// takes no focus, and it covers what is under it — content and controls — until it leaves (DESIGN → Exceptions → The
// toast covers what is under it, The toast's outcome leaves by itself).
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
// An outcome is timed from this call, and from each call with the same news again; its timer is LVGL's, on LVGL's task. No time runs while OK's key is
// down, whose press comes at its release: the key-up starts a whole 5 s, and the release's press does what any press does. The key's state is the
// router's, kept from boot (router::OkKeyIsDown), so the first toast told under a held OK waits for the key-up too.
//
// `raised_by` is the control whose press raised it, when one did (Summarize's cause toast): a button pressed on it while it has the focus and the
// toast does not stand over it, or a finger landing on what shows of it, leaves the toast standing, since its own job says the same news again, which draws nothing; and the focus moving off it takes the toast
// away at once. A screen whose raiser's press now does a different job clears the toast itself (ClearToast). `tap_target` is what a finger presses to press `raised_by` when that is more than the control the keys stop on — a toggle's whole row;
// nullptr: `raised_by` itself. `raised_by` nullptr: any press takes an outcome away. Under the LVGL lock.
//
// `sound_delay_ms` holds this call's sound back that long, the toast still drawn at once: for news told in the same
// pass as a sound it must not cut, since the buzzer's player plays one sound and a new one cuts it (FEEDBACK §10:
// Record's stop sound). 0, the default: the sound now. The wait is an lv_timer on LVGL's task: a refresh that holds the
// task makes it longer, and it can be up to one LVGL tick early, which the caller's margin covers. One sound waits at
// most: the next call's sound takes its place, and the toast's going by any way — a newer toast, a press, ClearToast,
// its dwell, its screen's deletion — drops it, so news already gone never sounds late.
//
// `sound` names this call's sound in place of the kind's (`sound.complete` for a Mark complete's done); kNone, the default: the kind's.
void ShowToast(lv_obj_t *screen, ToastKind kind, const char *words, int32_t lowest_top, lv_obj_t *raised_by = nullptr,
               lv_obj_t *tap_target = nullptr, uint32_t sound_delay_ms = 0, ToastSound sound = ToastSound::kNone);
// `gone` is called after a press, the focus leaving the control that raised it, or the end of its dwell takes an
// outcome away, so a screen can show again what that outcome replaced (Vibe check's wait). It is not called when a
// screen replaces or clears a toast itself. nullptr: none.
void SetToastGone(void (*gone)());
// A screen's own way to let go of `gone`: clears the callback only while it is still `gone`. The router deletes a retired screen late, after the next screen has set
// its own, and that late delete must not take the new screen's callback away.
void ClearToastGone(void (*gone)());
// Takes the toast away, drawn in one partial refresh; a screen calls it when it changes what a toast was about. Nothing when none is up.
void ClearToast();
bool ToastShowing();
// The toast up says `words`, as they were given to ShowToast: its label may hold the line breaks of wrap.h, so compare
// here, never the label's text.
bool ToastSays(const char *words);
// A wait stands: the toast showing says a thing is happening. A hold of OK clears an outcome and leaves a wait, which is a disabled control's reason.
bool ToastWaiting();
// An outcome stands and its dwell is running, or waits for the wake's frame or for OK's key to come up (no dwell runs while it is down, since OK's
// press comes at its release): it has yet to leave by itself. Auto-sleep holds the panel's sleep off while it does, so the toast has left before the
// glass is held (DESIGN → Focus and input).
bool ToastTimed();
// While `held` — the panel asleep and the glass held, where a toast that lands is not yet shown — no dwell runs. Released, none runs until the next
// refresh LVGL runs has ended — the release's full refresh, the whole screen on the glass — and then an outcome standing gets its whole 5 s. It waits
// for LVGL's refresh-ready, not lvgl_display::AfterNextFrame, whose one slot auto-sleep, Record's save, Format SD and Shut down share. Under the
// LVGL lock.
void HoldToastDwell(bool held);
// An outcome stands while the dwell is held: it landed on the held glass, and nobody has seen it yet. Auto-sleep's press gate swallows the press that
// wakes the panel then, so the press only wakes and the toast keeps its whole 5 s from the wake's frame (DESIGN → Components → The kit → Toast). A wait
// is never unseen. Safe from any task: it reads an atomic the toast writes on LVGL's task.
bool ToastUnseen();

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
