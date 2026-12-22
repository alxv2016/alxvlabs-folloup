// Host test of To-dos (components/folloup/todos.cpp) on LVGL's real objects, the real fonts, the real widgets, the real router and the kit's Toast, on the computer with no
// board: every state the approved mock draws — the first page with the ring on a to-do, a done to-do, a pinned to-do, an audio-only to-do, the second page with its continued
// day, the actions sheet on a to-do that is open and on one that is done, Delete asking first, the done toast, the wait toast, the empty state — each drawn as the glass
// draws it, partial and full, to build/host/todos/*.pgm for the gate-2 sheet beside the approved mock, and what must hold of them: nine to-dos over three days, the rows with
// their 24 px box (done ticked, in place, never greyed), the pin only on a follow-up, the walk, the four actions and what each does to the mock model (Follow up and Remove
// follow-up set and clear the pin, Mark complete and Mark incomplete set and clear the done flag, each keeps the kind and the place; Delete asks first and opens on
// Cancel), each outcome's toast with its sound, each refusal, the transcription's wait and outcomes, the empty and no-card words and the slashed mic (FOLLOUP_UI_PORT §12).
// host-sources: components/ui/ui.cpp components/ui/line_box.cpp components/ui/keyline.cpp components/ui/fonts/bitcount/*.c components/widgets/marks/*.c components/widgets/src/*.cpp components/widgets/src/internal/*.cpp components/router/router.cpp components/router/overlays.cpp components/router/focus.cpp components/router/touch.cpp components/router/routes.cpp components/router/screen.cpp components/router/status.cpp components/app_hooks/app_hooks.cpp components/app_shell/screen_home.cpp components/folloup/home.cpp components/folloup/footer.cpp components/folloup/sticky.cpp components/folloup/card.cpp components/folloup/todos.cpp components/folloup/timeline_page.cpp components/folloup/news.cpp components/folloup/mock_model.cpp
// Build and run: bash tests/host/run.sh todos_lvgl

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
#include "../../components/folloup/footer.h"
#include "../../components/folloup/home.h"
#include "../../components/folloup/mock_model.h"
#include "../../components/folloup/news.h"
#include "../../components/folloup/sticky.h"
#include "../../components/folloup/timeline_page.h"
#include "../../components/folloup/todos.h"
#include "../../components/folloup/words.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"

namespace dt = design_tokens;
namespace fn = folloup::todos;

// --- The stand-ins for lvgl_display's side ----------------------------------------------------------------------------------------

namespace {
lv_indev_t *s_keys = nullptr;
lv_group_t *s_bound = nullptr;
uint32_t s_ms = 0;
void (*s_key_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
int s_success = 0, s_error = 0;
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
void SetKeyReadHook(void (*hook)(lv_indev_t *, lv_indev_data_t *)) { s_key_hook = hook; }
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
std::string TextOf(lv_obj_t *label) { return lv_label_get_text(label); }
bool Hidden(lv_obj_t *o) { return lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN); }

// The boxes of one frame as one JSON line, for the gate-2 sheet's spacing overlays: a part that is hidden, or stands in a hidden one, is left out.
struct Boxes {
    std::string json;
    void Add(const std::string &key, lv_obj_t *o)
    {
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
    }
};

// A row's parts, in the order the timeline makes them: the box, the record line, the words.
void AddRows(Boxes &boxes, const widgets::Timeline &t)
{
    boxes.Add("counter", t.counter);
    boxes.Add("counter_l", Child(t.counter, 1));
    boxes.Add("lane", t.indicator.lane);
    boxes.Add("lane_thumb", t.indicator.thumb);
    for (int i = 0; i < widgets::TimelineRows(t); ++i) {
        lv_obj_t *row = widgets::TimelineRow(t, i);
        if (!lv_obj_is_visible(row)) {
            continue;
        }
        const std::string k = std::to_string(i);
        lv_obj_t *line = Child(row, 1);
        boxes.Add("row_g" + k, row);
        boxes.Add("mark_g" + k, Child(row, 0));
        boxes.Add("line_g" + k, line);
        boxes.Add("icon_g" + k, Child(line, 0));
        boxes.Add("time_g" + k, Child(line, 1));
        boxes.Add("dot_g" + k, Child(line, 2));
        boxes.Add("dur_g" + k, Child(line, 3));
        boxes.Add("pin_g" + k, Child(line, 4));
        boxes.Add("tag_g" + k, Child(line, 5));
        boxes.Add("body_g" + k, Child(row, 2));
    }
}

void SaveBoxes(const std::string &name)
{
    lv_obj_t *root = fn::Root();
    if (s_geo == nullptr || root == nullptr) {
        return;
    }
    Boxes boxes{"{\"name\":\"" + name + "\""};
    boxes.Add("bar", Child(root, 0));
    boxes.Add("title", Child(root, 1));
    boxes.Add("footer", fn::Footer());
    if (const widgets::Timeline *t = fn::TimelineParts()) {
        AddRows(boxes, *t);
    }
    lv_obj_t *empty = fn::EmptyState();
    boxes.Add("empty", empty);
    boxes.Add("empty_icon", empty != nullptr ? Child(empty, 0) : nullptr);
    boxes.Add("empty_words", empty != nullptr ? Child(empty, 1) : nullptr);
    // The sheet or the dialog is the screen's last child; it covers what stands under it, so the gate-2 overlays leave that out.
    if (widgets::SelectSheetOpen() || widgets::DialogOpen()) {
        lv_obj_t *top = Child(lv_screen_active(), lv_obj_get_child_count(lv_screen_active()) - 1);
        if (Coords(top).W() >= kW && lv_obj_get_child_count(top) > 0) {  // the dialog's catcher fills the glass; its box is the first child
            top = Child(top, 0);
        }
        boxes.Add("overlay", top);
    }
    const widgets::ToastParts toast = widgets::ToastNow();
    boxes.Add("toast", toast.box);
    boxes.Add("toast_mark", toast.mark);
    boxes.Add("toast_words", toast.words);
    boxes.json += "}\n";
    std::fputs(boxes.json.c_str(), s_geo);
    std::fflush(s_geo);
}

void SaveFrame(const std::string &name)
{
    lv_obj_invalidate(lv_screen_active());
    lv_obj_invalidate(lv_layer_top());
    lv_refr_now(nullptr);
    SavePgm("build/host/todos/" + name + "_partial.pgm", true);
    SavePgm("build/host/todos/" + name + "_full.pgm", false);
    SaveBoxes(name);
}

// --- Helpers ---------------------------------------------------------------------------------------------------------------------------

constexpr int kRow = 79, kPitch = 91;
using folloup::TodosVariant;
using folloup::TodoWrite;

// To-dos in `variant`, built afresh through the router: Home under it, the screen on top, no ring.
void Open(TodosVariant variant)
{
    if (widgets::SelectSheetOpen()) widgets::CloseSelectSheet();
    if (widgets::DialogOpen()) widgets::CloseDialog();
    folloup::sticky::Close();
    folloup::Use(variant);
    router::PopToRoot();
    Settle();
    router::PushRoute("todos");
    Settle();
}

const widgets::Timeline &Tl() { return *fn::TimelineParts(); }
lv_obj_t *RowOf(int index) { return widgets::TimelineRow(Tl(), index); }
lv_obj_t *Tile(size_t k) { return widgets::NavFooterTile(fn::Footer(), k); }
int Rows() { return widgets::TimelineRows(Tl()); }
lv_group_t *G() { return lvgl_display::Group(); }

// The row focused and ringed as a press of UP or DOWN shows it.
void Ring(int index)
{
    lv_obj_t *row = RowOf(index);
    lv_group_focus_obj(row);
    lv_obj_add_state(row, LV_STATE_FOCUS_KEY);
    Settle();
}

void Click(lv_obj_t *obj)
{
    lv_obj_send_event(obj, LV_EVENT_CLICKED, nullptr);
    Settle();
}

// A button goes down and up: the two reads the router's hook sees, as the shell feeds them.
void KeyDown()
{
    for (const bool down : {true, false}) {
        lv_indev_data_t data{};
        data.state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
        s_key_hook(s_keys, &data);
    }
    Settle();
}

// A row's parts: the box first, then the record line (glyph, time, dot, length, pin, tag) and the words.
lv_obj_t *Mark(lv_obj_t *row) { return Child(row, 0); }
lv_obj_t *Line(lv_obj_t *row) { return Child(row, 1); }
lv_obj_t *TimeOf(lv_obj_t *row) { return Child(Line(row), 1); }
lv_obj_t *PinOf(lv_obj_t *row) { return Child(Line(row), 4); }
lv_obj_t *TagOf(lv_obj_t *row) { return Child(Line(row), 5); }
std::string TagWords(lv_obj_t *row) { return TextOf(Child(TagOf(row), 0)); }
lv_obj_t *BodyOf(lv_obj_t *row) { return Child(row, 2); }
bool Pinned(int index) { return !Hidden(PinOf(RowOf(index))); }
bool Ticked(int index) { return lv_obj_has_state(Mark(RowOf(index)), LV_STATE_CHECKED); }
std::string CounterWords() { return TextOf(Child(Tl().counter, 1)); }
std::string ToastWords() { return widgets::ToastNow().words != nullptr ? TextOf(widgets::ToastNow().words) : std::string("(no toast)"); }
std::string OptionWords(uint32_t i) { return TextOf(Child(Child(lv_group_get_obj_by_index(G(), i), 0), 0)); }

// Whether a label under `from` says `words`, for a dialog's title.
bool Says(lv_obj_t *from, const std::string &words)
{
    if (lv_obj_check_type(from, &lv_label_class) && TextOf(from) == words) {
        return true;
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(from); ++i) {
        if (Says(Child(from, i), words)) {
            return true;
        }
    }
    return false;
}

// Row `index`'s actions sheet open, and option `option` chosen.
void Choose(int index, uint32_t option)
{
    Ring(index);
    Click(RowOf(index));
    Click(lv_group_get_obj_by_index(G(), option));
}

// --- The checks ----------------------------------------------------------------------------------------------------------------------

// Nine to-dos over three days: each row 414 by 79 on a 91 pitch with its 24 px box, the pin only on a follow-up, the done ticked, and the pages' count.
void TestPages()
{
    Open(TodosVariant::kD1);
    Check(Rows() == 9, "D1 holds nine to-dos (" + N(Rows()) + ")");
    Check(widgets::TimelinePages(Tl()) == 3, "D1 runs to three pages (" + N(widgets::TimelinePages(Tl())) + ")");
    const int want_y[4] = {182, 273, 364, 511};
    for (int i = 0; i < 4; ++i) {
        const Box b = Coords(RowOf(i));
        Check(b.x1 == 42 && b.W() == 414 && b.H() == kRow && b.y1 == want_y[i], "page 1, row " + N(i) + " is 414 by 79 at (42, " + N(want_y[i]) + ") (" + N(b.x1) + ", " + N(b.y1) + ")");
    }
    Check(Coords(RowOf(1)).y1 - Coords(RowOf(0)).y1 == kPitch, "rows stand on a 91 px pitch");
    Check(CounterWords() == "1 of 9", "the counter says 1 of 9, no word after it (" + CounterWords() + ")");
    // The shared steps (timeline_page.h): the rows the days hold, and where a to-do stands across every day, the walk's index.
    const folloup::FollowupsData &list = folloup::Todos().list;
    Check(folloup::TotalRows(list) == 9 && folloup::AcrossDays(list, 1, 2) == 5 && folloup::AcrossDays(list, 2, 1) == 8, "the shared steps count nine rows and place the third of Sat 28 Nov at 5");
    const Box counter = Coords(Tl().counter);
    Check(counter.x1 == 42 && counter.y1 == 674 && counter.W() == 414 && counter.H() == 32, "the counter band stands at (42, 674), 414 by 32");
    // The box: a row holds the box, the record line and the words; the box is 24 by 24 at the row's inset and takes no stop and no touch.
    Check(lv_obj_get_child_count(RowOf(0)) == 3, "a row holds the box, the record line and the words (" + N(static_cast<int>(lv_obj_get_child_count(RowOf(0)))) + ")");
    const Box mark = Coords(Mark(RowOf(0)));
    Check(mark.W() == 24 && mark.H() == 24 && mark.x1 == 50 && mark.y1 == 194, "the box is 24 by 24 at (50, 194)");
    Check(lv_obj_get_group(Mark(RowOf(0))) == nullptr && !lv_obj_has_flag(Mark(RowOf(0)), LV_OBJ_FLAG_CLICKABLE), "the box is no stop and takes no touch");
    const Box row = Coords(RowOf(0)), line = Coords(Line(RowOf(0))), body = Coords(BodyOf(RowOf(0)));
    Check(line.x1 == row.x1 + 8 + 24 + 8 && body.x1 == line.x1, "the record line and the words stand 8 px after the box");
    Check(line.x2 == row.x2 - 8 && body.x2 == row.x2 - 8, "and end 8 px before the row's right edge (" + N(row.x2 - line.x2) + ")");
    Check(TextOf(TimeOf(RowOf(0))) == "9:15 AM" && TagWords(RowOf(0)) == "To-do" && TagWords(RowOf(8)) == "To-do", "row 0 reads 9:15 AM, To-do; every row's tag is To-do");
    Check(TextOf(BodyOf(RowOf(1))) == "Call the bank about...", "row 1's words are one line cut with the dots (" + TextOf(BodyOf(RowOf(1))) + ")");
    // Done is ticked and the others are not; the pin shows on the two follow-ups only.
    Check(!Ticked(0) && !Ticked(1) && Ticked(2) && !Ticked(3) && Ticked(4) && !Ticked(5) && !Ticked(6) && !Ticked(7) && Ticked(8), "the box is ticked on the three done to-dos, rows 2, 4 and 8, and on no other");
    Check(!Pinned(0) && Pinned(1) && !Pinned(2) && Pinned(6), "the pin shows on the two follow-ups, rows 1 and 6, and on no other");
    Check(Coords(PinOf(RowOf(1))).x2 < Coords(TagOf(RowOf(1))).x1, "the pin stands before the tag");
    Check(TextOf(BodyOf(RowOf(3))) == "No transcript", "an audio-only to-do says No transcript");
    // A done to-do keeps its place and its look: nothing is greyed or struck through.
    Check(Coords(RowOf(2)).y1 == 364 && lv_obj_get_style_opa(RowOf(2), LV_PART_MAIN) == LV_OPA_COVER, "a done to-do keeps its place and is never greyed");
    // The pages: four rows each at the 26 px scale, so Sat 28 Nov runs onto page 2 ("continued") and Thu 26 Nov onto page 3.
    Ring(4);
    Check(widgets::TimelinePage(Tl()) == 1 && CounterWords() == "5 of 9" && Coords(RowOf(4)).y1 == 182, "focus on row 4 turns to page 2 and says 5 of 9");
    Check(Coords(RowOf(7)).y1 == 511 && lv_obj_is_visible(RowOf(7)) && !lv_obj_is_visible(RowOf(8)), "page 2 holds rows 4 to 7: Sat 28 Nov continued, then Thu 26 Nov's first");
    Ring(8);
    Check(widgets::TimelinePage(Tl()) == 2 && CounterWords() == "9 of 9" && Coords(RowOf(8)).y1 == 182, "focus on row 8 turns to page 3 and says 9 of 9");
    Ring(0);
    Check(widgets::TimelinePage(Tl()) == 0, "focus back on row 0 turns back to page 1");
}

// The walk: every to-do across every day, then the footer's five tiles, and nothing else is a stop; a screen opens ringless on its first to-do.
void TestWalk()
{
    Open(TodosVariant::kD1);
    Check(lv_group_get_obj_count(G()) == 14, "fourteen stops: nine to-dos and five tiles (" + N(static_cast<int>(lv_group_get_obj_count(G()))) + ")");
    for (uint32_t i = 0; i < lv_group_get_obj_count(G()) && i < 14; ++i) {
        lv_obj_t *want = i < 9 ? RowOf(static_cast<int>(i)) : Tile(i - 9);
        Check(lv_group_get_obj_by_index(G(), i) == want, "stop " + N(static_cast<int>(i)) + " is " + (i < 9 ? "a to-do" : "a tile") + " in order");
    }
    Check(lv_group_get_focused(G()) == RowOf(0) && !lv_obj_has_state(RowOf(0), LV_STATE_FOCUS_KEY), "the first to-do is focused with no ring");
    lv_group_focus_obj(RowOf(3));
    lv_group_focus_next(G());
    Settle();
    Check(lv_group_get_focused(G()) == RowOf(4) && widgets::TimelinePage(Tl()) == 1, "DOWN from the last to-do of a page turns the page");
    lv_group_focus_obj(Tile(4));
    lv_group_focus_next(G());
    Settle();
    Check(lv_group_get_focused(G()) == RowOf(0) && widgets::TimelinePage(Tl()) == 0, "the last tile wraps to the first to-do, on page 1");
}

// The actions sheet: its title the day and the time, four options and Cancel; the second says what the pin does now and the third what the box does now.
void TestSheet()
{
    Open(TodosVariant::kD1);
    Click(RowOf(0));
    Check(widgets::SelectSheetOpen() && lv_group_get_obj_count(G()) == 5, "OK on a to-do opens the actions sheet: four options and Cancel");
    Check(OptionWords(0) == "Open" && OptionWords(1) == "Follow up" && OptionWords(2) == "Mark complete" && OptionWords(3) == "Delete",
          "a to-do that is no follow-up and not done offers Open, Follow up, Mark complete, Delete (" + OptionWords(0) + ", " + OptionWords(1) + ", " + OptionWords(2) + ", " + OptionWords(3) + ")");
    Check(lv_group_get_focused(G()) == lv_group_get_obj_by_index(G(), 0), "the sheet opens on Open");
    lv_obj_t *box = Child(lv_screen_active(), lv_obj_get_child_count(lv_screen_active()) - 1);
    Check(TextOf(Child(Child(box, 0), 0)) == "Today, 9:15 AM", "the title is the day and time: " + TextOf(Child(Child(box, 0), 0)));
    Click(lv_group_get_obj_by_index(G(), 4));
    Check(!widgets::SelectSheetOpen() && !folloup::Todos().list.days[0].items[0].pinned && !folloup::Todos().list.days[0].items[0].checked && Rows() == 9,
          "Cancel closes the sheet with nothing changed");
    Check(lv_group_get_focused(G()) == RowOf(0), "and focus is back on the to-do");
    Click(RowOf(1));
    Check(OptionWords(1) == "Remove follow-up" && OptionWords(2) == "Mark complete", "on a follow-up the second option reads Remove follow-up (" + OptionWords(1) + ")");
    Click(lv_group_get_obj_by_index(G(), 4));
    Click(RowOf(2));
    Check(OptionWords(1) == "Follow up" && OptionWords(2) == "Mark incomplete", "on a done to-do the third option reads Mark incomplete (" + OptionWords(2) + ")");
    Click(lv_group_get_obj_by_index(G(), 0));
    Check(!widgets::SelectSheetOpen() && router::Depth() == 2 && !widgets::ToastShowing(), "Open does nothing and tells nothing while the details screen is not built");
}

// Follow up and Remove follow-up set and clear the pin and keep the kind, the place, the count and the done flag; each tells its outcome.
void TestPin()
{
    Open(TodosVariant::kD1);
    const int ok0 = s_success;
    Choose(0, 1);  // Follow up
    Check(folloup::Todos().list.days[0].items[0].pinned && Pinned(0), "Follow up sets the pin and the row shows it");
    Check(std::string(folloup::Todos().list.days[0].items[0].tag) == "To-do" && !Ticked(0), "the to-do keeps its kind and its done flag");
    Check(Rows() == 9 && Coords(RowOf(0)).y1 == 182 && CounterWords() == "1 of 9", "nothing moved and the list still counts nine");
    Check(widgets::ToastShowing() && ToastWords() == "Added to follow-ups" && s_success == ok0 + 1, "the toast says Added to follow-ups, with the success sound (" + ToastWords() + ")");
    Check(lv_group_get_focused(G()) == RowOf(0) && lv_obj_has_state(RowOf(0), LV_STATE_FOCUS_KEY), "the focus and the ring stay on the to-do: the toast stands under it");
    SaveFrame("d1_followed");
    KeyDown();
    Check(!widgets::ToastShowing(), "the next press takes the outcome away");
    Click(RowOf(0));
    Check(OptionWords(1) == "Remove follow-up", "now the second option reads Remove follow-up");
    Click(lv_group_get_obj_by_index(G(), 1));
    Check(!folloup::Todos().list.days[0].items[0].pinned && !Pinned(0) && Rows() == 9, "Remove follow-up clears the pin and the to-do stays in To-dos");
    Check(widgets::ToastShowing() && ToastWords() == "Removed from follow-ups" && s_success == ok0 + 2, "the toast says Removed from follow-ups (" + ToastWords() + ")");
    SaveFrame("d1_removed");
    // A done to-do that is followed up stays done: the two flags are each their own.
    Open(TodosVariant::kD1);
    Choose(2, 1);
    Check(Pinned(2) && Ticked(2) && folloup::Todos().list.days[0].items[2].checked, "a done to-do followed up is still done");
}

// Mark complete and Mark incomplete set and clear the done flag in place: the same row, its box ticked or not, nothing else moving; each tells its outcome.
void TestComplete()
{
    Open(TodosVariant::kD1);
    const int ok0 = s_success;
    lv_obj_t *row_before = RowOf(0);
    Choose(0, 2);  // Mark complete
    Check(RowOf(0) == row_before, "the row is the same object after Mark complete: it changed in place, nothing was rebuilt");
    Check(folloup::Todos().list.days[0].items[0].checked && Ticked(0), "Mark complete sets the to-do's done flag and ticks its box");
    Check(!folloup::Todos().list.days[0].items[0].pinned && !Pinned(0) && std::string(folloup::Todos().list.days[0].items[0].tag) == "To-do", "the pin and the kind are as they were");
    Check(Rows() == 9 && Coords(RowOf(0)).y1 == 182 && CounterWords() == "1 of 9" && lv_obj_get_style_opa(RowOf(0), LV_PART_MAIN) == LV_OPA_COVER,
          "a done to-do keeps its place and its count, and is never greyed");
    Check(widgets::ToastShowing() && ToastWords() == "Marked complete" && s_success == ok0 + 1, "the toast says Marked complete, with the success sound (" + ToastWords() + ")");
    Check(lv_group_get_focused(G()) == RowOf(0) && lv_obj_has_state(RowOf(0), LV_STATE_FOCUS_KEY), "the focus and the ring stay on the to-do");
    const Box toast = Coords(widgets::ToastNow().box);
    Check(toast.H() == 64 && toast.y1 > Coords(RowOf(0)).y2 + 8, "the toast stands clear of the ringed to-do: its ring stays");
    SaveFrame("d1_completed");
    KeyDown();
    Check(!widgets::ToastShowing(), "the next press takes the outcome away");
    // On the done to-do the third option says Mark incomplete, and it puts the box back.
    Click(RowOf(0));
    Check(OptionWords(2) == "Mark incomplete", "now the third option reads Mark incomplete (" + OptionWords(2) + ")");
    Click(lv_group_get_obj_by_index(G(), 2));
    Check(!folloup::Todos().list.days[0].items[0].checked && !Ticked(0) && RowOf(0) == row_before, "Mark incomplete clears the flag and unticks the box, in place");
    Check(ToastWords() == "Marked incomplete" && s_success == ok0 + 2, "the toast says Marked incomplete (" + ToastWords() + ")");
    SaveFrame("d1_incompleted");
    // A pinned to-do marked complete keeps its pin.
    Open(TodosVariant::kD1);
    Choose(1, 2);
    Check(Ticked(1) && Pinned(1) && folloup::Todos().list.days[0].items[1].pinned, "a follow-up marked complete keeps its pin");
}

// Delete asks first, opens on Cancel; Cancel changes nothing; accepted, the to-do goes and the toast says so.
void TestDelete()
{
    Open(TodosVariant::kD1);
    Ring(5);
    Click(RowOf(5));
    Click(lv_group_get_obj_by_index(G(), 3));
    Check(widgets::DialogOpen() && !widgets::SelectSheetOpen(), "Delete opens the dialog and closes the sheet");
    Check(Says(lv_screen_active(), "Delete this to-do?") && Says(lv_screen_active(), "The recording goes for good."), "the dialog asks \"Delete this to-do?\" over \"The recording goes for good.\"");
    Check(lv_group_get_obj_count(G()) == 2 && lv_group_get_focused(G()) == lv_group_get_obj_by_index(G(), 0), "the dialog's stops are Cancel and Delete, and it opens on Cancel");
    SaveFrame("d1_dialog");
    Click(lv_group_get_obj_by_index(G(), 0));
    Check(!widgets::DialogOpen() && Rows() == 9 && !widgets::ToastShowing(), "Cancel closes it and the to-do stays, with no news");
    Check(lv_group_get_focused(G()) == RowOf(5), "focus is back on the to-do");
    const int ok0 = s_success;
    Click(RowOf(5));
    Click(lv_group_get_obj_by_index(G(), 3));
    Click(lv_group_get_obj_by_index(G(), 1));
    Check(!widgets::DialogOpen() && Rows() == 8 && folloup::Todos().list.days[1].count == 3, "Delete takes the to-do out of its day (" + N(Rows()) + " left)");
    Check(lv_group_get_focused(G()) == RowOf(5) && CounterWords() == "6 of 8", "the focus lands on the to-do that took its place: 6 of 8 (" + CounterWords() + ")");
    Check(ToastWords() == "To-do deleted" && s_success == ok0 + 1, "the toast says To-do deleted, with the success sound (" + ToastWords() + ")");
    SaveFrame("d1_deleted");
    // Deleting down to nothing: the last to-do, its day, then the list.
    Open(TodosVariant::kD8);
    Choose(3, 3);
    Click(lv_group_get_obj_by_index(G(), 1));
    Check(Rows() == 3 && folloup::Todos().list.day_count == 1, "the other year's only to-do goes with its day (" + N(Rows()) + " left)");
    Check(lv_group_get_focused(G()) == RowOf(2), "the focus lands on the new last to-do");
    Open(TodosVariant::kD2);
    Choose(0, 3);
    Click(lv_group_get_obj_by_index(G(), 1));
    Check(Rows() == 0 && !Hidden(fn::EmptyState()) && Hidden(Tl().frame), "the only to-do deleted: the empty state shows");
    Check(lv_group_get_focused(G()) == Tile(0) && lv_group_get_obj_count(G()) == 5, "and the focus lands on the footer's first tile, the only stops left");
}

// Each refusal: an error toast in the words that say why, the error sound once, the screen as it was.
void TestRefusals()
{
    struct Row {
        TodosVariant variant;
        int index;
        uint32_t option;
        bool dialog;
        const char *words;
        const char *frame;
    };
    const char *kNothing = "No SD card, so nothing changed. Insert one and try again.";
    const Row rows[] = {
        {TodosVariant::kD9, 0, 3, true, "Couldn\xE2\x80\x99t delete the to-do. Try again.", "d9_delete_failed"},
        {TodosVariant::kD10, 0, 1, false, "Couldn\xE2\x80\x99t add it to follow-ups. Try again.", "d10_follow_failed"},
        {TodosVariant::kD10, 1, 1, false, "Couldn\xE2\x80\x99t remove it from follow-ups. Try again.", "d10_remove_failed"},
        {TodosVariant::kD11, 0, 2, false, "Couldn\xE2\x80\x99t mark complete. Try again.", "d11_complete_failed"},
        {TodosVariant::kD11, 2, 2, false, "Couldn\xE2\x80\x99t mark incomplete. Try again.", "d11_incomplete_failed"},
        {TodosVariant::kD12, 0, 3, true, "Couldn\xE2\x80\x99t delete: no SD card. Insert one and try again.", "d12_delete_nocard"},
        {TodosVariant::kD12, 0, 1, false, "Couldn\xE2\x80\x99t add it: no SD card. Insert one and try again.", "d12_follow_nocard"},
        {TodosVariant::kD12, 1, 1, false, kNothing, "d12_remove_nocard"},
        {TodosVariant::kD12, 0, 2, false, kNothing, "d12_complete_nocard"},
        {TodosVariant::kD12, 2, 2, false, kNothing, "d12_incomplete_nocard"},
    };
    for (const Row &row : rows) {
        Open(row.variant);
        const int bad0 = s_error, ok0 = s_success;
        const bool pinned = Pinned(row.index), ticked = Ticked(row.index);
        Choose(row.index, row.option);
        if (row.dialog) {
            Click(lv_group_get_obj_by_index(G(), 1));
        }
        Check(ToastWords() == row.words && s_error == bad0 + 1 && s_success == ok0, std::string(row.frame) + ": the error toast says \"" + row.words + "\" (" + ToastWords() + ")");
        Check(Rows() == 9 && Pinned(row.index) == pinned && Ticked(row.index) == ticked && folloup::Todos().list.days[0].count == 3,
              std::string(row.frame) + ": the screen and the model are as they were");
        SaveFrame(row.frame);
    }
    // No refusal's sentence runs past the 60 characters a toast holds (notes_todos_strings1's section 6; FOLLOUP_UI_PORT §12).
    for (const Row &row : rows) {
        int chars = 0;
        for (const char *c = row.words; *c != '\0'; ++c) {
            chars += (static_cast<unsigned char>(*c) & 0xC0) != 0x80;  // a character, not a byte: the curly apostrophe is three
        }
        Check(chars <= 60, std::string(row.frame) + ": the sentence is " + N(chars) + " characters, within the 60 a toast holds");
    }
}

// A to-do that has gone from the model while its sheet is open: Follow up and Mark complete are each answered as a refusal in the picked option's own words, never with
// silence, and the screen is as it was. The card is in, so the no-card sentence would be untrue.
void TestGoneWhileOpen()
{
    for (uint32_t option = 1; option <= 2; ++option) {
        const std::string want = option == 1 ? "Couldn’t add it to follow-ups. Try again." : "Couldn’t mark complete. Try again.";
        Open(TodosVariant::kD1);
        const int bad0 = s_error, ok0 = s_success;
        Ring(0);
        Click(RowOf(0));
        const std::string id = folloup::Todos().list.days[0].items[0].recording_id;
        folloup::DeleteTodo(id.c_str());  // behind the screen's back: its rows still show it
        Click(lv_group_get_obj_by_index(G(), option));
        Check(widgets::ToastShowing() && ToastWords() == want && s_error == bad0 + 1 && s_success == ok0,
              std::string(option == 1 ? "Follow up" : "Mark complete") + " on a to-do the model no longer has: the option's error (" + ToastWords() + ")");
        Check(Rows() == 9 && !Pinned(0) && !Ticked(0), "the screen is as it was");
    }
}

// The transcription of an audio-only to-do: the wait toast and the row saying Transcribing…, then each outcome once.
void TestTranscribing()
{
    Open(TodosVariant::kD5);
    const int ok0 = s_success, bad0 = s_error;
    Check(widgets::ToastShowing() && ToastWords() == "Transcribing\xE2\x80\xA6" && s_success == ok0 && s_error == bad0, "D5 opens on the wait toast, with no sound");
    Check(TextOf(BodyOf(RowOf(3))) == "Transcribing\xE2\x80\xA6", "the to-do's line says Transcribing\xE2\x80\xA6");
    Ring(3);
    SaveFrame("d5_wait");
    const Box toast = Coords(widgets::ToastNow().box);
    Check(toast.x1 == 16 && toast.W() == 448 && toast.H() == 64 && toast.y2 + 1 == 720 - 24, "the toast stands 16 in, 448 wide, its foot 24 over the footer's tiles (" + N(toast.y1) + ".." + N(toast.y2) + ")");
    Check(lv_obj_get_group(widgets::ToastNow().box) == nullptr && !lv_obj_has_flag(widgets::ToastNow().box, LV_OBJ_FLAG_CLICKABLE), "the toast is no stop and takes no touch");
    Check(widgets::ToastShowing() && lv_obj_has_state(RowOf(3), LV_STATE_FOCUS_KEY), "a press does not take a wait away and the ring over it stays");
    KeyDown();
    Check(widgets::ToastShowing(), "a press leaves the wait up");
    // The outcome lands: the to-do has its words, the toast replaces the wait.
    folloup::FinishTodoTranscription(true);
    fn::Apply(folloup::Todos(), folloup::Status());
    Check(ToastWords() == "Transcript saved" && s_success == ok0 + 1, "the toast says Transcript saved, with the success sound (" + ToastWords() + ")");
    Check(TextOf(BodyOf(RowOf(3))) == "Order the compost a..." && lv_group_get_focused(G()) == RowOf(3), "the to-do shows its words and the focus stays on it (" + TextOf(BodyOf(RowOf(3))) + ")");
    Check(Rows() == 9 && Coords(RowOf(3)).y1 == 511, "nothing moved");
    SaveFrame("d5_saved");
    // Built again after the outcome: nothing shown, nothing sounded.
    Open(TodosVariant::kD5);
    folloup::FinishTodoTranscription(false);
    fn::Apply(folloup::Todos(), folloup::Status());
    Check(ToastWords() == "Couldn\xE2\x80\x99t transcribe. Try again." && s_error == bad0 + 1, "a failure's toast says Couldn\xE2\x80\x99t transcribe. Try again. (" + ToastWords() + ")");
    Check(TextOf(BodyOf(RowOf(3))) == "No transcript", "the to-do says No transcript again");
    SaveFrame("d5_failed");
    Open(TodosVariant::kD5);
    folloup::FinishTodoTranscription(false, folloup::TranscribeFailure::kLimit);
    fn::Apply(folloup::Todos(), folloup::Status());
    Check(widgets::ToastNow().box != nullptr && Coords(widgets::ToastNow().box).H() == 128, "Gemini\xE2\x80\x99s limit takes three lines, 128 px");
    SaveFrame("d5_limit");
    router::PopToRoot();
    Settle();
    router::PushRoute("todos");
    Settle();
    Check(!widgets::ToastShowing() && s_error == bad0 + 2, "a screen built again after the outcome shows no toast and sounds nothing");
    Check(!folloup::FinishTodoTranscription(true), "no transcription is in flight once it ended");
}

// An outcome that replaced the wait goes at the next press, and the wait shows again while the transcription runs.
void TestWaitAgain()
{
    Open(TodosVariant::kD5);
    Choose(0, 1);  // Follow up on the first to-do: its news replaces the wait
    Check(ToastWords() == "Added to follow-ups", "the outcome replaces the wait");
    KeyDown();
    Check(widgets::ToastShowing() && ToastWords() == "Transcribing\xE2\x80\xA6", "at the next press the wait shows again while the transcription runs");
    // Mark complete does the same: its outcome replaces the wait and the wait comes back.
    Choose(0, 2);
    Check(ToastWords() == "Marked complete", "Mark complete's outcome replaces the wait");
    KeyDown();
    Check(widgets::ToastShowing() && ToastWords() == "Transcribing\xE2\x80\xA6", "at the next press the wait shows again");
}

// The empty and no-card states: the task mark and one line, no header, no rail, no counter, no instruction; the mic slashed with no card.
void TestEmpty()
{
    Open(TodosVariant::kD6);
    lv_obj_t *empty = fn::EmptyState();
    Check(!Hidden(empty) && Hidden(Tl().frame) && TextOf(Child(empty, 1)) == "No to-dos yet", "no to-dos: the empty state shows and says No to-dos yet, and nothing after it (" + TextOf(Child(empty, 1)) + ")");
    const Box icon = Coords(Child(empty, 0));
    Check(icon.W() == 59 && icon.H() == 50, "the task mark is 59 by 50 in the 64 px art box (" + N(icon.W()) + " by " + N(icon.H()) + ")");
    Check(lv_obj_get_child_count(empty) == 2, "the empty page is the mark and one line");
    Check(lv_group_get_obj_count(G()) == 5 && !widgets::ToastShowing(), "only the five tiles are stops, and there is no news");
    SaveFrame("d6_empty");
    Open(TodosVariant::kD7);
    Check(TextOf(Child(fn::EmptyState(), 1)) == "No SD card", "no card: the words are No SD card");
    lv_obj_t *mic = Child(fn::Footer(), 0);
    Check(static_cast<const lv_image_dsc_t *>(lv_image_get_src(Child(mic, 0)))->header.w == 37, "no card: the mic is the slashed one");
    SaveFrame("d7_nocard");
}

// The other variants: one left, long words, an audio-only to-do first, the extremes.
void TestVariants()
{
    Open(TodosVariant::kD2);
    Check(Rows() == 1 && CounterWords() == "1 of 1", "D2: one to-do, 1 of 1");
    SaveFrame("d2_one");
    Open(TodosVariant::kD3);
    Check(Coords(BodyOf(RowOf(0))).W() == 414 - 16 - 32, "D3: the words stand in the line's width, after the box");
    Check(TextOf(BodyOf(RowOf(0))) == "Send Maya the revis...", "D3: long words are cut to one line with the dots (" + TextOf(BodyOf(RowOf(0))) + ")");
    Ring(0);
    SaveFrame("d3_long");
    Open(TodosVariant::kD4);
    Check(Rows() == 3 && TextOf(BodyOf(RowOf(0))) == "No transcript" && TextOf(BodyOf(RowOf(1))) == "No transcript" && Pinned(1), "D4: two audio-only to-dos first, the second a follow-up");
    Ring(1);
    SaveFrame("d4_audio");
    Open(TodosVariant::kD8);
    Check(Rows() == 4, "D8: four to-dos");
    Check(TextOf(TimeOf(RowOf(0))) == "10:42 AM" && Pinned(0) && TagWords(RowOf(0)) == "To-do" && !Ticked(0), "D8's first to-do is the widest header line: 10:42 AM, the pin, To-do");
    const Box line = Coords(Line(RowOf(0))), tag = Coords(TagOf(RowOf(0))), dur = Coords(Child(Line(RowOf(0)), 3)), pin = Coords(PinOf(RowOf(0)));
    Check(dur.x2 < pin.x1 && pin.x2 < tag.x1 && tag.x2 <= line.x2, "the widest line fits: the length, the pin and the tag clear each other (" + N(pin.x1 - dur.x2) + " px to the pin)");
    Check(Pinned(1) && Ticked(1) && Ticked(3), "D8: a done follow-up shows its pin and its tick, and the other year's to-do is done");
    Check(TextOf(BodyOf(RowOf(2))) == "Transcribing\xE2\x80\xA6", "D8's audio-only to-do says Transcribing\xE2\x80\xA6");
    Ring(0);
    SaveFrame("d8_extremes");
    Ring(1);
    SaveFrame("d8_done_pinned");
    Ring(3);
    SaveFrame("d8_old");
}

// A toast that covers the focused to-do takes its ring off, and the next press shows it again and presses nothing. A one-line toast stands under page 1's last
// to-do; the card-gone refusal takes three lines and reaches it.
void TestRingUnderToast()
{
    Open(TodosVariant::kD12);
    Choose(3, 1);  // Follow up on the page's last to-do
    const Box row = Coords(RowOf(3)), toast = Coords(widgets::ToastNow().box);
    Check(toast.H() == 128 && row.y2 + 8 >= toast.y1, "the three-line toast reaches the last to-do's ring (" + N(row.y2) + ", " + N(toast.y1) + ")");
    Check(lv_group_get_focused(G()) == RowOf(3) && !lv_obj_has_state(RowOf(3), LV_STATE_FOCUS_KEY), "the ring is off the to-do the toast covers, and the focus is still on it");
    SaveFrame("d12_ring_under_toast");
    KeyDown();
    Check(!widgets::ToastShowing() && lv_obj_has_state(RowOf(3), LV_STATE_FOCUS_KEY) && !Pinned(3), "the next press takes the toast away and shows the ring, and does nothing more");
    Check(!widgets::SelectSheetOpen(), "that press opened no sheet");
    // A one-line toast clears the to-do, and the ring stays.
    Open(TodosVariant::kD1);
    Choose(3, 1);
    Check(widgets::ToastNow().box != nullptr && Coords(widgets::ToastNow().box).H() == 64 && lv_obj_has_state(RowOf(3), LV_STATE_FOCUS_KEY),
          "a one-line toast stands clear of the to-do, and its ring stays");
}

// The Sticky tile opens the overlay over To-dos, and Close gives the buttons back.
void TestStickyTile()
{
    Open(TodosVariant::kD1);
    lv_group_focus_obj(Tile(3));
    Click(Tile(3));
    Check(folloup::sticky::IsOpen() && router::Depth() == 2, "the footer's Sticky tile opens the overlay over To-dos");
    Click(folloup::sticky::PartsOpen().close);
    Check(!folloup::sticky::IsOpen() && lv_group_get_focused(G()) == Tile(3), "Close closes it and the focus goes back to the tile");
}

// Every state the draft draws that no check above saved, to build/host/todos for the gate-2 sheet.
void SaveStates()
{
    Open(TodosVariant::kD1);
    Ring(0);
    SaveFrame("d1_p1");
    Ring(2);
    SaveFrame("d1_done");
    Ring(1);
    SaveFrame("d1_pin");
    Ring(3);
    SaveFrame("d1_audio");
    Ring(4);
    SaveFrame("d1_p2");
    Ring(8);
    SaveFrame("d1_last");
    // The actions sheet on a to-do that is open, one that is done and one that is a follow-up.
    Ring(0);
    Click(RowOf(0));
    if (lv_obj_t *fo = lv_group_get_focused(G())) lv_obj_add_state(fo, LV_STATE_FOCUS_KEY);
    Settle();
    SaveFrame("d1_sheet");
    widgets::CloseSelectSheet();
    Settle();
    Ring(2);
    Click(RowOf(2));
    if (lv_obj_t *fo = lv_group_get_focused(G())) lv_obj_add_state(fo, LV_STATE_FOCUS_KEY);
    Settle();
    SaveFrame("d1_sheet_done");
    widgets::CloseSelectSheet();
    Settle();
    Ring(1);
    Click(RowOf(1));
    if (lv_obj_t *fo = lv_group_get_focused(G())) lv_obj_add_state(fo, LV_STATE_FOCUS_KEY);
    Settle();
    SaveFrame("d1_sheet_pinned");
    widgets::CloseSelectSheet();
    Settle();
}

// --- The live list (FOLLOUP_UI_PORT §19, the lists): a stand-in for live_model's hook ---

using FB = folloup::FollowupBody;
constexpr folloup::FollowupItem kLiveA = {"live-a", "9:15 AM", "8 s", "To-do", "", true, FB::kNone, false};
constexpr folloup::FollowupItem kLiveB = {"live-b", "8:00 AM", "5 s", "To-do", "", true, FB::kNone, true};
constexpr folloup::FollowupItem kLiveNew = {"live-new", "10:00 AM", "3 s", "To-do", "", true, FB::kNone, false};
constexpr folloup::FollowupItem kLiveTwo[] = {kLiveA, kLiveB};
constexpr folloup::FollowupItem kLiveThree[] = {kLiveNew, kLiveA, kLiveB};
constexpr folloup::FollowupDay kLiveDayTwo[] = {{"Today", kLiveTwo, 2}};
constexpr folloup::FollowupDay kLiveDayThree[] = {{"Today", kLiveThree, 3}};
const folloup::FollowupsData kLiveBefore = {true, kLiveDayTwo, 1};
const folloup::FollowupsData kLiveAfter = {true, kLiveDayThree, 1};
constexpr folloup::FollowupDay kLiveDayB[] = {{"Today", &kLiveB, 1}};
const folloup::FollowupsData kLiveOnlyB = {true, kLiveDayB, 1};
const folloup::FollowupsData *s_live = &kLiveBefore;
folloup::TodoWrite s_live_answer = folloup::TodoWrite::kDone;

const folloup::FollowupsData &LiveRead() { return *s_live; }
folloup::TodoWrite LiveSet(const char *, bool) { return s_live_answer; }
folloup::TodoWrite LiveRemove(const char *) { return s_live_answer; }
constexpr folloup::LiveTodos kLiveHook = {LiveRead, LiveSet, LiveSet, LiveRemove};

// The hook's rows, not the variant's. The list read again under the screen keeps the focus on its recording; changed
// under the actions sheet, nothing is drawn while the sheet stands, and Cancel draws the new list at once; the focused
// recording gone, the focus lands on the row in its place. A write the card refused for no card says so.
void TestLive()
{
    folloup::SetLiveTodos(&kLiveHook);
    s_live = &kLiveBefore;
    Open(TodosVariant::kD1);
    Check(Rows() == 2, "live: the hook's two rows, not D1's");
    Ring(1);  // live-b
    s_live = &kLiveAfter;
    folloup::todos::Reload();
    Check(Rows() == 3 && lv_group_get_focused(G()) == RowOf(2), "live: a row added above, the focus stays on live-b");

    Ring(1);  // live-a
    Click(RowOf(1));
    Check(widgets::SelectSheetOpen(), "live: the sheet opens on live-a");
    s_live = &kLiveBefore;
    Check(!folloup::todos::ListChanged() && Rows() == 3,
          "live: changed under the sheet: nothing drawn, three rows stand");
    Click(lv_group_get_obj_by_index(G(), 4));  // Cancel
    Check(!widgets::SelectSheetOpen() && Rows() == 2 && !folloup::todos::ShowIfStale(),
          "live: Cancel closes it and the two rows are drawn at once, once");

    Ring(0);  // live-a
    s_live = &kLiveOnlyB;
    folloup::todos::Reload();
    Check(Rows() == 1 && lv_group_get_focused(G()) == RowOf(0),
          "live: the focused recording gone, the focus on live-b");

    s_live_answer = folloup::TodoWrite::kNoCard;
    const int bad0 = s_error;
    Choose(0, 1);  // Follow up
    Check(widgets::ToastShowing() && ToastWords() == folloup::words::kFollowNoCard && s_error == bad0 + 1,
          "live: Follow up with no card says so (" + ToastWords() + ")");
    s_live_answer = folloup::TodoWrite::kDone;
    folloup::SetLiveTodos(nullptr);
    Open(TodosVariant::kD1);
}

void RunChecks()
{
    TestPages();
    TestWalk();
    TestSheet();
    TestPin();
    TestComplete();
    TestDelete();
    TestRefusals();
    TestGoneWhileOpen();
    TestTranscribing();
    TestWaitAgain();
    TestEmpty();
    TestVariants();
    TestRingUnderToast();
    TestStickyTile();
    TestLive();
    SaveStates();
}

}  // namespace

int main()
{
    lv_init();
    constexpr size_t kPool = 60 * 1024, kPools = 128;
    alignas(16) static uint8_t heap[kPool * kPools];
    for (size_t i = 0; i < kPools; ++i) {
        if (lv_mem_add_pool(heap + i * kPool, kPool) == nullptr) {
            std::printf("todos test: LVGL took no more memory\n");
            return 1;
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
    if (ui::Start() != ESP_OK || router::Init() != ESP_OK) {
        std::printf("todos test: ui or the router did not start\n");
        return 1;
    }
    app_hooks::OnHomeBuilt(folloup::home::Build);
    app_hooks::OnHomeEntered(folloup::home::Enter);
    app_hooks::Seal();
    if (router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)) != ESP_OK) {
        std::printf("todos test: home did not build\n");
        return 1;
    }
    static const router::Route kRoutes[] = {{"todos", router::NoParam<folloup::todos::Make>}};
    router::AddRoutes({kRoutes, 1});
    Settle();
    mkdir("build/host/todos", 0755);
    s_geo = std::fopen("build/host/todos/geometry.jsonl", "w");

    RunChecks();
    if (s_geo != nullptr) {
        std::fclose(s_geo);
    }
    std::printf("todos test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
