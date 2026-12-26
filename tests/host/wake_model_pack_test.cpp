// The pack's wake word on the host (components/wake_word/pack/wake_model.cpp; WAKE_WORD §7.4), ported from Byte 90's
// tests/wake_word/pack/test_wake_model_pack.cpp: the model it hands out is the embedded file whole, a TensorFlow Lite
// flatbuffer, and its settings are the ones its microWakeWord manifest gives (hey_sticky.json), so a model retrained
// with new settings fails here until the source follows it. Plain: no ESP-IDF, no LVGL. Run from the repo root, as
// run.sh does: bash tests/host/run.sh wake_model_pack

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "../../components/wake_word/pack/wake_model.cpp"

// The model embedded under the names ESP-IDF's EMBED_FILES gives it, as the firmware links it.
#if defined(__APPLE__)
#define WAKE_RODATA ".section __TEXT,__const\n"
#else
#define WAKE_RODATA ".section .rodata\n"
#endif
asm(WAKE_RODATA
    ".globl _binary_hey_sticky_tflite_start\n"
    "_binary_hey_sticky_tflite_start:\n"
    ".incbin \"components/wake_word/pack/hey_sticky.tflite\"\n"
    ".globl _binary_hey_sticky_tflite_end\n"
    "_binary_hey_sticky_tflite_end:\n");

using namespace wake_word;

namespace {

constexpr const char *kModelPath = "components/wake_word/pack/hey_sticky.tflite";
constexpr const char *kManifestPath = "components/wake_word/pack/hey_sticky.json";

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

std::string ReadFile(const char *path)
{
    std::string out;
    if (FILE *f = std::fopen(path, "rb")) {
        char buf[4096];
        size_t n;
        while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) {
            out.append(buf, n);
        }
        std::fclose(f);
    }
    return out;
}

// A string's value or a number's text after `"key":` in the manifest; empty when the key is missing.
std::string Field(const std::string &json, const char *key)
{
    const std::string quoted = std::string("\"") + key + "\"";
    size_t at = json.find(quoted);
    if (at == std::string::npos || (at = json.find(':', at + quoted.size())) == std::string::npos) {
        return "";
    }
    at = json.find_first_not_of(" \t\r\n", at + 1);
    if (at == std::string::npos) {
        return "";
    }
    if (json[at] == '"') {
        const size_t end = json.find('"', at + 1);
        return end == std::string::npos ? "" : json.substr(at + 1, end - at - 1);
    }
    const size_t end = json.find_first_of(",}\r\n", at);
    return json.substr(at, end - at);
}

}  // namespace

int main()
{
    const Model &model = PackModel();
    const std::string file = ReadFile(kModelPath);
    const std::string manifest = ReadFile(kManifestPath);
    Check(!file.empty(), "the model's file reads (run from the repo root)");
    Check(!manifest.empty(), "the manifest reads (run from the repo root)");

    Check(model.data != nullptr && model.size == file.size(), "the model handed out is the embedded file, whole");
    Check(model.data != nullptr && model.size == file.size() && std::memcmp(model.data, file.data(), file.size()) == 0,
          "byte for byte the file");
    Check(model.size > 8 && std::memcmp(model.data + 4, "TFL3", 4) == 0, "a TensorFlow Lite flatbuffer");

    Check(Field(manifest, "type") == "micro" && Field(manifest, "version") == "2", "a microWakeWord v2 manifest");
    Check(Field(manifest, "model") == "hey_sticky.tflite", "the manifest names this model");
    Check(model.phrase != nullptr && Field(manifest, "wake_word") == model.phrase, "the phrase is the manifest's");
    Check(std::fabs(std::strtod(Field(manifest, "probability_cutoff").c_str(), nullptr) - model.cutoff) < 1e-6,
          "the cutoff is the manifest's probability_cutoff");
    Check(std::strtoul(Field(manifest, "sliding_window_size").c_str(), nullptr, 10) == model.window,
          "the window is the manifest's sliding_window_size");
    Check(std::strtoul(Field(manifest, "tensor_arena_size").c_str(), nullptr, 10) == model.arena_bytes,
          "the arena is the manifest's tensor_arena_size");
    Check(std::strtoul(Field(manifest, "feature_step_size").c_str(), nullptr, 10) == model.step_ms,
          "the step is the manifest's feature_step_size");
    Check(&PackModel() == &model, "one model for the boot");
    std::printf("wake_model_pack: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
