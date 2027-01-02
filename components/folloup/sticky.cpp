#include "sticky.h"

#include "card.h"
#include "design_tokens.h"
#include "language/strings.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/widgets.h"

namespace folloup::sticky {
namespace dt = design_tokens;

namespace {

// The card: 16 from the glass's sides and under the bar, down to 16 from its foot, `rounded.2xl`, one inset all round (card.h). Coordinates below are
// the card's own, its top-left corner the origin.
constexpr int32_t kCardX = widgets::ColumnX(widgets::SideMargin::kPort);
constexpr int32_t kCardY = widgets::TitleY(widgets::TitleSpot::kPort);  // `md` under the bar, as a port screen's title stands
constexpr int32_t kCardH = 724;  // under the bar's `md` to `md` from the glass's foot
constexpr int32_t kInset = card::kInset;
constexpr int32_t kInnerW = card::kInnerW;                // 408
constexpr int32_t kFootY = card::FootY(kCardH);           // the buttons' top
constexpr int32_t kWordsLines = 13;                       // whole lines of `title` that fit between the header line and the foot

struct Card {
    router::Overlay overlay;
    lv_obj_t *catcher;  // a touch outside the card lands here and nowhere else
    lv_obj_t *card;
    lv_obj_t *inner;
    const StickyData *data;
    int index;
    card::Header header;
    widgets::TextView words;
    lv_obj_t *empty, *close, *previous, *next;
    bool has_words;
};
Card *s_open = nullptr;

const char *TagWords(StickyTag tag)
{
    switch (tag) {
    case StickyTag::kTodo: return tr::kKindTodo;
    case StickyTag::kIdea: return tr::kKindIdea;
    case StickyTag::kNote: break;
    }
    return tr::kKindNote;
}

// The words of the follow-up at `index`: its transcript whole from the card, the list's when the card cannot give it.
const char *WordsOf(const StickyItem &item, int index)
{
    switch (item.words_state) {
    case StickyWords::kTranscript: {
        const char *whole = StickyTranscript(index);
        return whole != nullptr ? whole : item.words;
    }
    case StickyWords::kPending:    return tr::kCommonTranscribing;
    case StickyWords::kNone:       break;
    }
    return tr::kCommonNoTranscript;
}

// The follow-up at `index`: the day, the counter, the record line and the words, in place.
void Show(Card *c, int index)
{
    const StickyData &data = *c->data;
    c->index = index;
    const StickyItem &item = StickyAt(data, index);
    lv_label_set_text(c->header.date, item.date);
    if (c->header.counter != nullptr) {
        char counter[24];
        language::Format(counter, sizeof counter, tr::kCommonPageCount, {{"at", index + 1}, {"all", data.count}});
        card::SetCounter(c->header, counter);
    }
    widgets::SetRecordLine(c->header.line,
                           {.audio_only = !item.transcript_glyph, .time = item.time, .duration = item.duration, .tag = TagWords(item.tag), .pinned = true});
    widgets::SetTextView(c->words, WordsOf(item, index));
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
    lv_obj_set_size(c->catcher, lv_pct(100), lv_pct(100));  // floating, so at the screen's corner with no position set
}

// The floating surface: the shared card, standing off the page by elevation 3's offset, and a touch on it is not "outside" it.
void MakeCard(Card *c, lv_obj_t *screen)
{
    const card::Surface surface = card::MakeSurface(screen, kCardX, kCardY, kCardH);
    c->card = surface.card;
    c->inner = surface.inner;
    lv_obj_add_flag(c->card, LV_OBJ_FLAG_FLOATING);
    lv_obj_add_flag(c->card, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(c->card, LV_OBJ_FLAG_GESTURE_BUBBLE);
    ui::AddOffset(c->card, ui::Elevation::kFloating, ui::OffsetSide::kBottomRight);
    lv_obj_add_event_cb(c->card, OnCardDelete, LV_EVENT_DELETE, c);
}

// The day at the left and, from two follow-ups, the counter at the right, on one line; the record line `step-gap` under it, then the words
// `step-gap` under that, as many whole lines as the foot leaves. With no follow-up, the empty page.
void MakeHeader(Card *c)
{
    const StickyData &data = *c->data;
    if (data.count <= 0) {
        c->empty = widgets::MakeEmptyState(c->inner, kInnerW, kFootY - kInset - kInset, widgets::Glyph::kPinEmpty,
                                           data.no_card ? tr::kCommonNoSdCard : tr::kFollowupsEmpty);
        lv_obj_set_pos(c->empty, kInset, kInset);
        return;
    }
    c->header = card::MakeHeader(c->inner, data.count > 1);
    c->words = card::MakeWords(c->inner, c->header, kWordsLines, 0);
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
    // Checked before Sticky() is read: the live model builds it anew at each read, into the data a card that is up
    // still points at, so this guard is what keeps that card's words (FOLLOUP_UI_PORT §19, the Sticky's follow-ups).
    if (s_open != nullptr) {
        return;
    }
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
        parts.date = c->header.date;
        parts.counter = c->header.counter;
        parts.line = c->header.line;
        parts.words = c->words;
        parts.empty = c->empty;
        parts.close = c->close;
        parts.previous = c->previous;
        parts.next = c->next;
    }
    return parts;
}

}  // namespace folloup::sticky
