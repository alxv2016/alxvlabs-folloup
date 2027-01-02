#include "followups.h"

#include <cstring>
#include <string>
#include <vector>

#include "design_tokens.h"
#include "footer.h"
#include "language/strings.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "timeline_page.h"
#include "ui.h"
#include "widgets/widgets.h"

namespace folloup::followups {
namespace dt = design_tokens;

namespace {

struct Parts {
    lv_obj_t *root = nullptr;
    lv_obj_t *bar = nullptr;
    widgets::Timeline timeline{};
    lv_obj_t *empty = nullptr;
    lv_obj_t *footer = nullptr;
    // The recording whose actions are open: its id, copied whole, and where it stands across every day.
    std::string acting;
    int acting_at = -1;
    bool acting_checked = false;  // its box as the sheet showed it, so a write on a recording gone since is refused in the words of the option that was picked
    std::vector<std::string> row_ids;  // the recording each row shows, across every day, as last applied
    bool stale = false;                // the model's list changed while the screen was covered: shown when it is not
};
Parts s;
// The router has entered the screen once; an entry after that is a return from Details. Make clears it, and a build does
// not: a change of language builds a covered screen again.
bool s_entered = false;
int s_top = -1;  // the first recording of the page the list showed when it was taken down (RecordingsPage::top)

// Delete was answered. The recording goes only if the model took it; if it did not, the screen is as it was and an error toast says why, as Notes' and To-dos' do (AnswerWrite; FOLLOUP_UI_PORT §5):
// refused for no reason the logic knows, the Delete's own words; the card gone, the sentence the other screens say for it.
void OnDeleted(bool accepted, void *)
{
    if (!accepted || s.root == nullptr) {
        return;
    }
    if (!AnswerWrite(s.root, DeleteFollowup(s.acting.c_str()), tr::kDeleteFollowupFailed, tr::kDeleteNoCard)) {
        return;
    }
    const FollowupsData &data = Followups();
    const int total = TotalRows(data);
    Apply(data, Status(), total > 0 ? (s.acting_at < total ? s.acting_at : total - 1) : -1);
}

// The recording `id` in the model, or nullptr.
const FollowupItem *Find(const char *id)
{
    const FollowupsData &data = Followups();
    for (int d = 0; d < data.day_count; ++d) {
        for (int i = 0; i < data.days[d].count; ++i) {
            if (std::strcmp(data.days[d].items[i].recording_id, id) == 0) {
                return &data.days[d].items[i];
            }
        }
    }
    return nullptr;
}

// Mark complete or Mark incomplete: the model flips the flag and the row's box follows in place, nothing else moving. If the model did not take it
// the box stays as it was and an error toast says why: the words of the option that was picked when the recording is gone from the model, as To-dos' are, and the card-gone
// sentence To-dos says. A recording gone from the list since the sheet opened is still asked of the model, which knows whether the card went with it (kNoCard) or not
// (kFailed). The box is found by the recording, not by where it stood, since the list may have been read again under the sheet.
// A Mark complete the model takes sounds `sound.complete` as the box is ticked, with no toast; a Mark incomplete is silent (DESIGN → Motion → Sound).
void ToggleCompleted()
{
    const FollowupItem *item = Find(s.acting.c_str());
    const bool want = item != nullptr ? !item->checked : !s.acting_checked;
    if (AnswerWrite(s.root, SetFollowupCompleted(s.acting.c_str(), want), want ? tr::kFollowupCompleteFailed : tr::kFollowupIncompleteFailed, tr::kCommonNoCardUnchanged)) {
        widgets::SetTimelineChecked(s.timeline, RowOf(Followups(), s.acting), want);
        if (want) {
            lvgl_display::PlayCue(lvgl_display::Cue::kComplete);
        }
    }
}

void OnPicked(int index, void *)
{
    if (s.root == nullptr) {
        return;
    }
    if (index == 0) {
        // Open: the recording's details, the route `details` with the recording's id (FOLLOUP_UI_PORT §13). A build that registered no such route, a host test of this
        // screen alone, ticks and opens nothing. It names no list: Follow-ups has no request, so Details keeps its own.
        if (router::FindRoute("details") != nullptr) {
            OpenDetailsFrom(DetailsFrom::kNone);
            router::PushRoute("details", s.acting.c_str());
        }
    } else if (index == 1) {
        ToggleCompleted();
    } else if (index == 2) {
        OpenDeleteDialog(tr::kFollowupsDeleteTitle, OnDeleted);
    }
}

// OK or a tap on a recording: its actions.
void OnOpen(int day, int item, void *)
{
    const FollowupsData &data = Followups();
    if (day < 0 || day >= data.day_count || item < 0 || item >= data.days[day].count) {
        return;
    }
    const FollowupItem &it = data.days[day].items[item];
    s.acting = it.recording_id;
    s.acting_at = AcrossDays(data, day, item);
    s.acting_checked = it.checked;
    const std::string title = SheetTitle(data.days[day].label, it.time);
    const char *options[3] = {tr::kCommonOpen, it.checked ? tr::kActionMarkIncomplete : tr::kActionMarkComplete, tr::kCommonDelete};
    widgets::ActionsSheet sheet{};
    sheet.title = title.c_str();
    sheet.options = options;
    sheet.count = 3;
    sheet.picked = OnPicked;
    widgets::OpenActionsSheet(sheet);
}

void OnRootDelete(lv_event_t *e)
{
    if (lv_event_get_target_obj(e) == s.root) {
        s_top = widgets::TimelineTop(s.timeline);
        s = Parts{};
    }
}

// Follow-ups is on top again after Details was popped: its rows follow the model, the focus staying on the recording it was on. The first entry is the build's own.
void OnEnter(void *)
{
    if (s.root == nullptr) {
        return;
    }
    if (!s_entered) {
        s_entered = true;
        return;
    }
    Reload();
}

// The last sheet or dialog over the screen closed, on LVGL's task: a list swapped in under it is drawn now, so the rows
// on the glass are the ones the next press acts on (APP_ARCHITECTURE §7). The status task's poll stays the backstop.
void OnCovered(bool covered, void *)
{
    if (!covered) {
        ShowIfStale();
    }
}

void Create(lv_obj_t *root, lv_group_t *, void *)
{
    s = Parts{};
    s.root = root;
    ui::StyleScreen(root);
    lv_obj_add_event_cb(root, OnRootDelete, LV_EVENT_DELETE, nullptr);
    s.bar = widgets::MakeStatusBar(root);

    // The title `md` under the bar, in the port's side margin.
    MakeTitle(root, tr::kHomeFollowups);

    // The timeline, or in its place the empty state: both in the window under the title.
    const TimelinePage page = MakeTimelinePage(root, false, OnOpen, widgets::Glyph::kPinEmpty, tr::kFollowupsEmpty);
    s.timeline = page.timeline;
    s.empty = page.empty;

    // The footer at the glass's foot: nothing is its own tile, so all five act.
    s.footer = MakeFooterAtFoot(root);

    Apply(Followups(), Status(), s_top);
    FocusFirstRow(s.timeline);
}

}  // namespace

std::unique_ptr<router::Screen> Make()
{
    s_entered = false;
    s_top = -1;
    return router::MakeScreen(Create, OnEnter, nullptr, OnCovered);
}

void Apply(const FollowupsData &data, const widgets::DeviceStatus &status, int focus)
{
    if (s.root == nullptr) {
        return;
    }
    widgets::SetStatusBar(s.bar, status);
    ShowTimelinePage({s.timeline, s.empty}, data, focus, true, tr::kFollowupsEmpty);
    RowIds(data, s.row_ids);
    // The mic says what is true: with no card recording cannot happen.
    SetFooterMic(s.footer, data.card ? widgets::MicState::kReady : widgets::MicState::kUnavailable);
}

bool ListChanged()
{
    if (s.root == nullptr) {
        return false;
    }
    s.stale = true;
    return ShowIfStale();
}

bool ShowIfStale()
{
    if (!s.stale || !OnTop(s.root)) {
        return false;
    }
    Reload();
    return true;
}

void Reload()
{
    if (s.root == nullptr) {
        return;
    }
    s.stale = false;
    const FollowupsData &data = Followups();
    Apply(data, Status(), KeptFocus(s.timeline, s.row_ids, data));
}

lv_obj_t *Root() { return s.root; }
lv_obj_t *Footer() { return s.footer; }
const widgets::Timeline *TimelineParts() { return s.root != nullptr ? &s.timeline : nullptr; }
lv_obj_t *EmptyState() { return s.empty; }

}  // namespace folloup::followups
