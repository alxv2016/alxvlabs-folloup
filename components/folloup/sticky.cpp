#include "sticky.h"

#include <cstdio>

#include "design_tokens.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/widgets.h"
#include "words.h"

namespace folloup::sticky {
namespace dt = design_tokens;

namespace {

// The card: 16 from the glass's sides and under the bar, down to 16 from its foot, `rounded.2xl`, one inset all round. Coordinates below are
// the card's own, its top-left corner the origin.
constexpr int32_t kCardX = dt::kSpacingMd;
constexpr int32_t kCardY = dt::kSpacingStatusBar + dt::kSpacingMd;
constexpr int32_t kCardW = 448;  // the glass less `md` either side
constexpr int32_t kCardH = 724;  // under the bar's `md` to `md` from the glass's foot
constexpr int32_t kInset = dt::kSpacingCardInset;
constexpr int32_t kInnerW = kCardW - 2 * kInset;       // 408
constexpr int32_t kFootY = kCardH - kInset - dt::kSpacingTarget;  // the buttons' top
constexpr int32_t kWordsLines = 13;                    // whole lines of `title` that fit between the header line and the foot
// The words' lane stands inside the view's right edge: 4 px in, 8 clear of the ring, and takes 12 px from the words beside it.
constexpr int32_t kLaneBeyond = -dt::kSpacingXs;
constexpr int32_t kLaneRoom = dt::kSpacingScrollThumb + dt::kSpacingXs;

struct Card {
    router::Overlay overlay;
    lv_obj_t *catcher;  // a touch outside the card lands here and nowhere else
    lv_obj_t *card;
    lv_obj_t *inner;
    const StickyData *data;
    int index;
    lv_obj_t *date, *counter;
    widgets::RecordLine line;
    widgets::TextView words;
    lv_obj_t *empty, *close, *previous, *next;
    bool has_words;
};
Card *s_open = nullptr;

const char *TagWords(StickyTag tag)
{
    switch (tag) {
    case StickyTag::kTodo: return "To-do";
    case StickyTag::kIdea: return "Idea";
    case StickyTag::kNote: break;
    }
    return "Note";
}

const char *WordsOf(const StickyItem &item)
{
    switch (item.words_state) {
    case StickyWords::kTranscript: return item.words;
    case StickyWords::kPending:    return words::kTranscribing;
    case StickyWords::kNone:       break;
    }
    return words::kNoTranscript;
}

// A plain container: no style, no scrolling, no touch.
lv_obj_t *Plain(lv_obj_t *parent)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_scrollable(obj, false);
    lv_obj_set_clickable(obj, false);
    return obj;
}

// The follow-up at `index`: the day, the counter, the record line and the words, in place.
void Show(Card *c, int index)
{
    const StickyData &data = *c->data;
    c->index = index;
    const StickyItem &item = StickyAt(data, index);
    lv_label_set_text(c->date, item.date);
    if (c->counter != nullptr) {
        char counter[24];
        std::snprintf(counter, sizeof counter, "%d of %d", index + 1, data.count);
        lv_label_set_text(c->counter, counter);
        lv_obj_set_x(c->counter, kInset + kInnerW - ui::TextWidth(ui::Type::kCaption, counter));
    }
    widgets::SetRecordLine(c->line, {!item.transcript_glyph, item.time, item.duration, TagWords(item.tag), true});
    widgets::SetTextView(c->words, WordsOf(item));
}

void OnClose(lv_event_t *)
{
    Close();
}

void OnPrevious(lv_event_t *)
{
    Step(-1);
}

void OnNext(lv_event_t *)
{
    Step(1);
}

void Dismiss(void *)
{
    Close();
}

// The card freed with its screen: a screen deleted while it is open takes it along, off the overlay stack first.
void OnCardDelete(lv_event_t *e)
{
    Card *c = static_cast<Card *>(lv_event_get_user_data(e));
    if (s_open == c) {
        s_open = nullptr;
        router::CloseOverlay(&c->overlay);
    }
    delete c;
}

// A touch outside the card is eaten: the tick the input task sounds, and nothing else.
void MakeCatcher(Card *c, lv_obj_t *screen)
{
    c->catcher = lv_obj_create(screen);
    lv_obj_remove_style_all(c->catcher);
    lv_obj_add_flag(c->catcher, LV_OBJ_FLAG_FLOATING);
    lv_obj_add_flag(c->catcher, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(c->catcher, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_set_scrollable(c->catcher, false);
    lv_obj_set_size(c->catcher, lv_pct(100), lv_pct(100));
    lv_obj_set_pos(c->catcher, 0, 0);
}

// The floating surface: white, its edge the light dither at 2 px, `rounded.2xl`, standing off the page by elevation 3's offset; and inside its edge
// a container every part is placed in from the card's own corner, which the border puts `hairline` outside the content's.
void MakeCard(Card *c, lv_obj_t *screen)
{
    c->card = lv_obj_create(screen);
    lv_obj_remove_style_all(c->card);
    lv_obj_add_flag(c->card, LV_OBJ_FLAG_FLOATING);
    lv_obj_add_flag(c->card, LV_OBJ_FLAG_CLICKABLE);  // the card's own white is not "outside" it
    lv_obj_remove_flag(c->card, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_set_scrollable(c->card, false);
    lv_obj_set_pos(c->card, kCardX, kCardY);
    lv_obj_set_size(c->card, kCardW, kCardH);
    lv_obj_set_style_radius(c->card, dt::kRounded2xl, 0);
    lv_obj_set_style_bg_color(c->card, ui::Level(dt::kColorBackground), 0);
    lv_obj_set_style_bg_opa(c->card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(c->card, dt::kSpacingStrokeHairline, 0);
    lv_obj_set_style_border_color(c->card, ui::Fill(dt::kColorBand), 0);
    lv_obj_set_style_border_opa(c->card, LV_OPA_COVER, 0);
    lv_obj_add_flag(c->card, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    ui::AddOffset(c->card, ui::Elevation::kFloating, ui::OffsetSide::kBottomRight);
    lv_obj_add_event_cb(c->card, OnCardDelete, LV_EVENT_DELETE, c);
    c->inner = Plain(c->card);
    lv_obj_set_pos(c->inner, -dt::kSpacingStrokeHairline, -dt::kSpacingStrokeHairline);
    lv_obj_set_size(c->inner, kCardW, kCardH);
}

// The day at the left and, from two follow-ups, the counter at the right, on one line; the record line `step-gap` under it, then the words
// `step-gap` under that, as many whole lines as the foot leaves. With no follow-up, the empty page.
void MakeHeader(Card *c)
{
    const StickyData &data = *c->data;
    if (data.count <= 0) {
        c->empty = widgets::MakeEmptyState(c->inner, kInnerW, kFootY - kInset - kInset, widgets::Glyph::kPinEmpty,
                                           data.no_card ? words::kNoCard : words::kNoFollowups);
        lv_obj_set_pos(c->empty, kInset, kInset);
        return;
    }
    c->date = ui::NewLine(c->inner, ui::Type::kCaptionStrong, "");
    lv_obj_set_pos(c->date, kInset, kInset);
    if (data.count > 1) {
        c->counter = ui::NewLine(c->inner, ui::Type::kCaption, "");
        lv_obj_set_pos(c->counter, kInset, kInset);
    }
    const int32_t line_y = kInset + ui::LineBox(ui::Type::kCaptionStrong) + dt::kSpacingStepGap;
    c->line = widgets::MakeRecordLine(c->inner, kInnerW, widgets::RecordLineLook::kCard);
    lv_obj_set_pos(c->line.root, kInset, line_y);
    widgets::TextViewSpec spec{};
    spec.role = widgets::TextRole::kTitle;
    spec.width = kInnerW;
    spec.lane_room = kLaneRoom;
    spec.lane_beyond = kLaneBeyond;
    spec.centre_lines = true;
    spec.lane_by_lines = true;
    c->words = widgets::MakeTextView(c->inner, kWordsLines, "", spec);
    lv_obj_set_pos(c->words.frame, kInset, line_y + dt::kSpacingXl + dt::kSpacingStepGap);
    c->has_words = true;
}

// The foot: Close at the left; Previous and Next at the right, `step-gap` apart, from two follow-ups.
void MakeFoot(Card *c)
{
    c->close = widgets::MakeIconButton(c->inner, widgets::IconAction::kClose, widgets::ButtonVariant::kTonal, "Close");
    lv_obj_set_pos(c->close, kInset, kFootY);
    lv_obj_add_event_cb(c->close, OnClose, LV_EVENT_CLICKED, nullptr);
    if (c->data->count > 1) {
        const int32_t next_x = kInset + kInnerW - dt::kSpacingTarget;
        c->previous = widgets::MakeIconButton(c->inner, widgets::IconAction::kPrev, widgets::ButtonVariant::kTonal, "Previous");
        lv_obj_set_pos(c->previous, next_x - dt::kSpacingStepGap - dt::kSpacingTarget, kFootY);
        lv_obj_add_event_cb(c->previous, OnPrevious, LV_EVENT_CLICKED, nullptr);
        c->next = widgets::MakeIconButton(c->inner, widgets::IconAction::kNext, widgets::ButtonVariant::kAction, "Next");
        lv_obj_set_pos(c->next, next_x, kFootY);
        lv_obj_add_event_cb(c->next, OnNext, LV_EVENT_CLICKED, nullptr);
    }
}

}  // namespace

void Open()
{
    Open(Sticky());
}

void Open(const StickyData &data)
{
    if (s_open != nullptr) {
        return;
    }
    Card *c = new Card{};
    c->data = &data;
    c->index = data.count > 0 ? 0 : -1;
    // On the overlay stack before a control is made: its controls join the card's own group, and nothing behind it is reachable by the buttons.
    c->overlay.dismiss = Dismiss;
    c->overlay.user = c;
    if (router::OpenOverlay(&c->overlay) == nullptr) {
        delete c;
        return;
    }
    s_open = c;
    lv_obj_t *screen = lv_screen_active();
    MakeCatcher(c, screen);
    MakeCard(c, screen);
    MakeHeader(c);
    MakeFoot(c);
    if (data.count > 0) {
        Show(c, 0);
    }
    // Focus opens on the words, or on Close when there are none; ringed when the buttons opened it.
    router::Focus(c->has_words ? c->words.root : c->close);
}

void Close()
{
    Card *c = s_open;
    if (c == nullptr) {
        return;
    }
    s_open = nullptr;
    lv_obj_t *catcher = c->catcher;
    lv_obj_t *card = c->card;  // its delete event frees `c`
    router::CloseOverlay(&c->overlay);
    lv_obj_delete(card);
    lv_obj_delete(catcher);
}

bool IsOpen()
{
    return s_open != nullptr;
}

void Step(int dir)
{
    Card *c = s_open;
    if (c == nullptr || c->data->count < 2) {
        return;
    }
    const int count = c->data->count;
    Show(c, ((c->index + dir) % count + count) % count);
}

int Index()
{
    return s_open != nullptr ? s_open->index : -1;
}

Parts PartsOpen()
{
    Parts parts{};
    if (const Card *c = s_open; c != nullptr) {
        parts.card = c->card;
        parts.date = c->date;
        parts.counter = c->counter;
        parts.line = c->line;
        parts.words = c->words;
        parts.empty = c->empty;
        parts.close = c->close;
        parts.previous = c->previous;
        parts.next = c->next;
    }
    return parts;
}

}  // namespace folloup::sticky
