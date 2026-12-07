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

}  // namespace folloup::record_rules
