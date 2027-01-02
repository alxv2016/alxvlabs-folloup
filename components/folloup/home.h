// Home: the status bar, the date, the greeting, the tracker or the banner, five rows and the global footer — the old firmware's
// Home on the kit's components and tokens (FOLLOUP_UI_PORT §3).

#pragma once

#include "lvgl.h"
#include "model.h"

namespace folloup::home {

// Builds Home into the root the router made (app_hooks::OnHomeBuilt): under the LVGL lock, at boot and again at each
// change of language. Its controls join the root's focus group in order, the five rows and then the five tiles.
void Build(lv_obj_t *root);
// Home was entered, at boot and on every return: a new greeting, laid out again (app_hooks::OnHomeEntered).
void Enter();
// Shows `data` and `status` in place — a change of the model's state is one partial refresh. The greeting stays unless `data` forces one.
void Apply(const HomeData &data, const widgets::DeviceStatus &status);
// Shows the greeting at `index` of kGreetings now, its star after the last line.
void SetGreeting(size_t index);
// What the screen holds, for the tests: the footer, and the five rows (Follow-ups, Summaries, Vibe check, Notes, To-dos).
lv_obj_t *Footer();
lv_obj_t *Row(size_t index);
lv_obj_t *Greeting();

}  // namespace folloup::home
