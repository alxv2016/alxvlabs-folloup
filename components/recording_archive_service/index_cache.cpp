// The two slots of the index's copy in the flash (index_cache.h). Each slot's first sector holds its header; the
// payload follows from its second. A header is written only after the payload it describes, so a power cut leaves no
// header over half a payload.
#include "index_cache.h"

#include <cstring>

#include "esp_log.h"
#include "esp_rom_crc.h"

namespace recording_archive_service::index_cache {
namespace {

constexpr const char *kTag = "IndexCache";
constexpr uint32_t kMagic = 0x43495546;  // "FUIC"

struct Header {
    uint32_t magic = kMagic;
    uint16_t format = kFormat;
    uint16_t header_size = sizeof(Header);
    uint32_t sequence = 0;  // one more than the slot it replaced: the higher of two whole slots is the newer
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

size_t SlotSize(const Store &store)
{
    return (store.size / 2) / kSector * kSector;
}

size_t SlotOffset(const Store &store, int slot)
{
    return slot == 0 ? 0 : SlotSize(store);
}

// The slot's header, when it reads and checks; its card is not checked here.
bool ReadHeader(const Store &store, int slot, Header *header)
{
    if (!store.read(SlotOffset(store, slot), header, sizeof(*header))) {
        return false;
    }
    return header->magic == kMagic && header->format == kFormat && header->header_size == sizeof(Header) &&
           header->header_crc == HeaderCrc(*header) && header->length <= SlotSize(store) - kSector;
}

// a is newer than b, the sequence read round its wrap.
bool NewerSequence(uint32_t a, uint32_t b)
{
    return static_cast<int32_t>(a - b) > 0;
}

}  // namespace

bool Load(const Store &store, uint64_t card, Bytes *payload)
{
    if (SlotSize(store) < 2 * kSector || card == 0) {
        return false;
    }
    Header headers[2];
    bool whole[2] = {ReadHeader(store, 0, &headers[0]) && headers[0].card == card,
                     ReadHeader(store, 1, &headers[1]) && headers[1].card == card};
    // The newer first; a payload that does not check falls back to the other.
    int order[2] = {0, 1};
    if (whole[0] && whole[1] && NewerSequence(headers[1].sequence, headers[0].sequence)) {
        order[0] = 1;
        order[1] = 0;
    }
    for (int slot : order) {
        if (!whole[slot]) {
            continue;
        }
        payload->assign(headers[slot].length, 0);
        if (store.read(SlotOffset(store, slot) + kSector, payload->data(), payload->size()) &&
            Crc(payload->data(), payload->size()) == headers[slot].payload_crc) {
            return true;
        }
        ESP_LOGW(kTag, "slot %d's payload does not check", slot);
    }
    payload->clear();
    return false;
}

bool Save(const Store &store, uint64_t card, const Bytes &payload)
{
    const size_t slot_size = SlotSize(store);
    if (slot_size < 2 * kSector || card == 0 || payload.size() > slot_size - kSector) {
        ESP_LOGW(kTag, "%u bytes do not fit a slot of %u", static_cast<unsigned>(payload.size()),
                 static_cast<unsigned>(slot_size));
        return false;
    }
    // The slot to write is the one not holding the newest whole copy, of any card.
    Header headers[2];
    const bool whole[2] = {ReadHeader(store, 0, &headers[0]), ReadHeader(store, 1, &headers[1])};
    int newest = -1;
    if (whole[0] && (!whole[1] || !NewerSequence(headers[1].sequence, headers[0].sequence))) {
        newest = 0;
    } else if (whole[1]) {
        newest = 1;
    }
    const int slot = newest == 0 ? 1 : 0;
    const size_t base = SlotOffset(store, slot);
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
    header.sequence = newest < 0 ? 1 : headers[newest].sequence + 1;
    header.length = static_cast<uint32_t>(payload.size());
    header.card = card;
    header.payload_crc = Crc(payload.data(), payload.size());
    header.header_crc = HeaderCrc(header);
    return store.write(base, &header, sizeof(header));
}

bool Clear(const Store &store)
{
    if (SlotSize(store) < 2 * kSector) {
        return false;
    }
    return store.erase(SlotOffset(store, 0), kSector) && store.erase(SlotOffset(store, 1), kSector);
}

}  // namespace recording_archive_service::index_cache
