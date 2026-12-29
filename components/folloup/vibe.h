// Vibe check: the ideas still to be checked, one at a time on the Sticky's card — the day over a counter, the record line, the idea's words as a text view
// that pages, and in its foot Delete, Refresh, Follow up and, for an audio-only idea, Transcribe — over the status bar, a title and the global footer; the
// earlier firmware's Vibe check page on the kit, over the model (FOLLOUP_UI_PORT §3, §10). Its news — a deleted, followed-up or transcribed idea, and
// what went wrong — comes as the kit's Toast over the card's foot.

#pragma once

#include <memory>

#include "card.h"
#include "design_tokens.h"
#include "footer.h"
#include "lvgl.h"
#include "model.h"
#include "router/screen.h"
#include "widgets/text_view.h"

namespace folloup::vibe {

// The route's factory (`vibe-check`, no param): the screen, built when it is pushed.
std::unique_ptr<router::Screen> Make();
// Shows `data` and `status` in place — an idea on show, a write's result, the ideas read again. A transcription's news is told once for each change of
// `data.transcribe.generation`; an outcome only once in all, the model's `told` outliving the screen, so a screen built again shows it quietly. A wait shows
// whenever the screen is built while it lasts. Does nothing when the screen is not up.
void Apply(const IdeasData &data, const widgets::DeviceStatus &status);

// The model's deck changed under the screen (FOLLOUP_UI_PORT §19, Vibe check's deck), another owner's request
// started or ended (FOLLOUP_UI_PORT §10), or Wi-Fi or Gemini came or went: shown at once when the screen is on top with no overlay over it, and
// otherwise at ShowIfStale once the overlay has closed (APP_ARCHITECTURE §7).
// Under the display's lock; each returns whether it drew.
bool DeckChanged();
bool ShowIfStale();

// The screen's root, nullptr while it is not up.
lv_obj_t *Root();
// A toast's lowest top over the foot buttons: their foot, the card's inset over the footer, plus `lg`, so a toast with its foot on theirs covers them whole.
inline constexpr int32_t kToastLowest = kGlassH - design_tokens::kSpacingFooter - card::kInset + design_tokens::kSpacingLg;

// What the screen holds, for the tests; every pointer is nullptr while it is not up.
struct Parts {
    lv_obj_t *root;
    lv_obj_t *title;
    lv_obj_t *card;
    card::Header header;
    widgets::TextView words;
    lv_obj_t *reason;          // the cause under "No transcript", hidden unless Transcribe cannot work for want of Wi-Fi or Gemini
    lv_obj_t *empty;          // the empty panel: the bulb over the line that says why
    lv_obj_t *delete_button;
    lv_obj_t *refresh;
    lv_obj_t *follow_up;       // the black action, last in a transcript idea's foot
    lv_obj_t *follow_up_tonal; // the grey one an audio-only idea's foot has, before Transcribe
    lv_obj_t *transcribe;
    lv_obj_t *footer;
};
Parts PartsNow();

}  // namespace folloup::vibe
