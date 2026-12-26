// The capture, ported from the earlier firmware's recording_service.cpp with its names and logic kept
// (FOLLOUP_UI_PORT §19, slice 3): a task reads the microphone while the recorder is armed or recording, keeps the last
// second as a pre-roll, and appends to the clip until Finish, Cancel or the 10 s cap.
//
// What changes from the old: Arm skips Enable when the recorder already holds the microphone, and Finish, Cancel and
// the cap call Disable only when it does, since microphone_service's claim refuses a second Enable and keeps no name
// (STICKY_HARDWARE_SPECS §4.2); the first kMicLevelSettleMs of samples after Arm are dropped, as a level's are. What is
// left out: the mic's preview timer, which lit the old's mic indicator before its long press, and SaveLastClipWav and
// RecordDebugClipToWav — the archive saves a clip, and the bench words `mic record` and `mic dump` read one.

#include <algorithm>
#include <cstring>
#include <mutex>
#include <utility>

#include "board_config.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "microphone_service.h"
#include "recording_service.h"

namespace recording_service {
namespace {

constexpr const char *kTag = "RecordingService";
constexpr uint32_t kPrerollMs = 1000;
constexpr size_t kCaptureChunkSamples = 480;
constexpr size_t kClipChunkSamples = 4096;
constexpr uint32_t kReadTimeoutMs = 100;
// The capture task: its stack holds one 480-sample read, 960 bytes. Its priority is the bench capture's, `mic_record`,
// above the refresh's scan task and under the input watcher, so a refresh never starves the DMA (FOLLOUP_UI_PORT §19).
// The old pinned it to the app core; it is unpinned here, as every task of this firmware is, the archive's worker too.
constexpr uint32_t kCaptureTaskStackBytes = 4096;
constexpr UBaseType_t kCaptureTaskPriority = 4;
constexpr uint32_t kIdlePollMs = 20;

class PcmRingBuffer {
public:
    void Reset(size_t capacity_samples)
    {
        samples_.assign(capacity_samples, 0);
        capacity_ = capacity_samples;
        write_index_ = 0;
        size_ = 0;
    }

    void Clear()
    {
        write_index_ = 0;
        size_ = 0;
    }

    void Push(const int16_t *samples, size_t sample_count)
    {
        if (samples == nullptr || sample_count == 0 || capacity_ == 0) {
            return;
        }
        for (size_t i = 0; i < sample_count; ++i) {
            samples_[write_index_] = samples[i];
            write_index_ = (write_index_ + 1) % capacity_;
            if (size_ < capacity_) {
                ++size_;
            }
        }
    }

    void ForEachOrdered(const std::function<void(const int16_t *, size_t)> &visitor) const
    {
        if (!visitor || size_ == 0 || capacity_ == 0) {
            return;
        }
        const size_t start = (write_index_ + capacity_ - size_) % capacity_;
        const size_t first_count = std::min(size_, capacity_ - start);
        visitor(samples_.data() + start, first_count);
        const size_t remaining = size_ - first_count;
        if (remaining > 0) {
            visitor(samples_.data(), remaining);
        }
    }

private:
    size_t capacity_ = 0;
    size_t write_index_ = 0;
    size_t size_ = 0;
    PsramVector<int16_t> samples_;
};

class ClipBuffer {
public:
    void Clear()
    {
        chunks_.clear();
        sample_count_ = 0;
    }

    size_t Append(const int16_t *samples, size_t sample_count, size_t max_samples)
    {
        if (samples == nullptr || sample_count == 0 || sample_count_ >= max_samples) {
            return 0;
        }
        size_t appended = 0;
        while (appended < sample_count && sample_count_ < max_samples) {
            if (chunks_.empty() || chunks_.back().size() == kClipChunkSamples) {
                chunks_.emplace_back();
                chunks_.back().reserve(kClipChunkSamples);
            }
            auto &chunk = chunks_.back();
            const size_t chunk_space = kClipChunkSamples - chunk.size();
            const size_t total_space = max_samples - sample_count_;
            const size_t to_copy = std::min({sample_count - appended, chunk_space, total_space});
            chunk.insert(chunk.end(), samples + appended, samples + appended + to_copy);
            appended += to_copy;
            sample_count_ += to_copy;
        }
        return appended;
    }

    RecordedClipPtr Finalize(uint32_t sample_rate_hz)
    {
        RecordedClip::ChunkList chunks;
        chunks.reserve(chunks_.size());
        for (auto &chunk : chunks_) {
            chunks.push_back(std::move(chunk));
        }
        const size_t count = sample_count_;
        Clear();
        return std::make_shared<RecordedClip>(sample_rate_hz, count, std::move(chunks));
    }

    size_t sample_count() const { return sample_count_; }

private:
    std::vector<PsramVector<int16_t>> chunks_;
    size_t sample_count_ = 0;
};

std::mutex s_mutex;
EventHandler s_event_handler = nullptr;
void *s_event_context = nullptr;
TaskHandle_t s_capture_task = nullptr;

bool s_initialized = false;
bool s_capture_armed = false;
bool s_recording = false;
bool s_has_clip = false;
bool s_mic_held = false;     // the recorder's Enable answered OK and no Disable has followed
size_t s_settle_left = 0;    // samples still to drop after Arm
uint8_t s_input_level_percent = 0;
StopReason s_stop_reason = StopReason::kNone;
PcmRingBuffer s_preroll_buffer;
ClipBuffer s_clip_buffer;
RecordedClipPtr s_last_clip;

size_t SamplesFor(uint32_t ms)
{
    return static_cast<size_t>((static_cast<uint64_t>(microphone_service::kSampleRateHz) * ms) / 1000U);
}

size_t MaxRecordingSamples() { return SamplesFor(kMaxRecordingMs); }

State ResolveStateLocked()
{
    if (s_recording) {
        return State::kRecording;
    }
    if (s_capture_armed) {
        return State::kArmed;
    }
    if (s_has_clip) {
        return State::kClipReady;
    }
    return State::kIdle;
}

UiState BuildUiStateLocked()
{
    UiState state = {};
    state.initialized = s_initialized;
    state.armed = s_capture_armed;
    state.recording = s_recording;
    state.has_clip = s_has_clip;
    state.recorded_samples = s_clip_buffer.sample_count();
    if (s_has_clip && s_last_clip) {
        state.recorded_samples = s_last_clip->sample_count();
    }
    state.duration_ms =
        static_cast<uint32_t>((static_cast<uint64_t>(state.recorded_samples) * 1000U) / microphone_service::kSampleRateHz);
    state.max_recording_ms = kMaxRecordingMs;
    state.input_level_percent = s_input_level_percent;
    state.stop_reason = s_stop_reason;
    return state;
}

Event BuildEvent()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    Event event = {};
    event.state = ResolveStateLocked();
    event.ui_state = BuildUiStateLocked();
    return event;
}

void Notify()
{
    EventHandler handler = nullptr;
    void *context = nullptr;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        handler = s_event_handler;
        context = s_event_context;
    }
    if (handler != nullptr) {
        handler(BuildEvent(), context);
    }
}

// Lets the microphone go when the recorder holds it, and only then: a Disable from a caller that never took the claim
// would cut whoever holds it now. Takes the flag under the lock; disables outside it.
void ReleaseMicrophone()
{
    bool held = false;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        held = s_mic_held;
        s_mic_held = false;
    }
    if (held) {
        microphone_service::Disable();
    }
}

// One read's samples, under the lock: the settle's are dropped, the rest go to the pre-roll while armed and to the clip
// while recording. True when the clip reached its cap, which ends it here.
bool TakeSamplesLocked(const int16_t *samples, size_t samples_read)
{
    const int16_t *kept = samples;
    size_t kept_count = samples_read;
    if (s_settle_left > 0) {
        const size_t dropped = std::min(s_settle_left, kept_count);
        s_settle_left -= dropped;
        kept += dropped;
        kept_count -= dropped;
    }
    s_input_level_percent = microphone_service::LastInputLevelPercent();

    if (s_capture_armed && kept_count > 0) {
        s_preroll_buffer.Push(kept, kept_count);
    }
    if (!s_recording || kept_count == 0) {
        return false;
    }
    s_clip_buffer.Append(kept, kept_count, MaxRecordingSamples());
    if (s_clip_buffer.sample_count() < MaxRecordingSamples()) {
        return false;
    }
    s_recording = false;
    s_capture_armed = false;
    s_stop_reason = StopReason::kMaxDuration;
    s_last_clip = s_clip_buffer.Finalize(microphone_service::kSampleRateHz);
    s_has_clip = s_last_clip && !s_last_clip->empty();
    return true;
}

void CaptureTask(void *)
{
    int16_t samples[kCaptureChunkSamples] = {};

    while (true) {
        bool should_capture = false;
        {
            std::lock_guard<std::mutex> lock(s_mutex);
            should_capture = s_initialized && s_mic_held && (s_capture_armed || s_recording);
        }
        if (!should_capture) {
            vTaskDelay(pdMS_TO_TICKS(kIdlePollMs));
            continue;
        }

        size_t samples_read = 0;
        const esp_err_t err =
            microphone_service::ReadSamples(samples, kCaptureChunkSamples, &samples_read, kReadTimeoutMs);
        if (err != ESP_OK) {
            if (err != ESP_ERR_TIMEOUT) {
                ESP_LOGW(kTag, "Mic read failed: %s", esp_err_to_name(err));
                vTaskDelay(pdMS_TO_TICKS(kIdlePollMs));  // a channel already off answers at once: no spin
            }
            continue;
        }
        if (samples_read == 0) {
            continue;
        }

        bool reached_max = false;
        {
            std::lock_guard<std::mutex> lock(s_mutex);
            reached_max = TakeSamplesLocked(samples, samples_read);
        }

        if (reached_max) {
            ReleaseMicrophone();
            ESP_LOGI(kTag, "Recording reached its cap: %u ms", static_cast<unsigned>(kMaxRecordingMs));
            Notify();
        }
    }
}

}  // namespace

esp_err_t Init()
{
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (s_initialized) {
            return ESP_OK;
        }
    }

    esp_err_t err = microphone_service::Init();
    if (err != ESP_OK) {
        return err;
    }

    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_preroll_buffer.Reset(SamplesFor(kPrerollMs));
        s_clip_buffer.Clear();
        s_last_clip.reset();
        s_has_clip = false;
        s_capture_armed = false;
        s_recording = false;
        s_stop_reason = StopReason::kNone;
        s_initialized = true;
    }

    if (s_capture_task == nullptr) {
        // Its stack in PSRAM: the I2S driver copies each block from its DMA ring onto it, and it never touches flash
        // (APP_ARCHITECTURE §11).
        const BaseType_t created =
            xTaskCreateWithCaps(CaptureTask, "record_capture", kCaptureTaskStackBytes, nullptr, kCaptureTaskPriority,
                                &s_capture_task, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (created != pdPASS) {
            s_capture_task = nullptr;
            std::lock_guard<std::mutex> lock(s_mutex);
            s_initialized = false;
            return ESP_ERR_NO_MEM;
        }
    }

    ESP_LOGI(kTag, "Recording service initialized: sample_rate=%lu preroll=%lums max=%lums",
             static_cast<unsigned long>(microphone_service::kSampleRateHz), static_cast<unsigned long>(kPrerollMs),
             static_cast<unsigned long>(kMaxRecordingMs));
    Notify();
    return ESP_OK;
}

bool IsInitialized()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_initialized;
}

void SetEventHandler(EventHandler handler, void *context)
{
    std::lock_guard<std::mutex> lock(s_mutex);
    s_event_handler = handler;
    s_event_context = context;
}

UiState GetUiState()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return BuildUiStateLocked();
}

esp_err_t Arm()
{
    esp_err_t err = Init();
    if (err != ESP_OK) {
        return err;
    }

    bool held = false;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        held = s_mic_held;
    }
    if (!held) {
        err = microphone_service::Enable();
        if (err != ESP_OK) {
            return err;  // another holds it: the claim held nothing for us
        }
    }

    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_mic_held = true;
        s_capture_armed = true;
        s_recording = false;
        s_stop_reason = StopReason::kNone;
        s_input_level_percent = 0;
        s_settle_left = SamplesFor(board_config::kMicLevelSettleMs);
        s_preroll_buffer.Clear();
        s_clip_buffer.Clear();
        s_last_clip.reset();
        s_has_clip = false;
    }

    ESP_LOGI(kTag, "Recording armed");
    Notify();
    return ESP_OK;
}

esp_err_t Start(StartMode mode)
{
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (!s_initialized || !s_capture_armed || s_recording) {
            return ESP_ERR_INVALID_STATE;
        }
        s_clip_buffer.Clear();
        if (mode == StartMode::kIncludePreroll) {
            s_preroll_buffer.ForEachOrdered([](const int16_t *samples, size_t sample_count) {
                s_clip_buffer.Append(samples, sample_count, MaxRecordingSamples());
            });
        }
        s_recording = true;
        s_stop_reason = StopReason::kNone;
    }

    ESP_LOGI(kTag, "Recording started: mode=%s", mode == StartMode::kIncludePreroll ? "include_preroll" : "fresh");
    Notify();
    return ESP_OK;
}

esp_err_t Finish()
{
    bool had_recording = false;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (!s_initialized || (!s_capture_armed && !s_recording)) {
            return ESP_ERR_INVALID_STATE;
        }
        had_recording = s_recording;
        s_recording = false;
        s_capture_armed = false;
        s_stop_reason = StopReason::kFinished;
        if (had_recording) {
            s_last_clip = s_clip_buffer.Finalize(microphone_service::kSampleRateHz);
            s_has_clip = s_last_clip && !s_last_clip->empty();
        }
    }

    ReleaseMicrophone();
    ESP_LOGI(kTag, "Recording finished: had_recording=%d", had_recording ? 1 : 0);
    Notify();
    return ESP_OK;
}

esp_err_t Cancel()
{
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (!s_initialized) {
            return ESP_ERR_INVALID_STATE;
        }
        s_capture_armed = false;
        s_recording = false;
        s_stop_reason = StopReason::kCanceled;
        s_preroll_buffer.Clear();
        s_clip_buffer.Clear();
        s_last_clip.reset();
        s_has_clip = false;
    }

    ReleaseMicrophone();
    ESP_LOGI(kTag, "Recording canceled");
    Notify();
    return ESP_OK;
}

void DiscardClip()
{
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_last_clip.reset();
        s_has_clip = false;
        if (!s_capture_armed && !s_recording) {
            s_stop_reason = StopReason::kNone;
        }
    }
    Notify();
}

RecordedClipPtr GetRecordedClip()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_last_clip;
}

void LogDebugStatus()
{
    const UiState state = GetUiState();
    bool held = false;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        held = s_mic_held;
    }
    // The port adds the capture task's stack never used, to size kCaptureTaskStackBytes from (FOLLOUP_UI_PORT §19).
    const unsigned stack_free =
        s_capture_task != nullptr ? static_cast<unsigned>(uxTaskGetStackHighWaterMark(s_capture_task)) : 0;
    ESP_LOGI(kTag,
             "status: initialized=%d armed=%d recording=%d has_clip=%d mic_held=%d samples=%u duration_ms=%lu "
             "level=%u stop_reason=%u stack_never_used=%u",
             state.initialized ? 1 : 0, state.armed ? 1 : 0, state.recording ? 1 : 0, state.has_clip ? 1 : 0,
             held ? 1 : 0, static_cast<unsigned>(state.recorded_samples), static_cast<unsigned long>(state.duration_ms),
             static_cast<unsigned>(state.input_level_percent), static_cast<unsigned>(state.stop_reason), stack_free);
}

}  // namespace recording_service
