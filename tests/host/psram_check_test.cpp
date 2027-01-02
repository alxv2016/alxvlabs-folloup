// Host tests of the PSRAM test's pattern and passes (components/board/psram_check.h): memory that is good, a bit stuck
// low and a bit stuck high, and an address that reaches another's cell, within a span and across two
// (STICKY_HARDWARE_SPECS §7.1). The memory is a stand-in that holds the faults; nothing here needs a board.
// Build and run: bash tests/host/run.sh psram_check

#include <cstdint>
#include <cstdio>
#include <map>

#include "../../components/board/psram_check.h"

using namespace board;

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const char *what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what);
    }
}

// Memory with faults put in. `address_kept` is the address lines that work: a line cleared from it is stuck low, so two
// addresses that differ in it alone reach one cell. A stuck bit is one of one cell's.
struct FakeMemory {
    std::uintptr_t address_kept = ~std::uintptr_t{0};
    std::uintptr_t stuck_cell = 0;
    std::uint32_t stuck_low = 0;
    std::uint32_t stuck_high = 0;
    std::map<std::uintptr_t, std::uint32_t> cells;
    std::size_t writes = 0;

    void Write(std::uintptr_t address, std::uint32_t value)
    {
        ++writes;
        const std::uintptr_t cell = address & address_kept;
        if (cell == stuck_cell) {
            value = (value & ~stuck_low) | stuck_high;
        }
        cells[cell] = value;
    }
    std::uint32_t Read(std::uintptr_t address) { return cells[address & address_kept]; }
};

constexpr std::uintptr_t kBase = 0x3C400000;
constexpr std::size_t kBytes = 64 * 1024;
constexpr std::size_t kWords = kBytes / 32;

void TestGoodMemory()
{
    FakeMemory memory;
    const MemorySpan spans[] = {{kBase, kBytes}};
    const MemoryCheck check = CheckMemory(memory, spans, 1);
    Check(check.Passed(), "good memory passes");
    Check(check.tested == kWords && memory.writes == kWords, "one word every 32 bytes is written and read");
    Check(check.wrong == 0 && check.first_wrong == 0, "good memory names no wrong word");
}

void TestSpans()
{
    // The words ESP-IDF's test takes: on 32-byte boundaries, and none past a span's end.
    FakeMemory memory;
    const MemorySpan spans[] = {{kBase + 4, 100}, {kBase + 0x1000, 36}, {kBase + 0x2000, 3}};
    const MemoryCheck check = CheckMemory(memory, spans, 3);
    Check(check.tested == 5, "words are taken at 32-byte boundaries inside each span");
    Check(memory.cells.count(kBase + 32) == 1 && memory.cells.count(kBase) == 0 && memory.cells.count(kBase + 4) == 0,
          "a span's first tested word is its first 32-byte boundary");
    Check(memory.cells.count(kBase + 0x1020) == 1 && memory.cells.count(kBase + 0x2000) == 0,
          "a word is tested only when all of it is inside the span");
    Check(MemoryCheckValue(kBase) != MemoryCheckValue(kBase + 32), "two tested words are given different values");

    const MemoryCheck nothing = CheckMemory(memory, spans, 0);
    Check(!nothing.Passed(), "testing nothing is not a pass");
}

void TestStuckBit()
{
    // One of the two stuck levels is the value the pattern gives that bit, which one pattern cannot tell apart, as
    // ESP-IDF's cannot; the other shows.
    const std::uintptr_t cell = kBase + 32 * 100;
    for (const std::uint32_t bit : {0x00000001u, 0x00010000u, 0x80000000u}) {
        const bool expected_high = (MemoryCheckValue(cell) & bit) != 0;
        FakeMemory memory;
        memory.stuck_cell = cell;
        (expected_high ? memory.stuck_low : memory.stuck_high) = bit;
        const MemorySpan spans[] = {{kBase, kBytes}};
        const MemoryCheck check = CheckMemory(memory, spans, 1);
        Check(!check.Passed() && check.wrong == 1 && check.first_wrong == cell, "a stuck bit fails, at its word");
    }
}

void TestAddressFault()
{
    // Address line 12 stuck low: kBase and kBase + 4096 reach one cell, and the later write wins.
    FakeMemory memory;
    memory.address_kept = ~std::uintptr_t{0x1000};
    const MemorySpan spans[] = {{kBase, 8192}};
    const MemoryCheck check = CheckMemory(memory, spans, 1);
    Check(!check.Passed(), "two addresses that reach one cell fail");
    Check(check.wrong == 128 && check.first_wrong == kBase, "every word the fault reaches is wrong, the first first");
}

void TestAddressFaultAcrossSpans()
{
    // The same fault between two spans: it shows only because every span is written before any is read.
    FakeMemory memory;
    memory.address_kept = ~std::uintptr_t{0x100000};
    const MemorySpan spans[] = {{kBase, 4096}, {kBase + 0x100000, 4096}};
    const MemoryCheck check = CheckMemory(memory, spans, 2);
    Check(!check.Passed() && check.wrong == 128 && check.first_wrong == kBase, "an address fault across two spans fails");
}

}  // namespace

int main()
{
    TestGoodMemory();
    TestSpans();
    TestStuckBit();
    TestAddressFault();
    TestAddressFaultAcrossSpans();
    std::printf("psram_check_test: %d checks, %d failures\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
