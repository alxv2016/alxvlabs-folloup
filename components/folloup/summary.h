// Summary: the two summaries Gemini writes — of the notes and of the to-dos — one a segment each, over the status bar, a title and the global footer;
// the earlier firmware's Summarize page on the kit, over the mock model (FOLLOUP_UI_PORT §3, §9). Its news — the wait, the outcome — comes as the kit's
// Toast over the view's last lines, never as a band.

#pragma once

#include <memory>

#include "lvgl.h"
#include "mock_model.h"
#include "router/screen.h"
#include "widgets/text_view.h"

namespace folloup::summary {

// The route's factory (`summary`, no param): the screen, built when it is pushed.
std::unique_ptr<router::Screen> Make();
// Shows `data` and `status` in place — a request's start, its outcome, a variant switch. A request's news is told once for each change of
// `data.request.generation`; an outcome only once in all, the model's `told` outliving the screen, so a screen built again shows it quietly. A wait
// shows whenever the screen is built while it lasts. Does nothing when the screen is not up.
void Apply(const SummaryData &data, const widgets::DeviceStatus &status);
// What the screen holds, for the tests; nullptr when it is not up.
lv_obj_t *Root();
lv_obj_t *Footer();
lv_obj_t *Segment();
const widgets::TextView *View();
lv_obj_t *Empty();       // the empty block: the star over the line that says why there is no summary
lv_obj_t *EmptyWords();  // that line
lv_obj_t *Button();
SummaryKind Kind();      // the segment's choice

}  // namespace folloup::summary
