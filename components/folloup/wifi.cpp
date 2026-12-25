#include "wifi.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "card.h"
#include "design_tokens.h"
#include "footer.h"
#include "lvgl_display.h"
#include "network_details.h"
#include "news.h"
#include "request_button.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"

namespace folloup::wifi {
namespace dt = design_tokens;

namespace {

// The words only the Wi-Fi screen says: `wifi_strings1.md` with `wifi_strings2.md` over it (FOLLOUP_UI_PORT §5, §16). A curly apostrophe is \xE2\x80\x99 and the ellipsis \xE2\x80\xA6.
constexpr const char *kTitle = "Wi-Fi";
constexpr const char *kScan = "Scan";
constexpr const char *kConnect = "Connect";
constexpr const char *kDisconnect = "Disconnect";
constexpr const char *kScanning = "Scanning for networks\xE2\x80\xA6";
constexpr const char *kNoneFound = "No networks found";
constexpr const char *kScanFailed = "Couldn\xE2\x80\x99t scan for networks. Try again.";
constexpr const char *kWifiOff = "Wi-Fi is off. Turn it on in Settings.";
constexpr const char *kPasswordTitle = "Wi-Fi password";  // the keyboard's title for a name too long for it
constexpr const char *kTheNetwork = "the network";
// A toast's sentence is its before and its after round the network's name; a name that would take the toast past its three lines is "the network".
struct Sentence {
    const char *before;
    const char *after;
};
constexpr Sentence kJoining = {"Connecting to ", "\xE2\x80\xA6"};
constexpr Sentence kJoined = {"Connected to ", ""};
constexpr Sentence kRefused = {"Couldn\xE2\x80\x99t connect to ", ". Check the password."};
constexpr Sentence kNotFound = {"Couldn\xE2\x80\x99t find ", ". Scan again."};
constexpr Sentence kNotJoined = {"Couldn\xE2\x80\x99t connect to ", ". Try again."};
constexpr Sentence kLeft = {"Disconnected from ", ""};
constexpr Sentence kForgot = {"Forgot ", ""};  // the network details page's Forget, told here once the page has popped
constexpr const char *kNetworkRoute = "settings.wifi.network";

// The page is the earlier firmware's, in the draft's measures (wifi_mock3, wifi_mock4): the title `lg` under the status bar at the column's x; the list `lg` under it, the rows
// `ring's reach` further in, five a page; the count `step-gap` under the band; Scan and Connect anchored `xl` over the footer's tiles, `step-gap` apart.
constexpr int32_t kColumnX = widgets::ColumnX(widgets::SideMargin::kEdge);
constexpr int32_t kColumnW = widgets::ColumnW(widgets::SideMargin::kEdge);
constexpr int32_t kRowsPerPage = 5;
constexpr int32_t kReach = dt::kSpacingSm;  // the ring's reach: the list's band is this much wider and taller than its rows
constexpr int32_t kTitleY = widgets::TitleY(widgets::TitleSpot::kColumn);
constexpr int32_t kListY = kTitleY + dt::kTypographyHeadline.line_px + dt::kSpacingLg + kReach;
constexpr int32_t kListH = kRowsPerPage * dt::kSpacingTarget + (kRowsPerPage - 1) * dt::kSpacingMd;
constexpr int32_t kCountY = kListY + kListH + kReach + dt::kSpacingStepGap;
constexpr int32_t kButtonY = widgets::AnchoredButtonY(kGlassH);
constexpr int32_t kButtonW = (kColumnW - dt::kSpacingStepGap) / 2;
constexpr int32_t kPasswordBytes = 72;

static_assert(kTitleY == 68 && kListY == 148 && kListH == 384, "the list stands where the draft puts it: rows from y 148, five a page");
static_assert(kCountY == 552 && kButtonY == 624 && kButtonW == 210, "the count and the buttons stand where the draft puts them");

struct State {
    Parts p;
    bool active = false;           // Wi-Fi is the screen on top: a screen that another covers tells no news, and tells it when it is back (`Enter`)
    bool connect_seen = false;     // this screen has looked at the join's `generation`
    uint32_t connect_generation = 0;
    bool disconnect_seen = false;
    uint32_t disconnect_generation = 0;
    bool built = false;            // the rows stand for `revision`
    uint32_t revision = 0;
    char chosen[40] = {};          // the chosen network's name, kept across a list built again (the earlier firmware keeps the choice by name)
    lv_obj_t *parked = nullptr;    // Scan, where the ring waits while Connect is disabled; the SetButtonOff note
    widgets::TextInput input{};    // the password input in the keyboard's slot, while the keyboard is open
    bool input_open = false;
    bool from_page = false;        // the network details page covers this screen: its pop back is no new opening, so no scan
    char count_words[32] = {};
    bool toast_up = false;         // this screen's toast box stands: the count under it hides, as the empty states hide it; the box's own deletion clears it
};
State s;

void ShowCount(const WifiData &data);

// The toast's box went, by any path: a press, a hold of OK (`ClearToast`), a new toast or the screen; the count shows again. The kit calls no callback for a toast cleared by a
// screen, so the box's deletion is the one word that always comes. A screen being deleted has no root left, and does nothing.
void OnToastBoxDelete(lv_event_t *)
{
    if (s.p.root != nullptr) {
        s.toast_up = false;
        ShowCount(Wifi());
    }
}

// The screen holds the kit's gone callback while it is on top, so a screen that was under it never tells its news here; the count needs nothing from it.
void OnToastGone() {}

void OnRootDelete(lv_event_t *e)
{
    if (lv_event_get_target_obj(e) == s.p.root) {
        widgets::ClearToastGone(OnToastGone);  // only its own: the next screen may have set its callback already
        s = State{};
    }
}

int IndexOfNetwork(const WifiData &data, const char *ssid)
{
    for (int i = 0; i < data.count; ++i) {
        if (std::strcmp(data.networks[i].ssid, ssid) == 0) {
            return i;
        }
    }
    return -1;
}

int ChosenIn(const WifiData &data)
{
    return IndexOfNetwork(data, s.chosen);
}

// The chosen network, as the earlier firmware's coordinator picks it: the one kept, else the one in use, else the first. A screen built while a join is in flight or has just landed
// (the bench's W8 to W10) keeps the network the join is for, which a person had chosen, by name until a scan lists it, for the rest of that visit. A screen built once
// the outcome was told, in a later visit, chooses as at rest.
void PickChosen(const WifiData &data)
{
    int pick = ChosenIn(data);
    const bool join_news = data.connect.phase == ConnectPhase::kStarted || (data.connect.phase != ConnectPhase::kIdle && !data.connect.told);
    if (pick < 0 && join_news && data.connect.ssid != nullptr) {
        pick = IndexOfNetwork(data, data.connect.ssid);
        if (pick < 0) {
            std::snprintf(s.chosen, sizeof s.chosen, "%s", data.connect.ssid);  // not listed yet: kept by name, so the scan that lists it finds it chosen
            return;
        }
    }
    if (pick < 0) {
        pick = data.in_use >= 0 ? data.in_use : data.count > 0 ? 0 : -1;
    }
    std::snprintf(s.chosen, sizeof s.chosen, "%s", pick >= 0 ? data.networks[pick].ssid : "");
}

widgets::NetworkLineSpec SpecOf(const WifiData &data, int i)
{
    const WifiNetwork &n = data.networks[i];
    return {n.ssid, n.secured, n.signal, i == data.in_use, std::strcmp(n.ssid, s.chosen) == 0};
}

// --- The toasts -------------------------------------------------------------------------------------------------------------------------------

// The sentence with the network's name, or with "the network" when the name takes the toast past three lines (the build measures it, as the string table asks).
void Say(widgets::ToastKind kind, const Sentence &sentence, const char *ssid)
{
    char words[160];
    std::snprintf(words, sizeof words, "%s%s%s", sentence.before, ssid, sentence.after);
    if (widgets::ToastLinesFor(words) > widgets::kToastMaxLines) {
        std::snprintf(words, sizeof words, "%s%s%s", sentence.before, kTheNetwork, sentence.after);
    }
    ShowNews(s.p.root, kind, words, kFootButtonToastLowest);  // its foot on Scan and Connect's foot: the toast covers them whole
    // A three-line toast reaches into the count's band, so the count hides and no letter of it shows sliced, until the toast's box goes.
    const widgets::ToastParts toast = widgets::ToastNow();
    if (toast.box != nullptr) {
        lv_obj_remove_event_cb(toast.box, OnToastBoxDelete);  // the same news again keeps its box
        lv_obj_add_event_cb(toast.box, OnToastBoxDelete, LV_EVENT_DELETE, nullptr);
        s.toast_up = true;
        lv_obj_add_flag(s.p.count, LV_OBJ_FLAG_HIDDEN);
    }
}

// The join's news once: a wait shows whenever the screen is built while it lasts; an outcome shows once, the first time any screen is built or open after it.
void TellConnect(const ConnectRequest &request)
{
    const bool outcome = request.phase == ConnectPhase::kSucceeded || request.phase == ConnectPhase::kFailed;
    if (outcome && request.told) {
        return;
    }
    switch (request.phase) {
    case ConnectPhase::kIdle:
        break;
    case ConnectPhase::kStarted:
        Say(widgets::ToastKind::kWait, kJoining, request.ssid);
        break;
    case ConnectPhase::kSucceeded:
        Say(widgets::ToastKind::kDone, kJoined, request.ssid);
        break;
    case ConnectPhase::kFailed:
        Say(widgets::ToastKind::kError, request.failure == ConnectFailure::kPassword ? kRefused : request.failure == ConnectFailure::kNotFound ? kNotFound : kNotJoined, request.ssid);
        break;
    }
    if (outcome) {
        MarkConnectTold();
    }
}

void TellDisconnect(const DisconnectNews &news)
{
    if (news.generation == 0 || news.told) {
        return;
    }
    Say(widgets::ToastKind::kInfo, news.forgot ? kForgot : kLeft, news.ssid);  // info, not success: the person left or forgot a network
    MarkDisconnectTold();
}

// News is told only while Wi-Fi is the screen on top; one that lands under another screen waits for `Enter`, untold.
void Tell(const WifiData &data)
{
    if (!s.connect_seen || data.connect.generation != s.connect_generation) {
        s.connect_seen = true;
        s.connect_generation = data.connect.generation;
        TellConnect(data.connect);
    }
    if (!s.disconnect_seen || data.disconnect.generation != s.disconnect_generation) {
        s.disconnect_seen = true;
        s.disconnect_generation = data.disconnect.generation;
        TellDisconnect(data.disconnect);
    }
}

// --- What a press does ------------------------------------------------------------------------------------------------------------------------

void Wipe(char *text, size_t size)
{
    volatile char *p = text;
    for (size_t i = 0; i < size; ++i) {
        p[i] = 0;
    }
}

// The keyboard has closed: Connect on it joins at once with what was typed, Cancel keeps nothing. The password is handed on and wiped.
void OnPasswordDone(bool accepted, void *)
{
    char password[kPasswordBytes];
    std::snprintf(password, sizeof password, "%s", s.input_open ? widgets::InputText(s.input) : "");
    s.input_open = false;
    if (accepted && s.p.root != nullptr && StartConnect(s.chosen, password)) {
        const WifiData &data = Wifi();
        Apply(data, Status());
    }
    Wipe(password, sizeof password);
}

// The kit's keyboard with the password input in its slot, titled with the network's name.
void OpenPasswordKeyboard()
{
    widgets::KeyboardConfig config{};
    config.title = ui::TextWidth(ui::Type::kLabel, s.chosen) > dt::kSpacingContent ? kPasswordTitle : s.chosen;
    config.min_length = 0;
    config.max_length = 63;
    config.action = kConnect;
    config.done = OnPasswordDone;
    const widgets::Keyboard keyboard = widgets::OpenKeyboard(config);
    if (keyboard.screen == nullptr) {
        return;
    }
    s.input = widgets::MakePasswordInput(keyboard.field_slot, "", dt::kSpacingContent, true);
    s.input_open = true;
    widgets::SetKeyboardTarget(keyboard, widgets::InputKeyboardTarget(s.input));
    widgets::KeyboardJoinField(keyboard, s.input.field, s.input.button);
}

void ShowRows(const WifiData &data)
{
    for (int i = 0; i < s.p.row_count; ++i) {
        widgets::SetNetworkLine(s.p.rows[i], SpecOf(data, i));
    }
}

// Connect, or Disconnect for the network in use; disabled while nothing is listed, the empty block's line its linked reason.
void ShowConnect(const WifiData &data)
{
    const int chosen = ChosenIn(data);
    const bool leave = chosen >= 0 && chosen == data.in_use;
    const bool none = data.count == 0;
    lv_label_set_text(lv_obj_get_child(s.p.connect, 0), leave ? kDisconnect : kConnect);
    SetButtonOff(s.p.connect, none, false, s.p.scan, s.parked, false);
    widgets::LinkDisabledReason(s.p.connect, none ? widgets::EmptyBlockWords(s.p.empty) : nullptr);
}

// A row chosen by OK or a tap: it is the chosen one, a name that pages starts again from its first page, the network in use opens its details page, and a secured network that is not
// the one in use asks for its password.
void OnRow(lv_event_t *e)
{
    const int index = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
    const WifiData &data = Wifi();
    if (s.p.root == nullptr || index >= data.count) {
        return;
    }
    std::snprintf(s.chosen, sizeof s.chosen, "%s", data.networks[index].ssid);
    ShowRows(data);
    ShowConnect(data);
    widgets::RestartNetworkLineName(s.p.rows[index]);
    if (index == data.in_use) {
        s.from_page = router::PushRoute(kNetworkRoute) == ESP_OK;
        return;
    }
    if (data.networks[index].secured) {
        OpenPasswordKeyboard();
    }
}

void OnScan(lv_event_t *)
{
    if (s.p.root != nullptr && StartScan()) {
        const WifiData &data = Wifi();
        Apply(data, Status());
    }
}

// Connect joins the chosen network (the typed password was the keyboard's); on the network in use it is Disconnect. A
// secured network with no password typed joins with the saved one when it is the saved network, and otherwise asks
// for its password again (the person, 2026-12-22); while a join runs, a press does nothing.
void OnConnect(lv_event_t *)
{
    const WifiData &data = Wifi();
    if (s.p.root == nullptr || data.count == 0) {
        return;
    }
    const int chosen = ChosenIn(data);
    if (chosen >= 0 && chosen == data.in_use) {
        Disconnect();
    } else if (chosen >= 0 && data.networks[chosen].secured && data.connect.phase != ConnectPhase::kStarted &&
               !WifiSaved(s.chosen)) {
        OpenPasswordKeyboard();
        return;
    } else if (chosen >= 0) {
        StartConnect(s.chosen, "");
    }
    const WifiData &after = Wifi();
    Apply(after, Status());
}

// --- What the model shows ---------------------------------------------------------------------------------------------------------------------

int IndexInGroup(lv_group_t *group, const lv_obj_t *obj)
{
    const uint32_t n = lv_group_get_obj_count(group);
    for (uint32_t i = 0; i < n; ++i) {
        if (lv_group_get_obj_by_index(group, i) == obj) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

// Rows made after the buttons and the tiles stand at the end of the group; the walk is the rows, Scan, Connect, then the five tiles. A swap keeps the focus on the same object.
void PlaceRows()
{
    lv_group_t *group = s.p.scan != nullptr ? lv_obj_get_group(s.p.scan) : nullptr;
    if (group == nullptr) {
        return;
    }
    for (int i = 0; i < s.p.row_count; ++i) {
        for (int at = IndexInGroup(group, s.p.rows[i]); at > 0 && at - 1 >= IndexInGroup(group, s.p.scan); --at) {
            lv_group_swap_obj(s.p.rows[i], lv_group_get_obj_by_index(group, static_cast<uint32_t>(at - 1)));
        }
    }
}

// The rows for the list the model gives, a page of five at a time. The focus, if it was on a row that goes, lands on the chosen one with the ring it had.
void RebuildRows(const WifiData &data)
{
    // This screen's own group: while the network's page covers it, the display's is the page's, and a row that goes would lose the focus to its neighbour.
    lv_group_t *group = s.p.scan != nullptr ? lv_obj_get_group(s.p.scan) : lvgl_display::Group();
    lv_obj_t *focused = group != nullptr ? lv_group_get_focused(group) : nullptr;
    bool was_row = false, ringed = false;
    for (int i = 0; i < s.p.row_count; ++i) {
        if (s.p.rows[i] == focused) {
            was_row = true;
            ringed = lv_obj_has_state(focused, LV_STATE_FOCUS_KEY);
        }
        lv_obj_delete(s.p.rows[i]);
        s.p.rows[i] = nullptr;
    }
    PickChosen(data);
    s.p.row_count = data.count;
    // A control joins the display's group as it is made, which is the screen on top's: while the network's page covers this one, the new rows move to this screen's own.
    for (int i = 0; i < data.count; ++i) {
        s.p.rows[i] = widgets::MakeNetworkLine(s.p.list.root, kColumnW, SpecOf(data, i), OnRow, reinterpret_cast<void *>(static_cast<intptr_t>(i)));
        if (group != nullptr && group != lvgl_display::Group()) {
            lv_group_remove_obj(s.p.rows[i]);
            lv_group_add_obj(group, s.p.rows[i]);
        }
    }
    widgets::UpdateListView(s.p.list);
    PlaceRows();
    s.built = true;
    s.revision = data.revision;
    // With no row chosen (a scan that heard nothing), the focus goes to Scan, where the screen opens with none listed, not to whichever control LVGL picks next.
    const int chosen = ChosenIn(data);
    lv_obj_t *land = chosen >= 0 ? s.p.rows[chosen] : s.p.scan;
    if (was_row && land != nullptr) {
        if (ringed && group == lvgl_display::Group()) {
            router::Ring(land);
        } else {
            lv_group_focus_obj(land);  // covered, or no ring shown: the focus waits on the control
            // Focusing a control can add the ring when the keys were last read; a focus that had none keeps none.
            if (ringed) {
                lv_obj_add_state(land, LV_STATE_FOCUS_KEY);
            } else {
                lv_obj_remove_state(land, LV_STATE_FOCUS_KEY);
            }
        }
    }
}

const char *ReasonOf(const WifiData &data)
{
    return !data.wifi ? kWifiOff : data.scan == ScanPhase::kRunning ? kScanning : data.scan == ScanPhase::kFailed ? kScanFailed : kNoneFound;
}

// The count shows with rows listed, no scan running (the earlier page's status line is blank while one does) and no toast up.
void ShowCount(const WifiData &data)
{
    if (data.count == 1) {
        std::snprintf(s.count_words, sizeof s.count_words, "1 network found");
    } else {
        std::snprintf(s.count_words, sizeof s.count_words, "%d networks found", data.count);
    }
    lv_label_set_text(s.p.count, s.count_words);
    const bool show = data.count > 0 && data.scan != ScanPhase::kRunning && !s.toast_up;
    if (show) {
        lv_obj_remove_flag(s.p.count, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s.p.count, LV_OBJ_FLAG_HIDDEN);
    }
}

// The list when networks are listed, the empty block that says why when none is.
void ShowList(const WifiData &data)
{
    if (!s.built || data.revision != s.revision) {
        RebuildRows(data);
    }
    const bool rows = data.count > 0;
    ShowRows(data);
    router::SetHiddenHandingFocus(s.p.host, !rows, s.p.scan);
    ShowCount(data);
    if (rows) {
        lv_obj_add_flag(s.p.empty, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_remove_flag(s.p.empty, LV_OBJ_FLAG_HIDDEN);
        widgets::SetEmptyBlockWords(s.p.empty, ReasonOf(data));
    }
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
    s = State{};
    s.p.root = root;
    widgets::SetToastGone(OnToastGone);
    ui::StyleScreen(root);
    lv_obj_add_event_cb(root, OnRootDelete, LV_EVENT_DELETE, nullptr);
    s.p.bar = widgets::MakeStatusBar(root);

    s.p.title = widgets::MakePageTitle(root, kTitle, widgets::TitleSpot::kColumn);

    // The list, five a page, and in its place the empty block; the count under it. The rows are made first so they stand first in the walk.
    s.p.host = widgets::MakePlaced(root, 0, kListY, kColumnW + 2 * kColumnX, kListH);
    s.p.list = widgets::MakeListView(s.p.host, kRowsPerPage, dt::kSpacingTarget);
    lv_obj_set_width(s.p.list.frame, kColumnW);
    lv_obj_set_pos(s.p.list.frame, kColumnX, 0);
    s.p.empty = widgets::MakeEmptyBlock(root, kColumnX, kListY, kColumnW, kListH, widgets::Glyph::kWifi, ui::Type::kCaption);
    s.p.count = ui::NewLine(root, ui::Type::kCaption, "");
    lv_obj_add_flag(s.p.count, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(s.p.count, kColumnX, kCountY);
    RebuildRows(Wifi());

    s.p.scan = Button(root, kScan, widgets::ButtonVariant::kOutline, kColumnX, OnScan);
    s.p.connect = Button(root, kConnect, widgets::ButtonVariant::kAction, kColumnX + kButtonW + dt::kSpacingStepGap, OnConnect);
    s.p.footer = MakeFooterAtFoot(root, Here::kWifi);

    const WifiData &data = Wifi();
    Apply(data, Status());
    // The screen opens on the chosen network with no ring, or on Scan when none is listed.
    const int chosen = ChosenIn(data);
    lv_group_focus_obj(chosen >= 0 ? s.p.rows[chosen] : s.p.scan);
}

void Enter(void *)
{
    if (s.p.root == nullptr) {
        return;
    }
    s.active = true;
    widgets::SetToastGone(OnToastGone);
    s.connect_seen = false;
    s.disconnect_seen = false;
    if (!s.from_page) {
        WifiOpened();  // live, a scan starts, as the earlier firmware's page did on each opening; not when the network's page pops back, which opens nothing
    }
    s.from_page = false;
    const WifiData &data = Wifi();
    Apply(data, Status());
}

void Exit(void *)
{
    s.active = false;
}

}  // namespace

std::unique_ptr<router::Screen> Make()
{
    return router::MakeScreen(Create, Enter, Exit);
}

void Apply(const WifiData &data, const widgets::DeviceStatus &status)
{
    network_details::Apply(data, status);  // the network's page, when it stands over this screen, follows the model in place
    if (s.p.root == nullptr) {
        return;
    }
    widgets::SetStatusBar(s.p.bar, status);
    ShowList(data);
    ShowConnect(data);
    if (s.active) {
        Tell(data);
    }
}

Parts PartsNow()
{
    return s.p;
}

lv_obj_t *Root()
{
    return s.p.root;
}

int Chosen()
{
    return s.p.root != nullptr ? ChosenIn(Wifi()) : -1;
}

widgets::TextInput *Input()
{
    return s.input_open ? &s.input : nullptr;
}

}  // namespace folloup::wifi
