#include "footer.h"

#include <cstddef>

#include "design_tokens.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "sticky.h"
#include "ui.h"

namespace folloup {
namespace {

using widgets::IconAction;
using widgets::NavItem;

// Settings, Wi-Fi and Time replace what is above Home, so they never stack. Settings goes to its route once it is registered (FOLLOUP_UI_PORT §15); a footer built where it is not is a stop
// that ticks and opens nothing, and so for Wi-Fi and Time.
void OpenSettings(lv_event_t *)
{
    if (router::FindRoute("settings") != nullptr) {
        router::GoToRoute("settings");
    }
}

// Wi-Fi goes to its route once it is registered (FOLLOUP_UI_PORT §16), as Settings does.
void OpenWifi(lv_event_t *)
{
    if (router::FindRoute("settings.wifi") != nullptr) {
        router::GoToRoute("settings.wifi");
    }
}

// Time goes to its route once it is registered (FOLLOUP_UI_PORT §17), as Settings and Wi-Fi do. The hardware test is no tile's: the bench console reaches it (FOLLOUP_UI_PORT §6).
void OpenTime(lv_event_t *)
{
    if (router::FindRoute("settings.time") != nullptr) {
        router::GoToRoute("settings.time");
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
    {IconAction::kSettings, "Settings", OpenSettings, nullptr},
    {IconAction::kWifi, "Wi-Fi", OpenWifi, nullptr},
    {IconAction::kTime, "Time", OpenTime, nullptr},
    {IconAction::kSticky, "Sticky", OnSticky, nullptr},
    {IconAction::kHome, "Home", OnHome, nullptr},
};

// The footers that stand, each with the mic state its screen says is true: the root and the screens above it, and room for one more. A recording runs over every screen, so
// its black tile is drawn on each footer, and a footer made while it runs is made with it (FOLLOUP_UI_PORT §14). A footer that goes leaves its place.
constexpr size_t kFooters = router::kMaxDepth + 2;
struct Standing {
    lv_obj_t *footer;
    widgets::MicState base;
};
Standing s_footers[kFooters] = {};
bool s_recording = false;

// What the mic shows: the recording's tile over a ready mic. With no card recording cannot happen, and the slashed mic says so.
widgets::MicState Shown(widgets::MicState base)
{
    return s_recording && base == widgets::MicState::kReady ? widgets::MicState::kRecording : base;
}

Standing *Find(lv_obj_t *footer)
{
    for (Standing &standing : s_footers) {
        if (standing.footer == footer) {
            return &standing;
        }
    }
    return nullptr;
}

void OnFooterDelete(lv_event_t *e)
{
    if (Standing *standing = Find(lv_event_get_target_obj(e)); standing != nullptr) {
        *standing = {};
    }
}

}  // namespace

lv_obj_t *MakeFooter(lv_obj_t *screen, Here here)
{
    lv_obj_t *footer = widgets::MakeNavFooter(screen, kItems, static_cast<int>(here));
    if (Standing *free = Find(nullptr); free != nullptr) {
        *free = {footer, widgets::MicState::kReady};
        lv_obj_add_event_cb(footer, OnFooterDelete, LV_EVENT_DELETE, nullptr);
    }
    widgets::SetNavFooterMic(footer, Shown(widgets::MicState::kReady));
    return footer;
}

lv_obj_t *MakeTitle(lv_obj_t *screen, const char *words)
{
    lv_obj_t *title = ui::NewLine(screen, ui::Type::kHeadline, words);
    lv_obj_add_flag(title, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(title, design_tokens::kSpacingMd, design_tokens::kSpacingStatusBar + design_tokens::kSpacingMd);
    return title;
}

lv_obj_t *MakeFooterAtFoot(lv_obj_t *screen, Here here)
{
    lv_obj_t *spacer = lv_obj_create(screen);
    lv_obj_remove_style_all(spacer);
    lv_obj_set_scrollable(spacer, false);
    lv_obj_set_clickable(spacer, false);
    lv_obj_set_width(spacer, lv_pct(100));
    lv_obj_set_flex_grow(spacer, 1);
    return MakeFooter(screen, here);
}

void SetFooterMic(lv_obj_t *footer, widgets::MicState state)
{
    if (Standing *standing = Find(footer); standing != nullptr) {
        standing->base = state;
    }
    widgets::SetNavFooterMic(footer, Shown(state));
}

void SetRecordingMic(bool recording)
{
    s_recording = recording;
    for (const Standing &standing : s_footers) {
        if (standing.footer != nullptr) {
            widgets::SetNavFooterMic(standing.footer, Shown(standing.base));
        }
    }
}

}  // namespace folloup
