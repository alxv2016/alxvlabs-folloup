// Host test of the archive's flash store on a partition table with no `idxcache` partition
// (components/recording_archive_service/index_cache_flash.cpp): the store is null, so every card is
// one not seen before (APP_ARCHITECTURE §12). The store with the partition is index_cache_flash_test's.
// host-sources: components/recording_archive_service/index_cache_flash.cpp
// Build and run: bash tests/host/run.sh index_cache_none

#include <cstdio>

#include "esp_partition.h"
#include "../../components/recording_archive_service/index_cache.h"

namespace {
int s_finds = 0;
}  // namespace

const esp_partition_t *esp_partition_find_first(esp_partition_type_t, esp_partition_subtype_t, const char *)
{
    ++s_finds;
    return nullptr;
}
esp_err_t esp_partition_read(const esp_partition_t *, size_t, void *, size_t) { return ESP_FAIL; }
esp_err_t esp_partition_write(const esp_partition_t *, size_t, const void *, size_t) { return ESP_FAIL; }
esp_err_t esp_partition_erase_range(const esp_partition_t *, size_t, size_t) { return ESP_FAIL; }

int main()
{
    int failures = 0;
    const auto *store = recording_archive_service::index_cache::DefaultStore();
    if (store != nullptr) {
        ++failures;
        std::printf("FAIL  with no idxcache partition the store is null\n");
    }
    if (recording_archive_service::index_cache::DefaultStore() != nullptr || s_finds != 1) {
        ++failures;
        std::printf("FAIL  and stays null, the table read once\n");
    }
    std::printf("index_cache_none test: 2 checks, %d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
