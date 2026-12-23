// A stand-in for ESP-IDF's esp_log.h, for the host tests: logs nothing, and takes the tag and every argument, so none is left
// unused. A test that sets host_stub::g_log_hook hears each line formatted as the board would print it — the Gemini
// service's test reads every line for the key (SECRETS §8).
#pragma once
#include <cstdio>
namespace host_stub {
inline void (*g_log_hook)(const char *tag, const char *line) = nullptr;
template <typename... Args>
inline void Log(const char *tag, const char *format, const Args &...args)
{
    if (g_log_hook == nullptr) {
        return;
    }
    char line[512];
    if constexpr (sizeof...(Args) == 0) {
        std::snprintf(line, sizeof line, "%s", format);
    } else {
        std::snprintf(line, sizeof line, format, args...);
    }
    g_log_hook(tag, line);
}
}  // namespace host_stub
#define ESP_LOGI(tag, ...) ::host_stub::Log(tag, __VA_ARGS__)
#define ESP_LOGW(tag, ...) ::host_stub::Log(tag, __VA_ARGS__)
#define ESP_LOGE(tag, ...) ::host_stub::Log(tag, __VA_ARGS__)
#define ESP_LOGD(tag, ...) ::host_stub::Log(tag, __VA_ARGS__)  // heard too: a debug line holds no secret either
typedef enum { ESP_LOG_NONE, ESP_LOG_ERROR, ESP_LOG_WARN, ESP_LOG_INFO, ESP_LOG_DEBUG, ESP_LOG_VERBOSE } esp_log_level_t;
inline void esp_log_level_set(const char *, esp_log_level_t) {}
