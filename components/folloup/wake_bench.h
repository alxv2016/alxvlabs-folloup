// The wake word's bench word, `wake`, for a walk in which another machine says the phrase, a room's talk or the
// Sticky's own sounds at the board (FOLLOUP_UI_PORT §20): the detector's trial on a task of its own, one line a second
// and one a detection, and the listener held out of its way. Its lines and refusals are tested on the host
// (tests/host/wake_bench_test.cpp).

#pragma once

namespace folloup::wake_bench {

// Registers the bench word `wake` with app_hooks. Called from folloup::Install() beside mic_bench's; registers only.
void Install();

}  // namespace folloup::wake_bench
