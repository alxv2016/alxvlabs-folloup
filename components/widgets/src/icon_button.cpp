#include "widgets/icon_button.h"

#include "design_tokens.h"
#include "internal/base.h"
#include "internal/button_face.h"
#include "internal/icon_button_sized.h"
#include "internal/marks.h"
#include "internal/pressed.h"

namespace widgets {
namespace dt = design_tokens;

namespace detail {
Glyph GlyphOfAction(IconAction action)
{
    switch (action) {
    case IconAction::kBack:      return Glyph::kBack;
    case IconAction::kClose:     return Glyph::kClose;
    case IconAction::kClear:     return Glyph::kClose;
    case IconAction::kPlay:      return Glyph::kPlay;
    case IconAction::kPause:     return Glyph::kPause;
    case IconAction::kStop:      return Glyph::kStop;
    case IconAction::kEyeOpen:   return Glyph::kEyeOpen;
    case IconAction::kEyeSlashed: return Glyph::kEyeSlashed;
    case IconAction::kSettings:  return Glyph::kSettings;
    case IconAction::kWifi:      return Glyph::kWifi;
    case IconAction::kTime:      return Glyph::kTime;
    case IconAction::kSticky:    return Glyph::kSticky;
    case IconAction::kHome:      return Glyph::kHome;
    case IconAction::kPrev:      return Glyph::kChevronLeft;
    case IconAction::kNext:      return Glyph::kChevronRight;
    case IconAction::kDelete:    return Glyph::kDelete;
    case IconAction::kRefresh:   return Glyph::kRefresh;
    case IconAction::kFollowUp:  return Glyph::kCheck;
    case IconAction::kTranscribe: return Glyph::kStar;
    }
    return Glyph::kNone;
}

// The deck's icon button is a 54 px tile with a 30 px glyph (56 %), as its source reads; × 1.416 that is 76 and 42
// (widgets.h gives the rule). FolloUp's is 64 (`target`, the hit-area floor, drawn and hit alike) with 44 px of glyph
// art (`icon`, 69 %). MakeIconButton calls this with `spacing.target` and `rounded.lg`; the text field calls it with
// ghost, 34 px and a radius of 0 (text_input.cpp), and keeps this face, disabled look, group join and ring.
lv_obj_t *MakeIconButtonSized(lv_obj_t *parent, IconAction action, ButtonVariant variant, int32_t size, int32_t radius,
                              const char *action_words)
{
    lv_obj_t *button = lv_button_create(parent);
    lv_obj_remove_style_all(button);  // touch-exception: the pressed look is detail::StylePressed below (internal/pressed.cpp), a style on LV_STATE_PRESSED from DESIGN tokens
    lv_obj_set_scrollable(button, false);
    lv_obj_set_size(button, size, size);
    StyleButtonFace(button, variant);
    lv_obj_set_style_radius(button, radius, 0);
    // The glyph is white on the black action button and black on the others, `text-disabled` when disabled: it takes the
    // states the button passes down.
    const uint8_t ink = variant == ButtonVariant::kAction ? dt::kColorTextOnFill : dt::kColorTextPrimary;
    lv_obj_set_state_trickle(button, true);
    lv_obj_t *glyph = NewMark(button, GlyphImage(GlyphOfAction(action)), ink, ink);
    ui::AddKeyline(glyph, button);  // the tonal button's glyph carries the keyline (DESIGN → Dither)
    lv_obj_center(glyph);
    lv_obj_set_user_data(button, const_cast<char *>(action_words));
    Focusable(button);
    StylePressed(button, variant == ButtonVariant::kAction ? PressLook::kEdge : PressLook::kFill);  // as a button's (button.cpp)
    return button;
}
}  // namespace detail

lv_obj_t *MakeIconButton(lv_obj_t *parent, IconAction action, ButtonVariant variant, const char *action_words)
{
    return detail::MakeIconButtonSized(parent, action, variant, dt::kSpacingTarget, dt::kRoundedLg, action_words);
}

const char *IconButtonWords(lv_obj_t *button)
{
    return static_cast<const char *>(lv_obj_get_user_data(button));
}

}  // namespace widgets
