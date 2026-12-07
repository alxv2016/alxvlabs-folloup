// Time: the earlier firmware's page on the kit, over the mock model (FOLLOUP_UI_PORT §5, §17). A time zone in a dropdown, the rollers' hour, minute, AM or PM over month, day and year, Save,
// and the global footer, whose Time tile is its own. Save keeps the zone and, with no Wi-Fi, the rollers' time; with Wi-Fi connected it asks the network for the time. The save and the sync
// are told as the kit's Toast. While Wi-Fi is connected the rollers follow the network's time.

#pragma once

#include <cstddef>
#include <memory>

#include "lvgl.h"
#include "mock_model.h"
#include "router/screen.h"
#include "widgets/dropdown.h"
#include "widgets/roller.h"

namespace folloup::time_page {

// The route's factory (`settings.time`): the screen, built when it is pushed or the footer's Time tile goes to it.
std::unique_ptr<router::Screen> Make();
// Shows `data` and `status` in place — a variant switch, a Save and its outcome, a sync's outcome, the network's time. A save's and a sync's news is told once for each change of its
// `generation`, an outcome only once in all (the model's `told`), a sync's wait whenever the screen is built while it lasts. The rollers follow `data.clock` when its revision changed, except
// where the person has edited and not saved, and a roller that is open. Does nothing when the screen is not up.
void Apply(const TimeData &data, const widgets::DeviceStatus &status);

// What the screen holds, for the tests: nullptrs while it is not up.
struct Parts {
    lv_obj_t *root = nullptr;
    lv_obj_t *bar = nullptr;
    lv_obj_t *title = nullptr;
    widgets::Dropdown *zone = nullptr;
    lv_obj_t *time_row = nullptr, *date_row = nullptr;  // the two rows of three rollers, each the column wide
    widgets::Roller hour{}, minute{}, meridiem{}, month{}, day{}, year{};
    lv_obj_t *save = nullptr;
    lv_obj_t *footer = nullptr;
};
Parts PartsNow();
// The screen's root, nullptr while it is not up.
lv_obj_t *Root();

// The accessible name of one of the screen's controls — "Time zone, Pacific Time", "Hour, 9", "AM or PM, PM", "Month, November", "Save time" — written to `out`; empty for any other object.
// Kept for a tool and never drawn: the device has no screen reader (`time_strings2.md`).
const char *AccessibleName(lv_obj_t *control, char *out, size_t size);

}  // namespace folloup::time_page
