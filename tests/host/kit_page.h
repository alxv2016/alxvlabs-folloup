// The UI kit page, a host fixture: every widget of DESIGN.md's kit, live, on one page, for the screen audit and the ui-designer
// (FOLLOUP_UI_PORT §6). No firmware builds it; it left the device with the hardware test (FOLLOUP_UI_PORT §19, slice 7).
#pragma once

#include "esp_err.h"

namespace kit_page {

// Adds the routes `kit`, the kit page, and `kit.status`, a screen whose title has the status line under it. Once, after
// router::Init().
esp_err_t AddRoutes();

}  // namespace kit_page
