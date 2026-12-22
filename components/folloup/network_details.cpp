#include "network_details.h"

#include <cstdio>
#include <cstring>

#include "card.h"
#include "design_tokens.h"
#include "footer.h"
#include "news.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/dialog.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"

namespace folloup::network_details {
namespace dt = design_tokens;

namespace {

// The words only this page says (network_details_ux1's string table). A curly apostrophe is \xE2\x80\x99.
constexpr const char *kTitle = "Network details";
constexpr const char *kBack = "Back";
constexpr const char *kForget = "Forget";
constexpr const char *kAskTitle = "Forget this network?";
constexpr const char *kAskMessage = "You\xE2\x80\x99ll need its password to join again.";
constexpr const char *kTheNetwork = "the network";
constexpr const char *kFactNames[kFactCount] = {"Network", "Status", "Signal", "IP address", "Subnet mask"};
constexpr const char *kConnected = "Connected";
constexpr const char *kNotConnected = "Not connected";
constexpr const char *kWifiOff = "Wi-Fi is off";
// The error toast's sentence is its before and its after round the network's name; a name that takes the toast past three lines is "the network", as the Wi-Fi screen's toasts do.
constexpr const char *kNotForgottenBefore = "Couldn\xE2\x80\x99t forget ";
constexpr const char *kNotForgottenAfter = ". Try again.";

// The measures, the Wi-Fi screen's: the title `lg` under the status bar at the column's x; the facts `lg` under the title; Back and Forget on Scan and Connect's row, `step-gap` apart,
// `xl` over the footer's tiles.
constexpr int32_t kColumnX = dt::kSpacingEdge;
constexpr int32_t kColumnW = dt::kSpacingContent;
constexpr int32_t kTitleY = dt::kSpacingStatusBar + dt::kSpacingLg;
constexpr int32_t kTilesTop = kGlassH - dt::kSpacingFooter + (dt::kSpacingFooter - dt::kSpacingTarget) / 2;
constexpr int32_t kButtonY = kTilesTop - dt::kSpacingXl - dt::kSpacingTarget;
constexpr int32_t kButtonW = (kColumnW - dt::kSpacingStepGap) / 2;
constexpr int kNameBytes = 40;  // an SSID is at most 32 bytes
constexpr int kSentenceLines = 2;

static_assert(kTitleY == 68 && kButtonY == 624 && kButtonW == 210, "the page stands where the draft puts it");

struct State {
    Parts p;
    char ssid[kNameBytes] = {};  // the network the page opened with: it stays when the network drops
};
State s;

void OnRootDelete(lv_event_t *e)
{
    if (lv_event_get_target_obj(e) == s.p.root) {
        s = State{};
    }
}

const char *SignalWords(int bars)
{
    return bars >= 3 ? "Strong" : bars == 2 ? "Fair" : bars == 1 ? "Weak" : "Very weak";
}

// A fact's value, or the row gone: set only when it differs, so a model change that moves nothing here redraws nothing.
void SetFact(int fact, const char *value, bool shown)
{
    lv_obj_t *row = s.p.rows[fact];
    lv_obj_t *words = lv_obj_get_child(row, 1);
    if (std::strcmp(lv_label_get_text(words), value) != 0) {
        lv_label_set_text(words, value);
    }
    if (lv_obj_has_flag(row, LV_OBJ_FLAG_HIDDEN) == shown) {
        lv_obj_set_hidden(row, !shown);
    }
}

// The rows for what the model says: with no connection a signal or an address would be stale, so the three go and the name and the status stay.
void ShowFacts(const WifiData &data)
{
    // Joined to this page's network: another network in use is no signal or address of this one.
    const bool joined = data.wifi && data.in_use >= 0 && data.in_use < data.count &&
                        std::strcmp(data.networks[data.in_use].ssid, s.ssid) == 0;
    SetFact(kNetwork, s.ssid, true);
    SetFact(kStatus, !data.wifi ? kWifiOff : joined ? kConnected : kNotConnected, true);
    SetFact(kSignal, joined ? SignalWords(data.networks[data.in_use].signal) : "", joined);
    SetFact(kIpAddress, joined && data.ip_address != nullptr ? data.ip_address : "", joined);
    SetFact(kSubnetMask, joined && data.netmask != nullptr ? data.netmask : "", joined);
}

// The error toast over Back and Forget's foot, which it covers whole (kFootButtonToastLowest). The sentence keeps two lines, as the draft draws it: a name that takes it to a third
// (the longest, 32 bytes) is "the network".
void SayNotForgotten()
{
    char words[160];
    std::snprintf(words, sizeof words, "%s%s%s", kNotForgottenBefore, s.ssid, kNotForgottenAfter);
    if (widgets::ToastLinesFor(words) > kSentenceLines) {
        std::snprintf(words, sizeof words, "%s%s%s", kNotForgottenBefore, kTheNetwork, kNotForgottenAfter);
    }
    ShowNews(s.p.root, widgets::ToastKind::kError, words, kFootButtonToastLowest);
}

// The dialog answered. Cancel keeps the network and the page. Forget leaves the network and drops its saved password: when the logic takes it the page pops to the list, which tells
// "Forgot <name>"; when it does not, the page stays and says so.
void OnAsked(bool accepted, void *)
{
    if (!accepted || s.p.root == nullptr) {
        return;
    }
    if (Forget(s.ssid)) {
        router::Pop();
    } else {
        SayNotForgotten();
    }
}

void OnBack(lv_event_t *)
{
    if (s.p.root != nullptr) {
        router::Pop();
    }
}

void OnForget(lv_event_t *)
{
    widgets::DialogConfig config{};
    config.title = kAskTitle;
    config.message = kAskMessage;
    config.action = kForget;
    config.cancel = nullptr;  // "Cancel"
    config.destructive = true;  // it opens with focus on Cancel
    config.done = OnAsked;
    widgets::OpenDialog(config);
}

lv_obj_t *Button(lv_obj_t *page, const char *words, widgets::ButtonVariant variant, int32_t x, lv_event_cb_t on_click)
{
    lv_obj_t *button = widgets::MakeButton(page, words, variant, kButtonW);
    lv_obj_add_flag(button, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(button, x, kButtonY);
    lv_obj_add_event_cb(button, on_click, LV_EVENT_CLICKED, nullptr);
    return button;
}

void Create(lv_obj_t *root, lv_group_t *, void *)
{
    const WifiData &data = Wifi();
    s = State{};
    s.p.root = root;
    std::snprintf(s.ssid, sizeof s.ssid, "%s", data.in_use >= 0 && data.in_use < data.count ? data.networks[data.in_use].ssid : "");
    ui::StyleScreen(root);
    lv_obj_add_event_cb(root, OnRootDelete, LV_EVENT_DELETE, nullptr);
    s.p.bar = widgets::MakeStatusBar(root);
    s.p.title = ui::NewLine(root, ui::Type::kHeadline, kTitle);
    lv_obj_add_flag(s.p.title, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(s.p.title, kColumnX, kTitleY);
    lv_obj_update_layout(root);

    s.p.facts = card::Plain(root);
    lv_obj_add_flag(s.p.facts, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_size(s.p.facts, kColumnW, LV_SIZE_CONTENT);
    lv_obj_set_pos(s.p.facts, kColumnX, lv_obj_get_y(s.p.title) + lv_obj_get_height(s.p.title) + dt::kSpacingLg);
    lv_obj_set_flex_flow(s.p.facts, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s.p.facts, 0, 0);
    for (int i = 0; i < kFactCount; ++i) {
        s.p.rows[i] = widgets::MakeDetailRow(s.p.facts, kFactNames[i], "").root;
    }

    s.p.back = Button(root, kBack, widgets::ButtonVariant::kOutline, kColumnX, OnBack);
    s.p.forget = Button(root, kForget, widgets::ButtonVariant::kAction, kColumnX + kButtonW + dt::kSpacingStepGap, OnForget);
    s.p.footer = MakeFooterAtFoot(root, Here::kNone);
    widgets::SetStatusBar(s.p.bar, Status());
    ShowFacts(data);
    lv_group_focus_obj(s.p.back);  // the page opens on Back, with no ring until a key is pressed
}

}  // namespace

std::unique_ptr<router::Screen> Make()
{
    const WifiData &data = Wifi();
    if (data.in_use < 0 || data.in_use >= data.count) {
        return nullptr;
    }
    return router::MakeScreen(Create);
}

void Apply(const WifiData &data, const widgets::DeviceStatus &status)
{
    if (s.p.root == nullptr) {
        return;
    }
    widgets::SetStatusBar(s.p.bar, status);
    ShowFacts(data);
}

Parts PartsNow()
{
    return s.p;
}

lv_obj_t *Root()
{
    return s.p.root;
}

}  // namespace folloup::network_details
