// A stand-in for ESP-IDF's esp_heap_caps.h, for the host tests: the router logs the internal heap on each push, and the
// computer has none to report; an allocation with caps takes the computer's own heap. The preferring calls
// take the computer's heap too, and tell host_stub::g_prefer the caps asked for, first and then, when a test sets it.
#pragma once
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#define MALLOC_CAP_8BIT (1 << 2)
#define MALLOC_CAP_DMA (1 << 3)
#define MALLOC_CAP_SPIRAM (1 << 10)
#define MALLOC_CAP_INTERNAL (1 << 11)
namespace host_stub {
inline void (*g_prefer)(size_t size, size_t num, uint32_t first, uint32_t then) = nullptr;
inline void (*g_free)(void *p) = nullptr;
// Hears each aligned allocation's size and caps, and refuses it when it returns false (the wake word's arena).
inline bool (*g_aligned_alloc)(size_t alignment, size_t size, uint32_t caps) = nullptr;
// The same for heap_caps_malloc (the card's sector cache).
inline bool (*g_malloc)(size_t size, uint32_t caps) = nullptr;
}  // namespace host_stub
inline size_t heap_caps_get_free_size(uint32_t) { return 0; }
inline size_t heap_caps_get_largest_free_block(uint32_t) { return 0; }
inline size_t heap_caps_get_minimum_free_size(uint32_t) { return 0; }
inline int heap_caps_monitor_local_minimum_free_size_start() { return 0; }  // ESP_OK
inline int heap_caps_monitor_local_minimum_free_size_stop() { return 0; }
inline void *heap_caps_malloc(size_t size, uint32_t caps)
{
    return host_stub::g_malloc != nullptr && !host_stub::g_malloc(size, caps) ? nullptr : std::malloc(size);
}
// The computer's heap at the alignment asked, freed by heap_caps_free as any other.
inline void *heap_caps_aligned_alloc(size_t alignment, size_t size, uint32_t caps)
{
    if (host_stub::g_aligned_alloc != nullptr && !host_stub::g_aligned_alloc(alignment, size, caps)) {
        return nullptr;
    }
    void *p = nullptr;
    return posix_memalign(&p, alignment < sizeof(void *) ? sizeof(void *) : alignment, size) == 0 ? p : nullptr;
}
inline void heap_caps_free(void *p)
{
    if (host_stub::g_free != nullptr) {
        host_stub::g_free(p);
    }
    std::free(p);
}
namespace host_stub {
// The first two caps of the list; the stand-in reads no more.
inline void NotePrefer(size_t size, size_t num, va_list caps)
{
    const uint32_t first = num > 0 ? va_arg(caps, uint32_t) : 0;
    const uint32_t then = num > 1 ? va_arg(caps, uint32_t) : 0;
    if (g_prefer != nullptr) {
        g_prefer(size, num, first, then);
    }
}
}  // namespace host_stub
inline void *heap_caps_malloc_prefer(size_t size, size_t num, ...)
{
    va_list caps;
    va_start(caps, num);
    host_stub::NotePrefer(size, num, caps);
    va_end(caps);
    return std::malloc(size);
}
inline void *heap_caps_realloc_prefer(void *p, size_t size, size_t num, ...)
{
    va_list caps;
    va_start(caps, num);
    host_stub::NotePrefer(size, num, caps);
    va_end(caps);
    return std::realloc(p, size);
}
