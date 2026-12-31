// Host test of the card's sector cache (components/storage_service/sector_cache.cpp) over a card of the test's own,
// each of whose sectors holds its number and how often it was written. It checks that a folder read in a row reaches
// the card once, eight sectors at a time, and not again; that a sector read out of a row is read alone; that no read
// passes the card's end; that a failed read keeps nothing; that a write, a hold of the card by another operation and a
// remount are never answered from what was kept; and that the oldest line makes room.
// host-sources: components/storage_service/sector_cache.cpp
// Build and run: bash tests/host/run.sh sector_cache

#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "../../components/storage_service/sector_cache.h"
#include "esp_heap_caps.h"

namespace {

using storage_service::SectorCache;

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

struct Asked {
    uint32_t sector;
    uint32_t count;
    bool operator==(const Asked &) const = default;
};
std::vector<Asked> s_asked;                // each read of the card, in order
std::map<uint32_t, uint32_t> s_written;    // how often each sector was written
bool s_card_fails = false;
uint32_t s_bad_sector = UINT32_MAX;        // a read that takes it in fails
constexpr uint32_t kCardSectors = 100003;  // not a whole number of lines

bool ReadCard(uint8_t *out, uint32_t sector, uint32_t count)
{
    s_asked.push_back({sector, count});
    if (s_card_fails || (s_bad_sector >= sector && s_bad_sector < sector + count)) {
        return false;
    }
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t words[2] = {sector + i, s_written[sector + i]};
        std::memset(out + i * SectorCache::kSectorBytes, 0, SectorCache::kSectorBytes);
        std::memcpy(out + i * SectorCache::kSectorBytes, words, sizeof words);
    }
    return true;
}

constexpr SectorCache::Card kCard = {.read = ReadCard, .sectors = kCardSectors};

// Reads a sector through the cache: true when it is the sector asked for, as last written.
bool Reads(SectorCache &cache, uint32_t sector)
{
    uint8_t out[SectorCache::kSectorBytes] = {};
    uint32_t words[2] = {};
    const bool read = cache.Read(kCard, sector, out);
    std::memcpy(words, out, sizeof words);
    return read && words[0] == sector && words[1] == s_written[sector];
}

bool ReadsRow(SectorCache &cache, uint32_t first, uint32_t count)
{
    bool ok = true;
    for (uint32_t i = 0; i < count; ++i) {
        ok = Reads(cache, first + i) && ok;
    }
    return ok;
}

void TestFolderReadOnce()
{
    const auto cache = SectorCache::Make();
    s_asked.clear();
    Check(ReadsRow(*cache, 800, 32), "a folder's 32 sectors read right");
    Check(s_asked == std::vector<Asked>{{800, 1}, {801, 7}, {808, 8}, {816, 8}, {824, 8}},
          "the first alone, the rest of its line with the second, then a line at a time");
    s_asked.clear();
    Check(ReadsRow(*cache, 800, 32) && ReadsRow(*cache, 800, 9) && s_asked.empty(), "and again from the cache alone");

    Check(Reads(*cache, 5000) && Reads(*cache, 7003) && Reads(*cache, 5000), "sectors out of a row");
    Check(s_asked == std::vector<Asked>{{5000, 1}, {7003, 1}}, "are each read alone, and kept");
}

void TestCardsEnd()
{
    const auto cache = SectorCache::Make();
    s_asked.clear();
    Check(ReadsRow(*cache, kCardSectors - 3, 3), "the card's last three sectors");
    Check(s_asked == std::vector<Asked>{{kCardSectors - 3, 1}, {kCardSectors - 2, 2}}, "none past its end asked for");
}

void TestFailedRead()
{
    const auto cache = SectorCache::Make();
    s_card_fails = true;
    Check(!Reads(*cache, 40), "a card that fails: the read fails");
    s_card_fails = false;
    s_asked.clear();
    Check(Reads(*cache, 40) && s_asked.size() == 1, "and nothing was kept of it");

    s_bad_sector = 86;
    Check(ReadsRow(*cache, 80, 6), "the sectors before a bad one read, though the line with it does not");
    Check(!Reads(*cache, 86) && Reads(*cache, 87), "the bad one alone fails");
    s_bad_sector = UINT32_MAX;
}

void TestChangedCard()
{
    const auto cache = SectorCache::Make();
    cache->BeginHold(7);
    Check(ReadsRow(*cache, 80, 24), "three lines kept in one hold of the card");
    s_asked.clear();
    cache->BeginHold(8);
    Check(ReadsRow(*cache, 80, 24) && s_asked.empty(), "the next hold reads them with no read of the card");

    cache->Forget(95, 2);  // the last sector of the second line, the first of the third
    s_written[95] = 1;
    s_written[96] = 1;
    Check(ReadsRow(*cache, 80, 24), "a write across two lines reads back as written");
    Check(!s_asked.empty() && s_asked.front().sector == 88, "the line before it still kept");

    s_written[81] = 1;
    cache->BeginHold(10);
    Check(ReadsRow(*cache, 80, 24), "after another operation's hold, the card as it left it");
    s_written[82] = 1;
    cache->Clear();
    Check(ReadsRow(*cache, 80, 24), "and after a remount");
}

void TestOldestMakesRoom()
{
    const auto cache = SectorCache::Make();
    constexpr uint32_t kLine = SectorCache::kLineSectors;
    for (uint32_t i = 0; i < SectorCache::kLines; ++i) {
        Check(Reads(*cache, i * kLine), "a line filled");
    }
    Check(Reads(*cache, 0), "the first line read again");
    Check(Reads(*cache, SectorCache::kLines * kLine), "one line more than it holds");
    s_asked.clear();
    Check(Reads(*cache, 0) && s_asked.empty(), "the line read lately stays");
    Check(Reads(*cache, kLine) && s_asked.size() == 1, "the one read longest ago made room");
}

void TestNoMemory()
{
    static int s_refuse;  // the allocation refused: the PSRAM, then the internal line
    static int s_asked_for;
    for (s_refuse = 0; s_refuse < 2; ++s_refuse) {
        s_asked_for = 0;
        host_stub::g_malloc = [](size_t, uint32_t) { return s_asked_for++ != s_refuse; };
        Check(SectorCache::Make() == nullptr, "no memory: no cache");
    }
    host_stub::g_malloc = [](size_t size, uint32_t caps) {
        Check(size == 4096 ? (caps & MALLOC_CAP_INTERNAL) != 0 && (caps & MALLOC_CAP_DMA) != 0
                           : size == 512 * 1024 && (caps & MALLOC_CAP_SPIRAM) != 0,
              "512 KB of PSRAM, and one line the card's DMA can write");
        return true;
    };
    Check(SectorCache::Make() != nullptr, "with memory: a cache");
    host_stub::g_malloc = nullptr;
}

}  // namespace

int main()
{
    TestFolderReadOnce();
    TestCardsEnd();
    TestFailedRead();
    TestChangedCard();
    TestOldestMakesRoom();
    TestNoMemory();
    std::printf("sector cache test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
