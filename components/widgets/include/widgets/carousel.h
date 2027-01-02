// A carousel: onboarding, one card at a time (DESIGN → Components → The kit). One whole-width card fills the content
// column's height — white inside a `spacing.stroke.default` outline, `rounded.lg`, its title in `display` and its words
// in `body`, `spacing.card-inset` in — so nothing shifts from card to card; under it the page in words ("2 of 4",
// `caption` `text-secondary`) with the page dots `spacing.md` after them, an indicator and never a control, with Skip —
// the ghost link in `caption` — at the row's right end; in the footer Back (outline, absent on the first card) and Next
// (action, reading "Done" on the last card), 133 px wide, side by side at its right end `spacing.md` apart, Next last
// at the right edge and staying there on every card. The card is no focus stop.
//
// A screen may set the title and the words in other roles (`CarouselOptions`: Welcome's are `label` and `caption`, with `pair-md` between
// them), start on a card other than the first, and give a card an illustration (`CarouselIllustration`): one of the kit's art (art.h) standing in the
// card's room under the words, at its left or centred, with the words that name its parts drawn over it in `caption`, each at a place the screen
// gives. The illustration is decorative: no control, no stop.
//
// A turn redraws the card's words, its illustration, the indicator and the footer's Back and Next in place — one partial refresh, nothing
// animates. A swipe left or right turns one card, decided on the lift (the swipe the pages share,
// widgets/internal/swipe.h); past either end `sound.at-end` sounds and nothing is drawn. Back and Next turn by the
// buttons; Skip, and Done on the last card, call `leave`, at any depth — the root included. Holding OK does not leave: it
// records, and Skip is the way out (DESIGN → Focus and input).

#pragma once

#include "lvgl.h"
#include "ui.h"
#include "widgets/art.h"

namespace widgets {

// A word set over an illustration, in `caption`. `words` may hold line breaks. `x` is the words' left edge and `y` the middle of the whole block
// of lines, both in px from the picture's top left corner.
struct CarouselLabel {
    const char *words;
    int16_t x;
    int16_t y;
};

// A card's illustration: the picture, whether it stands centred in the card's room or at its left, and its labels.
struct CarouselIllustration {
    Illustration picture;
    bool centred;
    const CarouselLabel *labels;
    int label_count;
    int16_t drop = 0;  // px the picture and its labels stand lower than the card's inner foot, for a card whose words ran longer than the room left
};

struct CarouselCard {
    const char *title;  // up to about two lines of the title role
    const char *body;   // words in the body role
    const CarouselIllustration *illustration = nullptr;  // under the words, bottom-aligned in the card's room; nullptr for none
};

// The roles of a card's words and the gap between them, and the card the carousel opens on. The default is the kit's: `display` over `body`, `pair-lg`
// apart, the first card. `first` is set when the carousel is made, not turned to afterwards: a page dot's width follows its state only once the first
// frame is drawn, so a turn before it would leave the dots as they were.
struct CarouselOptions {
    ui::Type title = ui::Type::kDisplay;
    ui::Type body = ui::Type::kBody;
    int32_t gap = 0;  // 0: `spacing.pair-lg`
    int first = 0;
};

// What Skip and Done do: leave the screen. Runs under the lock, from the button's click.
using CarouselLeave = void (*)(void *user);

struct Carousel {
    lv_obj_t *card;     // the card, filling its column; sends nothing
    lv_obj_t *back;     // hidden on the first card
    lv_obj_t *skip;
    lv_obj_t *next;     // "Done" on the last card
    lv_obj_t *counter;  // "2 of 4": the words before the dots
};

// Builds the card and its indicator in `content` (the screen's content column) and the footer on `screen`, after
// `content`. `cards` are kept by pointer, so they outlive the screen; `count` is at least two and at most
// `kPageDotsMax`. Focus starts on Next, with no ring (the first press shows it). The stops join the screen's group in
// the order Skip, Back, Next. `content` leaves `spacing.md` above and below the indicator row (a column padded and
// spaced by `spacing.md`, as the Welcome screen's is): Skip's hit area reaches that far past the 32 px row, and a
// column with less would clip the tap.
Carousel MakeCarousel(lv_obj_t *screen, lv_obj_t *content, const CarouselCard *cards, int count, CarouselLeave leave, void *user,
                      const CarouselOptions &options = {});
// The card showing, 0-based.
int CarouselIndex(const Carousel &carousel);
// Shows card `index`, as a swipe or a button does: one redraw; focus stays on its stop, handed to Next when Back goes.
// No sound. Call it once the screen is on the glass: the page dots' widths are laid out with the first frame, and a
// state changed before it is not.
void ShowCarouselCard(const Carousel &carousel, int index);
// Card `index`'s illustration holder — the card's room wide, the picture's height, the picture and its labels inside — hidden while another card shows; nullptr when
// that card has none. For a tool or a test that reads where the pieces stand.
lv_obj_t *CarouselPicture(const Carousel &carousel, int index);
// Moves `object`, a control of card `index` alone, into the card, out of its flow: the caller places it from the words'
// left and the card's inner top. It is hidden while another card shows, and a ring on a stop inside it then goes to
// Next. A stop inside it keeps its place in the walk, which is the order it joined the group: one made before
// MakeCarousel comes before Skip. One object a card.
void AttachToCarouselCard(const Carousel &carousel, int index, lv_obj_t *object);

}  // namespace widgets
