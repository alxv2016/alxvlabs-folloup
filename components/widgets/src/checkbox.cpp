#include "widgets/checkbox.h"

#include "design_tokens.h"
#include "internal/base.h"
#include "internal/marks.h"

namespace widgets {
namespace dt = design_tokens;

namespace {
// The checkbox's face at `size` and `radius`: off is the light dither inside a 3 px outline, on is black; the check is `mark`, white on the
// black, shown only while checked and taking the box's states. No touch, no ring and no place in the focus group: the control adds those.
lv_obj_t *MakeFace(lv_obj_t *parent, int32_t size, int32_t radius, const lv_image_dsc_t *mark)
{
    constexpr lv_style_selector_t kOnDisabled = static_cast<lv_style_selector_t>(LV_STATE_DISABLED) | LV_STATE_CHECKED;
    lv_obj_t *box = detail::Bare(parent);
    lv_obj_set_size(box, size, size);
    lv_obj_set_style_radius(box, radius, 0);
    // Off: the light dither inside a 3 px outline, the one edge that makes an off box findable (a dither alone is 1.3 : 1 on
    // white). On: black, the edge and the fill one shape. Disabled: the dither either way, no edge, the size kept.
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(box, ui::Fill(dt::kColorBand), 0);
    lv_obj_set_style_bg_color(box, ui::Level(dt::kColorSurfaceOn), LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(box, ui::Fill(dt::kColorBand), LV_STATE_DISABLED);
    lv_obj_set_style_bg_color(box, ui::Fill(dt::kColorBand), kOnDisabled);
    detail::Outline(box, dt::kSpacingStrokeDefault);
    lv_obj_set_style_border_opa(box, LV_OPA_TRANSP, LV_STATE_DISABLED);

    // The check, white on the black; shown only while checked. It takes the box's states.
    lv_obj_t *check = detail::NewMark(box, mark, dt::kColorThumbOn, dt::kColorThumbOn);
    lv_obj_set_style_image_opa(check, LV_OPA_TRANSP, 0);
    lv_obj_set_style_image_opa(check, LV_OPA_COVER, LV_STATE_CHECKED);
    lv_obj_center(check);
    lv_obj_add_flag(box, LV_OBJ_FLAG_STATE_TRICKLE);
    return box;
}
}  // namespace

// The checkbox has no deck figure: it is the toggle's look as a square, "like the switch" in the person's words. 44 px
// across (`check-size`), `rounded.md`, with a 3 px edge (`stroke.default`) while off.
lv_obj_t *MakeCheckbox(lv_obj_t *parent)
{
    lv_obj_t *box = MakeFace(parent, dt::kSpacingCheckSize, dt::kRoundedMd, &widgets_mark_glyph_check);
    lv_obj_add_flag(box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(box, LV_OBJ_FLAG_CHECKABLE);  // OK or a tap flips LV_STATE_CHECKED and sends LV_EVENT_VALUE_CHANGED

    // Touches across spacing.target: the 44 px box padded 10 px a side.
    lv_obj_set_ext_click_area(box, (dt::kSpacingTarget - dt::kSpacingCheckSize) / 2);
    // The ring is outside the box, 4 px clear of it, following its corners.
    ui::RingOutside(box);
    detail::JoinGroup(box);
    return box;
}

// The 24 px mark's check, `glyph_check_s16`, is BYTE-90's check box-averaged to 16 × 12 at half coverage
// (make_marks.py's CHECK_CROP), so it stands 4 px clear left and right and 6 above and below in the box.
lv_obj_t *MakeCheckMark(lv_obj_t *parent, bool checked)
{
    lv_obj_t *box = MakeFace(parent, dt::kSpacingLg, dt::kRoundedSm, &widgets_mark_glyph_check_s16);
    if (checked) {
        lv_obj_add_state(box, LV_STATE_CHECKED);
    }
    return box;
}

void SetCheckMark(lv_obj_t *mark, bool checked)
{
    lv_obj_set_state(mark, LV_STATE_CHECKED, checked);
}

}  // namespace widgets
