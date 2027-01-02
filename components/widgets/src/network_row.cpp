#include "widgets/network_row.h"

#include <cstdio>
#include <cstring>

#include "design_tokens.h"
#include "internal/base.h"
#include "internal/marks.h"
#include "language/strings.h"
#include "widgets/list_row.h"
#include "widgets/network_rules.h"

namespace widgets {
namespace dt = design_tokens;

namespace {
constexpr int32_t kSignalGlyphWidth = 42;
constexpr int32_t kSignalGlyphHeight = 32;
// The name's and the facts' room: the row's 400 inside its padding, less the signal glyph, which stands alone, and a gap: 342 px,
// 21 characters of `caption` at 16 px a character.
constexpr int32_t kWords = dt::kSpacingContent - 2 * dt::kSpacingMd - kSignalGlyphWidth - dt::kSpacingMd;

lv_obj_t *Mark(lv_obj_t *parent, const lv_image_dsc_t *glyph, lv_color_t colour)
{
    lv_obj_t *image = lv_image_create(parent);
    lv_image_set_src(image, glyph);
    lv_obj_set_style_image_recolor(image, colour, 0);
    lv_obj_set_style_image_recolor_opa(image, LV_OPA_COVER, 0);
    lv_obj_remove_flag(image, LV_OBJ_FLAG_CLICKABLE);
    return image;
}

// A `caption` word, `text-secondary` at rest and `text-on-fill` on the inverted row. Its colour is its own: the row's states
// do not reach a label that has one.
lv_obj_t *Word(lv_obj_t *parent, const char *text, bool inverted)
{
    lv_obj_t *word = detail::Line(parent, ui::Type::kCaption, text, !inverted);
    ui::SeatWord(word, ui::LineBox(ui::Type::kCaption));  // the glyph beside it is centred on the ink the word had before "p" and "q" went deeper
    if (inverted) {
        lv_obj_set_style_text_color(word, ui::Level(dt::kColorTextOnFill), 0);
    }
    return word;
}

// One fact: an optional glyph, then its word, `spacing.sm` apart. A second fact stands `spacing.lg` after the first one's word
// (the draft's 8 px gap between facts, with the 8 px either side of it).
void Fact(lv_obj_t *facts, const lv_image_dsc_t *glyph, const char *text, bool inverted, bool second = false)
{
    lv_obj_t *first = nullptr;
    if (glyph != nullptr) {
        first = Mark(facts, glyph, ui::Level(inverted ? dt::kColorTextOnFill : dt::kColorTextPrimary));
    }
    lv_obj_t *word = Word(facts, text, inverted);
    if (second) {
        lv_obj_set_style_margin_left(first != nullptr ? first : word, dt::kSpacingMd, 0);
    }
}

const lv_image_dsc_t *SignalLit(int signal)
{
    return signal >= 3 ? &widgets_mark_glyph_signal_strong
           : signal == 2 ? &widgets_mark_glyph_signal_fair
           : signal == 1 ? &widgets_mark_glyph_signal_weak
                         : nullptr;
}

// Everything under the name: the facts line and the signal glyph, drawn for the state.
void Fill(lv_obj_t *row, bool locked, int signal, NetworkState state)
{
    const bool inverted = state != NetworkState::kRest;
    // The name is the row's first child, kept; the rest is made again.
    while (lv_obj_get_child_count(row) > 1) {
        lv_obj_delete(lv_obj_get_child(row, 1));
    }
    SetListRowChosen(row, inverted);

    lv_obj_t *facts = detail::Bare(row);
    lv_obj_set_size(facts, kWords, ui::LineBox(ui::Type::kCaption));
    lv_obj_set_flex_flow(facts, LV_FLEX_FLOW_ROW);
    // The padlock is the 23 x 28 variant, so it stands whole in the 32 px line (2 px above and below, centred on "Locked"'s ink) and not
    // the 32 x 40 one, which the line would clip (DESIGN → Components → Icons).
    lv_obj_set_flex_align(facts, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(facts, dt::kSpacingSm, 0);
    switch (state) {
    case NetworkState::kConnected:
        Fact(facts, &widgets_mark_glyph_fact_check, tr::kNetConnected, inverted);
        if (locked) {
            Fact(facts, &widgets_mark_glyph_lock_small, tr::kNetLocked, inverted, true);
        } else {
            Fact(facts, nullptr, tr::kWifiSecurityOpen, inverted, true);
        }
        break;
    case NetworkState::kConnecting:
        Fact(facts, nullptr, tr::kWifiConnecting, inverted);
        break;
    case NetworkState::kRest:
        if (locked) {
            Fact(facts, &widgets_mark_glyph_lock_small, tr::kNetLocked, inverted);
        } else {
            Fact(facts, nullptr, tr::kWifiSecurityOpen, inverted);
        }
        break;
    }

    // The signal glyph, alone, at the row's right end whatever the name's length and centred on the row's height: no word under it (DESIGN →
    // Exceptions → The signal glyph without a word). The unlit bars are the strongest glyph in the light dither (on the black row the
    // dark dither: as faint, mirrored), the lit bars over them on the same canvas, black (white on black); the count of lit bars and the
    // faint rest are the reading. Seen on the glass of a V1.0 and a V2.0: the unlit bars read as faint grey strokes, so
    // they need no 2 px outline.
    lv_obj_t *canvas = detail::Bare(row);
    lv_obj_add_flag(canvas, LV_OBJ_FLAG_FLOATING);
    lv_obj_set_size(canvas, kSignalGlyphWidth, kSignalGlyphHeight);
    lv_obj_align(canvas, LV_ALIGN_RIGHT_MID, 0, 0);
    if (signal < 3) {
        lv_obj_t *unlit = Mark(canvas, &widgets_mark_glyph_signal_strong,
                               inverted ? ui::Fill(dt::kColorScalePrimary1) : ui::Fill(dt::kColorBand));
        lv_obj_set_pos(unlit, 0, 0);
    }
    if (const lv_image_dsc_t *lit = SignalLit(signal)) {
        lv_obj_t *bars = Mark(canvas, lit, ui::Level(inverted ? dt::kColorTextOnFill : dt::kColorTextPrimary));
        lv_obj_set_pos(bars, 0, 0);
    }
}
}  // namespace

lv_obj_t *MakeNetworkRow(lv_obj_t *parent, const char *name, bool locked, int signal, NetworkState state)
{
    // The home row's shell: 80 px, `rounded.lg`, its ring outside, the chosen inversion.
    lv_obj_t *row = MakeListRow(parent, name, nullptr, nullptr, nullptr);
    lv_obj_t *title = lv_obj_get_child(row, 0);
    lv_obj_set_style_text_font(title, ui::Font(ui::Type::kCaption), 0);
    ui::FitLineBox(title, ui::Type::kCaption);
    ui::SeatWord(title, ui::LineBox(ui::Type::kCaption));
    lv_obj_set_width(title, kWords);
    Fill(row, locked, signal, state);
    lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
    detail::JoinGroup(row);
    return row;
}

void SetNetworkRow(lv_obj_t *row, bool locked, int signal, NetworkState state)
{
    Fill(row, locked, signal, state);
}

// --- The network line ----------------------------------------------------------------------------------------------------------------------

namespace {
constexpr int32_t kLinePad = dt::kSpacingMd;      // the marks stand `md` in from the row's edge, and so does the name
constexpr int32_t kMarkGap = dt::kSpacingSm;      // between one mark and the next
constexpr int32_t kNameGap = dt::kSpacingMd;      // between the name's room and the first mark
constexpr size_t kLineNameBytes = 48;             // an SSID is 32 bytes; the room is for its pages' marks too
constexpr const char *kMore = "\xE2\x80\xA6";     // the ellipsis, the mark of a page that has more before or after it

struct Line {
    char name[kLineNameBytes] = {};
    bool built = false, locked = false, in_use = false, chosen = false;
    int signal = 0;
    int32_t width = 0;                 // the row's, as it was made: the box is not laid out yet when the first facts come
    int32_t room = 0;                  // px the name has, whole characters of which show plain
    NamePage pages[kMaxNamePages];
    int page_count = 1;
    int page = -1;                     // the page showing while the row is ringed and the name is long; -1 at rest
    lv_timer_t *timer = nullptr;       // the step to the next page; gone once the pass is over
    lv_obj_t *label = nullptr;
};

Line *LineOf(const lv_obj_t *row)
{
    return static_cast<Line *>(lv_obj_get_user_data(const_cast<lv_obj_t *>(row)));
}

int32_t MeasureName(const char *text, size_t length, void *)
{
    char copy[kLineNameBytes + 8];
    length = length < sizeof copy - 1 ? length : sizeof copy - 1;
    std::memcpy(copy, text, length);
    copy[length] = '\0';
    return ui::TextWidth(ui::Type::kLabel, copy);
}

// The marks' room at the right end: the signal, and with them the padlock and the check, `sm` apart.
int32_t MarksWidth(const Line &line)
{
    int32_t w = widgets_mark_glyph_row_signal_strong.header.w;
    w += line.locked ? kMarkGap + widgets_mark_glyph_row_lock.header.w : 0;
    w += line.in_use ? kMarkGap + widgets_mark_glyph_row_check.header.w : 0;
    return w;
}

// The name as the row shows it: a plain cut, or a page of it with its marks.
void ShowName(lv_obj_t *row, int page)
{
    Line &line = *LineOf(row);
    char text[kLineNameBytes + 8];
    if (page < 0) {
        const size_t n = NameFit(line.name, line.room, MeasureName, nullptr);
        std::snprintf(text, sizeof text, "%.*s", static_cast<int>(n), line.name);
    } else {
        const NamePage &p = line.pages[page];
        std::snprintf(text, sizeof text, "%s%.*s%s", p.lead ? kMore : "", static_cast<int>(p.to - p.from), line.name + p.from, p.trail ? kMore : "");
    }
    lv_label_set_text(line.label, text);
}

// One step of the pass: the next page, and after the last the first again, where the name stays.
void OnStep(lv_timer_t *timer)
{
    lv_obj_t *row = static_cast<lv_obj_t *>(lv_timer_get_user_data(timer));
    Line &line = *LineOf(row);
    if (line.page + 1 < line.page_count) {
        line.page += 1;
    } else {
        line.page = 0;
        lv_timer_delete(timer);
        line.timer = nullptr;
    }
    ShowName(row, line.page);
}

void StopPass(Line &line)
{
    if (line.timer != nullptr) {
        lv_timer_delete(line.timer);
        line.timer = nullptr;
    }
}

void BeginPass(lv_obj_t *row)
{
    Line &line = *LineOf(row);
    StopPass(line);
    line.page = 0;
    ShowName(row, 0);
    line.timer = lv_timer_create(OnStep, dt::kMotionSelfUpdateDelayMs, row);
}

// A long name pages only while its row is focused with the ring showing; anything that takes the ring away — a move, a toast, a keyboard over it — ends the pass.
void FollowFocus(lv_obj_t *row)
{
    Line &line = *LineOf(row);
    const bool paging = line.page_count > 1 && lv_obj_has_state(row, LV_STATE_FOCUSED) && lv_obj_has_state(row, LV_STATE_FOCUS_KEY);
    if (paging && line.page < 0) {
        BeginPass(row);
    } else if (!paging && line.page >= 0) {
        StopPass(line);
        line.page = -1;
        ShowName(row, -1);
    }
}

void OnLineState(lv_event_t *e)
{
    FollowFocus(lv_event_get_target_obj(e));
}

void OnLineDelete(lv_event_t *e)
{
    Line *line = LineOf(lv_event_get_target_obj(e));
    StopPass(*line);
    delete line;
}

// A mark at `x`, centred on the row's height.
void PlaceMark(lv_obj_t *row, const lv_image_dsc_t &mark, int32_t x, lv_color_t colour)
{
    lv_obj_set_pos(Mark(row, &mark, colour), x, (dt::kSpacingTarget - static_cast<int32_t>(mark.header.h)) / 2);
}

// The marks, right to left from the row's edge: the signal, the padlock, the check; the unlit bars of a weaker signal under the lit ones.
void FillLine(lv_obj_t *row, int32_t width)
{
    Line &line = *LineOf(row);
    while (lv_obj_get_child_count(row) > 1) {
        lv_obj_delete(lv_obj_get_child(row, 1));
    }
    const lv_color_t ink = ui::Level(line.chosen ? dt::kColorTextOnFill : dt::kColorTextPrimary);
    int32_t x = width - kLinePad - static_cast<int32_t>(widgets_mark_glyph_row_signal_strong.header.w);
    if (line.signal < 3) {
        PlaceMark(row, widgets_mark_glyph_row_signal_strong, x, line.chosen ? ui::Fill(dt::kColorScalePrimary1) : ui::Fill(dt::kColorBand));
    }
    const lv_image_dsc_t *lit = line.signal >= 3 ? &widgets_mark_glyph_row_signal_strong
                                : line.signal == 2 ? &widgets_mark_glyph_row_signal_fair
                                : line.signal == 1 ? &widgets_mark_glyph_row_signal_weak
                                                   : nullptr;
    if (lit != nullptr) {
        PlaceMark(row, *lit, x, ink);
    }
    if (line.locked) {
        x -= kMarkGap + static_cast<int32_t>(widgets_mark_glyph_row_lock.header.w);
        PlaceMark(row, widgets_mark_glyph_row_lock, x, ink);
    }
    if (line.in_use) {
        x -= kMarkGap + static_cast<int32_t>(widgets_mark_glyph_row_check.header.w);
        PlaceMark(row, widgets_mark_glyph_row_check, x, ink);
    }
}

// The name's room and pages from the name and the marks: the whole of it, or its pages in whole words.
void FitName(lv_obj_t *row, int32_t width)
{
    Line &line = *LineOf(row);
    line.room = width - 2 * kLinePad - MarksWidth(line) - kNameGap;
    line.page_count = NamePages(line.name, line.room, MeasureName(kMore, std::strlen(kMore), nullptr), MeasureName, nullptr, line.pages, kMaxNamePages);
    lv_obj_set_width(line.label, line.room);
}

void ApplyLine(lv_obj_t *row, const NetworkLineSpec &spec)
{
    Line &line = *LineOf(row);
    // Nothing changed: nothing is redrawn, and a pass in progress goes on.
    if (line.built && std::strcmp(line.name, spec.name) == 0 && line.locked == spec.locked && line.in_use == spec.in_use && line.chosen == spec.chosen && line.signal == spec.signal) {
        return;
    }
    line.built = true;
    StopPass(line);
    line.page = -1;
    std::snprintf(line.name, sizeof line.name, "%s", spec.name);
    line.locked = spec.locked;
    line.in_use = spec.in_use;
    line.chosen = spec.chosen;
    line.signal = spec.signal;
    FitName(row, line.width);
    ShowName(row, -1);
    FillLine(row, line.width);
    SetListRowChosen(row, spec.chosen);
    FollowFocus(row);
}
}  // namespace

lv_obj_t *MakeNetworkLine(lv_obj_t *parent, int32_t width, const NetworkLineSpec &spec, lv_event_cb_t on_click, void *user_data)
{
    lv_obj_t *row = MakeListRowShell(parent, width, dt::kSpacingTarget, dt::kRoundedLg, on_click, user_data);
    lv_obj_set_style_bg_color(row, ui::Level(dt::kColorSurfaceChosen), LV_STATE_CHECKED);
    lv_obj_set_style_text_color(row, ui::Level(dt::kColorTextOnFill), LV_STATE_CHECKED);
    Line *line = new Line;
    line->width = width;
    lv_obj_set_user_data(row, line);
    lv_obj_add_event_cb(row, OnLineDelete, LV_EVENT_DELETE, nullptr);
    lv_obj_add_event_cb(row, OnLineState, LV_EVENT_STATE_CHANGED, nullptr);
    line->label = lv_label_create(row);
    lv_obj_set_style_text_font(line->label, ui::Font(ui::Type::kLabel), 0);
    lv_label_set_long_mode(line->label, LV_LABEL_LONG_MODE_CLIP);
    ui::FitLineBox(line->label, ui::Type::kLabel);
    ui::SeatWord(line->label, ui::LineBox(ui::Type::kLabel));
    lv_obj_set_pos(line->label, kLinePad, (dt::kSpacingTarget - ui::LineBox(ui::Type::kLabel)) / 2);
    ApplyLine(row, spec);
    return row;
}

void SetNetworkLine(lv_obj_t *row, const NetworkLineSpec &spec)
{
    ApplyLine(row, spec);
}

void RestartNetworkLineName(lv_obj_t *row)
{
    if (LineOf(row)->page >= 0) {
        BeginPass(row);
    }
}

lv_obj_t *NetworkLineName(lv_obj_t *row)
{
    return LineOf(row)->label;
}

int NetworkLinePage(lv_obj_t *row)
{
    return LineOf(row)->page;
}

int NetworkLinePages(lv_obj_t *row)
{
    return LineOf(row)->page_count;
}

int32_t NetworkLineRoom(lv_obj_t *row)
{
    return LineOf(row)->room;
}

}  // namespace widgets
