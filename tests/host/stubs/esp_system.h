// A stand-in for ESP-IDF's esp_system.h, for the host tests: the reset reason the bench console logs at boot. A test sets
// host_stub::g_reset_reason; the computer's start is a power-on.
#pragma once
typedef enum { ESP_RST_UNKNOWN, ESP_RST_POWERON, ESP_RST_SW, ESP_RST_PANIC, ESP_RST_DEEPSLEEP } esp_reset_reason_t;
namespace host_stub {
inline esp_reset_reason_t g_reset_reason = ESP_RST_POWERON;
}  // namespace host_stub
inline esp_reset_reason_t esp_reset_reason() { return host_stub::g_reset_reason; }
