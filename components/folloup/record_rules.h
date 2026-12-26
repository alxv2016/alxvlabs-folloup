// Record's rules that need no LVGL: how long a clip may run and how a hold's length becomes the clip's, the length a list shows. Pure and constexpr, so
// tests/host checks them on the computer with no board (FOLLOUP_UI_PORT §14).

#pragma once

#include <cstdint>

namespace folloup::record_rules {

// A clip stops at 10 s, held or not: `kMaxRecordingMs` in the old firmware's `recording_service.cpp`, outside this repo; FOLLOUP_UI_PORT §5 gives every duration that bound.
inline constexpr int32_t kMaxRecordingMs = 10000;
inline constexpr int kMaxSeconds = static_cast<int>(kMaxRecordingMs / 1000);

// The clip's length in whole seconds, "1 s" to "10 s" as the lists show it: the hold's length rounded up, never under 1, never over the cap.
constexpr int ClipSeconds(int32_t held_ms)
{
    const int whole = static_cast<int>((held_ms + 999) / 1000);
    return whole < 1 ? 1 : whole > kMaxSeconds ? kMaxSeconds : whole;
}

// A hands-free recording's end, which "Hey Sticky" started and nobody holds (FOLLOUP_UI_PORT §20): it ends after kPauseMs under the speech swing once
// speech was heard, or after kLeadInMs with no speech at all — the clip's own check then says "No speech heard". The swing is the microphone's last
// block's about its own mean, in raw samples (microphone_service::LastInputSwing): never the level in percent, whose mean of |sample| is mostly the
// capture's offset — on a V1.0 a quiet room and a voice at a hand's width both read about 4 %, and run E heard no speech by it. The first kIgnoreMs are
// passed over, since the swing still holds the listener's last block, the phrase itself, until the recorder's first read after its settle. Speech is
// a swing of kSpeechSwing or more and kSpeechOverFloor times the quietest block's since. The bar tells speaking from not speaking, not a clip worth
// keeping — the session's own check, at 700, still judges that: on a V1.0 a room swung 36 to 61 and a Mac's voice at the board's edge 90 to 1119
// (run E, 2026-12-26), so 700 heard one sentence in three. Starting values, to be tuned with a person's voice and run E [?].
inline constexpr int32_t kPauseMs = 1500;
inline constexpr int32_t kLeadInMs = 4000;
inline constexpr int32_t kIgnoreMs = 400;
inline constexpr uint16_t kSpeechSwing = 250;
inline constexpr uint16_t kSpeechOverFloor = 4;

enum class PauseVerdict : uint8_t { kGoOn, kPaused, kNoSpeech };

class Pause {
public:
    // One reading of the swing, `step_ms` after the last (or after the start, for the first).
    PauseVerdict Step(uint16_t swing, int32_t step_ms)
    {
        elapsed_ms_ += step_ms;
        if (elapsed_ms_ <= kIgnoreMs) {
            return PauseVerdict::kGoOn;
        }
        floor_ = swing < floor_ ? swing : floor_;
        loudest_ = swing > loudest_ ? swing : loudest_;
        const uint32_t over_floor = static_cast<uint32_t>(floor_) * kSpeechOverFloor;
        const uint32_t speech_swing = over_floor > kSpeechSwing ? over_floor : kSpeechSwing;
        if (swing >= speech_swing) {
            spoke_ = true;
            quiet_ms_ = 0;
            return PauseVerdict::kGoOn;
        }
        if (!spoke_) {
            return elapsed_ms_ >= kLeadInMs ? PauseVerdict::kNoSpeech : PauseVerdict::kGoOn;
        }
        quiet_ms_ += step_ms;
        return quiet_ms_ >= kPauseMs ? PauseVerdict::kPaused : PauseVerdict::kGoOn;
    }

    bool Spoke() const { return spoke_; }
    // The quietest and loudest swings counted, for the log a walk tunes the values from; 0 and 0 before any.
    uint16_t Floor() const { return floor_ == UINT16_MAX ? 0 : floor_; }
    uint16_t Loudest() const { return loudest_; }

private:
    int32_t elapsed_ms_ = 0;
    int32_t quiet_ms_ = 0;
    uint16_t floor_ = UINT16_MAX;
    uint16_t loudest_ = 0;
    bool spoke_ = false;
};

}  // namespace folloup::record_rules
