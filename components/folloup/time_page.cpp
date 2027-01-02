#include "time_page.h"

#include <cstdint>
#include <cstdio>

#include "card.h"
#include "design_tokens.h"
#include "footer.h"
#include "language/language.h"
#include "language/strings.h"
#include "news.h"
#include "request_button.h"
#include "router/router.h"
#include "time_rules.h"
#include "ui.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"

namespace folloup::time_page {
namespace dt = design_tokens;

namespace {

// The accessible names that differ from the drawn words (`time_strings2.md`): never drawn, the device has no screen reader, so they are not in the
// words' table.
constexpr const char *kMeridiemName = "AM or PM";
constexpr const char *kSaveName = "Save time";
constexpr const char *kSyncName = "Sync time";
constexpr const char *kMonthNames[12] = {"January", "February", "March",     "April",   "May",      "June",
                                         "July",    "August",   "September", "October", "November", "December"};

// AM or PM as the roller draws it.
const char *AmPm(bool pm)
{
    return pm ? tr::kTimePm : tr::kTimeAm;
}

// The column is `edge`, 24 px, in from the glass's sides, 432 wide, as Settings' and Wi-Fi's are. From the top: the title `lg` under the status bar; the zone's name and field, `lg` under it; the
// time row's rollers with their names; `lg`; the date row's; and Sync and Save anchored `xl` over the footer's tiles, `step-gap` apart, half the column each, as Wi-Fi's Scan and Connect are.
// What is left between the date row and the buttons is the page's last gap (FOLLOUP_UI_PORT §17).
constexpr int32_t kColumnX = widgets::ColumnX(widgets::SideMargin::kEdge);
constexpr int32_t kColumnW = widgets::ColumnW(widgets::SideMargin::kEdge);
constexpr int32_t kButtonW = (kColumnW - dt::kSpacingStepGap) / 2;
constexpr int32_t kCaptionLine = dt::kTypographyCaption.line_px;
constexpr int32_t kTitleY = widgets::TitleY(widgets::TitleSpot::kColumn);
constexpr int32_t kZoneY = kTitleY + dt::kTypographyHeadline.line_px + dt::kSpacingLg;
constexpr int32_t kZoneH = kCaptionLine + dt::kSpacingPairSm + dt::kSpacingTarget;
constexpr int32_t kRollerH = 2 * dt::kSpacingXl + dt::kSpacing2xl;               // the kit's roller: 32, 48 and 32
constexpr int32_t kRollersH = kCaptionLine + dt::kSpacingStepGap + kRollerH;       // a roller and its name
constexpr int32_t kTimeY = kZoneY + kZoneH + dt::kSpacingLg;
constexpr int32_t kDateY = kTimeY + kRollersH + dt::kSpacingLg;
constexpr int32_t kSaveY = widgets::AnchoredButtonY(kGlassH);

static_assert(kTitleY == 68 && kZoneY == 140 && kZoneH == 104, "the title and the zone stand where the draft puts them: the name at y 140, the field under it");
static_assert(kTimeY == 268 && kRollersH == 156 && kDateY == 448 && kSaveY == 624, "the rows stand on the 26 px scale's 32 px name lines, and the buttons at y 624 over the tiles");
static_assert(kButtonW == 210, "Sync and Save are 210 wide each, as the draft puts them");

struct State {
    Parts p;
    bool active = false;           // Time is the screen on top: a screen that another covers tells no news, and tells it when it is back (`Enter`)
    bool save_seen = false;        // this screen has looked at the save's `generation`
    uint32_t save_generation = 0;
    bool sync_seen = false;        // and at the sync's
    uint32_t sync_generation = 0;
    uint32_t clock_revision = 0;   // the model's clock the rollers stand on
    uint32_t page_revision = 0;    // the setup page's last zone or clock the page has followed
    // A roller kept a change, or a zone was chosen, and neither Save nor Sync has taken it: the earlier firmware's
    // `user_edited_`, which keeps a Sync's time off the rollers; the field is held by `zone_picked`.
    bool edited = false;
    // A roller kept a change since the last Save: only then does Save write the clock, and the rollers no longer
    // follow the setup page (FOLLOUP_UI_PORT §17).
    bool time_edited = false;
    // A zone was chosen in the field since Save or Sync took one: only then do they write the zone, and the field no
    // longer follows a Sync's answer or the setup page.
    bool zone_picked = false;
    bool net_pending = false;   // a Sync's time, or the setup page's, came while a roller was open: shown as it closes
    bool pending_page = false;  // and it is the setup page's: shown unless the rollers hold an edit (RollersHeld)
    bool sync_took_edits = false;  // Sync cleared `edited` and `time_edited` for the network's time to replace the rollers; a sync that fails gives the rollers' edit back
    bool time_edited_before = false, net_pending_before = false;  // what Sync found: the rollers' edit, and a network time that waited for an open roller
    lv_obj_t *parked = nullptr;       // the last roller, where the ring waits while Save is disabled; nullptr when it was not ringed on Save
    lv_obj_t *parked_sync = nullptr;  // and while Sync is
    lv_obj_t *last_roller = nullptr;  // the walk's roller before Sync: Year, and Day in Chinese
};
State s;

bool SyncBusy(const TimeData &data)
{
    return data.sync.phase == TimePhase::kStarted;
}

void LinkReason(const TimeData &data);

// An outcome toast that replaced the wait has gone, at a press or after its 5 s, and the sync still runs: the wait shows again and is Save's linked reason again, so a busy Save always has its reason on
// screen (FOLLOUP_UI_PORT §17 and §10, as Vibe check's).
void OnToastGone()
{
    if (s.p.root != nullptr && s.active && SyncBusy(Time())) {
        ShowNews(s.p.root, widgets::ToastKind::kWait, tr::kTimeSyncWait, kFootButtonToastLowest);
        LinkReason(Time());
    }
}

void OnRootDelete(lv_event_t *e)
{
    if (lv_event_get_target_obj(e) == s.p.root) {
        widgets::ClearToastGone(OnToastGone);  // only its own: the next screen may have set its callback already
        s = State{};
    }
}

// A row of rollers: the column wide, the rollers dividing it equally `spacing.sm` apart (DESIGN → Exceptions → The rollers side by side).
lv_obj_t *RollerRow(lv_obj_t *parent, int32_t y)
{
    lv_obj_t *row = widgets::MakeStack(parent, {.row = true, .gap = dt::kSpacingSm, .rings_out = true});
    lv_obj_add_flag(row, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(row, kColumnX, y);
    lv_obj_set_size(row, kColumnW, LV_SIZE_CONTENT);
    return row;
}

// The three rollers of a row at the draft's widths, 139, 138 and 139: the kit's flex share would hand the odd pixel to the second, which would move the third's left edge by one.
void SetRowWidths(const widgets::Roller &a, const widgets::Roller &b, const widgets::Roller &c)
{
    const int32_t share = kColumnW - 2 * dt::kSpacingSm;
    const int32_t outer = (share + 1) / 3;  // 139 of 416: the two outer rollers take the rounding up, the middle one what is left
    const int32_t widths[3] = {outer, share - 2 * outer, outer};
    const widgets::Roller *const rollers[3] = {&a, &b, &c};
    for (int i = 0; i < 3; ++i) {
        lv_obj_set_flex_grow(rollers[i]->frame, 0);
        lv_obj_set_width(rollers[i]->frame, widths[i]);
    }
}

// --- The rollers' values ----------------------------------------------------------------------------------------------------------------------

widgets::Roller *const kRollers[] = {&s.p.hour, &s.p.minute, &s.p.meridiem, &s.p.month, &s.p.day, &s.p.year};

TimeClock RollersClock()
{
    return {static_cast<int16_t>(widgets::RollerValue(s.p.year)), static_cast<int8_t>(widgets::RollerValue(s.p.month)), static_cast<int8_t>(widgets::RollerValue(s.p.day)),
            static_cast<int8_t>(widgets::RollerValue(s.p.hour)), static_cast<int8_t>(widgets::RollerValue(s.p.minute)), widgets::RollerSelected(s.p.meridiem) == 1};
}

// The Day roller stops at the chosen month's last day, leap years counted, and a day past it comes in to it (the person's ruling, FOLLOUP_UI_PORT §5).
void ClampDay()
{
    widgets::SetRollerCount(s.p.day, time_rules::DaysInMonth(widgets::RollerValue(s.p.year), widgets::RollerValue(s.p.month)));
}

// The rollers on `clock`, except a roller that is open for editing, which is left as it is; the screen shows the rest when it closes (`net_pending`).
void ShowClock(const TimeClock &clock)
{
    bool left = false;
    const auto number = [&](const widgets::Roller &roller, int value) {
        if (widgets::RollerOpen(roller)) {
            left = true;
        } else {
            widgets::SetRollerValue(roller, value);
        }
    };
    number(s.p.hour, clock.hour);
    number(s.p.minute, clock.minute);
    if (widgets::RollerOpen(s.p.meridiem)) {
        left = true;
    } else {
        widgets::SetRoller(s.p.meridiem, clock.pm ? 1 : 0);
    }
    number(s.p.year, clock.year);
    number(s.p.month, clock.month);
    if (widgets::RollerOpen(s.p.day)) {
        left = true;
    } else {
        ClampDay();  // the month the rollers stand on now, which may be the old one when the Month or the Year was left open
        widgets::SetRollerValue(s.p.day, clock.day);
    }
    s.net_pending = left;
}

// The rollers hold the person's time against the setup page's: a roller kept a change, or a Sync still running took
// one off them, which a failed Sync gives back (`RestoreEdits`).
bool RollersHeld()
{
    return s.time_edited || (s.sync_took_edits && s.time_edited_before);
}

// A roller has closed, kept or not: the Day roller's length follows the month and the year, and the time that waited
// for it shows — a Sync's unless the page is edited, the setup page's unless the rollers are.
void OnRollerClosed()
{
    ClampDay();
    if (s.net_pending && !(s.pending_page ? RollersHeld() : s.edited)) {
        s.net_pending = false;
        ShowClock(Time().clock);
    }
}

// The setup page set the zone or the clock: the zone's field follows unless the person picked a zone, and the six
// rollers follow as one moment unless they hold the person's time — each part on its own, so Save writes nothing the
// screen does not show (FOLLOUP_UI_PORT §17, What follows the setup page). An open roller is left as it is, and shows
// the page's time when it closes unchanged; the open sheet is left alone, and the field under it follows. No ring
// moves and no toast shows.
void FollowPage(const TimeData &data)
{
    if (!s.zone_picked) {
        widgets::SetDropdownSelected(s.p.zone, data.zone);
    }
    if (!RollersHeld()) {
        ShowClock(data.clock);
        s.pending_page = s.net_pending;
    }
}

// A roller kept a change: the page is edited, and a new month or year may shorten the Day roller.
void OnRollerKept(lv_event_t *e)
{
    s.edited = true;
    s.time_edited = true;
    lv_obj_t *roller = lv_event_get_target_obj(e);
    if (roller == s.p.month.root || roller == s.p.year.root) {
        ClampDay();
    }
}

void OnRollerState(lv_event_t *e)
{
    if (s.p.root != nullptr && (lv_event_get_prev_state(e) & LV_STATE_EDITED) != 0 && !lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_EDITED)) {
        OnRollerClosed();
    }
}

void OnZoneChosen(lv_event_t *)
{
    s.edited = true;  // the earlier firmware's `SetTimezoneByIndex` marks the page edited
}

// Any row the person chose on the sheet, the checked one too: the one a setup page's zone may have left stale is still
// a pick, which Save and Sync then write.
void OnZonePicked(lv_event_t *)
{
    s.zone_picked = true;
}

// The zone Save and Sync write: the field's when the person picked one, and none otherwise (-1).
int PickedZone()
{
    return s.zone_picked ? widgets::DropdownSelected(s.p.zone) : -1;
}

// --- The news ---------------------------------------------------------------------------------------------------------------------------------

// The save's outcome as the Toast, once: it lands at once, so there is no wait.
void TellSave(const TimeRequest &request)
{
    const bool done = request.phase == TimePhase::kSucceeded;
    if ((!done && request.phase != TimePhase::kFailed) || request.told) {
        return;
    }
    ShowNews(s.p.root, done ? widgets::ToastKind::kDone : widgets::ToastKind::kError, done ? tr::kTimeSaved : tr::kTimeSaveFailed, kFootButtonToastLowest);
    MarkTimeSaveTold();
}

// The sync's news once: a wait shows whenever the screen is built while it lasts; an outcome shows once, the first time any screen is built or open after it, and a screen built again after that
// shows nothing and sounds nothing (as Summary's, FOLLOUP_UI_PORT §9). The model keeps `told`, so it outlives the screen.
void TellSync(const TimeRequest &request)
{
    const bool outcome = request.phase == TimePhase::kSucceeded || request.phase == TimePhase::kFailed;
    if (outcome && request.told) {
        return;
    }
    switch (request.phase) {
    case TimePhase::kIdle:
        break;
    case TimePhase::kStarted:
        ShowNews(s.p.root, widgets::ToastKind::kWait, tr::kTimeSyncWait, kFootButtonToastLowest);
        break;
    case TimePhase::kSucceeded:
        ShowNews(s.p.root, widgets::ToastKind::kDone, tr::kTimeSynced, kFootButtonToastLowest);
        break;
    case TimePhase::kFailed:
        ShowNews(s.p.root, widgets::ToastKind::kError, tr::kTimeSyncFailed, kFootButtonToastLowest);
        break;
    case TimePhase::kOffline:
        break;  // the model's guard: Sync is disabled with no network joined, so a press never reaches it and nothing is told
    }
    if (outcome) {
        MarkTimeSyncTold();
    }
}

// News is told only while Time is the screen on top; one that lands under another screen waits for `Enter`, untold.
void Tell(const TimeData &data)
{
    if (!s.save_seen || data.save.generation != s.save_generation) {
        s.save_seen = true;
        s.save_generation = data.save.generation;
        TellSave(data.save);
    }
    if (!s.sync_seen || data.sync.generation != s.sync_generation) {
        s.sync_seen = true;
        s.sync_generation = data.sync.generation;
        TellSync(data.sync);
    }
}

// Save and Sync are both disabled while a sync runs, in the kit's disabled face, the wait toast their linked reason; the ring waits on the walk's roller before Sync (Year, or Day in Chinese) and goes back
// when the sync ends, if the person has not moved it, as Summarize's does (FOLLOUP_UI_PORT §9, §17). Their words stay "Save" and "Sync": the approved words have no busy label.
// Sync is disabled too while no network is joined, the same face: Save keeps the rollers' time with no network, so it stays enabled. A ring on Sync when the network goes moves to Year and, as
// for any button disabled for a cause, is not given back when the cause clears (DESIGN → Components → States → Busy; the person, 2026-12-25: "sync with no wifi saves nothing, should be disabled button").
void ShowButtons(const TimeData &data)
{
    SetButtonOff(s.p.sync, SyncBusy(data) || !data.connected, SyncBusy(data), s.last_roller, s.parked_sync, /*park_unringed=*/false);
    SetButtonOff(s.p.save, SyncBusy(data), SyncBusy(data), s.last_roller, s.parked, /*park_unringed=*/false);
}

// Why they are disabled, said in words the screen already shows and linked to them: the wait toast. Called after the toast is told, so the wait's words exist.
void LinkReason(const TimeData &data)
{
    lv_obj_t *reason = SyncBusy(data) ? widgets::ToastNow().words : nullptr;
    widgets::LinkDisabledReason(s.p.sync, reason);
    widgets::LinkDisabledReason(s.p.save, reason);
}

// A sync that ended in failure gives back the rollers' edit that Sync took off them: nothing replaced it, so Save can still keep it. Only the rollers' edit: Sync kept the zone before it asked, so a zone
// pick alone is no longer pending, and the rollers follow the next Sync again. Or-ed, so a roller edited while the sync ran stays edited, and the network's time that waited for an open roller waits still.
void RestoreEdits(const TimeData &data)
{
    if (s.sync_took_edits && data.sync.phase != TimePhase::kStarted) {
        if (data.sync.phase == TimePhase::kFailed) {
            s.time_edited = s.time_edited || s.time_edited_before;
            s.edited = s.edited || s.time_edited_before;
            s.net_pending = s.net_pending || s.net_pending_before;
        }
        s.sync_took_edits = false;
    }
}

// --- What a press does ------------------------------------------------------------------------------------------------------------------------

// Save keeps a picked zone and, when a roller was edited or the clock was never set, the rollers' time, with Wi-Fi or without; it never asks the network. A zone alone leaves a set clock running.
// What was edited is kept, so the rollers follow the next Sync again; a failed save leaves the rollers' time edited, so Save again tries it again.
void OnSave(lv_event_t *)
{
    if (s.p.root == nullptr || SyncBusy(Time())) {
        return;
    }
    const bool time_edited = s.time_edited, zone_picked = s.zone_picked;
    const uint32_t save_before = Time().save.generation;
    const int zone = PickedZone();
    s.edited = false;
    s.time_edited = false;
    s.zone_picked = false;
    s.net_pending = false;
    SaveTime(zone, RollersClock(), time_edited);
    const TimeData &data = Time();
    const bool failed = data.save.generation != save_before && data.save.phase == TimePhase::kFailed;
    s.time_edited = time_edited && failed;
    s.zone_picked = zone_picked && failed;
    Apply(data, Status());
}

// Sync keeps a picked zone and asks the network for the time; with no network joined it is disabled and is never pressed. A time set in the rollers and not saved was never kept, so the network's time
// replaces it: the page is no longer edited for the rollers, and if the sync then fails they are given back (`RestoreEdits`).
void OnSync(lv_event_t *)
{
    if (s.p.root == nullptr || SyncBusy(Time())) {
        return;
    }
    const bool time_edited = s.time_edited, net_pending = s.net_pending;
    const uint32_t sync_before = Time().sync.generation;
    SyncTime(PickedZone());
    const TimeData &data = Time();
    if (data.sync.generation != sync_before && data.sync.phase == TimePhase::kStarted) {
        s.sync_took_edits = true;
        s.time_edited_before = time_edited;
        s.net_pending_before = net_pending;
        s.edited = false;
        s.time_edited = false;
        s.zone_picked = false;  // Sync kept it before it asked
        s.net_pending = false;
    }
    Apply(data, Status());
}

// The time, then the date: each a row of three rollers, made in the order they are drawn, which is the walk's. Chinese
// puts AM or PM before the hour, as it says them, and the year before the month and the day (APP_ARCHITECTURE §13).
void BuildTimeRow(const TimeData &data, bool chinese)
{
    s.p.time_row = RollerRow(s.p.root, kTimeY);
    const auto make_meridiem = [&data] {
        widgets::RollerSpec meridiem{};
        meridiem.name = tr::kTimeAmpm;
        meridiem.count = 2;
        meridiem.label = [](int index, char *, size_t, void *) -> const char * { return AmPm(index == 1); };
        meridiem.selected = data.clock.pm ? 1 : 0;
        meridiem.step = 1;
        s.p.meridiem = widgets::MakeRoller(s.p.time_row, meridiem);
    };
    if (chinese) {
        make_meridiem();
    }
    s.p.hour = widgets::MakeNumberRoller(s.p.time_row, tr::kTimeHour, 1, 12, 1, 2, true, data.clock.hour);
    s.p.minute = widgets::MakeNumberRoller(s.p.time_row, tr::kTimeMinute, 0, 59, 1, 2, true, data.clock.minute);
    if (chinese) {
        SetRowWidths(s.p.meridiem, s.p.hour, s.p.minute);
    } else {
        make_meridiem();
        SetRowWidths(s.p.hour, s.p.minute, s.p.meridiem);
    }
}

void BuildDateRow(const TimeData &data, bool chinese)
{
    s.p.date_row = RollerRow(s.p.root, kDateY);
    const auto make_year = [&data] {
        s.p.year = widgets::MakeNumberRoller(s.p.date_row, tr::kTimeYear, time_rules::kFirstYear, time_rules::kLastYear, 1, 4, false, data.clock.year);
    };
    if (chinese) {
        make_year();
    }
    s.p.month = widgets::MakeNumberRoller(s.p.date_row, tr::kTimeMonth, 1, 12, 1, 2, true, data.clock.month);
    s.p.day = widgets::MakeNumberRoller(s.p.date_row, tr::kTimeDay, 1, 31, 1, 2, false, data.clock.day);
    if (chinese) {
        SetRowWidths(s.p.year, s.p.month, s.p.day);
        s.last_roller = s.p.day.root;
    } else {
        make_year();
        SetRowWidths(s.p.month, s.p.day, s.p.year);
        s.last_roller = s.p.year.root;
    }
    ClampDay();
    widgets::SetRollerValue(s.p.day, data.clock.day);
}

void BuildPage()
{
    lv_obj_t *root = s.p.root;
    const TimeData &data = Time();

    // The zone: its name above the field, the field a stop; OK opens the select sheet, the sheet's title the field's name.
    lv_obj_t *zone_host = widgets::MakePlaced(root, kColumnX, kZoneY, kColumnW, kZoneH);
    s.p.zone = widgets::MakeDropdown(zone_host, tr::kTimeZone, TimeZoneNames(), kTimeZoneCount, data.zone, widgets::DropdownName::kAbove);
    lv_obj_add_event_cb(s.p.zone->field, OnZoneChosen, LV_EVENT_VALUE_CHANGED, nullptr);
    lv_obj_add_event_cb(s.p.zone->field, OnZonePicked, LV_EVENT_READY, nullptr);

    const bool chinese = language::Shown() == language::Language::kChinese;
    BuildTimeRow(data, chinese);
    BuildDateRow(data, chinese);
    for (widgets::Roller *roller : kRollers) {
        lv_obj_add_event_cb(roller->root, OnRollerKept, LV_EVENT_VALUE_CHANGED, nullptr);
        lv_obj_add_event_cb(roller->root, OnRollerState, LV_EVENT_STATE_CHANGED, nullptr);
    }

    // Sync, the outline, then Save, the page's one action: half the column each, `step-gap` apart, as Wi-Fi's Scan and Connect.
    // Sync is made before Save because the focus walk follows creation order (both are IGNORE_LAYOUT).
    s.p.sync = widgets::MakeButton(root, tr::kTimeSync, widgets::ButtonVariant::kOutline, kButtonW);
    lv_obj_add_flag(s.p.sync, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(s.p.sync, kColumnX, kSaveY);
    lv_obj_add_event_cb(s.p.sync, OnSync, LV_EVENT_CLICKED, nullptr);
    s.p.save = widgets::MakeButton(root, tr::kCommonSave, widgets::ButtonVariant::kAction, kButtonW);
    lv_obj_add_flag(s.p.save, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(s.p.save, kColumnX + kButtonW + dt::kSpacingStepGap, kSaveY);
    lv_obj_add_event_cb(s.p.save, OnSave, LV_EVENT_CLICKED, nullptr);
    s.clock_revision = data.clock_revision;
    s.page_revision = data.page_revision;
}

void Create(lv_obj_t *root, lv_group_t *, void *)
{
    s = State{};
    s.p.root = root;
    widgets::SetToastGone(OnToastGone);
    ui::StyleScreen(root);
    lv_obj_add_event_cb(root, OnRootDelete, LV_EVENT_DELETE, nullptr);
    s.p.bar = widgets::MakeStatusBar(root);

    s.p.title = widgets::MakePageTitle(root, tr::kTimeTitle, widgets::TitleSpot::kColumn);

    BuildPage();
    s.p.footer = MakeFooterAtFoot(root, Here::kTime);

    const TimeData &data = Time();
    Apply(data, Status());
    // The screen opens on the zone, with no ring.
    lv_group_focus_obj(s.p.zone->field);
}

// The screen is on top: tell the news that landed while another screen covered it, or the wait that still runs, once.
void Enter(void *)
{
    if (s.p.root == nullptr) {
        return;
    }
    s.active = true;
    widgets::SetToastGone(OnToastGone);
    s.save_seen = false;
    s.sync_seen = false;
    const TimeData &data = Time();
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

void Apply(const TimeData &data, const widgets::DeviceStatus &status)
{
    if (s.p.root == nullptr) {
        return;
    }
    widgets::SetStatusBar(s.p.bar, status);
    // The rollers and the zone follow a Sync's time, but never what the person edited and has not saved: the field
    // keeps a zone picked, the checked row tapped again included, which chose no new zone.
    if (data.clock_revision != s.clock_revision) {
        s.clock_revision = data.clock_revision;
        if (!s.zone_picked) {
            widgets::SetDropdownSelected(s.p.zone, data.zone);
        }
        if (!s.edited) {
            ShowClock(data.clock);
            s.pending_page = false;
        }
    }
    if (data.page_revision != s.page_revision) {
        s.page_revision = data.page_revision;
        FollowPage(data);
    }
    RestoreEdits(data);
    ShowButtons(data);
    if (s.active) {
        Tell(data);
        LinkReason(data);  // the wait toast's words exist only once it is told, on the screen on top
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

const char *AccessibleName(lv_obj_t *control, char *out, size_t size)
{
    out[0] = '\0';
    if (s.p.root == nullptr || control == nullptr) {
        return out;
    }
    if (control == s.p.zone->field) {
        std::snprintf(out, size, "%s, %s", static_cast<const char *>(tr::kTimeZone), TimeZoneNames()[widgets::DropdownSelected(s.p.zone)]);
    } else if (control == s.p.hour.root) {
        std::snprintf(out, size, "%s, %d", static_cast<const char *>(tr::kTimeHour), widgets::RollerValue(s.p.hour));
    } else if (control == s.p.minute.root) {
        std::snprintf(out, size, "%s, %d", static_cast<const char *>(tr::kTimeMinute), widgets::RollerValue(s.p.minute));
    } else if (control == s.p.meridiem.root) {
        std::snprintf(out, size, "%s, %s", kMeridiemName, AmPm(widgets::RollerSelected(s.p.meridiem) == 1));
    } else if (control == s.p.month.root) {
        std::snprintf(out, size, "%s, %s", static_cast<const char *>(tr::kTimeMonth), kMonthNames[widgets::RollerValue(s.p.month) - 1]);
    } else if (control == s.p.day.root) {
        std::snprintf(out, size, "%s, %d", static_cast<const char *>(tr::kTimeDay), widgets::RollerValue(s.p.day));
    } else if (control == s.p.year.root) {
        std::snprintf(out, size, "%s, %d", static_cast<const char *>(tr::kTimeYear), widgets::RollerValue(s.p.year));
    } else if (control == s.p.sync) {
        std::snprintf(out, size, "%s", kSyncName);
    } else if (control == s.p.save) {
        std::snprintf(out, size, "%s", kSaveName);
    }
    return out;
}

}  // namespace folloup::time_page
