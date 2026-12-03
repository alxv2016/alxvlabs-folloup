#include "widgets/tag.h"

#include "design_tokens.h"
#include "internal/base.h"

namespace widgets {
namespace dt = design_tokens;

int32_t TagWidth(const char *text)
{
    return ui::TextWidth(ui::Type::kCaption, text) + 2 * dt::kSpacingSm;
}

void SetTag(lv_obj_t *tag, const char *text, TagRound round)
{
    lv_obj_t *label = lv_obj_get_child(tag, 0);
    lv_label_set_text(label, text);
    const int32_t w = TagWidth(text);
    lv_obj_set_size(tag, w, dt::kSpacingXl);
    // Centred by ink, not by the line box: the odd pixel above, and left or right as the caller asks.
    const lv_area_t ink = ui::TextInk(ui::Font(ui::Type::kCaption), text);
    const int32_t odd = round == TagRound::kLeft ? 1 : 0;
    lv_obj_set_pos(label, (w - (ink.x2 - ink.x1 + 1) + odd) / 2 - ink.x1, (dt::kSpacingXl - (ink.y2 - ink.y1 + 1) + 1) / 2 - ink.y1);
}

lv_obj_t *MakeTag(lv_obj_t *parent, const char *text, TagRound round)
{
    lv_obj_t *tag = detail::Bare(parent);
    lv_obj_set_style_radius(tag, dt::kRoundedSm, 0);
    lv_obj_set_style_bg_color(tag, ui::Level(dt::kColorSurfaceChosen), 0);
    lv_obj_set_style_bg_opa(tag, LV_OPA_COVER, 0);
    lv_obj_t *label = lv_label_create(tag);
    lv_obj_set_style_text_font(label, ui::Font(ui::Type::kCaption), 0);
    lv_obj_set_style_text_color(label, ui::Level(dt::kColorTextOnFill), 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_CLIP);
    lv_obj_set_width(label, LV_SIZE_CONTENT);
    SetTag(tag, text, round);
    return tag;
}

}  // namespace widgets
