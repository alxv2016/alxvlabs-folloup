// Host test of auto-sleep (components/folloup/auto_sleep.cpp) on LVGL's real objects, the real widgets and the real router, on the computer
// with no board; the accelerometer, USB, the card and the chip's sleep are stand-ins, and the poll is called by the test as the task calls
// it (FOLLOUP_UI_PORT §19, Auto-sleep). It checks: 3 min settled and untouched puts the sleep mark in the bar's status and, once that frame
// is on the glass, the panel to sleep with the glass held; a key, a touch or motion wakes it, the glass released for its full refresh, and
// OK's waking press is swallowed while UP's and a touch's are not; a press awake starts the count again; an overlay, a recording, the card's
// write and USB hold it off; USB wakes a sleeping panel; 30 min from the same start the chip sleeps and every press is swallowed until its
// wake is told; a refused sleep wakes; a wake before the frame was whole leaves the panel awake; without the accelerometer the board
// counts as settled; and `sleep now` lets USB be until the wake. The lock screen holds nothing off (a locked Sticky sleeps on the same 3 min,
// keeping the lock screen with the sleep mark in its row), a touch on it while awake is no activity and a touch while it sleeps wakes it
// (FOLLOUP_UI_PORT §19, slice 8). The live model runs over the world's stand-ins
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

void Flush(lv_display_t *display, const lv_area_t *, uint8_t *) { lv_display_flush_ready(display); }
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

int64_t s_now = 0;
constexpr int64_t kPollUs = static_cast<int64_t>(rules::kPollMs) * 1000;

// Polls every 200 ms for `for_us`, as the task does.
void Run(int64_t for_us)
{
    const int64_t end = s_now + for_us;
    while (s_now < end) {
        s_now += kPollUs;
        host_stub::g_now_us = s_now;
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

}  // namespace

int main()
{
    lv_init();
    constexpr size_t kPool = 60 * 1024, kPools = 64;
    alignas(16) static uint8_t heap[kPool * kPools];
    for (size_t i = 0; i < kPools; ++i) {
        if (lv_mem_add_pool(heap + i * kPool, kPool) == nullptr) {
            std::printf("auto-sleep test: LVGL took no more memory\n");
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
        std::printf("auto-sleep test: ui or the router did not start\n");
        return 1;
    }
    static int task_token = 0;
    host_stub::g_task_handle = [](const char *) -> TaskHandle_t { return &task_token; };
    host_stub::g_task_notify = [](TaskHandle_t) { ++s_notified; };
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
    std::printf("auto-sleep: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
