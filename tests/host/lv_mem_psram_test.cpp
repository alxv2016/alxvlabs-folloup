// Host test of LVGL's allocator on the Sticky (components/lvgl_display/lv_mem_psram.cpp), slice 4, on the computer:
// ESP-IDF's heap is a stand-in (tests/host/stubs/esp_heap_caps.h) that tells the test the caps each block was asked
// with, and nothing of LVGL is linked. It checks that every block LVGL asks for, and every block it grows, prefers
// PSRAM and falls back to internal RAM, both 8-bit, so a screen as full as Wi-Fi's with its keyboard leaves the radio
// its internal RAM (FOLLOUP_UI_PORT §19, Wi-Fi's memory); that a freed block goes back to the heap; and that the pool
// calls LVGL's own allocator offers are refused, as the C library's are.
// host-sources: components/lvgl_display/lv_mem_psram.cpp
// Build and run: bash tests/host/run.sh lv_mem_psram

#include <cstdio>
#include <string>

#include "esp_heap_caps.h"
#include "lvgl.h"

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}

struct Asked {
    size_t size = 0;
    size_t num = 0;
    uint32_t first = 0;
    uint32_t then = 0;
    int count = 0;
};
Asked s_asked;
void *s_freed = nullptr;

void NotePrefer(size_t size, size_t num, uint32_t first, uint32_t then)
{
    s_asked = {size, num, first, then, s_asked.count + 1};
}

void NoteFree(void *p) { s_freed = p; }

constexpr uint32_t kPsram = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
constexpr uint32_t kInternal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;

}  // namespace

int main()
{
    host_stub::g_prefer = NotePrefer;
    host_stub::g_free = NoteFree;

    lv_mem_init();
    void *block = lv_malloc_core(240);
    Check(block != nullptr && s_asked.count == 1 && s_asked.size == 240, "a block is asked of the heap");
    Check(s_asked.num == 2 && s_asked.first == kPsram && s_asked.then == kInternal,
          "PSRAM first, then internal RAM, both 8-bit");

    void *grown = lv_realloc_core(block, 4096);
    Check(grown != nullptr && s_asked.count == 2 && s_asked.size == 4096, "a block grown is asked again");
    Check(s_asked.num == 2 && s_asked.first == kPsram && s_asked.then == kInternal, "with the same preference");

    lv_free_core(grown);
    Check(s_freed == grown, "a freed block goes back to the heap");

    int pool[4] = {};
    Check(lv_mem_add_pool(pool, sizeof pool) == nullptr, "an added pool is refused");
    lv_mem_remove_pool(nullptr);
    lv_mem_monitor_t monitor = {};
    lv_mem_monitor_core(&monitor);
    Check(lv_mem_test_core() == LV_RESULT_OK, "the heap's own test is left to ESP-IDF");
    lv_mem_deinit();

    std::printf("lv_mem_psram: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
