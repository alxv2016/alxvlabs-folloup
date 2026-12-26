// components/folloup/live_wifi.cpp as the bench build compiles it, with CONFIG_FOLLOUP_BENCH_AP_WORD on
// (sdkconfig.bench): the host tests compile each source once by its path, so this path is the bench build's copy, for
// live_wifi_bench_test. The shipped build's copy is the source's own path, for live_wifi_test.
#define CONFIG_FOLLOUP_BENCH_AP_WORD 1
#include "../../../../components/folloup/live_wifi.cpp"
