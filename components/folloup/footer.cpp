#include "footer.h"

#include "design_tokens.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "sticky.h"
#include "ui.h"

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

lv_obj_t *MakeTitle(lv_obj_t *screen, const char *words)
{
    lv_obj_t *title = ui::NewLine(screen, ui::Type::kHeadline, words);
    lv_obj_add_flag(title, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(title, design_tokens::kSpacingMd, design_tokens::kSpacingStatusBar + design_tokens::kSpacingMd);
    return title;
}

lv_obj_t *MakeFooterAtFoot(lv_obj_t *screen)
{
    lv_obj_t *spacer = lv_obj_create(screen);
    lv_obj_remove_style_all(spacer);
    lv_obj_set_scrollable(spacer, false);
    lv_obj_set_clickable(spacer, false);
    lv_obj_set_width(spacer, lv_pct(100));
    lv_obj_set_flex_grow(spacer, 1);
    return MakeFooter(screen, Here::kNone);
}

void SetFooterMic(lv_obj_t *footer, widgets::MicState state)
{
    widgets::SetNavFooterMic(footer, state);
}

}  // namespace folloup
