// Wi-Fi: the earlier firmware's page on the kit, over the mock model (FOLLOUP_UI_PORT §5, §16). The title, the networks a page of five — each a one-line row, the one in use marked by its
// check — or, when none is listed, the empty block that says why; the count under the list; Scan, and Connect or Disconnect for the chosen network; and the global footer, whose Wi-Fi
// tile is its own. Choosing a secured network opens the kit's keyboard with the password input and its Connect joins at once; an open one is chosen with no keyboard, and Connect joins
// it. A join and a Disconnect are told as the kit's Toast.

#pragma once

#include <memory>

#include "lvgl.h"
#include "mock_model.h"
#include "router/screen.h"
#include "widgets/list_view.h"
#include "widgets/text_input.h"

namespace folloup::wifi {

// The route's factory (`settings.wifi`): the screen, built when it is pushed or the footer's Wi-Fi tile goes to it.
std::unique_ptr<router::Screen> Make();
// Shows `data` and `status` in place — a variant switch, a scan, a join and its outcome, a Disconnect. A join's news is told once for each change of `data.connect.generation`, an outcome
// only once in all (the model's `told`), a wait whenever the screen is built while it lasts, and a Disconnect once for each of its generation. Does nothing when the screen is not up.
void Apply(const WifiData &data, const widgets::DeviceStatus &status);

// What the screen holds, for the tests: nullptrs while it is not up.
struct Parts {
    lv_obj_t *root = nullptr;
    lv_obj_t *bar = nullptr;
    lv_obj_t *title = nullptr;
    lv_obj_t *host = nullptr;            // the glass wide, from the list's top, holding the list view
    widgets::ListView list{};
    lv_obj_t *rows[kMaxListedNetworks] = {};
    int row_count = 0;
    lv_obj_t *empty = nullptr;           // the empty block: the glyph over the line that says why nothing is listed; hidden while networks are
    lv_obj_t *count = nullptr;           // "6 networks found", only with rows listed, no scan running and no toast up
    lv_obj_t *scan = nullptr, *connect = nullptr;
    lv_obj_t *footer = nullptr;
};
Parts PartsNow();
// The screen's root, nullptr while it is not up.
lv_obj_t *Root();
// The index of the chosen network (the inverted row), or -1 when none is listed.
int Chosen();
// The password input of the keyboard a secured network opened, for a test; empty field while none is open.
widgets::TextInput *Input();

}  // namespace folloup::wifi
