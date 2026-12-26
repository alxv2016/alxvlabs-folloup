// FolloUp's global footer, one table for every screen: the mic status at the left, and Settings, Wi-Fi, Time, Sticky and Home at the right
// (DESIGN → Layout → Regions). Every screen but Welcome calls MakeFooter from its OnCreate, as its last control, so the focus walk is the
// screen's own controls, then Settings, Wi-Fi, Time, Sticky, Home, wrapping.

#pragma once

#include <cstdint>

#include "lvgl.h"
#include "widgets/layout.h"
#include "widgets/nav_footer.h"

namespace folloup {

// The glass's height, which the footer stands at the foot of and the screens above it are measured from.
inline constexpr int32_t kGlassH = widgets::kGlassH;

// The tile of the screen a footer is on: pressing it only ticks. Home's own footer has none — Home pressed on Home is a manual clear of the
// glass, a full refresh.
enum class Here : int { kNone = -1, kSettings, kWifi, kTime, kSticky, kHome };

lv_obj_t *MakeFooter(lv_obj_t *screen, Here here);
// The footer of a screen whose own controls are placed by hand and which is no tile's: a spacer that takes the room between the bar and the footer, and no touch,
// then `MakeFooter(screen, here)`. Follow-ups, Summary and Vibe check call it last with no tile of their own; Settings, Wi-Fi and Time with their own.
lv_obj_t *MakeFooterAtFoot(lv_obj_t *screen, Here here = Here::kNone);
// A screen's title in `headline`, `md` in from the glass's side and `md` under the status bar, out of the layout. Follow-ups, Summary and Vibe check call it.
lv_obj_t *MakeTitle(lv_obj_t *screen, const char *words);
// The mic's state on the footer that screen built: what its screen says is true, plain when ready and slashed when recording cannot happen. A recording that runs shows
// the black tile over a ready mic, whatever state the screen asks for.
void SetFooterMic(lv_obj_t *footer, widgets::MicState state);
// A recording runs or has stopped (FOLLOUP_UI_PORT §14): every footer that stands shows the mic's tile, or its screen's own state, or the Mic-off slash, again; a footer made later is made so.
void SetRecordingMic(bool recording);
// Settings' Mic changed (FOLLOUP_UI_PORT §20): every footer that stands shows the mic slashed, or ready again, with no screen rebuilt.
void RefreshFooterMics();

}  // namespace folloup
