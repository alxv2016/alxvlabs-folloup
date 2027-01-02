// Host test of Notes (components/folloup/notes.cpp) on LVGL's real objects, the real fonts, the real widgets, the real router and the kit's Toast, on the computer with no
// board, drawn from the live model over the services' stand-ins (tests/host/stand_ins/world.h; FOLLOUP_UI_PORT §6, step 3b): the card's recordings, the clock, the gauge,
// Wi-Fi and Gemini are set in the world, the live model boots over them, and the screen draws what the ported logic makes of them. Every state the approved mock draws —
// the first page with the ring on a note, a pinned note, an audio-only note, the second and last pages, the actions sheet on a note that is a follow-up and on one that is
// not, Delete asking first, the deleted toast, the wait toast, the empty state — each drawn as the glass draws it, partial and full, to build/host/notes/*.pgm for the gate-2
// sheet beside the approved mock, and what must hold of them: eleven notes over four days on three pages, the rows with no box and the record line at the row's inset, the
// pin only on a follow-up, the walk, the four actions and what each writes to the card (Follow up and Remove follow-up set and clear the pin and keep the kind, Make it a
// to-do is the one that moves a note out, Delete asks first and opens on Cancel), each outcome's toast with its sound, each refusal the card gives, the transcription a
// save starts and its outcomes, the empty and no-card words and the slashed mic (FOLLOUP_UI_PORT §11).
// host-sources: @tests/host/stand_ins/live.sources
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
#include "../../components/folloup/details.h"
#include "../../components/folloup/followups.h"
#include "../../components/folloup/footer.h"
#include "../../components/folloup/home.h"
#include "../../components/folloup/model.h"
#include "../../components/folloup/news.h"
#include "../../components/folloup/notes.h"
#include "../../components/folloup/record.h"
#include "../../components/folloup/sticky.h"
#include "../../components/folloup/timeline_page.h"
#include "language/language.h"
#include "language/strings.h"
#include "lvgl.h"
#include "stand_ins/glass_words.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "stand_ins/world.h"
#include "ui.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"

namespace dt = design_tokens;
namespace fn = folloup::notes;
namespace archive = recording_archive_service;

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

constexpr int kRow = 81, kPitch = 93;  // 79 and 91 before "p" and "q" went a cell deeper: the words' ink to their descenders is 2 px more

// --- The card the live model reads ----------------------------------------------------------------------------------------------------

using archive::RecordingEntry;
using archive::RecordingTag;
using Card = std::vector<RecordingEntry>;
constexpr RecordingTag kNote = RecordingTag::kNote, kIdea = RecordingTag::kIdea;

// The clock reads Monday 30 Nov 2026, so Saturday 28 Nov is two days back and its header names the day.
std::tm Nov(int day, int hour, int minute) { return world::At(2026, 11, day, hour, minute); }
RecordingEntry Rec(const char *id, RecordingTag tag, const std::tm &at, uint32_t ms, const char *words, bool follow_up = false)
{
    return world::Recording(id, tag, at, ms, words, follow_up);
}

constexpr const char *kLongWords =
    "Ideas for the garden: raised beds by the fence, a compost bin behind the shed, a bench under the apple tree, and a path of flat stones to the gate.";
constexpr const char *kTranscribed = "Order the compost and the cedar boards before the weekend.";
constexpr const char *kSavedId = "20261222-101500-ab12";  // the id the session's stand-in gives each save

// Eleven notes and ideas over four days, two of them follow-ups and two audio only: the approved draw's list.
Card Eleven()
{
    return {
        Rec("20261130-093000-n001", kNote, Nov(30, 9, 30), 2000, "Ideas for the garden: raised beds by the fence"),
        Rec("20261130-084000-n002", kIdea, Nov(30, 8, 40), 4000, "A shared list for the team offsite", true),
        Rec("20261130-080200-n003", kNote, Nov(30, 8, 2), 3000, ""),
        Rec("20261128-183000-n004", kNote, Nov(28, 18, 30), 1000, "Notes from the call with the landlord"),
        Rec("20261128-161000-n005", kIdea, Nov(28, 16, 10), 3000, "A podcast about old maps"),
        Rec("20261128-110500-n006", kNote, Nov(28, 11, 5), 9000, "Water the plants on the balcony", true),
        Rec("20261128-092000-n007", kIdea, Nov(28, 9, 20), 4000, "Book the venue before the price goes up"),
        Rec("20261126-174500-n008", kNote, Nov(26, 17, 45), 2000, "Renew the parking permit online"),
        Rec("20261126-131500-n009", kNote, Nov(26, 13, 15), 8000, ""),
        Rec("20261124-195000-n010", kIdea, Nov(24, 19, 50), 1000, "A reading corner by the window"),
        Rec("20261124-153000-n011", kNote, Nov(24, 15, 30), 3000, "Send the signed lease back to Priya"),
    };
}

// Two audio-only notes first, the second a follow-up. The approved draw put a 9:30 AM note last, under 8:02 and 7:15; the live list is newest first, so it is 7:00 AM here.
Card AudioFirst()
{
    return {
        Rec("20261130-080200-n003", kNote, Nov(30, 8, 2), 3000, ""),
        Rec("20261130-071500-n012", kNote, Nov(30, 7, 15), 5000, "", true),
        Rec("20261130-070000-n001", kNote, Nov(30, 7, 0), 2000, "Ideas for the garden: raised beds by the fence"),
    };
}

// The widest header line first (an 8-character time, "10 s", the pin and "Note"), an audio-only note, and a day of another year; the bar's clock at 12:00 PM. The approved
// draw had 12:00 PM and 11:30 AM under 10:42 AM; the live list is newest first, so they are 10:30 and 10:15 AM here.
Card Extremes()
{
    return {
        Rec("20261130-104200-n041", kNote, Nov(30, 10, 42), 10000, "Ideas for the garden: raised beds by the fence", true),
        Rec("20261130-103000-n042", kIdea, Nov(30, 10, 30), 10000, "A shared list for the team offsite", true),
        Rec("20261130-101500-n043", kNote, Nov(30, 10, 15), 10000, ""),
        Rec("20251126-113000-n044", kIdea, world::At(2025, 11, 26, 11, 30), 7000, "A reading corner by the window"),
    };
}

// The world as the bar shows it — the clock at `now`, the gauge at `percent`, Wi-Fi joined and Gemini ready — with `card` on the card, and the live model booted over it.
void World(const Card &card, std::tm now = Nov(30, 10, 42), int percent = 82, bool mounted = true)
{
    world::Reset();
    world::clock_valid = true;
    world::now = now;
    world::percent = percent;
    world::listing = card;
    world::mounted = mounted;
    world::gemini_ready = true;
    world::gemini_network = true;
    world::wifi.connected = true;
    world::wifi.ssid = "Home";
    world::wifi.saved_ssid = "Home";
    world::wifi.has_saved_credentials = true;
    world::Boot();
    world::WifiEvent(wifi_service::State::kConnected, "192.168.1.20");
    world::GeminiEvent();
    Settle();
}

// The card changed under the screen, as another task's write does: the archive rescans and the status task lists it.
void CardChanged()
{
    world::ArchiveChanged();
    world::Poll();
    Settle();
}

// Notes built afresh through the router over the world as it stands: Home under it, the screen on top, no ring.
void Open()
{
    if (widgets::SelectSheetOpen()) widgets::CloseSelectSheet();
    if (widgets::DialogOpen()) widgets::CloseDialog();
    folloup::sticky::Close();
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

// Eleven notes over four days: three pages, each row 414 by 81 on a 93 pitch with no box, the record line at the row's inset, the pin only on a follow-up.
void TestPages()
{
    World(Eleven());
    Open();
    Check(Rows() == 11 && widgets::TimelinePages(Tl()) == 3, "eleven notes on the card make three pages (" + N(Rows()) + ", " + N(widgets::TimelinePages(Tl())) + ")");
    const int want_y[4] = {182, 275, 368, 517};
    for (int i = 0; i < 4; ++i) {
        const Box b = Coords(RowOf(i));
        Check(b.x1 == 42 && b.W() == 414 && b.H() == kRow && b.y1 == want_y[i], "page 1, row " + N(i) + " is 414 by 81 at (42, " + N(want_y[i]) + ") (" + N(b.x1) + ", " + N(b.y1) + ")");
    }
    Check(Coords(RowOf(1)).y1 - Coords(RowOf(0)).y1 == kPitch, "rows stand on a 93 px pitch");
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
    World(Eleven());
    Open();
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
    World(Eleven());
    Open();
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
    Check(!widgets::SelectSheetOpen() && router::Depth() == 3 && folloup::details::Root() == lv_screen_active() && !widgets::ToastShowing(),
          "Open closes the sheet and opens the note's Details over Notes, with no news");
    router::Pop();
    Settle();
    Check(router::Depth() == 2 && fn::Root() == lv_screen_active() && Rows() == 11, "Back from Details is Notes as it was");
}

// Follow up and Remove follow-up set and clear the pin and keep the kind, the place and the count; each tells its outcome.
void TestPin()
{
    World(Eleven());
    Open();
    const int ok0 = s_success;
    Choose(0, 1);  // Follow up
    Check(folloup::Notes().list.days[0].items[0].pinned && Pinned(0), "Follow up sets the pin and the row shows it");
    Check(world::listing[0].metadata.follow_up && !world::listing[0].metadata.follow_up_completed && world::listing[0].metadata.tag == kNote,
          "the card's recording is a follow-up now, still a Note");
    Check(folloup::Notes().list.days[0].items[0].kind == folloup::RecordTag::kNote, "the note keeps its kind");
    Check(Rows() == 11 && Coords(RowOf(0)).y1 == 182 && CounterWords() == "1 of 11", "nothing moved and the list still counts eleven");
    Check(widgets::ToastShowing() && ToastWords() == "Added to follow-ups" && s_success == ok0 + 1, "the toast says Added to follow-ups, with the success sound (" + ToastWords() + ")");
    Check(lv_group_get_focused(G()) == RowOf(0) && lv_obj_has_state(RowOf(0), LV_STATE_FOCUS_KEY), "the focus and the ring stay on the note: the toast stands under it");
    SaveFrame("n1_followed");
    KeyDown();
    Check(!widgets::ToastShowing(), "the next press takes the outcome away");
    Click(RowOf(0));
    Check(OptionWords(1) == "Remove follow-up", "now the second option reads Remove follow-up");
    Click(lv_group_get_obj_by_index(G(), 1));
    Check(!folloup::Notes().list.days[0].items[0].pinned && !Pinned(0) && Rows() == 11 && !world::listing[0].metadata.follow_up,
          "Remove follow-up clears the pin on the card and the row, and the note stays in Notes");
    Check(widgets::ToastShowing() && ToastWords() == "Removed from follow-ups" && s_success == ok0 + 2, "the toast says Removed from follow-ups (" + ToastWords() + ")");
    SaveFrame("n1_removed");
}

// Make it a to-do is the one action that changes a kind: the note leaves Notes, the focus lands on the next, the toast says where it went.
void TestMakeTodo()
{
    World(Eleven());
    Open();
    const int ok0 = s_success;
    Choose(1, 2);
    Check(Rows() == 10 && folloup::Notes().list.days[0].count == 2, "Make it a to-do takes the note out of Notes (" + N(Rows()) + " left)");
    Check(world::listing[1].metadata.tag == RecordingTag::kTask, "the card's recording is a To-do now");
    Check(lv_group_get_focused(G()) == RowOf(1) && TextOf(BodyOf(RowOf(1))) == "No transcript", "the focus lands on the note that took its place");
    Check(CounterWords() == "2 of 10", "the counter counts ten (" + CounterWords() + ")");
    Check(widgets::ToastShowing() && ToastWords() == "Moved to to-dos" && s_success == ok0 + 1, "the toast says Moved to to-dos (" + ToastWords() + ")");
    SaveFrame("n1_moved");
    // The last of a day takes the day with it, and the last of the list leaves the empty state.
    World({Eleven()[0]});
    Open();
    Choose(0, 2);
    Check(Rows() == 0 && !Hidden(fn::EmptyState()) && Hidden(Tl().frame), "the only note moved: the empty state shows");
    Check(lv_group_get_focused(G()) == Tile(0) && lv_group_get_obj_count(G()) == 5, "and the focus lands on the footer's first tile, the only stops left");
}

// Delete asks first, opens on Cancel; Cancel changes nothing; accepted, the note goes and the toast says so.
void TestDelete()
{
    World(Eleven());
    Open();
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
    Check(world::listing.size() == 10, "the recording is gone from the card");
    // Deleting down to nothing: the last note, its day, then the list.
    World(Extremes(), Nov(30, 12, 0), 100);
    Open();
    Choose(3, 3);
    Click(lv_group_get_obj_by_index(G(), 1));
    Check(Rows() == 3 && folloup::Notes().list.day_count == 1, "the other year's only note goes with its day (" + N(Rows()) + " left)");
    Check(lv_group_get_focused(G()) == RowOf(2), "the focus lands on the new last note");
}

// Each refusal: an error toast in the words that say why, the error sound once, the screen as it was. The card refuses the write, or is taken out once the list is drawn.
void TestRefusals()
{
    struct Row {
        bool card_out;  // false: the card is in and refuses the write
        int index;
        uint32_t option;
        bool dialog;
        const char *words;
        const char *frame;
    };
    const Row rows[] = {
        {false, 0, 3, true, "Couldn\xE2\x80\x99t delete the note. Try again.", "n9_delete_failed"},
        {false, 0, 1, false, "Couldn\xE2\x80\x99t add it to follow-ups. Try again.", "n10_follow_failed"},
        {false, 1, 1, false, "Couldn\xE2\x80\x99t remove it from follow-ups. Try again.", "n10_remove_failed"},
        {false, 0, 2, false, "Couldn\xE2\x80\x99t make it a to-do. Try again.", "n11_todo_failed"},
        {true, 0, 3, true, "Couldn\xE2\x80\x99t delete: no SD card. Insert one and try again.", "n12_delete_nocard"},
        {true, 0, 1, false, "Couldn\xE2\x80\x99t add it: no SD card. Insert one and try again.", "n12_follow_nocard"},
        {true, 1, 1, false, "No SD card, so nothing changed. Insert one and try again.", "n12_remove_nocard"},
        {true, 0, 2, false, "No SD card, so nothing changed. Insert one and try again.", "n12_todo_nocard"},
    };
    for (const Row &row : rows) {
        World(Eleven());
        Open();
        if (row.card_out) {
            world::mounted = false;  // the card taken out, with the list still drawn
        } else {
            world::write_ok = false;  // the card in, refusing the write
        }
        const Card before = world::listing;
        const int bad0 = s_error, ok0 = s_success;
        const bool pinned = Pinned(row.index);
        Choose(row.index, row.option);
        if (row.dialog) {
            Click(lv_group_get_obj_by_index(G(), 1));
        }
        Check(ToastWords() == row.words && s_error == bad0 + 1 && s_success == ok0, std::string(row.frame) + ": the error toast says \"" + row.words + "\" (" + ToastWords() + ")");
        bool same = world::listing.size() == before.size();
        for (size_t i = 0; same && i < before.size(); ++i) {
            same = world::listing[i].metadata.follow_up == before[i].metadata.follow_up && world::listing[i].metadata.tag == before[i].metadata.tag;
        }
        Check(Rows() == 11 && Pinned(row.index) == pinned && folloup::Notes().list.days[0].count == 3 && same,
              std::string(row.frame) + ": the screen and the card are as they were");
        SaveFrame(row.frame);
    }
}

// A note deleted from the card by another task while its sheet is open: nothing is drawn under the sheet, Follow up is answered as a refusal in its own words, never with
// silence, and nothing is written. The card is in, so the no-card sentence would be untrue.
void TestGoneWhileOpen()
{
    World(Eleven());
    Open();
    const int bad0 = s_error, ok0 = s_success;
    Ring(0);
    Click(RowOf(0));
    world::listing.erase(world::listing.begin());  // behind the screen's back
    CardChanged();
    Check(widgets::SelectSheetOpen() && Rows() == 11, "the list read again under the sheet: nothing drawn, the sheet stands");
    Click(lv_group_get_obj_by_index(G(), 1));
    Check(widgets::ToastShowing() && ToastWords() == "Couldn’t add it to follow-ups. Try again." && s_error == bad0 + 1 && s_success == ok0,
          "Follow up on a note the card no longer has: Follow up's own error (" + ToastWords() + ")");
    int follow_ups = 0;
    for (const RecordingEntry &entry : world::listing) {
        follow_ups += entry.metadata.follow_up ? 1 : 0;
    }
    Check(world::listing.size() == 10 && follow_ups == 2, "nothing was written to the card: its two follow-ups as they were");
    Check(Rows() == 10 && TextOf(TimeOf(RowOf(0))) == "8:40 AM", "with the sheet gone the screen shows the card as it is: ten notes, 8:40 AM first (" + N(Rows()) + ")");
}

// The ten notes N1 keeps besides its audio-only 8:02 AM one, whose place the note just recorded takes.
Card TenAndASave()
{
    Card card = Eleven();
    card.erase(card.begin() + 2);
    return card;
}

// A note recorded over Notes, as a person does it: OK held, the clip ended, Note chosen on the sheet. With Gemini ready the session starts its transcription with the save,
// and the card holds the recording, which the next listing shows at the top, its line saying Transcribing…, under the wait toast. The ring on it.
void RecordANote()
{
    world::ok_hold_start();
    Settle();
    world::session.phase = recording_session_service::Phase::kAwaitingTagSelection;  // the clip is whole and waits for its kind
    world::session.duration_ms = 3000;
    world::ok_hold_end();
    Settle();
    Check(widgets::SelectSheetOpen(), "the hold's release opens the sheet that asks the kind");
    world::listing.push_back(Rec(kSavedId, kNote, world::now, 3000, ""));  // the clip the save writes
    world::session.phase = recording_session_service::Phase::kTranscribing;  // the session starts its transcription with the save
    world::transcription_in_flight = true;
    world::transcribing_id = kSavedId;
    Click(lv_group_get_obj_by_index(G(), 0));  // Note
    world::DrawFrame();  // "Saving…" is whole on the glass: the write runs
    Settle();
    CardChanged();
    Ring(0);
}

// Row `index`'s transcription asked for as a person does: Open on its sheet, Transcribe on its Details, then Back. Opened from Notes, the request is Notes' own (FOLLOUP_UI_PORT §13).
void TranscribeFromDetails(int index)
{
    Choose(index, 0);
    const folloup::details::Parts details = folloup::details::PartsNow();
    Check(details.root == lv_screen_active() && details.transcribe != nullptr && !lv_obj_has_state(details.transcribe, LV_STATE_DISABLED), "Open shows the note's Details, Transcribe enabled");
    if (details.transcribe == nullptr) {
        return;
    }
    Click(details.transcribe);
    Click(details.back_half);
    Check(fn::Root() == lv_screen_active(), "Back returns to Notes");
}

// The transcription of the audio-only note asked for from its Details: back on Notes, the wait toast and the row saying Transcribing…, then each outcome once, in Notes' own words.
void TestTranscribing()
{
    World(Eleven());
    Open();
    const int ok0 = s_success, bad0 = s_error;
    TranscribeFromDetails(2);
    Check(world::transcription_in_flight && world::transcribing_id == "20261130-080200-n003" && folloup::RunningTranscription() == folloup::TranscribeOwner::kNotes,
          "Transcribe handed the 8:02 AM note to the transcription, as Notes' request");
    Check(widgets::ToastShowing() && ToastWords() == "Transcribing\xE2\x80\xA6" && s_success == ok0 && s_error == bad0, "back on Notes, the wait toast, with no sound (" + ToastWords() + ")");
    Check(Rows() == 11 && TextOf(BodyOf(RowOf(2))) == "Transcribing\xE2\x80\xA6", "the note's line says Transcribing\xE2\x80\xA6 (" + TextOf(BodyOf(RowOf(2))) + ")");
    Ring(2);
    SaveFrame("n5_wait");
    const Box toast = Coords(widgets::ToastNow().box);
    Check(toast.x1 == 16 && toast.W() == 448 && toast.H() == 64 && toast.y2 + 1 == 720 - 24, "the toast stands 16 in, 448 wide, its foot 24 over the footer's tiles (" + N(toast.y1) + ".." + N(toast.y2) + ")");
    Check(lv_obj_get_group(widgets::ToastNow().box) == nullptr, "the toast is no stop");
    Check(widgets::ToastShowing() && lv_obj_has_state(RowOf(2), LV_STATE_FOCUS_KEY), "a press does not take a wait away and the ring over it stays");
    KeyDown();
    Check(widgets::ToastShowing(), "a press leaves the wait up");
    // The outcome lands: the note has its words on the card and the row, the toast replaces the wait.
    world::TranscriptionEnds(kTranscribed);
    Settle();
    Check(ToastWords() == "Transcript saved" && s_success == ok0 + 1, "the toast says Transcript saved, with the success sound (" + ToastWords() + ")");
    Check(TextOf(BodyOf(RowOf(2))) == "Order the compost and..." && lv_group_get_focused(G()) == RowOf(2), "the note shows its words and the focus stays on it (" + TextOf(BodyOf(RowOf(2))) + ")");
    Check(world::listing[2].snippet == kTranscribed, "the transcript is on the card beside the recording");
    Check(Rows() == 11 && Coords(RowOf(2)).y1 == 368, "nothing moved");
    SaveFrame("n5_saved");
    // A failure, told by Notes built again while the request runs (Home, then Notes): Notes' own words, never a save's.
    World(Eleven());
    Open();
    TranscribeFromDetails(2);
    Open();
    Check(widgets::ToastShowing() && ToastWords() == "Transcribing\xE2\x80\xA6", "Notes built again while its request runs opens on the wait");
    world::TranscriptionEnds("");
    Settle();
    Check(ToastWords() == "Couldn\xE2\x80\x99t transcribe. Try again." && s_error == bad0 + 1, "a failure's toast says Couldn\xE2\x80\x99t transcribe. Try again. (" + ToastWords() + ")");
    Check(TextOf(BodyOf(RowOf(2))) == "No transcript", "the note says No transcript again");
    SaveFrame("n5_failed");
    World(Eleven());
    Open();
    TranscribeFromDetails(2);
    Open();
    world::TranscriptionEnds("", "RESOURCE_EXHAUSTED");
    Settle();
    Check(ToastWords() == std::string(tr::kTranscribeLimit) && widgets::ToastNow().box != nullptr && Coords(widgets::ToastNow().box).H() == 128,
          "Gemini\xE2\x80\x99s limit is said in three lines, 128 px (" + ToastWords() + ")");
    SaveFrame("n5_limit");
    router::PopToRoot();
    Settle();
    router::PushRoute("notes");
    Settle();
    Check(!widgets::ToastShowing() && s_error == bad0 + 2, "a screen built again after the outcome shows no toast and sounds nothing");
    Check(folloup::Notes().transcribe.phase != folloup::TranscribePhase::kStarted && !world::transcription_in_flight, "no transcription is in flight once it ended");
}

// The transcription of a note just recorded: the wait toast and the row saying Transcribing…; its Details opened from the list follows that request, its wait shown and Transcribe
// disabled; each outcome once, a failure as "Saved, no transcript" (FOLLOUP_UI_PORT §14).
void TestSaveTranscribing()
{
    World(TenAndASave());
    Open();
    const int ok0 = s_success, bad0 = s_error;
    RecordANote();
    Check(widgets::ToastShowing() && ToastWords() == "Transcribing\xE2\x80\xA6" && s_success == ok0 && s_error == bad0, "the save shows the wait toast, with no sound (" + ToastWords() + ")");
    Check(Rows() == 11 && TextOf(TimeOf(RowOf(0))) == "10:42 AM" && TextOf(BodyOf(RowOf(0))) == "Transcribing\xE2\x80\xA6",
          "the note stands first at 10:42 AM, its line saying Transcribing\xE2\x80\xA6 (" + TextOf(BodyOf(RowOf(0))) + ")");
    Choose(0, 0);  // Open on the note being transcribed
    const folloup::details::Parts details = folloup::details::PartsNow();
    Check(details.root == lv_screen_active() && widgets::ToastShowing() && lv_obj_get_screen(widgets::ToastNow().box) == details.root && ToastWords() == "Transcribing\xE2\x80\xA6",
          "its Details shows the save's transcription as a wait");
    Check(details.transcribe != nullptr && lv_obj_has_state(details.transcribe, LV_STATE_DISABLED) && !folloup::Details().other_busy && !folloup::StartDetailsTranscription(),
          "Transcribe is disabled, with no busy line, and a second request is refused");
    Click(details.back_half);
    world::TranscriptionEnds(kTranscribed);
    Settle();
    Check(ToastWords() == "Transcript saved" && s_success == ok0 + 1, "the toast says Transcript saved, with the success sound (" + ToastWords() + ")");
    Check(TextOf(BodyOf(RowOf(0))) == "Order the compost and..." && world::listing.back().snippet == kTranscribed, "the note and the card have its words");
    World(TenAndASave());
    Open();
    RecordANote();
    world::TranscriptionEnds("");
    Settle();
    Check(ToastWords() == std::string(tr::kRecordSavedNoTranscript) && s_error == bad0 + 1, "a failure's toast says the note is saved with no transcript (" + ToastWords() + ")");
    Check(TextOf(BodyOf(RowOf(0))) == "No transcript", "the note says No transcript");
    World(TenAndASave());
    Open();
    RecordANote();
    world::TranscriptionEnds("", "RESOURCE_EXHAUSTED");
    Settle();
    Check(ToastWords() == std::string(tr::kRecordSavedLimit) && widgets::ToastNow().box != nullptr && Coords(widgets::ToastNow().box).H() == 128,
          "Gemini\xE2\x80\x99s limit is said in three lines, 128 px (" + ToastWords() + ")");
}

// An outcome that replaced the wait goes at the next press, and the wait shows again while the transcription runs.
void TestWaitAgain()
{
    World(TenAndASave());
    Open();
    RecordANote();
    Choose(1, 1);  // Follow up on the note under it: its news replaces the wait
    Check(ToastWords() == "Added to follow-ups", "the outcome replaces the wait");
    KeyDown();
    Check(widgets::ToastShowing() && ToastWords() == "Transcribing\xE2\x80\xA6", "at the next press the wait shows again while the transcription runs");
    world::TranscriptionEnds(kTranscribed);  // it ends, so no other state starts with one running
    Settle();
}

// The empty and no-card states: the bulb and one line, no header, no rail, no counter; the mic slashed with no card.
void TestEmpty()
{
    World({});
    Open();
    lv_obj_t *empty = fn::EmptyState();
    Check(!Hidden(empty) && Hidden(Tl().frame) && TextOf(Child(empty, 1)) == "No notes yet", "no notes: the empty state shows and says No notes yet (" + TextOf(Child(empty, 1)) + ")");
    const Box icon = Coords(Child(empty, 0));
    Check(icon.W() == 38 && icon.H() == 56 && icon.y1 == 347, "the bulb is 38 by 56 in the 64 px art box, centred on the band (" + N(icon.W()) + " by " + N(icon.H()) + " at y " + N(icon.y1) + ")");
    Check(lv_group_get_obj_count(G()) == 5 && !widgets::ToastShowing(), "only the five tiles are stops, and there is no news");
    SaveFrame("n6_empty");
    World(Eleven(), Nov(30, 10, 42), 82, false);  // the card out: what it held is not read
    Open();
    Check(TextOf(Child(fn::EmptyState(), 1)) == "No SD card", "no card: the words are No SD card");
    lv_obj_t *mic = Child(fn::Footer(), 0);
    Check(static_cast<const lv_image_dsc_t *>(lv_image_get_src(Child(mic, 0)))->header.w == 37, "no card: the mic is the slashed one");
    SaveFrame("n7_nocard");
}

// One note left, long words, and an audio-only note first.
void TestOneLongAndAudio()
{
    World({Eleven()[0]});
    Open();
    Check(Rows() == 1 && CounterWords() == "1 of 1", "one note on the card: 1 of 1");
    SaveFrame("n2_one");
    Card long_first = Eleven();
    long_first[0].snippet = kLongWords;
    World(long_first);
    Open();
    Check(TextOf(BodyOf(RowOf(0))) == "Ideas for the garden:..." && Coords(BodyOf(RowOf(0))).W() == 414 - 16, "long words are cut to one line with the dots (" + TextOf(BodyOf(RowOf(0))) + ")");
    Ring(0);
    SaveFrame("n3_long");
    World(AudioFirst());
    Open();
    Check(Rows() == 3 && TextOf(BodyOf(RowOf(0))) == "No transcript" && TextOf(BodyOf(RowOf(1))) == "No transcript" && Pinned(1), "two audio-only notes first, the second a follow-up");
    Ring(1);
    SaveFrame("n4_audio");
}

// The extremes: the widest header line, an audio-only note transcribing under Details' own request, another year's day.
void TestExtremes()
{
    World(Extremes(), Nov(30, 12, 0), 100);
    Open();
    Check(Rows() == 4 && folloup::Notes().list.day_count == 2 && std::string(folloup::Notes().list.days[1].label) == "Wed 26 Nov 2025",
          "four notes, the last under another year's day (" + std::string(folloup::Notes().list.days[folloup::Notes().list.day_count - 1].label) + ")");
    Check(TextOf(TimeOf(RowOf(0))) == "10:42 AM" && Pinned(0) && TagWords(RowOf(0)) == "Note", "the first note is the widest header line: 10:42 AM, the pin, Note");
    const Box line = Coords(Line(RowOf(0))), tag = Coords(TagOf(RowOf(0))), dur = Coords(Child(Line(RowOf(0)), 3)), pin = Coords(PinOf(RowOf(0)));
    Check(dur.x2 < pin.x1 && pin.x2 < tag.x1 && tag.x2 <= line.x2, "the widest line fits: the length, the pin and the tag clear each other (" + N(pin.x1 - dur.x2) + " px to the pin)");
    // The audio-only note transcribing under a request that is not Notes', as the approved draw has it: made a follow-up, its transcription asked for from Follow-ups' Details
    // (Details' own request, FOLLOUP_UI_PORT §13), and the follow-up removed again, as a person can.
    Choose(2, 1);  // Follow up
    Check(Pinned(2) && world::listing[2].metadata.follow_up, "Follow up makes the note a follow-up on the card");
    router::PopToRoot();
    Settle();
    CardChanged();  // the archive's rescan after the write lists it
    router::PushRoute("followups");
    Settle();
    const folloup::FollowupsData &follow_ups = folloup::Followups();
    int at = -1;
    for (int d = 0, across = 0; d < follow_ups.day_count; ++d) {
        for (int i = 0; i < follow_ups.days[d].count; ++i, ++across) {
            at = std::strcmp(follow_ups.days[d].items[i].recording_id, "20261130-101500-n043") == 0 ? across : at;
        }
    }
    Check(at >= 0, "the note is a follow-up now");
    if (at >= 0) {
        lv_obj_t *row = widgets::TimelineRow(*folloup::followups::TimelineParts(), at);
        lv_group_focus_obj(row);
        Click(row);
        Click(lv_group_get_obj_by_index(G(), 0));  // Open
    }
    Check(folloup::details::Root() == lv_screen_active() && folloup::details::PartsNow().transcribe != nullptr, "Open shows the audio-only note's Details, with Transcribe");
    Click(folloup::details::PartsNow().transcribe);
    Check(world::transcription_in_flight && world::transcribing_id == "20261130-101500-n043" && folloup::RunningTranscription() == folloup::TranscribeOwner::kDetails,
          "Transcribe hands the recording to the transcription, as Details' own request: Follow-ups has none");
    Open();
    Choose(2, 1);  // Remove follow-up
    Open();
    Check(Rows() == 4 && !Pinned(2) && TextOf(BodyOf(RowOf(2))) == "Transcribing\xE2\x80\xA6" && !widgets::ToastShowing(),
          "back on Notes, the note no follow-up again, its line says Transcribing\xE2\x80\xA6, with no toast: the request is not Notes'");
    Ring(0);
    SaveFrame("n8_extremes");
    Ring(3);
    SaveFrame("n8_old");
    world::TranscriptionEnds("");  // it ends, so no other state starts with one running
    Settle();
    Check(TextOf(BodyOf(RowOf(2))) == "No transcript", "it ends with no words: the line says No transcript again");
}

// The other states: one left, long words, an audio-only note first, the extremes.
void TestVariants()
{
    TestOneLongAndAudio();
    TestExtremes();
}

// A toast that covers the focused note takes its ring off, and the next press shows it again and presses nothing. A one-line toast stands under page 1's last
// note; the card-gone refusal takes three lines and reaches it.
void TestRingUnderToast()
{
    World(Eleven());
    Open();
    world::mounted = false;  // the card taken out, with the list still drawn
    Choose(3, 1);  // Follow up on the page's last note
    const Box row = Coords(RowOf(3)), toast = Coords(widgets::ToastNow().box);
    Check(toast.H() == 128 && row.y2 + 8 >= toast.y1, "the three-line toast reaches the last note's ring (" + N(row.y2) + ", " + N(toast.y1) + ")");
    Check(lv_group_get_focused(G()) == RowOf(3) && !lv_obj_has_state(RowOf(3), LV_STATE_FOCUS_KEY), "the ring is off the note the toast covers, and the focus is still on it");
    SaveFrame("n12_ring_under_toast");
    KeyDown();
    Check(!widgets::ToastShowing() && lv_obj_has_state(RowOf(3), LV_STATE_FOCUS_KEY) && !Pinned(3), "the next press takes the toast away and shows the ring, and does nothing more");
    Check(!widgets::SelectSheetOpen(), "that press opened no sheet");
    // A one-line toast clears the note, and the ring stays.
    World(Eleven());
    Open();
    Choose(3, 1);
    Check(widgets::ToastNow().box != nullptr && Coords(widgets::ToastNow().box).H() == 64 && lv_obj_has_state(RowOf(3), LV_STATE_FOCUS_KEY),
          "a one-line toast stands clear of the note, and its ring stays");
}

// The Sticky tile opens the overlay over Notes, and Close gives the buttons back.
void TestStickyTile()
{
    World(Eleven());
    Open();
    lv_group_focus_obj(Tile(3));
    Click(Tile(3));
    Check(folloup::sticky::IsOpen() && router::Depth() == 2, "the footer's Sticky tile opens the overlay over Notes");
    Click(folloup::sticky::PartsOpen().close);
    Check(!folloup::sticky::IsOpen() && lv_group_get_focused(G()) == Tile(3), "Close closes it and the focus goes back to the tile");
}

// Every state the draft draws that no check above saved, to build/host/notes for the gate-2 sheet.
void SaveStates()
{
    World(Eleven());
    Open();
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

// --- The list read again (FOLLOUP_UI_PORT §19, the lists) ---

// The card changed by another task while Notes stands: the list read again keeps the focus on its recording; changed under the actions sheet, nothing is drawn while the
// sheet stands, and Cancel draws the new list at once; the focused recording gone, the focus lands on the row in its place. A write with the card gone says so.
void TestLive()
{
    const RecordingEntry a = Rec("20261130-091500-la01", kNote, Nov(30, 9, 15), 8000, "");
    const RecordingEntry b = Rec("20261130-080000-lb01", kIdea, Nov(30, 8, 0), 5000, "");
    const RecordingEntry fresh = Rec("20261130-100000-ln01", kNote, Nov(30, 10, 0), 3000, "");
    World({a, b});
    Open();
    Check(Rows() == 2, "live: the card's two rows");
    Ring(1);  // b
    world::listing.insert(world::listing.begin(), fresh);
    CardChanged();
    Check(Rows() == 3 && lv_group_get_focused(G()) == RowOf(2), "live: a row added above, the focus stays on b");

    Ring(1);  // a
    Click(RowOf(1));
    Check(widgets::SelectSheetOpen(), "live: the sheet opens on a");
    world::listing.erase(world::listing.begin());  // the fresh one gone
    CardChanged();
    Check(widgets::SelectSheetOpen() && Rows() == 3, "live: changed under the sheet: nothing drawn, three rows stand");
    Click(lv_group_get_obj_by_index(G(), 4));  // Cancel
    Check(!widgets::SelectSheetOpen() && Rows() == 2 && !folloup::notes::ShowIfStale(),
          "live: Cancel closes it and the two rows are drawn at once, once");

    Ring(0);  // a
    world::listing.erase(world::listing.begin());
    CardChanged();
    Check(Rows() == 1 && lv_group_get_focused(G()) == RowOf(0), "live: the focused recording gone, the focus on b");

    world::mounted = false;
    const int bad0 = s_error;
    Choose(0, 1);  // Follow up
    Check(widgets::ToastShowing() && ToastWords() == std::string(tr::kFollowupAddNoCard) && s_error == bad0 + 1,
          "live: Follow up with no card says so (" + ToastWords() + ")");
}

// The `details` route as the firmware registers it, folloup::details::Make, except that while s_refuse_details is set it
// refuses every push without building, as a builder that cannot open the recording does: the router's refusal reaches
// the list before any Details runs.
bool s_refuse_details = false;
int s_details_refused = 0;
std::unique_ptr<router::Screen> MakeDetails(const char *param)
{
    if (s_refuse_details) {
        ++s_details_refused;
        return nullptr;
    }
    return folloup::details::Make(param);
}

// Open refused by the router (FOLLOUP_UI_PORT §13): Notes' claim on the next Details goes with the refusal, so a later
// push that names no list — another screen's — opens Details with its own request, never Notes'.
void TestRefusedOpen()
{
    World(Eleven());
    Open();
    s_refuse_details = true;
    const int refused0 = s_details_refused;
    Choose(2, 0);  // Open on the audio-only 8:02 AM note
    s_refuse_details = false;
    Check(s_details_refused == refused0 + 1 && fn::Root() == lv_screen_active() && router::Depth() == 2, "a refused Open leaves Notes on top");
    router::PushRoute("details", "20261130-080200-n003");  // a push that names no list
    Settle();
    const folloup::details::Parts details = folloup::details::PartsNow();
    Check(details.root == lv_screen_active() && details.transcribe != nullptr, "the next push opens the note's Details, with Transcribe");
    if (details.transcribe != nullptr) {
        Click(details.transcribe);
    }
    Check(world::transcription_in_flight && folloup::RunningTranscription() == folloup::TranscribeOwner::kDetails,
          "its Transcribe asks as Details' own request, not as Notes' (the refused Open left no claim)");
    world::TranscriptionEnds("");  // it ends, so nothing after starts with one running
    Settle();
    router::PopToRoot();
    Settle();
}

// A change of language from the setup page while Details covers Notes builds both again (router::Rebuild): the way back is
// still a return, so a transcription that runs shows its wait on Notes, and one that ended under Details is told there,
// once, and never on the covered list (FOLLOUP_UI_PORT §11).
void TestRebuiltUnderDetails()
{
    World(Eleven());
    Open();
    const int ok0 = s_success;
    Choose(2, 0);  // the audio-only 8:02 AM note
    Click(folloup::details::PartsNow().transcribe);
    router::Rebuild();
    Settle();
    Click(folloup::details::PartsNow().back_half);
    Check(fn::Root() == lv_screen_active() && lv_group_get_focused(G()) == RowOf(2), "built again under Details, Notes is back with the focus on its note");
    Check(widgets::ToastShowing() && ToastWords() == "Transcribing\xE2\x80\xA6", "and shows the wait of the transcription that runs (" + ToastWords() + ")");
    Choose(0, 0);  // another note's Details, which has no news of it
    world::TranscriptionEnds(kTranscribed);
    Settle();
    router::Rebuild();
    Settle();
    Check(!folloup::Notes().transcribe.told && s_success == ok0 && !widgets::ToastShowing(), "built again under Details, the list tells no outcome");
    Click(folloup::details::PartsNow().back_half);
    Check(fn::Root() == lv_screen_active() && ToastWords() == "Transcript saved" && lv_obj_get_screen(widgets::ToastNow().box) == fn::Root() &&
              s_success == ok0 + 1 && folloup::Notes().transcribe.told,
          "the way back tells it on Notes, with its sound (" + ToastWords() + ")");
    router::PopToRoot();
    Settle();
}

// A change of language leaves a long list where it is: on a middle page with the ring on a note, with the ring on a tile,
// and under Details, where the way back is to the note it was opened from. A new visit opens on the first page.
void TestRebuiltKeepsPage()
{
    Card card;
    for (int i = 0; i < 24; ++i) {
        char id[32];
        std::snprintf(id, sizeof id, "20261130-%02d%02d00-k%03d", 9 - i / 6, 50 - i % 6, i);
        card.push_back(Rec(id, kNote, Nov(30, 9 - i / 6, 50 - i % 6), 2000, "A note of a long day"));
    }
    World(card);
    Open();
    constexpr int kAt = 13;
    for (int i = 0; i < kAt; ++i) {
        lv_group_focus_next(G());
        Settle();
    }
    const int page = widgets::TimelinePage(Tl());
    Check(page > 1 && page + 2 < widgets::TimelinePages(Tl()) && lv_group_get_focused(G()) == RowOf(kAt), "the ring is on a middle page (" + N(page) + ")");
    Ring(kAt);
    router::Rebuild();
    Settle();
    Check(widgets::TimelinePage(Tl()) == page && lv_group_get_focused(G()) == RowOf(kAt) && lv_obj_has_state(RowOf(kAt), LV_STATE_FOCUS_KEY),
          "built again, the ring is on the same note of the same page (" + N(widgets::TimelinePage(Tl())) + ")");
    Check(CounterWords() == "14 of 24", "and the counter says so (" + CounterWords() + ")");

    Choose(kAt, 0);
    router::Rebuild();
    Settle();
    Click(folloup::details::PartsNow().back_half);
    Check(widgets::TimelinePage(Tl()) == page && lv_group_get_focused(G()) == RowOf(kAt), "built again under Details, the way back is to the same note");

    lv_group_focus_obj(Tile(1));
    Settle();
    router::Rebuild();
    Settle();
    Check(widgets::TimelinePage(Tl()) == page && lv_group_get_focused(G()) == Tile(1), "built again with the focus on a tile, the page and the tile stay (" + N(widgets::TimelinePage(Tl())) + ")");

    Open();
    Check(widgets::TimelinePage(Tl()) == 0 && lv_group_get_focused(G()) == RowOf(0), "a new visit opens on the first note");
    router::PopToRoot();
    Settle();
}

// Follow-ups keeps its own parts: built again under Details, the way back is a return to the same row of the same page
// too, with what left the card meanwhile gone from it.
void TestFollowupsRebuilt()
{
    Card card;
    for (int i = 0; i < 24; ++i) {
        char id[32];
        std::snprintf(id, sizeof id, "20261130-%02d%02d00-f%03d", 9 - i / 6, 50 - i % 6, i);
        card.push_back(Rec(id, kNote, Nov(30, 9 - i / 6, 50 - i % 6), 2000, "A follow-up of a long day", true));
    }
    World(card);
    router::PopToRoot();
    router::PushRoute("followups");
    Settle();
    const auto list = []() -> const widgets::Timeline & { return *folloup::followups::TimelineParts(); };
    constexpr int kAt = 13;
    for (int i = 0; i < kAt; ++i) {
        lv_group_focus_next(G());
        Settle();
    }
    const int page = widgets::TimelinePage(list());
    Click(widgets::TimelineRow(list(), kAt));
    Click(lv_group_get_obj_by_index(G(), 0));  // Open
    router::Rebuild();
    Settle();
    world::listing.pop_back();
    CardChanged();
    Check(widgets::TimelineRows(list()) == 24, "covered, Follow-ups is not drawn again");
    router::Pop();
    Check(widgets::TimelineRows(list()) == 23, "the way back draws it as the card is now, before any poll (" + N(widgets::TimelineRows(list())) + ")");
    Settle();
    Check(page > 1 && lv_screen_active() == folloup::followups::Root() && widgets::TimelinePage(list()) == page &&
              lv_group_get_focused(G()) == widgets::TimelineRow(list(), kAt),
          "Follow-ups built again under Details: the way back is to the same row of page " + N(page) + " (" + N(widgets::TimelinePage(list())) + ")");
    router::PopToRoot();
    router::PushRoute("followups");
    Settle();
    Check(widgets::TimelinePage(list()) == 0, "a new visit to Follow-ups opens on its first page");
    router::PopToRoot();
    Settle();
}

// Notes in Chinese: its rows, a note's sheet, the Delete dialog and the empty states, every word whole (APP_ARCHITECTURE §13).
void TestChinese()
{
    language::Show(language::Language::kChinese);
    router::Rebuild();
    const auto whole = [](const char *what, const char *frame) {
        const std::string faults = glass_words::Faults();
        Check(faults.empty(), std::string(what) + " is whole in Chinese" + faults);
        SaveFrame(frame);
    };
    World(Extremes());
    Open();
    whole("Notes", "zh_rest");
    Ring(0);
    Click(RowOf(0));
    whole("a note's sheet", "zh_sheet");
    Click(lv_group_get_obj_by_index(G(), 2));
    whole("the Delete dialog", "zh_dialog");
    widgets::CloseDialog();
    Settle();
    World({});
    Open();
    whole("Notes with none", "zh_empty");
    World(Extremes(), Nov(30, 10, 42), 82, false);
    Open();
    whole("Notes with no card", "zh_nocard");
    language::Show(language::Language::kEnglish);
    router::Rebuild();
    Settle();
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
    TestSaveTranscribing();
    TestWaitAgain();
    TestEmpty();
    TestVariants();
    TestRingUnderToast();
    TestStickyTile();
    TestLive();
    SaveStates();
    TestRefusedOpen();
    TestRebuiltUnderDetails();
    TestRebuiltKeepsPage();
    TestFollowupsRebuilt();
    TestChinese();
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
    folloup::record::Install();  // OK's hold reaches Record, as folloup::Install wires it
    world::Reset();
    world::Boot();  // the live model installs its steps before the shell seals the table
    app_hooks::Seal();
    if (router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)) != ESP_OK) {
        std::printf("notes test: home did not build\n");
        return 1;
    }
    static const router::Route kRoutes[] = {
        {"notes", router::NoParam<folloup::notes::Make>}, {"details", MakeDetails}, {"followups", router::NoParam<folloup::followups::Make>}};
    router::AddRoutes({kRoutes, 3});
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
