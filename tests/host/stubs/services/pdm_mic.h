// A stand-in for the PDM microphone driver (components/pdm_mic/include/pdm_mic.h), for the host tests that compile the
// microphone service: no I2S, no PDM_EN. It keeps the Config the service built, answers Init, Enable and Disable with
// the errors a test sets, and serves Read from a signal the test gives, in reads of at most `max_per_read` samples. The
// Config's fields mirror the real header's; the test checks the service fills them from board_config.h.
#pragma once
#include <cstddef>
#include <cstdint>

#include "driver/gpio.h"
#include "esp_err.h"

namespace pdm_mic {

struct Config {
    int sample_rate_hz = 16000;
    gpio_num_t clk_pin = GPIO_NUM_NC;
    gpio_num_t data_pin = GPIO_NUM_NC;
    gpio_num_t power_pin = GPIO_NUM_NC;
    bool power_active_level = true;
    uint32_t power_settle_ms = 0;
    uint32_t dma_desc_num = 6;
    uint32_t dma_frame_num = 240;
};

}  // namespace pdm_mic

namespace host_pdm {
inline pdm_mic::Config g_config;      // the Config the service built
inline int g_inits = 0;               // calls to Init
inline int g_enables = 0;             // calls to Enable
inline int g_disables = 0;            // calls to Disable
inline esp_err_t g_init_err = ESP_OK;
inline esp_err_t g_enable_err = ESP_OK;
inline esp_err_t g_read_err = ESP_OK;  // the error a Read answers with, once `g_reads_before_err` reads have served
inline int g_reads_before_err = 1 << 30;
inline bool g_read_empty = false;      // a Read that answers ESP_OK with no samples
inline const int16_t *g_signal = nullptr;
inline size_t g_signal_len = 0;
inline size_t g_signal_at = 0;
inline size_t g_max_per_read = 1 << 20;
inline size_t g_samples_served = 0;
inline int g_reads = 0;
// Runs inside Enable, after the driver took the call and before it reports enabled: where the real one holds PDM_EN's
// 20 ms lead, and a second caller can arrive.
inline void (*g_during_enable)() = nullptr;
}  // namespace host_pdm

namespace pdm_mic {

class PdmMic {
public:
    explicit PdmMic(const Config &config) { host_pdm::g_config = config; }
    esp_err_t Init()
    {
        ++host_pdm::g_inits;
        if (host_pdm::g_init_err != ESP_OK) {
            return host_pdm::g_init_err;
        }
        initialized_ = true;
        return ESP_OK;
    }
    esp_err_t Enable()
    {
        ++host_pdm::g_enables;
        if (!initialized_) {
            return ESP_ERR_INVALID_STATE;
        }
        if (host_pdm::g_during_enable != nullptr) {
            host_pdm::g_during_enable();
        }
        if (host_pdm::g_enable_err != ESP_OK) {
            return host_pdm::g_enable_err;
        }
        enabled_ = true;
        return ESP_OK;
    }
    esp_err_t Disable()
    {
        ++host_pdm::g_disables;
        enabled_ = false;
        return ESP_OK;
    }
    esp_err_t Read(int16_t *dest, size_t sample_count, size_t *samples_read, uint32_t)
    {
        if (samples_read != nullptr) {
            *samples_read = 0;
        }
        if (dest == nullptr || sample_count == 0) {
            return ESP_ERR_INVALID_ARG;
        }
        if (!enabled_) {
            return ESP_ERR_INVALID_STATE;
        }
        if (host_pdm::g_reads++ >= host_pdm::g_reads_before_err) {
            return host_pdm::g_read_err;
        }
        size_t n = sample_count < host_pdm::g_max_per_read ? sample_count : host_pdm::g_max_per_read;
        if (host_pdm::g_read_empty) {
            n = 0;
        }
        for (size_t i = 0; i < n; ++i) {
            dest[i] = host_pdm::g_signal_len == 0 ? 0 : host_pdm::g_signal[host_pdm::g_signal_at++ % host_pdm::g_signal_len];
        }
        host_pdm::g_samples_served += n;
        if (samples_read != nullptr) {
            *samples_read = n;
        }
        return ESP_OK;
    }
    bool initialized() const { return initialized_; }
    bool enabled() const { return enabled_; }

private:
    bool initialized_ = false;
    bool enabled_ = false;
};

}  // namespace pdm_mic
