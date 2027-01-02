// The lock screen: OK pressed twice locks the Sticky, and OK pressed twice unlocks it — the earlier firmware's `lock_screen_runtime.cpp` and the double click of
// POWER_OK in `app_shell.cpp`, with `epaper_ui/lock_screen.cpp`'s drawing on the kit (FOLLOUP_UI_PORT §19, slice 8; DESIGN → Focus and input). Locked, the glass
// shows the hour over the minute in `lock-clock`, 160 px figures, the weekday and the date, under Home's right group of the status row on white; UP, DOWN, a single
// OK and a touch do nothing, and a hold of OK records nothing. Unlocking returns to the screen it covered, with a full refresh, as the lock came with one.
//
// It is a full-glass overlay on the router's stack, as the keyboard is: it covers the screen on top with its own screen object, takes the buttons into a group with no
// control in it, and closes onto the screen it opened over, drawn full (`router::CloseOverlay`). A double press means something only where no dialog, sheet, keyboard or
// Sticky stands over the screen — there OK presses at once, as it always did (key_rules.h, OkDoublePress).

#pragma once

#include "design_tokens.h"
#include "language/text.h"
#include "lvgl.h"
#include "widgets/toast.h"

namespace folloup::lock_screen {

// Registers the double press with `app_hooks` (called from `folloup::Install`): at `app_hooks::Phase::kReady` it hands `lvgl_display` the two functions below.
void Install();

// Whether the Sticky is locked: the lock screen stands. Safe from any task (the press gate's, auto-sleep's).
bool Locked();

// `lvgl_display::SetOkDoublePressHandlers`' two: whether a double press means something now — nothing stands over the screen on top but the lock screen itself —
// and the double press itself, deferred to LVGL's next pass (`lv_async_call`), since it builds and deletes objects.
// DoublePressLive is asked on the input task (at an OK's press) as well as on LVGL's (at its release), so it reads atomics only — the lock flag and `router::OverlayCount()` —
// and takes no lock. OnDoublePress runs on LVGL's task and only queues the work.
bool DoublePressLive();
void OnDoublePress();

// What the deferred call runs, and what a test calls: locks when unlocked, unlocks when locked and nothing stands over the lock screen. Under the lock.
void Toggle();
// The two halves. Show builds the lock screen over the screen on top and asks a full refresh; it does nothing while an overlay is open or the Sticky is locked. Hide closes it onto
// the screen it covered, with a full refresh; `sound` plays `sound.unlock` (the double press's), and not when the router's dismissal closed it. Under the lock.
void Show();
void Hide(bool sound);

// The clock, the weekday and the date as the model has them now, on the lock screen when it stands: what the live model's minute tick calls with the bars, so the figures that
// changed are redrawn in that one partial refresh (`motion.clock-tick`). Nothing when the Sticky is unlocked, and nothing redrawn for words that are as they were. Under the lock.
void Apply();

// News told while the lock screen stands is held, not drawn on it: the newest is told once the screen it covered is back (the status line holds its news under an overlay
// likewise). `Covers` is whether `screen` is the lock screen's own; `HoldNews` keeps the news (the newest replaces an older one) and returns nothing. At unlock it is told once the
// unlock sound has played (a one-shot timer on LVGL's task), so the toast's own cue does not cut the sound short — the buzzer keeps the latest request only. Under the lock.
bool Covers(const lv_obj_t *screen);
void HoldNews(widgets::ToastKind kind, const char *words);
void HoldNews(widgets::ToastKind kind, const language::Text &words);  // what it says, worded as it is told (APP_ARCHITECTURE §13)
// Whether the unlock sound still plays: from Hide with its sound until the held news' wait ends, whether or not news is held. Settings' key news and Notes'
// and To-dos' held transcription outcome wait for it as the lock's own news does, so their toast's cue does not replace the sound, and the lock's news, told
// as the wait ends, stands first and holds theirs behind it (FOLLOUP_UI_PORT §19, When the key's held news is told; FOLLOUP_UI_PORT §11). Under the lock.
bool UnlockSounding();

}  // namespace folloup::lock_screen
