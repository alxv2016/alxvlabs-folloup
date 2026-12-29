#include "widgets/timeline.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "design_tokens.h"
#include "internal/base.h"
#include "lvgl_display.h"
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

struct Place {
    int kind;  // 0 a day's header, 1 a recording
    int day, item;
    int y, page;
    bool continued;
};

struct RowInfo {
    lv_obj_t *obj;
    lv_obj_t *mark;
    int day, item, page;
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
    std::vector<RowInfo> rows;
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

// The counter says which recording the focus is on, or the page's first when it is on none of them. `focused` is the row that is taking it
// when the group has not named it yet.
void UpdateCounter(State *s, lv_obj_t *focused = nullptr)
{
    const int total = static_cast<int>(s->rows.size());
    if (total == 0) {
        return;
    }
    int at = -1, first = -1;
    if (focused == nullptr && s->group != nullptr) {
        focused = lv_group_get_focused(s->group);
    }
    for (int i = 0; i < total; ++i) {
        if (s->rows[static_cast<size_t>(i)].page == s->page && first < 0) {
            first = i;
        }
        if (s->rows[static_cast<size_t>(i)].obj == focused && s->rows[static_cast<size_t>(i)].page == s->page) {
            at = i;
        }
    }
    char words[32];
    std::snprintf(words, sizeof words, "%d of %d", (at >= 0 ? at : first) + 1, total);
    lv_label_set_text(s->counter_words, words);
}

// The page lands at once: the window scrolled to it, the indicator's thumb on its place.
void ShowPage(State *s, int page)
{
    page = std::clamp(page, 0, std::max(0, s->pages - 1));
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
    const size_t index = reinterpret_cast<uintptr_t>(lv_obj_get_user_data(lv_event_get_target_obj(e)));
    if (index < s->rows.size() && s->rows[index].page != s->page) {
        ShowPage(s, s->rows[index].page);
    }
    UpdateCounter(s, lv_event_get_target_obj(e));
}

void OnRowClicked(lv_event_t *e)
{
    State *s = static_cast<State *>(lv_event_get_user_data(e));
    const size_t index = reinterpret_cast<uintptr_t>(lv_obj_get_user_data(lv_event_get_target_obj(e)));
    if (s->open != nullptr && index < s->rows.size()) {
        s->open(s->rows[index].day, s->rows[index].item, s->open_user);
    }
}

// The first row of a page, or nullptr.
lv_obj_t *FirstRowOn(const State *s, int page)
{
    for (const RowInfo &row : s->rows) {
        if (row.page == page) {
            return row.obj;
        }
    }
    return nullptr;
}

bool IsRow(const State *s, const lv_obj_t *obj)
{
    for (const RowInfo &row : s->rows) {
        if (row.obj == obj) {
            return true;
        }
    }
    return false;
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
    const bool keep = focused != nullptr && IsRow(s, focused);
    ShowPage(s, page);
    if (keep) {
        if (lv_obj_t *first = FirstRowOn(s, page); first != nullptr) {
            lv_group_focus_obj(first);
        }
    }
}

void OnBandDelete(lv_event_t *e)
{
    delete Of(lv_event_get_target_obj(e));
}

int IndexInGroup(lv_group_t *group, const lv_obj_t *obj)
{
    const uint32_t n = lv_group_get_obj_count(group);
    for (uint32_t i = 0; i < n; ++i) {
        if (lv_group_get_obj_by_index(group, i) == obj) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

// The rows, just added at the end of the group, move to where the timeline stands in the walk: LVGL has a swap and no insert, and a swap keeps
// the focus on the same object.
void PlaceRows(State *s)
{
    for (size_t i = 0; i < s->rows.size(); ++i) {
        lv_obj_t *row = s->rows[i].obj;
        if (lv_obj_get_group(row) != s->group) {
            lv_group_remove_obj(row);
            lv_group_add_obj(s->group, row);
        }
        const int target = s->slot + static_cast<int>(i);
        for (int k = IndexInGroup(s->group, row) - 1; k >= target; --k) {
            lv_group_swap_obj(row, lv_group_get_obj_by_index(s->group, static_cast<uint32_t>(k)));
        }
    }
}

// One recording's row at (x, y) of the sheet: the shell, the mark, the record line, the words. The mark goes back through `mark_out`, so
// a toggle reaches it without counting children.
lv_obj_t *MakeRow(State *s, lv_obj_t *sheet, const TimelineItem &item, int32_t y, size_t index, lv_obj_t **mark_out)
{
    // The record line after the mark and `sm`, to the row's inset on the right; with no mark it starts at the inset.
    const int32_t hx = s->no_checkbox ? kInset : kInset + dt::kSpacingLg + dt::kSpacingSm;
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
    *mark_out = mark;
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
    lv_obj_set_pos(words, hx, kInset + kHeadH + dt::kSpacingXs);
    return row;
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

// The rails, first in the sheet so a row's ring is over them: one for each day on each page, from `step-gap` under its header to its last cell; none on
// the timeline's last day.
void AddRails(const State *s, lv_obj_t *sheet, const std::vector<Place> &places, const TimelineDay *days, int day_count)
{
    struct Rail {
        int page, day;
        int32_t y1, y2;
    };
    std::vector<Rail> rails;
    for (const Place &p : places) {
        if (p.kind == 0) {
            const int32_t y1 = p.y + kHeadH + dt::kSpacingStepGap;
            rails.push_back({p.page, p.day, y1, y1});
        } else if (!rails.empty() && rails.back().day == p.day && rails.back().page == p.page) {
            rails.back().y2 = p.y + s->pitch;
        }
    }
    int last_day = -1;
    for (int d = 0; d < day_count; ++d) {
        if (days[d].count > 0) {
            last_day = d;
        }
    }
    for (const Rail &r : rails) {
        if (r.day == last_day || r.y2 <= r.y1) {
            continue;
        }
        lv_obj_t *rail = Plain(sheet, kRailX, r.page * kBand + r.y1, dt::kSpacingStrokeHairline, r.y2 - r.y1);
        lv_obj_set_style_bg_color(rail, ui::Fill(dt::kColorBand), 0);
        lv_obj_set_style_bg_opa(rail, LV_OPA_COVER, 0);
    }
}

// The headers and the rows, each where LayOut put it.
void AddBlocks(State *s, lv_obj_t *sheet, const std::vector<Place> &places, const TimelineDay *days)
{
    for (const Place &p : places) {
        const int32_t y = p.page * kBand + p.y;
        if (p.kind == 0) {
            lv_obj_t *head = MakeTag(sheet, days[p.day].label);
            lv_obj_set_pos(head, kMargin, y);
            if (p.continued) {
                lv_obj_t *word = ui::NewLine(sheet, ui::Type::kCaption, s->continued.c_str());
                lv_obj_set_pos(word, kMargin + TagWidth(days[p.day].label) + dt::kSpacingSm, y + (kHeadH - ui::LineBox(ui::Type::kCaption)) / 2);
            }
        } else {
            const size_t index = s->rows.size();
            lv_obj_t *mark = nullptr;
            lv_obj_t *row = MakeRow(s, sheet, days[p.day].items[p.item], y + kRowOff, index, &mark);
            s->rows.push_back({row, mark, p.day, p.item, p.page});
        }
    }
}

}  // namespace

void SetTimeline(const Timeline &timeline, const TimelineDay *days, int day_count, int focus)
{
    State *s = Of(timeline.band);
    int pages = 1;
    const std::vector<Place> places = LayOut(days, day_count, s->pitch, &pages);

    // The rows, rails and headers are built apart, in a new sheet, so the old one's focus can be handed to the new one.
    lv_obj_t *old_sheet = s->sheet;
    const int old_rows = static_cast<int>(s->rows.size());
    lv_obj_t *sheet = Plain(timeline.band, 0, 0, lv_pct(100), pages * kBand);
    s->sheet = sheet;
    s->rows.clear();
    s->pages = pages;
    AddRails(s, sheet, places, days, day_count);
    AddBlocks(s, sheet, places, days);
    PlaceRows(s);

    // The focus: the row asked for, or the first, taking the old one's place and its ring. The focus that was on an old row goes to the new one, ringed as
    // it was; with no new row it goes to the stop the rows stood before in the walk, the first after them, never to the group's other end.
    const int total = static_cast<int>(s->rows.size());
    const int at = focus >= 0 && focus < total ? focus : 0;
    lv_obj_t *target = total > 0 ? s->rows[static_cast<size_t>(at)].obj : nullptr;
    lv_obj_t *next = target;
    if (next == nullptr && s->group != nullptr) {
        const uint32_t after = static_cast<uint32_t>(s->slot + total + old_rows);
        next = after < lv_group_get_obj_count(s->group) ? lv_group_get_obj_by_index(s->group, after) : nullptr;
    }
    router::DeleteHandingFocus(old_sheet, next);
    if (target != nullptr && focus >= 0 && lv_group_get_focused(s->group) != target) {
        lv_group_focus_obj(target);
    }
    ShowPage(s, target != nullptr ? s->rows[static_cast<size_t>(at)].page : 0);
}

void SetTimelineChecked(const Timeline &timeline, int index, bool checked)
{
    State *s = Of(timeline.band);
    if (index < 0 || static_cast<size_t>(index) >= s->rows.size() || s->rows[static_cast<size_t>(index)].mark == nullptr) {
        return;
    }
    SetCheckMark(s->rows[static_cast<size_t>(index)].mark, checked);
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
    return index >= 0 && static_cast<size_t>(index) < s->rows.size() ? s->rows[static_cast<size_t>(index)].obj : nullptr;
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

}  // namespace widgets
