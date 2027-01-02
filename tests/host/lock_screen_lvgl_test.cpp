// Host test of the lock screen (components/folloup/lock_screen.cpp) on LVGL's real objects, the real router, the real status row and Home, over the live model on the services' stand-ins, on
// the computer with no board (FOLLOUP_APP §19, The lock screen): OK pressed twice locks and unlocks, and the press that does it is the display's double-press hook; the glass shows the hour
// over the minute in 160 px figures, the weekday and the date at the places the approved mock draws them (its ink, by the pixel: the figures 147 to 331 across, 232 to 337 and 342 to 447
// down, the weekday 499 to 521 and the date 535 to 557), the status row's right group on white with no clock, and "--" over "--" while the clock is not set; the minute's tick redraws the
// figures and nothing else; UP, DOWN, a single OK and a touch do nothing, a hold of OK records nothing; unlocking returns to the screen the lock covered with its ring as it was; the
// double press means nothing under a dialog, a sheet, the keyboard or the Sticky; and news told while locked waits for the screen back.
// host-sources: @tests/host/stand_ins/live.sources
// Build and run: bash tests/host/run.sh lock_screen

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "app_hooks.h"
#include "design_tokens.h"
#include "../../components/app_shell/screen_home.h"
#include "../../components/folloup/home.h"
#include "../../components/folloup/lock_screen.h"
#include "../../components/folloup/model.h"
#include "../../components/folloup/news.h"
#include "../../components/folloup/power_off.h"
#include "../../components/folloup/record.h"
#include "language/language.h"
#include "language/strings.h"
#include "stand_ins/glass_words.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "stand_ins/world.h"
#include "ui.h"
#include "widgets/widgets.h"

namespace dt = design_tokens;
namespace ls = folloup::lock_screen;

// --- The stand-ins for lvgl_display's side ----------------------------------------------------------------------------------------
// What the lock asks of the display is counted here: the full refreshes, and the sounds it plays. The double press's hook is world.cpp's
// (world::ok_double_live, world::ok_double).

namespace {
lv_indev_t *s_keys = nullptr;
lv_group_t *s_bound = nullptr;
uint32_t s_ms = 0;
int s_full = 0;
std::vector<lvgl_display::Cue> s_cues;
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
void RequestFull() { ++s_full; }
void PlayCue(Cue cue) { s_cues.push_back(cue); }
}  // namespace lvgl_display

namespace {

constexpr int kW = 480, kH = 800;
uint8_t s_l8[kW * kH];
int s_failures = 0, s_checks = 0;
lv_area_t s_dirty = {0, 0, -1, -1};  // the union of what the last flushes drew; empty while nothing was
int s_flushes = 0;

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}

void Flush(lv_display_t *display, const lv_area_t *area, uint8_t *)
{
    ++s_flushes;
    if (s_dirty.x2 < s_dirty.x1) {
        s_dirty = *area;
    } else {
        s_dirty.x1 = LV_MIN(s_dirty.x1, area->x1);
        s_dirty.y1 = LV_MIN(s_dirty.y1, area->y1);
        s_dirty.x2 = LV_MAX(s_dirty.x2, area->x2);
        s_dirty.y2 = LV_MAX(s_dirty.y2, area->y2);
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

// LVGL's task for `ms` more milliseconds, a pass every 20 ms.
void Step(int ms)
{
    for (int t = 0; t < ms; t += 20) {
        s_ms += 20;
        lv_timer_handler();
    }
}

// The touch: a pointer the test presses and lifts at a point.
lv_indev_t *s_pointer = nullptr;
lv_point_t s_point = {0, 0};
bool s_pressed = false;

void Settle();
// A finger down and up at (x, y).
void Tap(int x, int y)
{
    s_point = {x, y};
    s_pressed = true;
    Settle();
    s_pressed = false;
    Settle();
}

std::string N(int v) { return std::to_string(v); }
std::string Cues()
{
    std::string out;
    for (lvgl_display::Cue c : s_cues) {
        out += c == lvgl_display::Cue::kLock ? "lock " : c == lvgl_display::Cue::kUnlock ? "unlock " : c == lvgl_display::Cue::kError ? "error " : "other ";
    }
    return out.empty() ? "none" : out.substr(0, out.size() - 1);
}

// --- The pad: a route with one button that counts its clicks, to stand under the lock --------------------------------------------------

int s_pad_clicks = 0;
lv_obj_t *s_pad_button = nullptr;

void BuildPad(lv_obj_t *root, lv_group_t *group, void *)
{
    ui::StyleScreen(root);
    s_pad_button = lv_button_create(root);
    lv_obj_set_size(s_pad_button, 300, 80);
    lv_obj_set_flag(s_pad_button, LV_OBJ_FLAG_IGNORE_LAYOUT, true);
    lv_obj_set_pos(s_pad_button, (kW - 300) / 2, (kH - 80) / 2);  // 240, 400 is its centre
    lv_obj_add_event_cb(s_pad_button, [](lv_event_t *) { ++s_pad_clicks; }, LV_EVENT_CLICKED, nullptr);
    lv_group_add_obj(group, s_pad_button);
}

std::unique_ptr<router::Screen> MakePad() { return router::MakeScreen(BuildPad); }

// --- The glass ---------------------------------------------------------------------------------------------------------------------------

void Draw()
{
    lv_obj_invalidate(lv_screen_active());
    lv_obj_invalidate(lv_layer_top());
    lv_refr_now(nullptr);
}

bool Dark(int x, int y) { return s_l8[y * kW + x] < 128; }

struct Ink {
    int x1 = 9999, y1 = 9999, x2 = -1, y2 = -1;
    bool any() const { return x2 >= 0; }
};

// The dark pixels in rows y1..y2.
Ink InkIn(int y1, int y2)
{
    Ink ink;
    for (int y = y1; y <= y2; ++y) {
        for (int x = 0; x < kW; ++x) {
            if (Dark(x, y)) {
                ink.x1 = LV_MIN(ink.x1, x);
                ink.x2 = LV_MAX(ink.x2, x);
                ink.y1 = LV_MIN(ink.y1, y);
                ink.y2 = LV_MAX(ink.y2, y);
            }
        }
    }
    return ink;
}

// The row bands of ink below the status row, top to bottom: each band's first and last row.
std::vector<std::pair<int, int>> Bands(int from, int to)
{
    std::vector<std::pair<int, int>> bands;
    int start = -1;
    for (int y = from; y <= to; ++y) {
        const bool row = InkIn(y, y).any();
        if (row && start < 0) start = y;
        if (!row && start >= 0) {
            bands.push_back({start, y - 1});
            start = -1;
        }
    }
    if (start >= 0) bands.push_back({start, to});
    return bands;
}

bool Shows(lv_obj_t *obj, const std::string &text)
{
    if (lv_obj_check_type(obj, &lv_label_class) && text == lv_label_get_text(obj) && !lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN)) {
        return true;
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(obj); ++i) {
        if (Shows(lv_obj_get_child(obj, static_cast<int32_t>(i)), text)) return true;
    }
    return false;
}

// What stands on the screen on top now.
bool ShowsNow(const std::string &text) { return Shows(lv_screen_active(), text); }

void Mark()
{
    s_dirty = {0, 0, -1, -1};
    s_flushes = 0;
}

// --- The world -----------------------------------------------------------------------------------------------------------------------------

// Monday 30 November 2026, as the mock's.
void SetTime(int hour, int minute, int month = 11, int day = 30)
{
    world::clock_valid = true;
    world::now = world::At(2026, month, day, hour, minute);
}

// The minute turns during a poll, as the status task sees it on the device: the tick that redraws the bars and the lock screen's figures.
void Tick(int hour, int minute, int month = 11, int day = 30)
{
    world::PollAsMinuteTurns(world::At(2026, month, day, hour, minute));
    Settle();
}

void Lock()
{
    world::ok_double();
    Settle();
}

lv_obj_t *s_home = nullptr;

// --- The checks ----------------------------------------------------------------------------------------------------------------------------

// The double press is the display's hook; nothing is built in the key read, and the lock stands on LVGL's next pass.
void TestLocks()
{
    Check(world::ok_double != nullptr && world::ok_double_live != nullptr, "kReady hands the display the double press's two functions");
    Check(world::ok_double_live(), "with nothing over the screen the double press is live");
    Check(!ls::Locked() && lv_screen_active() == s_home, "Home on top, unlocked");
    const int full = s_full;
    world::ok_double();
    Check(!ls::Locked(), "the double press builds nothing in the key read: it is deferred");
    Settle();
    Check(ls::Locked() && router::OverlayCount() == 1 && lv_screen_active() != s_home, "the next pass locks: the lock screen stands over Home");
    Check(s_full == full + 1, "locking asks one full refresh (" + N(s_full - full) + ")");
    Check(Cues() == "lock", "and plays the lock sound alone (" + Cues() + ")");
    Check(world::ok_double_live(), "locked, the double press is still live: it unlocks");
    Check(lv_group_get_obj_count(lvgl_display::Group()) == 0, "the lock screen has no stop: its group is empty");
}

// The words and where the ink stands: the approved mock's frame, row by row, in the body (the status row's scale is the build's own, see the report).
void TestFrame()
{
    Draw();
    Check(ShowsNow("10") && ShowsNow("42") && ShowsNow("Monday") && ShowsNow("Nov 30, 2026"), "the hour 10, the minute 42, Monday and Nov 30, 2026");
    const auto bands = Bands(60, kH - 1);
    Check(bands.size() == 4, "four lines of ink under the row: the hour, the minute, the weekday, the date (" + N(static_cast<int>(bands.size())) + ")");
    if (bands.size() != 4) {
        return;
    }
    const int expect[4][2] = {{232, 337}, {342, 447}, {499, 521}, {535, 557}};
    const int across[4][2] = {{147, 331}, {147, 331}, {186, 292}, {132, 346}};
    const char *names[4] = {"the hour", "the minute", "the weekday", "the date"};
    for (int i = 0; i < 4; ++i) {
        const Ink ink = InkIn(bands[i].first, bands[i].second);
        Check(ink.y1 == expect[i][0] && ink.y2 == expect[i][1], std::string(names[i]) + "'s ink is rows " + N(expect[i][0]) + " to " + N(expect[i][1]) + " as the mock's (" + N(ink.y1) + " to " + N(ink.y2) + ")");
        Check(ink.x1 == across[i][0] && ink.x2 == across[i][1], std::string(names[i]) + "'s ink is columns " + N(across[i][0]) + " to " + N(across[i][1]) + " as the mock's (" + N(ink.x1) + " to " + N(ink.x2) + ")");
    }
    // The block is centred on the glass by its boxes: the hour's box to the date's line box, 336 tall, from 232 to 567.
    Check(bands[0].first == (kH - 336) / 2, "the block is centred on the glass: its first row is " + N((kH - 336) / 2));
    Check(bands[1].first - bands[0].second - 1 == dt::kSpacingXs, "the figures stand `xs` apart, ink to ink here: " + N(bands[1].first - bands[0].second - 1));
    // The row: the right group alone, on white, no clock at its left.
    const Ink row = InkIn(0, 59);
    Check(row.any() && row.x1 > 240, "the status row has ink at the right and none at the left, where the clock stood (" + N(row.x1) + ")");
    Check(!Dark(2, 2) && !Dark(240, 22), "the row stands on white: no band");
}

// The minute's tick redraws the figures that changed and nothing else; with nothing changed it draws nothing.
void TestMinute()
{
    Settle();
    Mark();
    world::Poll();
    Settle();
    Check(s_flushes == 0, "a poll in the same minute draws nothing (" + N(s_flushes) + " flushes)");
    Tick(10, 43);
    Check(ShowsNow("10") && ShowsNow("43") && !ShowsNow("42"), "10:43: the minute changed to 43");
    // The minute's own box is rows 342 to 447; LVGL's label reaches 26 px past it either way — the room its line box carries above and below the 106 px figure box, measured as
    // rows 316 to 473 — and no more. Not the status row, not the weekday, not the date.
    Check(s_dirty.x2 >= s_dirty.x1 && s_dirty.y1 <= 342 && s_dirty.y2 >= 447 && s_dirty.y1 >= 342 - 26 && s_dirty.y2 <= 448 + 26,
          "only the minute's box was redrawn: rows " + N(s_dirty.y1) + " to " + N(s_dirty.y2));
    // The figures are glass-wide labels (ink at x 147 to 331), so the box's columns reach the glass's edges and no further.
    Check(s_dirty.x1 >= 0 && s_dirty.x2 <= kW - 1 && s_dirty.x1 <= 147 && s_dirty.x2 >= 331,
          "and its columns hold the ink, inside the glass: " + N(s_dirty.x1) + " to " + N(s_dirty.x2));
    Mark();
    Tick(10, 44);
    Mark();
    Tick(10, 59);
    Mark();
    Tick(11, 0);
    Check(ShowsNow("11") && ShowsNow("00"), "11:00: the hour and the minute changed");
    Check(s_dirty.y1 == 232 && s_dirty.y2 >= 447 && s_dirty.y2 <= 448 + 26, "both figures redrawn, the words under them not: rows " + N(s_dirty.y1) + " to " + N(s_dirty.y2));
    // 12-hour, two digits, and the date turns over at midnight.
    Tick(15, 5);
    Check(ShowsNow("03") && ShowsNow("05"), "15:05 reads 03 over 05, the twelve-hour clock");
    Tick(0, 0);
    Check(ShowsNow("12") && ShowsNow("00"), "midnight reads 12 over 00");
    Tick(0, 1, 12, 1);
    Check(ShowsNow("Tuesday") && ShowsNow("Dec 1, 2026"), "and the date turns: Tuesday, Dec 1, 2026");
    Tick(10, 42);
}

// The sleep mark joins the row beside the star; the row has no clock either way.
void TestRow()
{
    widgets::DeviceStatus status = folloup::Status();
    Draw();
    const Ink awake = InkIn(0, 59);
    status.asleep = true;
    widgets::SetStatusBars(status);
    Settle();
    Draw();
    const Ink asleep = InkIn(0, 59);
    Check(asleep.x1 < awake.x1, "asleep, the sleep mark stands in the row left of the star (" + N(asleep.x1) + " < " + N(awake.x1) + ")");
    Check(asleep.x1 > 240, "and the row still has no clock");
    status.asleep = false;
    widgets::SetStatusBars(status);
    Settle();
}

// Nothing a person presses reaches the screen under the lock.
void TestInert()
{
    s_pad_clicks = 0;
    s_cues.clear();
    for (uint32_t key : {static_cast<uint32_t>(LV_KEY_UP), static_cast<uint32_t>(LV_KEY_DOWN), static_cast<uint32_t>(LV_KEY_ENTER), static_cast<uint32_t>(LV_KEY_NEXT),
                         static_cast<uint32_t>(LV_KEY_PREV)}) {
        lv_group_send_data(lvgl_display::Group(), key);
    }
    Settle();
    Check(s_pad_clicks == 0 && lv_group_get_obj_count(lvgl_display::Group()) == 0, "UP, DOWN and OK sent to the lock's group reach nothing");
    // A touch where the covered screen has its button: the lock screen has no control there.
    Tap(240, 400);
    Check(s_pad_clicks == 0, "a touch lands on no control");
    Check(Cues() == "none", "and plays nothing of its own (" + Cues() + ")");
    Check(ls::Locked(), "and the lock stands");
}

// A hold of OK starts nothing while locked: Record refuses over any overlay, and the session knows the lock.
void TestHold()
{
    s_cues.clear();
    Check(world::ok_hold_start != nullptr, "Record's hold is registered");
    world::ok_hold_start();
    Settle();
    Check(folloup::Record().phase == folloup::RecordPhase::kIdle, "a hold of OK over the lock screen starts no recording");
    world::ok_hold_end();
    Settle();
    Check(folloup::Record().phase == folloup::RecordPhase::kIdle && Cues() == "none", "its release ends nothing and sounds nothing (" + Cues() + ")");
    Check(ls::Locked(), "and the lock stands");
}

// Unlocking returns to the screen it covered: the same screen, its ring where it was, drawn in full, with the unlock sound.
void TestUnlock()
{
    s_cues.clear();
    const int full = s_full;
    world::ok_double();
    Settle();
    Check(!ls::Locked() && router::OverlayCount() == 0, "the second double press unlocks");
    Check(lv_screen_active() == s_home, "and Home is back on the glass");
    Check(s_full == full + 1, "unlocking asks one full refresh (" + N(s_full - full) + ")");
    Check(Cues() == "unlock", "and plays the unlock sound alone (" + Cues() + ")");
}

// Covering a pushed screen: the unlock goes back to it, with the ring on the same control.
void TestCoversPushedScreen()
{
    Check(router::PushRoute("pad") == ESP_OK, "a pad screen pushed over Home");
    Settle();
    lv_obj_t *pad = lv_screen_active();
    lv_group_t *group = lvgl_display::Group();
    lv_group_focus_obj(s_pad_button);
    Check(lv_group_get_focused(group) == s_pad_button, "its button holds the focus");
    Lock();
    Check(ls::Locked() && lv_screen_active() != pad, "locked over the pad");
    lv_group_send_data(lvgl_display::Group(), LV_KEY_ENTER);
    Settle();
    Tap(240, 400);  // the pad's button stands under this point
    Check(s_pad_clicks == 0, "neither OK nor a touch on the button's place presses it under the lock");
    Lock();
    Check(!ls::Locked() && lv_screen_active() == pad && lvgl_display::Group() == group, "unlocked: the pad is on the glass, with its own group");
    Check(lv_group_get_focused(group) == s_pad_button, "and the focus is where it was");
    Check(router::Depth() == 2, "the stack is as it was: Home and the pad");
    Tap(240, 400);
    Check(s_pad_clicks == 1, "and the same touch, unlocked, does press the button (the control for the checks above)");
    router::Pop();
    Settle();
    Check(lv_screen_active() == s_home, "and Back goes to Home");
}

// The router replacing the glass (a dismissal) closes the lock without a sound and without the covered screen drawn twice.
void TestDismissed()
{
    Lock();
    Check(ls::Locked(), "locked");
    s_cues.clear();
    router::DismissOverlays();
    Settle();
    Check(!ls::Locked() && lv_screen_active() == s_home && Cues() == "none", "a dismissal unlocks, silently, onto the screen beneath (" + Cues() + ")");
}

// A dialog, a sheet, the keyboard or the Sticky over the screen takes OK as a press; the double press means nothing there.
void TestOverlays()
{
    folloup::power_off::Open();
    Settle();
    Check(widgets::DialogOpen(), "the power-off dialog is open over Home");
    Check(!world::ok_double_live(), "under a dialog the double press is not live: OK answers the dialog");
    const int count = static_cast<int>(router::OverlayCount());
    ls::Show();
    Settle();
    Check(!ls::Locked() && static_cast<int>(router::OverlayCount()) == count, "and a lock asked for there is refused");
    widgets::CloseDialog();
    Settle();
    Check(world::ok_double_live() && !widgets::DialogOpen(), "the dialog closed, the double press is live again");
    // The shutdown chord works while locked, over the lock screen, as the earlier firmware's did.
    Lock();
    Check(ls::Locked() && world::ok_double_live(), "locked");
    folloup::power_off::Open();
    Settle();
    Check(widgets::DialogOpen() && ls::Locked(), "the chord's dialog opens over the lock screen");
    Check(!world::ok_double_live(), "and under it the double press is not live");
    ls::Hide(true);
    Settle();
    Check(ls::Locked(), "a double press cannot unlock under the dialog");
    widgets::CloseDialog();
    Settle();
    Check(ls::Locked() && world::ok_double_live(), "the dialog answered, the lock screen stands and unlocks again");
    Lock();
    Check(!ls::Locked(), "unlocked");
}

// The clock not set: "--" over "--", with no weekday or date.
void TestNotSet()
{
    world::PollAsMinuteTurns(world::now, false);  // the clock is lost
    Settle();
    Lock();
    Draw();
    Check(ls::Locked() && ShowsNow("--") && !ShowsNow("Monday") && !ShowsNow("42"), "the clock not set: -- over --, no weekday, no date");
    const auto bands = Bands(60, kH - 1);
    Check(bands.size() == 2, "two lines of ink under the row (" + N(static_cast<int>(bands.size())) + ")");
    if (bands.size() == 2) {
        // The hyphens stand mid-box: the pair is still 106 + `xs` apart (the two boxes, 216 tall, are centred on the glass: 292 to 507).
        Check(bands[1].first - bands[0].first == 106 + dt::kSpacingXs, "the two lines stand a figure box and `xs` apart (" + N(bands[1].first - bands[0].first) + ")");
        const Ink dashes = InkIn(bands[0].first, bands[0].second);
        Check(dashes.x1 + dashes.x2 == kW - 1 || dashes.x1 + dashes.x2 == kW - 2, "each line is centred by its ink (" + N(dashes.x1) + " to " + N(dashes.x2) + ")");
    }
    // The clock gets set while it stands: the figures and the words come in on the next tick.
    Tick(10, 42);
    Check(ShowsNow("10") && ShowsNow("42") && ShowsNow("Monday"), "the clock set while locked: the figures and the date come in on the next tick");
    Lock();
    Check(!ls::Locked(), "unlocked");
}

// News told while locked is held; the screen back, the newest is told once.
void TestNews()
{
    Lock();
    Check(ls::Locked(), "locked");
    folloup::ShowNews(lv_screen_active(), widgets::ToastKind::kDone, "Transcript saved", folloup::kFooterToastLowest);
    Settle();
    Check(widgets::ToastNow().box == nullptr && !ShowsNow("Transcript saved"), "news told on the lock screen is not drawn there");
    folloup::ShowNews(lv_screen_active(), widgets::ToastKind::kError, "Saved, no transcript. Open it to try again.", folloup::kFooterToastLowest);
    s_cues.clear();
    world::ok_double();
    Step(40);
    Check(!ls::Locked() && Cues() == "unlock", "the unlock sound plays first, 40 ms in (" + Cues() + ")");
    Check(widgets::ToastNow().box == nullptr, "and the held news is not told over it: the buzzer keeps only the latest request");
    Step(60);  // 100 ms: the unlock sound's 105 ms are not yet out
    Check(widgets::ToastNow().box == nullptr && Cues() == "unlock", "still nothing told 100 ms in (" + Cues() + ")");
    Step(60);  // 160 ms
    Settle();
    Check(widgets::ToastNow().box != nullptr, "once the unlock sound has played, the news is told");
    Check(Cues() == "unlock error", "its cue follows the unlock's, never over it (" + Cues() + ")");
    Check(ShowsNow("Saved, no transcript. Open it to try again."), "the newest of what was held, told on the screen that was covered");
    widgets::ClearToast();
    Settle();

    // Locked again before the sound's end: nothing is told over the lock, and the news stays held for the next unlock.
    Lock();
    folloup::ShowNews(lv_screen_active(), widgets::ToastKind::kDone, "Transcript saved", folloup::kFooterToastLowest);
    world::ok_double();
    Step(20);
    world::ok_double();
    Settle();
    Check(ls::Locked() && widgets::ToastNow().box == nullptr, "locked again inside the unlock sound, nothing is told on the lock screen");
    Lock();
    Settle();
    Check(!ls::Locked() && ShowsNow("Transcript saved"), "and the held news is told after the next unlock");
    widgets::ClearToast();
    Settle();

    // The language changed while locked: news from the string table is held as what it says, and told in the new words.
    Lock();
    folloup::ShowNews(lv_screen_active(), widgets::ToastKind::kError, tr::kRecordSavedNoTranscript, folloup::kFooterToastLowest);
    language::Show(language::Language::kChinese);
    folloup::lock_screen::Apply();
    Draw();
    const std::string locked_faults = glass_words::Faults();
    Check(ls::Locked() && locked_faults.empty(), "the lock screen is whole in Chinese" + locked_faults);
    world::ok_double();
    Step(160);
    Settle();
    Check(!ls::Locked() && folloup::ToastSays(tr::kRecordSavedNoTranscript), "held news is told in the language shown when it is told");
    const std::string faults = glass_words::Faults();
    Check(faults.empty(), "and it is whole in Chinese" + faults);
    widgets::ClearToast();
    language::Show(language::Language::kEnglish);
    router::Rebuild();
    Settle();
}

// A recording that ends under the lock is not a hold: Record's end with no recording leaves the lock alone.
void TestLockedFlow()
{
    Lock();
    Check(ls::Locked(), "locked once more");
    Check(!folloup::lock_screen::DoublePressLive() == !world::ok_double_live(), "the hook asks the lock's own rule");
    Lock();
    Check(!ls::Locked(), "and unlocked: the toggle keeps in step through many double presses");
    for (int i = 0; i < 6; ++i) {
        Lock();
    }
    Check(!ls::Locked() && router::OverlayCount() == 0, "six double presses on, lock and unlock three times, end unlocked with nothing left over the screen");
}

}  // namespace

// LVGL, a 480 × 800 display, a keypad and a pointer that read nothing until a test drives them; false when it could not start.
bool StartLvgl()
{
    lv_init();
    constexpr size_t kPool = 60 * 1024, kPools = 128;
    alignas(16) static uint8_t heap[kPool * kPools];
    for (size_t i = 0; i < kPools; ++i) {
        if (lv_mem_add_pool(heap + i * kPool, kPool) == nullptr) {
            std::printf("lock screen test: LVGL took no more memory\n");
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
    s_pointer = lv_indev_create();
    lv_indev_set_type(s_pointer, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(s_pointer, [](lv_indev_t *, lv_indev_data_t *data) {
        data->point = s_point;
        data->state = s_pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    });
    s_bound = lv_group_create();
    lv_group_set_default(s_bound);
    lv_indev_set_group(s_keys, s_bound);
    if (ui::Start() != ESP_OK || router::Init() != ESP_OK) {
        std::printf("lock screen test: ui or the router did not start\n");
        return false;
    }
    return true;
}

// The feature wired as folloup::Install does, a Sticky at 10:42 on Wi-Fi with Gemini ready, and Home on the glass; false when Home did not build.
bool BootWorld()
{
    // The feature as folloup::Install wires it: Home's builders, Record's hold, the chord, the double press; and the pad route.
    static const router::Route kRoutes[] = {{"pad", router::NoParam<MakePad>}};
    app_hooks::OnHomeBuilt(folloup::home::Build);
    app_hooks::OnHomeEntered(folloup::home::Enter);
    folloup::record::Install();
    folloup::power_off::Install();
    ls::Install();
    world::Reset();
    SetTime(10, 42);
    world::percent = 82;
    world::gemini_ready = true;
    world::gemini_network = true;
    world::wifi.wifi_enabled = true;
    world::wifi.connected = true;
    world::wifi.ssid = "Home Studio";
    world::Boot();
    app_hooks::Seal();
    world::WifiEvent(wifi_service::State::kConnected, "192.168.1.42");
    world::GeminiEvent();
    if (router::AddRoutes({kRoutes, sizeof(kRoutes) / sizeof(kRoutes[0])}) != ESP_OK ||
        router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)) != ESP_OK) {
        std::printf("lock screen test: Home did not build\n");
        return false;
    }
    Settle();
    s_home = lv_screen_active();
    return true;
}

int main()
{
    if (!StartLvgl() || !BootWorld()) {
        return 1;
    }
    TestLocks();
    TestFrame();
    TestMinute();
    TestRow();
    TestInert();
    TestHold();
    TestUnlock();
    TestCoversPushedScreen();
    TestDismissed();
    TestOverlays();
    TestNotSet();
    TestNews();
    TestLockedFlow();
    std::printf("lock screen: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
