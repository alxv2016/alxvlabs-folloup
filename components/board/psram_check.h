// The PSRAM test's pattern and its two passes, apart from the board so the host runs them (tests/host/psram_check_test.cpp).
// It tests what ESP-IDF's own does (esp_psram.c, s_test_psram): one word every 32 bytes, all of them written, then all of
// them read back. Where it runs and what it leaves untested: STICKY_HARDWARE_SPECS §7.1.

#pragma once

#include <cstddef>
#include <cstdint>

namespace board {

// One word of every 32 bytes, so one of every cache line.
inline constexpr std::uintptr_t kPsramCheckStride = 32;

// A stretch of memory to test.
struct MemorySpan {
    std::uintptr_t start = 0;
    std::size_t bytes = 0;
};

struct MemoryCheck {
    std::size_t tested = 0;          // words written and read back
    std::size_t wrong = 0;           // those that read back otherwise
    std::uintptr_t first_wrong = 0;  // the address of the first of them

    // Nothing tested is not a pass.
    bool Passed() const { return tested > 0 && wrong == 0; }
};

// What a tested word is given: its own address in words against 0xAAAAAAAA, so no two tested words hold the same value.
constexpr std::uint32_t MemoryCheckValue(std::uintptr_t address)
{
    return static_cast<std::uint32_t>(address / sizeof(std::uint32_t)) ^ 0xAAAAAAAAu;
}

// Calls `visit` with the address of each tested word: every 32nd byte from the span's first 32-byte boundary.
template <typename Visit>
void ForEachCheckedWord(const MemorySpan &span, Visit visit)
{
    const std::uintptr_t end = span.start + span.bytes;
    for (std::uintptr_t address = (span.start + kPsramCheckStride - 1) & ~(kPsramCheckStride - 1);
         address + sizeof(std::uint32_t) <= end; address += kPsramCheckStride) {
        visit(address);
    }
}

// Every span is written before any is read, so a word whose address reaches another's cell, in the same span or
// another, reads back wrong. `memory` gives Write(address, value) and Read(address).
template <typename Memory>
MemoryCheck CheckMemory(Memory &memory, const MemorySpan *spans, std::size_t count)
{
    for (std::size_t i = 0; i < count; ++i) {
        ForEachCheckedWord(spans[i],
                           [&](std::uintptr_t address) { memory.Write(address, MemoryCheckValue(address)); });
    }
    MemoryCheck check;
    for (std::size_t i = 0; i < count; ++i) {
        ForEachCheckedWord(spans[i], [&](std::uintptr_t address) {
            ++check.tested;
            if (memory.Read(address) != MemoryCheckValue(address) && check.wrong++ == 0) {
                check.first_wrong = address;
            }
        });
    }
    return check;
}

}  // namespace board
