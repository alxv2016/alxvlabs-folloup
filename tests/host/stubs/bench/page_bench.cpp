// components/folloup/page_bench.cpp as the bench build compiles it, with CONFIG_FOLLOUP_BENCH_PAGE_WORD on and the
// CONFIG_WEB_PORTAL_BENCH_WRITE it selects (sdkconfig.bench), for portal_api_bench_test. A shipped build compiles the
// source to nothing.
#define CONFIG_FOLLOUP_BENCH_PAGE_WORD 1
#define CONFIG_WEB_PORTAL_BENCH_WRITE 1
#include "../../../../components/folloup/page_bench.cpp"
