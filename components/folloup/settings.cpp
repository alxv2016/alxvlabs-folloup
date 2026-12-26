#include "settings.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "mbedtls/platform_util.h"

#include "card.h"
#include "design_tokens.h"
#include "footer.h"
#include "news.h"
#include "request_button.h"
#include "router/router.h"
#include "timeline_page.h"
#include "ui.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"
#include "words.h"

namespace folloup::settings {
namespace dt = design_tokens;

namespace {

// The words only Settings says: `settings_record_details_strings1.md` section 1 with `settings_record_details_strings2.md` over it (FOLLOUP_UI_PORT §5, §15). A curly apostrophe is \xE2\x80\x99 and the ellipsis \xE2\x80\xA6.
constexpr const char *kTitle = "Settings";
constexpr const char *kNetwork = "Network";
constexpr const char *kStorage = "Storage";
constexpr const char *kWifi = "Wi-Fi";
constexpr const char *kAccessPoint = "Access point";
constexpr const char *kOn = "On";    // the toggle row's own state words (widgets/toggle_row.cpp)
constexpr const char *kOff = "Off";
constexpr const char *kSdCard = "SD card";
constexpr const char *kNoCardStatus = "No card";  // a Settings-only string: "No SD card" beside "SD card" would say it twice
constexpr const char *kFormatSd = "Format SD";
constexpr const char *kFormatting = "Formatting\xE2\x80\xA6";
constexpr const char *kSetupGuide = "Setup guide";
constexpr const char *kFormatTitle = "Format SD card?";
constexpr const char *kFormatMessage = "Everything on the card goes for good.";
constexpr const char *kFormat = "Format";
// The wait's estimate from the card's size, and what the glass does meanwhile: every press is dropped (the person:
// "Use the UX Content writer for this", 2026-12-22; FOLLOUP_UI_PORT §19).
constexpr const char *kFormatWait = "Formatting SD card\xE2\x80\xA6 About %u seconds. Nothing responds.";
constexpr const char *kFormatDone = "SD card formatted";
constexpr const char *kFormatFailed = "Couldn\xE2\x80\x99t format the SD card. Try again.";
constexpr const char *kFormatGone = "Couldn\xE2\x80\x99t format: no SD card. Insert one and try again.";
constexpr const char *kFormatNoCard = "No SD card. Insert one to format it.";
// The access point's start failed (the person's yes, option B of `ap_fail_strings.md`, 2026-12-24; FOLLOUP_UI_PORT §19, The access point).
constexpr const char *kAccessPointFailed = "Access point didn\xE2\x80\x99t start. Try again.";
// The Gemini key's news (the person's yes, `key_toast_strings2.md`, 2026-12-26; FOLLOUP_UI_PORT §19, The Gemini key's news).
constexpr const char *kKeySaved = "Gemini key saved";
constexpr const char *kKeyDeleted = "Gemini key deleted";
constexpr const char *kKeyRefused = "Gemini didn\xE2\x80\x99t accept the key. Check it on the setup page.";

// The column is Settings' own, `edge` 24 in from the glass's sides, 432 wide (the person, 2026-11-30); the status bar and the footer stand as Home's. The title stands `md` under the bar at the column's
// x, and the page under it runs to the footer's top. Everything below is placed from the page's own top.
constexpr int32_t kColumnX = widgets::ColumnX(widgets::SideMargin::kEdge);
constexpr int32_t kColumnW = widgets::ColumnW(widgets::SideMargin::kEdge);
constexpr int32_t kTitleY = widgets::TitleY(widgets::TitleSpot::kSettings);
constexpr int32_t kPageW = kColumnW + 2 * kColumnX;
constexpr int32_t kPageY = kTitleY + dt::kTypographyHeadline.line_px;
constexpr int32_t kPageH = kGlassH - dt::kSpacingFooter - kPageY;
constexpr int32_t kCaptionLine = dt::kTypographyCaption.line_px;
constexpr int32_t kRowH = dt::kSpacingTarget;
// A section heading stands `lg` under what is above it (the earlier firmware's 24 between sections and under the title, the approved draft's) and its rows straight under it.
constexpr int32_t kHeadingBlock = dt::kSpacingLg + kCaptionLine;
// Network: the Wi-Fi row, the Access point row under it, and while the access point is on its description, its own block `pair-md` under the name's line box (the person: "this description
// should sit below the toggle row"), three lines of `caption`: the network, the password and the address.
constexpr int32_t kWifiY = kHeadingBlock;
constexpr int32_t kApY = kWifiY + kRowH;
constexpr int32_t kDescY = kApY + (kRowH + dt::kTypographyLabel.line_px) / 2 + dt::kSpacingPairMd;
constexpr int32_t kDescH = 3 * kCaptionLine;
// Storage: the status, `step-gap` under its heading: the SD card in a `spacing.icon` box, `xs`, then the bar and under it its words as Home's tracker has them, so the status is as tall as the bar, `xs` and a
// line. Format SD `md` under it and Setup guide `step-gap` under that, each the column wide.
constexpr int32_t kStatusH = dt::kSpacingProgress + dt::kSpacingXs + kCaptionLine;
constexpr int32_t kBarX = dt::kSpacingIcon + dt::kSpacingXs;

static_assert(kPageY == 108 && kPageH == 596, "the page stands from the title's foot to the footer's top");
static_assert(kDescY == 186 && kCaptionLine == 32, "the description stands under the name's line box in the 26 px scale");

struct State {
    Parts p;
    bool active = false;           // Settings is the screen on top: a screen that another covers tells no news, and tells it when it is back (`Enter`)
    bool stale = false;            // the live card changed under an overlay: shown once on top (FOLLOUP_UI_PORT §19)
    bool generation_seen = false;  // this screen has looked at the format's `generation` (the model's `told` is another thing: the outcome was shown)
    uint32_t generation = 0;
    lv_obj_t *parked = nullptr;    // Setup guide, where the ring waits while Format SD is busy; nullptr when it was not ringed on Format SD
    lv_obj_t *storage = nullptr;   // the Storage heading's holder
    lv_obj_t *status = nullptr;    // the SD card's status: the glyph, the bar and its two words
    char description[96] = {};  // "Join <name>\nPassword <password>\nThen open <address>": 65 characters with the 12-character password and the 15-character name
    char wait[72] = {};  // the wait's words, with the request's seconds
};
State s;

bool Busy(const SettingsData &data)
{
    return data.format.phase == FormatPhase::kStarted;
}

void LinkReason(const SettingsData &data);

// The wait's words for a started request, its seconds set once at the start, so the words are the same each time.
const char *WaitWords(const FormatRequest &request)
{
    const unsigned seconds = request.wait_seconds < live_rules::kFormatWaitStepS ? live_rules::kFormatWaitStepS
                                                                                  : request.wait_seconds;
    std::snprintf(s.wait, sizeof s.wait, kFormatWait, seconds);
    return s.wait;
}

// An outcome toast that replaced the wait has gone, at a press, and the format still runs: the wait shows again and is Format SD's linked reason again, so a busy Format SD
// always has its reason on screen (FOLLOUP_UI_PORT §15 and §10, as Vibe check's).
void TellKey(const SettingsData &data);

// Or, no format running, a refusal of the key held while the format's outcome stood is told now, in its place.
void OnToastGone()
{
    if (s.p.root == nullptr || !s.active) {
        return;
    }
    if (Busy(Settings())) {
        ShowNews(s.p.root, widgets::ToastKind::kWait, WaitWords(Settings().format), kFooterToastLowest);
        LinkReason(Settings());
    } else if (OnTop(s.p.root)) {
        TellKey(Settings());
    }
}

void OnRootDelete(lv_event_t *e)
{
    if (lv_event_get_target_obj(e) == s.p.root) {
        widgets::ClearToastGone(OnToastGone);  // only its own: the next screen may have set its callback already
        s = State{};
    }
}

// A section heading in a holder of its own, so it is the first in it and stands `lg` under the holder's top (widgets/section_heading.h).
lv_obj_t *Heading(lv_obj_t *page, const char *words, widgets::HeadingX x, int32_t y)
{
    lv_obj_t *holder = widgets::MakePlaced(page, kColumnX, y, kColumnW, kHeadingBlock, false);
    widgets::MakeSectionHeading(holder, words, x);
    return holder;
}

// --- What a press does -----------------------------------------------------------------------------------------------------------------------

// A toggle flipped by OK or a touch: the model takes it, as the earlier firmware's `wifi_service` does, and the screen follows the model (the coupling of the two toggles shows).
void OnWifiToggled(lv_event_t *e)
{
    if (s.p.root != nullptr) {
        SetWifi(lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_CHECKED));
        const SettingsData &data = Settings();
        Apply(data, Status());
    }
}

void OnAccessPointToggled(lv_event_t *e)
{
    if (s.p.root != nullptr) {
        SetAccessPoint(lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_CHECKED));
        const SettingsData &data = Settings();
        Apply(data, Status());
    }
}

void OnFormatAnswered(bool accepted, void *)
{
    if (accepted && s.p.root != nullptr && StartFormat()) {
        const SettingsData &data = Settings();
        Apply(data, Status());
    }
}

// Format SD with no card says so, as the earlier firmware's button stays enabled and answers it (`page_input_runtime.cpp`); with one, it asks first and opens on Cancel.
void OnFormat(lv_event_t *)
{
    if (s.p.root == nullptr || Busy(Settings())) {
        return;
    }
    if (!Settings().card) {
        widgets::ShowToast(s.p.root, widgets::ToastKind::kError, kFormatNoCard, kFooterToastLowest, s.p.format);  // raised by Format SD: a second OK says it again and draws nothing
        return;
    }
    OpenFormatDialog();
}

// Setup guide opens the walkthrough, Welcome, over Settings; leaving it returns here and leaves the first-run flag alone (FOLLOUP_UI_PORT §5, §18).
void OnSetupGuide(lv_event_t *)
{
    OpenWelcome(true);
    router::PushRoute("welcome");
}

// --- What the model shows ---------------------------------------------------------------------------------------------------------------------

void SetToggle(const widgets::ToggleRow &row, bool on)
{
    lv_obj_set_state(row.toggle, LV_STATE_CHECKED, on);
    lv_label_set_text(row.state, on ? kOn : kOff);
}

// The Access point's description and everything under it: the description is its own block under the row while the access point is on, and Storage and its buttons follow it up and down.
void Layout(const SettingsData &data)
{
    int32_t y = kApY + kRowH;
    if (data.access_point) {
        std::snprintf(s.description, sizeof s.description, "Join %s\nPassword %s\nThen open %s", data.ap_name, data.ap_password, data.ap_address);
        lv_label_set_text(s.p.description, s.description);
        lv_obj_set_y(s.p.description, kDescY);
        lv_obj_remove_flag(s.p.description, LV_OBJ_FLAG_HIDDEN);
        y = kDescY + kDescH;
    } else {
        lv_obj_add_flag(s.p.description, LV_OBJ_FLAG_HIDDEN);
        // The password leaves RAM with the glass: this copy and the label's own are wiped, not only hidden (SECRETS §5).
        char *shown = lv_label_get_text(s.p.description);
        if (shown != nullptr && shown[0] != '\0') {
            mbedtls_platform_zeroize(shown, std::strlen(shown));
            lv_label_set_text_static(s.p.description, "");
        }
        mbedtls_platform_zeroize(s.description, sizeof s.description);
    }
    lv_obj_set_y(s.storage, y);
    y += kHeadingBlock + dt::kSpacingStepGap;
    lv_obj_set_y(s.status, y);
    y += kStatusH + dt::kSpacingMd;
    lv_obj_set_y(s.p.format, y);
    y += kRowH + dt::kSpacingStepGap;
    lv_obj_set_y(s.p.setup_guide, y);
}

void ShowStorage(const SettingsData &data)
{
    widgets::SetProgress(s.p.sd_bar, data.card ? data.used_percent : 0);
    lv_label_set_text(s.p.sd_free, data.card ? data.free_words : kNoCardStatus);
    lv_obj_align(s.p.sd_free, LV_ALIGN_TOP_RIGHT, 0, dt::kSpacingProgress + dt::kSpacingXs);
}

// Format SD is disabled while a format runs, in the kit's disabled face, reading "Formatting…", the wait toast its linked reason; the ring waits on Setup guide beside it and goes back when the format
// ends if the person has not moved it, as Summarize's does (FOLLOUP_UI_PORT §9, §15).
void ShowFormatButton(const SettingsData &data)
{
    lv_label_set_text(lv_obj_get_child(s.p.format, 0), Busy(data) ? kFormatting : kFormatSd);
    SetButtonOff(s.p.format, Busy(data), Busy(data), s.p.setup_guide, s.parked, /*park_unringed=*/false);
}

// Why Format SD is disabled, said in words the screen already shows and linked to it: the wait toast. Called after the toast is told, so the wait's words exist.
void LinkReason(const SettingsData &data)
{
    widgets::LinkDisabledReason(s.p.format, Busy(data) ? widgets::ToastNow().words : nullptr);
}

// The format's news as the Toast, once: a wait shows whenever the screen is built while it lasts; an outcome shows once, the first time any screen is built or open after it, and a screen built again after that
// shows nothing and sounds nothing (as Summary's, FOLLOUP_UI_PORT §9). The model keeps `told`, so it outlives the screen.
void TellFormat(const FormatRequest &request)
{
    const bool outcome = request.phase == FormatPhase::kSucceeded || request.phase == FormatPhase::kFailed;
    if (outcome && request.told) {
        return;
    }
    switch (request.phase) {
    case FormatPhase::kIdle:
        break;
    case FormatPhase::kStarted:
        ShowNews(s.p.root, widgets::ToastKind::kWait, WaitWords(request), kFooterToastLowest);
        break;
    case FormatPhase::kSucceeded:
        ShowNews(s.p.root, widgets::ToastKind::kDone, kFormatDone, kFooterToastLowest);
        break;
    case FormatPhase::kFailed:
        ShowNews(s.p.root, widgets::ToastKind::kError, request.failure == FormatFailure::kNoCard ? kFormatGone : kFormatFailed, kFooterToastLowest);
        break;
    }
    if (outcome) {
        MarkFormatTold();
    }
}

lv_obj_t *Button(lv_obj_t *page, const char *words, widgets::ButtonVariant variant, lv_event_cb_t on_click)
{
    lv_obj_t *button = widgets::MakeButton(page, words, variant, kColumnW);
    lv_obj_add_flag(button, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_x(button, kColumnX);
    lv_obj_add_event_cb(button, on_click, LV_EVENT_CLICKED, nullptr);
    return button;
}

void BuildPage(lv_obj_t *page)
{
    s.p.h_network = Heading(page, kNetwork, widgets::HeadingX::kEdge, 0);

    // The Wi-Fi row and the Access point row, each a toggle row 64 tall; the ring is round the toggle alone.
    lv_obj_t *wifi_host = widgets::MakePlaced(page, kColumnX, kWifiY, kColumnW, kRowH, true);
    s.p.wifi = widgets::MakeToggleRow(wifi_host, kWifi, true);
    lv_obj_add_event_cb(s.p.wifi.toggle, OnWifiToggled, LV_EVENT_VALUE_CHANGED, nullptr);
    // The earlier firmware's rule between the two rows, as Home's: a hairline in the light dither, `xs` in from either side, over the rows' shared edge.
    s.p.rule = ui::NewRule(page, ui::RuleLook::kDither);
    lv_obj_add_flag(s.p.rule, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(s.p.rule, kColumnX + dt::kSpacingXs, kApY - 1);
    lv_obj_set_width(s.p.rule, kColumnW - 2 * dt::kSpacingXs);
    lv_obj_t *ap_host = widgets::MakePlaced(page, kColumnX, kApY, kColumnW, kRowH, true);
    s.p.access_point = widgets::MakeToggleRow(ap_host, kAccessPoint, false);
    lv_obj_add_event_cb(s.p.access_point.toggle, OnAccessPointToggled, LV_EVENT_VALUE_CHANGED, nullptr);

    // The access point's network and address: its own block under the row, `caption` in the name's x, shown only while the access point is on.
    s.p.description = ui::NewLabel(page, ui::Type::kCaption, "");
    ui::FitLineBox(s.p.description, ui::Type::kCaption);
    lv_obj_add_flag(s.p.description, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(s.p.description, kColumnX, kDescY);
    lv_obj_set_width(s.p.description, kColumnW);
    lv_obj_add_flag(s.p.description, LV_OBJ_FLAG_HIDDEN);

    // Storage: the heading, the SD card's status, then Format SD and Setup guide. Their places are Layout's.
    s.storage = Heading(page, kStorage, widgets::HeadingX::kEdge, 0);
    s.p.h_storage = s.storage;
    s.status = widgets::MakePlaced(page, kColumnX, 0, kColumnW, kStatusH, false);
    s.p.sd_icon = widgets::MakeGlyphImage(s.status, widgets::Glyph::kSdCard);
    lv_obj_update_layout(s.status);
    lv_obj_set_pos(s.p.sd_icon, (dt::kSpacingIcon - lv_obj_get_width(s.p.sd_icon)) / 2, (kStatusH - lv_obj_get_height(s.p.sd_icon)) / 2);
    s.p.sd_bar = widgets::MakeProgressBar(s.status, kColumnW - kBarX);
    lv_obj_set_pos(s.p.sd_bar.root, kBarX, 0);
    s.p.sd_label = ui::NewLine(s.status, ui::Type::kCaption, kSdCard);
    lv_obj_set_pos(s.p.sd_label, kBarX, dt::kSpacingProgress + dt::kSpacingXs);
    s.p.sd_free = ui::NewLine(s.status, ui::Type::kCaption, "");
    s.p.format = Button(page, kFormatSd, widgets::ButtonVariant::kAction, OnFormat);
    s.p.setup_guide = Button(page, kSetupGuide, widgets::ButtonVariant::kOutline, OnSetupGuide);
}

void Create(lv_obj_t *root, lv_group_t *, void *)
{
    s = State{};
    s.p.root = root;
    widgets::SetToastGone(OnToastGone);
    ui::StyleScreen(root);
    lv_obj_add_event_cb(root, OnRootDelete, LV_EVENT_DELETE, nullptr);
    s.p.bar = widgets::MakeStatusBar(root);

    s.p.title = widgets::MakePageTitle(root, kTitle, widgets::TitleSpot::kSettings);

    // The one page, from the title's foot to the footer's top; nothing scrolls and nothing turns.
    s.p.page = widgets::MakePlaced(root, 0, kPageY, kPageW, kPageH, false);
    BuildPage(s.p.page);

    s.p.footer = MakeFooterAtFoot(root, Here::kSettings);

    const SettingsData &data = Settings();
    Apply(data, Status());
    // The screen opens on the Wi-Fi toggle, with no ring.
    lv_group_focus_obj(s.p.wifi.toggle);
}

}  // namespace

namespace {
// The screen is on top: tell the format's news that landed while another screen covered it, or the wait that still runs, once.
void Enter(void *)
{
    if (s.p.root == nullptr) {
        return;
    }
    s.active = true;
    widgets::SetToastGone(OnToastGone);
    s.generation_seen = false;
    const SettingsData &data = Settings();
    Apply(data, Status());
}

void Exit(void *)
{
    s.active = false;
}

// An overlay closed over Settings: what the card changed under it is drawn now.
void OnCovered(bool covered, void *)
{
    if (!covered) {
        ShowIfStale();
    }
}
}  // namespace

std::unique_ptr<router::Screen> Make()
{
    return router::MakeScreen(Create, Enter, Exit, OnCovered);
}

bool StorageChanged()
{
    if (s.p.root == nullptr) {
        return false;
    }
    s.stale = true;
    return ShowIfStale();
}

namespace {

// Whether the toast standing is a format's outcome, told once and never again.
bool FormatOutcomeShowing()
{
    const lv_obj_t *words = widgets::ToastShowing() ? widgets::ToastNow().words : nullptr;
    const char *text = words != nullptr ? lv_label_get_text(words) : nullptr;
    if (text == nullptr) {
        return false;
    }
    for (const char *outcome : {kFormatDone, kFormatFailed, kFormatGone}) {
        if (std::strcmp(text, outcome) == 0) {
            return true;
        }
    }
    return false;
}

// The Gemini key's news as the Toast, once: the model keeps `told`, so a screen built again after it shows nothing and sounds nothing, and a refusal that came while Settings was covered is told
// here, the first time it is on top. While a format runs, or its outcome (told only once) stands on the glass, the news waits: told then it would take that toast's place.
void TellKey(const SettingsData &data)
{
    const KeyNews &news = data.key;
    if (news.kind == KeyNewsKind::kNone || news.told || Busy(data) || FormatOutcomeShowing()) {
        return;
    }
    switch (news.kind) {
    case KeyNewsKind::kNone:
        return;
    case KeyNewsKind::kSaved:
        ShowNews(s.p.root, widgets::ToastKind::kDone, kKeySaved, kFooterToastLowest);
        break;
    case KeyNewsKind::kDeleted:
        ShowNews(s.p.root, widgets::ToastKind::kInfo, kKeyDeleted, kFooterToastLowest);
        break;
    case KeyNewsKind::kRefused:
        ShowNews(s.p.root, widgets::ToastKind::kError, kKeyRefused, kFooterToastLowest);
        break;
    }
    MarkKeyTold();
}

}  // namespace

bool KeyNewsChanged()
{
    if (s.p.root == nullptr) {
        return false;
    }
    if (!OnTop(s.p.root)) {
        // Not on top: a saved or a deleted is dropped by the model; a refusal waits, and is told when an overlay closes over Settings, as the card's change is.
        s.stale = s.stale || Settings().key.kind == KeyNewsKind::kRefused;
        return false;
    }
    Apply(Settings(), Status());
    return true;
}

bool AccessPointFailed()
{
    if (s.p.root == nullptr) {
        return false;
    }
    // Stale first, so that under another screen or an overlay the toggle reads Off when Settings is next drawn, with
    // no toast: told only while Settings is the screen on top with no overlay over it.
    s.stale = true;
    if (!s.active || !ShowIfStale()) {
        return false;
    }
    // A format's outcome standing on the glass keeps it: it is told only once, and the toggle Off says the rest
    // (FOLLOUP_UI_PORT §19, The access point).
    if (FormatOutcomeShowing()) {
        return false;
    }
    // The toggle's revert and the toast are one pass on LVGL's task: the display takes its frame after both, so the
    // glass is refreshed once.
    ShowNews(s.p.root, widgets::ToastKind::kError, kAccessPointFailed, kFooterToastLowest);
    return true;
}

bool ShowIfStale()
{
    if (!s.stale || !OnTop(s.p.root)) {
        return false;
    }
    const SettingsData &data = Settings();
    Apply(data, Status());
    return true;
}

void Apply(const SettingsData &data, const widgets::DeviceStatus &status)
{
    if (s.p.root == nullptr) {
        return;
    }
    widgets::SetStatusBar(s.p.bar, status);
    SetToggle(s.p.wifi, data.wifi);
    SetToggle(s.p.access_point, data.access_point);
    Layout(data);
    ShowStorage(data);
    ShowFormatButton(data);
    s.stale = false;  // the card as it is now is drawn
    // The mic says what is true: with no card recording cannot happen.
    SetFooterMic(s.p.footer, data.card ? widgets::MicState::kReady : widgets::MicState::kUnavailable);
    // News is told only while Settings is the screen on top; one that lands under another screen waits for `Enter`, untold.
    if (s.active && (!s.generation_seen || data.format.generation != s.generation)) {
        s.generation_seen = true;
        s.generation = data.format.generation;
        TellFormat(data.format);
    }
    if (s.active) {
        TellKey(data);  // after the format's news, which it never takes the place of
        LinkReason(data);  // the wait toast's words exist only once it is told, on the screen on top
    }
}

void OpenFormatDialog()
{
    widgets::DialogConfig dialog{};
    dialog.title = kFormatTitle;
    dialog.message = kFormatMessage;
    dialog.action = kFormat;
    dialog.destructive = true;  // opens on Cancel
    dialog.done = OnFormatAnswered;
    widgets::OpenDialog(dialog);
}

Parts PartsNow()
{
    return s.p;
}

lv_obj_t *Root()
{
    return s.p.root;
}

}  // namespace folloup::settings
