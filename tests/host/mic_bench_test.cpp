// Host test of the microphone's bench words (components/folloup/mic_bench.cpp), slice 3 of the port, on the computer
// with no board: the `mic` console word against stand-ins for the microphone, the archive and the keys. It checks that
// `mic record` takes the microphone through its claim, prints its numbered lines and lets the microphone go only when it
// was granted it; that a microphone held by another is refused; that `mic dump` frames the run it holds and
// `mic dump <id>` a saved recording or says there is none; that `mic hold` holds OK for its length and refuses one out of
// bounds; and that `mic` prints the status (FOLLOUP_UI_PORT §19, The microphone's bench words).
// host-sources: components/folloup/mic_bench.cpp components/app_hooks/app_hooks.cpp
// host-sources: components/recording_service/recording_service.cpp
// Build and run: bash tests/host/run.sh mic_bench

#include <unistd.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "app_hooks.h"
#include "freertos/task.h"
#include "lvgl_display.h"
#include "microphone_service.h"
#include "recording_archive_service.h"
#include "recording_service.h"

#include "../../components/folloup/mic_bench.h"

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

bool Has(const std::string &text, const std::string &part)
{
    return text.find(part) != std::string::npos;
}

// The microphone: a claim, the settle, and reads that serve a fixed signal.
bool s_claimed = false;
int s_enables = 0;
int s_disables = 0;
int s_discards = 0;
int s_reads = 0;

// The keys and the archive.
int s_presses = 0;
lvgl_display::Button s_pressed = lvgl_display::Button::kUp;
bool s_pressed_hold = false;
uint32_t s_pressed_ms = 0;
std::string s_loaded_id;
size_t s_saved_samples = 0;  // the saved recording LoadClip reads, 0 for none

BaseType_t RunInline(void (*task)(void *), const char *, void *arg)
{
    task(arg);
    return pdPASS;
}

// Runs one console line and returns what it printed.
std::string Run(const char *line)
{
    std::fflush(stdout);
    FILE *out = std::tmpfile();
    const int saved = dup(STDOUT_FILENO);
    dup2(fileno(out), STDOUT_FILENO);
    const bool ran = app_hooks::RunConsoleWord(line);
    std::fflush(stdout);
    dup2(saved, STDOUT_FILENO);
    close(saved);
    std::string text;
    std::rewind(out);
    char chunk[512];
    size_t n = 0;
    while ((n = std::fread(chunk, 1, sizeof chunk, out)) > 0) {
        text.append(chunk, n);
    }
    std::fclose(out);
    Check(ran, std::string("the console takes \"") + line + "\"");
    return text;
}

}  // namespace

// The ROM's CRC-32: the zlib one, chained.
uint32_t esp_rom_crc32_le(uint32_t crc, const uint8_t *buf, uint32_t len)
{
    crc = ~crc;
    for (uint32_t i = 0; i < len; ++i) {
        crc ^= buf[i];
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1) ^ (0xEDB88320U & (0U - (crc & 1U)));
        }
    }
    return ~crc;
}

namespace microphone_service {
esp_err_t Init() { return ESP_OK; }
bool IsInitialized() { return true; }
esp_err_t Enable()
{
    if (s_claimed) {
        return ESP_ERR_INVALID_STATE;
    }
    s_claimed = true;
    ++s_enables;
    return ESP_OK;
}
esp_err_t Disable()
{
    ++s_disables;
    s_claimed = false;
    return ESP_OK;
}
esp_err_t ReadSamples(int16_t *dest, size_t sample_count, size_t *samples_read, uint32_t)
{
    for (size_t i = 0; i < sample_count; ++i) {
        dest[i] = static_cast<int16_t>((i % 2) == 0 ? 1000 : -1000);
    }
    *samples_read = sample_count;
    ++s_reads;
    return ESP_OK;
}
uint8_t CalculateLevelPercent(const int16_t *, size_t) { return 3; }
uint8_t LastInputLevelPercent() { return 3; }
void LogDebugStatus() {}
bool IsEnabled() { return s_claimed; }
esp_err_t DiscardMs(uint32_t)
{
    ++s_discards;
    return ESP_OK;
}
}  // namespace microphone_service

namespace recording_service {
void LogDebugStatus() {}
}  // namespace recording_service

namespace recording_archive_service {
recording_service::RecordedClipPtr LoadClip(const std::string &recording_id)
{
    s_loaded_id = recording_id;
    if (s_saved_samples == 0) {
        return nullptr;
    }
    recording_service::RecordedClip::Chunk chunk(s_saved_samples, 7);
    recording_service::RecordedClip::ChunkList chunks;
    chunks.push_back(std::move(chunk));
    return std::make_shared<recording_service::RecordedClip>(16000, s_saved_samples, std::move(chunks));
}
}  // namespace recording_archive_service

namespace lvgl_display {
void PressButton(Button button, bool hold, uint32_t hold_ms)
{
    ++s_presses;
    s_pressed = button;
    s_pressed_hold = hold;
    s_pressed_ms = hold_ms;
}
}  // namespace lvgl_display

namespace {

void TestRecord()
{
    const std::string out = Run("mic record 500");
    Check(s_enables == 1 && s_discards == 1 && s_disables == 1 && !s_claimed,
          "mic record takes the microphone, drops the settle, and lets it go once");
    Check(Has(out, "mic: recording #1\n") && Has(out, "mic: recorded #1 8000 samples in 500 ms") &&
              Has(out, "mic: ready #1\n"),
          "its lines carry run 1 and 8000 samples for 500 ms (" + out + ")");
    Check(out.find("mic: recording #1") < out.find("mic: recorded #1") &&
              out.find("mic: recorded #1") < out.find("mic: ready #1"),
          "recording, recorded, then ready");

    const std::string dump = Run("mic dump");
    Check(dump.rfind("@mic begin 8000 16000 #1\n", 0) == 0 && Has(dump, "@mic end "),
          "mic dump frames the run it holds (" + dump.substr(0, 40) + ")");

    s_claimed = true;  // a listener holds the microphone
    const int disables = s_disables;
    const std::string busy = Run("mic record 500");
    Check(Has(busy, "mic: busy: the microphone is open already") && s_disables == disables && s_claimed,
          "a microphone held by another is refused, and never let go for it");
    Check(Has(busy, "mic: ready #2\n"), "the refused run still ends with its ready line");
    s_claimed = false;

    const std::string bad = Run("mic record 20000");
    Check(Has(bad, "mic: failed #3: record needs a whole number of milliseconds, 500 to 10000") &&
              Has(bad, "mic: ready #3\n"),
          "a length out of bounds fails with its bounds");
}

void TestDumpSaved()
{
    s_saved_samples = 0;
    Check(Run("mic dump rec_none") == "mic: no recording rec_none\n" && s_loaded_id == "rec_none",
          "a recording the card does not hold: said so");
    s_saved_samples = 1600;
    const std::string dump = Run("mic dump rec_31_401725");
    Check(s_loaded_id == "rec_31_401725" && dump.rfind("@mic begin 1600 16000 #0\n", 0) == 0 && Has(dump, "@mic end "),
          "a saved recording is framed as run 0 (" + dump.substr(0, 40) + ")");
    s_saved_samples = 0;
}

void TestHold()
{
    const std::string out = Run("mic hold 1500");
    Check(s_presses == 1 && s_pressed == lvgl_display::Button::kOk && s_pressed_hold && s_pressed_ms == 1500,
          "mic hold holds OK for its length");
    Check(out == "mic: holding 1500 ms\nmic: held 1500 ms\n", "holding, then held (" + out + ")");
    for (const char *line : {"mic hold 900", "mic hold 13000", "mic hold", "mic hold 2s"}) {
        const std::string refused = Run(line);
        Check(s_presses == 1 && Has(refused, "mic: hold needs a whole number of milliseconds, 1100 to 12000"),
              std::string("refused with its bounds, no press: ") + line);
    }
}

void TestStatus()
{
    const std::string out = Run("mic");
    Check(Has(out, "mic: enabled 0, buffer 8000 samples, capture idle, runs 3"),
          "mic prints the microphone, the buffer, the capture and the runs (" + out + ")");
}

}  // namespace

int main()
{
    host_stub::g_task_create = RunInline;
    folloup::mic_bench::Install();
    TestRecord();
    TestDumpSaved();
    TestHold();
    TestStatus();
    std::printf("mic bench test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
