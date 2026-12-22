// The clip (slice 1 of the port); the capture that fills one is capture.cpp (FOLLOUP_UI_PORT §19).

#include "recording_service.h"

#include <utility>

namespace recording_service {

RecordedClip::RecordedClip(uint32_t sample_rate_hz, size_t sample_count, ChunkList chunks)
    : sample_rate_hz_(sample_rate_hz), sample_count_(sample_count), chunks_(std::move(chunks))
{
}

uint32_t RecordedClip::duration_ms() const
{
    if (sample_rate_hz_ == 0) {
        return 0;
    }
    return static_cast<uint32_t>((static_cast<uint64_t>(sample_count_) * 1000U) / sample_rate_hz_);
}

void RecordedClip::ForEachChunk(const std::function<void(const int16_t *, size_t)> &visitor) const
{
    if (!visitor) {
        return;
    }
    for (const auto &chunk : chunks_) {
        if (!chunk.empty()) {
            visitor(chunk.data(), chunk.size());
        }
    }
}

RecordedClipPtr MakeSilentClip(uint32_t sample_rate_hz, uint32_t ms)
{
    const size_t samples = static_cast<size_t>((static_cast<uint64_t>(sample_rate_hz) * ms) / 1000U);
    RecordedClip::ChunkList chunks;
    chunks.emplace_back(samples, int16_t{0});
    return std::make_shared<RecordedClip>(sample_rate_hz, samples, std::move(chunks));
}

}  // namespace recording_service
