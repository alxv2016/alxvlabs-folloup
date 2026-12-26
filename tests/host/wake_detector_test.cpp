// The wake word's detector on the host (components/wake_word/wake_word.cpp; WAKE_WORD §2, §9.1, §10), compiled as it
// is against fakes of TensorFlow Lite Micro and the micro frontend (tests/host/stubs/services/tensorflow/…,
// frontend.h): what the detector itself decides, with no model run. Start() sets the frontend up as microWakeWord
// trains it, puts the arena in PSRAM, copies a model that is not 16-byte aligned, and on any failure keeps nothing
// and logs once a streak; Feed() fills the model's input a frame at a time and infers once a stride, the trigger's
// warm-up and refractory counted in inferences from the step and the stride; a cutoff over 1 hears nothing and scores
// every window; Stop() frees every part once. The model's own decisions are wake_logic_test.cpp's; the pack's file is
// wake_model_pack_test.cpp's. Run: bash tests/host/run.sh wake_detector
// host-sources: components/wake_word/wake_word.cpp

#include <cstdio>
#include <cstring>
#include <set>
#include <string>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "frontend.h"
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "wake_logic.h"
#include "wake_word.h"
#include "../../components/wake_word/wake_model.h"

namespace {

int failures = 0;
int checks = 0;

void Check(bool ok, const char *what)
{
    ++checks;
    if (!ok) {
        ++failures;
        std::printf("FAIL  %s\n", what);
    }
}

// The pack's settings, as hey_sticky.json gives them, on a stand-in flatbuffer the fake never reads.
alignas(16) uint8_t g_flatbuffer[64] = {1, 2, 3, 4, 5, 6, 7, 8};
wake_word::Model g_model{g_flatbuffer, sizeof(g_flatbuffer), "Hey Sticky", 0.9f, 5, 30000, 10};

// Every aligned allocation and every free the detector makes, and an allocation it should be refused.
struct Alloc {
    size_t alignment;
    size_t size;
    uint32_t caps;
};
Alloc g_last_alloc{};
int g_allocs = 0;
bool g_refuse_alloc = false;
std::set<void *> g_freed;
int g_error_lines = 0;
std::string g_last_line;

bool HearAlloc(size_t alignment, size_t size, uint32_t caps)
{
    g_last_alloc = Alloc{alignment, size, caps};
    ++g_allocs;
    return !g_refuse_alloc;
}

void HearFree(void *p)
{
    if (p != nullptr) {
        g_freed.insert(p);
    }
}

void HearLog(const char *tag, const char *line)
{
    if (std::strcmp(tag, "wake_word") == 0) {
        g_last_line = line;
        // The failures are the lines that name a size, a version or a type in brackets; the start's own line names none.
        if (std::strchr(line, '(') != nullptr) {
            ++g_error_lines;
        }
    }
}

constexpr size_t kFrame = 160;    // the fake frontend's step: 10 ms at 16 kHz
constexpr size_t kStride = 3;     // the fake model's input: [1, 3, 40]
int16_t g_pcm[kFrame * kStride] = {};

// Feeds `n` inferences' worth of audio, one inference at a time; the 1-based inference the phrase was heard at, the
// first, or 0.
int FeedInferences(int n, int *heard_count = nullptr)
{
    int first = 0;
    for (int i = 1; i <= n; ++i) {
        if (wake_word::Feed(g_pcm, kFrame * kStride)) {
            first = first == 0 ? i : first;
            if (heard_count != nullptr) {
                ++*heard_count;
            }
        }
    }
    return first;
}

// The fakes as a good model and frontend leave them, the detector stopped.
void Reset()
{
    wake_word::Stop();
    fake_tflm::g_version = TFLITE_SCHEMA_VERSION;
    fake_tflm::g_allocate_fails = false;
    fake_tflm::g_invoke_status = kTfLiteOk;
    fake_tflm::g_input.type = kTfLiteInt8;
    fake_tflm::g_input_dims = TfLiteIntArray{3, {1, static_cast<int>(kStride), 40, 0}};
    fake_tflm::g_output.type = kTfLiteUInt8;
    fake_tflm::g_output.params = TfLiteQuantizationParams{1.f / 256.f, 0};
    fake_tflm::g_output_q = 0;
    fake_frontend::g_populate_fails = false;
    fake_frontend::g_value = 0;
    g_model.data = g_flatbuffer;
    g_model.size = sizeof(g_flatbuffer);
    g_refuse_alloc = false;
    g_freed.clear();
}

void TestNoModel()
{
    g_model.data = nullptr;
    const int allocs = g_allocs;
    const int built = fake_tflm::g_constructed;
    Check(!wake_word::Available(), "no model: not available");
    Check(!wake_word::Start(), "no model: Start() refuses");
    Check(!wake_word::Running(), "no model: nothing runs");
    Check(g_allocs == allocs && fake_tflm::g_constructed == built, "no model: no arena and no interpreter");
    Check(!wake_word::Feed(g_pcm, kFrame), "no model: Feed() hears nothing");
    Reset();
}

void TestStart()
{
    Check(wake_word::Available(), "a model: available");
    Check(std::strcmp(wake_word::Phrase(), "Hey Sticky") == 0, "the phrase is the model's");
    Check(wake_word::Start(), "Start() succeeds");
    Check(wake_word::Running(), "the detector runs");
    Check(g_last_alloc.size == 30000 && g_last_alloc.alignment == 16, "the arena is the manifest's size, 16-byte aligned");
    Check((g_last_alloc.caps & MALLOC_CAP_SPIRAM) != 0 && (g_last_alloc.caps & MALLOC_CAP_INTERNAL) == 0,
          "the arena is in PSRAM, never internal RAM (WAKE_WORD §3)");
    Check(fake_tflm::g_arena_size == 30000 && fake_tflm::g_arena != nullptr, "the allocator is given the arena");
    Check(fake_tflm::g_model_seen == g_flatbuffer, "an aligned model is read in place, not copied");
    Check(fake_tflm::g_variables == 20, "the streaming model's 20 resource variables");
    Check(fake_tflm::g_ops_added == 13, "the 13 operators of a microWakeWord v2 model");
    const FrontendConfig &c = fake_frontend::g_config;
    Check(c.window.size_ms == 30 && c.window.step_size_ms == 10, "the frontend: a 30 ms window every manifest step");
    Check(c.filterbank.num_channels == 40 && c.filterbank.lower_band_limit == 125.f &&
              c.filterbank.upper_band_limit == 7500.f,
          "the frontend: 40 channels from 125 to 7,500 Hz");
    Check(c.pcan_gain_control.enable_pcan == 1 && c.log_scale.enable_log == 1 && c.log_scale.scale_shift == 6,
          "the frontend: PCAN gain and the log scale, as microWakeWord trains");
    Check(fake_frontend::g_sample_rate == 16000, "the frontend at the microphone's 16 kHz");
    const wake_word::Stats s = wake_word::GetStats();
    Check(s.arena_used == 26540 && s.arena_bytes == 30000 && s.stride == kStride && s.inferences == 0,
          "the stats: the arena used of its size, the stride, no inference yet");
    Check(g_last_line.find("\"Hey Sticky\"") != std::string::npos, "the start is logged with the phrase");

    const int built = fake_tflm::g_constructed;
    const int allocs = g_allocs;
    Check(wake_word::Start(), "a second Start() while running says yes");
    Check(fake_tflm::g_constructed == built && g_allocs == allocs, "a second Start() keeps the running detector's own");
    Reset();
    wake_word::Start();
    Check(fake_tflm::g_ops_added == 13, "the operators are added once for the firmware's life");
    Reset();
}

void TestFeed()
{
    wake_word::Start();
    fake_frontend::g_value = 1000;
    const int invokes = fake_tflm::g_invokes;
    Check(!wake_word::Feed(g_pcm, kFrame * 2), "two frames: nothing heard");
    Check(fake_tflm::g_invokes == invokes, "two frames of a stride of three: no inference yet");
    wake_word::Feed(g_pcm, kFrame);
    Check(fake_tflm::g_invokes == invokes + 1, "the third frame completes the stride: one inference");
    const int8_t q = wake_word::QuantizeFeature(1000, fake_tflm::g_input.params.scale, fake_tflm::g_input.params.zero_point);
    Check(fake_tflm::g_input_data[0] == q && fake_tflm::g_input_data[2 * 40 + 39] == q,
          "each frame's 40 features are quantized into its slot of the input");
    wake_word::Feed(g_pcm, 100);
    wake_word::Feed(g_pcm, 60);
    Check(fake_tflm::g_invokes == invokes + 1, "a frame split across two blocks counts once");
    Check(wake_word::GetStats().inferences == 1, "the stats count the inference");
    Reset();
}

// Stride 3 at a 10 ms step is an inference every 30 ms: a warm-up of 1,000 ms is 33 inferences, and so is the
// refractory second. A window of 5 then fills, so the phrase held is heard at the 38th and again at the 76th.
void TestTrigger()
{
    wake_word::Start();
    fake_tflm::g_output_q = 255;  // 255/256, about 0.996
    int heard = 0;
    Check(FeedInferences(37, &heard) == 0, "nothing heard in the warm-up and the window's filling");
    Check(FeedInferences(1, &heard) == 1, "heard at the 38th inference: 33 of warm-up, then a window of 5");
    Check(FeedInferences(37, &heard) == 0, "nothing heard in the refractory 33 and the window's filling again");
    Check(FeedInferences(1, &heard) == 1, "heard again at the 76th");
    const wake_word::Stats s = wake_word::GetStats();
    Check(s.heard == 2 && heard == 2, "the stats count both detections");
    Check(s.heard_mean_pm == 996, "the detection's mean, per mille");
    char window[96];
    wake_word::HeardWindowText(window, sizeof(window));
    Check(std::strcmp(window, "996,996,996,996,996") == 0, "the detection's window, oldest first");
    Check(wake_word::TakePeak() == 996 && wake_word::TakePeak() == 0, "the peak probability, then cleared");
    Reset();
}

void TestMeasureCutoff()
{
    wake_word::Start(2.f);
    fake_tflm::g_output_q = 255;
    int heard = 0;
    FeedInferences(100, &heard);
    Check(heard == 0, "a cutoff over 1 hears nothing");
    Check(wake_word::TakePeakMean() == 996, "and still scores every full window's mean");
    Reset();
}

void TestOutputTypes()
{
    fake_tflm::g_output.type = kTfLiteInt8;
    fake_tflm::g_output.params = TfLiteQuantizationParams{1.f / 256.f, -128};
    wake_word::Start();
    fake_tflm::g_output_q = 127;  // (127 + 128) / 256
    Check(FeedInferences(38) == 38, "an int8 output with its zero point is heard as a uint8 one");
    Reset();
    wake_word::Start();
    fake_tflm::g_output_q = 255;
    fake_tflm::g_invoke_status = kTfLiteError;
    Check(FeedInferences(50) == 0, "a failed inference hears nothing");
    Check(wake_word::GetStats().inferences == 50, "and is still counted");
    Reset();
}

void TestUnaligned()
{
    g_model.data = g_flatbuffer + 1;
    g_model.size = sizeof(g_flatbuffer) - 1;
    Check(wake_word::Start(), "an unaligned model starts");
    const uint8_t *seen = static_cast<const uint8_t *>(fake_tflm::g_model_seen);
    Check(seen != g_flatbuffer + 1 && reinterpret_cast<uintptr_t>(seen) % 16 == 0,
          "an unaligned model is read from a 16-byte aligned copy");
    Check(std::memcmp(seen, g_flatbuffer + 1, sizeof(g_flatbuffer) - 1) == 0, "the copy is the model whole");
    wake_word::Stop();
    Check(g_freed.count(const_cast<uint8_t *>(seen)) == 1, "Stop() frees the copy");
    Reset();
    // No memory for the copy: refused before TFLM sees a byte, and logged.
    wake_word::Start();  // a streak runs until a start succeeds: start after one
    Reset();
    g_model.data = g_flatbuffer + 1;
    g_model.size = sizeof(g_flatbuffer) - 1;
    g_refuse_alloc = true;
    fake_tflm::g_model_seen = nullptr;
    const int built = fake_tflm::g_constructed, errors = g_error_lines;
    Check(!wake_word::Start() && !wake_word::Running(), "no memory for the aligned copy: Start() refuses");
    Check(fake_tflm::g_model_seen == nullptr && fake_tflm::g_constructed == built, "no memory for the copy: TFLM never reads the model");
    Check(g_error_lines == errors + 1, "no memory for the copy: logged");
    Reset();
}

// Every failed start keeps nothing: no interpreter left built, the frontend freed if it was set up, the arena freed.
void CheckNothingKept(const char *when, int built, int destroyed, int populated, int freed)
{
    std::string w = when;
    Check(!wake_word::Running(), (w + ": nothing runs").c_str());
    Check(fake_tflm::g_constructed - built == fake_tflm::g_destroyed - destroyed,
          (w + ": every interpreter built is destroyed").c_str());
    Check(fake_frontend::g_populated - populated == fake_frontend::g_freed - freed,
          (w + ": the frontend is freed if it was set up").c_str());
    Check(fake_tflm::g_arena == nullptr || g_freed.count(fake_tflm::g_arena) == 1 || g_refuse_alloc,
          (w + ": the arena is freed").c_str());
}

void TestFailures()
{
    struct Case {
        const char *name;
        void (*set)();
    };
    const Case cases[] = {
        {"a schema not TFLM's", [] { fake_tflm::g_version = 2; }},
        {"no memory for the arena", [] { g_refuse_alloc = true; }},
        {"no memory for the frontend", [] { fake_frontend::g_populate_fails = true; }},
        {"tensors that do not fit", [] { fake_tflm::g_allocate_fails = true; }},
        {"an input of 32 features", [] { fake_tflm::g_input_dims.data[2] = 32; }},
        {"a uint8 input", [] { fake_tflm::g_input.type = kTfLiteUInt8; }},
        {"a float output", [] { fake_tflm::g_output.type = kTfLiteFloat32; }},
    };
    for (const Case &c : cases) {
        // A streak runs until a start succeeds, whatever failed: each case starts after one.
        wake_word::Start();
        Reset();
        fake_tflm::g_arena = nullptr;
        c.set();
        const int built = fake_tflm::g_constructed, destroyed = fake_tflm::g_destroyed;
        const int populated = fake_frontend::g_populated, freed = fake_frontend::g_freed;
        const int errors = g_error_lines;
        Check(!wake_word::Start(), (std::string(c.name) + ": Start() refuses").c_str());
        CheckNothingKept(c.name, built, destroyed, populated, freed);
        Check(g_error_lines == errors + 1, (std::string(c.name) + ": logged").c_str());
        Check(!wake_word::Start() && g_error_lines == errors + 1,
              (std::string(c.name) + ": logged once a streak, as the listener retries each second").c_str());
        Reset();
        // A start that succeeds ends the streak, so the next failure is logged again.
        wake_word::Start();
        Reset();
        c.set();
        wake_word::Start();
        Check(g_error_lines == errors + 2, (std::string(c.name) + ": logged again after a start").c_str());
        Reset();
    }
}

void TestStop()
{
    wake_word::Start();
    uint8_t *arena = fake_tflm::g_arena;
    const int destroyed = fake_tflm::g_destroyed, freed = fake_frontend::g_freed;
    wake_word::Stop();
    Check(!wake_word::Running(), "Stop(): nothing runs");
    Check(fake_tflm::g_destroyed == destroyed + 1, "Stop(): the interpreter is destroyed");
    Check(fake_frontend::g_freed == freed + 1, "Stop(): the frontend is freed");
    Check(g_freed.count(arena) == 1, "Stop(): the arena is freed");
    const int invokes = fake_tflm::g_invokes;
    Check(!wake_word::Feed(g_pcm, kFrame * kStride) && fake_tflm::g_invokes == invokes, "Feed() after Stop(): no inference");
    const size_t frees = g_freed.size();
    wake_word::Stop();
    Check(fake_tflm::g_destroyed == destroyed + 1 && fake_frontend::g_freed == freed + 1 && g_freed.size() == frees,
          "a second Stop() frees nothing twice");
    Reset();
}

}  // namespace

namespace wake_word {
const Model &PackModel()
{
    return g_model;
}
}  // namespace wake_word

int main()
{
    host_stub::g_aligned_alloc = HearAlloc;
    host_stub::g_free = HearFree;
    host_stub::g_log_hook = HearLog;
    TestNoModel();
    TestStart();
    TestFeed();
    TestTrigger();
    TestMeasureCutoff();
    TestOutputTypes();
    TestUnaligned();
    TestFailures();
    TestStop();
    std::printf("wake_detector: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
