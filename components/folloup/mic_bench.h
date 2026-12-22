// The microphone's bench words, for a walk in which another machine plays speech at the board (FOLLOUP_UI_PORT §19,
// slice 3): `mic record <ms>` captures into one PSRAM buffer, `mic dump` prints it back over the console, `mic` alone
// prints the microphone service's status. On the device only; the host never builds this file.

#pragma once

namespace folloup::mic_bench {

// Registers the bench word `mic` with app_hooks. Called from folloup::Install() beside the live model's, on the device
// only; registers only.
void Install();

}  // namespace folloup::mic_bench
