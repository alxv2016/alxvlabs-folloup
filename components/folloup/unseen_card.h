// Which cards the person has been told of: a card that holds recordings the Sticky has never listed is news once
// (APP_ARCHITECTURE §12, A card not seen before), and the last kCards told are kept through restarts. The live model
// puts it behind model.h's UnseenCard and MarkUnseenCardTold; archive_news tells it.

#pragma once

#include "sdkconfig.h"

namespace folloup::unseen_card {

// The cards kept, the last told first: as many as the flash keeps an index of.
inline constexpr int kCards = 8;

// Reads the cards told from NVS. Once, at kBoardUp, before the rest.
void Load();
// The card mounted holds recordings the lists lack for never having seen it, and it has not been told. On LVGL's task;
// touches no card.
bool Untold();
// The card Untold last found has been told, and is kept so. A card whose serial did not read cannot be told from
// another, so it is told once a boot. On LVGL's task, whose stack is internal: NVS writes to flash (APP_ARCHITECTURE
// §11). A write that fails is logged, and the next boot may tell the card once more.
void MarkTold();

#ifdef CONFIG_FOLLOUP_BENCH_INDEX_WORD
// The bench's `index forget told` (index_bench.h): the cards told are erased from NVS, so the next boot tells them
// again. False when NVS refuses. On the console's task, whose stack is internal.
bool EraseTold();
#endif

}  // namespace folloup::unseen_card
