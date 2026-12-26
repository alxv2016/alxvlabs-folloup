// A fake of microWakeWord's micro frontend (esphome/esp-micro-speech-features), for the wake word's detector test
// (tests/host/wake_detector_test.cpp): the real signatures, and in place of the FFT a frame of 40 features every
// `fake_frontend::g_step_samples` samples, each feature `fake_frontend::g_value`. The test reads what it counts.
#pragma once
#include <cstddef>
#include <cstdint>

#include "frontend_util.h"

struct FrontendState {
    size_t pending = 0;  // samples since the last frame
};
struct FrontendOutput {
    const uint16_t *values;
    size_t size;
};

namespace fake_frontend {
inline size_t g_step_samples = 160;  // 10 ms at 16 kHz
inline uint16_t g_value = 0;
inline bool g_populate_fails = false;
inline int g_populated = 0;  // FrontendPopulateState that succeeded
inline int g_freed = 0;      // FrontendFreeStateContents
inline FrontendConfig g_config{};
inline int g_sample_rate = 0;
inline uint16_t g_values[40] = {};
}  // namespace fake_frontend

inline int FrontendPopulateState(const FrontendConfig *config, FrontendState *state, int sample_rate)
{
    if (fake_frontend::g_populate_fails) {
        return 0;
    }
    fake_frontend::g_config = *config;
    fake_frontend::g_sample_rate = sample_rate;
    state->pending = 0;
    ++fake_frontend::g_populated;
    return 1;
}

inline void FrontendFreeStateContents(FrontendState *) { ++fake_frontend::g_freed; }

// As the real one: reads up to the end of the next frame, and gives its features once that frame is whole.
inline FrontendOutput FrontendProcessSamples(FrontendState *state, const int16_t *, size_t count, size_t *read)
{
    const size_t want = fake_frontend::g_step_samples - state->pending;
    *read = count < want ? count : want;
    state->pending += *read;
    if (state->pending < fake_frontend::g_step_samples) {
        return FrontendOutput{nullptr, 0};
    }
    state->pending = 0;
    for (uint16_t &v : fake_frontend::g_values) {
        v = fake_frontend::g_value;
    }
    return FrontendOutput{fake_frontend::g_values, 40};
}
