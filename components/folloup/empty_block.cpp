#include "empty_block.h"

#include "card.h"
#include "design_tokens.h"
#include "widgets/widgets.h"

namespace folloup {
namespace dt = design_tokens;

namespace {
// The box's children, in the order they are made.
enum Part : uint32_t { kMark, kWords };
}  // namespace

lv_obj_t *MakeEmptyBlock(lv_obj_t *parent, int32_t x, int32_t y, int32_t width, int32_t height, widgets::Glyph glyph, ui::Type role)
{
    lv_obj_t *block = card::Plain(parent);
    lv_obj_add_flag(block, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(block, x, y);
    lv_obj_set_size(block, width, height);
    widgets::MakeGlyphImage(block, glyph);
    lv_obj_t *words = ui::NewLabel(block, role, "");
    ui::FitLineBox(words, role);
    lv_obj_set_width(words, width - 2 * dt::kSpacingMd);
    lv_obj_set_style_text_align(words, LV_TEXT_ALIGN_CENTER, 0);
    return block;
}

lv_obj_t *EmptyBlockWords(lv_obj_t *block)
{
    return lv_obj_get_child(block, kWords);
}

void SetEmptyBlockWords(lv_obj_t *block, const char *words)
{
    lv_obj_t *mark = lv_obj_get_child(block, kMark);
    lv_obj_t *line = EmptyBlockWords(block);
    lv_label_set_text(line, words);
    lv_obj_update_layout(block);
    const int32_t width = lv_obj_get_width(block), height = lv_obj_get_height(block);
    const int32_t mark_h = lv_obj_get_height(mark);
    const int32_t stack = mark_h + dt::kSpacingStepGap + lv_obj_get_height(line);
    const int32_t top = (height - stack) / 2;
    lv_obj_set_pos(mark, (width - static_cast<int32_t>(lv_obj_get_width(mark))) / 2, top);
    lv_obj_set_pos(line, (width - lv_obj_get_width(line)) / 2, top + mark_h + dt::kSpacingStepGap);
}

}  // namespace folloup
