// Hands-free: "Hey Sticky" starts a recording (FOLLOUP_UI_PORT §20). LVGL's task owns the trigger: a timer asks the
// wake word's listener to listen only while the phrase can be answered at the glass — awake, Mic and Wake word on, no
// overlay, no lock screen, no recording or its sheet, a card in, no format running — and to stop otherwise, and the phrase heard begins
// Record's hands-free recording (record::BeginHandsFree), which a clip being written or a transcription running refuses
// with the error sound, as it refuses a hold. The conditions are hands_free_rules.h's.

#pragma once

namespace folloup::hands_free {

// Registers a `app_hooks::Phase::kReady` step that starts the timer (called from `folloup::Install`).
void Install();

// One look at the conditions and the listener, as the timer runs it: under the lock, on LVGL's task.
void Poll();

// Stops the listener and returns once it has let the microphone go, a stop the poll sent still in flight included: a recording about to
// start calls it, since the listener holds microphone_service's one claim. The next look, within 200 ms, asks again.
// LVGL's task.
void ReleaseMic();

}  // namespace folloup::hands_free
