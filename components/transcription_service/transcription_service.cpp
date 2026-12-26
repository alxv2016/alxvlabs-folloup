// The transcription service (transcription_service.h): the earlier firmware's, ported with its names, states and
// messages kept (FOLLOUP_UI_PORT §19, slice 5 part 2). What changed from the old's, and why: the handler is told with
// no lock held, as gemini_service's is, so a handler may read the snapshot; the worker's stack room never used is
// logged at each end, as gemini_auth's is; and the key never passes through here — gemini_service::Transcribe copies
// it for its own requests (SECRETS §5).

#include "transcription_service.h"

#include <memory>
#include <mutex>
#include <new>
#include <utility>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "gemini_service.h"

namespace transcription_service {
namespace {

constexpr const char *kTag = "transcribe";
// The old's 8192 bytes: one TLS session at a time, three requests in turn, and the answer's JSON parsed. The room
// never used is logged at each end (FOLLOUP_UI_PORT §19).
constexpr uint32_t kWorkerStackBytes = 8192;
constexpr UBaseType_t kWorkerPriority = 2;  // the old's kPriorityGemini: under LVGL's task and the input watcher

struct TaskContext {
    recording_service::RecordedClipPtr clip;
};

std::mutex s_mutex;
EventHandler s_event_handler = nullptr;
void *s_event_context = nullptr;
bool s_initialized = false;
bool s_request_in_flight = false;
int s_last_http_status = 0;
std::string s_last_status_message;
std::string s_last_error_code;
std::string s_last_error_message;
std::string s_last_transcript;

Snapshot BuildSnapshotLocked()
{
    Snapshot snapshot;
    snapshot.initialized = s_initialized;
    snapshot.provider_ready = gemini_service::GetSnapshot().runtime.ready;
    snapshot.request_in_flight = s_request_in_flight;
    snapshot.last_http_status = s_last_http_status;
    snapshot.last_status_message = s_last_status_message;
    snapshot.last_error_code = s_last_error_code;
    snapshot.last_error_message = s_last_error_message;
    snapshot.last_transcript = s_last_transcript;
    return snapshot;
}

void Notify()
{
    EventHandler handler = nullptr;
    void *context = nullptr;
    Event event;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        handler = s_event_handler;
        context = s_event_context;
        event.snapshot = BuildSnapshotLocked();
    }
    if (handler != nullptr) {
        handler(event, context);
    }
}

// A request that never ran: the old's status, error and message, the transcript cleared.
void RefuseLocked(const char *status, const char *code, const char *message)
{
    s_last_http_status = 0;
    s_last_status_message = status;
    s_last_error_code = code;
    s_last_error_message = message;
    s_last_transcript.clear();
}

// Runs the (blocking) transcription and publishes the outcome, as the old's worker did.
void WorkerTask(void *raw_context)
{
    std::unique_ptr<TaskContext> context(static_cast<TaskContext *>(raw_context));
    const gemini_service::TranscriptionResult result = gemini_service::Transcribe(*context->clip);
    context.reset();  // the clip's PSRAM goes back before the handler runs
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_request_in_flight = false;
        s_last_http_status = result.http_status;
        if (result.success) {
            s_last_status_message = "Transcript ready";
            s_last_error_code.clear();
            s_last_error_message.clear();
            s_last_transcript = result.transcript;
        } else {
            s_last_status_message = "Transcription failed";
            s_last_error_code = result.error_code;
            s_last_error_message = result.error_message;
            s_last_transcript.clear();
        }
    }
    if (result.success) {
        // Its length only: the words are the person's, and the card keeps them (SECRETS §8 keeps keys out; this keeps
        // the words out too, as the old's line did).
        ESP_LOGI(kTag, "transcript ready: %u characters, http %d, wav %u bytes, clip %u ms, upload %llu ms, total %llu ms",
                 static_cast<unsigned>(result.transcript.size()), result.http_status,
                 static_cast<unsigned>(result.wav_bytes), static_cast<unsigned>(result.clip_duration_ms),
                 static_cast<unsigned long long>(result.upload_elapsed_ms),
                 static_cast<unsigned long long>(result.total_elapsed_ms));
    } else {
        ESP_LOGW(kTag, "transcription failed: http %d %s: %s", result.http_status, result.error_code.c_str(),
                 result.error_message.c_str());
    }
    ESP_LOGI(kTag, "transcription: %u bytes of its stack never used",
             static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
    Notify();
    vTaskDeleteWithCaps(nullptr);
}

// Starts the worker on the context, or returns the failure's code with its message and frees the context. The
// worker's stack is in PSRAM: the key is the context's RAM copy, and the clip is read from PSRAM; it never touches
// flash (APP_ARCHITECTURE §11).
const char *StartWorker(TaskContext *context, const char **message)
{
    if (context == nullptr) {
        *message = "Failed to allocate transcription task context";
        return "task_context_alloc_failed";
    }
    if (xTaskCreateWithCaps(WorkerTask, "transcription", kWorkerStackBytes, context, kWorkerPriority, nullptr,
                            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        delete context;
        *message = "Failed to queue transcription task";
        return "task_start_failed";
    }
    return nullptr;
}

}  // namespace

esp_err_t Init()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    if (s_initialized) {
        return ESP_OK;
    }
    s_initialized = true;
    s_request_in_flight = false;
    s_last_http_status = 0;
    s_last_status_message = gemini_service::GetSnapshot().runtime.ready ? "Gemini ready for transcription"
                                                                        : "Gemini transcription unavailable";
    s_last_error_code.clear();
    s_last_error_message.clear();
    s_last_transcript.clear();
    return ESP_OK;
}

void SetEventHandler(EventHandler handler, void *context)
{
    std::lock_guard<std::mutex> lock(s_mutex);
    s_event_handler = handler;
    s_event_context = context;
}

Snapshot GetSnapshot()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return BuildSnapshotLocked();
}

bool RequestInFlight()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_request_in_flight;
}

bool BeginTranscription(recording_service::RecordedClipPtr clip)
{
    (void)Init();
    const gemini_service::Snapshot gemini = gemini_service::GetSnapshot();
    bool started = false;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (s_request_in_flight) {
            // The old's: the running request's state stays, and only the refusal is told.
            s_last_status_message = "Transcription already running";
            s_last_error_code = "request_in_flight";
            s_last_error_message = "A transcription request is already running";
        } else if (!gemini.runtime.ready) {
            RefuseLocked("Transcription unavailable", gemini.settings.configured ? "provider_not_ready" : "not_configured",
                         gemini.settings.configured ? "Gemini is not ready yet" : "No Gemini API key configured");
        } else if (!clip || clip->empty()) {
            RefuseLocked("Transcription unavailable", "empty_audio", "No recorded audio available");
        } else {
            s_request_in_flight = true;
            s_last_http_status = 0;
            s_last_status_message = "Transcribing recording";
            s_last_error_code.clear();
            s_last_error_message.clear();
            s_last_transcript.clear();
            started = true;
        }
    }
    Notify();
    if (!started) {
        return false;
    }
    const size_t samples = clip->sample_count();
    const char *message = nullptr;
    const char *code = StartWorker(new (std::nothrow) TaskContext{std::move(clip)}, &message);
    if (code != nullptr) {
        {
            std::lock_guard<std::mutex> lock(s_mutex);
            s_request_in_flight = false;
            s_last_status_message = "Transcription unavailable";
            s_last_error_code = code;
            s_last_error_message = message;
        }
        ESP_LOGE(kTag, "the transcription did not start: %s", code);
        Notify();
        return false;
    }
    ESP_LOGI(kTag, "starting a transcription: %u samples", static_cast<unsigned>(samples));
    return true;
}

}  // namespace transcription_service
