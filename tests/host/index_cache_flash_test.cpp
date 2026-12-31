// Host test of the archive's flash store on the board (components/recording_archive_service/index_cache_flash.cpp), on
// the computer with no board: the `idxcache` partition found by its label, reads and erases passed through, a write
// sent a sector at a time through a buffer of its own and never from the caller's payload, which sits in PSRAM behind
// the cache a flash write turns off (APP_ARCHITECTURE §11), and a refusal stopping the write. The copy saved through
// the store loads back whole (index_cache.cpp; APP_ARCHITECTURE §12). The store with no partition is
// index_cache_none_test's.
// host-sources: components/recording_archive_service/index_cache_flash.cpp
// host-sources: components/recording_archive_service/index_cache.cpp
// Build and run: bash tests/host/run.sh index_cache_flash

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "esp_partition.h"
#include "esp_rom_crc.h"
#include "../../components/recording_archive_service/index_cache.h"

// The ROM's CRC-32 as zlib's, bit by bit, as archive_test has it.
uint32_t esp_rom_crc32_le(uint32_t crc, const uint8_t *buf, uint32_t len)
{
    crc = ~crc;
    for (uint32_t i = 0; i < len; ++i) {
        crc ^= buf[i];
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}

namespace cache = recording_archive_service::index_cache;

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}

constexpr uint32_t kSize = 2 * cache::kCards * 4 * cache::kSector;  // each card's two halves of four sectors
esp_partition_t s_partition = {ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, 0x1800000, kSize, "idxcache"};
std::vector<uint8_t> s_flash(kSize, 0xff);
std::string s_label_asked;
int s_finds = 0;

// The caller's payload: a write handed a pointer inside it read PSRAM with the cache off.
const uint8_t *s_payload = nullptr;
size_t s_payload_size = 0;
int s_writes = 0;
size_t s_largest_write = 0;
bool s_from_payload = false;
int s_refuse_write = 0;  // the write to refuse, counted from 1; 0 refuses none
bool s_refuse_erase = false;

}  // namespace

const esp_partition_t *esp_partition_find_first(esp_partition_type_t type, esp_partition_subtype_t, const char *label)
{
    ++s_finds;
    s_label_asked = label != nullptr ? label : "";
    return type == ESP_PARTITION_TYPE_DATA && s_label_asked == "idxcache" ? &s_partition : nullptr;
}

esp_err_t esp_partition_read(const esp_partition_t *partition, size_t offset, void *dst, size_t size)
{
    if (partition != &s_partition || offset + size > kSize) {
        return ESP_FAIL;
    }
    std::memcpy(dst, s_flash.data() + offset, size);
    return ESP_OK;
}

esp_err_t esp_partition_write(const esp_partition_t *partition, size_t offset, const void *src, size_t size)
{
    ++s_writes;
    s_largest_write = std::max(s_largest_write, size);
    const auto *from = static_cast<const uint8_t *>(src);
    if (s_payload != nullptr && from >= s_payload && from < s_payload + s_payload_size) {
        s_from_payload = true;
    }
    if (partition != &s_partition || offset + size > kSize || s_writes == s_refuse_write) {
        return ESP_FAIL;
    }
    std::memcpy(s_flash.data() + offset, src, size);
    return ESP_OK;
}

esp_err_t esp_partition_erase_range(const esp_partition_t *partition, size_t offset, size_t size)
{
    if (partition != &s_partition || s_refuse_erase || offset % cache::kSector != 0 || size % cache::kSector != 0 ||
        offset + size > kSize) {
        return ESP_FAIL;
    }
    std::memset(s_flash.data() + offset, 0xff, size);
    return ESP_OK;
}

namespace {

void Watch(const std::vector<uint8_t> &payload)
{
    s_payload = payload.data();
    s_payload_size = payload.size();
    s_writes = 0;
    s_largest_write = 0;
    s_from_payload = false;
}

void TestStore()
{
    const cache::Store *store = cache::DefaultStore();
    Check(store != nullptr && s_label_asked == "idxcache", "the store is the idxcache partition, found by its label");
    Check(store != nullptr && store->size == kSize, "and is the partition's size");
    Check(cache::DefaultStore() == store && s_finds == 1,
          "made once: a second ask is the same store, the table not read again");
    if (store == nullptr) {
        return;
    }

    // A payload of two sectors and a part: three writes, none over a sector, none from the payload itself.
    std::vector<uint8_t> payload(2 * cache::kSector + 1000);
    for (size_t i = 0; i < payload.size(); ++i) {
        payload[i] = static_cast<uint8_t>(i * 7 + 3);
    }
    Watch(payload);
    Check(store->erase(cache::kSector, 3 * cache::kSector), "the sectors erased");
    Check(store->write(cache::kSector, payload.data(), payload.size()), "a payload of two sectors and a part written");
    Check(s_writes == 3 && s_largest_write == cache::kSector,
          "a sector at a time (" + std::to_string(s_writes) + " writes)");
    Check(!s_from_payload, "each through the store's own buffer, never read from the payload with the cache off");
    std::vector<uint8_t> back(payload.size());
    Check(store->read(cache::kSector, back.data(), back.size()) && back == payload, "and reads back whole");

    // The flash refuses the second sector: the write is false and goes no further.
    Watch(payload);
    s_refuse_write = 2;
    Check(!store->write(cache::kSector, payload.data(), payload.size()), "a sector the flash refuses fails the write");
    Check(s_writes == 2, "and nothing after it is written");
    s_refuse_write = 0;
    s_refuse_erase = true;
    Check(!store->erase(0, cache::kSector), "an erase the flash refuses is false");
    s_refuse_erase = false;
    Check(!store->read(kSize, back.data(), 1), "a read past the partition is false");
}

// The copy as the archive keeps it: saved through the board's store, loaded back for the same card, for no other.
void TestCopy()
{
    const cache::Store *store = cache::DefaultStore();
    if (store == nullptr) {
        Check(false, "a store to save through");
        return;
    }
    cache::Bytes payload;
    for (int i = 0; i < 9000; ++i) {
        payload.push_back(static_cast<uint8_t>(i % 251));
    }
    s_payload = payload.data();
    s_payload_size = payload.size();
    s_from_payload = false;
    Check(cache::Save(*store, 0x5ec0de, payload), "a copy saved through the partition");
    Check(!s_from_payload, "its payload copied through the buffer");
    cache::Bytes loaded;
    bool last_used = false;
    Check(cache::Load(*store, 0x5ec0de, &loaded, &last_used) && last_used && loaded.size() == payload.size() &&
              std::memcmp(loaded.data(), payload.data(), payload.size()) == 0,
          "and loads back whole for its card");
    Check(!cache::Load(*store, 0x0dd, &loaded, &last_used), "but not for another card");
    Check(cache::Clear(*store, 0x5ec0de) && !cache::Load(*store, 0x5ec0de, &loaded, &last_used),
          "cleared, as after a format, nothing loads");
}

}  // namespace

int main()
{
    TestStore();
    TestCopy();
    std::printf("index_cache_flash test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
