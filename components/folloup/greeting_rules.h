// How many lines a greeting takes, and where its last line ends, by LVGL's own wrap — the wrap the label draws — so a greeting never
// takes a third line (tests/host/greeting_wrap_lvgl_test.cpp holds every one on the list to two). Needs only LVGL.

#pragma once

#include <cstddef>
#include <cstdint>

#include "greetings.h"
#include "lvgl.h"

namespace folloup {

inline constexpr int kMaxGreetingLines = 2;

// The lines `text` takes in `font` wrapped at `width` px with `line_space` between lines, as a label of that width draws it.
inline int Lines(const lv_font_t *font, int32_t line_space, const char *text, int32_t width)
{
    lv_point_t size;
    lv_text_get_size(&size, text, font, 0, line_space, width, LV_TEXT_FLAG_NONE);
    const int32_t step = lv_font_get_line_height(font) + line_space;
    return static_cast<int>((size.y + line_space) / step);
}

// The greeting `pick` selects among those that fit `kMaxGreetingLines`, `pick` being any number (a random one): its index in
// kGreetings. With none fitting, the first.
template <typename FitsFn>
size_t PickGreeting(uint32_t pick, FitsFn fits)
{
    size_t fitting = 0;
    for (size_t i = 0; i < kGreetingCount; ++i) {
        fitting += fits(*kGreetings[i]) ? 1 : 0;
    }
    if (fitting == 0) {
        return 0;
    }
    size_t want = pick % fitting;
    for (size_t i = 0; i < kGreetingCount; ++i) {
        if (fits(*kGreetings[i]) && want-- == 0) {
            return i;
        }
    }
    return 0;
}

}  // namespace folloup
