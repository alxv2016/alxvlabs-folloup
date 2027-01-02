// The microphone's bench words, for a walk in which another machine plays speech at the board (FOLLOUP_APP §19, The
// microphone): `mic record <ms>` captures into one PSRAM buffer, `mic dump` prints it back over the console, `mic` alone
// prints the microphone service's status. Installed on the device only; the host builds it in
// tests/host/folloup_lvgl_test.cpp over stand-ins for the microphone and the console's writes.

#pragma once

namespace folloup::mic_bench {

// Registers the bench word `mic` with app_hooks. Called from folloup::Install() beside the live model's, on the device
// only; registers only.
void Install();

}  // namespace folloup::mic_bench
