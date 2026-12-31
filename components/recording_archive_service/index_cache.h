// The archive's index kept in the flash, so the boot shows Home and the lists from it before the SD card is read
// (APP_ARCHITECTURE §12, The index in the flash). Private to recording_archive_service, which encodes its index into
// the payload and decodes it back; this file keeps the bytes whole across a power cut.
//
// The store is two slots, the halves of the `idxcache` partition. A save writes the slot not holding the newest copy:
// its sectors erased, the payload written, the header last, so a slot cut short has no valid header and the other slot
// stands. A load takes the newest slot whose header and payload check, for the card the caller names. The flash's
// upper 16 MB holds data only, read and written through esp_partition and never mapped (STICKY_HARDWARE_SPECS §2).

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "recording_service.h"

namespace recording_archive_service::index_cache {

// The flash's erase unit; a slot's header takes its first, the payload starts at the next.
constexpr size_t kSector = 4096;

// Where the copy is kept: the partition on the board, a block of memory in the host tests. Offsets are from the
// store's start; erase takes whole sectors. Each returns false when the flash refused.
struct Store {
    size_t size = 0;  // a whole number of sectors in each half
    bool (*read)(size_t offset, void *out, size_t length) = nullptr;
    bool (*write)(size_t offset, const void *data, size_t length) = nullptr;
    bool (*erase)(size_t offset, size_t length) = nullptr;
};

// A payload in PSRAM: a few hundred kilobytes at the counts the lists reach.
using Bytes = std::vector<uint8_t, recording_service::PsramAllocator<uint8_t>>;

// The payload's layout: a change to it, or to the metadata it holds, takes a new number, and a copy of another number
// is never loaded, so the next boot reads the card.
constexpr uint16_t kFormat = 1;

// The store the archive uses: the `idxcache` partition on the board (index_cache_flash.cpp), null when the partition
// table has none. The host tests define their own.
const Store *DefaultStore();

// The newest whole copy for `card` (storage_service::CardIdentity), into *payload. False when neither slot holds one.
bool Load(const Store &store, uint64_t card, Bytes *payload);
// Writes `payload` for `card` to the slot the newest copy is not in. False when it does not fit or the flash refused;
// the other slot then still holds the copy before it.
bool Save(const Store &store, uint64_t card, const Bytes &payload);
// Erases both slots' headers, so no copy loads: after a format.
bool Clear(const Store &store);

}  // namespace recording_archive_service::index_cache
