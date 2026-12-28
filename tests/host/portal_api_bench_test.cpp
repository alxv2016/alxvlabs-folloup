// Host test of the setup page's routes as the bench build compiles them (components/web_portal/portal_api.cpp and
// portal_flash.cpp with CONFIG_WEB_PORTAL_BENCH_WRITE on, which CONFIG_FOLLOUP_BENCH_PAGE_WORD selects in
// sdkconfig.bench) and the bench word `page` (components/folloup/page_bench.cpp), through app_hooks' real console
// words: every check of portal_api_test, the same stand-ins, then BenchTimeWrite held to the route — each body answered,
// saved on portal_save and told as PUT /api/time answers, saves and tells it — and the word's lines: each write it
// takes reaching the route's work as the page's body, each line it cannot read refused with no write, no Wi-Fi or key
// write ever, and one line an answer (FOLLOUP_UI_PORT §19, The setup page's writes on the bench).
// host-sources: tests/host/stubs/bench/portal_api.cpp tests/host/stubs/bench/portal_flash.cpp tests/host/stubs/bench/page_bench.cpp components/app_hooks/app_hooks.cpp managed_components/espressif__cjson/cJSON/cJSON.c
// Build and run: bash tests/host/run.sh portal_api_bench

#define CONFIG_WEB_PORTAL_BENCH_WRITE 1
#define CONFIG_FOLLOUP_BENCH_PAGE_WORD 1
#define PORTAL_API_BENCH_TEST 1
#include "portal_api_test.cpp"
