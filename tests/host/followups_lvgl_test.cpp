// Host test of Follow-ups (components/folloup/followups.cpp) on LVGL's real objects, the real fonts, the real widgets and the real router, on the
// computer with no board: every state the approved mock 8 draws — pages 1, 2 and 3 with the ring on a recording, a completed recording
// focused, the actions sheet on an open and on a completed follow-up, Delete asking first, the empty and no-card states, the extremes — each
// drawn as the glass draws it, partial and full, to build/host/followups/*.pgm for the gate-2 sheet beside the approved mock, and what must
// hold of them: four rows a page and three pages for twelve recordings, the rows 414 by 81 on a 93 pitch, the counter across every day, the
// walk (every recording across every day, then the footer's five tiles), a page turned by the focus, the three actions and what each does
// to the card (a completed follow-up stays in the list, ticked; Delete asks first and opens on Cancel), the empty and no-card words
// and the slashed mic, the Sticky tile opening the overlay, and the counter's widest, 999 of 999 (FOLLOUP_UI_PORT §8).
// Every state is drawn from the live model over the services' stand-ins (tests/host/stand_ins/world.h; FOLLOUP_UI_PORT §6, step 3b): the
// card's recordings, the clock, the gauge, Wi-Fi and Gemini are set in the world, and the screen draws what the ported logic makes of them.
// host-sources: @tests/host/stand_ins/live.sources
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
#include "../../components/folloup/details.h"
#include "../../components/folloup/followups.h"
#include "../../components/folloup/footer.h"
#include "../../components/folloup/home.h"
#include "../../components/folloup/model.h"
#include "../../components/folloup/news.h"
#include "../../components/folloup/sticky.h"
#include "language/language.h"
#include "language/strings.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "stand_ins/glass_words.h"
#include "stand_ins/world.h"
#include "ui.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"

namespace dt = design_tokens;
namespace archive = recording_archive_service;
using archive::RecordingEntry;
using archive::RecordingTag;

// --- The stand-ins for lvgl_display's side ----------------------------------------------------------------------------------------

namespace {
lv_indev_t *s_keys = nullptr;
uint32_t s_key = 0;       // the button Press holds down
bool s_key_down = false;
lv_group_t *s_bound = nullptr;
uint32_t s_ms = 0;
int s_success = 0, s_error = 0, s_complete = 0;  // the sounds the screen asked for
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
    s_complete += cue == Cue::kComplete;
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

constexpr int kRow = 81, kPitch = 93;  // 79 and 91 before "p" and "q" went a cell deeper: the words' ink to their descenders is 2 px more

// --- The world the screen is drawn from ------------------------------------------------------------------------------------------------

// The recording whose transcription runs, so its rows say "Transcribing…": the populated card's Thu 26 Nov note and the extremes' third
// (StartTranscription). One id for both: a transcription the stand-ins never land runs for the rest of the test.
constexpr const char *kTranscribingId = "rec-09";

// The bar the approved mock draws, B1: 10:42 AM, Wi-Fi joined, Gemini ready, 82 %, no USB. Today is Mon 30 Nov 2026, so the populated
// card's other days are headed by their dates, never "Yesterday"; the bar shows no date.
void SetBarWorld()
{
    world::clock_valid = true;
    world::now = world::At(2026, 11, 30, 10, 42);
    world::percent = 82;
    world::usb = false;
    world::wifi.connected = true;
    world::wifi.ssid = "Studio";
    world::wifi.saved_ssid = "Studio";
    world::wifi.ip_address = "192.168.1.20";
    world::gemini_ready = true;
    world::gemini_network = true;
}

// A follow-up on the card: `done` is its box, `follow_up_completed`.
RecordingEntry Followup(const char *id, RecordingTag tag, const std::tm &at, uint32_t ms, const char *words, bool done = false)
{
    return world::Recording(id, tag, at, ms, words, true, false, done);
}

std::tm Nov(int day, int hour, int minute) { return world::At(2026, 11, day, hour, minute); }

// The populated card: twelve follow-ups over four days, two completed, one audio only and one being transcribed, as the approved mock draws them.
std::vector<RecordingEntry> PopulatedCard()
{
    using T = RecordingTag;
    return {
        Followup("rec-01", T::kTask, Nov(30, 9, 15), 8000, "Send Maya the revised budget by Friday"),
        Followup("rec-02", T::kIdea, Nov(30, 8, 40), 4000, "A shared list for the team offsite"),
        Followup("rec-03", T::kTask, Nov(30, 8, 2), 10000, "Call the bank about the card limit", true),
        Followup("rec-04", T::kTask, Nov(28, 18, 30), 6000, "Ask Sam for the design files"),
        Followup("rec-05", T::kNote, Nov(28, 16, 10), 2000, ""),
        Followup("rec-06", T::kNote, Nov(28, 11, 5), 9000, "Water the plants on the balcony"),
        Followup("rec-07", T::kIdea, Nov(28, 9, 20), 5000, "Book the venue before the price goes up"),
        Followup("rec-08", T::kTask, Nov(26, 17, 45), 7000, "Renew the parking permit online"),
        Followup(kTranscribingId, T::kNote, Nov(26, 13, 15), 3000, ""),
        Followup("rec-10", T::kIdea, Nov(24, 19, 50), 1000, "A reading corner by the window"),
        Followup("rec-11", T::kTask, Nov(24, 15, 30), 6000, "Send the signed lease back to Priya"),
        Followup("rec-12", T::kTask, Nov(24, 10, 0), 10000, "Pick up the dry cleaning on Thursday", true),
    };
}

// The extremes: an 8-character time, "10 s" and "To-do" on the widest header line, a completed row, "Transcribing…", and a day of another
// year. The approved mock's Today ran 10:42 AM, 12:00 PM, 11:30 AM, an order no clock gives newest first; here the same rows stand in the
// same order at 10:42, 10:30 and 10:15 AM, so those two times differ from its frames.
std::vector<RecordingEntry> ExtremesCard()
{
    using T = RecordingTag;
    return {
        Followup("rec-41", T::kTask, Nov(30, 10, 42), 10000, "Send Maya the revised budget by Friday"),
        Followup("rec-42", T::kTask, Nov(30, 10, 30), 10000, "Call the bank about the card limit", true),
        Followup(kTranscribingId, T::kNote, Nov(30, 10, 15), 10000, ""),
        Followup("rec-44", T::kIdea, world::At(2025, 11, 26, 11, 30), 7000, "A reading corner by the window"),
    };
}

enum class Card : uint8_t {
    kPopulated,  // PopulatedCard
    kEmpty,      // a card with no follow-up on it
    kNone,       // no card in
    kExtremes,   // ExtremesCard
};

// Follow-ups over `listing` on a card in (or none), built afresh through the router: the live model booted over the world, Home under the
// screen, the screen on top, no ring.
void OpenOver(const std::vector<RecordingEntry> &listing, bool mounted = true)
{
    if (widgets::SelectSheetOpen()) widgets::CloseSelectSheet();
    if (widgets::DialogOpen()) widgets::CloseDialog();
    folloup::sticky::Close();
    router::PopToRoot();
    Settle();
    world::Reset();
    SetBarWorld();
    world::mounted = mounted;
    world::listing = listing;
    world::Boot();
    Settle();
    router::PushRoute("followups");
    Settle();
}

void Open(Card card)
{
    switch (card) {
        case Card::kPopulated:
            OpenOver(PopulatedCard());
            break;
        case Card::kEmpty:
            OpenOver({});
            break;
        case Card::kNone:
            OpenOver(PopulatedCard(), false);
            break;
        case Card::kExtremes:
            OpenOver(ExtremesCard());
            break;
    }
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
// The line through a boxed row's words, the object after them; nullptr where the row has none.
lv_obj_t *StrikeOf(lv_obj_t *row) { return lv_obj_get_child_count(row) > 3 ? Child(row, 3) : nullptr; }

std::string CounterWords() { return TextOf(Child(Tl().counter, 1)); }

// The row's words struck (DESIGN → Components → Timeline): one object, 3 px, no touch of its own, from the words' left edge (the row's x 40)
// for `width` px, its rows 59..61 of the row, on the middle of the x-height.
bool Struck(lv_obj_t *row, int width)
{
    lv_obj_t *line = StrikeOf(row);
    if (line == nullptr || lv_obj_get_child_count(row) != 4) {
        return false;
    }
    const Box r = Coords(row), l = Coords(line);
    return l.x1 == r.x1 + 40 && l.W() == width && l.y1 == r.y1 + 59 && l.H() == 3 && !lv_obj_has_flag(line, LV_OBJ_FLAG_CLICKABLE);
}

// The screen as LVGL renders it now, one byte a pixel.
std::vector<uint8_t> Frame()
{
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(nullptr);
    return std::vector<uint8_t>(s_l8, s_l8 + sizeof s_l8);
}

bool InBox(const Box &b, int x, int y) { return x >= b.x1 && x <= b.x2 && y >= b.y1 && y <= b.y2; }
bool SameBox(const Box &a, const Box &b) { return a.x1 == b.x1 && a.y1 == b.y1 && a.x2 == b.x2 && a.y2 == b.y2; }

// The row, across every day, of the recording `id`; -1 when the list has none.
int IndexOf(const char *id)
{
    const folloup::FollowupsData &data = folloup::Followups();
    int at = 0;
    for (int d = 0; d < data.day_count; ++d) {
        for (int i = 0; i < data.days[d].count; ++i, ++at) {
            if (std::strcmp(data.days[d].items[i].recording_id, id) == 0) {
                return at;
            }
        }
    }
    return -1;
}

// The recording `id` gone from the card behind the screen's back, as another task's write would: the archive tells the
// live model, and the status task's next poll lists the card again.
void DeletedElsewhere(const std::string &id)
{
    for (auto it = world::listing.begin(); it != world::listing.end(); ++it) {
        if (it->recording_id == id) {
            world::listing.erase(it);
            break;
        }
    }
    world::ArchiveChanged();
    world::Poll();
    Settle();
}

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

// Twelve recordings over four days: three pages of four, each row 414 by 81 on a 93 pitch, the days as the mock draws them.
void TestPages()
{
    Open(Card::kPopulated);
    Check(widgets::TimelineRows(Tl()) == 12, "the card's twelve follow-ups are listed");
    Check(widgets::TimelinePages(Tl()) == 3, "they run to three pages (" + N(widgets::TimelinePages(Tl())) + ")");
    Check(folloup::Followups().day_count == 4 && std::strcmp(folloup::Followups().days[0].label, "Today") == 0 &&
              std::strcmp(folloup::Followups().days[1].label, "Sat 28 Nov") == 0,
          "four days, newest first: Today, then the others by their dates");
    // Page 1: Today's three and the first of Sat 28 Nov.
    const int want_y[4] = {182, 275, 368, 517};
    for (int i = 0; i < 4; ++i) {
        const Box b = Coords(RowOf(i));
        Check(b.x1 == 42 && b.x2 == 455 && b.W() == 414 && b.H() == kRow, "page 1, row " + N(i) + " is 414 by 81 at x 42 (" + N(b.W()) + " by " + N(b.H()) + ")");
        Check(b.y1 == want_y[i], "page 1, row " + N(i) + " stands at y " + N(want_y[i]) + " (" + N(b.y1) + ")");
    }
    Check(Coords(RowOf(1)).y1 - Coords(RowOf(0)).y1 == kPitch, "rows stand on a 93 px pitch: a row, and `step-gap` 12 under it");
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
    Check(mark.W() == 24 && mark.H() == 24 && mark.x1 == 50 && mark.y1 == 193, "the box is 24 by 24 at (50, 193)");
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
    Open(Card::kPopulated);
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
    Open(Card::kPopulated);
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

// A recording's hit area: the drawn 414 by 81 and over `spacing.target` each way.
void TestHit()
{
    Open(Card::kPopulated);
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
    Open(Card::kPopulated);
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
    const int success0 = s_success, error0 = s_error, complete0 = s_complete;
    Click(lv_group_get_obj_by_index(g, 1));
    Check(s_complete == complete0 + 1 && s_success == success0 && s_error == error0, "Mark complete sounds sound.complete once, and no other");
    Check(RowOf(0) == row_before, "the row is the same object after Mark complete: it changed in place, nothing was rebuilt");
    Check(!widgets::SelectSheetOpen(), "choosing an option closes the sheet");
    Check(folloup::Followups().days[0].items[0].checked, "Mark complete sets the recording's completed flag");
    Check(widgets::TimelineRows(Tl()) == 12, "a completed follow-up stays in the list");
    Check(lv_obj_has_state(Mark(RowOf(0)), LV_STATE_CHECKED), "and its box is ticked");
    Check(StrikeOf(RowOf(0)) != nullptr, "and its words are struck");
    Check(lv_group_get_focused(lvgl_display::Group()) == RowOf(0), "focus is back on the row");
    Check(Coords(RowOf(0)).y1 == 182 && CounterWords() == "1 of 12", "nothing moved and the counter still counts it");
    // On a completed recording the second option reads Mark incomplete and puts it back.
    Click(RowOf(0));
    g = lvgl_display::Group();
    Check(option_words(1) == "Mark incomplete", "on a completed follow-up the second option reads Mark incomplete (" + option_words(1) + ")");
    Click(lv_group_get_obj_by_index(g, 1));
    Check(!folloup::Followups().days[0].items[0].checked && !lv_obj_has_state(Mark(RowOf(0)), LV_STATE_CHECKED), "Mark incomplete unticks it");
    Check(s_complete == complete0 + 1 && s_success == success0 && s_error == error0, "Mark incomplete sounds no word: no toast, and no celebration");
    Check(StrikeOf(RowOf(0)) == nullptr, "and clears the line through its words");
    // Cancel closes with nothing changed.
    Click(RowOf(1));
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 3));
    Check(!widgets::SelectSheetOpen() && !folloup::Followups().days[0].items[1].checked, "Cancel closes the sheet with nothing changed");
    // Open opens the details once that screen is built: until then it ticks and opens nothing.
    Click(RowOf(0));
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 0));
    Check(router::Depth() == 2 && !widgets::SelectSheetOpen(), "Open does nothing while the details screen is not built");
    TestDelete();
    Open(Card::kPopulated);  // the populated card again
}

std::string ToastWords() { return widgets::ToastNow().words != nullptr ? TextOf(widgets::ToastNow().words) : std::string("(no toast)"); }

// Each refusal of Delete and of Mark complete or Mark incomplete: an error toast in the words that say why, the error sound once and no other, the page and the model as they were, and the focus
// back on the recording, in the pattern of Notes' and To-dos' (FOLLOUP_UI_PORT §5, the person's yes of 2026-12-21).
void TestRefusedWrites()
{
    // How the write is refused: the card refuses it (the archive's write fails), or the card was taken out after the page was drawn and
    // before the status task's next poll saw it.
    enum class Refusal : uint8_t { kCardRefuses, kCardGone };
    struct Row {
        Refusal refusal;
        int index;
        uint32_t option;  // 1 Mark complete or Mark incomplete, 2 Delete
        const char *words;
        const char *frame;
    };
    const char *kNothing = "No SD card, so nothing changed. Insert one and try again.";
    const Row rows[] = {
        {Refusal::kCardRefuses, 4, 2, "Couldn\xE2\x80\x99t delete the follow-up. Try again.", "f5_delete_failed"},
        {Refusal::kCardRefuses, 4, 1, "Couldn\xE2\x80\x99t mark complete. Try again.", "f6_complete_failed"},
        {Refusal::kCardRefuses, 2, 1, "Couldn\xE2\x80\x99t mark incomplete. Try again.", "f6_incomplete_failed"},
        {Refusal::kCardGone, 4, 2, "Couldn\xE2\x80\x99t delete: no SD card. Insert one and try again.", "f7_delete_nocard"},
        {Refusal::kCardGone, 4, 1, kNothing, "f7_complete_nocard"},
        {Refusal::kCardGone, 2, 1, kNothing, "f7_incomplete_nocard"},
    };
    for (const Row &row : rows) {
        Open(Card::kPopulated);
        Check(widgets::TimelineRows(Tl()) == 12, std::string(row.frame) + ": the page opens on the card's twelve recordings");
        if (row.refusal == Refusal::kCardRefuses) {
            world::write_ok = false;
        } else {
            world::mounted = false;
        }
        const int bad0 = s_error, ok0 = s_success, done0 = s_complete;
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
        Check(widgets::ToastShowing() && ToastWords() == row.words && s_error == bad0 + 1 && s_success == ok0 && s_complete == done0,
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

// A recording gone from the card while its sheet is open — deleted by another task, and the card listed again under the sheet: Mark
// complete is answered in the picked option's words, never with silence; the card is in, so no-card would be untrue.
void TestRefusedGone()
{
    for (const bool done : {false, true}) {
        Open(Card::kPopulated);
        const int bad0 = s_error, ok0 = s_success, done0 = s_complete;
        const int index = done ? 2 : 0;  // the card's third is completed
        Ring(index);
        Click(RowOf(index));
        const std::string id = folloup::Followups().days[0].items[index].recording_id;
        DeletedElsewhere(id);
        Check(widgets::SelectSheetOpen() && widgets::TimelineRows(Tl()) == 12,
              "the card listed again under the sheet: nothing drawn, the rows it was opened on stand");
        Click(lv_group_get_obj_by_index(lvgl_display::Group(), 1));
        const std::string want = done ? "Couldn\xE2\x80\x99t mark incomplete. Try again." : "Couldn\xE2\x80\x99t mark complete. Try again.";
        Check(widgets::ToastShowing() && ToastWords() == want && s_error == bad0 + 1 && s_success == ok0 && s_complete == done0,
              std::string(done ? "Mark incomplete" : "Mark complete") + " on a recording the card no longer has: the option's error (" + ToastWords() + ")");
        Check(widgets::TimelineRows(Tl()) == 11 && IndexOf(id.c_str()) < 0 && folloup::Followups().days[0].count == 2,
              "the sheet closed, the page shows the list as the card has it: eleven rows, the recording gone (" +
                  N(widgets::TimelineRows(Tl())) + ")");
    }
}

// A write that goes through shows no toast: the page's own change is the answer, and a Mark complete sounds sound.complete with it.
void TestTakenWriteTellsNothing()
{
    Open(Card::kPopulated);
    const int bad0 = s_error, ok0 = s_success, done0 = s_complete;
    Ring(0);
    Click(RowOf(0));
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 1));
    Check(!widgets::ToastShowing() && s_error == bad0 && s_success == ok0 && s_complete == done0 + 1,
          "a Mark complete the model takes shows no toast and sounds sound.complete alone");
    Open(Card::kPopulated);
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
    Open(Card::kExtremes);  // four recordings over two days
    Check(widgets::TimelineRows(Tl()) == 4 && folloup::Followups().day_count == 2 &&
              std::strcmp(folloup::Followups().days[1].label, "Wed 26 Nov 2025") == 0,
          "the extremes: four recordings, the last on a day of another year, headed with its year");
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
    Open(Card::kPopulated);
}

// The empty and no-card states: the pin and one line, no header, no rail, no counter; the mic slashed with no card.
void TestEmpty()
{
    Open(Card::kEmpty);
    lv_obj_t *empty = folloup::followups::EmptyState();
    Check(!lv_obj_has_flag(empty, LV_OBJ_FLAG_HIDDEN) && lv_obj_has_flag(Tl().frame, LV_OBJ_FLAG_HIDDEN), "no follow-ups: the empty state shows and the timeline does not");
    Check(TextOf(Child(empty, 1)) == "No follow-ups yet", "the empty words are 'No follow-ups yet'");
    Check(std::string(tr::kFollowupsEmpty) == "No follow-ups yet" && std::string(tr::kCommonNoSdCard) == "No SD card" &&
              std::string(tr::kCommonTranscribing) == "Transcribing\xE2\x80\xA6" && std::string(tr::kCommonNoTranscript) == "No transcript",
          "the shared words are the approved table's, in one place");
    const Box pin = Coords(Child(empty, 0));
    Check(pin.W() == 42 && pin.H() == 56 && pin.x1 == 219 && pin.y1 == 347, "the pin is 42 by 56 at (219, 347): the 64 px art box, centred on the band");
    const Box words = Coords(Child(empty, 1));
    Check(words.y1 == 415, "the line stands step-gap under the pin (" + N(words.y1) + ")");
    Check(lv_group_get_obj_count(lvgl_display::Group()) == 5, "only the five tiles are stops");
    SaveFrame("empty");
    Open(Card::kNone);
    Check(!folloup::Followups().card && lv_obj_has_flag(Tl().frame, LV_OBJ_FLAG_HIDDEN), "no card: the recordings on it are not listed");
    Check(TextOf(Child(folloup::followups::EmptyState(), 1)) == "No SD card", "no card: the words are 'No SD card'");
    lv_obj_t *mic = Child(folloup::followups::Footer(), 0);
    Check(static_cast<const lv_image_dsc_t *>(lv_image_get_src(Child(mic, 0)))->header.w == 37, "no card: the mic is the slashed one (37 wide)");
    SaveFrame("nocard");
    Open(Card::kPopulated);
}

// The Sticky tile opens the overlay over Follow-ups and Close gives the buttons back to it.
void TestStickyTile()
{
    Open(Card::kPopulated);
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

// --- A list of 500: only the window of pages is built (APP_ARCHITECTURE §12) -----------------------------------------

constexpr int kMany = 500;

// The timeline with a footer of two controls after it, and `before` controls ahead of it, on a screen and a focus group
// of its own.
struct Long {
    lv_obj_t *screen = nullptr;
    lv_group_t *group = nullptr;
    std::vector<lv_obj_t *> before, after;
    widgets::Timeline t{};
};

lv_obj_t *Stop(Long &l, int32_t y)
{
    lv_obj_t *button = lv_button_create(l.screen);
    lv_obj_set_pos(button, 0, y);
    lv_obj_set_size(button, 64, 64);
    lv_group_add_obj(l.group, button);
    return button;
}

// Fills the timeline with 500 recordings over six days, "rec 0" to "rec 499", and then writes over every string it was
// given: the timeline keeps its own copy. A day with none stands among them.
void SetMany(const widgets::Timeline &t, int focus)
{
    const int counts[] = {1, 3, 200, 0, 146, 150};
    std::vector<std::string> words(kMany), labels;
    std::vector<widgets::TimelineItem> items;
    std::vector<widgets::TimelineDay> days;
    for (int i = 0; i < kMany; ++i) {
        words[i] = "rec " + N(i);
        items.push_back({false, "10:42 AM", "10 s", "Note", false, false, words[i].c_str()});
    }
    for (size_t d = 0; d < 6; ++d) {
        labels.push_back("Day " + N(static_cast<int>(d)));
    }
    for (size_t d = 0, first = 0; d < 6; first += counts[d], ++d) {
        days.push_back({labels[d].c_str(), items.data() + first, counts[d]});
    }
    widgets::SetTimeline(t, days.data(), static_cast<int>(days.size()), focus);
    for (std::string &text : words) {
        text.assign(text.size(), '#');
    }
    for (std::string &text : labels) {
        text.assign(text.size(), '#');
    }
    Settle();
}

int BuiltOf(const widgets::Timeline &t)
{
    int built = 0;
    for (int i = 0; i < widgets::TimelineRows(t); ++i) {
        built += widgets::TimelineRow(t, i) != nullptr;
    }
    return built;
}

// The walk is the controls before, the built rows in the recordings' order, then the footer's two.
bool InOrder(const Long &l)
{
    std::vector<lv_obj_t *> want = l.before;
    for (int i = 0; i < widgets::TimelineRows(l.t); ++i) {
        if (lv_obj_t *row = widgets::TimelineRow(l.t, i); row != nullptr) {
            want.push_back(row);
        }
    }
    want.insert(want.end(), l.after.begin(), l.after.end());
    if (lv_group_get_obj_count(l.group) != want.size()) {
        return false;
    }
    for (size_t i = 0; i < want.size(); ++i) {
        if (lv_group_get_obj_by_index(l.group, static_cast<uint32_t>(i)) != want[i]) {
            return false;
        }
    }
    return true;
}

// Whether the focus is on recording `index`'s row, ringed, on the glass, with its own words, and the counter says it.
bool On(const Long &l, int index)
{
    lv_obj_t *row = widgets::TimelineRow(l.t, index);
    return row != nullptr && lv_group_get_focused(l.group) == row && lv_obj_has_state(row, LV_STATE_FOCUS_KEY) &&
           lv_obj_is_visible(row) && TextOf(BodyOf(row)) == "rec " + N(index) &&
           TextOf(Child(l.t.counter, 1)) == N(index + 1) + " of " + N(kMany);
}

// A press and release of a button, as LVGL's keypad reads them.
void Press(uint32_t key)
{
    s_key = key;
    for (bool down : {true, false}) {
        s_key_down = down;
        s_ms += 33;
        lv_indev_read(s_keys);
    }
    lv_obj_update_layout(lv_screen_active());
}

Long MakeLong(int before)
{
    Long l;
    l.screen = lv_obj_create(nullptr);
    lv_screen_load(l.screen);
    l.group = lv_group_create();
    lvgl_display::SetGroup(l.group);
    for (int i = 0; i < before; ++i) {
        l.before.push_back(Stop(l, 728));
    }
    widgets::TimelineConfig config{};
    config.continued_word = "continued";
    l.t = widgets::MakeTimeline(l.screen, config);
    for (int i = 0; i < 2; ++i) {
        l.after.push_back(Stop(l, 728));
    }
    return l;
}

// The long list just filled: only the window's rows are built, in order, and a tick reaches a row built or not.
void TestWindowBuilt(Long &l, const std::string &at)
{
    const int pages = widgets::TimelinePages(l.t);
    Check(widgets::TimelineRows(l.t) == kMany && pages > 90, at + "500 recordings over " + N(pages) + " pages");
    // Page 1, its neighbour and the last: no more rows are built than three pages hold, and the band holds no more than
    // that.
    Check(BuiltOf(l.t) >= 6 && BuiltOf(l.t) <= 3 * 5,
          at + "only the window's rows are built (" + N(BuiltOf(l.t)) + ")");
    Check(lv_obj_get_child_count(l.t.band) == 1 && lv_obj_get_child_count(Child(l.t.band, 0)) <= 3 * 9,
          at + "and the sheet holds only their objects (" +
              N(static_cast<int>(lv_obj_get_child_count(Child(l.t.band, 0)))) + ")");
    Check(widgets::TimelineRow(l.t, 0) != nullptr && widgets::TimelineRow(l.t, kMany - 1) != nullptr &&
              widgets::TimelineRow(l.t, 250) == nullptr,
          at + "the first and the last recordings are built, one in the middle is not");
    Check(InOrder(l), at + "the walk is in order");

    // A box ticked while its row is not built, and one that is.
    widgets::SetTimelineChecked(l.t, 250, true);
    widgets::SetTimelineChecked(l.t, 3, true);
    Check(lv_obj_has_state(Mark(widgets::TimelineRow(l.t, 3)), LV_STATE_CHECKED), at + "a built row is ticked at once");
    Check(StrikeOf(widgets::TimelineRow(l.t, 3)) != nullptr, at + "and struck at once");
}

// DOWN through every recording: the ring on each in turn, a page at a time, never more than five pages built, and
// recording 251's tick kept while its row was not built.
void TestWindowKeys(Long &l, const std::string &at)
{
    const int pages = widgets::TimelinePages(l.t);
    lv_group_focus_obj(widgets::TimelineRow(l.t, 0));
    lv_obj_add_state(widgets::TimelineRow(l.t, 0), LV_STATE_FOCUS_KEY);
    int bad = -1, most = 0, last_page = 0;
    bool ordered = true, pages_step = true, ticked = false;
    for (int i = 0; i < kMany && bad < 0; ++i) {
        if (i > 0) {
            Press(LV_KEY_NEXT);
        }
        if (!On(l, i)) {
            bad = i;
            break;
        }
        const int page = widgets::TimelinePage(l.t);
        pages_step = pages_step && (page == last_page || page == last_page + 1);
        if (page != last_page) {
            ordered = ordered && InOrder(l);
        }
        last_page = page;
        most = std::max(most, BuiltOf(l.t));
        if (i == 250) {
            ticked = lv_obj_has_state(Mark(widgets::TimelineRow(l.t, i)), LV_STATE_CHECKED) &&
                     StrikeOf(widgets::TimelineRow(l.t, i)) != nullptr;
        }
    }
    Check(bad < 0, at + "DOWN reaches every recording in turn, ringed, with its words and its count (first wrong: " +
                       N(bad) + ")");
    Check(pages_step && last_page == pages - 1, at + "one page at a time, to the last");
    Check(ordered, at + "the walk is in order on every page");
    Check(most <= 5 * 5, at + "never more than five pages of rows are built (" + N(most) + ")");
    Check(ticked, at + "a box ticked before its row was built is ticked and struck when its page is");
}

// From the last recording: the footer, the wrap both ways, then UP through every recording, recording 251's tick
// cleared while its row was not built.
void TestWindowWrap(Long &l, int before, const std::string &at)
{
    const int pages = widgets::TimelinePages(l.t);
    Press(LV_KEY_NEXT);
    Press(LV_KEY_NEXT);
    Check(lv_group_get_focused(l.group) == l.after[1], at + "DOWN from the last recording goes to the footer");
    Press(LV_KEY_NEXT);
    if (before > 0) {
        Press(LV_KEY_NEXT);
    }
    Check(On(l, 0) && widgets::TimelinePage(l.t) == 0,
          at + "the footer's last wraps to the first recording, on page 1");
    for (int i = 0; i < before; ++i) {
        Press(LV_KEY_PREV);
    }
    Press(LV_KEY_PREV);
    Press(LV_KEY_PREV);
    Check(lv_group_get_focused(l.group) == l.after[0], at + "UP from the first recording goes back to the footer");
    widgets::SetTimelineChecked(l.t, 250, false);
    Press(LV_KEY_PREV);
    Check(On(l, kMany - 1) && widgets::TimelinePage(l.t) == pages - 1,
          at + "UP from the footer lands on the very last recording");
    int bad = -1;
    bool ticked = true;
    for (int i = kMany - 2; i >= 0 && bad < 0; --i) {
        Press(LV_KEY_PREV);
        if (!On(l, i)) {
            bad = i;
        } else if (i == 250) {
            ticked = lv_obj_has_state(Mark(widgets::TimelineRow(l.t, i)), LV_STATE_CHECKED) ||
                     StrikeOf(widgets::TimelineRow(l.t, i)) != nullptr;
        }
    }
    Check(bad < 0, at + "UP reaches every recording in turn (first wrong: " + N(bad) + ")");
    Check(!ticked, at + "a box cleared while its row was not built is clear, with no line, when its page is");
}

// Swipes with the focus on a row, then on the footer: each turns a page whose rows are built, and a fill from the
// middle lands on its recording.
void TestWindowSwipes(Long &l, const std::string &at)
{
    // Swipes, the focus on a row: a page on and a page back.
    const auto swipe = [](bool forward, int x = 240) {
        const int travel = 9 + dt::kTouchSwipeDistance;  // LVGL's scroll limit and the swipe's distance (TestSwipe)
        Drag(x, forward ? 500 : 200, forward ? 500 - travel : 200 + travel, 1);
    };
    lv_obj_add_state(widgets::TimelineRow(l.t, 0), LV_STATE_FOCUS_KEY);
    for (int i = 1; i <= 6; ++i) {
        swipe(true);
        int first = -1;
        for (int r = 0; r < kMany && first < 0; ++r) {
            lv_obj_t *row = widgets::TimelineRow(l.t, r);
            first = row != nullptr && lv_obj_is_visible(row) ? r : -1;
        }
        Check(widgets::TimelinePage(l.t) == i && first > 0 &&
                  lv_group_get_focused(l.group) == widgets::TimelineRow(l.t, first) && InOrder(l) &&
                  TextOf(BodyOf(widgets::TimelineRow(l.t, first))) == "rec " + N(first),
              at + "swipe " + N(i) + " turns to page " + N(i + 1) + " and takes the focus to its first recording");
    }
    swipe(false);
    Check(widgets::TimelinePage(l.t) == 5 && InOrder(l), at + "a swipe back turns a page back");

    // Swipes, the focus on the footer: the page turns alone, and its rows are there to see.
    lv_group_focus_obj(l.after[0]);
    for (int i = 0; i < 6; ++i) {
        swipe(true, 8);  // beside the rows: a finger that lands on one takes the focus to it
    }
    int shown = 0, first = -1;
    for (int r = 0; r < kMany; ++r) {
        lv_obj_t *row = widgets::TimelineRow(l.t, r);
        if (row != nullptr && lv_obj_is_visible(row)) {
            first = first < 0 ? r : first;
            ++shown;
        }
    }
    Check(widgets::TimelinePage(l.t) == 11 && shown >= 4 && lv_group_get_focused(l.group) == l.after[0] && InOrder(l) &&
              TextOf(Child(l.t.counter, 1)) == N(first + 1) + " of " + N(kMany),
          at + "swipes from the footer turn pages whose rows are built (" + N(widgets::TimelinePage(l.t)) + ", " +
              N(shown) + " rows)");

    // Landing in the middle, then filled again.
    SetMany(l.t, 250);
    Check(lv_group_get_focused(l.group) == widgets::TimelineRow(l.t, 250) &&
              TextOf(Child(l.t.counter, 1)) == "251 of 500" && BuiltOf(l.t) <= 25 && InOrder(l),
          at + "filled with the focus on recording 251, it lands there");
}

// A list a key press fills again (a delete answered with OK) comes back with its ring; then the band goes with a row
// focused and no other control, and no row calls into what is gone.
void TestWindowReload(lv_obj_t *back, lv_group_t *keys)
{
    Long l = MakeLong(0);
    SetMany(l.t, -1);
    widgets::SetTimelineOpener(
        l.t, [](int, int, void *user) { SetMany(*static_cast<widgets::Timeline *>(user), 0); }, &l.t);
    lv_group_focus_obj(widgets::TimelineRow(l.t, 0));
    lv_obj_remove_state(widgets::TimelineRow(l.t, 0), LV_STATE_FOCUS_KEY);
    lv_obj_t *old_row = widgets::TimelineRow(l.t, 0);
    Press(LV_KEY_ENTER);
    Settle();
    Check(widgets::TimelineRow(l.t, 0) != old_row && On(l, 0) && InOrder(l),
          "a list a key press fills again comes back ringed");
    for (lv_obj_t *button : l.after) {
        lv_obj_delete(button);
    }
    Check(lv_group_get_obj_count(l.group) == static_cast<uint32_t>(BuiltOf(l.t)) &&
              lv_group_get_focused(l.group) == widgets::TimelineRow(l.t, 0),
          "with the footer gone, the group holds only the built rows, the first focused");
    lv_screen_load(back);
    lvgl_display::SetGroup(keys);
    lv_obj_delete(l.screen);
    Settle();
    Check(lv_group_get_obj_count(l.group) == 0, "the band deleted with a row focused leaves the group empty");
    lv_group_delete(l.group);
    Settle();
}

void TestWindow()
{
    lv_obj_t *back = lv_screen_active();
    lv_group_t *keys = lvgl_display::Group();
    for (int before : {0, 1}) {
        const std::string at = N(before) + " before: ";
        Long l = MakeLong(before);
        SetMany(l.t, -1);
        TestWindowBuilt(l, at);
        TestWindowKeys(l, at);
        TestWindowWrap(l, before, at);
        TestWindowSwipes(l, at);
        lv_screen_load(back);
        lvgl_display::SetGroup(keys);
        lv_obj_delete(l.screen);
        lv_group_delete(l.group);
    }
    TestWindowReload(back, keys);
}

// The recording `id`'s transcription started as a person starts it: OK on its row, Open, Transcribe on its details, then Back. The
// `details` route is registered once, here, after TestActions has seen Open do nothing without it; the transcription is never landed, so
// its rows say "Transcribing…" in every listing from now on.
void StartTranscription(const char *id)
{
    static const router::Route kDetails[] = {{"details", folloup::details::Make}};
    if (router::FindRoute("details") == nullptr) {
        router::AddRoutes({kDetails, 1});
    }
    const int index = IndexOf(id);
    Ring(index);
    Click(RowOf(index));
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 0));  // Open
    const folloup::details::Parts details = folloup::details::PartsNow();
    Check(router::Depth() == 3 && details.root != nullptr && !lv_obj_has_state(details.transcribe, LV_STATE_DISABLED),
          "Open opens the recording's details, Transcribe on: Wi-Fi joined and Gemini ready");
    Click(details.transcribe);
    Click(details.back_half);
    Check(router::Depth() == 2, "Back returns to Follow-ups");
}

// The populated card's states the draft draws: its pages, the actions sheet on an open and a completed recording, and
// the delete dialog.
void SavePopulatedStates()
{
    // The note on Thu 26 Nov is being transcribed, as the draft draws it.
    Open(Card::kPopulated);
    StartTranscription(kTranscribingId);
    Check(folloup::Followups().days[2].items[1].body == folloup::FollowupBody::kTranscribing,
          "the note whose transcription runs says Transcribing\xE2\x80\xA6");
    // Pages 1, 2 and 3, the ring on a recording.
    Open(Card::kPopulated);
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
}

// The extremes' states, then the populated card back for what follows.
void SaveExtremeStates()
{
    Open(Card::kExtremes);
    Check(folloup::Followups().days[0].items[2].body == folloup::FollowupBody::kTranscribing, "the extremes' third says Transcribing\xE2\x80\xA6");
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
    Open(Card::kPopulated);
}

// Every state the draft draws, to build/host/followups for the gate-2 sheet.
void SaveStates()
{
    SavePopulatedStates();
    SaveExtremeStates();
}

// --- The card changing under the screen (FOLLOUP_UI_PORT §19, the lists): the archive tells the live model, the status task lists again ---

RecordingEntry LiveA() { return Followup("live-a", RecordingTag::kTask, Nov(30, 9, 15), 8000, ""); }
RecordingEntry LiveB() { return Followup("live-b", RecordingTag::kNote, Nov(30, 8, 0), 5000, ""); }
RecordingEntry LiveNew() { return Followup("live-new", RecordingTag::kIdea, Nov(30, 10, 0), 3000, ""); }

// The card listed again as the archive tells a change: the status task's next poll swaps the new list in and draws it.
void Relisted(const std::vector<RecordingEntry> &listing)
{
    world::listing = listing;
    world::ArchiveChanged();
    world::Poll();
    Settle();
}

// A ticked row's words are struck through in solid ink and an open row has no line (FOLLOUP_UI_PORT §5); ticking and unticking changes the
// box and the line and no other pixel.
void TestStrike()
{
    Open(Card::kPopulated);
    lv_obj_t *done = RowOf(2);  // "Call the bank about the card limit", ticked
    Check(TextOf(BodyOf(done)) == "Call the bank about..." && Struck(done, 344), "a ticked row's words are struck, from their left edge to the end of their dots");
    const std::vector<uint8_t> drawn = Frame();
    if (StrikeOf(done) != nullptr) {
        const Box line = Coords(StrikeOf(done));
        bool ink = true;
        for (int y = line.y1; y <= line.y2; ++y) {
            for (int x = line.x1; x <= line.x2; ++x) {
                ink = ink && drawn[y * kW + x] == 0;
            }
        }
        Check(ink, "the line is solid ink, never grey");
    }
    Check(StrikeOf(RowOf(0)) == nullptr && StrikeOf(RowOf(1)) == nullptr && StrikeOf(RowOf(3)) == nullptr, "an open row has no line");

    // Ticked and unticked in place: the box and the line change and nothing else.
    lv_obj_t *row = RowOf(0);
    const Box words = Coords(BodyOf(row)), stands = Coords(row);
    const std::vector<uint8_t> before = Frame();
    widgets::SetTimelineChecked(Tl(), 0, true);
    widgets::SetTimelineChecked(Tl(), 0, true);
    Settle();
    const std::vector<uint8_t> after = Frame();
    Check(RowOf(0) == row && SameBox(Coords(row), stands) && SameBox(Coords(BodyOf(row)), words) && lv_obj_get_child_count(row) == 4,
          "ticked twice, the row and its words stand where they did, with one line");
    if (StrikeOf(row) != nullptr) {
        const Box line = Coords(StrikeOf(row)), mark = Coords(Mark(row));
        int outside = 0, on_line = 0;
        for (int y = 0; y < kH; ++y) {
            for (int x = 0; x < kW; ++x) {
                if (before[y * kW + x] != after[y * kW + x]) {
                    on_line += InBox(line, x, y);
                    outside += !InBox(line, x, y) && !InBox(mark, x, y);
                }
            }
        }
        Check(outside == 0 && on_line > 0, "a tick changes pixels in the box and the line alone (" + N(outside) + " outside)");
    }
    widgets::SetTimelineChecked(Tl(), 0, false);
    Settle();
    Check(StrikeOf(row) == nullptr && Frame() == before, "unticked, the frame is the one before the tick, to the pixel");
}

// Which rows the line is for (FOLLOUP_UI_PORT §5): never a state line nor a row with no box; a list read again keeps it.
void TestStrikeRows()
{
    // A state line is never struck, and a transcript of two lines is struck within its one line.
    OpenOver({Followup("s-audio", RecordingTag::kNote, Nov(30, 9, 30), 8000, "", true),
              Followup("s-lines", RecordingTag::kTask, Nov(30, 9, 15), 8000, "Buy milk\nthen call Sam about the shelves", true)});
    Check(TextOf(BodyOf(RowOf(0))) == "No transcript" && lv_obj_has_state(Mark(RowOf(0)), LV_STATE_CHECKED) && StrikeOf(RowOf(0)) == nullptr,
          "a ticked row saying No transcript is not struck");
    Check(StrikeOf(RowOf(1)) != nullptr && Coords(StrikeOf(RowOf(1))).x2 <= Coords(BodyOf(RowOf(1))).x2,
          "a transcript of two lines is struck within the words' width");

    // The list read again, a recording added above: the ticked row keeps its line.
    const RecordingEntry herb = Followup("s-done", RecordingTag::kIdea, Nov(30, 9, 15), 8000, "Plan a herb garden", true);
    OpenOver({herb});
    Check(Struck(RowOf(0), 285), "a ticked idea's words are struck");
    Relisted({LiveNew(), herb});
    Check(widgets::TimelineRows(Tl()) == 2 && StrikeOf(RowOf(0)) == nullptr && Struck(RowOf(1), 285), "the list read again keeps the line");

    // A row with no box has no line, whatever `checked` says.
    Open(Card::kEmpty);
    static const widgets::TimelineItem items[] = {{false, "9:15 AM", "8 s", "Note", false, true, "Plan a herb garden"}};
    const widgets::TimelineDay day = {"Today", items, 1};
    widgets::TimelineConfig config{};
    config.continued_word = "continued";
    config.no_checkbox = true;
    widgets::Timeline boxless = widgets::MakeTimeline(lv_screen_active(), config);
    widgets::SetTimeline(boxless, &day, 1);
    Settle();
    widgets::SetTimelineChecked(boxless, 0, true);
    Check(lv_obj_get_child_count(widgets::TimelineRow(boxless, 0)) == 2, "a row with no box is not struck");
    lv_obj_delete(boxless.frame);
    Settle();
    Open(Card::kPopulated);
}

// The card listed again under the screen — a new recording above the focused one — keeps the focus on its recording,
// not on its old place. Then the card goes while a recording's sheet is open: the status task sees it and lists no card,
// and Mark complete on the recording gone from the list says no card, as the model answers, never "Try again".
void TestLive()
{
    OpenOver({LiveA(), LiveB()});
    Check(widgets::TimelineRows(Tl()) == 2, "live: the card's two rows");
    Ring(1);  // live-b
    Relisted({LiveNew(), LiveA(), LiveB()});
    Check(widgets::TimelineRows(Tl()) == 3 && lv_group_get_focused(lvgl_display::Group()) == RowOf(2),
          "live: a row added above, the focus stays on live-b, now the third");

    Ring(1);  // live-a
    Click(RowOf(1));
    world::mounted = false;  // the card taken out, and the status task's next poll sees it
    world::card_changed = true;
    world::Poll();
    world::card_changed = false;
    Settle();
    Check(widgets::SelectSheetOpen() && widgets::TimelineRows(Tl()) == 3 && !folloup::Followups().card,
          "live: the card gone under the sheet: no card listed, nothing drawn, its three rows stand");
    const int bad0 = s_error;
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 1));
    Check(widgets::ToastShowing() && ToastWords() == "No SD card, so nothing changed. Insert one and try again." &&
              s_error == bad0 + 1,
          "live: Mark complete after the card went says no card (" + ToastWords() + ")");
    Open(Card::kPopulated);
}

// The card listed again under the actions sheet: nothing is drawn while it stands, so the rows stay the ones it was
// opened on; Cancel closes it and the new list is drawn at once, on LVGL's task. Then the focused recording goes from
// the card: the focus lands on the row in its place.
void TestLiveCovered()
{
    OpenOver({LiveNew(), LiveA(), LiveB()});
    Ring(1);  // live-a
    Click(RowOf(1));
    Check(widgets::SelectSheetOpen(), "live: the sheet opens on live-a");
    Relisted({LiveA(), LiveB()});
    Check(widgets::SelectSheetOpen() && widgets::TimelineRows(Tl()) == 3 && folloup::Followups().days[0].count == 2,
          "live: the card listed again under the sheet: nothing drawn, its three rows stand");
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 3));  // Cancel
    Check(!widgets::SelectSheetOpen() && widgets::TimelineRows(Tl()) == 2 && !folloup::followups::ShowIfStale(),
          "live: Cancel closes it and the two rows are drawn at once, once");

    Ring(0);  // live-a, now the first
    Relisted({LiveNew(), LiveA(), LiveB()});
    Check(lv_group_get_focused(lvgl_display::Group()) == RowOf(1), "live: a row added above, the focus stays on live-a");
    Ring(1);  // live-a again
    Relisted({LiveB()});
    Check(widgets::TimelineRows(Tl()) == 1 && lv_group_get_focused(lvgl_display::Group()) == RowOf(0),
          "live: the focused recording gone, the focus on the last row left");
    Open(Card::kPopulated);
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
    lv_indev_set_read_cb(s_keys, [](lv_indev_t *, lv_indev_data_t *data) {
        data->key = s_key;
        data->state = s_key_down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    });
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
    // Home as the shell builds it, the live model booted over the world (its Install registers before the seal), Wi-Fi joined and Gemini's
    // key checked, as their services tell it, and the feature's one route, as its boot step registers it.
    app_hooks::OnHomeBuilt(folloup::home::Build);
    app_hooks::OnHomeEntered(folloup::home::Enter);
    world::Reset();
    SetBarWorld();
    world::Boot();
    app_hooks::Seal();
    world::WifiEvent(wifi_service::State::kConnected, "192.168.1.20");
    world::GeminiEvent();
    if (router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)) != ESP_OK) {
        std::printf("followups test: home did not build\n");
        return false;
    }
    static const router::Route kRoutes[] = {{"followups", router::NoParam<folloup::followups::Make>}};
    router::AddRoutes({kRoutes, 1});
    Settle();
    return true;
}

// The world language_followups_zh_mock1 draws: today is 29 November, and three follow-ups.
std::vector<RecordingEntry> ChineseCard()
{
    using T = RecordingTag;
    return {
        Followup("rec-01", T::kNote, Nov(29, 10, 20), 7000, "给3D打印机换一个0.4mm喷嘴，再调一次平台"),
        Followup("rec-02", T::kTask, Nov(28, 15, 40), 4000, "订购USB-C连接器和一卷黑色耗材", true),
        Followup("rec-03", T::kIdea, Nov(25, 9, 15), 6000, "Check the solder joints on the board"),
    };
}

// A wrapped Chinese toast's label also holds where its lines end: the screen that asks what the toast says is answered by
// the words, not by the label.
void TestChineseToasts()
{
    int broken = 0;
    for (const language::Text *news : {&tr::kTranscribeLimit, &tr::kCommonStillTranscribing, &tr::kCommonNoCardUnchanged,
                                       &tr::kFollowupAddNoCard, &tr::kRecordSavedLimit, &tr::kRecordSavedNoTranscript}) {
        folloup::ShowNews(lv_screen_active(), widgets::ToastKind::kError, *news, folloup::kFooterToastLowest);
        Settle();
        Check(folloup::ToastSays(*news), "the news standing is the news told: " + ToastWords());
        const int lines = widgets::ToastLinesFor(*news);
        Check(lv_obj_get_height(widgets::ToastNow().box) == 32 + 32 * lines, "it is drawn in the lines it was measured to take (" + std::to_string(lines) + "): " + ToastWords());
        broken += ToastWords() != std::string(static_cast<const char *>(*news)) ? 1 : 0;
        widgets::ClearToast();
        Settle();
    }
    Check(broken > 0, "at least one of them holds an added line break (" + std::to_string(broken) + ")");
    // Two full lines of fourteen characters, until the rule takes one down so that no line starts with the 。: then the
    // words need a third line, which a count of the words as written does not see.
    std::string long_by_rule;
    for (int i = 0; i < 28; ++i) {
        long_by_rule += i == 14 ? "。" : "中";
    }
    const int lines = widgets::ToastLinesFor(long_by_rule.c_str());
    Check(lines == 3, "the added break's own line is counted (" + std::to_string(lines) + ")");
    widgets::ShowToast(lv_screen_active(), widgets::ToastKind::kError, long_by_rule.c_str(), folloup::kFooterToastLowest);
    Settle();
    Check(lv_obj_get_height(widgets::ToastNow().box) == 128, "and it is drawn on three lines: " + ToastWords());
    widgets::ClearToast();
    Settle();
}

// Follow-ups in Chinese, as language_followups_zh_mock1 and language_dialog_zh_mock1 draw it, with its empty states
// (APP_ARCHITECTURE §13).
void TestChinese()
{
    language::Show(language::Language::kChinese);
    router::Rebuild();
    const auto open = [](const std::vector<RecordingEntry> &listing, bool mounted) {
        OpenOver({}, mounted);
        world::now = world::At(2026, 11, 29, 10, 42);
        world::listing = listing;
        world::Boot();
        Settle();
        router::PopToRoot();
        router::PushRoute("followups");
        Settle();
    };
    const auto whole = [](const char *what) {
        const std::string faults = glass_words::Faults();
        Check(faults.empty(), std::string(what) + " is whole in Chinese" + faults);
    };
    open(ChineseCard(), true);
    whole("Follow-ups");
    SaveFrame("zh_rest");
    // The news as language_toast_zh_mock1 draws it over this page.
    folloup::ShowNews(lv_screen_active(), widgets::ToastKind::kError, tr::kTranscribeLimit, folloup::kFooterToastLowest);
    Settle();
    whole("a failed transcription's news");
    SaveFrame("zh_toast");
    widgets::ClearToast();
    Settle();
    TestChineseToasts();
    Ring(0);
    Click(RowOf(0));
    whole("a follow-up's sheet");
    SaveFrame("zh_sheet");
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 2));
    if (lv_obj_t *fo = lv_group_get_focused(lvgl_display::Group())) lv_obj_add_state(fo, LV_STATE_FOCUS_KEY);
    Settle();
    whole("the Delete dialog");
    SaveFrame("zh_dialog");
    widgets::CloseDialog();
    Settle();
    for (const bool mounted : {true, false}) {
        open({}, mounted);
        whole(mounted ? "Follow-ups with none" : "Follow-ups with no card");
        SaveFrame(mounted ? "zh_empty" : "zh_nocard");
    }
    language::Show(language::Language::kEnglish);
    router::Rebuild();
    Settle();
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
    TestWindow();
    TestStrike();
    TestStrikeRows();
    TestLive();
    TestLiveCovered();
    TestChinese();
    if (s_geo != nullptr) {
        std::fclose(s_geo);
    }
    std::printf("followups test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
