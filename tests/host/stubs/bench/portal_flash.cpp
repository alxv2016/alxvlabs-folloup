// components/web_portal/portal_flash.cpp as the bench build compiles it, with CONFIG_WEB_PORTAL_BENCH_WRITE on: one
// save at a time behind its lock, for portal_api_bench_test. The shipped build's copy is the source's own path.
#define CONFIG_WEB_PORTAL_BENCH_WRITE 1
#include "../../../../components/web_portal/portal_flash.cpp"
