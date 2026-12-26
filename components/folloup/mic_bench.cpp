// The microphone's bench words (FOLLOUP_UI_PORT §19, slice 3), over microphone_service, the microphone's one owner
// (STICKY_HARDWARE_SPECS §4.2). A walk plays speech at the board from another machine, so the protocol is exact. Each
// accepted `mic record` takes the next number, 1 after boot, and every line of the run carries it:
//
//   mic record <ms>   500..10000. Takes the microphone, drops the settle, captures <ms> of 16 kHz mono into one PSRAM
//                     buffer and lets it go. Prints `mic: recording #<n>` the moment capture starts, then
//                     `mic: recorded #<n> <samples> samples in <ms> ms, level <percent>%, peak <abs peak>`, then
//                     `mic: stack <bytes> bytes never used #<n>`, then `mic: ready #<n>`. A failure prints
//                     `mic: failed #<n>: …` in the recorded line's place. The stack and ready lines follow it.
//                     A microphone held by another prints `mic: busy: …` for it. A capture running prints
//                     `mic: busy: a capture is running`, and no ready line, which the running capture's own is.
//   mic dump          Prints `@mic begin <samples> 16000 #<n>`, n being the run that filled the buffer, then the
//                     buffer as little-endian int16 in base64 lines `@mic <up to 76 characters>`, and
//                     `@mic end <crc32, 8 lowercase hex>` (mic_dump.h). The buffer is kept until the next record.
//   mic dump <id>     The same frame of the recording the card holds under <id>, read back through the archive, with
//                     run 0: `@mic begin <samples> <rate> #0`. Prints `mic: no recording <id>` when none reads.
//   mic hold <ms>     1100..12000. Holds OK for <ms> through the keys' own queue, as `key hold` does for 1.1 s: past
//                     1 s, Record's hold, so the recorder runs for the rest. Prints `mic: holding <ms> ms`, then
//                     `mic: held <ms> ms` once OK is up.
//   mic               The service's status, the recorder's, and the buffer's.
//
// The capture runs on a task of its own that blocks on the microphone's DMA, never on LVGL's task and never under the
// display's lock. The dumps and the hold run on the console's task, which only prints, reads the card and waits.

#include "mic_bench.h"

#include <atomic>
#include <cstdio>
#include <cstring>

#include "app_hooks.h"
#include "board_config.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_rom_crc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl_display.h"
#include "mic_dump.h"
#include "microphone_service.h"
#include "recording_archive_service.h"
#include "recording_service.h"

namespace folloup::mic_bench {
namespace {

constexpr const char *kTag = "mic";
// Above the refresh's scan task (3) and under the input watcher (5): a read that waits longer than the DMA's 90 ms ring
// drops samples. The size is set from the stack figure the walk measured (FOLLOUP_UI_PORT §19, The microphone's walk).
constexpr UBaseType_t kRecordPriority = 4;
constexpr uint32_t kRecordStackBytes = 4096;
constexpr uint32_t kReadTimeoutMs = 1000;
constexpr size_t kReadChunkSamples = 480;  // 30 ms
constexpr size_t kLinesPerYield = 8;       // a dump's lines between one-tick delays, about 60 ms of printing

// The last capture, in PSRAM, kept until the next record. Written by the capture task only while s_busy, read by the
// dump only while it is not.
int16_t *s_buffer = nullptr;
std::atomic<size_t> s_samples{0};
std::atomic<bool> s_busy{false};
// Each accepted `mic record` takes the next number, so a script reading a console that still holds an earlier run's
// lines never takes one for this run's. The buffer keeps the number of the run that filled it, which the dump carries.
std::atomic<uint32_t> s_seq{0};
uint32_t s_clip_seq = 0;
// What the capture task is asked for: set before the task starts and read by it alone; one runs at a time (s_busy).
uint32_t s_run_ms = 0;
uint32_t s_run_seq = 0;

void Ready(uint32_t seq)
{
    std::printf("mic: ready #%u\n", static_cast<unsigned>(seq));
    std::fflush(stdout);
}

// One capture, start to finish. The microphone is taken through microphone_service's claim, which refuses at once when
// a listener of devices or another capture holds it, and only a run that was granted it lets it go.
void Capture(uint32_t ms, uint32_t seq)
{
    esp_err_t err = microphone_service::Enable();
    if (err == ESP_ERR_INVALID_STATE) {
        std::printf("mic: busy: the microphone is open already\n");
        return;
    }
    // Only a granted run lets the microphone go: an Enable that failed released its own claim, and the claim keeps no
    // name, so a Disable here would cut whoever took it since.
    const bool granted = err == ESP_OK;
    const size_t wanted = static_cast<size_t>(microphone_service::kSampleRateHz / 1000U) * ms;
    heap_caps_free(s_buffer);
    s_buffer = nullptr;
    s_samples = 0;
    if (err == ESP_OK) {
        s_buffer = static_cast<int16_t *>(heap_caps_malloc(wanted * sizeof(int16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        err = s_buffer != nullptr ? ESP_OK : ESP_ERR_NO_MEM;
    }
    if (err == ESP_OK) {
        // The power-up and the filter's start swing far louder than a room: dropped, so the capture starts after them
        // (STICKY_HARDWARE_SPECS §4.2).
        err = microphone_service::DiscardMs(board_config::kMicLevelSettleMs);
    }
    size_t got_total = 0;
    if (err == ESP_OK) {
        std::printf("mic: recording #%u\n", static_cast<unsigned>(seq));
        std::fflush(stdout);
        while (got_total < wanted && err == ESP_OK) {
            size_t got = 0;
            const size_t ask = wanted - got_total < kReadChunkSamples ? wanted - got_total : kReadChunkSamples;
            err = microphone_service::ReadSamples(s_buffer + got_total, ask, &got, kReadTimeoutMs);
            if (err == ESP_OK && got == 0) {
                err = ESP_ERR_TIMEOUT;  // a read that hands back nothing is not waited on again
            }
            got_total += got;
        }
    }
    if (granted) {
        microphone_service::Disable();
    }
    s_samples = err == ESP_OK ? got_total : 0;  // a failed run leaves nothing to dump
    if (err != ESP_OK) {
        std::printf("mic: failed #%u: %s after %u samples\n", static_cast<unsigned>(seq), esp_err_to_name(err),
                    static_cast<unsigned>(got_total));
        return;
    }
    s_clip_seq = seq;
    char line[128];
    mic_dump::RecordedLine(line, sizeof line, seq, got_total, ms,
                           microphone_service::CalculateLevelPercent(s_buffer, got_total),
                           mic_dump::Peak(s_buffer, got_total));
    std::printf("%s\n", line);
}

// The first run after boot also runs microphone_service::Init on this stack, so the stack line is the figure to read
// on a fresh boot, then on a long capture.
void RecordTask(void *)
{
    Capture(s_run_ms, s_run_seq);
    std::printf("mic: stack %u bytes never used #%u\n", static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)),
                static_cast<unsigned>(s_run_seq));
    // The ready line comes before the slot is free, so it is the run's last word: a `mic record` sent the instant it is
    // read can meet `mic: busy` for a few microseconds.
    Ready(s_run_seq);
    s_busy = false;
    vTaskDeleteWithCaps(nullptr);
}

void StartRecord(const char *arg)
{
    if (s_busy.exchange(true)) {  // the capture running prints the one ready line: a refusal prints none
        std::printf("mic: busy: a capture is running\n");
        return;
    }
    const uint32_t seq = ++s_seq;
    const uint32_t ms = mic_dump::ParseRecordMs(arg);
    if (ms == 0) {
        std::printf("mic: failed #%u: record needs a whole number of milliseconds, %u to %u\n",
                    static_cast<unsigned>(seq), static_cast<unsigned>(mic_dump::kMinRecordMs),
                    static_cast<unsigned>(mic_dump::kMaxRecordMs));
        Ready(seq);
        s_busy = false;
        return;
    }
    s_run_ms = ms;
    s_run_seq = seq;
    // Its stack in PSRAM: I2S reads into a PSRAM buffer and the console, never flash (APP_ARCHITECTURE §11).
    if (xTaskCreateWithCaps(RecordTask, "mic_record", kRecordStackBytes, nullptr, kRecordPriority, nullptr,
                            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        std::printf("mic: failed #%u: no task for the capture\n", static_cast<unsigned>(seq));
        Ready(seq);
        s_busy = false;
    }
}

// The frame of `samples` at `rate_hz`, labelled with run `run`. The console's UART writes poll, so a long run of lines
// never blocks: it starves the idle task on its core and the task watchdog fires, printing into the middle of a line —
// seen 6 s into a 4 s capture's dump, at 882 lines (FOLLOUP_UI_PORT §19, The microphone's bench words). A one-tick
// delay every few lines lets idle run.
void Frame(const int16_t *samples, size_t count, uint32_t rate_hz, uint32_t run)
{
    size_t lines = 0;
    mic_dump::Dump(
        samples, count, rate_hz, run,
        [](uint32_t crc, const uint8_t *bytes, uint32_t length) { return esp_rom_crc32_le(crc, bytes, length); },
        [&lines](const char *line) {
            std::printf("%s\n", line);
            if (++lines % kLinesPerYield == 0) {
                vTaskDelay(1);
            }
        });
    std::fflush(stdout);
}

void Dump()
{
    if (s_busy) {
        std::printf("mic: busy: a capture is running\n");
        return;
    }
    const size_t samples = s_samples;
    if (s_buffer == nullptr || samples == 0) {
        std::printf("mic: nothing recorded\n");
        return;
    }
    Frame(s_buffer, samples, microphone_service::kSampleRateHz, s_clip_seq);
}

// A saved recording's WAV, read back through the archive and copied into one PSRAM buffer, then framed as a run 0.
void DumpSaved(const char *id)
{
    const recording_service::RecordedClipPtr clip = recording_archive_service::LoadClip(id);
    if (!clip || clip->empty()) {
        std::printf("mic: no recording %s\n", id);
        return;
    }
    auto *flat = static_cast<int16_t *>(
        heap_caps_malloc(clip->sample_count() * sizeof(int16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (flat == nullptr) {
        std::printf("mic: no room to dump %s\n", id);
        return;
    }
    size_t at = 0;
    clip->ForEachChunk([&](const int16_t *samples, size_t count) {
        std::memcpy(flat + at, samples, count * sizeof(int16_t));
        at += count;
    });
    Frame(flat, at, clip->sample_rate_hz(), 0);
    heap_caps_free(flat);
}

// OK held for `ms` through the keys' own queue: Record sees a hold at 1 s, and its release at `ms`.
void Hold(const char *arg)
{
    const uint32_t ms = mic_dump::ParseHoldMs(arg);
    if (ms == 0) {
        std::printf("mic: hold needs a whole number of milliseconds, %u to %u\n",
                    static_cast<unsigned>(mic_dump::kMinHoldMs), static_cast<unsigned>(mic_dump::kMaxHoldMs));
        return;
    }
    std::printf("mic: holding %u ms\n", static_cast<unsigned>(ms));
    std::fflush(stdout);
    lvgl_display::PressButton(lvgl_display::Button::kOk, true, ms);
    std::printf("mic: held %u ms\n", static_cast<unsigned>(ms));
    std::fflush(stdout);
}

void ConsoleMic(const char *arg)
{
    if (arg == nullptr) {
        microphone_service::LogDebugStatus();
        recording_service::LogDebugStatus();
        std::printf("mic: enabled %d, buffer %u samples, capture %s, runs %u\n", microphone_service::IsEnabled() ? 1 : 0,
                    static_cast<unsigned>(s_samples), s_busy ? "running" : "idle", static_cast<unsigned>(s_seq));
    } else if (std::strncmp(arg, "record", 6) == 0 && (arg[6] == '\0' || arg[6] == ' ')) {
        StartRecord(arg[6] == ' ' ? arg + 7 : nullptr);
    } else if (std::strcmp(arg, "dump") == 0) {
        Dump();
    } else if (std::strncmp(arg, "dump ", 5) == 0 && arg[5] != '\0') {
        DumpSaved(arg + 5);
    } else if (std::strncmp(arg, "hold", 4) == 0 && (arg[4] == '\0' || arg[4] == ' ')) {
        Hold(arg[4] == ' ' ? arg + 5 : nullptr);
    } else {
        ESP_LOGW(kTag, "unknown \"%s\" (try: mic, mic record <500..10000>, mic dump [id], mic hold <1100..12000>)", arg);
    }
}

}  // namespace

void Install()
{
    app_hooks::OnConsoleWord("mic", ConsoleMic);
}

}  // namespace folloup::mic_bench
