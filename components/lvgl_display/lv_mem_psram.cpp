// LVGL's allocator (CONFIG_LV_USE_CUSTOM_MALLOC): every object, style, label text and decoded image in PSRAM first,
// internal RAM only when PSRAM is out. With the C library's malloc, LVGL's blocks under 16 KB took internal RAM first
// (CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL), so a screen as full as Wi-Fi's with its keyboard left 167 bytes of it, and the
// radio's own timer could not be made when a join woke it: ESP_ERR_NO_MEM, and an abort (FOLLOUP_APP §19, Wi-Fi's memory).
// Internal RAM is kept for what must be there — task stacks, DMA, the drivers' timers. The frame buffers are not
// LVGL's to allocate: display.cpp places them with their own caps.

#include "esp_heap_caps.h"
#include "lvgl.h"

namespace {

constexpr uint32_t kFirst = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
constexpr uint32_t kThen = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;

}  // namespace

extern "C" {

void lv_mem_init(void) {}

void lv_mem_deinit(void) {}

lv_mem_pool_t lv_mem_add_pool(void *mem, size_t bytes)
{
    LV_UNUSED(mem);
    LV_UNUSED(bytes);
    return nullptr;  // not supported, as the C library's allocator does not
}

void lv_mem_remove_pool(lv_mem_pool_t pool)
{
    LV_UNUSED(pool);
}

void *lv_malloc_core(size_t size)
{
    return heap_caps_malloc_prefer(size, 2, kFirst, kThen);
}

void *lv_realloc_core(void *p, size_t new_size)
{
    return heap_caps_realloc_prefer(p, new_size, 2, kFirst, kThen);
}

void lv_free_core(void *p)
{
    heap_caps_free(p);
}

void lv_mem_monitor_core(lv_mem_monitor_t *mon_p)
{
    LV_UNUSED(mon_p);
}

lv_result_t lv_mem_test_core(void)
{
    return LV_RESULT_OK;
}

}  // extern "C"
