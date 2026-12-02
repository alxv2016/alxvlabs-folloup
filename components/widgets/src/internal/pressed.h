// The pressed look: how a control looks while a finger holds it (DESIGN → Components → States → Pressed). Private to widgets.

#pragma once

#include "lvgl.h"

namespace widgets::detail {

// Two looks, chosen by one rule: where black already says something, a press must not be black.
//  kFill  — the face goes `surface-pressed` (black), its words and marks `text-on-fill` (white), and the keyline, which is drawn only
//           on a dither, drops out with the dither. For a control whose black says nothing: a menu row, a footer tile, a tonal,
//           outline or ghost button, a chip.
//  kEdge  — the face goes `background` (white) inside a `spacing.stroke.default` edge in `outline`, drawn inside the box, its words
//           and marks `text-primary`. For a control whose black says the action, on or chosen — the action button, the toggle icon
//           button, a segment's item — and one whose mark a black face would invert: a radio row, a choice card.
//  kGhost — kFill for the link, whose box is its words' own with no padding: the black grows `spacing.xs` a side, drawn only, so
//           nothing moves and the hit area is the same.
enum class PressLook { kFill, kEdge, kGhost };

// Gives `control` the look on LV_STATE_PRESSED, and its image children (marks) their recolour to match — call it when the children
// exist — and has the router keep it to a finger on a control that does something (router::PressedLookForTouchOnly). `marks` false
// for a control whose mark keeps its own look: a radio row's and a choice card's dot.
void StylePressed(lv_obj_t *control, PressLook look, bool marks = true);

}  // namespace widgets::detail
