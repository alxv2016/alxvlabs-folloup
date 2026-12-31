// The cards' slots of the index's copies in the flash (index_cache.h). Each half's first sector holds its header; the
// payload follows from its second. A header is written only after the payload it describes, so a power cut leaves no
// header over half a payload.
#include "index_cache.h"

#include <array>
#include <cstring>

#include "esp_log.h"
#include "esp_rom_crc.h"

namespace recording_archive_service::index_cache {
namespace {

constexpr const char *kTag = "IndexCache";
constexpr uint32_t kMagic = 0x43495546;  // "FUIC"
constexpr int kHalves = 2 * kCards;      // half h is in slot h / 2, beside half h ^ 1

struct Header {
    uint32_t magic = kMagic;
    uint16_t format = kFormat;
    uint16_t header_size = sizeof(Header);
    uint32_t sequence = 0;  // one more than the store's newest copy when it was written
    uint32_t length = 0;    // the payload's bytes
    uint64_t card = 0;      // storage_service::CardIdentity() of the card it lists
    uint32_t payload_crc = 0;
    uint32_t header_crc = 0;  // over every field above
};
static_assert(sizeof(Header) == 32, "the header's layout is the format's");

uint32_t Crc(const void *data, size_t length)
{
    return esp_rom_crc32_le(0, static_cast<const uint8_t *>(data), static_cast<uint32_t>(length));
}

uint32_t HeaderCrc(const Header &header)
{
    return Crc(&header, offsetof(Header, header_crc));
}

size_t HalfSize(const Store &store)
{
    return (store.size / kHalves) / kSector * kSector;
}

size_t HalfOffset(const Store &store, int half)
{
    return static_cast<size_t>(half) * HalfSize(store);
}

// a is newer than b, the sequence read round its wrap.
bool NewerSequence(uint32_t a, uint32_t b)
{
    return static_cast<int32_t>(a - b) > 0;
}

// What the store holds: each half's header, `whole` when it reads and checks. The payloads are not checked here.
struct Halves {
    std::array<Header, kHalves> headers;
    std::array<bool, kHalves> whole = {};

    // The newer of two halves, either -1 for none; -1 when neither is whole.
    int Newer(int a, int b) const
    {
        const bool has_a = a >= 0 && whole[a], has_b = b >= 0 && whole[b];
        if (has_a && has_b) {
            return NewerSequence(headers[b].sequence, headers[a].sequence) ? b : a;
        }
        return has_a ? a : has_b ? b : -1;
    }
    int NewestOfSlot(int slot) const { return Newer(2 * slot, 2 * slot + 1); }
    int Newest() const
    {
        int newest = -1;
        for (int half = 0; half < kHalves; ++half) {
            newest = Newer(newest, half);
        }
        return newest;
    }
};

Halves ReadHeaders(const Store &store)
{
    Halves halves;
    for (int half = 0; half < kHalves; ++half) {
        Header &header = halves.headers[half];
        halves.whole[half] = store.read(HalfOffset(store, half), &header, sizeof(header)) && header.magic == kMagic &&
                             header.format == kFormat && header.header_size == sizeof(Header) &&
                             header.header_crc == HeaderCrc(header) && header.length <= HalfSize(store) - kSector;
    }
    return halves;
}

// The slot a save for `card` writes: the one whose newest copy is this card's, else an empty one, else the one whose
// newest copy is the oldest. A card that lost its slot may still have an older copy beside its successor's; that slot
// is the successor's.
int SlotFor(const Halves &halves, uint64_t card)
{
    int oldest = -1, empty = -1;
    for (int slot = 0; slot < kCards; ++slot) {
        const int newest = halves.NewestOfSlot(slot);
        if (newest < 0) {
            empty = empty < 0 ? slot : empty;
            continue;
        }
        if (halves.headers[newest].card == card) {
            return slot;
        }
        if (oldest < 0 || NewerSequence(halves.headers[halves.NewestOfSlot(oldest)].sequence,
                                        halves.headers[newest].sequence)) {
            oldest = slot;
        }
    }
    return empty >= 0 ? empty : oldest;
}

}  // namespace

bool Load(const Store &store, uint64_t card, Bytes *payload, bool *last_used)
{
    *last_used = false;
    if (HalfSize(store) < 2 * kSector || card == 0) {
        return false;
    }
    Halves halves = ReadHeaders(store);
    const int store_newest = halves.Newest();
    // The card's newest first; a payload that does not check falls back to the one before it.
    for (;;) {
        int newest = -1;
        for (int half = 0; half < kHalves; ++half) {
            if (halves.whole[half] && halves.headers[half].card == card) {
                newest = halves.Newer(newest, half);
            }
        }
        if (newest < 0) {
            payload->clear();
            return false;
        }
        payload->assign(halves.headers[newest].length, 0);
        if (store.read(HalfOffset(store, newest) + kSector, payload->data(), payload->size()) &&
            Crc(payload->data(), payload->size()) == halves.headers[newest].payload_crc) {
            *last_used = newest == store_newest;
            return true;
        }
        ESP_LOGW(kTag, "slot %d, half %d: the payload does not check", newest / 2, newest % 2);
        halves.whole[newest] = false;
    }
}

bool Save(const Store &store, uint64_t card, const Bytes &payload)
{
    const size_t half_size = HalfSize(store);
    if (half_size < 2 * kSector || card == 0 || payload.size() > half_size - kSector) {
        ESP_LOGW(kTag, "%u bytes do not fit half a slot of %u", static_cast<unsigned>(payload.size()),
                 static_cast<unsigned>(half_size));
        return false;
    }
    const Halves halves = ReadHeaders(store);
    const int store_newest = halves.Newest();
    const int slot = SlotFor(halves, card);
    const int half = halves.NewestOfSlot(slot) == 2 * slot ? 2 * slot + 1 : 2 * slot;
    const size_t base = HalfOffset(store, half);
    // One sector at a time, so the flash's cache is off for one sector's erase at most (index_cache_flash.cpp).
    const size_t span = kSector + (payload.size() + kSector - 1) / kSector * kSector;
    for (size_t at = 0; at < span; at += kSector) {
        if (!store.erase(base + at, kSector)) {
            return false;
        }
    }
    if (!payload.empty() && !store.write(base + kSector, payload.data(), payload.size())) {
        return false;
    }
    Header header;
    header.sequence = store_newest < 0 ? 1 : halves.headers[store_newest].sequence + 1;
    header.length = static_cast<uint32_t>(payload.size());
    header.card = card;
    header.payload_crc = Crc(payload.data(), payload.size());
    header.header_crc = HeaderCrc(header);
    return store.write(base, &header, sizeof(header));
}

bool Clear(const Store &store, uint64_t card)
{
    if (HalfSize(store) < 2 * kSector) {
        return false;
    }
    const Halves halves = ReadHeaders(store);
    bool cleared = true;
    for (int half = 0; half < kHalves; ++half) {
        if (halves.whole[half] && halves.headers[half].card == card) {
            cleared = store.erase(HalfOffset(store, half), kSector) && cleared;
        }
    }
    return cleared;
}

}  // namespace recording_archive_service::index_cache
