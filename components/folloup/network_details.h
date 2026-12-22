// Network details: the page the Wi-Fi list opens on the network in use (FOLLOUP_UI_PORT §16, network_details_mock2). The title "Network details"; five facts, each a name over its
// value — Network (the name it opened with), Status, Signal, IP address and Subnet mask — which change in place and silently as the model does and are never focused; Back and
// Forget at the Wi-Fi screen's Scan and Connect row; and the global footer. A dropped network keeps Network and Status and loses the other three, and Wi-Fi off reads "Wi-Fi is off".
// Forget asks first in the kit's Dialog, opening on Cancel; a Forget the logic takes pops to the list, which tells it, and one it refuses stays here with the error toast.

#pragma once

#include <memory>

#include "lvgl.h"
#include "mock_model.h"
#include "router/screen.h"

namespace folloup::network_details {

// The route's factory (`settings.wifi.network`): the screen, built when the Wi-Fi list pushes it. It names the network in use as it is now, and is refused (nullptr, nothing on the
// glass changes) when none is in use.
std::unique_ptr<router::Screen> Make();
// Shows `data` and `status` in place. No toast, no sound. Does nothing when the page is not up; the Wi-Fi screen under it forwards each of its own applies here.
void Apply(const WifiData &data, const widgets::DeviceStatus &status);

// The five facts, in the order the page shows them.
inline constexpr int kFactCount = 5;
enum Fact : int { kNetwork, kStatus, kSignal, kIpAddress, kSubnetMask };

// What the screen holds, for the tests: nullptrs while it is not up.
struct Parts {
    lv_obj_t *root = nullptr;
    lv_obj_t *bar = nullptr;
    lv_obj_t *title = nullptr;
    lv_obj_t *facts = nullptr;                  // the column the five rows stand in
    lv_obj_t *rows[kFactCount] = {};            // each detail row's root, child 0 its name and child 1 its value
    lv_obj_t *back = nullptr, *forget = nullptr;
    lv_obj_t *footer = nullptr;
};
Parts PartsNow();
// The screen's root, nullptr while it is not up.
lv_obj_t *Root();

}  // namespace folloup::network_details
