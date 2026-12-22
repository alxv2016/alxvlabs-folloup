// The live model (FOLLOUP_UI_PORT §19): slice 1, the card and the archive behind Home's counts, tracker and banners,
// the battery in the status bar, and Follow-ups' list and writes; slice 2, the clock in the status bar, Home's date line
// and Time's Save. Ported from the earlier firmware's dashboard coordinator, which mapped the archive's snapshot onto
// Home the same way.

#include "live_model.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

#include "app_hooks.h"
#include "devices.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "followups.h"
#include "home.h"
#include "live_lists.h"
#include "live_rules.h"
#include "lvgl_display.h"
#include "mock_model.h"
#include "recording_archive_service.h"
#include "recording_service.h"
#include "storage_service.h"
#include "time_rules.h"
#include "timezone_service.h"
#include "widgets/status_bar.h"

namespace folloup::live_model {
namespace {

namespace archive = recording_archive_service;

constexpr const char *kTag = "live";
// The battery is read once a minute: the gauge's level moves slower than that, and a changed one is a partial refresh
// of the status bar. With the clock set it is read as the minute turns, so the two share that one refresh.
constexpr uint32_t kStatusPeriodMs = 60 * 1000;
// Card detect is read this often: one GPIO read, and the bus only when the card came or went — a card that will not
// mount is tried once, not on every read.
constexpr uint32_t kCardPollMs = 2000;
// It mounts a card, scans the archive and runs home::Apply, and lists the card and runs followups::Apply, which lay
// out and draw Home and the timeline: 8192 bytes, 5064 of them never used after a listing it drew on a V1.0; the mark
// after a card comes or goes is still to read on the board (FOLLOUP_UI_PORT §19).
constexpr uint32_t kStatusStackBytes = 8192;
constexpr UBaseType_t kStatusPriority = 2;  // under LVGL's task and the input watcher
// The microphone's rate, which the seeded clips share so they read as the old's (16 kHz mono,
// STICKY_HARDWARE_SPECS §4).
constexpr uint32_t kSeedSampleRate = 16000;
constexpr int kSeedMax = 64;

// The data Home() and Status() return once SetLive has them. Written under the display's lock, or at boot before Home
// is built, so a screen never reads half of a change.
HomeData s_home = {.weekday = "", .date = "", .todos_done = 0, .todos_total = 0, .followups = -1, .notes = -1,
                   .todos = -1, .greeting = -1, .date_set = false, .banner = Banner::kNone};
// Wi-Fi is off until slice 4, Gemini until slice 5; charging is read from the gauge's current until slice 6 brings the
// charger's status. The clock points at s_clock_words while it is set, and Home's date line at s_weekday and s_date.
widgets::DeviceStatus s_status = {nullptr, widgets::WifiState::kOff, false, -1, false};
char s_clock_words[12] = "";
char s_weekday[12] = "";
char s_date[20] = "";
// Seeding saves many recordings; Home is told once at the end, not once a save. Set on the console's task and read on
// whichever task changed the archive.
std::atomic<bool> s_quiet = false;
// Whether the warning that a mounted card's archive was not read has been logged since it last was.
std::atomic<bool> s_unread_logged = false;
// Whether the archive's counts are the mounted card's: false from a boot or a card coming or going until a scan of it
// reads, which tells OnArchiveChanged. The archive keeps its last good counts through a failed scan, so a card swapped
// for one whose scan fails would otherwise show the old card's counts (FOLLOUP_UI_PORT §19). Last writer wins across
// the tasks that scan or save; it marks the counts, and guards nothing.
std::atomic<bool> s_archive_read = false;

// A failed scan on a mounted card leaves Home with no counts and no banner, which the glass cannot tell from an empty
// archive: the log says so, once until a scan reads it (FOLLOUP_UI_PORT §19, the known gaps).
void WarnIfUnread(bool mounted, bool available)
{
    if (!mounted || available) {
        s_unread_logged = false;
        return;
    }
    if (!s_unread_logged.exchange(true)) {
        ESP_LOGW(kTag, "the card is mounted but its archive was not read: Home shows no counts");
    }
}

// The old's mapping, in live_rules.h so the host tests it (FOLLOUP_UI_PORT §19).
void FillHome()
{
    const storage_service::Snapshot card = storage_service::GetSnapshot();
    const archive::Snapshot counts = archive::GetSnapshot();
    const live_rules::HomeCounts home = live_rules::FromArchive(
        card.mounted, counts.available && s_archive_read, counts.recording_count, counts.notes_recording_count,
        counts.todo_recording_count, counts.completed_todo_count, counts.follow_up_recording_count);
    s_home.banner = home.banner;
    s_home.followups = home.followups;
    s_home.notes = home.notes;
    s_home.todos = home.todos;
    s_home.todos_done = home.todos_done;
    s_home.todos_total = home.todos_total;
}

// The battery's level and whether it charges, by live_rules::Charging.
void ReadBattery(int *percent, bool *charging)
{
    devices::Battery battery;
    if (!devices::Found().gauge || devices::ReadBattery(&battery) != ESP_OK) {
        *percent = -1;
        *charging = false;
        return;
    }
    *percent = battery.percent < 0 ? 0 : (battery.percent > 100 ? 100 : battery.percent);
    *charging = live_rules::Charging(battery.current_ma);
}

// Home stands under every screen and is redrawn in place: a change while another screen is on top waits on the glass
// until Home is. Before Home is built (the scan at kBoardUp) there is nothing to draw: its first build reads the data.
void ShowOnHome()
{
    if (MockForced() || home::Footer() == nullptr) {
        return;
    }
    if (!lvgl_display::Lock()) {
        return;
    }
    home::Apply(Home(), Status());
    lvgl_display::Unlock();
}

// --- The lists (slice 1) --------------------------------------------------------------------------------------------
// Follow-ups' list from the card (FOLLOUP_UI_PORT §19, rule 3): the status task lists the card off LVGL's task and
// builds a list aside, then swaps it in under the display's lock and redraws Follow-ups when it draws differently. A
// write a screen asks for runs on LVGL's task, changes the list the screens read in place, and answers at once.

// The list the screens read and the one the status task builds into; which is which changes under the display's lock.
live_lists::List s_followups_lists[2];
int s_front = 0;
// Bumped by every write, under the display's lock: a listing begun before a write is stale and is listed again.
uint32_t s_list_writes = 0;
// Bumped by any task when the card or the archive changed (MarkListsDue); the lists are due while it differs from
// s_lists_seen, the count the list the screens read was listed after (under the display's lock).
std::atomic<uint32_t> s_list_events = 0;
uint32_t s_lists_seen = 0;
// The day the list's headers were made for, under the display's lock: another today makes the lists due, so
// "Today" and "Yesterday" move at midnight, and after a clock or a zone is set.
live_rules::CivilDay s_lists_day = {};
bool s_lists_dated = false;
// A card that fails to list is tried this many polls in a row, then not again until the next change. Status task only.
constexpr int kListTries = 3;
int s_list_failures = 0;

void MarkListsDue()
{
    s_list_events.fetch_add(1);
}

bool SameDay(const live_rules::CivilDay &a, const live_rules::CivilDay &b)
{
    return a.year == b.year && a.month == b.month && a.day == b.day;
}

live_lists::List &FrontFollowups()
{
    return s_followups_lists[s_front];
}

const FollowupsData &ReadFollowups()
{
    return FrontFollowups().View();
}

// Today, for the day headers; false while the clock is not set.
bool Today(live_rules::CivilDay *today)
{
    std::tm now = {};
    if (!timezone_service::ReadLocalTime(&now)) {
        return false;
    }
    *today = {now.tm_year + 1900, now.tm_mon + 1, now.tm_mday};
    return true;
}

// Lists the card and builds `list` from it, its headers for `today` (null while the clock is not set); false, and the
// list unchanged, when a mounted card did not list.
bool BuildFollowups(live_lists::List &list, const live_rules::CivilDay *today)
{
    const bool mounted = storage_service::IsMounted();
    std::vector<archive::RecordingEntry> entries;
    if (mounted) {
        esp_err_t status = ESP_OK;
        entries = archive::ListRecordings(&status);
        if (status != ESP_OK) {
            return false;  // the archive logged why; the list keeps the last good listing
        }
    }
    list.Build(mounted, entries, live_lists::Kind::kFollowups, today, timezone_service::LocalTimeOf);
    return true;
}

// A listing built aside on the status task, to swap in under the display's lock.
struct Listing {
    bool built = false;
    uint32_t events = 0, writes = 0;
    int back = 0;
    live_rules::CivilDay day = {};
    bool dated = false;
    int64_t start_us = 0;
};

// On the status task, the lock held only to read the state: when the lists are due, or today is not the day their
// headers were made for, the card is listed into the list the screens do not read. A listing that fails is tried
// again at the next poll, kListTries times, then not until the next change.
Listing BuildLists()
{
    Listing listing;
    listing.dated = Today(&listing.day);
    if (!lvgl_display::Lock()) {
        return listing;
    }
    if (listing.dated != s_lists_dated || (listing.dated && !SameDay(listing.day, s_lists_day))) {
        MarkListsDue();
    }
    listing.events = s_list_events;
    listing.writes = s_list_writes;
    listing.back = 1 - s_front;
    const bool due = listing.events != s_lists_seen;
    lvgl_display::Unlock();
    if (!due) {
        return listing;
    }
    listing.start_us = esp_timer_get_time();
    if (BuildFollowups(s_followups_lists[listing.back], listing.dated ? &listing.day : nullptr)) {
        s_list_failures = 0;
        listing.built = true;
    } else if (++s_list_failures >= kListTries && lvgl_display::Lock()) {
        ESP_LOGW(kTag, "lists: the card did not list %d times; Follow-ups keeps its rows until the next change",
                 kListTries);
        s_list_failures = 0;
        s_lists_seen = listing.events;
        s_lists_day = listing.day;
        s_lists_dated = listing.dated;
        lvgl_display::Unlock();
    }
    return listing;
}

// Under the display's lock: the listing swapped in, unless a write landed while it was built, when it is listed
// again at the next poll. True when the list the screens read changed.
bool SwapLists(const Listing &listing)
{
    if (!listing.built || s_list_writes != listing.writes) {
        return false;
    }
    s_lists_seen = listing.events;
    s_lists_day = listing.day;
    s_lists_dated = listing.dated;
    if (s_followups_lists[listing.back].SameAs(FrontFollowups())) {
        return false;
    }
    s_front = listing.back;
    return true;
}

// A write the card took, on LVGL's task with the lock held: the list was changed in place. Its own rescan's event,
// when no other came with it, leaves the lists not due, so a write costs no second reading of the card. It assumes the
// one event after the write is the write's own: the archive's write rescans before it returns, but a rescan that fails
// sends none, so another task's event landing in that window would be taken for it and its listing skipped until the
// next change. The failed rescan is logged by the archive.
void Wrote(uint32_t events_before)
{
    ++s_list_writes;
    if (s_lists_seen == events_before && s_list_events.load() == events_before + 1) {
        s_lists_seen = events_before + 1;
    }
}

// Mark complete and Mark incomplete, on LVGL's task: the box is `follow_up_completed`, and `follow_up` stays set, so
// the row keeps its place and Home's badge still counts it (FOLLOUP_UI_PORT §5). The old cleared `follow_up`.
FollowupWrite WriteFollowupCompleted(const char *recording_id, bool completed)
{
    if (!storage_service::IsMounted()) {
        return FollowupWrite::kNoCard;
    }
    if (!FrontFollowups().Has(recording_id)) {
        return FollowupWrite::kFailed;
    }
    const uint32_t events = s_list_events;
    if (!archive::MarkRecordingFollowUp(recording_id, true, completed)) {
        return storage_service::IsMounted() ? FollowupWrite::kFailed : FollowupWrite::kNoCard;
    }
    FrontFollowups().SetChecked(recording_id, completed);
    Wrote(events);
    return FollowupWrite::kDone;
}

// Delete, on LVGL's task: the recording's files go to the card's `trash/`, as the old's did.
FollowupWrite DeleteFollowupLive(const char *recording_id)
{
    if (!storage_service::IsMounted()) {
        return FollowupWrite::kNoCard;
    }
    if (!FrontFollowups().Has(recording_id)) {
        return FollowupWrite::kFailed;
    }
    const uint32_t events = s_list_events;
    if (!archive::DeleteRecording(recording_id)) {
        return storage_service::IsMounted() ? FollowupWrite::kFailed : FollowupWrite::kNoCard;
    }
    FrontFollowups().Remove(recording_id);
    Wrote(events);
    return FollowupWrite::kDone;
}

constexpr LiveFollowups kLiveFollowups = {ReadFollowups, WriteFollowupCompleted, DeleteFollowupLive};

// --- The clock (slice 2) --------------------------------------------------------------------------------------------

// What changed when the clock was read again: the bar's words, Home's date line.
struct ClockChange {
    bool clock = false;
    bool date = false;
};

// The clock's words and Home's date line from the clock now, or "--:--" and "not set" while it is not set. Under the
// display's lock, or at boot before Home is built.
ClockChange FillClock()
{
    char clock[sizeof s_clock_words] = "";
    char weekday[sizeof s_weekday] = "";
    char date[sizeof s_date] = "";
    std::tm local = {};
    const bool set = timezone_service::ReadLocalTime(&local);
    if (set) {
        time_rules::ClockWords(clock, sizeof clock, live_rules::Hour12(local.tm_hour), local.tm_min,
                               live_rules::IsPm(local.tm_hour));
        live_rules::DateWords(local, weekday, sizeof weekday, date, sizeof date);
    }
    ClockChange change;
    change.clock = (s_status.clock != nullptr) != set || std::strcmp(clock, s_clock_words) != 0;
    change.date = s_home.date_set != set || std::strcmp(date, s_date) != 0 || std::strcmp(weekday, s_weekday) != 0;
    std::memcpy(s_clock_words, clock, sizeof clock);
    std::memcpy(s_weekday, weekday, sizeof weekday);
    std::memcpy(s_date, date, sizeof date);
    s_status.clock = set ? s_clock_words : nullptr;
    s_home.weekday = s_weekday;
    s_home.date = s_date;
    s_home.date_set = set;
    return change;
}

// The minute the clock is on, as one number, or -1 while it is not set: the status task ticks when it turns.
int64_t ClockMinute()
{
    std::tm local = {};
    if (!timezone_service::ReadLocalTime(&local)) {
        return -1;
    }
    return ((static_cast<int64_t>(local.tm_year) * 366 + local.tm_yday) * 24 + local.tm_hour) * 60 + local.tm_min;
}

// Every bar takes the clock and the battery, and Home its date line when that changed — one partial refresh of the
// screen on top (DESIGN → Layout → Regions). Under the display's lock; nothing while a `mock` word shows the mock.
void ShowStatus(const ClockChange &change)
{
    if (MockForced() || home::Footer() == nullptr) {
        return;
    }
    widgets::SetStatusBars(Status());
    if (change.date) {
        home::Apply(Home(), Status());
    }
}

// Time's rollers, the 12-hour way, from the clock now (mock_model.h, LiveClock).
bool ReadTimeClock(TimeClock *out)
{
    std::tm local = {};
    if (!timezone_service::ReadLocalTime(&local)) {
        return false;
    }
    *out = {.year = static_cast<int16_t>(local.tm_year + 1900),
            .month = static_cast<int8_t>(local.tm_mon + 1),
            .day = static_cast<int8_t>(local.tm_mday),
            .hour = static_cast<int8_t>(live_rules::Hour12(local.tm_hour)),
            .minute = static_cast<int8_t>(local.tm_min),
            .pm = live_rules::IsPm(local.tm_hour)};
    return true;
}

// Time's Save with no Wi-Fi: the rollers' time becomes the clock, and the bars and Home's date line follow it at once.
// On LVGL's task, with the display's lock held.
bool WriteTimeClock(const TimeClock &clock)
{
    std::tm local = {};
    local.tm_year = clock.year - 1900;
    local.tm_mon = clock.month - 1;
    local.tm_mday = clock.day;
    local.tm_hour = live_rules::Hour24(clock.hour, clock.pm);
    local.tm_min = clock.minute;
    if (!timezone_service::SetManualDateTime(local)) {
        return false;
    }
    ShowStatus(FillClock());
    return true;
}

int ReadTimeZone()
{
    return timezone_service::ZoneIndex();
}

// Time's Save keeps the zone: NVS holds it, and the wall clock reads as it did, so no bar changes.
bool WriteTimeZone(int zone)
{
    if (!timezone_service::SetZone(zone)) {
        return false;
    }
    MarkListsDue();  // a recording's time is its instant in the zone, so the rows' times move with it
    return true;
}

constexpr LiveClock kLiveClock = {ReadTimeClock, WriteTimeClock, ReadTimeZone, WriteTimeZone};
static_assert(kTimeZoneCount == timezone_service::kZoneCount, "Time lists the service's zones, one for one");

void OnArchiveChanged(const archive::Event &event, void *)
{
    s_archive_read = true;
    MarkListsDue();  // listed on the status task, never here: this may be LVGL's task, after a write
    if (s_quiet) {
        return;
    }
    WarnIfUnread(storage_service::GetSnapshot().mounted, event.snapshot.available);
    // FillHome writes what Home() returns, so it takes the lock a screen reads under — unless Home is not built yet,
    // at boot.
    if (home::Footer() == nullptr) {
        FillHome();
        return;
    }
    if (lvgl_display::Lock()) {
        FillHome();
        lvgl_display::Unlock();
    }
    ShowOnHome();
}

// A card put in or taken out after boot: mounted and scanned, or dropped, and Home redrawn (FOLLOUP_UI_PORT §19, the
// person's yes of 2026-12-21). A scan's event redraws Home itself; a removal changes no count, so it is drawn here.
// A scan that fails sends no event, so Home is drawn here too: no banner and no counts, as live_rules has it.
bool ReconcileCard()
{
    if (!storage_service::ReconcileCard()) {
        return false;
    }
    s_archive_read = false;
    MarkListsDue();  // a card taken out sends no event
    const bool mounted = storage_service::GetSnapshot().mounted;
    if (mounted && archive::Refresh()) {
        return true;
    }
    s_archive_read = false;  // again: an event of the old card's, late on another task, may have set it meanwhile
    WarnIfUnread(mounted, false);
    if (home::Footer() != nullptr && lvgl_display::Lock()) {
        FillHome();
        lvgl_display::Unlock();
    }
    ShowOnHome();
    return true;
}

// The minute turned, or the battery is due: the clock and the battery as read, and the bars redrawn when either
// changed — the minute tick, `motion.clock-tick` (DESIGN → Layout → Regions). Under the display's lock.
void Tick(int percent, bool charging)
{
    ClockChange change = FillClock();
    change.clock = change.clock || percent != s_status.battery_percent || charging != s_status.charging;
    s_status.battery_percent = percent;
    s_status.charging = charging;
    if (change.clock || change.date) {
        ShowStatus(change);
    }
}

// One poll's drawing, under one hold of the display's lock so LVGL draws it in one refresh: the listing swapped in,
// the bars ticked, and Follow-ups shown again when its list changed and it is on top — at midnight the day's headers
// and the clock land together (`motion.self-update`). True when Follow-ups was drawn.
bool Draw(const Listing &listing, bool tick, bool read_battery)
{
    int percent = s_status.battery_percent;
    bool charging = s_status.charging;
    if (read_battery) {
        ReadBattery(&percent, &charging);
    }
    if (!lvgl_display::Lock()) {
        return false;
    }
    const bool changed = SwapLists(listing);
    if (tick) {
        Tick(percent, charging);
    }
    bool drawn = false;
    if (!MockForced()) {
        drawn = changed ? followups::ListChanged() : followups::ShowIfStale();
    }
    const int days = ReadFollowups().day_count;
    lvgl_display::Unlock();
    if (listing.built) {
        ESP_LOGI(kTag, "lists: Follow-ups has %d days, listed in %lld ms%s", days,
                 static_cast<long long>((esp_timer_get_time() - listing.start_us) / 1000),
                 changed ? (drawn ? ", drawn" : ", changed") : ", unchanged");
    }
    return drawn;
}

void StatusTask(void *)
{
    uint32_t since_battery_ms = 0;
    int64_t minute = ClockMinute();
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(kCardPollMs));
        if (ReconcileCard()) {
            // Bytes of this task's stack never used, after its deepest work: a mount, a scan and Home's redraw. A card
            // comes or goes rarely, so this is logged at info each time, to size the stack from (FOLLOUP_UI_PORT §19).
            ESP_LOGI(kTag, "live_status: %u bytes of stack never used",
                     static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
        }
        since_battery_ms += kCardPollMs;
        // With the clock set the battery is read as the minute turns, so the bar changes once a minute at most; with
        // none, every kStatusPeriodMs. A poll is 2 s, so the tick lands within 2 s of the minute.
        const int64_t now = ClockMinute();
        const bool tick = now != minute;
        const bool battery_due = now >= 0 ? tick : since_battery_ms >= kStatusPeriodMs;
        minute = now;
        if (battery_due) {
            since_battery_ms = 0;
        }
        // The lists are read first, with no lock, so a new day's headers are ready for the tick's refresh.
        if (Draw(BuildLists(), tick || battery_due, battery_due)) {
            // Follow-ups laid out again on this task: its timeline is the deepest drawing this task does.
            ESP_LOGI(kTag, "live_status: %u bytes of stack never used, after the lists",
                     static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
        }
    }
}

// kBoardUp, after the core's devices::Init and before the panel: the card is mounted first and stays mounted
// (STICKY_HARDWARE_SPECS §7); the archive is scanned here, on the main task, so Home's first frame has its counts with
// no second refresh (no NVS cache, FOLLOUP_UI_PORT §19).
void StartCard()
{
    if (const esp_err_t err = storage_service::Init(); err != ESP_OK) {
        ESP_LOGE(kTag, "storage did not start: %s; Home shows no card", esp_err_to_name(err));
    }
    archive::Init();
    archive::SetEventHandler(OnArchiveChanged, nullptr);
    const int64_t start = esp_timer_get_time();
    s_archive_read = false;
    if (storage_service::IsMounted()) {
        archive::Refresh();
    }
    FillHome();
    ReadBattery(&s_status.battery_percent, &s_status.charging);
    const archive::Snapshot counts = archive::GetSnapshot();
    WarnIfUnread(storage_service::GetSnapshot().mounted, counts.available);
    ESP_LOGI(kTag, "card %s; %d recordings (%d notes, %d to-dos, %d done, %d follow-ups), scanned in %lld ms",
             storage_service::IsMounted() ? "mounted" : "absent", counts.recording_count, counts.notes_recording_count,
             counts.todo_recording_count, counts.completed_todo_count, counts.follow_up_recording_count,
             static_cast<long long>((esp_timer_get_time() - start) / 1000));
    SetLive(&s_home, &s_status);
    // The lists are read here too, on the main task before any screen, so Follow-ups opens on the card's rows. This
    // listing reads the boot scan's event and the clock's; a later change, or this listing failing, is the status task's.
    const int64_t listed = esp_timer_get_time();
    live_rules::CivilDay today;
    const bool dated = Today(&today);
    if (BuildFollowups(FrontFollowups(), dated ? &today : nullptr)) {
        s_lists_seen = s_list_events;
    } else {
        MarkListsDue();
    }
    s_lists_day = today;
    s_lists_dated = dated;
    ESP_LOGI(kTag, "lists: Follow-ups has %d days, listed in %lld ms", ReadFollowups().day_count,
             static_cast<long long>((esp_timer_get_time() - listed) / 1000));
    SetLiveFollowups(&kLiveFollowups);
}

// kBoardUp, after the core's devices::Init and before the card: the RTC sets the clock, so a recording saved from here
// on has its date, and Home's first frame has its date line and the bar its clock (FOLLOUP_UI_PORT §19, slice 2).
void StartClock()
{
    timezone_service::Init();  // logs whether the RTC had a time
    FillClock();
    SetLiveClock(&kLiveClock);
}

void StartStatus()
{
    if (xTaskCreate(StatusTask, "live_status", kStatusStackBytes, nullptr, kStatusPriority, nullptr) != pdPASS) {
        ESP_LOGE(kTag, "the status task did not start: the battery stays as read at boot");
    }
}

// `archive seed <n>` saves n recordings through the archive's own save path — a second of silence each — the tags in
// turn (Note, To-do, Idea), every other one with a transcript, every third a follow-up and every other To-do done, so
// the lists hold each kind of row before slice 3 records any (FOLLOUP_UI_PORT §19). Each of those writes rescans the
// archive before it returns, as the old's did, so the bus-held lines a seed logs are each a write and its scan, not a
// single scan's.
void Seed(int n)
{
    if (!storage_service::IsMounted()) {
        ESP_LOGW(kTag, "archive seed: no card");
        return;
    }
    static constexpr archive::RecordingTag kTags[] = {archive::RecordingTag::kNote, archive::RecordingTag::kTask,
                                                      archive::RecordingTag::kIdea};
    const recording_service::RecordedClipPtr clip = recording_service::MakeSilentClip(kSeedSampleRate, 1000);
    s_quiet = true;
    int saved = 0;
    for (int i = 0; i < n; ++i) {
        const archive::RecordingTag tag = kTags[i % 3];
        archive::SaveOptions options;
        options.tag = tag;
        const archive::SaveResult result = archive::SaveClip(*clip, options);
        if (!result.success) {
            ESP_LOGW(kTag, "archive seed: save %d failed: %s %s", i + 1, result.error_code.c_str(),
                     result.error_message.c_str());
            break;
        }
        ++saved;
        if (i % 2 == 0) {
            const std::string words = "Seeded " + std::string(archive::TagName(tag)) + " " + std::to_string(i + 1) +
                                      ": a line of words the bench saved, long enough to wrap once on the glass.";
            archive::SaveTranscript(result.recording_id, words);
        }
        if (i % 3 == 2) {
            archive::MarkRecordingFollowUp(result.recording_id, true, false);
        }
        if (tag == archive::RecordingTag::kTask && (i / 3) % 2 == 1) {
            archive::MarkRecordingCompleted(result.recording_id, true);
        }
    }
    s_quiet = false;
    archive::Refresh();  // one event for the whole seed: Home is redrawn once
    ESP_LOGI(kTag, "archive seed: %d of %d saved", saved, n);
}

// `archive list`: Follow-ups' rows as the screen reads them, a line each — the day, the time, the length, the kind, the
// box and the id — so a walk checks the glass against the card. Copied under the display's lock, logged after it.
void ConsoleList()
{
    std::string lines;
    if (!lvgl_display::Lock()) {
        return;
    }
    const FollowupsData &list = ReadFollowups();
    for (int d = 0; d < list.day_count; ++d) {
        for (int i = 0; i < list.days[d].count; ++i) {
            const FollowupItem &it = list.days[d].items[i];
            lines += std::string("  ") + list.days[d].label + " | " + it.time + " | " + it.duration + " | " + it.tag +
                     (it.checked ? " | done | " : " | open | ") + (it.audio_only ? "audio | " : "words | ") +
                     it.recording_id + "\n";
        }
    }
    const bool card = list.card;
    lvgl_display::Unlock();
    ESP_LOGI(kTag, "archive list: Follow-ups, card=%d\n%s", card ? 1 : 0, lines.c_str());
}

void ConsoleArchive(const char *arg)
{
    // `seed` alone or `seed <n>`: the word is compared whole, so `seedfoo` is unknown.
    if (arg != nullptr && std::strncmp(arg, "seed", 4) == 0 && (arg[4] == '\0' || arg[4] == ' ')) {
        const int n = arg[4] == ' ' ? std::atoi(arg + 5) : 6;
        Seed(n < 1 ? 1 : (n > kSeedMax ? kSeedMax : n));
    } else if (arg != nullptr && std::strcmp(arg, "scan") == 0) {
        archive::Refresh();
    } else if (arg != nullptr && std::strcmp(arg, "list") == 0) {
        ConsoleList();
        return;
    } else if (arg != nullptr) {
        ESP_LOGW(kTag, "archive: unknown \"%s\" (try: archive, archive scan, archive list, archive seed <1..%d>)", arg,
                 kSeedMax);
        return;
    }
    const archive::Snapshot c = archive::GetSnapshot();
    ESP_LOGI(kTag, "archive: available=%d recordings=%d notes=%d todos=%d done=%d open=%d followups=%d",
             c.available ? 1 : 0, c.recording_count, c.notes_recording_count, c.todo_recording_count,
             c.completed_todo_count, c.incomplete_todo_count, c.follow_up_recording_count);
}

void ConsoleCard(const char *)
{
    storage_service::LogDebugStatus();
}

// `clock set YYYY-MM-DD HH:MM` sets the clock as Time's Save does, through the same write, so a walk sets it with no
// rollers; the bars and Home's date line follow at once.
void ConsoleSetClock(const char *when)
{
    std::tm local = {};
    if (std::sscanf(when, "%d-%d-%d %d:%d", &local.tm_year, &local.tm_mon, &local.tm_mday, &local.tm_hour,
                    &local.tm_min) != 5) {
        ESP_LOGW(kTag, "clock set: \"%s\" is not YYYY-MM-DD HH:MM", when);
        return;
    }
    local.tm_year -= 1900;
    local.tm_mon -= 1;
    if (!timezone_service::SetManualDateTime(local)) {
        ESP_LOGW(kTag, "clock set: refused");
        return;
    }
    if (lvgl_display::Lock()) {
        ShowStatus(FillClock());
        lvgl_display::Unlock();
    }
}

// `clock`: whether the clock is set, where its time came from, the local date and time it reads, and the zone.
void ConsoleClock(const char *arg)
{
    if (arg != nullptr && std::strncmp(arg, "set ", 4) == 0) {
        ConsoleSetClock(arg + 4);
    } else if (arg != nullptr) {
        ESP_LOGW(kTag, "clock: unknown \"%s\" (try: clock, clock set YYYY-MM-DD HH:MM)", arg);
        return;
    }
    // The bar's words are copied under the display's lock: the status task may be writing them.
    char bar[sizeof s_clock_words] = "--:--";
    if (lvgl_display::Lock()) {
        if (s_status.clock != nullptr) {
            std::memcpy(bar, s_clock_words, sizeof bar);
        }
        lvgl_display::Unlock();
    }
    const timezone_service::RuntimeSnapshot clock = timezone_service::GetSnapshot();
    ESP_LOGI(kTag, "clock: set=%d source=%s date=%s time=%s zone=%s bar=\"%s\"", clock.time_valid ? 1 : 0,
             timezone_service::TimeSourceName(clock.time_source), clock.current_date.c_str(),
             clock.current_time.c_str(), timezone_service::ZoneName(timezone_service::ZoneIndex()), bar);
}

}  // namespace

void Install()
{
    app_hooks::OnBoot(app_hooks::Phase::kBoardUp, StartClock);
    app_hooks::OnBoot(app_hooks::Phase::kBoardUp, StartCard);
    app_hooks::OnBoot(app_hooks::Phase::kReady, StartStatus);
    app_hooks::OnConsoleWord("archive", ConsoleArchive);
    app_hooks::OnConsoleWord("card", ConsoleCard);
    app_hooks::OnConsoleWord("clock", ConsoleClock);
}

}  // namespace folloup::live_model
