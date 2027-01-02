// The live auto-sleep (FOLLOUP_APP §19, Auto-sleep): the board's side of auto_sleep — the accelerometer, USB, what keeps the
// card or the clock busy, and the chip's light sleep until OK — on the device only.

#pragma once

namespace folloup::live_sleep {

// Gives auto_sleep the device's table, before its task starts at kReady (called from `folloup::Install`).
void Install();

}  // namespace folloup::live_sleep
