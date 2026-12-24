#include "card.h"

#include "ui.h"
#include "widgets/layout.h"

namespace folloup::card {
namespace dt = design_tokens;

// The kit's card surface (widgets/layout.h): white, `rounded.2xl`, the edge the light dither at 2 px (DESIGN → Exceptions → The Sticky's card).
Surface MakeSurface(lv_obj_t *parent, int32_t x, int32_t y, int32_t height)
{
    const widgets::CardSurface surface = widgets::MakeCardSurface(parent, x, y, kW, height);
    return {surface.card, surface.inner};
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
