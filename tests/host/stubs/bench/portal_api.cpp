// components/web_portal/portal_api.cpp as the bench build compiles it, with CONFIG_WEB_PORTAL_BENCH_WRITE on (selected
// by CONFIG_FOLLOUP_BENCH_PAGE_WORD in sdkconfig.bench): the host tests compile each source once by its path, so this
// path is the bench build's copy, for portal_api_bench_test. The shipped build's copy is the source's own path, for
// portal_api_test.
#define CONFIG_WEB_PORTAL_BENCH_WRITE 1
#include "../../../../components/web_portal/portal_api.cpp"
