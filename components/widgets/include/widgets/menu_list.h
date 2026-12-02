// A menu: a column of compact rows, each a destination, with a dotted rule in the middle of the gap between two rows and,
// where a row has a count, a black badge at its right end (DESIGN → Components → The kit). Home's five rows are one.

#pragma once

#include "lvgl.h"

namespace widgets {

// A column as wide as its parent, as tall as its rows, `spacing.step-gap` between them; it lets the rings of its rows out. The
// `row-divider`s are painted by the column's own draw, before its rows, each `spacing.xs` in from either side in the middle of its
// gap, so a row's ring covers a divider it crosses and a divider is never seen inside a ring.
lv_obj_t *MakeMenuList(lv_obj_t *parent);
// A row `spacing.list-row-compact` high, hit across `spacing.target` (2 px a side beyond what is drawn): `title` in `headline`, one line, a focus stop that calls `on_click` on LV_EVENT_CLICKED
// with `user` (nullptr: a stop that ticks and does nothing, for a destination not built yet). No count until SetMenuRowCount.
lv_obj_t *AddMenuRow(lv_obj_t *list, const char *title, lv_event_cb_t on_click, void *user);
// The row's count at its right end; under 0 shows none.
void SetMenuRowCount(lv_obj_t *row, int count);

}  // namespace widgets
