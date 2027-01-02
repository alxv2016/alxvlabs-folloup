#include "widgets/carousel.h"

#include <algorithm>
#include <cstdio>

#include "design_tokens.h"
#include "internal/base.h"
#include "language/strings.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "widgets/button.h"
#include "widgets/page_dots.h"
#include "widgets/wrap.h"

namespace widgets {
namespace dt = design_tokens;

namespace {
// A footer button: 133 px, three and two gaps fill the content.
constexpr int32_t kSlot = (dt::kSpacingContent - 2 * dt::kSpacingMd) / 3;

struct State {
    const CarouselCard *cards;
    int count;
    int index;
    CarouselLeave leave;
    void *user;
    lv_obj_t *title, *body, *words, *dots;
    lv_obj_t *back, *skip, *next, *next_label;
    lv_obj_t *pictures[kPageDotsMax];  // each card's illustration holder, nullptr for a card with none
    lv_obj_t *attached[kPageDotsMax];  // each card's own control (AttachToCarouselCard), nullptr for a card with none
};

State *Of(lv_obj_t *card)
{
    return static_cast<State *>(lv_obj_get_user_data(card));
}

// Draws card `index`: its words, "n of N", the dot, Back present or not, Next or Done. The ring, if one shows, stays on
// its stop; Back going away hands it to Next.
void Show(lv_obj_t *card, int index)
{
    State *s = Of(card);
    index = std::clamp(index, 0, s->count - 1);
    s->index = index;
    SetWrappedWords(s->title, s->cards[index].title);
    SetWrappedWords(s->body, s->cards[index].body);
    char words[24];
    language::Format(words, sizeof words, tr::kCommonPageCount, {{"at", index + 1}, {"all", s->count}});
    lv_label_set_text(s->words, words);
    SetPageDot(s->dots, index);
    lv_label_set_text(s->next_label, index == s->count - 1 ? tr::kCommonDone : tr::kCommonNext);
    for (int i = 0; i < s->count; ++i) {
        if (s->attached[i] != nullptr) {
            router::SetHiddenHandingFocus(s->attached[i], i != index, s->next);
        }
        if (s->pictures[i] == nullptr) {
            continue;
        }
        if (i == index) {
            lv_obj_remove_flag(s->pictures[i], LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(s->pictures[i], LV_OBJ_FLAG_HIDDEN);
        }
    }
    router::SetHiddenHandingFocus(s->back, index == 0, s->next);
}

// A swipe turns one card, `dir` +1 for a swipe left; past an end the at-end sound says there is no card, and nothing is
// drawn.
void OnSwipe(lv_obj_t *card, int32_t dir)
{
    State *s = Of(card);
    const int index = s->index + (dir > 0 ? 1 : -1);
    if (index < 0 || index >= s->count) {
        lvgl_display::PlayCue(lvgl_display::Cue::kAtEnd);
        return;
    }
    Show(card, index);
}

void OnBack(lv_event_t *e)
{
    lv_obj_t *card = static_cast<lv_obj_t *>(lv_event_get_user_data(e));
    Show(card, Of(card)->index - 1);
}

void OnNext(lv_event_t *e)
{
    lv_obj_t *card = static_cast<lv_obj_t *>(lv_event_get_user_data(e));
    State *s = Of(card);
    if (s->index == s->count - 1) {
        if (s->leave != nullptr) {
            s->leave(s->user);
        }
        return;
    }
    Show(card, s->index + 1);
}

void OnSkip(lv_event_t *e)
{
    State *s = Of(static_cast<lv_obj_t *>(lv_event_get_user_data(e)));
    if (s->leave != nullptr) {
        s->leave(s->user);
    }
}

void OnDelete(lv_event_t *e)
{
    delete Of(lv_event_get_target_obj(e));
}

// A card's illustration: a holder as wide as the card's room and as high as the picture, bottom-aligned in the room, the picture at its left or centred, and each
// label in `caption` over it, its block centred on the label's `y`. The labels stand in the holder so none is clipped by the picture's own width.
lv_obj_t *MakePictureHolder(lv_obj_t *card, const CarouselIllustration &art)
{
    const int32_t room = dt::kSpacingContent - 2 * dt::kSpacingCardInset;
    const lv_point_t size = IllustrationSize(art.picture);
    lv_obj_t *holder = detail::Bare(card);
    lv_obj_add_flag(holder, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_size(holder, room, size.y);
    lv_obj_align(holder, LV_ALIGN_BOTTOM_LEFT, 0, art.drop);
    lv_obj_t *picture = MakeIllustration(holder, art.picture);
    const int32_t left = art.centred ? (room - size.x) / 2 : 0;
    lv_obj_set_pos(picture, left, 0);
    for (int i = 0; i < art.label_count; ++i) {
        const CarouselLabel &label = art.labels[i];
        int32_t lines = 1;
        for (const char *c = label.words; *c != '\0'; ++c) {
            lines += *c == '\n';
        }
        lv_obj_t *words = ui::NewLabel(holder, ui::Type::kCaption, label.words);
        lv_obj_set_width(words, LV_SIZE_CONTENT);
        ui::FitLineBox(words, ui::Type::kCaption);
        lv_obj_set_pos(words, left + label.x, label.y - lines * ui::LineBox(ui::Type::kCaption) / 2);
    }
    return holder;
}

// The indicator row under the card, with Skip at its end: made after the card and before the footer, so the stops run
// Skip, Back, Next.
void MakeIndicator(State *s, lv_obj_t *content)
{
    // "2 of 4" in `caption` `text-secondary`, the dots `spacing.md` after it, no hit area; Skip, the link, at the row's
    // right end. The row is `spacing.xl` high, and Skip's box, the caption's 32 px line box, fills it. Skip's hit area,
    // `spacing.target` (64) high, spans the row plus the content column's `spacing.md` above and below it (the card's
    // gap and the column's padding): `LinkReach()`, 16, on every side, so "Skip"'s 64 × 32 box taps across 96 × 64,
    // from the card's lower edge to the column's bottom edge. The row's ring reach, `LinkReach()`, lets Skip's hit area
    // and ring both out, so neither is clipped. Skip takes `rounded.md`, so its ring is a rounded rectangle and no
    // pill.
    lv_obj_t *indicator = detail::Bare(content);
    lv_obj_set_size(indicator, lv_pct(100), dt::kSpacingXl);
    lv_obj_set_flex_flow(indicator, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(indicator, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(indicator, dt::kSpacingMd, 0);
    detail::LetRingOut(indicator);
    lv_obj_add_event_cb(
        indicator, [](lv_event_t *e) { lv_event_set_ext_draw_size(e, LinkReach()); }, LV_EVENT_REFR_EXT_DRAW_SIZE,
        nullptr);
    lv_obj_refresh_ext_draw_size(indicator);
    s->words = ui::NewLabel(indicator, ui::Type::kCaption, "", true);
    lv_obj_set_width(s->words, LV_SIZE_CONTENT);
    ui::FitLineBox(s->words, ui::Type::kCaption);
    s->dots = MakePageDots(indicator, s->count, s->index);
    // Skip is the first stop: a ghost link, `caption`, flush right at the row's end (out of the row's flow, so the
    // words and the dots keep theirs).
    s->skip = MakeLink(indicator, tr::kCommonSkip);
    lv_obj_set_ignore_layout(s->skip, true);
    lv_obj_align(s->skip, LV_ALIGN_RIGHT_MID, 0, 0);
}

// The footer's Back and Next, made after Skip so the stops run Skip, Back, Next.
void MakeFooter(State *s, lv_obj_t *screen)
{
    // Back and Next at the footer's right end, `spacing.md` apart, Next last; they stand in the second and third
    // slots, so Next never moves from card to card and hiding Back leaves its place empty. Each is 133 wide, at x 173
    // and 322 on the glass (the footer's `spacing.edge` padding, then a slot and a gap each).
    lv_obj_t *footer = detail::Bare(screen);
    lv_obj_set_size(footer, lv_pct(100), dt::kSpacingFooter);
    lv_obj_set_style_pad_hor(footer, dt::kSpacingEdge, 0);
    detail::LetRingOut(footer);
    const int32_t y = (dt::kSpacingFooter - dt::kSpacingTarget) / 2;
    s->back = MakeButton(footer, tr::kCommonBack, ButtonVariant::kOutline, kSlot);
    lv_obj_set_pos(s->back, kSlot + dt::kSpacingMd, y);
    s->next = MakeButton(footer, tr::kCommonNext, ButtonVariant::kAction, kSlot);
    lv_obj_set_pos(s->next, 2 * (kSlot + dt::kSpacingMd), y);
    s->next_label = lv_obj_get_child(s->next, 0);
}
}  // namespace

// The carousel has no deck figure: BYTE-90's carousel slid its cards, and FolloUp turns one card in place. On the
// Welcome screen the card is 432 × 580 on the host render: the content column's width and the rest of its height once
// the indicator row and the footer stand under it; its words stand 20 px in from the card's edge, 17 inside the
// outline. A turn sets the title, the words, the counter, the dots, the illustration, Next's label and Back's
// visibility in one LVGL frame, so a V2.0 draws one partial. tests/host/carousel_lvgl_test.cpp drives it with a
// scripted finger and the buttons, and pins Skip's box, its tap rectangle to the pixel, the focus order, the options
// and the illustration's holder.
Carousel MakeCarousel(lv_obj_t *screen, lv_obj_t *content, const CarouselCard *cards, int count, CarouselLeave leave, void *user,
                      const CarouselOptions &options)
{
    Carousel carousel{};
    State *s = new State{};
    s->cards = cards;
    s->count = std::clamp(count, 2, kPageDotsMax);
    s->index = std::clamp(options.first, 0, s->count - 1);  // the dots are made on it, so no state changes before the first frame
    s->leave = leave;
    s->user = user;

    // The card: the column's width and the rest of its height; white on a `spacing.stroke.default` outline,
    // `rounded.lg`, its words `spacing.card-inset` in from the card's edge. It is no focus stop and takes no tap, only
    // the swipe.
    lv_obj_t *card = detail::Bare(content);
    carousel.card = card;
    lv_obj_set_width(card, lv_pct(100));
    lv_obj_set_flex_grow(card, 1);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_radius(card, dt::kRoundedLg, 0);
    lv_obj_set_style_pad_all(card, dt::kSpacingCardInset - dt::kSpacingStrokeDefault, 0);
    lv_obj_set_style_pad_row(card, options.gap > 0 ? options.gap : dt::kSpacingPairLg, 0);  // a display over its body, unless the screen's options say another gap
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(card, ui::Level(dt::kColorBackground), 0);
    detail::Outline(card, dt::kSpacingStrokeDefault);
    s->title = ui::NewLabel(card, options.title, "");
    s->body = ui::NewLabel(card, options.body, "");
    // Room to scroll: the swipe claims a drag only on an object that has somewhere to go, and puts it back at once, so
    // nothing moves.
    lv_obj_t *room = detail::Bare(card);
    lv_obj_add_flag(room, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_size(room, 2 * dt::kSpacingContent, 1);
    lv_obj_set_pos(room, 0, 0);
    for (int i = 0; i < s->count; ++i) {
        s->pictures[i] = cards[i].illustration != nullptr ? MakePictureHolder(card, *cards[i].illustration) : nullptr;
    }
    lv_obj_remove_flag(card, LV_OBJ_FLAG_SCROLL_WITH_ARROW);  // no key ever scrolls the card: its turns are the swipe's and the buttons'
    lv_obj_set_user_data(card, s);
    lv_obj_add_event_cb(card, OnDelete, LV_EVENT_DELETE, nullptr);
    detail::ClaimSwipe(card, OnSwipe, detail::SwipeAxis::kHorizontal);

    MakeIndicator(s, content);  // Skip, the first stop, is made here
    MakeFooter(s, screen);
    lv_obj_add_event_cb(s->back, OnBack, LV_EVENT_CLICKED, card);
    lv_obj_add_event_cb(s->skip, OnSkip, LV_EVENT_CLICKED, card);
    lv_obj_add_event_cb(s->next, OnNext, LV_EVENT_CLICKED, card);
    carousel.back = s->back;
    carousel.skip = s->skip;
    carousel.next = s->next;
    carousel.counter = s->words;

    Show(card, s->index);
    lv_group_focus_obj(s->next);  // opens on Next, with no ring: the first press shows it
    return carousel;
}

int CarouselIndex(const Carousel &carousel)
{
    return Of(carousel.card)->index;
}

void ShowCarouselCard(const Carousel &carousel, int index)
{
    Show(carousel.card, index);
}

lv_obj_t *CarouselPicture(const Carousel &carousel, int index)
{
    const State *s = Of(carousel.card);
    return index >= 0 && index < s->count ? s->pictures[index] : nullptr;
}

void AttachToCarouselCard(const Carousel &carousel, int index, lv_obj_t *object)
{
    State *s = Of(carousel.card);
    if (index < 0 || index >= s->count) {
        return;
    }
    lv_obj_set_parent(object, carousel.card);
    lv_obj_add_flag(object, LV_OBJ_FLAG_IGNORE_LAYOUT);
    s->attached[index] = object;
    router::SetHiddenHandingFocus(object, index != s->index, s->next);
}

}  // namespace widgets
