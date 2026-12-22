// Host test of Notes (components/folloup/notes.cpp) on LVGL's real objects, the real fonts, the real widgets, the real router and the kit's Toast, on the computer with no
// board: every state the approved mock draws — the first page with the ring on a note, a pinned note, an audio-only note, the second and last pages, the actions sheet on
// a note that is a follow-up and on one that is not, Delete asking first, the deleted toast, the wait toast, the empty state — each drawn as the glass draws it, partial
// and full, to build/host/notes/*.pgm for the gate-2 sheet beside the approved mock, and what must hold of them: eleven notes over four days on three pages, the rows with
// no box and the record line at the row's inset, the pin only on a follow-up, the walk, the four actions and what each does to the mock model (Follow up and Remove
// follow-up set and clear the pin and keep the kind, Make it a to-do is the one that moves a note out, Delete asks first and opens on Cancel), each outcome's toast with its
// sound, each refusal, the transcription's wait and outcomes, the empty and no-card words and the slashed mic (FOLLOUP_UI_PORT §11).
// host-sources: components/ui/ui.cpp components/ui/line_box.cpp components/ui/keyline.cpp components/ui/fonts/bitcount/*.c components/widgets/marks/*.c components/widgets/src/*.cpp components/widgets/src/internal/*.cpp components/router/router.cpp components/router/overlays.cpp components/router/focus.cpp components/router/touch.cpp components/router/routes.cpp components/router/screen.cpp components/router/status.cpp components/app_hooks/app_hooks.cpp components/app_shell/screen_home.cpp components/folloup/home.cpp components/folloup/footer.cpp components/folloup/sticky.cpp components/folloup/card.cpp components/folloup/notes.cpp components/folloup/timeline_page.cpp components/folloup/news.cpp components/folloup/mock_model.cpp
// Build and run: bash tests/host/run.sh notes_lvgl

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
#include "../../components/folloup/notes.h"
#include "../../components/folloup/sticky.h"
#include "../../components/folloup/timeline_page.h"
#include "../../components/folloup/words.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"

namespace dt = design_tokens;
namespace fn = folloup::notes;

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

// A row's parts: no box, so the record line first and the words second.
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
        lv_obj_t *line = Child(row, 0);
        boxes.Add("row_g" + k, row);
        boxes.Add("line_g" + k, line);
        boxes.Add("icon_g" + k, Child(line, 0));
        boxes.Add("time_g" + k, Child(line, 1));
        boxes.Add("dot_g" + k, Child(line, 2));
        boxes.Add("dur_g" + k, Child(line, 3));
        boxes.Add("pin_g" + k, Child(line, 4));
        boxes.Add("tag_g" + k, Child(line, 5));
        boxes.Add("body_g" + k, Child(row, 1));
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
    SavePgm("build/host/notes/" + name + "_partial.pgm", true);
    SavePgm("build/host/notes/" + name + "_full.pgm", false);
    SaveBoxes(name);
}

// --- Helpers ---------------------------------------------------------------------------------------------------------------------------

constexpr int kRow = 79, kPitch = 91;
using folloup::NotesVariant;
using folloup::NoteWrite;

// Notes in `variant`, built afresh through the router: Home under it, the screen on top, no ring.
void Open(NotesVariant variant)
{
    if (widgets::SelectSheetOpen()) widgets::CloseSelectSheet();
    if (widgets::DialogOpen()) widgets::CloseDialog();
    folloup::sticky::Close();
    folloup::Use(variant);
    router::PopToRoot();
    Settle();
    router::PushRoute("notes");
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

// A row's parts: no box, so the record line (glyph, time, dot, length, pin, tag) first and the words second.
lv_obj_t *Line(lv_obj_t *row) { return Child(row, 0); }
lv_obj_t *GlyphOf(lv_obj_t *row) { return Child(Line(row), 0); }
lv_obj_t *TimeOf(lv_obj_t *row) { return Child(Line(row), 1); }
lv_obj_t *PinOf(lv_obj_t *row) { return Child(Line(row), 4); }
lv_obj_t *TagOf(lv_obj_t *row) { return Child(Line(row), 5); }
std::string TagWords(lv_obj_t *row) { return TextOf(Child(TagOf(row), 0)); }
lv_obj_t *BodyOf(lv_obj_t *row) { return Child(row, 1); }
bool Pinned(int index) { return !Hidden(PinOf(RowOf(index))); }
std::string CounterWords() { return TextOf(Child(Tl().counter, 1)); }
std::string ToastWords() { return widgets::ToastNow().words != nullptr ? TextOf(widgets::ToastNow().words) : std::string("(no toast)"); }
std::string OptionWords(uint32_t i) { return TextOf(Child(Child(lv_group_get_obj_by_index(G(), i), 0), 0)); }

// Row `index`'s actions sheet open, and option `option` chosen.
void Choose(int index, uint32_t option)
{
    Ring(index);
    Click(RowOf(index));
    Click(lv_group_get_obj_by_index(G(), option));
}

// --- The checks ----------------------------------------------------------------------------------------------------------------------

// Eleven notes over four days: three pages, each row 414 by 79 on a 91 pitch with no box, the record line at the row's inset, the pin only on a follow-up.
void TestPages()
{
    Open(NotesVariant::kN1);
    Check(Rows() == 11 && widgets::TimelinePages(Tl()) == 3, "N1 holds eleven notes on three pages (" + N(Rows()) + ", " + N(widgets::TimelinePages(Tl())) + ")");
    const int want_y[4] = {182, 273, 364, 511};
    for (int i = 0; i < 4; ++i) {
        const Box b = Coords(RowOf(i));
        Check(b.x1 == 42 && b.W() == 414 && b.H() == kRow && b.y1 == want_y[i], "page 1, row " + N(i) + " is 414 by 79 at (42, " + N(want_y[i]) + ") (" + N(b.x1) + ", " + N(b.y1) + ")");
    }
    Check(Coords(RowOf(1)).y1 - Coords(RowOf(0)).y1 == kPitch, "rows stand on a 91 px pitch");
    Check(CounterWords() == "1 of 11", "the counter says 1 of 11, no word after it (" + CounterWords() + ")");
    // The shared steps (timeline_page.h): the rows the days hold, and where a note stands across every day, the walk's index.
    const folloup::FollowupsData &list = folloup::Notes().list;
    Check(folloup::TotalRows(list) == 11 && folloup::AcrossDays(list, 1, 2) == 5 && folloup::AcrossDays(list, 3, 1) == 10, "the shared steps count eleven rows and place the third of Sat 28 Nov at 5");
    const Box counter = Coords(Tl().counter);
    Check(counter.x1 == 42 && counter.y1 == 674 && counter.W() == 414 && counter.H() == 32, "the counter band stands at (42, 674), 414 by 32");
    // No box: the row's first child is the record line, at the row's inset (8) from its left edge and its top.
    Check(lv_obj_get_child_count(RowOf(0)) == 2, "a row holds the record line and the words, no box (" + N(static_cast<int>(lv_obj_get_child_count(RowOf(0)))) + ")");
    const Box row = Coords(RowOf(0)), line = Coords(Line(RowOf(0))), body = Coords(BodyOf(RowOf(0)));
    Check(line.x1 == row.x1 + 8 && line.y1 == row.y1 + 8 && body.x1 == row.x1 + 8, "the record line and the words stand 8 px in from the row, where the box would have stood");
    Check(Coords(GlyphOf(RowOf(0))).x1 == row.x1 + 8, "the transcript glyph's ink stands on the words' edge, 8 px in from the row (" + N(Coords(GlyphOf(RowOf(0))).x1 - row.x1) + ")");
    Check(line.x2 == row.x2 - 8 && body.x2 == row.x2 - 8, "and end 8 px before the row's right edge (" + N(row.x2 - line.x2) + ")");
    Check(TextOf(TimeOf(RowOf(0))) == "9:30 AM" && TagWords(RowOf(0)) == "Note" && TagWords(RowOf(1)) == "Idea", "row 0 reads 9:30 AM, Note; row 1 reads Idea");
    Check(TextOf(BodyOf(RowOf(1))) == "A shared list for the...", "row 1's words are one line cut with the dots (" + TextOf(BodyOf(RowOf(1))) + ")");
    Check(!Pinned(0) && Pinned(1) && !Pinned(2) && Pinned(5), "the pin shows on the two follow-ups, rows 1 and 5, and on no other");
    Check(Coords(PinOf(RowOf(1))).x2 < Coords(TagOf(RowOf(1))).x1, "the pin stands before the tag");
    Check(TextOf(BodyOf(RowOf(2))) == "No transcript" && TextOf(BodyOf(RowOf(8))) == "No transcript", "an audio-only note says No transcript");
    // The pages.
    Ring(4);
    Check(widgets::TimelinePage(Tl()) == 1 && CounterWords() == "5 of 11" && Coords(RowOf(4)).y1 == 182, "focus on row 4 turns to page 2 and says 5 of 11");
    Ring(10);
    Check(widgets::TimelinePage(Tl()) == 2 && CounterWords() == "11 of 11", "focus on row 10 turns to page 3 and says 11 of 11");
    Ring(0);
    Check(widgets::TimelinePage(Tl()) == 0, "focus back on row 0 turns back to page 1");
}

// The walk: every note across every day, then the footer's five tiles, and nothing else is a stop; a screen opens ringless on its first note.
void TestWalk()
{
    Open(NotesVariant::kN1);
    Check(lv_group_get_obj_count(G()) == 16, "sixteen stops: eleven notes and five tiles (" + N(static_cast<int>(lv_group_get_obj_count(G()))) + ")");
    for (uint32_t i = 0; i < lv_group_get_obj_count(G()) && i < 16; ++i) {
        lv_obj_t *want = i < 11 ? RowOf(static_cast<int>(i)) : Tile(i - 11);
        Check(lv_group_get_obj_by_index(G(), i) == want, "stop " + N(static_cast<int>(i)) + " is " + (i < 11 ? "a note" : "a tile") + " in order");
    }
    Check(lv_group_get_focused(G()) == RowOf(0) && !lv_obj_has_state(RowOf(0), LV_STATE_FOCUS_KEY), "the first note is focused with no ring");
    lv_group_focus_obj(RowOf(3));
    lv_group_focus_next(G());
    Settle();
    Check(lv_group_get_focused(G()) == RowOf(4) && widgets::TimelinePage(Tl()) == 1, "DOWN from the last note of a page turns the page");
    lv_group_focus_obj(Tile(4));
    lv_group_focus_next(G());
    Settle();
    Check(lv_group_get_focused(G()) == RowOf(0) && widgets::TimelinePage(Tl()) == 0, "the last tile wraps to the first note, on page 1");
}

// The actions sheet: its title the day and the time, four options and Cancel; the second says what the pin does now.
void TestSheet()
{
    Open(NotesVariant::kN1);
    Click(RowOf(0));
    Check(widgets::SelectSheetOpen() && lv_group_get_obj_count(G()) == 5, "OK on a note opens the actions sheet: four options and Cancel");
    Check(OptionWords(0) == "Open" && OptionWords(1) == "Follow up" && OptionWords(2) == "Make it a to-do" && OptionWords(3) == "Delete",
          "a note that is no follow-up offers Open, Follow up, Make it a to-do, Delete (" + OptionWords(0) + ", " + OptionWords(1) + ", " + OptionWords(2) + ", " + OptionWords(3) + ")");
    Check(lv_group_get_focused(G()) == lv_group_get_obj_by_index(G(), 0), "the sheet opens on Open");
    lv_obj_t *box = Child(lv_screen_active(), lv_obj_get_child_count(lv_screen_active()) - 1);
    Check(TextOf(Child(Child(box, 0), 0)) == "Today, 9:30 AM", "the title is the day and time: " + TextOf(Child(Child(box, 0), 0)));
    Click(lv_group_get_obj_by_index(G(), 4));
    Check(!widgets::SelectSheetOpen() && !folloup::Notes().list.days[0].items[0].pinned && Rows() == 11, "Cancel closes the sheet with nothing changed");
    Check(lv_group_get_focused(G()) == RowOf(0), "and focus is back on the note");
    Click(RowOf(1));
    Check(OptionWords(1) == "Remove follow-up", "on a follow-up the second option reads Remove follow-up (" + OptionWords(1) + ")");
    Click(lv_group_get_obj_by_index(G(), 0));
    Check(!widgets::SelectSheetOpen() && router::Depth() == 2 && !widgets::ToastShowing(), "Open does nothing and tells nothing while the details screen is not built");
}

// Follow up and Remove follow-up set and clear the pin and keep the kind, the place and the count; each tells its outcome.
void TestPin()
{
    Open(NotesVariant::kN1);
    const int ok0 = s_success;
    Choose(0, 1);  // Follow up
    Check(folloup::Notes().list.days[0].items[0].pinned && Pinned(0), "Follow up sets the pin and the row shows it");
    Check(std::string(folloup::Notes().list.days[0].items[0].tag) == "Note", "the note keeps its kind");
    Check(Rows() == 11 && Coords(RowOf(0)).y1 == 182 && CounterWords() == "1 of 11", "nothing moved and the list still counts eleven");
    Check(widgets::ToastShowing() && ToastWords() == "Added to follow-ups" && s_success == ok0 + 1, "the toast says Added to follow-ups, with the success sound (" + ToastWords() + ")");
    Check(lv_group_get_focused(G()) == RowOf(0) && lv_obj_has_state(RowOf(0), LV_STATE_FOCUS_KEY), "the focus and the ring stay on the note: the toast stands under it");
    SaveFrame("n1_followed");
    KeyDown();
    Check(!widgets::ToastShowing(), "the next press takes the outcome away");
    Click(RowOf(0));
    Check(OptionWords(1) == "Remove follow-up", "now the second option reads Remove follow-up");
    Click(lv_group_get_obj_by_index(G(), 1));
    Check(!folloup::Notes().list.days[0].items[0].pinned && !Pinned(0) && Rows() == 11, "Remove follow-up clears the pin and the note stays in Notes");
    Check(widgets::ToastShowing() && ToastWords() == "Removed from follow-ups" && s_success == ok0 + 2, "the toast says Removed from follow-ups (" + ToastWords() + ")");
    SaveFrame("n1_removed");
}

// Make it a to-do is the one action that changes a kind: the note leaves Notes, the focus lands on the next, the toast says where it went.
void TestMakeTodo()
{
    Open(NotesVariant::kN1);
    const int ok0 = s_success;
    Choose(1, 2);
    Check(Rows() == 10 && folloup::Notes().list.days[0].count == 2, "Make it a to-do takes the note out of Notes (" + N(Rows()) + " left)");
    Check(lv_group_get_focused(G()) == RowOf(1) && TextOf(BodyOf(RowOf(1))) == "No transcript", "the focus lands on the note that took its place");
    Check(CounterWords() == "2 of 10", "the counter counts ten (" + CounterWords() + ")");
    Check(widgets::ToastShowing() && ToastWords() == "Moved to to-dos" && s_success == ok0 + 1, "the toast says Moved to to-dos (" + ToastWords() + ")");
    SaveFrame("n1_moved");
    // The last of a day takes the day with it, and the last of the list leaves the empty state.
    Open(NotesVariant::kN2);
    Choose(0, 2);
    Check(Rows() == 0 && !Hidden(fn::EmptyState()) && Hidden(Tl().frame), "the only note moved: the empty state shows");
    Check(lv_group_get_focused(G()) == Tile(0) && lv_group_get_obj_count(G()) == 5, "and the focus lands on the footer's first tile, the only stops left");
}

// Delete asks first, opens on Cancel; Cancel changes nothing; accepted, the note goes and the toast says so.
void TestDelete()
{
    Open(NotesVariant::kN1);
    Ring(5);
    Click(RowOf(5));
    Click(lv_group_get_obj_by_index(G(), 3));
    Check(widgets::DialogOpen() && !widgets::SelectSheetOpen(), "Delete opens the dialog and closes the sheet");
    Check(lv_group_get_obj_count(G()) == 2 && lv_group_get_focused(G()) == lv_group_get_obj_by_index(G(), 0), "the dialog's stops are Cancel and Delete, and it opens on Cancel");
    SaveFrame("n1_dialog");
    Click(lv_group_get_obj_by_index(G(), 0));
    Check(!widgets::DialogOpen() && Rows() == 11 && !widgets::ToastShowing(), "Cancel closes it and the note stays, with no news");
    Check(lv_group_get_focused(G()) == RowOf(5), "focus is back on the note");
    const int ok0 = s_success;
    Click(RowOf(5));
    Click(lv_group_get_obj_by_index(G(), 3));
    Click(lv_group_get_obj_by_index(G(), 1));
    Check(!widgets::DialogOpen() && Rows() == 10 && folloup::Notes().list.days[1].count == 3, "Delete takes the note out of its day (" + N(Rows()) + " left)");
    Check(lv_group_get_focused(G()) == RowOf(5) && CounterWords() == "6 of 10", "the focus lands on the note that took its place: 6 of 10 (" + CounterWords() + ")");
    Check(ToastWords() == "Note deleted" && s_success == ok0 + 1, "the toast says Note deleted, with the success sound (" + ToastWords() + ")");
    SaveFrame("n1_deleted");
    // Deleting down to nothing: the last note, its day, then the list.
    Open(NotesVariant::kN8);
    Choose(3, 3);
    Click(lv_group_get_obj_by_index(G(), 1));
    Check(Rows() == 3 && folloup::Notes().list.day_count == 1, "the other year's only note goes with its day (" + N(Rows()) + " left)");
    Check(lv_group_get_focused(G()) == RowOf(2), "the focus lands on the new last note");
}

// Each refusal: an error toast in the words that say why, the error sound once, the screen as it was.
void TestRefusals()
{
    struct Row {
        NotesVariant variant;
        int index;
        uint32_t option;
        bool dialog;
        const char *words;
        const char *frame;
    };
    const Row rows[] = {
        {NotesVariant::kN9, 0, 3, true, "Couldn\xE2\x80\x99t delete the note. Try again.", "n9_delete_failed"},
        {NotesVariant::kN10, 0, 1, false, "Couldn\xE2\x80\x99t add it to follow-ups. Try again.", "n10_follow_failed"},
        {NotesVariant::kN10, 1, 1, false, "Couldn\xE2\x80\x99t remove it from follow-ups. Try again.", "n10_remove_failed"},
        {NotesVariant::kN11, 0, 2, false, "Couldn\xE2\x80\x99t make it a to-do. Try again.", "n11_todo_failed"},
        {NotesVariant::kN12, 0, 3, true, "Couldn\xE2\x80\x99t delete: no SD card. Insert one and try again.", "n12_delete_nocard"},
        {NotesVariant::kN12, 0, 1, false, "Couldn\xE2\x80\x99t add it: no SD card. Insert one and try again.", "n12_follow_nocard"},
        {NotesVariant::kN12, 1, 1, false, "No SD card, so nothing changed. Insert one and try again.", "n12_remove_nocard"},
        {NotesVariant::kN12, 0, 2, false, "No SD card, so nothing changed. Insert one and try again.", "n12_todo_nocard"},
    };
    for (const Row &row : rows) {
        Open(row.variant);
        const int bad0 = s_error, ok0 = s_success;
        const bool pinned = Pinned(row.index);
        Choose(row.index, row.option);
        if (row.dialog) {
            Click(lv_group_get_obj_by_index(G(), 1));
        }
        Check(ToastWords() == row.words && s_error == bad0 + 1 && s_success == ok0, std::string(row.frame) + ": the error toast says \"" + row.words + "\" (" + ToastWords() + ")");
        Check(Rows() == 11 && Pinned(row.index) == pinned && folloup::Notes().list.days[0].count == 3, std::string(row.frame) + ": the screen and the model are as they were");
        SaveFrame(row.frame);
    }
}

// A note that has gone from the model while its sheet is open: Follow up is answered as a refusal in its own words, never with silence, and the screen is as it was. The
// card is in, so the no-card sentence would be untrue.
void TestGoneWhileOpen()
{
    Open(NotesVariant::kN1);
    const int bad0 = s_error, ok0 = s_success;
    Ring(0);
    Click(RowOf(0));
    const std::string id = folloup::Notes().list.days[0].items[0].recording_id;
    folloup::DeleteNote(id.c_str());  // behind the screen's back: its rows still show it
    Click(lv_group_get_obj_by_index(G(), 1));
    Check(widgets::ToastShowing() && ToastWords() == "Couldn’t add it to follow-ups. Try again." && s_error == bad0 + 1 && s_success == ok0,
          "Follow up on a note the model no longer has: Follow up's own error (" + ToastWords() + ")");
    Check(Rows() == 11 && !Pinned(0), "the screen is as it was");
}

// The transcription of an audio-only note: the wait toast and the row saying Transcribing…, then each outcome once.
void TestTranscribing()
{
    Open(NotesVariant::kN5);
    const int ok0 = s_success, bad0 = s_error;
    Check(widgets::ToastShowing() && ToastWords() == "Transcribing\xE2\x80\xA6" && s_success == ok0 && s_error == bad0, "N5 opens on the wait toast, with no sound");
    Check(TextOf(BodyOf(RowOf(2))) == "Transcribing\xE2\x80\xA6", "the note's line says Transcribing\xE2\x80\xA6");
    Ring(2);
    SaveFrame("n5_wait");
    const Box toast = Coords(widgets::ToastNow().box);
    Check(toast.x1 == 16 && toast.W() == 448 && toast.H() == 64 && toast.y2 + 1 == 720 - 24, "the toast stands 16 in, 448 wide, its foot 24 over the footer's tiles (" + N(toast.y1) + ".." + N(toast.y2) + ")");
    Check(lv_obj_get_group(widgets::ToastNow().box) == nullptr && !lv_obj_has_flag(widgets::ToastNow().box, LV_OBJ_FLAG_CLICKABLE), "the toast is no stop and takes no touch");
    Check(widgets::ToastShowing() && lv_obj_has_state(RowOf(2), LV_STATE_FOCUS_KEY), "a press does not take a wait away and the ring over it stays");
    KeyDown();
    Check(widgets::ToastShowing(), "a press leaves the wait up");
    // The outcome lands: the note has its words, the toast replaces the wait.
    folloup::FinishNoteTranscription(true);
    fn::Apply(folloup::Notes(), folloup::Status());
    Check(ToastWords() == "Transcript saved" && s_success == ok0 + 1, "the toast says Transcript saved, with the success sound (" + ToastWords() + ")");
    Check(TextOf(BodyOf(RowOf(2))) == "Order the compost and..." && lv_group_get_focused(G()) == RowOf(2), "the note shows its words and the focus stays on it (" + TextOf(BodyOf(RowOf(2))) + ")");
    Check(Rows() == 11 && Coords(RowOf(2)).y1 == 364, "nothing moved");
    SaveFrame("n5_saved");
    // Built again after the outcome: nothing shown, nothing sounded.
    Open(NotesVariant::kN5);
    folloup::FinishNoteTranscription(false);
    fn::Apply(folloup::Notes(), folloup::Status());
    Check(ToastWords() == "Couldn\xE2\x80\x99t transcribe. Try again." && s_error == bad0 + 1, "a failure's toast says Couldn\xE2\x80\x99t transcribe. Try again. (" + ToastWords() + ")");
    Check(TextOf(BodyOf(RowOf(2))) == "No transcript", "the note says No transcript again");
    SaveFrame("n5_failed");
    Open(NotesVariant::kN5);
    folloup::FinishNoteTranscription(false, folloup::TranscribeFailure::kLimit);
    fn::Apply(folloup::Notes(), folloup::Status());
    Check(widgets::ToastNow().box != nullptr && Coords(widgets::ToastNow().box).H() == 128, "Gemini\xE2\x80\x99s limit takes three lines, 128 px");
    SaveFrame("n5_limit");
    router::PopToRoot();
    Settle();
    router::PushRoute("notes");
    Settle();
    Check(!widgets::ToastShowing() && s_error == bad0 + 2, "a screen built again after the outcome shows no toast and sounds nothing");
    Check(!folloup::FinishNoteTranscription(true), "no transcription is in flight once it ended");
}

// An outcome that replaced the wait goes at the next press, and the wait shows again while the transcription runs.
void TestWaitAgain()
{
    Open(NotesVariant::kN5);
    Choose(0, 1);  // Follow up on the first note: its news replaces the wait
    Check(ToastWords() == "Added to follow-ups", "the outcome replaces the wait");
    KeyDown();
    Check(widgets::ToastShowing() && ToastWords() == "Transcribing\xE2\x80\xA6", "at the next press the wait shows again while the transcription runs");
}

// The empty and no-card states: the bulb and one line, no header, no rail, no counter; the mic slashed with no card.
void TestEmpty()
{
    Open(NotesVariant::kN6);
    lv_obj_t *empty = fn::EmptyState();
    Check(!Hidden(empty) && Hidden(Tl().frame) && TextOf(Child(empty, 1)) == "No notes yet", "no notes: the empty state shows and says No notes yet (" + TextOf(Child(empty, 1)) + ")");
    const Box icon = Coords(Child(empty, 0));
    Check(icon.W() == 38 && icon.H() == 56 && icon.y1 == 347, "the bulb is 38 by 56 in the 64 px art box, centred on the band (" + N(icon.W()) + " by " + N(icon.H()) + " at y " + N(icon.y1) + ")");
    Check(lv_group_get_obj_count(G()) == 5 && !widgets::ToastShowing(), "only the five tiles are stops, and there is no news");
    SaveFrame("n6_empty");
    Open(NotesVariant::kN7);
    Check(TextOf(Child(fn::EmptyState(), 1)) == "No SD card", "no card: the words are No SD card");
    lv_obj_t *mic = Child(fn::Footer(), 0);
    Check(static_cast<const lv_image_dsc_t *>(lv_image_get_src(Child(mic, 0)))->header.w == 37, "no card: the mic is the slashed one");
    SaveFrame("n7_nocard");
}

// The other variants: one left, long words, an audio-only note first, the extremes.
void TestVariants()
{
    Open(NotesVariant::kN2);
    Check(Rows() == 1 && CounterWords() == "1 of 1", "N2: one note, 1 of 1");
    SaveFrame("n2_one");
    Open(NotesVariant::kN3);
    Check(TextOf(BodyOf(RowOf(0))) == "Ideas for the garden:..." && Coords(BodyOf(RowOf(0))).W() == 414 - 16, "N3: long words are cut to one line with the dots (" + TextOf(BodyOf(RowOf(0))) + ")");
    Ring(0);
    SaveFrame("n3_long");
    Open(NotesVariant::kN4);
    Check(Rows() == 3 && TextOf(BodyOf(RowOf(0))) == "No transcript" && TextOf(BodyOf(RowOf(1))) == "No transcript" && Pinned(1), "N4: two audio-only notes first, the second a follow-up");
    Ring(1);
    SaveFrame("n4_audio");
    Open(NotesVariant::kN8);
    Check(Rows() == 4, "N8: four notes");
    Check(TextOf(TimeOf(RowOf(0))) == "10:42 AM" && Pinned(0) && TagWords(RowOf(0)) == "Note", "N8's first note is the widest header line: 10:42 AM, the pin, Note");
    const Box line = Coords(Line(RowOf(0))), tag = Coords(TagOf(RowOf(0))), dur = Coords(Child(Line(RowOf(0)), 3)), pin = Coords(PinOf(RowOf(0)));
    Check(dur.x2 < pin.x1 && pin.x2 < tag.x1 && tag.x2 <= line.x2, "the widest line fits: the length, the pin and the tag clear each other (" + N(pin.x1 - dur.x2) + " px to the pin)");
    Check(TextOf(BodyOf(RowOf(2))) == "Transcribing\xE2\x80\xA6", "N8's audio-only note says Transcribing\xE2\x80\xA6");
    Ring(0);
    SaveFrame("n8_extremes");
    Ring(3);
    SaveFrame("n8_old");
}

// A toast that covers the focused note takes its ring off, and the next press shows it again and presses nothing. A one-line toast stands under page 1's last
// note; the card-gone refusal takes three lines and reaches it.
void TestRingUnderToast()
{
    Open(NotesVariant::kN12);
    Choose(3, 1);  // Follow up on the page's last note
    const Box row = Coords(RowOf(3)), toast = Coords(widgets::ToastNow().box);
    Check(toast.H() == 128 && row.y2 + 8 >= toast.y1, "the three-line toast reaches the last note's ring (" + N(row.y2) + ", " + N(toast.y1) + ")");
    Check(lv_group_get_focused(G()) == RowOf(3) && !lv_obj_has_state(RowOf(3), LV_STATE_FOCUS_KEY), "the ring is off the note the toast covers, and the focus is still on it");
    SaveFrame("n12_ring_under_toast");
    KeyDown();
    Check(!widgets::ToastShowing() && lv_obj_has_state(RowOf(3), LV_STATE_FOCUS_KEY) && !Pinned(3), "the next press takes the toast away and shows the ring, and does nothing more");
    Check(!widgets::SelectSheetOpen(), "that press opened no sheet");
    // A one-line toast clears the note, and the ring stays.
    Open(NotesVariant::kN1);
    Choose(3, 1);
    Check(widgets::ToastNow().box != nullptr && Coords(widgets::ToastNow().box).H() == 64 && lv_obj_has_state(RowOf(3), LV_STATE_FOCUS_KEY),
          "a one-line toast stands clear of the note, and its ring stays");
}

// The Sticky tile opens the overlay over Notes, and Close gives the buttons back.
void TestStickyTile()
{
    Open(NotesVariant::kN1);
    lv_group_focus_obj(Tile(3));
    Click(Tile(3));
    Check(folloup::sticky::IsOpen() && router::Depth() == 2, "the footer's Sticky tile opens the overlay over Notes");
    Click(folloup::sticky::PartsOpen().close);
    Check(!folloup::sticky::IsOpen() && lv_group_get_focused(G()) == Tile(3), "Close closes it and the focus goes back to the tile");
}

// Every state the draft draws that no check above saved, to build/host/notes for the gate-2 sheet.
void SaveStates()
{
    Open(NotesVariant::kN1);
    Ring(0);
    SaveFrame("n1_p1");
    Ring(1);
    SaveFrame("n1_pin");
    Ring(2);
    SaveFrame("n1_audio");
    Ring(4);
    SaveFrame("n1_p2");
    Ring(9);
    SaveFrame("n1_p3");
    Ring(10);
    SaveFrame("n1_last");
    // The actions sheet on a note that is a follow-up, and on one that is not.
    Ring(1);
    Click(RowOf(1));
    if (lv_obj_t *fo = lv_group_get_focused(G())) lv_obj_add_state(fo, LV_STATE_FOCUS_KEY);
    Settle();
    SaveFrame("n1_sheet_pinned");
    widgets::CloseSelectSheet();
    Settle();
    Ring(0);
    Click(RowOf(0));
    if (lv_obj_t *fo = lv_group_get_focused(G())) lv_obj_add_state(fo, LV_STATE_FOCUS_KEY);
    Settle();
    SaveFrame("n1_sheet");
    widgets::CloseSelectSheet();
    Settle();
}

// --- The live list (FOLLOUP_UI_PORT §19, the lists): a stand-in for live_model's hook ---

using FB = folloup::FollowupBody;
constexpr folloup::FollowupItem kLiveA = {"live-a", "9:15 AM", "8 s", "Note", "", true, FB::kNone, false};
constexpr folloup::FollowupItem kLiveB = {"live-b", "8:00 AM", "5 s", "Idea", "", true, FB::kNone, false};
constexpr folloup::FollowupItem kLiveNew = {"live-new", "10:00 AM", "3 s", "Note", "", true, FB::kNone, false};
constexpr folloup::FollowupItem kLiveTwo[] = {kLiveA, kLiveB};
constexpr folloup::FollowupItem kLiveThree[] = {kLiveNew, kLiveA, kLiveB};
constexpr folloup::FollowupDay kLiveDayTwo[] = {{"Today", kLiveTwo, 2}};
constexpr folloup::FollowupDay kLiveDayThree[] = {{"Today", kLiveThree, 3}};
const folloup::FollowupsData kLiveBefore = {true, kLiveDayTwo, 1};
const folloup::FollowupsData kLiveAfter = {true, kLiveDayThree, 1};
constexpr folloup::FollowupDay kLiveDayB[] = {{"Today", &kLiveB, 1}};
const folloup::FollowupsData kLiveOnlyB = {true, kLiveDayB, 1};
const folloup::FollowupsData *s_live = &kLiveBefore;
folloup::NoteWrite s_live_answer = folloup::NoteWrite::kDone;

const folloup::FollowupsData &LiveRead() { return *s_live; }
folloup::NoteWrite LiveFollowUp(const char *, bool) { return s_live_answer; }
folloup::NoteWrite LiveAct(const char *) { return s_live_answer; }
constexpr folloup::LiveNotes kLiveHook = {LiveRead, LiveFollowUp, LiveAct, LiveAct};

// The hook's rows, not the variant's. The list read again under the screen keeps the focus on its recording; changed
// under the actions sheet, nothing is drawn while the sheet stands, and Cancel draws the new list at once; the focused
// recording gone, the focus lands on the row in its place. A write the card refused for no card says so.
void TestLive()
{
    folloup::SetLiveNotes(&kLiveHook);
    s_live = &kLiveBefore;
    Open(NotesVariant::kN1);
    Check(Rows() == 2, "live: the hook's two rows, not N1's");
    Ring(1);  // live-b
    s_live = &kLiveAfter;
    folloup::notes::Reload();
    Check(Rows() == 3 && lv_group_get_focused(G()) == RowOf(2), "live: a row added above, the focus stays on live-b");

    Ring(1);  // live-a
    Click(RowOf(1));
    Check(widgets::SelectSheetOpen(), "live: the sheet opens on live-a");
    s_live = &kLiveBefore;
    Check(!folloup::notes::ListChanged() && Rows() == 3,
          "live: changed under the sheet: nothing drawn, three rows stand");
    Click(lv_group_get_obj_by_index(G(), 4));  // Cancel
    Check(!widgets::SelectSheetOpen() && Rows() == 2 && !folloup::notes::ShowIfStale(),
          "live: Cancel closes it and the two rows are drawn at once, once");

    Ring(0);  // live-a
    s_live = &kLiveOnlyB;
    folloup::notes::Reload();
    Check(Rows() == 1 && lv_group_get_focused(G()) == RowOf(0),
          "live: the focused recording gone, the focus on live-b");

    s_live_answer = folloup::NoteWrite::kNoCard;
    const int bad0 = s_error;
    Choose(0, 1);  // Follow up
    Check(widgets::ToastShowing() && ToastWords() == folloup::words::kFollowNoCard && s_error == bad0 + 1,
          "live: Follow up with no card says so (" + ToastWords() + ")");
    s_live_answer = folloup::NoteWrite::kDone;
    folloup::SetLiveNotes(nullptr);
    Open(NotesVariant::kN1);
}

void RunChecks()
{
    TestPages();
    TestWalk();
    TestSheet();
    TestPin();
    TestMakeTodo();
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
            std::printf("notes test: LVGL took no more memory\n");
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
        std::printf("notes test: ui or the router did not start\n");
        return 1;
    }
    app_hooks::OnHomeBuilt(folloup::home::Build);
    app_hooks::OnHomeEntered(folloup::home::Enter);
    app_hooks::Seal();
    if (router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)) != ESP_OK) {
        std::printf("notes test: home did not build\n");
        return 1;
    }
    static const router::Route kRoutes[] = {{"notes", router::NoParam<folloup::notes::Make>}};
    router::AddRoutes({kRoutes, 1});
    Settle();
    mkdir("build/host/notes", 0755);
    s_geo = std::fopen("build/host/notes/geometry.jsonl", "w");

    RunChecks();
    if (s_geo != nullptr) {
        std::fclose(s_geo);
    }
    std::printf("notes test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
