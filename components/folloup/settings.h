// Settings: the earlier firmware's page on the kit, over the mock model (FOLLOUP_UI_PORT §3, §15). One page: the title, the Network group (the Wi-Fi and Access point toggles, and under the access
// point's row the network to join and the setup page's address while it is on), the Storage group (the SD card's status, Format SD and Setup guide), and the global footer, whose Settings tile is its
// own. Format SD asks first, and its outcome comes as the kit's Toast.

#pragma once

#include <memory>

#include "lvgl.h"
#include "mock_model.h"
#include "router/screen.h"
#include "widgets/progress_bar.h"
#include "widgets/toggle_row.h"

namespace folloup::settings {

// The route's factory (`settings`): the screen, built when it is pushed or the footer's Settings tile goes to it.
std::unique_ptr<router::Screen> Make();
// Shows `data` and `status` in place — a variant switch, a toggle flipped, a format's start and its outcome. A format's news is told once for each change of `data.format.generation`, an outcome only
// once in all (the model's `told`), and a wait whenever the screen is built while it lasts. Does nothing when the screen is not up.
void Apply(const SettingsData &data, const widgets::DeviceStatus &status);

// The Format SD dialog: for the tests.
void OpenFormatDialog();

// What the screen holds, for the tests: nullptrs while it is not up.
struct Parts {
    lv_obj_t *root = nullptr;
    lv_obj_t *bar = nullptr;
    lv_obj_t *title = nullptr;
    lv_obj_t *page = nullptr;           // the page's holder, the glass wide from the title's foot to the footer's top
    lv_obj_t *h_network = nullptr, *h_storage = nullptr;
    widgets::ToggleRow wifi{}, access_point{};
    lv_obj_t *rule = nullptr;           // the hairline between the two toggle rows
    lv_obj_t *description = nullptr;    // the access point's network and address, its own block under the row; hidden while the access point is off
    lv_obj_t *sd_icon = nullptr;
    widgets::ProgressBar sd_bar{};
    lv_obj_t *sd_label = nullptr, *sd_free = nullptr;
    lv_obj_t *format = nullptr, *setup_guide = nullptr;
    lv_obj_t *footer = nullptr;
};
Parts PartsNow();
// The screen's root, nullptr while it is not up.
lv_obj_t *Root();

}  // namespace folloup::settings
