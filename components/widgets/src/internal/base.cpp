#include "internal/base.h"

#include "design_tokens.h"
#include "lvgl_display.h"

namespace widgets::detail {
namespace dt = design_tokens;

lv_obj_t *Bare(lv_obj_t *parent)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_scrollable(obj, false);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    return obj;
}

lv_obj_t *Pill(lv_obj_t *parent)
{
    lv_obj_t *pill = Bare(parent);
    lv_obj_set_style_radius(pill, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(pill, LV_OPA_COVER, 0);
    return pill;
}

void LetRingOut(lv_obj_t *obj)
{
    ui::LetRingOut(obj);
}

void Outline(lv_obj_t *obj, int32_t width)
{
    lv_obj_set_style_border_color(obj, ui::Level(dt::kColorOutline), 0);
    lv_obj_set_style_border_width(obj, width, 0);
    lv_obj_set_style_border_opa(obj, LV_OPA_COVER, 0);
}

lv_color_t DisabledOnFace()
{
    return ui::Fill(dt::kColorTextDisabled);
}

lv_color_t DisabledOnPage()
{
    return ui::Fill(dt::kColorTextDisabledPage);
}

// The one disabled look, built here alone: the face the light dither, the reserved edge transparent (its width kept, so
// nothing moves; no rim object draws an edge) and the words `text-disabled`, which a child label inherits. The black
// parts of a control — a toggle's thumb, a chosen segment item, a slider's fill — are white parts knocked out of that
// face, and what stands on a white part is `text-disabled-page`. A label's own colour outranks its parent's disabled
// style, so a row whose words set their colour (a setting row's name and state word) sets each disabled colour itself.
void DitherWhenDisabled(lv_obj_t *obj)
{
    lv_obj_set_style_bg_color(obj, ui::Fill(dt::kColorBand), LV_STATE_DISABLED);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_STATE_DISABLED);
    lv_obj_set_style_border_opa(obj, LV_OPA_TRANSP, LV_STATE_DISABLED);  // no edge of any kind; the width stays reserved
    lv_obj_set_style_text_color(obj, DisabledOnFace(), LV_STATE_DISABLED);
}

lv_obj_t *NewMark(lv_obj_t *parent, const lv_image_dsc_t *mark, uint8_t rest, uint8_t checked)
{
    constexpr lv_style_selector_t kOnDisabled = static_cast<lv_style_selector_t>(LV_STATE_DISABLED) | LV_STATE_CHECKED;
    lv_obj_t *image = lv_image_create(parent);
    lv_image_set_src(image, mark);
    lv_obj_remove_flag(image, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_image_recolor_opa(image, LV_OPA_COVER, 0);
    lv_obj_set_style_image_recolor(image, ui::Level(rest), 0);
    lv_obj_set_style_image_recolor(image, ui::Level(checked), LV_STATE_CHECKED);
    lv_obj_set_style_image_recolor(image, DisabledOnFace(), LV_STATE_DISABLED);
    lv_obj_set_style_image_recolor(image, DisabledOnFace(), kOnDisabled);
    return image;
}

lv_obj_t *Line(lv_obj_t *parent, ui::Type role, const char *text, bool secondary)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, ui::Font(role), 0);
    if (secondary) {
        lv_obj_set_style_text_color(label, ui::Level(dt::kColorTextSecondary), 0);
    }
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
    ui::FitLineBox(label, role);  // one line, on the role's line box: LVGL dots only a label of a fixed height
    return label;
}

lv_obj_t *Words(lv_obj_t *parent, ui::Type role, const char *text, bool secondary)
{
    lv_obj_t *label = ui::NewLabel(parent, role, text, secondary);
    ui::FitLineBox(label, role);
    return label;
}

lv_obj_t *WrapWords(lv_obj_t *parent, const char *text, ui::Type role)
{
    const lv_font_t *font = ui::Font(role);
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, 0);
    const int32_t spare = ui::LineBox(role) - lv_font_get_line_height(font);
    lv_obj_set_style_text_line_space(label, spare > 0 ? spare : 0, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(label, lv_pct(100));
    ui::FitLineBox(label, role);
    return label;
}

void Focusable(lv_obj_t *obj)
{
    ui::RingOutside(obj);
    JoinGroup(obj);
}

void JoinGroup(lv_obj_t *obj, lv_obj_t *show)
{
    ui::ShowWhenFocused(obj, show);
    lv_group_add_obj(lvgl_display::Group(), obj);
}

bool FromKeys()
{
    lv_indev_t *indev = lv_indev_active();
    return indev != nullptr && lv_indev_get_type(indev) == LV_INDEV_TYPE_KEYPAD;
}

namespace {
// OK on the control, from the buttons: the control's own group — the screen's or an overlay's, one each (APP_ARCHITECTURE §7) — starts
// editing it, and OK again ends it, keeping what was done. There is no cancel: holding OK records (DESIGN → Focus and input).
void OnEditableClicked(lv_event_t *e)
{
    lv_group_t *group = lv_obj_get_group(lv_event_get_current_target_obj(e));
    if (FromKeys() && group != nullptr) {
        lv_group_set_editing(group, !lv_group_get_editing(group));
    }
}

// LVGL leaves editing when the group moves its focus (lv_group_focus_obj); this says so where a tap, which takes the
// focus the same way, is concerned, so the open ring never stays on a control the finger has left.
void OnEditableDefocused(lv_event_t *e)
{
    if (lv_group_t *group = lv_obj_get_group(lv_event_get_current_target_obj(e)); group != nullptr) {
        lv_group_set_editing(group, false);
    }
}
}  // namespace

void ToggleEditingOnKeyClick(lv_obj_t *obj)
{
    lv_obj_add_event_cb(obj, OnEditableClicked, LV_EVENT_CLICKED, nullptr);
    lv_obj_add_event_cb(obj, OnEditableDefocused, LV_EVENT_DEFOCUSED, nullptr);
}

}  // namespace widgets::detail
