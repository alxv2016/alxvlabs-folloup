// Host test of the microphone service (components/microphone_service/microphone_service.cpp), slice 3 of the port, on
// the computer with no board: the PDM driver is a stand-in (tests/host/stubs/services/pdm_mic.h) that serves a signal the
// test gives. It checks that the service builds the driver's Config from board_config.h's pins (GPIO19 clock, GPIO20
// data, GPIO38 PDM_EN, active high), 16 kHz and PDM_EN's 20 ms lead; that a failed driver init is an error and leaves
// the service uninitialised and unclaimed; the claim — Enable takes the microphone atomically, so a second Enable is
// refused, also one that arrives while the first is still starting, and a failed Enable or a Disable lets it go; the
// level percent (the mean of the absolute values against full scale, clamped at 100); that a read leaves its level and
// a failed one leaves the last; and that DiscardMs reads and drops exactly its milliseconds of samples, leaves the
// level alone, and ends on a read that fails or hands back nothing (FOLLOUP_UI_PORT §19; STICKY_HARDWARE_SPECS §4.2).
// host-sources: components/microphone_service/microphone_service.cpp
// Build and run: bash tests/host/run.sh microphone_service

#include <cstdio>
#include <string>
#include <vector>

#include "board_config.h"
#include "microphone_service.h"
#include "pdm_mic.h"

namespace ms = microphone_service;
namespace bc = board_config;

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}

void Reset()
{
    host_pdm::g_init_err = ESP_OK;
    host_pdm::g_enable_err = ESP_OK;
    host_pdm::g_read_err = ESP_OK;
    host_pdm::g_reads_before_err = 1 << 30;
    host_pdm::g_read_empty = false;
    host_pdm::g_signal = nullptr;
    host_pdm::g_signal_len = 0;
    host_pdm::g_signal_at = 0;
    host_pdm::g_max_per_read = 1 << 20;
    host_pdm::g_samples_served = 0;
    host_pdm::g_reads = 0;
    host_pdm::g_inits = 0;
    host_pdm::g_enables = 0;
    host_pdm::g_disables = 0;
    host_pdm::g_during_enable = nullptr;
}

void TestLevelPercent()
{
    const int16_t silence[4] = {0, 0, 0, 0};
    Check(ms::CalculateLevelPercent(nullptr, 4) == 0, "no samples (null) is level 0");
    Check(ms::CalculateLevelPercent(silence, 0) == 0, "no samples (count 0) is level 0");
    Check(ms::CalculateLevelPercent(silence, 4) == 0, "silence is level 0");
    const int16_t half[2] = {16384, -16384};
    Check(ms::CalculateLevelPercent(half, 2) == 50, "plus and minus half scale is level 50, the sign dropped");
    const int16_t loud[3] = {32767, -32768, 32767};
    Check(ms::CalculateLevelPercent(loud, 3) == 99, "full scale averages to 99: 32767.33 * 100 / 32768 rounds down");
    const int16_t floor_only[2] = {-32768, -32768};
    Check(ms::CalculateLevelPercent(floor_only, 2) == 100, "-32768 throughout is level 100");
    const int16_t tenth[1] = {3277};
    Check(ms::CalculateLevelPercent(tenth, 1) == 10, "3277 is level 10");
    const int16_t nearly[1] = {327};
    Check(ms::CalculateLevelPercent(nearly, 1) == 0, "327 is under one percent: level 0");
}

// A driver that will not start: the service says so, stays uninitialised and holds no claim. This runs first: a service
// that initialised stays so.
void TestFailedInit()
{
    Reset();
    host_pdm::g_init_err = ESP_FAIL;
    Check(ms::Init() == ESP_FAIL, "a failed driver init is the service's error");
    Check(!ms::IsInitialized(), "...and the service is not initialised");
    Check(ms::Enable() == ESP_FAIL, "Enable tries the init first and gives its error");
    Check(host_pdm::g_enables == 0, "...and never enables the driver");
    Check(!ms::IsEnabled(), "...and the failed Enable holds no claim");
}

void TestConfig()
{
    Reset();
    Check(host_pdm::g_config.clk_pin == bc::kPdmClk && host_pdm::g_config.clk_pin == GPIO_NUM_19,
          "the clock is board_config.h's kPdmClk, GPIO19");
    Check(host_pdm::g_config.data_pin == bc::kPdmData && host_pdm::g_config.data_pin == GPIO_NUM_20,
          "the data is board_config.h's kPdmData, GPIO20");
    Check(host_pdm::g_config.power_pin == bc::kPdmEn && host_pdm::g_config.power_pin == GPIO_NUM_38,
          "PDM_EN is board_config.h's kPdmEn, GPIO38");
    Check(host_pdm::g_config.power_active_level, "PDM_EN is active high");
    Check(host_pdm::g_config.sample_rate_hz == 16000 && ms::kSampleRateHz == 16000, "16 kHz");
    Check(host_pdm::g_config.power_settle_ms == 20 && bc::kMicPowerSettleMs == 20,
          "PDM_EN leads the clock by board_config.h's kMicPowerSettleMs, 20 ms (the driver's own default is 0)");
}

// The second caller's answer, set by the hook while the first is inside Enable.
esp_err_t s_second_during = ESP_OK;
void SecondDuringEnable()
{
    host_pdm::g_during_enable = nullptr;  // once: the second caller's own Enable does not call itself
    s_second_during = ms::Enable();
}

// The microphone is taken atomically: a second Enable is refused, while the first holds it and while the first is still
// starting; a failed Enable and a Disable let it go. The old answered ESP_OK to a second caller, which these fail.
void TestClaim()
{
    Reset();
    Check(ms::Enable() == ESP_OK, "Enable initialises the driver, then enables it");
    Check(ms::IsInitialized() && ms::IsEnabled(), "...initialised and claimed");
    Check(ms::Enable() == ESP_ERR_INVALID_STATE, "a second Enable while the first holds it is refused");
    Check(host_pdm::g_enables == 1 && host_pdm::g_inits == 1, "...the driver was asked once");
    Check(ms::IsEnabled(), "...and the refusal left the holder's claim");
    Check(ms::Disable() == ESP_OK && !ms::IsEnabled(), "Disable powers it off and lets the claim go");
    Check(ms::Enable() == ESP_OK, "...and it can be taken again");
    ms::Disable();

    Reset();
    s_second_during = ESP_OK;
    host_pdm::g_during_enable = SecondDuringEnable;
    Check(ms::Enable() == ESP_OK, "the first Enable of a pair succeeds");
    Check(s_second_during == ESP_ERR_INVALID_STATE, "...and one that arrives during its start-up is refused, not shared");
    Check(host_pdm::g_enables == 1, "...the driver was asked once, not twice");
    ms::Disable();

    Reset();
    host_pdm::g_enable_err = ESP_FAIL;
    Check(ms::Enable() == ESP_FAIL && !ms::IsEnabled(), "an Enable the driver refuses holds no claim");
    host_pdm::g_enable_err = ESP_OK;
    Check(ms::Enable() == ESP_OK, "...so the next one takes it");
    ms::Disable();
}

// A read leaves its level; a failed read leaves the last; a read with the microphone off is refused.
void TestReadSamples()
{
    Reset();
    const int16_t signal[2] = {8192, -8192};  // level 25
    host_pdm::g_signal = signal;
    host_pdm::g_signal_len = 2;
    int16_t out[64] = {};
    size_t got = 99;
    Check(ms::ReadSamples(out, 64, &got, 1000) == ESP_ERR_INVALID_STATE && got == 0,
          "a read with the microphone off is refused and reports no samples");
    Check(ms::Enable() == ESP_OK, "enable");
    Check(ms::ReadSamples(out, 64, &got, 1000) == ESP_OK && got == 64, "a read hands back what was asked");
    Check(out[0] == 8192 && out[1] == -8192, "...the signal's samples");
    Check(ms::LastInputLevelPercent() == 25, "...and leaves its level, 25");
    Check(ms::LastInputSwing() == 8192, "...and its swing about its mean, 8192 (" + std::to_string(ms::LastInputSwing()) + ")");
    host_pdm::g_reads_before_err = host_pdm::g_reads;  // the next read fails
    host_pdm::g_read_err = ESP_ERR_TIMEOUT;
    Check(ms::ReadSamples(out, 64, &got, 1000) == ESP_ERR_TIMEOUT && got == 0, "a failed read says so");
    Check(ms::LastInputLevelPercent() == 25 && ms::LastInputSwing() == 8192, "...and leaves the last level and swing");
    Check(ms::ReadSamples(nullptr, 64, &got, 1000) == ESP_ERR_INVALID_ARG, "a read into nowhere is refused");
    ms::Disable();
}

// DiscardMs: exactly its milliseconds of samples, in reads of any size, the level untouched.
void TestDiscardMs()
{
    Reset();
    const int16_t loud[1] = {20000};
    host_pdm::g_signal = loud;
    host_pdm::g_signal_len = 1;
    Check(ms::Enable() == ESP_OK, "enable");
    int16_t one[1] = {0};
    size_t got = 0;
    ms::ReadSamples(one, 1, &got, 1000);
    const uint8_t before = ms::LastInputLevelPercent();
    host_pdm::g_samples_served = 0;
    Check(ms::DiscardMs(200) == ESP_OK, "200 ms are dropped");
    Check(host_pdm::g_samples_served == 3200,
          "...3200 samples, 16 a millisecond (served " + std::to_string(host_pdm::g_samples_served) + ")");
    Check(ms::LastInputLevelPercent() == before, "...and the level is left as it was");
    host_pdm::g_samples_served = 0;
    host_pdm::g_max_per_read = 100;  // the driver hands back short reads
    Check(ms::DiscardMs(50) == ESP_OK && host_pdm::g_samples_served == 800, "short reads still drop 800 samples");
    host_pdm::g_samples_served = 0;
    Check(ms::DiscardMs(0) == ESP_OK && host_pdm::g_samples_served == 0, "0 ms reads nothing");
    host_pdm::g_read_empty = true;
    Check(ms::DiscardMs(10) == ESP_ERR_TIMEOUT, "a read that hands back nothing ends the drop at once, never a spin");
    host_pdm::g_read_empty = false;
    host_pdm::g_reads_before_err = host_pdm::g_reads + 2;
    host_pdm::g_read_err = ESP_FAIL;
    Check(ms::DiscardMs(200) == ESP_FAIL, "a failed read ends the drop with its error");
    ms::Disable();
    Check(ms::DiscardMs(10) == ESP_ERR_INVALID_STATE, "dropping with the microphone off is refused");
}

}  // namespace

// The swing about the block's mean leaves the capture's slow offset out, which the level counts as sound (FOLLOUP_UI_PORT §20): a silent block on an
// offset of 1600 swings 0 though its level reads 4 %; speech of ±800 on it swings 800; the larger side of the mean wins.
void TestSwing()
{
    const int16_t still[4] = {1600, 1600, 1600, 1600};
    Check(ms::SwingAboutMean(still, 4) == 0 && ms::CalculateLevelPercent(still, 4) == 4, "a still offset of 1600: swing 0, level 4 %");
    const int16_t speech[4] = {2400, 800, 2400, 800};
    Check(ms::SwingAboutMean(speech, 4) == 800, "speech of ±800 on it swings 800 (" + std::to_string(ms::SwingAboutMean(speech, 4)) + ")");
    const int16_t click[4] = {0, 0, 0, 4000};
    Check(ms::SwingAboutMean(click, 4) == 3000, "a click: the peak's side, 4000 over a mean of 1000 (" + std::to_string(ms::SwingAboutMean(click, 4)) + ")");
    const int16_t extremes[2] = {INT16_MIN, INT16_MAX};
    Check(ms::SwingAboutMean(extremes, 2) == 32767, "full scale either way fits");
    Check(ms::SwingAboutMean(nullptr, 4) == 0 && ms::SwingAboutMean(still, 0) == 0, "nothing read swings 0");
}

int main()
{
    TestLevelPercent();
    TestSwing();
    TestFailedInit();
    TestConfig();
    TestClaim();
    TestReadSamples();
    TestDiscardMs();
    std::printf("microphone_service: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
