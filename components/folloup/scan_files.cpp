#include "scan_files.h"

#include <cstdio>

#include "design_tokens.h"
#include "esp_log.h"
#include "key_rules.h"
#include "language/strings.h"
#include "lvgl_display.h"
#include "news.h"
#include "router/router.h"
#include "settings.h"
#include "widgets/toast.h"

namespace folloup::scan_files {
namespace dt = design_tokens;

namespace {

constexpr const char *kTag = "scan_files";

// The scan's task not started yet when the first second ends: asked again this soon.
constexpr uint32_t kNotStartedPollMs = 50;

struct State {
    lv_obj_t *root = nullptr;
    widgets::SectionView view{};
    lv_obj_t *button = nullptr;
    lv_timer_t *second = nullptr;  // the wait's first second
    bool shown = false;            // it has run out: "Stop" and the wait are up
    bool stopped = false;          // Stop was pressed
    bool open = false;             // Stop takes presses
    bool seen = false;             // `generation` has been looked at
    uint32_t generation = 0;
    int32_t stop_y = -1;           // Stop's top as last stood clear of the wait; -1 before
    char words[96] = {};           // the toast's words as last told
};
State s;

bool Runs(const FileScanRequest &request)
{
    return request.phase == FileScanPhase::kStarting || request.phase == FileScanPhase::kScanning;
}

// The one control the hold on input lets through: Stop, where a finger finds it, and whether its ring shows. Never
// after the outcome: the hold is over, and a call here would hold input again.
void LetStopThrough()
{
    if (!s.open || !FileScanning()) {
        return;
    }
    lv_area_t at{};
    lv_obj_update_layout(s.root);
    lv_obj_get_click_area(s.button, &at);
    const lvgl_display::HeldControl stop{at.x1, at.y1, at.x2, at.y2, lv_obj_has_state(s.button, LV_STATE_FOCUS_KEY)};
    lvgl_display::HoldInput(true, &stop);
}

// The ring comes on by the keys' first press and goes at a touch.
void OnButtonState(lv_event_t *e)
{
    if (lv_event_get_target_obj(e) == s.button) {
        LetStopThrough();
    }
}

// "Stop" is whole on the glass: it takes presses from now.
void OpenStop()
{
    if (s.root != nullptr && s.shown && !s.stopped) {
        s.open = true;
        LetStopThrough();
        ESP_LOGI(kTag, "Scan files: Stop takes presses");
    }
}

void Stop()
{
    if (!s.shown || s.stopped) {
        return;
    }
    s.stopped = true;
    s.open = false;
    lvgl_display::HoldInput(true);  // no press passes until the outcome
    StopFileScan();
}

const char *WaitWords(const FileScanRequest &request)
{
    if (request.total == 0) {
        return tr::kScanWaitUnknown;  // the total not yet known: never "0 of 0"
    }
    return language::Format(s.words, sizeof s.words, tr::kScanWait,
                            {{"done", static_cast<int>(request.read)}, {"all", static_cast<int>(request.total)}});
}

void ShowWait(const FileScanRequest &request)
{
    ShowNews(s.root, widgets::ToastKind::kWait, WaitWords(request), kFooterToastLowest);
}

// The outcome's words, into `words`, and its kind.
widgets::ToastKind Outcome(const FileScanRequest &request)
{
    const int found = request.found;
    const int unread = request.unread;
    const auto say = [found, unread](const language::Text &text) {
        language::Format(s.words, sizeof s.words, text, {{"count", found}, {"unread", unread}});
    };
    switch (request.phase) {
    case FileScanPhase::kDone:
        if (unread > 0) {
            say(found == 1 ? tr::kScanFoundOneBad : tr::kScanFoundManyBad);
        } else {
            say(found == 1 ? tr::kScanFoundOne : tr::kScanFoundMany);
        }
        return widgets::ToastKind::kDone;
    case FileScanPhase::kNone:
        say(tr::kScanNone);
        return widgets::ToastKind::kInfo;
    case FileScanPhase::kStopped:
        say(tr::kScanStopped);
        return widgets::ToastKind::kInfo;
    case FileScanPhase::kPulled:
        say(tr::kScanGone);
        break;
    case FileScanPhase::kIdle:
    case FileScanPhase::kStarting:
    case FileScanPhase::kScanning:
    case FileScanPhase::kFailed:
        say(tr::kScanFailed);
        break;
    }
    return widgets::ToastKind::kError;
}

// The news, as the Toast: the wait once the first second is over, an outcome once in all.
void Tell(const FileScanRequest &request)
{
    if (Runs(request)) {
        if (s.shown) {
            ShowWait(request);
        }
        return;
    }
    if (request.phase == FileScanPhase::kIdle || request.told) {
        return;
    }
    const widgets::ToastKind kind = Outcome(request);
    ShowNews(s.root, kind, s.words, kFooterToastLowest);
    MarkFileScanTold();
}

// The page stands Stop and its ring clear above the wait as it is drawn, moving no further; a ring the card took before
// the page moved comes back.
void StandStopClear()
{
    const widgets::ToastParts toast = widgets::ToastNow();
    if (toast.box != nullptr) {
        lv_obj_update_layout(s.root);
        lv_area_t card{};
        lv_obj_get_coords(toast.box, &card);
        widgets::StandSectionViewClear(s.view, s.button, card.y1);
    }
    if (widgets::ToastHoldsRing(s.button)) {
        router::Ring(s.button);
    }
    lv_area_t at{};
    lv_obj_update_layout(s.root);
    lv_obj_get_coords(s.button, &at);
    s.stop_y = at.y1;
}

// A redraw while "Stop" is up may move it — an access point that fails to start takes its lines away: it is stood clear
// of the wait again, and the hold is given its place anew.
void FollowStop()
{
    lv_area_t at{};
    lv_obj_update_layout(s.root);
    lv_obj_get_coords(s.button, &at);
    if (s.stop_y < 0 || at.y1 == s.stop_y) {
        return;
    }
    StandStopClear();
    LetStopThrough();
}

// The first second is over and the scan runs: one pass draws "Stop", the wait and the page's move. The focus is Stop's
// and stays there, and the view moves by nothing else.
void ShowStop()
{
    s.shown = true;
    widgets::HoldSectionView(s.view, true);
    if (lv_group_t *group = lv_obj_get_group(s.button); group != nullptr) {
        if (lv_group_get_focused(group) != s.button) {
            lv_group_focus_obj(s.button);
        }
        lv_group_focus_freeze(group, true);
    }
    settings::StorageChanged();
    StandStopClear();
    lvgl_display::AfterNextFrame(OpenStop);
}

void OnSecond(lv_timer_t *timer)
{
    const FileScanPhase phase = Settings().scan.phase;
    if (phase == FileScanPhase::kStarting) {
        lv_timer_set_period(timer, kNotStartedPollMs);
        return;
    }
    lv_timer_delete(timer);
    s.second = nullptr;
    // A scan that has ended shows its outcome alone, once it lands.
    if (phase == FileScanPhase::kScanning && ShowFileScan()) {
        ShowStop();
    }
}

void DeleteTimer()
{
    if (s.second != nullptr) {
        lv_timer_delete(s.second);
        s.second = nullptr;
    }
}

// No scan runs: the focus and the view are free again.
void End()
{
    DeleteTimer();
    if (s.shown) {
        if (lv_group_t *group = lv_obj_get_group(s.button); group != nullptr) {
            lv_group_focus_freeze(group, false);
        }
        widgets::HoldSectionView(s.view, false);
        lvgl_display::DropStalePresses();  // a press made at "Stop" must not start the next scan
    }
    s.shown = s.stopped = s.open = false;
    s.stop_y = -1;
}

}  // namespace

void Begin(lv_obj_t *root, const widgets::SectionView &view, lv_obj_t *button)
{
    Forget();
    s.root = root;
    s.view = view;
    s.button = button;
    lv_obj_add_event_cb(button, OnButtonState, LV_EVENT_STATE_CHANGED, nullptr);
}

void Forget()
{
    DeleteTimer();
    if (s.open && FileScanning()) {
        lvgl_display::HoldInput(true);
    }
    s = State{};
}

void Pressed()
{
    if (s.root == nullptr) {
        return;
    }
    const SettingsData &data = Settings();
    if (data.format.phase == FormatPhase::kStarted || data.archive.phase == ArchivePhase::kMoving) {
        return;  // nothing responds, and a press says nothing
    }
    if (Runs(data.scan)) {
        Stop();
        return;
    }
    const FileScanRefusal refusal = CheckFileScan();
    if (refusal != FileScanRefusal::kNone) {
        // Raised by the button: a second OK or tap draws nothing.
        widgets::ShowToast(s.root, widgets::ToastKind::kError,
                           refusal == FileScanRefusal::kNoCard ? tr::kScanNoCard : tr::kCommonStillTranscribing,
                           kFooterToastLowest, s.button);
        return;
    }
    if (ToastSays(tr::kScanNoCard) || ToastSays(tr::kCommonStillTranscribing)) {
        widgets::ClearToast();  // what an earlier press was told is no longer true
    }
    if (StartFileScan()) {
        lv_obj_invalidate(s.button);  // a key's press draws nothing, and the scan's task starts after a frame
        settings::StorageChanged();
    }
}

void Show(const FileScanRequest &request, bool tell)
{
    if (s.root == nullptr) {
        return;
    }
    if (!Runs(request)) {
        End();
    } else if (!s.shown && s.second == nullptr) {
        s.second = lv_timer_create(OnSecond, dt::kMotionWaitIndicatorDelayMs, nullptr);
    }
    lv_label_set_text(lv_obj_get_child(s.button, 0), s.shown ? tr::kScanStop : tr::kScanButton);
    if (tell && (!s.seen || request.generation != s.generation)) {
        s.seen = true;
        s.generation = request.generation;
        Tell(request);
    }
    if (s.shown) {
        FollowStop();
    }
}

void Enter()
{
    s.seen = false;
}

void ShowWaitAgain()
{
    if (s.root != nullptr && s.shown) {
        ShowWait(Settings().scan);
    }
}

bool OutcomeShowing()
{
    const FileScanRequest &request = Settings().scan;
    return request.phase != FileScanPhase::kIdle && !Runs(request) && ToastSays(s.words);
}

}  // namespace folloup::scan_files
