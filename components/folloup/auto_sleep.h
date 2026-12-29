// Auto-sleep: the earlier firmware's `device_sleep_service` and its runtime, kept in their stages (FOLLOUP_UI_PORT §19,
// Auto-sleep). After 3 min still and untouched the bar takes the sleep mark, one partial refresh draws it (on a
// V1.0 under its default preset at 15–35 °C, quick scans and their clean-up; STICKY_EPAPER_WAVEFORMS §3.7), and the
// panel sleeps with the frame on the glass; a key, a touch or motion wakes it with a full refresh, OK's waking press
// doing nothing else. After 30 min from the same start the chip light-sleeps, and only OK wakes it. Nothing sleeps
// under an overlay, during a recording or a card write, or while USB is plugged in. The countdown and the stillness
// are sleep_rules.h's; a task polls them every 200 ms, and every press reaches them through lvgl_display::SetPressGate.

#pragma once

#include <cstdint>

#include "lvgl_display.h"

namespace folloup::auto_sleep {

// Registers a `app_hooks::Phase::kReady` step, which sets the press gate and starts the poll's task, and the bench word
// `sleep` (called from `folloup::Install`). The task starts only once SetDevice has given it a board: on the host, nothing
// polls.
void Install();

// What only the device does, set by the live model at boot. Each is called from the poll's task.
struct Device {
    bool (*read_mg)(float mg[3]);  // the accelerometer, in mg; false when unread
    bool (*usb)();                 // USB plugged in
    bool (*busy)();                // the card written or formatted, a time sync running: sleep waits
    // Light-sleeps the chip until OK, the panel already asleep and the glass held; returns once awake, false when the
    // sleep could not be entered. Under LVGL's lock, which it keeps throughout.
    bool (*sleep_chip)();
};
void SetDevice(const Device *device);

// One poll at `now_us`, as the task runs it every sleep_rules::kPollMs: reads the accelerometer, then under LVGL's lock
// takes what the presses told, what holds sleep off and USB, and runs the step the clock gives. Takes the lock itself.
void Poll(int64_t now_us);

// The press gate (lvgl_display::SetPressGate): every press and touch is activity; with the panel asleep it wakes it, and
// OK's press is swallowed; with the chip asleep — its wake still being told — every press is. Awake, a press or touch is
// swallowed while a hands-free recording runs, which it ends, and while that recording's save sheet closes itself; on the
// sheet before then it starts the sheet's 5 s again (record::StopOnPress, record::SheetPress; FOLLOUP_UI_PORT §20). From any task.
bool OnPress(lvgl_display::Press press);

}  // namespace folloup::auto_sleep
