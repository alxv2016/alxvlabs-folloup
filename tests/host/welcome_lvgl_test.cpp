// Host test of Welcome (components/folloup/welcome.cpp) on LVGL's real objects, the real fonts, the real widgets, the real router, the kit's carousel and its art, on the computer with no board:
// the six cards drawn as the glass draws them, partial and full, to build/host/welcome/*.pgm for the gate-2 sheet beside the approved mock, and what must hold of them: the card and every box in it
// as the 26 px scale leaves them, each card's words fitting above its illustration with no ink touched, each illustration's labels inside the card and clear of the art's ink, card 4's two-line
// label, the walk and where it opens, the first press showing the focus only, Next, Back, Done and Skip, the first run's path to Home and Settings' path back to Settings, the first-run flag, the
// hold recording over Welcome without leaving, the accessible names and the one footer Welcome has (FOLLOUP_UI_PORT §18).
// Every state is drawn from the live model over the services' stand-ins (tests/host/stand_ins/world.h, FOLLOUP_UI_PORT §6, step 3b): the first run is NVS's app_state/onboarded not
// kept, read at the boot's kBoardUp; Welcome always opens on card 1 and reaches the others by Next, as a person turns them; the bar is the clock, the gauge, Wi-Fi joined and Gemini's star.
// host-sources: @tests/host/stand_ins/live.sources
// Build and run: bash tests/host/run.sh welcome_lvgl

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <string>
#include <sys/stat.h>
#include <vector>

#include "app_hooks.h"
#include "design_tokens.h"
#include "../../components/app_shell/screen_home.h"
#include "../../components/folloup/details.h"
#include "../../components/folloup/footer.h"
#include "../../components/folloup/home.h"
#include "../../components/folloup/model.h"
#include "../../components/folloup/news.h"
#include "../../components/folloup/notes.h"
#include "../../components/folloup/record.h"
#include "../../components/folloup/settings.h"
#include "../../components/folloup/sticky.h"
#include "../../components/folloup/summary.h"
#include "../../components/folloup/time_page.h"
#include "../../components/folloup/timeline_page.h"
#include "../../components/folloup/todos.h"
#include "../../components/folloup/vibe.h"
#include "../../components/folloup/welcome.h"
#include "../../components/folloup/wifi.h"
#include "language/language.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "stand_ins/glass_words.h"
#include "stand_ins/language_choice.h"
#include "stand_ins/world.h"
#include "ui.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"

namespace dt = design_tokens;
namespace wl = folloup::welcome;
namespace rec = folloup::record;
namespace session = recording_session_service;
using recording_archive_service::RecordingTag;

// --- The stand-ins for lvgl_display's side ----------------------------------------------------------------------------------------

namespace {
lv_indev_t *s_keys = nullptr;
lv_group_t *s_bound = nullptr;
uint32_t s_ms = 0;
void (*s_key_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
void (*s_touch_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
lv_indev_t *s_touch = nullptr;
lv_point_t s_point = {0, 0};
bool s_finger = false;
int s_success = 0, s_error = 0, s_at_end = 0, s_start = 0, s_stop = 0;

struct KeyRead {
    uint32_t key;
    bool pressed;
};
std::deque<KeyRead> s_reads;
uint32_t s_last_key = LV_KEY_ENTER;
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
    s_start += cue == Cue::kRecordingStart;
    s_stop += cue == Cue::kRecordingStop;
}
}  // namespace lvgl_display

namespace {

constexpr int kW = 480, kH = 800;
constexpr int kCards = 6;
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

int s_flushes = 0;
void Flush(lv_display_t *display, const lv_area_t *, uint8_t *)
{
    ++s_flushes;
    lv_display_flush_ready(display);
}

// What the shell's first start drew, for TestBoot: the stack and the top screen straight after SetRoot, the flushes before and after the first refresh, and that frame.
struct Boot {
    int depth = 0;
    bool on_top = false;
    int flushes_before = 0, flushes_after = 0;
    std::vector<uint8_t> frame;
};
Boot s_boot;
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
int s_gap_top = 0;  // a frame's first row of picture ink, for its geometry line, 0 for none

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
wl::Parts P() { return wl::PartsNow(); }
lv_obj_t *CardBox() { return P().carousel.card; }
lv_obj_t *TitleOf() { return Child(CardBox(), 0); }
lv_obj_t *WordsOf() { return Child(CardBox(), 1); }
int Shown() { return widgets::CarouselIndex(P().carousel); }
lv_obj_t *Holder(int card) { return widgets::CarouselPicture(P().carousel, card); }
// Home's own root is the active screen: one of Home's rows stands in it.
bool HomeIsUp() { return folloup::home::Row(0) != nullptr && lv_obj_get_screen(folloup::home::Row(0)) == lv_screen_active(); }
bool Visible(lv_obj_t *o) { return !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN); }
bool Ringed(lv_obj_t *o) { return lv_obj_has_state(o, LV_STATE_FOCUS_KEY); }
std::string Label(lv_obj_t *button) { return TextOf(Child(button, 0)); }

// The indicator row: the counter, the dots and Skip.
lv_obj_t *IndicatorRow() { return Child(lv_obj_get_parent(CardBox()), lv_obj_get_index(CardBox()) + 1); }
lv_obj_t *Dots() { return Child(IndicatorRow(), 1); }

// How many lines a wrapped label takes: its height with the line space it stands on, over the pitch.
int Lines(lv_obj_t *label)
{
    const lv_font_t *font = lv_obj_get_style_text_font(label, LV_PART_MAIN);
    const int space = lv_obj_get_style_text_line_space(label, LV_PART_MAIN);
    const int pad = lv_obj_get_style_pad_top(label, LV_PART_MAIN) + lv_obj_get_style_pad_bottom(label, LV_PART_MAIN);
    const int lh = lv_font_get_line_height(font);
    return (lv_obj_get_height(label) - pad + space) / (lh + space);
}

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
    const wl::Parts p = P();
    if (s_geo == nullptr || p.root == nullptr) {
        return;
    }
    Boxes boxes{"{\"name\":\"" + name + "\""};
    boxes.Add("bar", p.bar);
    boxes.Add("card", p.carousel.card);
    boxes.Add("title", TitleOf());
    boxes.Add("words", WordsOf());
    lv_obj_t *holder = Holder(Shown());
    boxes.Add("art", holder);
    if (holder != nullptr) {
        for (uint32_t i = 1; i < lv_obj_get_child_count(holder); ++i) {
            boxes.Add("label" + N(static_cast<int>(i)), Child(holder, i));
        }
    }
    if (s_gap_top > 0) {  // the room between the words and the picture's first row of ink
        boxes.json += ",\"gap\":[44," + N(Coords(WordsOf()).y2 + 1) + ",435," + N(s_gap_top - 1) + "]";
        s_gap_top = 0;
    }
    boxes.Add("counter", p.carousel.counter);
    boxes.Add("dots", Dots());
    boxes.Add("skip", p.carousel.skip);
    boxes.Add("back", p.carousel.back);
    boxes.Add("next", p.carousel.next);
    boxes.json += "}\n";
    std::fputs(boxes.json.c_str(), s_geo);
    std::fflush(s_geo);
}

void Render()
{
    lv_obj_invalidate(lv_screen_active());
    lv_obj_invalidate(lv_layer_top());
    lv_refr_now(nullptr);
}

void SaveFrame(const std::string &name)
{
    Render();
    SavePgm("build/host/welcome/" + name + "_partial.pgm", true);
    SavePgm("build/host/welcome/" + name + "_full.pgm", false);
    SaveBoxes(name);
}

// --- Helpers ---------------------------------------------------------------------------------------------------------------------------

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

// The first-run flag as NVS keeps it: app_state/onboarded stored, and not 0 (the old's OnboardingViewed).
bool Seen() { return world::onboarded_stored && world::onboarded_value != 0; }

// The next boot a first run: the flag erased from NVS, as the bench word `welcome unset` does, and the live model booted again, which reads it at kBoardUp.
void BootFirstRun()
{
    world::onboarded_stored = false;
    world::Boot();
}

// Anything over the stack closed, and Home alone on it.
void ToHome()
{
    if (widgets::SelectSheetOpen()) widgets::CloseSelectSheet();
    router::DismissOverlays();
    folloup::sticky::Close();
    widgets::ClearToast();
    router::PopToRoot();
    Settle();
}

// Next pressed `card` times: Welcome always opens on card 1, and a person turns to the others.
void TurnTo(int card)
{
    for (int i = 0; i < card; ++i) {
        Click(P().carousel.next);
    }
}

// The first run's Welcome over Home, turned to card `card` (0 to 5), no ring: the flag not kept, and Home's first-run step opening it. A boot that already marked it seen is booted again
// with the flag erased.
void OpenCard(int card)
{
    ToHome();
    if (Seen()) {
        BootFirstRun();
    }
    wl::OpenAtFirstRun();
    Settle();
    TurnTo(card);
}

// Settings' Setup guide opening Welcome over Settings, turned to card `card`; the flag as it is.
void OpenFromSettings(int card)
{
    ToHome();
    router::PushRoute("settings");
    Settle();
    Click(folloup::settings::PartsNow().setup_guide);
    TurnTo(card);
}

void ReadKeys(lv_indev_t *indev, lv_indev_data_t *data)
{
    bool pressed = false;
    if (!s_reads.empty()) {
        s_last_key = s_reads.front().key;
        pressed = s_reads.front().pressed;
        s_reads.pop_front();
    }
    data->key = s_last_key;
    data->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    if (s_key_hook != nullptr) {
        s_key_hook(indev, data);
    }
}

// A press and a release of `key`, through the router's hook and LVGL's keypad processing.
void PressKey(uint32_t key)
{
    s_reads.push_back({key, true});
    lv_indev_read(s_keys);
    s_reads.push_back({key, false});
    lv_indev_read(s_keys);
    Settle();
}

void Ok() { PressKey(LV_KEY_ENTER); }

void ReadTouch(lv_indev_t *indev, lv_indev_data_t *data)
{
    data->point = s_point;
    data->state = s_finger ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    if (s_touch_hook != nullptr) {
        s_touch_hook(indev, data);
    }
}

void Finger(int32_t x, int32_t y, bool down)
{
    s_point = {x, y};
    s_finger = down;
    s_ms += 10;
    lv_indev_read(s_touch);
    lv_timer_handler();
}

void Tap(const Box &b)
{
    const int32_t x = (b.x1 + b.x2) / 2, y = (b.y1 + b.y2) / 2;
    Finger(x, y, true);
    Settle();
    Finger(x, y, false);
    Settle();
}

// The stops, as the walk takes them from Skip: the focus goes round once and the order is read.
std::vector<lv_obj_t *> Walk()
{
    std::vector<lv_obj_t *> out;
    lv_group_focus_obj(P().carousel.skip);
    for (uint32_t i = 0; i < lv_group_get_obj_count(G()) + 1; ++i) {
        lv_obj_t *at = lv_group_get_focused(G());
        if (!out.empty() && at == out.front()) {
            break;
        }
        out.push_back(at);
        lv_group_focus_next(G());
    }
    return out;
}

// The ink of the screen's region `r` in the frame as drawn: one byte a pixel, 1 where it is black.
std::vector<uint8_t> Ink(const Box &r)
{
    Render();
    std::vector<uint8_t> out(static_cast<size_t>(r.W() * r.H()));
    for (int y = r.y1; y <= r.y2; ++y) {
        for (int x = r.x1; x <= r.x2; ++x) {
            out[static_cast<size_t>((y - r.y1) * r.W() + (x - r.x1))] = s_l8[y * kW + x] < 128 ? 1 : 0;
        }
    }
    return out;
}

// What card `card` draws, in the card's room only: its picture, or its labels, or its words — the others hidden for the frame.
enum class Part { kPicture, kLabels };
std::vector<uint8_t> InkOf(Part part, const Box &r)
{
    lv_obj_t *holder = Holder(Shown());
    const bool pic = part == Part::kPicture;
    for (uint32_t i = 0; i < lv_obj_get_child_count(holder); ++i) {
        if ((i == 0) != pic) {
            lv_obj_add_flag(Child(holder, i), LV_OBJ_FLAG_HIDDEN);
        }
    }
    lv_obj_add_flag(TitleOf(), LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(WordsOf(), LV_OBJ_FLAG_HIDDEN);
    // Card 1's Language field stands between the words and the picture: neither's ink.
    lv_obj_t *field_host = Shown() == 0 ? lv_obj_get_parent(P().language->frame) : nullptr;
    if (field_host != nullptr) {
        lv_obj_add_flag(field_host, LV_OBJ_FLAG_HIDDEN);
    }
    std::vector<uint8_t> ink = Ink(r);
    if (field_host != nullptr) {
        lv_obj_remove_flag(field_host, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_remove_flag(TitleOf(), LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(WordsOf(), LV_OBJ_FLAG_HIDDEN);
    for (uint32_t i = 0; i < lv_obj_get_child_count(holder); ++i) {
        lv_obj_remove_flag(Child(holder, i), LV_OBJ_FLAG_HIDDEN);
    }
    return ink;
}

// The first row of ink in a mask, or -1.
int FirstInkRow(const std::vector<uint8_t> &ink, const Box &r)
{
    for (int y = 0; y < r.H(); ++y) {
        for (int x = 0; x < r.W(); ++x) {
            if (ink[static_cast<size_t>(y * r.W() + x)] != 0) {
                return r.y1 + y;
            }
        }
    }
    return -1;
}

// The least distance, in px along either axis, from any ink of `a` to any ink of `b`, up to `reach`; reach + 1 when none is that near.
bool InkAt(const std::vector<uint8_t> &mask, const Box &r, int x, int y)
{
    return x >= 0 && x < r.W() && y >= 0 && y < r.H() && mask[static_cast<size_t>(y * r.W() + x)] != 0;
}

// The least distance from the ink at (x, y) to any ink of `b` within `reach`; reach + 1 when none.
int NearestInk(const std::vector<uint8_t> &b, const Box &r, int x, int y, int reach)
{
    int best = reach + 1;
    for (int dy = -reach; dy <= reach; ++dy) {
        for (int dx = -reach; dx <= reach; ++dx) {
            if (InkAt(b, r, x + dx, y + dy)) {
                best = std::min(best, std::max(std::abs(dx), std::abs(dy)));
            }
        }
    }
    return best;
}

int Clearance(const std::vector<uint8_t> &a, const std::vector<uint8_t> &b, const Box &r, int reach)
{
    int best = reach + 1;
    for (int y = 0; y < r.H(); ++y) {
        for (int x = 0; x < r.W(); ++x) {
            if (InkAt(a, r, x, y)) {
                best = std::min(best, NearestInk(b, r, x, y, reach));
            }
        }
    }
    return best;
}

// --- What the approved tables say, as the build must show it ---------------------------------------------------------------------------

struct CardWords {
    const char *title;
    const char *words;
    const char *alt;
};
const CardWords kExpected[kCards] = {
    {"Welcome to FolloUp", "Your pocket voice notebook. Say what\xE2\x80\x99s on your mind, and FolloUp keeps it organized.", "FolloUp, by ALXV Labs"},
    {"Record by holding OK", "Hold OK and speak. Let go, then choose Note, To-do or Idea. Press OK twice to lock the screen. Recordings are kept on the SD card.",
     "The OK button on the Sticky\xE2\x80\x99s right edge, with a microphone"},
    {"Three buttons", "UP and DOWN move the focus. OK presses what has focus. The first press only shows the focus. Hold OK to record.",
     "The Sticky\xE2\x80\x99s three buttons, from the top: OK, UP, DOWN"},
    {"Sleep and power", "FolloUp sleeps when you leave it. To turn it on, hold OK. To turn it off, hold OK and UP together.", "The power button"},
    {"Summaries with Gemini", "Connect Gemini, and FolloUp transcribes your recordings and sums up your day.", "A recording becomes a transcript, then a summary"},
    {"Notes, to-dos and follow-ups", "Recordings are grouped by day. Find them in Notes and To-dos. Choose Follow up on one to keep it in view.", "FolloUp, by ALXV Labs, with a check"},
};
// What the card's labels say, one string a label, a line break as the glass breaks it.
const std::vector<std::string> kLabels[kCards] = {
    {}, {"Hold OK:\nrecord", "Press OK\ntwice to\nlock"}, {"OK: press", "Hold OK:\nrecord", "UP: move up", "DOWN:\nmove down"}, {"On: hold\nOK", "Off: hold\nOK + UP"}, {"Transcribe", "Sum up\nyour day"}, {},
};
// The gap each card's labels stand apart, box to box, where the person ruled one exactly (card 3: `md`, 2026-12-07); 0 where only `sm` at least is asked (FOLLOUP_UI_PORT §18).
constexpr int kLabelGapExact[kCards] = {0, 0, dt::kSpacingMd, 0, 0, 0};
// The words' lines and the box's last row on the 26 px scale: `caption`'s 32 px a line, a last line 26 high (the golden of the build). The
// bottoms were 241, 305, 305, 241, 241 and 309 before "p" and "q" went a cell deeper: `label`'s font box is 3 px taller and `caption`'s last line 2.
constexpr int kWordLines[kCards] = {4, 6, 6, 4, 4, 5};
constexpr int kTitleLines[kCards] = {1, 1, 1, 1, 1, 2};
constexpr int kWordsBottom[kCards] = {246, 310, 310, 246, 246, 314};
// Each illustration's size, as the kit's generator cut it (mock 5's scales).
constexpr int kArtW[kCards] = {392, 345, 392, 373, 382, 367};
constexpr int kArtH[kCards] = {329, 290, 329, 313, 321, 308};
// Px each picture stands below the card's inner foot: card 3's words end 5 px lower since "p" and "q" went a cell deeper, so its picture drops 5 to keep `pair-lg` under them
// (the person, 2026-12-25, "Lower picture 5 px"; DESIGN → Exceptions → Welcome). Card 1's drops 52 to leave the Language field its room (APP_ARCHITECTURE §13).
constexpr int kArtDrop[kCards] = {52, 0, 5, 0, 0, 0};

// --- The checks ----------------------------------------------------------------------------------------------------------------------

// The card and every box in it as the 26 px scale leaves them: the card is the kit's, 432 by 580 at y 60; the title is `label` at the card's inset; the words stand `pair-md` under it in `caption`;
// the picture stands on the card's inner foot, at its left or centred; and the words end `pair-lg` or more above the picture's first row of ink.
void TestLayout()
{
    for (int card = 0; card < kCards; ++card) {
        OpenCard(card);
        const std::string who = "card " + N(card + 1) + ": ";
        const wl::Parts p = P();
        Check(router::Depth() == 2 && p.root != nullptr && Shown() == card, who + "Welcome is on top of Home and shows the card Next turned to");
        const Box bar = Coords(p.bar), c = Coords(p.carousel.card);
        Check(bar.y1 == 0 && bar.H() == dt::kSpacingStatusBar, who + "the status bar is Home's, 44 px");
        Check(c.x1 == 24 && c.y1 == 60 && c.W() == 432 && c.H() == 580 && c.y2 == 639, who + "the card is 432 by 580 at (24, 60), `md` under the bar (" + N(c.x1) + "," + N(c.y1) + " " + N(c.W()) + "x" + N(c.H()) + ")");
        const Box title = Coords(TitleOf()), words = Coords(WordsOf());
        Check(TextOf(TitleOf()) == kExpected[card].title && TextOf(WordsOf()) == kExpected[card].words, who + "the approved title and words");
        Check(lv_obj_get_style_text_font(TitleOf(), LV_PART_MAIN) == ui::Font(ui::Type::kLabel), who + "the title is `label`");
        Check(lv_obj_get_style_text_font(WordsOf(), LV_PART_MAIN) == ui::Font(ui::Type::kCaption), who + "the words are `caption`");
        Check(title.x1 == 44 && title.y1 == 80 && title.x2 == 435, who + "the title stands at the card's inset, 20 in, at y 80 (" + N(title.x1) + "," + N(title.y1) + ")");
        Check(Lines(TitleOf()) == kTitleLines[card], who + "the title takes " + N(kTitleLines[card]) + " line(s) (" + N(Lines(TitleOf())) + ")");
        Check(words.y1 == title.y2 + 1 + dt::kSpacingPairMd && words.x1 == 44, who + "the words stand `pair-md` 16 under the title (" + N(words.y1 - title.y2 - 1) + ")");
        Check(Lines(WordsOf()) == kWordLines[card] && words.y2 == kWordsBottom[card], who + "the words take " + N(kWordLines[card]) + " lines and end at y " + N(kWordsBottom[card]) + " (" + N(Lines(WordsOf())) + " lines, y " + N(words.y2) + ")");
        lv_obj_t *holder = Holder(card);
        Check(holder != nullptr, who + "it has an illustration");
        const Box h = Coords(holder), pic = Coords(Child(holder, 0));
        Check(h.x1 == 44 && h.W() == 392 && h.y2 == 619 + kArtDrop[card] && h.H() == kArtH[card], who + "the illustration's holder is the room wide and ends on the card's inner foot, y 619, card 1's 52 and card 3's 5 lower ("+ N(h.x1) + " " + N(h.W()) + "x" + N(h.H()) + " to " + N(h.y2) + ")");
        Check(pic.W() == kArtW[card] && pic.H() == kArtH[card] && pic.y2 == 619 + kArtDrop[card], who + "the picture is " + N(kArtW[card]) + " by " + N(kArtH[card]) + ", the kit's cut");
        const bool centred = card == 0 || card == 5;
        Check(centred ? pic.x1 == 44 + (392 - kArtW[card]) / 2 : pic.x1 == 44, who + (centred ? "the picture stands centred in the room" : "the picture stands at the room's left"));
        const Box room = {44, 80, 435, 619 + kArtDrop[card]};
        const std::vector<uint8_t> art = InkOf(Part::kPicture, room);
        const int top = FirstInkRow(art, room);
        Check(top - (words.y2 + 1) >= dt::kSpacingPairLg, who + "the picture's first ink is at least `pair-lg` 24 under the words (" + N(top - (words.y2 + 1)) + ")");
        const Box field = Coords(p.language->field);
        if (card == 0) {
            const Box name = Coords(Child(p.language->frame, 0));
            Check(Visible(lv_obj_get_parent(p.language->frame)) && field.x1 == 44 && field.W() == 392 && field.y1 == 303 && field.y2 == 366, who + "the Language field is the words wide and 64 high at y 303 (" + N(field.x1) + "," + N(field.y1) + " " + N(field.W()) + "x" + N(field.H()) + ")");
            Check(name.y1 == 263 && TextOf(Child(p.language->frame, 0)) == "Language" && TextOf(p.language->value) == "English", who + "its name stands over it at y 263 and it reads the language shown (" + N(name.y1) + ")");
            Check(top - (field.y2 + 1) == 15, who + "15 px of white stand under the field, over the picture's ink (" + N(top - (field.y2 + 1)) + ")");
        } else {
            Check(!Visible(lv_obj_get_parent(p.language->frame)), who + "the Language field is card 1's alone");
        }
        for (int other = 0; other < kCards; ++other) {
            if (other != card && Holder(other) != nullptr) {
                Check(!Visible(Holder(other)), who + "card " + N(other + 1) + "'s illustration is hidden");
            }
        }
        // The rest of the screen is the kit's: the indicator row under the card, Skip at its end, the footer's Back and Next.
        Check(TextOf(p.carousel.counter) == N(card + 1) + " of 6", who + "the counter reads " + N(card + 1) + " of 6");
        Check(Label(p.carousel.skip) == "Skip" && Label(p.carousel.next) == (card == 5 ? "Done" : "Next"), who + "Skip, and Next or Done");
        Check(Visible(p.carousel.back) == (card != 0), who + "Back is on cards 2 to 6");
        const Box next = Coords(p.carousel.next), skip = Coords(p.carousel.skip);
        Check(next.y1 == 720 && next.H() == 64 && next.x2 == 454 && skip.x2 == c.x2, who + "Next stands at the foot, 64 high, where the kit's carousel puts it, and Skip flush with the card's right edge");
        s_gap_top = top;
        SaveFrame("card" + N(card + 1));
    }
}

// The runs of rows that carry picture ink in screen column `x`, within the room's rows: each as {first row, last row}.
std::vector<std::pair<int, int>> InkRuns(const std::vector<uint8_t> &mask, const Box &room, int x)
{
    std::vector<std::pair<int, int>> runs;
    int start = -1;
    for (int y = 0; y <= room.H(); ++y) {
        const bool on = y < room.H() && InkAt(mask, room, x - room.x1, y);
        if (on && start < 0) {
            start = y;
        } else if (!on && start >= 0) {
            runs.push_back({room.y1 + start, room.y1 + y - 1});
            start = -1;
        }
    }
    return runs;
}

bool Overlaps(const Box &b, const std::pair<int, int> &rows, int least)
{
    return std::min(b.y2, rows.second) - std::max(b.y1, rows.first) + 1 >= least;
}

// Where the labels stand against the picture's own marks, measured from the drawn picture: card 2's arrow runs through the middle of its label's block; card 3's labels each stand beside their
// button, "OK: press" above OK's; card 4's two arrows stand 53 px apart, so "On" is centred on its arrow, "Off" stands 8 px under it with its arrow at its first line (FOLLOUP_UI_PORT §5, §18).
void TestLabelPlaces()
{
    const Box room = {44, 80, 435, 619 + 5};  // card 3's picture stands 5 lower (kArtDrop)
    OpenCard(1);
    std::vector<std::pair<int, int>> arrow = InkRuns(InkOf(Part::kPicture, room), room, 44 + 195);
    Box hold = Coords(Child(Holder(1), 1));
    Check(arrow.size() == 1 && std::abs((arrow[0].first + arrow[0].second) - (hold.y1 + hold.y2)) <= 2, "card 2: \"Hold OK: record\"'s block is centred on its arrow (rows " + N(arrow.empty() ? 0 : arrow[0].first) + " to " + N(arrow.empty() ? 0 : arrow[0].second) + ")");

    OpenCard(2);
    const std::vector<uint8_t> art3 = InkOf(Part::kPicture, room);
    const std::vector<std::pair<int, int>> bumps = InkRuns(art3, room, 44 + 183);
    Check(bumps.size() == 3, "card 3: the device's edge has three buttons (" + N(static_cast<int>(bumps.size())) + " found)");
    const int button_of[4] = {0, 0, 1, 2};  // OK, Hold OK (the OK button again), UP, DOWN
    for (int i = 1; i < 4 && bumps.size() == 3; ++i) {  // "OK: press" stands just above OK's button: the two-line "Hold OK: record" takes its rows
        const Box b = Coords(Child(Holder(2), static_cast<uint32_t>(i + 1)));
        Check(Overlaps(b, bumps[static_cast<size_t>(button_of[i])], 6), "card 3: label " + N(i + 1) + " stands beside its button's rows (" + N(b.y1) + " to " + N(b.y2) + ")");
    }
    if (bumps.size() == 3) {
        const Box press = Coords(Child(Holder(2), 1)), record = Coords(Child(Holder(2), 2)), up = Coords(Child(Holder(2), 3));
        const Box down = Coords(Child(Holder(2), 4));
        Check(press.y1 < record.y1 && press.y1 < up.y1 && press.y1 < down.y1, "card 3: \"OK: press\" is the top label");
        Check(press.y2 < bumps[0].first, "card 3: \"OK: press\" ends above OK's button (" + N(press.y2) + " over " + N(bumps[0].first) + ")");
        Check(record.y1 - press.y2 - 1 == dt::kSpacingMd, "card 3: \"OK: press\" stands `md`, 16 px, above \"Hold OK: record\" (" + N(record.y1 - press.y2 - 1) + " px)");
        Check(record.y2 < bumps[1].first && std::abs((up.y1 + up.y2) - (bumps[1].first + bumps[1].second)) <= 2,
              "card 3: \"record\" is above UP's button, and \"UP: move up\" is centred on it");
    }

    OpenCard(3);
    arrow = InkRuns(InkOf(Part::kPicture, room), room, 44 + 210);
    const Box on = Coords(Child(Holder(3), 1)), off = Coords(Child(Holder(3), 2));
    Check(arrow.size() == 2, "card 4: two arrows stand beside the power button (" + N(static_cast<int>(arrow.size())) + " found)");
    if (arrow.size() == 2) {
        Check(std::abs((arrow[0].first + arrow[0].second) - (on.y1 + on.y2)) <= 2, "card 4: \"On\"'s arrow points at the middle of its block");
        const int first_line = 2 * off.y1 + 31;  // twice the middle of "Off: hold", the block's first line
        Check(std::abs((arrow[1].first + arrow[1].second) - first_line) <= 8 && arrow[1].first >= off.y1 && arrow[1].second <= off.y1 + 31,
              "card 4: \"Off\"'s arrow points at its first line, within 4 px of its middle (" + N(arrow[1].first) + " to " + N(arrow[1].second) + " in " + N(off.y1) + " to " + N(off.y1 + 31) + ")");
    }
}

// The illustrations' labels: in `caption`, each inside the card's room, its lines as the 26 px scale breaks them, clear of the picture's ink and of each other, and never over the words.
void TestLabels()
{
    for (int card = 0; card < kCards; ++card) {
        OpenCard(card);
        const std::string who = "card " + N(card + 1) + ": ";
        lv_obj_t *holder = Holder(card);
        const Box h = Coords(holder);
        const std::vector<std::string> &want = kLabels[card];
        Check(lv_obj_get_child_count(holder) == 1 + want.size(), who + "the illustration holds the picture and " + N(static_cast<int>(want.size())) + " label(s)");
        std::vector<Box> boxes;
        for (size_t i = 0; i < want.size(); ++i) {
            lv_obj_t *label = Child(holder, static_cast<uint32_t>(i + 1));
            const Box b = Coords(label);
            boxes.push_back(b);
            Check(TextOf(label) == want[i], who + "label " + N(static_cast<int>(i + 1)) + " reads \"" + want[i] + "\" (" + TextOf(label) + ")");
            Check(lv_obj_get_style_text_font(label, LV_PART_MAIN) == ui::Font(ui::Type::kCaption), who + "label " + N(static_cast<int>(i + 1)) + " is `caption`");
            Check(b.x1 >= h.x1 && b.x2 <= h.x2 && b.y1 >= h.y1 && b.y2 <= h.y2, who + "label " + N(static_cast<int>(i + 1)) + " stands inside the card's room (" + N(b.x1) + "," + N(b.y1) + " to " + N(b.x2) + "," + N(b.y2) + ")");
            Check(b.y1 > Coords(WordsOf()).y2, who + "label " + N(static_cast<int>(i + 1)) + " stands under the words");
        }
        // Labels stand `sm` apart at least, box to box, or exactly `kLabelGapExact` where the person ruled one (FOLLOUP_UI_PORT §18).
        for (size_t i = 0; i + 1 < boxes.size(); ++i) {
            const int gap = boxes[i + 1].y1 - boxes[i].y2 - 1;
            const std::string between = who + "labels " + N(static_cast<int>(i + 1)) + " and " + N(static_cast<int>(i + 2));
            if (kLabelGapExact[card] != 0) {
                Check(gap == kLabelGapExact[card], between + " stand exactly " + N(kLabelGapExact[card]) + " px apart (" + N(gap) + " px)");
            } else {
                Check(gap >= dt::kSpacingSm, between + " stand at least `sm` apart (" + N(gap) + " px)");
            }
        }
        if (want.empty()) {
            continue;
        }
        const Box room = {44, 80, 435, 619 + kArtDrop[card]};
        const std::vector<uint8_t> art = InkOf(Part::kPicture, room), words = InkOf(Part::kLabels, room);
        const int clear = Clearance(words, art, room, 12);
        Check(clear >= 8, who + "no label's ink is within 8 px of the picture's (" + N(clear) + ")");
        int right = 0;
        for (int y = 0; y < room.H(); ++y) {
            for (int x = 0; x < room.W(); ++x) {
                if (words[static_cast<size_t>(y * room.W() + x)] != 0) {
                    right = std::max(right, x);
                }
            }
        }
        Check(room.x1 + right <= 435 - 8, who + "the labels' ink ends at least 8 px inside the card's inset (" + N(435 - (room.x1 + right)) + ")");
    }
    // Card 4's off label breaks in two, "Off: hold" over "OK + UP", beside its arrow (the person, 2026-12-07).
    OpenCard(3);
    lv_obj_t *off = Child(Holder(3), 2);
    Check(Lines(off) == 2 && TextOf(off) == "Off: hold\nOK + UP", "card 4's off label is two lines, \"Off: hold\" over \"OK + UP\"");
    Check(Coords(off).y1 > Coords(Child(Holder(3), 1)).y2, "and stands under the on label");
}

// No instruction is drawn off the cards and no word of the old firmware's: "focus", never "ring", "frame" or "cursor"; "or use Settings" is gone.
void TestWords()
{
    for (int card = 0; card < kCards; ++card) {
        OpenCard(card);
        std::string all = TextOf(TitleOf()) + " " + TextOf(WordsOf());
        lv_obj_t *holder = Holder(card);
        for (uint32_t i = 1; i < lv_obj_get_child_count(holder); ++i) {
            all += " " + TextOf(Child(holder, i));
        }
        Check(all.find("ring") == std::string::npos && all.find("black frame") == std::string::npos && all.find("cursor") == std::string::npos && all.find("highlight") == std::string::npos,
              "card " + N(card + 1) + " says focus, never ring, black frame, cursor or highlight");
        Check(all.find("Settings") == std::string::npos && all.find("Setup guide") == std::string::npos, "card " + N(card + 1) + " names no Settings: card 4 drops \"or use Settings\"");
        Check(all.find(kExpected[card].alt) == std::string::npos, "card " + N(card + 1) + " draws no illustration description");
    }
    OpenCard(3);
    Check(TextOf(WordsOf()) == "FolloUp sleeps when you leave it. To turn it on, hold OK. To turn it off, hold OK and UP together.", "card 4's words end \"hold OK and UP together.\"");
}

// The walk is Skip, Back, then Next (Done), with card 1's Language field before Skip, no global footer; it opens on Next with no ring, and the first press shows the focus and presses nothing.
void TestWalk()
{
    for (int card = 0; card < kCards; ++card) {
        OpenCard(card);
        const wl::Parts p = P();
        const std::string who = "card " + N(card + 1) + ": ";
        Check(lv_group_get_focused(G()) == p.carousel.next && !Ringed(p.carousel.next), who + "focus opens on Next, with no ring");
        const std::vector<lv_obj_t *> walk = Walk();
        std::vector<lv_obj_t *> want = {p.carousel.skip};
        if (card != 0) {
            want.push_back(p.carousel.back);
        }
        want.push_back(p.carousel.next);
        if (card == 0) {  // read from Skip, so the field, before it, comes round last
            want.push_back(p.language->field);
            Check(lv_group_get_obj_by_index(G(), 0) == p.language->field, who + "the Language field is the walk's first stop");
        }
        Check(walk == want, who + "the walk is " + (card == 0 ? "Language, " : "") + "Skip, " + (card != 0 ? "Back, " : "") + (card == 5 ? "Done" : "Next") + ", wrapping (" + N(static_cast<int>(walk.size())) + " stops)");
    }
    OpenCard(0);
    Check(lv_obj_get_child_count(P().root) == 3, "the screen is the status bar, the content and the footer's row of Back and Next, and nothing more: no global footer (" + N(static_cast<int>(lv_obj_get_child_count(P().root))) + ")");
    const wl::Parts p = P();
    Check(lv_group_get_focused(G()) == p.carousel.next && !Ringed(p.carousel.next), "card 1 is open on Next with no ring");
    Ok();
    Check(Ringed(p.carousel.next) && Shown() == 0 && router::Depth() == 2, "the first press shows the focus on Next and presses nothing");
    SaveFrame("first_press_card1");
    Ok();
    Check(Shown() == 1 && router::Depth() == 2, "the second OK on Next turns to card 2");
}

// Skip focused on card 1, Back focused on card 3 and Done focused on card 6, as the draft draws them.
void TestFocusFrames()
{
    OpenCard(0);
    Ring(P().carousel.skip);
    Check(Ringed(P().carousel.skip), "Skip wears its ring");
    SaveFrame("skip_focus_card1");
    OpenCard(2);
    Ring(P().carousel.back);
    SaveFrame("back_focus_card3");
    OpenCard(5);
    Ring(P().carousel.next);
    SaveFrame("done_focus_card6");
    OpenCard(0);
    Ring(P().carousel.next);
    SaveFrame("next_focus_card1");
}

// Next and Back turn one card, Done and Skip leave; a swipe turns and the at-end sound sounds past the ends.
void TestTurns()
{
    OpenCard(0);
    for (int card = 1; card < kCards; ++card) {
        Click(P().carousel.next);
        Check(Shown() == card && TextOf(TitleOf()) == kExpected[card].title && Visible(Holder(card)) && !Visible(Holder(card - 1)), "Next turns to card " + N(card + 1) + ": its title, its illustration, the last one's hidden");
    }
    Check(Label(P().carousel.next) == "Done" && router::Depth() == 2, "card 6's Next reads Done and nothing has left");
    Tap(Coords(P().carousel.back));
    Check(Shown() == kCards - 2, "a tap on Back turns back to card 5");
    Tap(Coords(P().carousel.next));
    Check(Shown() == kCards - 1, "a tap on Next turns to card 6 again");
    for (int card = kCards - 2; card >= 0; --card) {
        Click(P().carousel.back);
        Check(Shown() == card, "Back turns to card " + N(card + 1));
    }
    Check(!Visible(P().carousel.back) && lv_group_get_focused(G()) == P().carousel.next, "back on card 1, Back is gone and the focus is on Next");
    // A swipe left turns one card, a swipe right back, and past the ends the at-end sound sounds.
    const int ends = s_at_end;
    const Box c = Coords(CardBox());
    auto Swipe = [&](int from, int to) {
        Finger(from, (c.y1 + c.y2) / 2, true);
        const int step = to < from ? -8 : 8;
        for (int x = from + step; step < 0 ? x >= to : x <= to; x += step) {
            Finger(x, (c.y1 + c.y2) / 2, true);
        }
        Finger(to, (c.y1 + c.y2) / 2, false);
        Settle();
    };
    Swipe(400, 300);
    Check(Shown() == 1, "a swipe left on the card turns to card 2");
    Swipe(100, 200);
    Check(Shown() == 0, "a swipe right turns back");
    Swipe(100, 200);
    Check(Shown() == 0 && s_at_end == ends + 1, "a swipe right on card 1 turns nothing and sounds at-end");
}

// DOWN from Next wraps to the Language field. Focus left anywhere else is put on it, so a wrong focus fails its own check
// and the steps after it still run.
void DownToLanguage()
{
    PressKey(LV_KEY_NEXT);
    if (lv_group_get_focused(G()) != P().language->field) {
        Ring(P().language->field);
    }
}

// Every open screen back in English, as a saved pick draws it.
void DrawEnglish()
{
    (void)language::Choose(language::Language::kEnglish);
    language::Show(language::Language::kEnglish);
    (void)router::Rebuild();
}

// By keys, from English: Cancel, the language already shown, then 中文. It leaves card 1 open in Chinese, Next ringed.
void TestLanguageByKeys()
{
    OpenCard(0);
    Ok();  // shows the focus on Next
    PressKey(LV_KEY_NEXT);
    Check(lv_group_get_focused(G()) == P().language->field && Ringed(P().language->field), "DOWN from Next wraps to the Language field");
    Ok();
    Check(widgets::SelectSheetOpen(), "OK on it opens its list");
    SaveFrame("sheet_card1");
    PressKey(LV_KEY_NEXT);
    PressKey(LV_KEY_NEXT);  // Cancel, under the two languages
    Ok();
    Check(!widgets::SelectSheetOpen() && language::Shown() == language::Language::kEnglish && lv_group_get_focused(G()) == P().language->field && Ringed(P().language->field), "Cancel picks nothing: the focus and its ring stay on the field");
    Ok();
    Ok();  // the language already shown, picked again
    Check(!widgets::SelectSheetOpen() && language::Shown() == language::Language::kEnglish && lv_group_get_focused(G()) == P().carousel.next && Ringed(P().carousel.next) && !Ringed(P().language->field), "the language already shown, picked by keys, puts the ringed focus on Next");
    DownToLanguage();
    Ok();
    PressKey(LV_KEY_NEXT);
    Ok();
    const wl::Parts zh = P();
    Check(language::Shown() == language::Language::kChinese && router::Depth() == 2 && Shown() == 0, "picking 中文 shows card 1 in Chinese");
    Check(TextOf(TitleOf()) == "欢迎使用 FolloUp" && TextOf(zh.language->value) == "中文" && Label(zh.carousel.skip) != "Skip", "its title, the field and Skip read Chinese (" + TextOf(TitleOf()) + ")");
    Check(lv_group_get_focused(G()) == zh.carousel.next && Ringed(zh.carousel.next) && !Ringed(zh.language->field), "the ringed focus is on Next of the card built again, so OK goes on");
    const Box field = Coords(zh.language->field);
    Check(field.x1 == 44 && field.W() == 392 && field.y1 == 303 && field.y2 == 366, "the field stands where it did (" + N(field.y1) + ")");
    SaveFrame("zh_card1");
}

// On the Chinese card TestLanguageByKeys leaves: Cancel, and a swipe from the ringed field.
void TestLanguageInChinese()
{
    DownToLanguage();
    Ok();
    SaveFrame("zh_sheet_card1");
    PressKey(LV_KEY_NEXT);  // Cancel, under 中文, the row chosen
    Ok();
    Check(!widgets::SelectSheetOpen() && language::Shown() == language::Language::kChinese && lv_group_get_focused(G()) == P().language->field && Ringed(P().language->field), "Cancel in Chinese leaves the focus on the field too");
    const Box c = Coords(CardBox());
    const int y = (c.y1 + c.y2) / 2 + 100;
    Finger(400, y, true);
    for (int x = 392; x >= 296; x -= 8) {
        Finger(x, y, true);
    }
    Finger(296, y, false);
    Settle();
    Check(Shown() == 1 && !Visible(lv_obj_get_parent(P().language->frame)) && lv_group_get_focused(G()) == P().carousel.next, "a swipe to card 2 hides the field, its focus handed to Next");
    router::PopToRoot();
    Settle();
    OpenCard(0);
    SaveFrame("zh_rest_card1");
    router::PopToRoot();
    Settle();
}

// From English, a choice NVS refuses.
void TestLanguageRefused()
{
    DrawEnglish();
    OpenCard(0);
    host_language::refuse = true;
    const int bad = s_error;
    Tap(Coords(P().language->field));
    Tap(Coords(lv_group_get_obj_by_index(G(), 1)));
    Check(language::Chosen() == language::Language::kEnglish && TextOf(P().language->value) == "English" && widgets::ToastShowing() && s_error == bad + 1, "a refused choice keeps English and tells so, with the error sound");
    Check(Coords(widgets::ToastNow().box).y2 < Coords(P().carousel.next).y1, "the toast stands over Back and Next");
    Check(lv_group_get_focused(G()) == P().language->field, "and the focus stays on the field");
    SaveFrame("refused_card1");
    host_language::refuse = false;
    widgets::ClearToast();
    Settle();
}

// By touch a saved pick moves the focus to Next with no ring, though the keys had shown one. It leaves Home in English.
void TestLanguageByTouch()
{
    OpenCard(0);
    Ok();  // shows the focus on Next
    Tap(Coords(P().language->field));
    Tap(Coords(lv_group_get_obj_by_index(G(), 1)));
    Check(language::Shown() == language::Language::kChinese && lv_group_get_focused(G()) == P().carousel.next && !Ringed(P().carousel.next) && !Ringed(P().language->field), "a pick by touch puts the focus on Next with no ring");
    Ok();
    Check(Shown() == 0 && Ringed(P().carousel.next), "the next press only shows the ring, on Next");
    ToHome();
    DrawEnglish();
    Settle();
}

// Card 1's Language field (APP_ARCHITECTURE §13): a language the Sticky saved puts the focus on Next, ringed only when
// keys picked it, whether it redraws Welcome and Home under it or is the one already shown; a list closed with no pick and
// a refused choice leave the focus on the field; a swipe takes a ringed field's ring to Next.
void TestLanguage()
{
    TestLanguageByKeys();
    TestLanguageInChinese();
    TestLanguageRefused();
    TestLanguageByTouch();
}

// Where card `card`'s parts stand that no language moves: the title's corner, the picture's room, the indicator row,
// Skip's end, Back and Next.
std::string Places(int card)
{
    const wl::Parts p = P();
    const auto box = [](const Box &b) { return "(" + N(b.x1) + "," + N(b.y1) + " " + N(b.x2) + "," + N(b.y2) + ")"; };
    const Box title = Coords(TitleOf()), skip = Coords(p.carousel.skip), next = Coords(p.carousel.next);
    std::string out = "title " + N(title.x1) + "," + N(title.y1) + " picture " + box(Coords(Child(Holder(card), 0))) + " dots y " + N(Coords(Dots()).y1) +
                      " skip " + N(skip.x2) + "," + N(skip.y1) + " next " + N(next.x2) + "," + N(next.y1) + " " + N(next.H());
    if (card > 0) {
        const Box back = Coords(p.carousel.back);
        out += " back " + N(back.x1) + "," + N(back.y1) + " " + N(back.H());
    }
    return out;
}

// The six cards in Chinese (APP_ARCHITECTURE §13): every word whole and no line broken at punctuation, the words and the
// labels clear of the picture's ink, and the picture, the dots, Skip, Back and Next where they stand in English. Card 1
// at rest is TestLanguageInChinese's zh_rest_card1.
void TestChineseCards()
{
    std::vector<std::string> english;
    for (int card = 0; card < kCards; ++card) {
        OpenCard(card);
        english.push_back(Places(card));
    }
    ToHome();
    (void)language::Choose(language::Language::kChinese);
    language::Show(language::Language::kChinese);
    (void)router::Rebuild();
    for (int card = 0; card < kCards; ++card) {
        OpenCard(card);
        const std::string who = "card " + N(card + 1) + " in Chinese: ";
        const std::string faults = glass_words::Faults();
        Check(faults.empty(), who + "every word is whole" + faults);
        const std::string places = Places(card);
        Check(places == english[static_cast<size_t>(card)], who + "the picture and the controls stand as in English (" + places + " against " + english[static_cast<size_t>(card)] + ")");
        lv_obj_t *holder = Holder(card);
        const Box h = Coords(holder), words = Coords(WordsOf()), room = {44, 80, 435, 619 + kArtDrop[card]};
        const std::vector<uint8_t> art = InkOf(Part::kPicture, room);
        const int top = FirstInkRow(art, room);
        Check(top - (words.y2 + 1) >= dt::kSpacingPairLg, who + "the picture's first ink is at least `pair-lg` 24 under the words (" + N(top - (words.y2 + 1)) + ")");
        if (lv_obj_get_child_count(holder) > 1) {
            for (uint32_t i = 1; i < lv_obj_get_child_count(holder); ++i) {
                const Box b = Coords(Child(holder, i));
                Check(b.x1 >= h.x1 && b.x2 <= h.x2 && b.y1 >= h.y1 && b.y2 <= h.y2 && b.y1 > words.y2,
                      who + "label " + N(static_cast<int>(i)) + " stands inside the card's room, under the words (" + N(b.x1) + "," + N(b.y1) + " to " + N(b.x2) + "," + N(b.y2) + ")");
            }
            const std::vector<uint8_t> labels = InkOf(Part::kLabels, room);
            const int clear = Clearance(labels, art, room, 12);
            Check(clear >= 8, who + "no label's ink is within 8 px of the picture's (" + N(clear) + ")");
        }
        if (card > 0) {
            SaveFrame("zh_card" + N(card + 1));
        }
    }
    ToHome();
    (void)language::Choose(language::Language::kEnglish);
    language::Show(language::Language::kEnglish);
    (void)router::Rebuild();
}

// The first run: Welcome over Home while NVS keeps no flag; Skip, and Done on card 6, keep it in NVS and return to Home; a screen built when the flag is set tells nothing.
void TestFirstRun()
{
    ToHome();
    BootFirstRun();
    Check(!world::onboarded_stored, "a first run: NVS keeps no first-run flag");
    wl::OpenAtFirstRun();
    Settle();
    Check(router::Depth() == 2 && lv_screen_active() == wl::Root() && Shown() == 0, "the first-run step pushes Welcome over Home, on card 1, while the flag is unset");
    Click(P().carousel.skip);
    Check(router::Depth() == 1 && HomeIsUp() && wl::Root() == nullptr, "Skip leaves Welcome: Home itself is on top again");
    Check(Seen() && world::onboarded_value == 1, "and the first-run flag is kept in NVS as 1");
    SaveFrame("leave_first_run_home");
    wl::OpenAtFirstRun();
    Settle();
    Check(router::Depth() == 1 && HomeIsUp(), "with the flag set the first-run step shows nothing");
    // Done on card 6 leaves the same way.
    OpenCard(5);
    Check(!Seen() && Label(P().carousel.next) == "Done", "card 6 at the first run, Done on the right, the flag not kept");
    Click(P().carousel.next);
    Check(router::Depth() == 1 && HomeIsUp() && Seen() && wl::Root() == nullptr, "Done leaves to Home and keeps the flag");
    // Walking through all six cards and leaving by Done sets it too.
    OpenCard(0);
    for (int i = 0; i < kCards - 1; ++i) {
        Click(P().carousel.next);
    }
    Click(P().carousel.next);
    Check(router::Depth() == 1 && HomeIsUp() && Seen(), "the six cards and Done: Home itself, flag set");
}

// Settings' Setup guide opens Welcome over Settings; Skip and Done return to Settings and leave the flag as it was.
void TestFromSettings()
{
    ToHome();
    BootFirstRun();  // the flag unset, to show that leaving from Settings does not set it
    router::PushRoute("settings");
    Settle();
    Check(router::Depth() == 2 && lv_screen_active() == folloup::settings::Root(), "Settings is up");
    Click(folloup::settings::PartsNow().setup_guide);
    Check(router::Depth() == 3 && lv_screen_active() == wl::Root(), "Setup guide opens Welcome over Settings");
    Check(Shown() == 0 && !world::onboarded_stored, "on card 1, opened from Settings, the flag as it was");
    SaveFrame("from_settings_card1");
    Click(P().carousel.next);
    Click(P().carousel.skip);
    Check(router::Depth() == 2 && lv_screen_active() == folloup::settings::Root() && wl::Root() == nullptr, "Skip returns to Settings");
    Check(!world::onboarded_stored, "and leaves the first-run flag alone");
    SaveFrame("leave_settings_back");
    Click(folloup::settings::PartsNow().setup_guide);
    Check(router::Depth() == 3 && Shown() == 0, "Setup guide again opens on card 1");
    for (int i = 0; i < kCards; ++i) {
        Click(P().carousel.next);
    }
    Check(router::Depth() == 2 && lv_screen_active() == folloup::settings::Root() && !world::onboarded_stored, "Done returns to Settings, the flag untouched");
    // A later boot, the flag kept: Setup guide turned to card 6, Settings under Welcome.
    world::onboarded_stored = true;
    world::onboarded_value = 1;
    world::Boot();
    OpenFromSettings(5);
    Check(router::Depth() == 3 && Shown() == 5 && Label(P().carousel.next) == "Done", "Setup guide turned to card 6, Settings under Welcome");
    Click(P().carousel.next);
    Check(router::Depth() == 2 && lv_screen_active() == folloup::settings::Root() && Seen(), "Done from card 6 returns to Settings, the flag still kept");
    router::PopToRoot();
    Settle();
}

// The toast's top reaches Skip's row (it covers Skip, the counter and the dots, DESIGN → Exceptions → The toast covers what is under it), so a focused Skip loses its ring while the focus stays, and
// the next press, DOWN, takes the outcome away, shows the ring again and does nothing more: Summary's and Vibe check's rule, `ShowNews`. A focused Back or Next stands clear and keeps its ring.
void CheckRingUnderToast(lv_obj_t *button, const std::string &who, lv_obj_t *toast_box)
{
    const Box toast = Coords(toast_box), skip = Coords(P().carousel.skip);
    Check(toast.y1 <= skip.y1, who + ": the toast's top is at or above Skip's row (" + N(toast.y1) + " against " + N(skip.y1) + ")");
    const bool covered = button == P().carousel.skip;
    Check(lv_group_get_focused(G()) == button && Ringed(button) == !covered,
          who + (covered ? ": the toast covers Skip, so its ring is off and the focus stays" : ": the toast stands clear, so the ring stays"));
    if (!covered) {
        return;
    }
    SaveFrame("skip_ring_off_toast");
    const int card = Shown();
    const size_t depth = router::Depth();
    PressKey(LV_KEY_NEXT);
    SaveFrame("skip_ring_back");
    Check(!widgets::ToastShowing() && lv_group_get_focused(G()) == button && Ringed(button), who + ": the next press takes the toast away and shows Skip's ring");
    Check(lv_screen_active() == wl::Root() && router::Depth() == depth && Shown() == card, who + ": that press turned and left nothing");
}

// One hold of OK while `button` holds the focus, as the board takes it: the key watcher takes a hold of a second before LVGL sees a press, so the button is never clicked, and hands Record's two
// handlers the start and the end. The host drives those handlers, not the watcher's timing (`input.cpp` is the glass's, FOLLOUP_UI_PORT §7). The hold records, the sheet opens over Welcome and
// Discard closes it; the card, the stack and the first-run flag stay as they were, so the hold neither turns nor leaves.
void HoldOn(lv_obj_t *button, const std::string &who, const std::string &frame)
{
    const int card = Shown();
    const size_t depth = router::Depth();
    const bool seen = Seen();
    Ring(button);
    const int starts = s_start;
    world::ok_hold_start();
    Check(folloup::Record().phase == folloup::RecordPhase::kIdle, who + ": the handler defers to LVGL's next pass");
    Settle();
    Check(folloup::Record().phase == folloup::RecordPhase::kRecording && s_start == starts + 1, who + ": a hold begins a recording, with the start cue");
    Check(lv_screen_active() == wl::Root() && router::Depth() == depth && Shown() == card && Seen() == seen, who + ": the hold turns nothing and leaves nothing");
    s_ms += 3000;
    // The session's own answer to a 3 s clip with speech: it waits for the tag.
    world::session.phase = session::Phase::kAwaitingTagSelection;
    world::session.has_clip = true;
    world::session.duration_ms = 3000;
    world::ok_hold_end();
    Settle();
    Check(folloup::Record().phase == folloup::RecordPhase::kChoosing && widgets::SelectSheetOpen() && s_stop >= 1, who + ": its release opens the save sheet over Welcome");
    Check(lv_screen_active() == wl::Root() && router::Depth() == depth, who + ": Welcome still stands under the sheet");
    if (!frame.empty()) {
        SaveFrame(frame + "_sheet");
    }
    Click(lv_group_get_obj_by_index(G(), 3));
    world::session = {};  // the session idle again once the clip is discarded, as its own SubmitTagSelection leaves it
    Check(!widgets::SelectSheetOpen() && lv_screen_active() == wl::Root() && router::Depth() == depth && Shown() == card && folloup::Record().phase == folloup::RecordPhase::kIdle,
          who + ": Discard closes the sheet and Welcome is on top, on the same card");
    Check(Seen() == seen, who + ": the first-run flag is as it was");
    const widgets::ToastParts toast = widgets::ToastNow();
    Check(toast.box != nullptr && TextOf(toast.words) == "Recording discarded", who + ": the news is told as the Toast");
    if (toast.box != nullptr) {
        Check(Coords(toast.box).y2 < Coords(P().carousel.next).y1, who + ": the toast stands above Back and Next, which it never covers (" + N(Coords(toast.box).y2) + " over " + N(Coords(P().carousel.next).y1) + ")");
        if (!frame.empty()) {
            SaveFrame(frame + "_toast");
        }
        CheckRingUnderToast(button, who, toast.box);
    }
    widgets::ClearToast();
}

// Holding OK records over Welcome and never leaves it, on Next, on Done at the first run (the flag stays unset), on Back and on Skip.
void TestHold()
{
    Check(world::ok_hold_start != nullptr && world::ok_hold_end != nullptr, "Record handed its two hold handlers to the key watcher at boot");
    if (world::ok_hold_start == nullptr || world::ok_hold_end == nullptr) {
        return;
    }
    OpenCard(2);
    Check(lv_screen_active() == wl::Root() && folloup::Record().phase == folloup::RecordPhase::kIdle, "Welcome is up, nothing recording");
    HoldOn(P().carousel.next, "Next on card 3", "hold");
    HoldOn(P().carousel.back, "Back on card 3", "");
    HoldOn(P().carousel.skip, "Skip on card 3", "");
    OpenCard(5);
    Check(Label(P().carousel.next) == "Done" && !Seen(), "Done on card 6 at the first run, the flag unset");
    HoldOn(P().carousel.next, "Done on card 6", "");
    Check(!Seen(), "a hold on Done never marks Welcome seen");
}

// The accessible names: the counter "Card n of 6", the three buttons, each illustration's description; never drawn.
void TestNames()
{
    char out[96];
    for (int card = 0; card < kCards; ++card) {
        OpenCard(card);
        const wl::Parts p = P();
        const std::string who = "card " + N(card + 1) + ": ";
        Check(std::string(wl::AccessibleName(p.carousel.counter, out, sizeof out)) == "Card " + N(card + 1) + " of 6", who + "the counter is named \"Card " + N(card + 1) + " of 6\" (" + out + ")");
        Check(std::string(wl::AccessibleName(p.carousel.skip, out, sizeof out)) == "Skip", who + "Skip is named Skip");
        Check(std::string(wl::AccessibleName(p.carousel.back, out, sizeof out)) == "Back", who + "Back is named Back");
        Check(std::string(wl::AccessibleName(p.carousel.next, out, sizeof out)) == (card == 5 ? "Done" : "Next"), who + "the right button is named " + (card == 5 ? "Done" : "Next"));
        Check(std::string(wl::AccessibleName(Holder(card), out, sizeof out)) == kExpected[card].alt, who + "the illustration's name is its description (" + out + ")");
        Check(std::string(wl::AccessibleName(P().root, out, sizeof out)).empty(), who + "any other object has none");
    }
    Check(std::string(wl::AccessibleName(nullptr, out, sizeof out)).empty(), "no object, no name");
}

// The stored flag, as the live model reads it at the boot's kBoardUp (the old's OnboardingViewed): none kept, or 0 kept, is a first run; 1 is not. Finishing at the first run keeps 1,
// and a first run after Setup guide was turned to card 6 still opens on card 1.
void TestFlag()
{
    ToHome();
    BootFirstRun();
    wl::OpenAtFirstRun();
    Settle();
    Check(router::Depth() == 2 && lv_screen_active() == wl::Root(), "no flag in NVS: the first-run step opens Welcome");
    ToHome();
    world::onboarded_stored = true;
    world::onboarded_value = 0;
    world::Boot();
    wl::OpenAtFirstRun();
    Settle();
    Check(router::Depth() == 2 && lv_screen_active() == wl::Root(), "a flag kept as 0: still a first run");
    Click(P().carousel.skip);
    Check(world::onboarded_stored && world::onboarded_value == 1, "Skip at the first run keeps 1");
    world::Boot();
    wl::OpenAtFirstRun();
    Settle();
    Check(router::Depth() == 1 && HomeIsUp(), "a flag kept as 1: the next boot opens no Welcome");
    OpenFromSettings(5);
    Click(P().carousel.next);
    ToHome();
    BootFirstRun();
    wl::OpenAtFirstRun();
    Settle();
    Check(router::Depth() == 2 && Shown() == 0, "a first run after Setup guide was turned to card 6 opens on card 1");
    ToHome();
}

// The first run draws Welcome instead of Home: Home's first entry pushed Welcome inside SetRoot, so nothing was drawn before the first refresh, and that refresh drew card 1, the frame the
// stack's Welcome draws on its own.
void TestBoot()
{
    Check(s_boot.depth == 2 && s_boot.on_top, "at the first run the root's first entry leaves Welcome on top of Home (" + N(s_boot.depth) + " deep)");
    Check(s_boot.flushes_before == 0, "nothing was drawn before the first refresh: Home was never on the glass (" + N(s_boot.flushes_before) + " flushes)");
    Check(s_boot.flushes_after > 0, "the first refresh drew");
    OpenCard(0);
    Render();
    Check(std::equal(s_boot.frame.begin(), s_boot.frame.end(), s_l8), "the first refresh's frame is Welcome's card 1, pixel for pixel");
    Check(!Ringed(P().carousel.next) && Shown() == 0, "opened on Next with no ring, on card 1");
    Click(P().carousel.skip);
    Check(Seen() && router::Depth() == 1 && HomeIsUp(), "Skip from the boot's Welcome keeps the flag and leaves for Home itself");
}

void RunChecks()
{
    TestBoot();
    TestLayout();
    TestLabels();
    TestLabelPlaces();
    TestWords();
    TestWalk();
    TestFocusFrames();
    TestTurns();
    TestLanguage();
    TestChineseCards();
    TestFirstRun();
    TestFromSettings();
    TestHold();
    TestNames();
    TestFlag();
}

// LVGL, the display and the two inputs, as the board's start makes them; false when LVGL or the router does not start.
bool StartHost()
{
    lv_init();
    constexpr size_t kPool = 60 * 1024, kPools = 128;
    alignas(16) static uint8_t heap[kPool * kPools];
    for (size_t i = 0; i < kPools; ++i) {
        if (lv_mem_add_pool(heap + i * kPool, kPool) == nullptr) {
            std::printf("welcome test: LVGL took no more memory\n");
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
    lv_indev_set_read_cb(s_keys, ReadKeys);
    lv_indev_set_mode(s_keys, LV_INDEV_MODE_EVENT);
    s_touch = lv_indev_create();
    lv_indev_set_type(s_touch, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(s_touch, ReadTouch);
    lv_indev_set_mode(s_touch, LV_INDEV_MODE_EVENT);
    s_bound = lv_group_create();
    lv_group_set_default(s_bound);
    lv_indev_set_group(s_keys, s_bound);
    if (ui::Start() != ESP_OK || router::Init() != ESP_OK) {
        std::printf("welcome test: ui or the router did not start\n");
        return false;
    }
    return true;
}

}  // namespace

int main()
{
    if (!StartHost()) {
        return 1;
    }
    app_hooks::OnHomeBuilt(folloup::home::Build);
    app_hooks::OnHomeEntered(folloup::home::Enter);
    app_hooks::OnHomeEntered(wl::OpenAtFirstEntry);
    rec::Install();
    // The world the first run boots in: NVS keeps no first-run flag; the clock at 10:42 AM on Sunday 29 Nov 2026, the gauge at 82 %, off USB; a card holding twelve notes and ideas and
    // five to-dos, two of them done, three recordings marked to follow up — the counts Home shows under Welcome.
    world::Reset();
    world::onboarded_stored = false;
    world::clock_valid = true;
    world::now = world::At(2026, 11, 29, 10, 42);
    world::percent = 82;
    for (int i = 0; i < 17; ++i) {
        char id[32];
        std::snprintf(id, sizeof id, "20261128-%02d0000-ab%02d", 6 + i / 2, i);
        const bool todo = i < 5;
        world::listing.push_back(world::Recording(id, todo ? RecordingTag::kTask : (i % 2 == 0 ? RecordingTag::kNote : RecordingTag::kIdea), world::At(2026, 11, 28, 6 + i / 2, 0), 4000,
                                                  "A thought", /*follow_up=*/i >= 5 && i < 8, /*completed=*/todo && i < 2));
    }
    world::Boot();  // the live model installed, kBoardUp (the flag read) and kReady (Record hands its hold handlers to the key watcher)
    app_hooks::Seal();
    // Wi-Fi joins and Gemini's key is good: the bar's glyph and star.
    world::wifi.connected = true;
    world::wifi.ssid = "Home";
    world::wifi.ip_address = "192.168.1.20";
    world::WifiEvent(wifi_service::State::kConnected, "192.168.1.20");
    world::gemini_ready = true;
    world::GeminiEvent();
    lv_timer_handler();  // the star lands on LVGL's next pass
    // Welcome's route and Settings', whose Setup guide opens it; Settings' footer tiles open nothing here. They are registered before the root, as the board's boot does.
    static const router::Route kRoutes[] = {{"welcome", router::NoParam<wl::Make>}, {"settings", router::NoParam<folloup::settings::Make>}};
    router::AddRoutes({kRoutes, 2});
    mkdir("build/host/welcome", 0755);
    s_geo = std::fopen("build/host/welcome/geometry.jsonl", "w");
    // The first run, as the shell starts it: the flag unset, Home's first entry inside SetRoot, nothing drawn until the first refresh.
    const int flushes_at_root = s_flushes;
    if (router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)) != ESP_OK) {
        std::printf("welcome test: home did not build\n");
        return 1;
    }
    s_boot.depth = router::Depth();
    s_boot.on_top = lv_screen_active() == wl::Root() && wl::Root() != nullptr;
    s_boot.flushes_before = s_flushes - flushes_at_root;
    Render();
    s_boot.flushes_after = s_flushes;
    s_boot.frame.assign(s_l8, s_l8 + sizeof s_l8);
    SaveFrame("boot_first_run");
    Settle();

    RunChecks();
    if (s_geo != nullptr) {
        std::fclose(s_geo);
    }
    std::printf("welcome test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
