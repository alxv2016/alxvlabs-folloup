#include "footer.h"

#include "lvgl_display.h"
#include "router/router.h"
#include "sticky.h"

namespace folloup {
namespace {

using widgets::IconAction;
using widgets::NavItem;

// Settings, Wi-Fi and Time replace what is above Home, so they never stack; until step 3 of the port builds those screens, each opens
// the hardware test's list, the one screen there is. TEMPORARY — FOLLOUP_UI_PORT §6: each becomes
// `GoToRoute("settings" | "settings.wifi" | "settings.time")` as its screen lands.
void OpenSettingsStandIn(lv_event_t *)
{
    if (router::FindRoute("hw") != nullptr) {
        router::GoToRoute("hw");
    }
}

// Home pops every screen above the root at once; pressed on Home itself it is a manual clear of the glass: a full refresh
// (DESIGN → Motion → Refresh).
void OnHome(lv_event_t *)
{
    if (router::Depth() > 1) {
        router::PopToRoot();
    } else {
        lvgl_display::RequestFull();
    }
}

// Sticky opens its overlay over the screen the footer is on (FOLLOUP_UI_PORT §8).
void OnSticky(lv_event_t *)
{
    sticky::Open();
}

constexpr NavItem kItems[widgets::kNavItems] = {
    {IconAction::kSettings, "Settings", OpenSettingsStandIn, nullptr},
    {IconAction::kWifi, "Wi-Fi", OpenSettingsStandIn, nullptr},
    {IconAction::kTime, "Time", OpenSettingsStandIn, nullptr},
    {IconAction::kSticky, "Sticky", OnSticky, nullptr},
    {IconAction::kHome, "Home", OnHome, nullptr},
};

}  // namespace

lv_obj_t *MakeFooter(lv_obj_t *screen, Here here)
{
    return widgets::MakeNavFooter(screen, kItems, static_cast<int>(here));
}

void SetFooterMic(lv_obj_t *footer, widgets::MicState state)
{
    widgets::SetNavFooterMic(footer, state);
}

}  // namespace folloup
