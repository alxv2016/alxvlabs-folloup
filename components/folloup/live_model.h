// The live model: the ported logic's data behind the screens, on the device only (FOLLOUP_UI_PORT §19). It fills the
// same HomeData and DeviceStatus the mock model's variants hold and hands them to SetLive, so no screen changes; the
// host never builds this file.

#pragma once

namespace folloup::live_model {

// Registers the clock's and the card's start at kBoardUp, before the panel (STICKY_HARDWARE_SPECS §7), the status task
// and Wi-Fi at kReady, and the bench words `clock`, `welcome`, `gemini` and `wifi`. Called from folloup::Install();
// registers only.
void Install();

}  // namespace folloup::live_model
