#include "microphone_service.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <mutex>

#include "board_config.h"
#include "esp_log.h"
#include "pdm_mic.h"

namespace microphone_service {
namespace {

namespace bc = board_config;

constexpr const char* kTag = "MicrophoneService";

pdm_mic::Config BuildMicConfig()
{
    pdm_mic::Config config = {};
    config.sample_rate_hz = static_cast<int>(kSampleRateHz);
    config.clk_pin = bc::kPdmClk;
    config.data_pin = bc::kPdmData;
    config.power_pin = bc::kPdmEn;
    config.power_active_level = true;
    config.power_settle_ms = static_cast<uint32_t>(bc::kMicPowerSettleMs);
    return config;
}

pdm_mic::PdmMic& Mic()
{
    static pdm_mic::PdmMic mic(BuildMicConfig());
    return mic;
}

std::mutex s_mutex;
// Whether a caller holds the microphone, from the moment its Enable takes it until its Disable has powered it off.
std::atomic<bool> s_claimed{false};
bool s_initialized = false;
uint8_t s_last_input_level_percent = 0;
uint16_t s_last_input_swing = 0;

}  // namespace

esp_err_t Init()
{
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (s_initialized) {
            return ESP_OK;
        }
    }

    const esp_err_t err = Mic().Init();
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "PDM mic init failed: %s", esp_err_to_name(err));
        return err;
    }

    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_initialized = true;
        s_last_input_level_percent = 0;
        s_last_input_swing = 0;
    }

    ESP_LOGI(kTag,
             "Microphone service initialized: sample_rate=%lu clk=GPIO%d data=GPIO%d power=GPIO%d",
             static_cast<unsigned long>(kSampleRateHz),
             static_cast<int>(bc::kPdmClk),
             static_cast<int>(bc::kPdmData),
             static_cast<int>(bc::kPdmEn));
    return ESP_OK;
}

bool IsInitialized()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_initialized;
}

esp_err_t Enable()
{
    // The claim first and in one step, so a second caller is refused while this one is still starting.
    if (s_claimed.exchange(true)) {
        return ESP_ERR_INVALID_STATE;
    }
    esp_err_t err = Init();
    if (err == ESP_OK) {
        err = Mic().Enable();
    }
    if (err != ESP_OK) {
        s_claimed = false;
    }
    return err;
}

esp_err_t Disable()
{
    const esp_err_t err = Mic().Disable();
    s_claimed = false;  // after the power is off, so the next Enable never races it
    return err;
}

bool IsEnabled()
{
    return s_claimed;
}

uint8_t CalculateLevelPercent(const int16_t* samples, size_t sample_count)
{
    if (samples == nullptr || sample_count == 0) {
        return 0;
    }

    uint64_t abs_sum = 0;
    for (size_t i = 0; i < sample_count; ++i) {
        const int32_t sample = samples[i];
        abs_sum += static_cast<uint32_t>(sample < 0 ? -sample : sample);
    }

    const uint32_t avg_abs = static_cast<uint32_t>(abs_sum / sample_count);
    return static_cast<uint8_t>(std::min<uint32_t>((avg_abs * 100U) / 32768U, 100U));
}

esp_err_t ReadSamples(int16_t* dest, size_t sample_count, size_t* samples_read,
                      uint32_t timeout_ms)
{
    size_t local_samples_read = 0;
    esp_err_t err = Mic().Read(dest, sample_count, &local_samples_read, timeout_ms);
    if (samples_read != nullptr) {
        *samples_read = local_samples_read;
    }
    if (err != ESP_OK) {
        return err;
    }

    const uint8_t level = CalculateLevelPercent(dest, local_samples_read);
    const uint16_t swing = SwingAboutMean(dest, local_samples_read);
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_last_input_level_percent = level;
        s_last_input_swing = swing;
    }
    return ESP_OK;
}

uint16_t SwingAboutMean(const int16_t* samples, size_t sample_count)
{
    if (samples == nullptr || sample_count == 0) {
        return 0;
    }
    int64_t sum = 0;
    int32_t low = INT16_MAX;
    int32_t high = INT16_MIN;
    for (size_t i = 0; i < sample_count; ++i) {
        const int32_t sample = samples[i];
        sum += sample;
        low = std::min(low, sample);
        high = std::max(high, sample);
    }
    // Scaled by the count, as the session's check does, so the mean stays whole.
    const int64_t n = static_cast<int64_t>(sample_count);
    const int64_t swing_scaled = std::max(high * n - sum, sum - low * n);
    return static_cast<uint16_t>(std::min<int64_t>(swing_scaled / n, UINT16_MAX));
}

uint16_t LastInputSwing()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_last_input_swing;
}

esp_err_t DiscardMs(uint32_t ms)
{
    int16_t samples[512];
    const size_t wanted = static_cast<size_t>(kSampleRateHz / 1000U) * ms;
    size_t dropped = 0;
    while (dropped < wanted) {
        size_t got = 0;
        const esp_err_t err = Mic().Read(samples, std::min<size_t>(wanted - dropped, 512), &got, 1000);
        if (err != ESP_OK) {
            return err;
        }
        if (got == 0) {
            return ESP_ERR_TIMEOUT;  // a read that hands back nothing never ends: a spin otherwise
        }
        dropped += got;
    }
    return ESP_OK;
}

uint8_t LastInputLevelPercent()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_last_input_level_percent;
}

void LogDebugStatus()
{
    ESP_LOGI(kTag, "status: initialized=%d level=%u",
             IsInitialized() ? 1 : 0,
             static_cast<unsigned>(LastInputLevelPercent()));
}

}  // namespace microphone_service
