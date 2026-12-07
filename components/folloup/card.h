// The card the Sticky and Vibe check are both made of: a white surface, `rounded.2xl`, its edge the light dither at 2 px, one inset (`card-inset`, 20)
// all round, and in it from the top the day with a counter, the record line, the words as whole lines of `title`, and a foot of icon buttons. Each part is placed
// from the card's own top-left corner; the Sticky floats the card over a screen with an offset, Vibe check stands it flat in its page (DESIGN → Components →
// Sticky; FOLLOUP_UI_PORT §8, §10).

#pragma once

#include <cstdint>

#include "design_tokens.h"
#include "lvgl.h"
#include "widgets/record_line.h"
#include "widgets/text_view.h"

namespace folloup::card {

inline constexpr int32_t kW = 448;  // the glass less `md` either side
inline constexpr int32_t kInset = design_tokens::kSpacingCardInset;
inline constexpr int32_t kInnerW = kW - 2 * kInset;  // 408
inline constexpr int32_t kFootH = design_tokens::kSpacingTarget;
// A text view's lane inside its right edge, as the Sticky has it: 4 px in from the edge, and 12 px (the thumb and 4) taken from the words beside it. Vibe check, Summary and
// Details put theirs the same way (the TextViewSpec's `lane_beyond` and `lane_room`).
inline constexpr int32_t kLaneBeyond = -design_tokens::kSpacingXs;
inline constexpr int32_t kLaneRoom = design_tokens::kSpacingScrollThumb + design_tokens::kSpacingXs;

// A plain container: no style, no scrolling, no touch.
lv_obj_t *Plain(lv_obj_t *parent);

struct Surface {
    lv_obj_t *card;   // the surface itself, `kW` wide; the caller places it and adds what it needs (floating, an offset, a touch catch)
    lv_obj_t *inner;  // every part is placed in it from the card's own corner, which the border puts `hairline` outside the content's
};
// A card `kW` by `height` at (`x`, `y`) in `parent`.
Surface MakeSurface(lv_obj_t *parent, int32_t x, int32_t y, int32_t height);

// The top: the day at the left and, when `with_counter`, the counter at the right on one line; the record line `step-gap` under it.
struct Header {
    lv_obj_t *date;
    lv_obj_t *counter;       // nullptr without one
    widgets::RecordLine line;
    int32_t words_y;         // where the words' view stands, `step-gap` under the record line
};
Header MakeHeader(lv_obj_t *inner, bool with_counter);
// The counter's words, flush with the card's right inset.
void SetCounter(const Header &header, const char *words);

// The words: a view of `lines` whole lines of `title` over the card's inner width, its lane inside its right edge, `spare_below` blank under the last
// line, inside the view.
widgets::TextView MakeWords(lv_obj_t *inner, const Header &header, int32_t lines, int32_t spare_below);

// The foot's top: the buttons stand on the card's inset, `height` being the card's.
inline constexpr int32_t FootY(int32_t height)
{
    return height - kInset - kFootH;
}

}  // namespace folloup::card
