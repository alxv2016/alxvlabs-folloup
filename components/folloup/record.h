// Record: holding OK records over any screen, and its release saves (FOLLOUP_UI_PORT §14). It is an overlay with no route and no object of its own but the
// footer's mic tile, the "Save recording as" sheet and the kit's Toast, all over the screen on top. The earlier firmware's `recording_session_service` and its
// `HandlePowerPressUp` are the logic, ported behind the model's `Record()` (model.h, LiveRecord).
//
// A hold of OK reaches it through `lvgl_display::SetOkHoldHandlers`, registered at `app_hooks::Phase::kReady`: the hold's start begins a recording, its release ends it.

#pragma once

#include "language/text.h"
#include "model.h"
#include "widgets/toast.h"

namespace folloup::record {

// Registers the hold's handlers with `app_hooks` (called from `folloup::Install`).
void Install();

// The hold began and ended, as the keys tell them; each is deferred to LVGL's next pass (`lv_async_call`), since it builds and deletes objects. The cases in which a hold does nothing
// are DESIGN → Focus and input's. Under the lock.
void OnHoldBegan();
void OnHoldEnded();

// The same two steps at once, under the lock: what the deferred calls run, and what a test and the bench call. Begin refuses with the error cue while a clip is being written or a
// transcription runs, and silently while a format runs (Formatting); End opens the sheet, and a clip that has no sheet to be answered on is thrown away, told "Recording discarded".
void Begin();
void End();

// A hands-free recording (FOLLOUP_UI_PORT §20): "Hey Sticky" was heard, so a recording begins as a hold's does, and ends after a pause once speech was
// heard (record_rules::Pause), after the lead-in with no speech, on any press or touch, or at the cap; a press that ends one at once throws the clip away,
// told "Recording discarded". Its save sheet saves the clip as a Note by itself `motion.save-dwell` after the sheet's frame has ended on the glass, or
// after the last press or touch (DESIGN → Exceptions → The hands-free save sheet saves as Note); a held recording's sheet waits. Under the lock.
void BeginHandsFree();
// From the press gate, on the input task, as a press begins: true while a hands-free recording runs, and the press then ends it at the next pause
// reading and is swallowed whole, so its release never reaches the sheet that opens. Safe from any task.
bool StopOnPress();
// A hands-free recording runs. Safe from any task.
bool HandsFree();
// From the press gate, as a press or a touch begins (a touch's move is none) — on the input task, or the console's for a bench `key` word: while a hands-free recording's save sheet waits,
// the press starts its `motion.save-dwell` again and goes on to do its own job; true while that sheet closes itself, from the end of the 5 s until
// the closed sheet's frame has ended on the glass — its refresh-ready come and, under a V1.0's scan preset, its scans done (lvgl_display::RefreshBusy)
// — and the press is then swallowed whole, so it never reaches the screen under the sheet (FOLLOUP_UI_PORT §20). Safe from any task.
bool SheetPress();

// News told on the screen on top, where that screen's news stands: what the lock screen held while it stood
// (FOLLOUP_UI_PORT §19, slice 8), and the threshold toast (archive_news.h). Under the lock.
void TellHeld(widgets::ToastKind kind, const char *words);
void TellHeld(widgets::ToastKind kind, const language::Text &words);

// Shows the state the model is in over the screen on top, as the live model leaves it: the mic's tile while recording, the sheet while choosing, the wait while saving or
// transcribing; and nothing at rest. Under the lock.
void Apply();

// The write lands, as the logic will tell it: the save (the recording stands in its deck, or the write failed), and the saved recording's transcription. Each shows what changed on
// the screen on top and tells it as the Toast. False when none was under way. Under the lock.
bool LandSave(bool succeeded);
bool LandTranscription(bool succeeded, TranscribeFailure failure);

}  // namespace folloup::record
