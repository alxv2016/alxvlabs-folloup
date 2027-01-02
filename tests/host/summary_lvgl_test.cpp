// Host test of Summary (components/folloup/summary.cpp) and the Toast it tells its news with, on LVGL's real objects, the real fonts, the real widgets and the
// real router, on the computer with no board: every state the approved drafts draw — Notes and To-dos, a long summary open for reading, the wait, the done
// and the failed toasts, no Gemini, no Wi-Fi, no card, empty, nothing to summarize, the extremes — each drawn as the glass draws it, partial and full, to
// build/host/summary/*.pgm for the gate-2 sheet beside the approved previews, and what must hold of them: the column, the view's nine lines of
// `caption-loose` and the pages they page into, the walk (the segment's two choices, the view only with a summary, Summarize, the footer's five), the
// empty line for each cause in its order and Summarize disabled with that line as its reason, the request a press starts, its busy label with Summarize
// disabled, the wait toast its reason and the ring leaving and returning, a summary showing with Wi-Fi or Gemini gone (U12, U13: Summarize enabled, a
// press shows the cause as an error toast), the approved toast strings' lines (three at most), the Toast's
// life (a wait stays, an outcome leaves on the next press or touch, a screen change takes it, the same news told once) and its sounds (FOLLOUP_UI_PORT §9).
// Every state is drawn from the live model over the services' stand-ins (FOLLOUP_UI_PORT §6, step 3b): the card's recordings and its summaries, the clock,
// the gauge, Wi-Fi and Gemini set in tests/host/stand_ins/world.h, a request started by a press on Summarize and its outcome told by the summary service.
// host-sources: @tests/host/stand_ins/live.sources
// Build and run: bash tests/host/run.sh summary_lvgl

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
#include "../../components/folloup/model.h"
#include "../../components/folloup/sticky.h"
#include "../../components/folloup/summary.h"
#include "../../components/widgets/include/widgets/toast.h"
#include "language/language.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "stand_ins/glass_words.h"
#include "stand_ins/world.h"
#include "ui.h"
#include "widgets/widgets.h"

namespace dt = design_tokens;
namespace archive = recording_archive_service;
using archive::RecordingTag;

// --- The stand-ins for lvgl_display's side ----------------------------------------------------------------------------------------

namespace {
lv_indev_t *s_keys = nullptr;
lv_group_t *s_bound = nullptr;
uint32_t s_ms = 0;
void (*s_key_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
void (*s_touch_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
int s_success = 0, s_error = 0, s_at_end = 0;
int s_flushes = 0;  // the glass's refreshes: a frame is flushed only when something changed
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
void SetTouchReadHook(void (*hook)(lv_indev_t *, lv_indev_data_t *)) { s_touch_hook = hook; }
void SetPartialCounting(PartialCounting) {}
void NoteTyping() {}
void RequestFull() {}
void PlayCue(Cue cue)
{
    s_success += cue == Cue::kSuccess;
    s_error += cue == Cue::kError;
    s_at_end += cue == Cue::kAtEnd;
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

void Flush(lv_display_t *display, const lv_area_t *, uint8_t *)
{
    if (lv_display_flush_is_last(display)) {
        ++s_flushes;
    }
    lv_display_flush_ready(display);
}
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
    lv_obj_t *root = folloup::summary::Root();
    if (root != nullptr) {
        box("bar", Child(root, 0));
        box("title", Child(root, 1));
        box("segment", folloup::summary::Segment());
        if (const widgets::TextView *v = folloup::summary::View()) {
            box("view", v->frame);
            box("view_root", v->root);
            box("lane", v->indicator.lane);
            box("lane_thumb", v->indicator.thumb);
        }
        box("empty", folloup::summary::Empty());
        if (lv_obj_t *e = folloup::summary::Empty()) {
            box("empty_star", Child(e, 0));
            box("empty_words", Child(e, 1));
        }
        box("button", folloup::summary::Button());
        box("footer", folloup::summary::Footer());
        const widgets::ToastParts t = widgets::ToastNow();
        box("toast", t.box);
        box("toast_mark", t.mark);
        box("toast_words", t.words);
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
    SavePgm("build/host/summary/" + name + "_partial.pgm", true);
    SavePgm("build/host/summary/" + name + "_full.pgm", false);
    SaveBoxes(name);
}

// --- The world each state is drawn from ----------------------------------------------------------------------------------------------

// Gemini's words about the person's notes and to-dos, as the summary service keeps them on the card: of the lengths the approved drafts were drawn with.
constexpr const char *kNotesShort =
    "You planned the team offsite: a shared list for what to bring, a fridge at the venue, car pools at eight, and maps for the afternoon walk. Maya needs "
    "the revised budget by Friday.";
constexpr const char *kNotesNew =
    "You planned the team offsite and the budget: a shared list for what to bring, car pools at eight, maps for the walk. Maya needs the revised budget by "
    "Friday, with finance copied in.";
constexpr const char *kTodosShort =
    "Send Maya the revised budget by Friday. Call the bank about the card limit. Ask Sam for the design files. Renew the parking permit online.";
constexpr const char *kTodosNew =
    "Five things are open: the budget for Maya by Friday, the call to the bank, the design files from Sam, the parking permit and the lease for Priya.";
constexpr const char *kNotesLong =
    "You planned the team offsite: a shared list for what to bring, so nobody doubles up on snacks; a fridge at the venue, and getting in the night before to "
    "set up the tables; car pools from the office at eight, because the lot by the lake fills by nine; the spare extension leads, the speaker and printed "
    "maps for the afternoon walk. Last year the walk ran long, so lunch is at one and the talks stay short. Maya needs the revised budget by Friday, with the "
    "finance team copied in before the review. Sam still has the design files, and the bank wants a call about the card limit. The parking permit runs out at "
    "the end of the month, and the dry cleaning is ready on Thursday. Ask Priya about the fridge, and book the minibus for the walk.";
constexpr const char *kTodosLong =
    "Five things are open and two are done. The budget for Maya is due Friday, and the finance team is copied in before the review. The bank wants a call "
    "about the card limit, and Sam still has the design files. The parking permit runs out at the end of the month, so renew it online this week. The signed "
    "lease goes back to Priya once the dry cleaning is picked up on Thursday. Done: the minibus is booked and the venue's fridge is confirmed.";
// The longest: eight pages for the notes' and four for the to-dos' at 26 px.
constexpr const char *kNotesExtreme =
    "You planned the team offsite: a shared list for what to bring, so nobody doubles up on snacks; a fridge at the venue, and getting in the night before to "
    "set up the tables; car pools from the office at eight, because the lot by the lake fills by nine; the spare extension leads, the speaker and printed "
    "maps for the afternoon walk. Last year the walk ran long, so lunch is at one and the talks stay short. Maya needs the revised budget by Friday, with the "
    "finance team copied in before the review. Sam still has the design files, and the bank wants a call about the card limit. The parking permit runs out at "
    "the end of the month, and the dry cleaning is ready on Thursday. Ask Priya about the fridge, and book the minibus for the walk. You also thought about "
    "the welcome sign for the door, the name tags and the pens, and whether the speaker needs a longer lead. The schedule runs from nine to four: arrivals "
    "and coffee, the budget review, a walk by the lake, lunch at one, two short talks, and the wrap-up with next steps. Priya will take notes, Sam will "
    "handle the files, and Maya will present the budget. A few ideas came up for later: a shared photo album, a reading corner in the office, a monthly "
    "walk, and a list of what worked this year. You wanted to check the minibus times, confirm the venue's key pickup, and send the schedule on Wednesday so "
    "everyone has it before Thursday. Remember the dry cleaning, the parking permit, the lease for Priya and the card limit call.";
constexpr const char *kTodosExtreme =
    "Five things are open and two are done. The budget for Maya is due Friday, and the finance team is copied in before the review. The bank wants a call "
    "about the card limit, and Sam still has the design files. The parking permit runs out at the end of the month, so renew it online this week. The signed "
    "lease goes back to Priya once the dry cleaning is picked up on Thursday. Done: the minibus is booked and the venue's fridge is confirmed. Next week: "
    "the photo album, the welcome sign, the name tags and a longer lead for the speaker. Later this month: the monthly walk, the reading corner by the "
    "window, and the list of what worked this year, which Priya will keep on the shared page for everyone to add to.";

// Where a state's request stands when the screen is built: none, a press's wait still running, or its outcome told by the service while Home was up.
enum class Asked : uint8_t { kNone, kWaiting, kDone, kFailed, kLimit };

// One state of the world: the card's summaries (nullptr none), the card, the network joined, Gemini's key accepted, Wi-Fi's radio as Settings' toggle
// leaves it, whether the card's recordings are transcribed (so each summary has notes and to-dos to feed it), the clock and the gauge, and the request.
struct Scene {
    const char *notes = kNotesLong, *todos = kTodosLong;
    bool card = true, wifi = true, gemini = true, radio = true, transcribed = true;
    int hour = 10, minute = 42, percent = 82;
    Asked asked = Asked::kNone;
    folloup::SummaryKind asked_kind = folloup::SummaryKind::kNotes;
};

// The approved drafts' states, U1 to U14, as the world holds them. The bar: 10:42 AM, joined, Gemini's star, 82 % (U4 and U13 with no star, Gemini's key
// not accepted); U10 and U12 at 9:05 AM, Wi-Fi off and 15 %; U9 at 12:00 PM and 100 %.
constexpr Scene kU1 = {};
constexpr Scene kU2 = {.notes = kNotesShort, .todos = kTodosShort};
constexpr Scene kU3 = {.notes = nullptr, .todos = nullptr};
constexpr Scene kU4 = {.notes = nullptr, .todos = nullptr, .gemini = false};
constexpr Scene kU5 = {.notes = nullptr, .todos = nullptr, .card = false};
constexpr Scene kU6 = {.asked = Asked::kWaiting};
constexpr Scene kU7 = {.asked = Asked::kDone};
constexpr Scene kU8 = {.asked = Asked::kFailed};
constexpr Scene kU9 = {.notes = kNotesExtreme, .todos = kTodosExtreme, .hour = 12, .minute = 0, .percent = 100, .asked = Asked::kLimit,
                       .asked_kind = folloup::SummaryKind::kTodos};
constexpr Scene kU10 = {.notes = nullptr, .todos = nullptr, .wifi = false, .radio = false, .hour = 9, .minute = 5, .percent = 15};
constexpr Scene kU11 = {.notes = nullptr, .todos = nullptr, .transcribed = false};
constexpr Scene kU12 = {.wifi = false, .radio = false, .hour = 9, .minute = 5, .percent = 15};
constexpr Scene kU13 = {.gemini = false};
constexpr Scene kU14 = {.transcribed = false};

// The card's recordings: two notes and two to-dos, transcribed or not.
std::vector<archive::RecordingEntry> Recordings(bool transcribed)
{
    const auto words = [&](const char *w) { return transcribed ? w : ""; };
    return {
        world::Recording("20261129-091500-aa01", RecordingTag::kTask, world::At(2026, 11, 29, 9, 15), 8000, words("Send Maya the revised budget by Friday")),
        world::Recording("20261129-084000-aa02", RecordingTag::kIdea, world::At(2026, 11, 29, 8, 40), 4000, words("A shared list for the team offsite")),
        world::Recording("20261128-183000-aa03", RecordingTag::kTask, world::At(2026, 11, 28, 18, 30), 6000, words("Ask Sam for the design files")),
        world::Recording("20261128-110500-aa04", RecordingTag::kNote, world::At(2026, 11, 28, 11, 5), 9000, words("Water the plants on the balcony")),
    };
}

// What the summary service holds and has told: the summaries' words, its count of events and of its request's starts and outcomes.
const char *s_notes = nullptr;
const char *s_todos = nullptr;
uint32_t s_sequence = 0, s_generation = 0;
bool s_radio = true;  // Wi-Fi's radio as Settings' toggle last left it

summary_service::SummaryKind ServiceKind(folloup::SummaryKind kind)
{
    return kind == folloup::SummaryKind::kTodos ? summary_service::SummaryKind::kTodos : summary_service::SummaryKind::kNotes;
}

// The summary service tells its snapshot, as its worker does: the summaries kept, and the request's phase. Lands at LVGL's next pass.
void Tell(summary_service::RequestPhase phase = summary_service::RequestPhase::kIdle, folloup::SummaryKind kind = folloup::SummaryKind::kNotes,
          const char *error = "")
{
    summary_service::Event event;
    event.sequence = ++s_sequence;
    event.snapshot.initialized = true;
    event.snapshot.storage_available = true;
    event.snapshot.notes.available = s_notes != nullptr;
    event.snapshot.notes.text = s_notes != nullptr ? s_notes : "";
    event.snapshot.todos.available = s_todos != nullptr;
    event.snapshot.todos.text = s_todos != nullptr ? s_todos : "";
    event.snapshot.request.kind = ServiceKind(kind);
    event.snapshot.request.phase = phase;
    event.snapshot.request.error_code = error;
    const bool outcome = phase == summary_service::RequestPhase::kSucceeded || phase == summary_service::RequestPhase::kFailed;
    event.snapshot.request_generation = outcome ? (s_generation += 2) : s_generation;
    world::SummaryEvent(event);
}

// The request in flight ends, as the service tells it: on success the kind's summary is Gemini's new one; a failure carries Google's status or none.
void Outcome(bool succeeded, folloup::SummaryKind kind = folloup::SummaryKind::kNotes, const char *error = "")
{
    if (succeeded) {
        (kind == folloup::SummaryKind::kTodos ? s_todos : s_notes) = kind == folloup::SummaryKind::kTodos ? kTodosNew : kNotesNew;
    }
    Tell(succeeded ? summary_service::RequestPhase::kSucceeded : summary_service::RequestPhase::kFailed, kind, error);
    Settle();
}

bool Busy() { return folloup::Summary().request.phase == folloup::SummaryPhase::kStarted; }

// The request in flight ends as Outcome tells it, and the model has landed it: true when it did.
bool Ends(bool succeeded, folloup::SummaryKind kind = folloup::SummaryKind::kNotes)
{
    const bool was_busy = Busy();
    Outcome(succeeded, kind);
    return was_busy && folloup::Summary().request.phase == (succeeded ? folloup::SummaryPhase::kSucceeded : folloup::SummaryPhase::kFailed);
}

bool Untold()
{
    const folloup::SummaryRequest &r = folloup::Summary().request;
    return (r.phase == folloup::SummaryPhase::kSucceeded || r.phase == folloup::SummaryPhase::kFailed) && !r.told;
}

// Nothing left over from the last state: a request still running ends, and an outcome not yet shown is shown once, so the next state opens on its own news.
void Quiet()
{
    if (Busy()) {
        Outcome(false);
    }
    if (Untold()) {
        router::PushRoute("summary");
        Settle();
        router::PopToRoot();
        Settle();
    }
}

// The world set to `scene` and the live model booted over it: the card and its recordings, the clock and the gauge, Wi-Fi's radio and the network, Gemini,
// and the summaries the service holds.
void SetWorld(const Scene &scene)
{
    world::Reset();
    world::mounted = scene.card;
    world::listing = Recordings(scene.transcribed);
    world::clock_valid = true;
    world::now = world::At(2026, 11, 29, scene.hour, scene.minute);
    world::percent = scene.percent;
    world::gemini_ready = scene.gemini;
    world::wifi.wifi_enabled = scene.radio;
    world::wifi.connected = scene.radio && scene.wifi;
    world::wifi.ssid = world::wifi.connected ? "Home" : "";
    world::wifi.saved_ssid = "Home";
    if (scene.radio && !s_radio) {
        folloup::SetWifi(true);  // Settings' toggle
        s_radio = true;
    }
    world::WifiEvent(world::wifi.connected ? wifi_service::State::kConnected : wifi_service::State::kDisconnected);
    if (!scene.radio && s_radio) {
        folloup::SetWifi(false);
        s_radio = false;
    }
    world::GeminiEvent();
    s_notes = scene.notes;
    s_todos = scene.todos;
    Tell();
    world::Boot();
    Settle();
}

// Summary in `scene`, built afresh through the router: Home under it, the screen on top, no ring. A state with a request has it asked by a press on Summarize
// (on To-dos for a to-dos' request), Home brought back, and the outcome, if any, told while Home is up, so the screen built after shows the news.
void Open(const Scene &scene)
{
    folloup::sticky::Close();
    router::PopToRoot();
    Settle();
    Quiet();
    SetWorld(scene);
    if (scene.asked != Asked::kNone) {
        router::PushRoute("summary");
        Settle();
        if (scene.asked_kind == folloup::SummaryKind::kTodos) {
            lv_obj_send_event(lv_obj_get_child(folloup::summary::Segment(), 1), LV_EVENT_CLICKED, nullptr);
            Settle();
        }
        lv_obj_send_event(folloup::summary::Button(), LV_EVENT_CLICKED, nullptr);
        Settle();
        router::PopToRoot();
        Settle();
        if (scene.asked != Asked::kWaiting) {
            Outcome(scene.asked == Asked::kDone, scene.asked_kind, scene.asked == Asked::kLimit ? "RESOURCE_EXHAUSTED" : "");
        }
    }
    router::PushRoute("summary");
    Settle();
}

// --- Helpers ---------------------------------------------------------------------------------------------------------------------------

lv_obj_t *Item(int i) { return Child(folloup::summary::Segment(), static_cast<uint32_t>(i)); }
lv_obj_t *Tile(size_t k) { return widgets::NavFooterTile(folloup::summary::Footer(), k); }
const widgets::TextView &View() { return *folloup::summary::View(); }
lv_obj_t *Button() { return folloup::summary::Button(); }

std::string TextOf(lv_obj_t *label) { return lv_label_get_text(label); }
std::string ButtonWords() { return TextOf(Child(Button(), 0)); }
std::string ViewWords() { return TextOf(View().label); }
std::string EmptyWords() { return TextOf(folloup::summary::EmptyWords()); }

bool Hidden(lv_obj_t *o) { return lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN); }

void Click(lv_obj_t *obj)
{
    lv_obj_send_event(obj, LV_EVENT_CLICKED, nullptr);
    Settle();
}

// The focus and the ring as a press of UP or DOWN shows them.
void Ring(lv_obj_t *obj)
{
    lv_group_focus_obj(obj);
    lv_obj_add_state(obj, LV_STATE_FOCUS_KEY);
    Settle();
}

void Unring(lv_obj_t *obj) { lv_obj_remove_state(obj, LV_STATE_FOCUS_KEY); }

// The view open for reading, on page `page`: the ring 6 px, UP and DOWN turn.
void Read(int page)
{
    Ring(View().root);
    lv_obj_add_state(View().root, LV_STATE_EDITED);
    for (int p = 0; p < page; ++p) {
        uint32_t key = LV_KEY_DOWN;
        lv_obj_send_event(View().root, LV_EVENT_KEY, &key);
    }
    Settle();
}

void Close()
{
    lv_obj_remove_state(View().root, LV_STATE_EDITED);
    Unring(View().root);
}

// A button goes down, and a finger lands: the two reads the router's hooks see, as the shell feeds them. KeyEdge is one edge of a button alone, for a press
// whose job comes after its key-down, as OK's click does at the release.
void KeyEdge(bool down)
{
    lv_indev_data_t data{};
    data.state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    s_key_hook(s_keys, &data);
}

void KeyDown()
{
    KeyEdge(true);
    KeyEdge(false);
}

// A finger lands at (x, y) and lifts: the two reads the router's hook sees. The default is a corner of the status bar, on no control.
void TouchDown(int32_t x = 0, int32_t y = 0)
{
    lv_indev_data_t down{}, up{};
    down.point = {x, y};
    up.point = {x, y};
    down.state = LV_INDEV_STATE_PRESSED;
    up.state = LV_INDEV_STATE_RELEASED;
    s_touch_hook(s_keys, &down);
    s_touch_hook(s_keys, &up);
}

void CueCounts(int &ok, int &bad)
{
    ok = s_success;
    bad = s_error;
}

constexpr int kViewY = 220, kViewH = 404, kButtonY = 640;  // the view ends `md` 16 over Summarize: nine lines, `sm` round them and 28 spare under the last

// --- The checks ----------------------------------------------------------------------------------------------------------------------

// The column and the blocks: the title 16 under the bar, the segment 24 under it, the view 24 under that, the button on the footer's room.
void TestLayout()
{
    Open(kU1);
    lv_obj_t *root = folloup::summary::Root();
    Check(root != nullptr, "the route `summary` builds the screen");
    const Box title = Coords(Child(root, 1));
    Check(title.x1 == 16 && title.y1 == 60 && title.H() == 48, "the title stands at (16, 60), 48 high (" + N(title.x1) + ", " + N(title.y1) + ", " + N(title.H()) + ")");
    Check(TextOf(Child(root, 1)) == "Summaries", "the title is Summaries, Home's row word");
    const Box seg = Coords(folloup::summary::Segment());
    Check(seg.x1 == 16 && seg.y1 == 132 && seg.W() == 448 && seg.H() == 64,
          "the segment is 448 by 64 at (16, 132) (" + N(seg.x1) + ", " + N(seg.y1) + ", " + N(seg.W()) + " by " + N(seg.H()) + ")");
    Check(TextOf(Child(Item(0), 0)) == "Notes" && TextOf(Child(Item(1), 0)) == "To-dos", "the segment's words are Notes and To-dos");
    const Box view = Coords(View().frame);
    Check(view.x1 == 16 && view.y1 == kViewY && view.W() == 448 && view.H() == kViewH,
          "the view is 448 by 404 at (16, 220): nine lines of 40, `sm` round them and 28 spare under the last (" + N(view.x1) + ", " + N(view.y1) + ", " + N(view.W()) +
              " by " + N(view.H()) + ")");
    Check(view.y1 - seg.y2 - 1 == 24, "the view stands `lg` 24 under the segment");
    const Box band = Coords(View().root);
    Check(band.H() == 9 * 40 + 28 && band.y1 == view.y1 + 8, "the band that draws the ring holds nine lines and the spare (" + N(band.H()) + ")");
    Check(view.y2 - band.y2 == 8, "the view's ring, 8 px out from the band, reaches the view's foot (" + N(view.y2 - band.y2) + ")");
    const Box btn = Coords(Button());
    Check(btn.x1 == 16 && btn.y1 == kButtonY && btn.W() == 448 && btn.H() == 64,
          "Summarize is 448 by 64 at (16, 640) (" + N(btn.x1) + ", " + N(btn.y1) + ", " + N(btn.W()) + " by " + N(btn.H()) + ")");
    Check(btn.y1 - view.y2 - 1 == 16, "the view stands `md` 16 over Summarize, as the approved draft has it (" + N(btn.y1 - view.y2 - 1) + ")");
    Check(btn.y2 + 1 <= Coords(folloup::summary::Footer()).y1, "Summarize ends where the footer begins or above");
    Check(ButtonWords() == "Summarize" && !lv_obj_has_state(Button(), LV_STATE_DISABLED), "Summarize is enabled with its one word");
    Check(Hidden(folloup::summary::Empty()) && !Hidden(View().frame), "with a summary the view shows and the empty block does not");
    Check(!widgets::ToastShowing(), "no request, no toast");
}

// The 28 px under the last whole line, drawn: white on every page, so the next page's line never shows its top there.
bool SpareBlank()
{
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(nullptr);
    const Box band = Coords(View().root);
    for (int y = band.y1 + 9 * 40; y <= band.y2; ++y) {
        for (int x = band.x1; x <= band.x2; ++x) {
            if (s_l8[y * kW + x] != 255) {
                return false;
            }
        }
    }
    return true;
}

void CheckLastPage(const std::string &name, const std::string &frame);

// The summary pages: whole pages of nine whole lines, the last line of one the first of the next, the lane inside the ring.
void TestPages()
{
    Open(kU1);
    Check(SpareBlank(), "the spare under the first page's last line is blank");
    const int pages = widgets::TextViewPages(View());
    std::printf("summary test: U1's notes run to %d pages at 26 px (nine lines, 26 characters a line)\n", pages);
    Check(pages >= 3, "a long summary pages: U1's notes run to " + N(pages) + " pages");
    Check(widgets::TextViewPage(View()) == 0, "it opens on page 1");
    Check(View().indicator.lane != nullptr && !Hidden(View().indicator.lane), "a view of more than a page shows its lane");
    const Box lane = Coords(View().indicator.lane);
    const Box frame = Coords(View().frame);
    Check(lane.x2 <= frame.x2 - 4 && lane.x1 > frame.x2 - 20, "the lane stands inside the ring's right edge (" + N(lane.x1) + " to " + N(lane.x2) + " of " + N(frame.x2) + ")");
    Read(1);
    Check(widgets::TextViewPage(View()) == 1, "DOWN while reading turns to page 2");
    Check(SpareBlank(), "and the spare under page 2's last line is blank: still nine whole lines a page");
    Check(lv_obj_has_state(View().root, LV_STATE_EDITED), "the view is open for reading");
    CheckLastPage("U1's notes", "u1_lastpage");
    Close();
    Open(kU2);
    Check(widgets::TextViewPages(View()) == 1, "a short summary is one page (" + N(widgets::TextViewPages(View())) + ")");
    Check(Hidden(View().indicator.lane), "and shows no lane");
    Open(kU9);
    std::printf("summary test: U9's notes run to %d pages and its to-dos to ", widgets::TextViewPages(View()));
    Click(Item(1));
    std::printf("%d\n", widgets::TextViewPages(View()));
    Check(widgets::TextViewPages(View()) >= 2, "the extreme to-dos page too");
    CheckLastPage("U9's to-dos", "u9_todos_lastpage");
}

// The last page of the open summary: the band scrolled to (pages - 1) whole steps, its first line at the band's top and its last line above the
// strip that covers the spare, with the spare blank. A spare left out of the band's padding leaves the last page 28 px short.
void CheckLastPage(const std::string &name, const std::string &frame)
{
    constexpr int kLine = 40, kStep = 8;  // nine whole lines a page, the last the next page's first
    Read(0);
    for (int p = widgets::TextViewPage(View()); p > 0; --p) {  // back to page 1
        uint32_t key = LV_KEY_UP;
        lv_obj_send_event(View().root, LV_EVENT_KEY, &key);
    }
    Settle();
    Close();
    const int pages = widgets::TextViewPages(View());
    const Box band = Coords(View().root);
    const int first_top = Coords(View().label).y1;
    Check(pages >= 2, name + " has pages to turn (" + N(pages) + ")");
    Check(first_top == band.y1, name + "'s first line stands at the band's top on page 1 (" + N(first_top - band.y1) + ")");
    Read(pages - 1);
    Check(widgets::TextViewPage(View()) == pages - 1, name + " turns to its last page (" + N(widgets::TextViewPage(View())) + ")");
    const int scroll = static_cast<int>(lv_obj_get_scroll_y(View().root));
    Check(scroll == (pages - 1) * kStep * kLine, name + "'s band is scrolled " + N((pages - 1) * kStep * kLine) + " px on its last page (" + N(scroll) + ")");
    const Box label = Coords(View().label);
    Check(label.y1 + (pages - 1) * kStep * kLine == first_top, name + "'s last page begins on a whole line: the label has moved whole steps (" + N(label.y1) + ")");
    const int strip_top = band.y1 + 9 * kLine;
    Check(label.y2 < strip_top, name + "'s last line ends above the strip over the spare (" + N(label.y2) + " < " + N(strip_top) + ")");
    widgets::ClearToast();  // U9 opens on a failure's toast, which covers the spare by design (DESIGN → Exceptions); the view alone is what is judged
    Settle();
    Check(SpareBlank(), name + "'s spare is blank on its last page");
    SaveFrame(frame);
    Close();
}

// The walk: the segment's two choices, the view only while it holds a summary, Summarize, the footer's five.
void TestWalk()
{
    Open(kU1);
    lv_group_t *g = lvgl_display::Group();
    Check(lv_group_get_obj_count(g) == 9, "nine stops: two choices, the view, Summarize and five tiles (" + N(static_cast<int>(lv_group_get_obj_count(g))) + ")");
    lv_obj_t *want[9] = {Item(0), Item(1), View().root, Button(), Tile(0), Tile(1), Tile(2), Tile(3), Tile(4)};
    for (uint32_t i = 0; i < lv_group_get_obj_count(g) && i < 9; ++i) {
        Check(lv_group_get_obj_by_index(g, i) == want[i], "stop " + N(static_cast<int>(i)) + " is in order");
    }
    Check(lv_group_get_focused(g) == Item(0) && !lv_obj_has_state(Item(0), LV_STATE_FOCUS_KEY), "it opens on Notes with no ring");
    // With no summary the view is no stop: DOWN from To-dos lands on Summarize.
    Open(kU3);
    g = lvgl_display::Group();
    lv_group_focus_obj(Item(1));
    lv_group_focus_next(g);
    Check(lv_group_get_focused(g) == Button(), "with no summary, DOWN from To-dos goes to Summarize and skips the view");
    lv_group_focus_next(g);
    Check(lv_group_get_focused(g) == Tile(0), "then to the footer's first tile");
    // A disabled Summarize is never reached.
    Open(kU4);
    g = lvgl_display::Group();
    lv_group_focus_obj(Item(1));
    lv_group_focus_next(g);
    Check(lv_group_get_focused(g) == Tile(0), "with Summarize disabled, DOWN from To-dos goes to the footer's first tile");
}

// Each cause's line, in its order, and Summarize disabled for the three that block it, the line its reason.
void TestEmpty()
{
    struct Row {
        Scene variant;
        const char *notes;
        const char *todos;
        bool disabled;
        const char *name;
    };
    const Row rows[] = {
        {kU3, "No summary of your notes yet", "No summary of your to-dos yet", false, "u3 empty"},
        {kU4, "Summaries need Gemini. Check its key on the FolloUp setup page.", nullptr, true, "u4 no Gemini"},
        {kU5, "No SD card", nullptr, false, "u5 no card"},
        {kU10, "Summaries need Wi-Fi. Connect to a network to get one.", nullptr, true, "u10 no Wi-Fi"},
        {kU11, "No notes to summarize yet", "No to-dos to summarize yet", true, "u11 nothing to summarize"},
    };
    for (const Row &row : rows) {
        Open(row.variant);
        Check(!Hidden(folloup::summary::Empty()) && Hidden(View().frame), std::string(row.name) + ": the empty block shows and the view does not");
        Check(EmptyWords() == row.notes, std::string(row.name) + ": the line reads \"" + row.notes + "\" (" + EmptyWords() + ")");
        Check(lv_obj_has_state(Button(), LV_STATE_DISABLED) == row.disabled, std::string(row.name) + ": Summarize " + (row.disabled ? "is" : "is not") + " disabled");
        Check(widgets::DisabledReason(Button()) == (row.disabled ? folloup::summary::EmptyWords() : nullptr),
              std::string(row.name) + ": the disabled button's reason is the view's line");
        if (row.todos != nullptr) {
            Click(Item(1));
            Check(EmptyWords() == row.todos, std::string(row.name) + ": on To-dos it reads \"" + row.todos + "\" (" + EmptyWords() + ")");
        }
        // The star over the line, the stack centred in the view, each part centred across it.
        lv_obj_t *e = folloup::summary::Empty();
        const Box star = Coords(Child(e, 0)), words = Coords(Child(e, 1)), view = Coords(e);
        Check(star.W() == 56 && star.H() == 56, std::string(row.name) + ": the star is 56 square, cut at a 64 px art box (" + N(star.W()) + " by " + N(star.H()) + ")");
        Check(words.y1 - star.y2 - 1 == 12, std::string(row.name) + ": the line stands `step-gap` 12 under the star (" + N(words.y1 - star.y2 - 1) + ")");
        const int stack_top = star.y1 - view.y1, stack_bottom = view.y2 - words.y2;
        Check(std::abs(stack_top - stack_bottom) <= 2, std::string(row.name) + ": the stack is centred in the view (" + N(stack_top) + " over, " + N(stack_bottom) + " under)");
        Check(std::abs((star.x1 + star.x2) - (view.x1 + view.x2)) <= 1, std::string(row.name) + ": the star is centred across the view");
        Check(words.W() <= 416 && words.x1 >= view.x1 + 16, std::string(row.name) + ": the line stays inside the view less `md` either side (" + N(words.W()) + ")");
        Check(words.H() % dt::kTypographyCaptionLoose.line_px == 0 && lv_obj_get_style_text_font(Child(e, 1), LV_PART_MAIN) ==ui::Font(ui::Type::kCaptionLoose),
              std::string(row.name) + ": the line is `caption-loose`, in whole 40 px lines, as the word table says (" + N(words.H()) + ")");
    }
    // The mic is slashed with no card, and the bar says Gemini is not ready with no star.
    Open(kU5);
    Check(static_cast<const lv_image_dsc_t *>(lv_image_get_src(Child(Child(folloup::summary::Footer(), 0), 0)))->header.w == 37, "no card: the mic is the slashed one");
}

// Notes and To-dos: the other kind's summary stands in the view, in place.
void TestSegment()
{
    Open(kU1);
    const std::string notes = ViewWords();
    Check(notes.rfind("You planned the team offsite", 0) == 0, "Notes' summary stands first");
    Click(Item(1));
    Check(folloup::summary::Kind() == folloup::SummaryKind::kTodos, "choosing To-dos says so");
    Check(ViewWords().rfind("Five things are open", 0) == 0 && ViewWords() != notes, "To-dos' summary stands in the view");
    Check(widgets::TextViewPage(View()) == 0, "and the view is back on its first page");
    Click(Item(0));
    Check(ViewWords() == notes, "Notes again puts Notes' back");

    // A change of language builds the screen again with the choice as it was; a new visit opens on Notes.
    Click(Item(1));
    router::Rebuild();
    Settle();
    Check(folloup::summary::Kind() == folloup::SummaryKind::kTodos && widgets::SegmentChosen(folloup::summary::Segment()) == 1 &&
              ViewWords().rfind("Five things are open", 0) == 0,
          "built again, To-dos is still chosen and its summary stands");
    Open(kU1);
    Check(folloup::summary::Kind() == folloup::SummaryKind::kNotes && ViewWords() == notes, "a new visit opens on Notes");
}

// A press starts the request: the wait toast, the busy label; the outcome replaces the wait; the next press leaves it.
void TestRequest()
{
    Open(kU1);
    int ok0, bad0;
    CueCounts(ok0, bad0);
    Ring(Button());
    Click(Button());
    Check(folloup::Summary().request.phase == folloup::SummaryPhase::kStarted, "Summarize starts the request");
    Check(ButtonWords() == "Summarizing\xE2\x80\xA6", "the button says Summarizing\xE2\x80\xA6 while busy (" + ButtonWords() + ")");
    Check(lv_obj_has_state(Button(), LV_STATE_DISABLED), "busy is disabled: Summarize is greyed while a summary is being made");
    Check(lvgl_display::Group() != nullptr && lv_group_get_focused(lvgl_display::Group()) == Item(0) && lv_obj_has_state(Item(0), LV_STATE_FOCUS_KEY) &&
              !lv_obj_has_state(Button(), LV_STATE_FOCUS_KEY),
          "the ring moves off the busy button to the segment's chosen half");
    Check(widgets::ToastShowing() && widgets::ToastNow().box != nullptr, "the wait shows as a toast");
    Check(widgets::DisabledReason(Button()) == widgets::ToastNow().words, "the wait toast's words are the busy button's linked reason");
    Check(TextOf(widgets::ToastNow().words) == "Summarizing your notes\xE2\x80\xA6", "the wait says Summarizing your notes\xE2\x80\xA6");
    int ok1, bad1;
    CueCounts(ok1, bad1);
    Check(ok1 == ok0 && bad1 == bad0, "a wait is silent");
    const uint32_t generation = folloup::Summary().request.generation;
    Click(Button());
    Check(folloup::Summary().request.generation == generation, "a second press while busy asks nothing");
    // A press or a touch does not take a wait away.
    KeyDown();
    TouchDown();
    Settle();
    Check(widgets::ToastShowing(), "a press or a touch leaves a wait where it is");
    // The toast is no stop. On Summary it stands clear of Summarize and the segment; it covers the view's last lines.
    const Box toast = Coords(widgets::ToastNow().box);
    Check(toast.y2 + 1 == kButtonY - 24 && toast.x1 == 16 && toast.W() == 448, "the toast's foot is `lg` 24 above Summarize, `md` in from the glass's sides (" + N(toast.y2 + 1) + ")");
    Check(toast.y1 >= kViewY, "it covers the view's last lines, never the segment (" + N(toast.y1) + ")");
    Check(lv_obj_get_group(widgets::ToastNow().box) == nullptr, "the toast is no stop");
    SaveFrame("u1_wait");
    // The outcome replaces the wait, and sounds as its words are drawn.
    Outcome(true);
    Check(folloup::Summary().request.phase == folloup::SummaryPhase::kSucceeded, "the request finishes");
    Check(TextOf(widgets::ToastNow().words) == "Notes summarized", "the done says Notes summarized");
    Check(ButtonWords() == "Summarize", "the button says Summarize again");
    Check(!lv_obj_has_state(Button(), LV_STATE_DISABLED) && widgets::DisabledReason(Button()) == nullptr, "the request ended: Summarize is enabled again, with no reason linked");
    Check(ViewWords().rfind("You planned the team offsite and the budget", 0) == 0, "the new summary is in the view");
    int ok2, bad2;
    CueCounts(ok2, bad2);
    Check(ok2 == ok1 + 1 && bad2 == bad1, "the done sounds `sound.success` once");
    folloup::summary::Apply(folloup::Summary(), folloup::Status());
    CueCounts(ok2, bad2);
    Check(ok2 == ok1 + 1, "the same news told again sounds nothing: once for each change of generation");
    SaveFrame("u1_done");
    // The next press leaves it, and does its own job: here a segment's choice.
    KeyDown();
    Settle();
    Check(!widgets::ToastShowing() && widgets::ToastNow().box == nullptr, "the next press takes an outcome away");
}

// The toast stands over the view's lower edge: the focused view has no ring while it does, and has it back when the toast goes (DESIGN →
// Exceptions → The toast covers what is under it). Summarize, which the toast's foot stands clear of, keeps its ring.
void TestViewUnderToast()
{
    Open(kU1);
    Ring(Button());
    Click(Button());
    Ring(View().root);
    KeyDown();  // the keys are the input acting
    Check(widgets::ToastShowing() && lv_obj_has_state(View().root, LV_STATE_FOCUS_KEY), "walked to during a wait, the view is ringed over it");
    Outcome(true);
    Check(!lv_obj_has_state(View().root, LV_STATE_FOCUS_KEY) && lv_group_get_focused(lvgl_display::Group()) == View().root,
          "the done toast covers the focused view: no ring, and the view keeps its place");
    KeyDown();
    Settle();
    Check(!widgets::ToastShowing() && lv_obj_has_state(View().root, LV_STATE_FOCUS_KEY), "the next press takes it away and rings the view again");
    Ring(Button());
    widgets::ShowToast(folloup::summary::Root(), widgets::ToastKind::kDone, "Notes summarized", kButtonY);
    Settle();
    Check(lv_obj_has_state(Button(), LV_STATE_FOCUS_KEY), "Summarize, clear of the toast, keeps its ring");
    widgets::ClearToast();
    Settle();
}

// A failure's error stays until a touch, sounds once and leaves the old summary where it was.
void TestRequestFailure()
{
    int ok2, bad2;
    CueCounts(ok2, bad2);
    // To-dos chosen and Summarize pressed, then Notes chosen again while it is busy.
    Click(Item(1));
    Click(Button());
    Check(Busy() && folloup::Summary().request.kind == folloup::SummaryKind::kTodos, "a request for the to-dos starts");
    Check(TextOf(widgets::ToastNow().words) == "Summarizing your to-dos\xE2\x80\xA6", "the wait names the to-dos");
    Click(Item(0));
    Outcome(false, folloup::SummaryKind::kTodos);
    Check(folloup::Summary().request.phase == folloup::SummaryPhase::kFailed, "it fails");
    Check(TextOf(widgets::ToastNow().words) == "Couldn\xE2\x80\x99t summarize your to-dos. Try again.", "the failure says Couldn\xE2\x80\x99t summarize your to-dos. Try again.");
    int ok3, bad3;
    CueCounts(ok3, bad3);
    Check(bad3 == bad2 + 1, "the failure sounds `sound.error` once");
    SaveFrame("u1_failed");
    TouchDown();
    Settle();
    Check(!widgets::ToastShowing(), "a touch takes an error away");
    // The old summary stays when a request fails.
    Check(ViewWords().rfind("You planned the team offsite and the budget", 0) == 0, "a failure leaves the summary as it was");
}

// A wait is disabled, and the ring comes back only to a person who has not moved it: moved on, it stays where they put it; never ringed on Summarize, it is
// never put there.
void TestBusyRing()
{
    // The ring was on Summarize when the press started: it goes to the segment's half, and when the request ends, in success or failure, it comes back.
    for (const bool succeeded : {true, false}) {
        Open(kU1);
        Ring(Button());
        Click(Button());
        Check(lv_obj_has_state(Button(), LV_STATE_DISABLED) && lv_group_get_focused(lvgl_display::Group()) == Item(0) && lv_obj_has_state(Item(0), LV_STATE_FOCUS_KEY),
              std::string("the ring waits on Notes while it is busy (") + (succeeded ? "success" : "failure") + ")");
        Check(Ends(succeeded), "the request finishes");
        Check(!lv_obj_has_state(Button(), LV_STATE_DISABLED) && lv_group_get_focused(lvgl_display::Group()) == Button() &&
                  lv_obj_has_state(Button(), LV_STATE_FOCUS_KEY) && !lv_obj_has_state(Item(0), LV_STATE_FOCUS_KEY),
              std::string("the ring returns to Summarize when the request ends (") + (succeeded ? "success" : "failure") + ")");
    }
    // A touch drops the ring: with none showing when the request ends, none is put back.
    Open(kU1);
    Ring(Button());
    Click(Button());
    TouchDown();
    Check(!lv_obj_has_state(Item(0), LV_STATE_FOCUS_KEY), "a touch drops the ring");
    Check(Ends(true), "the request finishes");
    Check(lv_group_get_focused(lvgl_display::Group()) == Item(0) && !lv_obj_has_state(Button(), LV_STATE_FOCUS_KEY), "a ring a touch dropped is not put back");
    // The person moved the ring on while it was busy: it stays where they put it.
    Open(kU1);
    Ring(Button());
    Click(Button());
    lv_group_focus_obj(Tile(0));
    lv_obj_add_state(Tile(0), LV_STATE_FOCUS_KEY);
    Check(Ends(true), "the request finishes");
    Check(!lv_obj_has_state(Button(), LV_STATE_DISABLED), "Summarize is enabled again");
    Check(lv_group_get_focused(lvgl_display::Group()) == Tile(0), "the person moved the ring to the footer: it stays there");
    // A press by touch had no ring on Summarize: the place moves off the disabled button and nothing comes back.
    Open(kU1);
    lv_group_focus_obj(Button());
    Unring(Button());
    Click(Button());
    Check(lv_obj_has_state(Button(), LV_STATE_DISABLED) && lv_group_get_focused(lvgl_display::Group()) == Item(0), "a press with no ring parks the place on the segment");
    Check(Ends(false), "it fails");
    Check(!lv_obj_has_state(Button(), LV_STATE_DISABLED) && lv_group_get_focused(lvgl_display::Group()) == Item(0),
          "the failure enables Summarize and, with no ring on it at the start, leaves the place on the segment");
    SaveFrame("u1_failed_after_busy");
}

// Busy, then a failure with Wi-Fi lost: Summarize stays disabled, the ring waits on the segment, and it is let go: when Wi-Fi comes back and Summarize is
// enabled again, no ring returns to it, since only a request's end brings the ring back.
void TestBusyThenCause()
{
    Open(kU3);
    Ring(Button());
    Click(Button());
    Check(lv_obj_has_state(Button(), LV_STATE_DISABLED) && lv_group_get_focused(lvgl_display::Group()) == Item(0) && lv_obj_has_state(Item(0), LV_STATE_FOCUS_KEY),
          "no summary yet: busy, the ring waits on Notes");
    // The network drops, as Wi-Fi's service tells it, and the request fails.
    world::wifi.connected = false;
    world::wifi.ssid = "";
    world::WifiEvent(wifi_service::State::kDisconnected);
    world::GeminiEvent();
    Settle();
    Check(!folloup::Summary().wifi, "Wi-Fi is lost");
    Check(Ends(false), "the request fails");
    Check(lv_obj_has_state(Button(), LV_STATE_DISABLED) && lv_group_get_focused(lvgl_display::Group()) == Item(0), "Summarize stays disabled for the cause, the ring on Notes");
    // The network joined again.
    world::wifi.connected = true;
    world::wifi.ssid = "Home";
    world::WifiEvent(wifi_service::State::kConnected);
    world::GeminiEvent();
    Settle();
    Check(folloup::Summary().wifi, "Wi-Fi is back");
    Check(!lv_obj_has_state(Button(), LV_STATE_DISABLED) && lv_group_get_focused(lvgl_display::Group()) == Item(0) && !lv_obj_has_state(Button(), LV_STATE_FOCUS_KEY),
          "Wi-Fi back enables Summarize and gives the ring nothing: it returns only when a request ends");
}

// With a summary showing and Wi-Fi or Gemini gone, Summarize stays enabled and a press shows the cause as an error toast in the view's own line for it
// (the person, 2026-12-06); it asks nothing of the model, and the next press takes the toast away.
void TestCauseToast()
{
    struct Row {
        Scene variant;
        const char *words;  // on Notes
        const char *todos;  // on To-dos
        const char *name;
        const char *frame;
    };
    const Row rows[] = {
        {kU12, "Summaries need Wi-Fi. Connect to a network to get one.", "Summaries need Wi-Fi. Connect to a network to get one.",
         "u12 summary showing, Wi-Fi lost", "u12_press"},
        {kU13, "Summaries need Gemini. Check its key on the FolloUp setup page.", "Summaries need Gemini. Check its key on the FolloUp setup page.",
         "u13 summary showing, Gemini lost", "u13_press"},
        {kU14, "No notes to summarize yet", "No to-dos to summarize yet", "u14 summary showing, nothing to feed it", "u14_press"},
    };
    for (const Row &row : rows) {
        Open(row.variant);
        const std::string name = row.name;
        Check(!Hidden(View().frame) && Hidden(folloup::summary::Empty()), name + ": the summary shows");
        Check(!lv_obj_has_state(Button(), LV_STATE_DISABLED) && ButtonWords() == "Summarize" && widgets::DisabledReason(Button()) == nullptr,
              name + ": Summarize stays enabled, with no reason linked");
        Check(!widgets::ToastShowing(), name + ": nothing is told until Summarize is pressed");
        int ok0, bad0;
        CueCounts(ok0, bad0);
        const uint32_t generation = folloup::Summary().request.generation;
        const folloup::SummaryPhase phase = folloup::Summary().request.phase;
        Ring(Button());
        Click(Button());
        Check(widgets::ToastShowing() && TextOf(widgets::ToastNow().words) == row.words, name + ": a press shows the view's own line for the cause as a toast (" +
                                                                                              (widgets::ToastShowing() ? TextOf(widgets::ToastNow().words) : "none") + ")");
        int ok1, bad1;
        CueCounts(ok1, bad1);
        Check(bad1 == bad0 + 1 && ok1 == ok0, name + ": it is an error, so it sounds `sound.error` once");
        Check(folloup::Summary().request.generation == generation && folloup::Summary().request.phase == phase && !Busy(), name + ": no request is made");
        Check(lv_obj_has_state(Button(), LV_STATE_FOCUS_KEY) && !lv_obj_has_state(Button(), LV_STATE_DISABLED), name + ": the ring stays on Summarize");
        const widgets::ToastParts t = widgets::ToastNow();
        std::printf("summary test: %s: the toast takes %d line(s), %d px high\n", row.name, widgets::ToastLinesFor(row.words), Coords(t.box).H());
        Check(Coords(t.box).y2 + 1 == kButtonY - 24 && Coords(t.box).H() == 32 + 32 * widgets::ToastLinesFor(row.words),
              name + ": its foot stands `lg` above Summarize and its height holds every line, never cut");
        SaveFrame(row.frame);
        Click(Item(1));
        Check(!lv_obj_has_state(Button(), LV_STATE_DISABLED), name + ": on To-dos Summarize stays enabled too");
        Click(Button());
        Check(widgets::ToastShowing() && TextOf(widgets::ToastNow().words) == row.todos, name + ": and its press says the To-dos' cause (" + TextOf(widgets::ToastNow().words) + ")");
    }
}

// A second OK on Summarize while its cause toast stands: the key-down leaves the toast where it is, the press's own job says the same news again, and nothing
// is drawn — no refresh, no blink; a finger on Summarize the same. The toast leaves when the focus moves off Summarize or a finger lands elsewhere.
void TestPressAgain()
{
    Open(kU12);
    Ring(Button());
    Click(Button());
    Settle();
    lv_obj_t *box = widgets::ToastNow().box;
    const int draws = widgets::ToastDraws(), flushes = s_flushes, bad0 = s_error;
    KeyEdge(true);  // OK goes down: the toast stands
    Settle();       // the glass has its frame between the key-down and the release
    Check(widgets::ToastShowing() && widgets::ToastNow().box == box && s_flushes == flushes, "a key-down on Summarize leaves its cause toast standing and refreshes nothing");
    KeyEdge(false);
    Click(Button());  // OK's job at the release: the same news again
    Settle();
    Check(widgets::ToastDraws() == draws && widgets::ToastNow().box == box, "the same news again builds no new box: one draw in all");
    Check(s_flushes == flushes, "and the glass refreshes none for the second OK (" + N(s_flushes - flushes) + ")");
    Check(s_error == bad0 + 1, "the second OK still sounds `sound.error`, so a press hears its outcome");
    // UP: the focus moves off Summarize in the press's own work, and the toast goes with it.
    KeyEdge(true);
    lv_group_focus_prev(lvgl_display::Group());
    Settle();
    KeyEdge(false);
    Check(!widgets::ToastShowing() && widgets::ToastNow().box == nullptr, "UP moves the focus off Summarize and takes the toast away at once");
    // A finger on Summarize leaves it standing, nothing drawn; a finger elsewhere takes it away.
    lv_group_focus_obj(Button());
    Click(Button());
    Check(widgets::ToastShowing(), "Summarize pressed again shows it");
    Settle();
    const Box at = Coords(Button());
    const int touched = widgets::ToastDraws(), bad1 = s_error;
    TouchDown((at.x1 + at.x2) / 2, (at.y1 + at.y2) / 2);
    Click(Button());
    Settle();
    Check(widgets::ToastShowing() && widgets::ToastDraws() == touched && s_error == bad1 + 1,
          "a finger on Summarize leaves its toast standing: nothing built anew, and the cause sounds again");
    TouchDown();
    Settle();
    Check(!widgets::ToastShowing(), "a finger elsewhere takes it away");
    // A button elsewhere: the toast raised by Summarize is not kept for a press on another control.
    lv_group_focus_obj(Button());
    Click(Button());
    lv_group_focus_obj(Item(0));
    Check(!widgets::ToastShowing(), "the focus on another control takes it away");
}

// The wait stays while the segment changes; a screen change takes any toast with it.
void TestToastLife()
{
    Open(kU6);
    Check(widgets::ToastShowing(), "U6 opens with its wait showing");
    Check(ButtonWords() == "Summarizing\xE2\x80\xA6", "and the button busy");
    Click(Item(1));
    Check(widgets::ToastShowing() && TextOf(widgets::ToastNow().words) == "Summarizing your notes\xE2\x80\xA6", "the wait stays when the segment changes: the request is for the notes");
    const uint32_t generation = folloup::Summary().request.generation;
    Click(Button());
    Check(folloup::Summary().request.generation == generation && Busy() && folloup::Summary().request.kind == folloup::SummaryKind::kNotes,
          "Summarize while busy does nothing on To-dos either");
    router::PopToRoot();
    Settle();
    Check(!widgets::ToastShowing() && widgets::ToastNow().box == nullptr, "the screen changing takes the toast with it");
    Quiet();  // the request ends and its outcome is shown, so the next test opens on its own news
}

// An outcome is told once: the screen built again, after Home, shows it quietly with no toast and no sound; a wait shows whenever the screen is built while it
// lasts; the outcome of a new request is told once again (FOLLOUP_UI_PORT §9).
void TestToldOnce()
{
    for (const bool done : {true, false}) {
        const std::string name = done ? "the done" : "the failure";
        int ok0 = s_success, bad0 = s_error;
        Open(done ? kU7 : kU8);
        Check(widgets::ToastShowing() && folloup::Summary().request.told, name + " shows the first time the screen is built, and the model says it was told");
        Check(s_success - ok0 == (done ? 1 : 0) && s_error - bad0 == (done ? 0 : 1), name + " sounds once");
        ok0 = s_success, bad0 = s_error;
        router::PopToRoot();
        Settle();
        router::PushRoute("summary");
        Settle();
        Check(folloup::summary::Root() != nullptr && !widgets::ToastShowing() && widgets::ToastNow().box == nullptr, name + ": the screen built again shows no toast");
        Check(s_success == ok0 && s_error == bad0, name + ": and sounds nothing");
        Check(ViewWords().rfind(done ? "You planned the team offsite and the budget" : "You planned the team offsite", 0) == 0, name + ": the screen itself shows what it holds");
    }
    // A wait shows whenever the screen is built while it lasts, and is silent.
    Open(kU6);
    router::PopToRoot();
    Settle();
    router::PushRoute("summary");
    Settle();
    Check(widgets::ToastShowing() && TextOf(widgets::ToastNow().words) == "Summarizing your notes\xE2\x80\xA6", "a wait shows again when the screen is built while it lasts");
    // Its outcome lands while Home is up: untold, it is told once when the screen is next built, and not again.
    router::PopToRoot();
    Settle();
    Check(Ends(false), "the request fails while Home is showing");
    int bad0 = s_error;
    router::PushRoute("summary");
    Settle();
    Check(widgets::ToastShowing() && s_error == bad0 + 1, "an outcome that landed while away is told once when the screen is built");
    router::PopToRoot();
    Settle();
    router::PushRoute("summary");
    Settle();
    Check(!widgets::ToastShowing() && s_error == bad0 + 1, "and not again");
    // A new request is a new generation: its outcome is told.
    Click(Button());
    Check(Busy() && Ends(true), "a new request starts and ends");
    Check(widgets::ToastShowing() && TextOf(widgets::ToastNow().words) == "Notes summarized", "the new outcome is told");
}

// The sentences the approved tables give as toasts, as the toast sets them at 26 px: how many lines each takes of the three it is drawn for. Summary's own
// (the string table's second table) and the two cause lines it shows as toasts, then every other approved toast long enough to wrap (the recording and other screens' tables, the Follow-ups,
// Notes and To-dos, Vibe check and Time tables). One that needs a fourth line is listed, never cut.
void TestWordsFit()
{
    Open(kU1);
    const char *summary[] = {"Summarizing your notes\xE2\x80\xA6",
                             "Summarizing your to-dos\xE2\x80\xA6",
                             "Notes summarized",
                             "To-dos summarized",
                             "Couldn\xE2\x80\x99t summarize your notes. Try again.",
                             "Couldn\xE2\x80\x99t summarize your to-dos. Try again.",
                             "Couldn\xE2\x80\x99t summarize: Gemini\xE2\x80\x99s at its limit. Try later.",
                             "Couldn\xE2\x80\x99t start the summary. Try again.",
                             "Summaries need Wi-Fi. Connect to a network to get one.",
                             "Summaries need Gemini. Check its key on the FolloUp setup page.",
                             "No notes to summarize yet",
                             "No to-dos to summarize yet"};
    const char *others[] = {"Recording too short to keep. Hold AI longer.",
                            "No speech heard, so it wasn\xE2\x80\x99t kept. Speak closer.",
                            "Saved, no transcript. Gemini\xE2\x80\x99s at its limit; try later.",
                            "Saved, no transcript. Open it to try again.",
                            "Couldn\xE2\x80\x99t save the recording. Check the SD card.",
                            "Couldn\xE2\x80\x99t record. Try again.",
                            "Couldn\xE2\x80\x99t delete the idea. Try again.",
                            "Couldn\xE2\x80\x99t delete the recording. Try again.",
                            "Couldn\xE2\x80\x99t delete the to-do. Try again.",
                            "Couldn\xE2\x80\x99t add it to follow-ups. Try again.",
                            "Couldn\xE2\x80\x99t remove it from follow-ups. Try again.",
                            "Couldn\xE2\x80\x99t save the time. Try again.",
                            "Couldn\xE2\x80\x99t sync the time. Try again.",
                            "Couldn\xE2\x80\x99t transcribe. Try again.",
                            "Couldn\xE2\x80\x99t transcribe: Gemini\xE2\x80\x99s at its limit. Try later.",
                            "Couldn\xE2\x80\x99t mark done. Try again.",
                            "Couldn\xE2\x80\x99t mark not done. Try again.",
                            "Couldn\xE2\x80\x99t delete: no SD card. Insert one and try again.",
                            "Couldn\xE2\x80\x99t add it: no SD card. Insert one and try again.",
                            "Couldn\xE2\x80\x99t mark done: no SD card. Insert one and try again.",
                            "No SD card, so nothing changed. Insert one and try again."};
    int fours = 0;
    for (const char *words : summary) {
        const int lines = widgets::ToastLinesFor(words);
        std::printf("summary test: toast \"%s\" takes %d line(s) of the three\n", words, lines);
        Check(lines >= 1 && lines <= widgets::kToastMaxLines, std::string("Summary's \"") + words + "\" fits the three lines (" + N(lines) + ")");
    }
    for (const char *words : others) {
        const int lines = widgets::ToastLinesFor(words);
        std::printf("summary test: toast \"%s\" takes %d line(s) of the three\n", words, lines);
        if (lines > widgets::kToastMaxLines) {
            ++fours;
            std::printf("summary test: NEEDS %d LINES: \"%s\"\n", lines, words);
        }
    }
    Check(widgets::ToastLinesFor(summary[0]) == 1 && widgets::ToastLinesFor(summary[2]) == 1, "the waits and dones are one line");
    Check(widgets::ToastLinesFor(summary[4]) <= 2 && widgets::ToastLinesFor(summary[5]) <= 2 && widgets::ToastLinesFor(summary[7]) <= 2, "the failures fit two lines");
    Check(widgets::ToastLinesFor(summary[6]) == 3, "Gemini's limit sentence takes three lines, 128 px");
    Check(fours == 0, N(fours) + " approved toast(s) outside Summary need more than three lines");
}

// Every state the drafts draw, to build/host/summary for the gate-2 sheet, in five groups: the summary read, the empty views, the request, the extremes and
// the causes, and the errors' words.
void SaveReading()
{
    Open(kU1);
    Ring(Item(0));
    SaveFrame("u1_notes");
    Unring(Item(0));
    Ring(View().root);  // the view's own ring, 4 px, reaching 16 px over Summarize
    SaveFrame("u1_view_ring");
    Unring(View().root);
    Click(Item(1));
    Ring(Item(1));
    SaveFrame("u1_todos");
    Unring(Item(1));
    Click(Item(0));
    Read(0);
    SaveFrame("u1_read1");
    Close();
    Read(1);
    SaveFrame("u1_read2");
    Close();
    Open(kU2);
    Ring(Item(0));
    SaveFrame("u2_notes");
}

void SaveEmpty()
{
    Open(kU3);
    Ring(Button());
    SaveFrame("u3_empty");
    Open(kU4);
    Ring(Item(0));
    SaveFrame("u4_nogemini");
    Open(kU5);
    Ring(Button());
    SaveFrame("u5_nocard");
}

void SaveRequest()
{
    // Busy, Summarize is disabled and never ringed: the ring waits on the segment's chosen half.
    Open(kU6);
    Ring(Item(0));
    SaveFrame("u6_wait");
    Open(kU7);
    Ring(Button());
    SaveFrame("u7_done");
    Open(kU8);
    Ring(Button());
    SaveFrame("u8_failed");
}

void SaveExtremes()
{
    Open(kU9);
    Ring(Button());
    SaveFrame("u9_extremes");
    Click(Item(1));
    SaveFrame("u9_todos");
    Read(0);
    SaveFrame("u9_read");
    Close();
    Open(kU10);
    Ring(Item(0));
    SaveFrame("u10_nowifi");
    Open(kU11);
    Ring(Item(0));
    SaveFrame("u11_nothing");
    // A summary showing, and the cause gone: Summarize stays enabled, ringed (the press's toast is TestCauseToast's frame).
    Open(kU12);
    Ring(Button());
    SaveFrame("u12_nowifi_summary");
    Open(kU13);
    Ring(Button());
    SaveFrame("u13_nogemini_summary");
    Open(kU14);
    Ring(Button());
    SaveFrame("u14_nosource_summary");
}

void SaveErrors()
{
    // The two other errors' words, over the same screen; the limit's takes three lines.
    Open(kU1);
    Ring(Button());
    Click(Button());
    Outcome(false, folloup::SummaryKind::kNotes, "RESOURCE_EXHAUSTED");  // Google's status at its limit
    Check(folloup::Summary().request.failure == folloup::SummaryFailure::kLimit, "Google's limit lands as the limit's failure");
    SaveFrame("u1_limit");
    // The service cannot start the request's task: it refuses, and the model ends the request there.
    Open(kU1);
    world::summary_request_ok = false;
    Ring(Button());
    Click(Button());
    Check(folloup::Summary().request.phase == folloup::SummaryPhase::kFailed && folloup::Summary().request.failure == folloup::SummaryFailure::kNotStarted,
          "a request the service refuses ends as never started");
    SaveFrame("u1_notstarted");
    Open(kU1);
}

void SaveStates()
{
    SaveReading();
    SaveEmpty();
    SaveRequest();
    SaveExtremes();
    SaveErrors();
}

// Home's second row opens the screen.
void TestHomeRow()
{
    folloup::sticky::Close();
    router::PopToRoot();
    Settle();
    SetWorld(kU1);
    Check(router::FindRoute("summary") != nullptr, "the route `summary` is registered");
    Click(folloup::home::Row(1));
    Check(router::Depth() == 2 && folloup::summary::Root() != nullptr, "Home's Summaries row opens Summary");
    router::PopToRoot();
    Settle();
}

// Summary opened in the boot's window, after Home is up and before kReady installs the summaries' table: the model has
// no card and no link, so the line says Summaries need Wi-Fi. The table installed, Summary on top is drawn again from
// it: a card, the link joined and Gemini ready, and no notes to summarize. Runs first: kReady runs once in a test's life.
void TestBootWindow()
{
    world::gemini_network = true;
    world::gemini_ready = true;
    router::PushRoute("summary");
    Settle();
    Check(!folloup::Summary().card && !folloup::Summary().wifi, "before kReady: no card and no link");
    Check(EmptyWords() == "Summaries need Wi-Fi. Connect to a network to get one.", "before kReady: the line says Summaries need Wi-Fi (" + EmptyWords() + ")");
    world::board_up_only = false;
    world::Boot();  // kReady: the summaries' table installed
    Settle();
    Check(lv_screen_active() == folloup::summary::Root(), "Summary is still on top");
    Check(EmptyWords() == "No notes to summarize yet", "once the table is installed, Summary on top is drawn again from it (" + EmptyWords() + ")");
    router::PopToRoot();
    Settle();
    world::gemini_network = false;
    world::gemini_ready = false;
}

// Every state in Chinese, each with no word missing a glyph, cut or opening a line with closing punctuation.
void TestChinese()
{
    language::Show(language::Language::kChinese);
    router::PopToRoot();
    Check(router::Rebuild() == ESP_OK, "Home built again in Chinese");
    Settle();
    const Scene chinese_words = {.notes = "大家同意下周五前把预算发给王芳。团队外出活动的清单需要共享，请在周一之前补充想带的东西。",
                                 .todos = "周五前发送修订后的预算（约 30 页）。"};
    const Scene scenes[] = {kU1, kU3, kU4, kU5, kU6, kU8, kU9, kU10, kU11, kU13, kU14, chinese_words};
    for (size_t i = 0; i < sizeof scenes / sizeof scenes[0]; ++i) {
        Open(scenes[i]);
        const std::string faults = glass_words::Faults();
        Check(faults.empty(), "state " + std::to_string(i) + " is whole in Chinese" + faults);
        SaveFrame("zh_" + std::to_string(i));
    }
    language::Show(language::Language::kEnglish);
    Open(kU1);
}

void RunChecks()
{
    TestBootWindow();
    TestHomeRow();
    TestLayout();
    TestPages();
    TestWalk();
    TestEmpty();
    TestSegment();
    TestRequest();
    TestRequestFailure();
    TestBusyRing();
    TestBusyThenCause();
    TestCauseToast();
    TestPressAgain();
    TestViewUnderToast();
    TestToastLife();
    TestToldOnce();
    TestWordsFit();
    SaveStates();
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
            std::printf("summary test: LVGL took no more memory\n");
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
        std::printf("summary test: ui or the router did not start\n");
        return 1;
    }
    app_hooks::OnHomeBuilt(folloup::home::Build);
    app_hooks::OnHomeEntered(folloup::home::Enter);
    // The live model installed and booted before the shell seals the hooks, as main's feature list does; each state sets its world and boots it again.
    world::Reset();
    world::board_up_only = true;  // Home up, kReady not yet run (TestBootWindow)
    world::Boot();
    app_hooks::Seal();
    if (router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)) != ESP_OK) {
        std::printf("summary test: home did not build\n");
        return 1;
    }
    static const router::Route kRoutes[] = {{"summary", router::NoParam<folloup::summary::Make>}};
    router::AddRoutes({kRoutes, 1});
    Settle();
    mkdir("build/host/summary", 0755);
    s_geo = std::fopen("build/host/summary/geometry.jsonl", "w");

    RunChecks();
    if (s_geo != nullptr) {
        std::fclose(s_geo);
    }
    std::printf("summary test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
