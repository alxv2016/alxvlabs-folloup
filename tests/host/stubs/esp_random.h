// A stand-in for ESP-IDF's esp_random.h, for the host tests: a counter, so a test's greeting is the same each run and a second call
// differs from the first.
#pragma once
#include <cstddef>
#include <cstdint>
// Defined by the test whose source calls it (wifi_service_test), so the bytes are the test's own.
void esp_fill_random(void *buf, size_t len);
inline uint32_t esp_random()
{
    static uint32_t counter = 0;
    return counter++;
}
