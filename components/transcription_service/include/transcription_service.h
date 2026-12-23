// The transcription service: the earlier firmware's transcription_service, ported with its names kept
// (FOLLOUP_UI_PORT §19, slice 5 part 2). One transcription at a time, on a task of its own: BeginTranscription hands it
// a clip, gemini_service::Transcribe uploads it and asks for the words, and the outcome is told to the handler.
//
// Every call is safe from any task. The handler runs on the task that changed the state — the caller's for a start or
// a refusal, the transcription's own for the outcome — with no lock of the service held: hand any drawing to LVGL's
// task.

#pragma once

#include <cstdint>
#include <string>

#include "esp_err.h"
#include "recording_service.h"

namespace transcription_service {

struct Snapshot {
    bool initialized = false;
    bool provider_ready = false;     // Gemini is ready (gemini_service's `runtime.ready`)
    bool request_in_flight = false;  // a transcription runs: one at a time
    int last_http_status = 0;
    std::string last_status_message;
    std::string last_error_code;     // Google's status (`RESOURCE_EXHAUSTED` at its limit) or the step's own error
    std::string last_error_message;
    std::string last_transcript;     // the last success's words, "" after a failure
};

struct Event {
    Snapshot snapshot = {};
};

using EventHandler = void (*)(const Event &event, void *context);

esp_err_t Init();
void SetEventHandler(EventHandler handler, void *context);
Snapshot GetSnapshot();
// The snapshot's request_in_flight alone, with no copy: cheap enough for every press on LVGL's task.
bool RequestInFlight();
// Starts the clip's transcription on its own task; false, with the reason told, while one runs, while Gemini is not
// ready, for an empty clip, or when the task cannot start.
bool BeginTranscription(recording_service::RecordedClipPtr clip);

}  // namespace transcription_service
