// The setup page's bench word, `page`, for a walk of the page's time writes and their cue with no phone on the access
// point (FOLLOUP_UI_PORT §19, The setup page's writes on the bench). The bench build's alone
// (CONFIG_FOLLOUP_BENCH_PAGE_WORD, sdkconfig.bench): a shipped image compiles none of it. Its lines and refusals, and
// its call into the route's own work, are tested on the host (tests/host/portal_api_bench_test.cpp).

#pragma once

#include "sdkconfig.h"

#ifdef CONFIG_FOLLOUP_BENCH_PAGE_WORD
namespace folloup::page_bench {

// Registers the bench word `page` with app_hooks. Called from folloup::Install() in a bench build; registers only.
void Install();

}  // namespace folloup::page_bench
#endif
