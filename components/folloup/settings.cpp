#include "settings.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "mbedtls/platform_util.h"

#include "card.h"
#include "design_tokens.h"
#include "footer.h"
#include "lock_screen.h"
#include "news.h"
#include "request_button.h"
#include "router/router.h"
#include "scan_files.h"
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
// The Voice section's words (the person's yes, settings_mock2 with voice_strings1.md, 2026-12-26; FOLLOUP_UI_PORT §20).
constexpr const char *kVoice = "Voice";
constexpr const char *kMic = "Mic";
constexpr const char *kWakeWord = "Wake word";
constexpr const char *kMicIsOff = "Mic is off";  // the disabled Wake word row's reason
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
// Archive's words (the person's yes, archive_mock1, 2026-12-30: "Keep them as drawn"; FOLLOUP_UI_PORT §15).
constexpr const char *kArchive = "Archive recordings";
constexpr const char *kArchiving = "Archiving\xE2\x80\xA6";
constexpr const char *kArchiveTitle = "Archive recordings?";
constexpr const char *kArchiveMany =
    "%d older recordings leave your lists but stay on the card. Open to-dos and follow-ups stay.";
constexpr const char *kArchiveOne =
    "1 older recording leaves your lists but stays on the card. Open to-dos and follow-ups stay.";
constexpr const char *kArchiveAction = "Archive";
constexpr const char *kArchiveWait = "Archiving\xE2\x80\xA6 %d of %d. Nothing responds.";
constexpr const char *kArchivedMany = "Archived %d recordings";
constexpr const char *kArchivedOne = "Archived 1 recording";
constexpr const char *kArchiveNothing = "Nothing to archive. The newest 100 stay.";
constexpr const char *kArchiveNoCard = "No SD card. Insert one to archive.";
constexpr const char *kArchiveUnread = "Still reading the SD card. Try again soon.";
constexpr const char *kArchiveStopped = "Archived %d of %d. Try again for the rest.";
constexpr const char *kArchiveFailed = "Couldn\xE2\x80\x99t archive. Try again.";
constexpr const char *kArchiveGone = "Couldn\xE2\x80\x99t archive: no SD card. Insert one and try again.";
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
constexpr int32_t kPageY = kTitleY + dt::kTypographyHeadline.line_px;
constexpr int32_t kPageH = kGlassH - dt::kSpacingFooter - kPageY;
constexpr int32_t kCaptionLine = dt::kTypographyCaption.line_px;
constexpr int32_t kRowH = dt::kSpacingTarget;
// A section heading stands `lg` under what is above it (the earlier firmware's 24 between sections and under the title, the approved draft's) and its rows straight under it.
constexpr int32_t kHeadingBlock = dt::kSpacingLg + kCaptionLine;
// The page is a column of three sections, each placed from its own top: Network, Voice and Storage. Network and Voice
// are two toggle rows under a heading. While the access point is on, Network has a block under its second row,
// `pair-md` under that row's name line box (the person: "this description should sit below the toggle row"): three
// lines of `caption`, the network, the password and the address.
constexpr int32_t kFirstRowY = kHeadingBlock;
constexpr int32_t kSecondRowY = kFirstRowY + kRowH;
constexpr int32_t kDescY = kSecondRowY + (kRowH + dt::kTypographyLabel.line_px) / 2 + dt::kSpacingPairMd;
constexpr int32_t kDescH = 3 * kCaptionLine;
// Storage: the status, `step-gap` under its heading: the SD card in a `spacing.icon` box, `xs`, then the bar and under it its words as Home's tracker has them, so the status is as tall as the bar, `xs` and a
// line. Scan files `md` under it, Archive recordings and Format SD each `md` under the one before, and Setup guide
// `step-gap` under that, each the column wide. Scan files and Archive recordings are the screen's third and fourth
// boxed buttons (DESIGN → Exceptions, Settings' third boxed button).
constexpr int32_t kStatusH = dt::kSpacingProgress + dt::kSpacingXs + kCaptionLine;
constexpr int32_t kBarX = dt::kSpacingIcon + dt::kSpacingXs;
constexpr int32_t kStatusY = kHeadingBlock + dt::kSpacingStepGap;
constexpr int32_t kScanY = kStatusY + kStatusH + dt::kSpacingMd;
constexpr int32_t kArchiveY = kScanY + kRowH + dt::kSpacingMd;
constexpr int32_t kFormatY = kArchiveY + kRowH + dt::kSpacingMd;
constexpr int32_t kSetupY = kFormatY + kRowH + dt::kSpacingStepGap;
constexpr int32_t kStorageH = kSetupY + kRowH;

static_assert(kPageY == 108 && kPageH == 596, "the page stands from the title's foot to the footer's top");
static_assert(kDescY == 186 && kCaptionLine == 32, "the description stands under the name's line box in the 26 px scale");
// The page is taller than its view at every state, so the section view steps it, by rows (widgets/section_view.h).
static_assert(2 * (kSecondRowY + kRowH) + kStorageH > kPageH, "the page is taller than its view");

struct State {
    Parts p;
    bool active = false;           // Settings is the screen on top: a screen that another covers tells no news, and tells it when it is back (`Enter`)
    bool stale = false;            // the live card changed under an overlay: shown once on top (FOLLOUP_UI_PORT §19)
    bool generation_seen = false;  // this screen has looked at the format's `generation` (the model's `told` is another thing: the outcome was shown)
    uint32_t generation = 0;
    lv_obj_t *parked = nullptr;    // Setup guide, where the ring waits while Format SD is busy; nullptr when it was not ringed on Format SD
    bool archive_seen = false;     // as `generation_seen` and `generation`, for Archive's request
    uint32_t archive_generation = 0;
    int archive_count = 0;         // what "Archive recordings?" asked about
    char archive_words[96] = {};   // the words of the request's toast as last told: its wait, or its outcome
    lv_obj_t *archive_parked = nullptr;  // as `parked`, for Archive recordings
    lv_obj_t *network = nullptr, *voice = nullptr;  // the two toggle sections, as tall as what they show
    lv_obj_t *wake_host = nullptr;  // Wake word's row's holder, as tall as the row: taller while its reason shows
    lv_obj_t *status = nullptr;                     // the SD card's status: the glyph, the bar and its two words
    char description[96] = {};  // "Join <name>\nPassword <password>\nThen open <address>": 65 characters with the 12-character password and the 15-character name
    char wait[72] = {};  // the wait's words, with the request's seconds
};
State s;
// TellKeyAfterPress, waiting for the press that took a toast away or closed an overlay over Settings to finish its own work, or for the unlock sound
// to end; nullptr when nothing waits. Outside State: the router deletes a retired Settings late, after a new one may have been built, so the new one's
// Create deletes it.
lv_timer_t *s_key_after = nullptr;
// Its period: a run after a press is made ready (StartKeyAfterPress), a finger down pauses it, and while the unlock sound plays it runs again a period later.
constexpr uint32_t kKeyAfterPressMs = 20;

bool Busy(const SettingsData &data)
{
    return data.format.phase == FormatPhase::kStarted;
}

// An Archive is moving recordings: nothing responds until it ends, as during a format.
bool Moving(const SettingsData &data)
{
    return data.archive.phase == ArchivePhase::kMoving;
}

// A Scan files runs: nothing responds but its Stop (scan_files.h).
bool Scanning(const SettingsData &data)
{
    return data.scan.phase == FileScanPhase::kStarting || data.scan.phase == FileScanPhase::kScanning;
}

const char *ArchiveWaitWords(const ArchiveRequest &request);

void LinkReason(const SettingsData &data);

// The wait's words for a started request, its seconds set once at the start, so the words are the same each time.
const char *WaitWords(const FormatRequest &request)
{
    const unsigned seconds = request.wait_seconds < live_rules::kFormatWaitStepS ? live_rules::kFormatWaitStepS
                                                                                  : request.wait_seconds;
    std::snprintf(s.wait, sizeof s.wait, kFormatWait, seconds);
    return s.wait;
}

void TellKey(const SettingsData &data);

bool KeyNewsHeld();

void StopKeyAfterPress()
{
    if (s_key_after != nullptr) {
        lv_timer_delete(s_key_after);
        s_key_after = nullptr;
    }
}

// A finger is down on the glass: its press does its own work at the lift.
bool FingerDown()
{
    for (lv_indev_t *indev = lv_indev_get_next(nullptr); indev != nullptr; indev = lv_indev_get_next(indev)) {
        if (lv_indev_get_type(indev) == LV_INDEV_TYPE_POINTER && lv_indev_get_state(indev) == LV_INDEV_STATE_PRESSED) {
            return true;
        }
    }
    return false;
}

// The press that took an outcome away, or closed an overlay over Settings, has done its own work — a button's in the same read, a finger's at its
// lift; an outcome that left by itself had no press. The key's news held is told now if Settings is still on top, and kept for the next time it is if
// that press left Settings or covered it. A toast that press raised itself — Format SD with no card, a refused Mic or Wake word flip, the format's
// wait after its dialog's Format — keeps it held too (TellKey), and its own going tells it. While the unlock sound plays TellKey starts it again, so it
// runs a period later, until the sound has played.
void TellKeyAfterPress(lv_timer_t *)
{
    if (FingerDown()) {
        lv_timer_pause(s_key_after);  // the finger's lift starts it again (OnLift)
        return;
    }
    StopKeyAfterPress();
    if (s.p.root != nullptr && s.active && OnTop(s.p.root)) {
        TellKey(Settings());
    }
}

// TellKeyAfterPress, made ready: LVGL starts its pass over the timers again when one is created, so it runs in this same pass, before the frame.
void StartKeyAfterPress()
{
    StopKeyAfterPress();
    s_key_after = lv_timer_create(TellKeyAfterPress, kKeyAfterPressMs, nullptr);
    if (s_key_after != nullptr) {
        lv_timer_ready(s_key_after);
    }
}

// A finger lifted (router::SetLiftObserver), told before LVGL acts on the lift: a TellKeyAfterPress paused for it runs once the lift's own work is
// done and ahead of the frame that draws it, so a swipe's turn and the key's news are one refresh, as a tap's lift and the news are.
void OnLift()
{
    if (s_key_after != nullptr) {
        StartKeyAfterPress();
    }
}

// An outcome toast has gone, at a press, the focus leaving its raiser or after its 5 s. A format still running shows its wait again, Format SD's
// linked reason again, so a busy Format SD always has its reason on screen (FOLLOUP_UI_PORT §15 and §10, as Vibe check's). Or, no format running, the
// key's news held while the toast stood — a refusal, a saved or a deleted — is told in its place, once the press that took the toast away has done its
// own work (TellKeyAfterPress): the toast going and the news coming are one refresh after a button or the 5 s.
void OnToastGone()
{
    if (s.p.root == nullptr || !s.active) {
        return;
    }
    if (Busy(Settings())) {
        ShowNews(s.p.root, widgets::ToastKind::kWait, WaitWords(Settings().format), kFooterToastLowest);
        LinkReason(Settings());
    } else if (Moving(Settings())) {
        ShowNews(s.p.root, widgets::ToastKind::kWait, ArchiveWaitWords(Settings().archive), kFooterToastLowest);
        LinkReason(Settings());
    } else if (Scanning(Settings())) {
        scan_files::ShowWaitAgain();
    } else if (OnTop(s.p.root) && KeyNewsHeld() && s_key_after == nullptr) {
        StartKeyAfterPress();
    }
}

void OnRootDelete(lv_event_t *e)
{
    if (lv_event_get_target_obj(e) == s.p.root) {
        widgets::ClearToastGone(OnToastGone);  // only its own: the next screen may have set its callback already
        StopKeyAfterPress();
        scan_files::Forget();
        s = State{};
    }
}

// A section heading in a holder of its own at the section's top, so it is the first in it and stands `lg` under the
// holder's top (widgets/section_heading.h).
lv_obj_t *Heading(lv_obj_t *section, const char *words)
{
    lv_obj_t *holder = widgets::MakePlaced(section, 0, 0, kColumnW, kHeadingBlock, false);
    widgets::MakeSectionHeading(holder, words, widgets::HeadingX::kEdge);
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

// A refused write left the model as it was: the error toast says so, and `Apply` then turns the switch back, in the same
// pass on LVGL's task, so the glass is refreshed once, as for the access point's failed start. The switch raised it: OK
// on it again, or a tap on its row, leaves it standing, and a second refusal in the same words draws nothing.
void TellNotKept(const widgets::ToggleRow &row, const char *words)
{
    widgets::ShowToast(s.p.root, widgets::ToastKind::kError, words, kFooterToastLowest, row.toggle, row.root);
}

// The flip was kept, so a toast still saying this switch did not turn goes: its own press left it standing.
void DropNotKept(const char *turn_on, const char *turn_off)
{
    if (ToastSays(turn_on) || ToastSays(turn_off)) {
        widgets::ClearToast();
    }
}

// Mic and Wake word are kept at once (FOLLOUP_UI_PORT §20). Mic also says so on the footer's mic of every screen that
// stands, in the same frame.
void OnMicToggled(lv_event_t *e)
{
    if (s.p.root != nullptr) {
        const bool on = lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_CHECKED);
        const bool kept = SetMic(on);
        if (kept) {
            DropNotKept(words::kMicTurnOnFailed, words::kMicTurnOffFailed);
            RefreshFooterMics();
        } else {
            TellNotKept(s.p.mic, on ? words::kMicTurnOnFailed : words::kMicTurnOffFailed);
        }
        const SettingsData &data = Settings();
        Apply(data, Status());
    }
}

void OnWakeWordToggled(lv_event_t *e)
{
    if (s.p.root != nullptr) {
        const bool on = lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_CHECKED);
        const bool kept = SetWakeWord(on);
        if (kept) {
            DropNotKept(words::kWakeWordTurnOnFailed, words::kWakeWordTurnOffFailed);
        } else {
            TellNotKept(s.p.wake_word, on ? words::kWakeWordTurnOnFailed : words::kWakeWordTurnOffFailed);
        }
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
    if (s.p.root == nullptr || Busy(Settings()) || Scanning(Settings())) {
        return;
    }
    if (!Settings().card) {
        widgets::ShowToast(s.p.root, widgets::ToastKind::kError, kFormatNoCard, kFooterToastLowest, s.p.format);  // raised by Format SD: a second OK or tap says it again and draws nothing
        return;
    }
    if (ToastSays(kFormatNoCard)) {
        widgets::ClearToast();  // a card has gone in: this press asks to format it, so the news it raised before is no longer true
    }
    OpenFormatDialog();
}

void OnArchiveAnswered(bool accepted, void *)
{
    if (accepted && s.p.root != nullptr && StartArchive(s.archive_count)) {
        const SettingsData &data = Settings();
        Apply(data, Status());
    }
}

// Why a press asks nothing, in words.
const char *ArchiveRefusalWords(ArchiveRefusal refusal)
{
    switch (refusal) {
    case ArchiveRefusal::kNoCard:
        return kArchiveNoCard;
    case ArchiveRefusal::kUnread:
        return kArchiveUnread;
    case ArchiveRefusal::kTranscribing:
        return words::kStillTranscribing;
    case ArchiveRefusal::kNothing:
    case ArchiveRefusal::kNone:
        break;
    }
    return kArchiveNothing;
}

void OpenArchiveDialog(int count)
{
    char message[128] = {};
    std::snprintf(message, sizeof message, count == 1 ? kArchiveOne : kArchiveMany, count);
    widgets::DialogConfig dialog{};
    dialog.title = kArchiveTitle;
    dialog.message = message;  // the dialog's label keeps its own copy
    dialog.action = kArchiveAction;
    dialog.destructive = true;  // opens on Cancel
    dialog.done = OnArchiveAnswered;
    widgets::OpenDialog(dialog);
}

// Archive recordings stays enabled and answers why it cannot act, as Format SD does with no card; else it asks first,
// saying how many would move, and opens on Cancel (APP_ARCHITECTURE §12).
void OnArchive(lv_event_t *)
{
    if (s.p.root == nullptr || Moving(Settings()) || Scanning(Settings())) {
        return;
    }
    int count = 0;
    const ArchiveRefusal refusal = CheckArchive(&count);
    if (refusal != ArchiveRefusal::kNone) {
        const widgets::ToastKind kind =
            refusal == ArchiveRefusal::kNothing ? widgets::ToastKind::kInfo : widgets::ToastKind::kError;
        // Raised by the button: a second OK or tap draws nothing.
        widgets::ShowToast(s.p.root, kind, ArchiveRefusalWords(refusal), kFooterToastLowest, s.p.archive);
        return;
    }
    if (ToastSays(kArchiveNoCard) || ToastSays(kArchiveUnread) || ToastSays(words::kStillTranscribing) ||
        ToastSays(kArchiveNothing)) {
        widgets::ClearToast();  // what an earlier press was told is no longer true
    }
    s.archive_count = count;
    OpenArchiveDialog(count);
}

void OnScan(lv_event_t *)
{
    scan_files::Pressed();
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

// Mic's and Wake word's rows. With Mic off Wake word is disabled: it keeps and shows its state, dimmed, with the
// reason under its name, and the keys skip it. Focus that stands on it, as a finger leaves it, goes to Mic first
// (FOCUS §8).
void ShowVoice(const VoiceData &voice)
{
    SetToggle(s.p.mic, voice.mic);
    SetToggle(s.p.wake_word, voice.wake_word);
    lv_group_t *group = lv_obj_get_group(s.p.wake_word.toggle);
    if (!voice.mic && group != nullptr && lv_group_get_focused(group) == s.p.wake_word.toggle) {
        router::Focus(s.p.mic.toggle);  // ringed only while the keys are the input acting, never after a touch
    }
    widgets::SetToggleRowEnabled(s.p.wake_word, voice.mic, kMicIsOff);
}

// What stands under Network's second row, and Network and Voice each as tall as what it shows: the section view moves
// the rest.
void Layout(const SettingsData &data)
{
    int32_t network_h = kSecondRowY + kRowH;
    if (data.access_point) {
        std::snprintf(s.description, sizeof s.description, "Join %s\nPassword %s\nThen open %s", data.ap_name, data.ap_password, data.ap_address);
        lv_label_set_text(s.p.description, s.description);
        lv_obj_set_y(s.p.description, kDescY);
        lv_obj_remove_flag(s.p.description, LV_OBJ_FLAG_HIDDEN);
        network_h = kDescY + kDescH;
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
    lv_obj_set_height(s.network, network_h);

    // Wake word's row is taller while its reason shows, and its holder and Voice with it.
    lv_obj_update_layout(s.p.wake_word.root);
    const int32_t wake_h = lv_obj_get_height(s.p.wake_word.root);
    lv_obj_set_height(s.wake_host, wake_h);
    lv_obj_set_height(s.voice, kSecondRowY + wake_h);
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

// Archive recordings the same while recordings move, reading "Archiving…" (APP_ARCHITECTURE §12).
void ShowArchiveButton(const SettingsData &data)
{
    lv_label_set_text(lv_obj_get_child(s.p.archive, 0), Moving(data) ? kArchiving : kArchive);
    SetButtonOff(s.p.archive, Moving(data), Moving(data), s.p.setup_guide, s.archive_parked, /*park_unringed=*/false);
}

// Why Format SD or Archive recordings is disabled, said in words the screen already shows and linked to it: the wait
// toast. Called after the toast is told, so the wait's words exist.
void LinkReason(const SettingsData &data)
{
    widgets::LinkDisabledReason(s.p.format, Busy(data) ? widgets::ToastNow().words : nullptr);
    widgets::LinkDisabledReason(s.p.archive, Moving(data) ? widgets::ToastNow().words : nullptr);
}

// The wait's words for a move under way: how many have moved, of how many.
const char *ArchiveWaitWords(const ArchiveRequest &request)
{
    std::snprintf(s.archive_words, sizeof s.archive_words, kArchiveWait, static_cast<int>(request.moved),
                  static_cast<int>(request.total));
    return s.archive_words;
}

// Archive's news as the Toast, once, as the format's: a wait whenever the screen is built while it lasts, and drawn
// again at each step of its count; an outcome once in all.
void TellArchive(const ArchiveRequest &request)
{
    const bool outcome = request.phase != ArchivePhase::kIdle && request.phase != ArchivePhase::kMoving;
    if (request.phase == ArchivePhase::kIdle || (outcome && request.told)) {
        return;
    }
    if (!outcome) {
        ShowNews(s.p.root, widgets::ToastKind::kWait, ArchiveWaitWords(request), kFooterToastLowest);
        return;
    }
    widgets::ToastKind kind = widgets::ToastKind::kError;
    const auto say = [](const char *words) { std::snprintf(s.archive_words, sizeof s.archive_words, "%s", words); };
    const int moved = request.moved;
    switch (request.phase) {
    case ArchivePhase::kDone:
        kind = widgets::ToastKind::kDone;
        if (moved == 1) {
            say(kArchivedOne);
        } else {
            std::snprintf(s.archive_words, sizeof s.archive_words, kArchivedMany, moved);
        }
        break;
    case ArchivePhase::kNothing:
        kind = widgets::ToastKind::kInfo;
        say(kArchiveNothing);
        break;
    case ArchivePhase::kUnread:
        say(kArchiveUnread);
        break;
    case ArchivePhase::kNoCard:
        say(kArchiveGone);
        break;
    case ArchivePhase::kStopped:
        std::snprintf(s.archive_words, sizeof s.archive_words, kArchiveStopped, moved, static_cast<int>(request.total));
        break;
    case ArchivePhase::kIdle:
    case ArchivePhase::kMoving:
    case ArchivePhase::kFailed:
        say(kArchiveFailed);
        break;
    }
    ShowNews(s.p.root, kind, s.archive_words, kFooterToastLowest);
    MarkArchiveTold();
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

lv_obj_t *Button(lv_obj_t *section, const char *words, widgets::ButtonVariant variant, int32_t y,
                 lv_event_cb_t on_click)
{
    lv_obj_t *button = widgets::MakeButton(section, words, variant, kColumnW);
    lv_obj_add_flag(button, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(button, 0, y);
    lv_obj_add_event_cb(button, on_click, LV_EVENT_CLICKED, nullptr);
    return button;
}

// A toggle row 64 tall in its holder at `y`; the ring is round the toggle alone.
widgets::ToggleRow SettingRow(lv_obj_t *section, int32_t y, const char *name, bool on, lv_event_cb_t on_toggle)
{
    lv_obj_t *host = widgets::MakePlaced(section, 0, y, kColumnW, kRowH, true);
    const widgets::ToggleRow row = widgets::MakeToggleRow(host, name, on);
    lv_obj_add_event_cb(row.toggle, on_toggle, LV_EVENT_VALUE_CHANGED, nullptr);
    return row;
}

// The earlier firmware's rule between a section's two rows, as Home's: a hairline in the light dither, `xs` in from
// either side, over the rows' shared edge.
lv_obj_t *RowRule(lv_obj_t *section)
{
    lv_obj_t *rule = ui::NewRule(section, ui::RuleLook::kDither);
    lv_obj_add_flag(rule, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(rule, dt::kSpacingXs, kSecondRowY - 1);
    lv_obj_set_width(rule, kColumnW - 2 * dt::kSpacingXs);
    return rule;
}

// The access point's block under its row: `caption` in the name's x, its words and its place Layout's.
lv_obj_t *Description(lv_obj_t *section)
{
    lv_obj_t *label = ui::NewLabel(section, ui::Type::kCaption, "", false);
    ui::FitLineBox(label, ui::Type::kCaption);
    lv_obj_add_flag(label, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(label, 0, kDescY);
    lv_obj_set_width(label, kColumnW);
    lv_obj_add_flag(label, LV_OBJ_FLAG_HIDDEN);
    return label;
}

void BuildNetwork()
{
    s.network = widgets::MakeSection(s.p.view);
    s.p.h_network = Heading(s.network, kNetwork);
    s.p.wifi = SettingRow(s.network, kFirstRowY, kWifi, true, OnWifiToggled);
    s.p.rule = RowRule(s.network);
    s.p.access_point = SettingRow(s.network, kSecondRowY, kAccessPoint, false, OnAccessPointToggled);
    // The access point's network and address, shown only while the access point is on.
    s.p.description = Description(s.network);
}

void BuildVoice()
{
    s.voice = widgets::MakeSection(s.p.view);
    s.p.h_voice = Heading(s.voice, kVoice);
    s.p.mic = SettingRow(s.voice, kFirstRowY, kMic, true, OnMicToggled);
    s.p.voice_rule = RowRule(s.voice);
    s.p.wake_word = SettingRow(s.voice, kSecondRowY, kWakeWord, true, OnWakeWordToggled);
    s.wake_host = lv_obj_get_parent(s.p.wake_word.root);
}

// Storage: the heading, the SD card's status, then Scan files, Archive recordings, Format SD and Setup guide.
void BuildStorage()
{
    lv_obj_t *section = widgets::MakeSection(s.p.view);
    lv_obj_set_height(section, kStorageH);
    s.p.h_storage = Heading(section, kStorage);
    s.status = widgets::MakePlaced(section, 0, kStatusY, kColumnW, kStatusH, false);
    s.p.sd_icon = widgets::MakeGlyphImage(s.status, widgets::Glyph::kSdCard);
    lv_obj_update_layout(s.status);
    lv_obj_set_pos(s.p.sd_icon, (dt::kSpacingIcon - lv_obj_get_width(s.p.sd_icon)) / 2, (kStatusH - lv_obj_get_height(s.p.sd_icon)) / 2);
    s.p.sd_bar = widgets::MakeProgressBar(s.status, kColumnW - kBarX);
    lv_obj_set_pos(s.p.sd_bar.root, kBarX, 0);
    s.p.sd_label = ui::NewLine(s.status, ui::Type::kCaption, kSdCard);
    lv_obj_set_pos(s.p.sd_label, kBarX, dt::kSpacingProgress + dt::kSpacingXs);
    s.p.sd_free = ui::NewLine(s.status, ui::Type::kCaption, "");
    s.p.scan = Button(section, scan_files::kScanFiles, widgets::ButtonVariant::kOutline, kScanY, OnScan);
    s.p.archive = Button(section, kArchive, widgets::ButtonVariant::kOutline, kArchiveY, OnArchive);
    s.p.format = Button(section, kFormatSd, widgets::ButtonVariant::kAction, kFormatY, OnFormat);
    s.p.setup_guide = Button(section, kSetupGuide, widgets::ButtonVariant::kOutline, kSetupY, OnSetupGuide);
}

void Create(lv_obj_t *root, lv_group_t *, void *)
{
    StopKeyAfterPress();  // a retired Settings' wait, which its late delete has not stopped yet
    s = State{};
    s.p.root = root;
    widgets::SetToastGone(OnToastGone);
    // Settings' alone, and set for good: OnLift reads only s_key_after, which no Settings but the one up holds, so it is never cleared — a retired
    // Settings deleted late would clear the new one's.
    router::SetLiftObserver(OnLift);
    ui::StyleScreen(root);
    lv_obj_add_event_cb(root, OnRootDelete, LV_EVENT_DELETE, nullptr);
    s.p.bar = widgets::MakeStatusBar(root);

    s.p.title = widgets::MakePageTitle(root, kTitle, widgets::TitleSpot::kSettings);

    // The page, from the title's foot to the footer's top: it moves by rows, never by pixel, with the kit's scroll
    // indicator.
    s.p.view = widgets::MakeSectionView(root, kPageH);
    lv_obj_add_flag(s.p.view.frame, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(s.p.view.frame, kColumnX, kPageY);
    lv_obj_set_width(s.p.view.frame, kColumnW);
    BuildNetwork();
    BuildVoice();
    BuildStorage();

    s.p.footer = MakeFooterAtFoot(root, Here::kSettings);
    scan_files::Begin(root, s.p.view, s.p.scan);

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
    s.archive_seen = false;
    scan_files::Enter();
    const SettingsData &data = Settings();
    Apply(data, Status());
}

void Exit(void *)
{
    s.active = false;
}

// An overlay closed over Settings: what the card changed under it is drawn now. The key's news held is told only once the press that closed it has done
// its own work (TellKeyAfterPress): a dialog closes before it answers, so its answer — Format, which raises the format's wait — comes after this,
// and news told here would sound and be covered at once, never seen.
void OnCovered(bool covered, void *)
{
    if (covered) {
        return;
    }
    if (KeyNewsHeld()) {
        StartKeyAfterPress();  // before the redraw: its TellKey finds the wait and tells nothing
    }
    ShowIfStale();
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

// Whether the toast standing is a format's, an Archive's or a scan's outcome, told once and never again.
bool StorageOutcomeShowing()
{
    const ArchivePhase archive = Settings().archive.phase;
    const bool archived =
        archive != ArchivePhase::kIdle && archive != ArchivePhase::kMoving && ToastSays(s.archive_words);
    return ToastSays(kFormatDone) || ToastSays(kFormatFailed) || ToastSays(kFormatGone) || archived ||
           scan_files::OutcomeShowing();
}

// Whether a toast stands on Settings that is not the key's own news: a format's wait or outcome, any news a recording or its transcription ends with,
// or the error a press raised. It covers Settings for the key's news as an overlay does, so a redraw while it stands — the card's free space, a Wi-Fi
// change — tells nothing over it. Read from the toast itself, so a new outcome needs no list here.
bool OtherToastShowing()
{
    const widgets::ToastParts toast = widgets::ToastNow();
    if (!widgets::ToastShowing() || lv_obj_get_parent(toast.box) != s.p.root) {
        return false;
    }
    return !ToastSays(kKeySaved) && !ToastSays(kKeyDeleted) && !ToastSays(kKeyRefused);
}

// The key's news waits untold: a refusal held while Settings was covered, or any news TellKey held on top (a saved or a deleted Settings did not take
// is marked told by live_gemini, so only one TellKey held is untold). Told by OnToastGone or TellKeyAfterPress, or the next time Settings is on top.
bool KeyNewsHeld()
{
    const KeyNews &news = Settings().key;
    return news.kind != KeyNewsKind::kNone && !news.told;
}

// A recording open, from its start sound to its stop sound, and its save after it — the save sheet and "Saving recording…": the key's news counts
// Settings covered, so no toast and no sound lands in the clip, and a held refusal is never told just as the sheet closes, to be covered at once by the
// save's wait. It is told when the save's outcome goes (OnToastGone), or when Settings is next on top with nothing recording ("Fix it",
// FOLLOUP_UI_PORT §5; §19, The setup page's cue).
bool Recording()
{
    return Record().phase != RecordPhase::kIdle;
}

// The Gemini key's news as the Toast, once: the model keeps `told`, so a screen built again after it shows nothing and sounds nothing, and a refusal that came while Settings was covered is told
// here, the first time it is on top. Nothing is told while a format runs, a recording is open or being saved, or another toast stands on Settings
// (OtherToastShowing): told then it would take that toast's place. Nor while TellKeyAfterPress waits — for the press that took a toast away or closed
// an overlay (OnCovered's redraw among them) to do its own work, or for the unlock sound to end — whose run tells it. The lock screen's own news is
// told as that sound ends, before the wait's next run, so it stands first and holds the key's news as any toast does. The news waits, a saved or a
// deleted as a refusal does ("Show it after", the person, 2026-12-28; FOLLOUP_UI_PORT §19, What holds the key's news), and is told when that toast
// goes (OnToastGone), after the press, or the next time Settings is on top ("Show it on return").
void TellKey(const SettingsData &data)
{
    const KeyNews &news = data.key;
    if (news.kind == KeyNewsKind::kNone || news.told || Busy(data) || Moving(data) || Scanning(data) ||
        OtherToastShowing() || Recording() || s_key_after != nullptr) {
        return;
    }
    if (lock_screen::UnlockSounding()) {
        // Not made ready: TellKeyAfterPress asks again a period later, until the sound has played.
        s_key_after = lv_timer_create(TellKeyAfterPress, kKeyAfterPressMs, nullptr);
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
    if (!OnTop(s.p.root) || Recording()) {
        // Not on top, or a recording open or being saved: a saved or a deleted is dropped by the model; a refusal waits, and
        // is told when Settings is on top again (Enter, OnCovered), or when the recording's outcome toast goes (OnToastGone).
        return false;
    }
    // On top: told now, or held while something holds it (TellKey) — a format, a toast standing on Settings, a press still at work or the
    // unlock sound — whatever its kind.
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
    // A format's, an Archive's or a scan's outcome standing on the glass keeps it: it is told only once, and the toggle
    // Off says the rest (FOLLOUP_UI_PORT §19, The access point). So does an Archive's or a scan's wait, the one thing
    // that says why nothing responds.
    if (StorageOutcomeShowing() || Moving(Settings()) || Scanning(Settings())) {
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
    ShowVoice(Voice());
    Layout(data);
    widgets::UpdateSectionView(s.p.view);  // the sections stand as tall as they now are; the position shown stays
    ShowStorage(data);
    ShowFormatButton(data);
    ShowArchiveButton(data);
    // The mic says what is true: with no card recording cannot happen.
    SetFooterMic(s.p.footer, data.card ? widgets::MicState::kReady : widgets::MicState::kUnavailable);
    // News is told only while Settings is the screen on top; one that lands under another screen waits for `Enter`, untold.
    if (s.active && (!s.generation_seen || data.format.generation != s.generation)) {
        s.generation_seen = true;
        s.generation = data.format.generation;
        TellFormat(data.format);
    }
    if (s.active && (!s.archive_seen || data.archive.generation != s.archive_generation)) {
        s.archive_seen = true;
        s.archive_generation = data.archive.generation;
        TellArchive(data.archive);
    }
    scan_files::Show(data.scan, s.active);
    if (s.active) {
        TellKey(data);  // after the format's news, which it never takes the place of
        LinkReason(data);  // the wait toast's words exist only once it is told, on the screen on top
    }
    s.stale = false;  // the card as it is now is drawn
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
