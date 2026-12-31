// The archive's bench word, `index`: `index forget` asks for a check of the card as a wake from light sleep does, so the
// bench walks it with USB attached, `index forget told` has the next boot tell again of a card not seen before, and
// `index count`, `index archive` and `index restore` count, run and undo Archive with no Settings button. `index scan`
// times one FatFS listing of the card's folders and finding a file in each by name, and `index scan files` and `index
// scan stop` run and stop Scan files; none of the three changes the card (APP_ARCHITECTURE §12). The bench build's alone
// (CONFIG_FOLLOUP_BENCH_INDEX_WORD, sdkconfig.bench): a shipped image compiles none of it. Its lines and refusal are
// tested on the host (tests/host/index_bench_test.cpp).

#pragma once

#include "sdkconfig.h"

#ifdef CONFIG_FOLLOUP_BENCH_INDEX_WORD
namespace folloup::index_bench {

// Registers the bench word `index` with app_hooks. Called from folloup::Install() in a bench build; registers only.
void Install();

}  // namespace folloup::index_bench
#endif
