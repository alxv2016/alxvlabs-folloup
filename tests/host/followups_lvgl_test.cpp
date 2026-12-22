// Host test of Follow-ups (components/folloup/followups.cpp) on LVGL's real objects, the real fonts, the real widgets and the real router, on the
// computer with no board: every state the approved mock 8 draws — pages 1, 2 and 3 with the ring on a recording, a completed recording
// focused, the actions sheet on an open and on a completed follow-up, Delete asking first, the empty and no-card states, the extremes — each
// drawn as the glass draws it, partial and full, to build/host/followups/*.pgm for the gate-2 sheet beside the approved mock, and what must
// hold of them: four rows a page and three pages for twelve recordings, the rows 414 by 79 on a 91 pitch, the counter across every day, the
// walk (every recording across every day, then the footer's five tiles), a page turned by the focus, the three actions and what each does
// to the mock model (a completed follow-up stays in the list, ticked; Delete asks first and opens on Cancel), the empty and no-card words
// and the slashed mic, the Sticky tile opening the overlay, and the counter's widest, 999 of 999 (FOLLOUP_UI_PORT §8).
// host-sources: components/ui/ui.cpp components/ui/line_box.cpp components/ui/keyline.cpp components/ui/fonts/bitcount/*.c components/widgets/marks/*.c components/widgets/src/*.cpp components/widgets/src/internal/*.cpp components/router/router.cpp components/router/overlays.cpp components/router/focus.cpp components/router/touch.cpp components/router/routes.cpp components/router/screen.cpp components/router/status.cpp components/app_hooks/app_hooks.cpp components/app_shell/screen_home.cpp components/folloup/home.cpp components/folloup/footer.cpp components/folloup/sticky.cpp components/folloup/card.cpp components/folloup/followups.cpp components/folloup/timeline_page.cpp components/folloup/news.cpp components/folloup/mock_model.cpp
// Build and run: bash tests/host/run.sh followups_lvgl

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <vector>

#include "app_hooks.h"
#include "design_tokens.h"
#include "../../components/app_shell/screen_home.h"
#include "../../components/folloup/followups.h"
#include "../../components/folloup/footer.h"
#include "../../components/folloup/home.h"
#include "../../components/folloup/mock_model.h"
#include "../../components/folloup/sticky.h"
#include "../../components/folloup/words.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"

namespace dt = design_tokens;

// --- The stand-ins for lvgl_display's side ----------------------------------------------------------------------------------------

namespace {
lv_indev_t *s_keys = nullptr;
lv_group_t *s_bound = nullptr;
uint32_t s_ms = 0;
int s_success = 0, s_error = 0;  // the sounds the screen asked for
}  // namespace

namespace lvgl_display {
lv_group_t *Group() { return s_bound; }
void SetGroup(lv_group_t *group)
{
    s_bound = group;
    lv_indev_set_group(s_keys, group);
    lv_group_set_default(group);
}
void ClearGroup()
{
    lv_group_set_editing(s_bound, false);
    lv_group_remove_all_objs(s_bound);
}
void SetKeyReadHook(void (*)(lv_indev_t *, lv_indev_data_t *)) {}
void SetTouchReadHook(void (*)(lv_indev_t *, lv_indev_data_t *)) {}
void SetPartialCounting(PartialCounting) {}
void NoteTyping() {}
void RequestFull() {}
void PlayCue(Cue cue)
{
    s_success += cue == Cue::kSuccess;
    s_error += cue == Cue::kError;
}
}  // namespace lvgl_display

namespace {

constexpr int kW = 480, kH = 800;
uint8_t s_l8[kW * kH];
int s_failures = 0, s_checks = 0;

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}

std::string N(int v) { return std::to_string(v); }

void Flush(lv_display_t *display, const lv_area_t *, uint8_t *) { lv_display_flush_ready(display); }
uint32_t Ticks() { return s_ms; }

void Settle()
{
    for (int i = 0; i < 8; ++i) {
        s_ms += 20;
        lv_timer_handler();
    }
    lv_obj_update_layout(lv_screen_active());
}

// --- The frame as the glass draws it: one bit with its dither (partial), and the four greys (full) ----------------------------------

void SavePgm(const std::string &path, bool partial)
{
    if (FILE *f = std::fopen(path.c_str(), "wb")) {
        std::fprintf(f, "P5\n%d %d\n255\n", kW, kH);
        for (int y = 0; y < kH; ++y) {
            for (int x = 0; x < kW; ++x) {
                const uint8_t v = s_l8[y * kW + x];
                uint8_t out;
                if (partial) {
                    out = lvgl_display::OneBitWhite(v, kH - 1 - y, x) ? 255 : 0;
                } else {
                    const uint8_t level = v >> 6;
                    out = level == 0 ? 0 : level == 1 ? 0x55 : level == 2 ? 0xAA : 0xFF;
                }
                std::fputc(out, f);
            }
        }
        std::fclose(f);
    }
}

FILE *s_geo = nullptr;

struct Box {
    int x1, y1, x2, y2;
    int W() const { return x2 - x1 + 1; }
    int H() const { return y2 - y1 + 1; }
};

Box Coords(lv_obj_t *o)
{
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    return {a.x1, a.y1, a.x2, a.y2};
}

lv_obj_t *Child(lv_obj_t *o, uint32_t i) { return lv_obj_get_child(o, static_cast<int32_t>(i)); }

// Where the screen's blocks stand, one JSON line a frame, for the gate-2 sheet's spacing overlays.
void SaveBoxes(const std::string &name)
{
    if (s_geo == nullptr) {
        return;
    }
    std::string json = "{\"name\":\"" + name + "\"";
    const auto box = [&](const std::string &key, lv_obj_t *o) {
        if (o == nullptr) {
            return;
        }
        for (lv_obj_t *up = o; up != nullptr; up = lv_obj_get_parent(up)) {
            if (lv_obj_has_flag(up, LV_OBJ_FLAG_HIDDEN)) {
                return;
            }
        }
        const Box b = Coords(o);
        json += ",\"" + key + "\":[" + N(b.x1) + "," + N(b.y1) + "," + N(b.x2) + "," + N(b.y2) + "]";
    };
    lv_obj_t *root = folloup::followups::Root();
    if (root != nullptr) {
        box("bar", Child(root, 0));
        box("title", Child(root, 1));
        box("footer", folloup::followups::Footer());
        if (const widgets::Timeline *t = folloup::followups::TimelineParts()) {
            box("counter", t->counter);
            box("counter_l", Child(t->counter, 1));
            box("lane", t->indicator.lane);
            box("lane_thumb", t->indicator.thumb);
            for (int i = 0; i < widgets::TimelineRows(*t); ++i) {
                lv_obj_t *row = widgets::TimelineRow(*t, i);
                if (!lv_obj_is_visible(row)) {
                    continue;
                }
                const std::string k = std::to_string(i);
                box("row_g" + k, row);
                box("check_g" + k, Child(row, 0));
                lv_obj_t *line = Child(row, 1);
                box("line_g" + k, line);
                box("icon_g" + k, Child(line, 0));
                box("time_g" + k, Child(line, 1));
                box("dot_g" + k, Child(line, 2));
                box("dur_g" + k, Child(line, 3));
                box("pin_g" + k, Child(line, 4));
                box("tag_g" + k, Child(line, 5));
                box("body_g" + k, Child(row, 2));
            }
        }
        box("empty", folloup::followups::EmptyState());
    }
    json += "}\n";
    std::fputs(json.c_str(), s_geo);
    std::fflush(s_geo);
}

void SaveFrame(const std::string &name)
{
    lv_obj_invalidate(lv_screen_active());
    lv_obj_invalidate(lv_layer_top());
    lv_refr_now(nullptr);
    SavePgm("build/host/followups/" + name + "_partial.pgm", true);
    SavePgm("build/host/followups/" + name + "_full.pgm", false);
    SaveBoxes(name);
}

// --- Helpers ---------------------------------------------------------------------------------------------------------------------------

constexpr int kRow = 79, kPitch = 91;

// Follow-ups in `variant`, built afresh through the router: Home under it, the screen on top, no ring.
void Open(folloup::FollowupsVariant variant)
{
    if (widgets::SelectSheetOpen()) widgets::CloseSelectSheet();
    if (widgets::DialogOpen()) widgets::CloseDialog();
    folloup::sticky::Close();
    folloup::Use(variant);
    router::PopToRoot();
    Settle();
    router::PushRoute("followups");
    Settle();
}

const widgets::Timeline &Tl() { return *folloup::followups::TimelineParts(); }

lv_obj_t *RowOf(int index) { return widgets::TimelineRow(Tl(), index); }

// The row focused and ringed as a press of UP or DOWN shows it.
void Ring(int index)
{
    lv_obj_t *row = RowOf(index);
    lv_group_focus_obj(row);
    lv_obj_add_state(row, LV_STATE_FOCUS_KEY);
    Settle();
}

void Unring(int index)
{
    lv_obj_remove_state(RowOf(index), LV_STATE_FOCUS_KEY);
}

lv_obj_t *Tile(size_t k) { return widgets::NavFooterTile(folloup::followups::Footer(), k); }

void Click(lv_obj_t *obj)
{
    lv_obj_send_event(obj, LV_EVENT_CLICKED, nullptr);
    Settle();
}

std::string TextOf(lv_obj_t *label) { return lv_label_get_text(label); }

// A row's parts, in the order the timeline makes them: the mark, the record line (glyph, time, dot, length, pin, tag), the words.
lv_obj_t *Mark(lv_obj_t *row) { return Child(row, 0); }
lv_obj_t *Line(lv_obj_t *row) { return Child(row, 1); }
lv_obj_t *TimeOf(lv_obj_t *row) { return Child(Line(row), 1); }
lv_obj_t *TagOf(lv_obj_t *row) { return Child(Line(row), 5); }
lv_obj_t *BodyOf(lv_obj_t *row) { return Child(row, 2); }

std::string CounterWords() { return TextOf(Child(Tl().counter, 1)); }

// --- A finger the test moves ---------------------------------------------------------------------------------------------------------

int s_px = 0, s_py = 0;
bool s_pdown = false;

void ReadPointer(lv_indev_t *, lv_indev_data_t *data)
{
    data->point.x = s_px;
    data->point.y = s_py;
    data->state = s_pdown ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

void ReadTick()
{
    s_ms += 33;  // the input's read period on this test's clock
    lv_timer_handler();
}

// The finger presses at (x, from_y), moves to to_y one read at a time in steps of `each` px, and lifts; LVGL then runs its own end of the drag.
void Drag(int x, int from_y, int to_y, int each)
{
    s_px = x;
    s_py = from_y;
    s_pdown = true;
    ReadTick();
    const int step = to_y < from_y ? -each : each;
    for (int y = from_y + step; step < 0 ? y >= to_y : y <= to_y; y += step) {
        s_py = y;
        ReadTick();
    }
    s_py = to_y;
    ReadTick();
    s_pdown = false;
    for (int i = 0; i < 6; ++i) {
        ReadTick();
    }
    Settle();
}

// --- The checks ----------------------------------------------------------------------------------------------------------------------

// Twelve recordings over four days: three pages of four, each row 414 by 79 on a 91 pitch, the days as the mock draws them.
void TestPages()
{
    Open(folloup::FollowupsVariant::kF1);
    Check(widgets::TimelineRows(Tl()) == 12, "F1 holds twelve recordings");
    Check(widgets::TimelinePages(Tl()) == 3, "F1 runs to three pages (" + N(widgets::TimelinePages(Tl())) + ")");
    // Page 1: Today's three and the first of Sat 28 Nov.
    const int want_y[4] = {182, 273, 364, 511};
    for (int i = 0; i < 4; ++i) {
        const Box b = Coords(RowOf(i));
        Check(b.x1 == 42 && b.x2 == 455 && b.W() == 414 && b.H() == kRow, "page 1, row " + N(i) + " is 414 by 79 at x 42 (" + N(b.W()) + " by " + N(b.H()) + ")");
        Check(b.y1 == want_y[i], "page 1, row " + N(i) + " stands at y " + N(want_y[i]) + " (" + N(b.y1) + ")");
    }
    Check(Coords(RowOf(1)).y1 - Coords(RowOf(0)).y1 == kPitch, "rows stand on a 91 px pitch: a row, and `step-gap` 12 under it");
    // The page's last row and its ring end above the counter.
    Check(Coords(RowOf(3)).y2 + 8 < Coords(Tl().counter).y1, "the last row's ring ends above the counter");
    Box counter = Coords(Tl().counter);
    Check(counter.x1 == 42 && counter.y1 == 674 && counter.W() == 414 && counter.H() == 32, "the counter band stands at (42, 674), 414 by 32");
    Check(CounterWords() == "1 of 12", "the counter says 1 of 12 (" + CounterWords() + ")");
    // Rows 0 to 3 are on the glass, row 4 is not.
    Check(lv_obj_is_visible(RowOf(3)) && !lv_obj_is_visible(RowOf(4)), "page 1 shows rows 0 to 3 and not row 4");
    // The record line's words and the tag, as the mock draws row 0.
    Check(TextOf(TimeOf(RowOf(0))) == "9:15 AM", "row 0's time is 9:15 AM");
    const std::string words0 = TextOf(BodyOf(RowOf(0)));
    Check(words0 == "Send Maya the revis...", "row 0's words are one line of 22 characters ending in the dots (" + words0 + ")");
    Check(Coords(TagOf(RowOf(0))).W() == 96 && Coords(TagOf(RowOf(1))).W() == 80, "the tags are 96 wide for To-do and 80 for Idea");
    // Mark: Today's third is completed and ticked, the others are not.
    Check(lv_obj_has_state(Mark(RowOf(2)), LV_STATE_CHECKED) && !lv_obj_has_state(Mark(RowOf(0)), LV_STATE_CHECKED), "Today's third is ticked, the first is not");
    const Box mark = Coords(Mark(RowOf(0)));
    Check(mark.W() == 24 && mark.H() == 24 && mark.x1 == 50 && mark.y1 == 194, "the box is 24 by 24 at (50, 194)");
    Check(lv_obj_get_group(Mark(RowOf(0))) == nullptr && !lv_obj_has_flag(Mark(RowOf(0)), LV_OBJ_FLAG_CLICKABLE), "the box is no stop and takes no touch");
    // Day headers are not stops and the rail stands on every day but the last.
    Check(widgets::TimelinePage(Tl()) == 0, "it opens on page 1");

    // Page 2 and 3, by focus.
    Ring(4);
    Check(widgets::TimelinePage(Tl()) == 1, "focus on row 4 turns to page 2");
    Check(CounterWords() == "5 of 12", "the counter follows the focus: 5 of 12 (" + CounterWords() + ")");
    Check(Coords(RowOf(4)).y1 == 182 && lv_obj_is_visible(RowOf(7)) && !lv_obj_is_visible(RowOf(3)), "page 2 stands row 4 first, at the top");
    Ring(9);
    Check(widgets::TimelinePage(Tl()) == 2 && CounterWords() == "10 of 12", "focus on row 9 turns to page 3 and says 10 of 12");
    Unring(9);
    Ring(0);
    Check(widgets::TimelinePage(Tl()) == 0, "focus back on row 0 turns back to page 1");
    Unring(0);
}

// A swipe up turns one page and takes the focus to its first recording; a swipe down turns back; at the first page nothing turns.
void TestSwipe()
{
    constexpr int kScrollLimit = 9;  // LVGL's own, a drag is this much short of the finger's travel (swipe_lvgl_test.cpp)
    Open(folloup::FollowupsVariant::kF1);
    Check(widgets::TimelinePage(Tl()) == 0 && lv_group_get_focused(lvgl_display::Group()) == RowOf(0), "page 1, the focus on the first recording");
    Drag(240, 540, 540 - (kScrollLimit + dt::kTouchSwipeDistance), 1);
    Check(widgets::TimelinePage(Tl()) == 1, "a swipe up turns to page 2 (" + N(widgets::TimelinePage(Tl())) + ")");
    Check(lv_group_get_focused(lvgl_display::Group()) == RowOf(4), "and the focus goes to page 2's first recording");
    Check(CounterWords() == "5 of 12", "the counter says 5 of 12 (" + CounterWords() + ")");
    Check(Coords(RowOf(4)).y1 == 182, "page 2 stands whole, its first row at the top");
    Drag(240, 300, 300 + (kScrollLimit + dt::kTouchSwipeDistance), 1);
    Check(widgets::TimelinePage(Tl()) == 0 && lv_group_get_focused(lvgl_display::Group()) == RowOf(0), "a swipe down turns back to page 1 and its first recording");
    Drag(240, 300, 300 + (kScrollLimit + dt::kTouchSwipeDistance), 1);
    Check(widgets::TimelinePage(Tl()) == 0, "a swipe down on the first page turns nothing");
    Check(Coords(RowOf(0)).y1 == 182, "and the page does not move");
    // A short drag turns nothing.
    Drag(240, 540, 540 - (kScrollLimit + 20), 4);
    Check(widgets::TimelinePage(Tl()) == 0, "a short drag turns nothing");
}

// The walk: every recording across every day, then the footer's five tiles, and nothing else is a stop.
void TestWalk()
{
    Open(folloup::FollowupsVariant::kF1);
    lv_group_t *g = lvgl_display::Group();
    Check(lv_group_get_obj_count(g) == 17, "seventeen stops: twelve recordings and five tiles (" + N(static_cast<int>(lv_group_get_obj_count(g))) + ")");
    for (uint32_t i = 0; i < lv_group_get_obj_count(g) && i < 17; ++i) {
        lv_obj_t *want = i < 12 ? RowOf(static_cast<int>(i)) : Tile(i - 12);
        Check(lv_group_get_obj_by_index(g, i) == want, "stop " + N(static_cast<int>(i)) + " is " + (i < 12 ? "a recording" : "a tile") + " in order");
    }
    Check(!lv_obj_has_state(RowOf(0), LV_STATE_FOCUS_KEY), "the first recording is focused with no ring: a screen opens ringless");
    // DOWN from page 1's last recording lands on page 2's first and turns the page.
    lv_group_focus_obj(RowOf(3));
    lv_group_focus_next(g);
    Settle();
    Check(lv_group_get_focused(g) == RowOf(4) && widgets::TimelinePage(Tl()) == 1, "DOWN from the last recording of a page turns the page");
    // UP from the first recording of page 2 goes back.
    lv_group_focus_prev(g);
    Settle();
    Check(lv_group_get_focused(g) == RowOf(3) && widgets::TimelinePage(Tl()) == 0, "UP from the first recording of page 2 turns back");
    // The ends wrap: from the last tile to the first recording, a page turn like any other.
    lv_group_focus_obj(RowOf(11));
    Settle();
    Check(widgets::TimelinePage(Tl()) == 2, "the last recording is on page 3");
    lv_group_focus_obj(Tile(4));
    lv_group_focus_next(g);
    Settle();
    Check(lv_group_get_focused(g) == RowOf(0) && widgets::TimelinePage(Tl()) == 0, "the last tile wraps to the first recording, on page 1");
    lv_group_focus_obj(RowOf(0));
}

// A recording's hit area: the drawn 414 by 79 and over `spacing.target` each way.
void TestHit()
{
    Open(folloup::FollowupsVariant::kF1);
    const Box b = Coords(RowOf(0));
    const lv_point_t inside = {(b.x1 + b.x2) / 2, (b.y1 + b.y2) / 2};
    Check(lv_obj_hit_test(RowOf(0), &inside), "a tap in the middle of a row is its own");
    Check(b.W() > dt::kSpacingTarget && b.H() > dt::kSpacingTarget, "a row is over spacing.target each way");
    const lv_point_t mark = {Coords(Mark(RowOf(0))).x1 + 4, Coords(Mark(RowOf(0))).y1 + 4};
    Check(lv_obj_hit_test(RowOf(0), &mark), "a tap on the box is the row's: the box has no hit area of its own");
}

// The words of option `i` of the sheet that is open, in its group.
std::string OptionWords(lv_group_t *g, uint32_t i)
{
    return TextOf(Child(Child(lv_group_get_obj_by_index(g, i), 0), 0));
}

// Delete asks first, opens on Cancel, and Cancel changes nothing; accepted, the row leaves and the focus lands on the next. Continues TestActions.
void TestDelete()
{
    lv_group_t *g = nullptr;
    // Delete asks first, opens on Cancel, and Cancel changes nothing.
    Ring(5);
    Click(RowOf(5));
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 2));
    Check(widgets::DialogOpen() && !widgets::SelectSheetOpen(), "Delete opens the dialog and closes the sheet");
    g = lvgl_display::Group();
    Check(lv_group_get_obj_count(g) == 2, "the dialog's stops are Cancel and Delete");
    Check(lv_group_get_focused(g) == lv_group_get_obj_by_index(g, 0), "the dialog opens on Cancel");
    Click(lv_group_get_obj_by_index(g, 0));
    Check(!widgets::DialogOpen() && widgets::TimelineRows(Tl()) == 12, "Cancel closes it and the recording stays");
    Check(lv_group_get_focused(lvgl_display::Group()) == RowOf(5), "focus is back on the recording");
    // Delete goes through: the row leaves, the counter counts eleven and the focus lands on the next.
    Click(RowOf(5));
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 2));
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 1));
    Check(!widgets::DialogOpen() && widgets::TimelineRows(Tl()) == 11, "Delete removes the recording (" + N(widgets::TimelineRows(Tl())) + " left)");
    Check(folloup::Followups().days[1].count == 3, "the day keeps its other three");
    Check(lv_group_get_obj_count(lvgl_display::Group()) == 16, "sixteen stops: eleven recordings and five tiles");
    Check(lv_group_get_focused(lvgl_display::Group()) == RowOf(5), "the focus lands on the recording that took its place");
    Check(CounterWords() == "6 of 11", "the counter counts eleven (" + CounterWords() + ")");
}

// The actions: Open, Mark complete or Mark incomplete, Delete.
void TestActions()
{
    Open(folloup::FollowupsVariant::kF1);
    // OK on an open recording: the sheet, its title the day and the time, and three options with Cancel alone.
    Click(RowOf(0));
    Check(widgets::SelectSheetOpen(), "OK on a recording opens the actions sheet");
    lv_group_t *g = lvgl_display::Group();
    Check(lv_group_get_obj_count(g) == 4, "the sheet's stops are its three options and Cancel (" + N(static_cast<int>(lv_group_get_obj_count(g))) + ")");
    const auto option_words = [&](uint32_t i) { return OptionWords(g, i); };
    Check(option_words(0) == "Open" && option_words(1) == "Mark complete" && option_words(2) == "Delete",
          "the options are Open, Mark complete, Delete (" + option_words(0) + ", " + option_words(1) + ", " + option_words(2) + ")");
    Check(lv_group_get_focused(g) == lv_group_get_obj_by_index(g, 0), "the sheet opens on Open");
    // The sheet stands at y 392: three options, no foot legend.
    lv_obj_t *box = Child(lv_screen_active(), lv_obj_get_child_count(lv_screen_active()) - 1);
    Check(Coords(box).y1 == 392, "the sheet's top stands at 392 (" + N(Coords(box).y1) + ")");
    // Mark complete: the sheet closes, the box is ticked, the row keeps its place and the focus.
    lv_obj_t *row_before = RowOf(0);
    Click(lv_group_get_obj_by_index(g, 1));
    Check(RowOf(0) == row_before, "the row is the same object after Mark complete: it changed in place, nothing was rebuilt");
    Check(!widgets::SelectSheetOpen(), "choosing an option closes the sheet");
    Check(folloup::Followups().days[0].items[0].checked, "Mark complete sets the recording's completed flag");
    Check(widgets::TimelineRows(Tl()) == 12, "a completed follow-up stays in the list");
    Check(lv_obj_has_state(Mark(RowOf(0)), LV_STATE_CHECKED), "and its box is ticked");
    Check(lv_group_get_focused(lvgl_display::Group()) == RowOf(0), "focus is back on the row");
    Check(Coords(RowOf(0)).y1 == 182 && CounterWords() == "1 of 12", "nothing moved and the counter still counts it");
    // On a completed recording the second option reads Mark incomplete and puts it back.
    Click(RowOf(0));
    g = lvgl_display::Group();
    Check(option_words(1) == "Mark incomplete", "on a completed follow-up the second option reads Mark incomplete (" + option_words(1) + ")");
    Click(lv_group_get_obj_by_index(g, 1));
    Check(!folloup::Followups().days[0].items[0].checked && !lv_obj_has_state(Mark(RowOf(0)), LV_STATE_CHECKED), "Mark incomplete unticks it");
    // Cancel closes with nothing changed.
    Click(RowOf(1));
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 3));
    Check(!widgets::SelectSheetOpen() && !folloup::Followups().days[0].items[1].checked, "Cancel closes the sheet with nothing changed");
    // Open opens the details once that screen is built: until then it ticks and opens nothing.
    Click(RowOf(0));
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 0));
    Check(router::Depth() == 2 && !widgets::SelectSheetOpen(), "Open does nothing while the details screen is not built");
    TestDelete();
    Open(folloup::FollowupsVariant::kF1);  // F1 again
}

std::string ToastWords() { return widgets::ToastNow().words != nullptr ? TextOf(widgets::ToastNow().words) : std::string("(no toast)"); }

// Each refusal of Delete and of Mark complete or Mark incomplete: an error toast in the words that say why, the error sound once and no other, the page and the model as they were, and the focus
// back on the recording, in the pattern of Notes' and To-dos' (FOLLOUP_UI_PORT §5, the person's yes of 2026-12-21).
void TestRefusedWrites()
{
    struct Row {
        folloup::FollowupsVariant variant;
        int index;
        uint32_t option;  // 1 Mark complete or Mark incomplete, 2 Delete
        const char *words;
        const char *frame;
    };
    const char *kNothing = "No SD card, so nothing changed. Insert one and try again.";
    const Row rows[] = {
        {folloup::FollowupsVariant::kF5, 4, 2, "Couldn\xE2\x80\x99t delete the follow-up. Try again.", "f5_delete_failed"},
        {folloup::FollowupsVariant::kF6, 4, 1, "Couldn\xE2\x80\x99t mark complete. Try again.", "f6_complete_failed"},
        {folloup::FollowupsVariant::kF6, 2, 1, "Couldn\xE2\x80\x99t mark incomplete. Try again.", "f6_incomplete_failed"},
        {folloup::FollowupsVariant::kF7, 4, 2, "Couldn\xE2\x80\x99t delete: no SD card. Insert one and try again.", "f7_delete_nocard"},
        {folloup::FollowupsVariant::kF7, 4, 1, kNothing, "f7_complete_nocard"},
        {folloup::FollowupsVariant::kF7, 2, 1, kNothing, "f7_incomplete_nocard"},
    };
    for (const Row &row : rows) {
        Open(row.variant);
        Check(widgets::TimelineRows(Tl()) == 12, std::string(row.frame) + ": the page opens on F1's twelve recordings");
        const int bad0 = s_error, ok0 = s_success;
        const bool ticked = lv_obj_has_state(Mark(RowOf(row.index)), LV_STATE_CHECKED);
        const std::string id = folloup::Followups().days[row.index < 4 ? 0 : 1].items[row.index < 4 ? row.index : row.index - 3].recording_id;
        Ring(row.index);
        Click(RowOf(row.index));
        Click(lv_group_get_obj_by_index(lvgl_display::Group(), row.option));
        if (row.option == 2) {
            Check(widgets::DialogOpen(), std::string(row.frame) + ": Delete asks first");
            Click(lv_group_get_obj_by_index(lvgl_display::Group(), 1));
        }
        Check(!widgets::SelectSheetOpen() && !widgets::DialogOpen(), std::string(row.frame) + ": the sheet and the dialog have closed");
        Check(widgets::ToastShowing() && ToastWords() == row.words && s_error == bad0 + 1 && s_success == ok0,
              std::string(row.frame) + ": the error toast says \"" + row.words + "\", with the error sound once (" + ToastWords() + ")");
        Check(widgets::TimelineRows(Tl()) == 12 && folloup::Followups().day_count == 4 && folloup::Followups().days[0].count == 3 &&
                  lv_obj_has_state(Mark(RowOf(row.index)), LV_STATE_CHECKED) == ticked && CounterWords() == N(row.index + 1) + " of 12",
              std::string(row.frame) + ": the page and the model are as they were");
        Check(lv_group_get_focused(lvgl_display::Group()) == RowOf(row.index), std::string(row.frame) + ": the focus is back on the recording");
        Check(std::string(folloup::Followups().days[row.index < 4 ? 0 : 1].items[row.index < 4 ? row.index : row.index - 3].recording_id) == id,
              std::string(row.frame) + ": the same recording stands where it did");
        SaveFrame(row.frame);
        int chars = 0;
        for (const char *c = row.words; *c != '\0'; ++c) {
            chars += (static_cast<unsigned char>(*c) & 0xC0) != 0x80;  // a character, not a byte: the curly apostrophe is three
        }
        Check(chars <= 60, std::string(row.frame) + ": the sentence is " + N(chars) + " characters, within the 60 a toast holds");
    }
}

// A recording gone from the model while its sheet is open: Mark complete is answered in the picked option's words, never with silence; the card is in, so no-card would be untrue.
void TestRefusedGone()
{
    for (const bool done : {false, true}) {
        Open(folloup::FollowupsVariant::kF1);
        const int bad0 = s_error, ok0 = s_success;
        const int index = done ? 2 : 0;  // F1's third is completed
        Ring(index);
        Click(RowOf(index));
        const std::string id = folloup::Followups().days[0].items[index].recording_id;
        folloup::DeleteFollowup(id.c_str());  // behind the screen's back: its rows still show it
        Click(lv_group_get_obj_by_index(lvgl_display::Group(), 1));
        const std::string want = done ? "Couldn\xE2\x80\x99t mark incomplete. Try again." : "Couldn\xE2\x80\x99t mark complete. Try again.";
        Check(widgets::ToastShowing() && ToastWords() == want && s_error == bad0 + 1 && s_success == ok0,
              std::string(done ? "Mark incomplete" : "Mark complete") + " on a recording the model no longer has: the option's error (" + ToastWords() + ")");
        Check(widgets::TimelineRows(Tl()) == 12 && lv_obj_has_state(Mark(RowOf(index)), LV_STATE_CHECKED) == done, "the page is as it was");
    }
}

// A write that goes through tells nothing: the toast stays out and no sound plays (the page's own change is the answer).
void TestTakenWriteTellsNothing()
{
    Open(folloup::FollowupsVariant::kF1);
    const int bad0 = s_error, ok0 = s_success;
    Ring(0);
    Click(RowOf(0));
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 1));
    Check(!widgets::ToastShowing() && s_error == bad0 && s_success == ok0, "a Mark complete the model takes tells no news and sounds nothing");
    Open(folloup::FollowupsVariant::kF1);
}

void TestRefusals()
{
    TestRefusedWrites();
    TestRefusedGone();
    TestTakenWriteTellsNothing();
}

// Deleting down to nothing: the last recording of the list, then each that is left, and where the focus lands.
void TestDeleteLast()
{
    Open(folloup::FollowupsVariant::kF4);  // four recordings over two days
    const auto delete_row = [](int index) {
        Ring(index);
        Click(RowOf(index));
        Click(lv_group_get_obj_by_index(lvgl_display::Group(), 2));
        Click(lv_group_get_obj_by_index(lvgl_display::Group(), 1));
    };
    delete_row(3);  // the last recording, the other year's only one: its day goes too
    Check(widgets::TimelineRows(Tl()) == 3 && folloup::Followups().day_count == 1, "the last recording and its day go (" + N(widgets::TimelineRows(Tl())) + " left)");
    Check(lv_group_get_focused(lvgl_display::Group()) == RowOf(2), "the focus lands on the new last recording");
    Check(lv_obj_has_state(RowOf(2), LV_STATE_FOCUS_KEY), "and keeps the ring it had");
    delete_row(2);
    delete_row(1);
    Check(lv_group_get_focused(lvgl_display::Group()) == RowOf(0), "deleting from the end, the focus lands on the one before each time");
    delete_row(0);  // the only one left
    Check(widgets::TimelineRows(Tl()) == 0 && !lv_obj_has_flag(folloup::followups::EmptyState(), LV_OBJ_FLAG_HIDDEN), "the last follow-up gone: the empty state shows");
    lv_obj_t *focused = lv_group_get_focused(lvgl_display::Group());
    int which = -1;
    for (int k = 0; k < 5; ++k) {
        if (focused == Tile(k)) which = k;
    }
    Check(focused == Tile(0), "and the focus lands on the footer's first tile, the only stops left (" + N(which) + ")");
    Check(lv_group_get_obj_count(lvgl_display::Group()) == 5, "five stops");
    Open(folloup::FollowupsVariant::kF1);
}

// The empty and no-card states: the pin and one line, no header, no rail, no counter; the mic slashed with no card.
void TestEmpty()
{
    Open(folloup::FollowupsVariant::kF2);
    lv_obj_t *empty = folloup::followups::EmptyState();
    Check(!lv_obj_has_flag(empty, LV_OBJ_FLAG_HIDDEN) && lv_obj_has_flag(Tl().frame, LV_OBJ_FLAG_HIDDEN), "no follow-ups: the empty state shows and the timeline does not");
    Check(TextOf(Child(empty, 1)) == "No follow-ups yet", "the empty words are 'No follow-ups yet'");
    Check(std::string(folloup::words::kNoFollowups) == "No follow-ups yet" && std::string(folloup::words::kNoCard) == "No SD card" &&
              std::string(folloup::words::kTranscribing) == "Transcribing\xE2\x80\xA6" && std::string(folloup::words::kNoTranscript) == "No transcript",
          "the shared words are the approved table's, in one place");
    const Box pin = Coords(Child(empty, 0));
    Check(pin.W() == 42 && pin.H() == 56 && pin.x1 == 219 && pin.y1 == 347, "the pin is 42 by 56 at (219, 347): the 64 px art box, centred on the band");
    const Box words = Coords(Child(empty, 1));
    Check(words.y1 == 415, "the line stands step-gap under the pin (" + N(words.y1) + ")");
    Check(lv_group_get_obj_count(lvgl_display::Group()) == 5, "only the five tiles are stops");
    SaveFrame("empty");
    Open(folloup::FollowupsVariant::kF3);
    Check(TextOf(Child(folloup::followups::EmptyState(), 1)) == "No SD card", "no card: the words are 'No SD card'");
    lv_obj_t *mic = Child(folloup::followups::Footer(), 0);
    Check(static_cast<const lv_image_dsc_t *>(lv_image_get_src(Child(mic, 0)))->header.w == 37, "no card: the mic is the slashed one (37 wide)");
    SaveFrame("nocard");
    Open(folloup::FollowupsVariant::kF1);
}

// The Sticky tile opens the overlay over Follow-ups and Close gives the buttons back to it.
void TestStickyTile()
{
    Open(folloup::FollowupsVariant::kF1);
    lv_group_focus_obj(Tile(3));
    Click(Tile(3));
    Check(folloup::sticky::IsOpen() && router::OverlayOpen(), "the footer's Sticky tile opens the overlay");
    Check(router::Depth() == 2, "the overlay is no screen: the stack is as it was");
    Click(folloup::sticky::PartsOpen().close);
    Check(!folloup::sticky::IsOpen() && !router::OverlayOpen(), "Close closes it");
    Check(lv_group_get_focused(lvgl_display::Group()) == Tile(3), "focus goes back to the footer's Sticky tile");
}

// 999 of 999: the counter's widest fits its band and the timeline pages 999 recordings.
void TestWidestCounter()
{
    static widgets::TimelineItem items[999];
    for (widgets::TimelineItem &item : items) {
        item = {false, "10:42 AM", "10 s", "To-do", true, false, "Send Maya the revised budget by Friday"};
    }
    const widgets::TimelineDay day = {"Wed 26 Nov 2025", items, 999};
    widgets::TimelineConfig config{};
    config.continued_word = "continued";
    lv_obj_t *root = lv_screen_active();
    widgets::Timeline t = widgets::MakeTimeline(root, config);
    lv_mem_monitor_t before, after;
    lv_mem_monitor(&before);
    widgets::SetTimeline(t, &day, 1, 998);
    Settle();
    lv_mem_monitor(&after);
    const size_t used = (before.free_size > after.free_size ? before.free_size - after.free_size : 0);
    std::printf("followups test: 999 rows cost %zu bytes of LVGL's heap on the host, %zu a row (64-bit pointers; the board's are half as wide)\n", used, used / 999);
    Check(widgets::TimelineRows(t) == 999 && widgets::TimelinePages(t) == 200, "999 recordings page to 200, five a page under one header (" + N(widgets::TimelinePages(t)) + ")");
    lv_obj_t *words = Child(t.counter, 1);
    Check(TextOf(words) == "999 of 999", "the counter says 999 of 999 (" + TextOf(words) + ")");
    Check(Coords(words).x2 + 1 <= Coords(t.counter).x2, "the widest counter fits its band");
    lv_obj_delete(t.frame);
    Settle();
}

// Every state the draft draws, to build/host/followups for the gate-2 sheet.
void SaveStates()
{
    // Pages 1, 2 and 3, the ring on a recording.
    Open(folloup::FollowupsVariant::kF1);
    Ring(0);
    SaveFrame("p1");
    Ring(2);
    SaveFrame("p1_done");
    Ring(3);
    SaveFrame("p1_last");
    Ring(4);
    SaveFrame("p2");
    Ring(9);
    SaveFrame("p3");
    // The actions sheet on an open recording, and on a completed one.
    Ring(0);
    Click(RowOf(0));
    if (lv_obj_t *fo = lv_group_get_focused(lvgl_display::Group())) lv_obj_add_state(fo, LV_STATE_FOCUS_KEY);
    Settle();
    SaveFrame("sheet");
    widgets::CloseSelectSheet();
    Settle();
    Ring(2);
    Click(RowOf(2));
    if (lv_obj_t *fo = lv_group_get_focused(lvgl_display::Group())) lv_obj_add_state(fo, LV_STATE_FOCUS_KEY);
    Settle();
    SaveFrame("sheet_done");
    widgets::CloseSelectSheet();
    Settle();
    // Delete asks first.
    Ring(0);
    Click(RowOf(0));
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 2));
    if (lv_obj_t *fo = lv_group_get_focused(lvgl_display::Group())) lv_obj_add_state(fo, LV_STATE_FOCUS_KEY);
    Settle();
    SaveFrame("dialog");
    widgets::CloseDialog();
    Settle();
    // The extremes.
    Open(folloup::FollowupsVariant::kF4);
    Ring(0);
    SaveFrame("f4");
    Ring(1);
    SaveFrame("f4_done");
    // The longest actions title: the other year's day and a time, over the 432 px the sheet's title has. Not in the draft; its frame is kept to look at.
    Ring(3);
    Click(RowOf(3));
    if (lv_obj_t *fo = lv_group_get_focused(lvgl_display::Group())) lv_obj_add_state(fo, LV_STATE_FOCUS_KEY);
    Settle();
    lv_obj_t *box = Child(lv_screen_active(), lv_obj_get_child_count(lv_screen_active()) - 1);
    const std::string title = TextOf(Child(Child(box, 0), 0));
    std::printf("followups test: the actions title for \"Wed 26 Nov 2025, 11:30 AM\" reads \"%s\" (%d px of 432)\n", title.c_str(),
                (int)lv_obj_get_width(Child(Child(box, 0), 0)));
    SaveFrame("f4_last_sheet");
    widgets::CloseSelectSheet();
    Settle();
    Open(folloup::FollowupsVariant::kF1);
}

// --- The live list (FOLLOUP_UI_PORT §19, the lists): a stand-in for live_model's hook ---

using FB = folloup::FollowupBody;
constexpr folloup::FollowupItem kLiveA = {"live-a", "9:15 AM", "8 s", "To-do", "", true, FB::kNone, false};
constexpr folloup::FollowupItem kLiveB = {"live-b", "8:00 AM", "5 s", "Note", "", true, FB::kNone, false};
constexpr folloup::FollowupItem kLiveNew = {"live-new", "10:00 AM", "3 s", "Idea", "", true, FB::kNone, false};
constexpr folloup::FollowupItem kLiveTwo[] = {kLiveA, kLiveB};
constexpr folloup::FollowupItem kLiveThree[] = {kLiveNew, kLiveA, kLiveB};
constexpr folloup::FollowupDay kLiveDayTwo[] = {{"Today", kLiveTwo, 2}};
constexpr folloup::FollowupDay kLiveDayThree[] = {{"Today", kLiveThree, 3}};
const folloup::FollowupsData kLiveBefore = {true, kLiveDayTwo, 1};
const folloup::FollowupsData kLiveAfter = {true, kLiveDayThree, 1};
const folloup::FollowupsData kLiveNoCard = {false, nullptr, 0};
constexpr folloup::FollowupDay kLiveDayB[] = {{"Today", &kLiveB, 1}};
const folloup::FollowupsData kLiveOnlyB = {true, kLiveDayB, 1};
const folloup::FollowupsData *s_live = &kLiveBefore;
folloup::FollowupWrite s_live_answer = folloup::FollowupWrite::kDone;

const folloup::FollowupsData &LiveRead() { return *s_live; }
folloup::FollowupWrite LiveComplete(const char *, bool) { return s_live_answer; }
folloup::FollowupWrite LiveRemove(const char *) { return s_live_answer; }
constexpr folloup::LiveFollowups kLiveHook = {LiveRead, LiveComplete, LiveRemove};

// The list read again under the screen — a new recording above the focused one — keeps the focus on its recording,
// not on its old place. Then the card goes while a recording's sheet is open: the list is read again with no card, and
// Mark complete on the recording gone from it says no card, as the model answers, never "Try again".
void TestLive()
{
    folloup::SetLiveFollowups(&kLiveHook);
    s_live = &kLiveBefore;
    Open(folloup::FollowupsVariant::kF1);
    Check(widgets::TimelineRows(Tl()) == 2, "live: the hook's two rows, not F1's");
    Ring(1);  // live-b
    s_live = &kLiveAfter;
    folloup::followups::Reload();
    Check(widgets::TimelineRows(Tl()) == 3 && lv_group_get_focused(lvgl_display::Group()) == RowOf(2),
          "live: a row added above, the focus stays on live-b, now the third");

    Ring(1);  // live-a
    Click(RowOf(1));
    s_live = &kLiveNoCard;
    s_live_answer = folloup::FollowupWrite::kNoCard;
    folloup::followups::Reload();
    const int bad0 = s_error;
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 1));
    Check(widgets::ToastShowing() && ToastWords() == "No SD card, so nothing changed. Insert one and try again." &&
              s_error == bad0 + 1,
          "live: Mark complete after the card went says no card (" + ToastWords() + ")");
    s_live_answer = folloup::FollowupWrite::kDone;
    folloup::SetLiveFollowups(nullptr);
    Open(folloup::FollowupsVariant::kF1);
}

// The list changed under the actions sheet: nothing is drawn while it stands, so the rows stay the ones it was opened
// on; Cancel closes it and the new list is drawn at once, on LVGL's task. Then the focused recording goes from the
// list: the focus lands on the row in its place.
void TestLiveCovered()
{
    folloup::SetLiveFollowups(&kLiveHook);
    s_live = &kLiveAfter;
    Open(folloup::FollowupsVariant::kF1);
    Ring(1);  // live-a
    Click(RowOf(1));
    Check(widgets::SelectSheetOpen(), "live: the sheet opens on live-a");
    s_live = &kLiveBefore;
    Check(!folloup::followups::ListChanged() && widgets::TimelineRows(Tl()) == 3,
          "live: the list changed under the sheet: nothing drawn, its three rows stand");
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 3));  // Cancel
    Check(!widgets::SelectSheetOpen() && widgets::TimelineRows(Tl()) == 2 && !folloup::followups::ShowIfStale(),
          "live: Cancel closes it and the two rows are drawn at once, once");

    Ring(0);  // live-a, now the first
    s_live = &kLiveAfter;
    folloup::followups::Reload();
    Ring(1);  // live-a again
    s_live = &kLiveOnlyB;
    folloup::followups::Reload();
    Check(widgets::TimelineRows(Tl()) == 1 && lv_group_get_focused(lvgl_display::Group()) == RowOf(0),
          "live: the focused recording gone, the focus on the last row left");
    folloup::SetLiveFollowups(nullptr);
    Open(folloup::FollowupsVariant::kF1);
}

// LVGL, the keys, a finger, the router and Home as the shell builds them, and the feature's route; false when any
// part did not start.
bool Start()
{
    lv_init();
    constexpr size_t kPool = 60 * 1024, kPools = 128;
    alignas(16) static uint8_t heap[kPool * kPools];
    for (size_t i = 0; i < kPools; ++i) {
        if (lv_mem_add_pool(heap + i * kPool, kPool) == nullptr) {
            std::printf("followups test: LVGL took no more memory\n");
            return false;
        }
    }
    lv_tick_set_cb(Ticks);
    lv_display_t *display = lv_display_create(kW, kH);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_L8);
    lv_display_set_buffers(display, s_l8, nullptr, sizeof s_l8, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(display, Flush);
    lv_display_set_theme(display, nullptr);
    s_keys = lv_indev_create();
    lv_indev_set_type(s_keys, LV_INDEV_TYPE_KEYPAD);
    lv_indev_set_read_cb(s_keys, [](lv_indev_t *, lv_indev_data_t *data) { data->state = LV_INDEV_STATE_RELEASED; });
    s_bound = lv_group_create();
    lv_group_set_default(s_bound);
    lv_indev_set_group(s_keys, s_bound);
    lv_indev_t *finger = lv_indev_create();
    lv_indev_set_type(finger, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(finger, ReadPointer);
    if (ui::Start() != ESP_OK || router::Init() != ESP_OK) {
        std::printf("followups test: ui or the router did not start\n");
        return false;
    }
    // Home as the shell builds it, and the feature's one route, as its boot step registers it.
    app_hooks::OnHomeBuilt(folloup::home::Build);
    app_hooks::OnHomeEntered(folloup::home::Enter);
    app_hooks::Seal();
    if (router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)) != ESP_OK) {
        std::printf("followups test: home did not build\n");
        return false;
    }
    static const router::Route kRoutes[] = {{"followups", router::NoParam<folloup::followups::Make>}};
    router::AddRoutes({kRoutes, 1});
    Settle();
    return true;
}

}  // namespace

int main()
{
    if (!Start()) {
        return 1;
    }
    mkdir("build/host/followups", 0755);
    s_geo = std::fopen("build/host/followups/geometry.jsonl", "w");
    TestPages();
    TestWalk();
    TestSwipe();
    TestHit();
    TestActions();
    TestRefusals();
    TestDeleteLast();
    TestEmpty();
    TestStickyTile();
    SaveStates();
    TestWidestCounter();
    TestLive();
    TestLiveCovered();
    if (s_geo != nullptr) {
        std::fclose(s_geo);
    }
    std::printf("followups test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
