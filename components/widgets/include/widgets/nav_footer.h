// The global footer: the mic as a status glyph at the left, and the global navigation at the right — five `nav-tile`s (icon buttons
// on `chrome`), Settings, Wi-Fi, Time, Sticky and Home, `spacing.sm` apart (DESIGN → Layout → Regions, Exceptions → The global footer's tiles). On
// every screen but Welcome; a screen's own action buttons stand in its content above it.

#pragma once

#include <cstddef>
#include <cstdint>

#include "lvgl.h"
#include "widgets/glyph.h"

namespace widgets {

// One tile: the glyph its action names, its words (the button's name, which the host tests read), and what a press
// does.
struct NavItem {
    IconAction action;
    const char *words;       // a literal: kept by pointer
    lv_event_cb_t on_click;  // LV_EVENT_CLICKED; nullptr: a stop that only ticks
    void *user;
};
inline constexpr size_t kNavItems = 5;

// The mic indicator, by what is true: ready is the plain microphone, recording a black tile with the microphone in white, and
// unavailable — recording cannot happen: no SD card — the slashed one; muted — Settings' Mic is off — is the same slashed one, with
// its own name. It is a status, never a stop: no focus, no press, no hit.
enum class MicState : uint8_t { kReady, kRecording, kUnavailable, kMuted };

// A footer `spacing.footer` high and as wide as its parent. The mic stands in a `spacing.target` box at `spacing.md` from the left,
// centred by its ink; the five tiles, each `spacing.target`, stand `spacing.sm` apart ending `spacing.md` from the right, at fixed
// places, so the drawing order never moves one. They join the focus group in order, Settings first; `here` is the index of the tile
// of the screen this footer is on (-1 for none), whose press only ticks. Rings stand out to the glass.
lv_obj_t *MakeNavFooter(lv_obj_t *parent, const NavItem (&items)[kNavItems], int here);
// The mic's state; one partial refresh of the mic's box. The recording tile is the kit's 64 px icon-button tile, `rounded.lg` and `surface-chosen`, in the mic's own place.
void SetNavFooterMic(lv_obj_t *footer, MicState state);
// The mic's accessible name for each state — "Ready to record", "Recording", "Can’t record: no SD card", "Can’t record: mic is off" — kept on the mic for a tool and never drawn (the device has no
// screen reader). NavFooterMicName reads the one the footer's mic carries now.
const char *MicName(MicState state);
const char *NavFooterMicName(lv_obj_t *footer);
// The tile at `index` (0 to kNavItems - 1, Settings first), the stop a screen marks or a test presses; nullptr past them.
lv_obj_t *NavFooterTile(lv_obj_t *footer, size_t index);

}  // namespace widgets
