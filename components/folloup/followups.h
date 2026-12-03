// Follow-ups: every recording marked a follow-up, grouped by day, newest first, with the status bar, a title and the global footer — the earlier
// firmware's Follow-ups on the kit's timeline, over the mock model (FOLLOUP_UI_PORT §3, §8). A recording's actions are Open, Mark complete or
// Mark incomplete, and Delete, which asks first.

#pragma once

#include <memory>

#include "lvgl.h"
#include "mock_model.h"
#include "router/screen.h"
#include "widgets/timeline.h"

namespace folloup::followups {

// The route's factory (`followups`, no param): the screen, built when it is pushed.
std::unique_ptr<router::Screen> Make();
// Shows `data` and `status` in place — a variant switch, or a recording completed or deleted — landing on recording `focus` across every day
// (-1: the first). Does nothing when the screen is not up.
void Apply(const FollowupsData &data, const widgets::DeviceStatus &status, int focus = -1);
// What the screen holds, for the tests; nullptr when it is not up.
lv_obj_t *Root();
lv_obj_t *Footer();
const widgets::Timeline *TimelineParts();
lv_obj_t *EmptyState();

}  // namespace folloup::followups
