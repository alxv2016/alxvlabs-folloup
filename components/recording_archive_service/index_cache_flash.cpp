// The index's copy on the board: the `idxcache` data partition of partitions.csv, above the flash's first 16 MB, so
// read, written and erased through esp_partition and never mapped (STICKY_HARDWARE_SPECS §2). A write or an erase turns
// the flash's cache off while it runs: the callers are the archive's cache task and, at power-off, LVGL's, both with
// their stacks in internal RAM, and a payload in PSRAM is copied through an internal buffer a sector at a time, since
// PSRAM is behind that cache too.
#include "index_cache.h"

#include <algorithm>
#include <cstring>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_partition.h"

namespace recording_archive_service::index_cache {
namespace {

constexpr const char *kTag = "IndexCache";
constexpr const char *kPartitionLabel = "idxcache";

const esp_partition_t *Partition()
{
    static const esp_partition_t *partition =
        esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, kPartitionLabel);
    return partition;
}

bool Read(size_t offset, void *out, size_t length)
{
    return esp_partition_read(Partition(), offset, out, length) == ESP_OK;
}

// The payload is in PSRAM, which a flash write's cache-off makes unreadable, so each sector goes through a buffer in
// internal RAM (APP_ARCHITECTURE §11).
bool Write(size_t offset, const void *data, size_t length)
{
    uint8_t *bounce = static_cast<uint8_t *>(heap_caps_malloc(kSector, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    if (bounce == nullptr) {
        return false;
    }
    bool ok = true;
    const auto *from = static_cast<const uint8_t *>(data);
    for (size_t at = 0; ok && at < length; at += kSector) {
        const size_t chunk = std::min(kSector, length - at);
        std::memcpy(bounce, from + at, chunk);
        ok = esp_partition_write(Partition(), offset + at, bounce, chunk) == ESP_OK;
    }
    heap_caps_free(bounce);
    return ok;
}

bool Erase(size_t offset, size_t length)
{
    return esp_partition_erase_range(Partition(), offset, length) == ESP_OK;
}

}  // namespace

const Store *DefaultStore()
{
    // A function-local static is made once, whole, before any task sees it, whichever task asks first.
    static const Store store = [] {
        if (Partition() == nullptr) {
            ESP_LOGW(kTag, "no %s partition: every card is one not seen before", kPartitionLabel);
            return Store{};
        }
        return Store{.size = Partition()->size, .read = Read, .write = Write, .erase = Erase};
    }();
    return store.size == 0 ? nullptr : &store;
}

}  // namespace recording_archive_service::index_cache
