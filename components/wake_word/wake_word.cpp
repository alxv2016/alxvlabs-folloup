// The wake word's detector (wake_word.h; WAKE_WORD §9), ported from Byte 90's with its logic kept: microWakeWord's
// front end as its training set it up, the model loaded 16-byte aligned with its 13 operators, the arena in PSRAM.
#include "wake_word.h"

#include <atomic>
#include <cstring>
#include <new>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "frontend.h"
#include "frontend_util.h"
#include "tensorflow/lite/micro/micro_allocator.h"
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/micro/micro_mutable_op_resolver.h"
#include "tensorflow/lite/micro/micro_resource_variable.h"
#include "tensorflow/lite/micro/schema/schema_generated.h"
#include "wake_logic.h"
#include "wake_model.h"

namespace wake_word {
namespace {

constexpr char kTag[] = "wake_word";
constexpr int kSampleHz = 16000;
constexpr size_t kFeatures = 40;        // the micro frontend's channels, as microWakeWord trains them
constexpr int kResourceVariables = 20;  // the streaming model's state, ESPHome's figure
constexpr uint32_t kWarmupMs = 1000;    // the model's state filling after Start()
constexpr uint32_t kRefractoryMs = 1000;

// The model's operators, read from its flatbuffer: a streaming microWakeWord v2 model's set.
using Resolver = tflite::MicroMutableOpResolver<13>;

Resolver g_resolver;
bool g_resolver_ready = false;

struct State {
    FrontendState frontend{};
    bool frontend_up = false;
    uint8_t *arena = nullptr;
    uint8_t *model_copy = nullptr;  // the model, copied only when the embedded one is not 16-byte aligned
    alignas(tflite::MicroInterpreter) uint8_t interpreter_mem[sizeof(tflite::MicroInterpreter)];
    tflite::MicroInterpreter *interpreter = nullptr;
    TfLiteTensor *input = nullptr;
    TfLiteTensor *output = nullptr;
    size_t stride = 0;
    size_t frame = 0;
    float input_scale = 1.f;
    int32_t input_zero_point = 0;
    Trigger trigger;
};

State g;
std::atomic<bool> g_running{false};
// A start's failure is logged once a streak — the listener retries each second — and the flag cleared by a start.
std::atomic<bool> g_failure_logged{false};
std::atomic<uint32_t> g_inferences{0};
std::atomic<uint32_t> g_heard{0};
std::atomic<uint32_t> g_infer_us{0};
std::atomic<uint32_t> g_infer_worst_us{0};
std::atomic<uint32_t> g_feature_us{0};
std::atomic<uint32_t> g_heard_mean_pm{0};
std::atomic<uint32_t> g_peak_pm{0};
std::atomic<uint32_t> g_peak_mean_pm{0};
std::atomic<uint32_t> g_arena_used{0};
std::atomic<uint32_t> g_arena_bytes{0};

void AddOperators()
{
    if (g_resolver_ready) {
        return;
    }
    g_resolver.AddCallOnce();
    g_resolver.AddVarHandle();
    g_resolver.AddReadVariable();
    g_resolver.AddAssignVariable();
    g_resolver.AddReshape();
    g_resolver.AddConcatenation();
    g_resolver.AddStridedSlice();
    g_resolver.AddConv2D();
    g_resolver.AddDepthwiseConv2D();
    g_resolver.AddSplitV();
    g_resolver.AddFullyConnected();
    g_resolver.AddLogistic();
    g_resolver.AddQuantize();
    g_resolver_ready = true;
}

// microWakeWord's frontend, as its training sets it up: a 30 ms window every step, 40 channels from 125 to 7,500 Hz,
// noise reduction, PCAN gain and a log scale.
bool StartFrontend(uint32_t step_ms)
{
    FrontendConfig config;
    FrontendFillConfigWithDefaults(&config);
    config.window.size_ms = 30;
    config.window.step_size_ms = step_ms;
    config.filterbank.num_channels = kFeatures;
    config.filterbank.lower_band_limit = 125.f;
    config.filterbank.upper_band_limit = 7500.f;
    config.noise_reduction.smoothing_bits = 10;
    config.noise_reduction.even_smoothing = 0.025f;
    config.noise_reduction.odd_smoothing = 0.06f;
    config.noise_reduction.min_signal_remaining = 0.05f;
    config.pcan_gain_control.enable_pcan = 1;
    config.pcan_gain_control.strength = 0.95f;
    config.pcan_gain_control.offset = 80.f;
    config.pcan_gain_control.gain_bits = 21;
    config.log_scale.enable_log = 1;
    config.log_scale.scale_shift = 6;
    if (!FrontendPopulateState(&config, &g.frontend, kSampleHz)) {
        return false;
    }
    g.frontend_up = true;
    return true;
}

void RecordMax(std::atomic<uint32_t> &slot, uint32_t value)
{
    uint32_t seen = slot.load(std::memory_order_relaxed);
    while (value > seen && !slot.compare_exchange_weak(seen, value, std::memory_order_relaxed)) {
    }
}

uint32_t PerMille(float p)
{
    return static_cast<uint32_t>(p < 0.f ? 0.f : p * 1000.f + 0.5f);
}

bool Infer()
{
    const int64_t t0 = esp_timer_get_time();
    const TfLiteStatus status = g.interpreter->Invoke();
    const uint32_t us = static_cast<uint32_t>(esp_timer_get_time() - t0);
    g_infer_us.fetch_add(us, std::memory_order_relaxed);
    RecordMax(g_infer_worst_us, us);
    g_inferences.fetch_add(1, std::memory_order_relaxed);
    if (status != kTfLiteOk) {
        return false;
    }
    const TfLiteTensor *out = g.output;
    const int32_t q = out->type == kTfLiteUInt8 ? out->data.uint8[0] : out->data.int8[0];
    const float p = Dequantize(q, out->params.scale, out->params.zero_point);
    RecordMax(g_peak_pm, PerMille(p));
    const bool heard = g.trigger.Push(p);
    RecordMax(g_peak_mean_pm, PerMille(g.trigger.LastMean()));
    if (!heard) {
        return false;
    }
    g_heard.fetch_add(1, std::memory_order_relaxed);
    g_heard_mean_pm.store(PerMille(g.trigger.HeardMean()), std::memory_order_relaxed);
    return true;
}

void LogFailureOnce(const char *what, unsigned value)
{
    if (!g_failure_logged.exchange(true)) {
        ESP_LOGE(kTag, "%s (%u)", what, value);
    }
}

// The model's flatbuffer, 16-byte aligned as TFLM needs, and its schema checked; null with nothing kept.
const tflite::Model *LoadModel(const Model &model)
{
    const uint8_t *flatbuffer = model.data;
    if (reinterpret_cast<uintptr_t>(flatbuffer) % 16 != 0) {
        g.model_copy = static_cast<uint8_t *>(heap_caps_aligned_alloc(16, model.size, MALLOC_CAP_SPIRAM));
        if (g.model_copy == nullptr) {
            LogFailureOnce("no memory for the model's aligned copy, bytes", static_cast<unsigned>(model.size));
            return nullptr;
        }
        std::memcpy(g.model_copy, model.data, model.size);
        flatbuffer = g.model_copy;
    }
    const tflite::Model *tf_model = tflite::GetModel(flatbuffer);
    if (tf_model->version() != TFLITE_SCHEMA_VERSION) {
        LogFailureOnce("the model's schema is not TFLM's, version", static_cast<unsigned>(tf_model->version()));
        return nullptr;
    }
    return tf_model;
}

// The arena, the frontend and the interpreter, its tensors allocated and its input and output microWakeWord's.
bool MakeInterpreter(const tflite::Model *tf_model, const Model &model)
{
    AddOperators();
    // PSRAM: internal RAM is the Sticky's scarcest, kept for DMA, the Wi-Fi and the TLS a Gemini request needs
    // (RENDER_PERF §6; WAKE_WORD §3).
    g.arena = static_cast<uint8_t *>(heap_caps_aligned_alloc(16, model.arena_bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (g.arena == nullptr || !StartFrontend(model.step_ms)) {
        LogFailureOnce("no memory for the arena or the frontend, arena bytes", static_cast<unsigned>(model.arena_bytes));
        return false;
    }
    tflite::MicroAllocator *allocator = tflite::MicroAllocator::Create(g.arena, model.arena_bytes);
    tflite::MicroResourceVariables *variables = tflite::MicroResourceVariables::Create(allocator, kResourceVariables);
    g.interpreter = new (g.interpreter_mem) tflite::MicroInterpreter(tf_model, g_resolver, allocator, variables);
    if (g.interpreter->AllocateTensors() != kTfLiteOk) {
        LogFailureOnce("the tensors do not fit the arena, bytes", static_cast<unsigned>(model.arena_bytes));
        return false;
    }
    g.input = g.interpreter->input(0);
    g.output = g.interpreter->output(0);
    if (g.input->type != kTfLiteInt8 || g.input->dims->size != 3 || g.input->dims->data[2] != static_cast<int>(kFeatures) ||
        (g.output->type != kTfLiteUInt8 && g.output->type != kTfLiteInt8)) {
        LogFailureOnce("the model's input or output is not microWakeWord's, input type", static_cast<unsigned>(g.input->type));
        return false;
    }
    return true;
}

// A new run: the trigger set from the model's manifest, the figures zeroed.
void BeginRun(const Model &model, float cutoff)
{
    g.stride = static_cast<size_t>(g.input->dims->data[1]);
    g.frame = 0;
    g.input_scale = g.input->params.scale;
    g.input_zero_point = g.input->params.zero_point;
    const uint32_t per_inference_ms = model.step_ms * static_cast<uint32_t>(g.stride);
    g.trigger.Configure(cutoff > 0.f ? cutoff : model.cutoff, model.window, kWarmupMs / per_inference_ms,
                        kRefractoryMs / per_inference_ms);

    g_inferences = 0;
    g_heard = 0;
    g_infer_us = 0;
    g_infer_worst_us = 0;
    g_feature_us = 0;
    g_heard_mean_pm = 0;
    g_peak_pm = 0;
    g_peak_mean_pm = 0;
    g_arena_used = static_cast<uint32_t>(g.interpreter->arena_used_bytes());
    g_arena_bytes = model.arena_bytes;
}

}  // namespace

bool Available()
{
    return PackModel().data != nullptr;
}

const char *Phrase()
{
    return PackModel().phrase;
}

bool Start(float cutoff)
{
    if (g_running.load()) {
        return true;
    }
    const Model &model = PackModel();
    if (model.data == nullptr) {
        ESP_LOGW(kTag, "no model in this build");
        return false;
    }
    const tflite::Model *tf_model = LoadModel(model);
    if (tf_model == nullptr || !MakeInterpreter(tf_model, model)) {
        Stop();
        return false;
    }
    BeginRun(model, cutoff);
    g_failure_logged = false;
    g_running = true;
    ESP_LOGI(kTag, "\"%s\": %u features an inference, arena %u of %u B in PSRAM", model.phrase,
             static_cast<unsigned>(g.stride), static_cast<unsigned>(g_arena_used.load()),
             static_cast<unsigned>(model.arena_bytes));
    return true;
}

void Stop()
{
    g_running = false;
    if (g.interpreter != nullptr) {
        g.interpreter->~MicroInterpreter();
        g.interpreter = nullptr;
    }
    g.input = nullptr;
    g.output = nullptr;
    if (g.frontend_up) {
        FrontendFreeStateContents(&g.frontend);
        g.frontend_up = false;
    }
    heap_caps_free(g.arena);
    g.arena = nullptr;
    heap_caps_free(g.model_copy);
    g.model_copy = nullptr;
}

bool Running()
{
    return g_running.load();
}

bool Feed(const int16_t *pcm, size_t count)
{
    if (!g_running.load()) {
        return false;
    }
    bool heard = false;
    while (count > 0) {
        size_t read = 0;
        const int64_t t0 = esp_timer_get_time();
        const FrontendOutput out = FrontendProcessSamples(&g.frontend, pcm, count, &read);
        g_feature_us.fetch_add(static_cast<uint32_t>(esp_timer_get_time() - t0), std::memory_order_relaxed);
        if (read == 0) {
            break;
        }
        pcm += read;
        count -= read;
        if (out.size != kFeatures) {
            continue;
        }
        int8_t *slot = g.input->data.int8 + g.frame * kFeatures;
        for (size_t i = 0; i < kFeatures; ++i) {
            slot[i] = QuantizeFeature(out.values[i], g.input_scale, g.input_zero_point);
        }
        if (++g.frame == g.stride) {
            g.frame = 0;
            heard = Infer() || heard;
        }
    }
    return heard;
}

Stats GetStats()
{
    return Stats{g_inferences.load(), g_heard.load(),        g_infer_us.load(),  g_infer_worst_us.load(),
                 g_feature_us.load(), g_heard_mean_pm.load(), g_arena_used.load(), g_arena_bytes.load(),
                 static_cast<uint32_t>(g.stride)};
}

uint32_t TakePeak()
{
    return g_peak_pm.exchange(0);
}

uint32_t TakePeakMean()
{
    return g_peak_mean_pm.exchange(0);
}

void HeardWindowText(char *out, size_t cap)
{
    FormatWindow(g.trigger.HeardProbs(), g.trigger.Window(), out, cap);
}

}  // namespace wake_word
