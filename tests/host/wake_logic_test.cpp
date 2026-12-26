// The wake word's pure decisions on the host (components/wake_word/include/wake_logic.h; WAKE_WORD §9.1, §10), ported
// from Byte 90's tests/wake_word/test_wake_logic.cpp: a feature quantized as microWakeWord trained it, exact to the
// input's scale and within 1 of ESPHome's integer figure; the trigger's window, cutoff, warm-up and refractory count;
// what a detection was made of. Plain: no ESP-IDF, no LVGL. Run: bash tests/host/run.sh wake_logic

#include <cmath>
#include <cstdio>
#include <cstring>

#include "../../components/wake_word/include/wake_logic.h"

using namespace wake_word;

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

// A microWakeWord v2 model's input: scale 26/256, zero point -128.
constexpr float kInputScale = 0.1015625f;
constexpr int32_t kInputZero = -128;

void TestQuantize()
{
    bool near = true;
    for (uint32_t raw = 0; raw < 700; ++raw) {
        const int32_t esphome = static_cast<int32_t>((raw * 256 + 333) / 666) - 128;
        const int32_t q = QuantizeFeature(static_cast<uint16_t>(raw), kInputScale, kInputZero);
        const int32_t diff = q - (esphome > 127 ? 127 : esphome);
        near = near && diff >= -1 && diff <= 1;
    }
    Check(near, "every feature 0-699 within 1 of ESPHome's integer figure, which divides by 666 for 665.6");
    Check(QuantizeFeature(0, kInputScale, kInputZero) == -128 && QuantizeFeature(26, kInputScale, kInputZero) == -118 &&
              QuantizeFeature(173, kInputScale, kInputZero) == -61,
          "a feature quantized exactly: raw * 0.0390625 / scale, rounded, plus the zero point");
    Check(QuantizeFeature(65535, kInputScale, kInputZero) == 127, "a loud feature clamps at 127");
    Check(Dequantize(230, 1.f / 256.f, 0) > 0.89f && Dequantize(230, 1.f / 256.f, 0) < 0.9f &&
              Dequantize(-128, 1.f / 256.f, -128) == 0.f,
          "an output dequantized with its own scale and zero point");
}

// Pushes `p` `n` times; how many of them were heard.
int Push(Trigger &t, float p, int n)
{
    int heard = 0;
    for (int i = 0; i < n; ++i) {
        heard += t.Push(p) ? 1 : 0;
    }
    return heard;
}

void TestWindow()
{
    Trigger t;
    t.Configure(0.9f, 5, 2, 3);
    Check(Push(t, 1.f, 2) == 0, "nothing heard in the warm-up");
    Check(Push(t, 1.f, 4) == 0, "nothing heard before the window is full");
    Check(Push(t, 1.f, 1) == 1 && t.HeardMean() == 1.f, "heard when the window's mean reaches the cutoff");
    Check(Push(t, 1.f, 3) == 0, "nothing heard in the refractory count");
    Check(Push(t, 1.f, 4) == 0 && Push(t, 1.f, 1) == 1, "after it, a whole new window to be heard again");

    Trigger low;
    low.Configure(0.9f, 5, 0, 0);
    Check(Push(low, 0.89f, 20) == 0, "a mean under the cutoff is never heard");
    Check(Push(low, 0.f, 4) == 0 && Push(low, 1.f, 1) == 0, "one high inference in a quiet window is not heard");

    Trigger mixed;
    mixed.Configure(0.9f, 5, 0, 0);
    Push(mixed, 0.f, 5);
    Check(Push(mixed, 1.f, 4) == 0 && Push(mixed, 1.f, 1) == 1, "the oldest probability leaves the window");

    Trigger reset;
    reset.Configure(0.9f, 5, 2, 0);
    Push(reset, 1.f, 6);
    reset.Reset();
    Check(Push(reset, 1.f, 6) == 0 && Push(reset, 1.f, 1) == 1, "Reset() starts the warm-up and an empty window again");

    Trigger clamp;
    clamp.Configure(0.9f, 40, 0, 0);
    Check(clamp.Window() == Trigger::kMaxWindow, "a window over kMaxWindow is held to it");
    clamp.Configure(0.9f, 0, 0, 0);
    Check(clamp.Window() == 1, "a window of 0 is 1");
}

// What a detection was made of: the window kept oldest first, and the last full window's mean.
void TestHeardWindow()
{
    Trigger t;
    t.Configure(0.75f, 5, 0, 0);
    Check(t.Window() == 5, "Window() is the configured size");
    Check(t.LastMean() == 0.f, "no mean before the window is full");
    Push(t, 0.f, 3);
    const float rising[] = {0.6f, 0.7f, 0.8f, 0.9f, 1.0f};
    int heard = 0;
    for (float p : rising) {
        heard += t.Push(p) ? 1 : 0;
    }
    Check(heard == 1, "the rising scores are heard once");
    const float *w = t.HeardProbs();
    bool in_order = true;
    for (int i = 0; i < 5; ++i) {
        in_order = in_order && w[i] == rising[i];
    }
    Check(in_order, "HeardProbs() is the heard window, oldest first");
    Check(std::fabs(t.LastMean() - 0.8f) < 1e-5f, "LastMean() is the heard window's mean");
    t.Push(1.f);
    Check(t.LastMean() == 0.f, "after a detection, LastMean() does not hold its mean while the window refills");

    char text[32];
    FormatWindow(rising, 5, text, sizeof(text));
    Check(std::strcmp(text, "600,700,800,900,1000") == 0, "FormatWindow() writes per mille, comma-separated");
    FormatWindow(rising, 5, text, 11);  // "600,700,800" needs 12 with its end
    Check(std::strcmp(text, "600,700") == 0, "FormatWindow() leaves off a value that would not fit whole");
    FormatWindow(rising, 0, text, sizeof(text));
    Check(std::strcmp(text, "-") == 0, "FormatWindow() writes - for no window");

    Trigger quiet;
    quiet.Configure(0.9f, 5, 0, 0);
    Push(quiet, 0.4f, 7);
    Check(std::fabs(quiet.LastMean() - 0.4f) < 1e-5f, "LastMean() follows a window that is never heard");
    quiet.Reset();
    Check(quiet.LastMean() == 0.f, "Reset() clears LastMean()");
}

}  // namespace

int main()
{
    TestQuantize();
    TestWindow();
    TestHeardWindow();
    std::printf("wake_logic: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
