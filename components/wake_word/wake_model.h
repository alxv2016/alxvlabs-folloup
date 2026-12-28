// The wake word's model and the settings its microWakeWord manifest gives it: "Hey Sticky", in model/wake_model.cpp,
// built into every image (WAKE_WORD §7.4).
#pragma once

#include <cstddef>
#include <cstdint>

namespace wake_word {

struct Model {
    const uint8_t *data;   // the .tflite flatbuffer
    size_t size;
    const char *phrase;
    float cutoff;          // probability_cutoff
    uint8_t window;        // sliding_window_size, in inferences
    uint32_t arena_bytes;  // tensor_arena_size
    uint32_t step_ms;      // feature_step_size
};

const Model &HeySticky();

}  // namespace wake_word
