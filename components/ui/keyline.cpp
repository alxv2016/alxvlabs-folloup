#include "keyline.h"

#include "design_tokens.h"
#include "ui.h"

namespace ui {
namespace {

namespace dt = design_tokens;
constexpr int32_t kReach = dt::kSpacingStrokeHairline;

// Whether the words or the mark stand on a dither that takes the keyline now: not disabled, and the ground under `face` is
// the `band` fill or the `chrome` fill (the status bar's and the footer tiles' sparse dither) — a ground this misses would
// silently drop its keyline, which `keyline_lvgl_test` holds.
bool OnBand(lv_obj_t *obj, lv_obj_t *face)
{
    if (lv_obj_has_state(obj, LV_STATE_DISABLED) || lv_obj_has_state(face, LV_STATE_DISABLED)) {
        return false;
    }
    const lv_color_t band = Fill(dt::kColorBand);
    const lv_color_t chrome = Fill(dt::kColorChrome);
    const auto keyed = [&](lv_color_t ground) { return lv_color_eq(ground, band) || lv_color_eq(ground, chrome); };
    for (lv_obj_t *ground = face; ground != nullptr; ground = lv_obj_get_parent(ground)) {
        // A one-bit shape drawn as an A1 image is its recolour (a banner's), anything else its background fill.
        if (lv_obj_check_type(ground, &lv_image_class) &&
            lv_obj_get_style_image_recolor_opa(ground, LV_PART_MAIN) >= LV_OPA_COVER) {
            return keyed(lv_obj_get_style_image_recolor(ground, LV_PART_MAIN));
        }
        if (lv_obj_get_style_bg_opa(ground, LV_PART_MAIN) >= LV_OPA_COVER) {
            return keyed(lv_obj_get_style_bg_color(ground, LV_PART_MAIN));
        }
    }
    return false;
}

void ReachCb(lv_event_t *e)
{
    lv_event_set_ext_draw_size(e, kReach);
}

void DrawLabelCb(lv_event_t *e)
{
    lv_obj_t *label = lv_event_get_target_obj(e);
    if (!OnBand(label, static_cast<lv_obj_t *>(lv_event_get_user_data(e)))) {
        return;
    }
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_draw_label_dsc_t dsc;
    lv_draw_label_dsc_init(&dsc);
    dsc.base.layer = layer;
    lv_obj_init_draw_label_dsc(label, LV_PART_MAIN, &dsc);
    dsc.color = Level(dt::kColorKeyline);
    dsc.opa = LV_OPA_COVER;
    dsc.text = lv_label_get_text(label);
    dsc.text_static = 1;  // the label's own text, alive for the whole of this draw
    if (lv_obj_get_style_width(label, LV_PART_MAIN) == LV_SIZE_CONTENT) {
        dsc.flag = static_cast<lv_text_flag_t>(dsc.flag | LV_TEXT_FLAG_FIT);  // as the label's own draw says
    }
    lv_area_t area;
    lv_obj_get_content_coords(label, &area);
    // A label that clips (LV_LABEL_LONG_MODE_CLIP) draws only the ink inside its box, so a glyph that hangs past it loses that column.
    // The keyline is the silhouette of the ink that is drawn: each copy is clipped to the box moved with it, as the label's own draw is.
    const lv_label_long_mode_t mode = lv_label_get_long_mode(label);
    const bool clips = mode == LV_LABEL_LONG_MODE_CLIP || mode == LV_LABEL_LONG_MODE_SCROLL ||
                       mode == LV_LABEL_LONG_MODE_SCROLL_CIRCULAR;
    const lv_area_t whole = layer->_clip_area;
    for (int32_t dy = -kReach; dy <= kReach; ++dy) {
        for (int32_t dx = -kReach; dx <= kReach; ++dx) {
            if (dx == 0 && dy == 0) {
                continue;
            }
            lv_area_t at = area;
            lv_area_move(&at, dx, dy);
            if (clips) {
                const lv_area_t clip = {LV_MAX(whole.x1, at.x1), LV_MAX(whole.y1, at.y1), LV_MIN(whole.x2, at.x2), LV_MIN(whole.y2, at.y2)};
                if (clip.x1 > clip.x2 || clip.y1 > clip.y2) {
                    continue;
                }
                layer->_clip_area = clip;
            }
            lv_draw_label(layer, &dsc, &at);
            layer->_clip_area = whole;
        }
    }
}

void DrawMarkCb(lv_event_t *e)
{
    lv_obj_t *mark = lv_event_get_target_obj(e);
    if (!OnBand(mark, static_cast<lv_obj_t *>(lv_event_get_user_data(e)))) {
        return;
    }
    const lv_image_dsc_t *src = static_cast<const lv_image_dsc_t *>(lv_image_get_src(mark));
    if (src == nullptr) {
        return;
    }
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_draw_image_dsc_t dsc;
    lv_draw_image_dsc_init(&dsc);
    dsc.base.layer = layer;
    lv_obj_init_draw_image_dsc(mark, LV_PART_MAIN, &dsc);
    if (dsc.opa <= LV_OPA_MIN) {
        return;  // a mark that shows only in a state, as the toggle icon button's two faces
    }
    dsc.src = src;
    dsc.recolor = Level(dt::kColorKeyline);
    dsc.recolor_opa = LV_OPA_COVER;
    lv_area_t area;
    lv_obj_get_coords(mark, &area);
    area.x2 = area.x1 + static_cast<int32_t>(src->header.w) - 1;
    area.y2 = area.y1 + static_cast<int32_t>(src->header.h) - 1;
    for (int32_t dy = -kReach; dy <= kReach; ++dy) {
        for (int32_t dx = -kReach; dx <= kReach; ++dx) {
            if (dx == 0 && dy == 0) {
                continue;
            }
            lv_area_t at = area;
            lv_area_move(&at, dx, dy);
            dsc.image_area = at;
            lv_draw_image(layer, &dsc, &at);
        }
    }
}

}  // namespace

// The ring is drawn in LV_EVENT_DRAW_MAIN_BEGIN, before the object's own draw, so no extra object is made. LVGL 9.6's
// `text_outline_stroke` is vector-only and anti-aliased, which a one-bit face cannot use. The callers: the button's
// word and glyph, the icon button, the toggle icon button, the chip, the segment's items, the choice card, the radio
// row, the keyboard's character keys, the status bar, the banner and the timeline's counter. On LVGL's L8 frame,
// tests/host/keyline_lvgl_test.cpp finds no ink pixel with the dither's code within 2 px of it on `band` and on
// `chrome`, the ink equal to the mark's own bits, and no keyline on a black pill, a black or white button or a disabled
// face; and tests/host/home_lvgl_test.cpp finds the same on the status bar, the banner and the five tiles, reading the
// frame's own codes, since the greyscale reading takes the chrome for white (both on the host render, not the glass).
void AddKeyline(lv_obj_t *obj, lv_obj_t *face)
{
    const bool is_label = lv_obj_check_type(obj, &lv_label_class);
    lv_obj_add_event_cb(obj, is_label ? DrawLabelCb : DrawMarkCb, LV_EVENT_DRAW_MAIN_BEGIN, face);
    lv_obj_add_event_cb(obj, ReachCb, LV_EVENT_REFR_EXT_DRAW_SIZE, nullptr);
    lv_obj_refresh_ext_draw_size(obj);
}

}  // namespace ui
