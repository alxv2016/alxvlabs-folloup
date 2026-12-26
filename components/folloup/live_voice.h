// The live voice (FOLLOUP_UI_PORT §20): Settings' Mic and Wake word kept in NVS, the wake word's listener and the
// microphone's swing behind the model's LiveVoice, on the device only.

#pragma once

namespace folloup::live_voice {

// Registers a `app_hooks::Phase::kBoardUp` step that gives the model the device's table, which loads the kept
// settings (called from `folloup::Install`).
void Install();

}  // namespace folloup::live_voice
