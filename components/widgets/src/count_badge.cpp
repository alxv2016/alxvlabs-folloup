#include "widgets/count_badge.h"

#include <algorithm>
#include <cstdio>

#include "design_tokens.h"
#include "internal/base.h"

namespace widgets {
namespace dt = design_tokens;

namespace {

int32_t Advance(const lv_font_t *font, const char *text)
{
    lv_point_t size;
    lv_text_get_size(&size, text, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return size.x;
}

}  // namespace

void SetCountBadge(lv_obj_t *badge, int n)
{
    lv_obj_set_hidden(badge, n < 0);
    if (n < 0) {
        return;
    }
    char digits[12];
    std::snprintf(digits, sizeof digits, "%d", n);
    const lv_font_t *font = ui::Font(ui::Type::kCaption);
    lv_obj_t *label = lv_obj_get_child(badge, 0);
    lv_label_set_text(label, digits);
    // The box: the digits' advance and `sm` either side, `2xl` at least — a pill at every count, never a circle, so 3, 5 and 12 stand as
    // wide as each other in a column (DESIGN → Components → Count badge).
    const int32_t width = std::max<int32_t>(dt::kSpacing2xl, Advance(font, digits) + 2 * dt::kSpacingSm);
    lv_obj_set_size(badge, width, dt::kSpacingXl);
    // The digits' ink centred in the box: the label's top-left is set so the ink's first column and row stand half the spare
    // in (the odd pixel goes on the left and above: an odd ink in an even box is half a pixel off the middle at best).
    const lv_area_t ink = ui::TextInk(font, digits);
    const int32_t ink_w = ink.x2 - ink.x1 + 1;
    const int32_t ink_h = ink.y2 - ink.y1 + 1;
    lv_obj_set_pos(label, (width - ink_w + 1) / 2 - ink.x1, (dt::kSpacingXl - ink_h + 1) / 2 - ink.y1);
}

void SetCountBadgeFocused(lv_obj_t *badge, bool focused)
{
    lv_obj_set_state(badge, LV_STATE_FOCUS_KEY, focused);
    lv_obj_set_state(lv_obj_get_child(badge, 0), LV_STATE_FOCUS_KEY, focused);
}

lv_obj_t *MakeCountBadge(lv_obj_t *parent, int n)
{
    lv_obj_t *badge = detail::Bare(parent);
    lv_obj_set_style_bg_color(badge, ui::Level(dt::kColorBadge), 0);
    lv_obj_set_style_bg_opa(badge, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(badge, dt::kRoundedFull, 0);  // a pill: LVGL clamps it to half the height; the box is wider than it is high at every count (DESIGN → Components → Count badge)
    lv_obj_t *label = lv_label_create(badge);
    lv_obj_set_style_text_font(label, ui::Font(ui::Type::kCaption), 0);
    lv_obj_set_style_text_color(label, ui::Level(dt::kColorTextOnFill), 0);
    lv_obj_set_width(label, LV_SIZE_CONTENT);  // not clipped to its box: a digit's ink may hang a pixel left of its advance
    // The focused look, for a badge on a focused menu row (DESIGN → Exceptions → The menu row's focus fill): the row is black, so the box
    // turns to a white face with black digits inside a `stroke.hairline` border in the badge's black, which merges into the row. The
    // border is drawn inside the box, so the white face is the box less 2 px a side; LVGL lays a child out inside its parent's border, so the
    // digits would stand 2 px right and down, and the label moves back by it: the ink stays centred in the whole box, as at rest.
    lv_obj_set_style_bg_color(badge, ui::Level(dt::kColorTextOnFill), LV_STATE_FOCUS_KEY);
    lv_obj_set_style_border_width(badge, dt::kSpacingStrokeHairline, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_border_color(badge, ui::Level(dt::kColorBadge), LV_STATE_FOCUS_KEY);
    lv_obj_set_style_border_opa(badge, LV_OPA_COVER, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_text_color(label, ui::Level(dt::kColorTextPrimary), LV_STATE_FOCUS_KEY);
    lv_obj_set_style_translate_x(label, -dt::kSpacingStrokeHairline, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_translate_y(label, -dt::kSpacingStrokeHairline, LV_STATE_FOCUS_KEY);
    SetCountBadge(badge, n);
    return badge;
}

}  // namespace widgets
