// FolloUp's global footer, one table for every screen: the mic status at the left, and Settings, Wi-Fi, Time, Sticky and Home at the right
// (DESIGN → Layout → Regions). Every screen but Welcome calls MakeFooter from its OnCreate, as its last control, so the focus walk is the
// screen's own controls, then Settings, Wi-Fi, Time, Sticky, Home, wrapping.

#pragma once

#include "lvgl.h"
#include "widgets/nav_footer.h"

namespace folloup {

// The tile of the screen a footer is on: pressing it only ticks. Home's own footer has none — Home pressed on Home is a manual clear of the
// glass, a full refresh.
enum class Here : int { kNone = -1, kSettings, kWifi, kTime, kSticky, kHome };

lv_obj_t *MakeFooter(lv_obj_t *screen, Here here);
// The mic's state on the footer that screen built.
void SetFooterMic(lv_obj_t *footer, widgets::MicState state);

}  // namespace folloup
