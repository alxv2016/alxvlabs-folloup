// The recording session, ported from the earlier firmware's with its names and logic kept (FOLLOUP_APP §19, The
// recording): a press arms the recorder, the long press starts the clip, the release ends it, the clip is checked
// (ValidateClip: under 500 ms is too short, fewer than three loud windows is no speech), and the chosen tag saves it to
// the archive or Discard throws it away. With Gemini ready the saved clip is transcribed at once, a recording already
// on the card is transcribed by BeginArchivedTranscription, and HandleTranscriptionEvent writes the transcript beside
// it (FOLLOUP_APP §19, Transcribe). Record (components/folloup/record.cpp) drives it through the model.

#ifndef RECORDING_SESSION_SERVICE_H_
#define RECORDING_SESSION_SERVICE_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "esp_err.h"
#include "recording_archive_service.h"
#include "recording_service.h"
#include "transcription_service.h"

namespace recording_session_service {

enum class Phase : uint8_t {
    kIdle = 0,
    kArmed,
    kRecording,
    kAwaitingTagSelection,
    kSaving,
    kTranscribing,
    kComplete,
    kFailed,
};

enum class BlockedReason : uint8_t {
    kNone = 0,
    kLockScreenActive,
    kOverlayVisible,
    kStorageBusy,
    kRecorderUnavailable,
    kTranscriptionInFlight,
};

// What the caller knows of the glass. `transcription_in_flight` is the model's TranscriptionRunning(): its request
// lasts until the outcome is on LVGL's task, a moment past transcription_service's, which the session reads too.
struct Context {
    bool lock_screen_active = false;
    bool overlay_visible = false;
    bool transcription_in_flight = false;
};

struct Snapshot {
    bool initialized = false;
    bool allowed = false;
    BlockedReason blocked_reason = BlockedReason::kNone;
    Phase phase = Phase::kIdle;
    bool has_clip = false;
    bool clip_saved = false;
    bool transcript_saved = false;
    bool request_in_flight = false;
    size_t recorded_samples = 0;
    uint32_t duration_ms = 0;
    uint32_t max_recording_ms = 0;
    uint8_t input_level_percent = 0;
    recording_service::StopReason stop_reason = recording_service::StopReason::kNone;
    std::string last_saved_recording_id = {};
    std::string last_saved_recording_path = {};
    std::string last_saved_transcript_path = {};
    std::string last_transcript = {};
    std::string last_status_message = {};
    std::string last_error_code = {};
    std::string last_error_message = {};
};

struct Event {
    Snapshot snapshot = {};
};

struct TagOption {
    recording_archive_service::RecordingTag tag = recording_archive_service::RecordingTag::kNote;
    std::string_view label_text = {};
    // When true, selecting this option throws the recording away instead of archiving it; the `tag` field is unused.
    bool is_discard = false;
};

// Runs on the task that changed the session — the caller's, or the capture task's when the cap ends a clip — with the
// session's lock held: a handler only copies what it needs.
using EventHandler = void (*)(const Event &event, void *context);

esp_err_t Init();
void SetEventHandler(EventHandler handler, void *context);
Snapshot GetSnapshot();
// Note, Task, Idea, Discard: SubmitTagSelection's indices.
const std::array<TagOption, 4> &TagOptions();

bool HandlePowerPressDown(const Context &context);
bool HandlePowerLongPressStart(const Context &context);
bool HandlePowerPressUp(const Context &context);
// Saves the clip with the tag at `selected_index`, or throws it away for Discard, on the caller's task: the archive's
// write, which follows its index with no rescan. With Gemini ready the saved clip's transcription starts, and the
// phase is Transcribing. False when no clip was waiting on a choice, or the clip was not saved.
bool SubmitTagSelection(int selected_index);
// The recording `recording_id`, already on the card, is read back and transcribed, on the caller's task: the phase is
// Transcribing. False, with nothing started, while a transcription runs; false and Failed when its audio did not load
// ("Couldn't load recording audio") or the transcription refused (its status, code and message).
bool BeginArchivedTranscription(const std::string &recording_id);

void HandleRecordingEvent(const recording_service::Event &event);
// A transcription's event. Its end while Transcribing writes the transcript beside the recording on the card, on the
// caller's task: Complete, "Transcript saved to SD", or "Recording saved without transcription" when no transcript
// came or the card refused it.
void HandleTranscriptionEvent(const transcription_service::Event &event);

const char *PhaseName(Phase phase);

}  // namespace recording_session_service

#endif  // RECORDING_SESSION_SERVICE_H_
