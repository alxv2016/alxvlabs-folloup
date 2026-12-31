// A stand-in for ESP-IDF's esp_timer.h, for the host tests: a clock that moves only when a test sets
// host_stub::g_now_us — the archive names a recording by it, so a test that saves twice moves it between the saves —
// or host_stub::g_on_time, when set, moves it: it runs before each read of the clock, so timed work can pass time.
// The one-shot timers' calls, with ESP-IDF's signatures: a test that compiles a source using them defines them.
#pragma once
#include <cstdint>

#include "esp_err.h"

namespace host_stub {
inline int64_t g_now_us = 0;
inline void (*g_on_time)() = nullptr;
}  // namespace host_stub
inline int64_t esp_timer_get_time()
{
    if (host_stub::g_on_time != nullptr) {
        host_stub::g_on_time();
    }
    return host_stub::g_now_us;
}

typedef struct esp_timer *esp_timer_handle_t;
typedef void (*esp_timer_cb_t)(void *arg);
typedef enum { ESP_TIMER_TASK, ESP_TIMER_ISR } esp_timer_dispatch_t;
typedef struct {
    esp_timer_cb_t callback;
    void *arg;
    esp_timer_dispatch_t dispatch_method;
    const char *name;
    bool skip_unhandled_events;
} esp_timer_create_args_t;

esp_err_t esp_timer_create(const esp_timer_create_args_t *create_args, esp_timer_handle_t *out_handle);
esp_err_t esp_timer_start_once(esp_timer_handle_t timer, uint64_t timeout_us);
esp_err_t esp_timer_stop(esp_timer_handle_t timer);
bool esp_timer_is_active(esp_timer_handle_t timer);
esp_err_t esp_timer_delete(esp_timer_handle_t timer);
