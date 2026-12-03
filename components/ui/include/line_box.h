// A label that is whole line boxes tall, its words centred in each. Only LVGL is needed, so the arithmetic is tested on the
// computer against LVGL's real label code (tests/host/fit_line_box_lvgl_test.cpp).

#pragma once

#include <cstdint>

#include "lvgl.h"

namespace ui {

// Makes a label whole line boxes tall, its words centred in each: the line box (a role's line height token or any
// primitive's) less the label's compiled font, split above and below as padding, the odd pixel above. The font alone is
// shorter than the line box and LVGL draws a line from the top of its text area, so a bare label stands closer to the one
// beside it than its role's pitch; a name over a detail line stands on line boxes (STICKY_DESIGN_TOKENS §9
// is the rule, STICKY_DESIGN_TOKENS §3 gives a role's line). Call it after the label's font and long mode are set. A dotted
// label, which LVGL ends in "..." only at a fixed height, is made one line box tall; a wrapped one is n line boxes tall for n lines, given
// `text-line-space` of the line box less the font.
void FitLineBox(lv_obj_t *label, int32_t line_px);

// The box of `text`'s ink — one line, its first row of ink to its last, its first column to its last — read from `font`'s glyph
// descriptors and given from the line's own top-left, as LVGL draws it: a label with no padding puts a pixel there at that x
// and y. Blank until a glyph has ink: x2 < x1. A digit's ink is 13 × 18 px in `caption`'s 32 px line, which is why a figure centred
// by its line box stands off the middle of its box; the count badge and the star beside the greeting are centred by this
// (TYPOGRAPHY: figures in a box are centred by their ink).
lv_area_t TextInk(const lv_font_t *font, const char *text);

// The width of `text` set on one line in `font`, in px: the pen's advance, not the ink's. The one measure every widget that places a box by its
// words takes.
int32_t TextWidth(const lv_font_t *font, const char *text);

}  // namespace ui
