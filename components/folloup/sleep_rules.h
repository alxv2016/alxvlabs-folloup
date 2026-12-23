// Auto-sleep's rules that need no board: whether the Sticky lies still, read from the accelerometer as the earlier
// firmware's classifier read it, and the two stages a countdown leads to. Pure and constexpr, so tests/host checks them
// on the computer with no board (FOLLOUP_UI_PORT §19, Auto-sleep).

#pragma once

#include <cstdint>

namespace folloup::sleep_rules {

// The earlier firmware's values (main/device_sleep_runtime.cpp, outside this repo): a sample every 200 ms; motion is a
// change of 60 mg summed over the axes or 25 mg on one; still is under 20 mg summed and 8 mg on every axis, held 2 s.
inline constexpr uint32_t kPollMs = 200;
inline constexpr int64_t kStillWindowUs = 2'000'000;
inline constexpr float kMotionSumMg = 60.0f;
inline constexpr float kMotionAxisMg = 25.0f;
inline constexpr float kStillSumMg = 20.0f;
inline constexpr float kStillAxisMg = 8.0f;

// The person's stages (2026-12-23, "Old's two stages"): the panel sleeps after 3 min still and untouched, the chip after
// 30, both counted from the same start; the earlier firmware's CONFIG_FOLLOWUP_AUTO_SLEEP_*_TIMEOUT_SECONDS defaults.
inline constexpr int64_t kPanelSleepUs = 180LL * 1'000'000;
inline constexpr int64_t kChipSleepUs = 1800LL * 1'000'000;

constexpr float Distance(float a, float b)
{
    return a > b ? a - b : b - a;
}

// The earlier firmware's classifier, one sample at a time. A sample between still and motion is neither: it ends a
// stillness without being a motion.
struct Stillness {
    enum class Change : uint8_t { kNone, kMoved, kSettled };

    bool have_last = false;
    float last_mg[3] = {};
    int64_t quiet_since_us = -1;  // when the samples last turned still; -1 while they are not
    bool moving = false;
    bool still = false;    // still now, for kStillWindowUs
    bool settled = false;  // turned still since the last motion: a sample between still and motion does not undo it

    // One sample in mg: kMoved when motion starts, kSettled when the board has been still for kStillWindowUs.
    constexpr Change Take(const float mg[3], int64_t now_us)
    {
        if (!have_last) {
            have_last = true;
            for (int i = 0; i < 3; ++i) {
                last_mg[i] = mg[i];
            }
            quiet_since_us = now_us;
            return Change::kNone;
        }
        float sum = 0;
        float most = 0;
        for (int i = 0; i < 3; ++i) {
            const float d = Distance(mg[i], last_mg[i]);
            sum += d;
            most = d > most ? d : most;
            last_mg[i] = mg[i];
        }
        if (sum >= kMotionSumMg || most >= kMotionAxisMg) {
            quiet_since_us = -1;
            still = false;
            settled = false;
            const bool began = !moving;
            moving = true;
            return began ? Change::kMoved : Change::kNone;
        }
        if (sum > kStillSumMg || most > kStillAxisMg) {
            quiet_since_us = -1;
            still = false;
            return Change::kNone;
        }
        if (quiet_since_us < 0) {
            quiet_since_us = now_us;
        }
        if (!still && now_us - quiet_since_us >= kStillWindowUs) {
            still = true;
            settled = true;
            moving = false;
            return Change::kSettled;
        }
        return Change::kNone;
    }
};

enum class Stage : uint8_t { kAwake, kPanelAsleep, kChipAsleep };
enum class Step : uint8_t { kNone, kSleepPanel, kSleepChip, kWake };

// The countdown and the stages. It runs from the later of the last press, the last motion, the moment the board turned
// still, and the last moment something held sleep off — so a press on a board lying still starts it again, where the
// earlier firmware waited for the board to be moved and set down. USB holds it off whole: the Sticky never sleeps while
// USB is plugged in (the person, 2026-12-23, "Stay awake on USB").
struct Clock {
    Stage stage = Stage::kAwake;
    int64_t since_us = 0;  // the countdown's start

    // A press, a touch or motion: awake, the countdown starts again; with the panel asleep, it wakes. The chip asleep
    // runs no code: its wake is Woke's.
    constexpr Step Activity(int64_t now_us)
    {
        since_us = now_us;
        if (stage == Stage::kPanelAsleep) {
            stage = Stage::kAwake;
            return Step::kWake;
        }
        return Step::kNone;
    }

    // The chip woke, or a sleep could not be entered: awake, counting from now.
    constexpr void Woke(int64_t now_us)
    {
        stage = Stage::kAwake;
        since_us = now_us;
    }

    // Each poll: `settled` is Stillness's — turned still since the last motion — `held_off` what holds sleep off
    // (DESIGN → Accessibility, Sleep never loses work, and the earlier firmware's own list), `usb` whether USB is
    // plugged in. Plugged in with the panel asleep, it wakes.
    constexpr Step Poll(int64_t now_us, bool settled, bool held_off, bool usb)
    {
        if (usb && stage == Stage::kPanelAsleep) {
            stage = Stage::kAwake;
            since_us = now_us;
            return Step::kWake;
        }
        if (!settled || held_off || usb) {
            since_us = now_us;
            return Step::kNone;
        }
        const int64_t idle = now_us - since_us;
        if (stage == Stage::kAwake && idle >= kPanelSleepUs) {
            stage = Stage::kPanelAsleep;
            return Step::kSleepPanel;
        }
        if (stage == Stage::kPanelAsleep && idle >= kChipSleepUs) {
            stage = Stage::kChipAsleep;
            return Step::kSleepChip;
        }
        return Step::kNone;
    }
};

}  // namespace folloup::sleep_rules
