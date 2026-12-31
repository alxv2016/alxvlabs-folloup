// components/folloup/index_bench.cpp as the bench build compiles it, with CONFIG_FOLLOUP_BENCH_INDEX_WORD on
// (sdkconfig.bench), for index_bench_test. A shipped build compiles the source to nothing.
#define CONFIG_FOLLOUP_BENCH_INDEX_WORD 1
#include "../../../../components/folloup/index_bench.cpp"
