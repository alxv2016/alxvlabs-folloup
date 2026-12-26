// A stand-in for ESP-IDF's esp_memory_utils.h, for the host tests: the computer has no PSRAM, so no address is in it.
#pragma once
inline bool esp_ptr_external_ram(const void *) { return false; }
