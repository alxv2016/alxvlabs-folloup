// Host test of the kit's Toast (components/widgets/src/toast.cpp) on LVGL's real objects, the real fonts, the real widgets and the real router, on the
// computer with no board: the toast over Home — a wait, a done, a one-line, a two-line and a three-line error — each drawn as the glass draws it, partial and
// full, to build/host/toast/*.pgm for the gate-2 sheet beside the approved mock, and what must hold of them: the box `md` in from the glass's sides, its foot
// `lg` above the lowest controls, 64 high on a line, 96 on two and 128 on three, never cut with dots, the 32 px mark centred on the words' first line, no stop of its own,
// a new one replacing the one showing, the same news again drawing nothing and sounding again, an outcome leaving on the next button or touch and a wait
// staying, a tap on the card pressing nothing under it (TestTapOnCard), a screen's change taking it, and a toast of a screen that is going replaced and not kept (FOLLOUP_UI_PORT §9).
// An outcome left alone leaves by itself after `motion.toast-dwell`, as a press takes it down, and a wait does not
// (TestDwell); never while OK's key is down, whose press comes at its release (TestDwellOkHeld), the first toast of all included
// (TestFirstToastUnderOk); held, an outcome is unseen until it goes, a wait never is, and released, its 5 s run from
// the frame that shows it. A sound asked to wait comes late and once (TestSoundWait), and not at all once the toast has
// gone or another has been told (TestSoundWait, TestSoundWaitDropped).
// Home is the live model's, drawn from the world's card, clock, gauge, Wi-Fi and Gemini (FOLLOUP_UI_PORT §6, step 3b).
// host-sources: @tests/host/stand_ins/live.sources
// Build and run: bash tests/host/run.sh toast_lvgl

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>

#include "app_hooks.h"
#include "design_tokens.h"
#include "key_rules.h"
#include "../../components/app_shell/screen_home.h"
#include "../../components/folloup/footer.h"
#include "../../components/folloup/home.h"
#include "../../components/folloup/model.h"
#include "../../components/widgets/include/widgets/toast.h"
#include "line_box.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "stand_ins/world.h"
#include "ui.h"
#include "widgets/widgets.h"

// The marks the toast no longer draws, to prove it draws none of them (the toast's own are internal to the widgets component).
extern "C" {
extern const lv_image_dsc_t widgets_mark_glyph_close;
extern const lv_image_dsc_t widgets_mark_glyph_check;
extern const lv_image_dsc_t widgets_mark_glyph_transcript;
}

namespace dt = design_tokens;
using recording_archive_service::RecordingTag;

// --- The stand-ins for lvgl_display's side ----------------------------------------------------------------------------------------

namespace {
lv_indev_t *s_keys = nullptr;
lv_group_t *s_bound = nullptr;
uint32_t s_ms = 0;
void (*s_key_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
void (*s_touch_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
lv_indev_t *s_touch = nullptr;  // the panel, as LVGL reads it: for the taps that must reach a control, or not
lv_point_t s_point = {0, 0};
bool s_finger = false;
int s_success = 0, s_error = 0, s_complete = 0;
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

int s_frames = 0;  // frames drawn: the last flush of each, as the panel would take one refresh
void Flush(lv_display_t *display, const lv_area_t *, uint8_t *)
{
    s_frames += lv_display_flush_is_last(display) ? 1 : 0;
    lv_display_flush_ready(display);
}
uint32_t Ticks() { return s_ms; }

// `ms` of LVGL's clock, its timers run every 20 ms.
void Wait(uint32_t ms)
{
    for (uint32_t i = 0; i < ms; i += 20) {
        s_ms += 20;
        lv_timer_handler();
    }
}

void Settle()
{
    for (int i = 0; i < 8; ++i) {
        s_ms += 20;
        lv_timer_handler();
    }
    lv_obj_update_layout(lv_screen_active());
}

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

FILE *s_geo = nullptr;

void SaveFrame(const std::string &name)
{
    lv_obj_invalidate(lv_screen_active());
    lv_obj_invalidate(lv_layer_top());
    lv_refr_now(nullptr);
    SavePgm("build/host/toast/" + name + "_partial.pgm", true);
    SavePgm("build/host/toast/" + name + "_full.pgm", false);
    if (s_geo != nullptr) {
        std::string json = "{\"name\":\"" + name + "\"";
        const widgets::ToastParts t = widgets::ToastNow();
        const auto box = [&](const char *key, lv_obj_t *o) {
            if (o != nullptr) {
                const Box b = Coords(o);
                json += std::string(",\"") + key + "\":[" + N(b.x1) + "," + N(b.y1) + "," + N(b.x2) + "," + N(b.y2) + "]";
            }
        };
        box("toast", t.box);
        box("toast_mark", t.mark);
        box("toast_words", t.words);
        box("footer", folloup::home::Footer());
        json += "}\n";
        std::fputs(json.c_str(), s_geo);
        std::fflush(s_geo);
    }
}

void KeyDown()
{
    lv_indev_data_t down{}, up{};
    down.state = LV_INDEV_STATE_PRESSED;
    up.state = LV_INDEV_STATE_RELEASED;
    s_key_hook(s_keys, &down);
    s_key_hook(s_keys, &up);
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

// The panel's read, through the router's hook as the shell feeds it.
void ReadTouch(lv_indev_t *indev, lv_indev_data_t *data)
{
    data->point = s_point;
    data->state = s_finger ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    if (s_touch_hook != nullptr) {
        s_touch_hook(indev, data);
    }
}

// A finger down and up at (x, y) on a real pointer device, so LVGL looks for what is under it and presses it, as on the board.
void Tap(int32_t x, int32_t y)
{
    s_point = {x, y};
    for (const bool down : {true, false}) {
        s_finger = down;
        s_ms += 10;
        lv_indev_read(s_touch);
        lv_timer_handler();
    }
    Settle();
}

// The world Home is drawn from: Sunday 29 November 2026 at 10:42 AM, the gauge at 82 % off USB, and a card holding
// five to-dos (two done) and twelve notes and ideas, three of them marked to follow up — five to-dos, two done, three
// follow-ups and twelve notes on Home. Wi-Fi joined and Gemini's key accepted are told once Home is up.
void SetHomeWorld()
{
    world::Reset();
    world::clock_valid = true;
    world::now = world::At(2026, 11, 29, 10, 42);
    world::percent = 82;
    world::usb = false;
    const auto at = [](int day, int hour) { return world::At(2026, 11, day, hour, 0); };
    world::listing = {
        world::Recording("20261129-090000-t001", RecordingTag::kTask, at(29, 9), 4000, "Send the budget", true),
        world::Recording("20261129-080000-t002", RecordingTag::kTask, at(29, 8), 4000, "Call the bank", false, true),
        world::Recording("20261128-180000-t003", RecordingTag::kTask, at(28, 18), 4000, "Ask Sam", false, true),
        world::Recording("20261128-170000-t004", RecordingTag::kTask, at(28, 17), 4000, "Renew the permit"),
        world::Recording("20261127-160000-t005", RecordingTag::kTask, at(27, 16), 4000, "Pick up the cleaning"),
        world::Recording("20261129-070000-n001", RecordingTag::kIdea, at(29, 7), 4000, "A shared list", true),
        world::Recording("20261128-160000-n002", RecordingTag::kNote, at(28, 16), 4000, "Water the plants", true),
    };
    for (int i = 3; i <= 12; ++i) {
        const std::string id = "20261126-1" + std::to_string(i / 10) + std::to_string(i % 10) + "000-n0" +
                               std::to_string(i / 10) + std::to_string(i % 10);
        world::listing.push_back(world::Recording(id.c_str(), i % 2 == 0 ? RecordingTag::kNote : RecordingTag::kIdea,
                                                  at(26, i), 4000, "A note"));
    }
    world::gemini_ready = true;
}

// Wi-Fi joins and Gemini's key is accepted, as the services tell them once the screens are up: the bar's glyph and star.
void JoinNetwork()
{
    world::wifi.connected = true;
    world::wifi.ssid = "Home";
    world::wifi.saved_ssid = "Home";
    world::wifi.has_saved_credentials = true;
    world::WifiEvent(wifi_service::State::kConnected, "192.168.1.20");
    world::GeminiEvent();
    Settle();
}

// Home, built afresh; the toast's foot is the tiles' top, as a screen with a footer gives it.
int HomeFoot()
{
    router::PopToRoot();
    Settle();
    return Coords(widgets::NavFooterTile(folloup::home::Footer(), 0)).y1;
}

void Show(widgets::ToastKind kind, const char *words, int foot)
{
    widgets::ShowToast(lv_screen_active(), kind, words, foot);
    Settle();
}

// --- The checks ----------------------------------------------------------------------------------------------------------------------

void TestBox()
{
    const int foot = HomeFoot();
    lv_group_t *g = lvgl_display::Group();
    const uint32_t stops = lv_group_get_obj_count(g);
    Show(widgets::ToastKind::kWait, "Transcribing\xE2\x80\xA6", foot);
    Check(widgets::ToastShowing(), "a toast is up");
    const widgets::ToastParts t = widgets::ToastNow();
    const Box box = Coords(t.box);
    Check(box.x1 == 16 && box.W() == 448, "the box is 448 wide, `md` in from the glass's sides (" + N(box.x1) + ", " + N(box.W()) + ")");
    Check(box.H() == 64, "one line is 64 high (" + N(box.H()) + ")");
    Check(box.y2 + 1 == foot - 24, "its foot is `lg` 24 above the lowest controls (" + N(box.y2 + 1) + " against " + N(foot) + ")");
    Check(lv_obj_get_parent(t.box) == lv_screen_active(), "the box is a child of the screen, so the screen takes it when it goes");
    Check(lv_obj_has_flag(t.box, LV_OBJ_FLAG_FLOATING), "it floats: out of the screen's flow");
    Check(lv_obj_has_flag(t.box, LV_OBJ_FLAG_CLICKABLE) && lv_obj_get_group(t.box) == nullptr && lv_group_get_obj_count(g) == stops,
          "the box is no stop, the group as it was; a finger finds it, so that the tap is the card's (TestTapOnCard)");
    const Box words = Coords(t.words);
    Check(words.x1 == box.x1 + 4 + 12 + 32 + 12 && words.W() == 372, "the words stand after the padding, the 32 px mark and `step-gap` 12, 372 wide (" + N(words.x1 - box.x1) + ", " + N(words.W()) + ")");
    const Box mark = Coords(t.mark);
    Check(mark.x1 >= box.x1 + 12 && mark.x2 <= box.x1 + 12 + 32 + 4, "the mark stands in its 32 px slot");
    // The mark's middle is the middle of the words' first line's capitals.
    const lv_area_t cap = ui::TextInk(ui::Font(ui::Type::kCaption), "H");
    const int spare = ui::LineBox(ui::Type::kCaption) - lv_font_get_line_height(ui::Font(ui::Type::kCaption));
    const double cap_mid = words.y1 + (spare + 1) / 2 + (cap.y1 + cap.y2 + 1) / 2.0;
    const double mark_mid = (mark.y1 + mark.y2 + 1) / 2.0;
    Check(std::abs(cap_mid - mark_mid) <= 1.0, "the mark is centred on the first line's capitals (" + std::to_string(mark_mid) + " against " + std::to_string(cap_mid) + ")");
    SaveFrame("home_wait");
    // Two lines: 96, its foot where it was, its top higher.
    Show(widgets::ToastKind::kError, "Saved, no transcript. Open it to try again.", foot);
    const Box two = Coords(widgets::ToastNow().box);
    Check(widgets::ToastLinesFor("Saved, no transcript. Open it to try again.") == 2, "that sentence takes two lines");
    Check(two.H() == 96 && two.y2 + 1 == foot - 24, "two lines are 96 high on the same foot (" + N(two.H()) + ")");
    SaveFrame("home_error2");
    // Three lines: the box grows to 128 on the same foot, and nothing is cut with dots (the person, 2026-12-06).
    const char *limit = "Couldn\xE2\x80\x99t summarize: Gemini\xE2\x80\x99s at its limit. Try later.";
    Show(widgets::ToastKind::kError, limit, foot);
    Check(widgets::ToastLinesFor(limit) == 3, "Gemini's limit sentence is three lines at 26 px");
    const Box three = Coords(widgets::ToastNow().box);
    Check(three.H() == 128 && three.y2 + 1 == foot - 24, "three lines are 128 high on the same foot, 2 x 16 + 3 x 32 (" + N(three.H()) + ")");
    Check(lv_label_get_long_mode(widgets::ToastNow().words) == LV_LABEL_LONG_MODE_WRAP, "the words wrap and are never ended by dots");
    Check(Coords(widgets::ToastNow().words).H() == 96, "the label holds all three lines (" + N(Coords(widgets::ToastNow().words).H()) + ")");
    SaveFrame("home_error3");
    widgets::ClearToast();
    Settle();
    Check(!widgets::ToastShowing() && widgets::ToastNow().box == nullptr, "ClearToast takes it away");
}

// The three marks (DESIGN → Exceptions → The toast's marks): a wait and an info draw the info mark, a done the task mark, an error the warning,
// three different images, and no mark is the cross (Close) or the check (Save).
void TestMarks()
{
    const int foot = HomeFoot();
    Show(widgets::ToastKind::kError, "Saved, no transcript. Open it to try again.", foot);
    // Each mark is centred in the 32 px slot by its ink, whatever the art's size: its spare is split each side, and the ink stands that spare and
    // `step-gap` 12 from the words.
    const Box box = Coords(widgets::ToastNow().box);
    const Box warn = Coords(widgets::ToastNow().mark), warn_words = Coords(widgets::ToastNow().words);
    const int slot_spare = 32 - warn.W();
    Check(warn.W() <= 32 && warn.x1 == box.x1 + 4 + 12 + slot_spare / 2 && warn_words.x1 - (warn.x2 + 1) == (32 - slot_spare / 2 - warn.W()) + 12,
          "the error mark stands centred in its slot and 12 px past the slot from the words (" + N(warn.W()) + " by " + N(warn.H()) + ", "
              + N(warn_words.x1 - (warn.x2 + 1)) + " from the words)");
    const void *warning_src = lv_image_get_src(widgets::ToastNow().mark);
    Show(widgets::ToastKind::kWait, "Transcribing\xE2\x80\xA6", foot);
    const void *wait_src = lv_image_get_src(widgets::ToastNow().mark);
    Show(widgets::ToastKind::kInfo, "Recording discarded", foot);
    const void *info_src = lv_image_get_src(widgets::ToastNow().mark);
    Show(widgets::ToastKind::kDone, "Transcript saved", foot);
    const void *done_src = lv_image_get_src(widgets::ToastNow().mark);
    Check(wait_src == info_src && info_src != done_src && done_src != warning_src && info_src != warning_src,
          "a wait and an info draw the one info mark, a done the task mark and an error the warning");
    Check(warning_src != &widgets_mark_glyph_close && done_src != &widgets_mark_glyph_check && wait_src != &widgets_mark_glyph_transcript,
          "no toast kind draws the cross, the check or the transcribe glyph any more");
    widgets::ClearToast();
    Settle();
}

void TestLife()
{
    const int foot = HomeFoot();
    s_success = s_error = 0;
    Show(widgets::ToastKind::kWait, "Transcribing\xE2\x80\xA6", foot);
    KeyDown();
    TouchDown();
    Settle();
    Check(widgets::ToastShowing() && widgets::ToastWaiting(), "a button or a touch leaves a wait, and ToastWaiting says a wait stands");
    Show(widgets::ToastKind::kDone, "Transcript saved", foot);
    Check(s_success == 1 && s_error == 0, "a done sounds success once");
    Check(widgets::ToastShowing() && !widgets::ToastWaiting(), "an outcome standing is no wait");
    lv_obj_t *box = widgets::ToastNow().box;
    SaveFrame("home_done");
    Show(widgets::ToastKind::kDone, "Transcript saved", foot);
    Check(widgets::ToastNow().box == box && s_success == 2, "the same news again draws nothing and sounds again");
    // An info (a network forgotten, a recording discarded) sounds success as a done does, and leaves on a press like any outcome.
    Show(widgets::ToastKind::kInfo, "Recording discarded", foot);
    Check(s_success == 3 && s_error == 0, "an info sounds success once");
    Check(widgets::ToastShowing() && !widgets::ToastWaiting(), "an info standing is no wait");
    SaveFrame("home_info");
    KeyDown();
    Settle();
    Check(!widgets::ToastShowing(), "a button takes an info away");
    KeyDown();
    Settle();
    Check(!widgets::ToastShowing() && widgets::ToastNow().box == nullptr && !widgets::ToastWaiting(), "a button takes a done away, and no wait stands");
    Show(widgets::ToastKind::kError, "Couldn\xE2\x80\x99t record. Try again.", foot);
    Check(s_error == 1, "an error sounds error once");
    TouchDown();
    Settle();
    Check(!widgets::ToastShowing(), "a touch takes an error away");
    // The outcome replaces the wait in its place.
    Show(widgets::ToastKind::kWait, "Transcribing\xE2\x80\xA6", foot);
    const Box wait = Coords(widgets::ToastNow().box);
    Show(widgets::ToastKind::kDone, "Transcript saved", foot);
    const Box done = Coords(widgets::ToastNow().box);
    Check(wait.x1 == done.x1 && wait.y1 == done.y1 && wait.x2 == done.x2 && wait.y2 == done.y2, "the outcome stands in the wait's place");
    // A done whose sound the caller names, a Mark complete's, sounds that one in place of success.
    s_success = s_error = s_complete = 0;
    widgets::ShowToast(lv_screen_active(), widgets::ToastKind::kDone, "Marked complete", foot, nullptr, nullptr, 0, widgets::ToastSound::kComplete);
    Settle();
    Check(s_complete == 1 && s_success == 0 && s_error == 0, "a named sound plays once, and the kind's does not");
    // A screen's change takes it with it: Summary's tests push and pop the screens (summary_lvgl_test.cpp).
    widgets::ClearToast();
    Settle();
}

int s_gone_calls = 0;
void OnGone() { ++s_gone_calls; }

// SetToastGone's contract: called once when a press, a finger or the focus leaving the raiser takes an outcome away; never when a toast replaces it, ClearToast
// takes it, the screen is deleted, or the toast is a wait that a press leaves standing.
void TestGoneTold(int foot)
{
    // A button takes an outcome away: told once.
    s_gone_calls = 0;
    Show(widgets::ToastKind::kDone, "Transcript saved", foot);
    Check(s_gone_calls == 0, "raising an outcome does not tell the screen");
    KeyDown();
    Settle();
    Check(!widgets::ToastShowing() && s_gone_calls == 1, "a button taking an outcome away tells the screen once (" + N(s_gone_calls) + ")");
    KeyDown();
    Settle();
    Check(s_gone_calls == 1, "a button with no toast up tells it nothing more (" + N(s_gone_calls) + ")");

    // A finger landing takes an outcome away: told once.
    s_gone_calls = 0;
    Show(widgets::ToastKind::kError, "Couldn\xE2\x80\x99t record. Try again.", foot);
    TouchDown();
    Settle();
    Check(!widgets::ToastShowing() && s_gone_calls == 1, "a finger landing taking an outcome away tells the screen once (" + N(s_gone_calls) + ")");

    // The focus leaving the control that raised it takes the outcome away: told once.
    s_gone_calls = 0;
    lv_group_t *g = lvgl_display::Group();
    lv_obj_t *raiser = widgets::NavFooterTile(folloup::home::Footer(), 0);
    lv_obj_t *other = widgets::NavFooterTile(folloup::home::Footer(), 1);
    lv_group_focus_obj(raiser);
    Check(lv_group_get_focused(g) == raiser, "the raiser holds the focus");
    widgets::ShowToast(lv_screen_active(), widgets::ToastKind::kError, "Nothing to summarize.", foot, raiser);
    Settle();
    Check(widgets::ToastShowing() && s_gone_calls == 0, "a toast raised by a control stands, and the screen is not told");
    lv_group_focus_obj(other);
    Settle();
    Check(!widgets::ToastShowing() && s_gone_calls == 1, "the focus leaving the raiser takes the outcome away and tells the screen once (" + N(s_gone_calls) + ")");

    // A finger on the control that raised it leaves it standing, wherever the keys' focus is; a finger on another control takes it away.
    s_gone_calls = 0;
    widgets::ShowToast(lv_screen_active(), widgets::ToastKind::kError, "Nothing to summarize.", foot, raiser);
    Settle();
    const Box on = Coords(raiser), off = Coords(other);
    lv_obj_t *box = widgets::ToastNow().box;
    TouchDown((on.x1 + on.x2) / 2, (on.y1 + on.y2) / 2);
    Settle();
    Check(lv_group_get_focused(g) == other && widgets::ToastShowing() && widgets::ToastNow().box == box && s_gone_calls == 0,
          "a finger on the raiser leaves the toast standing, the focus elsewhere");
    TouchDown((off.x1 + off.x2) / 2, (off.y1 + off.y2) / 2);
    Settle();
    Check(!widgets::ToastShowing() && s_gone_calls == 1, "a finger on another control takes it away (" + N(s_gone_calls) + ")");
    // With a tap target round the raiser, a finger anywhere on the target counts, and one on a control outside it does not.
    s_gone_calls = 0;
    widgets::ShowToast(lv_screen_active(), widgets::ToastKind::kError, "Nothing to summarize.", foot, raiser, lv_obj_get_parent(raiser));
    Settle();
    TouchDown((off.x1 + off.x2) / 2, (off.y1 + off.y2) / 2);  // another tile, inside the same footer
    Settle();
    Check(widgets::ToastShowing() && s_gone_calls == 0, "a finger inside the tap target leaves it standing");
    TouchDown();
    Settle();
    Check(!widgets::ToastShowing() && s_gone_calls == 1, "a finger outside it takes it away");
}

void TestGoneNotTold(int foot)
{
    // Not told: a new toast replaces the outcome, ClearToast takes it, the screen is deleted.
    s_gone_calls = 0;
    Show(widgets::ToastKind::kDone, "Transcript saved", foot);
    Show(widgets::ToastKind::kError, "Couldn\xE2\x80\x99t record. Try again.", foot);
    Show(widgets::ToastKind::kWait, "Transcribing\xE2\x80\xA6", foot);
    Check(widgets::ToastShowing() && s_gone_calls == 0, "a new toast replacing the outcome does not tell the screen (" + N(s_gone_calls) + ")");
    Show(widgets::ToastKind::kDone, "Transcript saved", foot);
    widgets::ClearToast();
    Settle();
    Check(!widgets::ToastShowing() && s_gone_calls == 0, "ClearToast does not tell the screen (" + N(s_gone_calls) + ")");
    lv_obj_t *other_screen = lv_obj_create(nullptr);
    widgets::ShowToast(other_screen, widgets::ToastKind::kDone, "Transcript saved", foot);
    Check(widgets::ToastNow().box != nullptr && lv_obj_get_parent(widgets::ToastNow().box) == other_screen, "a toast stands on a screen of its own");
    lv_obj_delete(other_screen);
    Settle();
    Check(!widgets::ToastShowing() && widgets::ToastNow().box == nullptr && s_gone_calls == 0, "the screen deleted takes its toast and does not tell the screen (" + N(s_gone_calls) + ")");

    // Not told: a wait stays through a button and a finger.
    s_gone_calls = 0;
    Show(widgets::ToastKind::kWait, "Transcribing\xE2\x80\xA6", foot);
    KeyDown();
    TouchDown();
    Settle();
    Check(widgets::ToastShowing() && s_gone_calls == 0, "a wait left standing by a button and a finger does not tell the screen (" + N(s_gone_calls) + ")");
    widgets::ClearToast();
    Settle();
}

bool Ringed(lv_obj_t *o) { return lv_obj_has_state(o, LV_STATE_FOCUS_KEY); }

// A button of the test's own, floating on Home with its top at `y`, a stop of the screen's group.
lv_obj_t *StopAt(int32_t y)
{
    lv_obj_t *button = widgets::MakeButton(lv_screen_active(), "Stop", widgets::ButtonVariant::kAction, 200);
    lv_obj_add_flag(button, LV_OBJ_FLAG_FLOATING);
    lv_obj_set_pos(button, 24, y);
    lv_group_add_obj(lvgl_display::Group(), button);
    Settle();
    return button;
}

// A focused control the toast stands over is not focused while it stands: its ring comes off as the toast comes and is back on the same control when
// the toast goes, and a button's press that takes an outcome down does nothing else. A control the toast does not reach keeps its ring.
void TestCovered()
{
    const int foot = HomeFoot();
    lv_group_t *g = lvgl_display::Group();
    const char *one = "Transcript saved";
    const char *three = "Couldn\xE2\x80\x99t summarize: Gemini\xE2\x80\x99s at its limit. Try later.";
    // `low` is under a one-line card, `high` only under a three-line one, `clear` under none.
    lv_obj_t *low = StopAt(foot - 24 - 64);
    lv_obj_t *high = StopAt(foot - 24 - 64 - 16 - 64);  // its ring ends over a one-line card
    lv_obj_t *clear = StopAt(100);
    lv_group_focus_obj(low);
    KeyDown();  // the keys are the input acting, and the ring is on the focused control
    Check(Ringed(low), "the focused control is ringed");
    Show(widgets::ToastKind::kError, one, foot);
    Check(!Ringed(low) && lv_group_get_focused(g) == low, "a card over the focused control takes its ring off and keeps its place");
    widgets::ClearToast();
    Settle();
    Check(Ringed(low) && lv_group_get_focused(g) == low, "the card gone with no press, the same control has its ring back");
    Show(widgets::ToastKind::kError, one, foot);
    s_gone_calls = 0;
    widgets::SetToastGone(OnGone);
    KeyDown();
    Settle();
    widgets::SetToastGone(nullptr);
    Check(!widgets::ToastShowing() && Ringed(low) && s_gone_calls == 1, "a button takes the card down and rings the control again");
    // A wait: the press rings over it, as before; the same wait told again takes the ring off; its outcome keeps it off; gone, the ring is back.
    Show(widgets::ToastKind::kWait, "Transcribing\xE2\x80\xA6", foot);
    Check(!Ringed(low), "a wait over the focused control takes its ring off");
    KeyDown();
    Settle();
    Check(widgets::ToastShowing() && Ringed(low), "a wait stays through a press, which rings the control over it");
    Show(widgets::ToastKind::kWait, "Transcribing\xE2\x80\xA6", foot);
    Check(!Ringed(low), "the same wait told again takes the ring off again");
    Show(widgets::ToastKind::kDone, one, foot);
    Check(!Ringed(low), "the outcome in the wait's place keeps it off");
    widgets::ClearToast();
    Settle();
    Check(Ringed(low), "and gives it back as it goes");
    // A card that no longer reaches the control gives its ring back in its place.
    lv_group_focus_obj(high);
    lv_obj_add_state(high, LV_STATE_FOCUS_KEY);
    Show(widgets::ToastKind::kError, three, foot);
    Check(!Ringed(high), "a three-line card reaches the higher control");
    Show(widgets::ToastKind::kDone, one, foot);
    Check(Ringed(high), "a one-line card in its place does not, and the ring is back");
    widgets::ClearToast();
    Settle();
    // Not reached: the ring stays.
    lv_group_focus_obj(clear);
    lv_obj_add_state(clear, LV_STATE_FOCUS_KEY);
    Show(widgets::ToastKind::kError, three, foot);
    Check(Ringed(clear), "a control no card reaches keeps its ring");
    widgets::ClearToast();
    Settle();
    // After a finger no ring comes back.
    lv_group_focus_obj(low);
    lv_obj_add_state(low, LV_STATE_FOCUS_KEY);
    Show(widgets::ToastKind::kError, one, foot);
    TouchDown();
    Settle();
    Check(!widgets::ToastShowing() && !Ringed(low), "a finger takes the card down, and no ring shows after a touch");
    // The raiser under its own card: it has no ring, and a button takes the card down and rings it. A finger is TestTapOnCard's.
    KeyDown();
    widgets::ShowToast(lv_screen_active(), widgets::ToastKind::kError, "Nothing to summarize.", foot, low);
    Settle();
    Check(!Ringed(low), "the raiser under its own card has no ring");
    KeyDown();
    Settle();
    Check(!widgets::ToastShowing() && Ringed(low) && lv_group_get_focused(g) == low, "a button on the covered raiser takes the card down and rings it");
    // The focus moved off the covered raiser by the screen: the card goes, and the control that lost the focus gets no ring.
    widgets::ShowToast(lv_screen_active(), widgets::ToastKind::kError, "Nothing to summarize.", foot, low);
    Settle();
    router::Focus(clear);
    Settle();
    Check(!widgets::ToastShowing() && !Ringed(low) && Ringed(clear), "the focus moving off the covered raiser takes the card down, and the ring is the new control's alone");
    lv_obj_delete(low);
    lv_obj_delete(high);
    lv_obj_delete(clear);
    Settle();
}

int s_clicks = 0;
void OnClick(lv_event_t *) { ++s_clicks; }

// A tap at the middle of `obj`.
void TapOn(lv_obj_t *obj)
{
    const Box b = Coords(obj);
    Tap((b.x1 + b.x2) / 2, (b.y1 + b.y2) / 2);
}

// A finger on the card is the card's: an outcome goes and nothing under it is pressed; a wait stays, and still nothing under it is pressed.
void TestTapOnCard()
{
    const int foot = HomeFoot();
    lv_obj_t *under = StopAt(foot - 24 - 64);  // whole under a one-line card
    lv_obj_add_event_cb(under, OnClick, LV_EVENT_CLICKED, nullptr);
    widgets::SetToastGone(OnGone);
    s_clicks = 0;
    TapOn(under);
    Check(s_clicks == 1, "with no card a tap presses the control");
    for (const widgets::ToastKind kind : {widgets::ToastKind::kDone, widgets::ToastKind::kError, widgets::ToastKind::kInfo}) {
        Show(kind, "Transcript saved", foot);
        s_clicks = s_gone_calls = 0;
        TapOn(under);
        Check(!widgets::ToastShowing() && s_clicks == 0 && s_gone_calls == 1 && !Ringed(under),
              "a tap on an outcome takes it away and presses nothing under it (" + N(s_clicks) + " clicks, told " + N(s_gone_calls) + ")");
        TapOn(under);
        Check(s_clicks == 1, "the next tap presses the control (" + N(s_clicks) + ")");
    }
    Show(widgets::ToastKind::kWait, "Transcribing\xE2\x80\xA6", foot);
    const int draws = widgets::ToastDraws();
    s_clicks = s_gone_calls = 0;
    TapOn(under);
    TapOn(under);
    Check(widgets::ToastShowing() && widgets::ToastDraws() == draws && s_clicks == 0 && s_gone_calls == 0,
          "a wait stays through a tap on it, which presses nothing under it (" + N(s_clicks) + " clicks)");
    widgets::ClearToast();
    Settle();
    // The raiser, half under its own card: what shows of it keeps the card and presses the raiser; where the card is, the tap is the card's.
    lv_obj_t *raiser = StopAt(foot - 24 - 64 - 32);
    lv_obj_add_event_cb(raiser, OnClick, LV_EVENT_CLICKED, nullptr);
    widgets::ShowToast(lv_screen_active(), widgets::ToastKind::kError, "Nothing to summarize.", foot, raiser);
    Settle();
    const Box on = Coords(raiser), card = Coords(widgets::ToastNow().box);
    Check(on.y1 < card.y1 && on.y2 > card.y1, "the card covers the raiser's lower half");
    s_clicks = s_gone_calls = 0;
    Tap((on.x1 + on.x2) / 2, (on.y1 + card.y1) / 2);
    Check(widgets::ToastShowing() && s_clicks == 1 && s_gone_calls == 0, "a finger on what shows of the raiser leaves the card standing");
    Tap((on.x1 + on.x2) / 2, (card.y1 + on.y2) / 2);
    Check(!widgets::ToastShowing() && s_clicks == 1 && s_gone_calls == 1, "a finger on the card over the raiser takes it away and presses nothing (" + N(s_clicks) + ")");
    widgets::SetToastGone(nullptr);
    lv_obj_delete(under);
    lv_obj_delete(raiser);
    Settle();
}

constexpr uint32_t kDwell = dt::kMotionToastDwellDelayMs;

// A toast told with no pass of LVGL's clock, so the next Wait counts from its showing.
void Tell(widgets::ToastKind kind, const char *words, int foot, lv_obj_t *raiser = nullptr)
{
    widgets::ShowToast(lv_screen_active(), kind, words, foot, raiser);
}

constexpr const char *kDwellNews = "Transcript saved";

// Each outcome kind leaves by itself at 5 s: one frame, the screen told once, nothing built or sounded.
void TestDwellOutcomes(int foot)
{
    using Kind = widgets::ToastKind;
    for (const Kind kind : {Kind::kDone, Kind::kError, Kind::kInfo}) {
        s_gone_calls = 0;
        Tell(kind, kDwellNews, foot);
        const std::string what = "outcome " + N(static_cast<int>(kind)) + ": ";
        Wait(kDwell - 20);
        Check(widgets::ToastShowing() && widgets::ToastTimed() && s_gone_calls == 0,
              what + "it stands just short of 5 s");
        s_success = s_error = 0;
        const int draws = widgets::ToastDraws(), frames = s_frames;
        Wait(20);
        Check(!widgets::ToastShowing() && widgets::ToastNow().box == nullptr && !widgets::ToastTimed(),
              what + "it leaves at 5 s");
        Wait(2000);
        Check(s_gone_calls == 1 && widgets::ToastDraws() == draws && s_success == 0 && s_error == 0,
              what + "the screen is told once, nothing is built or sounded (" + N(s_gone_calls) + ")");
        Check(s_frames == frames + 1, what + "its leaving is one frame (" + N(s_frames - frames) + ")");
    }
}

// A wait has no dwell; the outcome in its place gets a whole one; a new toast starts it again, and a wait stops it.
void TestDwellWaits(int foot)
{
    s_gone_calls = 0;
    Tell(widgets::ToastKind::kWait, "Transcribing\xE2\x80\xA6", foot);
    Check(!widgets::ToastTimed(), "a wait runs no dwell");
    Wait(12 * kDwell);
    Check(widgets::ToastShowing() && widgets::ToastWaiting() && s_gone_calls == 0, "a wait stands through a minute");

    // The outcome that replaces the wait gets its own whole dwell.
    Tell(widgets::ToastKind::kDone, kDwellNews, foot);
    Wait(kDwell - 20);
    Check(widgets::ToastShowing(), "the outcome in the wait's place stands its own 5 s");
    Wait(20);
    Check(!widgets::ToastShowing(), "and leaves at 5 s");

    // A new toast starts the dwell again; a wait in an outcome's place stops it.
    Tell(widgets::ToastKind::kDone, kDwellNews, foot);
    Wait(3000);
    Tell(widgets::ToastKind::kError, "Couldn\xE2\x80\x99t record. Try again.", foot);
    Wait(kDwell - 20);
    Check(widgets::ToastShowing(), "a new toast has its own 5 s, not what the last had left");
    Tell(widgets::ToastKind::kWait, "Transcribing\xE2\x80\xA6", foot);
    Wait(2 * kDwell);
    Check(widgets::ToastShowing() && widgets::ToastWaiting(),
          "the wait that took an outcome's place keeps no timer of it");
}

// The same news again sounds again and stands its 5 s again, with no frame.
void TestDwellSameNews(int foot)
{
    Tell(widgets::ToastKind::kDone, kDwellNews, foot);
    Wait(3000);
    const int drawn = widgets::ToastDraws();
    Tell(widgets::ToastKind::kDone, kDwellNews, foot);
    Wait(kDwell - 20);
    Check(widgets::ToastShowing() && widgets::ToastDraws() == drawn,
          "the same news again stands 5 s from then, not built again");
    Wait(20);
    Check(!widgets::ToastShowing(), "then leaves");
}

// A press before 5 s takes it as ever, once: no second frame and no second word to the screen when the 5 s would have
// ended.
void TestDwellPress(int foot)
{
    for (const bool keys : {true, false}) {
        const std::string what = keys ? "a button: " : "a finger: ";
        s_gone_calls = 0;
        Tell(widgets::ToastKind::kDone, kDwellNews, foot);
        Wait(1000);
        keys ? KeyDown() : TouchDown();
        Settle();
        Check(!widgets::ToastShowing() && !widgets::ToastTimed() && s_gone_calls == 1,
              what + "it takes the outcome at 1 s, and no dwell is left");
        const int frames = s_frames;
        Wait(2 * kDwell);
        Check(s_gone_calls == 1 && s_frames == frames,
              what + "nothing more at 5 s (" + N(s_frames - frames) + " frames)");
        // The next outcome is not cut short by the one a press took.
        Tell(widgets::ToastKind::kDone, kDwellNews, foot);
        Wait(kDwell - 20);
        Check(widgets::ToastShowing(), what + "the next outcome has its whole 5 s");
        widgets::ClearToast();
        Settle();
        Check(!widgets::ToastTimed(), what + "ClearToast leaves no dwell");
    }
}

// A press on the control that raised it keeps the toast, and its 5 s start again: by OK, and by a finger.
void TestDwellRaiser(int foot)
{
    lv_obj_t *raiser = widgets::NavFooterTile(folloup::home::Footer(), 0);
    lv_group_focus_obj(raiser);
    for (const bool keys : {true, false}) {
        const std::string what = keys ? "OK on the raiser: " : "a finger on the raiser: ";
        const Box on = Coords(raiser);
        KeyDown();  // the keys' ring is on the raiser
        Tell(widgets::ToastKind::kError, "Nothing to summarize.", foot, raiser);
        Wait(4000);
        keys ? KeyDown() : TouchDown((on.x1 + on.x2) / 2, (on.y1 + on.y2) / 2);
        Wait(kDwell - 20);
        Check(widgets::ToastShowing(), what + "it stands 5 s from the press");
        Wait(20);
        Check(!widgets::ToastShowing(), what + "then leaves");
    }
}

// The ring the toast took comes back on the same control as its 5 s end; after a finger none does.
void TestDwellRing(int foot)
{
    lv_group_t *g = lvgl_display::Group();
    lv_obj_t *low = StopAt(foot - 24 - 64);
    lv_group_focus_obj(low);
    KeyDown();
    Check(Ringed(low), "the focused control is ringed");
    s_gone_calls = 0;
    Tell(widgets::ToastKind::kError, kDwellNews, foot);
    Check(!Ringed(low), "the card over it takes its ring");
    Wait(kDwell);
    Check(!widgets::ToastShowing() && Ringed(low) && lv_group_get_focused(g) == low && s_gone_calls == 1,
          "5 s later the ring is back on it, with no press");
    TouchDown();
    Tell(widgets::ToastKind::kError, kDwellNews, foot);
    Wait(kDwell);
    Check(!widgets::ToastShowing() && !Ringed(low), "after a finger no ring comes back");
    lv_obj_delete(low);
}

// The screen deleted takes its toast's dwell with it; held, the glass not live, no dwell runs, and released, a whole one.
void TestDwellScreenAndHold(int foot)
{
    lv_obj_t *other_screen = lv_obj_create(nullptr);
    widgets::ShowToast(other_screen, widgets::ToastKind::kDone, kDwellNews, foot);
    Check(widgets::ToastTimed(), "a toast on a screen of its own is timed");
    s_gone_calls = 0;
    lv_obj_delete(other_screen);
    Check(!widgets::ToastTimed(), "the screen deleted leaves no dwell");
    Wait(2 * kDwell);
    Check(s_gone_calls == 0, "and nothing is told");

    // Held, the glass not live: an outcome that lands is unseen, and goes unseen no more when a press takes it down, or when its screen is deleted with it;
    // a wait on the held glass is never unseen, so a waking press acts (FOLLOUP_UI_PORT §19).
    widgets::HoldToastDwell(true);
    Tell(widgets::ToastKind::kDone, kDwellNews, foot);
    Check(widgets::ToastUnseen(), "held, an outcome that lands is unseen");
    KeyDown();
    Check(!widgets::ToastShowing() && !widgets::ToastUnseen(), "a press takes it down: unseen no more");
    lv_obj_t *held_screen = lv_obj_create(nullptr);
    widgets::ShowToast(held_screen, widgets::ToastKind::kError, kDwellNews, foot);
    Check(widgets::ToastUnseen(), "held, an outcome on a screen of its own is unseen");
    lv_obj_delete(held_screen);
    Check(!widgets::ToastUnseen(), "its screen deleted with it: unseen no more");
    Tell(widgets::ToastKind::kWait, "Transcribing\xE2\x80\xA6", foot);
    Check(widgets::ToastShowing() && !widgets::ToastUnseen(), "held, a wait is never unseen");

    // Held, the glass not live: no dwell runs; released, a whole one from the frame that shows it — the wake's full refresh, which takes its time.
    Tell(widgets::ToastKind::kDone, kDwellNews, foot);
    Wait(2 * kDwell);
    Check(widgets::ToastShowing() && !widgets::ToastTimed(), "held, no dwell runs");
    widgets::HoldToastDwell(false);
    Check(widgets::ToastTimed(), "released, it is timed: it waits for the frame that shows it");
    s_ms += 1600;  // the wake's full refresh on a V1.0, LVGL's task in the panel's call all the while
    lv_refr_now(nullptr);
    Wait(kDwell - 20);
    Check(widgets::ToastShowing() && widgets::ToastTimed(), "released, it has its whole 5 s from the frame that shows it");
    Wait(20);
    Check(!widgets::ToastShowing(), "then leaves");

    // Only the wake's frame starts the 5 s: its listener goes with it, so a frame drawn later in the dwell — a clock tick, a card read — starts none again.
    widgets::HoldToastDwell(true);
    Tell(widgets::ToastKind::kDone, kDwellNews, foot);
    widgets::HoldToastDwell(false);
    lv_refr_now(nullptr);
    Wait(2000);
    const int frames = s_frames;
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(nullptr);
    Check(s_frames == frames + 1, "a frame is drawn 2 s into the dwell");
    Wait(kDwell - 2000 - 20);
    Check(widgets::ToastShowing(), "the later frame changes nothing: it stands to its 5 s");
    Wait(20);
    Check(!widgets::ToastShowing(), "and leaves 5 s after the wake's frame, not 5 s after the later one");
}

// OK as the keypad's read takes it (lvgl_display::SetOkKeyHook, wired to the router as the shell wires it): the key-down told at once; at the release the
// key-up, then — unless the OK was a hold, which presses nothing — the press LVGL is given, through the router's hook. True when that press reached LVGL:
// the hook left it pressed, rather than taking it for the ring.
void OkKeyDown() { router::OkKeyChanged(true); }
bool OkKeyUp(bool hold = false)
{
    router::OkKeyChanged(false);
    if (hold) {
        return false;
    }
    lv_indev_data_t down{}, up{};
    down.state = LV_INDEV_STATE_PRESSED;
    up.state = LV_INDEV_STATE_RELEASED;
    s_key_hook(s_keys, &down);
    const bool pressed = down.state == LV_INDEV_STATE_PRESSED;
    s_key_hook(s_keys, &up);
    return pressed;
}

// OK down when the 5 s end: its press comes only at its release, so the outcome waits for it (DESIGN → Components → The kit → Toast). On the raiser the
// release keeps it and starts its 5 s again, drawn once; over a covered control the release takes it down and presses nothing; a hold, which presses
// nothing, starts the 5 s again at its release.
void TestDwellOkHeld(int foot)
{
    const uint32_t kAcross = 2000;  // OK down at 4 s and up at 6 s: across the 5 s
    lv_obj_t *raiser = widgets::NavFooterTile(folloup::home::Footer(), 0);
    lv_group_focus_obj(raiser);
    KeyDown();  // the keys' ring is on the raiser
    s_gone_calls = 0;
    Tell(widgets::ToastKind::kError, "Nothing to summarize.", foot, raiser);
    const int draws = widgets::ToastDraws();
    Wait(4000);
    OkKeyDown();
    Wait(kAcross);
    Check(widgets::ToastShowing() && s_gone_calls == 0, "OK down on the raiser across the 5 s: the toast stands under it");
    Check(widgets::ToastTimed(), "and counts as timed while OK is down, so auto-sleep waits for it: it has yet to leave by itself");
    OkKeyUp();
    Tell(widgets::ToastKind::kError, "Nothing to summarize.", foot, raiser);  // the raiser's job, at the release, says the same news again
    Check(widgets::ToastShowing() && widgets::ToastDraws() == draws && s_gone_calls == 0,
          "the release on the raiser keeps it, drawn once: no blink (" + N(widgets::ToastDraws() - draws) + " more draws)");
    Wait(kDwell - 20);
    Check(widgets::ToastShowing(), "it stands 5 s from the release");
    Wait(20);
    Check(!widgets::ToastShowing(), "then leaves");

    lv_group_t *g = lvgl_display::Group();
    lv_obj_t *low = StopAt(foot - 24 - 64);
    lv_group_focus_obj(low);
    KeyDown();
    Tell(widgets::ToastKind::kError, kDwellNews, foot);
    Wait(4000);
    OkKeyDown();
    Wait(kAcross);
    Check(widgets::ToastShowing() && !Ringed(low), "OK down over a covered control across the 5 s: the toast stands, the ring still off");
    const bool pressed = OkKeyUp();
    Settle();
    Check(!widgets::ToastShowing() && !pressed && Ringed(low) && lv_group_get_focused(g) == low,
          "the release takes the toast down, rings the control and presses nothing");
    lv_obj_delete(low);
    Settle();

    Tell(widgets::ToastKind::kDone, kDwellNews, foot);
    Wait(4000);
    OkKeyDown();
    Wait(static_cast<uint32_t>(lvgl_display::kOkHoldUs / 1000) + kAcross);
    Check(widgets::ToastShowing(), "OK held past the hold across the 5 s: the toast stands");
    OkKeyUp(true);
    Wait(kDwell - 20);
    Check(widgets::ToastShowing(), "the hold presses nothing, and the 5 s start again at its release");
    Wait(20);
    Check(!widgets::ToastShowing(), "then it leaves");

    // Held, the glass not live, OK's key down: the hold alone counts, so the outcome is not timed.
    widgets::HoldToastDwell(true);
    Tell(widgets::ToastKind::kDone, kDwellNews, foot);
    OkKeyDown();
    Check(widgets::ToastShowing() && !widgets::ToastTimed(), "held, an outcome under OK's key is not timed: no 5 s run until the wake");
    OkKeyUp(true);
    widgets::ClearToast();
    widgets::HoldToastDwell(false);
    Settle();
}

// The first toast of a fresh toast state lands while OK's key is already down — Mic off, OK held on Home, "Mic is off" told as the hold began: its 5 s
// wait for the key-up, though no toast before it heard the key go down (router::OkKeyIsDown). Run first, before any other toast.
void TestFirstToastUnderOk()
{
    const int foot = HomeFoot();
    OkKeyDown();
    Tell(widgets::ToastKind::kInfo, kDwellNews, foot);
    Wait(2 * kDwell);
    Check(widgets::ToastShowing() && widgets::ToastTimed(), "the first toast, told with OK already down, stands while the key is down");
    OkKeyUp(true);
    Wait(kDwell - 20);
    Check(widgets::ToastShowing(), "its 5 s start at the key-up");
    Wait(20);
    Check(!widgets::ToastShowing(), "then it leaves");
}

// `motion.toast-dwell` (DESIGN → Components → The kit → Toast): an outcome left alone leaves by itself 5 s after it
// shows, as a press takes it down — one frame, the screen told once, the ring back — and a wait never does.
void TestDwell()
{
    Check(kDwell == 5000, "the dwell is 5 s");
    const int foot = HomeFoot();
    widgets::SetToastGone(OnGone);
    TestDwellOutcomes(foot);
    TestDwellWaits(foot);
    TestDwellSameNews(foot);
    TestDwellPress(foot);
    TestDwellRaiser(foot);
    TestDwellRing(foot);
    TestDwellScreenAndHold(foot);
    TestDwellOkHeld(foot);
    widgets::SetToastGone(nullptr);
}

constexpr uint32_t kWaitMs = 240;  // a `sound_delay_ms` on Wait's 20 ms steps
constexpr const char *kWaitNews = "Recording discarded";

// Tells a toast over the screen on top, its sound `wait_ms` late, the sounds counted from the telling. `foot` is read
// once by the caller: HomeFoot pops and settles, whose passes would run a wait.
auto SoundTeller(int foot)
{
    return [foot](widgets::ToastKind kind, const char *words, uint32_t wait_ms) {
        s_success = s_error = 0;
        widgets::ShowToast(lv_screen_active(), kind, words, foot, nullptr, nullptr, wait_ms);
    };
}

// A sound asked to wait (`sound_delay_ms`, Record's behind `sound.recording-stop`): the toast is drawn at once, its
// sound comes that much later, once, and a newer toast or the same news again takes its place.
void TestSoundWait()
{
    using Kind = widgets::ToastKind;
    const auto tell = SoundTeller(HomeFoot());

    const int frames = s_frames;
    tell(Kind::kInfo, kWaitNews, kWaitMs);
    Wait(kWaitMs - 20);
    Check(widgets::ToastShowing() && s_frames == frames + 1 && s_success == 0 && s_error == 0,
          "a waiting sound's toast is drawn at once, silent");
    Wait(20);
    Check(s_success == 1 && s_error == 0, "its sound comes when the wait ends");
    Wait(2 * kWaitMs);
    Check(s_success == 1 && widgets::ToastShowing(), "once, and the toast stands on");

    widgets::ClearToast();
    tell(Kind::kInfo, kWaitNews, kWaitMs);
    Wait(100);
    tell(Kind::kError, "Couldn\xE2\x80\x99t record. Try again.", 0);
    Check(s_error == 1, "a newer toast's sound comes at once");
    Wait(2 * kWaitMs);
    Check(s_success == 0 && s_error == 1, "and the one waiting never sounds");

    tell(Kind::kInfo, kWaitNews, kWaitMs);
    Wait(100);
    tell(Kind::kError, "Couldn\xE2\x80\x99t record. Try again.", kWaitMs);
    Wait(kWaitMs - 20);
    Check(s_success == 0 && s_error == 0,
          "a newer toast's waiting sound takes the place, its wait counted from its own telling");
    Wait(2 * kWaitMs);
    Check(s_success == 0 && s_error == 1, "and sounds alone");

    tell(Kind::kInfo, kWaitNews, kWaitMs);
    Wait(100);
    tell(Kind::kWait, "Saving recording\xE2\x80\xA6", 0);
    Wait(2 * kWaitMs);
    Check(s_success == 0 && s_error == 0, "a wait, silent, drops the sound of the news it replaces");

    widgets::ClearToast();
    tell(Kind::kInfo, kWaitNews, kWaitMs);
    Wait(100);
    tell(Kind::kInfo, kWaitNews, 0);
    Check(s_success == 1, "the same news again with no wait sounds at once");
    Wait(2 * kWaitMs);
    Check(s_success == 1, "and not a second time");
}

// A waiting sound whose toast goes first — a button, a touch, ClearToast, its screen's deletion — never sounds: news
// already gone is not told late.
void TestSoundWaitDropped()
{
    using Kind = widgets::ToastKind;
    const int foot = HomeFoot();
    const auto tell = SoundTeller(foot);

    widgets::ClearToast();
    tell(Kind::kInfo, kWaitNews, kWaitMs);
    Wait(100);
    KeyDown();
    Wait(2 * kWaitMs);
    Check(!widgets::ToastShowing() && s_success == 0, "a button that takes the toast away drops its sound");

    tell(Kind::kInfo, kWaitNews, kWaitMs);
    Wait(100);
    TouchDown();
    Wait(2 * kWaitMs);
    Check(!widgets::ToastShowing() && s_success == 0, "a touch drops it too");

    tell(Kind::kInfo, kWaitNews, kWaitMs);
    Wait(100);
    widgets::ClearToast();
    Wait(2 * kWaitMs);
    Check(s_success == 0, "ClearToast drops it");

    lv_obj_t *gone = lv_obj_create(nullptr);
    s_success = 0;
    widgets::ShowToast(gone, Kind::kInfo, kWaitNews, foot, nullptr, nullptr, kWaitMs);
    Wait(100);
    lv_obj_delete(gone);
    Wait(2 * kWaitMs);
    Check(!widgets::ToastShowing() && s_success == 0, "its screen's deletion drops it");
}

void TestGone()
{
    const int foot = HomeFoot();
    widgets::SetToastGone(OnGone);
    TestGoneTold(foot);
    TestGoneNotTold(foot);
    widgets::SetToastGone(nullptr);
    Show(widgets::ToastKind::kDone, "Transcript saved", foot);
    s_gone_calls = 0;
    KeyDown();
    Settle();
    Check(!widgets::ToastShowing() && s_gone_calls == 0, "with the callback cleared a press takes the outcome away and nothing is called");
}

// LVGL with its memory, the glass, the keys bound to their group and the finger; false, said, if LVGL took no more
// memory.
bool StartLvgl()
{
    lv_init();
    constexpr size_t kPool = 60 * 1024, kPools = 128;
    alignas(16) static uint8_t heap[kPool * kPools];
    for (size_t i = 0; i < kPools; ++i) {
        if (lv_mem_add_pool(heap + i * kPool, kPool) == nullptr) {
            std::printf("toast test: LVGL took no more memory\n");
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
    s_touch = lv_indev_create();
    lv_indev_set_type(s_touch, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(s_touch, ReadTouch);
    lv_indev_set_mode(s_touch, LV_INDEV_MODE_EVENT);
    s_bound = lv_group_create();
    lv_group_set_default(s_bound);
    lv_indev_set_group(s_keys, s_bound);
    return true;
}

}  // namespace

int main()
{
    if (!StartLvgl()) {
        return 1;
    }
    if (ui::Start() != ESP_OK || router::Init() != ESP_OK) {
        std::printf("toast test: ui or the router did not start\n");
        return 1;
    }
    app_hooks::OnHomeBuilt(folloup::home::Build);
    app_hooks::OnHomeEntered(folloup::home::Enter);
    SetHomeWorld();
    world::Boot();
    app_hooks::Seal();
    if (router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)) != ESP_OK) {
        std::printf("toast test: home did not build\n");
        return 1;
    }
    Settle();
    JoinNetwork();
    {
        const folloup::HomeData &home = folloup::Home();
        const widgets::DeviceStatus &bar = folloup::Status();
        Check(home.todos == 5 && home.todos_done == 2 && home.followups == 3 && home.notes == 12 &&
                  home.banner == folloup::Banner::kNone && home.date_set,
              "Home under the toast is the card's: five to-dos, two done, three follow-ups, twelve notes");
        Check(bar.clock != nullptr && std::strcmp(bar.clock, "10:42 AM") == 0 && bar.battery_percent == 82 && !bar.charging &&
                  bar.wifi == widgets::WifiState::kConnected && bar.gemini_ready,
              "the bar is the world's: 10:42 AM, 82 %, joined, Gemini's star");
    }
    mkdir("build/host/toast", 0755);
    s_geo = std::fopen("build/host/toast/geometry.jsonl", "w");
    TestFirstToastUnderOk();  // first: no toast has been told yet
    TestBox();
    TestMarks();
    TestLife();
    TestGone();
    TestCovered();
    TestTapOnCard();
    TestDwell();
    TestSoundWait();
    TestSoundWaitDropped();
    if (s_geo != nullptr) {
        std::fclose(s_geo);
    }
    std::printf("toast test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
