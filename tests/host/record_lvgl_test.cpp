// Host test of Record (components/folloup/record.cpp) on LVGL's real objects, the real fonts, the real widgets, the real router and the kit's Toast, on the computer with no
// board, drawn from the live model over the services' stand-ins (tests/host/stand_ins/world.h; FOLLOUP_UI_PORT §6, step 3b): holding OK records over any screen, the footer's mic
// in its three states (plain, the black tile while recording, slashed with no card), the "Save recording as" sheet that opens on release with Note first and no foot, what each row
// does (Note, To-do and Idea save to the card through the session, Discard throws away), each outcome's toast with its sound, the clip's cap at 10 s, every hold that does nothing
// (a sheet, a dialog, the Sticky, no card, a save or a transcription under way), a recording over Summary, over Details and over a list, the saved recording's row in its list and the
// transcription that follows — each state drawn as the glass draws it, partial and full, to build/host/record/*.pgm for the gate-2 sheets beside the approved mock
// (FOLLOUP_UI_PORT §14).
// Hands-free (FOLLOUP_UI_PORT §20): "Hey Sticky" begins a recording as a hold does, which ends after a pause in speech, after 4 s with no speech, on a press, or at the cap,
// and a press at once is told discarded; its save sheet saves the clip as a Note 5 s after its frame or the last press or touch, through the press gate and
// LVGL's own key and touch reads, never under a key, a finger or a dialog, swallowing a press made as it closes, while a held recording's sheet waits; the poller asks the listener to listen only while the phrase could be answered, drops a phrase heard as that stopped, has a hold
// release the microphone before it records, and lets a save or a transcription refuse the phrase with the error sound, as it refuses a hold. Settings' Mic
// off refuses a hold and the phrase with its toast and slashes the mic on every footer; both settings are kept.
// host-sources: @tests/host/stand_ins/live.sources
// Build and run: bash tests/host/run.sh record_lvgl

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <tuple>
#include <vector>
#include <sys/stat.h>

#include "app_hooks.h"
#include "design_tokens.h"
#include "../../components/app_shell/screen_home.h"
#include "../../components/folloup/auto_sleep.h"
#include "../../components/folloup/details.h"
#include "../../components/folloup/footer.h"
#include "../../components/folloup/hands_free.h"
#include "../../components/folloup/home.h"
#include "../../components/folloup/model.h"
#include "../../components/folloup/network_details.h"
#include "../../components/folloup/news.h"
#include "../../components/folloup/notes.h"
#include "../../components/folloup/record.h"
#include "../../components/folloup/record_rules.h"
#include "../../components/folloup/settings.h"
#include "../../components/folloup/sticky.h"
#include "../../components/folloup/summary.h"
#include "../../components/folloup/timeline_page.h"
#include "../../components/folloup/todos.h"
#include "../../components/folloup/vibe.h"
#include "../../components/folloup/time_page.h"
#include "../../components/folloup/wifi.h"
#include "language/language.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "stand_ins/glass_words.h"
#include "stand_ins/world.h"
#include "ui.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"

// The toast's info mark, internal to the widgets component: told apart from a done's task mark by its image.
extern "C" const lv_image_dsc_t widgets_mark_glyph_toast_info;

namespace dt = design_tokens;
namespace rec = folloup::record;
namespace archive = recording_archive_service;
namespace session = recording_session_service;
using archive::RecordingTag;
using folloup::RecordPhase;
using folloup::RecordTag;

// --- The stand-ins for lvgl_display's side the screens reach (world.cpp keeps the hold's handlers) ---------------------------------------

namespace {
lv_indev_t *s_keys = nullptr;
lv_indev_t *s_touch = nullptr;  // the panel, as LVGL reads it, for the taps the hands-free save sheet's checks make
lv_group_t *s_bound = nullptr;
uint32_t s_ms = 0;
void (*s_key_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
void (*s_touch_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
int s_success = 0, s_error = 0, s_start = 0, s_stop = 0;
uint32_t s_success_at = 0, s_stop_at = 0;  // LVGL's tick at the last success cue and the last stop cue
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
    s_start += cue == Cue::kRecordingStart;
    s_stop += cue == Cue::kRecordingStop;
    s_success_at = cue == Cue::kSuccess ? s_ms : s_success_at;
    s_stop_at = cue == Cue::kRecordingStop ? s_ms : s_stop_at;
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

// A press made while the glass draws a frame, as the input task makes one while a refresh holds LVGL's task: set, it runs inside the next frame's
// flush that draws no sheet — the frame that closes the hands-free save sheet — and is cleared.
void (*s_press_in_frame)() = nullptr;
// The same, inside the next frame's flush that draws a sheet: a press made while the glass draws a ring move. It runs after that flush's slow
// frame is taken (s_slow_sheet_ms), so it may set one for the frame after.
void (*s_press_in_sheet_frame)() = nullptr;
// A slow frame: set, the next flush that draws a sheet advances the clock this long, as a V2.0's partial or a full refresh holds LVGL's task while
// its drive runs, and notes when that frame ended. Cleared once used.
uint32_t s_slow_sheet_ms = 0;
uint32_t s_slow_sheet_end = 0;
// Scans after a frame: set, the next flush that draws a sheet (kSheet) or no sheet (kNoSheet) leaves world::refresh_busy true, as a V1.0's small
// change leaves its scans driving the glass after the refresh-ready, until the check clears it. Cleared once used.
enum class ScansAfter { kNone, kSheet, kNoSheet };
ScansAfter s_scans_after = ScansAfter::kNone;

void Flush(lv_display_t *display, const lv_area_t *, uint8_t *)
{
    const bool sheet = widgets::SelectSheetOpen();
    if (s_press_in_frame != nullptr && !sheet) {
        void (*press)() = s_press_in_frame;
        s_press_in_frame = nullptr;
        press();
    }
    if (s_slow_sheet_ms != 0 && sheet) {
        s_ms += s_slow_sheet_ms;
        s_slow_sheet_end = s_ms;
        s_slow_sheet_ms = 0;
    }
    if (s_press_in_sheet_frame != nullptr && sheet) {
        void (*press)() = s_press_in_sheet_frame;
        s_press_in_sheet_frame = nullptr;
        press();
    }
    if ((s_scans_after == ScansAfter::kSheet && sheet) || (s_scans_after == ScansAfter::kNoSheet && !sheet)) {
        world::refresh_busy = true;
        s_scans_after = ScansAfter::kNone;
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
std::string TextOf(lv_obj_t *label) { return lv_label_get_text(label); }
lv_group_t *G() { return lvgl_display::Group(); }

void Draw()
{
    lv_obj_invalidate(lv_screen_active());
    lv_obj_invalidate(lv_layer_top());
    lv_refr_now(nullptr);
}

// The black pixels of the glass's one-bit frame inside `b`.
int Dark(const Box &b)
{
    int dark = 0;
    for (int y = b.y1; y <= b.y2; ++y) {
        for (int x = b.x1; x <= b.x2; ++x) {
            dark += !lvgl_display::OneBitWhite(s_l8[y * kW + x], kH - 1 - y, x);
        }
    }
    return dark;
}

// --- The screens' own parts, for whichever is on top ----------------------------------------------------------------------------------

lv_obj_t *TopFooter()
{
    lv_obj_t *active = lv_screen_active();
    if (folloup::notes::Root() == active) return folloup::notes::Footer();
    if (folloup::todos::Root() == active) return folloup::todos::Footer();
    if (folloup::summary::Root() == active) return folloup::summary::Footer();
    return folloup::home::Footer();
}
lv_obj_t *MicOf(lv_obj_t *footer) { return Child(footer, 0); }
lv_obj_t *Mic() { return MicOf(TopFooter()); }
std::string MicName() { return widgets::NavFooterMicName(TopFooter()); }

const widgets::Timeline *TopTimeline()
{
    lv_obj_t *active = lv_screen_active();
    if (folloup::notes::Root() == active) return folloup::notes::TimelineParts();
    if (folloup::todos::Root() == active) return folloup::todos::TimelineParts();
    return nullptr;
}

// The boxes of one frame as one JSON line, for the gate-2 sheets' spacing overlays: a part that is hidden, or stands in a hidden one, is left out.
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

lv_obj_t *SheetBox();
lv_obj_t *Line(lv_obj_t *row);
lv_obj_t *Words(lv_obj_t *row);

void SaveBoxes(const std::string &name)
{
    if (s_geo == nullptr) {
        return;
    }
    Boxes boxes{"{\"name\":\"" + name + "\""};
    lv_obj_t *footer = TopFooter();
    boxes.Add("footer", footer);
    boxes.Add("mic", MicOf(footer));
    if (const widgets::Timeline *t = TopTimeline()) {
        boxes.Add("counter", t->counter);
        for (int i = 0; i < widgets::TimelineRows(*t); ++i) {
            lv_obj_t *row = widgets::TimelineRow(*t, i);
            if (lv_obj_is_visible(row)) {
                const std::string k = std::to_string(i);
                boxes.Add("row_g" + k, row);
                boxes.Add("line_g" + k, Line(row));
                boxes.Add("body_g" + k, Words(row));
            }
        }
    }
    // The sheet covers what stands under it, so the overlays leave that out; its own rows are the group's.
    if (widgets::SelectSheetOpen()) {
        boxes.Add("overlay", SheetBox());
        for (uint32_t i = 0; i < lv_group_get_obj_count(G()); ++i) {
            boxes.Add("row" + std::to_string(i), lv_group_get_obj_by_index(G(), i));
        }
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
    Settle();
    Draw();
    SavePgm("build/host/record/" + name + "_partial.pgm", true);
    SavePgm("build/host/record/" + name + "_full.pgm", false);
    SaveBoxes(name);
}

// --- The world each state is drawn from ----------------------------------------------------------------------------------------------

// The approved draw's day: Sunday 29 November 2026, 10:42 AM.
std::tm Today(int hour, int minute) { return world::At(2026, 11, 29, hour, minute); }

// The card under Home (the approved P1): `notes` notes and ideas, three of them follow-ups, and five to-dos, two done — all before today, so a recording saved now stands first.
// Every one is transcribed, so each summary has sources. A save adds a row, so a state that draws Home after a save starts it from eleven: Home reads twelve once it lands.
std::vector<archive::RecordingEntry> HomeCard(int notes = 12)
{
    std::vector<archive::RecordingEntry> card;
    char id[32];
    for (int i = 0; i < notes; ++i) {
        std::snprintf(id, sizeof id, "20261128-%02d0000-n%03d", 8 + i, i);
        card.push_back(world::Recording(id, i % 3 == 1 ? RecordingTag::kIdea : RecordingTag::kNote, world::At(2026, 11, 28, 8 + i, 0), 3000,
                                        "Order the compost and the cedar boards before the weekend.", i < 3));
    }
    for (int i = 0; i < 5; ++i) {
        std::snprintf(id, sizeof id, "20261127-%02d0000-t%03d", 8 + i, i);
        card.push_back(world::Recording(id, RecordingTag::kTask, world::At(2026, 11, 27, 8 + i, 0), 3000, "Call the bank about the card limit", false, i < 2));
    }
    return card;
}

// The card under Notes and To-dos (the approved N1 and D1): eleven notes and ideas over four days and nine to-dos over three, a follow-up among each pinned and the done to-dos
// checked, with the draw's placeholder words.
std::vector<archive::RecordingEntry> ListsCard()
{
    using world::At;
    using world::Recording;
    constexpr RecordingTag kNote = RecordingTag::kNote, kIdea = RecordingTag::kIdea, kTask = RecordingTag::kTask;
    return {
        // Notes: Today, Sat 28 Nov, Thu 26 Nov, Tue 24 Nov.
        Recording("20261129-093000-n001", kNote, Today(9, 30), 2000, "Ideas for the garden: raised beds by the fence"),
        Recording("20261129-084000-n002", kIdea, Today(8, 40), 4000, "A shared list for the team offsite", true),
        Recording("20261129-080200-n003", kNote, Today(8, 2), 3000, ""),
        Recording("20261128-183000-n004", kNote, At(2026, 11, 28, 18, 30), 1000, "Notes from the call with the landlord"),
        Recording("20261128-161000-n005", kIdea, At(2026, 11, 28, 16, 10), 3000, "A podcast about old maps"),
        Recording("20261128-110500-n006", kNote, At(2026, 11, 28, 11, 5), 9000, "Water the plants on the balcony", true),
        Recording("20261128-092000-n007", kIdea, At(2026, 11, 28, 9, 20), 4000, "Book the venue before the price goes up"),
        Recording("20261126-174500-n008", kNote, At(2026, 11, 26, 17, 45), 2000, "Renew the parking permit online"),
        Recording("20261126-131500-n009", kNote, At(2026, 11, 26, 13, 15), 8000, ""),
        Recording("20261124-195000-n010", kIdea, At(2026, 11, 24, 19, 50), 1000, "A reading corner by the window"),
        Recording("20261124-153000-n011", kNote, At(2026, 11, 24, 15, 30), 3000, "Send the signed lease back to Priya"),
        // To-dos: Today, Sat 28 Nov, Thu 26 Nov.
        Recording("20261129-091500-t001", kTask, Today(9, 15), 8000, "Send Maya the revised budget by Friday"),
        Recording("20261129-084000-t002", kTask, Today(8, 40), 4000, "Call the bank about the card limit", true),
        Recording("20261129-080200-t003", kTask, Today(8, 2), 10000, "Ask Sam for the design files", false, true),
        Recording("20261128-183000-t004", kTask, At(2026, 11, 28, 18, 30), 6000, ""),
        Recording("20261128-161000-t005", kTask, At(2026, 11, 28, 16, 10), 2000, "Renew the parking permit online", false, true),
        Recording("20261128-110500-t006", kTask, At(2026, 11, 28, 11, 5), 9000, "Water the plants on the balcony"),
        Recording("20261128-092000-t007", kTask, At(2026, 11, 28, 9, 20), 4000, "Book the venue before the price goes up", true),
        Recording("20261126-174500-t008", kTask, At(2026, 11, 26, 17, 45), 2000, "Pick up the dry cleaning on Thursday"),
        Recording("20261126-131500-t009", kTask, At(2026, 11, 26, 13, 15), 8000, "Send the signed lease back to Priya", false, true),
    };
}

// Summary's two summaries as the card keeps them (the approved U1's words).
constexpr const char kNotesSummary[] =
    "You planned the team offsite: a shared list for what to bring, so nobody doubles up on snacks; a fridge at the venue, and getting in the night before to "
    "set up the tables; car pools from the office at eight, because the lot by the lake fills by nine; the spare extension leads, the speaker and printed "
    "maps for the afternoon walk. Last year the walk ran long, so lunch is at one and the talks stay short. Maya needs the revised budget by Friday, with the "
    "finance team copied in before the review. Sam still has the design files, and the bank wants a call about the card limit. The parking permit runs out at "
    "the end of the month, and the dry cleaning is ready on Thursday. Ask Priya about the fridge, and book the minibus for the walk.";
constexpr const char kTodosSummary[] =
    "Five things are open and two are done. The budget for Maya is due Friday, and the finance team is copied in before the review. The bank wants a call "
    "about the card limit, and Sam still has the design files. The parking permit runs out at the end of the month, so renew it online this week. The signed "
    "lease goes back to Priya once the dry cleaning is picked up on Thursday. Done: the minibus is booked and the venue's fridge is confirmed.";
uint32_t s_summary_sequence = 0;

// The idea Vibe check shows (the approved V1's): today at 4:20 PM, 4 s, with its words.
constexpr const char kShownIdea[] = "20261129-162000-v001";
archive::RecordingEntry ShownIdea()
{
    return world::Recording(kShownIdea, RecordingTag::kIdea, Today(16, 20), 4000, "A reading corner by the window, with the old armchair and a lamp on a timer.");
}

// The card as each state has it: Home's twelve or eleven, Notes' and To-dos' lists, Vibe check's one idea, or no card.
enum class Card : uint8_t { kHome, kHomeLessOne, kLists, kOneIdea, kNone };

// Home with nothing above it, no overlay and no toast, over a world afresh: the clock at 10:42 AM, the gauge at 82 %, Wi-Fi joined, Gemini ready unless `gemini` is false, and
// `card` on the card. A save writes the clip to the card through the session, and with Gemini ready the session starts its transcription. The live model boots over it.
void Fresh(Card card, bool gemini = true)
{
    folloup::sticky::Close();
    widgets::ClearToast();
    router::PopToRoot();
    Settle();
    widgets::ClearToast();  // a sheet this closed has told its clip discarded, over the screen that took its place
    world::Reset();
    world::clock_valid = true;
    world::now = Today(10, 42);
    world::percent = 82;
    world::wifi.connected = true;
    world::wifi.ssid = "Home Studio";
    world::wifi.saved_ssid = "Home Studio";
    world::wifi.has_saved_credentials = true;
    world::wifi.ip_address = "192.168.1.42";
    world::wifi.netmask = "255.255.255.0";
    world::wifi.rssi = -45;
    world::gemini_ready = gemini;
    world::gemini_network = true;
    world::tag_writes_card = true;
    world::tag_transcribes = gemini;
    world::mounted = card != Card::kNone;
    world::listing = card == Card::kHome          ? HomeCard()
                     : card == Card::kHomeLessOne ? HomeCard(11)
                     : card == Card::kLists       ? ListsCard()
                     : card == Card::kOneIdea     ? std::vector<archive::RecordingEntry>{ShownIdea()}
                                                  : std::vector<archive::RecordingEntry>{};
    world::Boot();
    world::WifiEvent(wifi_service::State::kConnected, "192.168.1.42");
    world::GeminiEvent();
    summary_service::Event kept;
    kept.snapshot.initialized = true;
    kept.snapshot.storage_available = true;
    kept.snapshot.notes = {true, kNotesSummary, {}};
    kept.snapshot.todos = {true, kTodosSummary, {}};
    kept.sequence = ++s_summary_sequence;
    world::SummaryEvent(kept);
    Settle();
    folloup::home::Apply(folloup::Home(), folloup::Status());
    Settle();
}

// --- Helpers ---------------------------------------------------------------------------------------------------------------------------

// The microphone hears nothing the next clip: the session's check finds no speech in it.
bool s_quiet = false;

// What the session's check of the clip finds once the hold ends, as its own does: under half a second too short, a quiet clip no speech, else a clip waiting for its tag. Set
// before the release reaches it.
void Heard(uint32_t ms)
{
    world::session.duration_ms = ms;
    world::session.last_error_code = "";
    if (ms < 500) {
        world::session.phase = session::Phase::kFailed;
        world::session.last_error_code = "recording_too_short";
    } else if (s_quiet) {
        world::session.phase = session::Phase::kFailed;
        world::session.last_error_code = "recording_too_quiet";
        s_quiet = false;
    } else {
        world::session.phase = session::Phase::kAwaitingTagSelection;
    }
}

void Click(lv_obj_t *obj)
{
    lv_obj_send_event(obj, LV_EVENT_CLICKED, nullptr);
    Settle();
}

// The release after `ms` of recording: the session's check, then the hold's end as the key watcher tells it.
void Release(uint32_t ms)
{
    Heard(ms);
    rec::End();
    Settle();
}

// The hold, as the key watcher tells it: it begins, `ms` pass, it ends.
void Hold(uint32_t ms)
{
    rec::Begin();
    Settle();  // 160 ms of LVGL's passes
    s_ms += ms > 160 ? ms - 160 : 0;
    Release(ms);
}

// "Saving recording…" is whole on the glass: the save the live model waited for runs, and its outcome lands.
void Land()
{
    world::DrawFrame();
    Settle();
}

// The transcription service's end: the words ("" none) and Gemini's error, landed on LVGL's next pass.
void Transcribed(const char *words, const char *error = "")
{
    world::TranscriptionEnds(words, error);
    Settle();
}

std::string ToastWords() { return widgets::ToastNow().words != nullptr ? TextOf(widgets::ToastNow().words) : std::string("(no toast)"); }
// Whether the toast up draws the info mark (an info: a recording discarded; DESIGN → Exceptions → The toast's marks), not the task mark of a done.
bool ToastIsInfo() { return widgets::ToastNow().mark != nullptr && lv_image_get_src(widgets::ToastNow().mark) == &widgets_mark_glyph_toast_info; }
std::string OptionWords(uint32_t i) { return TextOf(Child(Child(lv_group_get_obj_by_index(G(), i), 0), 0)); }
RecordPhase Phase() { return folloup::Record().phase; }

// The sheet's box: the screen's child that stands as the sheet does, with the title and the rows.
lv_obj_t *SheetBox()
{
    lv_obj_t *screen = lv_screen_active();
    lv_obj_t *found = nullptr;
    for (uint32_t i = 0; i < lv_obj_get_child_count(screen); ++i) {
        lv_obj_t *c = Child(screen, i);
        const Box b = Coords(c);
        if (b.W() > kW && b.y1 > 300 && b.H() > 200) {  // it hangs past the glass's sides and foot, as the kit's box does
            found = c;
        }
    }
    return found;
}

// The row's tag, time and length as the record line draws them.
// A Notes row holds the record line and the words; a To-dos row the box first, the line and the words.
lv_obj_t *Line(lv_obj_t *row) { return Child(row, lv_obj_get_child_count(row) == 3 ? 1 : 0); }
lv_obj_t *Words(lv_obj_t *row) { return Child(row, lv_obj_get_child_count(row) == 3 ? 2 : 1); }
std::string TimeOf(lv_obj_t *row) { return TextOf(Child(Line(row), 1)); }
std::string DurationOf(lv_obj_t *row) { return TextOf(Child(Line(row), 3)); }
std::string TagOf(lv_obj_t *row) { return TextOf(Child(Child(Line(row), 5), 0)); }
std::string BodyOf(lv_obj_t *row) { return TextOf(Words(row)); }

// A recording held 3 s, the sheet open, and row `option` chosen.
void SaveAs(uint32_t option)
{
    Hold(3000);
    Click(lv_group_get_obj_by_index(G(), option));
}

// The sheet's Discard, as a person picks it: the clip is thrown away.
void PickDiscard()
{
    if (widgets::SelectSheetOpen() && lv_group_get_obj_count(G()) == 4) {
        Click(lv_group_get_obj_by_index(G(), 3));
    }
}

// --- The checks ----------------------------------------------------------------------------------------------------------------------

const char kCannot[] = "Can\xE2\x80\x99t record: no SD card";

// The mic in its three states: plain at rest, the white mic on the black 64 px tile while recording, slashed with no card; each tile is no stop, each says its state.
void TestMic()
{
    Fresh(Card::kHome);
    Draw();
    const Box tile = Coords(Mic());
    Check(tile.x1 == 16 && tile.y1 == 720 && tile.W() == 64 && tile.H() == 64, "the mic stands at (16, 720), 64 by 64 (" + N(tile.x1) + ", " + N(tile.y1) + ", " + N(tile.W()) + "x" + N(tile.H()) + ")");
    Check(MicName() == "Ready to record", "at rest the mic's name is Ready to record (" + MicName() + ")");
    const int plain = Dark({tile.x1 + 8, tile.y1 + 8, tile.x2 - 8, tile.y2 - 8});
    SaveFrame("r1_ready");

    rec::Begin();
    Settle();
    Draw();
    Check(Phase() == RecordPhase::kRecording, "a hold starts a recording");
    const Box on = Coords(Mic());
    Check(on.x1 == tile.x1 && on.y1 == tile.y1 && on.W() == 64 && on.H() == 64, "the tile stands where the mic stood, 64 by 64 (" + N(on.x1) + ", " + N(on.y1) + ")");
    Check(MicName() == "Recording", "while recording the mic's name is Recording (" + MicName() + ")");
    const int black = Dark({on.x1 + 8, on.y1 + 8, on.x2 - 8, on.y2 - 8});
    Check(black > 1000 && plain < 600, "recording is a black tile (" + N(black) + " black), at rest the glyph alone (" + N(plain) + ")");
    Check(lv_obj_get_group(Mic()) == nullptr, "the tile is a status: no focus stop, no ring");
    Check(!widgets::ToastShowing() && !widgets::SelectSheetOpen(), "no toast and no sheet while recording");
    SaveFrame("r2_recording");

    s_ms += 3000;
    Release(3000);
    Check(MicName() == "Ready to record", "the mic is plain again once the sheet opens (" + MicName() + ")");
    PickDiscard();

    Fresh(Card::kNone);
    Check(MicName() == kCannot, "with no card the mic's name is Can\xE2\x80\x99t record: no SD card (" + MicName() + ")");
    Draw();
    const Box off = Coords(Mic());
    Check(Dark({off.x1 + 8, off.y1 + 8, off.x2 - 8, off.y2 - 8}) < 700, "the slashed mic is no black tile");
    SaveFrame("r7_nocard");
    const int start0 = s_start;
    rec::Begin();
    Settle();
    Check(Phase() == RecordPhase::kIdle && MicName() == kCannot && s_start == start0, "with no card a hold does nothing");
}

// Hold, release, the sheet: its title, four rows with Note first and focused, no foot and no Cancel, and only a row closes it.
void TestSheet()
{
    Fresh(Card::kHome);
    const int start0 = s_start, stop0 = s_stop;
    Hold(3000);
    Check(Phase() == RecordPhase::kChoosing && widgets::SelectSheetOpen(), "the release opens the sheet");
    Check(s_start == start0 + 1 && s_stop == stop0 + 1, "the hold sounds the start cue once and the release the stop cue once");
    Check(lv_group_get_obj_count(G()) == 4, "the sheet's group is its four rows and nothing else (" + N(static_cast<int>(lv_group_get_obj_count(G()))) + ")");
    Check(OptionWords(0) == "Note" && OptionWords(1) == "To-do" && OptionWords(2) == "Idea" && OptionWords(3) == "Discard", "the rows are Note, To-do, Idea, Discard");
    Check(lv_group_get_focused(G()) == lv_group_get_obj_by_index(G(), 0), "it opens on Note");
    Check(lv_obj_has_state(lv_group_get_obj_by_index(G(), 0), LV_STATE_FOCUS_KEY),
          "a hold opens it ringed on Note, though no key reached LVGL: the next key moves");
    for (uint32_t i = 0; i < 4; ++i) {
        const Box r = Coords(lv_group_get_obj_by_index(G(), i));
        const int want = 472 + 80 * static_cast<int>(i);
        Check(r.y1 == want && r.H() == 64, "row " + N(static_cast<int>(i)) + " stands at y " + N(want) + ", 64 tall (" + N(r.y1) + ", " + N(r.H()) + ")");
    }
    lv_obj_t *box = SheetBox();
    Check(box != nullptr, "the sheet's box is on the screen");
    if (box != nullptr) {
        const Box b = Coords(box);
        Check(b.y1 == kH - 400, "the sheet's top edge stands 400 above the glass's foot, at y 400 (" + N(b.y1) + ")");
    }
    lv_obj_add_state(lv_group_get_obj_by_index(G(), 0), LV_STATE_FOCUS_KEY);
    SaveFrame("r4_sheet_note");
    lv_obj_remove_state(lv_group_get_obj_by_index(G(), 0), LV_STATE_FOCUS_KEY);
    lv_group_focus_obj(lv_group_get_obj_by_index(G(), 3));
    lv_obj_add_state(lv_group_get_obj_by_index(G(), 3), LV_STATE_FOCUS_KEY);
    SaveFrame("r4_sheet_discard");

    // Nothing but a row closes it: the hold again, a touch above the sheet, the hold's release.
    rec::Begin();
    rec::End();
    Settle();
    Check(widgets::SelectSheetOpen() && Phase() == RecordPhase::kChoosing && s_start == start0 + 1, "holding OK with the sheet open does nothing");
    lv_obj_t *screen = lv_screen_active();
    for (uint32_t i = 0; i < lv_obj_get_child_count(screen); ++i) {
        lv_obj_t *c = Child(screen, i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_CLICKABLE) && Coords(c).W() >= kW && Coords(c).H() >= kH) {
            lv_obj_send_event(c, LV_EVENT_CLICKED, nullptr);
        }
    }
    Settle();
    Check(widgets::SelectSheetOpen() && Phase() == RecordPhase::kChoosing, "a touch above the sheet does nothing");
    Click(lv_group_get_obj_by_index(G(), 3));
    Check(!widgets::SelectSheetOpen(), "a row closes it");
}

// Note with Gemini ready: the wait, the save, the transcription and the toast and sound of each. The wait is drawn over the card's twelve; the save is drawn over a card of eleven,
// which the save makes twelve.
void TestNoteRow()
{
    Fresh(Card::kHome);
    int ok0 = s_success, bad0 = s_error;
    SaveAs(0);
    Check(!widgets::SelectSheetOpen() && Phase() == RecordPhase::kSaving, "Note closes the sheet and the clip is being written");
    Check(widgets::ToastShowing() && ToastWords() == "Saving recording\xE2\x80\xA6" && s_success == ok0 && s_error == bad0, "the wait says Saving recording\xE2\x80\xA6, with no sound (" + ToastWords() + ")");
    SaveFrame("r5_saving");
    Land();
    Transcribed("Order the compost.");

    Fresh(Card::kHomeLessOne);
    ok0 = s_success;
    SaveAs(0);
    const size_t on_card = world::listing.size();
    Land();
    Check(Phase() == RecordPhase::kIdle && world::listing.size() == on_card + 1, "the write lands: the card holds the recording");
    Check(ToastWords() == "Transcribing\xE2\x80\xA6" && folloup::TranscriptionRunning(), "with Gemini the toast says Transcribing\xE2\x80\xA6 and a transcription runs (" + ToastWords() + ")");
    world::Poll();  // the lists' next listing takes the saved row
    Check(folloup::LastSavedTag() == RecordTag::kNote && folloup::Notes().list.day_count > 0 && folloup::Notes().list.days[0].items[0].kind == RecordTag::kNote &&
              std::string(folloup::Notes().list.days[0].items[0].recording_id) == folloup::LastSavedRecording(),
          "a note stands first in Notes' list once the card is listed again");
    Check(folloup::Home().notes == 12, "Home counts the saved note (" + N(folloup::Home().notes) + ")");
    SaveFrame("r6_transcribing");
    Transcribed("Order the compost and the cedar boards before the weekend.");
    Check(ToastWords() == "Transcript saved" && s_success == ok0 + 1, "Transcript saved, with the success sound (" + ToastWords() + ")");
    SaveFrame("r6_transcript_saved");
    Transcribed("Again.");
    Check(!folloup::TranscriptionRunning() && ToastWords() == "Transcript saved" && s_success == ok0 + 1, "no transcription runs once it ended: a second end is dropped");
}

// The transcription fails: the recording is kept without one, in either failure's words.
void TestTranscriptionFails()
{
    Fresh(Card::kHomeLessOne);
    int bad0 = s_error;
    SaveAs(0);
    Land();
    Transcribed("");
    Check(ToastWords() == "Saved, no transcript. Open it to try again." && s_error == bad0 + 1, "a failed transcription says Saved, no transcript. Open it to try again. (" + ToastWords() + ")");
    SaveFrame("r6_no_transcript");
    Fresh(Card::kHomeLessOne);
    SaveAs(0);
    Land();
    Transcribed("", "RESOURCE_EXHAUSTED");
    Check(ToastWords() == "Saved, no transcript. Gemini\xE2\x80\x99s at its limit; try later.", "Gemini\xE2\x80\x99s limit says so (" + ToastWords() + ")");
    Check(Coords(widgets::ToastNow().box).H() == 128, "and takes three lines, 128 px");
    SaveFrame("r6_limit");
}

// No Gemini: saved and nothing more. A failed write keeps nothing. Discard asks nothing.
void TestWriteOutcomes()
{
    Fresh(Card::kHomeLessOne, false);
    int ok0 = s_success;
    SaveAs(0);
    Land();
    Check(ToastWords() == "Recording saved" && s_success == ok0 + 1 && !folloup::TranscriptionRunning(), "with no Gemini the toast says Recording saved, with the success sound (" + ToastWords() + ")");
    SaveFrame("r8_saved");

    // The write fails: the card refuses the clip.
    Fresh(Card::kHome);
    world::save_fails_at = 1;
    const int bad0 = s_error;
    SaveAs(0);
    const size_t on_card = world::listing.size();
    Land();
    Check(ToastWords() == "Couldn\xE2\x80\x99t save the recording. Check the SD card." && s_error == bad0 + 1 && Phase() == RecordPhase::kIdle, "a failed write says Couldn\xE2\x80\x99t save the recording. Check the SD card. (" + ToastWords() + ")");
    world::Poll();
    Check(world::listing.size() == on_card && folloup::Home().notes == 12, "and nothing was kept");
    SaveFrame("r5_save_failed");

    // Discard: no confirm, nothing kept.
    Fresh(Card::kHome);
    ok0 = s_success;
    SaveAs(3);
    Check(Phase() == RecordPhase::kIdle && !widgets::DialogOpen() && ToastWords() == "Recording discarded" && s_success == ok0 + 1 && ToastIsInfo(),
          "Discard asks nothing and says Recording discarded, with the info mark and the success sound (" + ToastWords() + ")");
    Land();
    Check(world::listing.size() == on_card && ToastWords() == "Recording discarded", "Discard keeps nothing and no write follows");
    SaveFrame("r4_discarded");
}

// To-do: stored as a task, in To-dos' list; Idea: Notes' list, tagged Idea.
void TestKinds()
{
    Fresh(Card::kHome);
    const int todos0 = folloup::TotalRows(folloup::Todos().list), notes0 = folloup::TotalRows(folloup::Notes().list);
    SaveAs(1);
    Land();
    world::Poll();
    Check(folloup::LastSavedTag() == RecordTag::kTask && world::listing.back().metadata.tag == RecordingTag::kTask && folloup::TotalRows(folloup::Todos().list) == todos0 + 1 &&
              folloup::TotalRows(folloup::Notes().list) == notes0,
          "a to-do is stored as a task, in To-dos' list");
    Check(folloup::Todos().list.days[0].items[0].kind == RecordTag::kTask, "and it is listed as a to-do");
    Transcribed("Call the bank.");
    Fresh(Card::kHome);
    SaveAs(2);
    Land();
    world::Poll();
    Check(folloup::LastSavedTag() == RecordTag::kIdea && world::listing.back().metadata.tag == RecordingTag::kIdea && folloup::Notes().list.days[0].items[0].kind == RecordTag::kIdea,
          "an idea stands in Notes' list, tagged Idea");
    Transcribed("A reading corner.");
}

// Each save is the card's own recording, with an id the card gives it, never one given twice; a save the card refuses adds no row.
void TestSavedIds()
{
    Fresh(Card::kHome, false);  // no Gemini: no transcription holds a save back
    std::vector<std::string> ids;
    bool distinct = true;
    for (int i = 0; i < 3; ++i) {
        SaveAs(0);
        Land();
        const char *id = folloup::LastSavedRecording();
        distinct = distinct && id != nullptr && std::find(ids.begin(), ids.end(), id) == ids.end();
        ids.push_back(id != nullptr ? id : "");
    }
    world::Poll();
    Check(distinct && folloup::TotalRows(folloup::Notes().list) == 15, "three saves, three rows, no id given twice (" + N(folloup::TotalRows(folloup::Notes().list)) + " rows)");
    world::save_fails_at = 4;
    SaveAs(0);
    Land();
    world::Poll();
    Check(ToastWords() == "Couldn\xE2\x80\x99t save the recording. Check the SD card." && folloup::TotalRows(folloup::Notes().list) == 15, "then a save the card refuses adds no row");
    world::save_fails_at = 0;
}

// Archive pressed while a recording waits for its frame to be saved, the card's recordings not known: the press asks
// for a check of the card and leaves the one slot the save waits in alone (lvgl_display::AfterNextFrame), so the save
// still lands.
void TestArchiveWhileSaving()
{
    Fresh(Card::kHome, false);
    SaveAs(0);
    Check(Phase() == RecordPhase::kSaving && world::FrameWaiting(), "a clip waits for its frame to be saved");
    world::index_stands = false;
    const int asked = world::checks_asked;
    int count = 0;
    Check(folloup::CheckArchive(&count) == folloup::ArchiveRefusal::kUnchecked && world::checks_asked == asked + 1 &&
              world::FrameWaiting(),
          "Archive pressed meanwhile is told the card is not checked, and asks for the check");
    const size_t on_card = world::listing.size();
    Land();
    Check(Phase() == RecordPhase::kIdle && world::listing.size() == on_card + 1,
          "the save's frame ends: the recording is written");
    world::index_stands = true;
}

// A clip too short, with no speech, or the recorder that cannot start: told as errors, nothing kept, no sheet.
void TestClips()
{
    Fresh(Card::kHome);
    int bad0 = s_error;
    const int stop0 = s_stop;
    Hold(300);
    Check(Phase() == RecordPhase::kIdle && !widgets::SelectSheetOpen() && ToastWords() == "Recording too short to keep. Hold AI longer." && s_error == bad0 + 1 && s_stop == stop0,
          "a clip under half a second says Recording too short to keep. Hold AI longer. (" + ToastWords() + ")");
    SaveFrame("r9_too_short");
    Check(MicName() == "Ready to record", "and the mic is plain");
    Hold(3000);
    Check(widgets::SelectSheetOpen(), "the next clip is a good one");
    PickDiscard();

    Fresh(Card::kHome);
    bad0 = s_error;
    s_quiet = true;
    Hold(3000);
    Check(Phase() == RecordPhase::kIdle && !widgets::SelectSheetOpen() && ToastWords() == "No speech heard, so it wasn\xE2\x80\x99t kept. Speak closer." && s_error == bad0 + 1,
          "a clip with no speech says No speech heard, so it wasn\xE2\x80\x99t kept. Speak closer. (" + ToastWords() + ")");
    SaveFrame("r10_no_speech");

    // The recorder did not start at boot: the session refuses every press as the recorder unavailable.
    Fresh(Card::kHome);
    world::press_down_ok = false;
    world::session.blocked_reason = session::BlockedReason::kRecorderUnavailable;
    bad0 = s_error;
    const int start0 = s_start;
    rec::Begin();
    Settle();
    Check(Phase() == RecordPhase::kIdle && ToastWords() == "Couldn\xE2\x80\x99t record. Try again." && s_error == bad0 + 1 && s_start == start0 && MicName() == "Ready to record",
          "a recorder that cannot start says Couldn\xE2\x80\x99t record. Try again., no tile, no start cue (" + ToastWords() + ")");
    SaveFrame("r11_cannot");
    world::press_down_ok = true;  // the recorder is back
    world::session.blocked_reason = session::BlockedReason::kNone;
    rec::Begin();
    Settle();
    Check(Phase() == RecordPhase::kRecording && !widgets::ToastShowing(), "the next hold starts, and the toast has gone");
    Release(3000);
    PickDiscard();

    // A recorder that arms but whose start fails after the arm: the same words, nothing recorded.
    world::long_press_ok = false;
    bad0 = s_error;
    rec::Begin();
    Settle();
    Check(Phase() == RecordPhase::kIdle && ToastWords() == "Couldn\xE2\x80\x99t record. Try again." && s_error == bad0 + 1, "a start that fails after the arm says Couldn\xE2\x80\x99t record. Try again.");
    world::long_press_ok = true;
}

// A clip stops at 10 s, as the release does; the release that follows is nothing.
void TestCap()
{
    Fresh(Card::kHome);
    rec::Begin();
    Settle();
    s_ms += 9000;
    Settle();
    Check(Phase() == RecordPhase::kRecording, "at 9 s the clip still runs");
    Heard(10000);  // the clip the cap ends is 10 s long
    s_ms += 1000;
    Settle();
    Check(Phase() == RecordPhase::kChoosing && widgets::SelectSheetOpen() && MicName() == "Ready to record", "at 10 s the clip ends as a release does: the sheet opens, the mic is plain");
    Check(folloup::Record().seconds == 10, "its length is 10 s (" + N(folloup::Record().seconds) + ")");
    const int stop0 = s_stop;
    rec::End();
    Settle();
    Check(Phase() == RecordPhase::kChoosing && s_stop == stop0 && lv_group_get_obj_count(G()) == 4, "the release after the cap is ignored");
    PickDiscard();
    Fresh(Card::kHome);
    Hold(4200);
    Check(folloup::Record().seconds == 5, "a hold of 4.2 s is kept as 5 s (" + N(folloup::Record().seconds) + ")");
    PickDiscard();
}

// --- Hands-free recording and Settings' Mic (FOLLOUP_UI_PORT §20) ----------------------------------------------------------------------

// The live voice as the board's would be, with no NVS and no listener: the microphone's swing about its mean is `s_swing`, and what was stored is
// counted. The swings, in raw samples: a quiet room, a voice, the phrase's own loud tail.
constexpr uint16_t kQuiet = 100, kVoice = 2000, kPhrase = 3000;
uint16_t s_swing = 0;
int s_stored = 0;
folloup::VoiceData s_kept = {true, true};
bool s_heard = false;   // the listener heard the phrase, taken once
int s_asked = 0;        // the listener asked to start or stop
bool s_wanted = false;  // what it was last asked
int s_start_at_release = -1;  // the start cues counted when a hold last released the microphone: before its recording starts
const folloup::LiveVoice kFakeVoice = {
    [](folloup::VoiceData *voice) { *voice = s_kept; },
    [](folloup::VoiceSetting which, bool on) {
        (which == folloup::VoiceSetting::kMic ? s_kept.mic : s_kept.wake_word) = on;
        ++s_stored;
        return true;
    },
    [](bool want) {
        ++s_asked;
        s_wanted = want;
        return want;
    },
    [] {
        const bool heard = s_heard;
        s_heard = false;
        if (heard) {
            s_wanted = false;  // as the listener does: hearing it, it stops itself
        }
        return heard;
    },
    [] { return s_swing; },
    [] {
        if (s_wanted) {  // a listener already off is not asked again
            ++s_asked;
            s_wanted = false;
        }
        s_start_at_release = s_start;
    },
};

// `ms` of LVGL's passes, 20 ms apart, the microphone's swing at `swing` throughout.
void Hear(uint16_t swing, uint32_t ms)
{
    s_swing = swing;
    for (uint32_t t = 0; t < ms; t += 20) {
        s_ms += 20;
        lv_timer_handler();
    }
}

// "Hey Sticky" heard: the recording begins with the phrase's own swing still on the microphone for the first 400 ms.
void WakeAndRecord()
{
    rec::BeginHandsFree();
    Hear(kPhrase,400);
}

void TestHandsFree()
{
    Fresh(Card::kHome);
    folloup::SetLiveVoice(&kFakeVoice);
    const int start0 = s_start, stop0 = s_stop;

    // Speech, then a quiet 1.5 s: the clip ends as a release does, and the sheet asks.
    WakeAndRecord();
    Check(Phase() == RecordPhase::kRecording && rec::HandsFree() && s_start == start0 + 1 && MicName() == "Recording",
          "the phrase starts a recording as a hold does: the start cue, the black tile");
    Hear(kQuiet,200);
    Hear(kVoice,2000);
    Check(Phase() == RecordPhase::kRecording, "it records while speech goes on");
    Heard(3000);
    Hear(kQuiet,1400);
    Check(Phase() == RecordPhase::kRecording, "a quiet under 1.5 s goes on");
    Hear(kQuiet,200);
    Check(Phase() == RecordPhase::kChoosing && widgets::SelectSheetOpen() && s_stop == stop0 + 1 && !rec::HandsFree(),
          "a quiet of 1.5 s after speech ends it: the stop cue, and the sheet asks");
    SaveFrame("r30_hands_free_sheet");
    PickDiscard();
    folloup::SetLiveVoice(nullptr);
}

// No speech after the phrase: the 4 s lead-in ends it, and the session's check says no speech, as for a hold.
void TestHandsFreeNoSpeech()
{
    Fresh(Card::kHome);
    folloup::SetLiveVoice(&kFakeVoice);
    const int bad0 = s_error;
    s_quiet = true;
    Heard(4000);
    WakeAndRecord();
    Hear(kQuiet,3400);
    Check(Phase() == RecordPhase::kRecording, "at 3.8 s with no speech it still waits");
    Hear(kQuiet,300);
    Check(Phase() == RecordPhase::kIdle && ToastWords() == "No speech heard, so it wasn\xE2\x80\x99t kept. Speak closer." && s_error == bad0 + 1,
          "4 s with no speech ends it: No speech heard (" + ToastWords() + ")");
    folloup::SetLiveVoice(nullptr);
}

// A clip thrown away as it ends: the stop cue first, and the news' success cue only once `sound.recording-stop` has
// played — its 235 ms (70, a rest of 45, 120) and the 15 ms margin (news.h) on LVGL's ticks, read every 20 ms — and
// once (FEEDBACK §10). `ok0` is the success cues before the clip ended, less than a stop sound ago.
void CheckSuccessAfterStop(int ok0, const std::string &who)
{
    constexpr uint32_t kStopSoundMs = 235, kMarginMs = 15, kReadMs = 20;
    constexpr uint32_t kEarliest = kStopSoundMs + kMarginMs;
    Check(s_success == ok0, who + ": no success cue over the stop sound");
    Hear(kQuiet, 400);
    const uint32_t after = s_success_at - s_stop_at;
    Check(s_success == ok0 + 1 && after >= kEarliest && after < kEarliest + kReadMs,
          who + ": the success cue once the stop sound has played (" + N(static_cast<int>(after)) + " ms after)");
    Hear(kQuiet, 1000);
    Check(s_success == ok0 + 1, who + ": and no second one");
}

// A press ends it at the next reading, and the hold that press began starts nothing; a press at once is told discarded.
void TestHandsFreePress()
{
    Fresh(Card::kHome);
    folloup::SetLiveVoice(&kFakeVoice);
    const int start0 = s_start;
    WakeAndRecord();
    Hear(kVoice,1000);
    Check(rec::StopOnPress(), "a press during a hands-free recording is swallowed");
    rec::Begin();  // OK's hold, which the press would have begun
    Check(s_start == start0 + 1 && Phase() == RecordPhase::kRecording, "the hold begins no second recording");
    Heard(1400);
    Hear(kVoice,100);
    Check(Phase() == RecordPhase::kChoosing && widgets::SelectSheetOpen(), "the press ends it, and the sheet asks");
    rec::End();  // OK's release
    Settle();
    Check(Phase() == RecordPhase::kChoosing && lv_group_get_obj_count(G()) == 4, "the release after is nothing");
    Check(!rec::StopOnPress(), "with no hands-free recording a press is a press");
    PickDiscard();

    // A press at once: too short to keep, and nobody held anything, so it is told discarded, not "Hold AI longer".
    Fresh(Card::kHome);
    folloup::SetLiveVoice(&kFakeVoice);
    const int stop0 = s_stop, bad0 = s_error, ok0 = s_success;
    rec::BeginHandsFree();
    Hear(kPhrase,100);
    rec::StopOnPress();
    Heard(200);
    Hear(kPhrase,100);
    Check(Phase() == RecordPhase::kIdle && ToastWords() == "Recording discarded" && ToastIsInfo() && s_stop == stop0 + 1 && s_error == bad0,
          "a press at once says Recording discarded, an info with the stop cue (" + ToastWords() + ")");
    SaveFrame("r31_hands_free_discarded");
    CheckSuccessAfterStop(ok0, "a press at once");
    folloup::SetLiveVoice(nullptr);
}

// Speech that never pauses: the 10 s cap ends it as it ends a hold, and nothing listens on after.
void TestHandsFreeCap()
{
    Fresh(Card::kHome);
    folloup::SetLiveVoice(&kFakeVoice);
    WakeAndRecord();
    Hear(kQuiet,100);
    Hear(kVoice,9400);
    Check(Phase() == RecordPhase::kRecording, "at 9.9 s speech still records");
    Heard(10000);
    Hear(kVoice,200);
    Check(Phase() == RecordPhase::kChoosing && !rec::HandsFree() && folloup::Record().seconds == 10, "at 10 s the cap ends it, and the sheet asks");
    Hear(kQuiet,3000);
    Check(Phase() == RecordPhase::kChoosing && widgets::SelectSheetOpen(), "a quiet after the cap ends nothing more");
    PickDiscard();
    folloup::SetLiveVoice(nullptr);
}

// --- The hands-free save sheet's clock (FOLLOUP_UI_PORT §20; DESIGN → Exceptions → The hands-free save sheet saves as Note) ---------------------------

constexpr uint32_t kSaveDwell = dt::kMotionSaveDwellDelayMs;

// The keypad and the panel as LVGL reads them, each read through the router's hook as the shell feeds it.
uint32_t s_key = 0;
bool s_key_down = false;
lv_point_t s_point = {0, 0};
bool s_finger = false;

void ReadKey(lv_indev_t *indev, lv_indev_data_t *data)
{
    data->key = s_key;
    data->state = s_key_down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    if (s_key_hook != nullptr) {
        s_key_hook(indev, data);
    }
}

void ReadTouch(lv_indev_t *indev, lv_indev_data_t *data)
{
    data->point = s_point;
    data->state = s_finger ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    if (s_touch_hook != nullptr) {
        s_touch_hook(indev, data);
    }
}

// `ms` of LVGL's passes, 20 ms apart, with nothing else changing.
void Wait(uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 20) {
        s_ms += 20;
        lv_timer_handler();
    }
}

// One read of the keypad or the panel, then LVGL's timers.
void KeyRead(uint32_t key, bool down)
{
    s_key = key;
    s_key_down = down;
    s_ms += 10;
    lv_indev_read(s_keys);
    lv_timer_handler();
}
void FingerRead(lv_point_t at, bool down)
{
    s_point = at;
    s_finger = down;
    s_ms += 10;
    lv_indev_read(s_touch);
    lv_timer_handler();
}

lvgl_display::Press PressOf(uint32_t key)
{
    return key == LV_KEY_PREV ? lvgl_display::Press::kUp : key == LV_KEY_NEXT ? lvgl_display::Press::kDown : lvgl_display::Press::kOk;
}

// A press as the board makes it: the input task tells the press gate (auto-sleep's, which asks Record) as the key goes down, and the key is down
// for InputDown until it comes up; LVGL is given it unless the gate swallowed it — UP and DOWN as they go down, OK only at its release, as the
// keypad's read gives it. True when the gate swallowed it.
bool PressKey(uint32_t key, uint32_t held_ms = 0)
{
    world::input_down = true;
    const bool swallowed = folloup::auto_sleep::OnPress(PressOf(key));
    if (!swallowed && key != LV_KEY_ENTER) {
        KeyRead(key, true);
    }
    Wait(held_ms);
    world::input_down = false;
    if (!swallowed) {
        if (key == LV_KEY_ENTER) {
            KeyRead(key, true);
        }
        KeyRead(key, false);
    }
    return swallowed;
}

// A touch at `at`, made as PressKey makes a key's: the gate as the finger lands, then LVGL's reads of the contact and the lift.
bool TouchAt(lv_point_t at, uint32_t held_ms = 0)
{
    world::input_down = true;
    const bool swallowed = folloup::auto_sleep::OnPress(lvgl_display::Press::kTouch);
    if (!swallowed) {
        FingerRead(at, true);
    }
    Wait(held_ms);
    world::input_down = false;
    if (!swallowed) {
        FingerRead(at, false);
    }
    return swallowed;
}

// OK held past the hold, as the board makes it: the gate at its press, the hold's start at 1 s, which records nothing over a sheet, and its end
// at the release, `ms` after the press. LVGL is given no key: a hold presses nothing.
void HoldOk(uint32_t ms)
{
    world::input_down = true;
    (void)folloup::auto_sleep::OnPress(lvgl_display::Press::kOk);
    Wait(1000);
    rec::Begin();
    Wait(ms - 1000);
    world::input_down = false;
    rec::End();
    lv_timer_handler();
}

// "Hey Sticky", a sentence and its pause: the hands-free recording ends and its sheet opens, ringed on Note. The passes stop as it opens.
void HandsFreeSheet(bool gemini = true)
{
    Fresh(Card::kHome, gemini);
    folloup::SetLiveVoice(&kFakeVoice);
    WakeAndRecord();
    Hear(kQuiet, 200);
    Hear(kVoice, 1000);
    Heard(2600);
    for (int i = 0; i < 200 && Phase() == RecordPhase::kRecording; ++i) {
        Hear(kQuiet, 20);
    }
}

bool SheetWaits() { return Phase() == RecordPhase::kChoosing && widgets::SelectSheetOpen(); }
bool SavedAsNote() { return !widgets::SelectSheetOpen() && Phase() == RecordPhase::kSaving && folloup::Record().tag == RecordTag::kNote; }
int RingedRow() { return static_cast<int>(lv_obj_get_index(lv_group_get_focused(G()))); }

// 5 s with no press: the sheet closes itself and saves the clip as a Note, told as a picked Note is, and transcribed like any Note.
void TestSaveDwellSavesNote()
{
    for (const bool gemini : {true, false}) {
        const std::string who = gemini ? "with Gemini ready, " : "with no Gemini, ";
        HandsFreeSheet(gemini);
        const int ok0 = s_success, bad0 = s_error, stop0 = s_stop, start0 = s_start;
        Check(SheetWaits() && OptionWords(0) == "Note" && RingedRow() == 0, who + "the hands-free sheet opens ringed on Note");
        Wait(kSaveDwell - 200);
        Check(SheetWaits(), who + "4.8 s after the sheet's frame it still waits");
        Wait(300);
        Check(SavedAsNote(), who + "5 s with no press or touch: the sheet closes itself and the clip is saved as a Note");
        Check(ToastWords() == "Saving recording\xE2\x80\xA6" && s_success == ok0 && s_error == bad0 && s_stop == stop0 && s_start == start0,
              who + "it tells a picked Note's wait, Saving recording\xE2\x80\xA6, and sounds nothing as it closes (" + ToastWords() + ")");
        Land();
        Check(folloup::LastSavedTag() == RecordTag::kNote, who + "the card keeps it as a Note");
        if (gemini) {
            Check(folloup::TranscriptionRunning() && ToastWords() == "Transcribing\xE2\x80\xA6", who + "it is transcribed like any Note (" + ToastWords() + ")");
            Transcribed("Order the compost.");
            Check(ToastWords() == "Transcript saved" && s_success == ok0 + 1, who + "Transcript saved, with the success sound (" + ToastWords() + ")");
        } else {
            Check(Phase() == RecordPhase::kIdle && ToastWords() == "Recording saved" && s_success == ok0 + 1 && !folloup::TranscriptionRunning(),
                  who + "Recording saved, with the success sound (" + ToastWords() + ")");
        }
        folloup::SetLiveVoice(nullptr);
    }
}

// Every press or touch starts the full 5 s again and does its own job: DOWN and UP move the ring, a touch above the sheet is eaten, a hold of OK
// records nothing; each counts from its release.
void TestSaveDwellRestarts()
{
    HandsFreeSheet();
    Wait(4000);
    Check(!PressKey(LV_KEY_NEXT) && SheetWaits() && RingedRow() == 1, "DOWN at 4 s is let through: the ring moves to To-do");
    Wait(kSaveDwell - 300);
    Check(SheetWaits(), "4.7 s after DOWN it still waits: the press started the 5 s again");
    Check(!PressKey(LV_KEY_PREV) && RingedRow() == 0, "UP moves the ring back to Note");
    Wait(kSaveDwell - 300);
    Check(SheetWaits(), "4.7 s after UP it still waits");
    Check(!TouchAt({240, 200}) && SheetWaits(), "a touch above the sheet is let through and eaten by it");
    Wait(kSaveDwell - 300);
    Check(SheetWaits(), "4.7 s after the touch it still waits");
    const int start0 = s_start;
    HoldOk(1500);
    Check(SheetWaits() && s_start == start0 && !rec::HandsFree(), "a hold of OK over the sheet records nothing");
    Wait(kSaveDwell - 300);
    Check(SheetWaits(), "4.7 s after the hold's release it still waits");
    Wait(400);
    Check(SavedAsNote(), "5 s after the last press it saves as Note");
    Land();
    Transcribed("Order the compost.");
    folloup::SetLiveVoice(nullptr);
}

// The clock saves Note whatever row has the ring: To-do, and Discard too — it never discards.
void TestSaveDwellRingElsewhere()
{
    for (const int row : {1, 3}) {
        const std::string on = row == 1 ? "To-do" : "Discard";
        HandsFreeSheet();
        Wait(1000);
        for (int i = 0; i < row; ++i) {
            (void)PressKey(LV_KEY_NEXT);
        }
        Check(SheetWaits() && RingedRow() == row, "the ring moved to " + on);
        Wait(kSaveDwell + 200);
        Check(SavedAsNote(), "with the ring on " + on + " the 5 s still save a Note");
        Land();
        Check(folloup::LastSavedTag() == RecordTag::kNote && ToastWords() == "Transcribing\xE2\x80\xA6", "the card keeps it as a Note, transcribed (" + ToastWords() + ")");
        Transcribed("Order the compost.");
        folloup::SetLiveVoice(nullptr);
    }
}

// A recording made by holding OK keeps its sheet with no clock: it waits for a row.
void TestHeldSheetWaits()
{
    Fresh(Card::kHome);
    Hold(3000);
    Check(SheetWaits() && RingedRow() == 0, "a held recording's sheet opens ringed on Note");
    Wait(30000);
    Check(SheetWaits(), "30 s later it still waits for a row");
    PickDiscard();
}

// No save while a key or a finger is down: the clock stands still under it, and the 5 s start at the release or the lift.
void TestSaveDwellNotUnderKeyOrFinger()
{
    HandsFreeSheet();
    Wait(1000);
    const lv_point_t title = {240, 430};  // the sheet's title, which presses nothing
    world::input_down = true;
    Check(!folloup::auto_sleep::OnPress(lvgl_display::Press::kTouch), "a finger lands on the sheet's title");
    FingerRead(title, true);
    Wait(8000);
    Check(SheetWaits(), "a finger down 8 s: nothing is saved under it");
    world::input_down = false;
    FingerRead(title, false);
    Wait(kSaveDwell - 300);
    Check(SheetWaits(), "4.7 s after the lift it still waits");
    Wait(400);
    Check(SavedAsNote(), "5 s after the lift it saves as Note");
    Land();
    Transcribed("Order the compost.");

    HandsFreeSheet();
    Wait(1000);
    world::input_down = true;
    (void)folloup::auto_sleep::OnPress(lvgl_display::Press::kOk);
    Wait(1000);
    rec::Begin();
    Wait(7000);
    Check(SheetWaits(), "OK held 8 s: nothing is saved under it, and its hold records nothing");
    world::input_down = false;
    rec::End();
    Wait(kSaveDwell - 300);
    Check(SheetWaits(), "4.7 s after OK's release it still waits");
    Wait(400);
    Check(SavedAsNote(), "5 s after OK's release it saves as Note");
    Land();
    Transcribed("Order the compost.");
    folloup::SetLiveVoice(nullptr);
}

// No save under a dialog over the sheet: the clock stands still while it stands, and the 5 s start again once it closes.
void TestSaveDwellUnderDialog()
{
    HandsFreeSheet();
    Wait(1000);
    widgets::OpenDialog({"Delete", "Sure?", "Delete", "Cancel", true, [](bool, void *) {}, nullptr});
    Settle();
    Wait(8000);
    Check(SheetWaits() && router::OverlayCount() == 2, "a dialog over the sheet: 8 s later nothing is saved under it");
    widgets::CloseDialog();
    Settle();
    Wait(kSaveDwell - 400);
    Check(SheetWaits(), "4.6 s after the dialog closed the sheet still waits");
    Wait(400);
    Check(SavedAsNote(), "5 s after the dialog closed it saves as Note");
    Land();
    Transcribed("Order the compost.");
    folloup::SetLiveVoice(nullptr);
}

// A press that arrives as the sheet closes itself, before the closed sheet is on the glass, ticks and is ignored: a finger reaching for Discard
// lands on the footer's Settings tile under it and opens nothing. Once the closed sheet is on the glass a press is a press again.
bool s_late_swallowed = false;
void TestSaveDwellLatePress()
{
    HandsFreeSheet();
    lv_obj_t *home = lv_screen_active();
    const Box tile = Coords(widgets::NavFooterTile(folloup::home::Footer(), 0));
    const lv_point_t at = {(tile.x1 + tile.x2) / 2, (tile.y1 + tile.y2) / 2};
    s_late_swallowed = false;
    s_press_in_frame = [] {
        world::input_down = true;
        s_late_swallowed = folloup::auto_sleep::OnPress(lvgl_display::Press::kTouch);
        world::input_down = false;
    };
    Wait(kSaveDwell + 200);
    Check(s_press_in_frame == nullptr && SavedAsNote(), "a touch is made while the closed sheet's frame is drawn");
    Check(s_late_swallowed, "a touch while the sheet closes itself is swallowed");
    if (!s_late_swallowed) {  // what LVGL would be given
        FingerRead(at, true);
        FingerRead(at, false);
        Settle();
    }
    Check(lv_screen_active() == home && Phase() == RecordPhase::kSaving && ToastWords() == "Saving recording\xE2\x80\xA6",
          "nothing under the sheet is pressed: Home stays, and the save goes on");
    Check(!folloup::auto_sleep::OnPress(lvgl_display::Press::kUp) && !rec::SheetPress(), "once the closed sheet is on the glass, a press is a press again");
    s_press_in_frame = nullptr;
    Land();
    Transcribed("Order the compost.");
    folloup::SetLiveVoice(nullptr);
}

// LVGL's passes until the clock reads `at`.
void WaitTill(uint32_t at)
{
    if (at > s_ms) {
        Wait(at - s_ms);
    }
}

// A press through the gate with no key or finger left down after it, LVGL given nothing; true when the gate swallowed it.
bool GatePress(lvgl_display::Press press)
{
    world::input_down = true;
    const bool swallowed = folloup::auto_sleep::OnPress(press);
    world::input_down = false;
    return swallowed;
}

// A slow frame: the sheet's frame holds LVGL's task 1.5 s while the glass draws it, and the 5 s count from that frame's end, not from the
// sheet's opening.
void TestSaveDwellSlowFrame()
{
    s_slow_sheet_end = 0;
    s_slow_sheet_ms = 1500;
    HandsFreeSheet();
    for (int i = 0; i < 10 && s_slow_sheet_end == 0; ++i) {
        Wait(20);
    }
    Check(s_slow_sheet_end != 0 && SheetWaits(), "the sheet's frame takes 1.5 s to reach the glass");
    WaitTill(s_slow_sheet_end + kSaveDwell - 200);
    Check(SheetWaits(), "4.8 s after the slow frame ended it still waits: the 5 s count from the frame's end");
    WaitTill(s_slow_sheet_end + kSaveDwell + 300);
    Check(SavedAsNote(), "5 s after the frame's end it saves as Note");
    Land();
    Transcribed("Order the compost.");
    folloup::SetLiveVoice(nullptr);
}

// A V1.0's scans: the sheet's frame leaves its scans driving the glass after its refresh-ready, and the 5 s do not start while they run. The
// closed sheet's frame does too, and every press is swallowed until its scans are done.
void TestSaveDwellScans()
{
    s_scans_after = ScansAfter::kSheet;
    HandsFreeSheet();
    Wait(200);
    Check(world::refresh_busy && SheetWaits(), "the sheet's frame leaves its scans driving the glass");
    Wait(6000);
    Check(SheetWaits(), "6 s of scans after the sheet's refresh-ready: the 5 s have not started");
    world::refresh_busy = false;
    Wait(kSaveDwell - 300);
    Check(SheetWaits(), "4.7 s after the scans are done it still waits");
    s_scans_after = ScansAfter::kNoSheet;
    Wait(500);
    Check(SavedAsNote() && world::refresh_busy, "5 s after the scans it saves as Note, and the closed sheet's frame leaves its scans driving the glass");
    Check(GatePress(lvgl_display::Press::kTouch), "a touch while the closed sheet's scans run is swallowed");
    Wait(1000);
    Check(GatePress(lvgl_display::Press::kUp), "1 s later, the scans still running, UP is swallowed too");
    world::refresh_busy = false;
    Wait(200);
    Check(!GatePress(lvgl_display::Press::kUp) && !rec::SheetPress(), "once the scans are done, a press is a press again");
    Land();
    Transcribed("Order the compost.");
    folloup::SetLiveVoice(nullptr);
}

// A hands-free recording a press or a touch ended reaches the sheet with the clock too.
void TestSaveDwellPressEnded()
{
    Fresh(Card::kHome);
    folloup::SetLiveVoice(&kFakeVoice);
    WakeAndRecord();
    Hear(kVoice, 1000);
    Check(TouchAt({240, 200}), "a touch during the hands-free recording is swallowed, and ends it");
    Heard(1400);
    Hear(kVoice, 100);
    Check(SheetWaits() && !rec::HandsFree(), "the touch ended it, and the sheet asks");
    Wait(kSaveDwell - 300);
    Check(SheetWaits(), "4.7 s later it still waits");
    Wait(400);
    Check(SavedAsNote(), "5 s after the sheet's frame the clip a touch ended saves as Note");
    Land();
    Transcribed("Order the compost.");
    folloup::SetLiveVoice(nullptr);
}

// A press that draws nothing owes no frame: a touch above the sheet once the ring is gone draws nothing, an unrelated frame comes 3 s after it,
// and the sheet still saves 5 s after the touch.
void TestSaveDwellOwedFrame()
{
    HandsFreeSheet();
    Wait(1000);
    Check(!TouchAt({240, 200}) && SheetWaits(), "a first touch above the sheet takes the ring away");
    Wait(1000);
    const uint32_t touched = s_ms;
    Check(!TouchAt({240, 200}) && SheetWaits(), "a second touch above the sheet draws nothing");
    WaitTill(touched + 3000);
    lv_obj_invalidate(lv_screen_active());
    Wait(20);
    Check(SheetWaits(), "a frame nobody's press drew comes 3 s after the touch");
    WaitTill(touched + kSaveDwell - 200);
    Check(SheetWaits(), "4.8 s after the touch it still waits");
    WaitTill(touched + kSaveDwell + 300);
    Check(SavedAsNote(), "5 s after the touch it saves as Note: the unrelated frame started nothing");
    Land();
    Transcribed("Order the compost.");
    folloup::SetLiveVoice(nullptr);
}

// A press's own frame: DOWN's ring move leaves its scans driving the glass, and the 5 s do not start while they run — they count from the end
// of the frame the press drew, not from the press.
void TestSaveDwellPressFrame()
{
    HandsFreeSheet();
    Wait(1000);
    s_scans_after = ScansAfter::kSheet;
    Check(!PressKey(LV_KEY_NEXT) && RingedRow() == 1 && world::refresh_busy, "DOWN's ring move leaves its scans driving the glass");
    Wait(6000);
    Check(SheetWaits(), "6 s of DOWN's scans: the 5 s have not started");
    world::refresh_busy = false;
    Wait(kSaveDwell - 300);
    Check(SheetWaits(), "4.7 s after DOWN's scans are done it still waits");
    Wait(400);
    Check(SavedAsNote(), "5 s after the end of DOWN's frame it saves as Note");
    Land();
    Transcribed("Order the compost.");
    folloup::SetLiveVoice(nullptr);
}

// A press made while the glass draws another frame: UP goes down while DOWN's ring move is drawn, and LVGL is given it 170 ms later, after a
// reading has found DOWN's frame ended; its own frame, the ring moving back, takes 1.5 s. The 5 s count from the end of UP's frame: the frame
// drawn as UP began is not UP's. The press is made at three places in the 100 ms between readings, so one of them has a reading between the
// two frames.
uint32_t s_in_frame_ms = 0;
void TestSaveDwellPressInFrame()
{
    for (const uint32_t phase : {0u, 30u, 60u}) {
        const std::string at = "(" + N(static_cast<int>(phase)) + " ms in) ";
        HandsFreeSheet();
        Wait(1000 + phase);
        s_slow_sheet_end = 0;
        s_press_in_sheet_frame = [] {
            s_in_frame_ms = s_ms;
            world::input_down = true;
            (void)folloup::auto_sleep::OnPress(lvgl_display::Press::kUp);
            world::input_down = false;
        };
        Check(!PressKey(LV_KEY_NEXT) && s_press_in_sheet_frame == nullptr && RingedRow() == 1, at + "UP goes down while DOWN's ring move is drawn");
        WaitTill(s_in_frame_ms + 170);
        s_slow_sheet_ms = 1500;  // UP's own frame
        KeyRead(LV_KEY_PREV, true);
        KeyRead(LV_KEY_PREV, false);
        Check(s_slow_sheet_end != 0 && RingedRow() == 0 && SheetWaits(), at + "UP's frame moves the ring back to Note and takes 1.5 s to reach the glass");
        WaitTill(s_slow_sheet_end + kSaveDwell - 200);
        Check(SheetWaits(), at + "4.8 s after UP's frame ended it still waits: the 5 s count from UP's own frame");
        WaitTill(s_slow_sheet_end + kSaveDwell + 300);
        Check(SavedAsNote(), at + "5 s after UP's frame it saves as Note");
        Land();
        Transcribed("Order the compost.");
        folloup::SetLiveVoice(nullptr);
    }
}

// The hands-free save sheet's checks, with the touch panel as LVGL reads it. The panel is LVGL's only for them: a pointer device LVGL holds changes
// how a later check's frames draw the ring (r12_todos_saved), so the checks after draw as they do without it.
void TestSaveDwell()
{
    s_touch = lv_indev_create();
    lv_indev_set_type(s_touch, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(s_touch, ReadTouch);
    lv_indev_set_mode(s_touch, LV_INDEV_MODE_EVENT);
    TestSaveDwellSavesNote();
    TestSaveDwellRestarts();
    TestSaveDwellRingElsewhere();
    TestHeldSheetWaits();
    TestSaveDwellNotUnderKeyOrFinger();
    TestSaveDwellUnderDialog();
    TestSaveDwellLatePress();
    TestSaveDwellSlowFrame();
    TestSaveDwellScans();
    TestSaveDwellPressEnded();
    TestSaveDwellOwedFrame();
    TestSaveDwellPressFrame();
    TestSaveDwellPressInFrame();
    lv_indev_delete(s_touch);
    s_touch = nullptr;
}

// Settings' Mic off: a hold and the phrase both refused with the toast, the footer's mic slashed on every screen, and on again as it was.
void TestMicOff()
{
    Fresh(Card::kHome);
    s_kept = {true, true};
    folloup::SetLiveVoice(&kFakeVoice);
    const int stored0 = s_stored;
    folloup::SetMic(false);
    folloup::RefreshFooterMics();  // as Settings' toggle does
    Settle();
    Check(s_stored == stored0 + 1 && !s_kept.mic && s_kept.wake_word, "Mic off is kept, and Wake word stays as it was");
    Check(MicName() == "Can\xE2\x80\x99t record: mic is off", "the footer's mic says Can\xE2\x80\x99t record: mic is off (" + MicName() + ")");
    const int bad0 = s_error, start0 = s_start;
    rec::Begin();
    Settle();
    Check(Phase() == RecordPhase::kIdle && ToastWords() == "Mic is off. Turn it on in Settings." && s_error == bad0 + 1 && s_start == start0,
          "a hold says Mic is off. Turn it on in Settings., no start cue (" + ToastWords() + ")");
    SaveFrame("r32_mic_off");
    rec::BeginHandsFree();
    Settle();
    Check(Phase() == RecordPhase::kIdle && !rec::HandsFree() && s_start == start0, "the phrase starts nothing either");
    router::PushRoute("notes");
    Settle();
    Check(MicName() == "Can\xE2\x80\x99t record: mic is off", "a screen opened with Mic off shows the slash too (" + MicName() + ")");
    router::Pop();
    Settle();

    // No card with Mic off: the slash says no SD card, which stays true once Mic is on.
    Fresh(Card::kNone);
    folloup::SetLiveVoice(&kFakeVoice);
    folloup::RefreshFooterMics();
    Settle();
    Check(!folloup::Voice().mic && MicName() == kCannot, "with no card the slash says no SD card, Mic on or off (" + MicName() + ")");

    Fresh(Card::kHome);
    folloup::SetLiveVoice(&kFakeVoice);
    folloup::SetMic(true);
    folloup::RefreshFooterMics();
    Settle();
    Check(s_kept.mic && MicName() == "Ready to record", "Mic on: the mic is ready again (" + MicName() + ")");
    rec::Begin();
    Settle();
    Check(Phase() == RecordPhase::kRecording, "and a hold records");
    // Mic turned off while it records: the black tile stays until the recording ends, then the slash.
    folloup::SetMic(false);
    folloup::RefreshFooterMics();
    Settle();
    Check(MicName() == "Recording", "Mic off while a hold records keeps the black tile (" + MicName() + ")");
    Release(3000);
    PickDiscard();
    Check(MicName() == "Can\xE2\x80\x99t record: mic is off", "the recording done, the slash says Mic is off (" + MicName() + ")");
    folloup::SetMic(true);
    folloup::RefreshFooterMics();
    Settle();

    folloup::SetWakeWord(false);
    Check(!s_kept.wake_word && s_kept.mic, "Wake word off is kept, Mic stays on");
    folloup::SetWakeWord(true);
    folloup::SetLiveVoice(nullptr);
}

// Home at rest with the fake listener listening.
void ListenOnHome()
{
    Fresh(Card::kHome);
    s_kept = {true, true};
    folloup::SetLiveVoice(&kFakeVoice);
    folloup::hands_free::Poll();  // the first look may find it listening from an earlier check
    if (!s_wanted) {
        folloup::hands_free::Poll();
    }
}

// The poller: it asks the listener once for each change of whether the phrase could be answered, and a phrase heard begins a recording only while it could.
void TestListener()
{
    namespace hf = folloup::hands_free;
    ListenOnHome();
    int asked0 = s_asked;
    hf::Poll();
    Check(s_wanted && s_asked == asked0, "at rest on Home it listens, and a second look asks nothing again");

    widgets::OpenDialog({"Delete", "Sure?", "Delete", "Cancel", true, [](bool, void *) {}, nullptr});
    Settle();
    hf::Poll();
    Check(!s_wanted && s_asked == asked0 + 1, "a dialog open stops it");
    s_heard = true;  // heard just as the dialog opened
    hf::Poll();
    Check(Phase() == RecordPhase::kIdle && !s_heard, "a phrase heard while the dialog stands is dropped");
    router::DismissOverlays();
    Settle();
    hf::Poll();
    Check(s_wanted && s_asked == asked0 + 2, "the dialog gone, it listens again");

    folloup::SetWakeWord(false);
    hf::Poll();
    Check(!s_wanted, "Wake word off stops it");
    folloup::SetWakeWord(true);
    hf::Poll();
    folloup::SetMic(false);
    hf::Poll();
    Check(!s_wanted, "Mic off stops it");
    folloup::SetMic(true);
    hf::Poll();
    folloup::MarkAsleep(true);
    hf::Poll();
    Check(!s_wanted, "asleep, it stops");
    folloup::MarkAsleep(false);
    hf::Poll();
    Check(s_wanted, "awake, it listens");
    folloup::SetLiveVoice(nullptr);
}

// A hold of OK while it listens: the listener holds the one microphone claim, so the hold releases it before the recording starts.
void TestListenerHold()
{
    namespace hf = folloup::hands_free;
    ListenOnHome();
    const int held0 = s_start;
    rec::Begin();
    Settle();
    Check(!s_wanted && s_start_at_release == held0 && s_start == held0 + 1 && Phase() == RecordPhase::kRecording,
          "a hold while it listens releases the microphone first, then records");
    hf::Poll();
    Check(!s_wanted, "while the hold records it stays stopped");
    Release(3000);
    PickDiscard();
    hf::Poll();
    Check(s_wanted, "the recording done, it listens again");
    folloup::SetLiveVoice(nullptr);
}

// Heard: a hands-free recording, its sheet, and a transcription after, which refuses the phrase as it refuses a hold.
void TestListenerHeard()
{
    namespace hf = folloup::hands_free;
    ListenOnHome();
    // Nothing is asked of the listener while the recording runs (it stopped itself).
    const int start0 = s_start;
    s_heard = true;
    const int asked0 = s_asked;
    hf::Poll();
    Check(Phase() == RecordPhase::kRecording && rec::HandsFree() && s_start == start0 + 1, "the phrase heard begins a hands-free recording");
    hf::Poll();
    Check(s_asked == asked0, "while it records the listener is asked nothing");
    Hear(kPhrase,400);
    Hear(kQuiet,200);
    Hear(kVoice,1000);
    Heard(2600);
    Hear(kQuiet,1600);
    Check(Phase() == RecordPhase::kChoosing, "the pause ends it, and the sheet asks");
    hf::Poll();
    Check(s_asked == asked0, "with the sheet open it stays stopped");
    PickDiscard();
    hf::Poll();
    Check(s_wanted && s_asked == asked0 + 1, "the sheet answered, it listens again");

    // A transcription running refuses a recording, as it refuses a hold: the listener goes on, and a phrase heard then gets the error sound.
    SaveAs(0);
    Land();
    hf::Poll();
    Check(folloup::TranscriptionRunning() && s_wanted, "a transcription running leaves it listening");
    {
        // The session refuses a press while a transcription runs, as its own does (TestBlocked).
        world::press_down_ok = false;
        world::session.blocked_reason = session::BlockedReason::kTranscriptionInFlight;
        const int busy0 = s_start, bad0 = s_error;
        s_heard = true;
        hf::Poll();
        Check(Phase() == RecordPhase::kIdle && s_start == busy0 && s_error == bad0 + 1,
              "a phrase heard while it transcribes records nothing and sounds the error");
        hf::Poll();
        Check(s_wanted, "and it listens again after");
        world::press_down_ok = true;
        world::session.blocked_reason = session::BlockedReason::kNone;
    }
    Transcribed("Order the compost.");
    hf::Poll();
    Check(s_wanted, "and it listens once the transcription ends");
    folloup::SetLiveVoice(nullptr);
}

// Every hold that does nothing.
void TestBlocked()
{
    Fresh(Card::kHome);
    widgets::OpenDialog({"Delete", "Sure?", "Delete", "Cancel", true, [](bool, void *) {}, nullptr});
    Settle();
    int start0 = s_start;
    rec::Begin();
    Settle();
    Check(Phase() == RecordPhase::kIdle && s_start == start0 && MicName() == "Ready to record", "a hold with a dialog open does nothing");
    widgets::CloseDialog();
    Settle();

    folloup::sticky::Open();
    Settle();
    rec::Begin();
    Settle();
    Check(Phase() == RecordPhase::kIdle && s_start == start0, "a hold with the Sticky open does nothing");
    folloup::sticky::Close();
    Settle();

    // No card: the slashed mic says so, and the hold makes no sound.
    Fresh(Card::kNone);
    int bad0 = s_error;
    rec::Begin();
    Settle();
    Check(Phase() == RecordPhase::kIdle && s_start == start0 && s_error == bad0, "a hold with no SD card does nothing and plays no cue");

    // A clip being written or a transcription running refuses the hold at 1 s with the error cue, and draws nothing.
    Fresh(Card::kHome);
    SaveAs(0);
    start0 = s_start;
    bad0 = s_error;
    rec::Begin();
    Settle();
    Check(Phase() == RecordPhase::kSaving && s_start == start0 && MicName() == "Ready to record", "a hold while a clip is being written does nothing");
    Check(s_error == bad0 + 1, "and plays the error cue once");
    Check(ToastWords() == "Saving recording\xE2\x80\xA6", "and draws nothing new: the wait still stands");

    Land();
    Check(folloup::TranscriptionRunning(), "the save leaves its transcription running");
    // The session refuses a press while a transcription runs, as its own does (its context says one runs).
    world::press_down_ok = false;
    world::session.blocked_reason = session::BlockedReason::kTranscriptionInFlight;
    bad0 = s_error;
    rec::Begin();
    Settle();
    Check(Phase() == RecordPhase::kIdle && s_start == start0 && MicName() == "Ready to record", "a hold while a transcription runs does nothing: one at a time");
    Check(s_error == bad0 + 1, "and plays the error cue once");
    Check(ToastWords() == "Transcribing\xE2\x80\xA6", "and draws nothing new: the wait still stands");
    Transcribed("Order the compost.");
    world::press_down_ok = true;
    world::session.blocked_reason = session::BlockedReason::kNone;
    rec::Begin();
    Settle();
    Check(Phase() == RecordPhase::kRecording && s_start == start0 + 1, "once it ended a hold starts again");
    Release(3000);
    PickDiscard();
}

// A sheet that closes before a row is chosen — a screen change or a lock — throws its clip away at once and tells so.
void TestSheetClosedUnanswered()
{
    // Notes as the approved draw has it then: a note saved and transcribed at 10:42 stands first.
    Fresh(Card::kLists);
    world::listing.push_back(world::Recording("20261129-104200-n000", RecordingTag::kNote, Today(10, 42), 3000, "Order the compost and the cedar boards before the weekend."));
    world::ArchiveChanged();
    world::Poll();
    Hold(3000);
    const int ok0 = s_success;
    router::PushRoute("notes");
    Settle();
    Check(!widgets::SelectSheetOpen() && Phase() == RecordPhase::kIdle, "a screen change closes the sheet and the clip is thrown away at once");
    Check(lv_screen_active() == folloup::notes::Root() && widgets::ToastShowing() && ToastWords() == "Recording discarded" && s_success == ok0 + 1,
          "and Recording discarded is told over the screen that took its place (" + ToastWords() + ")");
    SaveFrame("r4_closed_discarded");
    const int start0 = s_start;
    rec::Begin();
    Settle();
    Check(Phase() == RecordPhase::kRecording && s_start == start0 + 1 && !widgets::ToastShowing(), "the next hold records");
    s_ms += 3000;
    Release(3000);
    Click(lv_group_get_obj_by_index(G(), 3));

    // The same through the sheet's own closing: CloseSelectSheet is what a lock's dismiss calls.
    Fresh(Card::kHome);
    Hold(3000);
    widgets::CloseSelectSheet();
    Settle();
    Check(Phase() == RecordPhase::kIdle && ToastWords() == "Recording discarded", "a sheet closed from outside discards the clip and tells so");
    // A row still answers as before, with no second telling.
    Hold(3000);
    const int ok1 = s_success;
    Click(lv_group_get_obj_by_index(G(), 3));
    Check(Phase() == RecordPhase::kIdle && s_success == ok1 + 1, "Discard on a row tells once");
}

// Another sheet holds the glass when the clip ends: the clip has no sheet to be answered on, so it is thrown away and told.
void TestNoRoomForTheSheet()
{
    Fresh(Card::kHome);
    rec::Begin();
    Settle();
    static const char *const kOther[] = {"One", "Two"};
    widgets::ActionsSheet other{};
    other.title = "Other";
    other.options = kOther;
    other.count = 2;
    Check(widgets::OpenActionsSheet(other), "a sheet opens while the clip runs");
    const int ok0 = s_success;
    s_ms += 3000;
    Release(3000);
    Check(Phase() == RecordPhase::kIdle && widgets::SelectSheetOpen() && lv_group_get_obj_count(G()) == 3,
          "the save sheet has no room: the other sheet stands and the clip is thrown away");
    Check(ToastWords() == "Recording discarded", "and Recording discarded is told (" + ToastWords() + ")");
    CheckSuccessAfterStop(ok0, "no room for the save sheet");
    widgets::CloseSelectSheet();
    Settle();
}

// The backstop: a clip the session still holds for a tag with no sheet asking (a cap's event that landed after the release gave up on it) is thrown away by the next hold,
// which records.
void TestStaleClip()
{
    Fresh(Card::kHome);
    world::session.phase = session::Phase::kAwaitingTagSelection;  // the late event: the session waits on a tag
    Check(Phase() == RecordPhase::kIdle && !widgets::SelectSheetOpen(), "a clip waits in the session with no sheet");
    const int start0 = s_start;
    rec::Begin();
    Settle();
    Check(Phase() == RecordPhase::kRecording && s_start == start0 + 1, "the next hold throws it away and records");
    Release(3000);
    Click(lv_group_get_obj_by_index(G(), 3));
}

// The hold as the key watcher tells it: a handler that defers to LVGL's next pass.
void TestHandlers()
{
    Fresh(Card::kHome);
    Check(world::ok_hold_start != nullptr && world::ok_hold_end != nullptr, "Record registered its two handlers at boot");
    if (world::ok_hold_start == nullptr || world::ok_hold_end == nullptr) {
        return;
    }
    world::ok_hold_start();
    Check(Phase() == RecordPhase::kIdle, "the handler builds nothing on the watcher's task: it defers");
    Settle();
    Check(Phase() == RecordPhase::kRecording, "the next pass starts the recording");
    Heard(3000);
    world::ok_hold_end();
    Settle();
    Check(Phase() == RecordPhase::kChoosing && widgets::SelectSheetOpen(), "and the release opens the sheet");
    Click(lv_group_get_obj_by_index(G(), 3));
}

// Summary with its two summaries, and a recording begun over it.
void HoldOnSummary()
{
    Fresh(Card::kHome);
    router::PushRoute("summary");
    Settle();
    rec::Begin();
    Settle();
}

// Over Summary: the same hold, the footer's tile, the toast at the footer's tiles.
void TestOverSummary()
{
    HoldOnSummary();
    Check(lv_screen_active() == folloup::summary::Root(), "the recording stands over Summary");
    Check(MicName() == "Recording" && std::string(widgets::NavFooterMicName(folloup::home::Footer())) == "Recording", "every footer that stands shows the tile, Summary's and Home's");
    Draw();
    const Box on = Coords(Mic());
    Check(Dark({on.x1 + 8, on.y1 + 8, on.x2 - 8, on.y2 - 8}) > 1000, "Summary's mic is the black tile");
    SaveFrame("r3_summary_recording");
    s_ms += 3000;
    Release(3000);
    Check(widgets::SelectSheetOpen() && lv_screen_active() == folloup::summary::Root(), "the sheet opens over Summary");
    SaveFrame("r3_summary_sheet");
    world::save_fails_at = 1;
    Click(lv_group_get_obj_by_index(G(), 0));
    Land();
    const Box toast = Coords(widgets::ToastNow().box);
    const Box button = Coords(folloup::summary::Button());
    Check(widgets::ToastShowing() && toast.x1 == 16 && toast.W() == 448 && toast.y2 == button.y2, "the toast stands 16 in, 448 wide, its foot on Summarize's (" + N(toast.y1) + ".." + N(toast.y2) + ")");
    Check(toast.x1 <= button.x1 && toast.x2 >= button.x2 && toast.y1 <= button.y1, "and covers the whole button, " + N(button.x1) + ".." + N(button.x2) + ", " + N(button.y1) + ".." + N(button.y2));
    SaveFrame("r3_summary_failed");
    // No part of the button shows round the toast: the frame is the same with the button gone.
    const std::vector<uint8_t> with(s_l8, s_l8 + sizeof s_l8);
    lv_obj_add_flag(folloup::summary::Button(), LV_OBJ_FLAG_HIDDEN);
    Draw();
    Check(std::memcmp(with.data(), s_l8, sizeof s_l8) == 0, "no corner or edge of Summarize shows round the toast");
    lv_obj_remove_flag(folloup::summary::Button(), LV_OBJ_FLAG_HIDDEN);
    Draw();
}

// The recording Details opens on: today at 4:20 PM, 4 s, an idea with its transcript (the approved I1), or audio only (I3).
constexpr const char kDetailsId[] = "20261129-162000-d001";
constexpr const char kDetailsWords[] = "Send Maya the revised budget by Friday, with the finance team copied in before the review.";

// Over Details: a recording's toast stands with its foot on Back's, as it does on Summarize's, and covers Back whole, Back alone (a transcript) or beside Transcribe (audio only).
void TestOverDetails()
{
    for (const bool alone : {true, false}) {
        folloup::sticky::Close();
        widgets::ClearToast();
        router::PopToRoot();
        Settle();
        Fresh(Card::kHome);
        world::listing.push_back(world::Recording(kDetailsId, RecordingTag::kIdea, Today(16, 20), 4000, alone ? kDetailsWords : ""));
        world::ArchiveChanged();
        world::Poll();
        router::PushRoute("details", kDetailsId);
        Settle();
        Check(lv_screen_active() == folloup::details::Root(), "Details is up");
        rec::Begin();
        Settle();
        s_ms += 3000;
        Release(3000);
        Check(widgets::SelectSheetOpen() && lv_screen_active() == folloup::details::Root(), "the sheet opens over Details");
        world::save_fails_at = 1;
        Click(lv_group_get_obj_by_index(G(), 0));
        Land();
        const folloup::details::Parts p = folloup::details::PartsNow();
        lv_obj_t *back = alone ? p.back : p.back_half;
        const Box toast = Coords(widgets::ToastNow().box);
        const Box on = Coords(back);
        Check(widgets::ToastShowing() && toast.x1 == 16 && toast.W() == 448 && toast.y2 == on.y2, "the toast stands 16 in, 448 wide, its foot on Back's (" + N(toast.y1) + ".." + N(toast.y2) + ")");
        Check(toast.x1 <= on.x1 && toast.x2 >= on.x2 && toast.y1 <= on.y1, "and covers the whole of Back, " + N(on.x1) + ".." + N(on.x2) + ", " + N(on.y1) + ".." + N(on.y2));
        if (alone) {
            SaveFrame("r3_details_failed");
        }
        // No part of Back shows round the toast: the frame is the same with Back gone.
        Draw();
        const std::vector<uint8_t> with(s_l8, s_l8 + sizeof s_l8);
        lv_obj_add_flag(back, LV_OBJ_FLAG_HIDDEN);
        Draw();
        Check(std::memcmp(with.data(), s_l8, sizeof s_l8) == 0, "no corner or edge of Back shows round the toast");
        lv_obj_remove_flag(back, LV_OBJ_FLAG_HIDDEN);
        Draw();
    }
    widgets::ClearToast();
    router::PopToRoot();
    Settle();
}

// Vibe check's foot buttons that show, as one box; each is given `opa`, so the test can clear them and bring them back.
Box FootBox(lv_opa_t opa)
{
    const folloup::vibe::Parts p = folloup::vibe::PartsNow();
    Box all{480, 800, 0, 0};
    for (lv_obj_t *button : {p.delete_button, p.refresh, p.follow_up, p.follow_up_tonal, p.transcribe}) {
        if (button != nullptr && !lv_obj_has_flag(button, LV_OBJ_FLAG_HIDDEN)) {
            const Box b = Coords(button);
            all = {std::min(all.x1, b.x1), std::min(all.y1, b.y1), std::max(all.x2, b.x2), std::max(all.y2, b.y2)};
            lv_obj_set_style_opa(button, opa, 0);
        }
    }
    return all;
}

// Over Vibe check: a recording's toast stands with its foot on the foot buttons', at one line and at three, and covers them whole.
void TestOverVibe()
{
    for (const bool three : {false, true}) {
        // The approved V1, six ideas left: the session began over the one idea, which it shows; eight more came to the card, and three of them were followed up since.
        Fresh(Card::kOneIdea);
        router::PushRoute("vibe-check");
        Settle();
        for (int i = 0; i < 8; ++i) {
            char id[32];
            std::snprintf(id, sizeof id, "20261128-%02d0000-v%03d", 9 + i, i);
            world::listing.push_back(world::Recording(id, RecordingTag::kIdea, world::At(2026, 11, 28, 9 + i, 0), 3000, "A podcast about old maps"));
        }
        world::ArchiveChanged();
        world::Poll();
        for (int i = 1; i <= 3; ++i) {
            world::listing[static_cast<size_t>(i)].metadata.follow_up = true;
        }
        world::ArchiveChanged();
        world::Poll();
        Settle();
        Check(lv_screen_active() == folloup::vibe::Root() && folloup::Ideas().count == 6 &&
                  std::string(folloup::Ideas().items[folloup::Ideas().shown].recording_id) == kShownIdea,
              "Vibe check is up: six ideas left, the session's first idea on show");
        rec::Begin();
        Settle();
        s_ms += 3000;
        Release(3000);
        Check(widgets::SelectSheetOpen() && lv_screen_active() == folloup::vibe::Root(), "the sheet opens over Vibe check");
        world::save_fails_at = three ? 1 : 0;  // a save that fails takes three lines; one that lands with Gemini ready tells "Transcribing…" on one
        Click(lv_group_get_obj_by_index(G(), 0));
        Land();
        const Box all = FootBox(LV_OPA_COVER);
        const Box toast = Coords(widgets::ToastNow().box);
        Check(widgets::ToastShowing() && toast.x1 == 16 && toast.W() == 448 && toast.H() == (three ? 128 : 64) && toast.y2 == all.y2,
              "the toast stands 16 in, 448 wide, " + N(toast.H()) + " tall, its foot on the foot buttons' (" + N(toast.y1) + ".." + N(toast.y2) + ")");
        Check(toast.x1 <= all.x1 && toast.x2 >= all.x2 && toast.y1 <= all.y1, "and covers them whole, " + N(all.x1) + ".." + N(all.x2) + ", " + N(all.y1) + ".." + N(all.y2));
        if (!three) {
            SaveFrame("r3_vibe_toast");
        }
        // No part of a button shows round the toast: the frame is the same with the buttons gone (clear rather than hidden, so the focus stays where it is).
        Draw();
        const std::vector<uint8_t> with(s_l8, s_l8 + sizeof s_l8);
        (void)FootBox(LV_OPA_TRANSP);
        Draw();
        Check(std::memcmp(with.data(), s_l8, sizeof s_l8) == 0, "no corner, edge or ring of a foot button shows round the toast");
        (void)FootBox(LV_OPA_COVER);
        Draw();
        if (!three) {
            Transcribed("A reading corner.");  // a save that landed has a transcription under way; it ends here
        }
        widgets::ClearToast();
    }
    router::PopToRoot();
    Settle();
}

// Over a list: the saved recording joins Today at the lists' next listing, the focus keeps its recording, and the transcription shows on the row.
void TestOverList()
{
    Fresh(Card::kLists);
    router::PushRoute("notes");
    Settle();
    rec::Begin();
    Settle();
    Check(lv_screen_active() == folloup::notes::Root(), "the recording stands over Notes");
    const widgets::Timeline &t = *folloup::notes::TimelineParts();
    const int rows0 = widgets::TimelineRows(t);
    lv_obj_t *row2 = widgets::TimelineRow(t, 2);
    lv_group_focus_obj(row2);
    lv_obj_add_state(row2, LV_STATE_FOCUS_KEY);
    SaveFrame("r12_notes_recording");
    s_ms += 2000;  // with the passes before it, 3 s
    Release(3000);
    SaveFrame("r12_notes_sheet");
    Click(lv_group_get_obj_by_index(G(), 0));
    Check(ToastWords() == "Saving recording\xE2\x80\xA6", "the wait stands over Notes");
    Land();
    Check(widgets::TimelineRows(*folloup::notes::TimelineParts()) == rows0 && folloup::FocusedRow(*folloup::notes::TimelineParts()) == 2,
          "the save lands: the list has no new row before the card is listed again, and the focus stays on the third");
    world::Poll();  // the lists' next listing takes the saved row
    const widgets::Timeline &after = *folloup::notes::TimelineParts();
    Check(widgets::TimelineRows(after) == rows0 + 1, "the list holds one more recording (" + N(widgets::TimelineRows(after)) + ")");
    lv_obj_t *first = widgets::TimelineRow(after, 0);
    Check(TagOf(first) == "Note" && TimeOf(first) == "10:42 AM" && DurationOf(first) == "3 s", "the new row says 10:42 AM, 3 s, Note (" + TimeOf(first) + ", " + DurationOf(first) + ", " + TagOf(first) + ")");
    Check(BodyOf(first) == "Transcribing\xE2\x80\xA6", "with Gemini ready its line says Transcribing\xE2\x80\xA6 (" + BodyOf(first) + ")");
    Check(folloup::FocusedRow(after) == 3, "the focus stays on the recording it was on, now the fourth (" + N(folloup::FocusedRow(after)) + ")");
    Check(ToastWords() == "Transcribing\xE2\x80\xA6", "the wait is Transcribing\xE2\x80\xA6 (" + ToastWords() + ")");
    SaveFrame("r12_notes_transcribing");
    Transcribed("Order the compost and the cedar boards before the weekend.");
    Check(ToastWords() == "Transcript saved" && BodyOf(widgets::TimelineRow(*folloup::notes::TimelineParts(), 0)) != "Transcribing\xE2\x80\xA6", "the transcript lands: the toast says so and the row has words");
    SaveFrame("r12_notes_saved");

    // A to-do over To-dos.
    Fresh(Card::kLists);
    router::PushRoute("todos");
    Settle();
    rec::Begin();
    Settle();
    Check(MicName() == "Recording", "a hold over To-dos records");
    s_ms += 3440;
    Release(3600);  // a clip of 3.6 s: the list says 4 s
    Click(lv_group_get_obj_by_index(G(), 1));
    const int todo_rows = widgets::TimelineRows(*folloup::todos::TimelineParts());
    Land();
    world::Poll();
    Check(widgets::TimelineRows(*folloup::todos::TimelineParts()) == todo_rows + 1 && TagOf(widgets::TimelineRow(*folloup::todos::TimelineParts(), 0)) == "To-do", "the to-do stands first in To-dos' list, tagged To-do");
    SaveFrame("r12_todos_saved");
    Transcribed("Call the bank about the card limit");
}

// An outcome standing goes when the next hold begins; the footer's tile follows the recording on every footer.
void TestToastClears()
{
    Fresh(Card::kHome);
    Hold(300);
    Check(widgets::ToastShowing(), "an outcome toast stands");
    rec::Begin();
    Settle();
    Check(!widgets::ToastShowing(), "the next hold takes it away");
    Release(3000);
    PickDiscard();
}

// A button goes down and up, as the router's key read sees it: the press observer runs, as a person's press does.
void KeyDown()
{
    lv_indev_data_t down{}, up{};
    down.state = LV_INDEV_STATE_PRESSED;
    up.state = LV_INDEV_STATE_RELEASED;
    s_key_hook(s_keys, &down);
    s_key_hook(s_keys, &up);
    Settle();
}

// A hold clears an outcome and leaves a wait, which is a busy button's linked reason: the hold begins and the wait stands; the save fails and its own outcome replaces the wait;
// the next press takes that away and the wait comes back, still the button's reason (FOLLOUP_UI_PORT §5, §9, §15).
void CheckWaitSurvivesHold(const std::string &who, lv_obj_t *button, const std::string &wait)
{
    Check(widgets::ToastWaiting() && ToastWords() == wait && widgets::DisabledReason(button) == widgets::ToastNow().words, who + ": the wait stands as the disabled button's reason (" + ToastWords() + ")");
    rec::Begin();
    Settle();
    Check(Phase() == RecordPhase::kRecording, who + ": the hold starts");
    Check(widgets::ToastWaiting() && ToastWords() == wait && widgets::DisabledReason(button) == widgets::ToastNow().words, who + ": a hold leaves the wait and its reason (" + ToastWords() + ")");
    s_ms += 3000;
    Release(3000);
    Check(widgets::SelectSheetOpen() && widgets::ToastWaiting(), who + ": the release opens the save sheet and the wait still stands");
    world::save_fails_at = world::save_fails_at == 0 ? 1 : world::save_fails_at;  // the write fails: an error toast of the recording's own
    Click(lv_group_get_obj_by_index(G(), 0));
    Land();
    Check(widgets::ToastShowing() && !widgets::ToastWaiting() && ToastWords() != wait, who + ": the recording's own outcome replaces the wait in its place (" + ToastWords() + ")");
    lv_obj_t *focused = lv_group_get_focused(G());
    KeyDown();
    Check(widgets::ToastWaiting() && ToastWords() == wait && widgets::DisabledReason(button) == widgets::ToastNow().words,
          who + ": the next press takes the outcome away and the wait comes back as the reason (" + ToastWords() + ")");
    // The return must not cost the focus or its ring: the press keeps the focus where it was, and a ring shows unless the wait covers the control it is round (DESIGN → Focus and input).
    const Box toast = Coords(widgets::ToastNow().box);
    const Box control = Coords(lv_group_get_focused(G()));
    const int32_t reach = dt::kSpacingFocusOffset + dt::kSpacingStrokeEdit;  // news.cpp's kRingReach: the ring open for reading, the reach ShowNews clears by
    const bool covered = control.x1 - reach <= toast.x2 && control.x2 + reach >= toast.x1 && control.y1 - reach <= toast.y2 && control.y2 + reach >= toast.y1;
    Check(lv_group_get_focused(G()) == focused, who + ": the press leaves the focus where it was");
    Check(lv_obj_has_state(lv_group_get_focused(G()), LV_STATE_FOCUS_KEY) == !covered,
          who + ": the focused control is ringed unless the wait covers it (covered " + N(covered) + ", ringed " + N(lv_obj_has_state(lv_group_get_focused(G()), LV_STATE_FOCUS_KEY)) + ")");
}

// Summary while a summary is being made: Summarize pressed, the request under way.
void HoldOverSummary()
{
    Fresh(Card::kHome);
    router::PushRoute("summary");
    Settle();
    Click(folloup::summary::Button());
    Check(lv_screen_active() == folloup::summary::Root() && lv_obj_has_state(folloup::summary::Button(), LV_STATE_DISABLED), "Summary is busy: Summarize is disabled");
    CheckWaitSurvivesHold("Summary", folloup::summary::Button(), ToastWords());
}

// Settings while a format runs: Format SD asked and confirmed. The format holds the card, so a hold has no card to save to and does nothing; the wait stays the reason.
void HoldOverSettings()
{
    Fresh(Card::kHome);
    router::PushRoute("settings");
    Settle();
    Click(folloup::settings::PartsNow().format);
    Click(lv_group_get_obj_by_index(G(), 1));  // the dialog's Format
    world::DrawFrame();                        // the wait's frame drawn: the card is asked
    Settle();
    const std::string wait = "Formatting SD card\xE2\x80\xA6 About 25 seconds. Nothing responds.";
    Check(lv_screen_active() == folloup::settings::Root() && lv_obj_has_state(folloup::settings::PartsNow().format, LV_STATE_DISABLED), "Settings is formatting: Format SD is disabled");
    Check(widgets::ToastWaiting() && ToastWords() == wait && widgets::DisabledReason(folloup::settings::PartsNow().format) == widgets::ToastNow().words,
          "Settings: the wait stands as the disabled button's reason (" + ToastWords() + ")");
    const int start0 = s_start;
    rec::Begin();
    Settle();
    Check(Phase() == RecordPhase::kIdle && s_start == start0 && !folloup::Record().card, "Settings: the format holds the card, so a hold does nothing");
    Check(widgets::ToastWaiting() && ToastWords() == wait, "Settings: the wait and its reason stay (" + ToastWords() + ")");
    world::formatting = false;
    world::FormatStep(storage_service::OperationPhase::kSucceeded);
    world::Poll();
    Settle();
}

// Time while the network is asked for the time: Sync and Save are disabled, "Syncing time…" their reason (FOLLOUP_UI_PORT §17).
void HoldOverTime()
{
    Fresh(Card::kHome);
    router::PushRoute("settings.time");
    Settle();
    Click(folloup::time_page::PartsNow().sync);  // Sync with Wi-Fi joined asks the network for the time
    Check(lv_screen_active() == folloup::time_page::Root() && lv_obj_has_state(folloup::time_page::PartsNow().sync, LV_STATE_DISABLED) &&
              lv_obj_has_state(folloup::time_page::PartsNow().save, LV_STATE_DISABLED),
          "Time is syncing: Sync and Save are disabled");
    CheckWaitSurvivesHold("Time", folloup::time_page::PartsNow().save, "Syncing time\xE2\x80\xA6");
    world::SyncEnds(false, true);
    Settle();
}

// Wi-Fi while a join runs: the hold leaves the "Connecting to" wait standing. Connect stays enabled there, so no reason is linked to it.
void HoldOverWifi()
{
    Fresh(Card::kHome);
    // The scan Wi-Fi starts as it opens hears the network in use and an open one.
    world::scan = {};
    world::scan.state = wifi_service::ScanState::kComplete;
    for (const auto &[ssid, rssi, open] : {std::tuple<const char *, int, bool>{"Home Studio", -45, false}, {"Maple Cafe Guest", -55, true}}) {
        wifi_service::ScannedNetwork heard;
        heard.ssid = ssid;
        heard.rssi = rssi;
        heard.auth_mode = open ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;
        world::scan.networks.push_back(heard);
    }
    router::PushRoute("settings.wifi");
    Settle();
    world::WifiEvent(wifi_service::State::kScanCompleted);
    Settle();
    // The open network chosen and Connect pressed: the service leaves the network it was on and joins.
    Click(folloup::wifi::PartsNow().rows[1]);
    Click(folloup::wifi::PartsNow().connect);
    world::wifi.connected = false;
    world::wifi.ip_address.clear();
    world::WifiEvent(wifi_service::State::kConnecting, "Maple Cafe Guest");
    Settle();
    Check(lv_screen_active() == folloup::wifi::Root() && widgets::ToastWaiting() && ToastWords() == "Connecting to Maple Cafe Guest\xE2\x80\xA6",
          "Wi-Fi is joining: the wait toast stands (" + ToastWords() + ")");
    const std::string joining = ToastWords();
    rec::Begin();
    Settle();
    Check(Phase() == RecordPhase::kRecording && widgets::ToastWaiting() && ToastWords() == joining, "a hold leaves Wi-Fi's Connecting toast standing (" + ToastWords() + ")");
    s_ms += 3000;
    Release(3000);
    world::save_fails_at = 1;
    Click(lv_group_get_obj_by_index(G(), 0));
    Land();
    // The join lands, so no join runs into the next state.
    world::wifi.joining = false;
    world::wifi.connected = true;
    world::wifi.ssid = "Maple Cafe Guest";
    world::wifi.ip_address = "192.168.1.42";
    world::WifiEvent(wifi_service::State::kConnected, "192.168.1.42");
    Settle();
}

// An outcome standing is still cleared by a hold: over Summary with no request, as TestToastClears has it over Home.
void HoldClearsOutcome()
{
    Fresh(Card::kHome);
    router::PushRoute("summary");
    Settle();
    world::save_fails_at = 1;
    SaveAs(0);
    Land();
    Check(widgets::ToastShowing() && !widgets::ToastWaiting(), "over Summary a failed save leaves an outcome toast");
    rec::Begin();
    Settle();
    Check(Phase() == RecordPhase::kRecording && !widgets::ToastShowing(), "the next hold takes the outcome away");
    Release(3000);
    PickDiscard();
}

// A recording's toast over a screen with foot buttons stands with its foot on theirs, y 688, and covers them whole: `buttons` are drawn clear and the frame must not change.
void CheckFootCovered(const std::string &who, const std::vector<lv_obj_t *> &buttons, int lines)
{
    Box all{480, 800, 0, 0};
    for (lv_obj_t *button : buttons) {
        const Box b = Coords(button);
        all = {std::min(all.x1, b.x1), std::min(all.y1, b.y1), std::max(all.x2, b.x2), std::max(all.y2, b.y2)};
    }
    const Box toast = Coords(widgets::ToastNow().box);
    Check(widgets::ToastShowing() && toast.x1 == 16 && toast.W() == 448 && toast.H() == (lines == 3 ? 128 : 64) && toast.y2 == all.y2 && toast.y2 + 1 + dt::kSpacingXl == 720,
          who + ": the toast stands 16 in, 448 wide, " + N(toast.H()) + " tall, its foot on the buttons' foot, y 688 (" + N(toast.y1) + ".." + N(toast.y2) + ")");
    Check(toast.x1 <= all.x1 && toast.x2 >= all.x2 && toast.y1 <= all.y1, who + ": and covers them whole, " + N(all.x1) + ".." + N(all.x2) + ", " + N(all.y1) + ".." + N(all.y2));
    Draw();
    const std::vector<uint8_t> with(s_l8, s_l8 + sizeof s_l8);
    for (lv_obj_t *button : buttons) lv_obj_set_style_opa(button, LV_OPA_TRANSP, 0);
    Draw();
    Check(std::memcmp(with.data(), s_l8, sizeof s_l8) == 0, who + ": nothing of a button shows round the toast");
    for (lv_obj_t *button : buttons) lv_obj_set_style_opa(button, LV_OPA_COVER, 0);
    Draw();
}

// Over Time, over Wi-Fi and over the network's page: a recording's saved and failed news, one line and three, stands on Save's, on Scan and Connect's and on Back and Forget's foot
// (record.cpp's LowestTop).
void TestOverTimeAndWifi()
{
    for (const int screen : {0, 1, 2}) {
        const bool wifi = screen >= 1;
        const bool network = screen == 2;
        for (const bool saved : {true, false}) {
            Fresh(Card::kHome);
            if (wifi) {
                router::PushRoute("settings.wifi");
                if (network) {
                    router::PushRoute("settings.wifi.network");
                }
            } else {
                router::PushRoute("settings.time");
            }
            Settle();
            const std::string who = std::string(network ? "Network details" : wifi ? "Wi-Fi" : "Time") + (saved ? ", saved" : ", failed");
            Check(lv_screen_active() == (network ? folloup::network_details::Root() : wifi ? folloup::wifi::Root() : folloup::time_page::Root()), who + ": the screen is up");
            rec::Begin();
            Settle();
            s_ms += 3000;
            Release(3000);
            Check(widgets::SelectSheetOpen(), who + ": the sheet opens");
            world::save_fails_at = saved ? 0 : 1;  // a save that fails takes three lines; one that lands with Gemini ready tells "Transcribing…" on one
            Click(lv_group_get_obj_by_index(G(), 0));
            Land();
            const std::vector<lv_obj_t *> buttons = network ? std::vector<lv_obj_t *>{folloup::network_details::PartsNow().back, folloup::network_details::PartsNow().forget}
                                                    : wifi ? std::vector<lv_obj_t *>{folloup::wifi::PartsNow().scan, folloup::wifi::PartsNow().connect}
                                                           : std::vector<lv_obj_t *>{folloup::time_page::PartsNow().sync, folloup::time_page::PartsNow().save};
            CheckFootCovered(who, buttons, saved ? 1 : 3);
            if (saved) {
                Transcribed("Order the compost.");  // a save that landed has a transcription under way; it ends here
            }
            widgets::ClearToast();
        }
    }
    router::PopToRoot();
    Settle();
}

void TestHoldKeepsWait()
{
    HoldOverSummary();
    HoldOverSettings();
    HoldOverTime();
    HoldOverWifi();
    HoldClearsOutcome();
}

// A recording in Chinese: the sheet as language_save_zh_mock1 draws it, and the news that follows (APP_ARCHITECTURE §13).
void TestChinese()
{
    language::Show(language::Language::kChinese);
    router::Rebuild();
    const auto whole = [](const char *what) {
        const std::string faults = glass_words::Faults();
        Check(faults.empty(), std::string(what) + " is whole in Chinese" + faults);
    };
    Fresh(Card::kHome);
    Hold(3000);
    Check(widgets::SelectSheetOpen() && OptionWords(0) == "笔记" && OptionWords(1) == "待办" && OptionWords(2) == "灵感" && OptionWords(3) == "丢弃",
          "in Chinese the rows are the table's");
    whole("the save sheet");
    lv_obj_add_state(lv_group_get_obj_by_index(G(), 0), LV_STATE_FOCUS_KEY);
    SaveFrame("zh_sheet");
    Click(lv_group_get_obj_by_index(G(), 0));
    whole("the saving news");
    Land();
    whole("the saved news");
    widgets::ClearToast();
    Fresh(Card::kHome);
    Hold(100);
    whole("a recording too short to keep");
    SaveFrame("zh_too_short");
    widgets::ClearToast();
    Fresh(Card::kHome);
    s_quiet = true;
    Hold(3000);
    whole("no speech heard");
    widgets::ClearToast();
    language::Show(language::Language::kEnglish);
    router::Rebuild();
    Settle();
}

void RunChecks()
{
    TestMic();
    TestSheet();
    TestNoteRow();
    TestTranscriptionFails();
    TestWriteOutcomes();
    TestKinds();
    TestClips();
    TestCap();
    TestHandsFree();
    TestHandsFreeNoSpeech();
    TestHandsFreePress();
    TestHandsFreeCap();
    TestSaveDwell();
    TestMicOff();
    TestListener();
    TestListenerHold();
    TestListenerHeard();
    TestBlocked();
    TestSheetClosedUnanswered();
    TestNoRoomForTheSheet();
    TestStaleClip();
    TestHandlers();
    TestOverSummary();
    TestOverDetails();
    TestOverVibe();
    TestOverList();
    TestToastClears();
    TestHoldKeepsWait();
    TestOverTimeAndWifi();
    TestSavedIds();
    TestArchiveWhileSaving();
    TestChinese();
}

// LVGL, its display, the keypad and its group, ui and the router; false, having said why, when one does not start.
bool StartLvgl()
{
    lv_init();
    constexpr size_t kPool = 60 * 1024, kPools = 128;
    alignas(16) static uint8_t heap[kPool * kPools];
    for (size_t i = 0; i < kPools; ++i) {
        if (lv_mem_add_pool(heap + i * kPool, kPool) == nullptr) {
            std::printf("record test: LVGL took no more memory\n");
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
    lv_indev_set_read_cb(s_keys, ReadKey);
    s_bound = lv_group_create();
    lv_group_set_default(s_bound);
    lv_indev_set_group(s_keys, s_bound);
    if (ui::Start() != ESP_OK || router::Init() != ESP_OK) {
        std::printf("record test: ui or the router did not start\n");
        return false;
    }
    return true;
}

// Home over the booted world, and the routes Record's checks reach; false, having said why, when Home does not build.
bool BuildHome()
{
    app_hooks::OnHomeBuilt(folloup::home::Build);
    app_hooks::OnHomeEntered(folloup::home::Enter);
    rec::Install();
    // The live model over the world: its kBoardUp steps before Home is built, its kReady steps (Record's hold among them) after, as the device boots.
    world::Reset();
    world::clock_valid = true;
    world::now = Today(10, 42);
    world::percent = 82;
    world::wifi.connected = true;
    world::wifi.ssid = "Home Studio";
    world::gemini_ready = world::gemini_network = true;
    world::listing = HomeCard();
    world::Boot();
    if (router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)) != ESP_OK) {
        std::printf("record test: home did not build\n");
        return false;
    }
    static const router::Route kRoutes[] = {{"summary", router::NoParam<folloup::summary::Make>},
                                            {"notes", router::NoParam<folloup::notes::Make>},
                                            {"todos", router::NoParam<folloup::todos::Make>},
                                            {"details", folloup::details::Make},
                                            {"vibe-check", router::NoParam<folloup::vibe::Make>},
                                            {"settings", router::NoParam<folloup::settings::Make>},
                                            {"settings.wifi", router::NoParam<folloup::wifi::Make>},
                                            {"settings.wifi.network", router::NoParam<folloup::network_details::Make>},
                                            {"settings.time", router::NoParam<folloup::time_page::Make>}};
    router::AddRoutes({kRoutes, 9});
    Settle();
    return true;
}

}  // namespace

int main()
{
    if (!StartLvgl() || !BuildHome()) {
        return 1;
    }
    mkdir("build/host/record", 0755);
    s_geo = std::fopen("build/host/record/geometry.jsonl", "w");

    RunChecks();
    if (s_geo != nullptr) {
        std::fclose(s_geo);
    }
    std::printf("record test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
