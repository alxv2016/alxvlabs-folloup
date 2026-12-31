// The live model (FOLLOUP_UI_PORT §19): slice 1, the card and the archive behind Home's counts, tracker and banners,
// the battery in the status bar, Follow-ups', Notes' and To-dos' lists and writes, the Sticky's follow-ups, Vibe
// check's deck, and Settings' SD card status and Format SD; slice 2, the clock in the status bar, Home's date line and
// Time's Save. Ported from the earlier firmware's dashboard coordinator, which mapped the archive's snapshot onto Home
// the same way.

#include "live_model.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <memory>
#include <new>
#include <string>
#include <utility>

#include "app_hooks.h"
#include "archive_rules.h"
#include "board.h"
#include "details.h"
#include "devices.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "followups.h"
#include "gemini_service.h"
#include "home.h"
#include "live_gemini.h"
#include "live_lists.h"
#include "live_rules.h"
#include "live_summary.h"
#include "live_wifi.h"
#include "lock_screen.h"
#include "lvgl_display.h"
#include "model.h"
#include "notes.h"
#include "nvs.h"
#include "power_off.h"
#include "record.h"
#include "record_rules.h"
#include "recording_archive_service.h"
#include "recording_service.h"
#include "recording_session_service.h"
#include "settings.h"
#include "storage_service.h"
#include "summary_service.h"
#include "time_page.h"
#include "time_rules.h"
#include "timezone_service.h"
#include "todos.h"
#include "transcription_service.h"
#include "vibe.h"
#include "web_portal.h"
#include "widgets/status_bar.h"
#include "words.h"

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
// It mounts a card, scans the archive and runs home::Apply, and lists the card and runs a list screen's Apply, which
// lay out and draw Home and the timeline: 8192 bytes, 5064 of them never used after a listing it drew Follow-ups for
// and after one it drew Notes for, on a V1.0; the mark after a card comes or goes is still to read on the board
// (FOLLOUP_UI_PORT §19).
constexpr uint32_t kStatusStackBytes = 8192;
constexpr UBaseType_t kStatusPriority = 2;  // under LVGL's task and the input watcher

// The data Home() and Status() return once SetLive has them. Written under the display's lock, or at boot before Home
// is built, so a screen never reads half of a change.
HomeData s_home = {.weekday = "", .date = "", .todos_done = 0, .todos_total = 0, .followups = -1, .notes = -1,
                   .todos = -1, .greeting = -1, .date_set = false, .banner = Banner::kNone};
// Wi-Fi's glyph is live_wifi's from kReady, and the Gemini star live_gemini's; charging is USB plugged in, read with
// the gauge's level and at each poll. The clock points at s_clock_words while it is set, and Home's date line at s_weekday and
// s_date.
widgets::DeviceStatus s_status = {nullptr, widgets::WifiState::kOff, false, -1, false};
char s_clock_words[12] = "";
char s_weekday[12] = "";
char s_date[20] = "";
// Whether the warning that a mounted card's archive was not read has been logged since it last was.
std::atomic<bool> s_unread_logged = false;
// Whether the archive's counts are the mounted card's: false from a boot or a card coming or going until a scan of it
// reads, which tells OnArchiveChanged. The archive keeps its last good counts through a failed scan, so a card swapped
// for one whose scan fails would otherwise show the old card's counts (FOLLOUP_UI_PORT §19). Last writer wins across
// the tasks that scan or save; it marks the counts, and guards nothing.
std::atomic<bool> s_archive_read = false;
// The boot made the index from the flash's copy, so StartStatus starts the card's read behind it. Main task only.
bool s_read_behind_copy = false;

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

// Whether the bar's bolt shows: USB plugged in, read on GPIO9's VIN sense (STICKY_HARDWARE_SPECS §5.4) — the person's
// call over the earlier firmware's STAT, which went high once the battery was full (FOLLOUP_UI_PORT §19).
bool OnUsb()
{
    return board::UsbPresent();
}

// The battery's level, and the bolt by OnUsb. With no level read, no bolt, as the old's.
void ReadBattery(int *percent, bool *charging)
{
    devices::Battery battery;
    if (!devices::Found().gauge || devices::ReadBattery(&battery) != ESP_OK) {
        *percent = -1;
        *charging = false;
        return;
    }
    *percent = battery.percent < 0 ? 0 : (battery.percent > 100 ? 100 : battery.percent);
    *charging = OnUsb();
}

// USB plugged in or out since the bar last drew, read at each poll so the bolt follows within one: a level is known
// and the bolt differs. Only the status task writes s_status's battery, so it reads it here with no lock.
bool UsbChanged()
{
    return s_status.battery_percent >= 0 && OnUsb() != s_status.charging;
}

// Home stands under every screen and is redrawn in place: a change while another screen is on top waits on the glass
// until Home is. Before Home is built (the scan at kBoardUp) there is nothing to draw: its first build reads the data.
void ShowOnHome()
{
    if (home::Footer() == nullptr) {
        return;
    }
    if (!lvgl_display::Lock()) {
        return;
    }
    home::Apply(Home(), Status());
    lvgl_display::Unlock();
}

// --- The lists (slice 1) --------------------------------------------------------------------------------------------
// Follow-ups', Notes' and To-dos' lists and Vibe check's ideas from the card (FOLLOUP_UI_PORT §19, rule 3): the status
// task lists the card once off LVGL's task and builds the four lists aside, then swaps in each that draws differently
// under the display's lock and redraws its screen. A write a screen asks for runs on LVGL's task, changes the lists
// the screens read in place, and answers at once.

// The lists, in live_lists::Kind's order.
constexpr int kLists = 4;
constexpr int kFollowupsList = static_cast<int>(live_lists::Kind::kFollowups);
constexpr int kNotesList = static_cast<int>(live_lists::Kind::kNotes);
constexpr int kTodosList = static_cast<int>(live_lists::Kind::kTodos);
constexpr int kIdeasList = static_cast<int>(live_lists::Kind::kIdeas);  // Vibe check's deck is drawn from it

// The rows of a list, across its days.
int RowCount(const FollowupsData &list)
{
    int rows = 0;
    for (int d = 0; d < list.day_count; ++d) {
        rows += list.days[d].count;
    }
    return rows;
}

// Each list the screens read and the one the status task builds into; which is which changes under the display's lock.
struct LiveList {
    live_lists::List buffers[2];
    int front = 0;
};
LiveList s_lists[kLists];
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
// Settings' reading of the card is due after the same changes the lists are: read on the status task (ReadStorage).
std::atomic<bool> s_storage_due = false;
// So is what Archive could move, for the threshold toast (CountArchive).
std::atomic<bool> s_archivable_due = true;
// The recording whose transcription runs, under the display's lock: its rows say "Transcribing…" in every list, and
// a listing marks it again (FOLLOUP_UI_PORT §19, slice 5). Empty while none runs.
std::string s_transcribing_id;

void MarkListsDue()
{
    s_list_events.fetch_add(1);
    s_storage_due = true;
    s_archivable_due = true;
}

bool SameDay(const live_rules::CivilDay &a, const live_rules::CivilDay &b)
{
    return a.year == b.year && a.month == b.month && a.day == b.day;
}

live_lists::List &Front(int list)
{
    return s_lists[list].buffers[s_lists[list].front];
}

const FollowupsData &ReadFollowups()
{
    return Front(kFollowupsList).View();
}

const FollowupsData &ReadNotes()
{
    return Front(kNotesList).View();
}

const FollowupsData &ReadTodos()
{
    return Front(kTodosList).View();
}

// A list the screens read changed under a screen: drawn when that screen is on top, and when it next is otherwise.
// Under the display's lock.
bool ShowChanged(int list)
{
    switch (list) {
    case kFollowupsList:
        return followups::ListChanged();
    case kNotesList:
        return notes::ListChanged();
    case kIdeasList:
        return vibe::DeckChanged();
    default:
        return todos::ListChanged();
    }
}

// A list unchanged by a listing: shown if it changed while its screen was covered and the screen is on top now.
bool ShowIfStale(int list)
{
    switch (list) {
    case kFollowupsList:
        return followups::ShowIfStale();
    case kNotesList:
        return notes::ShowIfStale();
    case kIdeasList:
        return vibe::ShowIfStale();
    default:
        return todos::ShowIfStale();
    }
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

// Lists the card once and builds each list into its buffer `buffers[list]`, the headers for `today` (null while the
// clock is not set), the recording `transcribing` marked; false, and the lists unchanged, when a mounted card did not
// list. `sources` takes how many notes and to-dos would feed each summary, -1 with no card (FOLLOUP_UI_PORT §19, slice 5
// part 3).
bool ListCard(const int buffers[kLists], const live_rules::CivilDay *today, const std::string &transcribing,
              int sources[2])
{
    const bool mounted = storage_service::IsMounted();
    std::vector<archive::RecordingEntry> entries;
    if (mounted) {
        esp_err_t status = ESP_OK;
        entries = archive::ListRecordings(&status);
        if (status != ESP_OK) {
            return false;  // the archive logged why; the lists keep the last good listing
        }
        const int64_t now = static_cast<int64_t>(std::time(nullptr));
        sources[0] = summary_service::CountSources(entries, summary_service::SummaryKind::kNotes, now);
        sources[1] = summary_service::CountSources(entries, summary_service::SummaryKind::kTodos, now);
    }
    for (int list = 0; list < kLists; ++list) {
        live_lists::List &built = s_lists[list].buffers[buffers[list]];
        built.Build(mounted, entries, static_cast<live_lists::Kind>(list), today, timezone_service::LocalTimeOf);
        (void)built.SetTranscribing(transcribing.c_str());
    }
    return true;
}

// A listing built aside on the status task, to swap in under the display's lock.
struct Listing {
    bool built = false;
    uint32_t events = 0, writes = 0;
    int back[kLists] = {};
    live_rules::CivilDay day = {};
    bool dated = false;
    int64_t start_us = 0;
    std::string transcribing;  // s_transcribing_id as the listing began
    int sources[2] = {-1, -1};  // the notes and to-dos that would feed each summary, -1 with no card
};

// On the status task, the lock held only to read the state: when the lists are due, or today is not the day their
// headers were made for, the card is listed into the lists the screens do not read. A listing that fails is tried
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
    listing.transcribing = s_transcribing_id;
    for (int list = 0; list < kLists; ++list) {
        listing.back[list] = 1 - s_lists[list].front;
    }
    const bool due = listing.events != s_lists_seen;
    lvgl_display::Unlock();
    // A format holds the card for seconds: listed once it is done, and the format's end makes the lists due.
    if (!due || storage_service::GetSnapshot().mode == storage_service::Mode::kFormatting) {
        return listing;
    }
    listing.start_us = esp_timer_get_time();
    if (ListCard(listing.back, listing.dated ? &listing.day : nullptr, listing.transcribing, listing.sources)) {
        s_list_failures = 0;
        listing.built = true;
    } else if (++s_list_failures >= kListTries && lvgl_display::Lock()) {
        ESP_LOGW(kTag, "lists: the card did not list %d times; the lists keep their rows until the next change",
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
// again at the next poll. Returns the lists the screens read that changed, a bit for each, 1 << list.
unsigned SwapLists(const Listing &listing)
{
    if (!listing.built || s_list_writes != listing.writes) {
        return 0;
    }
    s_lists_seen = listing.events;
    s_lists_day = listing.day;
    s_lists_dated = listing.dated;
    live_summary::SetSources(listing.sources[0], listing.sources[1]);
    unsigned changed = 0;
    for (int list = 0; list < kLists; ++list) {
        LiveList &live = s_lists[list];
        if (!live.buffers[listing.back[list]].SameAs(live.buffers[live.front])) {
            live.front = listing.back[list];
            changed |= 1u << list;
        }
    }
    return changed;
}

// A write the card took, on LVGL's task with the lock held: the lists were changed in place. Its own event, when no
// other came with it, leaves the lists not due, so a write costs no listing. It takes the one event after the write as
// the write's own only while the archive's index stands: the archive then told its handler before the write returned,
// from its index. When the index could not follow, the archive scans on its worker, one it starts or the one already
// running, which scans again; its later event leaves the lists due. A worker that could not start tells the handler
// before the return with the index set aside, which leaves them due too: one listing on the status task, which reads
// the card and makes the index again. A worker whose scan fails tells nothing: the lists keep the write in place.
// `relist`: a write that adds a row to a list, which only a listing can build, leaves the lists due; the archive's
// index serves that listing with no read of the card (APP_ARCHITECTURE §12), and the lists it changed in place draw
// the same then, so cost no refresh.
void Wrote(uint32_t events_before, bool relist = false)
{
    ++s_list_writes;
    if (relist) {
        MarkListsDue();
    } else if (s_lists_seen == events_before && s_list_events.load() == events_before + 1 &&
               recording_archive_service::IndexStands()) {
        s_lists_seen = events_before + 1;
    }
}

// The checks before a write, on LVGL's task: no format running, a card, and the recording on the list the screen
// asking showed. A format holds the card for seconds, which IsMounted would wait out on LVGL's task; a write then
// fails at once, as one the card refused. A write that removes rows first copies the id it was given: a screen may
// pass a row's own string (Vibe check's idea on show is one), which the first Remove would free.
IdeaWrite MayWrite(int list, const char *recording_id)
{
    if (storage_service::GetSnapshot().mode == storage_service::Mode::kFormatting) {
        return IdeaWrite::kFailed;
    }
    if (!storage_service::IsMounted()) {
        return IdeaWrite::kNoCard;
    }
    return Front(list).Has(recording_id) ? IdeaWrite::kDone : IdeaWrite::kFailed;
}

// The card refused a write: gone, or a failure the archive logged.
IdeaWrite Refused()
{
    return storage_service::IsMounted() ? IdeaWrite::kFailed : IdeaWrite::kNoCard;
}

// Mark complete and Mark incomplete, on LVGL's task: the box is `follow_up_completed`, and `follow_up` stays set, so
// the row keeps its place and Home's badge still counts it (FOLLOUP_UI_PORT §5). The old cleared `follow_up`. Notes'
// and To-dos' rows show neither, so only Follow-ups' list changes.
FollowupWrite WriteFollowupCompleted(const char *recording_id, bool completed)
{
    if (const IdeaWrite may = MayWrite(kFollowupsList, recording_id); may != IdeaWrite::kDone) {
        return may;
    }
    const uint32_t events = s_list_events;
    if (!archive::MarkRecordingFollowUp(recording_id, true, completed)) {
        return Refused();
    }
    Front(kFollowupsList).SetChecked(recording_id, completed);
    Wrote(events);
    return FollowupWrite::kDone;
}

// Delete from the screen showing `list`, on LVGL's task: the recording's files go to the card's `trash/`, as the old's
// did, and its row leaves every list; the other screens show theirs when next on top.
IdeaWrite DeleteFrom(int list, const char *recording_id)
{
    const std::string kept(recording_id != nullptr ? recording_id : "");  // a caller's id may be a row's own
    recording_id = kept.c_str();
    if (const IdeaWrite may = MayWrite(list, recording_id); may != IdeaWrite::kDone) {
        return may;
    }
    const uint32_t events = s_list_events;
    if (!archive::DeleteRecording(recording_id)) {
        return Refused();
    }
    for (int other = 0; other < kLists; ++other) {
        if (Front(other).Remove(recording_id) && other != list) {
            ShowChanged(other);
        }
    }
    Wrote(events);
    return IdeaWrite::kDone;
}

FollowupWrite DeleteFollowupLive(const char *recording_id)
{
    return DeleteFrom(kFollowupsList, recording_id);
}

// Follow up and Remove follow-up from Notes or To-dos (`list`), on LVGL's task: `follow_up` set or cleared and
// `follow_up_completed` cleared, as the old's toggle did, the kind kept. A follow-up removed leaves Follow-ups' list in
// place; one added is a row only a listing builds, so the lists are listed again. An idea followed up leaves Vibe
// check's deck in place; one whose follow-up is removed rejoins it, a row only a listing builds.
IdeaWrite SetFollowUpFrom(int list, const char *recording_id, bool pinned)
{
    const std::string kept(recording_id != nullptr ? recording_id : "");  // a caller's id may be a row's own
    recording_id = kept.c_str();
    if (const IdeaWrite may = MayWrite(list, recording_id); may != IdeaWrite::kDone) {
        return may;
    }
    const char *tag = Front(list).TagOf(recording_id);
    const bool idea = tag != nullptr && std::strcmp(tag, words::kRecordIdea) == 0;
    const uint32_t events = s_list_events;
    if (!archive::MarkRecordingFollowUp(recording_id, pinned, false)) {
        return Refused();
    }
    Front(list).SetPinned(recording_id, pinned);
    if (!pinned && Front(kFollowupsList).Remove(recording_id)) {
        ShowChanged(kFollowupsList);
    }
    if (pinned && Front(kIdeasList).Remove(recording_id)) {
        ShowChanged(kIdeasList);
    }
    Wrote(events, pinned || idea);
    return IdeaWrite::kDone;
}

IdeaWrite WriteNoteFollowUp(const char *recording_id, bool pinned)
{
    return SetFollowUpFrom(kNotesList, recording_id, pinned);
}

IdeaWrite DeleteNoteLive(const char *recording_id)
{
    return DeleteFrom(kNotesList, recording_id);
}

// Make it a to-do, on LVGL's task: the kind becomes To-do, as the old's did. The row leaves Notes' list in place; it
// joins To-dos' as a row only a listing builds, and Follow-ups' shows its new kind, so the lists are listed again.
IdeaWrite WriteNoteToTodo(const char *recording_id)
{
    const std::string kept(recording_id != nullptr ? recording_id : "");  // a caller's id may be a row's own
    recording_id = kept.c_str();
    if (const IdeaWrite may = MayWrite(kNotesList, recording_id); may != IdeaWrite::kDone) {
        return may;
    }
    const uint32_t events = s_list_events;
    if (!archive::UpdateRecordingTag(recording_id, archive::RecordingTag::kTask)) {
        return Refused();
    }
    Front(kNotesList).Remove(recording_id);
    if (Front(kIdeasList).Remove(recording_id)) {  // an idea is no longer one to check
        ShowChanged(kIdeasList);
    }
    Wrote(events, true);
    return IdeaWrite::kDone;
}

IdeaWrite WriteTodoFollowUp(const char *recording_id, bool pinned)
{
    return SetFollowUpFrom(kTodosList, recording_id, pinned);
}

// Mark complete and Mark incomplete on To-dos, on LVGL's task: the to-do's own `completed`, as the old's did, which
// Follow-ups' box is not (FOLLOUP_UI_PORT §5), so only To-dos' list changes.
IdeaWrite WriteTodoCompleted(const char *recording_id, bool completed)
{
    if (const IdeaWrite may = MayWrite(kTodosList, recording_id); may != IdeaWrite::kDone) {
        return may;
    }
    const uint32_t events = s_list_events;
    if (!archive::MarkRecordingCompleted(recording_id, completed)) {
        return Refused();
    }
    Front(kTodosList).SetChecked(recording_id, completed);
    Wrote(events);
    return IdeaWrite::kDone;
}

IdeaWrite DeleteTodoLive(const char *recording_id)
{
    return DeleteFrom(kTodosList, recording_id);
}

// A recording's whole words from the card, trimmed, for the screen that shows them whole (FOLLOUP_UI_PORT §19, Whole
// words): one file read, nullptr when the card cannot give them or they are only blanks. Every caller holds the
// display's lock — LVGL's task, or the status task redrawing Vibe check — so one string serves them; good until the next.
std::string s_whole;

const char *ReadWholeLive(const char *recording_id)
{
    std::string words;
    if (recording_id == nullptr || !archive::ReadTranscript(recording_id, &words)) {
        return nullptr;
    }
    s_whole = live_lists::Trim(words);
    return s_whole.empty() ? nullptr : s_whole.c_str();
}

constexpr LiveWords kLiveWords = {ReadWholeLive};

// The Sticky, built as it opens, on LVGL's task with the lock held, from Follow-ups' list as it stands: no listing of
// the card there (FOLLOUP_UI_PORT §19, rule 3), and every write already shown in it. The old listed the card at each
// opening. A follow-up just added from Notes or To-dos joins it at the next listing, as it joins Follow-ups' list. The
// follow-up on show reads its whole words from the card the first time it is shown (Whole words).
live_lists::StickyList s_sticky;

const StickyData &ReadSticky()
{
    s_sticky.Build(Front(kFollowupsList).View());
    return s_sticky.View();
}

const char *StickyWholeLive(int index)
{
    return s_sticky.Whole(index, ReadWholeLive);
}

constexpr LiveSticky kLiveSticky = {ReadSticky, StickyWholeLive};

// Vibe check's deck over the ideas list, on LVGL's task with the lock held: read, it follows the list as it now is,
// so every write and listing shows in it; Begin starts a session as the screen is built.
live_lists::IdeaDeck s_deck;

const IdeasData &ReadIdeas()
{
    s_deck.Follow(Front(kIdeasList).View(), esp_random);
    return s_deck.View();
}

void BeginIdeasLive()
{
    s_deck.Begin(Front(kIdeasList).View(), esp_random);
}

bool AnotherIdea()
{
    s_deck.Follow(Front(kIdeasList).View(), esp_random);
    return s_deck.Another(esp_random);
}

IdeaWrite DeleteIdeaLive(const char *recording_id)
{
    return DeleteFrom(kIdeasList, recording_id);
}

// Follow up on Vibe check, on LVGL's task: `follow_up` set and `follow_up_completed` cleared, the kind kept, as the
// old's `PinCurrentIdea` did (`MarkRecordingFollowUp(id, true, false)`). The idea leaves the deck and Notes' row has
// its pin, in place; Follow-ups' row is one only a listing builds, so the lists are listed again.
IdeaWrite FollowUpIdeaLive(const char *recording_id)
{
    const std::string kept(recording_id != nullptr ? recording_id : "");  // a caller's id may be a row's own
    recording_id = kept.c_str();
    if (const IdeaWrite may = MayWrite(kIdeasList, recording_id); may != IdeaWrite::kDone) {
        return may;
    }
    const uint32_t events = s_list_events;
    if (!archive::MarkRecordingFollowUp(recording_id, true, false)) {
        return Refused();
    }
    Front(kIdeasList).Remove(recording_id);
    if (Front(kNotesList).SetPinned(recording_id, true)) {
        ShowChanged(kNotesList);
    }
    Wrote(events, true);
    return IdeaWrite::kDone;
}

constexpr LiveIdeas kLiveIdeas = {ReadIdeas, BeginIdeasLive, AnotherIdea, DeleteIdeaLive, FollowUpIdeaLive};
constexpr LiveFollowups kLiveFollowups = {ReadFollowups, WriteFollowupCompleted, DeleteFollowupLive};
constexpr LiveNotes kLiveNotes = {ReadNotes, WriteNoteFollowUp, DeleteNoteLive, WriteNoteToTodo};
constexpr LiveTodos kLiveTodos = {ReadTodos, WriteTodoFollowUp, WriteTodoCompleted, DeleteTodoLive};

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
// screen on top (DESIGN → Layout → Regions). Under the display's lock.
void ShowStatus(const ClockChange &change)
{
    if (home::Footer() == nullptr) {
        return;
    }
    widgets::SetStatusBars(Status());
    if (change.date) {
        home::Apply(Home(), Status());
    }
    lock_screen::Apply();  // the lock screen's figures and date, when it stands: the same one partial refresh (FOLLOUP_UI_PORT §19, slice 8)
}

// Time's rollers, the 12-hour way, from the clock now (model.h, LiveClock).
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

// Time's Save: the rollers' time becomes the clock and overrides the network until Sync, and the bars and Home's date
// line follow it at once. On LVGL's task, with the display's lock held.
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

// Time's Save and Sync keep the zone: NVS holds it, and the wall clock reads as it did, so no bar changes.
bool WriteTimeZone(int zone)
{
    if (!timezone_service::SetZone(zone)) {
        return false;
    }
    MarkListsDue();  // a recording's time is its instant in the zone, so the rows' times move with it
    return true;
}

// Time's Sync with Wi-Fi joined asks the network, and its answer ends the override; the outcome comes back through
// OnNetworkTime.
bool AskNetworkTime()
{
    return timezone_service::RequestSync();
}

// A sync's end, on LVGL's task under the display's lock: Time's news when Sync asked for it, and on success every bar
// and Home's date line follow the clock, as the minute's tick and `tnet` do; Time's rollers only when Sync asked
// (FOLLOUP_UI_PORT §17).
constexpr uintptr_t kSyncSucceeded = 1;
constexpr uintptr_t kSyncAsked = 2;

void LandSync(void *outcome)
{
    const uintptr_t bits = reinterpret_cast<uintptr_t>(outcome);
    const bool succeeded = (bits & kSyncSucceeded) != 0;
    if (LandNetworkTime(succeeded, (bits & kSyncAsked) != 0)) {
        if (succeeded) {
            ShowStatus(FillClock());
        }
        time_page::Apply(Time(), Status());
    }
}

// On the sync's own task (timezone_service::SetSyncHandler), whose small stack only syncs: the drawing is handed to
// LVGL's next pass, on LVGL's own stack, as live_wifi's is. The outcome rides in the call's argument.
void OnNetworkTime(bool succeeded, bool asked)
{
    if (!lvgl_display::Lock()) {
        return;
    }
    const uintptr_t bits = (succeeded ? kSyncSucceeded : 0) | (asked ? kSyncAsked : 0);
    if (lv_async_call(LandSync, reinterpret_cast<void *>(bits)) != LV_RESULT_OK) {
        ESP_LOGW(kTag, "the network's time not landed: LVGL refused the call");
    }
    lvgl_display::Unlock();
}

// --- The setup page's writes (FOLLOUP_UI_PORT §19, The setup page's cue) -------------------------------------------
// Each write the page makes is heard on the Sticky as it lands: sound.success once its outcome has happened,
// sound.error when it failed, with its words on the page and no new toast on the glass (DESIGN → Exceptions). A
// write's outcome comes from web_portal on the server's task (in a bench build, `page`'s on the console's task too)
// and is landed on LVGL's next pass, where the recording and Settings are read; a join's comes later, from live_wifi.

// A page write's outcome, heard: none while a recording is open, start sound to stop sound, since a buzzer in a
// recording is never allowed and the page shows the outcome. The lock screen lets it play. On LVGL's task. Each is
// logged `page cue: …` in every build, so a walk, or a person's own log, tells which sound played; it names no secret.
void PageCue(bool succeeded)
{
    if (Record().phase == RecordPhase::kRecording) {
        ESP_LOGI(kTag, "page cue: silent (recording)");
        return;
    }
    ESP_LOGI(kTag, "page cue: %s", succeeded ? "success" : "error");
    lvgl_display::PlayCue(succeeded ? lvgl_display::Cue::kSuccess : lvgl_display::Cue::kError);
}

// The page's own join landed or failed (live_wifi::NotePageJoin), on LVGL's task under the display's lock.
void PageJoinCue(bool joined)
{
    PageCue(joined);
}

// Settings' key toast and the page's key cue never both sound as the write lands. KeyNewsRaised keeps whether Settings
// told the latest news as its toast, a saved or a deleted (whose toast sounds); the page's key write, landed after it,
// then sounds only when no toast did. Each toast is spent by one write. News Settings held — behind a format, a toast
// standing on it, a press still at work or the unlock sound — sounded no toast: the cue plays, and the toast sounds when
// it is told later. Under the display's lock.
bool s_key_toast_sounded = false;

bool KeyToastSounded()
{
    live_gemini::CatchUp();  // the news this write raised, told by Settings, held or dropped, before the cue is chosen
    return std::exchange(s_key_toast_sounded, false);
}

// The outcome rides in the call's argument: the write in the low byte, then a bit each.
constexpr uintptr_t kPageWriteMask = 0xFF;
constexpr uintptr_t kPageFailed = 1u << 8;
constexpr uintptr_t kPageZoneMoved = 1u << 9;
constexpr uintptr_t kPageClockSet = 1u << 10;

// On LVGL's task under the display's lock. A time write that moved the zone or set the clock lands first, as Time's
// Save does: every bar and Home's date line follow, the rows' times when the zone moved (WriteTimeZone), and an open
// Time's zone field unless the person picked a zone, its rollers unless they hold an edit (FOLLOUP_UI_PORT §17).
// Then the cue.
void LandPageWrite(void *outcome)
{
    using web_portal::PageWrite;
    const uintptr_t bits = reinterpret_cast<uintptr_t>(outcome);
    const auto write = static_cast<PageWrite>(bits & kPageWriteMask);
    const bool failed = (bits & kPageFailed) != 0;
    if (write == PageWrite::kTime && (bits & (kPageZoneMoved | kPageClockSet)) != 0) {
        if ((bits & kPageZoneMoved) != 0) {
            MarkListsDue();
        }
        LandPageTime();
        ShowStatus(FillClock());
        time_page::Apply(Time(), Status());
    }
    if ((write == PageWrite::kKeySave || write == PageWrite::kKeyDelete) && !failed && KeyToastSounded()) {
        ESP_LOGI(kTag, "page cue: silent (toast sounded)");
        return;  // Settings' toast sounded for it: one sound
    }
    PageCue(!failed);
}

// A page write decided (web_portal::SetWriteHandler), on the server's task, or in a bench build on the console's for
// `page` (web_portal::BenchTimeWrite): a join started is noted for its outcome,
// to come on Wi-Fi's events; any other outcome goes to LVGL's next pass, on LVGL's own stack.
void OnPageWrite(const web_portal::WriteOutcome &outcome)
{
    if (!lvgl_display::Lock()) {
        return;
    }
    if (outcome.result == web_portal::WriteResult::kStarted) {
        live_wifi::NotePageJoin(outcome.join_generation);
    } else {
        const uintptr_t bits = static_cast<uintptr_t>(outcome.write) |
                               (outcome.result == web_portal::WriteResult::kFailed ? kPageFailed : 0) |
                               (outcome.zone_moved ? kPageZoneMoved : 0) | (outcome.clock_set ? kPageClockSet : 0);
        if (lv_async_call(LandPageWrite, reinterpret_cast<void *>(bits)) != LV_RESULT_OK) {
            ESP_LOGW(kTag, "the setup page's write not landed: LVGL refused the call");
        }
    }
    lvgl_display::Unlock();
}

constexpr LiveClock kLiveClock = {ReadTimeClock, WriteTimeClock, ReadTimeZone, WriteTimeZone, AskNetworkTime};
static_assert(kTimeZoneCount == timezone_service::kZoneCount, "Time lists the service's zones, one for one");

// --- Settings' storage and Format SD (slice 1) ----------------------------------------------------------------------
// Settings' SD card status and Format SD on the card (FOLLOUP_UI_PORT §19): the status task reads the card's free space
// off LVGL's task, as the old's Settings read it, and keeps it for Settings() to return; Format SD asks the card's
// worker, whose outcome the status task ends the request with, as the old's app_shell did.

// What Settings shows of the card, under the display's lock, or at boot before any screen.
struct StorageReading {
    bool card = false;  // in, mounted and its space read: the old's `has_sd_card`
    char free_words[24] = "";
    int8_t used_percent = 0;
    uint16_t wait_seconds = 0;  // a format's estimate from the card's size (live_rules::FormatWaitSeconds)
};
StorageReading s_storage;
// The format's request Settings tells, under the display's lock: started on LVGL's task, ended on the status task.
FormatRequest s_format = {FormatPhase::kIdle, FormatFailure::kGeneric, 0, false};
// The outcome the card's worker sent, for the status task to end the request with; the error before the flag.
enum FormatOutcome : int { kNoOutcome, kFormatted, kNotFormatted };
std::atomic<int> s_format_outcome = kNoOutcome;
std::atomic<esp_err_t> s_format_error = ESP_OK;
std::atomic<int64_t> s_format_start_us = 0;

bool SameReading(const StorageReading &a, const StorageReading &b)
{
    return a.card == b.card && a.used_percent == b.used_percent && a.wait_seconds == b.wait_seconds &&
           std::strcmp(a.free_words, b.free_words) == 0;
}

// The card's space, off LVGL's task: GetStorageStats holds the shared bus. Not while a write or a format holds the
// card, as the old's Settings did not: false then, and the reading stays due. No space read is no card, the old's rule.
bool ReadStorage(StorageReading *out)
{
    const storage_service::Snapshot card = storage_service::GetSnapshot();
    if (storage_service::IsWriteBusy() || card.mode == storage_service::Mode::kFormatting) {
        return false;
    }
    s_storage_due = false;  // before the read: a change during it makes it due again
    const int64_t start = esp_timer_get_time();
    storage_service::StorageStats stats = {};
    *out = {};
    out->card = card.inserted && card.mounted && storage_service::GetStorageStats(&stats);
    if (out->card) {
        live_rules::FreeWords(stats.free_bytes, out->free_words, sizeof out->free_words);
        out->used_percent = static_cast<int8_t>(stats.used_percent < 0 ? 0 : std::min(stats.used_percent, 100));
        out->wait_seconds = live_rules::FormatWaitSeconds(stats.total_bytes);
    }
    ESP_LOGI(kTag, "storage: %s, %d%% used, read in %lld ms", out->card ? out->free_words : "no card",
             out->used_percent, static_cast<long long>((esp_timer_get_time() - start) / 1000));
    return true;
}

// The Archive's request Settings tells, under the display's lock: started on LVGL's task, ended on the status task.
ArchiveRequest s_archive = {ArchivePhase::kIdle, false, 0, 0, 0};
// Scan files' request, likewise.
FileScanRequest s_file_scan = {FileScanPhase::kIdle, false, 0, 0, 0, 0, 0};

// Settings() reads the card through this, under the display's lock.
void ReadSettingsStorage(SettingsData *data)
{
    data->card = s_storage.card;
    data->free_words = s_storage.card ? s_storage.free_words : nullptr;
    data->used_percent = s_storage.card ? s_storage.used_percent : 0;
    data->format = s_format;
    data->key = live_gemini::News();
    data->archive = s_archive;
    data->scan = s_file_scan;
}

// The card is asked to format only once Settings' wait is whole on the glass (lvgl_display::AfterNextFrame): the
// format holds the SPI bus the glass shares for all of its ~20 s, and asked at once it left the confirm dialog's frame
// standing that long. From the yes to the outcome every press is dropped (HoldInput), so nothing acts behind the wait,
// and nothing locks, leaves Settings or covers it (folloup::Formatting). Once the card is asked, the Sticky waits for
// its outcome however long it takes: it cannot tell a slow card from a stuck one ("Wait for the card", the person,
// 2026-12-28). Only a format whose card was never asked by its bound is given up as failed (FOLLOUP_UI_PORT §19).
constexpr int64_t kFormatHoldLeastUs = 120LL * 1000 * 1000;  // the bound: three times the wait's estimate, at least this
std::atomic<bool> s_format_due = false;  // confirmed, not yet asked of the card; changed under the display's lock
std::atomic<bool> s_format_holds_input = false;  // changed under the display's lock
int64_t s_format_hold_until_us = 0;      // under the display's lock

// Under the display's lock: presses act again, once — with the outcome, or with a format never asked given up.
void ReleaseFormatHold()
{
    if (s_format_holds_input) {
        s_format_holds_input = false;
        lvgl_display::HoldInput(false);
    }
}

// On LVGL's task under the lock, once the wait's frame is whole on the glass. A request the card refuses now is ended
// by the status task as a failure the worker told, no card when it is out.
void AskCardToFormat()
{
    if (!s_format_due) {
        return;
    }
    s_format_due = false;
    const int64_t waited_ms = (esp_timer_get_time() - s_format_start_us) / 1000;
    const esp_err_t err = storage_service::RequestFormatSdCard();
    if (err == ESP_OK) {
        ESP_LOGI(kTag, "Format SD: asked, %lld ms after the yes", static_cast<long long>(waited_ms));
        return;
    }
    ESP_LOGW(kTag, "Format SD: refused: %s", esp_err_to_name(err));
    s_format_error = storage_service::GetSnapshot().inserted ? err : ESP_ERR_NOT_FOUND;
    s_format_outcome = kNotFormatted;
}

// A recording waiting for its frame to be saved (SaveRecordingLive to WriteRecording), on LVGL's task only.
// lvgl_display::AfterNextFrame holds one piece of work, and Record's save and Format SD's request both wait in it: a
// format confirmed while a recording waits to be saved is refused, so it never replaces the save. The other way round
// cannot happen: from the format's yes every press is dropped and Record starts nothing (Formatting), so no recording
// starts, by a hold or by the wake word. Archive's start and the read an Archive press asks wait there too, and
// refuse or wait likewise (StartArchiveLive, ArchivableNow).
bool s_record_save_due = false;

// Format SD, the person's yes in its dialog, on LVGL's task with the lock held: the request starts here, and the card
// is asked after the next frame (AskCardToFormat); its outcome lands at a later poll. A card that is not ready to
// format now ends it at once as failed — no card when it is out, as the old's app_shell mapped it — so the screen
// tells it. False with no card or a format already running.
bool StartFormatLive()
{
    if (!s_storage.card || s_format.phase == FormatPhase::kStarted) {
        return false;
    }
    const storage_service::Snapshot card = storage_service::GetSnapshot();
    if (s_record_save_due) {
        ESP_LOGW(kTag, "Format SD: refused: a recording is waiting to be saved");
        s_format = {FormatPhase::kFailed, FormatFailure::kGeneric, s_format.generation + 1, false};
        return true;
    }
    if (card.inserted && card.mode == storage_service::Mode::kAppMounted) {
        s_format_outcome = kNoOutcome;
        s_format_start_us = esp_timer_get_time();
        const uint16_t wait_s = s_storage.wait_seconds;
        ESP_LOGI(kTag, "Format SD: confirmed, about %u s; the card is asked once the wait is on the glass",
                 static_cast<unsigned>(wait_s));
        s_format = {FormatPhase::kStarted, FormatFailure::kGeneric, s_format.generation + 1, false, wait_s};
        s_format_due = true;
        s_format_holds_input = true;
        s_format_hold_until_us = s_format_start_us + std::max(kFormatHoldLeastUs, 3LL * wait_s * 1000 * 1000);
        lvgl_display::HoldInput(true);
        lvgl_display::AfterNextFrame(AskCardToFormat);
        return true;
    }
    ESP_LOGW(kTag, "Format SD: refused: the card is %s", card.inserted ? "not ready" : "out");
    s_format = {FormatPhase::kFailed, card.inserted ? FormatFailure::kGeneric : FormatFailure::kNoCard,
                s_format.generation + 1, false};
    return true;
}

// On the status task: a format whose card was never asked by its bound — the wait's frame never whole — is given up as
// failed, the card never asked after: nothing was erased, so the failure's toast and sound are true, Format SD is
// enabled and presses act again, and the person can try again or move on ("It should fail and give up", the person,
// 2026-12-28; FOLLOUP_UI_PORT §19). A format whose card was asked is never given up: AskCardToFormat clears the ask
// under the same lock, so the card's outcome alone ends it ("Wait for the card", the person, 2026-12-28). This lock
// waits only behind a frame already waiting on the bus. True when Settings was drawn.
bool GiveUpFormat()
{
    if (!s_format_due || !lvgl_display::Lock()) {
        return false;
    }
    bool drawn = false;
    if (s_format_due && esp_timer_get_time() >= s_format_hold_until_us) {
        ESP_LOGE(kTag, "Format SD: the card not asked in %lld s; given up as failed",
                 static_cast<long long>((s_format_hold_until_us - s_format_start_us) / 1000000));
        s_format_due = false;
        s_format = {FormatPhase::kFailed, FormatFailure::kGeneric, s_format.generation + 1, false};
        ReleaseFormatHold();
        drawn = settings::StorageChanged();
    }
    lvgl_display::Unlock();
    return drawn;
}

void FormatTold()
{
    s_format.told = true;
}

// The card's state changed, on the task that changed it — the format's worker, or LVGL's inside a request — never
// under the display's lock: a format's outcome is noted for the status task, and nothing is drawn here.
void OnStorageChanged(const storage_service::Event &event, void *)
{
    const storage_service::Snapshot &card = event.snapshot;
    if (card.operation != storage_service::Operation::kFormatSd) {
        return;
    }
    if (card.phase == storage_service::OperationPhase::kSucceeded) {
        s_format_error = ESP_OK;
        s_format_outcome = kFormatted;
    } else if (card.phase == storage_service::OperationPhase::kFailed) {
        s_format_error = card.last_error;
        s_format_outcome = kNotFormatted;
    }
}

// Whether a format this model started is running, under the display's lock: an outcome ends only that one, once. An
// outcome with none running — one already ended, or the card's own — is dropped.
bool FormatRunning()
{
    if (!lvgl_display::Lock()) {
        return false;
    }
    const bool running = s_format.phase == FormatPhase::kStarted;
    lvgl_display::Unlock();
    return running;
}

// On the status task: a format's outcome ends the request, once the worker has let the card go, so the card's space
// is read with it and Settings draws both in one refresh. After a format the archive is empty, counted with no scan,
// and its event relists the card and redraws Home, and the summaries go, as the old's app_shell reset both. A failed
// format may have wiped the card all the same, so the archive is scanned again: the old kept its counts. A failure
// with the card not found is no card, the old's mapping. No other format can start meanwhile: the request stays
// started until this ends it, however long the card takes. True when Settings was drawn.
bool FinishFormatLive()
{
    const int outcome = s_format_outcome;
    if (outcome == kNoOutcome || storage_service::IsWriteBusy() ||
        storage_service::GetSnapshot().mode == storage_service::Mode::kFormatting) {
        return false;
    }
    s_format_outcome = kNoOutcome;
    if (!FormatRunning()) {
        return false;
    }
    const esp_err_t err = s_format_error;
    ESP_LOGI(kTag, "Format SD: %s in %lld ms", outcome == kFormatted ? "formatted" : esp_err_to_name(err),
             static_cast<long long>((esp_timer_get_time() - s_format_start_us) / 1000));
    if (outcome == kFormatted) {
        archive::ResetForFormat();
        summary_service::ResetForFormat();
    } else if (storage_service::GetSnapshot().mounted) {
        archive::Refresh(true);  // the glass draws meanwhile: a few recordings a hold (APP_ARCHITECTURE §12)
    }
    MarkListsDue();
    StorageReading reading;
    const bool read = ReadStorage(&reading);  // a write begun meanwhile leaves it due, for RefreshStorage
    if (!lvgl_display::Lock()) {
        return false;
    }
    s_format = {outcome == kFormatted ? FormatPhase::kSucceeded : FormatPhase::kFailed,
                err == ESP_ERR_NOT_FOUND ? FormatFailure::kNoCard : FormatFailure::kGeneric, s_format.generation + 1,
                false};
    ReleaseFormatHold();  // with the outcome: the next press acts on the frame that tells it
    if (read) {
        s_storage = reading;
    }
    const bool drawn = settings::StorageChanged();
    lvgl_display::Unlock();
    return drawn;
}

// On the status task, when due: the card's space read again, and Settings shown again when it changed. True when
// Settings was drawn.
bool RefreshStorage()
{
    StorageReading reading;
    if (!s_storage_due || !ReadStorage(&reading) || !lvgl_display::Lock()) {
        return false;
    }
    bool drawn = false;
    if (!SameReading(reading, s_storage)) {
        s_storage = reading;
        drawn = settings::StorageChanged();
    }
    lvgl_display::Unlock();
    return drawn;
}

// --- Archive (APP_ARCHITECTURE §12) ----------------------------------------------------------------------------------
// The archive moves on a task of its own, which tells each hold's count with no LVGL lock: it is noted here and landed
// under the lock by the status task, as a format's outcome is. As a format's, the work begins once Settings' wait is
// whole on the glass, and from the yes to the outcome every press is dropped (HoldInput).

// The count steps on the glass no faster than this (DESIGN → Motion).
constexpr int64_t kArchiveStepUs = 5LL * 1000 * 1000;
constexpr int kNoArchiveOutcome = -1;
std::atomic<bool> s_archiving = false;    // from the yes to the outcome landed
std::atomic<bool> s_archive_due = false;  // confirmed, the archive's task not started yet
std::atomic<int> s_archive_moved = 0, s_archive_total = 0;
std::atomic<int> s_archive_outcome = kNoArchiveOutcome;
int64_t s_archive_start_us = 0, s_archive_step_us = 0;  // under the display's lock
std::atomic<int> s_archivable = -1;                     // what Archive could move, as the status task last counted it

// The last mark the threshold toast told (archive_rules.h), kept through restarts beside Welcome's flag as the mark
// over 25 in a u8.
constexpr const char *kArchiveNvsNamespace = "app_state";
constexpr const char *kArchiveMarkKey = "arch_told";
std::atomic<int> s_archive_mark = 0;

// kBoardUp, a step of its own: the mark is read; what Archive could move is unknown until the status task counts it.
void LoadArchiveMark()
{
    s_archive_mark = 0;
    s_archivable = -1;
    nvs_handle_t handle = 0;
    if (nvs_open(kArchiveNvsNamespace, NVS_READONLY, &handle) != ESP_OK) {
        return;
    }
    uint8_t steps = 0;
    if (nvs_get_u8(handle, kArchiveMarkKey, &steps) == ESP_OK) {
        s_archive_mark = steps * archive_rules::kStep;
    }
    nvs_close(handle);
}

int ReadArchiveMark()
{
    return s_archive_mark;
}

// On LVGL's task, whose stack is internal: NVS writes to flash (APP_ARCHITECTURE §11). A write that fails is logged;
// this boot keeps the mark, and the next may tell the news once more.
void KeepArchiveMark(int mark)
{
    if (mark == s_archive_mark) {
        return;
    }
    s_archive_mark = mark;
    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open(kArchiveNvsNamespace, NVS_READWRITE, &handle);
    if (err == ESP_OK) {
        err = nvs_set_u8(handle, kArchiveMarkKey, static_cast<uint8_t>(std::min(mark / archive_rules::kStep, 255)));
        if (err == ESP_OK) {
            err = nvs_commit(handle);
        }
        nvs_close(handle);
    }
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "the archive's mark not kept: %s", esp_err_to_name(err));
    }
}

// The press's read of the card, once the frame that says "Still reading" is whole on the glass: the read takes the bus
// the panel shares, a few recordings a hold, and its first hold would hold the toast's frame back.
void ReadCardForArchive()
{
    if (!archive::Reading()) {
        archive::RefreshAsync();
    }
}

// What a press of "Archive recordings" counts. Not known with no read running — the index set aside, as after a wake
// from light sleep, or a read behind the flash's copy that failed — nothing else would read the card until the next
// write, so the read is asked for and "Try again soon" is true. One running already, on any task, is left to end
// (archive::Reading). Asked after the press's frame: the toast is raised after this returns, in the same press,
// before LVGL draws again. AfterNextFrame has one slot, and the last call wins: with a recording waiting there to be
// saved the read is left unasked, as Format SD and Archive refuse then (s_record_save_due); a save that lands finds no
// index standing and has the card scanned on the worker anyway, and one that fails leaves the read to the next press.
// A later caller that replaces the read leaves it unasked, and the next press asks.
int ArchivableNow()
{
    const int count = archive::CountArchivable();
    if (count < 0 && !s_record_save_due && storage_service::GetSnapshot().mounted && !archive::Reading()) {
        lvgl_display::AfterNextFrame(ReadCardForArchive);
    }
    return count;
}

int ArchivableCounted()
{
    return s_archiving ? -1 : s_archivable.load();
}

// On the status task: counted again after the card or the archive changed, and at each poll while it is not known,
// which costs no sort.
void CountArchive()
{
    if (!s_archiving && (s_archivable_due.exchange(false) || s_archivable < 0)) {
        s_archivable = archive::CountArchivable();
    }
}

// On the archive's task.
void OnArchiveProgress(const archive::ArchiveProgress &progress, void *)
{
    s_archive_moved = progress.moved;
    s_archive_total = progress.total;
    if (progress.outcome != archive::ArchiveOutcome::kMoving) {
        s_archive_outcome = static_cast<int>(progress.outcome);  // last: the counts are read after it
    }
}

// Once the wait's frame is whole (lvgl_display::AfterNextFrame).
void BeginArchiveMoves()
{
    if (s_archive_due.exchange(false) && !archive::StartArchive(OnArchiveProgress, nullptr)) {
        ESP_LOGW(kTag, "Archive: not started");
        s_archive_outcome = static_cast<int>(archive::ArchiveOutcome::kFailed);
    }
}

// Archive, the person's yes in its dialog, on LVGL's task with the lock held. A recording waiting to be saved holds
// the one AfterNextFrame slot, so an Archive then fails at once, as a format does. False while a format or an Archive
// runs.
bool StartArchiveLive(int count)
{
    if (s_archiving || s_format.phase == FormatPhase::kStarted || count <= 0) {
        return false;
    }
    const uint16_t total = static_cast<uint16_t>(std::min(count, static_cast<int>(UINT16_MAX)));
    if (s_record_save_due) {
        ESP_LOGW(kTag, "Archive: refused: a recording is waiting to be saved");
        s_archive = {ArchivePhase::kFailed, false, 0, total, s_archive.generation + 1};
        return true;
    }
    s_archive_outcome = kNoArchiveOutcome;
    s_archive_moved = 0;
    s_archive_total = total;
    s_archive_start_us = s_archive_step_us = esp_timer_get_time();
    s_archive = {ArchivePhase::kMoving, false, 0, total, s_archive.generation + 1};
    s_archiving = true;
    s_archivable = -1;  // the count of before the move is told no more
    s_archive_due = true;
    lvgl_display::HoldInput(true);
    lvgl_display::AfterNextFrame(BeginArchiveMoves);
    ESP_LOGI(kTag, "Archive: confirmed, %d recordings", count);
    return true;
}

void ArchiveTold()
{
    s_archive.told = true;
}

ArchivePhase PhaseOf(archive::ArchiveOutcome outcome, int moved)
{
    switch (outcome) {
    case archive::ArchiveOutcome::kMoving:
        return ArchivePhase::kMoving;
    case archive::ArchiveOutcome::kDone:
        return moved > 0 ? ArchivePhase::kDone : ArchivePhase::kNothing;
    case archive::ArchiveOutcome::kNothing:
        return ArchivePhase::kNothing;
    case archive::ArchiveOutcome::kUnread:
        return ArchivePhase::kUnread;
    case archive::ArchiveOutcome::kNoCard:
        return ArchivePhase::kNoCard;
    case archive::ArchiveOutcome::kStopped:
        return ArchivePhase::kStopped;
    case archive::ArchiveOutcome::kFailed:
        break;
    }
    return ArchivePhase::kFailed;
}

// On the status task: the count stepped on the glass, or the outcome landed with the card's space read, so Settings
// draws both in one refresh. An Archive whose task was never started by a format's least bound, the wait's frame never
// whole, is given up as failed. True when Settings was drawn.
bool PollArchive()
{
    if (!s_archiving) {
        return false;
    }
    int outcome = s_archive_outcome;
    StorageReading reading;
    const bool read = outcome != kNoArchiveOutcome && ReadStorage(&reading);
    if (!lvgl_display::Lock()) {
        return false;
    }
    const int64_t now = esp_timer_get_time();
    if (s_archive_due && now - s_archive_start_us >= kFormatHoldLeastUs && s_archive_due.exchange(false)) {
        ESP_LOGE(kTag, "Archive: never started; given up as failed");
        outcome = static_cast<int>(archive::ArchiveOutcome::kFailed);
    }
    const int moved = s_archive_moved;
    bool drawn = false;
    if (outcome != kNoArchiveOutcome) {
        const ArchivePhase phase = PhaseOf(static_cast<archive::ArchiveOutcome>(outcome), moved);
        s_archive = {phase, false, static_cast<uint16_t>(moved), static_cast<uint16_t>(s_archive_total.load()),
                     s_archive.generation + 1};
        s_archiving = false;
        s_archivable_due = true;
        lvgl_display::HoldInput(false);  // with the outcome: the next press acts on the frame that tells it
        if (read) {
            s_storage = reading;
        }
        drawn = settings::StorageChanged();
    } else if (moved != s_archive.moved && now - s_archive_step_us >= kArchiveStepUs) {
        s_archive.moved = static_cast<uint16_t>(moved);
        s_archive.total = static_cast<uint16_t>(s_archive_total.load());
        ++s_archive.generation;
        s_archive_step_us = now;
        drawn = settings::StorageChanged();
    }
    lvgl_display::Unlock();
    return drawn;
}

// --- Scan files (APP_ARCHITECTURE §12) ------------------------------------------------------------------------------
// The scan reads on a task of its own, which tells its numbers with no LVGL lock: they are noted here and landed by a
// timer of LVGL's own, made at the press, not by the status task, which a card just put in keeps busy for about 24 s.
// From the press to the outcome every press is dropped (HoldInput); the screen lets its Stop through once "Stop" is
// on the glass.

constexpr int kNoScanOutcome = -1;
constexpr uint32_t kFileScanPollMs = 100;                        // the outcome is on the glass this soon after the end
constexpr int64_t kFileScanStartBoundUs = 120LL * 1000 * 1000;   // no task by then: given up as failed
constexpr int64_t kFileScanStepUs = 5LL * 1000 * 1000;           // the count steps at most this often
constexpr uint32_t kFileScanPanelStepMs = 20;                    // the scan's wait for the panel, in steps
constexpr uint32_t kFileScanPanelWaitMs = 1500;                  // and at its longest
std::atomic<bool> s_file_scanning = false;      // from the press to the outcome landed
std::atomic<bool> s_file_scan_due = false;      // pressed, the scan's task not started yet
std::atomic<bool> s_file_scan_stopped = false;  // Stop was asked: the scan's task waits for no panel
std::atomic<int> s_file_scan_read = 0, s_file_scan_total = 0, s_file_scan_found = 0, s_file_scan_unread = 0;
std::atomic<int> s_file_scan_outcome = kNoScanOutcome;
int64_t s_file_scan_start_us = 0, s_file_scan_step_us = 0;  // under the display's lock
lv_timer_t *s_file_scan_poll = nullptr;                     // under the display's lock

void PollFileScan(lv_timer_t *timer);

// A V1.0 draws a small change by about a dozen scans, each taking the bus the scan's holds take: with holds 50 ms apart
// the panel got one or so a second, and a frame was 10 s or more from whole. So the scan's task waits here, between two
// holds and under no lock, until the scans are done — kFileScanPanelWaitMs at most, then it reads on. Never busy on a
// V2.0.
void LetThePanelFinish()
{
    for (uint32_t waited = 0;
         waited < kFileScanPanelWaitMs && !s_file_scan_stopped && lvgl_display::RefreshBusy();
         waited += kFileScanPanelStepMs) {
        vTaskDelay(pdMS_TO_TICKS(kFileScanPanelStepMs));
    }
}

// On the scan's task, before each hold and at the end.
void OnFileScanProgress(const archive::ScanProgress &progress, void *)
{
    s_file_scan_read = progress.read;
    s_file_scan_total = progress.total;
    s_file_scan_found = progress.found;
    s_file_scan_unread = progress.unread;
    if (progress.outcome != archive::ScanOutcome::kReading) {
        s_file_scan_outcome = static_cast<int>(progress.outcome);  // last: the counts are read after it
        return;                                                    // no hold follows: nothing to wait for
    }
    LetThePanelFinish();
}

// Once the press's frame is whole (lvgl_display::AfterNextFrame), so the scan's first hold of the bus the panel shares
// holds that frame back no longer than the press's own drawing.
void BeginFileScan()
{
    if (!s_file_scan_due.exchange(false)) {
        return;
    }
    s_file_scan.phase = FileScanPhase::kScanning;
    if (!archive::StartScan(OnFileScanProgress, nullptr)) {
        ESP_LOGW(kTag, "Scan files: not started");
        s_file_scan_outcome = static_cast<int>(archive::ScanOutcome::kFailed);
    }
}

// Scan files, on LVGL's task with the lock held. A recording waiting to be saved holds the one AfterNextFrame slot,
// so a scan then fails at once, as Archive does. False while a scan, an Archive or a format runs.
bool StartFileScanLive()
{
    if (s_file_scanning || s_archiving || s_format.phase == FormatPhase::kStarted) {
        return false;
    }
    const uint32_t generation = s_file_scan.generation + 1;
    if (s_record_save_due) {
        ESP_LOGW(kTag, "Scan files: refused: a recording is waiting to be saved");
        s_file_scan = {FileScanPhase::kFailed, false, 0, 0, 0, 0, generation};
        return true;
    }
    s_file_scan_poll = lv_timer_create(PollFileScan, kFileScanPollMs, nullptr);
    if (s_file_scan_poll == nullptr) {
        ESP_LOGE(kTag, "Scan files: no timer to land it");
        s_file_scan = {FileScanPhase::kFailed, false, 0, 0, 0, 0, generation};
        return true;
    }
    s_file_scan_outcome = kNoScanOutcome;
    s_file_scan_stopped = false;
    s_file_scan_read = s_file_scan_total = s_file_scan_found = s_file_scan_unread = 0;
    s_file_scan_start_us = s_file_scan_step_us = esp_timer_get_time();
    s_file_scan = {FileScanPhase::kStarting, false, 0, 0, 0, 0, generation};
    s_file_scanning = true;
    s_file_scan_due = true;
    lvgl_display::HoldInput(true);
    lvgl_display::AfterNextFrame(BeginFileScan);
    ESP_LOGI(kTag, "Scan files: pressed");
    return true;
}

void StopFileScanLive()
{
    if (!s_file_scanning) {
        return;
    }
    ESP_LOGI(kTag, "Scan files: Stop");
    if (s_file_scan_due.exchange(false)) {
        s_file_scan_outcome = static_cast<int>(archive::ScanOutcome::kStopped);
    } else {
        (void)archive::StopScan();  // none running: its outcome is noted already
    }
    s_file_scan_stopped = true;  // after StopScan: a wait it ends is followed by the scan seeing the Stop
}

uint16_t ScanCount(const std::atomic<int> &count)
{
    return static_cast<uint16_t>(std::clamp(count.load(), 0, static_cast<int>(UINT16_MAX)));
}

bool ShowFileScanLive()
{
    if (s_file_scan.phase != FileScanPhase::kScanning || s_file_scan_outcome != kNoScanOutcome) {
        return false;
    }
    s_file_scan.read = ScanCount(s_file_scan_read);
    s_file_scan.total = ScanCount(s_file_scan_total);
    ++s_file_scan.generation;
    s_file_scan_step_us = esp_timer_get_time();
    return true;
}

void FileScanTold()
{
    s_file_scan.told = true;
}

FileScanPhase PhaseOf(archive::ScanOutcome outcome)
{
    switch (outcome) {
    case archive::ScanOutcome::kDone:
        return FileScanPhase::kDone;
    case archive::ScanOutcome::kNone:
        return FileScanPhase::kNone;
    case archive::ScanOutcome::kStopped:
        return FileScanPhase::kStopped;
    case archive::ScanOutcome::kNoCard:
    case archive::ScanOutcome::kPulled:
        return FileScanPhase::kPulled;
    case archive::ScanOutcome::kReading:
    case archive::ScanOutcome::kFailed:
        break;
    }
    return FileScanPhase::kFailed;
}

// Under the display's lock: the outcome lands, presses act again with it, and Settings draws both.
void LandFileScan(int outcome)
{
    lv_timer_delete(s_file_scan_poll);
    s_file_scan_poll = nullptr;
    s_file_scan = {PhaseOf(static_cast<archive::ScanOutcome>(outcome)),
                   false,
                   ScanCount(s_file_scan_read),
                   ScanCount(s_file_scan_total),
                   ScanCount(s_file_scan_found),
                   ScanCount(s_file_scan_unread),
                   s_file_scan.generation + 1};
    s_file_scanning = false;
    s_archivable_due = true;
    lvgl_display::HoldInput(false);  // with the outcome: the next press acts on the frame that tells it
    (void)settings::StorageChanged();
}

// LVGL's timer from the press to the outcome, on its task under its lock: the count stepped on the glass, or the
// outcome landed, whether or not Settings is on the glass. A scan whose task was never started by
// kFileScanStartBoundUs, the press's frame never whole, is given up as failed.
void PollFileScan(lv_timer_t *)
{
    const int64_t now = esp_timer_get_time();
    if (s_file_scan_due && now - s_file_scan_start_us >= kFileScanStartBoundUs && s_file_scan_due.exchange(false)) {
        ESP_LOGE(kTag, "Scan files: never started; given up as failed");
        s_file_scan_outcome = static_cast<int>(archive::ScanOutcome::kFailed);
    }
    const int outcome = s_file_scan_outcome;
    const uint16_t read = ScanCount(s_file_scan_read);
    const uint16_t total = ScanCount(s_file_scan_total);
    const bool stepped = (read != s_file_scan.read || total != s_file_scan.total) &&
                         now - s_file_scan_step_us >= kFileScanStepUs;
    if (outcome != kNoScanOutcome) {
        LandFileScan(outcome);
    } else if (stepped) {
        s_file_scan.read = read;
        s_file_scan.total = total;
        ++s_file_scan.generation;
        s_file_scan_step_us = now;
        (void)settings::StorageChanged();
    }
}

constexpr LiveSettings kLiveSettings = {
    ReadSettingsStorage, StartFormatLive, FormatTold,        live_gemini::MarkNewsTold, ArchivableNow,
    StartArchiveLive,    ArchiveTold,     ArchivableCounted, ReadArchiveMark,           KeepArchiveMark,
    StartFileScanLive,   StopFileScanLive, ShowFileScanLive, FileScanTold};

// Home filled from the model and shown. FillHome writes what Home() returns, so it takes the lock a screen reads
// under — unless Home is not built yet, at boot.
void RedrawHome()
{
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

void OnArchiveChanged(const archive::Event &event, void *)
{
    s_archive_read = true;
    MarkListsDue();  // listed on the status task, never here: this may be LVGL's task, after a write
    WarnIfUnread(storage_service::GetSnapshot().mounted, event.snapshot.available);
    RedrawHome();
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
    (void)summary_service::RefreshCachedSummaries();  // the new card's summaries, or none with the card out
    const bool mounted = storage_service::GetSnapshot().mounted;
    if (mounted) {
        // The glass and keys work through the scan's holds, about 24 s at 206 recordings: the card in is drawn first —
        // Home's footer and banner with no counts yet, and Settings' space — so Home and Settings never say
        // "No SD card" meanwhile. The lists are built again only after the scan, by this task: one opened during it
        // still says so (APP_ARCHITECTURE §12, What is open).
        RedrawHome();
        (void)RefreshStorage();
    }
    if (mounted && archive::Refresh(true)) {  // a card put in while the glass draws: a few recordings a hold
        return true;
    }
    s_archive_read = false;  // again: an event of the old card's, late on another task, may have set it meanwhile
    WarnIfUnread(mounted, false);
    RedrawHome();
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
// the bars ticked, and each list's screen shown again when its list changed and it is on top — at midnight the day's
// headers and the clock land together (`motion.self-update`). True when a list's screen was drawn.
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
    const unsigned changed = SwapLists(listing);
    if (tick) {
        Tick(percent, charging);
    }
    bool drawn = false;
    for (int list = 0; list < kLists; ++list) {
        drawn |= (changed & (1u << list)) != 0 ? ShowChanged(list) : ShowIfStale(list);
    }
    // What the log gives of each list: its days, and the deck's ideas.
    const int sizes[kLists] = {ReadFollowups().day_count, ReadNotes().day_count, ReadTodos().day_count,
                               RowCount(Front(kIdeasList).View())};
    lvgl_display::Unlock();
    if (listing.built) {
        ESP_LOGI(kTag, "lists: Follow-ups %d days, Notes %d days, To-dos %d days, Vibe check's ideas %d, listed in "
                       "%lld ms, changed 0x%x%s",
                 sizes[kFollowupsList], sizes[kNotesList], sizes[kTodosList], sizes[kIdeasList],
                 static_cast<long long>((esp_timer_get_time() - listing.start_us) / 1000), changed,
                 drawn ? ", drawn" : "");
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
        // USB plugged in or out reads the battery at once, so the bolt lands within one poll.
        const bool battery_due = (now >= 0 ? tick : since_battery_ms >= kStatusPeriodMs) || UsbChanged();
        minute = now;
        if (battery_due) {
            since_battery_ms = 0;
        }
        // Settings drawn on this task, with a format's toast and sound: its stack's mark, as after the lists.
        const bool given_up = GiveUpFormat();
        const bool formatted = FinishFormatLive();
        const bool archived = PollArchive();
        if (RefreshStorage() || formatted || given_up || archived) {
            ESP_LOGI(kTag, "live_status: %u bytes of stack never used, after Settings",
                     static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
        }
        // The lists are read first, with no lock, so a new day's headers are ready for the tick's refresh.
        if (Draw(BuildLists(), tick || battery_due, battery_due)) {
            // Follow-ups laid out again on this task: its timeline is the deepest drawing this task does.
            ESP_LOGI(kTag, "live_status: %u bytes of stack never used, after the lists",
                     static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
        }
        CountArchive();  // after the lists, whose read of the card makes the archive's index stand
    }
}

void ListAtBoot();

// kBoardUp, after the core's devices::Init and before the panel: the card is mounted first and stays mounted
// (STICKY_HARDWARE_SPECS §7); the archive is scanned here, on the main task, so Home's first frame has its counts with
// no second refresh (no NVS cache, FOLLOUP_UI_PORT §19).
void StartCard()
{
    if (const esp_err_t err = storage_service::Init(); err != ESP_OK) {
        ESP_LOGE(kTag, "storage did not start: %s; Home shows no card", esp_err_to_name(err));
    }
    storage_service::SetEventHandler(OnStorageChanged, nullptr);
    archive::Init();
    archive::SetEventHandler(OnArchiveChanged, nullptr);
    const int64_t start = esp_timer_get_time();
    s_archive_read = false;
    // The index's copy in the flash makes Home and the lists at once, and the card is read against it on the archive's
    // worker, a few recordings a hold of the bus, from StartStatus, once Home's first frame is under way: started here,
    // the read held the card's lock under this task until it ended. With no copy for this card, the card is read here,
    // whole (APP_ARCHITECTURE §12).
    const bool mounted = storage_service::IsMounted();
    const bool from_copy = mounted && archive::LoadCache();
    s_read_behind_copy = from_copy;
    if (!from_copy && mounted) {
        archive::Refresh();
    }
    FillHome();
    ReadBattery(&s_status.battery_percent, &s_status.charging);
    const archive::Snapshot counts = archive::GetSnapshot();
    WarnIfUnread(storage_service::GetSnapshot().mounted, counts.available);
    ESP_LOGI(kTag, "card %s; %d recordings (%d notes, %d to-dos, %d done, %d follow-ups), scanned in %lld ms%s",
             mounted ? "mounted" : "absent", counts.recording_count, counts.notes_recording_count,
             counts.todo_recording_count, counts.completed_todo_count, counts.follow_up_recording_count,
             static_cast<long long>((esp_timer_get_time() - start) / 1000),
             from_copy ? ", from the flash's copy; the card is read behind it" : "");
    SetLive(&s_home, &s_status);
    ListAtBoot();
    // Settings' card, read here too so its first build has the card's space; a card busy now is read at a poll.
    if (!ReadStorage(&s_storage)) {
        s_storage_due = true;
    }
    SetLiveFollowups(&kLiveFollowups);
    SetLiveNotes(&kLiveNotes);
    SetLiveIdeas(&kLiveIdeas);
    SetLiveTodos(&kLiveTodos);
    SetLiveSticky(&kLiveSticky);
    SetLiveWords(&kLiveWords);
    s_deck.SetReader(ReadWholeLive);
    SetLiveSettings(&kLiveSettings);
}

// The lists built at the boot, on the main task before any screen, so Follow-ups, Notes and To-dos open on the card's
// rows. The scan kept its listing as the archive's index, or the flash's copy is it, so this reads no card — but for a
// scan's listing not kept (a transcript that will not read, with no words to take for it), read in holds. It reads
// the boot scan's event and the clock's; a later change, the card's read behind the copy included, or this listing
// failing, is the status task's.
void ListAtBoot()
{
    const int64_t listed = esp_timer_get_time();
    live_rules::CivilDay today;
    const bool dated = Today(&today);
    int fronts[kLists];
    for (int list = 0; list < kLists; ++list) {
        fronts[list] = s_lists[list].front;
    }
    int sources[2] = {-1, -1};
    if (ListCard(fronts, dated ? &today : nullptr, s_transcribing_id, sources)) {
        s_lists_seen = s_list_events;
        live_summary::SetSources(sources[0], sources[1]);  // no screen is built yet, so no lock
    } else {
        MarkListsDue();
    }
    s_lists_day = today;
    s_lists_dated = dated;
    ESP_LOGI(kTag, "lists: Follow-ups %d days, Notes %d days, To-dos %d days, Vibe check's ideas %d, listed in %lld ms",
             ReadFollowups().day_count, ReadNotes().day_count, ReadTodos().day_count,
             RowCount(Front(kIdeasList).View()), static_cast<long long>((esp_timer_get_time() - listed) / 1000));
}

// --- Recording (slice 3) --------------------------------------------------------------------------------------------

namespace session = recording_session_service;

// The archive's id of the last recording saved, for LastSavedRecording. LVGL's task only.
std::string s_saved_id;
RecordTag s_save_tag = RecordTag::kNote;

// A card a recording can be saved to: mounted, and no format holding it, read with no wait.
bool RecordCard()
{
    const storage_service::Snapshot card = storage_service::GetSnapshot();
    return card.mounted && card.mode != storage_service::Mode::kFormatting;
}

session::Context RecordContext(bool transcription_running)
{
    session::Context context;
    context.transcription_in_flight = transcription_running;  // Record refuses a hold over an overlay itself, the lock screen's too — and the session, as the earlier firmware's did
    context.lock_screen_active = lock_screen::Locked();      // `kLockScreenActive`: "Unlock to record", which the earlier firmware never drew (FOLLOUP_UI_PORT §19, slice 8)
    return context;
}

// SubmitTagSelection's index of each kind: Note, Task, Idea, then Discard.
constexpr int kDiscardIndex = 3;
int TagIndex(RecordTag tag)
{
    return tag == RecordTag::kTask ? 1 : tag == RecordTag::kIdea ? 2 : 0;
}

// The hold began, on LVGL's task: the old's press and its long press at once, since Record has the hold only once OK
// has been down kOkHoldUs (FOLLOUP_UI_PORT §14). A refused press is a blocked reason the session names; a recorder
// that cannot start, or a start that fails after the arm, is kFailed, and the arm is undone.
RecordStart StartRecordingLive(bool transcription_running)
{
    // Record asks only while idle, so a clip still awaiting its tag has no sheet: a cap's event that landed after the
    // release gave up on it. It is discarded, or the session would refuse every hold.
    if (session::GetSnapshot().phase == session::Phase::kAwaitingTagSelection) {
        ESP_LOGW(kTag, "record: a clip no sheet asked for is discarded");
        (void)session::SubmitTagSelection(kDiscardIndex);
    }
    const session::Context context = RecordContext(transcription_running);
    if (!session::HandlePowerPressDown(context)) {
        const session::Snapshot snap = session::GetSnapshot();
        ESP_LOGW(kTag, "record: not started: %s", snap.last_status_message.c_str());
        return snap.blocked_reason == session::BlockedReason::kRecorderUnavailable ? RecordStart::kFailed
                                                                                    : RecordStart::kNotNow;
    }
    if (!session::HandlePowerLongPressStart(context)) {
        ESP_LOGW(kTag, "record: armed but not started: %s", session::GetSnapshot().last_status_message.c_str());
        (void)session::HandlePowerPressUp(context);  // an arm still held is cancelled, as the old's release did
        (void)recording_service::Cancel();           // and a start that failed after it lets the microphone go
        return RecordStart::kFailed;
    }
    return RecordStart::kStarted;
}

// How long the release waits for a cap's event already on its way: Disable waits out at most one read, whose timeout is
// the capture's 100 ms, and the check of the clip follows.
constexpr int kCapEventWaitMs = 250;
constexpr int kCapEventPollMs = 5;

// The hold ended, or Record's 10 s timer ended it, on LVGL's task: the clip is finished and checked, and the session
// says what it found. A clip with no samples ends with no event, the session left Saving, which is too short here.
// When the capture's own cap took the clip just before the release, Finish is refused and the cap's event, still on
// the capture task, moves Saving on: the session left Saving with a clip held is waited for, so its sheet opens.
RecordStop StopRecordingLive(int8_t *seconds)
{
    (void)session::HandlePowerPressUp(RecordContext(false));
    session::Snapshot snap = session::GetSnapshot();
    for (int waited = 0; snap.phase == session::Phase::kSaving && recording_service::GetUiState().has_clip &&
                         waited < kCapEventWaitMs;
         waited += kCapEventPollMs) {
        vTaskDelay(pdMS_TO_TICKS(kCapEventPollMs));
        snap = session::GetSnapshot();
    }
    *seconds = static_cast<int8_t>(record_rules::ClipSeconds(static_cast<int32_t>(snap.duration_ms)));
    ESP_LOGI(kTag, "record: %s, %u ms, %u samples%s%s", session::PhaseName(snap.phase),
             static_cast<unsigned>(snap.duration_ms), static_cast<unsigned>(snap.recorded_samples),
             snap.last_error_code.empty() ? "" : ", ", snap.last_error_code.c_str());
    if (snap.phase == session::Phase::kAwaitingTagSelection) {
        return RecordStop::kChoose;
    }
    if (snap.phase == session::Phase::kFailed && snap.last_error_code == "recording_too_quiet") {
        return RecordStop::kNoSpeech;
    }
    return RecordStop::kTooShort;
}

void DiscardRecordingLive()
{
    (void)session::SubmitTagSelection(kDiscardIndex);
}

// On LVGL's task under the lock, once "Saving…" is whole on the glass: the archive writes the clip and follows its
// index, as the old's wrote and rescanned on its own task, and the outcome lands now. The row the save adds is one
// only a listing builds, so the lists are due (Wrote).
void WriteRecording()
{
    s_record_save_due = false;
    const uint32_t events = s_list_events;
    const int64_t start = esp_timer_get_time();
    const bool saved = session::SubmitTagSelection(TagIndex(s_save_tag));
    const long long took_ms = static_cast<long long>((esp_timer_get_time() - start) / 1000);
    if (saved) {
        s_saved_id = session::GetSnapshot().last_saved_recording_id;  // a failed save keeps the last one's
        ESP_LOGI(kTag, "record: saved in %lld ms, id %s", took_ms, s_saved_id.c_str());
        Wrote(events, true);
    } else {
        ESP_LOGW(kTag, "record: not saved, in %lld ms: %s", took_ms, session::GetSnapshot().last_error_code.c_str());
    }
    (void)record::LandSave(saved);
}

void SaveRecordingLive(RecordTag tag)
{
    s_save_tag = tag;
    s_record_save_due = true;  // Format SD refuses until the save has run (StartFormatLive)
    lvgl_display::AfterNextFrame(WriteRecording);
}

const char *SavedRecordingId()
{
    return s_saved_id.empty() ? nullptr : s_saved_id.c_str();
}

constexpr LiveRecord kLiveRecord = {RecordCard,          StartRecordingLive, StopRecordingLive,
                                    DiscardRecordingLive, SaveRecordingLive,  SavedRecordingId};

// --- Transcription (slice 5) ----------------------------------------------------------------------------------------
// Vibe check's and Details' Transcribe, and the save that starts one, through the ported session; the outcome comes
// back on the transcription's task and lands on LVGL's, where the session writes the transcript to the card and the
// model's request lands through its owner's Finish* (FOLLOUP_UI_PORT §19, slice 5).

// Marks `id` in every list the screens read, or clears the mark with "": a bit for each list that changed.
unsigned MarkTranscribing(const char *id)
{
    unsigned changed = 0;
    for (int list = 0; list < kLists; ++list) {
        if (Front(list).SetTranscribing(id)) {
            changed |= 1u << list;
        }
    }
    return changed;
}

void ShowLists(unsigned changed)
{
    for (int list = 0; list < kLists; ++list) {
        if ((changed & (1u << list)) != 0) {
            ShowChanged(list);
        }
    }
}

// Vibe check's two flags apart, as its box says which is missing; Details and Record take both.
void TranscribeLink(bool *wifi, bool *gemini)
{
    const gemini_service::RuntimeSnapshot runtime = gemini_service::GetSnapshot().runtime;
    *wifi = runtime.network_connected;
    *gemini = runtime.ready;
}

// Transcribe, on LVGL's task: the recording is read back from the card and handed over; its rows say
// "Transcribing…" at once, and a listing begun before is listed again, so it cannot swap the mark away.
bool BeginTranscribe(const char *recording_id)
{
    const std::string id(recording_id != nullptr ? recording_id : "");
    if (!session::BeginArchivedTranscription(id)) {
        ESP_LOGW(kTag, "transcribe: not started: %s", session::GetSnapshot().last_error_code.c_str());
        return false;
    }
    s_transcribing_id = id;
    ++s_list_writes;
    ShowLists(MarkTranscribing(id.c_str()));
    return true;
}

// A save landed, on LVGL's task: whether the session started the clip's transcription with it. Its row joins the
// lists at the next listing, which marks it.
bool TranscribedAfterSave()
{
    if (session::GetSnapshot().phase != session::Phase::kTranscribing) {
        return false;
    }
    s_transcribing_id = s_saved_id;
    return true;
}

bool TranscriptionInFlight()
{
    return transcription_service::RequestInFlight();
}

constexpr LiveTranscribe kLiveTranscribe = {TranscribeLink, BeginTranscribe, TranscribedAfterSave,
                                            TranscriptionInFlight};

// The model's request lands on its owner, and the screen that tells it is drawn: Record's after a save (the toast on
// whatever screen is on top), Vibe check's, Notes' or To-dos', or Details' own. Details on top follows either way, and
// so does Vibe check, whose Transcribe waits on any owner's request (FOLLOUP_UI_PORT §10).
void LandOnScreens(bool succeeded, TranscribeFailure failure)
{
    const TranscribeRequest *saved = RecordTranscription();
    if (saved != nullptr && saved->phase == TranscribePhase::kStarted) {
        (void)record::LandTranscription(succeeded, failure);
    } else {
        switch (RunningTranscription()) {
        case TranscribeOwner::kIdeas:
            (void)FinishTranscribe(succeeded, failure);
            break;
        case TranscribeOwner::kNotes:
            (void)FinishNoteTranscription(succeeded, failure);
            (void)notes::ListChanged();
            break;
        case TranscribeOwner::kTodos:
            (void)FinishTodoTranscription(succeeded, failure);
            (void)todos::ListChanged();
            break;
        case TranscribeOwner::kDetails:
            (void)FinishDetailsTranscription(succeeded, failure);
            break;
        case TranscribeOwner::kNone:
            break;
        }
    }
    (void)vibe::DeckChanged();
    if (details::Root() != nullptr && details::Root() == lv_screen_active()) {
        details::Apply(Details(), Status());
    }
}

// The transcription's end, on LVGL's task under the display's lock. An event the session is not waiting on is
// dropped: a refusal's, which the start already answered, or one that lands after another request began.
void LandTranscription(void *raw)
{
    const std::unique_ptr<transcription_service::Event> event(static_cast<transcription_service::Event *>(raw));
    if (session::GetSnapshot().phase != session::Phase::kTranscribing || TranscriptionInFlight()) {
        return;
    }
    const uint32_t events = s_list_events;
    session::HandleTranscriptionEvent(*event);  // writes the transcript beside the recording on the card
    const session::Snapshot snap = session::GetSnapshot();
    const std::string id = s_transcribing_id;
    s_transcribing_id.clear();
    unsigned changed = 0;
    if (snap.transcript_saved) {
        // As the index gives them, so the listing after finds the row the same and draws nothing.
        const std::string snippet = archive::SnippetOf(snap.last_transcript);
        for (int list = 0; list < kLists; ++list) {
            if (Front(list).SetWords(id.c_str(), snippet)) {
                changed |= 1u << list;
            }
        }
    }
    changed |= MarkTranscribing("");
    // A listing begun before is listed again, and the write's own event costs none — but a transcript saved is listed
    // again, from the archive's index, so the summaries' sources count it (FOLLOUP_UI_PORT §19, slice 5 part 3).
    Wrote(events, snap.transcript_saved);
    const TranscribeFailure failure =
        event->snapshot.last_error_code == "RESOURCE_EXHAUSTED" ? TranscribeFailure::kLimit : TranscribeFailure::kGeneric;
    ESP_LOGI(kTag, "transcribe: %s, %u characters, http %d%s%s", snap.transcript_saved ? "saved" : "not saved",
             static_cast<unsigned>(snap.last_transcript.size()), event->snapshot.last_http_status,
             snap.last_error_code.empty() ? "" : ", ", snap.last_error_code.c_str());
    LandOnScreens(snap.transcript_saved, failure);
    ShowLists(changed);
}

// On the transcription's task (or the caller's, for a refusal): only an end is handed to LVGL's next pass. If it cannot
// be handed over, the request stays on the glass until the next boot, and the log says so.
void OnTranscription(const transcription_service::Event &event, void *)
{
    if (event.snapshot.request_in_flight) {
        return;
    }
    auto *copy = new (std::nothrow) transcription_service::Event(event);
    if (copy == nullptr) {
        ESP_LOGE(kTag, "transcribe: the outcome not landed: no memory for it");
        return;
    }
    if (!lvgl_display::Lock()) {
        delete copy;
        ESP_LOGE(kTag, "transcribe: the outcome not landed: LVGL's lock refused");
        return;
    }
    if (lv_async_call(LandTranscription, copy) != LV_RESULT_OK) {
        delete copy;
        ESP_LOGE(kTag, "transcribe: the outcome not landed: LVGL refused the call");
    }
    lvgl_display::Unlock();
}

// The cap's clip lands on the capture task: the session checks it there, and Record reads the outcome at the cap's own
// timer, on LVGL's task.
void OnRecording(const recording_service::Event &event, void *)
{
    session::HandleRecordingEvent(event);
}

// kReady: the capture task and the session, and the model's steps through them. A recorder that will not start leaves
// the session refusing every hold as the recorder unavailable (StartRecordingLive), so Record says it failed.
void StartRecorder()
{
    if (const esp_err_t err = recording_service::Init(); err != ESP_OK) {
        ESP_LOGE(kTag, "the recorder did not start: %s; a hold says the recording failed", esp_err_to_name(err));
    }
    recording_service::SetEventHandler(OnRecording, nullptr);
    (void)session::Init();
    (void)transcription_service::Init();
    transcription_service::SetEventHandler(OnTranscription, nullptr);
    // Installed under the display's lock: LVGL's task reads the tables, and Home is up. No screen draws otherwise for
    // them yet: a hold before them is refused as no card, silently, and the link they add reads Gemini's, not ready
    // until StartGemini, whose bar call draws Details, Vibe check and Summary again.
    if (lvgl_display::Lock()) {
        SetLiveRecord(&kLiveRecord);
        SetLiveTranscribe(&kLiveTranscribe);
        lvgl_display::Unlock();
    }
}

// --- Welcome's first-run flag (FOLLOUP_UI_PORT §19, slice 6 part 1) --------------------------------------------------
// The earlier firmware's flag under its own names, in plain NVS by the person's decision (APP_ARCHITECTURE §8): a u8
// set to 1 once Welcome was finished or skipped at the first run. It lives outside the card, so a format keeps it.
constexpr const char *kOnboardingNvsNamespace = "app_state";
constexpr const char *kOnboardingNvsKey = "onboarded";
// Read at kBoardUp, before Home's first entry asks it; set on LVGL's task, and read by the console's `welcome`.
std::atomic<bool> s_onboarded = false;

// The old's OnboardingViewed: a namespace or key not found, or any failed read, is a first run.
bool OnboardingViewed()
{
    nvs_handle_t handle = 0;
    if (nvs_open(kOnboardingNvsNamespace, NVS_READONLY, &handle) != ESP_OK) {
        return false;
    }
    uint8_t viewed = 0;
    const esp_err_t err = nvs_get_u8(handle, kOnboardingNvsKey, &viewed);
    nvs_close(handle);
    return err == ESP_OK && viewed != 0;
}

bool ReadOnboarded()
{
    return s_onboarded;
}

// The old's MarkOnboardingViewed, on LVGL's task as Welcome leaves: a failed write is logged, and this boot still
// counts Welcome seen, so a write that fails shows it again only at the next boot.
void MarkOnboardingViewed()
{
    s_onboarded = true;
    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open(kOnboardingNvsNamespace, NVS_READWRITE, &handle);
    if (err == ESP_OK) {
        err = nvs_set_u8(handle, kOnboardingNvsKey, 1);
        if (err == ESP_OK) {
            err = nvs_commit(handle);
        }
        nvs_close(handle);
    }
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "Welcome's first-run flag not kept: %s", esp_err_to_name(err));
    }
}

constexpr LiveWelcome kLiveWelcome = {ReadOnboarded, MarkOnboardingViewed};

// kBoardUp, before the shell builds Home: the flag is read, so Home's first entry opens Welcome only at a first run.
void StartWelcome()
{
    s_onboarded = OnboardingViewed();
    ESP_LOGI(kTag, "Welcome's first-run flag: %s", s_onboarded ? "seen" : "not seen, a first run");
    SetLiveWelcome(&kLiveWelcome);
}

// --- Power-off (slice 6) ------------------------------------------------------------------------------------------------
//
// Ok on "Shut down device?" leaves as the earlier firmware's ShutdownTask and RequestShutdown did: the RTC's interrupts
// cleared, so they cannot turn the board on again, then the latch released on battery; on USB, which feeds the rail
// whatever the latch says, soft-off — deep sleep until a key (STICKY_HARDWARE_SPECS §5.3). A card write still running is
// waited out first: the power going mid-write would spoil the card. Every press is dropped from Ok on (power_off holds the
// input); a leaving that falls through gives the keys back and clears the mark (`power_off::Failed`).

constexpr uint32_t kLeavePollMs = 50;
constexpr uint32_t kLeaveWriteWaitMs = 10 * 1000;  // the longest a card write is waited for before the power goes anyway
constexpr uint32_t kSilenceSettleMs = 10;          // many of the buzzer task's 1 ms steps, so its duty 0 is out before sleep
uint32_t s_leave_waited_ms = 0;

bool CardBusy()
{
    return storage_service::IsWriteBusy() || storage_service::GetSnapshot().mode == storage_service::Mode::kFormatting;
}

// On LVGL's task, under the lock: the frame with the power mark is on the glass, and nothing draws again.
void LeaveNow()
{
    if (CardBusy()) {
        ESP_LOGE(kTag, "power-off: a card write still runs after %u ms; leaving anyway",
                 static_cast<unsigned>(kLeaveWriteWaitMs));
    }
    devices::Silence();
    // A change made in the last seconds is in the index alone, which the power takes: its copy is written now, before
    // the chip can lose its rail mid-write. This task's stack is in internal RAM, as a flash write needs.
    if (!archive::FlushCache()) {
        ESP_LOGE(kTag, "power-off: the index's copy was not written; the next boot starts from the one before it");
    }
    if (devices::ClearRtcWake() != ESP_OK) {
        ESP_LOGE(kTag, "power-off: RTC interrupts not cleared; the board may turn on again");
    }
    const bool panel_asleep = lvgl_display::SleepPanel() == ESP_OK;
    if (!panel_asleep) {
        ESP_LOGE(kTag, "power-off: the panel did not sleep; its power stays on");
    }
    devices::Silence();  // a press since ticked; the buzzer task wakes within a step to stop it
    vTaskDelay(pdMS_TO_TICKS(kSilenceSettleMs));
    if (!board::UsbPresent()) {
        (void)board::PowerOff();  // returns only when the rail did not fall
        ESP_LOGW(kTag, "power-off: the rail did not fall; soft-off instead");
        // Only the keys wake soft-off: an RTC alarm armed since the first clear would turn the board on again.
        if (devices::ClearRtcWake() != ESP_OK) {
            ESP_LOGE(kTag, "power-off: RTC interrupts not cleared before deep sleep");
        }
    } else {
        ESP_LOGW(kTag, "power-off: USB feeds the rail; soft-off until a key");
    }
    board::EnterDeepSleep(!panel_asleep);
    ESP_LOGE(kTag, "power-off: still running after deep sleep");
    power_off::Failed();
}

void LeaveWhenWritten(lv_timer_t *timer)
{
    if (CardBusy() && s_leave_waited_ms < kLeaveWriteWaitMs) {
        s_leave_waited_ms += kLeavePollMs;
        return;
    }
    lv_timer_delete(timer);
    LeaveNow();
}

void LeaveBoard()
{
    s_leave_waited_ms = 0;
    if (lv_timer_create(LeaveWhenWritten, kLeavePollMs, nullptr) == nullptr) {
        LeaveNow();  // no memory for the timer: no wait for a write
    }
}

constexpr power_off::Leaving kLeaving = {CardBusy, LeaveBoard};

// `welcome` prints the flag; `welcome unset` erases it, so the next boot is a first run again — for a walk of it.
void ConsoleWelcome(const char *arg)
{
    if (arg != nullptr && std::strcmp(arg, "unset") == 0) {
        nvs_handle_t handle = 0;
        esp_err_t err = nvs_open(kOnboardingNvsNamespace, NVS_READWRITE, &handle);
        if (err == ESP_OK) {
            err = nvs_erase_key(handle, kOnboardingNvsKey);
            if (err == ESP_OK || err == ESP_ERR_NVS_NOT_FOUND) {
                err = nvs_commit(handle);
            }
            nvs_close(handle);
        }
        ESP_LOGI(kTag, "welcome unset: %s; the next boot opens Welcome", esp_err_to_name(err));
        return;
    }
    ESP_LOGI(kTag, "welcome: seen=%d stored=%d", s_onboarded ? 1 : 0, OnboardingViewed() ? 1 : 0);
}

// kBoardUp, after the core's devices::Init and before the card: the RTC sets the clock, so a recording saved from here
// on has its date, and Home's first frame has its date line and the bar its clock (FOLLOUP_UI_PORT §19, slice 2).
void StartClock()
{
    timezone_service::Init();  // logs whether the RTC had a time
    FillClock();
    SetLiveClock(&kLiveClock);
    timezone_service::SetSyncHandler(OnNetworkTime);  // before kReady starts Wi-Fi, whose first join asks the network
    web_portal::SetWriteHandler(OnPageWrite);         // and before it can raise the access point the page is served on
}

// The bar's Wi-Fi glyph from live_wifi, under the display's lock: every bar redrawn, as the clock's tick does.
void ShowWifi(widgets::WifiState state)
{
    s_status.wifi = state;
    if (home::Footer() != nullptr) {
        widgets::SetStatusBars(Status());
        time_page::Apply(Time(), Status());  // Time's Sync follows the joined network, in the frame that draws the glyph (FOLLOUP_UI_PORT §17)
    }
    live_summary::LinkChanged();
}

// kReady, once the screens are up: the station joins the saved network, or waits with none (FOLLOUP_UI_PORT §19,
// slice 4).
void StartWifi()
{
    live_wifi::Start(ShowWifi, PageJoinCue);
}

// The bar's Gemini star from live_gemini, under the display's lock, as the Wi-Fi glyph. The star's rule is Details'
// Transcribe's (LiveGeminiReady), so Details on top is drawn again with it: Transcribe and its reason follow.
void ShowGemini(bool star)
{
    s_status.gemini_ready = star;
    if (home::Footer() != nullptr) {
        widgets::SetStatusBars(Status());
    }
    live_summary::LinkChanged();
    if (details::Root() != nullptr && details::Root() == lv_screen_active()) {
        details::Apply(Details(), Status());
    }
    // Vibe check's Transcribe and the reason under "No transcript" read the same link: drawn now if on top, else when it is back.
    (void)vibe::DeckChanged();
}

// The key's news from live_gemini, under the display's lock on LVGL's task: Settings tells it when it is on top (the person, 2026-12-26).
// Whether its toast sounded is kept for the setup page's key cue (KeyToastSounded): Settings marks the news told as
// it shows the toast, and live_gemini marks a dropped one only after this returns. Returns whether Settings, on top, holds
// it untold — behind a toast standing on it, the lock screen's news, the unlock sound or a press still at work ("Show it
// after", the person, 2026-12-28; FOLLOUP_UI_PORT §19, What holds the key's news): live_gemini then keeps a saved or a
// deleted for Settings to tell once that has gone, and the page's cue sounds now, since no toast did.
bool KeyNewsRaised()
{
    const bool on_top = settings::KeyNewsChanged();
    const KeyNews news = live_gemini::News();
    s_key_toast_sounded = on_top && news.told && news.kind != KeyNewsKind::kRefused;
    return on_top && !news.told;
}

// kReady, after the recorder: the summaries kept on the card, and Summarize through the ported summary_service
// (FOLLOUP_UI_PORT §19, slice 5 part 3).
void StartSummary()
{
    live_summary::Start(MarkListsDue);
}

// kReady, before Wi-Fi starts: the stored key is loaded, and the first join checks it (FOLLOUP_UI_PORT §19, slice 5).
void StartGemini()
{
    live_gemini::Start(ShowGemini, KeyNewsRaised);
}

void StartStatus()
{
    if (s_read_behind_copy) {
        archive::RefreshAsync();  // the card read against the flash's copy StartCard loaded (APP_ARCHITECTURE §12)
    }
    // Its stack in PSRAM: the card, the battery over I2C and the screens under LVGL's lock; the live model's NVS writes
    // run on the main task, LVGL's and the console's, never here (APP_ARCHITECTURE §11).
    if (xTaskCreateWithCaps(StatusTask, "live_status", kStatusStackBytes, nullptr, kStatusPriority, nullptr,
                            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        ESP_LOGE(kTag, "the status task did not start: the battery stays as read at boot");
    }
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

// `clock`: whether the clock is set, where its time came from, whether a time set by hand overrides the network, the
// local date and time it reads, and the zone.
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
    ESP_LOGI(kTag, "clock: set=%d source=%s override=%d date=%s time=%s zone=%s bar=\"%s\"", clock.time_valid ? 1 : 0,
             timezone_service::TimeSourceName(clock.time_source), timezone_service::IsOverridden() ? 1 : 0,
             clock.current_date.c_str(),
             clock.current_time.c_str(), timezone_service::ZoneName(timezone_service::ZoneIndex()), bar);
}

}  // namespace

void Install()
{
    app_hooks::OnBoot(app_hooks::Phase::kBoardUp, StartClock);
    app_hooks::OnBoot(app_hooks::Phase::kBoardUp, StartCard);
    app_hooks::OnBoot(app_hooks::Phase::kBoardUp, StartWelcome);
    app_hooks::OnBoot(app_hooks::Phase::kBoardUp, LoadArchiveMark);
    app_hooks::OnBoot(app_hooks::Phase::kReady, StartStatus);
    app_hooks::OnBoot(app_hooks::Phase::kReady, StartRecorder);
    app_hooks::OnBoot(app_hooks::Phase::kReady, StartSummary);
    app_hooks::OnBoot(app_hooks::Phase::kReady, StartGemini);  // before Wi-Fi, so its first join is heard
    app_hooks::OnBoot(app_hooks::Phase::kReady, StartWifi);
    app_hooks::OnConsoleWord("clock", ConsoleClock);
    app_hooks::OnConsoleWord("welcome", ConsoleWelcome);
    app_hooks::OnConsoleWord("gemini", live_gemini::Console);
    app_hooks::OnConsoleWord("wifi", live_wifi::Console);
    power_off::SetLeaving(&kLeaving);  // a table, read only once Ok is chosen: nothing runs here
}

}  // namespace folloup::live_model
