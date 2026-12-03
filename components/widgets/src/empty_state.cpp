#include "widgets/empty_state.h"

#include "design_tokens.h"
#include "internal/base.h"
#include "internal/marks.h"

namespace widgets {
namespace dt = design_tokens;

namespace {
// The box's children, in the order they are made.
enum Part : uint32_t { kGlyph, kWords };

// The stack — the glyph, `step-gap`, one `caption` line — centred in the box, each part centred across it.
void Place(lv_obj_t *state)
{
    lv_obj_t *glyph = lv_obj_get_child(state, kGlyph);
    lv_obj_t *words = lv_obj_get_child(state, kWords);
    const int32_t w = lv_obj_get_style_width(state, LV_PART_MAIN), h = lv_obj_get_style_height(state, LV_PART_MAIN);
    const lv_image_dsc_t *art = static_cast<const lv_image_dsc_t *>(lv_image_get_src(glyph));
    const int32_t glyph_w = art->header.w, glyph_h = art->header.h;
    const int32_t stack = glyph_h + dt::kSpacingStepGap + ui::LineBox(ui::Type::kCaption);
    const int32_t top = (h - stack) / 2;
    lv_obj_set_pos(glyph, (w - glyph_w) / 2, top);
    lv_obj_set_pos(words, (w - ui::TextWidth(ui::Type::kCaption, lv_label_get_text(words))) / 2, top + glyph_h + dt::kSpacingStepGap);
}
}  // namespace

lv_obj_t *MakeEmptyState(lv_obj_t *parent, int32_t width, int32_t height, Glyph glyph, const char *words)
{
    lv_obj_t *state = detail::Bare(parent);
    lv_obj_set_size(state, width, height);
    MakeGlyphImage(state, glyph);
    ui::NewLine(state, ui::Type::kCaption, words);
    Place(state);
    return state;
}

void SetEmptyStateWords(lv_obj_t *state, const char *words)
{
    lv_label_set_text(lv_obj_get_child(state, kWords), words);
    Place(state);
}

}  // namespace widgets
