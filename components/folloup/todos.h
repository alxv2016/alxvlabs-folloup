// To-dos: every recording of the kind To-do, grouped by day, newest first, with the status bar, a title and the global footer — the earlier firmware's To-dos page on the kit's
// timeline, with its box, over the model (FOLLOUP_UI_PORT §3, §12). A to-do's actions are Open, Follow up or Remove follow-up (the pin, kind kept), Mark complete or Mark
// incomplete (the to-do's own done flag, which Follow-ups' completion is not) and Delete, which asks first; each tells its outcome as the kit's Toast.

#pragma once

#include <memory>

#include "lvgl.h"
#include "model.h"
#include "router/screen.h"
#include "widgets/timeline.h"

namespace folloup::todos {

// The route's factory (`todos`, no param): the screen, built when it is pushed.
std::unique_ptr<router::Screen> Make();
// Shows `data` and `status` in place — the lists read again, or a to-do flagged, completed or deleted — landing on to-do `focus` across every day (-1: the first). A
// transcription's news is told once for each change of `data.transcribe.generation`, an outcome only once in all (the model's `told`), and a wait whenever the screen is
// built while it lasts. `hold_news`: a transcription's outcome not yet told is left for the toast the caller tells next,
// and told when that toast goes (FOLLOUP_UI_PORT §11). Does nothing when the screen is not up.
void Apply(const TodosData &data, const widgets::DeviceStatus &status, int focus = -1, bool hold_news = false);
// Shows the model's list again, the focus kept on its recording (FOLLOUP_UI_PORT §19). Under the display's lock.
void Reload();
// The model's list changed under the screen: shown at once when the screen is on top with no overlay over it, and
// otherwise when it next is — at its return from Details, or at ShowIfStale once the overlay has closed (APP_ARCHITECTURE
// §7). Under the display's lock; each returns whether it drew.
bool ListChanged();
bool ShowIfStale();
// The list is on top showing a transcription's outcome that has yet to leave (OutcomeStands): news of a save's request
// waits for it.
bool OutcomeStanding();
// What the screen holds, for the tests; nullptr while it is not up.
lv_obj_t *Root();
lv_obj_t *Footer();
const widgets::Timeline *TimelineParts();
lv_obj_t *EmptyState();

}  // namespace folloup::todos
