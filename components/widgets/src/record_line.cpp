#include "widgets/record_line.h"

#include <algorithm>

#include "design_tokens.h"
#include "internal/base.h"
#include "internal/marks.h"
#include "widgets/tag.h"

namespace widgets {
namespace dt = design_tokens;

namespace {
constexpr int32_t kBox = dt::kSpacingXl;  // the glyph's box, the tag's height and the line's

int32_t Advance(const char *text)
{
    return ui::TextWidth(ui::Type::kCaption, text);
}

// A glyph's body: the rows whose ink spans at least half its width (the transcript bubble, not its tail) — what the eye centres on a line of words.
void BodyRows(const lv_image_dsc_t *art, int32_t *first, int32_t *last)
{
    const int32_t w = art->header.w, h = art->header.h, stride = art->header.stride;
    *first = h;
    *last = -1;
    for (int32_t y = 0; y < h; ++y) {
        int32_t lo = w, hi = -1;
        for (int32_t x = 0; x < w; ++x) {
            if (art->data[y * stride + x / 8] & (0x80 >> (x % 8))) {
                lo = std::min(lo, x);
                hi = std::max(hi, x);
            }
        }
        if (hi >= 0 && hi - lo + 1 >= (w + 1) / 2) {
            *first = std::min(*first, y);
            *last = std::max(*last, y);
        }
    }
}

// Puts a glyph's body on the digits' centre, and its ink across the 32 px box at `box_x` (or at `box_x` itself, `box` the glyph's own width).
void PlaceGlyph(lv_obj_t *image, int32_t box_x, int32_t box)
{
    const lv_image_dsc_t *art = static_cast<const lv_image_dsc_t *>(lv_image_get_src(image));
    int32_t first, last;
    BodyRows(art, &first, &last);
    lv_obj_set_pos(image, box_x + (box - static_cast<int32_t>(art->header.w)) / 2, (RecordLineDigitsCentre2() - (first + last + 1)) / 2);
}
}  // namespace

int32_t RecordLineDigitsCentre2()
{
    const lv_font_t *font = ui::Font(ui::Type::kCaption);
    const lv_area_t digits = ui::TextInk(font, "0123456789");
    const int32_t pad_top = (ui::LineBox(ui::Type::kCaption) - lv_font_get_line_height(font) + 1) / 2;  // FitLineBox's: the odd pixel above
    return 2 * pad_top + digits.y1 + digits.y2 + 1;
}

RecordLine MakeRecordLine(lv_obj_t *parent, int32_t width, RecordLineLook look)
{
    RecordLine line{};
    line.width = width;
    line.look = look;
    line.root = detail::Bare(parent);
    lv_obj_set_size(line.root, width, kBox);
    line.glyph = MakeGlyphImage(line.root, Glyph::kTranscript);
    line.time = ui::NewLine(line.root, ui::Type::kCaption, "");
    line.dot = detail::Bare(line.root);
    lv_obj_set_size(line.dot, dt::kSpacingXs, dt::kSpacingXs);
    lv_obj_set_style_radius(line.dot, dt::kRoundedFull, 0);
    lv_obj_set_style_bg_color(line.dot, ui::Level(dt::kColorTextPrimary), 0);
    lv_obj_set_style_bg_opa(line.dot, LV_OPA_COVER, 0);
    line.duration = ui::NewLine(line.root, ui::Type::kCaption, "");
    line.pin = MakeGlyphImage(line.root, Glyph::kPin);
    line.tag = MakeTag(line.root, "", look == RecordLineLook::kRow ? TagRound::kLeft : TagRound::kRight);
    return line;
}

void SetRecordLine(const RecordLine &line, const RecordLineItem &item)
{
    const lv_image_dsc_t *glyph = detail::GlyphImage(item.audio_only ? Glyph::kAudio : Glyph::kTranscript);
    lv_image_set_src(line.glyph, glyph);
    PlaceGlyph(line.glyph, 0, kBox);
    // The time `xs` after the glyph's box, a dot `xs` after it, and the length `xs` after the dot.
    int32_t x = kBox + dt::kSpacingXs;
    lv_label_set_text(line.time, item.time);
    lv_obj_set_pos(line.time, x, 0);
    x += Advance(item.time) + dt::kSpacingXs;
    lv_obj_set_pos(line.dot, x, RecordLineDigitsCentre2() / 2 - dt::kSpacingXs / 2);
    x += 2 * dt::kSpacingXs;
    lv_label_set_text(line.duration, item.duration);
    lv_obj_set_pos(line.duration, x, 0);
    // The tag flush with the right edge; the pin `xs` before it. On a row the pin is placed by its own ink, since the
    // widest line, "10:42 AM · 10 s" with "To-do", leaves 5 px; on the card it keeps its 32 px box. The tag's words
    // round their odd pixel left on a row and right on the card, as the two approved drafts have it (TagRound).
    int32_t tag_x = line.width;
    if (item.tag != nullptr) {
        SetTag(line.tag, item.tag, line.look == RecordLineLook::kRow ? TagRound::kLeft : TagRound::kRight);
        tag_x = line.width - TagWidth(item.tag);
        lv_obj_set_pos(line.tag, tag_x, 0);
        lv_obj_remove_flag(line.tag, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(line.tag, LV_OBJ_FLAG_HIDDEN);
    }
    if (item.pinned) {
        const int32_t pin_w = static_cast<int32_t>(detail::GlyphImage(Glyph::kPin)->header.w);
        if (line.look == RecordLineLook::kRow) {
            PlaceGlyph(line.pin, tag_x - dt::kSpacingXs - pin_w, pin_w);
        } else {
            PlaceGlyph(line.pin, tag_x - dt::kSpacingXs - kBox, kBox);
        }
        lv_obj_remove_flag(line.pin, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(line.pin, LV_OBJ_FLAG_HIDDEN);
    }
}

}  // namespace widgets
