// The button: action, outline, tonal and ghost, a set width or as wide as its words (DESIGN → Components → The kit).

#pragma once

#include <cstdint>

#include "lvgl.h"
#include "widgets/glyph.h"

namespace widgets {

// Action: black, the primary, one per screen and last in the Z. Outline: the secondary, Cancel or Back.
// Tonal: the light dither, never a screen's second action. Ghost: words alone, a link —
// boxed to its words by `MakeLink`, or a ghost button's own size by `MakeButton`; a screen holds two boxed buttons at
// most. Chrome: the footer's `nav-tile`, the device's own surface — the staggered eighth, an icon button's face and no
// other's, with the tonal button's disabled look. A destructive action is the action button: its words carry the danger
// (DESIGN → Components → The kit).
enum class ButtonVariant : uint8_t { kAction, kOutline, kTonal, kGhost, kChrome };

// A button `spacing.target` high, `width` wide (0: as wide as its words, the compact button), in the focus group with
// its ring outside it; the standard one is `spacing.button-width` wide. A `spacing.stroke.default` edge is reserved on
// every variant so none changes size; only the outline variant draws it at rest. The caller listens for
// LV_EVENT_CLICKED. Disable it with lv_obj_add_state(…, LV_STATE_DISABLED) — before or after, whichever variant: the
// light dither with no edge, its words and glyph `text-disabled`, never focused and with no ring; the reason belongs in
// words under it.
//
// `glyph` stands before the words: `spacing.icon` of art, its ink then `spacing.md` of white from the first letter, the
// two centred as one group in the words' colour — white on the action button, black on the others. A half button holds
// 7 characters beside one and a full-width button 19; a footer third holds none (DESIGN → Components → The kit). The
// glyphs beside words are Record (kMic), Play, Back, Save (kCheck) and Retry (kRefresh).
// Under a finger it takes its pressed look — black, or for the action button a white face in a 3 px edge — and never for OK or a hold
// (DESIGN → Components → States → Pressed).
lv_obj_t *MakeButton(lv_obj_t *parent, const char *label, ButtonVariant variant, int32_t width = 0,
                     Glyph glyph = Glyph::kNone);

// The ghost's link form (DESIGN → Components → The kit → Button): words alone in `caption` — `text-primary`, no fill,
// no edge, no padding — in a box as big as the words' own line box, `rounded.md`, with the focus ring round the words
// and not round a button's `spacing.target`. Nothing draws the rest of its target: the hit area is padded out
// `LinkReach()` on every side, as the icon button's is, to `spacing.target` high. LVGL finds a tap only inside the
// parents' bounds, so that padding must lie inside the link's parent and its ancestors, and the ring is let out of them
// (`LetRingOut` with a reach of `LinkReach()`). The caller places the box and listens for LV_EVENT_CLICKED. In the
// focus group like any button; disabled as any is.
lv_obj_t *MakeLink(lv_obj_t *parent, const char *label);
// How far a link's hit area reaches past its box on every side: (`spacing.target` - the caption's line box) / 2, 16 px.
// A parent that clips or lets out a ring gives it this much room.
int32_t LinkReach();

// Names `reason`, words elsewhere on the screen, as what says why `control` is disabled — for words that cannot
// stand under it, as the keyboard's count line above its footer. It draws nothing; the screen audit reads the link.
// One link per control: a second call replaces the reason, nullptr removes it.
void LinkDisabledReason(lv_obj_t *control, lv_obj_t *reason);
// The words LinkDisabledReason named for `control`, or nullptr — also once those words are deleted: the link clears
// itself, so either may go first.
lv_obj_t *DisabledReason(lv_obj_t *control);

}  // namespace widgets
