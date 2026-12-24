// The live model: the ported logic's data behind the screens (FOLLOUP_UI_PORT §19). It fills the HomeData and
// DeviceStatus the model's screens read and hands them to SetLive, with the model's other `SetLive...` tables, so no
// screen changes; the host builds it over the services' stand-ins.

#pragma once

namespace folloup::live_model {

// Registers, at kBoardUp, before the panel and LVGL (STICKY_HARDWARE_SPECS §7), the clock, the card, the lists and
// Settings' storage, and Welcome's first-run flag; at kReady, once Home is up, the status task, the recorder and the
// transcription, the summaries, Gemini and Wi-Fi, each table installed under the display's lock; and the bench words
// `clock`, `welcome`, `gemini` and `wifi`. Called from folloup::Install(); registers only.
void Install();

}  // namespace folloup::live_model
