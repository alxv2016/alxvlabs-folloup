#include "news.h"

#include "language/strings.h"
#include "lock_screen.h"

namespace folloup {

void ShowNews(lv_obj_t *screen, widgets::ToastKind kind, const char *words, int32_t lowest_top, uint32_t sound_delay_ms,
              widgets::ToastSound sound)
{
    if (lock_screen::Covers(screen)) {
        lock_screen::HoldNews(kind, words);  // the lock screen shows the clock alone: the news is told once the screen it covered is back
        return;
    }
    widgets::ShowToast(screen, kind, words, lowest_top, nullptr, nullptr, sound_delay_ms, sound);
}

void ShowNews(lv_obj_t *screen, widgets::ToastKind kind, const language::Text &words, int32_t lowest_top,
              uint32_t sound_delay_ms, widgets::ToastSound sound)
{
    if (lock_screen::Covers(screen)) {
        lock_screen::HoldNews(kind, words);
        return;
    }
    widgets::ShowToast(screen, kind, words, lowest_top, nullptr, nullptr, sound_delay_ms, sound);
}

bool ToastSays(const char *words)
{
    return widgets::ToastSays(words);  // the toast's own copy: its label also holds where the lines end (widgets/wrap.h)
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
        ShowNews(screen, widgets::ToastKind::kWait, tr::kCommonTranscribing, lowest_top);
        break;
    case TranscribePhase::kSucceeded:
        ShowNews(screen, widgets::ToastKind::kDone, tr::kTranscribeSaved, lowest_top);
        break;
    case TranscribePhase::kFailed: {
        // A recording saved a moment ago is kept without its words, and the news says so (`toast_and_summary_strings1.md`, table 3); any other failure is the transcription's own.
        const bool limit = request.failure == TranscribeFailure::kLimit;
        const language::Text &failed = request.after_save ? (limit ? tr::kRecordSavedLimit : tr::kRecordSavedNoTranscript) : (limit ? tr::kTranscribeLimit : tr::kTranscribeFailed);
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
        ShowNews(screen, widgets::ToastKind::kWait, tr::kCommonTranscribing, lowest_top);
    }
}

}  // namespace folloup
