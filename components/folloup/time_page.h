// Time: the earlier firmware's page on the kit, over the model (FOLLOUP_UI_PORT §5, §17). A time zone in a dropdown, the rollers' hour, minute, AM or PM over month, day and year, Sync and Save
// side by side, and the global footer, whose Time tile is its own. Save keeps a picked zone and, when a roller was edited, the rollers' time, with Wi-Fi or without; Sync keeps a picked zone and asks the network
// for the time, and is disabled with no network joined (the person, 2026-12-25). The save and the sync are told as the kit's Toast. While a sync runs both buttons are disabled.

#pragma once

#include <cstddef>
#include <memory>

#include "lvgl.h"
#include "model.h"
#include "router/screen.h"
#include "widgets/dropdown.h"
#include "widgets/roller.h"

namespace folloup::time_page {

// The route's factory (`settings.time`): the screen, built when it is pushed or the footer's Time tile goes to it.
std::unique_ptr<router::Screen> Make();
// Shows `data` and `status` in place — a Save and its outcome, a sync's outcome, the network's time. A save's and a sync's news is told once for each change of its
// `generation`, an outcome only once in all (the model's `told`), a sync's wait whenever the screen is built while it lasts. Sync follows `data.connected`: enabled while a network is joined, and
// disabled when it is lost or none is joined, in the same pass as the status bar's Wi-Fi glyph. The rollers follow `data.clock` when its revision changed, except
// where the person has edited and not saved, and a roller that is open. When `page_revision` changed, the setup page set the zone or the clock: the zone's field follows unless a zone was
// picked, and the rollers unless a roller kept a change, each on its own (FOLLOUP_UI_PORT §17). Does nothing when the screen is not up.
void Apply(const TimeData &data, const widgets::DeviceStatus &status);

// What the screen holds, for the tests: nullptrs while it is not up.
struct Parts {
    lv_obj_t *root = nullptr;
    lv_obj_t *bar = nullptr;
    lv_obj_t *title = nullptr;
    widgets::Dropdown *zone = nullptr;
    lv_obj_t *time_row = nullptr, *date_row = nullptr;  // the two rows of three rollers, each the column wide
    widgets::Roller hour{}, minute{}, meridiem{}, month{}, day{}, year{};
    lv_obj_t *sync = nullptr;  // the outline button beside Save, half the column each
    lv_obj_t *save = nullptr;
    lv_obj_t *footer = nullptr;
};
Parts PartsNow();
// The screen's root, nullptr while it is not up.
lv_obj_t *Root();

// The accessible name of one of the screen's controls — "Time zone, Pacific Time", "Hour, 9", "AM or PM, PM", "Month, November", "Sync time", "Save time" — written to `out`; empty for any other object.
// Kept for a tool and never drawn: the device has no screen reader (`time_strings2.md`).
const char *AccessibleName(lv_obj_t *control, char *out, size_t size);

}  // namespace folloup::time_page
