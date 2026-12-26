// Host test of the live Wi-Fi as the bench build compiles it (components/folloup/live_wifi.cpp with
// CONFIG_FOLLOUP_BENCH_AP_WORD on, as sdkconfig.bench builds it): every check of live_wifi_test, the same stand-ins,
// with the stress walk's `wifi ap on|off` checked as the bench build answers it — each word asks the Wi-Fi service once,
// answers `@wifi ap <state> asked|refused`, and never the access point's password (RENDER_PERF §9; SECRETS §8).
// host-sources: tests/host/stubs/bench/live_wifi.cpp
// Build and run: bash tests/host/run.sh live_wifi_bench

#define LIVE_WIFI_BENCH_TEST 1
#include "live_wifi_test.cpp"
