// The keyline on a word or a mark over a dither: a `spacing.stroke.hairline` ring of `keyline` (white) round its ink, with
// the ink drawn over it, so the dots of the light dither never touch a stroke (DESIGN → Elevation & Depth → Dither). Only LVGL
// is needed, so the rule is tested on the computer against LVGL's real drawing (tests/host/keyline_lvgl_test.cpp).

#pragma once

#include "lvgl.h"

namespace ui {

// Gives the label or the A1 mark `obj` the keyline: before its own draw it draws the same text, or the same mask, 24 times in
// `keyline`, at every offset from -hairline to +hairline but the one that is the ink's own, and it widens its ext draw size by
// the hairline so the ring is not cut at its box. It draws only while `face` — the control the words or the mark stand on —
// stands on the light dither (`band`) or the chrome (`chrome`, the staggered eighth) and neither it nor `obj` is disabled, so a chosen segment's black pill and a disabled
// control's words take none, with no code of the caller's (DESIGN → Dither: "a disabled control's words take none").
//
// `face` is where the ground is read: the nearest object from it up with an opaque fill gives the colour, so a segment's
// item, which has no fill until chosen, reads the track it stands on. `face` outlives `obj` or holds it, as a button holds its
// word; a container the ring may reach past lets it out (ui::LetRingOut) — a child is clipped to its parent's box.
void AddKeyline(lv_obj_t *obj, lv_obj_t *face);

}  // namespace ui
