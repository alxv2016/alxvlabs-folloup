// The card's 512-byte sectors as a row of handlers read them, kept in PSRAM. FatFs finds a file by reading its folder
// from the start, one sector at a time, so opening every file of a full folder reads the same sectors over and over
// (APP_ARCHITECTURE §12, Scan files). Private to storage_service: CachedReads owns one and puts it under FatFs.
//
// Threads: none of its own; storage_service calls it with the shared bus and the card held.

#pragma once

#include <array>
#include <cstdint>
#include <memory>

namespace storage_service {

class SectorCache {
public:
    static constexpr uint32_t kSectorBytes = 512;
    static constexpr uint32_t kLineSectors = 8;  // what one read of the card takes at most, 4 KB
    static constexpr uint32_t kLines = 128;      // 512 KB: the folder entries of more than 1,000 recordings

    // The card under it: `read` fills `out` with `count` sectors, false when the card fails.
    struct Card {
        bool (*read)(uint8_t *out, uint32_t sector, uint32_t count) = nullptr;
        uint32_t sectors = 0;
    };

    // Null when there is no memory for it.
    static std::unique_ptr<SectorCache> Make();
    ~SectorCache();
    SectorCache(const SectorCache &) = delete;
    SectorCache &operator=(const SectorCache &) = delete;

    // The card's holds are counted. One that does not follow this cache's last came after another operation had the
    // card, which may have written it, so nothing kept is used again.
    void BeginHold(uint32_t hold);
    // One sector into `out`, from the cache or the card. A sector that follows the one asked for last brings the rest of
    // its line with it, as a folder is read in a row; any other is read alone, as most of a recording's files hold one.
    // False when the card fails: the caller then clears the cache, so what is kept never answers for a card that is gone.
    bool Read(const Card &card, uint32_t sector, uint8_t *out);
    // Sectors about to be written.
    void Forget(uint32_t first, uint32_t count);
    void Clear();

private:
    struct Line {
        uint32_t base = kNone;  // its first sector
        uint32_t used = 0;      // when it was last read, for the oldest to make room
        uint8_t valid = 0;      // a bit for each sector it holds
    };
    static constexpr uint32_t kNone = UINT32_MAX;
    static_assert(kLineSectors == 8, "Line::valid holds a bit a sector");

    SectorCache() = default;
    Line &LineFor(uint32_t base);
    uint8_t *DataOf(const Line &line);

    std::array<Line, kLines> lines_ = {};
    uint8_t *data_ = nullptr;    // PSRAM, kLines lines
    uint8_t *bounce_ = nullptr;  // internal, one line: the card's DMA does not write PSRAM
    uint32_t clock_ = 0;
    uint32_t last_sector_ = kNone;
    uint32_t last_hold_ = 0;
};

}  // namespace storage_service
