#include "timeline_page.h"

#include <cstring>
#include <vector>

#include "design_tokens.h"
#include "footer.h"
#include "lvgl_display.h"
#include "news.h"
#include "router/router.h"
#include "ui.h"
#include "words.h"

namespace folloup {
namespace dt = design_tokens;

namespace {

// The timeline's window stands `lg` under the title (60 + 48 = 108).
constexpr int32_t kBandTop = widgets::TitleY(widgets::TitleSpot::kPort) + dt::kTypographyHeadline.line_px + dt::kSpacingLg;

// The line under a recording's header: its transcript, that it is being transcribed, or that it has none.
const char *BodyWords(const FollowupItem &item)
{
    switch (item.body) {
    case FollowupBody::kTranscript:   return item.words;
    case FollowupBody::kTranscribing: return words::kTranscribing;
    case FollowupBody::kNone:         break;
    }
    return words::kNoTranscript;
}

}  // namespace

TimelinePage MakeTimelinePage(lv_obj_t *root, bool no_checkbox, widgets::TimelineOpen open, widgets::Glyph glyph, const char *empty_words)
{
    TimelinePage page;
    const int32_t glass = lv_display_get_horizontal_resolution(lv_obj_get_display(root));
    widgets::TimelineConfig config{};
    config.continued_word = words::kContinued;
    config.no_checkbox = no_checkbox;
    page.timeline = widgets::MakeTimeline(root, config);
    lv_obj_add_flag(page.timeline.frame, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(page.timeline.frame, 0, kBandTop);
    widgets::SetTimelineOpener(page.timeline, open, nullptr);
    page.empty = widgets::MakeEmptyState(root, glass, widgets::kTimelineBand, glyph, empty_words);
    lv_obj_add_flag(page.empty, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(page.empty, 0, kBandTop);
    return page;
}

void ShowTimelinePage(const TimelinePage &page, const FollowupsData &data, int focus, bool every_row_pinned, const char *empty_words)
{
    // The timeline's days from the model's: the arrays are built for the call and the timeline keeps nothing of them.
    std::vector<widgets::TimelineItem> items;
    std::vector<widgets::TimelineDay> days;
    items.reserve(static_cast<size_t>(TotalRows(data)));
    int first = 0;
    for (int d = 0; data.card && d < data.day_count; ++d) {
        for (int i = 0; i < data.days[d].count; ++i) {
            const FollowupItem &it = data.days[d].items[i];
            items.push_back({it.audio_only, it.time, it.duration, it.tag, every_row_pinned || it.pinned, it.checked, BodyWords(it)});
        }
        days.push_back({data.days[d].label, items.data() + first, data.days[d].count});
        first += data.days[d].count;
    }
    const bool any = !days.empty();
    widgets::SetTimeline(page.timeline, days.data(), static_cast<int>(days.size()), any ? focus : -1);
    if (any) {
        lv_obj_add_flag(page.empty, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(page.timeline.frame, LV_OBJ_FLAG_HIDDEN);
    } else {
        widgets::SetEmptyStateWords(page.empty, data.card ? empty_words : words::kNoCard);
        lv_obj_remove_flag(page.empty, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(page.timeline.frame, LV_OBJ_FLAG_HIDDEN);
    }
}

int AcrossDays(const FollowupsData &data, int day, int item)
{
    int at = item;
    for (int d = 0; d < day && d < data.day_count; ++d) {
        at += data.days[d].count;
    }
    return at;
}

int TotalRows(const FollowupsData &data)
{
    int total = 0;
    for (int d = 0; d < data.day_count; ++d) {
        total += data.days[d].count;
    }
    return total;
}

void OpenDeleteDialog(const char *title, void (*done)(bool accepted, void *user), void *user)
{
    widgets::DialogConfig dialog{};
    dialog.title = title;
    dialog.message = words::kDeleteMessage;
    dialog.action = words::kDelete;
    dialog.destructive = true;  // opens on Cancel
    dialog.done = done;
    dialog.user = user;
    widgets::OpenDialog(dialog);
}

namespace {

// The screen is deleted: its own toast callback goes (only its own: the next screen may have set its callback already) and the page is reset.
void OnPageDelete(lv_event_t *e)
{
    RecordingsPage *page = static_cast<RecordingsPage *>(lv_event_get_user_data(e));
    if (lv_event_get_target_obj(e) == page->root) {
        widgets::ClearToastGone(page->toast_gone);
        *page = RecordingsPage{};
    }
}

// The recording `id` in `data`, or nullptr.
const FollowupItem *FindRecording(const FollowupsData &data, const char *id)
{
    for (int d = 0; d < data.day_count; ++d) {
        for (int i = 0; i < data.days[d].count; ++i) {
            if (std::strcmp(data.days[d].items[i].recording_id, id) == 0) {
                return &data.days[d].items[i];
            }
        }
    }
    return nullptr;
}

}  // namespace

void CreateRecordingsPage(RecordingsPage &page, lv_obj_t *root, const char *title, bool no_checkbox, widgets::TimelineOpen open, widgets::Glyph glyph, const char *empty_words,
                          void (*toast_gone)())
{
    page = RecordingsPage{};
    page.root = root;
    page.toast_gone = toast_gone;
    widgets::SetToastGone(toast_gone);
    ui::StyleScreen(root);
    lv_obj_add_event_cb(root, OnPageDelete, LV_EVENT_DELETE, &page);
    page.bar = widgets::MakeStatusBar(root);
    MakeTitle(root, title);
    // The timeline, or in its place the empty state: both in the window under the title.
    const TimelinePage window = MakeTimelinePage(root, no_checkbox, open, glyph, empty_words);
    page.timeline = window.timeline;
    page.empty = window.empty;
    page.footer = MakeFooterAtFoot(root);
}

void FocusFirstRow(const RecordingsPage &page)
{
    if (lv_obj_t *first = widgets::TimelineRow(page.timeline, 0); first != nullptr) {
        lv_group_focus_obj(first);
    }
}

bool ReturnedTo(RecordingsPage &page)
{
    if (page.root == nullptr) {
        return false;
    }
    if (!page.entered) {
        page.entered = true;
        return false;
    }
    widgets::SetToastGone(page.toast_gone);
    page.generation_seen = false;
    return true;
}

int FocusedRow(const widgets::Timeline &timeline)
{
    lv_group_t *group = lvgl_display::Group();
    for (int i = 0; group != nullptr && i < widgets::TimelineRows(timeline); ++i) {
        if (widgets::TimelineRow(timeline, i) == lv_group_get_focused(group)) {
            return i;
        }
    }
    return -1;
}

void RowIds(const FollowupsData &data, std::vector<std::string> &out)
{
    out.clear();
    for (int d = 0; data.card && d < data.day_count; ++d) {
        for (int i = 0; i < data.days[d].count; ++i) {
            out.emplace_back(data.days[d].items[i].recording_id);
        }
    }
}

int RowOf(const FollowupsData &data, const std::string &id)
{
    for (int d = 0; d < data.day_count; ++d) {
        for (int i = 0; i < data.days[d].count; ++i) {
            if (id == data.days[d].items[i].recording_id) {
                return AcrossDays(data, d, i);
            }
        }
    }
    return -1;
}

int KeptFocus(const widgets::Timeline &timeline, const std::vector<std::string> &row_ids, const FollowupsData &data)
{
    const int at = FocusedRow(timeline);
    if (at < 0 || static_cast<size_t>(at) >= row_ids.size()) {
        return at;
    }
    const int focus = RowOf(data, row_ids[static_cast<size_t>(at)]);
    if (focus >= 0) {
        return focus;
    }
    const int total = TotalRows(data);
    return total > 0 ? (at < total ? at : total - 1) : -1;
}

bool OnTop(lv_obj_t *root)
{
    return root != nullptr && lv_screen_active() == root && !router::OverlayOpen();
}

void ApplyRecordingsPage(RecordingsPage &page, const FollowupsData &list, const TranscribeRequest &transcribe, const widgets::DeviceStatus &status, int focus,
                         const char *empty_words, void (*mark_told)())
{
    if (page.root == nullptr) {
        return;
    }
    widgets::SetStatusBar(page.bar, status);
    if (focus < 0) {
        focus = FocusedRow(page.timeline);
    }
    ShowTimelinePage({page.timeline, page.empty}, list, focus, false, empty_words);
    RowIds(list, page.row_ids);
    page.stale = false;  // the list as it is now is drawn: an overlay closing need not draw it again
    SetFooterMic(page.footer, list.card ? widgets::MicState::kReady : widgets::MicState::kUnavailable);
    if (!page.generation_seen || transcribe.generation != page.generation) {
        page.generation_seen = true;
        page.generation = transcribe.generation;
        TellTranscription(page.root, kFooterToastLowest, transcribe, mark_told);
    }
}

void PageNews(const RecordingsPage &page, widgets::ToastKind kind, const char *words)
{
    ShowNews(page.root, kind, words, kFooterToastLowest);
}

const FollowupItem *BeginActing(RecordingsPage &page, const FollowupsData &data, int day, int item)
{
    if (day < 0 || day >= data.day_count || item < 0 || item >= data.days[day].count) {
        return nullptr;
    }
    const FollowupItem &it = data.days[day].items[item];
    page.acting = it.recording_id;
    page.acting_at = AcrossDays(data, day, item);
    page.acting_pinned = it.pinned;
    page.acting_checked = it.checked;
    return &it;
}

void OpenRecordingActions(const FollowupsData &data, int day, const FollowupItem &item, const char *const *options, void (*picked)(int index, void *user))
{
    const std::string title = std::string(data.days[day].label) + ", " + item.time;
    widgets::ActionsSheet sheet{};
    sheet.title = title.c_str();
    sheet.options = options;
    sheet.count = 4;
    sheet.picked = picked;
    widgets::OpenActionsSheet(sheet);
}

void OpenActingDetails(const RecordingsPage &page, DetailsFrom from)
{
    if (router::FindRoute("details") != nullptr) {
        OpenDetailsFrom(from);
        if (router::PushRoute("details", page.acting.c_str()) != ESP_OK) {
            OpenDetailsFrom(DetailsFrom::kNone);  // no Open took it: a later push from elsewhere must not inherit this list
        }
    }
}

const FollowupItem *ActingItem(const RecordingsPage &page, const FollowupsData &data, const char *failed)
{
    const FollowupItem *item = FindRecording(data, page.acting.c_str());
    if (item == nullptr) {
        PageNews(page, widgets::ToastKind::kError, failed);
    }
    return item;
}

bool AnswerWrite(lv_obj_t *screen, IdeaWrite answer, const char *failed, const char *no_card)
{
    if (answer != IdeaWrite::kDone) {
        ShowNews(screen, widgets::ToastKind::kError, answer == IdeaWrite::kFailed ? failed : no_card, kFooterToastLowest);
        return false;
    }
    return true;
}

bool AnswerWrite(const RecordingsPage &page, IdeaWrite answer, const char *failed, const char *no_card)
{
    return AnswerWrite(page.root, answer, failed, no_card);
}

void TellDone(const RecordingsPage &page, const char *done)
{
    PageNews(page, widgets::ToastKind::kDone, done);
}

int FocusAfter(const RecordingsPage &page, const FollowupsData &data, bool leaves)
{
    const int total = TotalRows(data);
    return leaves ? (page.acting_at < total ? page.acting_at : total - 1) : page.acting_at;
}

}  // namespace folloup
