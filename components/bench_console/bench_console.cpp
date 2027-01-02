// The bench console: lines typed on UART0 through the CH343P run bench words, so a walk can be driven and read from a
// computer (tests/bench/). Its own words press the keys, take the glass's frame and sound the buzzer; every other word
// is one a feature added through app_hooks::OnConsoleWord. It is a feature with no screen: it meets the shell only
// through app_hooks (APP_ARCHITECTURE §2).
//
// `key up|down|ok|hold [n]` presses a button through the real input path, `key chord` OK while UP is held, `key double` OK twice;
// `shot` sends the one-bit frame on the glass; `sound [name|band]` lists, plays or measures the buzzer's sounds;
// `heap [mark]` reads internal RAM and PSRAM, and `stacks` each task's stack, for the stress walk (RENDER_PERF §9);
// `help` lists every word. At boot it logs what started the board.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "app_hooks.h"
#include "board.h"
#include "console_line.h"
#include "devices.h"
#include "sounds.h"
#include "started_by.h"
#include "lvgl_display.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_memory_utils.h"
#include "esp_system.h"
#include "driver/uart.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/platform_util.h"

namespace bench_console {

void RunLine(const char *line);  // below: the console task's one line

namespace {

constexpr const char *kTag = "bench_console";

// The glass as base64 lines, each marked so a log line landing between them is told apart:
//   @shot begin 800 480 mono1   then   @shot <64 base64 characters>   …   then   @shot end <bytes> <crc32>
void SendShot()
{
    static const char kB64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    constexpr size_t kBytes = 800 * 480 / 8;
    if (!lvgl_display::Lock()) {
        return;
    }
    const uint8_t *frame = lvgl_display::GlassFrame();
    if (frame == nullptr) {
        lvgl_display::Unlock();
        std::printf("@shot none\n");
        return;
    }
    uint8_t *copy = static_cast<uint8_t *>(heap_caps_malloc(kBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (copy != nullptr) {
        std::memcpy(copy, frame, kBytes);
    }
    lvgl_display::Unlock();
    if (copy == nullptr) {
        std::printf("@shot none\n");
        return;
    }
    uint32_t crc = 0xFFFFFFFFu;  // CRC-32, as zlib's crc32
    for (size_t i = 0; i < kBytes; ++i) {
        crc ^= copy[i];
        for (int b = 0; b < 8; ++b) {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    std::printf("@shot begin 800 480 mono1\n");
    char line[80];
    for (size_t at = 0; at < kBytes; at += 48) {
        size_t o = 0;
        for (size_t i = at; i < at + 48 && i < kBytes; i += 3) {
            const uint32_t v = (copy[i] << 16) | (copy[i + 1] << 8) | copy[i + 2];
            line[o++] = kB64[(v >> 18) & 63];
            line[o++] = kB64[(v >> 12) & 63];
            line[o++] = kB64[(v >> 6) & 63];
            line[o++] = kB64[v & 63];
        }
        line[o] = '\0';
        std::printf("@shot %s\n", line);
        // stdout spins on the UART's FIFO: yield after each line, or the idle task starves and the task watchdog
        // fires partway through the five-second shot.
        vTaskDelay(1);
    }
    std::printf("@shot end %u %08lx\n", static_cast<unsigned>(kBytes), static_cast<unsigned long>(~crc));
    fflush(stdout);
    heap_caps_free(copy);
}

// `key up|down|ok|hold [n]`: presses a button n times (1 to 20) through the real input path, so a bench script can walk
// the screens a person would press to; each press waits out a full refresh before the next, so no OK lands in one. As on the
// buttons, with no ring on the glass — a screen just opened, or after a touch — the first press only shows the ring
// (DESIGN → Focus and input): `key down` there rings, and the next `key down` moves. `key chord` presses OK while UP is
// held, once: power-off's chord (FOLLOUP_APP §19). `key double` presses OK twice, 80 ms apart, inside the 180 ms window: it locks, and unlocks
// (FOLLOUP_APP §19, The lock screen); `key ok 2` is two presses 1.8 s apart, which are two single presses.
void PressKeys(const char *arg)
{
    constexpr int kBetweenMs = 1800;  // over a full refresh on either board, 1.58 s at most (STICKY_EPAPER_WAVEFORMS §4)
    char which[8] = {};
    int count = 1;
    if (std::sscanf(arg, "%7s %d", which, &count) < 1) {
        std::printf("key: up, down, ok or hold, and a count; or chord, or double\n");
        return;
    }
    using lvgl_display::Button;
    if (std::strcmp(which, "chord") == 0) {
        lvgl_display::PressChord();  // UP held, OK pressed: power-off's chord (FOLLOUP_APP §19)
        std::printf("key chord\n");
        return;
    }
    if (std::strcmp(which, "double") == 0) {
        lvgl_display::PressOkTwice();  // OK pressed twice inside the window: the lock's, and the unlock's (FOLLOUP_APP §19, The lock screen)
        std::printf("key double\n");
        return;
    }
    const bool hold = std::strcmp(which, "hold") == 0;
    Button button;
    if (std::strcmp(which, "up") == 0) {
        button = Button::kUp;
    } else if (std::strcmp(which, "down") == 0) {
        button = Button::kDown;
    } else if (std::strcmp(which, "ok") == 0 || hold) {
        button = Button::kOk;
    } else {
        std::printf("key: up, down, ok or hold, and a count; or chord, or double\n");
        return;
    }
    count = std::clamp(count, 1, 20);
    for (int i = 0; i < count; ++i) {
        if (i > 0) {
            vTaskDelay(pdMS_TO_TICKS(kBetweenMs));
        }
        lvgl_display::PressButton(button, hold);
    }
    std::printf("key %s x%d\n", which, count);
}

// `sound`: lists the sound words; `sound <name>` plays one; `sound band` measures the buzzer's band with the board's own
// microphone (STICKY_HARDWARE_SPECS §4.2). The microphone is powered once and settles before anything is read — a fresh
// power-up swings louder than the room, which made every reading but 4 kHz look quieter than silence — then the room with
// the buzzer off, then each pitch the same way: a held full square, a moment for the coil to ring up, the level, silence, a
// moment for the room to go still. In dB against the 4 kHz resonance. The microphone sits a few centimetres from the
// buzzer in the same case, so the numbers are the board's own, its case and the microphone's response with them; the
// microphone's 16 kHz filter may take some of 7 kHz.
constexpr uint16_t kBandHz[] = {1000, 1500, 2000, 2500, 3000, 3500, 4000, 4500, 5000, 5500, 6000, 7000};
constexpr uint32_t kBandListenMs = 300;
constexpr uint32_t kBandRingUpMs = 50;   // the coil up to its level before the reading
constexpr uint32_t kBandStillMs = 100;   // the coil and the room still before the next
constexpr uint32_t kBandSettleMs = 500;  // the microphone's first settling, longer than a level's: one run, every reading
// Each pitch sounds this long: the ring-up, then the reading, with room over.
constexpr uint16_t kBandHoldMs = 600;
static_assert(kBandRingUpMs + kBandListenMs < kBandHoldMs, "each reading ends while its pitch still sounds");

constexpr size_t kBandCount = sizeof(kBandHz) / sizeof(kBandHz[0]);

// One held note per pitch, a table that outlives its playing, as devices::Play asks.
constexpr std::array<devices::sound::Note, kBandCount> BandNotes()
{
    std::array<devices::sound::Note, kBandCount> notes = {};
    for (size_t i = 0; i < kBandCount; ++i) {
        notes[i] = {devices::sound::Wave::kPulse50, kBandHz[i], 0, kBandHoldMs, 255};
    }
    return notes;
}
constexpr std::array<devices::sound::Note, kBandCount> kBandNotes = BandNotes();

void MeasureBand()
{
    devices::Silence();
    if (devices::StartListening(kBandSettleMs) != ESP_OK) {
        std::printf("sound band: the microphone did not answer\n");
        return;
    }
    float quiet = 0;
    float rms[kBandCount] = {};
    int peak = 0;
    float at_resonance = 0;
    esp_err_t err = devices::ReadLevel(kBandListenMs, &quiet, &peak);
    // The microphone is read without a break, so its buffer never overflows and every reading is of its own moment; what
    // it hears while the coil rings up and while the room goes still is read and dropped.
    float dropped = 0;
    for (size_t i = 0; i < kBandCount && err == ESP_OK; ++i) {
        devices::Play({&kBandNotes[i], 1});
        err = devices::ReadLevel(kBandRingUpMs, &dropped, &peak);
        if (err == ESP_OK) {
            err = devices::ReadLevel(kBandListenMs, &rms[i], &peak);
        }
        devices::Silence();
        if (err == ESP_OK) {
            err = devices::ReadLevel(kBandStillMs, &dropped, &peak);
        }
        if (kBandHz[i] == devices::sound::kResonanceHz) {
            at_resonance = rms[i];
        }
    }
    devices::StopListening();
    if (err != ESP_OK) {
        std::printf("sound band: the microphone stopped (%s)\n", esp_err_to_name(err));
        return;
    }
    std::printf("sound band: room %.1f rms\n", quiet);
    for (size_t i = 0; i < kBandCount; ++i) {
        const float db = at_resonance > 0 && rms[i] > 0 ? 20.0f * std::log10(rms[i] / at_resonance) : 0.0f;
        std::printf("sound band: %5u Hz  %8.1f rms  %+5.1f dB\n", static_cast<unsigned>(kBandHz[i]), rms[i], db);
    }
}

void SoundCommand(const char *arg)
{
    using devices::sound::kSounds;
    if (arg[0] == '\0') {
        for (const devices::sound::NamedSound &n : kSounds) {
            std::printf("sound %-16s %s, %s, %u ms\n", n.id, n.name, n.what,
                        static_cast<unsigned>(devices::sound::LengthMs(n.sound)));
        }
        return;
    }
    if (std::strcmp(arg, "band") == 0) {
        MeasureBand();
        return;
    }
    for (const devices::sound::NamedSound &n : kSounds) {
        if (std::strcmp(arg, n.id) == 0) {
            devices::Play(n.sound);
            std::printf("sound %s: %s, %s\n", n.id, n.name, n.what);
            return;
        }
    }
    std::printf("sound: no sound \"%s\" (try: sound)\n", arg);
}

// `heap`: internal RAM's free, its largest block and its low, since boot or since `heap mark` opened a window, and
// PSRAM's free and largest block. The low over a window is ESP-IDF's local minimum, so a stress walk reads the low its
// own loops reached (APP_ARCHITECTURE §11).
void HeapCommand(const char *arg)
{
    static bool s_window = false;
    if (std::strcmp(arg, "mark") == 0) {
        if (s_window) {
            heap_caps_monitor_local_minimum_free_size_stop();
        }
        s_window = heap_caps_monitor_local_minimum_free_size_start() == ESP_OK;
        std::printf("@heap mark %s\n", s_window ? "ok" : "failed");
        return;
    }
    std::printf("@heap internal_free=%u internal_largest=%u internal_least=%u since=%s psram_free=%u psram_largest=%u\n",
                static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
                static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)),
                static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)), s_window ? "mark" : "boot",
                static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)),
                static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM)));
}

// `stacks`: each task's stack never used, in bytes, and whether its stack is in internal RAM or PSRAM, one line a task
// (APP_ARCHITECTURE §11). The list is copied into PSRAM, so the word costs internal RAM nothing.
void StacksCommand()
{
#if configUSE_TRACE_FACILITY
    const UBaseType_t room = uxTaskGetNumberOfTasks() + 4;
    auto *tasks = static_cast<TaskStatus_t *>(
        heap_caps_malloc(room * sizeof(TaskStatus_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (tasks == nullptr) {
        std::printf("@stacks none\n");
        return;
    }
    const UBaseType_t count = uxTaskGetSystemState(tasks, room, nullptr);
    for (UBaseType_t i = 0; i < count; ++i) {
        std::printf("@stack %s free=%u where=%s priority=%u\n", tasks[i].pcTaskName,
                    static_cast<unsigned>(tasks[i].usStackHighWaterMark),
                    esp_ptr_external_ram(tasks[i].pxStackBase) ? "psram" : "internal",
                    static_cast<unsigned>(tasks[i].uxCurrentPriority));
    }
    std::printf("@stacks end %u\n", static_cast<unsigned>(count));
    heap_caps_free(tasks);
#else
    std::printf("@stacks off\n");
#endif
}

// The console's line gathers and drops by console_line.h's rules; it is wiped after each command and each drop, so a
// key sent by a bench word does not stay in this task's stack (SECRETS §5).
void ConsoleTask(void *)
{
    console_line::Line gathered;
    const char *const line = gathered.text;
    for (;;) {
        uint8_t c = 0;
        if (uart_read_bytes(UART_NUM_0, &c, 1, portMAX_DELAY) != 1) {
            continue;
        }
        const console_line::Step step = console_line::Feed(gathered, c);
        if (step == console_line::Step::kMore) {
            continue;
        }
        if (step == console_line::Step::kDropped) {
            mbedtls_platform_zeroize(gathered.text, sizeof gathered.text);
            ESP_LOGW(kTag, "console: a line past %u characters dropped",
                     static_cast<unsigned>(console_line::kBytes - 1));
            continue;
        }
        RunLine(line);
        mbedtls_platform_zeroize(gathered.text, sizeof gathered.text);
    }
}

// A kReady step: what started the board, read once at kReady from the chip's reset reason and, on a power-on, the RTC's
// flag and USB, and logged for the boot check (started_by.h).
void NoteStart()
{
    using started_by::Reset;
    const esp_reset_reason_t reason = esp_reset_reason();
    const Reset reset = reason == ESP_RST_POWERON     ? Reset::kPowerOn
                        : reason == ESP_RST_DEEPSLEEP ? Reset::kDeepSleep
                                                      : Reset::kOther;
    const bool power_on = reset == Reset::kPowerOn;
    ESP_LOGI(kTag, "started by: %s",
             started_by::Cause(reset, power_on && devices::RtcStartedBoard(), power_on && board::UsbPresent()));
}

// A kReady step: the console reads once every feature's words are registered and the screens are up.
void StartConsole()
{
    if (uart_driver_install(UART_NUM_0, 256, 0, 0, nullptr, 0) != ESP_OK) {
        ESP_LOGW(kTag, "console: UART0 driver did not start; no commands");
        return;
    }
    // Its stack internal: features' words run here, and clock set, welcome unset and gemini key write NVS
    // (APP_ARCHITECTURE §11).
    if (xTaskCreate(ConsoleTask, "bench_console", 4096, nullptr, 2, nullptr) != pdPASS) {
        ESP_LOGE(kTag, "console: no memory for its task; no commands");
        return;
    }
    ESP_LOGI(kTag, "console ready: key, sound, shot, help");
}

}  // namespace

// One line, a word and its argument: the console's own words, then a feature's. Public so the host test (tests/host/bench_console_test.cpp) runs the words the
// console task would, with no UART.
void RunLine(const char *line)
{
    if (std::strcmp(line, "shot") == 0) {
        SendShot();
    } else if (std::strncmp(line, "key ", 4) == 0) {
        PressKeys(line + 4);
    } else if (std::strcmp(line, "sound") == 0 || std::strncmp(line, "sound ", 6) == 0) {
        SoundCommand(line[5] == ' ' ? line + 6 : "");
    } else if (std::strcmp(line, "heap") == 0 || std::strncmp(line, "heap ", 5) == 0) {
        HeapCommand(line[4] == ' ' ? line + 5 : "");
    } else if (std::strcmp(line, "stacks") == 0) {
        StacksCommand();
    } else if (std::strcmp(line, "help") == 0) {
        std::printf("commands: key up|down|ok|hold [n], key chord, key double, sound [name|band], shot, heap [mark], "
                    "stacks, help");
        for (size_t i = 0; i < app_hooks::ConsoleWordCount(); ++i) {
            std::printf(", %s", app_hooks::ConsoleWord(i));  // the words a feature added (app_hooks::OnConsoleWord)
        }
        std::printf("\n");
    } else if (line[0] != '\0' && !app_hooks::RunConsoleWord(line)) {
        // The first word only: the rest of a line may be a secret meant for a word this build lacks (SECRETS §7).
        ESP_LOGW(kTag, "console: unknown command \"%.*s\" (try: help)", static_cast<int>(std::strcspn(line, " ")), line);
    }
}

void Install()
{
    app_hooks::OnBoot(app_hooks::Phase::kReady, NoteStart);
    app_hooks::OnBoot(app_hooks::Phase::kReady, StartConsole);
}

}  // namespace bench_console
