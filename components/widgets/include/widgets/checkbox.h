// The checkbox control: the toggle's look as a square — `spacing.check-size` across, `rounded.md`; off is the light dither
// inside a `spacing.stroke.default` outline, on is black with a white check (DESIGN → Components → The kit).

#pragma once

#include "lvgl.h"

namespace widgets {

// A control `spacing.check-size` square in the focus group, its ring outside it and following its corners; OK or a tap
// flips it, and it takes touches across `spacing.target`. It sends LV_EVENT_VALUE_CHANGED as the toggle does; the caller
// sets LV_STATE_CHECKED to start. Disable it with lv_obj_add_state(…, LV_STATE_DISABLED): the light dither with no edge, a
// check `text-disabled`. Its parents let the ring out (`LetRingOut`). Its state needs no words: the check is the state.
lv_obj_t *MakeCheckbox(lv_obj_t *parent);

// The checkbox's look as a mark that tells a state and takes no input — a completed follow-up's ticked box on the timeline: `spacing.lg` 24
// square, `rounded.sm`, the light dither inside a `spacing.stroke.default` outline when off; when on, black with a white 16 x 12 check, 4 px
// clear left and right and 6 above and below. No ring, no stop, no hit area: the way to change it is the row's own action. The caller places it.
lv_obj_t *MakeCheckMark(lv_obj_t *parent, bool checked);
void SetCheckMark(lv_obj_t *mark, bool checked);

}  // namespace widgets
