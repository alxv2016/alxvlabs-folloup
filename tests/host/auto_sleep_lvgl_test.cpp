// Host test of auto-sleep (components/folloup/auto_sleep.cpp) on LVGL's real objects, the real widgets and the real router, on the computer
// with no board; the accelerometer, USB, the card and the chip's sleep are stand-ins, and the poll is called by the test as the task calls
// it (FOLLOUP_UI_PORT §19, Auto-sleep). It checks: 3 min settled and untouched puts the sleep mark in the bar's status and, once that frame
// is on the glass, the panel to sleep with the glass held; a key, a touch or motion wakes it, the glass released for its full refresh, and
// OK's waking press is swallowed while UP's and a touch's are not; a press awake starts the count again; an overlay, a recording, the card's
// write and USB hold it off; USB wakes a sleeping panel; 30 min from the same start the chip sleeps and every press is swallowed until its
// wake is told; a refused sleep wakes; a wake before the frame was whole leaves the panel awake; without the accelerometer the board
// counts as settled; and `sleep now` lets USB be until the wake. The lock screen holds nothing off (a locked Sticky sleeps on the same 3 min,
// keeping the lock screen with the sleep mark in its row), a touch on it while awake is no activity and a touch while it sleeps wakes it
// (FOLLOUP_UI_PORT §19, slice 8). A toast's outcome still to leave by itself holds the sleep off, and one that lands
// while the panel sleeps keeps its 5 s for the wake, whatever press wakes it: that press only wakes (TestWakingPressKeepsToast). The live model runs over the world's stand-ins
// (FOLLOUP_UI_PORT §6, step 3b): a recording is OK held through Record's hook and the live recorder, the card's write
// and USB are the world's, and the panel's sleep, the held glass and the press gate are the world's display calls.
// host-sources: @tests/host/stand_ins/live.sources
// Build and run: bash tests/host/run.sh auto_sleep

#include <cstdio>
#include <string>

#include "app_hooks.h"
#include "../../components/folloup/auto_sleep.h"
#include "../../components/folloup/lock_screen.h"
#include "../../components/folloup/model.h"
#include "../../components/folloup/record.h"
#include "../../components/folloup/sleep_rules.h"
#include "stand_ins/world.h"
#include "esp_timer.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/widgets.h"

namespace as = folloup::auto_sleep;
namespace rules = folloup::sleep_rules;
using Press = lvgl_display::Press;

// --- The stand-ins for lvgl_display's side ----------------------------------------------------------------------------------------

namespace {
lv_indev_t *s_keys = nullptr;
lv_group_t *s_bound = nullptr;
uint32_t s_ms = 0;
void (*s_key_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;    // the router's, as the shell feeds it each read
void (*s_touch_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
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
void PlayCue(Cue) {}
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

uint32_t s_refresh_ms = 0;  // how long a frame keeps LVGL's task in the panel's call: the wake's full refresh, in TestWakeFrameStartsDwell
void Flush(lv_display_t *display, const lv_area_t *, uint8_t *)
{
    if (lv_display_flush_is_last(display)) {
        s_ms += s_refresh_ms;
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
}

std::unique_ptr<router::Screen> Blank()
{
    return router::MakeScreen([](lv_obj_t *root, lv_group_t *, void *) { ui::StyleScreen(root); });
}

// The device's side, as live_sleep sets it: the accelerometer and the chip's sleep are this test's, USB and the card's
// write the world's, as live_sleep reads them from the board and the storage service.
float s_mg[3] = {0, 0, 1000};
bool s_imu = true;
bool s_chip_ok = true;
int s_chip_sleeps = 0;
bool s_swallowed_in_sleep = false;
bool ReadMg(float mg[3])
{
    for (int i = 0; i < 3; ++i) {
        mg[i] = s_mg[i];
    }
    return s_imu;
}
bool Usb() { return world::usb; }
bool Busy() { return world::write_busy; }
bool SleepChip()
{
    ++s_chip_sleeps;
    s_swallowed_in_sleep = world::press_gate(Press::kUp) && world::press_gate(Press::kTouch);  // the waking press, told while the wake is
    return s_chip_ok;
}
constexpr as::Device kDevice = {ReadMg, Usb, Busy, SleepChip};

int s_notified = 0;
bool s_poll_on_notify = false;  // the poll runs at once when the gate wakes it, before the gate answers: TestGateBeforeWake

int64_t s_now = 0;
constexpr int64_t kPollUs = static_cast<int64_t>(rules::kPollMs) * 1000;

// Polls every 200 ms for `for_us`, as the task does. While a toast's dwell runs, LVGL's clock and timers run beside
// it, as its own task does; only then, since these checks hold a recording open for minutes, past its own 10 s cap.
void Run(int64_t for_us)
{
    const int64_t end = s_now + for_us;
    while (s_now < end) {
        s_now += kPollUs;
        host_stub::g_now_us = s_now;
        if (widgets::ToastTimed()) {
            s_ms += rules::kPollMs;
            lv_timer_handler();
        }
        as::Poll(s_now);
    }
}

// The frame with the sleep mark is whole: what AfterNextFrame was given runs, once.
void FrameDrawn() { world::DrawFrame(); }

bool Asleep() { return folloup::Status().asleep; }

// A press as the input task tells it, at the poll's time; true when it was swallowed.
bool PressNow(Press press)
{
    host_stub::g_now_us = s_now;
    return world::press_gate(press);
}

// A press the whole way, as the board makes it: the gate first, and one it lets through goes on to LVGL's read, where the router's hooks tell the toast's
// press observer — a button down and up, or a finger down and up on a corner of the glass with no control. True when the gate swallowed it.
bool PressThrough(Press press)
{
    if (PressNow(press)) {
        return true;
    }
    void (*hook)(lv_indev_t *, lv_indev_data_t *) = press == Press::kTouch ? s_touch_hook : s_key_hook;
    for (const bool down : {true, false}) {
        lv_indev_data_t data{};
        data.state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
        hook(s_keys, &data);
    }
    Settle();
    return false;
}

// Puts the panel to sleep from awake: settled, then the 3 min; the frame drawn.
void SleepThePanel()
{
    Run(rules::kPanelSleepUs + rules::kStillWindowUs + kPollUs);
    FrameDrawn();
}

// --- The checks ----------------------------------------------------------------------------------------------------------------------

void TestPanelSleeps()
{
    Check(world::press_gate != nullptr, "kReady sets the press gate");
    Run(rules::kStillWindowUs + kPollUs);
    Run(rules::kPanelSleepUs - 2 * kPollUs);
    Check(!Asleep() && !world::FrameWaiting(), "not before 3 min settled");
    Run(2 * kPollUs);
    Check(Asleep(), "3 min settled and untouched: the bar's status carries the sleep mark");
    Check(world::panel_sleeps == 0 && !world::glass_held, "and the panel waits for that frame");
    FrameDrawn();
    Check(world::panel_sleeps == 1 && world::glass_held, "once it is whole, the panel sleeps and the glass is held");
    Run(10 * kPollUs);
    Check(world::panel_sleeps == 1 && Asleep(), "it sleeps once");
}

void TestOkWakes()
{
    const bool held = world::glass_held;
    Check(PressNow(Press::kOk), "OK's waking press is swallowed");
    Check(s_notified > 0, "and the poll is woken at once");
    Run(kPollUs);
    Check(!Asleep() && held && !world::glass_held, "OK wakes it: the mark goes, the glass held until then released");
    Check(!PressNow(Press::kOk), "awake, OK presses as ever");
}

void TestUpAndTouchWake()
{
    SleepThePanel();
    Check(Asleep() && world::glass_held, "asleep again");
    Check(!PressNow(Press::kUp), "UP's waking press acts, as the earlier firmware's");
    Run(kPollUs);
    Check(!Asleep() && !world::glass_held, "and wakes it");
    SleepThePanel();
    Check(!PressNow(Press::kTouch), "a touch acts");
    Run(kPollUs);
    Check(!Asleep(), "and wakes it");
}

void TestMotionWakes()
{
    SleepThePanel();
    Check(Asleep(), "asleep");
    s_mg[1] = 30;  // picked up: 30 mg on an axis
    Run(kPollUs);
    Check(!Asleep() && !world::glass_held, "motion wakes it");
    Run(rules::kPanelSleepUs);
    Check(!Asleep(), "moved, it does not count until it has settled again");
    Run(rules::kStillWindowUs + kPollUs);
    Run(rules::kPanelSleepUs);
    FrameDrawn();
    Check(Asleep(), "settled again, 3 min later it sleeps");
    PressNow(Press::kOk);
    Run(kPollUs);
}

void TestPressRestarts()
{
    Run(rules::kPanelSleepUs - 10 * kPollUs);
    Check(!Asleep(), "almost 3 min");
    PressNow(Press::kDown);
    Run(rules::kPanelSleepUs - 2 * kPollUs);
    Check(!Asleep(), "a press on a board lying still starts the 3 min again");
    Run(3 * kPollUs);
    FrameDrawn();
    Check(Asleep(), "and 3 min from the press it sleeps");
    PressNow(Press::kOk);
    Run(kPollUs);
}

// The lock screen holds nothing off: locked, it sleeps on the same 3 min, and the lock screen stands asleep. A touch on it while awake counts for
// nothing (the earlier firmware's lock ignored a touch whole), one while it sleeps wakes it; OK wakes it too, and the double press unlocks.
void TestLocked()
{
    world::ok_double();
    Settle();
    Check(folloup::lock_screen::Locked() && router::OverlayCount() == 1, "locked");
    Run(rules::kPanelSleepUs - 10 * kPollUs);
    Check(!Asleep(), "locked, almost 3 min");
    Check(!PressNow(Press::kTouch), "a touch on the lock screen awake is let through");
    Run(12 * kPollUs);
    FrameDrawn();
    Check(Asleep() && folloup::lock_screen::Locked(), "and it did not start the 3 min again: the locked Sticky sleeps, the lock screen standing");
    Check(world::panel_sleeps >= 1 && world::glass_held, "with the panel asleep and the glass held");
    Check(!PressNow(Press::kTouch), "a touch wakes the sleeping lock screen, as it wakes any");
    Run(kPollUs);
    Check(!Asleep() && !world::glass_held && folloup::lock_screen::Locked(), "awake, the lock still standing");
    // Unlocked, the same touch counts as a press.
    world::ok_double();
    Settle();
    Check(!folloup::lock_screen::Locked(), "unlocked");
    Run(rules::kPanelSleepUs - 10 * kPollUs);
    PressNow(Press::kTouch);
    Run(12 * kPollUs);
    Check(!Asleep(), "unlocked, a touch is activity: it restarts the 3 min");
    PressNow(Press::kOk);
    Run(kPollUs);
}

void TestHeldOff()
{
    widgets::DialogConfig dialog{};
    dialog.title = "Delete this note?";
    dialog.message = "It is removed from the card.";
    dialog.action = "Delete";
    dialog.destructive = true;
    widgets::OpenDialog(dialog);
    Settle();
    Run(rules::kPanelSleepUs * 2);
    Check(!Asleep(), "never under an overlay");
    widgets::CloseDialog();
    Settle();
    Run(rules::kPanelSleepUs - 2 * kPollUs);
    Check(!Asleep(), "the count starts when it closes");
    Run(3 * kPollUs);
    FrameDrawn();
    Check(Asleep(), "3 min after it closed");
    PressNow(Press::kOk);
    Run(kPollUs);

    // A recording, as a person makes one: OK held past the hold, through Record's hook and the live recorder.
    world::ok_hold_start();
    Settle();
    Check(folloup::Record().phase == folloup::RecordPhase::kRecording, "OK held records, through the live recorder");
    Run(rules::kPanelSleepUs * 2);
    Check(!Asleep(), "never during a recording");
    world::ok_hold_end();
    Settle();
    Check(folloup::Record().phase == folloup::RecordPhase::kIdle, "OK let go ends it");  // too short: a toast, no overlay

    world::write_busy =true;
    Run(rules::kPanelSleepUs * 2);
    Check(!Asleep(), "never while the card is written or the clock synced");
    world::write_busy =false;
    Run(rules::kPanelSleepUs + kPollUs);
    FrameDrawn();
    Check(Asleep(), "then it sleeps");
    world::write_busy =true;
    Run(rules::kChipSleepUs);
    Check(Asleep() && s_chip_sleeps == 0, "a write while the panel sleeps keeps the chip awake, the panel asleep");
    world::write_busy =false;
    PressNow(Press::kOk);
    Run(kPollUs);
}

void TestUsb()
{
    world::usb =true;
    Run(rules::kChipSleepUs + rules::kPanelSleepUs);
    Check(!Asleep() && s_chip_sleeps == 0, "on USB it never sleeps");
    world::usb =false;
    SleepThePanel();
    Check(Asleep(), "on battery it does");
    world::usb =true;
    Run(kPollUs);
    Check(!Asleep() && !world::glass_held, "plugged in, the sleeping panel wakes");
    world::usb =false;
}

void TestChip()
{
    SleepThePanel();
    const int sleeps = s_chip_sleeps;
    Run(rules::kChipSleepUs - rules::kPanelSleepUs - rules::kStillWindowUs - 4 * kPollUs);
    Check(s_chip_sleeps == sleeps, "not before 30 min");
    Run(4 * kPollUs);
    Check(s_chip_sleeps == sleeps + 1, "30 min from the same start: the chip sleeps");
    Check(s_swallowed_in_sleep, "every press is swallowed until its wake is told");
    Check(!Asleep() && !world::glass_held, "woken by OK: the mark goes and the glass is released");
    Check(!PressNow(Press::kUp), "and presses act again");

    SleepThePanel();
    s_chip_ok = false;
    Run(rules::kChipSleepUs);
    Check(s_chip_sleeps == sleeps + 2 && !Asleep() && !world::glass_held, "a sleep the chip refused wakes the glass");
    s_chip_ok = true;

    world::panel_sleep_answer = ESP_ERR_TIMEOUT;  // SleepPanel fails, as a BUSY timeout would
    SleepThePanel();
    Check(Asleep() && world::glass_held, "a panel that did not sleep: the mark and the held glass all the same");
    const int64_t asleep_at = s_now;
    while (Asleep() && s_now - asleep_at < rules::kChipSleepUs) {
        Run(kPollUs);
    }
    Check(s_chip_sleeps == sleeps + 2 && !Asleep() && !world::glass_held,
          "but at 30 min the chip stays awake, and the glass wakes");
    Run(rules::kPanelSleepUs - 2 * kPollUs);
    Check(!Asleep(), "the count starts again from then");
    world::panel_sleep_answer = ESP_OK;
}

void TestWokeBeforeFrame()
{
    Run(rules::kPanelSleepUs + rules::kStillWindowUs + kPollUs);  // the chip's wake took the accelerometer's base afresh
    Check(Asleep() && world::FrameWaiting(), "the mark set, its frame not yet whole");
    PressNow(Press::kOk);
    Run(kPollUs);
    const int sleeps = world::panel_sleeps;
    FrameDrawn();
    Check(!Asleep() && world::panel_sleeps == sleeps && !world::glass_held, "woken before the frame: the panel never sleeps");
}

void TestNoAccelerometer()
{
    s_imu = false;
    s_mg[1] = 0;
    PressNow(Press::kUp);
    Run(rules::kPanelSleepUs + kPollUs);
    FrameDrawn();
    Check(Asleep(), "without the accelerometer, 3 min untouched is enough");
    PressNow(Press::kOk);
    Run(kPollUs);
    s_imu = true;
}

void TestBench()
{
    world::usb =true;
    Run(rules::kStillWindowUs + kPollUs);
    Check(app_hooks::RunConsoleWord("sleep now"), "`sleep now` is a word");
    Run(kPollUs);
    FrameDrawn();
    Check(Asleep() && world::glass_held, "it sleeps at the next poll, USB let be");
    Run(10 * kPollUs);
    Check(Asleep(), "and stays asleep on USB");
    PressNow(Press::kOk);
    Run(kPollUs);
    Check(!Asleep(), "a press wakes it");
    Run(rules::kPanelSleepUs * 2);
    Check(!Asleep(), "and USB keeps it awake again");
    const int sleeps = s_chip_sleeps;
    Check(app_hooks::RunConsoleWord("sleep chip"), "`sleep chip` is a word");
    Run(2 * kPollUs);
    Check(s_chip_sleeps == sleeps + 1 && !Asleep(), "the panel, then the chip, which OK wakes");

    widgets::DialogConfig dialog{};
    dialog.title = "Shut down device?";
    dialog.message = "Your device will power off. Do you want to continue?";
    dialog.action = "Ok";
    dialog.destructive = true;
    widgets::OpenDialog(dialog);
    Settle();
    app_hooks::RunConsoleWord("sleep now");
    Run(kPollUs);
    Check(!Asleep(), "`sleep now` under a dialog sleeps nothing");
    widgets::CloseDialog();
    Settle();
    Run(rules::kPanelSleepUs * 2);
    Check(!Asleep(), "and once it closes, USB keeps the Sticky awake: the forced sleep was dropped");
    world::usb =false;
}

// A format holds sleep off from its yes, before the card is asked as after: the panel's sleep waits for its frame in AfterNextFrame's one slot, which
// would take the format's ask of the card, so the card would never be asked ("Close it", the person, 2026-12-28; FOLLOUP_UI_PORT §19). Neither the
// bench's `sleep now` nor the count sleeps it; once the format ends, the count runs again.
void TestFormatHoldsSleep()
{
    world::usb = true;
    Run(rules::kStillWindowUs + kPollUs);
    Check(folloup::StartFormat() && folloup::Formatting() && world::FrameWaiting() && !world::formatting,
          "Format SD's yes: the card is asked after the next frame");
    Check(app_hooks::RunConsoleWord("sleep now"), "`sleep now` is a word");
    Run(kPollUs);
    Check(!Asleep() && world::FrameWaiting(), "`sleep now` before the card is asked sleeps nothing");
    world::usb = false;
    Run(rules::kPanelSleepUs + kPollUs);
    Check(!Asleep(), "nor does the count, 3 min still and untouched");
    FrameDrawn();
    Check(world::formatting, "the frame asks the card: the format starts");
    Run(rules::kPanelSleepUs + kPollUs);
    Check(!Asleep(), "and while the card formats, nothing sleeps");
    world::formatting = false;
    world::FormatStep(storage_service::OperationPhase::kSucceeded);
    world::Poll();
    Check(!folloup::Formatting(), "the outcome ends the format");
    folloup::MarkFormatTold();
    Run(rules::kPanelSleepUs + kPollUs);
    FrameDrawn();
    Check(Asleep(), "then the count sleeps it");
    PressNow(Press::kOk);
    Run(kPollUs);
    Check(!Asleep(), "a press wakes it");
}

// A scan of the card holds sleep off from its press, before its task starts too, as a format does (APP_ARCHITECTURE
// §12, Scan files).
void TestScanHoldsSleep()
{
    world::usb = true;
    Run(rules::kStillWindowUs + kPollUs);
    Check(folloup::StartFileScan() && folloup::FileScanning() && world::FrameWaiting() && !world::ScanRunning(),
          "Scan files pressed: the scan's task starts after the next frame");
    Check(app_hooks::RunConsoleWord("sleep now"), "`sleep now` is a word");
    Run(kPollUs);
    Check(!Asleep() && world::FrameWaiting(),
          "`sleep now` before the scan starts sleeps nothing, and leaves its frame waiting");
    world::usb = false;
    Run(rules::kPanelSleepUs + kPollUs);
    Check(!Asleep(), "nor does the count, 3 min still and untouched");
    FrameDrawn();
    Check(world::ScanRunning(), "the frame starts the scan");
    Run(rules::kPanelSleepUs + kPollUs);
    Check(!Asleep(), "and while the card is scanned, nothing sleeps");
    world::ScanEnds(recording_archive_service::ScanOutcome::kDone, 1);
    s_ms += rules::kPollMs;
    lv_timer_handler();  // the scan's own timer lands it, on LVGL's task
    Check(!folloup::FileScanning(), "the outcome ends the scan");
    folloup::MarkFileScanTold();
    Run(rules::kPanelSleepUs + kPollUs);
    FrameDrawn();
    Check(Asleep(), "then the count sleeps it");
    PressNow(Press::kOk);
    Run(kPollUs);
    Check(!Asleep(), "a press wakes it");
}

// A toast's outcome leaves by itself after `motion.toast-dwell` (DESIGN → Components → The kit → Toast): sleep waits
// for it, so the glass is never held with it, and one that lands while the panel sleeps keeps its whole dwell for the
// wake.
void TestToast()
{
    constexpr int64_t kDwellUs = static_cast<int64_t>(design_tokens::kMotionToastDwellDelayMs) * 1000;
    const auto tell = [](widgets::ToastKind kind, const char *words) {
        widgets::ShowToast(lv_screen_active(), kind, words, kH - 100);
    };
    PressNow(Press::kUp);
    Run(rules::kStillWindowUs + kPollUs);
    Run(rules::kPanelSleepUs - 2 * kDwellUs);
    PressNow(Press::kUp);
    Run(rules::kPanelSleepUs - 5 * kPollUs);
    Check(!Asleep() && !widgets::ToastShowing(), "1 s short of the 3 min, no toast");
    tell(widgets::ToastKind::kDone, "Transcript saved");
    Run(kDwellUs - kPollUs);
    Check(!Asleep() && widgets::ToastShowing(), "a toast still to leave holds the sleep off past the 3 min");
    Run(2 * kPollUs);
    Check(!widgets::ToastShowing() && !Asleep(), "it leaves at 5 s, the panel still awake");
    Run(rules::kPanelSleepUs - 3 * kPollUs);
    Check(!Asleep(), "the 3 min count again from when it left");
    Run(4 * kPollUs);
    FrameDrawn();
    Check(Asleep() && world::glass_held, "and then it sleeps");

    // Asleep, the glass held: the toast is not on it, so no dwell runs until the wake.
    tell(widgets::ToastKind::kError, "Couldn\xE2\x80\x99t summarize. Try again.");
    Run(4 * kDwellUs);
    Check(Asleep() && widgets::ToastShowing() && !widgets::ToastTimed(),
          "a toast that lands while the panel sleeps waits for the wake");
    s_mg[1] += 30;  // picked up: motion wakes it, and no press takes the toast
    Run(kPollUs);
    Check(!Asleep() && widgets::ToastShowing() && widgets::ToastTimed(),
          "awake, it is on the glass and its dwell runs");
    Run(kDwellUs - 2 * kPollUs);
    Check(widgets::ToastShowing(), "not before 5 s from the wake");
    Run(3 * kPollUs);
    Check(!widgets::ToastShowing(), "and it leaves 5 s after the wake");

    // A wait has no dwell and holds nothing off.
    s_mg[1] = 0;
    PressNow(Press::kUp);
    Run(rules::kStillWindowUs + 2 * kPollUs);
    PressNow(Press::kUp);
    tell(widgets::ToastKind::kWait, "Transcribing\xE2\x80\xA6");
    Run(rules::kPanelSleepUs + 2 * kPollUs);
    FrameDrawn();
    Check(Asleep() && widgets::ToastShowing(), "a wait holds no sleep off, and stays");
    PressNow(Press::kOk);
    Run(kPollUs);
    widgets::ClearToast();
    Settle();
}

// A toast that lands on the held glass is unseen, so whatever press wakes the panel — UP, DOWN, a touch or OK — only wakes it: the toast keeps its whole 5 s
// from the wake, and the next press takes it down as any press does. With no toast held, a waking UP acts as before (FOLLOUP_UI_PORT §19, Sleep and a
// toast's 5 s).
void TestWakingPressKeepsToast()
{
    constexpr int64_t kDwellUs = static_cast<int64_t>(design_tokens::kMotionToastDwellDelayMs) * 1000;
    const auto land = []() {
        widgets::ShowToast(lv_screen_active(), widgets::ToastKind::kError, "Couldn\xE2\x80\x99t summarize. Try again.", kH - 100);
        Run(4 * kDwellUs);
    };
    const struct {
        Press press;
        const char *name;
    } wakes[] = {{Press::kUp, "UP"}, {Press::kDown, "DOWN"}, {Press::kTouch, "a touch"}, {Press::kOk, "OK"}};
    for (const auto &wake : wakes) {
        const std::string what = std::string(wake.name) + " wakes: ";
        SleepThePanel();
        land();
        Check(Asleep() && widgets::ToastShowing() && !widgets::ToastTimed(), what + "asleep, the toast that landed waits");
        Check(PressThrough(wake.press), what + "the waking press only wakes, swallowed");
        Check(widgets::ToastShowing(), what + "and the toast is not taken down");
        Run(kPollUs);
        Check(!Asleep() && widgets::ToastShowing() && widgets::ToastTimed(), what + "awake, the toast stands and its 5 s run");
        Run(kDwellUs - 2 * kPollUs);
        Check(widgets::ToastShowing(), what + "not before 5 s from the wake");
        Run(3 * kPollUs);
        Check(!widgets::ToastShowing(), what + "it leaves 5 s after the wake");
    }

    SleepThePanel();
    land();
    PressThrough(Press::kUp);
    Run(kPollUs);
    Check(!Asleep() && widgets::ToastShowing(), "woken by UP, the toast stands");
    Check(!PressThrough(Press::kUp) && !widgets::ToastShowing(), "the next press acts, and takes the toast down as any press");

    SleepThePanel();
    Check(Asleep() && !widgets::ToastShowing(), "asleep with no toast");
    Check(!PressThrough(Press::kUp), "with no toast held, a waking UP acts as before");
    Run(kPollUs);
    Check(!Asleep(), "and wakes it");

    // A wait on the held glass is no outcome left unseen: a wait changes nothing, so a waking UP acts (FOLLOUP_UI_PORT §19).
    SleepThePanel();
    widgets::ShowToast(lv_screen_active(), widgets::ToastKind::kWait, "Transcribing\xE2\x80\xA6", kH - 100);
    Check(Asleep() && widgets::ToastWaiting() && !widgets::ToastUnseen(), "asleep, a wait lands: it is not unseen");
    Check(!PressThrough(Press::kUp), "a waking UP acts as before");
    Run(kPollUs);
    Check(!Asleep() && widgets::ToastWaiting(), "it wakes, and the wait stands through the press");
    widgets::ClearToast();
    Settle();
}

// The held toast's 5 s start once the wake's frame is on the glass, not as the wake begins: the wake's full refresh keeps LVGL's task for about 1.6 s
// on a V1.0, and the toast stands its whole 5 s after it ("Keep it for 5 s", FOLLOUP_UI_PORT §19).
void TestWakeFrameStartsDwell()
{
    constexpr int64_t kDwellUs = static_cast<int64_t>(design_tokens::kMotionToastDwellDelayMs) * 1000;
    SleepThePanel();
    widgets::ShowToast(lv_screen_active(), widgets::ToastKind::kError, "Couldn\xE2\x80\x99t summarize. Try again.", kH - 100);
    Run(kDwellUs);
    Check(PressThrough(Press::kOk), "OK wakes it, swallowed");
    s_refresh_ms = 1600;
    Run(kPollUs);
    Check(!Asleep() && widgets::ToastShowing() && widgets::ToastTimed(), "awake: the toast waits for the wake's frame, and holds the sleep off");
    Run(kPollUs);  // the wake's frame, 1.6 s in the panel's call
    s_refresh_ms = 0;
    Run(kDwellUs - 2 * kPollUs);
    Check(widgets::ToastShowing(), "not before 5 s from the frame on the glass");
    Run(3 * kPollUs);
    Check(!widgets::ToastShowing(), "it leaves 5 s after the frame");
}

// The gate reads whether a toast waits unseen before it wakes the poll: a poll that runs at once, waking the glass before the gate answers, cannot let
// the waking press through to take the toast down.
void TestGateBeforeWake()
{
    constexpr int64_t kDwellUs = static_cast<int64_t>(design_tokens::kMotionToastDwellDelayMs) * 1000;
    SleepThePanel();
    widgets::ShowToast(lv_screen_active(), widgets::ToastKind::kError, "Couldn\xE2\x80\x99t summarize. Try again.", kH - 100);
    Run(kDwellUs);
    s_poll_on_notify = true;
    const bool swallowed = PressThrough(Press::kUp);
    s_poll_on_notify = false;
    Check(swallowed && !Asleep(), "a waking UP whose poll wakes the glass before the gate answers is still swallowed");
    Check(widgets::ToastShowing(), "and the toast stands");
    Run(2 * kDwellUs);
    Check(!widgets::ToastShowing(), "then leaves by itself");
}

// A hands-free recording (FOLLOUP_UI_PORT §20): the press gate swallows any press or touch, and it ends the recording at Record's next reading; a touch's
// move is no press; once it ended, a press is a press again.
void TestHandsFreePress()
{
    folloup::record::BeginHandsFree();
    Settle();
    Check(folloup::Record().phase == folloup::RecordPhase::kRecording && folloup::record::HandsFree(), "the phrase starts a hands-free recording");
    Check(!PressNow(Press::kTouchMove), "a touch's move is let through, and ends nothing");
    Settle();
    Check(folloup::Record().phase == folloup::RecordPhase::kRecording, "it still records");
    Check(PressNow(Press::kUp), "UP is swallowed whole");
    Settle();
    Check(folloup::Record().phase != folloup::RecordPhase::kRecording && !folloup::record::HandsFree(), "and ends the recording");
    Check(!PressNow(Press::kUp), "after, UP is let through");
    folloup::record::BeginHandsFree();
    Settle();
    Check(PressNow(Press::kTouch), "a touch is swallowed too");
    Settle();
    Check(folloup::Record().phase != folloup::RecordPhase::kRecording, "and ends it");
    Run(kPollUs);
}

// LVGL with its memory, the glass and the keys bound to their group; false, said, if LVGL took no more memory.
bool StartLvgl()
{
    lv_init();
    constexpr size_t kPool = 60 * 1024, kPools = 64;
    alignas(16) static uint8_t heap[kPool * kPools];
    for (size_t i = 0; i < kPools; ++i) {
        if (lv_mem_add_pool(heap + i * kPool, kPool) == nullptr) {
            std::printf("auto-sleep test: LVGL took no more memory\n");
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
        std::printf("auto-sleep test: ui or the router did not start\n");
        return 1;
    }
    static int task_token = 0;
    host_stub::g_task_handle = [](const char *) -> TaskHandle_t { return &task_token; };
    host_stub::g_task_notify = [](TaskHandle_t) {
        ++s_notified;
        if (s_poll_on_notify) {
            as::Poll(s_now);
        }
    };
    as::Install();
    folloup::lock_screen::Install();  // the double press that locks, and the lock screen's part in the press gate and the hold-off
    folloup::record::Install();  // OK's hold reaches Record, as folloup::Install wires it
    as::SetDevice(&kDevice);
    // The world: a card in with nothing on it, off USB, nothing written. Boot() installs the live model and runs the
    // boot's steps, kReady's among them, which set the press gate and Record's hold.
    world::Reset();
    world::Boot();
    app_hooks::Seal();
    if (router::SetRoot(Blank()) != ESP_OK) {
        std::printf("auto-sleep test: the root did not build\n");
        return 1;
    }
    Settle();
    TestPanelSleeps();
    TestOkWakes();
    TestUpAndTouchWake();
    TestMotionWakes();
    TestPressRestarts();
    TestLocked();
    TestHeldOff();
    TestHandsFreePress();
    TestUsb();
    TestChip();
    TestWokeBeforeFrame();
    TestNoAccelerometer();
    TestBench();
    TestFormatHoldsSleep();
    TestScanHoldsSleep();
    TestToast();
    TestWakingPressKeepsToast();
    TestWakeFrameStartsDwell();
    TestGateBeforeWake();
    std::printf("auto-sleep: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
