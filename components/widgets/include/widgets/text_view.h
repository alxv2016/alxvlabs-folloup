// A text view: `caption` text on a loose line, no box, taller than its band. OK opens it for reading, UP and DOWN or a swipe
// up or down turn a page of whole lines — the last line of one page the first of the next — and OK closes it; a scroll
// indicator shows which page it is on (DESIGN → Components → The kit; DESIGN → Layout → Paging).

#pragma once

#include <cstdint>

#include "lvgl.h"
#include "widgets/scroll_indicator.h"

namespace widgets {

// The type a view's lines are set in: `caption-loose` (the default, 26 px on a 40 px line) or `title` (30 px semibold on a 36 px line, a
// card's words read at length: the Sticky's).
enum class TextRole : uint8_t { kCaptionLoose, kTitle, kBody };

// How a view differs from the default, a full-width one of `caption-loose` with its lane in the margin.
struct TextViewSpec {
    TextRole role = TextRole::kCaptionLoose;
    int32_t width = 0;                      // the view's width; 0 is `spacing.content`
    int32_t lane_room = 0;                  // taken from the words' width while the view has more than one page: room for a lane inside it
                                            // (the Sticky's 408 px view runs its words in 392, or 380 while it has
                                            // pages)
    int32_t lane_beyond = kLaneAtScrollX;   // where the lane stands (MakeScrollIndicator's `beyond`)
    bool centre_lines = false;              // each line centred in its line box (ui::FitLineBox), as a card's words are; the default sits at the top
    bool lane_by_lines = false;             // the thumb is the view's share of the text's own lines; the default's, of whole pages
    // Room under the last whole line, inside the view and its ring, which stays blank: a screen that stands the view a set distance over what is under
    // it takes up what the whole lines leave there (Summary's 28 px). A page is still `lines` whole lines; the next page's first line never shows in
    // it, because a strip of the page's `background` covers that room — so the view must stand on `background`.
    int32_t spare_below = 0;
};

struct TextView {
    lv_obj_t *frame;  // the object the screen places: full width, the lines and their inset tall
    lv_obj_t *root;   // the band the words scroll in, inset in the frame; a focus stop; sends LV_EVENT_VALUE_CHANGED when the page changes
    lv_obj_t *label;
    ScrollIndicator indicator;
};

// A view of `lines` whole lines of `caption-loose` on a 40 px line, full width, its words `spacing.sm` inside it on every side — the
// view is `lines` × 40 + 16 px tall and a line is 26 characters wide, the band that holds the words (`root`) inside the view
// — and `rounded.lg` round its ring: the ring is 4 px focused and 6 px while it is open for reading. Its parents let the
// ring out (`LetRingOut`).
TextView MakeTextView(lv_obj_t *parent, int32_t lines, const char *text);
// The same view as `spec` says: its role, width and lane. The Sticky's words are `title` 408 wide, 13 lines, the lane 4 px inside its edge.
TextView MakeTextView(lv_obj_t *parent, int32_t lines, const char *text, const TextViewSpec &spec);
void SetTextView(const TextView &view, const char *text);  // back to the first page
// The words as they were given: compare these, never the label's text, which holds where its lines end too (wrap.h).
const char *TextViewWords(const TextView &view);
// Puts the words in another role, for words whose weight changes with what they say (Vibe check's "No transcript" in `body`, a weight under the transcript's
// `title`). The pages stay the view's own, counted on the line it was made with, so a role of another line box is for a few lines that fit the one page.
void SetTextViewRole(const TextView &view, TextRole role);
int TextViewPage(const TextView &view);   // 0-based
int TextViewPages(const TextView &view);

}  // namespace widgets
