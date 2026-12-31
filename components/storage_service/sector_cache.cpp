#include "sector_cache.h"

#include <algorithm>
#include <cstring>
#include <new>

#include "esp_heap_caps.h"

namespace storage_service {

std::unique_ptr<SectorCache> SectorCache::Make()
{
    std::unique_ptr<SectorCache> cache(new (std::nothrow) SectorCache());
    if (cache == nullptr) {
        return nullptr;
    }
    constexpr size_t kLineBytes = kLineSectors * kSectorBytes;
    cache->data_ = static_cast<uint8_t *>(heap_caps_malloc(kLines * kLineBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    cache->bounce_ = static_cast<uint8_t *>(heap_caps_malloc(kLineBytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA));
    return cache->data_ != nullptr && cache->bounce_ != nullptr ? std::move(cache) : nullptr;
}

SectorCache::~SectorCache()
{
    heap_caps_free(data_);
    heap_caps_free(bounce_);
}

void SectorCache::BeginHold(uint32_t hold)
{
    if (hold != last_hold_ + 1) {
        Clear();
    }
    last_hold_ = hold;
}

SectorCache::Line &SectorCache::LineFor(uint32_t base)
{
    Line *oldest = lines_.data();
    for (Line &line : lines_) {
        if (line.base == base) {
            return line;
        }
        if (line.used < oldest->used) {
            oldest = &line;
        }
    }
    *oldest = {.base = base};
    return *oldest;
}

uint8_t *SectorCache::DataOf(const Line &line)
{
    return data_ + static_cast<size_t>(&line - lines_.data()) * kLineSectors * kSectorBytes;
}

bool SectorCache::Read(const Card &card, uint32_t sector, uint8_t *out)
{
    const bool follows = last_sector_ != kNone && sector == last_sector_ + 1;
    last_sector_ = sector;
    const uint32_t at = sector % kLineSectors;
    Line &line = LineFor(sector - at);
    line.used = ++clock_;
    uint8_t *const kept = DataOf(line);
    if ((line.valid & (1U << at)) == 0) {
        const uint32_t left = sector < card.sectors ? card.sectors - sector : 1;  // never past the card's end
        uint32_t count = follows ? std::min(kLineSectors - at, left) : 1;
        if (!card.read(bounce_, sector, count)) {
            // One bad sector further on fails the whole read, not the sector asked for.
            if (count == 1 || !card.read(bounce_, sector, 1)) {
                return false;
            }
            count = 1;
        }
        std::memcpy(kept + at * kSectorBytes, bounce_, count * kSectorBytes);
        line.valid |= static_cast<uint8_t>(((1U << count) - 1) << at);
    }
    std::memcpy(out, kept + at * kSectorBytes, kSectorBytes);
    return true;
}

void SectorCache::Forget(uint32_t first, uint32_t count)
{
    for (Line &line : lines_) {
        if (line.base != kNone && line.base < first + count && first < line.base + kLineSectors) {
            line = {};
        }
    }
}

void SectorCache::Clear()
{
    lines_.fill({});
    last_sector_ = kNone;
}

}  // namespace storage_service
