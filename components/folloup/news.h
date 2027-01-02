// The news a screen tells with the kit's Toast, held while the lock screen covers that screen (FOLLOUP_UI_PORT §10, §11, §12): one copy, so the screens cannot drift. Notes and
// To-dos also share the transcription's news below, one copy of when it shows and in what words. AfterSoundMs is the
// wait for news told with a sound still playing: Record's stop and the lock screen's unlock.

#pragma once

#include <cstddef>
#include <cstdint>

#include "design_tokens.h"
#include "footer.h"
#include "language/text.h"
#include "lvgl.h"
#include "model.h"
#include "widgets/layout.h"
#include "widgets/toast.h"

namespace folloup {

// Where a toast stands on a screen with the global footer: `lg` over the footer's tiles, which stand (footer − target) / 2 below the footer's top (the kit's Home and Summary
// place it the same way). The `lowest_top` of ShowNews for Notes and To-dos.
inline constexpr int32_t kFooterToastLowest = widgets::FooterTilesTop(kGlassH);

// Where a toast stands on a screen whose foot buttons stand `xl` over the footer's tiles (Time's Save, Wi-Fi's Scan and Connect): its foot is the buttons' foot, so the toast covers them
// whole and no strip of a button shows above it, at one line or three (DESIGN → Exceptions → A recording's news covers a screen's foot buttons; FOLLOUP_UI_PORT §16, §17).
inline constexpr int32_t kFootButtonToastLowest = kFooterToastLowest - design_tokens::kSpacingXl + design_tokens::kSpacingLg;

// What news waiting behind a sound keeps past the sound's end. The notes' sum is the sound's length from the buzzer's
// first note, which can start after the cue is asked for, and LVGL's tick steps 5 ms, so a timer due exactly at the sum
// could fire before the last note ends. 15 ms, a pass of LVGL's task, puts the news' cue after it.
inline constexpr uint32_t kSoundMarginMs = 15;

// How long after the cue of the sound `notes` play, its news is told or sounds: the notes' and rests' length and
// kSoundMarginMs. The buzzer's player plays one sound, so a cue asked for sooner cuts it (FEEDBACK §10).
template <size_t N>
constexpr uint32_t AfterSoundMs(const design_tokens::SoundNote (&notes)[N])
{
    uint32_t ms = kSoundMarginMs;
    for (const design_tokens::SoundNote &note : notes) {
        ms += note.ms;
    }
    return ms;
}

// Shows `words` as a toast of `kind` on `screen`, its foot `lg` above `lowest_top` (widgets::ShowToast, which takes the ring off a focused control the toast covers and gives
// it back). News told on the lock screen is held, and told once the screen it covered is back (lock_screen::HoldNews).
// `sound_delay_ms` and `sound` are ShowToast's, for this call alone: held news is told later with its kind's sound at once.
// Under the LVGL lock.
void ShowNews(lv_obj_t *screen, widgets::ToastKind kind, const char *words, int32_t lowest_top,
              uint32_t sound_delay_ms = 0, widgets::ToastSound sound = widgets::ToastSound::kNone);
// The same for words from the string table: held on the lock screen, what they say is kept, so they are told in the
// language shown when they are told (APP_ARCHITECTURE §13).
void ShowNews(lv_obj_t *screen, widgets::ToastKind kind, const language::Text &words, int32_t lowest_top,
              uint32_t sound_delay_ms = 0, widgets::ToastSound sound = widgets::ToastSound::kNone);

// Whether the toast standing says `words`, for a screen that keeps or clears the news it told. Under the LVGL lock.
bool ToastSays(const char *words);

// The transcription's news, once, as the Toast in the words the string table gives: a wait shows whenever the screen is built while it lasts; an outcome shows once, the first
// time any screen is built or open after it, and a screen built again after that shows nothing and sounds nothing (Vibe check's and Summary's rule, FOLLOUP_UI_PORT §9, §10).
// `mark_told` is the model's MarkNotesTold or MarkTodosTold, called when an outcome was shown.
void TellTranscription(lv_obj_t *screen, int32_t lowest_top, const TranscribeRequest &request, void (*mark_told)());
// An outcome toast that replaced the wait has gone, at a press or after its 5 s, and the transcription still runs: the wait shows again (`[R]`, as Vibe check's does). Nothing with no `screen`.
void TellWaitAgain(lv_obj_t *screen, int32_t lowest_top, const TranscribeRequest &request);

}  // namespace folloup
