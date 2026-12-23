// components/folloup/live_gemini.cpp as the bench build compiles it, with CONFIG_FOLLOUP_BENCH_GEMINI_KEY on
// (sdkconfig.bench): the host tests compile each source once by its path, so this path is the bench build's copy, for
// live_gemini_bench_test. The shipped build's copy is the source's own path, for live_gemini_test.
#define CONFIG_FOLLOUP_BENCH_GEMINI_KEY 1
#include "../../../../components/folloup/live_gemini.cpp"
