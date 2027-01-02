// What a screen's build in another language has to hold: every word the screen shows is whole on the glass. Faults()
// walks a screen's tree and names each shown label with a character its fonts have no glyph for, with words taller than
// its box, with words that a parent's edge or the glass's cuts, or with a wrapped line that starts with punctuation
// closing the line before or ends with punctuation opening the next (widgets/wrap.h). A label wholly outside what clips it is on another page and is left alone.
// A label that ends its words in dots (LV_LABEL_LONG_MODE_DOTS) is cut by design and is not measured. Test code only.

#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>

#include "lvgl.h"
#include "lvgl_private.h"  // lv_text_get_next_line, LVGL's own line breaking

namespace glass_words {

// Whether a line LVGL breaks `text` into, `width` wide, starts with closing punctuation or, before another, ends with
// an opening mark.
inline bool LineBreaksAtPunctuation(const char *text, const lv_font_t *font, int32_t letter_space, int32_t width)
{
    static const char *const kClosing[] = {"，", "。", "、", "！", "？", "：", "；", "）", "”", "…", "⋯"};
    static const char *const kOpening[] = {"“", "‘", "（", "《", "「", "『", "【"};
    lv_text_attributes_t attributes;
    lv_text_attributes_init(&attributes);
    attributes.letter_space = letter_space;
    attributes.max_width = width;
    const size_t size = std::strlen(text);
    for (size_t start = 0; start < size;) {
        const uint32_t length = lv_text_get_next_line(text + start, static_cast<uint32_t>(size - start), font, nullptr, &attributes);
        if (length == 0) {
            break;
        }
        start += length;
        for (const char *mark : kClosing) {
            if (start < size && text[start - 1] != '\n' && std::strncmp(text + start, mark, std::strlen(mark)) == 0) {
                return true;
            }
        }
        size_t end = start;  // the line's last character, its break and spaces aside
        while (end > 0 && (text[end - 1] == ' ' || text[end - 1] == '\n')) {
            --end;
        }
        for (const char *mark : kOpening) {
            const size_t length_of_mark = std::strlen(mark);
            if (start < size && end >= length_of_mark && std::strncmp(text + end - length_of_mark, mark, length_of_mark) == 0) {
                return true;
            }
        }
    }
    return false;
}

inline bool HasAllGlyphs(const lv_font_t *font, const char *text)
{
    const unsigned char *p = reinterpret_cast<const unsigned char *>(text);
    while (*p != 0) {
        const int more = *p >= 0xF0 ? 3 : *p >= 0xE0 ? 2 : *p >= 0xC0 ? 1 : 0;
        uint32_t code = more == 0 ? *p : *p & (0x3F >> more);
        ++p;
        for (int i = 0; i < more && *p != 0; ++i, ++p) {
            code = (code << 6) | (*p & 0x3F);
        }
        if (code == '\n') {
            continue;
        }
        lv_font_glyph_dsc_t glyph{};
        if (!lv_font_get_glyph_dsc(font, &glyph, code, 0) || glyph.is_placeholder) {
            return false;
        }
    }
    return true;
}

inline void Walk(lv_obj_t *obj, int32_t glass_w, int32_t glass_h, std::string &faults)
{
    if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN)) {
        return;
    }
    if (lv_obj_check_type(obj, &lv_label_class) && lv_label_get_text(obj)[0] != '\0') {
        const char *text = lv_label_get_text(obj);
        const lv_font_t *font = lv_obj_get_style_text_font(obj, LV_PART_MAIN);
        lv_area_t box{};
        lv_obj_get_content_coords(obj, &box);
        lv_area_t seen{0, 0, glass_w - 1, glass_h - 1};
        bool paged = false;  // words a band scrolls under its edge are on another page of it, never cut
        for (lv_obj_t *up = lv_obj_get_parent(obj); up != nullptr; up = lv_obj_get_parent(up)) {
            paged = paged || (lv_obj_has_flag(up, LV_OBJ_FLAG_SCROLLABLE) && (lv_obj_get_scroll_top(up) > 0 || lv_obj_get_scroll_bottom(up) > 0));
            if (lv_obj_has_flag(up, LV_OBJ_FLAG_OVERFLOW_VISIBLE)) {
                continue;
            }
            lv_area_t at{};
            lv_obj_get_coords(up, &at);
            seen.x1 = std::max(seen.x1, at.x1);
            seen.y1 = std::max(seen.y1, at.y1);
            seen.x2 = std::min(seen.x2, at.x2);
            seen.y2 = std::min(seen.y2, at.y2);
        }
        const bool elsewhere = box.x2 < seen.x1 || box.x1 > seen.x2 || box.y2 < seen.y1 || box.y1 > seen.y2;
        if (!elsewhere) {
            if (!HasAllGlyphs(font, text)) {
                faults += std::string(" [no glyph: ") + text + "]";
            }
            if (lv_label_get_long_mode(obj) == LV_LABEL_LONG_MODE_WRAP &&
                LineBreaksAtPunctuation(text, font, lv_obj_get_style_text_letter_space(obj, LV_PART_MAIN), lv_area_get_width(&box))) {
                faults += std::string(" [a line starts with closing punctuation or ends with opening: ") + text + "]";
            }
            if (lv_label_get_long_mode(obj) != LV_LABEL_LONG_MODE_DOTS) {
                const int32_t width = lv_area_get_width(&box);
                lv_point_t size{};
                lv_text_get_size(&size, text, font, lv_obj_get_style_text_letter_space(obj, LV_PART_MAIN),
                                 lv_obj_get_style_text_line_space(obj, LV_PART_MAIN), width, LV_TEXT_FLAG_NONE);
                const lv_text_align_t align = lv_obj_get_style_text_align(obj, LV_PART_MAIN);
                const int32_t left = align == LV_TEXT_ALIGN_CENTER  ? box.x1 + (width - size.x) / 2
                                     : align == LV_TEXT_ALIGN_RIGHT ? box.x2 + 1 - size.x
                                                                    : box.x1;
                if (size.y > lv_area_get_height(&box) || size.x > width) {
                    faults += std::string(" [taller or wider than its box: ") + text + "]";
                } else if (left < seen.x1 || left + size.x - 1 > seen.x2 || (!paged && (box.y1 < seen.y1 || box.y1 + size.y - 1 > seen.y2))) {
                    faults += std::string(" [cut at an edge: ") + text + "]";
                }
            }
        }
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(obj); ++i) {
        Walk(lv_obj_get_child(obj, i), glass_w, glass_h, faults);
    }
}

// The faults on the active screen and the top layer (the toasts and the sheets), empty when every word is whole.
inline std::string Faults()
{
    std::string faults;
    lv_obj_update_layout(lv_screen_active());
    const int32_t w = lv_display_get_horizontal_resolution(nullptr);
    const int32_t h = lv_display_get_vertical_resolution(nullptr);
    Walk(lv_screen_active(), w, h, faults);
    Walk(lv_layer_top(), w, h, faults);
    return faults;
}

}  // namespace glass_words
