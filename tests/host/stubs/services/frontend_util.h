// A fake of the micro frontend's configuration (esphome/esp-micro-speech-features), for the wake word's detector test:
// the fields wake_word.cpp sets, so the test reads back the setup microWakeWord's training uses.
#pragma once
#include <cstddef>
#include <cstdint>

struct FrontendConfig {
    struct {
        size_t size_ms;
        size_t step_size_ms;
    } window;
    struct {
        int num_channels;
        float lower_band_limit;
        float upper_band_limit;
    } filterbank;
    struct {
        int smoothing_bits;
        float even_smoothing;
        float odd_smoothing;
        float min_signal_remaining;
    } noise_reduction;
    struct {
        int enable_pcan;
        float strength;
        float offset;
        int gain_bits;
    } pcan_gain_control;
    struct {
        int enable_log;
        int scale_shift;
    } log_scale;
};

inline void FrontendFillConfigWithDefaults(FrontendConfig *config) { *config = FrontendConfig{}; }
// FrontendPopulateState and FrontendFreeStateContents are frontend.h's, beside the state they fill.
