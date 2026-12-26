// The wake word's pure decisions (WAKE_WORD §9.1, §10): a feature into the model's input, and when its probabilities
// say the phrase was heard. No ESP-IDF, so tests/host/wake_logic_test.cpp builds it on the host.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace wake_word {

// One frontend value into the model's int8 input, as microWakeWord trained it: the micro frontend's 16-bit output times
// 0.0390625, then quantized with the input tensor's own scale and zero point.
inline int8_t QuantizeFeature(uint16_t raw, float input_scale, int32_t input_zero_point)
{
    constexpr float kTrainingScale = 0.0390625f;
    const long q = std::lround(static_cast<float>(raw) * kTrainingScale / input_scale) + input_zero_point;
    return static_cast<int8_t>(q < -128 ? -128 : (q > 127 ? 127 : q));
}

// The model's quantized output as a probability, 0 to 1.
inline float Dequantize(int32_t q, float scale, int32_t zero_point)
{
    return static_cast<float>(q - zero_point) * scale;
}

// When the phrase was heard: the mean of the last `window` probabilities at or over the cutoff — the manifest's
// sliding_window_size and probability_cutoff. Nothing is heard in the warm-up after Reset(), while the streaming
// model's state fills, nor within the refractory count of a detection, after which the window starts empty.
class Trigger {
public:
    static constexpr uint8_t kMaxWindow = 16;

    void Configure(float cutoff, uint8_t window, uint32_t warmup, uint32_t refractory)
    {
        cutoff_ = cutoff;
        window_ = window == 0 ? 1 : (window > kMaxWindow ? kMaxWindow : window);
        warmup_ = warmup;
        refractory_ = refractory;
        Reset();
    }

    void Reset()
    {
        count_ = 0;
        next_ = 0;
        hold_ = warmup_;
        last_mean_ = 0.f;
    }

    // One inference's probability; true when it completes a window whose mean reaches the cutoff.
    bool Push(float p)
    {
        last_mean_ = 0.f;  // set again only if this push completes a window
        if (hold_ > 0) {
            --hold_;
            return false;
        }
        probs_[next_] = p;
        next_ = static_cast<uint8_t>((next_ + 1) % window_);
        if (count_ < window_) {
            ++count_;
        }
        if (count_ < window_) {
            return false;
        }
        const float mean = Mean();
        last_mean_ = mean;
        if (mean < cutoff_) {
            return false;
        }
        heard_mean_ = mean;
        for (uint8_t i = 0; i < window_; ++i) {  // oldest first: next_ is where the oldest sits once full
            heard_probs_[i] = probs_[(next_ + i) % window_];
        }
        count_ = 0;
        next_ = 0;
        hold_ = refractory_;
        return true;
    }

    // The mean of the probabilities in the window now; 0 while it is empty.
    float Mean() const
    {
        if (count_ == 0) {
            return 0.f;
        }
        float sum = 0.f;
        for (uint8_t i = 0; i < count_; ++i) {
            sum += probs_[i];
        }
        return sum / static_cast<float>(count_);
    }

    // The mean that made the last detection.
    float HeardMean() const { return heard_mean_; }

    // The probabilities behind the last detection, oldest first, Window() of them: what a log of a false trigger
    // needs to tell one loud moment from a phrase held across the window.
    const float *HeardProbs() const { return heard_probs_; }
    uint8_t Window() const { return window_; }

    // The mean the last Push() completed a full window with — the number the cutoff is compared against — and 0 when
    // it completed none: in the warm-up, the refractory count, or while the window fills.
    float LastMean() const { return last_mean_; }

private:
    float probs_[kMaxWindow] = {};
    float heard_probs_[kMaxWindow] = {};
    float cutoff_ = 1.f;
    float heard_mean_ = 0.f;
    float last_mean_ = 0.f;
    uint32_t warmup_ = 0;
    uint32_t refractory_ = 0;
    uint32_t hold_ = 0;
    uint8_t window_ = 1;
    uint8_t count_ = 0;
    uint8_t next_ = 0;
};

// A window of probabilities as text for a log: per mille, comma-separated ("812,904,…"), "-" when there are none; a
// value that would not fit whole is left off, so the text is never cut mid-number.
inline void FormatWindow(const float *probs, uint8_t n, char *out, size_t cap)
{
    if (cap == 0) {
        return;
    }
    out[0] = '\0';
    size_t used = 0;
    for (uint8_t i = 0; i < n; ++i) {
        const float p = probs[i] < 0.f ? 0.f : (probs[i] > 1.f ? 1.f : probs[i]);
        char one[6];  // ",1000" and its end
        const int len = std::snprintf(one, sizeof(one), "%s%u", i ? "," : "", static_cast<unsigned>(p * 1000.f + 0.5f));
        if (len < 0 || used + static_cast<size_t>(len) + 1 > cap) {
            break;
        }
        for (int k = 0; k <= len; ++k) {
            out[used + static_cast<size_t>(k)] = one[k];
        }
        used += static_cast<size_t>(len);
    }
    if (used == 0 && cap >= 2) {
        out[0] = '-';
        out[1] = '\0';
    }
}

}  // namespace wake_word
