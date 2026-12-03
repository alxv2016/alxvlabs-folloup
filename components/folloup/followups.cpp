#include "followups.h"

#include <cstring>
#include <string>
#include <vector>

#include "design_tokens.h"
#include "footer.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/widgets.h"
#include "words.h"

namespace folloup::followups {
namespace dt = design_tokens;

namespace {

// The words only Follow-ups says (followups_strings3); the ones the Sticky shares are words.h's.
constexpr const char *kTitle = "Follow-ups";
constexpr const char *kContinued = "continued";
constexpr const char *kOpen = "Open";
constexpr const char *kMarkComplete = "Mark complete";
constexpr const char *kMarkIncomplete = "Mark incomplete";
constexpr const char *kDelete = "Delete";
constexpr const char *kDeleteTitle = "Delete follow-up?";
constexpr const char *kDeleteMessage = "The recording goes for good.";

// The timeline's window stands `lg` under the title (60 + 48 = 108).
constexpr int32_t kBandTop = dt::kSpacingStatusBar + dt::kSpacingMd + dt::kTypographyHeadline.line_px + dt::kSpacingLg;

struct Parts {
    lv_obj_t *root = nullptr;
    lv_obj_t *bar = nullptr;
    widgets::Timeline timeline{};
    lv_obj_t *empty = nullptr;
    lv_obj_t *footer = nullptr;
    // The recording whose actions are open: its id, copied whole, and where it stands across every day.
    std::string acting;
    int acting_at = -1;
};
Parts s;

const char *BodyWords(const FollowupItem &item)
{
    switch (item.body) {
    case FollowupBody::kTranscript:   return item.words;
    case FollowupBody::kTranscribing: return words::kTranscribing;
    case FollowupBody::kNone:         break;
    }
    return words::kNoTranscript;
}

int AcrossDays(const FollowupsData &data, int day, int item)
{
    int at = item;
    for (int d = 0; d < day && d < data.day_count; ++d) {
        at += data.days[d].count;
    }
    return at;
}

// Delete was answered. The recording goes only if the model took it; if it did not, the screen is as it was and a toast would say so.
void OnDeleted(bool accepted, void *)
{
    if (!accepted || s.root == nullptr) {
        return;
    }
    if (!DeleteFollowup(s.acting.c_str())) {
        // TOAST: the delete failed — the ux-content-writer's words (FOLLOUP_UI_PORT §7); nothing has changed.
        return;
    }
    const FollowupsData &data = Followups();
    int total = 0;
    for (int d = 0; d < data.day_count; ++d) {
        total += data.days[d].count;
    }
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
// the box stays as it was, and a toast would say so.
void ToggleCompleted()
{
    const FollowupItem *item = Find(s.acting.c_str());
    const bool want = item != nullptr && !item->checked;
    if (item == nullptr || !SetFollowupCompleted(s.acting.c_str(), want)) {
        // TOAST: the change failed — the ux-content-writer's words (FOLLOUP_UI_PORT §7); the box is as it was.
        return;
    }
    widgets::SetTimelineChecked(s.timeline, s.acting_at, want);
}

void OnPicked(int index, void *)
{
    if (s.root == nullptr) {
        return;
    }
    if (index == 0) {
        // Open: the recording's details, once that screen is built; until then a stop that ticks and opens nothing (FOLLOUP_UI_PORT §1).
        if (router::FindRoute("details") != nullptr) {
            router::PushRoute("details", s.acting.c_str());
        }
    } else if (index == 1) {
        ToggleCompleted();
    } else if (index == 2) {
        widgets::DialogConfig dialog{};
        dialog.title = kDeleteTitle;
        dialog.message = kDeleteMessage;
        dialog.action = kDelete;
        dialog.destructive = true;  // opens on Cancel
        dialog.done = OnDeleted;
        widgets::OpenDialog(dialog);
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
    const std::string title = std::string(data.days[day].label) + ", " + it.time;
    const char *options[3] = {kOpen, it.checked ? kMarkIncomplete : kMarkComplete, kDelete};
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
        s = Parts{};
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
    lv_obj_t *title = ui::NewLine(root, ui::Type::kHeadline, kTitle);
    lv_obj_add_flag(title, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(title, dt::kSpacingMd, dt::kSpacingStatusBar + dt::kSpacingMd);

    // The timeline, or in its place the empty state: both in the window under the title.
    const int32_t glass = lv_display_get_horizontal_resolution(lv_obj_get_display(root));
    widgets::TimelineConfig config{};
    config.continued_word = kContinued;
    s.timeline = widgets::MakeTimeline(root, config);
    lv_obj_add_flag(s.timeline.frame, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(s.timeline.frame, 0, kBandTop);
    widgets::SetTimelineOpener(s.timeline, OnOpen, nullptr);
    s.empty = widgets::MakeEmptyState(root, glass, widgets::kTimelineBand, widgets::Glyph::kPinEmpty, words::kNoFollowups);
    lv_obj_add_flag(s.empty, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(s.empty, 0, kBandTop);

    // The footer at the glass's foot: nothing is its own tile, so all five act.
    lv_obj_t *spacer = lv_obj_create(root);  // takes the room between the bar and the footer, and no touch
    lv_obj_remove_style_all(spacer);
    lv_obj_set_scrollable(spacer, false);
    lv_obj_set_clickable(spacer, false);
    lv_obj_set_width(spacer, lv_pct(100));
    lv_obj_set_flex_grow(spacer, 1);
    s.footer = MakeFooter(root, Here::kNone);

    Apply(Followups(), Status());
    // The screen opens on its first recording, with no ring: the footer was made before the rows were placed ahead of it, so the group named a tile.
    if (lv_obj_t *first = widgets::TimelineRow(s.timeline, 0); first != nullptr) {
        lv_group_focus_obj(first);
    }
}

}  // namespace

std::unique_ptr<router::Screen> Make()
{
    return router::MakeScreen(Create);
}

void Apply(const FollowupsData &data, const widgets::DeviceStatus &status, int focus)
{
    if (s.root == nullptr) {
        return;
    }
    widgets::SetStatusBar(s.bar, status);
    // The timeline's days from the model's: the arrays are built for the call and the timeline keeps nothing of them.
    std::vector<widgets::TimelineItem> items;
    std::vector<widgets::TimelineDay> days;
    int total = 0;
    for (int d = 0; d < data.day_count; ++d) {
        total += data.days[d].count;
    }
    items.reserve(static_cast<size_t>(total));
    int first = 0;
    for (int d = 0; data.card && d < data.day_count; ++d) {
        for (int i = 0; i < data.days[d].count; ++i) {
            const FollowupItem &it = data.days[d].items[i];
            items.push_back({it.audio_only, it.time, it.duration, it.tag, true, it.checked, BodyWords(it)});
        }
        days.push_back({data.days[d].label, items.data() + first, data.days[d].count});
        first += data.days[d].count;
    }
    const bool any = !days.empty();
    widgets::SetTimeline(s.timeline, days.data(), static_cast<int>(days.size()), any ? focus : -1);
    if (any) {
        lv_obj_add_flag(s.empty, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(s.timeline.frame, LV_OBJ_FLAG_HIDDEN);
    } else {
        widgets::SetEmptyStateWords(s.empty, data.card ? words::kNoFollowups : words::kNoCard);
        lv_obj_remove_flag(s.empty, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s.timeline.frame, LV_OBJ_FLAG_HIDDEN);
    }
    // The mic says what is true: with no card recording cannot happen.
    SetFooterMic(s.footer, data.card ? widgets::MicState::kReady : widgets::MicState::kUnavailable);
}

lv_obj_t *Root() { return s.root; }
lv_obj_t *Footer() { return s.footer; }
const widgets::Timeline *TimelineParts() { return s.root != nullptr ? &s.timeline : nullptr; }
lv_obj_t *EmptyState() { return s.empty; }

}  // namespace folloup::followups
