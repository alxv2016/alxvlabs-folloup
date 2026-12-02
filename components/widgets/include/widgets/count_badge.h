// A count on a row: a black pill with white digits centred by their ink. A figure, never a state (DESIGN → Exceptions → The count
// badge): the black fill is the one place a count is inverted, against "inversion means chosen". On a focused menu row it inverts again:
// a white face with black digits (SetCountBadgeFocused).

#pragma once

#include "lvgl.h"

namespace widgets {

// A black `rounded.full` pill `spacing.xl` high and the digits' advance plus `spacing.sm` either side wide, `spacing.2xl` (48) at least, so a
// single digit is a pill as wide as two and never a circle, with
// `n` in `caption`, 26 px, in white, its ink's centre the box's centre to the half pixel the grid allows (`ui::TextInk`, never the line
// box: a digit's ink is 13 px in a 32 px line). It is no control: no stop, no press. A parent that lays its children out
// gets it as a floating child: align it where it stands (`MakeMenuList` puts it at the row's right end). `n` under 0 hides it.
lv_obj_t *MakeCountBadge(lv_obj_t *parent, int n);
// Changes the count: the box widens or narrows, the digits stay centred; under 0 hides it, and a count shows it again.
void SetCountBadge(lv_obj_t *badge, int n);
// The focused look: a white face (the box less a `stroke.hairline` border in black, which vanishes into a black row) with black digits,
// their ink still centred in the whole box. The menu row calls it as its focus ring comes and goes; nothing else does.
void SetCountBadgeFocused(lv_obj_t *badge, bool focused);

}  // namespace widgets
