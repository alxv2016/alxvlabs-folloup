// The status bar: the device's own state on every screen — the clock at the left; at the right, left to right, the Gemini star
// while Gemini is ready, the Wi-Fi glyph, the battery glyph and its percentage, and left of them all the power mark once the
// power-off dialog's Ok is chosen, or, in the same place, the sleep mark while auto-sleep has the panel asleep — never both, the
// power mark winning (DESIGN → Layout → Regions). It stands on `chrome`
// (the staggered eighth) with no title and no rule, and every word and glyph carries the keyline. It is no control: no stop, no press.

#pragma once

#include <cstdint>

#include "lvgl.h"

namespace widgets {

enum class WifiState : uint8_t { kConnected, kNotConnected, kOff, kPhoneSetup };

// What the bar says. Connecting is "not connected" and an unknown battery the empty glyph: no art for either.
struct DeviceStatus {
    const char *clock = nullptr;      // "10:42 AM"; nullptr while the clock is not set: "--:--". Copied.
    WifiState wifi = WifiState::kNotConnected;
    bool gemini_ready = false;        // the star shows only while ready
    int battery_percent = -1;         // 0 to 100, or -1 unknown: "--%" and the empty glyph
    bool charging = false;            // the glyph with its bolt
    bool powering_off = false;        // the power mark shows: power-off's Ok was chosen and the board is turning off
    bool asleep = false;              // the sleep mark shows: auto-sleep has put the panel to sleep (FOLLOUP_APP §19)
};

// A bar `spacing.status-bar` high and as wide as its parent, in the parent's flow, `spacing.md` in at either side. Empty until
// SetStatusBar.
lv_obj_t *MakeStatusBar(lv_obj_t *parent);
// The lock screen's row (DESIGN → Components → The kit → Status bar; FOLLOUP_APP §19, The lock screen): the bar with no `chrome` band and no clock — the right group alone, the
// star, the Wi-Fi glyph, the battery and its percentage, and left of them the sleep or power mark, on the white of the glass at the bar's places and height. The earlier firmware's
// lock row had no clock, since the lock screen says the time itself. Set like any bar, by SetStatusBar and SetStatusBars.
lv_obj_t *MakeStatusRow(lv_obj_t *parent);
// Words and glyphs placed right to left by their ink: the percentage, then the battery, Wi-Fi and star each `spacing.step-gap`
// from the next ink (the power mark or the sleep mark last, at the far left), each centred on the bar's height. One partial refresh when it changes a screen already drawn.
void SetStatusBar(lv_obj_t *bar, const DeviceStatus &status);
// Sets every status bar LVGL holds to `status`, for what changes with no press — the clock on the minute
// (`motion.clock-tick`), the battery: the bar of the screen on top redraws in that one partial refresh, and a
// covered screen's is right when it shows (DESIGN → Layout → Regions). Call it only when something changed: setting
// a bar draws it. Under the LVGL lock.
void SetStatusBars(const DeviceStatus &status);
// The clock's accessible name: "Time not set" while it shows "--:--", else the time it shows. Kept on the clock for a tool and never drawn — the device has no screen reader.
const char *StatusBarClockName(lv_obj_t *bar);

}  // namespace widgets
