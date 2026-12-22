// Notes: every recording of the kinds Note and Idea, grouped by day, newest first, with the status bar, a title and the global footer — the earlier firmware's Notes
// page on the kit's timeline, with no checkbox, over the mock model (FOLLOUP_UI_PORT §3, §11). A recording's actions are Open, Follow up or Remove follow-up (the
// pin, kind kept), Make it a to-do (the one that changes a kind) and Delete, which asks first; each tells its outcome as the kit's Toast.

#pragma once

#include <memory>

#include "lvgl.h"
#include "mock_model.h"
#include "router/screen.h"
#include "widgets/timeline.h"

namespace folloup::notes {

// The route's factory (`notes`, no param): the screen, built when it is pushed.
std::unique_ptr<router::Screen> Make();
// Shows `data` and `status` in place — a variant switch, or a recording flagged, moved or deleted — landing on recording `focus` across every day (-1: the first). A
// transcription's news is told once for each change of `data.transcribe.generation`, an outcome only once in all (the model's `told`), and a wait whenever the screen is
// built while it lasts. Does nothing when the screen is not up.
void Apply(const NotesData &data, const widgets::DeviceStatus &status, int focus = -1);
// Shows the model's list again, the focus kept on its recording (FOLLOUP_UI_PORT §19). Under the display's lock.
void Reload();
// The model's list changed under the screen: shown at once when the screen is on top with no overlay over it, and
// otherwise when it next is — at its return from Details, or at ShowIfStale once the overlay has closed (APP_ARCHITECTURE
// §7). Under the display's lock; each returns whether it drew.
bool ListChanged();
bool ShowIfStale();
// What the screen holds, for the tests; nullptr while it is not up.
lv_obj_t *Root();
lv_obj_t *Footer();
const widgets::Timeline *TimelineParts();
lv_obj_t *EmptyState();

}  // namespace folloup::notes
