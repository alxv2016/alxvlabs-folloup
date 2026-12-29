// A label that is whole line boxes tall, its words centred in each. Only LVGL is needed, so the arithmetic is tested on the
// computer against LVGL's real label code (tests/host/fit_line_box_lvgl_test.cpp).

#pragma once

#include <cstdint>

#include "lvgl.h"

namespace ui {

// Makes a label whole line boxes tall, its words centred in each: the line box (a role's line height token or any
// primitive's) less the label's compiled font, split above and below as padding, the odd pixel above. The font alone is
// shorter than the line box and LVGL draws a line from the top of its text area, so a bare label stands closer to the one
// beside it than its role's pitch; so a name over a detail line stands on line boxes (TYPOGRAPHY §6 gives a role's
// line). Call it after the label's font and long mode are set. A dotted
// label, which LVGL ends in "..." only at a fixed height, is made one line box tall; a wrapped one is n line boxes tall for n lines, given
// `text-line-space` of the line box less the font. So a one-line `label` is 36 px and a `caption` 32, and a block of n
// lines n line boxes: a toggle row's name over its reason, a status block's heading over its line, a home row's title,
// a detail row and a choice card stand on them (widgets::detail::Line, Words, WrapWords and widgets::MakeListRow call
// it). tests/host/fit_line_box_lvgl_test.cpp checks it on LVGL's real label code for `label`, `caption` and
// `caption-loose`, with odd and even spare pixels, dotted and wrapped.
void FitLineBox(lv_obj_t *label, int32_t line_px);

// How many px "p" and "q" end under the next deepest glyph of ASCII — the cell the font's box holds under every word, which only "p" and "q" use
// (DESIGN → Typography → Face): 3 px at 30 px, 2 at 26. Read from the glyph descriptors, once a font; 0 for a font with no deeper "p" and "q" (the
// figures'). A pair's gap is measured between the font's boxes less this cell under the upper text (LAYOUT §7.1), so a widget that glues a pair takes it back
// from the upper text's bottom, and the screen audit measures with it.
int32_t PqCell(const lv_font_t *font);

// How many px FitLineBox seats a word's ink higher in its `line_px` line box than it did before "p" and "q" went a cell deeper (DESIGN → Typography →
// Face): the font's box grew below the baseline by how far "p" and "q" end under the next deepest glyph, read from the glyph descriptors, so the spare room
// above the words is smaller by about half of it — 1 px for `label` and `caption`, 2 for `headline`, 3 for `hero` (60 px). 0 for a font with no deeper
// "p" and "q" (the figures'). A word that stands beside a box or a glyph centred without regard to its font box (a count badge, a trailing glyph) takes
// its place back with `SeatWord`.
int32_t WordLift(const lv_font_t *font, int32_t line_px);

// Puts the word back where the line box stood it before the deeper "p" and "q": translates the label down by `WordLift`, so its ink centre is the one the
// box or glyph beside it is centred on. Replaces any translate the label had. Call after FitLineBox.
void SeatWord(lv_obj_t *label, int32_t line_px);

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
