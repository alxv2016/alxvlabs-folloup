// The wake word's bench word (FOLLOUP_UI_PORT §20), ported from Byte 90's `wake` onto microphone_service: the
// detector's trial on a task of its own, so a walk measures what it costs and what it hears, and the listener held out
// of its way. A walk reads these lines exactly (tests/bench/wake_walk.py):
//
//   wake listen <s> [measure]  1..600. Holds the listener, starts the detector and takes the microphone for <s> on a
//                              task of its own; the word answers `wake: started` at once. Then `wake: listening
//                              "<phrase>" for <s> s[ measuring]` once the settle is dropped; each second `wake: sec <n>
//                              peak <p> peak_mean <m> inferences <i> infer_mean_us <u> busy_pct <b> mic <level>`; the
//                              moment it hears the phrase `wake: heard mean <m> at_ms <t> window <a,b,…> mic <level>`;
//                              at the end `wake: totals …`, `wake: heap …` and `wake: done`. With `measure`, nothing is
//                              heard: every window is scored, so each second's peak mean weighs any cutoff. A failure
//                              prints `wake: error <why>` in started's place; after `error listener`, `error start`
//                              or `error task` the listener stays held, as a run's end leaves it, until `wake free`.
//   wake stop                  Ends a run early.
//   wake hold                  Holds the listener stopped and waits for it to let the microphone go.
//   wake free                  Lets the listener run again.
//   wake                       The model, the listener, and the last run's figures.
//
// <level> is microphone_service's percent of full scale, the loudest 20 ms block of the second. The run never touches
// LVGL; the console's task only starts it and prints.
#include "wake_bench.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "app_hooks.h"
#include "board_config.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "microphone_service.h"
#include "wake_word.h"

namespace folloup::wake_bench {
namespace {

constexpr uint32_t kMaxS = 600;
constexpr size_t kBlockSamples = 320;   // 20 ms, the listener's block
constexpr uint32_t kStackBytes = 8192;  // TFLite's kernels run on it; PSRAM, as the listener's
constexpr UBaseType_t kPriority = 4;    // the listener's, for the same DMA ring
constexpr BaseType_t kCore = 1;
constexpr float kMeasureCutoff = 2.f;   // over any mean: nothing heard, every window scored

std::atomic<bool> s_busy{false};
std::atomic<bool> s_stop{false};
uint32_t s_seconds = 0;  // set before the task starts and read by it alone; one runs at a time (s_busy)
bool s_measure = false;
std::atomic<uint32_t> s_stack_free{0};
std::atomic<uint32_t> s_read_errors{0};

void Line(const char *text)
{
    std::printf("wake: %s\n", text);
    std::fflush(stdout);
}

void PrintHeap(const char *when)
{
    std::printf("wake: heap %s internal %u largest %u psram %u\n", when,
                static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
                static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)),
                static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)));
}

void PrintTotals()
{
    const wake_word::Stats s = wake_word::GetStats();
    std::printf("wake: totals heard %u inferences %u infer_mean_us %u infer_worst_us %u feature_us %u arena_used %u "
                "arena %u stride %u read_errors %u stack_free %u\n",
                static_cast<unsigned>(s.heard), static_cast<unsigned>(s.inferences),
                static_cast<unsigned>(s.inferences ? s.infer_us / s.inferences : 0),
                static_cast<unsigned>(s.infer_worst_us), static_cast<unsigned>(s.feature_us),
                static_cast<unsigned>(s.arena_used), static_cast<unsigned>(s.arena_bytes),
                static_cast<unsigned>(s.stride), static_cast<unsigned>(s_read_errors.load()),
                static_cast<unsigned>(s_stack_free.load()));
}

void PrintSecond(uint32_t second, const wake_word::Stats &last, const wake_word::Stats &now, uint8_t level)
{
    const uint32_t n = now.inferences - last.inferences;
    const uint32_t busy_us = (now.infer_us - last.infer_us) + (now.feature_us - last.feature_us);
    std::printf("wake: sec %u peak %.2f peak_mean %.2f inferences %u infer_mean_us %u busy_pct %.1f mic %u\n",
                static_cast<unsigned>(second), static_cast<double>(wake_word::TakePeak()) / 1000.0,
                static_cast<double>(wake_word::TakePeakMean()) / 1000.0, static_cast<unsigned>(n),
                static_cast<unsigned>(n ? (now.infer_us - last.infer_us) / n : 0),
                static_cast<double>(busy_us) / 10000.0, static_cast<unsigned>(level));
    std::fflush(stdout);
}

void PrintHeard(int64_t at_us, uint8_t level)
{
    char probs[96];  // the trigger's largest window, 16 values of up to 5 characters
    wake_word::HeardWindowText(probs, sizeof(probs));
    std::printf("wake: heard mean %.2f at_ms %u window %s mic %u\n",
                static_cast<double>(wake_word::GetStats().heard_mean_pm) / 1000.0,
                static_cast<unsigned>(at_us / 1000), probs, static_cast<unsigned>(level));
    std::fflush(stdout);
}

// The seconds of the trial, the microphone already taken and settled.
void Listen()
{
    std::printf("wake: listening \"%s\" for %u s%s\n", wake_word::Phrase(), static_cast<unsigned>(s_seconds),
                s_measure ? " measuring" : "");
    std::fflush(stdout);
    int16_t block[kBlockSamples];
    const int64_t started = esp_timer_get_time();
    int64_t next = started + 1000000;
    uint32_t second = 0;
    uint8_t second_level = 0;
    uint8_t heard_level = 0;  // the loudest block since the last detection's
    wake_word::Stats last = wake_word::GetStats();
    while (!s_stop.load() && second < s_seconds) {
        size_t got = 0;
        if (microphone_service::ReadSamples(block, kBlockSamples, &got, 100) != ESP_OK) {
            s_read_errors.fetch_add(1);
        }
        const uint8_t level = microphone_service::LastInputLevelPercent();
        second_level = level > second_level ? level : second_level;
        heard_level = level > heard_level ? level : heard_level;
        if (got > 0 && wake_word::Feed(block, got)) {
            PrintHeard(esp_timer_get_time() - started, heard_level);
            heard_level = 0;
        }
        if (esp_timer_get_time() >= next) {
            next += 1000000;
            ++second;
            const wake_word::Stats now = wake_word::GetStats();
            PrintSecond(second, last, now, second_level);
            last = now;
            second_level = 0;
        }
    }
}

void Run(void *)
{
    const esp_err_t enabled = microphone_service::Enable();
    if (enabled != ESP_OK) {
        std::printf("wake: error microphone %s\n", esp_err_to_name(enabled));
    } else {
        PrintHeap("opened");
        if (microphone_service::DiscardMs(board_config::kMicLevelSettleMs) != ESP_OK) {
            Line("error settle");
        } else {
            Listen();
        }
        microphone_service::Disable();
    }
    s_stack_free = static_cast<uint32_t>(uxTaskGetStackHighWaterMark(nullptr));
    PrintTotals();
    wake_word::Stop();
    PrintHeap("after");
    Line("done");
    s_busy = false;
    vTaskDeleteWithCaps(nullptr);
}

void HoldListener()
{
    wake_word::Hold(true);
    for (int i = 0; i < 50 && wake_word::MicHeld(); ++i) {
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

void StartTrial(uint32_t seconds, bool measure)
{
    if (s_busy.load()) {
        Line("error running");
        return;
    }
    HoldListener();  // the detector is one: the listener gives it up first
    if (wake_word::MicHeld()) {
        Line("error listener");
        return;
    }
    PrintHeap("before");
    if (!wake_word::Start(measure ? kMeasureCutoff : 0.f)) {
        Line("error start");
        return;
    }
    s_seconds = seconds;
    s_measure = measure;
    s_stop = false;
    s_stack_free = 0;
    s_read_errors = 0;
    s_busy = true;
    if (xTaskCreatePinnedToCoreWithCaps(Run, "wake_trial", kStackBytes, nullptr, kPriority, nullptr, kCore,
                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        wake_word::Stop();
        s_busy = false;
        Line("error task");
        return;
    }
    Line("started");
}

void ConsoleListen(const char *rest)
{
    char *end = nullptr;
    const unsigned long s = std::strtoul(rest, &end, 10);
    while (end != nullptr && *end == ' ') {
        ++end;
    }
    const bool measure = end != nullptr && std::strcmp(end, "measure") == 0;
    if (end == rest || s == 0 || s > kMaxS || (end != nullptr && *end != '\0' && !measure)) {
        std::printf("wake: error usage: wake listen <s 1-%u> [measure]\n", static_cast<unsigned>(kMaxS));
    } else if (!wake_word::Available()) {
        Line("error no model in this build");
    } else {
        StartTrial(static_cast<uint32_t>(s), measure);
    }
}

void ConsoleWake(const char *arg)
{
    if (arg == nullptr) {
        std::printf("wake: model %d phrase \"%s\" listening %d mic %d trial %d\n", wake_word::Available() ? 1 : 0,
                    wake_word::Phrase(), wake_word::Listening() ? 1 : 0, wake_word::MicHeld() ? 1 : 0,
                    s_busy.load() ? 1 : 0);
        PrintTotals();
    } else if (std::strncmp(arg, "listen ", 7) == 0) {
        ConsoleListen(arg + 7);
    } else if (std::strcmp(arg, "stop") == 0) {
        s_stop = true;
        Line("stopping");
    } else if (std::strcmp(arg, "hold") == 0) {
        HoldListener();
        std::printf("wake: held mic %d\n", wake_word::MicHeld() ? 1 : 0);
    } else if (std::strcmp(arg, "free") == 0) {
        wake_word::Hold(false);
        Line("free");
    } else {
        std::printf("wake: error unknown \"%s\" (try: wake, wake listen <s> [measure], wake stop, wake hold, wake free)\n",
                    arg);
    }
    std::fflush(stdout);
}

}  // namespace

void Install()
{
    app_hooks::OnConsoleWord("wake", ConsoleWake);
}

}  // namespace folloup::wake_bench
