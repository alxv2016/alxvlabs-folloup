#include "news.h"

#include "design_tokens.h"
#include "lock_screen.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "words.h"

namespace folloup {
namespace dt = design_tokens;

namespace {
// How far a focused control's ring reaches beyond its box at its widest, `focus-offset` and the ring open for reading.
constexpr int32_t kRingReach = dt::kSpacingFocusOffset + dt::kSpacingStrokeEdit;
}  // namespace

void ShowNews(lv_obj_t *screen, widgets::ToastKind kind, const char *words, int32_t lowest_top)
{
    if (lock_screen::Covers(screen)) {
        lock_screen::HoldNews(kind, words);  // the lock screen shows the clock alone: the news is told once the screen it covered is back
        return;
    }
    widgets::ShowToast(screen, kind, words, lowest_top);
    const widgets::ToastParts toast = widgets::ToastNow();
    lv_group_t *group = lvgl_display::Group();
    lv_obj_t *focused = group != nullptr ? lv_group_get_focused(group) : nullptr;
    if (toast.box == nullptr || focused == nullptr) {
        return;
    }
    lv_obj_update_layout(screen);
    lv_area_t under{}, ring{};
    lv_obj_get_coords(toast.box, &under);
    lv_obj_get_coords(focused, &ring);
    const bool overlaps = ring.x1 - kRingReach <= under.x2 && ring.x2 + kRingReach >= under.x1 && ring.y1 - kRingReach <= under.y2 &&
                          ring.y2 + kRingReach >= under.y1;
    if (overlaps) {
        router::ClearRing();
    }
}

void TellTranscription(lv_obj_t *screen, int32_t lowest_top, const TranscribeRequest &request, void (*mark_told)())
{
    const bool outcome = request.phase == TranscribePhase::kSucceeded || request.phase == TranscribePhase::kFailed;
    if (outcome && request.told) {
        return;
    }
    switch (request.phase) {
    case TranscribePhase::kIdle:
        break;
    case TranscribePhase::kStarted:
        ShowNews(screen, widgets::ToastKind::kWait, words::kTranscribing, lowest_top);
        break;
    case TranscribePhase::kSucceeded:
        ShowNews(screen, widgets::ToastKind::kDone, words::kTranscriptSaved, lowest_top);
        break;
    case TranscribePhase::kFailed: {
        // A recording saved a moment ago is kept without its words, and the news says so (`toast_and_summary_strings1.md`, table 3); any other failure is the transcription's own.
        const bool limit = request.failure == TranscribeFailure::kLimit;
        const char *failed = request.after_save ? (limit ? words::kSavedNoTranscriptLimit : words::kSavedNoTranscript) : (limit ? words::kTranscribeLimit : words::kTranscribeFailed);
        ShowNews(screen, widgets::ToastKind::kError, failed, lowest_top);
        break;
    }
    }
    if (outcome) {
        mark_told();
    }
}

void TellWaitAgain(lv_obj_t *screen, int32_t lowest_top, const TranscribeRequest &request)
{
    if (screen != nullptr && request.phase == TranscribePhase::kStarted) {
        ShowNews(screen, widgets::ToastKind::kWait, words::kTranscribing, lowest_top);
    }
}

}  // namespace folloup
