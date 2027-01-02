#include "timeline_page.h"

#include <cstring>
#include <vector>

#include "design_tokens.h"
#include "footer.h"
#include "language/strings.h"
#include "lock_screen.h"
#include "lvgl_display.h"
#include "news.h"
#include "router/router.h"
#include "ui.h"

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
    case FollowupBody::kTranscribing: return tr::kCommonTranscribing;
    case FollowupBody::kNone:         break;
    }
    return tr::kCommonNoTranscript;
}

}  // namespace

TimelinePage MakeTimelinePage(lv_obj_t *root, bool no_checkbox, widgets::TimelineOpen open, widgets::Glyph glyph, const char *empty_words)
{
    TimelinePage page;
    const int32_t glass = lv_display_get_horizontal_resolution(lv_obj_get_display(root));
    widgets::TimelineConfig config{};
    config.continued_word = tr::kCommonContinued;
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
    // The timeline's days from the model's: the arrays are built for the call, and the timeline copies their words into
    // its own blocks, so it keeps no pointer into them.
    std::vector<widgets::TimelineItem> items;
    std::vector<widgets::TimelineDay> days;
    items.reserve(static_cast<size_t>(TotalRows(data)));
    int first = 0;
    for (int d = 0; data.card && d < data.day_count; ++d) {
        for (int i = 0; i < data.days[d].count; ++i) {
            const FollowupItem &it = data.days[d].items[i];
            items.push_back({it.audio_only, it.time, it.duration, KindWords(it.kind), every_row_pinned || it.pinned, it.checked, BodyWords(it),
                             it.body != FollowupBody::kTranscript});  // "No transcript" and "Transcribing…" are never struck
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
        widgets::SetEmptyStateWords(page.empty, data.card ? empty_words : tr::kCommonNoSdCard);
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
    dialog.message = tr::kDeleteMessage;
    dialog.action = tr::kCommonDelete;
    dialog.destructive = true;  // opens on Cancel
    dialog.done = done;
    dialog.user = user;
    widgets::OpenDialog(dialog);
}

namespace {

// Everything but `entered` and `top`, which outlive a build: router::Rebuild builds a screen again that Details covers,
// and the pop back to it is a return still, to the page it showed.
void Reset(RecordingsPage &page)
{
    const bool entered = page.entered;
    const int top = page.top;
    page = RecordingsPage{};
    page.entered = entered;
    page.top = top;
}

// The screen is deleted: its own toast callback goes (only its own: the next screen may have set its callback already) and the page is reset.
void OnPageDelete(lv_event_t *e)
{
    RecordingsPage *page = static_cast<RecordingsPage *>(lv_event_get_user_data(e));
    if (lv_event_get_target_obj(e) == page->root) {
        widgets::ClearToastGone(page->toast_gone);
        if (page->tell_timer != nullptr) {
            lv_timer_delete(page->tell_timer);
        }
        page->top = widgets::TimelineTop(page->timeline);  // the root goes before what it holds, so the list still stands
        Reset(*page);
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
    if (page.tell_timer != nullptr) {  // the screen before it is deleted late, after this one is built
        lv_timer_delete(page.tell_timer);
    }
    Reset(page);
    page.rebuilt = page.entered;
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

void FocusFirstRow(const widgets::Timeline &timeline)
{
    if (lv_obj_t *first = widgets::TimelineRow(timeline, widgets::TimelineTop(timeline)); first != nullptr) {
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
    page.rebuilt = false;
    page.generation_seen = false;
    page.outcome_up = false;  // a screen that covered it took its toast away
    return true;
}

int FocusedRow(const widgets::Timeline &timeline)
{
    lv_group_t *group = lvgl_display::Group();
    const lv_obj_t *focused = group != nullptr ? lv_group_get_focused(group) : nullptr;
    // Never with nothing focused: a row that is not built is nullptr too.
    for (int i = 0; focused != nullptr && i < widgets::TimelineRows(timeline); ++i) {
        if (widgets::TimelineRow(timeline, i) == focused) {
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

namespace {

bool UntoldOutcome(const TranscribeRequest &req)
{
    return (req.phase == TranscribePhase::kSucceeded || req.phase == TranscribePhase::kFailed) && !req.told;
}

// A toast that leaves by itself stands on the list on top — an outcome's, a write's, a save's: an outcome not yet told
// waits for it, and the list's toast_gone tells it as it goes (TellAfterToast). A wait is never one: an outcome replaces it.
bool ToastStands(const RecordingsPage &page)
{
    return OnTop(page.root) && widgets::ToastTimed();
}

// What an untold outcome waits for, in a redraw and in the tell timer alike: a toast standing (above), or a save's
// wait while the save runs. As the save lands (record.cpp's LandSave) its "Recording saved" or failure comes first and
// the outcome after it goes; a save that starts a transcription tells the outcome over the wait, and its own
// "Transcribing…" after it.
bool ToastToWaitFor(const RecordingsPage &page)
{
    return ToastStands(page) || (widgets::ToastWaiting() && Record().phase == RecordPhase::kSaving);
}

// The list tells `transcribe`, the generation it is now seeing. A copy is told: marking it can drop the held outcome the
// model's view points into.
void TellNews(RecordingsPage &page, const TranscribeRequest &transcribe, void (*mark_told)())
{
    const TranscribeRequest told = transcribe;
    page.generation_seen = true;
    page.generation = told.generation;
    page.outcome_up = UntoldOutcome(told);
    TellTranscription(page.root, kFooterToastLowest, told, mark_told);
}

// Whether LVGL last read any of its input devices as pressed: a finger on the glass or a key held. The state changes
// only when that device's read timer runs.
bool AnyIndevPressed()
{
    for (lv_indev_t *in = lv_indev_get_next(nullptr); in != nullptr; in = lv_indev_get_next(in)) {
        if (lv_indev_get_state(in) == LV_INDEV_STATE_PRESSED) {
            return true;
        }
    }
    return false;
}

// The outcome TellAfterToast or TellAfterOverlay left waiting, once the press that took the toast away, or the
// overlay's pick, has done what it does: a finger is told as it lands and a key as it goes down or, for OK, comes up,
// before the screen acts on it. The page's one timer runs at LVGL's own read period, so the input is read again between
// its runs, until nothing is pressed and the unlock sound has played (its cue would cut that sound); then it goes. A
// list that press left or covered keeps the outcome untold, for its next showing (stale, or its return). A toast that
// leaves by itself tells it when it goes, and a save's wait when the save lands; any other wait it replaces.
void TellOutcomeLater(lv_timer_t *timer)
{
    RecordingsPage &page = *static_cast<RecordingsPage *>(lv_timer_get_user_data(timer));
    if (AnyIndevPressed() || lock_screen::UnlockSounding()) {
        return;
    }
    lv_timer_delete(timer);
    page.tell_timer = nullptr;
    if (page.root == nullptr || page.news == nullptr) {
        return;
    }
    const TranscribeRequest &transcribe = page.news();
    if (!UntoldOutcome(transcribe)) {
        return;
    }
    if (!OnTop(page.root)) {
        page.stale = true;
        return;
    }
    if (ToastToWaitFor(page)) {
        return;  // a timed toast tells it when it goes; a save's wait when the save lands
    }
    TellNews(page, transcribe, page.mark_told);  // the outcome replaces a wait, its own request's among them
}

// The outcome `news()` gives is told by the page's one timer, once the input is up, the unlock sound has played and the
// list is free for it.
void WaitToTell(RecordingsPage &page, const TranscribeRequest &(*news)(), void (*mark_told)())
{
    page.news = news;
    page.mark_told = mark_told;
    if (page.tell_timer == nullptr) {
        page.tell_timer = lv_timer_create(TellOutcomeLater, LV_DEF_REFR_PERIOD, &page);
    }
}

}  // namespace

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
    if (!page.rebuilt && (!page.generation_seen || transcribe.generation != page.generation)) {
        // Under an overlay, a toast shown with it would be covered in the pass: its close tells it (TellAfterOverlay).
        const bool covered = lv_screen_active() == page.root && router::OverlayOpen();
        if (UntoldOutcome(transcribe) && (page.hold_news || covered || ToastToWaitFor(page))) {
            return;  // told after the caller's toast, the overlay's close, the toast standing or the save's wait
                     // (TellAfterToast, TellAfterOverlay, LandSave); the generation stays unseen till then
        }
        TellNews(page, transcribe, mark_told);
    }
}

bool OutcomeStands(const RecordingsPage &page)
{
    return page.outcome_up && OnTop(page.root) && widgets::ToastTimed();
}

void TellAfterToast(RecordingsPage &page, const TranscribeRequest &(*news)(), void (*mark_told)())
{
    page.outcome_up = false;
    if (page.root == nullptr) {
        return;
    }
    const TranscribeRequest &transcribe = news();
    if (UntoldOutcome(transcribe)) {
        WaitToTell(page, news, mark_told);
        return;
    }
    TellWaitAgain(page.root, kFooterToastLowest, transcribe);
}

void TellAfterOverlay(RecordingsPage &page, const TranscribeRequest &(*news)(), void (*mark_told)())
{
    if (page.root != nullptr && UntoldOutcome(news())) {
        WaitToTell(page, news, mark_told);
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

std::string SheetTitle(const char *day, const char *time)
{
    char title[64];
    language::Format(title, sizeof title, tr::kFollowupsSheetTitle, {{"day", day}, {"time", time}});
    return title;
}

void OpenRecordingActions(const FollowupsData &data, int day, const FollowupItem &item, const char *const *options, void (*picked)(int index, void *user))
{
    const std::string title = SheetTitle(data.days[day].label, item.time);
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
