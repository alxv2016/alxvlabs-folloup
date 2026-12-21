// A recorded clip: 16-bit mono PCM in chunks held in PSRAM, as the earlier firmware's recording_service keeps it.
// Slice 1 of the logic's port brings only the clip, which the archive saves to the card and loads back; slice 3 adds
// the capture that fills one from the microphone (FOLLOUP_UI_PORT §19). Ported with the old's shape kept.

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <limits>
#include <memory>
#include <vector>

#include "esp_heap_caps.h"

namespace recording_service {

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
// before the microphone's capture is ported (FOLLOUP_UI_PORT §19).
RecordedClipPtr MakeSilentClip(uint32_t sample_rate_hz, uint32_t ms);

}  // namespace recording_service
