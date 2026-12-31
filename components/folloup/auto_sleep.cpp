#include "auto_sleep.h"

#include <atomic>
#include <cstring>

#include "app_hooks.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lock_screen.h"
#include "lvgl.h"
#include "model.h"
#include "record.h"
#include "router/router.h"
#include "sleep_rules.h"
#include "widgets/widgets.h"

namespace folloup::auto_sleep {
namespace {

namespace rules = sleep_rules;
using rules::Stage;
using rules::Step;

constexpr const char *kTag = "folloup_sleep";
constexpr uint32_t kTaskStack = 8 * 1024;  // internal RAM, as xTaskCreate gives: the light sleep is entered from it
constexpr UBaseType_t kTaskPriority = 3;

const Device *s_device = nullptr;
TaskHandle_t s_task = nullptr;

// The input task's side, read by the poll: the last press or touch, and the stage the gate answers by.
std::atomic<int64_t> s_pressed_us{-1};
std::atomic<Stage> s_stage{Stage::kAwake};

// The poll's own, under LVGL's lock — the bench word reads and nudges them there too.
rules::Stillness s_still;
rules::Clock s_clock;
bool s_imu_read = false;       // the last sample read: without one, the board counts as settled
bool s_glass_held = false;     // the panel asleep and the glass held (lvgl_display::HoldGlass)
bool s_panel_slept = false;    // and the panel took its sleep: without it, the chip stays awake
bool s_bench = false;          // a `sleep` word forced this sleep: USB is let be until the wake
const char *s_held_by = "";    // what held sleep off at the last poll, for its log

// What holds sleep off now: DESIGN → Accessibility's "Sleep never loses work" — an overlay (a sheet, a dialog, the Sticky's
// card, the keyboard) or a recording — and the earlier firmware's card write and time sync, and a toast's outcome
// still to leave by itself, so the glass is never held with it (DESIGN → Focus and input). "" when nothing.
const char *HeldBy(bool busy)
{
    // The lock screen is an overlay that holds nothing off: a locked Sticky sleeps, the glass keeping the lock screen with the sleep mark in its row (DESIGN → Focus and input).
    if (router::OverlayCount() > (lock_screen::Locked() ? 1u : 0u)) {
        return "an overlay is open";
    }
    if (Record().phase != RecordPhase::kIdle) {
        return "a recording";
    }
    // A format or an Archive from its yes, or a Scan files from its press, before the card is asked too: the panel's
    // sleep would take AfterNextFrame's one slot, and it would never start (FOLLOUP_UI_PORT §19, Nothing leaves
    // Settings while a format runs).
    if (busy || NothingResponds()) {
        return "the card or a time sync";
    }
    return widgets::ToastTimed() ? "a toast" : "";
}

// On LVGL's task, once the frame with the sleep mark is whole on the glass: the panel sleeps and the glass is held, unless a
// press woke it meanwhile.
void SleepPanelNow()
{
    if (s_clock.stage == Stage::kAwake || s_glass_held) {
        return;
    }
    s_panel_slept = lvgl_display::SleepPanel() == ESP_OK;
    if (!s_panel_slept) {
        ESP_LOGE(kTag, "the panel did not sleep; the glass is held all the same, and the chip stays awake");
    }
    lvgl_display::HoldGlass(true);
    s_glass_held = true;
    widgets::HoldToastDwell(true);  // a toast that lands now is not on the glass: its 5 s start once the wake's frame is whole on it
    ESP_LOGI(kTag, "panel asleep");
}

void SleepPanel()
{
    ESP_LOGI(kTag, "panel sleeps: still and untouched for %u s", static_cast<unsigned>(rules::kPanelSleepUs / 1000000));
    MarkAsleep(true);
    widgets::SetStatusBars(Status());
    lvgl_display::AfterNextFrame(SleepPanelNow);
}

// Awake again: the mark goes and, the glass held, the whole screen as it is now is drawn in one full refresh. A toast that landed on the held glass
// gets its whole 5 s from that frame's end (widgets::HoldToastDwell).
void Wake(const char *why)
{
    ESP_LOGI(kTag, "awake: %s", why);
    s_bench = false;
    MarkAsleep(false);
    if (s_glass_held) {
        s_glass_held = false;
        s_panel_slept = false;
        lvgl_display::HoldGlass(false);
        widgets::HoldToastDwell(false);
    }
    widgets::SetStatusBars(Status());
}

void SleepChip(int64_t now_us)
{
    if (!s_glass_held) {
        SleepPanelNow();  // the frame with the mark never finished: the panel sleeps now, its mark set already
    }
    if (!s_panel_slept) {
        // A panel left awake may keep its drive's supply on through the sleep (STICKY_HARDWARE_SPECS §6.5): the chip stays
        // awake, the glass wakes, and the count starts again, so the next try is a full count later.
        s_clock.Woke(now_us);
        s_still = {};
        Wake("the panel did not sleep, so the chip stays awake");
        return;
    }
    ESP_LOGI(kTag, "chip sleeps: still and untouched for %u s; only OK wakes it",
             static_cast<unsigned>(rules::kChipSleepUs / 1000000));
    s_stage = Stage::kChipAsleep;  // the gate swallows every press until the wake is told
    const bool slept = s_device != nullptr && s_device->sleep_chip != nullptr && s_device->sleep_chip();
    const int64_t woke_us = esp_timer_get_time();
    s_clock.Woke(woke_us > now_us ? woke_us : now_us);
    s_still = {};  // the accelerometer's base is taken afresh
    Wake(slept ? "OK, from the chip's sleep" : "the chip's sleep was refused");
}

void Run(Step step, int64_t now_us, const char *why)
{
    switch (step) {
    case Step::kSleepPanel:
        SleepPanel();
        break;
    case Step::kSleepChip:
        SleepChip(now_us);
        break;
    case Step::kWake:
        Wake(why);
        break;
    case Step::kNone:
        break;
    }
}

void PollTask(void *)
{
    for (;;) {
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(rules::kPollMs));  // a press wakes it at once
        Poll(esp_timer_get_time());
    }
}

void Hook()
{
    lvgl_display::SetPressGate(OnPress);
    if (s_device == nullptr) {
        return;
    }
    // Its stack internal: light sleep is entered from it, with the cache suspended, and esp_light_sleep_start checks the
    // caller's stack is usable with the cache off (APP_ARCHITECTURE §11).
    if (xTaskCreate(PollTask, "auto_sleep", kTaskStack, nullptr, kTaskPriority, &s_task) != pdPASS) {
        s_task = nullptr;
        ESP_LOGE(kTag, "no task: the Sticky never sleeps on its own");
        return;
    }
    ESP_LOGI(kTag, "auto-sleep: the panel after %u s still and untouched, the chip after %u s; never on USB",
             static_cast<unsigned>(rules::kPanelSleepUs / 1000000), static_cast<unsigned>(rules::kChipSleepUs / 1000000));
}

// `sleep` says where the countdown is; `sleep now` puts the panel to sleep at the next poll and `sleep chip` the chip after
// it, letting USB be until the wake — the bench is on USB, which otherwise keeps the Sticky awake. Nothing held off is let be:
// a forced sleep that something holds off is dropped, and USB keeps the Sticky awake again.
void ConsoleSleep(const char *arg)
{
    if (!lvgl_display::Lock()) {
        return;
    }
    const int64_t now = esp_timer_get_time();
    if (arg != nullptr && (std::strcmp(arg, "now") == 0 || std::strcmp(arg, "chip") == 0)) {
        const bool chip = std::strcmp(arg, "chip") == 0;
        s_bench = true;
        s_clock.since_us = now - (chip ? rules::kChipSleepUs : rules::kPanelSleepUs);
        ESP_LOGI(kTag, "bench: the %s sleeps at the next poll unless something holds it off; USB let be until the wake",
                 chip ? "panel, then the chip," : "panel");
    } else if (arg != nullptr) {
        ESP_LOGW(kTag, "sleep: unknown \"%s\" (try: sleep | sleep now | sleep chip)", arg);
    }
    const char *stage = s_clock.stage == Stage::kAwake        ? "awake"
                        : s_clock.stage == Stage::kPanelAsleep ? "panel asleep"
                                                               : "chip asleep";
    ESP_LOGI(kTag, "sleep: %s, counting %lld s, settled=%d imu=%d held off by \"%s\" bench=%d", stage,
             static_cast<long long>((now - s_clock.since_us) / 1000000), s_still.settled ? 1 : 0, s_imu_read ? 1 : 0,
             s_held_by, s_bench ? 1 : 0);
    lvgl_display::Unlock();
}

}  // namespace

void Install()
{
    app_hooks::OnBoot(app_hooks::Phase::kReady, Hook);
    app_hooks::OnConsoleWord("sleep", ConsoleSleep);
}

void SetDevice(const Device *device)
{
    s_device = device;
}

void Poll(int64_t now_us)
{
    bool moved = false;
    float mg[3] = {};
    const bool read = s_device != nullptr && s_device->read_mg != nullptr && s_device->read_mg(mg);
    const bool usb = s_device != nullptr && s_device->usb != nullptr && s_device->usb();
    const bool busy = s_device != nullptr && s_device->busy != nullptr && s_device->busy();
    if (!lvgl_display::Lock()) {
        return;
    }
    if (read != s_imu_read) {
        if (read) {
            ESP_LOGI(kTag, "accelerometer read");
        } else {
            ESP_LOGW(kTag, "accelerometer unread: the board counts as settled");
        }
        s_imu_read = read;
    }
    if (read) {
        const rules::Stillness::Change change = s_still.Take(mg, now_us);
        moved = change == rules::Stillness::Change::kMoved;
        if (change == rules::Stillness::Change::kSettled) {
            ESP_LOGI(kTag, "settled: still for %u ms", static_cast<unsigned>(rules::kStillWindowUs / 1000));
        }
    }
    const int64_t pressed = s_pressed_us.exchange(-1);
    if (pressed >= 0) {
        Run(s_clock.Activity(pressed), now_us, "a press");
    }
    if (moved) {
        Run(s_clock.Activity(now_us), now_us, "motion");
    }
    const char *held_by = HeldBy(busy);
    if (std::strcmp(held_by, s_held_by) != 0) {
        if (*held_by != '\0') {
            ESP_LOGI(kTag, "sleep held off: %s", held_by);
        } else {
            ESP_LOGI(kTag, "sleep no longer held off");
        }
        s_held_by = held_by;
    }
    if (*held_by != '\0' && s_bench) {
        s_bench = false;  // a forced sleep something holds off is dropped: USB keeps the Sticky awake again
        ESP_LOGI(kTag, "bench: the forced sleep dropped, held off by %s", held_by);
    }
    const bool settled = s_imu_read ? s_still.settled : true;
    Run(s_clock.Poll(now_us, settled, *held_by != '\0', usb && !s_bench), now_us, "USB plugged in");
    s_stage = s_clock.stage;
    lvgl_display::Unlock();
}

bool OnPress(lvgl_display::Press press)
{
    const Stage stage = s_stage;
    // A touch on a locked Sticky is no activity while it is awake — the earlier firmware's: accidental touches must not keep a locked device awake. Asleep, a touch wakes it as always.
    if (stage == Stage::kAwake && lock_screen::Locked() &&
        (press == lvgl_display::Press::kTouch || press == lvgl_display::Press::kTouchMove)) {
        return false;
    }
    // Asleep, OK only wakes. So does any press while a toast that landed on the held glass waits unseen: it never reaches the toast, which keeps its
    // whole 5 s from the wake's frame, whichever of the wake and LVGL's read runs first ("Keep it for 5 s", FOLLOUP_UI_PORT §5). Else UP, DOWN and a
    // touch act. Read before the press is stored: the poll may take a stored press and wake at once, and that wake releases the toast's hold, which
    // this press must not see.
    const bool unseen = widgets::ToastUnseen();
    s_pressed_us = esp_timer_get_time();
    if (stage == Stage::kAwake) {
        // Any press or touch ends a hands-free recording, and is swallowed whole; on its save sheet it starts the 5 s again, and while that sheet
        // closes itself it is swallowed (FOLLOUP_UI_PORT §20). A touch's move is no press.
        return press != lvgl_display::Press::kTouchMove && (record::StopOnPress() || record::SheetPress());
    }
    if (s_task != nullptr) {
        xTaskNotifyGive(s_task);
    }
    return stage == Stage::kChipAsleep || press == lvgl_display::Press::kOk || unseen;
}

}  // namespace folloup::auto_sleep
