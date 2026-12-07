// Host test of Details (components/folloup/details.cpp) on LVGL's real objects, the real fonts, the real widgets, the real router and the kit's Toast, on the computer with no
// board: every state the approved mock draws — a transcript, the ring on Back, a long transcript open for reading on its first and second page, audio only, transcribing, saved,
// failed, no Gemini, a follow-up — each drawn as the glass draws it, partial and full, to build/host/details/*.pgm for the gate-2 sheet beside the approved mock, and what must hold
// of them: the column (the date as the title, the header line with the tag at its right end, twelve whole lines of `title`, Back and Transcribe), the walk and where it opens, Open
// from Follow-ups, Notes and To-dos and Back to the list with its rows following the model, Transcribe and its outcomes, the request that outlives Back, the reasons Transcribe is
// disabled and where the focus waits, each toast with its sound, and the model's writes (FOLLOUP_UI_PORT §13).
// host-sources: components/ui/ui.cpp components/ui/line_box.cpp components/ui/keyline.cpp components/ui/fonts/bitcount/*.c components/widgets/marks/*.c components/widgets/src/*.cpp components/widgets/src/internal/*.cpp components/router/router.cpp components/router/overlays.cpp components/router/focus.cpp components/router/touch.cpp components/router/routes.cpp components/router/screen.cpp components/router/status.cpp components/app_hooks/app_hooks.cpp components/app_shell/screen_home.cpp components/folloup/home.cpp components/folloup/footer.cpp components/folloup/sticky.cpp components/folloup/card.cpp components/folloup/details.cpp components/folloup/empty_block.cpp components/folloup/followups.cpp components/folloup/notes.cpp components/folloup/todos.cpp components/folloup/timeline_page.cpp components/folloup/news.cpp components/folloup/request_button.cpp components/folloup/mock_model.cpp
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
#include "../../components/folloup/empty_block.h"
#include "../../components/folloup/followups.h"
#include "../../components/folloup/footer.h"
#include "../../components/folloup/home.h"
#include "../../components/folloup/mock_model.h"
#include "../../components/folloup/news.h"
#include "../../components/folloup/notes.h"
#include "../../components/folloup/sticky.h"
#include "../../components/folloup/timeline_page.h"
#include "../../components/folloup/todos.h"
#include "../../components/folloup/words.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/tag.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"

namespace dt = design_tokens;
namespace fd = folloup::details;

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

// --- Helpers ---------------------------------------------------------------------------------------------------------------------------

using folloup::DetailsVariant;

// Details in `variant`, built afresh through the router: Home under it, the screen on top, no ring.
void Open(DetailsVariant variant)
{
    if (widgets::SelectSheetOpen()) widgets::CloseSelectSheet();
    if (widgets::DialogOpen()) widgets::CloseDialog();
    folloup::sticky::Close();
    folloup::Use(variant);
    router::PopToRoot();
    Settle();
    router::PushRoute("details", folloup::Details().item.recording_id);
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

// --- The checks ----------------------------------------------------------------------------------------------------------------------

// The column of a recording with its transcript: the date as the title, the header line `md` under it with the kind's tag at the line's right end, the words `step-gap` under it
// in twelve whole lines, Back `lg` under the words and standing on the footer; no outline round the words, no card.
void TestLayout()
{
    Open(DetailsVariant::kI1);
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

// The model refuses an id no deck holds and a route with no id, and nothing changes on the glass.
void TestRefused()
{
    Open(DetailsVariant::kI1);
    const size_t depth = router::Depth();
    Check(router::PushRoute("details", nullptr) == ESP_ERR_INVALID_ARG && router::Depth() == depth, "the route refuses a push with no id");
    Check(router::PushRoute("details", "") == ESP_ERR_INVALID_ARG && router::Depth() == depth, "and an empty id");
    Check(router::PushRoute("details", "no-such-recording") == ESP_ERR_INVALID_ARG && router::Depth() == depth, "and an id no deck holds");
    Check(!folloup::OpenDetails("no-such-recording") && !folloup::OpenDetails(nullptr), "OpenDetails answers false for both and changes nothing");
    Check(std::string(folloup::Details().item.recording_id) == "detail-01", "the recording on show is as it was");
}

// A long transcript pages: whole pages of twelve lines, the last line of one the first of the next, the lane inside the ring, OK to open it for reading and UP and DOWN to turn.
void TestReading()
{
    Open(DetailsVariant::kI2);
    const int pages = widgets::TextViewPages(P().words);
    std::printf("details test: I2's transcript runs to %d pages (twelve lines, 23 characters a line)\n", pages);
    Check(pages >= 2, "a long transcript pages: I2 runs to " + N(pages) + " pages");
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
    Open(DetailsVariant::kI3);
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
    Open(DetailsVariant::kI1);
    Click(P().back);
    Check(router::Depth() == 1, "Back goes to the screen under Details");
    Open(DetailsVariant::kI3);
    Click(P().back_half);
    Check(router::Depth() == 1, "Back beside Transcribe does the same");
}

// Transcribe: the wait toast with Transcribe disabled and the focus waiting on Back, then each outcome once.
void TestTranscribe()
{
    Open(DetailsVariant::kI3);
    const int ok0 = s_success, bad0 = s_error;
    Ring(P().transcribe);
    Click(P().transcribe);
    Check(folloup::Details().transcribe.phase == folloup::TranscribePhase::kStarted, "Transcribe starts the request");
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
    folloup::FinishDetailsTranscription(true);
    fd::Apply(folloup::Details(), folloup::Status());
    Settle();
    Check(ToastWords() == "Transcript saved" && s_success == ok0 + 1, "the toast says Transcript saved, with the success sound (" + ToastWords() + ")");
    Check(!Hidden(P().words.frame) && Hidden(P().empty) && TextOf(P().words.label) == "Send Maya the revised budget by Friday, with the finance team copied in before the review.",
          "the transcript is in the words' place");
    Check(!Hidden(P().back) && Hidden(P().back_half) && Hidden(P().transcribe) && Coords(P().back).W() == 448, "Back stands alone, full width");
    Check(lv_group_get_focused(G()) == P().words.root && Ringed(P().words.root), "the focus moves to the words, with the ring on them, as the approved draw has it");
    Check(!Ringed(P().back), "and not on Back");
    Check(TextOf(P().line.time) == "4:20 PM" && !Hidden(P().line.glyph), "the header line says it has a transcript now");
    SaveFrame("i3_saved");
    KeyDown();
    Check(!widgets::ToastShowing(), "the next press takes the outcome away");
    // A failure: Transcribe enabled again, the focus back on it.
    Open(DetailsVariant::kI3);
    Ring(P().transcribe);
    Click(P().transcribe);
    folloup::FinishDetailsTranscription(false);
    fd::Apply(folloup::Details(), folloup::Status());
    Check(ToastWords() == "Couldn\xE2\x80\x99t transcribe. Try again." && s_error == bad0 + 1, "a failure's toast says Couldn\xE2\x80\x99t transcribe. Try again., with the error sound (" + ToastWords() + ")");
    Check(!Disabled(P().transcribe) && !Hidden(P().empty) && TextOf(P().empty_words) == "No transcript yet", "Transcribe is enabled again and the page still says No transcript yet");
    Check(lv_group_get_focused(G()) == P().transcribe, "the focus is back on Transcribe, where it was");
    Check(widgets::DisabledReason(P().transcribe) == nullptr, "and it has no reason");
    SaveFrame("i3_failed");
    KeyDown();
    Check(!widgets::ToastShowing(), "the next press takes the error away");
    Click(P().transcribe);
    Check(ToastWords() == "Transcribing\xE2\x80\xA6" && Disabled(P().transcribe), "Try again: Transcribe asks once more, and the wait toast replaces the error");
}

// Gemini's limit takes three lines, and an outcome is told once: a screen built again after it shows nothing.
void TestTranscribeLimit()
{
    Open(DetailsVariant::kI3);
    const int bad0 = s_error;
    Click(P().transcribe);
    folloup::FinishDetailsTranscription(false, folloup::TranscribeFailure::kLimit);
    fd::Apply(folloup::Details(), folloup::Status());
    Check(widgets::ToastNow().box != nullptr && Coords(widgets::ToastNow().box).H() == 128 && s_error == bad0 + 1, "Gemini\xE2\x80\x99s limit takes three lines, 128 px, with the error sound");
    Check(ToastWords() == "Couldn\xE2\x80\x99t transcribe: Gemini\xE2\x80\x99s at its limit. Try later.", "and says so (" + ToastWords() + ")");
    SaveFrame("i3_limit");
    // News once: built again after the outcome, Details shows nothing and sounds nothing.
    router::PopToRoot();
    Settle();
    router::PushRoute("details", "detail-03");
    Settle();
    Check(!widgets::ToastShowing() && s_error == bad0 + 1, "a screen built again after the outcome shows no toast and sounds nothing");
    Check(!folloup::FinishDetailsTranscription(true), "no transcription is in flight once it ended");
}

// The shared empty block (empty_block.h): the glyph and the centred line stand `step-gap` apart, the pair centred in the box, and a new line is placed again; a longer line wraps
// within the box less `md` either side.
void TestEmptyBlock()
{
    Open(DetailsVariant::kI1);
    lv_obj_t *block = folloup::MakeEmptyBlock(P().root, 0, 100, 300, 200, widgets::Glyph::kStarEmpty, ui::Type::kCaption);
    folloup::SetEmptyBlockWords(block, "Short");
    lv_obj_update_layout(block);
    Box top = Coords(Child(block, 0)), line = Coords(Child(block, 1)), box = Coords(block);
    const int stack = top.H() + dt::kSpacingStepGap + line.H();
    Check(box.W() == 300 && box.H() == 200 && top.y1 - box.y1 == (200 - stack) / 2 && line.y1 - (top.y2 + 1) == dt::kSpacingStepGap,
          "the empty block centres the glyph and the line as a pair, `step-gap` apart");
    Check(top.x1 - box.x1 == (300 - top.W()) / 2 && line.W() == 300 - 2 * dt::kSpacingMd, "the glyph is centred and the line is the box less `md` either side");
    folloup::SetEmptyBlockWords(block, "A line long enough to need a second line in the box");
    lv_obj_update_layout(block);
    top = Coords(Child(block, 0));
    const Box longer = Coords(Child(block, 1));
    Check(longer.H() > line.H() && top.y1 - box.y1 == (200 - (top.H() + dt::kSpacingStepGap + longer.H())) / 2, "a longer line wraps and the pair is centred again");
    lv_obj_delete(block);
}

// A list `route` built over Home in the state `use` loads, then Open on its `index`th recording across every day: Details is on top of the list.
void OpenIn(const char *route, const widgets::Timeline &(*timeline)(), int index)
{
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

// Notes N5 over Home, then Open on its `index`th note (the third, index 2, is the one being transcribed).
void OpenNote(int index)
{
    folloup::Use(folloup::NotesVariant::kN5);
    OpenIn("notes", NotesTimeline, index);
}

// A toast on Details' own screen: the one toast of the glass is the covered list's when it was up as Details opened, and is not on show.
bool ToastOnDetails() { return widgets::ToastShowing() && lv_obj_get_screen(widgets::ToastNow().box) == P().root; }

// The words a list row shows (a transcript cut with dots, "Transcribing…", "No transcript"): the row's last child, after its box where it has one (Notes' rows have none).
std::string RowWords(const widgets::Timeline &list, int index)
{
    lv_obj_t *row = widgets::TimelineRow(list, index);
    return TextOf(Child(row, lv_obj_get_child_count(row) - 1));
}
bool StartsWith(const std::string &text, const char *head) { return text.rfind(head, 0) == 0; }

// The request is the recording's, not the Open's: Back and Open again find the transcription still running, its wait on screen, a second press refused; an outcome that lands while
// Details is away is told once by the next screen built, and the list's row follows.
void TestRequestSurvivesBack()
{
    OpenNote(2);
    Check(router::Depth() == 3 && P().root != nullptr && widgets::ToastShowing() && ToastWords() == "Transcribing\xE2\x80\xA6", "Open on N5's transcribing note shows Details with the wait toast");
    Check(Disabled(P().transcribe) && lv_group_get_focused(G()) == P().back_half, "Transcribe is disabled and the focus waits on Back");
    const std::string id = folloup::Details().item.recording_id;
    Click(P().back);
    Check(router::Depth() == 2, "Back returns to Notes");
    router::PushRoute("details", id.c_str());
    Settle();
    Check(P().root != nullptr && widgets::ToastShowing() && ToastWords() == "Transcribing\xE2\x80\xA6" && Disabled(P().transcribe),
          "Open again while the request lasts: the wait is back and Transcribe is disabled");
    Check(!folloup::StartDetailsTranscription() && folloup::Details().transcribe.generation == 1, "a second Transcribe is refused: one request at a time");
    // The outcome lands while Details is away.
    Click(P().back);
    const int ok0 = s_success;
    Check(folloup::FinishNoteTranscription(true), "the transcription lands while Details is away");
    router::PushRoute("details", id.c_str());
    Settle();
    Check(ToastWords() == "Transcript saved" && s_success == ok0 + 1 && !Hidden(P().words.frame) && Hidden(P().empty), "Details tells it, once, and shows the transcript");
    Click(P().back);
    router::PushRoute("details", id.c_str());
    Settle();
    Check(!widgets::ToastShowing() && s_success == ok0 + 1, "built again after the outcome, Details tells nothing");
    const folloup::FollowupItem &row = folloup::Notes().list.days[0].items[2];
    Check(std::string(row.recording_id) == id && !row.audio_only && row.body == folloup::FollowupBody::kTranscript, "the list's row follows: it has the transcript");
}

// Details owns the toast callback while it is on top: an outcome told on Details, then a press, leaves the covered Notes alone and the ring and the focus on Details.
void TestNotesCallbackStaysAway()
{
    OpenNote(2);
    Check(P().root != nullptr && ToastWords() == "Transcribing\xE2\x80\xA6", "N5's transcribing note opens with the wait");
    folloup::FinishDetailsTranscription(true);
    fd::Apply(folloup::Details(), folloup::Status());
    Check(ToastWords() == "Transcript saved", "the outcome lands on Details");
    KeyDown();
    Check(!widgets::ToastShowing(), "the next press takes it away, and the covered Notes tells nothing on Details' screen");
    Check(folloup::notes::Root() != nullptr && lv_obj_get_screen(lv_group_get_focused(G())) == P().root, "the focus stays on Details");
}

// Back from Details: the list's rows follow the model at once, so a transcript made on Details shows in its row with no other change, in To-dos (the list's request) and in
// Follow-ups (Details' own), the focus staying on the recording's row.
void TestRowsFollowOnBack()
{
    folloup::Use(folloup::TodosVariant::kD1);
    router::PopToRoot();
    Settle();
    router::PushRoute("todos");
    Settle();
    lv_group_focus_obj(widgets::TimelineRow(TodosTimeline(), 3));
    SaveFrame("list_todos_before");  // the list as it stands before Open, for the gate-2 sheet of the row refreshed
    OpenIn("todos", TodosTimeline, 3);
    Click(P().transcribe);
    folloup::FinishDetailsTranscription(true);
    fd::Apply(folloup::Details(), folloup::Status());
    Click(P().back);
    Check(router::Depth() == 2 && StartsWith(RowWords(TodosTimeline(), 3), "Order the compost"), "To-dos: Back shows the new transcript in the row (" + RowWords(TodosTimeline(), 3) + ")");
    Check(lv_group_get_focused(G()) == widgets::TimelineRow(TodosTimeline(), 3) && !widgets::ToastShowing(), "the focus is on that row, and the outcome Details told is not told again");
    SaveFrame("list_todos_after_back");
    folloup::Use(folloup::FollowupsVariant::kF1);
    OpenIn("followups", FollowupsTimeline, 4);
    Check(router::Depth() == 3 && TextOf(P().words.label).empty() && RowWords(FollowupsTimeline(), 4) == "No transcript", "Follow-ups: the audio-only rec-05 opens with no transcript, its row saying so");
    Click(P().transcribe);
    folloup::FinishDetailsTranscription(true);
    fd::Apply(folloup::Details(), folloup::Status());
    Click(P().back);
    Check(StartsWith(RowWords(FollowupsTimeline(), 4), "Send Maya the") && lv_group_get_focused(G()) == widgets::TimelineRow(FollowupsTimeline(), 4),
          "Follow-ups: Back shows the transcript in the row, the focus on it (" + RowWords(FollowupsTimeline(), 4) + ")");
}

// A running wait comes back on the list after Back, with the row saying Transcribing…; the request is the list's own, so Details and the list tell one request.
void TestWaitComesBack()
{
    OpenNote(2);
    Click(P().back);
    Check(router::Depth() == 2 && widgets::ToastShowing() && ToastWords() == "Transcribing\xE2\x80\xA6", "Notes: Back with the request running shows the wait on the list");
    Check(RowWords(NotesTimeline(), 2) == "Transcribing\xE2\x80\xA6", "and the row says Transcribing\xE2\x80\xA6");
    SaveFrame("list_n5_wait_after_back");
    folloup::Use(folloup::TodosVariant::kD5);
    OpenIn("todos", TodosTimeline, 3);
    Check(folloup::Details().transcribe.generation == folloup::Todos().transcribe.generation && ToastWords() == "Transcribing\xE2\x80\xA6", "To-dos: Details has the list's request");
    Click(P().back);
    Check(widgets::ToastShowing() && ToastWords() == "Transcribing\xE2\x80\xA6" && RowWords(TodosTimeline(), 3) == "Transcribing\xE2\x80\xA6", "Back: the wait and the row come back");
    // The outcome told on Details is the list's too: it lands in the list's deck and the list says nothing more.
    router::PushRoute("details", "todo-04");
    Settle();
    folloup::FinishDetailsTranscription(true);
    fd::Apply(folloup::Details(), folloup::Status());
    Check(folloup::Todos().transcribe.phase == folloup::TranscribePhase::kSucceeded && folloup::Todos().transcribe.told, "the outcome landed on the list's request, told");
    Click(P().back);
    Check(!widgets::ToastShowing() && StartsWith(RowWords(TodosTimeline(), 3), "Order the compost"), "Back: no toast, the row has the transcript");
}

// Follow-ups' recordings keep Details' own request: Back and Open find it running, a failure lands once and returns the row, and a told outcome never shows the wait again.
void TestFollowupsOwnRequest()
{
    folloup::Use(folloup::NotesVariant::kN1);  // no request running in Notes or To-dos: one request runs at a time across them
    folloup::Use(folloup::TodosVariant::kD1);
    folloup::Use(folloup::FollowupsVariant::kF1);
    OpenIn("followups", FollowupsTimeline, 4);
    Click(P().transcribe);
    const uint32_t generation = folloup::Details().transcribe.generation;
    Click(P().back);
    Check(RowWords(FollowupsTimeline(), 4) == "Transcribing\xE2\x80\xA6", "Follow-ups: Back shows the row Transcribing\xE2\x80\xA6");
    router::PushRoute("details", "rec-05");
    Settle();
    Check(ToastWords() == "Transcribing\xE2\x80\xA6" && Disabled(P().transcribe) && folloup::Details().transcribe.generation == generation && !folloup::StartDetailsTranscription(),
          "Open again: the wait is back, Transcribe disabled and a second request refused");
    folloup::FinishDetailsTranscription(false);
    fd::Apply(folloup::Details(), folloup::Status());
    Check(ToastWords() == "Couldn\xE2\x80\x99t transcribe. Try again." && !Disabled(P().transcribe), "a failure lands: told, and Transcribe is enabled again");
    Click(P().back);
    Check(RowWords(FollowupsTimeline(), 4) == "No transcript", "Back: the row says No transcript again");
    router::PushRoute("details", "rec-05");
    Settle();
    Check(!widgets::ToastShowing() && !Disabled(P().transcribe), "Open after the failure was told: no wait, no news");
    // The deck's own row at Transcribing… with that request over (F1's rec-09 after a reload): a new request starts, its outcome not yet told.
    Click(P().back);
    folloup::Use(folloup::FollowupsVariant::kF1);
    router::PushRoute("details", "rec-09");
    Settle();
    Check(ToastWords() == "Transcribing\xE2\x80\xA6" && Disabled(P().transcribe) && folloup::Details().transcribe.generation > generation && !folloup::Details().transcribe.told,
          "rec-09 reads Transcribing\xE2\x80\xA6 in its deck: a new request, its wait shown");
}

// One request runs at a time: Transcribe on another recording waits, says why and shows no wait of its own; the news is for the recording on show; its end gives Transcribe back.
void TestOtherRecordingBusy()
{
    Open(DetailsVariant::kI1);  // Details' own request is idle: the one running is the note's
    OpenNote(8);  // N5: note-03 is being transcribed; note-09 is audio only
    Check(!ToastOnDetails() && Disabled(P().transcribe) && folloup::Details().transcribe.phase == folloup::TranscribePhase::kIdle, "another recording's request: no wait on Details, Transcribe disabled");
    Check(folloup::Details().other_busy && TextOf(P().empty_words) == "Another recording is being transcribed. Try again when it\xE2\x80\x99s done." && widgets::DisabledReason(P().transcribe) == P().empty_words,
          "the line says why, as Transcribe's reason");
    Check(!folloup::StartDetailsTranscription(), "the guard is global: a second request is refused");
    folloup::FinishNoteTranscription(true);
    fd::Apply(folloup::Details(), folloup::Status());
    Check(!ToastOnDetails() && !Disabled(P().transcribe) && TextOf(P().empty_words) == "No transcript yet", "its end is no news here: Transcribe is back, and Details says nothing");
    OpenNote(0);  // a recording with its transcript, the request of note-03 running again: nothing of it on Details
    Check(!Hidden(P().words.frame) && !ToastOnDetails(), "a recording with a transcript shows no wait for another's request");
    Check(folloup::FinishDetailsTranscription(true) && !folloup::FinishDetailsTranscription(true), "Finish lands the list's request once, whichever recording is on show");
    Open(DetailsVariant::kI1);  // a variant's own request goes with it, so a Follow-ups recording opened next has none
    folloup::Use(folloup::FollowupsVariant::kF1);
    OpenIn("followups", FollowupsTimeline, 0);
    Check(!folloup::FinishDetailsTranscription(false) && TextOf(P().words.label) == "Send Maya the revised budget by Friday", "Finish with no request running on a Follow-ups recording lands nothing");
}

// One request runs at a time across the owners: Follow-ups' own request holds a note's Transcribe back with the busy line, and a note's request holds a Follow-ups recording's.
void TestOneRequestAcrossOwners()
{
    const char *busy = "Another recording is being transcribed. Try again when it\xE2\x80\x99s done.";
    folloup::Use(folloup::TodosVariant::kD1);  // no request running in To-dos
    folloup::Use(folloup::NotesVariant::kN1);  // nor in Notes
    folloup::Use(folloup::FollowupsVariant::kF1);
    OpenIn("followups", FollowupsTimeline, 4);
    Click(P().transcribe);
    Click(P().back);
    OpenIn("notes", NotesTimeline, 2);  // note-03: audio only, nothing under way for it
    Check(Disabled(P().transcribe) && folloup::Details().other_busy && TextOf(P().empty_words) == busy && !ToastOnDetails() && !folloup::StartDetailsTranscription(),
          "Follow-ups' request running: a note's Transcribe is disabled with the busy line, and a request is refused");
    Check(Coords(P().empty_words).H() == 3 * 32 && lv_group_get_focused(G()) == P().back_half && !Ringed(P().back_half), "the busy line takes three lines of `caption`, and Details opens on Back with no ring");
    SaveFrame("o4_other_busy");
    Open(DetailsVariant::kI1);  // a variant's own request goes with it
    folloup::Use(folloup::NotesVariant::kN5);  // note-03 transcribing in Notes
    folloup::Use(folloup::FollowupsVariant::kF1);
    OpenIn("followups", FollowupsTimeline, 4);
    Check(Disabled(P().transcribe) && folloup::Details().other_busy && TextOf(P().empty_words) == busy && !folloup::StartDetailsTranscription(),
          "a note's request running: a Follow-ups recording's Transcribe is disabled with the busy line, and a request is refused");
    folloup::FinishNoteTranscription(true);
    fd::Apply(folloup::Details(), folloup::Status());
    Check(!Disabled(P().transcribe) && TextOf(P().empty_words) == "No transcript yet", "when the note's request ends, Transcribe is enabled again");
}

// A request ended and not yet told is never taken over by an Open on a row that says Transcribing…: its outcome is still there to tell.
void TestUntoldOutcomeKept()
{
    folloup::Use(folloup::TodosVariant::kD1);
    folloup::Use(folloup::NotesVariant::kN1);
    folloup::Use(DetailsVariant::kI1);  // Details' own request is idle
    folloup::Use(folloup::FollowupsVariant::kF1);
    Check(folloup::OpenDetails("rec-05") && folloup::StartDetailsTranscription() && folloup::FinishDetailsTranscription(false), "rec-05's request starts and fails with nobody to tell it");
    folloup::Use(folloup::FollowupsVariant::kF1);  // the deck loaded again: rec-09 reads Transcribing…, rec-05 none
    Check(folloup::OpenDetails("rec-09") && folloup::Details().transcribe.phase == folloup::TranscribePhase::kIdle, "rec-09 starts no request while an outcome waits to be told");
    Check(folloup::OpenDetails("rec-05") && folloup::Details().transcribe.phase == folloup::TranscribePhase::kFailed && !folloup::Details().transcribe.told, "and rec-05's outcome is still there, untold");
}

// A transcript that lands while the focus is on a footer tile leaves it there: the ring goes to the words only from Details' own controls.
void TestRingStaysOnTile()
{
    Open(DetailsVariant::kI3);
    Click(P().transcribe);
    lv_group_focus_obj(Tile(1));
    folloup::FinishDetailsTranscription(true);
    fd::Apply(folloup::Details(), folloup::Status());
    Check(!Hidden(P().words.frame) && lv_group_get_focused(G()) == Tile(1) && !Ringed(P().words.root), "the transcript lands with the focus on a footer tile: it stays there");
    Open(DetailsVariant::kI3);
    Ring(P().transcribe);
    Click(P().transcribe);
    folloup::FinishDetailsTranscription(true);
    fd::Apply(folloup::Details(), folloup::Status());
    Check(lv_group_get_focused(G()) == P().words.root && Ringed(P().words.root), "with the focus on Back (where it waits), it goes to the words, ringed");
}

// A transcription already running when Details opens: the wait toast, Transcribe disabled with the toast as its reason, the focus on Back; the outcome replaces the wait.
void TestRunningAtOpen()
{
    const int ok0 = s_success, bad0 = s_error;
    Open(DetailsVariant::kI4);
    Check(widgets::ToastShowing() && ToastWords() == "Transcribing\xE2\x80\xA6" && s_success == ok0 && s_error == bad0, "I4 opens on the wait toast with no sound");
    Check(Disabled(P().transcribe) && widgets::DisabledReason(P().transcribe) == widgets::ToastNow().words, "Transcribe is disabled, the toast its reason");
    Check(lv_group_get_focused(G()) == P().back_half && !Ringed(P().back_half), "Details opens on Back, with no ring, Transcribe being unavailable");
    Check(TextOf(P().empty_words) == "No transcript yet", "the page says No transcript yet while the transcription runs");
    Check(!Ringed(P().back_half), "the ring is off Back while the toast covers it");
    SaveFrame("i4_wait");
    folloup::FinishDetailsTranscription(true);
    fd::Apply(folloup::Details(), folloup::Status());
    Check(ToastWords() == "Transcript saved" && s_success == ok0 + 1, "the outcome replaces the wait");
    // A recording whose transcription runs for a recording of another deck is none of Details'.
    Open(DetailsVariant::kI3);
    Check(!widgets::ToastShowing() && !Disabled(P().transcribe), "a recording no transcription is made for opens quiet, Transcribe enabled");
}

// No Gemini: Transcribe disabled, the line says why in three lines and is its linked reason, the focus never on it; the cause clearing gives no focus back.
void TestNoGemini()
{
    Open(DetailsVariant::kI5);
    const fd::Parts p = P();
    const char *cause = "Transcribing needs Gemini. Check its key on the FolloUp setup page.";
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
    Check(folloup::Details().transcribe.phase == folloup::TranscribePhase::kIdle && !widgets::ToastShowing() && s_success == ok0 && s_error == bad0,
          "a press that reaches it asks the model nothing, and tells nothing");
    // Gemini comes back: the line is "No transcript yet", Transcribe enabled, and the focus stays where it was.
    folloup::SetDetailsGemini(true);
    fd::Apply(folloup::Details(), folloup::Status());
    Check(TextOf(p.empty_words) == "No transcript yet" && !Disabled(p.transcribe) && widgets::DisabledReason(p.transcribe) == nullptr, "when Gemini is ready again the line and the button are as for I3");
    Check(lv_group_get_focused(G()) == p.back_half, "a cause that clears gives the focus no way back to Transcribe");
    // And goes while Details is up.
    folloup::SetDetailsGemini(false);
    fd::Apply(folloup::Details(), folloup::Status());
    Check(TextOf(p.empty_words) == cause && Disabled(p.transcribe), "Gemini lost: the cause stands again");
}

// A follow-up shows its pin before the tag; no date and no time say so; the extremes fit the header line's 448 px.
void TestHeaderLine()
{
    Open(DetailsVariant::kI6);
    fd::Parts p = P();
    const Box line = Coords(p.line.root), tag6 = Coords(p.line.tag), pin6 = Coords(p.line.pin);
    Check(!Hidden(p.line.pin) && !Hidden(p.line.tag), "I6: a follow-up shows the pin and the tag in the header line");
    Check(tag6.x2 == 463 && tag6.y1 == 124 && pin6.x2 < tag6.x1 && tag6.x1 - (pin6.x2 + 1) <= dt::kSpacingXs + 4, "the tag is flush with the column and the pin stands just before it (" + N(pin6.x2) + " to " + N(tag6.x1) + ")");
    Check(Coords(p.line.duration).x2 < pin6.x1 && line.x1 == 16, "and the pin stands clear of the length");
    Ring(p.back);  // the approved draw's pinned idea has the ring on Back
    SaveFrame("i6_pinned");
    Open(DetailsVariant::kI7);
    p = P();
    Check(TextOf(p.title) == "Details" && TextOf(p.line.time) == "Time not set", "I7: no date reads Details and no time Time not set");
    Check(!Hidden(p.line.tag) && TextOf(Child(p.line.tag, 0)) == "Note" && Coords(p.line.tag).x2 == 463, "the tag, Note, stands at the header line's right end");
    SaveFrame("i7_nodate");
    Open(DetailsVariant::kI8);
    p = P();
    const Box tag = Coords(p.line.tag), pin = Coords(p.line.pin), dur = Coords(p.line.duration);
    Check(TextOf(p.title) == "Wed 26 Nov 2025" && TextOf(p.line.time) == "10:42 AM" && TextOf(p.line.duration) == "10 s", "I8: the widest title, time and length");
    Check(!Hidden(p.line.tag) && TextOf(Child(p.line.tag, 0)) == "To-do" && tag.x2 == 463 && tag.y1 == 124 && tag.H() == 32, "the widest tag, To-do, stands flush with the column, in the line's row");
    Check(!Hidden(p.line.pin) && pin.x2 < tag.x1 && dur.x2 < pin.x1, "the length, the pin and the tag clear each other (" + N(pin.x1 - dur.x2) + " px to the pin, " + N(tag.x1 - pin.x2) + " to the tag)");
    Check(Coords(p.line.time).x2 < Coords(p.line.dot).x1, "the widest line fits in 448");
    SaveFrame("i8_extremes");
}

// Open from each list pushes Details on the recording's id; the title is the day it stands in; Back returns to the row.
void TestOpenFromLists()
{
    // Follow-ups: F1's first recording, rec-01.
    folloup::Use(folloup::FollowupsVariant::kF1);
    router::PopToRoot();
    Settle();
    router::PushRoute("followups");
    Settle();
    lv_obj_t *row = widgets::TimelineRow(*folloup::followups::TimelineParts(), 0);
    lv_group_focus_obj(row);
    Click(row);
    Check(widgets::SelectSheetOpen(), "Follow-ups: OK on a recording opens its actions");
    Click(lv_group_get_obj_by_index(G(), 0));
    Check(router::Depth() == 3 && P().root != nullptr, "Open on a follow-up pushes Details over Follow-ups");
    Check(TextOf(P().title) == "Today" && TextOf(P().line.time) == "9:15 AM" && TextOf(P().line.duration) == "8 s" && TextOf(Child(P().line.tag, 0)) == "To-do" &&
              TextOf(P().words.label) == "Send Maya the revised budget by Friday",
          "it shows rec-01 as Follow-ups holds it: Today, 9:15 AM, 8 s, To-do and its words");
    Check(!Hidden(P().line.pin), "every recording in Follow-ups is a follow-up, so its pin shows");
    Click(P().back);
    Check(router::Depth() == 2 && folloup::followups::Root() != nullptr, "Back returns to Follow-ups");
    // The list is applied again on return, so its rows are the model's, built again: the focus is on the same recording's row.
    Check(lv_group_get_focused(G()) == widgets::TimelineRow(*folloup::followups::TimelineParts(), 0), "with the focus on the recording it was opened from");
    // Notes: N1's second note, a follow-up (note-02, Idea, 8:40 AM).
    folloup::Use(folloup::NotesVariant::kN1);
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

// Open on an audio-only to-do: Transcribe there writes the transcript through to the to-do's deck.
void TestOpenFromTodos()
{
    lv_obj_t *row = nullptr;
    // To-dos: D1's fourth, audio only (todo-04, Sat 28 Nov, 6:30 PM).
    folloup::Use(folloup::TodosVariant::kD1);
    router::PopToRoot();
    Settle();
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
    // Transcribe here puts the transcript in the to-do's deck too, so the list built again shows it.
    Click(P().transcribe);
    Check(ToastWords() == "Transcribing\xE2\x80\xA6", "Transcribe from a to-do's Open asks for the transcription");
    folloup::FinishDetailsTranscription(true);
    fd::Apply(folloup::Details(), folloup::Status());
    Check(ToastWords() == "Transcript saved", "and the outcome is told");
    const folloup::FollowupItem &saved = folloup::Todos().list.days[1].items[0];
    Check(std::string(saved.recording_id) == "todo-04" && !saved.audio_only && saved.body == folloup::FollowupBody::kTranscript, "the to-do's deck has the transcript (the archive is shared)");
    Click(P().back);
    Check(router::Depth() == 2, "Back returns to To-dos");
    // Opened again, the recording has its transcript.
    row = widgets::TimelineRow(*folloup::todos::TimelineParts(), 3);
    lv_group_focus_obj(row);
    Click(row);
    Click(lv_group_get_obj_by_index(G(), 0));
    Check(!Hidden(P().words.frame) && Hidden(P().transcribe), "opened again, todo-04 shows its transcript and no Transcribe");
    // A deck never built was never opened from: Details does not load it, nor change the bar.
    router::PopToRoot();
    Settle();
}

// The Sticky tile opens the overlay over Details, and Close gives the buttons back.
void TestStickyTile()
{
    Open(DetailsVariant::kI1);
    lv_group_focus_obj(Tile(3));
    Click(Tile(3));
    Check(folloup::sticky::IsOpen() && router::Depth() == 2, "the footer's Sticky tile opens the overlay over Details");
    Click(folloup::sticky::PartsOpen().close);
    Check(!folloup::sticky::IsOpen() && lv_group_get_focused(G()) == Tile(3), "Close closes it and the focus goes back to the tile");
}

// The model: the variants, the open by id, the guard and the outcomes.
void TestModel()
{
    folloup::Use(DetailsVariant::kI3);
    Check(!folloup::Details().item.has_transcript && folloup::Details().gemini && folloup::Details().transcribe.phase == folloup::TranscribePhase::kIdle, "I3: audio only, Gemini ready, no request");
    Check(folloup::StartDetailsTranscription() && folloup::Details().transcribe.generation == 1 && !folloup::StartDetailsTranscription(), "a request starts once at a time");
    Check(folloup::FinishDetailsTranscription(true) && folloup::Details().item.has_transcript && !folloup::FinishDetailsTranscription(true), "its outcome lands once and gives the recording its transcript");
    Check(!folloup::StartDetailsTranscription(), "a recording with its transcript is never transcribed");
    folloup::Use(DetailsVariant::kI5);
    Check(!folloup::StartDetailsTranscription() && folloup::Details().transcribe.phase == folloup::TranscribePhase::kIdle, "with no Gemini a request is refused");
    folloup::Use(DetailsVariant::kI4);
    Check(folloup::Details().transcribe.phase == folloup::TranscribePhase::kStarted && !folloup::StartDetailsTranscription(), "I4 holds a request in flight, and a second is refused");
    folloup::Use(DetailsVariant::kI1);
    Check(std::string(folloup::Details().item.recording_id) == "detail-01" && folloup::OpenDetails("detail-01"), "a variant's own recording is opened as the variant has it");
    // The deck's own states carry over: a recording being transcribed in To-dos is being transcribed here.
    folloup::Use(folloup::TodosVariant::kD5);
    Check(folloup::OpenDetails("todo-04") && folloup::Details().transcribe.phase == folloup::TranscribePhase::kStarted, "a recording being transcribed in its deck is being transcribed in Details");
    folloup::Use(folloup::FollowupsVariant::kF4);
    Check(folloup::OpenDetails("rec-41") && std::string(folloup::Details().item.date) == "Today" && std::string(folloup::Details().item.time) == "10:42 AM", "Follow-ups' F4 opens rec-41 on its day");
    Check(folloup::OpenDetails("rec-44") && std::string(folloup::Details().item.date) == "Wed 26 Nov 2025", "and the other year's recording on its own day");
}

void RunChecks()
{
    TestLayout();
    TestRefused();
    TestReading();
    TestAudioOnly();
    TestBack();
    TestTranscribe();
    TestTranscribeLimit();
    TestEmptyBlock();
    TestRequestSurvivesBack();
    TestNotesCallbackStaysAway();
    TestRowsFollowOnBack();
    TestWaitComesBack();
    TestFollowupsOwnRequest();
    TestOtherRecordingBusy();
    TestOneRequestAcrossOwners();
    TestUntoldOutcomeKept();
    TestRingStaysOnTile();
    TestRunningAtOpen();
    TestNoGemini();
    TestHeaderLine();
    TestOpenFromLists();
    TestOpenFromTodos();
    TestStickyTile();
    TestModel();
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
    app_hooks::OnHomeBuilt(folloup::home::Build);
    app_hooks::OnHomeEntered(folloup::home::Enter);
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
