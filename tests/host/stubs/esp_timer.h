// A stand-in for ESP-IDF's esp_timer.h, for the host tests: a clock that moves only when a test sets
// host_stub::g_now_us — the archive names a recording by it, so a test that saves twice moves it between the saves.
#pragma once
#include <cstdint>
namespace host_stub {
inline int64_t g_now_us = 0;
}  // namespace host_stub
inline int64_t esp_timer_get_time() { return host_stub::g_now_us; }
