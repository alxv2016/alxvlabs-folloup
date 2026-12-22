// A stand-in for ESP-IDF's esp_rom_crc.h, for the host tests: the ROM's CRC-32 is declared, and a test that compiles a
// source calling it defines it (mic_bench_test does, as the zlib CRC-32 the ROM gives).
#pragma once
#include <cstdint>
uint32_t esp_rom_crc32_le(uint32_t crc, const uint8_t *buf, uint32_t len);
