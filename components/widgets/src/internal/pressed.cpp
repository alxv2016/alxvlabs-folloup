#include "internal/pressed.h"

#include "design_tokens.h"
#include "router/router.h"
#include "ui.h"

namespace widgets::detail {
namespace dt = design_tokens;

namespace {

// The looks are shared styles, built once on first use (a colour is read from the level table, which exists once the theme does).
struct Looks {
    lv_style_t fill, edge, ghost, mark_white, mark_black;
    bool ready = false;
};

Looks &Get()
{
    static Looks looks;
    if (looks.ready) {
        return looks;
    }
    const lv_color_t white = ui::Level(dt::kColorTextOnFill);
    const lv_color_t black = ui::Level(dt::kColorTextPrimary);

    lv_style_init(&looks.fill);
    lv_style_set_bg_color(&looks.fill, ui::Level(dt::kColorSurfacePressed));
    lv_style_set_bg_opa(&looks.fill, LV_OPA_COVER);
    lv_style_set_text_color(&looks.fill, white);

    lv_style_init(&looks.edge);
    lv_style_set_bg_color(&looks.edge, ui::Level(dt::kColorBackground));
    lv_style_set_bg_opa(&looks.edge, LV_OPA_COVER);
    lv_style_set_text_color(&looks.edge, black);
    lv_style_set_outline_color(&looks.edge, ui::Level(dt::kColorOutline));
    lv_style_set_outline_width(&looks.edge, dt::kSpacingStrokeDefault);
    lv_style_set_outline_pad(&looks.edge, -dt::kSpacingStrokeDefault);  // inside the box: no size and no layout changes
    lv_style_set_outline_opa(&looks.edge, LV_OPA_COVER);

    lv_style_init(&looks.ghost);
    lv_style_set_transform_width(&looks.ghost, dt::kSpacingXs);   // LVGL grows the drawn box this much on each side: `xs` a side; the box and its hit area stay
    lv_style_set_transform_height(&looks.ghost, dt::kSpacingXs);

    lv_style_init(&looks.mark_white);
    lv_style_set_image_recolor(&looks.mark_white, white);
    lv_style_init(&looks.mark_black);
    lv_style_set_image_recolor(&looks.mark_black, black);
    looks.ready = true;
    return looks;
}

void StyleMarks(lv_obj_t *obj, lv_style_t *mark)
{
    const uint32_t n = lv_obj_get_child_count(obj);
    for (uint32_t i = 0; i < n; ++i) {
        lv_obj_t *child = lv_obj_get_child(obj, static_cast<int32_t>(i));
        if (lv_obj_check_type(child, &lv_image_class)) {
            lv_obj_add_style(child, mark, LV_STATE_PRESSED);
        }
        StyleMarks(child, mark);
    }
}

}  // namespace

void StylePressed(lv_obj_t *control, PressLook look, bool marks)
{
    Looks &s = Get();
    switch (look) {
    case PressLook::kGhost:
        lv_obj_add_style(control, &s.ghost, LV_STATE_PRESSED);
        [[fallthrough]];
    case PressLook::kFill:
        lv_obj_add_style(control, &s.fill, LV_STATE_PRESSED);
        if (marks) {
            StyleMarks(control, &s.mark_white);
        }
        break;
    case PressLook::kEdge:
        lv_obj_add_style(control, &s.edge, LV_STATE_PRESSED);
        if (marks) {
            StyleMarks(control, &s.mark_black);
        }
        break;
    }
    router::PressedLookForTouchOnly(control);
}

}  // namespace widgets::detail
