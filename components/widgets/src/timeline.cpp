#include "widgets/timeline.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "design_tokens.h"
#include "internal/base.h"
#include "language/strings.h"
#include "lvgl_display.h"
#include "lvgl_private.h"  // lv_group_t's list of stops, which PlaceRows orders
#include "router/router.h"
#include "widgets/checkbox.h"
#include "widgets/list_row.h"
#include "widgets/record_line.h"
#include "widgets/tag.h"

namespace widgets {
namespace dt = design_tokens;

namespace {

constexpr int32_t kBand = kTimelineBand;             // a page's window, and the room each page has in the sheet
constexpr int32_t kHeadH = dt::kSpacingXl;           // a day's header: the tag's height
constexpr int32_t kInset = dt::kSpacingSm;           // a row's inset to its ink on every side
constexpr int32_t kRowOff = dt::kSpacingStepGap / 2;  // a row stands half a gap into its cell, so six stand above and below it
constexpr int32_t kMargin = dt::kSpacingMd;          // the port's side margin: the headers' x
constexpr int32_t kRailX = kMargin + dt::kSpacingSm;  // the rail stands `sm` in from the headers' left edge
constexpr int32_t kRowX = kRailX + dt::kSpacingStrokeHairline + dt::kSpacingSm + dt::kSpacingSm;  // 8 px clear of the rail, and the ring's 8
constexpr int32_t kRowW = dt::kSpacingEdge + dt::kSpacingContent - kRowX;  // to the content column's right edge
constexpr int32_t kCounterY = kBand + dt::kSpacingStepGap;
constexpr int32_t kBoxedX = kInset + dt::kSpacingLg + dt::kSpacingSm;  // the record line's and the words' x beside a box
constexpr int32_t kWordsY = kInset + kHeadH + dt::kSpacingXs;          // the words, `xs` under the record line
constexpr int32_t kStrikeH = dt::kSpacingStrokeDefault;                // the line through a ticked row's words (`timeline-strike`)

struct Place {
    int kind;  // 0 a day's header, 1 a recording
    int day, item;
    int y, page;
    bool continued;
};

// A recording as the timeline keeps it: its own copy of what it says, where LayOut put it, and its row while its page
// is built.
struct Row {
    TimelineItem item;     // its strings in `text`
    char *text;            // one allocation of LVGL's heap, which is PSRAM first whatever its size
                           // (APP_ARCHITECTURE §11)
    lv_obj_t *obj, *mark;  // nullptr while its page is not built
    lv_obj_t *words;       // its words' label, nullptr while its page is not built
    lv_obj_t *strike;      // the line through them: built only, and only while the row is ticked and the words are the person's
    void *node;            // its place in the focus group's list, for PlaceRows
    int day, index, page;  // `index` in its day
};

// A day's header on a page and the recordings under it there: what is built and deleted with its page.
struct Head {
    char *label;                  // the day's, in LVGL's heap; a continued header shares its day's first
    lv_obj_t *tag, *word, *rail;  // nullptr while the page is not built; `word` and `rail` also where there is none
    int page;
    int y;             // on its page
    int first, count;  // its rows, of State::rows
    bool continued;
    bool ruled;  // a rail stands down its rows: every day but the timeline's last
};

struct State {
    lv_obj_t *frame;
    lv_obj_t *band;
    lv_obj_t *sheet;
    lv_obj_t *counter;
    lv_obj_t *counter_words;
    ScrollIndicator indicator;
    lv_group_t *group;
    int slot;  // where the rows stand in the focus group: the number of controls before the timeline
    std::string continued;
    TimelineOpen open;
    void *open_user;
    std::vector<Row> rows;    // every recording
    std::vector<Head> heads;  // every header of every page
    int page, pages;
    int32_t row_h, pitch;
    bool no_checkbox;
};

State *Of(lv_obj_t *band)
{
    return static_cast<State *>(lv_obj_get_user_data(band));
}

// A row's height: the inset, the record line, `xs`, the words' ink down to their descenders, the inset — 81 px at 26 px type.
int32_t RowHeight()
{
    const lv_font_t *font = ui::Font(ui::Type::kCaption);
    const lv_area_t descenders = ui::TextInk(font, "gjpqy");
    const int32_t pad_top = (ui::LineBox(ui::Type::kCaption) - lv_font_get_line_height(font) + 1) / 2;  // FitLineBox's: the odd pixel above
    return 2 * kInset + kHeadH + dt::kSpacingXs + pad_top + descenders.y2 + 1;
}

lv_obj_t *Plain(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *obj = detail::Bare(parent);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    return obj;
}

// Where each header and recording stands. A page is the room of the window: a day's header and `step-gap` under it, then whole rows, each
// with `step-gap` under it, and a header never stands alone at a page's foot. A day that runs onto the next page is headed again.
// The sheet holds one `kTimelineBand` page after another, the window scrolled to a page and the lane's thumb on it, so
// no page shows a part of the next: 81 px rows on a 93 px pitch and a header with its gap 44 make four rows a page for
// twelve recordings over four days, and five under one header for 999. tests/host/followups_lvgl_test.cpp pages 999
// recordings and holds that the counter's "999 of 999" fits its band.
std::vector<Place> LayOut(const TimelineDay *days, int day_count, int32_t pitch, int *pages)
{
    std::vector<Place> out;
    const int32_t head = kHeadH + dt::kSpacingStepGap;
    int page = 0;
    int32_t y = 0;
    for (int d = 0; d < day_count; ++d) {
        if (days[d].count <= 0) {
            continue;
        }
        if (y != 0 && y + head + pitch > kBand) {
            ++page;
            y = 0;
        }
        out.push_back({0, d, -1, y, page, false});
        y += head;
        for (int i = 0; i < days[d].count; ++i) {
            if (y + pitch > kBand) {
                ++page;
                y = 0;
                out.push_back({0, d, -1, y, page, true});
                y += head;
            }
            out.push_back({1, d, i, y, page, false});
            y += pitch;
        }
        y += dt::kSpacingStepGap;
    }
    *pages = page + 1;
    return out;
}

// The recording whose built row is `obj`, or -1: another control, or a row of the sheet that is being replaced.
int RowIndex(const State *s, const lv_obj_t *obj)
{
    if (obj == nullptr) {
        return -1;
    }
    const uintptr_t index = reinterpret_cast<uintptr_t>(lv_obj_get_user_data(const_cast<lv_obj_t *>(obj)));
    return index < s->rows.size() && s->rows[index].obj == obj ? static_cast<int>(index) : -1;
}

// The counter says which recording the focus is on, or the page's first when it is on none of them. `focused` is the row that is taking it
// when the group has not named it yet.
void UpdateCounter(State *s, lv_obj_t *focused = nullptr)
{
    const int total = static_cast<int>(s->rows.size());
    if (total == 0) {
        return;
    }
    if (focused == nullptr && s->group != nullptr) {
        focused = lv_group_get_focused(s->group);
    }
    int at = RowIndex(s, focused);
    if (at >= 0 && s->rows[at].page != s->page) {
        at = -1;
    }
    for (int i = 0; at < 0 && i < total; ++i) {
        if (s->rows[i].page == s->page) {
            at = i;
        }
    }
    char words[32];
    language::Format(words, sizeof words, tr::kCommonPageCount, {{"at", at + 1}, {"all", total}});
    lv_label_set_text(s->counter_words, words);
}

void BuildWindow(State *s, int shown);  // below, with what builds a page

// The page lands at once: its window of pages built, the window scrolled to it, the indicator's thumb on its place.
void ShowPage(State *s, int page)
{
    page = std::clamp(page, 0, std::max(0, s->pages - 1));
    BuildWindow(s, page);
    lv_obj_update_layout(s->band);
    lv_obj_scroll_to_y(s->band, page * kBand, LV_ANIM_OFF);
    s->page = page;
    UpdateScrollIndicator(s->indicator, page, s->pages, kBand, kBand * s->pages);
    UpdateCounter(s);
}

// A row that takes the focus turns to its page.
void OnRowFocused(lv_event_t *e)
{
    State *s = static_cast<State *>(lv_event_get_user_data(e));
    const int index = RowIndex(s, lv_event_get_target_obj(e));
    if (index < 0) {
        return;
    }
    if (s->rows[index].page != s->page) {
        ShowPage(s, s->rows[index].page);
    }
    UpdateCounter(s, lv_event_get_target_obj(e));
}

void OnRowClicked(lv_event_t *e)
{
    State *s = static_cast<State *>(lv_event_get_user_data(e));
    const int index = RowIndex(s, lv_event_get_target_obj(e));
    if (s->open != nullptr && index >= 0) {
        s->open(s->rows[index].day, s->rows[index].index, s->open_user);
    }
}

// The first row of a page whose window is built, or nullptr.
lv_obj_t *FirstRowOn(const State *s, int page)
{
    for (const Row &row : s->rows) {
        if (row.page == page) {
            return row.obj;
        }
    }
    return nullptr;
}

// The recordings' strings and the days' labels, the copies Keep made.
void FreeStrings(std::vector<Row> &rows, std::vector<Head> &heads)
{
    for (const Row &row : rows) {
        lv_free(row.text);
    }
    for (const Head &head : heads) {
        if (!head.continued) {
            lv_free(head.label);
        }
    }
}

// A swipe turns one page and, if the focus was on a row, takes it to the new page's first.
void TurnPage(lv_obj_t *band, int32_t dir)
{
    State *s = Of(band);
    const int page = std::clamp(s->page + static_cast<int>(dir), 0, std::max(0, s->pages - 1));
    if (page == s->page) {
        // At an end: the contact's tick answered the touch; at the lift, the at-end sound says no page is left, and nothing wraps under a finger.
        lvgl_display::PlayCue(lvgl_display::Cue::kAtEnd);
        return;
    }
    lv_obj_t *focused = s->group != nullptr ? lv_group_get_focused(s->group) : nullptr;
    const bool keep = RowIndex(s, focused) >= 0;
    ShowPage(s, page);
    if (keep) {
        if (lv_obj_t *first = FirstRowOn(s, page); first != nullptr) {
            lv_group_focus_obj(first);
        }
    }
}

void OnBandDelete(lv_event_t *e)
{
    State *s = Of(lv_event_get_target_obj(e));
    // The band goes before its rows, and a focused row's going hands the focus to another of them: none may call into a
    // state that is gone.
    for (const Row &row : s->rows) {
        if (row.obj != nullptr) {
            lv_obj_remove_event_cb(row.obj, OnRowFocused);
            lv_obj_remove_event_cb(row.obj, OnRowClicked);
        }
    }
    FreeStrings(s->rows, s->heads);
    delete s;
}

// The rows built stand together, in order, where the timeline stands in the walk. A row just made was added at the
// group's end and LVGL has no insert, so the group's own list is ordered: one walk finds each row's node, and each node
// moves once, before the first control after the rows. A node moved keeps the focus on its object and sends no event.
void PlaceRows(State *s)
{
    if (s->group == nullptr) {
        return;
    }
    for (const Row &built : s->rows) {
        lv_obj_t *row = built.obj;
        if (row != nullptr && lv_obj_get_group(row) != s->group) {
            lv_group_remove_obj(row);
            lv_group_add_obj(s->group, row);
        }
    }
    lv_ll_t *stops = &s->group->obj_ll;
    void *after = nullptr;  // the first control after the rows; nullptr: they end the walk
    int others = 0;
    for (void *node = lv_ll_get_head(stops); node != nullptr; node = lv_ll_get_next(stops, node)) {
        const int index = RowIndex(s, *static_cast<lv_obj_t **>(node));
        if (index >= 0) {
            s->rows[index].node = node;
        } else if (others++ == s->slot) {
            after = node;
        }
    }
    for (const Row &row : s->rows) {
        if (row.obj != nullptr) {
            lv_ll_move_before(stops, row.node, after);
        }
    }
}

// Draws or clears the line through a built row's words (DESIGN → Components → Timeline). A ticked row's own words carry one object,
// `spacing.stroke.default` thick, over their ink as LVGL cut them, the three full stops included, on the middle of the font's x-height. The
// kit draws it: LVGL's `text_decor` takes its thickness from the font, 1 px in these fonts (FOLLOUP_UI_PORT §5).
void ShowStrike(const State *s, Row &row)
{
    if (s->no_checkbox || !row.item.checked || row.item.state_words) {
        if (row.strike != nullptr) {
            lv_obj_delete(row.strike);
            row.strike = nullptr;
        }
        return;
    }
    if (row.strike != nullptr) {
        return;
    }
    lv_obj_update_layout(row.words);  // LVGL writes the three full stops into the label's text as it lays it out
    const lv_font_t *font = lv_obj_get_style_text_font(row.words, LV_PART_MAIN);
    const lv_area_t ink = ui::TextInk(font, lv_label_get_text(row.words));
    const lv_area_t x_height = ui::TextInk(font, "x");
    const int32_t line_top = kWordsY + lv_obj_get_style_pad_top(row.words, LV_PART_MAIN);
    row.strike = Plain(row.obj, kBoxedX + ink.x1, line_top + (x_height.y1 + x_height.y2 + 1 - kStrikeH) / 2, lv_area_get_width(&ink),
                       kStrikeH);
    lv_obj_set_style_bg_color(row.strike, ui::Level(dt::kColorTextPrimary), 0);
    lv_obj_set_style_bg_opa(row.strike, LV_OPA_COVER, 0);
}

// One recording's row at (x, y) of the sheet: the shell, the mark, the record line, the words and their line. Its parts go into `built`, so a
// toggle reaches them without counting children.
void MakeRow(State *s, lv_obj_t *sheet, Row &built, int32_t y, size_t index)
{
    const TimelineItem &item = built.item;
    // The record line after the mark and `sm`, to the row's inset on the right; with no mark it starts at the inset.
    const int32_t hx = s->no_checkbox ? kInset : kBoxedX;
    const int32_t line_w = kRowW - kInset - hx;
    lv_obj_t *row = MakeListRowShell(sheet, kRowW, s->row_h, dt::kRoundedMd, OnRowClicked, s);
    lv_obj_set_pos(row, kRowX, y);
    lv_obj_set_user_data(row, reinterpret_cast<void *>(index));
    lv_obj_add_event_cb(row, OnRowFocused, LV_EVENT_FOCUSED, s);
    ui::ShowWhenFocused(row, s->frame);
    // The mark stands on the digits' line, no stop and no touch of its own.
    lv_obj_t *mark = nullptr;
    if (!s->no_checkbox) {
        mark = MakeCheckMark(row, item.checked);
        lv_obj_set_pos(mark, kInset, (2 * kInset + RecordLineDigitsCentre2() - dt::kSpacingLg) / 2);
    }
    built.obj = row;
    built.mark = mark;
    const RecordLine line = MakeRecordLine(row, line_w, RecordLineLook::kRow);
    lv_obj_set_pos(line.root, hx, kInset);
    SetRecordLine(line, {item.audio_only, item.time, item.duration, item.tag, item.pinned});
    if (s->no_checkbox) {
        // The glyph's ink stands on the words' edge: the line centres it in its 32 px box, 2 px in, which a checkbox's row wants and a boxless row does not.
        lv_obj_set_x(line.glyph, 0);
    }
    // The words, one line `xs` under the record line, cut with LVGL's dots.
    lv_obj_t *words = ui::NewLine(row, ui::Type::kCaption, item.words);
    lv_label_set_long_mode(words, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(words, line_w);
    ui::FitLineBox(words, ui::Type::kCaption);
    lv_obj_set_pos(words, hx, kWordsY);
    built.words = words;
    ShowStrike(s, built);
}

}  // namespace

Timeline MakeTimeline(lv_obj_t *parent, const TimelineConfig &config)
{
    Timeline timeline{};
    State *s = new State{};
    s->group = lvgl_display::Group();
    s->slot = s->group != nullptr ? static_cast<int>(lv_group_get_obj_count(s->group)) : 0;
    s->continued = config.continued_word != nullptr ? config.continued_word : "";
    s->open = nullptr;
    s->open_user = nullptr;
    s->page = 0;
    s->pages = 1;
    s->row_h = RowHeight();
    s->pitch = s->row_h + dt::kSpacingStepGap;
    s->no_checkbox = config.no_checkbox;

    timeline.frame = detail::Bare(parent);
    lv_obj_set_size(timeline.frame, lv_display_get_horizontal_resolution(lv_obj_get_display(parent)), kCounterY + dt::kSpacingXl);
    s->frame = timeline.frame;

    // The window the pages show through: a page's room tall, claiming a swipe; it scrolls by whole pages and never by pixel.
    timeline.band = lv_obj_create(timeline.frame);
    lv_obj_remove_style_all(timeline.band);
    lv_obj_remove_flag(timeline.band, LV_OBJ_FLAG_SCROLL_WITH_ARROW);
    lv_obj_set_scrollbar_mode(timeline.band, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(timeline.band, lv_pct(100), kBand);
    lv_obj_set_pos(timeline.band, 0, 0);
    s->band = timeline.band;
    s->sheet = Plain(timeline.band, 0, 0, lv_pct(100), kBand);
    lv_obj_set_user_data(timeline.band, s);
    lv_obj_add_event_cb(timeline.band, OnBandDelete, LV_EVENT_DELETE, nullptr);
    detail::ClaimSwipe(timeline.band, TurnPage);

    // The counter: the band under the page, a keyline rule on top, its words keylined on the light dither, `step-gap` in.
    timeline.counter = Plain(timeline.frame, kRowX, kCounterY, kRowW, dt::kSpacingXl);
    lv_obj_set_style_bg_color(timeline.counter, ui::Fill(dt::kColorBand), 0);
    lv_obj_set_style_bg_opa(timeline.counter, LV_OPA_COVER, 0);
    s->counter = timeline.counter;
    lv_obj_t *rule = Plain(timeline.counter, 0, 0, kRowW, dt::kSpacingStrokeHairline);
    lv_obj_set_style_bg_color(rule, ui::Level(dt::kColorKeyline), 0);
    lv_obj_set_style_bg_opa(rule, LV_OPA_COVER, 0);
    s->counter_words = ui::NewLine(timeline.counter, ui::Type::kCaption, "");
    lv_obj_set_pos(s->counter_words, dt::kSpacingStepGap, (dt::kSpacingXl - ui::LineBox(ui::Type::kCaption)) / 2);
    ui::AddKeyline(s->counter_words, timeline.counter);

    // The lane, in the page's right margin, centred on the window.
    lv_obj_t *lane_host = Plain(timeline.frame, dt::kSpacingEdge, 0, dt::kSpacingContent, kBand);
    lv_obj_add_flag(lane_host, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    timeline.indicator = MakeScrollIndicator(lane_host, kBand, IndicatorCentre::kView);
    s->indicator = timeline.indicator;
    return timeline;
}

namespace {

// Points each of `item`'s strings at a copy of it, all in one allocation of LVGL's heap, which is returned for the
// free.
char *CopyStrings(TimelineItem &item)
{
    size_t size = 0;
    for (const char *text : {item.time, item.duration, item.tag, item.words}) {
        size += text != nullptr ? std::strlen(text) + 1 : 0;
    }
    char *block = static_cast<char *>(lv_malloc(size));
    LV_ASSERT_MALLOC(block);
    char *at = block;
    for (const char **text : {&item.time, &item.duration, &item.tag, &item.words}) {
        if (*text != nullptr) {
            const size_t length = std::strlen(*text) + 1;
            std::memcpy(at, *text, length);
            *text = at;
            at += length;
        }
    }
    return block;
}

// The timeline's own copy of the data, laid out. The caller's arrays need only outlive SetTimeline, and a page is built
// long after it.
void Keep(State *s, const std::vector<Place> &places, const TimelineDay *days, int day_count)
{
    int last_day = -1;
    for (int d = 0; d < day_count; ++d) {
        if (days[d].count > 0) {
            last_day = d;
        }
    }
    const size_t heads =
        static_cast<size_t>(std::count_if(places.begin(), places.end(), [](const Place &p) { return p.kind == 0; }));
    s->heads.reserve(heads);
    s->rows.reserve(places.size() - heads);
    for (const Place &p : places) {
        if (p.kind == 0) {
            char *label = p.continued ? s->heads.back().label : lv_strdup(days[p.day].label);
            LV_ASSERT_MALLOC(label);
            s->heads.push_back({label, nullptr, nullptr, nullptr, p.page, p.y, static_cast<int>(s->rows.size()), 0,
                                p.continued, p.day != last_day});
        } else {
            Row row{days[p.day].items[p.item], nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, p.day, p.item, p.page};
            row.text = CopyStrings(row.item);
            s->rows.push_back(row);
            ++s->heads.back().count;
        }
    }
}

// Rows placed in front of the focused control tell it of its focus again, with the input LVGL names for the group, so a
// list a key press reloads (a delete answered with OK) comes back ringed. lv_group_swap_obj sends that, and swapping
// `row` there and back leaves the walk as it was. A control before the timeline has no row placed in front of it.
void TellFocusAgain(const State *s, lv_obj_t *row)
{
    lv_obj_t *focused = s->group != nullptr ? lv_group_get_focused(s->group) : nullptr;
    if (focused == nullptr || RowIndex(s, focused) >= 0) {
        return;
    }
    for (int i = 0; i < s->slot; ++i) {
        if (lv_group_get_obj_by_index(s->group, static_cast<uint32_t>(i)) == focused) {
            return;
        }
    }
    lv_group_swap_obj(row, focused);
    lv_group_swap_obj(focused, row);
}

// Whether the window around the page `shown` holds `page`: it and its neighbours, and always the first and the last,
// where the walk wraps to.
bool InWindow(const State *s, int page, int shown)
{
    return std::abs(page - shown) <= 1 || page == 0 || page == s->pages - 1;
}

// A page that left the window: its header, its rail and its rows go. None of them holds the focus: the focused row's
// page is the one shown.
void Unbuild(State *s, Head &head)
{
    for (int i = head.first; i < head.first + head.count; ++i) {
        lv_group_remove_obj(s->rows[i].obj);
        lv_obj_delete(s->rows[i].obj);
        s->rows[i].obj = s->rows[i].mark = s->rows[i].words = s->rows[i].strike = nullptr;
    }
    for (lv_obj_t **part : {&head.tag, &head.word, &head.rail}) {
        if (*part != nullptr) {
            lv_obj_delete(*part);
            *part = nullptr;
        }
    }
}

// The header and the rows under it, each where LayOut put it.
void Build(State *s, Head &head)
{
    const int32_t y = head.page * kBand + head.y;
    head.tag = MakeTag(s->sheet, head.label);
    lv_obj_set_pos(head.tag, kMargin, y);
    if (head.continued) {
        head.word = ui::NewLine(s->sheet, ui::Type::kCaption, s->continued.c_str());
        lv_obj_set_pos(head.word, kMargin + TagWidth(head.label) + dt::kSpacingSm,
                       y + (kHeadH - ui::LineBox(ui::Type::kCaption)) / 2);
    }
    int32_t row_y = y + kHeadH + dt::kSpacingStepGap + kRowOff;
    for (int i = head.first; i < head.first + head.count; ++i, row_y += s->pitch) {
        MakeRow(s, s->sheet, s->rows[i], row_y, static_cast<size_t>(i));
    }
}

// Builds the pages that came into the window around `shown`, in the sheet and in their place in the walk, and deletes
// those that left it.
void BuildWindow(State *s, int shown)
{
    bool built = false;
    for (Head &head : s->heads) {
        if (head.tag != nullptr && !InWindow(s, head.page, shown)) {
            Unbuild(s, head);
        }
    }
    // The rails of the pages coming in, before their headers and rows so a row's ring is over them: from `step-gap`
    // under a day's header to its last cell on the page; none on the timeline's last day.
    for (Head &head : s->heads) {
        if (head.tag == nullptr && head.ruled && InWindow(s, head.page, shown)) {
            head.rail = Plain(s->sheet, kRailX, head.page * kBand + head.y + kHeadH + dt::kSpacingStepGap,
                              dt::kSpacingStrokeHairline, head.count * s->pitch);
            lv_obj_set_style_bg_color(head.rail, ui::Fill(dt::kColorBand), 0);
            lv_obj_set_style_bg_opa(head.rail, LV_OPA_COVER, 0);
        }
    }
    for (Head &head : s->heads) {
        if (head.tag == nullptr && InWindow(s, head.page, shown)) {
            Build(s, head);
            built = true;
        }
    }
    if (built) {
        PlaceRows(s);
    }
}

}  // namespace

void SetTimeline(const Timeline &timeline, const TimelineDay *days, int day_count, int focus)
{
    State *s = Of(timeline.band);
    const bool focus_in = s->group != nullptr && RowIndex(s, lv_group_get_focused(s->group)) >= 0;
    int pages = 1;
    const std::vector<Place> places = LayOut(days, day_count, s->pitch, &pages);

    // The window of pages is built apart, in a new sheet, so the old one's focus can be handed to the new one. The old
    // data is set aside, its strings freed once nothing of the old sheet is left.
    lv_obj_t *old_sheet = s->sheet;
    std::vector<Row> old_rows = std::move(s->rows);
    std::vector<Head> old_heads = std::move(s->heads);
    s->rows.clear();
    s->heads.clear();
    const int old_built = static_cast<int>(
        std::count_if(old_rows.begin(), old_rows.end(), [](const Row &row) { return row.obj != nullptr; }));
    s->sheet = Plain(timeline.band, 0, 0, lv_pct(100), pages * kBand);
    s->pages = pages;
    Keep(s, places, days, day_count);

    // The focus: the row asked for, or the first, taking the old one's place and its ring. The focus that was on an old row goes to the new one, ringed as
    // it was; with no new row it goes to the stop the rows stood before in the walk, the first after them, never to the group's other end.
    const int total = static_cast<int>(s->rows.size());
    const int at = focus >= 0 && focus < total ? focus : 0;
    // With no row asked for and the focus outside the timeline, on a footer's tile, the page shown stays.
    const int landing = total == 0 ? 0 : focus < 0 && !focus_in ? std::min(s->page, pages - 1) : s->rows[at].page;
    BuildWindow(s, landing);
    lv_obj_t *target = total > 0 ? s->rows[at].obj : nullptr;
    if (target != nullptr) {
        TellFocusAgain(s, target);
    }
    lv_obj_t *next = target;
    if (next == nullptr && s->group != nullptr) {
        const uint32_t after = static_cast<uint32_t>(s->slot + old_built);
        next = after < lv_group_get_obj_count(s->group) ? lv_group_get_obj_by_index(s->group, after) : nullptr;
    }
    router::DeleteHandingFocus(old_sheet, next);
    if (target != nullptr && focus >= 0 && lv_group_get_focused(s->group) != target) {
        lv_group_focus_obj(target);
    }
    ShowPage(s, landing);
    FreeStrings(old_rows, old_heads);
}

void SetTimelineChecked(const Timeline &timeline, int index, bool checked)
{
    State *s = Of(timeline.band);
    if (s->no_checkbox || index < 0 || static_cast<size_t>(index) >= s->rows.size()) {
        return;
    }
    s->rows[index].item.checked = checked;  // a row whose page is not built draws it when it is
    if (s->rows[index].obj != nullptr) {
        SetCheckMark(s->rows[index].mark, checked);
        ShowStrike(s, s->rows[index]);
    }
    UpdateCounter(s);
}

void SetTimelineOpener(const Timeline &timeline, TimelineOpen open, void *user)
{
    State *s = Of(timeline.band);
    s->open = open;
    s->open_user = user;
}

lv_obj_t *TimelineRow(const Timeline &timeline, int index)
{
    const State *s = Of(timeline.band);
    return index >= 0 && static_cast<size_t>(index) < s->rows.size() ? s->rows[index].obj : nullptr;
}

int TimelineRows(const Timeline &timeline)
{
    return static_cast<int>(Of(timeline.band)->rows.size());
}

int TimelinePage(const Timeline &timeline)
{
    return Of(timeline.band)->page;
}

int TimelinePages(const Timeline &timeline)
{
    return Of(timeline.band)->pages;
}

int TimelineTop(const Timeline &timeline)
{
    const State *s = Of(timeline.band);
    for (size_t i = 0; i < s->rows.size(); ++i) {
        if (s->rows[i].page == s->page) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

}  // namespace widgets
