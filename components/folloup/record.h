// Record: holding OK records over any screen, and its release saves (FOLLOUP_UI_PORT §14). It is an overlay with no route and no object of its own but the
// footer's mic tile, the "Save recording as" sheet and the kit's Toast, all over the screen on top. The earlier firmware's `recording_session_service` and its
// `HandlePowerPressUp` are the logic, kept; the model (`Record()` in mock_model.h) stands in for it until it is ported.
//
// A hold of OK reaches it through `lvgl_display::SetOkHoldHandlers`, registered at `app_hooks::Phase::kReady`: the hold's start begins a recording, its release ends it.

#pragma once

#include "mock_model.h"

namespace folloup::record {

// Registers the hold's handlers with `app_hooks` (called from `folloup::Install`).
void Install();

// The hold began and ended, as the keys tell them; each is deferred to LVGL's next pass (`lv_async_call`), since it builds and deletes objects. The cases in which a hold does nothing
// are DESIGN → Focus and input's. Under the lock.
void OnHoldBegan();
void OnHoldEnded();

// The same two steps at once, under the lock: what the deferred calls run, and what a test and the bench call. Begin refuses with the error cue while a clip is being written or a
// transcription runs; End opens the sheet, and a clip that has no sheet to be answered on is thrown away, told "Recording discarded".
void Begin();
void End();

// Shows the state the model is in over the screen on top, as a variant leaves it: the mic's tile while recording, the sheet while choosing, the wait while saving or
// transcribing; and nothing at rest. Under the lock.
void Apply();

// The write lands, as the logic will tell it: the save (the recording stands in its deck, or the write failed), and the saved recording's transcription. Each shows what changed on
// the screen on top and tells it as the Toast. False when none was under way. Under the lock.
bool LandSave(bool succeeded);
bool LandTranscription(bool succeeded, TranscribeFailure failure);

}  // namespace folloup::record
