// The PDM microphone, ported from the earlier firmware's pdm_mic with its names and logic kept (FOLLOUP_APP §19,
// The microphone). It owns the I2S PDM RX channel and PDM_EN's level — the one owner of both, which the bench console's
// listener in `devices` reaches through microphone_service too (STICKY_HARDWARE_SPECS §4.2).

#ifndef PDM_MIC_H_
#define PDM_MIC_H_

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>

#include "driver/gpio.h"
#include "driver/i2s_common.h"
#include "esp_err.h"

namespace pdm_mic {

struct Config {
    int sample_rate_hz = 16000;
    gpio_num_t clk_pin = GPIO_NUM_NC;
    gpio_num_t data_pin = GPIO_NUM_NC;
    gpio_num_t power_pin = GPIO_NUM_NC;
    bool power_active_level = true;
    // PDM_EN's lead over the clock, which the caller sets from board_config.h's kMicPowerSettleMs, 20 ms, the one home
    // of the value (STICKY_HARDWARE_SPECS §4.2); the old's was a constant of 10 here.
    uint32_t power_settle_ms = 0;
    uint32_t dma_desc_num = 6;
    uint32_t dma_frame_num = 240;
};

class PdmMic {
public:
    explicit PdmMic(const Config& config);
    ~PdmMic();

    esp_err_t Init();
    esp_err_t Enable();
    esp_err_t Disable();
    esp_err_t Read(int16_t* dest, size_t sample_count, size_t* samples_read,
                   uint32_t timeout_ms);
    void Shutdown();

    bool initialized() const { return initialized_; }
    bool enabled() const { return enabled_; }
    int sample_rate_hz() const { return config_.sample_rate_hz; }

private:
    // PDM_EN's level only: board::Init made it an output, low, and a second gpio_config on a pin already driven logs
    // "conflict found" each time (STICKY_HARDWARE_SPECS §4.2). The old configured it here.
    esp_err_t SetPowerEnabled(bool enabled);

    Config config_;
    i2s_chan_handle_t rx_handle_ = nullptr;
    bool initialized_ = false;
    std::atomic<bool> enabled_{false};  // read without the mutex, which Enable holds through PDM_EN's lead
    std::mutex mutex_;
};

}  // namespace pdm_mic

#endif  // PDM_MIC_H_
