// Host test of Details (components/folloup/details.cpp) on LVGL's real objects, the real fonts, the real widgets, the real router and the kit's Toast, on the computer with no
// board: every state the approved mock draws — a transcript, the ring on Back, a long transcript open for reading on its first and second page, audio only, transcribing, saved,
// failed, no Gemini, a follow-up — each drawn as the glass draws it, partial and full, to build/host/details/*.pgm for the gate-2 sheet beside the approved mock, and what must hold
// of them: the column (the date as the title, the header line with the tag at its right end, twelve whole lines of `title`, Back and Transcribe), the walk and where it opens, Open
// from Follow-ups, Notes and To-dos and Back to the list with its rows following the model, Transcribe and its outcomes, the request that outlives Back, the reasons Transcribe is
// disabled and where the focus waits, each toast with its sound, and the model's writes (FOLLOUP_UI_PORT §13).
// Every state is the live model's, drawn from the world's card, clock, gauge, Wi-Fi and Gemini, and every outcome the transcription service's end (FOLLOUP_UI_PORT §6, step 3b).
// host-sources: @tests/host/stand_ins/live.sources
// Build and run: bash tests/host/run.sh details_lvgl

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
#include "../../components/folloup/lock_screen.h"
#include "../../components/folloup/model.h"
#include "../../components/folloup/news.h"
#include "../../components/folloup/notes.h"
#include "../../components/folloup/record.h"
#include "../../components/folloup/sticky.h"
#include "../../components/folloup/timeline_page.h"
#include "../../components/folloup/todos.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/tag.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"
#include "language/language.h"
#include "stand_ins/glass_words.h"
#include "stand_ins/world.h"

namespace dt = design_tokens;
namespace fd = folloup::details;
namespace archive = recording_archive_service;
using archive::RecordingTag;

// --- The stand-ins for lvgl_display's side ----------------------------------------------------------------------------------------

namespace {
lv_indev_t *s_keys = nullptr;
lv_group_t *s_bound = nullptr;
uint32_t s_ms = 0;
void (*s_key_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
void (*s_touch_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
int s_success = 0, s_error = 0;
uint32_t s_unlock_ms = 0, s_error_ms = 0;  // LVGL's clock at the last unlock and the last error cue: the buzzer keeps only the latest request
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
    s_unlock_ms = cue == Cue::kUnlock ? s_ms : s_unlock_ms;
    s_error_ms = cue == Cue::kError ? s_ms : s_error_ms;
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
lv_group_t *G() { return lvgl_display::Group(); }
fd::Parts P() { return fd::PartsNow(); }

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

void SaveBoxes(const std::string &name)
{
    const fd::Parts p = P();
    if (s_geo == nullptr || p.root == nullptr) {
        return;
    }
    Boxes boxes{"{\"name\":\"" + name + "\""};
    boxes.Add("bar", p.bar);
    boxes.Add("title", p.title);
    boxes.Add("line", p.line.root);
    boxes.Add("line_glyph", p.line.glyph);
    boxes.Add("line_time", p.line.time);
    boxes.Add("line_dot", p.line.dot);
    boxes.Add("line_duration", p.line.duration);
    boxes.Add("line_pin", p.line.pin);
    boxes.Add("line_tag", p.line.tag);
    boxes.Add("words", p.words.frame);
    boxes.Add("lane", p.words.indicator.lane);
    boxes.Add("empty", p.empty);
    boxes.Add("empty_star", p.empty != nullptr ? Child(p.empty, 0) : nullptr);
    boxes.Add("empty_words", p.empty_words);
    boxes.Add("back", p.back);
    boxes.Add("back_half", p.back_half);
    boxes.Add("transcribe", p.transcribe);
    boxes.Add("footer", p.footer);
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
    SavePgm("build/host/details/" + name + "_partial.pgm", true);
    SavePgm("build/host/details/" + name + "_full.pgm", false);
    SaveBoxes(name);
}

// --- The world ----------------------------------------------------------------------------------------------------------------------
// Today is Monday 30 Nov 2026, so the approved draw's days read Today, Sat 28 Nov, Thu 26 Nov and Tue 24 Nov (the day before today would read Yesterday); the bar reads
// 10:42 AM, Wi-Fi joined, Gemini ready and 82 % off USB, as the approved draw's B1.

// The approved draw's words: the short transcript, the long one, which pages, and the words a transcription brings a list's recording.
constexpr const char *kShort = "Send Maya the revised budget by Friday, with the finance team copied in before the review.";
constexpr const char *kLong =
    "A shared list for the team offsite, so everyone can add what they want to bring and we stop doubling up on snacks. Ask Priya whether the "
    "venue has a fridge we can use, and whether we can get in the night before to set up the tables. Remind everyone about the parking: the lot "
    "by the lake fills by nine, so car pools from the office leave at eight. Bring the spare extension leads from the cupboard, the speaker, and "
    "the printed maps for the walk in the afternoon. Last year the walk ran long, so plan the lunch for one and keep the talks short.";
constexpr const char *kCompost = "Order the compost and the cedar boards before the weekend.";
constexpr const char *kMaya = "Send Maya the revised budget by Friday";
constexpr const char *kLimit = "RESOURCE_EXHAUSTED";  // Gemini's code for its limit

std::tm Nov(int day, int hour, int minute) { return world::At(2026, 11, day, hour, minute); }

archive::RecordingEntry Rec(const char *id, RecordingTag tag, const std::tm &at, uint32_t ms, const char *words, bool follow_up = false, bool completed = false)
{
    return world::Recording(id, tag, at, ms, words, follow_up, completed);
}

// A recording saved while the clock was never set: no date to group it under and no time.
archive::RecordingEntry Undated(const char *id, RecordingTag tag, uint32_t ms, const char *words)
{
    archive::RecordingEntry entry = world::Recording(id, tag, world::At(1970, 1, 1, 0, 0), ms, words);
    entry.metadata.created_local_date.clear();
    return entry;
}

// The approved draw's eleven notes over four days (Notes' list), a follow-up among them pinned.
void AddNotes(std::vector<archive::RecordingEntry> &card)
{
    const RecordingTag note = RecordingTag::kNote, idea = RecordingTag::kIdea;
    card.push_back(Rec("note-01", note, Nov(30, 9, 30), 2000, "Ideas for the garden: raised beds by the fence"));
    card.push_back(Rec("note-02", idea, Nov(30, 8, 40), 4000, "A shared list for the team offsite", true));
    card.push_back(Rec("note-03", note, Nov(30, 8, 2), 3000, ""));
    card.push_back(Rec("note-04", note, Nov(28, 18, 30), 1000, "Notes from the call with the landlord"));
    card.push_back(Rec("note-05", idea, Nov(28, 16, 10), 3000, "A podcast about old maps"));
    card.push_back(Rec("note-06", note, Nov(28, 11, 5), 9000, "Water the plants on the balcony", true));
    card.push_back(Rec("note-07", idea, Nov(28, 9, 20), 4000, "Book the venue before the price goes up"));
    card.push_back(Rec("note-08", note, Nov(26, 17, 45), 2000, "Renew the parking permit online"));
    card.push_back(Rec("note-09", note, Nov(26, 13, 15), 8000, ""));
    card.push_back(Rec("note-10", idea, Nov(24, 19, 50), 1000, "A reading corner by the window"));
    card.push_back(Rec("note-11", note, Nov(24, 15, 30), 3000, "Send the signed lease back to Priya"));
}

enum class Card : uint8_t {
    kDetails,         // the six recordings the approved Details draw shows
    kNotesTodos,      // the eleven notes and the approved draw's nine to-dos over three days (To-dos' list)
    kNotesFollowups,  // the eleven notes and six to-dos flagged follow-up, the fifth follow-up (rec-05) audio only
};

std::vector<archive::RecordingEntry> Listing(Card card)
{
    std::vector<archive::RecordingEntry> c;
    const RecordingTag task = RecordingTag::kTask;
    switch (card) {
    case Card::kDetails:
        c.push_back(Rec("detail-01", RecordingTag::kIdea, Nov(30, 16, 20), 4000, kShort));
        c.push_back(Rec("detail-02", RecordingTag::kIdea, Nov(30, 16, 20), 9000, kLong));
        c.push_back(Rec("detail-03", RecordingTag::kIdea, Nov(30, 16, 20), 8000, ""));
        c.push_back(Rec("detail-04", RecordingTag::kIdea, Nov(30, 16, 20), 4000, kShort, true));
        c.push_back(Undated("detail-05", RecordingTag::kNote, 6000, kShort));
        // The widest title ("Wed 26 Nov 2025"), the widest line (an 8-character time, "10 s", the pin) and the widest tag, "To-do".
        c.push_back(Rec("detail-06", task, world::At(2025, 11, 26, 10, 42), 10000, kShort, true));
        break;
    case Card::kNotesTodos:
        AddNotes(c);
        c.push_back(Rec("todo-01", task, Nov(30, 9, 15), 8000, kMaya));
        c.push_back(Rec("todo-02", task, Nov(30, 8, 40), 4000, "Call the bank about the card limit", true));
        c.push_back(Rec("todo-03", task, Nov(30, 8, 2), 10000, "Ask Sam for the design files", false, true));
        c.push_back(Rec("todo-04", task, Nov(28, 18, 30), 6000, ""));
        c.push_back(Rec("todo-05", task, Nov(28, 16, 10), 2000, "Renew the parking permit online", false, true));
        c.push_back(Rec("todo-06", task, Nov(28, 11, 5), 9000, "Water the plants on the balcony"));
        c.push_back(Rec("todo-07", task, Nov(28, 9, 20), 4000, "Book the venue before the price goes up", true));
        c.push_back(Rec("todo-08", task, Nov(26, 17, 45), 2000, "Pick up the dry cleaning on Thursday"));
        c.push_back(Rec("todo-09", task, Nov(26, 13, 15), 8000, "Send the signed lease back to Priya", false, true));
        break;
    case Card::kNotesFollowups:
        // Follow-ups: rec-01, note-02, rec-03 today; rec-04, rec-05 (audio only), note-06 on Saturday; rec-08, rec-09 (audio only) on Thursday.
        AddNotes(c);
        c.push_back(Rec("rec-01", task, Nov(30, 9, 15), 8000, kMaya, true));
        c.push_back(Rec("rec-03", task, Nov(30, 8, 2), 10000, "Call the bank about the card limit", true));
        c.push_back(Rec("rec-04", task, Nov(28, 18, 30), 6000, "Ask Sam for the design files", true));
        c.push_back(Rec("rec-05", task, Nov(28, 16, 10), 2000, "", true));
        c.push_back(Rec("rec-08", task, Nov(26, 17, 45), 7000, "Renew the parking permit online", true));
        c.push_back(Rec("rec-09", task, Nov(26, 13, 15), 3000, "", true));
        break;
    }
    return c;
}

// The card holds `card` afresh: the archive tells the change and the status task lists it again.
void SetCard(Card card)
{
    world::listing = Listing(card);
    world::ArchiveChanged();
    world::Poll();
    Settle();
}

// The bar's world: the clock, the gauge off USB, Wi-Fi joined and Gemini ready.
void SetBar()
{
    world::clock_valid = true;
    world::now = Nov(30, 10, 42);
    world::percent = 82;
    world::usb = false;
    world::wifi.wifi_enabled = true;
    world::wifi.connected = true;
    world::wifi.ssid = "Studio";
    world::gemini_ready = true;
    world::gemini_network = true;
}

// Gemini's key checks good, or stops being: the service tells it, and the bar's star follows on LVGL's next pass.
void SetGemini(bool ready)
{
    world::gemini_ready = ready;
    world::GeminiEvent();
    Settle();
}

// The transcription service ends the request running: `words` its transcript ("" none), `code` Gemini's. The live model lands it on LVGL's next pass.
void TranscriptionEnds(const char *words, const char *code = "")
{
    world::TranscriptionEnds(words, code);
    Settle();
}

// --- Helpers ---------------------------------------------------------------------------------------------------------------------------

void CloseOverlays()
{
    if (widgets::SelectSheetOpen()) widgets::CloseSelectSheet();
    if (widgets::DialogOpen()) widgets::CloseDialog();
    folloup::sticky::Close();
}

// Details on the recording `id` of `card`, built afresh through the router: Home under it, the screen on top, no ring.
void Open(const char *id, Card card = Card::kDetails)
{
    CloseOverlays();
    router::PopToRoot();
    Settle();
    SetCard(card);
    router::PushRoute("details", id);
    Settle();
}

// The control focused and ringed as a press of UP or DOWN shows it.
void Ring(lv_obj_t *obj)
{
    lv_group_focus_obj(obj);
    lv_obj_add_state(obj, LV_STATE_FOCUS_KEY);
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

// The words open for reading on page `page`: the ring 6 px, UP and DOWN turn.
void Read(int page)
{
    Ring(P().words.root);
    lv_obj_add_state(P().words.root, LV_STATE_EDITED);
    for (int i = 0; i < page; ++i) {
        uint32_t key = LV_KEY_DOWN;
        lv_obj_send_event(P().words.root, LV_EVENT_KEY, &key);
    }
    Settle();
}

void CloseReading()
{
    lv_obj_remove_state(P().words.root, LV_STATE_EDITED);
    lv_obj_remove_state(P().words.root, LV_STATE_FOCUS_KEY);
    Settle();
}

lv_obj_t *Tile(size_t k) { return widgets::NavFooterTile(P().footer, k); }
std::string ToastWords() { return widgets::ToastNow().words != nullptr ? TextOf(widgets::ToastNow().words) : std::string("(no toast)"); }
bool Ringed(lv_obj_t *o) { return lv_obj_has_state(o, LV_STATE_FOCUS_KEY); }
bool Disabled(lv_obj_t *o) { return lv_obj_has_state(o, LV_STATE_DISABLED); }
// The words of a button, its label.
std::string Label(lv_obj_t *button) { return TextOf(Child(button, 0)); }

// The ink of a part: the box of its black pixels in the saved partial frame, for the checks of what the glass draws.
Box Ink(int x1, int y1, int x2, int y2)
{
    Box ink{x2, y2, x1, y1};
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(nullptr);
    for (int y = y1; y <= y2; ++y) {
        for (int x = x1; x <= x2; ++x) {
            if (!lvgl_display::OneBitWhite(s_l8[y * kW + x], kH - 1 - y, x)) {
                ink.x1 = x < ink.x1 ? x : ink.x1;
                ink.y1 = y < ink.y1 ? y : ink.y1;
                ink.x2 = x > ink.x2 ? x : ink.x2;
                ink.y2 = y > ink.y2 ? y : ink.y2;
            }
        }
    }
    return ink;
}

// A list `route` built over Home, then Open on its `index`th recording across every day: Details is on top of the list.
void OpenIn(const char *route, const widgets::Timeline &(*timeline)(), int index)
{
    CloseOverlays();
    router::PopToRoot();
    Settle();
    router::PushRoute(route);
    Settle();
    lv_obj_t *row = widgets::TimelineRow(timeline(), index);
    lv_group_focus_obj(row);
    Click(row);
    Click(lv_group_get_obj_by_index(G(), 0));
}
const widgets::Timeline &NotesTimeline() { return *folloup::notes::TimelineParts(); }
const widgets::Timeline &TodosTimeline() { return *folloup::todos::TimelineParts(); }
const widgets::Timeline &FollowupsTimeline() { return *folloup::followups::TimelineParts(); }

// The notes and follow-ups on the card afresh, then Open on Notes' `index`th note: the third (note-03) and the ninth (note-09) are audio only.
void OpenNote(int index)
{
    router::PopToRoot();
    Settle();
    SetCard(Card::kNotesFollowups);
    OpenIn("notes", NotesTimeline, index);
}

// Open on Follow-ups' `index`th recording, the card as it stands: the fifth (rec-05) is audio only.
void OpenFollowup(int index) { OpenIn("followups", FollowupsTimeline, index); }

// Open on the `index`th recording of the list on top, as a person does from it: OK on the row, then Open on its sheet.
void OpenAgain(const widgets::Timeline &(*timeline)(), int index)
{
    lv_obj_t *row = widgets::TimelineRow(timeline(), index);
    lv_group_focus_obj(row);
    Click(row);
    Click(lv_group_get_obj_by_index(G(), 0));
}

// A toast on Notes' or To-dos' own screen.
bool ToastOn(lv_obj_t *screen) { return screen != nullptr && widgets::ToastShowing() && lv_obj_get_screen(widgets::ToastNow().box) == screen; }

// A toast on Details' own screen: the one toast of the glass is the covered list's when it was up as Details opened, and is not on show.
bool ToastOnDetails() { return widgets::ToastShowing() && lv_obj_get_screen(widgets::ToastNow().box) == P().root; }

// The words a list row shows (a transcript cut with dots, "Transcribing…", "No transcript"): the row's last child, after its box where it has one (Notes' rows have none).
std::string RowWords(const widgets::Timeline &list, int index)
{
    lv_obj_t *row = widgets::TimelineRow(list, index);
    return TextOf(Child(row, lv_obj_get_child_count(row) - 1));
}
bool StartsWith(const std::string &text, const char *head) { return text.rfind(head, 0) == 0; }

// --- The checks ----------------------------------------------------------------------------------------------------------------------

// The column of a recording with its transcript: the date as the title, the header line `md` under it with the kind's tag at the line's right end, the words `step-gap` under it
// in twelve whole lines, Back `lg` under the words and standing on the footer; no outline round the words, no card.
void TestLayout()
{
    Open("detail-01");
    const fd::Parts p = P();
    Check(router::Depth() == 2 && p.root != nullptr, "Details is on top of Home");
    const Box title = Coords(p.title), tag = Coords(p.line.tag), line = Coords(p.line.root), words = Coords(p.words.frame), back = Coords(p.back);
    Check(TextOf(p.title) == "Today" && title.x1 == 16 && title.y1 == 60 && title.H() == 48, "the title is the date, \"Today\", `md` in at y 60 (" + TextOf(p.title) + " at " + N(title.x1) + ", " + N(title.y1) + ")");
    Check(title.y1 - 44 == dt::kSpacingMd, "the title stands `md` 16 under the status bar");
    Check(!Hidden(p.line.tag) && TextOf(Child(p.line.tag, 0)) == "Idea" && tag.x2 == 463 && tag.y1 == 124 && tag.H() == 32,
          "the tag, Idea, stands at the header line's right end, flush with the column (" + N(tag.x1) + ".." + N(tag.x2) + ")");
    Check(Hidden(p.line.pin), "a recording that is no follow-up shows no pin");
    Check(line.x1 == 16 && line.y1 == 124 && line.W() == 448 && line.H() == 32 && line.y1 - (title.y2 + 1) == dt::kSpacingMd, "the header line stands at (16, 124), 448 by 32, `md` 16 under the title");
    Check(TextOf(p.line.time) == "4:20 PM" && TextOf(p.line.duration) == "4 s", "it reads 4:20 PM and 4 s");
    Check(words.x1 == 16 && words.y1 == 168 && words.W() == 448 && words.H() == 448 && words.y1 - (line.y2 + 1) == dt::kSpacingStepGap,
          "the words stand at (16, 168), 448 by 448, `step-gap` 12 under the line (" + N(words.x1) + ", " + N(words.y1) + ", " + N(words.W()) + " by " + N(words.H()) + ")");
    Check(back.x1 == 16 && back.y1 == 640 && back.W() == 448 && back.H() == 64 && back.y1 - (words.y2 + 1) == dt::kSpacingLg, "Back stands at (16, 640), 448 by 64, `lg` 24 under the words");
    Check(back.y2 + 1 == Coords(p.footer).y1, "Back stands on the footer's room");
    Check(Hidden(p.back_half) && Hidden(p.transcribe) && Hidden(p.empty) && !Hidden(p.back), "a transcript has Back alone: no Transcribe, no empty block");
    Check(Label(p.back) == "Back" && !Disabled(p.back), "Back says Back");
    // Twelve whole lines a page of `title`: the words' box holds 12 × 36 and `sm` 8 round them.
    Check(ui::LineBox(ui::Type::kTitle) == 36 && words.H() == 12 * 36 + 2 * dt::kSpacingSm, "the words are twelve whole lines of `title` on a 36 px line, `sm` round them");
    Check(widgets::TextViewPages(p.words) == 1 && Hidden(p.words.indicator.lane), "a short transcript is one page and shows no lane");
    // No outline and no card: nothing draws the words' edge but the ring.
    const Box edge = Ink(words.x1, words.y1, words.x1 + 6, words.y2);
    Check(edge.x2 < edge.x1 || edge.x1 >= words.x1 + 8, "no line stands round the words at rest (the ring alone shows the view)");
    // The walk: the words, Back, the five tiles; it opens on the words with no ring. Nine stops are made: Back beside Transcribe are away, and the walk skips them.
    Check(lv_group_get_obj_count(G()) == 9, "nine stops are made: the words, the three foot controls (two of them away) and the five tiles (" + N(static_cast<int>(lv_group_get_obj_count(G()))) + ")");
    Check(lv_group_get_obj_by_index(G(), 0) == p.words.root && lv_group_get_obj_by_index(G(), 1) == p.back && lv_group_get_obj_by_index(G(), 2) == p.back_half &&
              lv_group_get_obj_by_index(G(), 3) == p.transcribe,
          "the walk is the words, then Back, Back beside Transcribe, Transcribe");
    for (uint32_t i = 0; i < 5; ++i) {
        Check(lv_group_get_obj_by_index(G(), 4 + i) == Tile(i), "stop " + N(static_cast<int>(4 + i)) + " is footer tile " + N(static_cast<int>(i)));
    }
    Check(lv_group_get_focused(G()) == p.words.root && !Ringed(p.words.root), "Details opens on the words with no ring");
    Check(lv_obj_get_group(p.title) == nullptr && lv_obj_get_group(p.line.tag) == nullptr && lv_obj_get_group(p.line.root) == nullptr && lv_obj_get_group(p.empty) == nullptr,
          "the title, the tag, the header line and the empty block are no stops");
    SaveFrame("i1_transcript");
    Ring(p.back);
    SaveFrame("i1_ring_back");
    Ring(p.words.root);
    SaveFrame("i1_ring_words");
}

// The model refuses an id the card does not hold and a route with no id, and nothing changes on the glass.
void TestRefused()
{
    Open("detail-01");
    const size_t depth = router::Depth();
    Check(router::PushRoute("details", nullptr) == ESP_ERR_INVALID_ARG && router::Depth() == depth, "the route refuses a push with no id");
    Check(router::PushRoute("details", "") == ESP_ERR_INVALID_ARG && router::Depth() == depth, "and an empty id");
    Check(router::PushRoute("details", "no-such-recording") == ESP_ERR_INVALID_ARG && router::Depth() == depth, "and an id the card does not hold");
    Check(!folloup::OpenDetails("no-such-recording") && !folloup::OpenDetails(nullptr), "OpenDetails answers false for both and changes nothing");
    Check(std::string(folloup::Details().item.recording_id) == "detail-01", "the recording on show is as it was");
}

// A long transcript pages: whole pages of twelve lines, the last line of one the first of the next, the lane inside the ring, OK to open it for reading and UP and DOWN to turn.
void TestReading()
{
    Open("detail-02");
    const int pages = widgets::TextViewPages(P().words);
    std::printf("details test: the long transcript runs to %d pages (twelve lines, 23 characters a line)\n", pages);
    Check(pages >= 2, "a long transcript pages: it runs to " + N(pages) + " pages");
    Check(widgets::TextViewPage(P().words) == 0, "it opens on page 1");
    Check(P().words.indicator.lane != nullptr && !Hidden(P().words.indicator.lane), "a transcript of more than a page shows its lane");
    const Box lane = Coords(P().words.indicator.lane), frame = Coords(P().words.frame);
    Check(lane.x2 <= frame.x2 - 4 && lane.x1 > frame.x2 - 20, "the lane stands inside the ring's right edge (" + N(lane.x1) + " to " + N(lane.x2) + " of " + N(frame.x2) + ")");
    Ring(P().words.root);
    SaveFrame("i2_ring");
    Read(0);
    Check(lv_obj_has_state(P().words.root, LV_STATE_EDITED), "OK opens the words for reading");
    SaveFrame("i2_read1");
    Read(1);
    Check(widgets::TextViewPage(P().words) == 1, "DOWN while reading turns to page 2");
    SaveFrame("i2_read2");
    uint32_t up = LV_KEY_UP;
    lv_obj_send_event(P().words.root, LV_EVENT_KEY, &up);
    Settle();
    Check(widgets::TextViewPage(P().words) == 0, "UP turns back to page 1");
    for (int i = 0; i < pages + 2; ++i) {
        uint32_t down = LV_KEY_DOWN;
        lv_obj_send_event(P().words.root, LV_EVENT_KEY, &down);
    }
    Settle();
    Check(widgets::TextViewPage(P().words) == pages - 1, "DOWN past the last page stays on it");
    SaveFrame("i2_last");
    CloseReading();
    Check(!lv_obj_has_state(P().words.root, LV_STATE_EDITED), "OK again closes it");
    Check(Coords(P().back).y1 == 640 && Coords(P().words.frame).y1 == 168, "nothing else moves while the words are read");
}

// Audio only: the star over "No transcript yet" in the words' place, Back beside Transcribe, the walk and where it opens.
void TestAudioOnly()
{
    Open("detail-03");
    const fd::Parts p = P();
    Check(Hidden(p.words.frame) && !Hidden(p.empty) && TextOf(p.empty_words) == "No transcript yet", "audio only: the words give way to the empty block, \"No transcript yet\" (" + TextOf(p.empty_words) + ")");
    const Box empty = Coords(p.empty), star = Coords(Child(p.empty, 0)), words = Coords(p.empty_words);
    Check(empty.x1 == 16 && empty.y1 == 168 && empty.W() == 448 && empty.H() == 448, "the block stands where the words did");
    const int stack = star.H() + dt::kSpacingStepGap + words.H();
    Check(star.H() == 56 && star.y1 - empty.y1 == (448 - stack) / 2 && words.y1 - (star.y2 + 1) == dt::kSpacingStepGap, "the star 56 square, `step-gap` over the line, the stack centred in the block (star " + N(star.y1) + ".." + N(star.y2) + ", line " + N(words.y1) + ".." + N(words.y2) +
              ", block " + N(empty.y1) + ", stack " + N(stack) + ")");
    Check(Coords(p.line.glyph).x1 >= Coords(p.line.root).x1 && Coords(p.line.glyph).x2 < Coords(p.line.root).x1 + 32 && TextOf(p.line.time) == "4:20 PM",
          "the header line holds the glyph, the time and the length (" + N(Coords(p.line.glyph).x1) + " against " + N(Coords(p.line.root).x1) + ", " + TextOf(p.line.time) + ")");
    const Box back = Coords(p.back_half), tr = Coords(p.transcribe);
    Check(!Hidden(p.back_half) && !Hidden(p.transcribe) && Hidden(p.back), "Back and Transcribe stand beside each other");
    Check(back.x1 == 16 && back.W() == 216 && tr.x1 == 248 && tr.W() == 216 && tr.x1 - (back.x2 + 1) == dt::kSpacingMd && back.y1 == 640 && tr.y1 == 640 && back.H() == 64,
          "216 wide each, `md` 16 apart, in Back's place (" + N(back.x1) + ".." + N(back.x2) + ", " + N(tr.x1) + ".." + N(tr.x2) + ")");
    Check(Label(p.transcribe) == "Transcribe" && Label(p.back_half) == "Back" && !Disabled(p.transcribe), "Transcribe says Transcribe and is enabled");
    Check(lv_group_get_obj_count(G()) == 9 && lv_group_get_obj_by_index(G(), 0) == p.words.root, "the walk keeps its nine slots, the words first");
    Check(lv_group_get_focused(G()) == p.transcribe && !Ringed(p.transcribe), "audio only opens on Transcribe with no ring");
    // Focus never rests on the hidden words: DOWN from the first tile and UP reach the buttons.
    lv_group_focus_obj(Tile(0));
    lv_group_focus_prev(G());
    Settle();
    Check(lv_group_get_focused(G()) == p.transcribe, "UP from the first tile reaches Transcribe");
    lv_group_focus_prev(G());
    Settle();
    Check(lv_group_get_focused(G()) == p.back_half, "UP again reaches Back");
    lv_group_focus_prev(G());
    Settle();
    Check(lv_group_get_focused(G()) == Tile(4), "UP again skips the hidden words and Back alone and wraps to the last tile");
    Ring(p.transcribe);
    SaveFrame("i3_audio");
    Ring(p.back_half);
    SaveFrame("i3_ring_back");
}

// Back pops to the list; the recording keeps nothing.
void TestBack()
{
    Open("detail-01");
    Click(P().back);
    Check(router::Depth() == 1, "Back goes to the screen under Details");
    Open("detail-03");
    Click(P().back_half);
    Check(router::Depth() == 1, "Back beside Transcribe does the same");
}

// Transcribe: the wait toast with Transcribe disabled and the focus waiting on Back, then each outcome once.
void TestTranscribe()
{
    Open("detail-03");
    const int ok0 = s_success, bad0 = s_error;
    Ring(P().transcribe);
    Click(P().transcribe);
    Check(folloup::Details().transcribe.phase == folloup::TranscribePhase::kStarted, "Transcribe starts the request");
    Check(world::transcription_in_flight && world::transcribing_id == "detail-03", "the session began the recording's transcription");
    Check(widgets::ToastShowing() && ToastWords() == "Transcribing\xE2\x80\xA6" && s_success == ok0 && s_error == bad0, "the wait toast says Transcribing\xE2\x80\xA6, with no sound");
    Check(Disabled(P().transcribe), "Transcribe is disabled while the transcription runs");
    Check(widgets::DisabledReason(P().transcribe) == widgets::ToastNow().words, "its reason is the wait toast's words");
    Check(lv_group_get_focused(G()) == P().back_half, "the focus waits on Back beside it");
    const Box toast = Coords(widgets::ToastNow().box), back = Coords(P().back_half);
    Check(toast.x1 == 16 && toast.W() == 448 && toast.H() == 64 && toast.y2 == back.y2, "the toast stands over the foot, 448 wide, its foot on Back's (" + N(toast.y1) + ".." + N(toast.y2) + ")");
    Check(lv_obj_get_group(widgets::ToastNow().box) == nullptr, "the toast is no stop");
    Check(!Ringed(P().back_half), "the ring is off Back while the toast covers it, and the focus stays");
    SaveFrame("i3_wait");
    KeyDown();
    Check(widgets::ToastShowing() && ToastWords() == "Transcribing\xE2\x80\xA6", "a press leaves the wait up");
    Check(!folloup::StartDetailsTranscription(), "a second request is refused while one runs");
    // The outcome lands: the transcript, Back alone, the focus on Back.
    TranscriptionEnds(kShort);
    Check(ToastWords() == "Transcript saved" && s_success == ok0 + 1, "the toast says Transcript saved, with the success sound (" + ToastWords() + ")");
    Check(!Hidden(P().words.frame) && Hidden(P().empty) && TextOf(P().words.label) == kShort, "the transcript is in the words' place");
    Check(world::listing[2].snippet == kShort, "and beside the recording on the card");
    Check(!Hidden(P().back) && Hidden(P().back_half) && Hidden(P().transcribe) && Coords(P().back).W() == 448, "Back stands alone, full width");
    Check(lv_group_get_focused(G()) == P().words.root && Ringed(P().words.root), "the focus moves to the words, with the ring on them, as the approved draw has it");
    Check(!Ringed(P().back), "and not on Back");
    Check(TextOf(P().line.time) == "4:20 PM" && !Hidden(P().line.glyph), "the header line says it has a transcript now");
    SaveFrame("i3_saved");
    KeyDown();
    Check(!widgets::ToastShowing(), "the next press takes the outcome away");
    // A failure: Transcribe enabled again, the focus back on it.
    Open("detail-03");
    Ring(P().transcribe);
    Click(P().transcribe);
    TranscriptionEnds("");
    Check(ToastWords() == "Couldn\xE2\x80\x99t transcribe. Try again." && s_error == bad0 + 1, "a failure's toast says Couldn\xE2\x80\x99t transcribe. Try again., with the error sound (" + ToastWords() + ")");
    Check(!Disabled(P().transcribe) && !Hidden(P().empty) && TextOf(P().empty_words) == "No transcript yet", "Transcribe is enabled again and the page still says No transcript yet");
    Check(lv_group_get_focused(G()) == P().transcribe, "the focus is back on Transcribe, where it was");
    Check(widgets::DisabledReason(P().transcribe) == nullptr, "and it has no reason");
    SaveFrame("i3_failed");
    KeyDown();
    Check(!widgets::ToastShowing(), "the next press takes the error away");
    Click(P().transcribe);
    Check(ToastWords() == "Transcribing\xE2\x80\xA6" && Disabled(P().transcribe), "Try again: Transcribe asks once more, and the wait toast replaces the error");
    TranscriptionEnds("");  // the second try fails too, told here: no request runs into the next test
}

// LVGL's clock run on by `ms`, its timers with it.
void WaitMs(uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 20) {
        s_ms += 20;
        lv_timer_handler();
    }
    lv_obj_update_layout(lv_screen_active());
}

// A finger lands on `obj` and lifts: the two reads the router's touch hook sees, as the shell feeds them.
void TouchOn(lv_obj_t *obj)
{
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    for (const bool down : {true, false}) {
        lv_indev_data_t data{};
        data.state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
        data.point = {(a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2};
        s_touch_hook(nullptr, &data);
    }
}

// Transcribe pressed by the buttons, the ring on it, a press during the wait or none, and the transcription failed: the error stands over the foot with the focus
// back on Transcribe, no ring, and the ring owed to it.
void FailTranscribeByKeys(const std::string &what, bool press_in_wait)
{
    Open("detail-03");
    KeyDown();  // the buttons are the input
    Ring(P().transcribe);
    Click(P().transcribe);
    if (press_in_wait) {
        KeyDown();  // the ring shows on the parked Back, over which the wait stands
    }
    TranscriptionEnds("");
    Check(ToastWords() == "Couldn\xE2\x80\x99t transcribe. Try again." && lv_group_get_focused(G()) == P().transcribe && !Ringed(P().transcribe) &&
              widgets::ToastHoldsRing(P().transcribe),
          what + "the error stands over the foot, the focus back on Transcribe, with no ring and the ring owed to it");
}

// The error toast over the Transcribe the focus came back to: when it goes, by its 5 s or by a press, the ring is back on Transcribe if the buttons were the input, and
// after a finger none shows (FOLLOUP_UI_PORT §5; DESIGN → Components → The kit → Toast).
void TestTranscribeRingBack()
{
    for (const bool press_in_wait : {false, true}) {
        const std::string in_wait = press_in_wait ? ", a press in the wait" : "";
        FailTranscribeByKeys("by its 5 s" + in_wait + ": ", press_in_wait);
        WaitMs(dt::kMotionToastDwellDelayMs);
        Check(!widgets::ToastShowing() && lv_group_get_focused(G()) == P().transcribe && Ringed(P().transcribe),
              "by its 5 s" + in_wait + ": the error leaves by itself and the ring is back on Transcribe");
        FailTranscribeByKeys("by a press" + in_wait + ": ", press_in_wait);
        KeyDown();
        Check(!widgets::ToastShowing() && lv_group_get_focused(G()) == P().transcribe && Ringed(P().transcribe),
              "by a press" + in_wait + ": the press takes the error and the ring is back on Transcribe");
    }
    // A finger: Transcribe tapped, the failure, the 5 s: no ring anywhere.
    Open("detail-03");
    TouchOn(P().transcribe);
    lv_group_focus_obj(P().transcribe);  // a finger's focus, never ringed
    Click(P().transcribe);
    TranscriptionEnds("");
    Check(widgets::ToastShowing() && !Ringed(P().transcribe), "a finger: the error stands, no ring");
    WaitMs(dt::kMotionToastDwellDelayMs);
    Check(!widgets::ToastShowing() && lv_group_get_focused(G()) == P().transcribe && !Ringed(P().transcribe),
          "a finger: the error leaves at 5 s and no ring comes back");
}

// Gemini's limit takes three lines, and an outcome is told once: a screen built again after it shows nothing.
void TestTranscribeLimit()
{
    Open("detail-03");
    const int bad0 = s_error;
    Click(P().transcribe);
    TranscriptionEnds("", kLimit);
    Check(widgets::ToastNow().box != nullptr && Coords(widgets::ToastNow().box).H() == 128 && s_error == bad0 + 1, "Gemini\xE2\x80\x99s limit takes three lines, 128 px, with the error sound");
    Check(ToastWords() == "Couldn\xE2\x80\x99t transcribe: Gemini\xE2\x80\x99s at its limit. Try later.", "and says so (" + ToastWords() + ")");
    SaveFrame("i3_limit");
    // News once: built again after the outcome, Details shows nothing and sounds nothing.
    router::PopToRoot();
    Settle();
    router::PushRoute("details", "detail-03");
    Settle();
    Check(!widgets::ToastShowing() && s_error == bad0 + 1, "a screen built again after the outcome shows no toast and sounds nothing");
    // An end the session is not waiting on lands nothing: no request is in flight once it ended.
    TranscriptionEnds(kShort);
    Check(!widgets::ToastShowing() && Hidden(P().words.frame) && world::listing[2].snippet.empty(), "no transcription is in flight once it ended: a stray end lands nothing");
}

// The request is the list's, not the Open's (FOLLOUP_UI_PORT §13): Transcribe on a recording opened from Notes starts Notes' request, so Back shows its wait on the list; Open again
// finds it still running, its wait on screen, a second press refused; an outcome that lands while Notes is on top is told there, once, and Details opened after tells nothing.
void TestRequestSurvivesBack()
{
    OpenNote(2);
    Click(P().transcribe);
    Check(router::Depth() == 3 && P().root != nullptr && widgets::ToastShowing() && ToastWords() == "Transcribing\xE2\x80\xA6", "Transcribe on Notes' audio-only note-03 shows Details with the wait toast");
    Check(Disabled(P().transcribe) && lv_group_get_focused(G()) == P().back_half, "Transcribe is disabled and the focus waits on Back");
    Check(folloup::Notes().transcribe.phase == folloup::TranscribePhase::kStarted && !folloup::Notes().transcribe.after_save &&
              folloup::Details().transcribe.generation == folloup::Notes().transcribe.generation && folloup::RunningTranscription() == folloup::TranscribeOwner::kNotes,
          "Details has the list's request: Notes' own, no save's");
    const std::string id = folloup::Details().item.recording_id;
    const uint32_t generation = folloup::Details().transcribe.generation;
    Click(P().back);
    Check(router::Depth() == 2 && ToastOn(folloup::notes::Root()) && ToastWords() == "Transcribing\xE2\x80\xA6" && RowWords(NotesTimeline(), 2) == "Transcribing\xE2\x80\xA6",
          "Back returns to Notes, which shows the wait on the list, the row saying Transcribing\xE2\x80\xA6");
    OpenAgain(NotesTimeline, 2);
    Check(P().root != nullptr && ToastOnDetails() && ToastWords() == "Transcribing\xE2\x80\xA6" && Disabled(P().transcribe),
          "Open again while the request lasts: the wait is back and Transcribe is disabled");
    Check(!folloup::StartDetailsTranscription() && folloup::Details().transcribe.generation == generation, "a second Transcribe is refused: one request at a time");
    // The outcome lands while Notes is on top: Notes tells it.
    Click(P().back);
    const int ok0 = s_success;
    TranscriptionEnds(kCompost);
    Check(!world::transcription_in_flight && s_success == ok0 + 1 && ToastOn(folloup::notes::Root()) && ToastWords() == "Transcript saved" &&
              StartsWith(RowWords(NotesTimeline(), 2), "Order the compost"),
          "the transcription lands while Notes is on top: told there, once, and the row has the transcript");
    OpenAgain(NotesTimeline, 2);
    Check(!ToastOnDetails() && s_success == ok0 + 1 && !Hidden(P().words.frame) && Hidden(P().empty), "Details opened after shows the transcript and tells nothing: the list told it");
    Click(P().back);
    Check(ToastWords() != "Transcribing\xE2\x80\xA6" && s_success == ok0 + 1, "back on Notes, nothing is told again and no wait shows");
    const folloup::FollowupItem &row = folloup::Notes().list.days[0].items[2];
    Check(std::string(row.recording_id) == id && !row.audio_only && row.body == folloup::FollowupBody::kTranscript, "the list's row follows: it has the transcript");
}

// The list's request is told in the list's words (FOLLOUP_UI_PORT §11, §12): a failure says "Couldn't transcribe. Try again." — never a save's "Saved, no transcript" — and
// Gemini's limit says so; Details opened from elsewhere on a recording whose transcription runs follows it, its wait shown and Transcribe disabled.
void TestListTellsOutcome()
{
    OpenNote(2);
    Click(P().transcribe);
    Click(P().back);
    const int bad0 = s_error;
    TranscriptionEnds("");
    Check(ToastOn(folloup::notes::Root()) && ToastWords() == "Couldn\xE2\x80\x99t transcribe. Try again." && s_error == bad0 + 1 && RowWords(NotesTimeline(), 2) == "No transcript",
          "Notes: a failure of its request is told on the list as Couldn\xE2\x80\x99t transcribe. Try again. (" + ToastWords() + ")");
    router::PopToRoot();
    Settle();
    SetCard(Card::kNotesTodos);
    OpenIn("todos", TodosTimeline, 3);
    Click(P().transcribe);
    Check(folloup::RunningTranscription() == folloup::TranscribeOwner::kTodos, "To-dos: Transcribe on todo-04 starts To-dos' request");
    Click(P().back);
    Check(ToastOn(folloup::todos::Root()) && ToastWords() == "Transcribing\xE2\x80\xA6", "Back: the wait on To-dos");
    TranscriptionEnds("", kLimit);
    Check(ToastOn(folloup::todos::Root()) && ToastWords() == "Couldn\xE2\x80\x99t transcribe: Gemini\xE2\x80\x99s at its limit. Try later." && s_error == bad0 + 2,
          "To-dos: Gemini\xE2\x80\x99s limit is told on the list in the list\xE2\x80\x99s words (" + ToastWords() + ")");
    // Details pushed with no list (a bench word's push) on a note whose list request runs: it follows that request, its wait shown, Transcribe disabled with no busy line.
    OpenNote(2);
    Click(P().transcribe);
    router::PopToRoot();
    Settle();
    router::PushRoute("details", "note-03");
    Settle();
    Check(ToastOnDetails() && ToastWords() == "Transcribing\xE2\x80\xA6" && Disabled(P().transcribe) && !folloup::Details().other_busy &&
              folloup::Details().transcribe.phase == folloup::TranscribePhase::kStarted,
          "Details opened from no list on a note whose list request runs: the wait, Transcribe disabled, no busy line");
    const int ok0 = s_success;
    TranscriptionEnds(kCompost);
    Check(ToastOnDetails() && ToastWords() == "Transcript saved" && s_success == ok0 + 1 && !Hidden(P().words.frame), "its outcome is told on Details, and the transcript shows");
}

// Details owns the toast callback while it is on top: an outcome told on Details, then a press, leaves the covered Notes alone and the ring and the focus on Details.
void TestNotesCallbackStaysAway()
{
    OpenNote(2);
    Click(P().transcribe);
    Check(P().root != nullptr && ToastWords() == "Transcribing\xE2\x80\xA6", "note-03 transcribing shows the wait");
    TranscriptionEnds(kCompost);
    Check(ToastWords() == "Transcript saved", "the outcome lands on Details");
    KeyDown();
    Check(!widgets::ToastShowing(), "the next press takes it away, and the covered Notes tells nothing on Details' screen");
    Check(folloup::notes::Root() != nullptr && lv_obj_get_screen(lv_group_get_focused(G())) == P().root, "the focus stays on Details");
}

// Back from Details: the list's rows follow the model at once, so a transcript made on Details shows in its row with no other change, in To-dos and in Follow-ups, the focus
// staying on the recording's row.
void TestRowsFollowOnBack()
{
    router::PopToRoot();
    Settle();
    SetCard(Card::kNotesTodos);
    router::PushRoute("todos");
    Settle();
    lv_group_focus_obj(widgets::TimelineRow(TodosTimeline(), 3));
    SaveFrame("list_todos_before");  // the list as it stands before Open, for the gate-2 sheet of the row refreshed
    OpenIn("todos", TodosTimeline, 3);
    Click(P().transcribe);
    TranscriptionEnds(kCompost);
    Click(P().back);
    Check(router::Depth() == 2 && StartsWith(RowWords(TodosTimeline(), 3), "Order the compost"), "To-dos: Back shows the new transcript in the row (" + RowWords(TodosTimeline(), 3) + ")");
    Check(lv_group_get_focused(G()) == widgets::TimelineRow(TodosTimeline(), 3) && !widgets::ToastShowing(), "the focus is on that row, and the outcome Details told is not told again");
    SaveFrame("list_todos_after_back");
    router::PopToRoot();
    Settle();
    SetCard(Card::kNotesFollowups);
    OpenFollowup(4);
    Check(router::Depth() == 3 && TextOf(P().words.label).empty() && RowWords(FollowupsTimeline(), 4) == "No transcript", "Follow-ups: the audio-only rec-05 opens with no transcript, its row saying so");
    Click(P().transcribe);
    TranscriptionEnds(kShort);
    Click(P().back);
    Check(StartsWith(RowWords(FollowupsTimeline(), 4), "Send Maya the") && lv_group_get_focused(G()) == widgets::TimelineRow(FollowupsTimeline(), 4),
          "Follow-ups: Back shows the transcript in the row, the focus on it (" + RowWords(FollowupsTimeline(), 4) + ")");
}

// A running wait comes back on the list after Back, with the row saying Transcribing…; the request is the list's own, so Details and the list tell one request, and an outcome
// told on Details is not told again by the list.
void TestWaitComesBack()
{
    OpenNote(2);
    Click(P().transcribe);
    Click(P().back);
    Check(router::Depth() == 2 && ToastOn(folloup::notes::Root()) && ToastWords() == "Transcribing\xE2\x80\xA6", "Notes: Back with the request running shows the wait on the list");
    Check(RowWords(NotesTimeline(), 2) == "Transcribing\xE2\x80\xA6", "and the row says Transcribing\xE2\x80\xA6");
    SaveFrame("list_n5_wait_after_back");
    TranscriptionEnds(kCompost);
    Check(StartsWith(RowWords(NotesTimeline(), 2), "Order the compost") && ToastWords() == "Transcript saved", "the outcome lands in Notes' row while Notes is on top, and Notes tells it");
    router::PopToRoot();
    Settle();
    SetCard(Card::kNotesTodos);
    OpenIn("todos", TodosTimeline, 3);
    Click(P().transcribe);
    Check(folloup::Details().transcribe.generation == folloup::Todos().transcribe.generation && folloup::Todos().transcribe.phase == folloup::TranscribePhase::kStarted &&
              ToastWords() == "Transcribing\xE2\x80\xA6",
          "To-dos: Details has the list's request");
    Click(P().back);
    Check(ToastOn(folloup::todos::Root()) && ToastWords() == "Transcribing\xE2\x80\xA6" && RowWords(TodosTimeline(), 3) == "Transcribing\xE2\x80\xA6", "Back: the wait and the row come back");
    // The outcome told on Details is the list's too: the list says nothing more.
    OpenAgain(TodosTimeline, 3);
    Check(ToastWords() == "Transcribing\xE2\x80\xA6", "Open again: the wait is back");
    TranscriptionEnds(kCompost);
    Check(ToastWords() == "Transcript saved" && folloup::Details().transcribe.phase == folloup::TranscribePhase::kSucceeded && folloup::Details().transcribe.told,
          "the outcome lands on Details, told");
    Click(P().back);
    Check(!widgets::ToastShowing() && StartsWith(RowWords(TodosTimeline(), 3), "Order the compost"), "Back: no toast, the row has the transcript");
}

// Follow-ups' recordings keep Details' own request: Back and Open find it running, a failure lands once and returns the row, and a told outcome never shows the wait again.
void TestFollowupsOwnRequest()
{
    router::PopToRoot();
    Settle();
    SetCard(Card::kNotesFollowups);
    OpenFollowup(4);
    Click(P().transcribe);
    const uint32_t generation = folloup::Details().transcribe.generation;
    Check(folloup::RunningTranscription() == folloup::TranscribeOwner::kDetails && folloup::Todos().transcribe.phase != folloup::TranscribePhase::kStarted,
          "rec-05, a to-do opened from Follow-ups: Details' own request, not To-dos' though To-dos lists it too");
    Click(P().back);
    Check(RowWords(FollowupsTimeline(), 4) == "Transcribing\xE2\x80\xA6", "Follow-ups: Back shows the row Transcribing\xE2\x80\xA6");
    OpenAgain(FollowupsTimeline, 4);
    Check(ToastWords() == "Transcribing\xE2\x80\xA6" && Disabled(P().transcribe) && folloup::Details().transcribe.generation == generation && !folloup::StartDetailsTranscription(),
          "Open again: the wait is back, Transcribe disabled and a second request refused");
    TranscriptionEnds("");
    Check(ToastWords() == "Couldn\xE2\x80\x99t transcribe. Try again." && !Disabled(P().transcribe), "a failure lands: told, and Transcribe is enabled again");
    Click(P().back);
    Check(RowWords(FollowupsTimeline(), 4) == "No transcript", "Back: the row says No transcript again");
    OpenAgain(FollowupsTimeline, 4);
    Check(!widgets::ToastShowing() && !Disabled(P().transcribe) && folloup::Details().transcribe.phase == folloup::TranscribePhase::kIdle,
          "Open after the failure was told: no wait, no news, and no request: the told outcome is over");
    // Another audio-only follow-up with no request running opens quiet: a live row says Transcribing… only while its request runs.
    Click(P().back);
    router::PushRoute("details", "rec-09");
    Settle();
    Check(!widgets::ToastShowing() && !Disabled(P().transcribe) && folloup::Details().transcribe.phase == folloup::TranscribePhase::kIdle && RowWords(FollowupsTimeline(), 7) == "No transcript",
          "rec-09, no request running: no wait, Transcribe enabled");
}

// One request runs at a time: Transcribe on another recording waits, says why and shows no wait of its own; the news is for the recording on show; its end gives Transcribe back.
void TestOtherRecordingBusy()
{
    OpenNote(2);  // note-03's transcription runs
    Click(P().transcribe);
    Click(P().back);
    OpenIn("notes", NotesTimeline, 8);  // note-09 is audio only
    Check(std::string(folloup::Details().item.recording_id) == "note-09", "Open on Notes' ninth note shows note-09");
    Check(!ToastOnDetails() && Disabled(P().transcribe) && folloup::Details().transcribe.phase == folloup::TranscribePhase::kIdle, "another recording's request: no wait on Details, Transcribe disabled");
    Check(folloup::Details().other_busy && TextOf(P().empty_words) == "Another recording is being transcribed. Try again when it\xE2\x80\x99s done." && widgets::DisabledReason(P().transcribe) == P().empty_words,
          "the line says why, as Transcribe's reason");
    Check(!folloup::StartDetailsTranscription(), "the guard is global: a second request is refused");
    TranscriptionEnds(kCompost);
    Check(!ToastOnDetails() && !Disabled(P().transcribe) && TextOf(P().empty_words) == "No transcript yet", "its end is no news here: Transcribe is back, and Details says nothing");
    // note-09's own request, then a recording with its transcript opened: nothing of the request on Details.
    Click(P().transcribe);
    Click(P().back);
    OpenIn("notes", NotesTimeline, 0);
    Check(!Hidden(P().words.frame) && !ToastOnDetails(), "a recording with a transcript shows no wait for another's request");
    const int ok0 = s_success;
    Check(folloup::TranscriptionRunning(), "the request runs while another recording is on show");
    TranscriptionEnds(kCompost);
    Check(!folloup::TranscriptionRunning() && !ToastOnDetails() && s_success == ok0, "its end lands once, and nothing of it on Details");
    TranscriptionEnds(kCompost);
    Check(!ToastOnDetails() && s_success == ok0, "a second end lands nothing");
    // A Follow-ups recording opened next has no request running.
    router::PopToRoot();
    Settle();
    SetCard(Card::kNotesFollowups);
    OpenFollowup(0);
    Check(!folloup::TranscriptionRunning() && TextOf(P().words.label) == kMaya, "a Follow-ups recording opened with no request running lands nothing and shows its words");
}

// One request runs at a time across the lists: a Follow-ups recording's request holds a note's Transcribe back with the busy line, and a note's request holds a Follow-ups recording's.
void TestOneRequestAcrossOwners()
{
    const char *busy = "Another recording is being transcribed. Try again when it\xE2\x80\x99s done.";
    router::PopToRoot();
    Settle();
    SetCard(Card::kNotesFollowups);
    OpenFollowup(4);
    Click(P().transcribe);
    Click(P().back);
    OpenIn("notes", NotesTimeline, 2);  // note-03: audio only, nothing under way for it
    Check(Disabled(P().transcribe) && folloup::Details().other_busy && TextOf(P().empty_words) == busy && !ToastOnDetails() && !folloup::StartDetailsTranscription(),
          "a Follow-ups request running: a note's Transcribe is disabled with the busy line, and a request is refused");
    Check(Coords(P().empty_words).H() == 3 * 32 && lv_group_get_focused(G()) == P().back_half && !Ringed(P().back_half), "the busy line takes three lines of `caption`, and Details opens on Back with no ring");
    SaveFrame("o4_other_busy");
    TranscriptionEnds("");  // rec-05's ends while note-03 is on show
    OpenNote(2);  // note-03 transcribing
    Click(P().transcribe);
    Click(P().back);
    OpenFollowup(4);
    Check(Disabled(P().transcribe) && folloup::Details().other_busy && TextOf(P().empty_words) == busy && !folloup::StartDetailsTranscription(),
          "a note's request running: a Follow-ups recording's Transcribe is disabled with the busy line, and a request is refused");
    TranscriptionEnds(kCompost);
    Check(!Disabled(P().transcribe) && TextOf(P().empty_words) == "No transcript yet", "when the note's request ends, Transcribe is enabled again");
}

// A request ended and not yet told is kept for the screen that tells it: an Open on another recording starts none of its own and leaves it.
void TestUntoldOutcomeKept()
{
    router::PopToRoot();  // no Details on the glass: nobody to tell the outcome
    Settle();
    SetCard(Card::kNotesFollowups);
    Check(folloup::OpenDetails("rec-05") && folloup::StartDetailsTranscription(), "rec-05's request starts");
    TranscriptionEnds("");
    Check(!folloup::TranscriptionRunning(), "and fails with nobody to tell it");
    Check(folloup::OpenDetails("rec-09") && folloup::Details().transcribe.phase == folloup::TranscribePhase::kIdle, "rec-09 starts no request while an outcome waits to be told");
    Check(folloup::OpenDetails("rec-05") && folloup::Details().transcribe.phase == folloup::TranscribePhase::kFailed && !folloup::Details().transcribe.told, "and rec-05's outcome is still there, untold");
}

// A list's outcome nobody has seen is kept when a newer request starts on that list (the person, 2026-12-29: "Keep it
// until shown"; FOLLOUP_UI_PORT §11): note-03's lands while note-09 is on Details, note-09's Transcribe starts Notes'
// request, and Back shows note-03's outcome first, once, then note-09's wait when that toast goes.
void TestHeldOutcomeToldFirst()
{
    OpenNote(2);
    Click(P().transcribe);
    Click(P().back);
    OpenAgain(NotesTimeline, 8);  // note-09, audio only
    Check(std::string(folloup::Details().item.recording_id) == "note-09" && folloup::Details().other_busy,
          "note-09 on Details while note-03's request runs");
    TranscriptionEnds(kCompost);
    Check(!ToastOnDetails() && folloup::Notes().transcribe.phase == folloup::TranscribePhase::kSucceeded &&
              !folloup::Notes().transcribe.told,
          "note-03's outcome lands while Details is on top: no news there, and Notes has not told it");
    Click(P().transcribe);
    Check(folloup::RunningTranscription() == folloup::TranscribeOwner::kNotes &&
              folloup::Details().transcribe.phase == folloup::TranscribePhase::kStarted && ToastOnDetails() &&
              ToastWords() == "Transcribing\xE2\x80\xA6",
          "note-09's Transcribe starts Notes' request, its wait on Details");
    Check(folloup::Notes().transcribe.phase == folloup::TranscribePhase::kSucceeded &&
              !folloup::Notes().transcribe.told,
          "and note-03's outcome is held for Notes, not replaced");
    const int ok0 = s_success;
    Click(P().back);
    Check(ToastOn(folloup::notes::Root()) && ToastWords() == "Transcript saved" && s_success == ok0 + 1,
          "Back: Notes tells note-03's outcome first, once");
    for (int i = 0; i < 40; ++i) {  // past the outcome's 5 s
        Settle();
    }
    Check(ToastOn(folloup::notes::Root()) && ToastWords() == "Transcribing\xE2\x80\xA6" && s_success == ok0 + 1 &&
              RowWords(NotesTimeline(), 8) == "Transcribing\xE2\x80\xA6",
          "when that toast goes, note-09's wait shows, and nothing is told twice (" + ToastWords() + ")");
    TranscriptionEnds(kCompost);
    Check(ToastWords() == "Transcript saved" && s_success == ok0 + 2 &&
              folloup::Notes().transcribe.phase == folloup::TranscribePhase::kSucceeded,
          "note-09's outcome is told on Notes when it lands");
}

constexpr const char *kFailedWords = "Couldn\xE2\x80\x99t transcribe. Try again.";

// Notes' held outcome: note-03's lands while Details is on top, then note-09's Transcribe starts Notes' request, which
// holds it. Details on note-09 is left on top. `land_newer` goes Home instead and lands note-09's there too, a failure
// nobody sees, so Notes has two outcomes unseen.
void HoldNote03(bool land_newer)
{
    OpenNote(2);  // note-03, audio only
    Click(P().transcribe);
    Click(P().back);
    OpenAgain(NotesTimeline, 8);  // note-09, audio only
    TranscriptionEnds(kCompost);
    Click(P().transcribe);
    if (land_newer) {
        router::PopToRoot();
        Settle();
        TranscriptionEnds("");
    }
}

// Long enough for an outcome's 5 s to run out.
void PastDwell()
{
    for (int i = 0; i < 40; ++i) {
        Settle();
    }
}

// A save starts Notes' request while Notes holds an outcome nobody has seen: the outcome is held, the save's own news
// is told where it lands and marks only its own request, and Notes tells the older outcome when it is next shown
// (FOLLOUP_UI_PORT §11).
// note-03's transcription fails with Notes gone, so Notes has not told it; then a Note is saved on Home, which starts
// Notes' request for it.
void SaveNoteOverUntoldFailure()
{
    OpenNote(2);  // note-03, audio only
    Click(P().transcribe);
    router::PopToRoot();
    Settle();
    TranscriptionEnds("");
    Check(folloup::Notes().transcribe.phase == folloup::TranscribePhase::kFailed && !folloup::Notes().transcribe.told,
          "note-03's failure lands with Notes gone: Notes has not told it");
    world::tag_writes_card = true;
    world::tag_transcribes = true;
    folloup::record::Begin();
    Settle();
    s_ms += 2840;
    world::session.duration_ms = 3000;
    world::session.last_error_code = "";
    world::session.phase = recording_session_service::Phase::kAwaitingTagSelection;
    folloup::record::End();
    Settle();
    Check(widgets::SelectSheetOpen(), "the save sheet opens over Home");
    Click(lv_group_get_obj_by_index(G(), 0));  // Note
    world::DrawFrame();                         // "Saving…" is on the glass: the write runs
    Settle();
    world::tag_writes_card = false;
    world::tag_transcribes = false;
    Check(folloup::RunningTranscription() == folloup::TranscribeOwner::kNotes,
          "the saved note's transcription runs, Notes' request");
    Check(folloup::Notes().transcribe.phase == folloup::TranscribePhase::kFailed &&
              std::string(folloup::Notes().transcribe.recording_id) == "note-03" && !folloup::Notes().transcribe.told,
          "the save holds note-03's failure for Notes, not replaced");
}

void TestSaveHoldsOutcome()
{
    SaveNoteOverUntoldFailure();
    const int ok0 = s_success, bad0 = s_error;
    TranscriptionEnds(kCompost);
    Check(ToastWords() == "Transcript saved" && s_success == ok0 + 1,
          "the save's outcome is told on Home (" + ToastWords() + ")");
    Check(folloup::Notes().transcribe.phase == folloup::TranscribePhase::kFailed &&
              std::string(folloup::Notes().transcribe.recording_id) == "note-03" && !folloup::Notes().transcribe.told,
          "and telling it marks only the save's own request: note-03's failure still waits for Notes");
    PastDwell();
    router::PushRoute("notes");
    Settle();
    Check(ToastOn(folloup::notes::Root()) && ToastWords() == kFailedWords && s_error == bad0 + 1,
          "Notes tells note-03's failure when it is shown, once (" + ToastWords() + ")");
    PastDwell();
    Check(!widgets::ToastShowing() && s_success == ok0 + 1 && s_error == bad0 + 1,
          "and the save's outcome, told on Home, is not told again");
}

// The save's transcription lands while Notes shows the outcome it held: the save's news is Notes' next and waits for
// that toast to go, rather than replacing it (record.cpp's TellRequest; FOLLOUP_UI_PORT §11).
void TestSaveLandsUnderHeldToast()
{
    SaveNoteOverUntoldFailure();
    const int ok0 = s_success, bad0 = s_error;
    router::PushRoute("notes");
    Settle();
    Check(ToastOn(folloup::notes::Root()) && ToastWords() == kFailedWords && s_error == bad0 + 1,
          "Notes opens on note-03's held failure (" + ToastWords() + ")");
    TranscriptionEnds(kCompost);
    Check(ToastWords() == kFailedWords && s_success == ok0,
          "the save's outcome lands under it: the failure's toast stays (" + ToastWords() + ")");
    PastDwell();
    Check(ToastOn(folloup::notes::Root()) && ToastWords() == "Transcript saved" && s_success == ok0 + 1,
          "when it goes, Notes tells the save's outcome (" + ToastWords() + ")");
    PastDwell();
    Check(!widgets::ToastShowing() && s_success == ok0 + 1 && s_error == bad0 + 1, "each told once");
}

// A save that starts no transcription lands on Notes while Notes holds an outcome nobody has seen: "Recording saved" is
// told first and the outcome when it goes, never told and covered in one pass (record.cpp's LandSave; FOLLOUP_UI_PORT §11).
void TestSavedOverHeldOutcome()
{
    HoldNote03(false);
    Click(P().back);
    Check(ToastOn(folloup::notes::Root()) && ToastWords() == "Transcript saved", "Notes tells note-03's outcome");
    TranscriptionEnds("");
    Check(ToastWords() == "Transcript saved" && !folloup::Notes().transcribe.told,
          "note-09's failure lands under it, held");
    const int ok0 = s_success, bad0 = s_error;
    world::tag_writes_card = true;
    world::tag_transcribes = false;
    folloup::record::Begin();  // holding OK takes the toast away with no gone call
    Settle();
    s_ms += 2840;
    world::session.duration_ms = 3000;
    world::session.last_error_code = "";
    world::session.phase = recording_session_service::Phase::kAwaitingTagSelection;
    folloup::record::End();
    Settle();
    Check(widgets::SelectSheetOpen(), "the save sheet opens over Notes");
    Click(lv_group_get_obj_by_index(G(), 0));  // Note
    Check(widgets::ToastWaiting() && folloup::Record().phase == folloup::RecordPhase::kSaving,
          "the pick shows the save's wait (" + ToastWords() + ")");
    const int rows0 = widgets::TimelineRows(NotesTimeline());
    // A listing lands while the save's wait stands — a note the card gained, the oldest so no row moves: its redraw
    // keeps the failure held.
    world::listing.push_back(Rec("20261101-080000-zz99", RecordingTag::kNote, Nov(1, 8, 0), 3000, ""));
    world::Count();
    world::ArchiveChanged();
    world::Poll();
    Check(widgets::TimelineRows(NotesTimeline()) == rows0 + 1,
          "the listing redraws Notes under the save's wait, the new clip's row in it (" +
              std::to_string(widgets::TimelineRows(NotesTimeline())) + " rows, " + std::to_string(rows0) + " before)");
    Check(widgets::ToastWaiting() && s_error == bad0 && !folloup::Notes().transcribe.told,
          "the redraw under the save's wait keeps note-09's failure held (" + ToastWords() + ")");
    world::DrawFrame();
    Settle();
    world::tag_writes_card = false;
    Check(ToastOn(folloup::notes::Root()) && ToastWords() == "Recording saved" && s_error == bad0,
          "the save's news is told first: Recording saved (" + ToastWords() + ")");
    Check(folloup::Notes().transcribe.phase == folloup::TranscribePhase::kFailed && !folloup::Notes().transcribe.told,
          "and note-09's failure is still held, not told under it");
    world::Poll();  // the status task lists the card again: the redraw keeps the toast
    Settle();
    Check(ToastWords() == "Recording saved" && s_error == bad0 && !folloup::Notes().transcribe.told,
          "the listing's redraw keeps Recording saved, the failure still held (" + ToastWords() + ")");
    PastDwell();
    Check(ToastOn(folloup::notes::Root()) && ToastWords() == kFailedWords && s_error == bad0 + 1 &&
              folloup::Notes().transcribe.told,
          "when it goes, Notes tells note-09's failure (" + ToastWords() + ")");
    PastDwell();
    Check(!widgets::ToastShowing() && s_error == bad0 + 1 && s_success == ok0 + 1,
          "each told once: Recording saved's success, the failure's error");
    std::erase_if(world::listing, [](const archive::RecordingEntry &e) { return e.recording_id == "20261101-080000-zz99"; });
    world::Count();
    world::ArchiveChanged();
    world::Poll();
    Settle();
}

// An outcome that lands while a write's toast stands on Notes waits for it, through the listing's redraw too, and is
// told when it goes (timeline_page.cpp's ApplyRecordingsPage; FOLLOUP_UI_PORT §11).
void TestOutcomeWaitsForWriteToast()
{
    router::PopToRoot();
    Settle();
    OpenNote(2);  // note-03, audio only
    Click(P().transcribe);
    Click(P().back);
    Check(ToastOn(folloup::notes::Root()) && ToastWords() == "Transcribing\xE2\x80\xA6", "Notes shows note-03's wait");
    const int bad0 = s_error;
    lv_obj_t *row = widgets::TimelineRow(NotesTimeline(), 0);
    lv_group_focus_obj(row);
    Click(row);
    Click(lv_group_get_obj_by_index(G(), 1));  // Follow up, or Remove follow-up
    Settle();
    const std::string wrote = ToastWords();
    Check(widgets::ToastTimed() && wrote != kFailedWords, "the pick's write tells its own toast (" + wrote + ")");
    TranscriptionEnds("");
    world::Poll();
    Settle();
    Check(ToastWords() == wrote && s_error == bad0 && !folloup::Notes().transcribe.told,
          "note-03's failure lands under it and waits, through the listing's redraw (" + ToastWords() + ")");
    PastDwell();
    Check(ToastOn(folloup::notes::Root()) && ToastWords() == kFailedWords && s_error == bad0 + 1 &&
              folloup::Notes().transcribe.told,
          "when it goes, Notes tells the failure once (" + ToastWords() + ")");
    PastDwell();
    lv_group_focus_obj(widgets::TimelineRow(NotesTimeline(), 0));
    Click(widgets::TimelineRow(NotesTimeline(), 0));
    Click(lv_group_get_obj_by_index(G(), 1));  // the follow-up as it was
    PastDwell();
}

// A transcription ends under a row's actions sheet while its own wait stands on Notes. Cancelled, the sheet gives way
// to the outcome, which replaces the wait: no press takes a wait away and no gone call follows one (TellOutcomeLater).
void TestEndedWaitGivesWay()
{
    router::PopToRoot();
    Settle();
    OpenNote(2);  // note-03, audio only
    Click(P().transcribe);
    Click(P().back);
    Check(ToastOn(folloup::notes::Root()) && ToastWords() == "Transcribing\xE2\x80\xA6", "Notes shows note-03's wait");
    const int bad0 = s_error;
    lv_obj_t *row = widgets::TimelineRow(NotesTimeline(), 0);
    lv_group_focus_obj(row);
    Click(row);
    Check(widgets::SelectSheetOpen(), "OK on a row opens its actions over the wait");
    TranscriptionEnds("");
    Check(s_error == bad0 && !folloup::Notes().transcribe.told, "note-03's failure lands under the sheet, untold");
    widgets::CloseSelectSheet();
    Settle();
    Check(ToastOn(folloup::notes::Root()) && ToastWords() == kFailedWords && s_error == bad0 + 1 &&
              folloup::Notes().transcribe.told,
          "the sheet cancelled, the failure replaces the ended wait, once (" + ToastWords() + ")");
    PastDwell();
}

// A save lands under a row's actions sheet while Notes holds an outcome nobody has seen: the outcome is not told under
// the sheet, where the save's "Transcribing…" would cover it, but once the sheet closes (ApplyRecordingsPage).
void TestSaveUnderSheetKeepsOutcome()
{
    HoldNote03(false);
    Click(P().back);
    Check(ToastOn(folloup::notes::Root()) && ToastWords() == "Transcript saved", "Notes tells note-03's outcome");
    TranscriptionEnds("");  // note-09's failure lands under it, held
    const int bad0 = s_error;
    world::tag_writes_card = true;
    world::tag_transcribes = true;
    folloup::record::Begin();
    Settle();
    s_ms += 2840;
    world::session.duration_ms = 3000;
    world::session.last_error_code = "";
    world::session.phase = recording_session_service::Phase::kAwaitingTagSelection;
    folloup::record::End();
    Settle();
    Click(lv_group_get_obj_by_index(G(), 0));  // Note: "Saving recording…"
    lv_obj_t *row = widgets::TimelineRow(NotesTimeline(), 0);
    lv_group_focus_obj(row);
    Click(row);  // a row's actions open over the save's wait
    Check(widgets::SelectSheetOpen(), "a row's actions open while the save runs");
    world::DrawFrame();  // the write runs and lands under the sheet
    Settle();
    world::tag_writes_card = false;
    world::tag_transcribes = false;
    Check(s_error == bad0 && !folloup::Notes().transcribe.told,
          "under the sheet, note-09's failure is not told (" + ToastWords() + ")");
    widgets::CloseSelectSheet();
    Settle();
    Check(ToastOn(folloup::notes::Root()) && ToastWords() == kFailedWords && s_error == bad0 + 1,
          "the sheet cancelled, Notes tells note-09's failure once (" + ToastWords() + ")");
    PastDwell();
    Check(ToastWords() == "Transcribing\xE2\x80\xA6", "then the save's own wait shows again (" + ToastWords() + ")");
    TranscriptionEnds(kCompost);
    PastDwell();
    Check(s_error == bad0 + 1, "the failure told once in all");
}

// How long sound.unlock plays: its notes' sum.
uint32_t UnlockSoundMs()
{
    uint32_t ms = 0;
    for (const dt::SoundNote &note : dt::kSoundUnlock) {
        ms += note.ms;
    }
    return ms;
}

// A transcription ends while the lock screen stands over Notes: at the unlock, its outcome is told once the unlock
// sound has played, never in its pass, since the buzzer keeps only the latest request (TellOutcomeLater).
void TestUnlockBeforeHeldOutcome()
{
    namespace ls = folloup::lock_screen;
    router::PopToRoot();
    Settle();
    OpenNote(2);  // note-03, audio only
    Click(P().transcribe);
    Click(P().back);
    const int bad0 = s_error;
    ls::Show();
    Settle();
    TranscriptionEnds("");
    Check(ls::Locked() && s_error == bad0 && !folloup::Notes().transcribe.told, "locked: note-03's failure waits");
    ls::OnDoublePress();
    WaitMs(1000);
    Settle();
    Check(!ls::Locked() && ToastOn(folloup::notes::Root()) && ToastWords() == kFailedWords && s_error == bad0 + 1,
          "unlocked: Notes tells the failure once (" + ToastWords() + ")");
    Check(s_error_ms >= s_unlock_ms + UnlockSoundMs(),
          "its error cue comes after the unlock sound has played (unlock at " + std::to_string(s_unlock_ms) +
              " ms, error at " + std::to_string(s_error_ms) + " ms, the sound " + std::to_string(UnlockSoundMs()) +
              " ms)");
    PastDwell();
}

// A held outcome's toast is never cut short: a redraw under it keeps it, and the newer request's outcome landing under
// it is told only when it goes (FOLLOUP_UI_PORT §11).
void TestNewerWaitsForHeldToast()
{
    HoldNote03(false);
    const int ok0 = s_success, bad0 = s_error;
    Click(P().back);
    Check(ToastOn(folloup::notes::Root()) && ToastWords() == "Transcript saved" && s_success == ok0 + 1,
          "Back: Notes tells note-03's outcome first");
    folloup::notes::Reload();
    Settle();
    Check(ToastWords() == "Transcript saved" && s_success == ok0 + 1,
          "a redraw under it keeps it: note-09's wait does not cut it short (" + ToastWords() + ")");
    TranscriptionEnds("");
    Check(ToastWords() == "Transcript saved" && s_error == bad0 && !folloup::Notes().transcribe.told,
          "note-09's failure lands under it: the toast stays, the failure untold (" + ToastWords() + ")");
    folloup::notes::Reload();
    Settle();
    Check(ToastWords() == "Transcript saved" && s_error == bad0, "and a redraw does not tell it over that toast either");
    PastDwell();
    Check(ToastOn(folloup::notes::Root()) && ToastWords() == kFailedWords && s_error == bad0 + 1 &&
              folloup::Notes().transcribe.told,
          "when note-03's toast goes, note-09's failure is told (" + ToastWords() + ")");
    PastDwell();
    Check(!widgets::ToastShowing() && s_error == bad0 + 1 && s_success == ok0 + 1, "each told once");
}

// To-dos holds and tells the same way: rec-05's outcome first, then rec-09's, which landed under its toast.
void TestTodosHeldOutcome()
{
    router::PopToRoot();
    Settle();
    SetCard(Card::kNotesFollowups);
    OpenIn("todos", TodosTimeline, 3);
    Check(std::string(folloup::Details().item.recording_id) == "rec-05", "rec-05, audio only, on Details from To-dos");
    Click(P().transcribe);
    Click(P().back);
    OpenAgain(TodosTimeline, 5);
    Check(std::string(folloup::Details().item.recording_id) == "rec-09", "rec-09, audio only, on Details");
    TranscriptionEnds(kCompost);
    Click(P().transcribe);
    Check(folloup::RunningTranscription() == folloup::TranscribeOwner::kTodos &&
              folloup::Todos().transcribe.phase == folloup::TranscribePhase::kSucceeded &&
              !folloup::Todos().transcribe.told,
          "rec-09's Transcribe starts To-dos' request and holds rec-05's outcome");
    const int ok0 = s_success, bad0 = s_error;
    Click(P().back);
    Check(ToastOn(folloup::todos::Root()) && ToastWords() == "Transcript saved" && s_success == ok0 + 1,
          "Back: To-dos tells rec-05's outcome first");
    TranscriptionEnds("");
    Check(ToastWords() == "Transcript saved" && s_error == bad0, "rec-09's failure lands under it: the toast stays");
    PastDwell();
    Check(ToastOn(folloup::todos::Root()) && ToastWords() == kFailedWords && s_error == bad0 + 1,
          "when it goes, To-dos tells rec-09's failure (" + ToastWords() + ")");
}

// A press that takes the first outcome's toast away and leaves the list in the same press: the second outcome is told
// only once the press has acted, so with Notes gone it stays untold, and Notes tells it when next shown.
void TestPressLeavesNews()
{
    HoldNote03(true);
    Check(folloup::Notes().transcribe.phase == folloup::TranscribePhase::kSucceeded &&
              std::string(folloup::Notes().transcribe.recording_id) == "note-03",
          "two outcomes unseen: note-03's held, note-09's failure behind it");
    const int ok0 = s_success, bad0 = s_error;
    router::PushRoute("notes");
    Settle();
    Check(ToastOn(folloup::notes::Root()) && ToastWords() == "Transcript saved" && s_success == ok0 + 1 && s_error == bad0,
          "Notes opens on note-03's outcome first, note-09's behind it");
    for (const bool down : {true, false}) {  // a button press takes the toast away...
        lv_indev_data_t data{};
        data.state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
        s_key_hook(s_keys, &data);
    }
    router::PopToRoot();  // ...and the same press leaves Notes, as Home's tile does
    Settle();
    Check(s_error == bad0 && folloup::Notes().transcribe.phase == folloup::TranscribePhase::kFailed &&
              !folloup::Notes().transcribe.told,
          "with Notes gone, note-09's failure is still untold");
    router::PushRoute("notes");
    Settle();
    Check(ToastOn(folloup::notes::Root()) && ToastWords() == kFailedWords && s_error == bad0 + 1,
          "Notes tells it when next shown (" + ToastWords() + ")");
    PastDwell();
}

// A finger resting on the glass as the first outcome's 5 s run out: LVGL reads it pressed pass after pass, and the
// next outcome waits for the lift without holding LVGL's task (a wait re-posted at once would never reach the read),
// then is told once (FOLLOUP_UI_PORT §11).
bool s_finger_down = false;

void TestFingerDownDefersNews()
{
    HoldNote03(true);
    const int ok0 = s_success, bad0 = s_error;
    router::PushRoute("notes");
    Settle();
    Check(ToastOn(folloup::notes::Root()) && ToastWords() == "Transcript saved" && s_success == ok0 + 1,
          "Notes opens on note-03's outcome, note-09's behind it");
    lv_indev_t *finger = lv_indev_create();
    lv_indev_set_type(finger, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(finger, [](lv_indev_t *, lv_indev_data_t *data) {
        data->point = {240, 70};  // on the title, which does nothing when pressed
        data->state = s_finger_down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    });
    s_finger_down = true;
    PastDwell();  // the outcome's 5 s run out under the finger
    Check(lv_indev_get_state(finger) == LV_INDEV_STATE_PRESSED && s_error == bad0 &&
              folloup::Notes().transcribe.phase == folloup::TranscribePhase::kFailed &&
              !folloup::Notes().transcribe.told,
          "with the finger down, LVGL's passes go on and note-09's failure waits, untold");
    s_finger_down = false;
    Settle();
    Check(ToastOn(folloup::notes::Root()) && ToastWords() == kFailedWords && s_error == bad0 + 1,
          "the finger lifts: note-09's failure is told once (" + ToastWords() + ")");
    lv_indev_delete(finger);
    PastDwell();
}

// A row's actions sheet open as the first outcome goes, the second waiting behind it: the sheet closes before its pick
// acts, so the list draws its rows then and holds the outcome until the pick has told its own news, and tells it when
// that toast goes — never under it (FOLLOUP_UI_PORT §11).
void TestSheetPickBeforeNews()
{
    HoldNote03(true);
    const int ok0 = s_success, bad0 = s_error;
    router::PushRoute("notes");
    Settle();
    Check(ToastOn(folloup::notes::Root()) && ToastWords() == "Transcript saved" && s_success == ok0 + 1,
          "Notes opens on note-03's outcome, note-09's behind it");
    lv_obj_t *row = widgets::TimelineRow(NotesTimeline(), 0);
    lv_group_focus_obj(row);
    Click(row);  // the actions sheet opens over the toast
    PastDwell();  // note-03's toast goes under the sheet
    Check(widgets::SelectSheetOpen() && s_error == bad0 && !folloup::Notes().transcribe.told,
          "under the sheet, note-09's failure waits, untold");
    Click(lv_group_get_obj_by_index(G(), 1));  // Follow up
    Settle();
    Check(ToastWords() == "Added to follow-ups" && s_error == bad0 && !folloup::Notes().transcribe.told,
          "the pick tells its own news first; the failure is still untold (" + ToastWords() + ")");
    PastDwell();
    Check(ToastOn(folloup::notes::Root()) && ToastWords() == kFailedWords && s_error == bad0 + 1,
          "when that toast goes, note-09's failure is told once (" + ToastWords() + ")");
    PastDwell();
    lv_group_focus_obj(widgets::TimelineRow(NotesTimeline(), 0));
    Click(widgets::TimelineRow(NotesTimeline(), 0));
    Click(lv_group_get_obj_by_index(G(), 1));  // Remove follow-up: the card as it was
    PastDwell();
}

// The first outcome's toast goes under a row's actions sheet, and the sheet is cancelled: no pick tells news, so the
// list tells the second outcome itself once the sheet has closed (TellAfterOverlay). `list` is "Notes" or "To-dos".
void CancelSheetTells(const char *list, lv_obj_t *(*root)(), const widgets::Timeline &(*timeline)(), int bad0)
{
    lv_obj_t *row = widgets::TimelineRow(timeline(), 0);
    lv_group_focus_obj(row);
    Click(row);
    PastDwell();  // the first outcome's toast goes under the sheet
    Check(widgets::SelectSheetOpen() && s_error == bad0, std::string(list) + ": under the sheet, the failure waits");
    widgets::CloseSelectSheet();
    Settle();
    Check(ToastOn(root()) && ToastWords() == kFailedWords && s_error == bad0 + 1,
          std::string(list) + ": the sheet cancelled, the list tells the failure once (" + ToastWords() + ")");
    PastDwell();
}

void TestCancelledSheetTells()
{
    HoldNote03(true);
    const int bad0 = s_error;
    router::PushRoute("notes");
    Settle();
    Check(ToastOn(folloup::notes::Root()) && ToastWords() == "Transcript saved", "Notes opens on note-03's outcome");
    CancelSheetTells("Notes", folloup::notes::Root, NotesTimeline, bad0);

    router::PopToRoot();
    Settle();
    SetCard(Card::kNotesFollowups);
    OpenIn("todos", TodosTimeline, 3);  // rec-05
    Click(P().transcribe);
    Click(P().back);
    OpenAgain(TodosTimeline, 5);  // rec-09
    TranscriptionEnds(kCompost);
    Click(P().transcribe);
    const int bad1 = s_error;
    Click(P().back);
    TranscriptionEnds("");  // rec-09's failure lands under rec-05's toast
    Check(ToastOn(folloup::todos::Root()) && ToastWords() == "Transcript saved" && s_error == bad1,
          "To-dos shows rec-05's outcome, rec-09's failure behind it");
    CancelSheetTells("To-dos", folloup::todos::Root, TodosTimeline, bad1);
}

// A transcript that lands while the focus is on a footer tile leaves it there: the ring goes to the words only from Details' own controls.
void TestRingStaysOnTile()
{
    Open("detail-03");
    Click(P().transcribe);
    lv_group_focus_obj(Tile(1));
    TranscriptionEnds(kShort);
    Check(!Hidden(P().words.frame) && lv_group_get_focused(G()) == Tile(1) && !Ringed(P().words.root), "the transcript lands with the focus on a footer tile: it stays there");
    Open("detail-03");
    Ring(P().transcribe);
    Click(P().transcribe);
    TranscriptionEnds(kShort);
    Check(lv_group_get_focused(G()) == P().words.root && Ringed(P().words.root), "with the focus on Back (where it waits), it goes to the words, ringed");
}

// A transcription already running when Details opens: the wait toast, Transcribe disabled with the toast as its reason, the focus on Back; the outcome replaces the wait.
void TestRunningAtOpen()
{
    Open("detail-03");
    Click(P().transcribe);  // the request starts, and Details goes
    router::PopToRoot();
    Settle();
    const int ok0 = s_success, bad0 = s_error;
    router::PushRoute("details", "detail-03");
    Settle();
    Check(widgets::ToastShowing() && ToastWords() == "Transcribing\xE2\x80\xA6" && s_success == ok0 && s_error == bad0, "Details opens on the running request's wait toast with no sound");
    Check(Disabled(P().transcribe) && widgets::DisabledReason(P().transcribe) == widgets::ToastNow().words, "Transcribe is disabled, the toast its reason");
    Check(lv_group_get_focused(G()) == P().back_half && !Ringed(P().back_half), "Details opens on Back, with no ring, Transcribe being unavailable");
    Check(TextOf(P().empty_words) == "No transcript yet", "the page says No transcript yet while the transcription runs");
    Check(!Ringed(P().back_half), "the ring is off Back while the toast covers it");
    SaveFrame("i4_wait");
    TranscriptionEnds(kShort);
    Check(ToastWords() == "Transcript saved" && s_success == ok0 + 1, "the outcome replaces the wait");
    // A recording no transcription runs for opens quiet.
    Open("detail-03");
    Check(!widgets::ToastShowing() && !Disabled(P().transcribe), "a recording no transcription is made for opens quiet, Transcribe enabled");
}

// No Gemini: Transcribe disabled, the line says why in three lines and is its linked reason, the focus never on it; the cause clearing gives no focus back.
void TestNoGemini()
{
    SetGemini(false);
    Open("detail-03");
    const fd::Parts p = P();
    const char *cause = "Transcribing needs Gemini. Check its key on the FolloUp setup page.";
    Check(!folloup::Status().gemini_ready, "the bar's star is off");
    Check(TextOf(p.empty_words) == cause, "the block's line is the cause: \"" + std::string(cause) + "\" (" + TextOf(p.empty_words) + ")");
    Check(Coords(p.empty_words).H() == 3 * 32 && Coords(p.empty_words).W() == 416, "it takes three lines of `caption` in 416 px");
    Check(Disabled(p.transcribe) && widgets::DisabledReason(p.transcribe) == p.empty_words, "Transcribe is disabled and the line is its linked reason");
    Check(!widgets::ToastShowing(), "the reason is a line, never a toast");
    Check(lv_group_get_focused(G()) == p.back_half && !Ringed(p.back_half), "Details opens on Back");
    lv_group_focus_obj(Tile(0));
    lv_group_focus_prev(G());
    Settle();
    Check(lv_group_get_focused(G()) == p.back_half, "UP from the first tile skips the disabled Transcribe and reaches Back");
    Ring(p.back_half);
    SaveFrame("i5_nogemini");
    const int ok0 = s_success, bad0 = s_error;
    Click(p.transcribe);
    Check(folloup::Details().transcribe.phase != folloup::TranscribePhase::kStarted && !world::transcription_in_flight && !widgets::ToastShowing() && s_success == ok0 && s_error == bad0,
          "a press that reaches it asks the session nothing, and tells nothing");
    // Gemini comes back while Details is on top: the live model draws it again with the star, so the line is "No transcript yet", Transcribe enabled, and the focus stays where it
    // was — no Apply by hand.
    SetGemini(true);
    Check(folloup::Status().gemini_ready && TextOf(p.empty_words) == "No transcript yet" && !Disabled(p.transcribe) && widgets::DisabledReason(p.transcribe) == nullptr,
          "when Gemini is ready again, Details on top is drawn again: the line and the button are as for audio only");
    Check(lv_group_get_focused(G()) == p.back_half, "a cause that clears gives the focus no way back to Transcribe");
    // And goes while Details is up.
    SetGemini(false);
    Check(!folloup::Status().gemini_ready && TextOf(p.empty_words) == cause && Disabled(p.transcribe), "Gemini lost while Details is on top: drawn again, the cause stands again");
    SetGemini(true);
}

// A follow-up shows its pin before the tag; no date and no time say so; the extremes fit the header line's 448 px.
void TestHeaderLine()
{
    Open("detail-04");
    fd::Parts p = P();
    const Box line = Coords(p.line.root), tag6 = Coords(p.line.tag), pin6 = Coords(p.line.pin);
    Check(!Hidden(p.line.pin) && !Hidden(p.line.tag), "a follow-up shows the pin and the tag in the header line");
    Check(tag6.x2 == 463 && tag6.y1 == 124 && pin6.x2 < tag6.x1 && tag6.x1 - (pin6.x2 + 1) <= dt::kSpacingXs + 4, "the tag is flush with the column and the pin stands just before it (" + N(pin6.x2) + " to " + N(tag6.x1) + ")");
    Check(Coords(p.line.duration).x2 < pin6.x1 && line.x1 == 16, "and the pin stands clear of the length");
    Ring(p.back);  // the approved draw's pinned idea has the ring on Back
    SaveFrame("i6_pinned");
    Open("detail-05");
    p = P();
    Check(TextOf(p.title) == "Details" && TextOf(p.line.time) == "Time not set", "a recording saved with no clock: no date reads Details and no time Time not set");
    Check(!Hidden(p.line.tag) && TextOf(Child(p.line.tag, 0)) == "Note" && Coords(p.line.tag).x2 == 463, "the tag, Note, stands at the header line's right end");
    SaveFrame("i7_nodate");
    // The extremes, under the approved draw's B5 bar: 12:00 PM and a full battery. A poll runs the status task afresh, which takes the minute it starts in as its own and so
    // ticks no bar, so the clock and the gauge are read as a boot reads them.
    router::PopToRoot();
    Settle();
    world::now = Nov(30, 12, 0);
    world::percent = 100;
    world::Boot();
    Open("detail-06");
    p = P();
    const Box tag = Coords(p.line.tag), pin = Coords(p.line.pin), dur = Coords(p.line.duration);
    Check(TextOf(p.title) == "Wed 26 Nov 2025" && TextOf(p.line.time) == "10:42 AM" && TextOf(p.line.duration) == "10 s", "another year's recording: the widest title, time and length");
    Check(!Hidden(p.line.tag) && TextOf(Child(p.line.tag, 0)) == "To-do" && tag.x2 == 463 && tag.y1 == 124 && tag.H() == 32, "the widest tag, To-do, stands flush with the column, in the line's row");
    Check(!Hidden(p.line.pin) && pin.x2 < tag.x1 && dur.x2 < pin.x1, "the length, the pin and the tag clear each other (" + N(pin.x1 - dur.x2) + " px to the pin, " + N(tag.x1 - pin.x2) + " to the tag)");
    Check(Coords(p.line.time).x2 < Coords(p.line.dot).x1, "the widest line fits in 448");
    SaveFrame("i8_extremes");
    router::PopToRoot();
    Settle();
    world::now = Nov(30, 10, 42);
    world::percent = 82;
    world::Boot();
    Settle();
}

// Open from each list pushes Details on the recording's id; the title is the day it stands in; Back returns to the row.
void TestOpenFromLists()
{
    // Follow-ups: the first follow-up, rec-01.
    router::PopToRoot();
    Settle();
    SetCard(Card::kNotesFollowups);
    router::PushRoute("followups");
    Settle();
    lv_obj_t *row = widgets::TimelineRow(*folloup::followups::TimelineParts(), 0);
    lv_group_focus_obj(row);
    Click(row);
    Check(widgets::SelectSheetOpen(), "Follow-ups: OK on a recording opens its actions");
    Click(lv_group_get_obj_by_index(G(), 0));
    Check(router::Depth() == 3 && P().root != nullptr, "Open on a follow-up pushes Details over Follow-ups");
    Check(TextOf(P().title) == "Today" && TextOf(P().line.time) == "9:15 AM" && TextOf(P().line.duration) == "8 s" && TextOf(Child(P().line.tag, 0)) == "To-do" &&
              TextOf(P().words.label) == kMaya,
          "it shows rec-01 as Follow-ups holds it: Today, 9:15 AM, 8 s, To-do and its words");
    Check(!Hidden(P().line.pin), "every recording in Follow-ups is a follow-up, so its pin shows");
    Click(P().back);
    Check(router::Depth() == 2 && folloup::followups::Root() != nullptr, "Back returns to Follow-ups");
    // The list is applied again on return, so its rows are the model's, built again: the focus is on the same recording's row.
    Check(lv_group_get_focused(G()) == widgets::TimelineRow(*folloup::followups::TimelineParts(), 0), "with the focus on the recording it was opened from");
    // Notes: the second note, a follow-up (note-02, Idea, 8:40 AM).
    router::PopToRoot();
    Settle();
    router::PushRoute("notes");
    Settle();
    row = widgets::TimelineRow(*folloup::notes::TimelineParts(), 1);
    lv_group_focus_obj(row);
    Click(row);
    Click(lv_group_get_obj_by_index(G(), 0));
    Check(router::Depth() == 3 && P().root != nullptr && TextOf(P().title) == "Today" && TextOf(P().line.time) == "8:40 AM" && TextOf(Child(P().line.tag, 0)) == "Idea",
          "Open on a note pushes Details on note-02: Today, 8:40 AM, Idea");
    Check(!Hidden(P().line.pin), "the note is a follow-up, so its pin shows");
    Click(P().back);
    Check(router::Depth() == 2 && folloup::notes::Root() != nullptr && lv_group_get_focused(G()) == widgets::TimelineRow(*folloup::notes::TimelineParts(), 1),
          "Back returns to Notes, on the note");
}

// Open on an audio-only to-do: Transcribe there writes the transcript beside the recording, so To-dos has it too.
void TestOpenFromTodos()
{
    lv_obj_t *row = nullptr;
    // To-dos: the fourth, audio only (todo-04, Sat 28 Nov, 6:30 PM).
    router::PopToRoot();
    Settle();
    SetCard(Card::kNotesTodos);
    router::PushRoute("todos");
    Settle();
    row = widgets::TimelineRow(*folloup::todos::TimelineParts(), 3);
    lv_group_focus_obj(row);
    Click(row);
    Click(lv_group_get_obj_by_index(G(), 0));
    Check(router::Depth() == 3 && P().root != nullptr && TextOf(P().title) == "Sat 28 Nov" && TextOf(P().line.time) == "6:30 PM" && TextOf(Child(P().line.tag, 0)) == "To-do",
          "Open on a to-do pushes Details on todo-04: Sat 28 Nov, 6:30 PM, To-do");
    Check(!Hidden(P().empty) && !Hidden(P().transcribe) && !Disabled(P().transcribe) && lv_group_get_focused(G()) == P().transcribe,
          "it is audio only: Transcribe, enabled, and the screen opens on it");
    SaveFrame("o3_audio_from_todos");
    // Transcribe here puts the transcript beside the recording, so the list built again shows it.
    Click(P().transcribe);
    Check(ToastWords() == "Transcribing\xE2\x80\xA6", "Transcribe from a to-do's Open asks for the transcription");
    TranscriptionEnds(kCompost);
    Check(ToastWords() == "Transcript saved", "and the outcome is told");
    const folloup::FollowupItem &saved = folloup::Todos().list.days[1].items[0];
    Check(std::string(saved.recording_id) == "todo-04" && !saved.audio_only && saved.body == folloup::FollowupBody::kTranscript, "To-dos' list has the transcript (the card is shared)");
    Click(P().back);
    Check(router::Depth() == 2, "Back returns to To-dos");
    // Opened again, the recording has its transcript.
    row = widgets::TimelineRow(*folloup::todos::TimelineParts(), 3);
    lv_group_focus_obj(row);
    Click(row);
    Click(lv_group_get_obj_by_index(G(), 0));
    Check(!Hidden(P().words.frame) && Hidden(P().transcribe), "opened again, todo-04 shows its transcript and no Transcribe");
    router::PopToRoot();
    Settle();
}

// The Sticky tile opens the overlay over Details, and Close gives the buttons back.
void TestStickyTile()
{
    Open("detail-01");
    lv_group_focus_obj(Tile(3));
    Click(Tile(3));
    Check(folloup::sticky::IsOpen() && router::Depth() == 2, "the footer's Sticky tile opens the overlay over Details");
    Click(folloup::sticky::PartsOpen().close);
    Check(!folloup::sticky::IsOpen() && lv_group_get_focused(G()) == Tile(3), "Close closes it and the focus goes back to the tile");
}

// The model over the live lists: the open by id, the guard and the outcomes.
void TestModel()
{
    router::PopToRoot();  // no Details on the glass: the model alone
    Settle();
    SetCard(Card::kDetails);
    Check(folloup::OpenDetails("detail-03"), "the audio-only recording opens");
    Check(!folloup::Details().item.has_transcript && folloup::Details().gemini && folloup::Details().transcribe.phase == folloup::TranscribePhase::kIdle, "audio only, Gemini ready, no request");
    Check(folloup::StartDetailsTranscription() && folloup::Details().transcribe.phase == folloup::TranscribePhase::kStarted, "a request starts");
    const uint32_t generation = folloup::Details().transcribe.generation;
    Check(!folloup::StartDetailsTranscription() && folloup::Details().transcribe.generation == generation, "once at a time");
    TranscriptionEnds(kShort);
    Check(folloup::Details().item.has_transcript && folloup::Details().transcribe.phase == folloup::TranscribePhase::kSucceeded, "its outcome lands and gives the recording its transcript");
    const uint32_t landed = folloup::Details().transcribe.generation;
    TranscriptionEnds(kShort);
    Check(folloup::Details().transcribe.generation == landed, "and lands once");
    Check(!folloup::StartDetailsTranscription(), "a recording with its transcript is never transcribed");
    SetCard(Card::kDetails);  // the card afresh: detail-03 audio only again
    world::gemini_ready = false;
    Check(folloup::OpenDetails("detail-03") && !folloup::StartDetailsTranscription() && !world::transcription_in_flight, "with no Gemini a request is refused");
    world::gemini_ready = true;
    Check(folloup::StartDetailsTranscription() && folloup::Details().transcribe.phase == folloup::TranscribePhase::kStarted && !folloup::StartDetailsTranscription(),
          "a request in flight, and a second is refused");
    TranscriptionEnds("");
    Check(folloup::OpenDetails("detail-01") && std::string(folloup::Details().item.recording_id) == "detail-01" && folloup::Details().item.has_transcript,
          "a recording is opened as the card has it");
    // A recording being transcribed is being transcribed whenever Details opens it.
    SetCard(Card::kNotesTodos);
    Check(folloup::OpenDetails("todo-04") && folloup::StartDetailsTranscription() && folloup::OpenDetails("note-01") && folloup::OpenDetails("todo-04") &&
              folloup::Details().transcribe.phase == folloup::TranscribePhase::kStarted,
          "a recording being transcribed is being transcribed in Details");
    TranscriptionEnds("");
    // Each recording on its day: today's and another year's.
    world::listing = {Rec("rec-41", RecordingTag::kTask, Nov(30, 10, 42), 10000, kMaya, true),
                      Rec("rec-44", RecordingTag::kIdea, world::At(2025, 11, 26, 11, 30), 7000, "A reading corner by the window", true)};
    world::ArchiveChanged();
    world::Poll();
    Settle();
    Check(folloup::OpenDetails("rec-41") && std::string(folloup::Details().item.date) == "Today" && std::string(folloup::Details().item.time) == "10:42 AM", "a follow-up of today opens on its day");
    Check(folloup::OpenDetails("rec-44") && std::string(folloup::Details().item.date) == "Wed 26 Nov 2025", "and another year's recording on its own day");
}

// Details in Chinese, as language_details_zh_mock1 draws it; then its lines for a recording with no words
// (APP_ARCHITECTURE §13).
void TestChinese()
{
    language::Show(language::Language::kChinese);
    router::Rebuild();
    const auto open = [](const char *words) {
        CloseOverlays();
        router::PopToRoot();
        Settle();
        world::now = world::At(2026, 11, 29, 10, 42);
        world::listing = {Rec("zh-01", RecordingTag::kNote, world::At(2026, 11, 29, 10, 30), 10000, words)};
        world::ArchiveChanged();
        world::Poll();
        Settle();
        router::PushRoute("details", "zh-01");
        Settle();
    };
    open("今天把ESP32的电源电路重新检查了一遍，发现稳压器输出端少了一颗10uF的滤波电容。周一记得去买零件，顺便给外壳补打一个盖子，"
         "用PETG，层高0.2mm，大约要打2小时。测完电流再决定要不要换电池。");
    std::string faults = glass_words::Faults();
    Check(faults.empty(), "Details is whole in Chinese" + faults);
    SaveFrame("zh_details");
    open("");
    faults = glass_words::Faults();
    Check(faults.empty(), "Details with no transcript is whole in Chinese" + faults);
    SaveFrame("zh_details_audio");
    SetGemini(false);
    faults = glass_words::Faults();
    Check(faults.empty(), "and with no Gemini" + faults);
    SaveFrame("zh_details_needs_gemini");
    SetGemini(true);
    // Another recording's request running: the line says why in two sentences, and the second's "。" never stands alone
    // on a line of its own (widgets/wrap.h).
    CloseOverlays();
    router::PopToRoot();
    Settle();
    world::listing = {Rec("zh-02", RecordingTag::kNote, world::At(2026, 11, 29, 10, 20), 10000, ""),
                      Rec("zh-03", RecordingTag::kNote, world::At(2026, 11, 29, 10, 30), 10000, "")};
    world::ArchiveChanged();
    world::Poll();
    Settle();
    router::PushRoute("details", "zh-02");
    Settle();
    Click(P().transcribe);
    Click(P().back);
    router::PushRoute("details", "zh-03");
    Settle();
    faults = glass_words::Faults();
    Check(folloup::Details().other_busy && faults.empty(), "Details while another recording is transcribed is whole in Chinese" + faults);
    SaveFrame("zh_details_other_busy");
    TranscriptionEnds("");
    language::Show(language::Language::kEnglish);
    router::Rebuild();
    Settle();
}

void RunChecks()
{
    TestLayout();
    TestRefused();
    TestReading();
    TestAudioOnly();
    TestBack();
    TestTranscribe();
    TestTranscribeRingBack();
    TestTranscribeLimit();
    TestRequestSurvivesBack();
    TestListTellsOutcome();
    TestNotesCallbackStaysAway();
    TestRowsFollowOnBack();
    TestWaitComesBack();
    TestFollowupsOwnRequest();
    TestOtherRecordingBusy();
    TestOneRequestAcrossOwners();
    TestUntoldOutcomeKept();
    TestHeldOutcomeToldFirst();
    TestSaveHoldsOutcome();
    TestSaveLandsUnderHeldToast();
    TestSavedOverHeldOutcome();
    TestOutcomeWaitsForWriteToast();
    TestEndedWaitGivesWay();
    TestSaveUnderSheetKeepsOutcome();
    TestUnlockBeforeHeldOutcome();
    TestNewerWaitsForHeldToast();
    TestTodosHeldOutcome();
    TestPressLeavesNews();
    TestFingerDownDefersNews();
    TestSheetPickBeforeNews();
    TestCancelledSheetTells();
    TestRingStaysOnTile();
    TestRunningAtOpen();
    TestNoGemini();
    TestHeaderLine();
    TestOpenFromLists();
    TestOpenFromTodos();
    TestStickyTile();
    TestModel();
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
            std::printf("details test: LVGL took no more memory\n");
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
        std::printf("details test: ui or the router did not start\n");
        return 1;
    }
    // The live model installs and boots before the hooks are sealed, as a feature's Install() runs before the shell seals them; then Wi-Fi joins and Gemini's key checks good,
    // so the bar shows both.
    world::Reset();
    SetBar();
    world::listing = Listing(Card::kDetails);
    world::Boot();
    world::WifiEvent(wifi_service::State::kConnected);
    world::GeminiEvent();
    app_hooks::OnHomeBuilt(folloup::home::Build);
    app_hooks::OnHomeEntered(folloup::home::Enter);
    folloup::record::Install();  // for the save that starts Notes' request while an outcome is held
    app_hooks::Seal();
    if (router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)) != ESP_OK) {
        std::printf("details test: home did not build\n");
        return 1;
    }
    static const router::Route kRoutes[] = {{"details", folloup::details::Make},
                                            {"followups", router::NoParam<folloup::followups::Make>},
                                            {"notes", router::NoParam<folloup::notes::Make>},
                                            {"todos", router::NoParam<folloup::todos::Make>}};
    router::AddRoutes({kRoutes, 4});
    Settle();
    mkdir("build/host/details", 0755);
    s_geo = std::fopen("build/host/details/geometry.jsonl", "w");

    RunChecks();
    if (s_geo != nullptr) {
        std::fclose(s_geo);
    }
    std::printf("details test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
