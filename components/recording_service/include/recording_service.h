// The recording service, ported from the earlier firmware's with its names and logic kept (FOLLOUP_UI_PORT §19): a
// recorded clip, 16-bit mono PCM in chunks held in PSRAM, which the archive saves to the card and loads back (slice 1),
// and the capture that fills one from the microphone (slice 3, capture.cpp): Arm takes the microphone, Start begins
// the clip, Finish or the 10 s cap ends it, and an event tells each change.

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <limits>
#include <memory>
#include <vector>

#include "esp_err.h"
#include "esp_heap_caps.h"

namespace recording_service {

// A clip stops at 10 s, held or not (the old's kMaxRecordingMs).
inline constexpr uint32_t kMaxRecordingMs = 10000;

// Allocates in PSRAM, falling back to internal RAM; a clip is tens of kilobytes, which internal RAM cannot spare.
template <typename T>
class PsramAllocator {
public:
    using value_type = T;

    PsramAllocator() noexcept = default;

    template <typename U>
    PsramAllocator(const PsramAllocator<U> &) noexcept
    {
    }

    [[nodiscard]] T *allocate(std::size_t count)
    {
        if (count > std::numeric_limits<std::size_t>::max() / sizeof(T)) {
            std::abort();
        }
        void *memory = heap_caps_malloc(count * sizeof(T), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (memory == nullptr) {
            memory = heap_caps_malloc(count * sizeof(T), MALLOC_CAP_8BIT);
        }
        if (memory == nullptr) {
            std::abort();
        }
        return static_cast<T *>(memory);
    }

    void deallocate(T *pointer, std::size_t) noexcept
    {
        heap_caps_free(pointer);
    }

    template <typename U>
    bool operator==(const PsramAllocator<U> &) const noexcept
    {
        return true;
    }
};

template <typename T>
using PsramVector = std::vector<T, PsramAllocator<T>>;

class RecordedClip {
public:
    using Chunk = PsramVector<int16_t>;
    using ChunkList = std::vector<Chunk>;

    RecordedClip(uint32_t sample_rate_hz, size_t sample_count, ChunkList chunks);

    uint32_t sample_rate_hz() const { return sample_rate_hz_; }
    size_t sample_count() const { return sample_count_; }
    size_t pcm16_byte_count() const { return sample_count_ * sizeof(int16_t); }
    size_t wav_byte_count() const { return pcm16_byte_count() + 44; }
    bool empty() const { return sample_count_ == 0; }
    uint32_t duration_ms() const;

    void ForEachChunk(const std::function<void(const int16_t *, size_t)> &visitor) const;

private:
    uint32_t sample_rate_hz_ = 0;
    size_t sample_count_ = 0;
    ChunkList chunks_;
};

using RecordedClipPtr = std::shared_ptr<RecordedClip>;

// A clip of `ms` of silence at `sample_rate_hz`: what the bench word `archive seed` saves, so a card holds recordings
// with no speech (FOLLOUP_UI_PORT §19).
RecordedClipPtr MakeSilentClip(uint32_t sample_rate_hz, uint32_t ms);

// --- The capture (capture.cpp) ------------------------------------------------------------------------------------

enum class State : uint8_t {
    kIdle = 0,
    kArmed,
    kRecording,
    kClipReady,
};

enum class StopReason : uint8_t {
    kNone = 0,
    kFinished,
    kCanceled,
    kMaxDuration,
    kError,
};

enum class StartMode : uint8_t {
    kIncludePreroll = 0,
    kFresh,
};

struct UiState {
    bool initialized = false;
    bool armed = false;
    bool recording = false;
    bool has_clip = false;
    size_t recorded_samples = 0;
    uint32_t duration_ms = 0;
    uint32_t max_recording_ms = 0;
    uint8_t input_level_percent = 0;
    StopReason stop_reason = StopReason::kNone;
};

struct Event {
    State state = State::kIdle;
    UiState ui_state = {};
};

// Runs on the task that made the change — the caller's, or the capture task's when the cap ends a clip — with no lock
// of the service's held, so it may call back into the service.
using EventHandler = void (*)(const Event &event, void *context);

// Initialises the microphone service and starts the capture task. Once; a second call answers ESP_OK.
esp_err_t Init();
bool IsInitialized();
void SetEventHandler(EventHandler handler, void *context);
UiState GetUiState();

// Takes the microphone (microphone_service::Enable, the one-user claim) and fills the pre-roll; an error, with nothing
// held, when another holds it. The first kMicLevelSettleMs of samples after it are dropped (STICKY_HARDWARE_SPECS
// §4.2). Then Start begins the clip, with the pre-roll or fresh; Finish ends it and lets the microphone go, and the
// clip is GetRecordedClip's until DiscardClip or the next Arm. Cancel ends it with no clip.
esp_err_t Arm();
esp_err_t Start(StartMode mode = StartMode::kIncludePreroll);
esp_err_t Finish();
esp_err_t Cancel();
void DiscardClip();
RecordedClipPtr GetRecordedClip();

void LogDebugStatus();

}  // namespace recording_service
