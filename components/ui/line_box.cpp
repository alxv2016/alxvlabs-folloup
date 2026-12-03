#include "line_box.h"

namespace ui {

void FitLineBox(lv_obj_t *label, int32_t line_px)
{
    // The spare room goes half above and half below, so the label is whole line boxes tall and its words stand in the
    // middle of each.
    const int32_t spare = line_px - lv_font_get_line_height(lv_obj_get_style_text_font(label, LV_PART_MAIN));
    if (spare > 0) {
        lv_obj_set_style_pad_top(label, (spare + 1) / 2, 0);
        lv_obj_set_style_pad_bottom(label, spare / 2, 0);
    }
    if (lv_label_get_long_mode(label) == LV_LABEL_LONG_MODE_DOTS) {
        lv_obj_set_height(label, line_px);  // one line, padding included
    }
}

namespace {
// The next code point of UTF-8 `text` from `*at`, advancing it; a stray byte is taken as it is.
uint32_t NextLetter(const char *text, uint32_t *at)
{
    const uint8_t lead = static_cast<uint8_t>(text[*at]);
    const uint32_t extra = lead >= 0xF0 ? 3 : lead >= 0xE0 ? 2 : lead >= 0xC0 ? 1 : 0;
    uint32_t letter = extra == 0 ? lead : lead & (0x3F >> extra);
    ++*at;
    for (uint32_t i = 0; i < extra && text[*at] != '\0'; ++i, ++*at) {
        letter = (letter << 6) | (static_cast<uint8_t>(text[*at]) & 0x3F);
    }
    return letter;
}
}  // namespace

lv_area_t TextInk(const lv_font_t *font, const char *text)
{
    lv_area_t ink = {0, 0, -1, -1};
    bool any = false;
    const int32_t top = lv_font_get_line_height(font) - font->base_line;  // the baseline's depth under the line's top is `top`
    int32_t pen = 0;
    uint32_t at = 0;
    while (text[at] != '\0') {
        const uint32_t letter = NextLetter(text, &at);
        lv_font_glyph_dsc_t g;
        if (lv_font_get_glyph_dsc(font, &g, letter, 0) && g.box_w > 0 && g.box_h > 0) {
            const int32_t x1 = pen + g.ofs_x;
            const int32_t y1 = top - g.box_h - g.ofs_y;
            const lv_area_t box = {x1, y1, x1 + g.box_w - 1, y1 + g.box_h - 1};
            if (!any) {
                ink = box;
                any = true;
            } else {
                ink.x1 = LV_MIN(ink.x1, box.x1);
                ink.y1 = LV_MIN(ink.y1, box.y1);
                ink.x2 = LV_MAX(ink.x2, box.x2);
                ink.y2 = LV_MAX(ink.y2, box.y2);
            }
        }
        pen += lv_font_get_glyph_width(font, letter, 0);
    }
    return ink;
}

int32_t TextWidth(const lv_font_t *font, const char *text)
{
    lv_point_t size;
    lv_text_get_size(&size, text, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return size.x;
}

}  // namespace ui
