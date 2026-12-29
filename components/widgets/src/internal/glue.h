// Two stacked texts stand a gap apart between their own boxes, the font's height with no leading (TYPOGRAPHY §17;
// DESIGN → Layout → Spacing). Private to the widgets component.

#pragma once

#include "lvgl.h"

namespace widgets::detail {

// Takes back the leading a text's line box adds below the upper text and above the lower one, as a negative margin, so the
// column's `pad_row` is the gap between the two texts' own boxes.
// A font's box also holds a cell under the baseline that only "p" and "q" use (ui::PqCell: 3 px at 30, 2 at 26 for the
// 600 and 700 weights, 3 at 26 for the 400). Glue leaves it in; a pair's gap is measured with it out of the upper
// text's box (LAYOUT §7.1), so a widget that means that gap takes the cell back from the upper text's bottom margin
// after Glue, as the status block does. The dialog keeps it in: its title stands `pair-md` over its message with the
// cell, as a modal's range of up to `spacing.xl` allows. tests/host/section_gaps_lvgl_test.cpp measures both.
inline void Glue(lv_obj_t *top, lv_obj_t *bottom)
{
    lv_obj_set_style_margin_bottom(top, -lv_obj_get_style_pad_bottom(top, LV_PART_MAIN), 0);
    lv_obj_set_style_margin_top(bottom, -lv_obj_get_style_pad_top(bottom, LV_PART_MAIN), 0);
}

}  // namespace widgets::detail
