#include "card.h"

#include "ui.h"

namespace folloup::card {
namespace dt = design_tokens;

namespace {
// The words' lane stands inside the view's right edge: 4 px in, 8 clear of the ring, and takes 12 px from the words beside it.
constexpr int32_t kLaneBeyond = -dt::kSpacingXs;
constexpr int32_t kLaneRoom = dt::kSpacingScrollThumb + dt::kSpacingXs;
}  // namespace

lv_obj_t *Plain(lv_obj_t *parent)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_scrollable(obj, false);
    lv_obj_set_clickable(obj, false);
    return obj;
}

// White, `rounded.2xl`, and the edge the light dither at 2 px: the one edge drawn in a dither (DESIGN → Exceptions → The Sticky's card).
Surface MakeSurface(lv_obj_t *parent, int32_t x, int32_t y, int32_t height)
{
    Surface s{};
    s.card = lv_obj_create(parent);
    lv_obj_remove_style_all(s.card);
    lv_obj_set_scrollable(s.card, false);
    lv_obj_set_pos(s.card, x, y);
    lv_obj_set_size(s.card, kW, height);
    lv_obj_set_style_radius(s.card, dt::kRounded2xl, 0);
    lv_obj_set_style_bg_color(s.card, ui::Level(dt::kColorBackground), 0);
    lv_obj_set_style_bg_opa(s.card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s.card, dt::kSpacingStrokeHairline, 0);
    lv_obj_set_style_border_color(s.card, ui::Fill(dt::kColorBand), 0);
    lv_obj_set_style_border_opa(s.card, LV_OPA_COVER, 0);
    lv_obj_add_flag(s.card, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    s.inner = Plain(s.card);
    lv_obj_set_pos(s.inner, -dt::kSpacingStrokeHairline, -dt::kSpacingStrokeHairline);
    lv_obj_set_size(s.inner, kW, height);
    return s;
}

Header MakeHeader(lv_obj_t *inner, bool with_counter)
{
    Header h{};
    h.date = ui::NewLine(inner, ui::Type::kCaptionStrong, "");
    lv_obj_set_pos(h.date, kInset, kInset);
    if (with_counter) {
        h.counter = ui::NewLine(inner, ui::Type::kCaption, "");
        lv_obj_set_pos(h.counter, kInset, kInset);
    }
    const int32_t line_y = kInset + ui::LineBox(ui::Type::kCaptionStrong) + dt::kSpacingStepGap;
    h.line = widgets::MakeRecordLine(inner, kInnerW, widgets::RecordLineLook::kCard);
    lv_obj_set_pos(h.line.root, kInset, line_y);
    h.words_y = line_y + dt::kSpacingXl + dt::kSpacingStepGap;
    return h;
}

void SetCounter(const Header &header, const char *words)
{
    if (header.counter == nullptr) {
        return;
    }
    lv_label_set_text(header.counter, words);
    lv_obj_set_x(header.counter, kInset + kInnerW - ui::TextWidth(ui::Type::kCaption, words));
}

widgets::TextView MakeWords(lv_obj_t *inner, const Header &header, int32_t lines, int32_t spare_below)
{
    widgets::TextViewSpec spec{};
    spec.role = widgets::TextRole::kTitle;
    spec.width = kInnerW;
    spec.lane_room = kLaneRoom;
    spec.lane_beyond = kLaneBeyond;
    spec.centre_lines = true;
    spec.lane_by_lines = true;
    spec.spare_below = spare_below;
    widgets::TextView view = widgets::MakeTextView(inner, lines, "", spec);
    lv_obj_set_pos(view.frame, kInset, header.words_y);
    return view;
}

}  // namespace folloup::card
