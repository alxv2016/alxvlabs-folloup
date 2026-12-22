#include "time_page.h"

#include <cstdint>
#include <cstdio>

#include "card.h"
#include "design_tokens.h"
#include "footer.h"
#include "news.h"
#include "request_button.h"
#include "router/router.h"
#include "time_rules.h"
#include "ui.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"

namespace folloup::time_page {
namespace dt = design_tokens;
namespace tr = time_rules;

namespace {

// The words only Time says: `time_strings2.md` (FOLLOUP_UI_PORT §5, §17). A curly apostrophe is \xE2\x80\x99 and the ellipsis \xE2\x80\xA6.
constexpr const char *kTitle = "Time";
constexpr const char *kZoneName = "Time zone";  // the field's name above it, and the select sheet's title
constexpr const char *kHour = "Hour";
constexpr const char *kMinute = "Minute";
constexpr const char *kMeridiem = "AM/PM";
constexpr const char *kMonth = "Month";
constexpr const char *kDay = "Day";
constexpr const char *kYear = "Year";
constexpr const char *kSave = "Save";
constexpr const char *kSaved = "Time saved";
constexpr const char *kSaveFailed = "Couldn\xE2\x80\x99t save the time. Try again.";
constexpr const char *kSyncWait = "Syncing time\xE2\x80\xA6";
constexpr const char *kSynced = "Time synced";
constexpr const char *kSyncFailed = "Couldn\xE2\x80\x99t sync the time. Try again.";
// The accessible names that differ from the drawn words (`time_strings2.md`): never drawn, the device has no screen reader.
constexpr const char *kMeridiemName = "AM or PM";
constexpr const char *kSaveName = "Save time";
constexpr const char *kMonthNames[12] = {"January", "February", "March",     "April",   "May",      "June",
                                         "July",    "August",   "September", "October", "November", "December"};
constexpr const char *kAmPm[2] = {"AM", "PM"};

// The column is `edge`, 24 px, in from the glass's sides, 432 wide, as Settings' and Wi-Fi's are. From the top: the title `lg` under the status bar; the zone's name and field, `lg` under it; the
// time row's rollers with their names; `lg`; the date row's; and Save anchored `xl` over the footer's tiles, as Wi-Fi's buttons are. What is left between the date row and Save is the page's
// last gap (FOLLOUP_UI_PORT §17).
constexpr int32_t kColumnX = dt::kSpacingEdge;
constexpr int32_t kColumnW = dt::kSpacingContent;
constexpr int32_t kCaptionLine = dt::kTypographyCaption.line_px;
constexpr int32_t kTitleY = dt::kSpacingStatusBar + dt::kSpacingLg;
constexpr int32_t kZoneY = kTitleY + dt::kTypographyHeadline.line_px + dt::kSpacingLg;
constexpr int32_t kZoneH = kCaptionLine + dt::kSpacingPairSm + dt::kSpacingTarget;
constexpr int32_t kRollerH = 2 * dt::kSpacingXl + dt::kSpacing2xl;               // the kit's roller: 32, 48 and 32
constexpr int32_t kRollersH = kCaptionLine + dt::kSpacingStepGap + kRollerH;       // a roller and its name
constexpr int32_t kTimeY = kZoneY + kZoneH + dt::kSpacingLg;
constexpr int32_t kDateY = kTimeY + kRollersH + dt::kSpacingLg;
constexpr int32_t kTilesTop = kGlassH - dt::kSpacingFooter + (dt::kSpacingFooter - dt::kSpacingTarget) / 2;
constexpr int32_t kSaveY = kTilesTop - dt::kSpacingXl - dt::kSpacingTarget;

static_assert(kTitleY == 68 && kZoneY == 140 && kZoneH == 104, "the title and the zone stand where the draft puts them: the name at y 140, the field under it");
static_assert(kTimeY == 268 && kRollersH == 156 && kDateY == 448 && kSaveY == 624, "the rows stand on the 26 px scale's 32 px name lines, and Save at y 624 over the tiles");

struct State {
    Parts p;
    bool active = false;           // Time is the screen on top: a screen that another covers tells no news, and tells it when it is back (`Enter`)
    bool save_seen = false;        // this screen has looked at the save's `generation`
    uint32_t save_generation = 0;
    bool sync_seen = false;        // and at the sync's
    uint32_t sync_generation = 0;
    uint32_t clock_revision = 0;   // the model's clock the rollers stand on
    bool edited = false;           // a roller kept a change, or a zone was chosen, and Save has not kept it: the earlier firmware's `user_edited_`, which keeps the network's time off the rollers
    bool time_edited = false;      // a roller kept a change since the last Save: only then does Save write the clock (FOLLOUP_UI_PORT §17)
    bool net_pending = false;      // the network's time arrived while a roller was open: it is shown when that roller closes
    lv_obj_t *parked = nullptr;    // the Year roller, where the ring waits while Save is disabled; nullptr when it was not ringed on Save
};
State s;

bool SyncBusy(const TimeData &data)
{
    return data.sync.phase == TimePhase::kStarted;
}

void LinkReason(const TimeData &data);

// An outcome toast that replaced the wait has gone, at a press, and the sync still runs: the wait shows again and is Save's linked reason again, so a busy Save always has its reason on
// screen (FOLLOUP_UI_PORT §17 and §10, as Vibe check's).
void OnToastGone()
{
    if (s.p.root != nullptr && s.active && SyncBusy(Time())) {
        ShowNews(s.p.root, widgets::ToastKind::kWait, kSyncWait, kFootButtonToastLowest);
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

// A plain container placed by hand, letting its children's rings out.
lv_obj_t *Host(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *obj = card::Plain(parent);
    lv_obj_add_flag(obj, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    ui::LetRingOut(obj);
    return obj;
}

// A row of rollers: the column wide, the rollers dividing it equally `spacing.sm` apart (DESIGN → Exceptions → The rollers side by side).
lv_obj_t *RollerRow(lv_obj_t *parent, int32_t y)
{
    lv_obj_t *row = Host(parent, kColumnX, y, kColumnW, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row, dt::kSpacingSm, 0);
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
    widgets::SetRollerCount(s.p.day, tr::DaysInMonth(widgets::RollerValue(s.p.year), widgets::RollerValue(s.p.month)));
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

// A roller has closed, kept or not: the Day roller's length follows the month and the year, and the network's time that waited for it shows.
void OnRollerClosed()
{
    ClampDay();
    if (s.net_pending && !s.edited) {
        s.net_pending = false;
        ShowClock(Time().clock);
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

// --- The news ---------------------------------------------------------------------------------------------------------------------------------

// The save's outcome as the Toast, once: it lands at once, so there is no wait.
void TellSave(const TimeRequest &request)
{
    const bool done = request.phase == TimePhase::kSucceeded;
    if ((!done && request.phase != TimePhase::kFailed) || request.told) {
        return;
    }
    ShowNews(s.p.root, done ? widgets::ToastKind::kDone : widgets::ToastKind::kError, done ? kSaved : kSaveFailed, kFootButtonToastLowest);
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
        ShowNews(s.p.root, widgets::ToastKind::kWait, kSyncWait, kFootButtonToastLowest);
        break;
    case TimePhase::kSucceeded:
        ShowNews(s.p.root, widgets::ToastKind::kDone, kSynced, kFootButtonToastLowest);
        break;
    case TimePhase::kFailed:
        ShowNews(s.p.root, widgets::ToastKind::kError, kSyncFailed, kFootButtonToastLowest);
        break;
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

// Save is disabled while a sync runs, in the kit's disabled face, the wait toast its linked reason; the ring waits on the Year roller before it and goes back when the sync ends, if the person
// has not moved it, as Summarize's does (FOLLOUP_UI_PORT §9, §17). Its words stay "Save": the approved words have no busy label.
void ShowSave(const TimeData &data)
{
    SetButtonOff(s.p.save, SyncBusy(data), SyncBusy(data), s.p.year.root, s.parked, /*park_unringed=*/false);
}

// Why Save is disabled, said in words the screen already shows and linked to it: the wait toast. Called after the toast is told, so the wait's words exist.
void LinkReason(const TimeData &data)
{
    widgets::LinkDisabledReason(s.p.save, SyncBusy(data) ? widgets::ToastNow().words : nullptr);
}

// --- What a press does ------------------------------------------------------------------------------------------------------------------------

// Save keeps the zone and, with Wi-Fi connected, asks the network for the time; with none it keeps the rollers' time when a roller was edited, and leaves the clock running when only the zone was.
// What was edited is kept either way, so the rollers follow the clock again; a failed save leaves the rollers' time edited, so Save again tries it again.
void OnSave(lv_event_t *)
{
    if (s.p.root == nullptr || SyncBusy(Time())) {
        return;
    }
    const bool time_edited = s.time_edited;
    const uint32_t save_before = Time().save.generation;
    s.edited = false;
    s.time_edited = false;
    s.net_pending = false;
    SaveTime(widgets::DropdownSelected(s.p.zone), RollersClock(), time_edited);
    const TimeData &data = Time();
    s.time_edited = time_edited && data.save.generation != save_before && data.save.phase == TimePhase::kFailed;
    Apply(data, Status());
}

void BuildPage()
{
    lv_obj_t *root = s.p.root;
    const TimeData &data = Time();

    // The zone: its name above the field, the field a stop; OK opens the select sheet, the sheet's title the field's name.
    lv_obj_t *zone_host = Host(root, kColumnX, kZoneY, kColumnW, kZoneH);
    s.p.zone = widgets::MakeDropdown(zone_host, kZoneName, TimeZoneNames(), kTimeZoneCount, data.zone, widgets::DropdownName::kAbove);
    lv_obj_add_event_cb(s.p.zone->field, OnZoneChosen, LV_EVENT_VALUE_CHANGED, nullptr);

    // The time, then the date: each a row of three rollers in the walk's order.
    s.p.time_row = RollerRow(root, kTimeY);
    s.p.hour = widgets::MakeNumberRoller(s.p.time_row, kHour, 1, 12, 1, 2, true, data.clock.hour);
    s.p.minute = widgets::MakeNumberRoller(s.p.time_row, kMinute, 0, 59, 1, 2, true, data.clock.minute);
    widgets::RollerSpec meridiem{};
    meridiem.name = kMeridiem;
    meridiem.count = 2;
    meridiem.label = [](int index, char *, size_t, void *) { return kAmPm[index == 1 ? 1 : 0]; };
    meridiem.selected = data.clock.pm ? 1 : 0;
    meridiem.step = 1;
    s.p.meridiem = widgets::MakeRoller(s.p.time_row, meridiem);
    SetRowWidths(s.p.hour, s.p.minute, s.p.meridiem);

    s.p.date_row = RollerRow(root, kDateY);
    s.p.month = widgets::MakeNumberRoller(s.p.date_row, kMonth, 1, 12, 1, 2, true, data.clock.month);
    s.p.day = widgets::MakeNumberRoller(s.p.date_row, kDay, 1, 31, 1, 2, false, data.clock.day);
    s.p.year = widgets::MakeNumberRoller(s.p.date_row, kYear, tr::kFirstYear, tr::kLastYear, 1, 4, false, data.clock.year);
    SetRowWidths(s.p.month, s.p.day, s.p.year);
    ClampDay();
    widgets::SetRollerValue(s.p.day, data.clock.day);
    for (widgets::Roller *roller : kRollers) {
        lv_obj_add_event_cb(roller->root, OnRollerKept, LV_EVENT_VALUE_CHANGED, nullptr);
        lv_obj_add_event_cb(roller->root, OnRollerState, LV_EVENT_STATE_CHANGED, nullptr);
    }

    // Save, the page's one action, the column wide.
    s.p.save = widgets::MakeButton(root, kSave, widgets::ButtonVariant::kAction, kColumnW);
    lv_obj_add_flag(s.p.save, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(s.p.save, kColumnX, kSaveY);
    lv_obj_add_event_cb(s.p.save, OnSave, LV_EVENT_CLICKED, nullptr);
    s.clock_revision = data.clock_revision;
}

void Create(lv_obj_t *root, lv_group_t *, void *)
{
    s = State{};
    s.p.root = root;
    widgets::SetToastGone(OnToastGone);
    ui::StyleScreen(root);
    lv_obj_add_event_cb(root, OnRootDelete, LV_EVENT_DELETE, nullptr);
    s.p.bar = widgets::MakeStatusBar(root);

    s.p.title = ui::NewLine(root, ui::Type::kHeadline, kTitle);
    lv_obj_add_flag(s.p.title, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(s.p.title, kColumnX, kTitleY);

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
    // The rollers and the zone follow the clock when it changed under the screen, but never what the person edited and has not saved.
    if (data.clock_revision != s.clock_revision) {
        s.clock_revision = data.clock_revision;
        if (!s.edited) {
            widgets::SetDropdownSelected(s.p.zone, data.zone);
            ShowClock(data.clock);
        }
    }
    ShowSave(data);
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
        std::snprintf(out, size, "%s, %s", kZoneName, TimeZoneNames()[widgets::DropdownSelected(s.p.zone)]);
    } else if (control == s.p.hour.root) {
        std::snprintf(out, size, "%s, %d", kHour, widgets::RollerValue(s.p.hour));
    } else if (control == s.p.minute.root) {
        std::snprintf(out, size, "%s, %d", kMinute, widgets::RollerValue(s.p.minute));
    } else if (control == s.p.meridiem.root) {
        std::snprintf(out, size, "%s, %s", kMeridiemName, kAmPm[widgets::RollerSelected(s.p.meridiem) == 1 ? 1 : 0]);
    } else if (control == s.p.month.root) {
        std::snprintf(out, size, "%s, %s", kMonth, kMonthNames[widgets::RollerValue(s.p.month) - 1]);
    } else if (control == s.p.day.root) {
        std::snprintf(out, size, "%s, %d", kDay, widgets::RollerValue(s.p.day));
    } else if (control == s.p.year.root) {
        std::snprintf(out, size, "%s, %d", kYear, widgets::RollerValue(s.p.year));
    } else if (control == s.p.save) {
        std::snprintf(out, size, "%s", kSaveName);
    }
    return out;
}

}  // namespace folloup::time_page
