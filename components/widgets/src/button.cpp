#include "widgets/button.h"

#include "design_tokens.h"
#include "internal/base.h"
#include "internal/button_face.h"
#include "internal/marks.h"
#include "internal/pressed.h"

namespace widgets {
namespace dt = design_tokens;

namespace detail {
void StyleButtonFace(lv_obj_t *button, ButtonVariant variant)
{
    // The edge is reserved at rest on every variant, so the compact buttons are as wide as each other's words.
    lv_obj_set_style_border_width(button, dt::kSpacingStrokeDefault, 0);
    lv_obj_set_style_border_color(button, ui::Level(dt::kColorOutline), 0);
    lv_obj_set_style_border_opa(button, LV_OPA_TRANSP, 0);
    lv_obj_set_style_radius(button, dt::kRoundedLg, 0);  // the deck's one base radius
    lv_obj_set_style_text_font(button, ui::Font(ui::Type::kLabel), 0);
    lv_obj_set_style_text_color(button, ui::Level(dt::kColorTextPrimary), 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(button, ui::Level(dt::kColorBackground), 0);
    switch (variant) {
    case ButtonVariant::kAction:
        lv_obj_set_style_bg_color(button, ui::Level(dt::kColorSurfaceAction), 0);
        lv_obj_set_style_text_color(button, ui::Level(dt::kColorTextOnFill), 0);
        break;
    case ButtonVariant::kOutline:
        lv_obj_set_style_border_opa(button, LV_OPA_COVER, 0);
        break;
    case ButtonVariant::kTonal:
        lv_obj_set_style_bg_color(button, ui::Fill(dt::kColorBand), 0);  // black words only on the light dither
        break;
    case ButtonVariant::kChrome:
        lv_obj_set_style_bg_color(button, ui::Fill(dt::kColorChrome), 0);  // the footer's nav-tile: black glyph only, on the staggered eighth
        break;
    case ButtonVariant::kGhost:
        lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
        break;
    }
    DitherWhenDisabled(button);
}
}  // namespace detail

// The deck's standard button is 150 × 44, a 2 px edge reserved on every variant and its words 12 in, as its source
// reads; × 1.416 that is 212 × 62, 2.8 and 17 (widgets.h gives the rule). FolloUp's is 212 × 64 (`button-width`,
// `target`), its edge 3 (`stroke.default`) and its padding 16 (`md`). The deck's glyph beside words is a 24 px icon 9
// from them (34 and 13 scaled); here it is 44 px of art (`spacing.icon`; ink 24 to 38 on its longer side, from marks.c)
// and 16 of white (`md`) from its ink to the first letter, which the host render measures as 15, the font's glyph
// offset taking one. A half button, 208 px, holds 170 px inside its 3 px edge and `md` either side
// (208 − 2 × 3 − 2 × 16): 7 characters beside a glyph. `Refresh`, the widest, beside its 32 px glyph (32 × 30,
// marks.c) is 32 + 16 + 7 × 18 = 174 px, so it sits 2 px into the padding on each side, inside the edge, unclipped.
lv_obj_t *MakeButton(lv_obj_t *parent, const char *label, ButtonVariant variant, int32_t width, Glyph glyph)
{
    lv_obj_t *button = lv_button_create(parent);
    lv_obj_remove_style_all(button);  // touch-exception: the pressed look is detail::StylePressed below (internal/pressed.cpp), a style on LV_STATE_PRESSED from DESIGN tokens
    lv_obj_set_scrollable(button, false);
    lv_obj_set_size(button, width > 0 ? width : LV_SIZE_CONTENT, dt::kSpacingTarget);
    detail::StyleButtonFace(button, variant);
    // Label room: spacing.md either side in a button of a set width, which holds its words inside the edge; spacing.lg in a
    // compact one, as wide as its words (DESIGN → Components → The kit).
    lv_obj_set_style_pad_hor(button, width > 0 ? dt::kSpacingMd : dt::kSpacingLg, 0);
    lv_obj_t *text = lv_label_create(button);
    lv_label_set_text(text, label);
    if (const lv_image_dsc_t *mark = detail::GlyphImage(glyph)) {
        // The glyph and the words are one group, centred, spacing.md between the ink and the first letter (the mark is
        // trimmed to its ink). The glyph takes the words' colour, and `text-disabled` when disabled, from the states
        // the button passes down.
        const uint8_t words = variant == ButtonVariant::kAction ? dt::kColorTextOnFill : dt::kColorTextPrimary;
        lv_obj_set_flex_flow(button, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(button, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(button, dt::kSpacingMd, 0);
        lv_obj_set_state_trickle(button, true);
        lv_obj_t *glyph_mark = detail::NewMark(button, mark, words, words);
        ui::AddKeyline(glyph_mark, button);  // on the light dither (tonal) the glyph carries the keyline, as the words do
        lv_obj_move_to_index(glyph_mark, 0);
    } else {
        lv_obj_center(text);
    }
    ui::AddKeyline(text, button);  // the words on the light dither (the tonal button) carry the keyline (DESIGN → Dither)
    detail::Focusable(button);
    // The pressed look (DESIGN → Components → States → Pressed): the action button's black says the action, so it presses to the edge;
    // every other variant presses to black. Last, so the glyph is a child by now.
    detail::StylePressed(button, variant == ButtonVariant::kAction ? detail::PressLook::kEdge : detail::PressLook::kFill);
    return button;
}

int32_t LinkReach()
{
    return (dt::kSpacingTarget - ui::LineBox(ui::Type::kCaption)) / 2;
}

lv_obj_t *MakeLink(lv_obj_t *parent, const char *label)
{
    const ui::Type type = ui::Type::kCaption;
    lv_obj_t *link = lv_button_create(parent);
    lv_obj_remove_style_all(link);  // touch-exception: the pressed look is detail::StylePressed below (internal/pressed.cpp), a style on LV_STATE_PRESSED from DESIGN tokens
    lv_obj_set_scrollable(link, false);
    detail::StyleButtonFace(link, ButtonVariant::kGhost);
    // The box is the words' own: no padding, no reserved edge, `rounded.md` (the radius of an inset item; the button's
    // `rounded.lg`, 12, would curve 24 of the 32 px of caption's line box, nearly a pill), so the ring follows the
    // words.
    lv_obj_set_size(link, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(link, 0, 0);
    lv_obj_set_style_border_width(link, 0, 0);
    lv_obj_set_style_radius(link, dt::kRoundedMd, 0);
    lv_obj_set_style_text_font(link, ui::Font(type), 0);
    lv_obj_t *text = lv_label_create(link);
    lv_label_set_text(text, label);
    ui::FitLineBox(text, type);
    // The hit area is `spacing.target` high round the box, drawn by nothing.
    lv_obj_set_ext_click_area(link, LinkReach());
    detail::Focusable(link);
    detail::StylePressed(link, detail::PressLook::kGhost);  // the words' box grown `spacing.xs` a side, black, drawn only
    return link;
}

namespace {
// A control's link to its reason. It clears itself when the reason goes, and the control's going frees it, so it never
// points at a deleted object (lv_obj_is_valid would read through such a pointer to test it).
struct ReasonCell {
    lv_obj_t *reason;
};

void ReasonGone(lv_event_t *e)
{
    static_cast<ReasonCell *>(lv_event_get_user_data(e))->reason = nullptr;
}

// On the control, LV_EVENT_DELETE: unhooks the reason and frees the cell. DisabledReason finds the link by this
// function's address, on purpose — no flag or user data of the control's own is taken.
void ReasonLink(lv_event_t *e)
{
    auto *cell = static_cast<ReasonCell *>(lv_event_get_user_data(e));
    if (cell->reason != nullptr) {
        lv_obj_remove_event_cb_with_user_data(cell->reason, ReasonGone, cell);
    }
    delete cell;
}

ReasonCell *CellOf(lv_obj_t *control)
{
    for (uint32_t i = 0; i < lv_obj_get_event_count(control); ++i) {
        lv_event_dsc_t *dsc = lv_obj_get_event_dsc(control, i);
        if (lv_event_dsc_get_cb(dsc) == ReasonLink) {
            return static_cast<ReasonCell *>(lv_event_dsc_get_user_data(dsc));
        }
    }
    return nullptr;
}
}  // namespace

void LinkDisabledReason(lv_obj_t *control, lv_obj_t *reason)
{
    if (reason == control) {
        return;  // a control is never its own reason
    }
    ReasonCell *cell = CellOf(control);
    if (cell == nullptr) {  // one link per control: a second call replaces the reason
        cell = new ReasonCell{nullptr};  // freed by ReasonLink when the control is deleted
        lv_obj_add_event_cb(control, ReasonLink, LV_EVENT_DELETE, cell);
    } else if (cell->reason != nullptr) {
        lv_obj_remove_event_cb_with_user_data(cell->reason, ReasonGone, cell);
    }
    cell->reason = reason;
    if (reason != nullptr) {
        lv_obj_add_event_cb(reason, ReasonGone, LV_EVENT_DELETE, cell);
    }
}

lv_obj_t *DisabledReason(lv_obj_t *control)
{
    const ReasonCell *cell = CellOf(control);
    return cell != nullptr ? cell->reason : nullptr;
}

}  // namespace widgets
