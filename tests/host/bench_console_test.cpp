// Host test of the bench console's words (components/bench_console/bench_console.cpp), with no board and no UART: the
// words a bench script types run through bench_console::RunLine, the one line the console task runs, against stand-ins
// for what they call — lvgl_display's Lock and GlassFrame and its Press* (which record what was pressed), the buzzer and
// the microphone (devices::), and the feature words (app_hooks, the real source). It checks `key up|down|ok|hold [n]` and
// its count, `key chord`, `key double` (FOLLOUP_APP §19, The lock screen), the usage line for a bad key word, `shot`'s
// framing and checksum, `sound`, `sound <name>` and `sound band`, `help` with a feature's word, an unknown word (named by
// its first word alone, never the rest of the line: SECRETS §7), and the boot's two steps.
// host-sources: components/bench_console/bench_console.cpp components/app_hooks/app_hooks.cpp
// Build and run: bash tests/host/run.sh bench_console

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <unistd.h>
#include <vector>

#include "app_hooks.h"
#include "board.h"
#include "devices.h"
#include "esp_log.h"
#include "freertos/task.h"
#include "lvgl_display.h"

namespace bench_console {
void RunLine(const char *line);
void Install();
}  // namespace bench_console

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

// What the stand-ins were asked.
struct Press {
    lvgl_display::Button button;
    bool hold;
};
std::vector<Press> s_presses;
int s_chords = 0;
int s_doubles = 0;
int s_delays = 0;  // the waits between presses, in vTaskDelay calls
std::vector<std::string> s_played;
std::vector<std::string> s_log;
uint8_t s_frame[800 * 480 / 8] = {};
bool s_has_frame = true;
bool s_mic_answers = true;
int s_demo_runs = 0;
std::string s_demo_arg;

}  // namespace

namespace lvgl_display {
bool Lock(uint32_t) { return true; }
void Unlock() {}
const uint8_t *GlassFrame() { return s_has_frame ? s_frame : nullptr; }
void PressButton(Button button, bool hold, uint32_t) { s_presses.push_back({button, hold}); }
void PressChord() { ++s_chords; }
void PressOkTwice() { ++s_doubles; }
}  // namespace lvgl_display

namespace devices {
void Play(const sound::Sound &sound) { s_played.push_back("sound of " + std::to_string(sound::LengthMs(sound)) + " ms"); }
void Silence() { s_played.push_back("silence"); }
esp_err_t StartListening(uint32_t) { return s_mic_answers ? ESP_OK : ESP_FAIL; }
esp_err_t ReadLevel(uint32_t, float *rms, int *peak)
{
    *rms = 100.0f;
    *peak = 1000;
    return ESP_OK;
}
void StopListening() {}
bool RtcStartedBoard() { return false; }
}  // namespace devices

namespace board {
bool UsbPresent() { return true; }
}  // namespace board

namespace {

void DemoWord(const char *arg)
{
    ++s_demo_runs;
    s_demo_arg = arg == nullptr ? "(none)" : arg;
}

// Runs a line and returns what it printed to stdout.
std::string Run(const char *line)
{
    std::fflush(stdout);
    char path[] = "/tmp/bench_console_test_XXXXXX";
    const int fd = mkstemp(path);
    const int saved = dup(STDOUT_FILENO);
    dup2(fd, STDOUT_FILENO);
    bench_console::RunLine(line);
    std::fflush(stdout);
    dup2(saved, STDOUT_FILENO);
    close(saved);
    std::string out;
    char buf[4096];
    lseek(fd, 0, SEEK_SET);
    for (ssize_t n; (n = read(fd, buf, sizeof buf)) > 0;) {
        out.append(buf, static_cast<size_t>(n));
    }
    close(fd);
    unlink(path);
    return out;
}

void Reset()
{
    s_presses.clear();
    s_chords = s_doubles = s_delays = 0;
    s_played.clear();
    s_log.clear();
}

bool Has(const std::string &text, const char *part) { return text.find(part) != std::string::npos; }

constexpr const char *kKeyUsage = "key: up, down, ok or hold, and a count; or chord, or double\n";

// The buttons, with a count: one press each, a wait between the presses of a count, the count held to 1 to 20.
void TestKeys()
{
    using lvgl_display::Button;
    Reset();
    std::string out = Run("key up");
    Check(s_presses.size() == 1 && s_presses[0].button == Button::kUp && !s_presses[0].hold && out == "key up x1\n", "key up presses UP once (" + out + ")");
    Reset();
    out = Run("key down 3");
    Check(s_presses.size() == 3 && s_presses[2].button == Button::kDown && !s_presses[2].hold && out == "key down x3\n", "key down 3 presses DOWN three times (" + out + ")");
    Check(s_delays == 2, "with a wait out of a full refresh between presses, not after the last (" + std::to_string(s_delays) + ")");
    Reset();
    out = Run("key ok");
    Check(s_presses.size() == 1 && s_presses[0].button == Button::kOk && !s_presses[0].hold && out == "key ok x1\n", "key ok presses OK once");
    Reset();
    out = Run("key hold");
    Check(s_presses.size() == 1 && s_presses[0].button == Button::kOk && s_presses[0].hold && out == "key hold x1\n", "key hold holds OK");
    Reset();
    out = Run("key ok 99");
    Check(s_presses.size() == 20 && out == "key ok x20\n", "a count past 20 is held to 20 (" + out + ")");
    Reset();
    out = Run("key up 0");
    Check(s_presses.size() == 1 && out == "key up x1\n", "and a count of 0 to 1 (" + out + ")");
    Reset();
    out = Run("key down -4");
    Check(s_presses.size() == 1 && out == "key down x1\n", "and a negative one too (" + out + ")");
}

// The two words that press more than one key at once: the power chord and the double press.
void TestChordAndDouble()
{
    Reset();
    std::string out = Run("key chord");
    Check(s_chords == 1 && s_doubles == 0 && s_presses.empty() && out == "key chord\n", "key chord presses OK while UP is held, once (" + out + ")");
    Reset();
    out = Run("key chord 5");
    Check(s_chords == 1 && s_presses.empty(), "and takes no count");
    Reset();
    out = Run("key double");
    Check(s_doubles == 1 && s_chords == 0 && s_presses.empty() && out == "key double\n", "key double presses OK twice, once (" + out + ")");
    Reset();
    out = Run("key double 3");
    Check(s_doubles == 1 && s_presses.empty(), "and takes no count");
}

// A word that is no key, or none: the usage line, and nothing pressed.
void TestBadKey()
{
    Reset();
    std::string out = Run("key sideways");
    Check(out == kKeyUsage && s_presses.empty() && s_chords == 0 && s_doubles == 0, "an unknown key word prints the usage and presses nothing (" + out + ")");
    Reset();
    out = Run("key ");
    Check(out == kKeyUsage && s_presses.empty(), "a key word with no key prints the usage (" + out + ")");
    Reset();
    out = Run("key 3");
    Check(out == kKeyUsage && s_presses.empty(), "and so does a bare count (" + out + ")");
    Check(!Has(Run("key OK"), "x1"), "key words are lower case");
}

// CRC-32, as zlib's, to check the shot's framing against.
uint32_t Crc(const uint8_t *bytes, size_t n)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i) {
        crc ^= bytes[i];
        for (int b = 0; b < 8; ++b) {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}

void TestShot()
{
    Reset();
    std::memset(s_frame, 0xA5, sizeof s_frame);
    s_has_frame = true;
    const std::string out = Run("shot");
    char end[64];
    std::snprintf(end, sizeof end, "@shot end %u %08lx\n", static_cast<unsigned>(sizeof s_frame), static_cast<unsigned long>(Crc(s_frame, sizeof s_frame)));
    Check(out.rfind("@shot begin 800 480 mono1\n", 0) == 0, "a shot begins with its size and its format");
    Check(out.size() >= std::strlen(end) && out.compare(out.size() - std::strlen(end), std::string::npos, end) == 0, std::string("and ends with its byte count and checksum, ") + end);
    size_t lines = 0;
    for (size_t at = 0; (at = out.find("@shot ", at)) != std::string::npos; ++at) {
        ++lines;
    }
    Check(lines == 1000 + 2, "the 48,000 bytes go as 1,000 lines of 64 characters, between the two (" + std::to_string(lines) + ")");
    Check(Has(out, "@shot paWlpaWlpaWlpaWl"), "the first line is the frame's bytes as base64");
    s_has_frame = false;
    Check(Run("shot") == "@shot none\n", "with no frame the shot says none");
    s_has_frame = true;
}

void TestSound()
{
    Reset();
    std::string out = Run("sound");
    size_t lines = 0;
    for (size_t at = 0; (at = out.find("sound ", at)) != std::string::npos; ++at) {
        ++lines;
    }
    Check(lines == devices::sound::kSoundCount && s_played.empty(), "sound lists every sound and plays none (" + std::to_string(lines) + ")");
    Reset();
    const devices::sound::NamedSound &first = devices::sound::kSounds[0];
    out = Run((std::string("sound ") + first.id).c_str());
    Check(s_played.size() == 1 && Has(out, (std::string("sound ") + first.id + ": ").c_str()), "sound <name> plays that sound and says so (" + out + ")");
    Reset();
    out = Run("sound nonesuch");
    Check(out == "sound: no sound \"nonesuch\" (try: sound)\n" && s_played.empty(), "an unknown sound is named, and nothing plays (" + out + ")");
    Reset();
    s_mic_answers = false;
    out = Run("sound band");
    Check(out == "sound band: the microphone did not answer\n", "a microphone that does not answer ends the measure (" + out + ")");
    s_mic_answers = true;
    out = Run("sound band");
    size_t rows = 0;
    for (size_t at = 0; (at = out.find(" Hz ", at)) != std::string::npos; ++at) {
        ++rows;
    }
    Check(Has(out, "sound band: room 100.0 rms") && rows == 12 && Has(out, "+0.0 dB"), "and one that does gives the room and twelve pitches in dB (" + std::to_string(rows) + ")");
}

// help lists a feature's word; a word no one registered is named by its first word alone, in the log.
void TestHelpAndUnknown()
{
    Reset();
    std::string out = Run("help");
    Check(Has(out, "commands: key up|down|ok|hold [n], key chord, key double, sound [name|band], shot, heap [mark], stacks, help"), "help lists the console's own words");
    Check(Has(out, ", demo"), "and the words a feature added (" + out + ")");
    Check(out.back() == '\n', "on one line");
    Reset();
    Check(Run("demo arg words") .empty() && s_demo_runs == 1 && s_demo_arg == "arg words", "a feature's word runs with the rest of the line (" + s_demo_arg + ")");
    Check(Run("").empty() && Run("zzz secret-value").empty(), "an unknown word prints nothing to the console");
    Check(s_log.size() == 1 && Has(s_log[0], "unknown command \"zzz\"") && !Has(s_log[0], "secret"), "it is logged by its first word alone, never the rest of the line");
}

// heap reads internal RAM and PSRAM since boot, and since a mark once one is set; stacks needs the trace facility, which
// the computer lacks, and says so.
void TestHeapAndStacks()
{
    Reset();
    std::string out = Run("heap");
    Check(Has(out, "@heap internal_free=") && Has(out, "internal_largest=") && Has(out, "internal_least=") &&
              Has(out, "since=boot") && Has(out, "psram_free=") && Has(out, "psram_largest="),
          "heap prints internal RAM's free, largest and least since boot, and PSRAM's (" + out + ")");
    Check(Has(Run("heap mark"), "@heap mark ok"), "heap mark opens a window");
    Check(Has(Run("heap"), "since=mark"), "and heap then reads the low since the mark");
    Check(Has(Run("stacks"), "@stacks off"), "stacks says so when the trace facility is off");
}

// The boot's two steps: what started the board, and the console, which with no UART says so and stops.
void TestInstall()
{
    Reset();
    bench_console::Install();
    app_hooks::Seal();
    app_hooks::RunBoot(app_hooks::Phase::kReady);
    bool started = false;
    bool no_uart = false;
    for (const std::string &line : s_log) {
        started = started || Has(line, "started by: USB");
        no_uart = no_uart || Has(line, "UART0 driver did not start");
    }
    Check(started, "boot logs what started the board: USB, on a power-on with the cable in");
    Check(no_uart, "and a console with no UART says so and starts no task");
}

}  // namespace

int main()
{
    host_stub::g_task_delay = [](TickType_t ticks) {
        if (ticks == 1800) {
            ++s_delays;
        }
    };
    host_stub::g_log_hook = [](const char *, const char *line) { s_log.push_back(line); };
    app_hooks::OnConsoleWord("demo", DemoWord);
    TestKeys();
    TestChordAndDouble();
    TestBadKey();
    TestShot();
    TestSound();
    TestHelpAndUnknown();
    TestHeapAndStacks();
    TestInstall();
    std::printf("bench console: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
