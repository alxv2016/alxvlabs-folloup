// components/folloup/unseen_card.cpp as the bench build compiles it, with CONFIG_FOLLOUP_BENCH_INDEX_WORD on
// (sdkconfig.bench), for unseen_card_test, which erases the cards told as `index forget told` does. The shipped build's
// copy is the source's own path, for live_model_test.
#define CONFIG_FOLLOUP_BENCH_INDEX_WORD 1
#include "../../../../components/folloup/unseen_card.cpp"
