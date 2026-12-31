// The archive's index kept in the flash, so a boot shows Home and the lists without reading the card's recordings
// (APP_ARCHITECTURE §12, The index in the flash). Private to recording_archive_service, which encodes its index into
// the payload and decodes it back; this file keeps the bytes whole across a power cut, and each card's apart.
//
// The store is kCards slots, one a card, each in two halves. A save writes the half of the card's slot not holding the
// slot's newest copy: its sectors erased, the payload written, the header last, so a half cut short has no valid
// header and the other stands. A load takes the newest half whose header and payload check, for the card the caller
// names. A sequence runs over the whole store, one more at each save, so the slot whose newest copy is the oldest
// belongs to the card used longest ago, and a card with no slot takes that one when none is empty. The flash's upper
// 16 MB holds data only, read and written through esp_partition and never mapped (STICKY_HARDWARE_SPECS §2).

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "recording_service.h"

namespace recording_archive_service::index_cache {

// The flash's erase unit; a half's header takes its first, the payload starts at the next.
constexpr size_t kSector = 4096;
// The cards whose index is kept: 1 MB each of the 8 MB partition. With every snippet full, a half holds about 3,000
// recordings in one-byte characters and 1,500 in four-byte ones (the person's choice of 2026-12-30, "8 cards").
constexpr int kCards = 8;

// Where the copies are kept: the partition on the board, a block of memory in the host tests. Offsets are from the
// store's start; erase takes whole sectors. Each returns false when the flash refused.
struct Store {
    size_t size = 0;  // at least two sectors in each half of each slot
    bool (*read)(size_t offset, void *out, size_t length) = nullptr;
    bool (*write)(size_t offset, const void *data, size_t length) = nullptr;
    bool (*erase)(size_t offset, size_t length) = nullptr;
};

// A payload in PSRAM: a few hundred kilobytes at the counts the lists reach.
using Bytes = std::vector<uint8_t, recording_service::PsramAllocator<uint8_t>>;

// The payload's and the store's layout: a change to either, or to the metadata the payload holds, takes a new number,
// and a copy of another number is never loaded: its card is then one not seen before, until Scan files.
constexpr uint16_t kFormat = 2;

// The store the archive uses: the `idxcache` partition on the board (index_cache_flash.cpp), null when the partition
// table has none. The host tests define their own.
const Store *DefaultStore();

// The newest whole copy for `card` (storage_service::CardIdentity), into *payload. False when no half holds one.
// `*last_used` says whether it is the store's newest copy of any card: when it is not, the caller saves it again, so
// the card put in now is not the next to lose its slot.
bool Load(const Store &store, uint64_t card, Bytes *payload, bool *last_used);
// Writes `payload` for `card` to its slot, or, for a card with none, to an empty one, else to that of the card used
// longest ago. False when it does not fit or the flash refused; the slot's other half still holds the copy before it.
bool Save(const Store &store, uint64_t card, const Bytes &payload);
// Erases the headers of every half that holds `card`, so no copy of its index loads: after a format. The other cards'
// copies stay. True when it had none.
bool Clear(const Store &store, uint64_t card);

}  // namespace recording_archive_service::index_cache
