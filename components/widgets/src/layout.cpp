#include "widgets/layout.h"

#include "internal/base.h"
#include "widgets/wrap.h"

namespace widgets {
namespace dt = design_tokens;

lv_obj_t *MakePlain(lv_obj_t *parent)
{
    return detail::Bare(parent);
}

lv_obj_t *MakePlaced(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h, bool rings_out)
{
    lv_obj_t *obj = MakePlain(parent);
    lv_obj_add_flag(obj, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    if (rings_out) {
        ui::LetRingOut(obj);
    }
    return obj;
}

lv_obj_t *MakeStack(lv_obj_t *parent, const StackSpec &spec)
{
    lv_obj_t *stack = MakePlain(parent);
    if (spec.fill) {
        lv_obj_set_width(stack, lv_pct(100));
        lv_obj_set_flex_grow(stack, 1);
    }
    lv_obj_set_flex_flow(stack, spec.row ? (spec.wrap ? LV_FLEX_FLOW_ROW_WRAP : LV_FLEX_FLOW_ROW) : LV_FLEX_FLOW_COLUMN);
    const int32_t side = static_cast<int32_t>(spec.side);
    if (side != 0) {
        lv_obj_set_style_pad_hor(stack, side, 0);
    }
    if (spec.top != 0) {
        lv_obj_set_style_pad_top(stack, spec.top, 0);
    }
    if (spec.bottom != 0) {
        lv_obj_set_style_pad_bottom(stack, spec.bottom, 0);
    }
    if (spec.row) {
        lv_obj_set_style_pad_column(stack, spec.gap, 0);
        if (spec.wrap) {
            lv_obj_set_style_pad_row(stack, spec.gap, 0);
        }
    } else {
        lv_obj_set_style_pad_row(stack, spec.gap, 0);
    }
    if (spec.rings_out) {
        ui::LetRingOut(stack);
    }
    return stack;
}

void SpaceAbove(lv_obj_t *obj, int32_t px)
{
    lv_obj_set_style_margin_top(obj, px, 0);
}

void SpaceBelow(lv_obj_t *obj, int32_t px)
{
    lv_obj_set_style_margin_bottom(obj, px, 0);
}

lv_obj_t *MakeSpecimenFrame(lv_obj_t *parent)
{
    lv_obj_t *frame = MakeStack(parent, {.gap = dt::kSpacingXs});
    lv_obj_set_size(frame, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(frame, dt::kSpacingSm, 0);
    lv_obj_set_style_radius(frame, dt::kRoundedLg, 0);
    return frame;
}

lv_obj_t *MakePageTitle(lv_obj_t *screen, const char *words, TitleSpot spot)
{
    lv_obj_t *title = ui::NewLine(screen, ui::Type::kHeadline, words);
    lv_obj_add_flag(title, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(title, TitleX(spot), TitleY(spot));
    return title;
}

// White, `rounded.2xl`, and the edge the light dither at 2 px: the one edge drawn in a dither (DESIGN → Exceptions → The Sticky's card).
CardSurface MakeCardSurface(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h)
{
    CardSurface s{};
    s.card = lv_obj_create(parent);
    lv_obj_remove_style_all(s.card);
    lv_obj_set_scrollable(s.card, false);
    lv_obj_set_pos(s.card, x, y);
    lv_obj_set_size(s.card, w, h);
    lv_obj_set_style_radius(s.card, dt::kRounded2xl, 0);
    lv_obj_set_style_bg_color(s.card, ui::Level(dt::kColorBackground), 0);
    lv_obj_set_style_bg_opa(s.card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s.card, dt::kSpacingStrokeHairline, 0);
    lv_obj_set_style_border_color(s.card, ui::Fill(dt::kColorBand), 0);
    lv_obj_set_style_border_opa(s.card, LV_OPA_COVER, 0);
    lv_obj_add_flag(s.card, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    s.inner = MakePlain(s.card);
    lv_obj_set_pos(s.inner, -dt::kSpacingStrokeHairline, -dt::kSpacingStrokeHairline);
    lv_obj_set_size(s.inner, w, h);
    return s;
}

namespace {
enum Part : uint32_t { kMark, kWords };  // the block's children, in the order they are made
}  // namespace

lv_obj_t *MakeEmptyBlock(lv_obj_t *parent, int32_t x, int32_t y, int32_t width, int32_t height, Glyph glyph, ui::Type role)
{
    lv_obj_t *block = MakePlain(parent);
    lv_obj_add_flag(block, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(block, x, y);
    lv_obj_set_size(block, width, height);
    MakeGlyphImage(block, glyph);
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
    SetWrappedWords(line, words);  // the line's width is its own, set in MakeEmptyBlock: known before the block is shown
    lv_obj_update_layout(block);
    const int32_t width = lv_obj_get_width(block), height = lv_obj_get_height(block);
    const int32_t mark_h = lv_obj_get_height(mark);
    const int32_t stack = mark_h + dt::kSpacingStepGap + lv_obj_get_height(line);
    const int32_t top = (height - stack) / 2;
    lv_obj_set_pos(mark, (width - static_cast<int32_t>(lv_obj_get_width(mark))) / 2, top);
    lv_obj_set_pos(line, (width - lv_obj_get_width(line)) / 2, top + mark_h + dt::kSpacingStepGap);
}

}  // namespace widgets
