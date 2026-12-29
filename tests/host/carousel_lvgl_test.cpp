// Host test of the carousel on LVGL's real objects, groups and input, on the computer with no board: one card at a
// time, "n of N" and the dot beside it, Back absent on the first card and Next reading "Done" on the last, a swipe left
// or right turning one card on the lift and the at-end sound past either end, the ring staying on its stop through a
// turn and handed to Next when Back goes, Skip the link on the indicator's row with its 96 x 64 tap rectangle, the
// order Skip, Back, Next, and Skip and Done leaving (DESIGN → Components → The kit, Carousel).
// run.sh builds LVGL's sources from managed_components (a firmware build fetches them) into build/host/lvgl, once, and the
// sources named below, against stand-ins for the ESP-IDF headers (tests/host/stubs).
// host-sources: components/ui/ui.cpp components/ui/line_box.cpp components/ui/keyline.cpp components/ui/fonts/bitcount/*.c components/widgets/marks/*.c components/widgets/src/*.cpp components/widgets/src/internal/*.cpp components/router/router.cpp components/router/overlays.cpp components/router/focus.cpp components/router/touch.cpp components/router/routes.cpp components/router/screen.cpp components/router/status.cpp
// Build and run: bash tests/host/run.sh

#include <cstdio>
#include <string>

#include "design_tokens.h"
#include "lvgl.h"
#include "src/core/lv_obj_draw_private.h"  // lv_obj_get_ext_draw_size: how far the row lets its children draw
#include "lvgl_display.h"
#include "ui.h"
#include "widgets/widgets.h"

namespace dt = design_tokens;

namespace {
// What the tokens give; the literals the draft names are these (DESIGN → Components → The kit, Carousel).
constexpr int kSlot = (dt::kSpacingContent - 2 * dt::kSpacingMd) / 3;           // 133, a footer button
constexpr int kCaptionLine = dt::kTypographyCaption.line_px;                     // 32, Skip's box height
constexpr int kReach = (dt::kSpacingTarget - kCaptionLine) / 2;                  // 16, Skip's hit area past its box
constexpr int kOver = (dt::kSpacingXl - kCaptionLine) / 2;                       // 0, the box fills its 32 px row
// Golden: "Skip" in `caption` is 64 px wide, four characters of 16 px; a font change moves it, and the draft with it.
constexpr int kSkipWords = 64;
constexpr int kHitWidth = kSkipWords + 2 * kReach;                               // 96
}  // namespace

// What the widgets take from lvgl_display, which is not linked: the focus group, and the few calls the keyboard and the
// sheet make.
namespace {
lv_group_t *s_group = nullptr;
}  // namespace
namespace lvgl_display {
lv_group_t *Group() { return s_group; }
void ClearGroup()
{
    lv_group_set_editing(s_group, false);
    lv_group_remove_all_objs(s_group);
}
// The router binds a screen's or an overlay's group here: the buttons and LVGL's default group follow it, as on the
// board.
void SetGroup(lv_group_t *group)
{
    if (group == nullptr) {
        return;
    }
    s_group = group;
    for (lv_indev_t *indev = lv_indev_get_next(nullptr); indev != nullptr; indev = lv_indev_get_next(indev)) {
        lv_indev_set_group(indev, group);  // a keypad's only: LVGL ignores it for a pointer
    }
    lv_group_set_default(group);
}
// The router's read hooks, kept so a test can run a key read through the focus rules as LVGL's read would.
void (*s_key_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
void (*s_touch_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
void SetKeyReadHook(void (*hook)(lv_indev_t *, lv_indev_data_t *)) { s_key_hook = hook; }
void SetTouchReadHook(void (*hook)(lv_indev_t *, lv_indev_data_t *)) { s_touch_hook = hook; }
void SetPartialCounting(PartialCounting) {}
void NoteTyping() {}
void RequestFull() {}
// The at-end cue a widget asks for, counted: a step into the end of a list that stops asks it, a wrap never.
int s_at_ends = 0;
void PlayCue(Cue cue) { s_at_ends += cue == Cue::kAtEnd; }
}  // namespace lvgl_display

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}

constexpr uint32_t kReadMs = 33;
int s_x, s_y;
bool s_down;

void Flush(lv_display_t *display, const lv_area_t *, uint8_t *)
{
    lv_display_flush_ready(display);
}

void ReadPointer(lv_indev_t *, lv_indev_data_t *data)
{
    data->point.x = s_x;
    data->point.y = s_y;
    data->state = s_down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

void Tick()
{
    lv_tick_inc(kReadMs);
    lv_timer_handler();
}

constexpr widgets::CarouselCard kCards[] = {
    {"Say it, and it is kept", "Hold the AI button and speak."},
    {"What matters stays in view", "The follow-ups you pin stay on the glass."},
    {"Everything is on the card", "Your notes are kept on the MicroSD card."},
    {"Ready when you are", "Press Done."},
};

int s_leaves;
void OnLeave(void *) { ++s_leaves; }

lv_obj_t *s_screen = nullptr;
widgets::Carousel s_carousel;

void NewScreen(const widgets::CarouselOptions &options = {}, const widgets::CarouselCard *cards = kCards, int count = 4)
{
    if (s_screen != nullptr) {
        lvgl_display::ClearGroup();
        lv_obj_t *blank = lv_obj_create(nullptr);
        lv_screen_load(blank);
        lv_obj_delete(s_screen);
    }
    s_screen = ui::NewScreen();
    lv_screen_load(s_screen);
    lv_obj_t *content = lv_obj_create(s_screen);
    lv_obj_remove_style_all(content);
    lv_obj_set_width(content, lv_pct(100));
    lv_obj_set_flex_grow(content, 1);
    lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_hor(content, dt::kSpacingEdge, 0);
    lv_obj_set_style_pad_ver(content, dt::kSpacingMd, 0);
    lv_obj_set_style_pad_row(content, dt::kSpacingMd, 0);
    lv_obj_set_scrollable(content, false);
    ui::LetRingOut(content);
    s_carousel = widgets::MakeCarousel(s_screen, content, cards, count, OnLeave, nullptr, options);
    lv_obj_update_layout(s_screen);
    s_leaves = 0;
    lvgl_display::s_at_ends = 0;
    s_down = false;
    Tick();
}

std::string Words(lv_obj_t *obj)
{
    return lv_label_get_text(obj);
}

// The label of a button.
std::string Label(lv_obj_t *button)
{
    return lv_label_get_text(lv_obj_get_child(button, 0));
}

lv_obj_t *Title() { return lv_obj_get_child(s_carousel.card, 0); }

// The indicator: the words, and the dot that is the pill.
std::string Indicator()
{
    lv_obj_t *card = s_carousel.card;
    lv_obj_t *indicator = lv_obj_get_child(lv_obj_get_parent(card), lv_obj_get_index(card) + 1);
    return Words(lv_obj_get_child(indicator, 0));
}
int PillAt()
{
    lv_obj_t *card = s_carousel.card;
    lv_obj_t *dots = lv_obj_get_child(lv_obj_get_child(lv_obj_get_parent(card), lv_obj_get_index(card) + 1), 1);
    for (uint32_t i = 0; i < lv_obj_get_child_count(dots); ++i) {
        if (lv_obj_has_state(lv_obj_get_child(dots, static_cast<int32_t>(i)), LV_STATE_CHECKED)) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

// The dots' widths as laid out: the current page is a pill `spacing.page-pill` wide, every other a dot
// `spacing.page-dot`.
std::string DotWidths()
{
    lv_obj_t *card = s_carousel.card;
    lv_obj_t *dots = lv_obj_get_child(lv_obj_get_child(lv_obj_get_parent(card), lv_obj_get_index(card) + 1), 1);
    lv_obj_update_layout(dots);
    std::string out;
    for (uint32_t i = 0; i < lv_obj_get_child_count(dots); ++i) {
        out += std::to_string(lv_obj_get_width(lv_obj_get_child(dots, static_cast<int32_t>(i)))) + (i + 1 < lv_obj_get_child_count(dots) ? "," : "");
    }
    return out;
}

bool Shown(lv_obj_t *obj) { return !lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN); }

void Click(lv_obj_t *button)
{
    lv_obj_update_layout(s_screen);
    lv_area_t a;
    lv_obj_get_coords(button, &a);
    s_x = (a.x1 + a.x2) / 2;
    s_y = (a.y1 + a.y2) / 2;
    s_down = true;
    Tick();
    s_down = false;
    Tick();
    Tick();
}

// The finger from `from_x` to `to_x` across the card, and lifted.
void Swipe(int from_x, int to_x, int each)
{
    lv_area_t a;
    lv_obj_get_coords(s_carousel.card, &a);
    s_y = (a.y1 + a.y2) / 2;
    s_x = from_x;
    s_down = true;
    Tick();
    const int step = to_x < from_x ? -each : each;
    for (int x = from_x + step; step < 0 ? x >= to_x : x <= to_x; x += step) {
        s_x = x;
        Tick();
    }
    s_down = false;
    for (int i = 0; i < 6; ++i) {
        Tick();
    }
}

void TestFace()
{
    NewScreen();
    lv_area_t a;
    lv_obj_get_coords(s_carousel.card, &a);
    Check(lv_area_get_width(&a) == dt::kSpacingContent, "the card is the content's width");
    lv_area_t foot;
    lv_obj_get_coords(s_carousel.next, &foot);
    Check(a.y2 < foot.y1 - dt::kSpacingMd, "the card fills the column down to the indicator, above the footer");
    Check(a.y2 - a.y1 + 1 > 500, "and is tall: it fills the height, not its words'");
    Check(Words(Title()) == "Say it, and it is kept", "card 1's title");
    Check(Indicator() == "1 of 4" && PillAt() == 0, "the indicator says 1 of 4 and the first dot is the pill");
    Check(!Shown(s_carousel.back), "card 1 has no Back");
    Check(Label(s_carousel.skip) == "Skip" && Label(s_carousel.next) == "Next", "Skip and Next");
    lv_area_t skip, indicator, card, back;
    lv_obj_get_coords(s_carousel.skip, &skip);
    lv_obj_get_coords(lv_obj_get_parent(s_carousel.skip), &indicator);
    lv_obj_get_coords(s_carousel.card, &card);
    lv_obj_t *row = lv_obj_get_child(lv_obj_get_parent(s_carousel.card), lv_obj_get_index(s_carousel.card) + 1);
    Check(lv_obj_get_parent(s_carousel.skip) == row,
          "Skip stands on the indicator's row, not in the footer");
    Check(lv_area_get_height(&indicator) == dt::kSpacingXl, "the row is spacing.xl high");
    Check(skip.x2 == card.x2 && lv_area_get_width(&skip) == kSkipWords &&
              lv_area_get_height(&skip) == kCaptionLine,
          "Skip is the words' own box, the caption's line high, flush right at the card's edge");
    Check(skip.y1 - indicator.y1 == kOver && indicator.y2 - skip.y2 == kOver,
          "centred in the row, (xl - the line) / 2 over and under");
    Check(lv_obj_get_ext_draw_size(row) >= widgets::LinkReach() && widgets::LinkReach() == kReach,
          "the row lets the ring out as far as the link's hit area reaches: 20");
    lv_obj_t *skip_obj = s_carousel.skip;
    Check(lv_obj_get_style_text_font(skip_obj, LV_PART_MAIN) == ui::Font(ui::Type::kCaption),
          "in caption, the indicator's size");
    Check(lv_obj_get_style_radius(skip_obj, LV_PART_MAIN) == dt::kRoundedMd,
          "its box takes rounded.md, so its ring is no pill");
    Check(lv_obj_get_style_bg_opa(skip_obj, LV_PART_MAIN) == LV_OPA_TRANSP &&
              lv_obj_get_style_border_width(skip_obj, LV_PART_MAIN) == 0 &&
              lv_obj_get_style_pad_left(skip_obj, LV_PART_MAIN) == 0,
          "a link: no fill, no edge, no padding");
    lv_obj_get_coords(s_carousel.next, &back);
    lv_area_t next = back;
    Check(next.x1 == dt::kSpacingEdge + 2 * (kSlot + dt::kSpacingMd) && lv_area_get_width(&next) == kSlot,
          "Next in the third slot, a third of the content wide");
    lv_area_t foot_back;
    widgets::ShowCarouselCard(s_carousel, 1);
    lv_obj_update_layout(s_screen);
    lv_obj_get_coords(s_carousel.back, &foot_back);
    Check(foot_back.x1 == dt::kSpacingEdge + kSlot + dt::kSpacingMd && lv_area_get_width(&foot_back) == kSlot,
          "Back in the second slot, as wide");
    Check(next.x1 - foot_back.x2 - 1 == dt::kSpacingMd, "Back and Next spacing.md apart, Next last");
    lv_area_t next2;
    lv_obj_get_coords(s_carousel.next, &next2);
    Check(next2.x1 == next.x1 && next2.y1 == next.y1, "Next stays where it stands when Back appears");
    widgets::ShowCarouselCard(s_carousel, 0);
    Check(lv_group_get_focused(lvgl_display::Group()) == s_carousel.next, "focus opens on Next");
    Check(!lv_obj_has_state(s_carousel.next, LV_STATE_FOCUS_KEY), "with no ring");
}

// Whether a tap at (x, y) lands on Skip, by LVGL's own hit test and the pointer.
bool TapSkips(int x, int y)
{
    const int before = s_leaves;
    s_x = x;
    s_y = y;
    s_down = true;
    Tick();
    s_down = false;
    Tick();
    Tick();
    return s_leaves > before;
}

// Skip's tap rectangle: its box padded the link's reach on every side, 96 wide and spacing.target high; one pixel
// outside it, nothing.
void TestSkipHit()
{
    NewScreen();
    lv_area_t skip;
    lv_obj_get_coords(s_carousel.skip, &skip);
    const int x1 = skip.x1 - kReach, x2 = skip.x2 + kReach, y1 = skip.y1 - kReach, y2 = skip.y2 + kReach;
    Check(x2 - x1 + 1 == kHitWidth && y2 - y1 + 1 == dt::kSpacingTarget,
          "the tap rectangle is 96 wide and spacing.target high");
    Check(TapSkips((skip.x1 + skip.x2) / 2, (skip.y1 + skip.y2) / 2), "a tap on the word leaves");
    Check(TapSkips(x1, y1) && TapSkips(x2, y1) && TapSkips(x1, y2) && TapSkips(x2, y2),
          "a tap at each corner of the rectangle leaves");
    const int32_t mx = (x1 + x2) / 2, my = (y1 + y2) / 2;
    Check(TapSkips(x1, my) && TapSkips(x2, my) && TapSkips(mx, y1) && TapSkips(mx, y2),
          "and at the middle of each side");
    Check(!TapSkips(x1 - 1, (y1 + y2) / 2), "one pixel left of it nothing");
    Check(!TapSkips(x2 + 1, (y1 + y2) / 2), "one pixel right of it nothing");
    Check(!TapSkips((x1 + x2) / 2, y1 - 1), "one pixel above it nothing");
    Check(!TapSkips((x1 + x2) / 2, y2 + 1), "one pixel below it nothing");
    lv_area_t card;
    lv_obj_get_coords(s_carousel.card, &card);
    Check(y1 == card.y2 + 1, "the rectangle starts where the card ends, so it covers no card");
    lv_area_t words;
    lv_obj_get_coords(lv_obj_get_child(lv_obj_get_parent(s_carousel.skip), 0), &words);
    Check(!TapSkips(words.x1 + kReach, (words.y1 + words.y2) / 2),
          "the words' and the dots' places are no part of Skip");
    Check(s_leaves == 1 + 4 + 4, "and only the nine taps inside it left");
}

// A disabled link: the light dither with no edge, and no stop on the walk.
void TestDisabledLink()
{
    NewScreen();
    lv_group_t *group = lvgl_display::Group();
    lv_obj_add_state(s_carousel.skip, LV_STATE_DISABLED);
    Check(lv_obj_get_style_bg_opa(s_carousel.skip, LV_PART_MAIN) == LV_OPA_COVER &&
              lv_color_eq(lv_obj_get_style_bg_color(s_carousel.skip, LV_PART_MAIN), ui::Fill(dt::kColorBand)),
          "a disabled link draws the light dither");
    Check(lv_obj_get_style_border_opa(s_carousel.skip, LV_PART_MAIN) == LV_OPA_TRANSP, "with no edge");
    lv_group_focus_obj(s_carousel.next);
    lv_group_focus_next(group);
    Check(lv_group_get_focused(group) != s_carousel.skip, "the walk skips a disabled link");
    lv_obj_remove_state(s_carousel.skip, LV_STATE_DISABLED);
}

// The walk is Skip, Back, Next (Done): the row above the footer, then the pair left to right, the primary last.
void TestFocusOrder()
{
    NewScreen();
    lv_group_t *group = lvgl_display::Group();
    lv_group_focus_obj(s_carousel.skip);
    lv_group_focus_next(group);
    Check(lv_group_get_focused(group) == s_carousel.next, "card 1: Skip, then Next (Back is absent)");
    widgets::ShowCarouselCard(s_carousel, 1);
    lv_group_focus_obj(s_carousel.skip);
    lv_group_focus_next(group);
    Check(lv_group_get_focused(group) == s_carousel.back, "card 2: Skip, then Back");
    lv_group_focus_next(group);
    Check(lv_group_get_focused(group) == s_carousel.next, "then Next");
    lv_group_focus_next(group);
    Check(lv_group_get_focused(group) == s_carousel.skip, "then it wraps to Skip");
    widgets::ShowCarouselCard(s_carousel, 3);
    Check(Label(s_carousel.next) == "Done" && Shown(s_carousel.skip), "card 4: Done, and Skip kept");
    lv_group_focus_obj(s_carousel.skip);
    lv_group_focus_next(group);
    lv_group_focus_next(group);
    Check(lv_group_get_focused(group) == s_carousel.next, "card 4: Skip, Back, Done");
}

void TestButtons()
{
    NewScreen();
    Click(s_carousel.next);
    Check(widgets::CarouselIndex(s_carousel) == 1 && Words(Title()) == "What matters stays in view", "Next turns to card 2");
    Check(Indicator() == "2 of 4" && PillAt() == 1, "2 of 4, the second dot");
    Check(DotWidths() == "8,28,8,8", "and the second dot is the pill: " + DotWidths());
    Check(Shown(s_carousel.back), "card 2 has Back");
    Click(s_carousel.next);
    Click(s_carousel.next);
    Check(widgets::CarouselIndex(s_carousel) == 3 && Label(s_carousel.next) == "Done", "the last card's Next reads Done");
    Check(s_leaves == 0, "nothing has left yet");
    Click(s_carousel.back);
    Check(widgets::CarouselIndex(s_carousel) == 2 && Label(s_carousel.next) == "Next", "Back turns back, and Next reads Next again");
    Click(s_carousel.next);
    Click(s_carousel.next);
    Check(s_leaves == 1, "Done leaves");
    Click(s_carousel.skip);
    Check(s_leaves == 2, "Skip leaves, from any card");
}

void TestSwipe()
{
    NewScreen();
    Swipe(400, 300, 4);
    Check(widgets::CarouselIndex(s_carousel) == 1, "a swipe left turns to the next card");
    Swipe(400, 300, 4);
    Swipe(400, 250, 4);
    Check(widgets::CarouselIndex(s_carousel) == 3, "each swipe turns one card, however far");
    Check(lvgl_display::s_at_ends == 0, "no at-end sound while a card turns");
    Swipe(400, 300, 4);
    Check(widgets::CarouselIndex(s_carousel) == 3 && lvgl_display::s_at_ends == 1, "a swipe left on the last card turns nothing and sounds at-end");
    Swipe(100, 200, 4);
    Check(widgets::CarouselIndex(s_carousel) == 2, "a swipe right turns back one card");
    Swipe(100, 200, 4);
    Swipe(100, 200, 4);
    Check(widgets::CarouselIndex(s_carousel) == 0 && !Shown(s_carousel.back), "back to card 1, where Back is gone");
    Swipe(100, 200, 4);
    Check(widgets::CarouselIndex(s_carousel) == 0 && lvgl_display::s_at_ends == 2, "a swipe right on the first card turns nothing and sounds at-end");
    Check(lv_obj_get_scroll_x(s_carousel.card) == 0, "nothing follows the finger: the card is not scrolled");
    // A short drag places and turns nothing.
    Swipe(300, 300 - 30, 2);
    Check(widgets::CarouselIndex(s_carousel) == 0, "a short, slow drag turns nothing");
}

void TestRing()
{
    NewScreen();
    // The ring on Back stays on Back through a turn; Back going away hands it to Next.
    widgets::ShowCarouselCard(s_carousel, 1);
    lv_group_focus_obj(s_carousel.back);
    lv_obj_add_state(s_carousel.back, LV_STATE_FOCUS_KEY);
    widgets::ShowCarouselCard(s_carousel, 2);
    Check(lv_group_get_focused(lvgl_display::Group()) == s_carousel.back && lv_obj_has_state(s_carousel.back, LV_STATE_FOCUS_KEY), "a turn keeps the ring on its stop");
    widgets::ShowCarouselCard(s_carousel, 0);
    Check(lv_group_get_focused(lvgl_display::Group()) == s_carousel.next, "back to card 1: focus goes to Next");
    Check(lv_obj_has_state(s_carousel.next, LV_STATE_FOCUS_KEY), "and the ring with it, since it showed");
    // The buttons walk Skip and Next only on card 1.
    lv_group_focus_obj(s_carousel.skip);
    lv_group_focus_next(lvgl_display::Group());
    Check(lv_group_get_focused(lvgl_display::Group()) == s_carousel.next, "DOWN from Skip reaches Next");
    lv_group_focus_next(lvgl_display::Group());
    Check(lv_group_get_focused(lvgl_display::Group()) == s_carousel.skip, "and on from Next wraps to Skip, Back being absent");
}

}  // namespace

// CarouselOptions: the card the carousel opens on is clamped and its dots are right from the first frame, the gap and the two roles are the screen's, and an index outside the cards has no
// picture (Welcome uses all of it, FOLLOUP_UI_PORT §18).
void TestOptions()
{
    NewScreen();
    Check(widgets::CarouselIndex(s_carousel) == 0 && lv_obj_get_style_pad_row(s_carousel.card, LV_PART_MAIN) == dt::kSpacingPairLg, "the default options open on card 1 with `pair-lg` between title and words");
    Check(lv_obj_get_style_text_font(Title(), LV_PART_MAIN) == ui::Font(ui::Type::kDisplay) &&
              lv_obj_get_style_text_font(lv_obj_get_child(s_carousel.card, 1), LV_PART_MAIN) == ui::Font(ui::Type::kBody),
          "and set the title in `display` and the words in `body`");
    Check(widgets::CarouselPicture(s_carousel, 0) == nullptr && widgets::CarouselPicture(s_carousel, -1) == nullptr && widgets::CarouselPicture(s_carousel, 4) == nullptr,
          "cards with no illustration have no picture, and an index outside the cards has none");

    widgets::CarouselOptions options;
    options.first = 2;
    NewScreen(options);
    Check(widgets::CarouselIndex(s_carousel) == 2 && Words(Title()) == "Everything is on the card" && Indicator() == "3 of 4", "`first` 2 opens on card 3: its title and \"3 of 4\"");
    Check(PillAt() == 2 && DotWidths() == "8,8,28,8", "its page dot is the pill from the first frame (" + DotWidths() + ")");
    Check(Shown(s_carousel.back) && Label(s_carousel.next) == "Next", "Back is there and Next reads Next");
    Click(s_carousel.next);
    Check(widgets::CarouselIndex(s_carousel) == 3 && Label(s_carousel.next) == "Done" && PillAt() == 3, "Next turns on from it to the last card");

    options.first = 99;
    NewScreen(options);
    Check(widgets::CarouselIndex(s_carousel) == 3 && Label(s_carousel.next) == "Done" && PillAt() == 3, "`first` past the end opens on the last card");
    options.first = -5;
    NewScreen(options);
    Check(widgets::CarouselIndex(s_carousel) == 0 && !Shown(s_carousel.back) && PillAt() == 0, "`first` below 0 opens on the first card");

    widgets::CarouselOptions roles;
    roles.title = ui::Type::kLabel;
    roles.body = ui::Type::kCaption;
    roles.gap = dt::kSpacingPairMd;
    NewScreen(roles);
    Check(lv_obj_get_style_text_font(Title(), LV_PART_MAIN) == ui::Font(ui::Type::kLabel) &&
              lv_obj_get_style_text_font(lv_obj_get_child(s_carousel.card, 1), LV_PART_MAIN) == ui::Font(ui::Type::kCaption) &&
              lv_obj_get_style_pad_row(s_carousel.card, LV_PART_MAIN) == dt::kSpacingPairMd,
          "the screen's roles and gap are the title's, the words' and the gap between them");
}

// An illustration with a label, on cards 1 and 3 of four: the picture stands in a holder on the card's inner foot and shows with its card.
void TestIllustration()
{
    static const widgets::CarouselLabel kLabels[] = {{"On\nlabel", 100, 80}};
    static const widgets::CarouselIllustration kArt[] = {{widgets::Illustration::kPower, false, kLabels, 1}, {widgets::Illustration::kWelcome, true, nullptr, 0}};
    static const widgets::CarouselCard kPictured[] = {{"One", "First.", &kArt[0]}, {"Two", "Second."}, {"Three", "Third.", &kArt[1]}, {"Four", "Fourth."}};
    NewScreen({}, kPictured, 4);
    lv_obj_t *first = widgets::CarouselPicture(s_carousel, 0), *third = widgets::CarouselPicture(s_carousel, 2);
    Check(first != nullptr && third != nullptr && widgets::CarouselPicture(s_carousel, 1) == nullptr && widgets::CarouselPicture(s_carousel, 3) == nullptr && widgets::CarouselPicture(s_carousel, 4) == nullptr,
          "the carousel has a picture for the cards that carry one, and for no other index");
    Check(first != nullptr && third != nullptr && Shown(first) && !Shown(third), "only the shown card's picture shows");
    if (first != nullptr && third != nullptr) {
        lv_area_t h, p, label;
        lv_obj_get_coords(first, &h);
        lv_obj_get_coords(lv_obj_get_child(first, 0), &p);
        lv_obj_get_coords(lv_obj_get_child(first, 1), &label);
        const lv_point_t size = widgets::IllustrationSize(widgets::Illustration::kPower);
        Check(lv_obj_get_child_count(first) == 2 && p.x1 == h.x1 && lv_area_get_width(&p) == size.x && lv_area_get_height(&h) == size.y && lv_area_get_width(&h) == 392,
              "a picture's holder is the card's room wide and the picture's height; the picture stands at its left");
        Check(label.x1 == p.x1 + 100 && Words(lv_obj_get_child(first, 1)) == "On\nlabel", "a label stands at its x from the picture's left, its words as given");
        Click(s_carousel.next);
        Click(s_carousel.next);
        Check(Shown(third) && !Shown(first), "turning to card 3 shows its picture and hides card 1's");
        lv_obj_get_coords(third, &h);
        lv_obj_get_coords(lv_obj_get_child(third, 0), &p);
        const lv_point_t welcome = widgets::IllustrationSize(widgets::Illustration::kWelcome);
        Check(p.x1 - h.x1 == (392 - welcome.x) / 2, "a centred picture stands in the middle of the room");
    }
}

int main()
{
    lv_init();
    static uint8_t buf[480 * 40 * 4];
    lv_display_t *display = lv_display_create(480, 800);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_L8);
    lv_display_set_theme(display, nullptr);  // as the firmware: no LVGL theme is compiled in
    s_group = lv_group_create();
    lv_group_set_default(s_group);
    if (ui::Start() != ESP_OK) {
        std::printf("ui::Start failed\n");
        return 1;
    }
    lv_display_set_buffers(display, buf, nullptr, sizeof buf, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, Flush);
    lv_indev_t *pointer = lv_indev_create();
    lv_indev_set_type(pointer, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(pointer, ReadPointer);
    Tick();

    TestFace();
    TestSkipHit();
    TestFocusOrder();
    TestDisabledLink();
    TestButtons();
    TestSwipe();
    TestRing();
    TestOptions();
    TestIllustration();

    std::printf("carousel on LVGL: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
