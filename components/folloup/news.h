// The news a screen tells with the kit's Toast when the toast covers a control the focus rests on (FOLLOUP_UI_PORT §10, §11, §12): one copy, so Vibe check, Notes and To-dos cannot
// drift. Notes and To-dos also share the transcription's news below, one copy of when it shows and in what words.

#pragma once

#include <cstdint>

#include "design_tokens.h"
#include "footer.h"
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

// Shows `words` as a toast of `kind` on `screen`, its foot `lg` above `lowest_top` (widgets::ShowToast). The toast covers what is under it, and a ring left showing round
// a control it hides would peek out above it, so the ring comes off while the toast covers the focused control, which keeps the focus; the next press takes an
// outcome away and shows the ring again, and presses nothing. News told on the lock screen is held, and told once the screen it covered is back (lock_screen::HoldNews). Under the LVGL lock.
void ShowNews(lv_obj_t *screen, widgets::ToastKind kind, const char *words, int32_t lowest_top);

// The transcription's news, once, as the Toast in the words the string table gives: a wait shows whenever the screen is built while it lasts; an outcome shows once, the first
// time any screen is built or open after it, and a screen built again after that shows nothing and sounds nothing (Vibe check's and Summary's rule, FOLLOUP_UI_PORT §9, §10).
// `mark_told` is the model's MarkNotesTold or MarkTodosTold, called when an outcome was shown.
void TellTranscription(lv_obj_t *screen, int32_t lowest_top, const TranscribeRequest &request, void (*mark_told)());
// An outcome toast that replaced the wait has gone, at a press, and the transcription still runs: the wait shows again (`[R]`, as Vibe check's does). Nothing with no `screen`.
void TellWaitAgain(lv_obj_t *screen, int32_t lowest_top, const TranscribeRequest &request);

}  // namespace folloup
