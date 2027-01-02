// Host test of the live model (components/folloup/live_model.cpp), slice 1, on the computer with no board: the card,
// the archive, the gauge, Home's drawing and the display's lock are stand-ins the test sets, and the live model's own
// code — registered through app_hooks as on the device — maps them onto the HomeData and DeviceStatus that Home() and
// Status() return (FOLLOUP_UI_PORT §19). It checks that the archive's counts reach Home() as badges, the tracker and
// the banners (no card, first capture, an archive not read), that an archive event redraws Home only once Home is built,
// that the bolt shows while USB is plugged in, with a level read, and follows a plug within a poll, that the status
// task polls the card each 2 s and reads the battery once a minute and at once on a USB plug, and that the `clock` console
// word answers. Slice 2: the clock from the RTC as the bar's words and Home's date line, Time's rollers and its Save
// through the clock, and the minute tick that sets every bar once and redraws Home at midnight; slice 4's setup page
// setting the clock or the zone, which the bars follow at once and Time by its page revision. LVGL's headers give the
// status bar's types; nothing of LVGL is linked.
// The lists: Follow-ups, Notes and To-dos read from the card at boot in one listing, their writes on the card and in
// place — or, for a row only a listing builds, listed again — and the status task's listing again after the archive
// changed, each list drawn only when it draws differently with its screen on top, and dropped when a write landed
// meanwhile. The Sticky: Follow-ups' open rows as the card opens, with no listing of the card. Vibe check: the ideas
// as a fourth list of the same listing, the counter, Refresh, Delete and Follow up on the card. Slice 3:
// Record's steps through a stand-in recording session — the hold as the press and long press, the release's outcomes,
// the save once the wait is on the glass, the lists listed again, and the refusals. Slice 5 part 3: the summaries
// through a stand-in summary service and the live summaries' own code — the card's summaries read at kReady, the
// sources a listing counts, Summarize's request and its outcome landed once on LVGL's task, Google's limit and a
// request never started, a recount after none to summarize, a card change and a format. Slice 6 part 1: Welcome's
// first-run flag read from NVS's app_state/onboarded at kBoardUp and kept there when Welcome leaves at the first run.
// host-sources: components/folloup/live_model.cpp components/folloup/model.cpp components/folloup/live_lists.cpp
// host-sources: components/folloup/live_summary.cpp components/folloup/unseen_card.cpp
// host-sources: components/app_hooks/app_hooks.cpp components/recording_service/recording_service.cpp
// Build and run: bash tests/host/run.sh live_model

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "../../components/folloup/details.h"
#include "../../components/folloup/home.h"
#include "../../components/folloup/live_model.h"
#include "../../components/folloup/live_summary.h"
#include "../../components/folloup/model.h"
#include "../../components/folloup/power_off.h"
#include "../../components/folloup/record.h"
#include "app_hooks.h"
#include "board.h"
#include "devices.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/task.h"
#include "lvgl_display.h"
#include "nvs.h"
#include "recording_archive_service.h"
#include "recording_service.h"
#include "recording_session_service.h"
#include "storage_service.h"
#include "timezone_service.h"
#include "gemini_service.h"
#include "language/language.h"
#include "summary_service.h"
#include "transcription_service.h"
#include "web_portal.h"

namespace archive = recording_archive_service;
using folloup::Banner;

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}

// --- What the stand-ins report, and what they were asked ------------------------------------------------------------

// The card.
bool s_mounted = false;
bool s_card_changed = false;  // what the next ReconcileCard returns
int s_storage_inits = 0;

// The archive.
archive::Snapshot s_counts = {};
bool s_check_ok = true;     // the archive's check of the card reads it
bool s_copy_known = false;  // a card whose check fails has its index in the flash all the same
int s_archive_inits = 0;
int s_card_checks = 0;       // CheckCard's calls
bool s_check_asked = false;  // a check asked for that TakeCheckAsked has not yet told
int s_checks_invited = 0;    // InvalidateIndex's calls
uint64_t s_unseen_card = 0;  // UnseenCard's: a card never listed; 0, one the archive knows
archive::EventHandler s_handler = nullptr;
void *s_handler_context = nullptr;
std::vector<archive::RecordingTag> s_saved;
int s_save_fails_at = 0;  // the save (1 on) that fails; 0 never
std::vector<std::string> s_transcribed, s_completed;
// The card's recordings as the archive lists them, and what its writes did to them.
std::vector<archive::RecordingEntry> s_listing;
esp_err_t s_list_status = ESP_OK;
int s_lists = 0;
// A recording's words as the card holds them, when they differ from the listing's (the index's); "" fails the read.
std::map<std::string, std::string> s_card_words;
bool s_words_fail = false;               // every ReadTranscript fails
std::vector<std::string> s_words_reads;  // each ReadTranscript's id, in order
void (*s_while_listing)() = nullptr;  // runs inside a listing: a write landing on another task meanwhile
bool s_write_ok = true;
std::vector<std::string> s_deleted, s_retagged;
std::string s_follow_args;  // the last MarkRecordingFollowUp: "<id> <follow_up>"
// Follow-ups' screen: up while its root is set, on top with no overlay while s_on_top; drawn again only then, as the
// screen's own ListChanged and ShowIfStale do.
lv_obj_t *s_followups_root = nullptr;
bool s_on_top = true;
bool s_stale = false;
int s_draws = 0;
bool s_lock_screen_up = false;  // the lock screen is up, as lock_screen::Locked() tells the session's context
// Notes' and To-dos' screens, the same way. These stand-ins check the live model's wiring only; the screens' own
// ListChanged and ShowIfStale are tested on LVGL in notes_lvgl_test and todos_lvgl_test.
struct ScreenStandIn {
    lv_obj_t *root = nullptr;
    bool on_top = false;
    bool stale = false;
    int draws = 0;

    bool ShowIfStale()
    {
        if (root == nullptr || !stale || !on_top) {
            return false;
        }
        stale = false;
        ++draws;
        return true;
    }
    bool ListChanged()
    {
        if (root == nullptr) {
            return false;
        }
        stale = true;
        return ShowIfStale();
    }
};
ScreenStandIn s_notes_screen, s_todos_screen, s_vibe_screen;

// The gauge.
bool s_gauge = true;
esp_err_t s_battery_err = ESP_OK;
int s_current_ma = 0;
int s_percent = 50;
int s_battery_reads = 0;
bool s_usb = false;  // USB plugged in, by GPIO9's VIN sense
// Power-off: the leaving the live model hands power_off, the leaving's steps in order, and its poll's timer.
const folloup::power_off::Leaving *s_leaving = nullptr;
std::string s_leave_steps;
lv_timer_cb_t s_timer_cb = nullptr;

// NVS, for Welcome's first-run flag: the one key the live model keeps, and whether a call fails.
bool s_onboarded_stored = false;
uint8_t s_onboarded_value = 0;
esp_err_t s_nvs_open_err = ESP_OK;
int s_nvs_commits = 0;
uint64_t s_told_card = 0;  // NVS's app_state/scan_told: the one card told of, 0 for none

// Home and the lock.
lv_obj_t *s_footer = nullptr;
int s_applies = 0;
folloup::HomeData s_applied = {};
int s_locks = 0;
int s_unlocks = 0;

// The clock, and every status bar.
bool s_clock_valid = false;
std::tm s_now = {};
bool s_clock_write_ok = true;
std::tm s_clock_written = {};
int s_clock_writes = 0;
// The zone the service holds, and its NVS write.
int s_zone = 0;
bool s_zone_write_ok = true;
int s_zone_writes = 0;
// The network's time: the handler the live model gives the service, and the syncs it asks for.
timezone_service::SyncHandler s_sync_handler = nullptr;
bool s_sync_ok = true;  // false, RequestSync starts none
int s_sync_requests = 0;
int s_time_applies = 0;  // Time told of a change
int s_language_applies = 0;  // the redraw a change of language asks for
int s_bar_sets = 0;
std::string s_bar_clock;

// Settings' card: its space, a write or a format holding it, Format SD's requests, and Settings told of a change.
bool s_write_busy = false;
bool s_formatting = false;
bool s_stats_ok = true;
uint64_t s_free_bytes = 30494613504ULL;  // 28.4 GB
uint64_t s_total_bytes = 30421ULL << 20;  // the walked card, 30421 MiB: a format's wait about 25 s
int s_used_percent = 12;
int s_stats_reads = 0;
esp_err_t s_format_answer = ESP_OK;  // what the next RequestFormatSdCard returns
int s_format_requests = 0;
storage_service::EventHandler s_storage_handler = nullptr;
int s_archive_resets = 0;
int s_settings_changes = 0;
int s_key_news_calls = 0;
// The sounds the live model asked for beyond a press's tick (lvgl_display::PlayCue).
int s_cue_success = 0;
int s_cue_error = 0;
// The display's next frame and the hold on input: the test draws the frame (DrawFrame), and reads the hold.
void (*s_after_frame)() = nullptr;
bool s_input_held = false;

// The tasks.
void (*s_status_task)(void *) = nullptr;
int s_delays = 0;
int s_delay_limit = 0;
struct StopTask {};

void Fire()
{
    if (s_handler != nullptr) {
        archive::Event event;
        event.snapshot = s_counts;
        s_handler(event, s_handler_context);
    }
}

}  // namespace

namespace storage_service {
esp_err_t Init()
{
    ++s_storage_inits;
    return ESP_OK;
}
Snapshot GetSnapshot()
{
    Snapshot snapshot;
    snapshot.initialized = true;
    snapshot.inserted = s_mounted;
    snapshot.mounted = s_mounted;
    snapshot.mode = s_formatting ? Mode::kFormatting : Mode::kAppMounted;
    return snapshot;
}
bool IsMounted() { return s_mounted; }
bool ReconcileCard() { return s_card_changed; }
void SetEventHandler(EventHandler handler, void *) { s_storage_handler = handler; }
bool IsWriteBusy() { return s_write_busy; }
bool GetStorageStats(StorageStats *stats)
{
    ++s_stats_reads;
    *stats = {};
    if (!s_mounted || !s_stats_ok) {
        return false;
    }
    stats->available = true;
    stats->free_bytes = s_free_bytes;
    stats->total_bytes = s_total_bytes;
    stats->used_percent = s_used_percent;
    return true;
}
// As the service's own: Format SD's start is told on the caller's task; a request that fails to queue is told failed
// there too, and one refused while the card is not idle tells nothing.
void Tell(OperationPhase phase, esp_err_t error)
{
    Event event;
    event.snapshot = GetSnapshot();
    event.snapshot.operation = Operation::kFormatSd;
    event.snapshot.phase = phase;
    event.snapshot.last_error = error;
    s_storage_handler(event, nullptr);
}
esp_err_t RequestFormatSdCard()
{
    ++s_format_requests;
    if (s_format_answer == ESP_ERR_INVALID_STATE) {
        return s_format_answer;
    }
    s_formatting = true;
    Tell(OperationPhase::kStarted, ESP_OK);
    if (s_format_answer != ESP_OK) {
        s_formatting = false;
        Tell(OperationPhase::kFailed, s_format_answer);
    }
    return s_format_answer;
}
}  // namespace storage_service

namespace recording_archive_service {
void Init() { ++s_archive_inits; }
bool s_index_stands = true;  // false: a check of the card is due, as after a write the index could not follow
bool IndexStands() { return s_index_stands; }
void InvalidateIndex()
{
    ++s_checks_invited;
    s_check_asked = true;
}
bool TakeCheckAsked() { return std::exchange(s_check_asked, false); }
bool UnseenCard(uint64_t *card)
{
    *card = s_unseen_card;
    return s_unseen_card != 0;
}
void SetEventHandler(EventHandler handler, void *context)
{
    s_handler = handler;
    s_handler_context = context;
}
Snapshot GetSnapshot() { return s_counts; }
bool s_flush_ok = true;
bool FlushCache()
{
    s_leave_steps += "copy ";
    return s_flush_ok;
}
// Archive and Scan files are settings_lvgl_test's (TestArchiveWait, TestScanStart and the rest): here nothing can be
// moved and neither starts. The count is known once an index of the card stands: its check read, or the flash's copy.
int CountArchivable() { return s_check_ok || s_copy_known ? 0 : -1; }
bool StartArchive(ArchiveHandler, void *) { return false; }
bool StartScan(ScanHandler, void *) { return false; }
bool StopScan() { return false; }
// As the archive's own: a check that takes up an index tells the handler, one that reads neither the card nor a copy
// does not.
bool CheckCard()
{
    ++s_card_checks;
    if (s_check_ok || s_copy_known) {
        Fire();
    }
    return s_check_ok;
}
SaveResult SaveClip(const recording_service::RecordedClip &, const SaveOptions &options)
{
    s_saved.push_back(options.tag);
    SaveResult result;
    result.success = static_cast<int>(s_saved.size()) != s_save_fails_at;
    result.recording_id = "rec_" + std::to_string(s_saved.size());
    if (result.success) {
        Fire();  // the archive tells its handler after each write, from its index
    }
    return result;
}
SaveResult SaveTranscript(const std::string &recording_id, const std::string &)
{
    s_transcribed.push_back(recording_id);
    Fire();
    return {};
}
bool MarkRecordingFollowUp(const std::string &recording_id, bool follow_up)
{
    s_follow_args = recording_id + (follow_up ? " 1" : " 0");
    if (!s_write_ok) {
        return false;
    }
    for (RecordingEntry &entry : s_listing) {
        if (entry.recording_id == recording_id) {
            SetFollowUp(entry.metadata, follow_up);
        }
    }
    Fire();
    return true;
}
std::vector<RecordingEntry> ListRecordings(esp_err_t *status)
{
    ++s_lists;
    if (s_while_listing != nullptr) {
        s_while_listing();
    }
    *status = s_list_status;
    std::vector<RecordingEntry> listed;
    if (s_list_status == ESP_OK) {
        listed = s_listing;
    }
    for (RecordingEntry &entry : listed) {
        entry.snippet = SnippetOf(entry.snippet);  // s_listing's holds the whole words, as the card has them
    }
    return listed;
}
bool ReadTranscript(const std::string &recording_id, std::string *words)
{
    s_words_reads.push_back(recording_id);
    if (s_words_fail) {
        return false;
    }
    if (const auto found = s_card_words.find(recording_id); found != s_card_words.end()) {
        *words = found->second;
        return !found->second.empty();
    }
    for (const RecordingEntry &entry : s_listing) {
        if (entry.recording_id == recording_id && !entry.snippet.empty()) {
            *words = entry.snippet;
            return true;
        }
    }
    return false;
}
bool DeleteRecording(const std::string &recording_id)
{
    s_deleted.push_back(recording_id);
    if (!s_write_ok) {
        return false;
    }
    for (auto it = s_listing.begin(); it != s_listing.end(); ++it) {
        if (it->recording_id == recording_id) {
            s_listing.erase(it);
            break;
        }
    }
    Fire();
    return true;
}
bool MarkRecordingCompleted(const std::string &recording_id, bool completed)
{
    s_completed.push_back(recording_id);
    if (!s_write_ok) {
        return false;
    }
    for (RecordingEntry &entry : s_listing) {
        if (entry.recording_id == recording_id) {
            SetDone(entry.metadata, completed);
        }
    }
    Fire();
    return true;
}
bool UpdateRecordingTag(const std::string &recording_id, RecordingTag tag)
{
    s_retagged.push_back(recording_id);
    if (!s_write_ok) {
        return false;
    }
    for (RecordingEntry &entry : s_listing) {
        if (entry.recording_id == recording_id) {
            entry.metadata.tag = tag;
        }
    }
    Fire();
    return true;
}
const char *TagName(RecordingTag tag)
{
    return tag == RecordingTag::kTask ? "task" : (tag == RecordingTag::kIdea ? "idea" : "note");
}
// As the archive's own: empty, counted with no scan, and the handler told.
void ResetForFormat()
{
    ++s_archive_resets;
    s_counts = {};
    s_counts.initialized = true;
    s_counts.available = true;
    s_listing.clear();
    Fire();
}
}  // namespace recording_archive_service

namespace devices {
Present Found()
{
    Present present;
    present.gauge = s_gauge;
    return present;
}
esp_err_t ReadBattery(Battery *out)
{
    ++s_battery_reads;
    out->current_ma = s_current_ma;
    out->percent = s_percent;
    return s_battery_err;
}
}  // namespace devices

namespace board {
bool UsbPresent()
{
    return s_usb;
}
// The rail never falls here: PowerOff returns, as on a board where it did not.
esp_err_t PowerOff()
{
    s_leave_steps += "power-off ";
    return ESP_OK;
}
esp_err_t EnterDeepSleep(bool keep_panel_powered)
{
    s_leave_steps += keep_panel_powered ? "sleep(panel on) " : "sleep ";
    return ESP_OK;
}
}  // namespace board

namespace devices {
void Silence() { s_leave_steps += "silence "; }
esp_err_t ClearRtcWake()
{
    s_leave_steps += "rtc ";
    return ESP_OK;
}
}  // namespace devices

// power_off.cpp is LVGL's side, not built here: the live model hands it the device's leaving, which the test keeps.
namespace folloup::power_off {
void SetLeaving(const Leaving *leaving) { s_leaving = leaving; }
void Failed() { s_leave_steps += "failed "; }  // the keys back and the mark cleared: power_off_lvgl_test's
}  // namespace folloup::power_off

// The leaving's poll: one timer, which the test fires.
alignas(8) unsigned char s_timer_storage[64];
extern "C" lv_timer_t *lv_timer_create(lv_timer_cb_t cb, uint32_t, void *)
{
    s_timer_cb = cb;
    return reinterpret_cast<lv_timer_t *>(s_timer_storage);
}
extern "C" void lv_timer_delete(lv_timer_t *) { s_timer_cb = nullptr; }

// Only app_state/onboarded is kept; any other namespace or key is not found.
esp_err_t nvs_open(const char *name_space, nvs_open_mode_t, nvs_handle_t *out_handle)
{
    *out_handle = 7;
    if (s_nvs_open_err != ESP_OK) {
        return s_nvs_open_err;
    }
    if (std::string(name_space) != "app_state") {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    return ESP_OK;
}
esp_err_t nvs_get_u8(nvs_handle_t, const char *key, uint8_t *out_value)
{
    if (std::string(key) != "onboarded" || !s_onboarded_stored) {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    *out_value = s_onboarded_value;
    return ESP_OK;
}
esp_err_t nvs_set_u8(nvs_handle_t, const char *key, uint8_t value)
{
    if (std::string(key) == "onboarded") {
        s_onboarded_stored = true;
        s_onboarded_value = value;
    }
    return ESP_OK;
}
// The cards told of (unseen_card.cpp), whose own rules are unseen_card_test's: here one, when s_told_card names it.
esp_err_t nvs_get_blob(nvs_handle_t, const char *key, void *out_value, size_t *length)
{
    if (std::string(key) != "scan_told" || s_told_card == 0 || *length < sizeof s_told_card) {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    std::memset(out_value, 0, *length);
    std::memcpy(out_value, &s_told_card, sizeof s_told_card);
    return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t, const char *, const void *, size_t) { return ESP_OK; }
esp_err_t nvs_erase_key(nvs_handle_t, const char *key)
{
    if (std::string(key) != "onboarded" || !s_onboarded_stored) {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    s_onboarded_stored = false;
    return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t)
{
    ++s_nvs_commits;
    return ESP_OK;
}
void nvs_close(nvs_handle_t) {}

namespace timezone_service {
esp_err_t Init()
{
    return s_clock_valid ? ESP_OK : ESP_ERR_INVALID_STATE;
}
RuntimeSnapshot GetSnapshot()
{
    RuntimeSnapshot snapshot;
    snapshot.time_valid = s_clock_valid;
    return snapshot;
}
bool ReadLocalTime(std::tm *out)
{
    if (s_clock_valid) {
        *out = s_now;
    }
    return s_clock_valid;
}
bool SetManualDateTime(const std::tm &local)
{
    ++s_clock_writes;
    s_clock_written = local;
    if (!s_clock_write_ok) {
        return false;
    }
    s_now = local;
    s_clock_valid = true;
    return true;
}
bool LocalTimeOf(std::time_t when, std::tm *out)
{
    return gmtime_r(&when, out) != nullptr;
}
const char *TimeSourceName(TimeSource) { return "rtc"; }
bool IsOverridden() { return false; }
int ZoneIndex()
{
    return s_zone;
}
const char *ZoneName(int) { return "North_America_Eastern"; }
bool SetZone(int index)
{
    ++s_zone_writes;
    if (!s_zone_write_ok) {
        return false;
    }
    s_zone = index;
    return true;
}
void SetSyncHandler(SyncHandler handler) { s_sync_handler = handler; }
bool RequestSync()
{
    ++s_sync_requests;
    return s_sync_ok;
}
}  // namespace timezone_service

namespace folloup::time_page {
void Apply(const TimeData &, const widgets::DeviceStatus &) { ++s_time_applies; }
}  // namespace folloup::time_page

namespace widgets {
void SetStatusBars(const DeviceStatus &status)
{
    ++s_bar_sets;
    s_bar_clock = status.clock != nullptr ? status.clock : "--:--";
}
}  // namespace widgets

namespace lvgl_display {
bool Lock(uint32_t)
{
    ++s_locks;
    return true;
}
void Unlock() { ++s_unlocks; }
void AfterNextFrame(void (*run)()) { s_after_frame = run; }
void HoldInput(bool held, const HeldControl *) { s_input_held = held; }
bool RefreshBusy() { return false; }  // the scan's wait for the panel is settings_lvgl_test's
esp_err_t SleepPanel()
{
    s_leave_steps += "panel ";
    return ESP_OK;
}
void PlayCue(Cue cue)
{
    s_cue_success += cue == Cue::kSuccess;
    s_cue_error += cue == Cue::kError;
}
}  // namespace lvgl_display

// LVGL's next pass: the call handed to it waits until the test runs it, on LVGL's task under the lock.
lv_async_cb_t s_async = nullptr;
void *s_async_arg = nullptr;
extern "C" lv_result_t lv_async_call(lv_async_cb_t cb, void *arg)
{
    if (s_async != nullptr) {
        return LV_RESULT_INVALID;  // the test runs each before the next
    }
    s_async = cb;
    s_async_arg = arg;
    return LV_RESULT_OK;
}

namespace {
// LVGL's next pass runs what was handed to it.
void Pass()
{
    lv_async_cb_t run = s_async;
    s_async = nullptr;
    if (run != nullptr) {
        lvgl_display::Lock();
        run(s_async_arg);
        lvgl_display::Unlock();
    }
}

// The sync's task ends: it hands the outcome to LVGL, whose next pass lands it.
void SyncEnds(bool succeeded, bool asked)
{
    s_sync_handler(succeeded, asked);
    Check(s_async != nullptr, "the sync's end is handed to LVGL's pass");
    Pass();
}

// The frame LVGL draws next ends, the wait on the glass: what waited for it runs, on LVGL's task under the lock.
void DrawFrame()
{
    void (*run)() = s_after_frame;
    s_after_frame = nullptr;
    if (run != nullptr) {
        lvgl_display::Lock();
        run();
        lvgl_display::Unlock();
    }
}
}  // namespace

// Slice 4's Wi-Fi is its own file, live_wifi.cpp, walked on the board: the stand-in keeps what the live model hands it.
namespace {
void (*s_wifi_bar)(widgets::WifiState) = nullptr;
int s_wifi_starts = 0;
int s_wifi_words = 0;
int s_starts = 0;            // Wi-Fi's and Gemini's starts, in turn
int s_wifi_started_at = -1;  // which start was Wi-Fi's
void (*s_page_join_cue)(bool) = nullptr;   // what hears the page's own join land or fail
std::vector<uint32_t> s_page_joins;        // each page join noted, by its count
bool s_page_join_locked = true;            // and each with the display's lock held
}  // namespace
namespace folloup::live_wifi {
void Start(void (*bar)(widgets::WifiState), void (*page_join)(bool))
{
    s_wifi_bar = bar;
    s_page_join_cue = page_join;
    ++s_wifi_starts;
    s_wifi_started_at = s_starts++;
}
void NotePageJoin(uint32_t generation)
{
    s_page_joins.push_back(generation);
    s_page_join_locked = s_page_join_locked && s_locks > s_unlocks;
}
void Console(const char *) { ++s_wifi_words; }
}  // namespace folloup::live_wifi

// The setup page's server: the live model gives it the handler each write's outcome tells, which the test calls as
// the server's task does.
namespace {
web_portal::WriteHandler s_page_write_handler = nullptr;
}  // namespace
namespace web_portal {
void SetWriteHandler(WriteHandler handler) { s_page_write_handler = handler; }
}  // namespace web_portal

// Slice 5's Gemini is its own file, live_gemini.cpp, with its own test: the stand-in keeps what the live model hands it.
namespace {
void (*s_gemini_bar)(bool) = nullptr;
bool (*s_gemini_news)() = nullptr;
folloup::KeyNews s_key_news = {folloup::KeyNewsKind::kNone, 0, true};  // the news the key's record holds, as live_gemini keeps it
bool s_key_news_due = false;  // a key stored whose news live_gemini's pass has not raised yet
bool s_key_toasts = false;    // Settings is on top and tells the key's news as its toast
bool s_key_held = false;      // Settings is on top and holds the key's news behind a toast standing on it, to tell when it goes
int s_catch_ups = 0;
int s_gemini_starts = 0;
int s_gemini_started_at = -1;
std::string s_gemini_word = "(none)";
}  // namespace
namespace folloup::live_gemini {
void Start(void (*bar)(bool), bool (*news)())
{
    s_gemini_bar = bar;
    s_gemini_news = news;
    ++s_gemini_starts;
    s_gemini_started_at = s_starts++;
}
KeyNews News() { return s_key_news; }
void MarkNewsTold() { s_key_news.told = true; }
// The pass run now: news a test left to raise (s_key_news_due, a saved key) is raised as live_gemini's own pass
// raises it — Settings hears it, and tells it as its toast when `s_key_toasts` — then dropped if neither told nor held.
void CatchUp()
{
    ++s_catch_ups;
    if (!s_key_news_due || s_gemini_news == nullptr) {
        return;
    }
    s_key_news_due = false;
    s_key_news = {KeyNewsKind::kSaved, s_key_news.generation + 1, false};
    if (!s_gemini_news()) {
        s_key_news.told = true;
    }
}
void Console(const char *arg) { s_gemini_word = arg != nullptr ? arg : ""; }
}  // namespace folloup::live_gemini

namespace folloup::home {
lv_obj_t *Footer() { return s_footer; }
void Apply(const HomeData &data, const widgets::DeviceStatus &)
{
    ++s_applies;
    s_applied = data;
}
}  // namespace folloup::home

// The lock screen, as lock_screen.cpp answers the model: whether it is up, and a redraw of its clock
// that draws nothing here.
namespace folloup::lock_screen {
bool Locked() { return s_lock_screen_up; }
void Apply() {}
}  // namespace folloup::lock_screen

// The redraw after a change of language is tested on LVGL in settings_lvgl_test; this counts the calls.
namespace folloup::language_change {
void Apply() { ++s_language_applies; }
}  // namespace folloup::language_change

namespace folloup::followups {
lv_obj_t *Root() { return s_followups_root; }
bool ShowIfStale()
{
    if (s_followups_root == nullptr || !s_stale || !s_on_top) {
        return false;
    }
    s_stale = false;
    ++s_draws;
    return true;
}
bool ListChanged()
{
    if (s_followups_root == nullptr) {
        return false;
    }
    s_stale = true;
    return ShowIfStale();
}
}  // namespace folloup::followups

namespace folloup::notes {
bool ShowIfStale() { return s_notes_screen.ShowIfStale(); }
bool ListChanged() { return s_notes_screen.ListChanged(); }
}  // namespace folloup::notes

namespace folloup::todos {
bool ShowIfStale() { return s_todos_screen.ShowIfStale(); }
bool ListChanged() { return s_todos_screen.ListChanged(); }
}  // namespace folloup::todos

namespace folloup::vibe {
bool ShowIfStale() { return s_vibe_screen.ShowIfStale(); }
bool DeckChanged() { return s_vibe_screen.ListChanged(); }
}  // namespace folloup::vibe

// Settings' own StorageChanged is tested on LVGL in settings_lvgl_test; this counts the live model's calls.
namespace folloup::settings {
bool StorageChanged()
{
    ++s_settings_changes;
    return true;
}
bool KeyNewsChanged()
{
    ++s_key_news_calls;
    if (s_key_toasts) {
        s_key_news.told = true;  // its toast told, as TellKey's MarkKeyTold marks it
    }
    return s_key_toasts || s_key_held;  // on top; covered otherwise
}
}  // namespace folloup::settings

// --- Recording (slice 3): the capture and the session, as the live model reaches them -------------------------------
// Their own code is tested in recording_session_test; these stand-ins answer as the test scripts them and note what
// the live model asked.
namespace {
namespace session = recording_session_service;
int s_recorder_inits = 0;
int s_recorder_cancels = 0;
recording_service::EventHandler s_recording_handler = nullptr;
int s_session_inits = 0;
bool s_press_down_ok = true;
bool s_long_press_ok = true;
session::Snapshot s_session = {};        // what GetSnapshot answers
session::Snapshot s_after_press_up = {};  // what the session holds once the release is handled
session::Context s_session_context = {};  // the last context the model gave
std::vector<std::string> s_session_calls;  // "down", "long", "up", "tag <n>"
bool s_tag_saves = true;
bool s_tag_transcribes = false;  // a save with Gemini ready: the session starts the clip's transcription with it
int s_lands = 0;
bool s_landed = false;
bool s_recorder_has_clip = false;  // the recorder's own word: a clip held, as after the cap
// Slice 5's transcription, as the live model reaches it: Gemini's link, the service's request in flight and its
// handler, the session's archived starts and the events it handled, Details on the glass, Record's landing.
bool s_gemini_ready = false;
bool s_gemini_network = false;
bool s_ts_in_flight = false;
int s_ts_inits = 0;
transcription_service::EventHandler s_ts_handler = nullptr;
bool s_archived_ok = true;
std::vector<std::string> s_archived;  // BeginArchivedTranscription's ids
std::string s_transcribe_pending;     // the recording whose transcript the session writes
bool s_transcript_ok = true;          // the card takes the transcript
int s_ts_events = 0;                  // HandleTranscriptionEvent's calls
lv_obj_t *s_details_root = nullptr;
lv_obj_t *s_active_screen = nullptr;
int s_details_applies = 0;
std::string s_details_drawn_words;
int s_record_transcription_lands = 0;
}  // namespace

namespace recording_service {
UiState GetUiState()
{
    UiState state;
    state.initialized = true;
    state.has_clip = s_recorder_has_clip;
    return state;
}
esp_err_t Init()
{
    ++s_recorder_inits;
    return ESP_OK;
}
void SetEventHandler(EventHandler handler, void *) { s_recording_handler = handler; }
esp_err_t Cancel()
{
    ++s_recorder_cancels;
    return ESP_OK;
}
}  // namespace recording_service

namespace recording_session_service {
esp_err_t Init()
{
    ++s_session_inits;
    return ESP_OK;
}
Snapshot GetSnapshot() { return s_session; }
bool HandlePowerPressDown(const Context &context)
{
    s_session_context = context;
    s_session_calls.push_back("down");
    return s_press_down_ok;
}
bool HandlePowerLongPressStart(const Context &context)
{
    s_session_context = context;
    s_session_calls.push_back("long");
    return s_long_press_ok;
}
bool HandlePowerPressUp(const Context &)
{
    s_session_calls.push_back("up");
    s_session = s_after_press_up;
    return true;
}
bool SubmitTagSelection(int selected_index)
{
    s_session_calls.push_back("tag " + std::to_string(selected_index));
    if (selected_index == 3) {
        return true;
    }
    s_session.last_saved_recording_id = s_tag_saves ? "20261222-101500-ab12" : "";
    if (s_tag_saves && s_tag_transcribes) {
        s_session.phase = Phase::kTranscribing;
        s_ts_in_flight = true;
        s_transcribe_pending = s_session.last_saved_recording_id;
    }
    return s_tag_saves;
}
void HandleRecordingEvent(const recording_service::Event &) {}
const char *PhaseName(Phase) { return "phase"; }
bool BeginArchivedTranscription(const std::string &recording_id)
{
    s_archived.push_back(recording_id);
    if (s_ts_in_flight) {
        return false;  // as the session's own: a transcription already running refuses, and the snapshot is left alone
    }
    if (!s_archived_ok) {  // a start the transcription refuses (Gemini not ready): the session's failure
        s_session.phase = Phase::kFailed;
        s_session.last_error_code = "provider_not_ready";
        return false;
    }
    s_session.phase = Phase::kTranscribing;
    s_ts_in_flight = true;
    s_transcribe_pending = recording_id;
    return true;
}
// As the session's own: an end while Transcribing writes the transcript beside the recording, or keeps it without.
void HandleTranscriptionEvent(const transcription_service::Event &event)
{
    ++s_ts_events;
    if (s_session.phase != Phase::kTranscribing || event.snapshot.request_in_flight) {
        return;
    }
    s_session.phase = Phase::kComplete;
    s_session.request_in_flight = false;
    s_session.last_error_code = event.snapshot.last_error_code;
    s_session.transcript_saved = !event.snapshot.last_transcript.empty() && s_transcript_ok;
    s_session.last_transcript = s_session.transcript_saved ? event.snapshot.last_transcript : "";
    if (s_session.transcript_saved) {
        (void)archive::SaveTranscript(s_transcribe_pending, event.snapshot.last_transcript);
    }
}
}  // namespace recording_session_service

namespace transcription_service {
esp_err_t Init()
{
    ++s_ts_inits;
    return ESP_OK;
}
void SetEventHandler(EventHandler handler, void *) { s_ts_handler = handler; }
Snapshot GetSnapshot()
{
    Snapshot snapshot;
    snapshot.request_in_flight = s_ts_in_flight;
    return snapshot;
}
bool RequestInFlight() { return s_ts_in_flight; }
}  // namespace transcription_service

// Slice 5 part 3's summary service, as the live model and the live summaries reach it: its own code is tested in
// summary_service_test. CountSources here counts the kind's transcribed recordings, with no window.
namespace {
int s_ss_inits = 0;
summary_service::EventHandler s_ss_handler = nullptr;
std::vector<summary_service::SummaryKind> s_ss_requests;
bool s_ss_request_ok = true;
int s_ss_refreshes = 0;
int s_ss_resets = 0;
lv_obj_t *s_summary_root = nullptr;
int s_summary_applies = 0;
}  // namespace
namespace summary_service {
esp_err_t Init()
{
    ++s_ss_inits;
    return ESP_OK;
}
void SetEventHandler(EventHandler handler, void *) { s_ss_handler = handler; }
bool RequestSummary(SummaryKind kind)
{
    s_ss_requests.push_back(kind);
    return s_ss_request_ok;
}
bool RefreshCachedSummaries()
{
    ++s_ss_refreshes;
    return true;
}
void ResetForFormat() { ++s_ss_resets; }
int CountSources(const std::vector<recording_archive_service::RecordingEntry> &entries, SummaryKind kind, int64_t)
{
    int count = 0;
    for (const auto &entry : entries) {
        const bool todo = entry.metadata.tag == recording_archive_service::RecordingTag::kTask;
        count += todo == (kind == SummaryKind::kTodos) && !entry.snippet.empty() ? 1 : 0;
    }
    return count;
}
const char *SummaryKindName(SummaryKind kind) { return kind == SummaryKind::kTodos ? "todos" : "notes"; }
}  // namespace summary_service

// Summary on the glass: up while its root is set, on top while it is the active screen.
namespace folloup::summary {
lv_obj_t *Root() { return s_summary_root; }
void Apply(const SummaryData &, const widgets::DeviceStatus &) { ++s_summary_applies; }
}  // namespace folloup::summary

namespace gemini_service {
Snapshot GetSnapshot()
{
    Snapshot snapshot;
    snapshot.runtime.ready = s_gemini_ready;
    snapshot.runtime.network_connected = s_gemini_network;
    return snapshot;
}
}  // namespace gemini_service

// Details on the glass: up while its root is set, on top while it is the active screen; it keeps what it was drawn with.
namespace folloup::details {
lv_obj_t *Root() { return s_details_root; }
void Apply(const DetailsData &data, const widgets::DeviceStatus &)
{
    ++s_details_applies;
    s_details_drawn_words = data.item.has_transcript ? data.item.words : "";
}
}  // namespace folloup::details
extern "C" lv_obj_t *lv_screen_active(void) { return s_active_screen; }

// Record's landing of a save's transcription, as record.cpp's does it for the model: nothing drawn.
namespace folloup::record {
bool LandTranscription(bool succeeded, TranscribeFailure failure)
{
    ++s_record_transcription_lands;
    return folloup::FinishRecordTranscription(succeeded, failure);
}
}  // namespace folloup::record

// Record's landing of a save, as record.cpp's does it for the model: the save finished, nothing drawn.
namespace folloup::record {
bool LandSave(bool succeeded)
{
    ++s_lands;
    s_landed = succeeded;
    return folloup::FinishRecordSave(succeeded) != folloup::RecordSaved::kNone;
}
}  // namespace folloup::record

namespace {

BaseType_t NoteTask(void (*task)(void *), const char *name, void *)
{
    if (std::string(name) == "live_status") {
        s_status_task = task;
    }
    return pdPASS;
}

// The status task's delay: the test lets it run s_delay_limit polls, then ends its loop by throwing.
// The clock turns to s_turn_to during the task's first wait, once the task has read the minute it starts on.
bool s_turn_pending = false;
std::tm s_turn_to = {};

void CountDelay(TickType_t ticks)
{
    Check(ticks == 2000, "the status task polls each 2 s");
    if (s_turn_pending) {
        s_now = s_turn_to;
        s_turn_pending = false;
    }
    if (++s_delays > s_delay_limit) {
        throw StopTask{};
    }
}

void RunStatusTask(int polls)
{
    s_delays = 0;
    s_delay_limit = polls;
    try {
        s_status_task(nullptr);
    } catch (const StopTask &) {
    }
}

archive::Snapshot Counts(bool available, int recordings, int notes, int todos, int done, int followups)
{
    archive::Snapshot counts;
    counts.initialized = true;
    counts.available = available;
    counts.recording_count = recordings;
    counts.notes_recording_count = notes;
    counts.todo_recording_count = todos;
    counts.completed_todo_count = done;
    counts.incomplete_todo_count = todos - done;
    counts.follow_up_recording_count = followups;
    return counts;
}

void Boot()
{
    app_hooks::RunBoot(app_hooks::Phase::kBoardUp);
}

// With no `SetLive...` table installed, each part reads empty and refuses every write (model.h). Runs first, before
// any boot installs a table; each is cleared all the same, and the boots that follow install them.
void TestNoTables()
{
    folloup::SetLive(nullptr, nullptr);
    folloup::SetLiveFollowups(nullptr);
    folloup::SetLiveNotes(nullptr);
    folloup::SetLiveTodos(nullptr);
    folloup::SetLiveIdeas(nullptr);
    folloup::SetLiveSticky(nullptr);
    folloup::SetLiveWords(nullptr);
    folloup::SetLiveSummary(nullptr);
    folloup::SetLiveRecord(nullptr);
    folloup::SetLiveTranscribe(nullptr);
    folloup::SetLiveSettings(nullptr);
    folloup::SetLiveWifi(nullptr);
    folloup::SetLiveClock(nullptr);
    folloup::SetLiveWelcome(nullptr);
    const folloup::HomeData &home = folloup::Home();
    Check(std::string(home.weekday).empty() && home.followups == -1 && home.notes == -1 && home.todos == -1 &&
              home.banner == Banner::kNone && folloup::Status().clock == nullptr && folloup::Status().battery_percent == -1,
          "no table: Home has no date and no badges, the bar no clock and no level");
    Check(!folloup::Followups().card && folloup::Followups().days == nullptr && folloup::Followups().day_count == 0 &&
              folloup::SetFollowupCompleted("r", true) == folloup::FollowupWrite::kFailed,
          "no table: Follow-ups is the empty list, and a write fails");
    Check(!folloup::Notes().list.card && folloup::Notes().list.day_count == 0 &&
              folloup::DeleteNote("r") == folloup::NoteWrite::kFailed,
          "no table: Notes is the empty list, and a write fails");
    Check(!folloup::Todos().list.card && folloup::Todos().list.day_count == 0 &&
              folloup::SetTodoCompleted("r", true) == folloup::TodoWrite::kFailed,
          "no table: To-dos is the empty list, and a write fails");
    Check(folloup::Sticky().items == nullptr && folloup::Sticky().count == 0 && !folloup::Sticky().no_card,
          "no table: the Sticky is empty");
    Check(folloup::StickyTranscript(0) == nullptr && s_words_reads.empty(),
          "no table: the Sticky has no whole words, and the card is not read");
    Check(!folloup::Ideas().card && folloup::Ideas().count == 0 && !folloup::ShowAnotherIdea() && !folloup::StartTranscribe("r"),
          "no table: Vibe check has no deck, and neither another idea nor a transcription starts");
    Check(!folloup::Summary().card && !folloup::Summary().wifi && !folloup::RequestSummary(folloup::SummaryKind::kNotes),
          "no table: Summary has no card and no link, and a request does not start");
    Check(!folloup::Record().card && folloup::StartRecording() == folloup::RecordStart::kNotNow &&
              folloup::Record().phase == folloup::RecordPhase::kIdle && !folloup::TranscriptionRunning(),
          "no table: Record has no card, a hold is refused, and no transcription runs");
    const folloup::SettingsData &settings = folloup::Settings();
    Check(!settings.wifi && !settings.card && std::string(settings.ap_name).empty() && !folloup::StartFormat(),
          "no table: Settings has no radio, no card and no access point's name, and a format does not start");
    folloup::SetAccessPoint(true);
    Check(!folloup::Settings().access_point, "no table: the access point stays off");
    Check(!folloup::Wifi().wifi && folloup::Wifi().count == 0 && !folloup::StartScan() && !folloup::StartConnect("n", "p"),
          "no table: Wi-Fi is off with nothing listed, and neither a scan nor a join starts");
    Check(!folloup::Time().clock_set && !folloup::Time().connected && !folloup::Welcome().seen,
          "no table: the clock is not set, Time has no network, and Welcome is not seen");
}

void TestHomeFromTheArchive()
{
    // No card: the no-card banner, no badges, and the archive is not scanned.
    s_mounted = false;
    s_counts = Counts(false, 0, 0, 0, 0, 0);
    Boot();
    Check(s_storage_inits == 1 && s_archive_inits == 1 && s_handler != nullptr, "kBoardUp starts the card");
    const folloup::HomeData &home = folloup::Home();
    Check(home.banner == Banner::kNoCard, "no card: the no-card banner");
    Check(home.notes == -1 && home.todos == -1 && home.followups == -1, "no card: no badges");
    Check(s_card_checks == 0, "no card: no check");

    // A card with recordings: the badges and the tracker.
    s_mounted = true;
    s_counts = Counts(true, 7, 3, 4, 1, 2);
    Boot();
    Check(s_card_checks == 1, "a card at boot is checked once");
    Check(home.banner == Banner::kNone, "recordings: no banner");
    Check(home.notes == 3 && home.todos == 4 && home.followups == 2, "the archive's counts are Home's badges");
    Check(home.todos_done == 1 && home.todos_total == 4, "the tracker counts the to-dos done");

    // The boot's check fails on a card the flash has an index of: Home and the lists are that copy's.
    s_check_ok = false;
    s_copy_known = true;
    s_counts = Counts(true, 9, 5, 4, 2, 3);
    Boot();
    Check(home.notes == 5 && home.todos == 4 && home.followups == 3 && home.todos_done == 2,
          "a boot whose check fails has the flash's copy: its badges and tracker");
    s_check_ok = true;
    s_copy_known = false;

    // An empty card: the first capture.
    s_counts = Counts(true, 0, 0, 0, 0, 0);
    Boot();
    Check(home.banner == Banner::kFirstCapture, "an empty card: the first-capture banner");
    Check(home.notes == -1 && home.todos == -1 && home.followups == -1, "an empty card: no badges");

    // A card whose archive was not read: neither banner, no counts.
    s_check_ok = false;
    s_counts = Counts(false, 0, 0, 0, 0, 0);
    Boot();
    Check(home.banner == Banner::kNone, "an archive not read: no banner");
    Check(home.notes == -1 && home.todos_total == 0, "an archive not read: no counts");
    s_check_ok = true;
}

void TestCharging()
{
    const widgets::DeviceStatus &status = folloup::Status();
    s_gauge = true;
    s_battery_err = ESP_OK;
    s_percent = 64;
    s_usb = true;
    s_current_ma = -120;
    Boot();
    Check(status.battery_percent == 64 && status.charging, "USB plugged in: the bolt, whatever the gauge's current");
    s_usb = false;
    s_current_ma = 500;
    Boot();
    Check(!status.charging, "no USB: no bolt, whatever the gauge's current");
    s_usb = true;
    s_percent = 130;
    Boot();
    Check(status.battery_percent == 100 && status.charging, "a level over 100 is held to 100");
    s_percent = -4;
    Boot();
    Check(status.battery_percent == 0, "a level under 0 is held to 0");
    s_battery_err = ESP_FAIL;
    Boot();
    Check(status.battery_percent == -1 && !status.charging, "a failed read: no level, and no bolt on USB");
    s_battery_err = ESP_OK;
    s_gauge = false;
    Boot();
    Check(status.battery_percent == -1 && !status.charging, "no gauge: no level, and no bolt on USB");
    s_gauge = true;
    s_usb = false;
    s_percent = 64;
    s_current_ma = 0;
    Boot();
}

// Welcome's first-run flag (slice 6 part 1): read from app_state/onboarded at kBoardUp, set there when Welcome is
// finished at the first run, untouched from Setup guide.
void TestWelcomeFlag()
{
    s_onboarded_stored = false;
    Boot();
    Check(!folloup::Welcome().seen, "no flag stored: a first run, Welcome not seen");
    folloup::OpenWelcome(true);
    folloup::MarkWelcomeSeen();
    Check(!s_onboarded_stored && !folloup::Welcome().seen, "leaving from Setup guide: the flag is untouched");
    folloup::OpenWelcome(false);
    const int commits = s_nvs_commits;
    folloup::MarkWelcomeSeen();
    Check(s_onboarded_stored && s_onboarded_value == 1 && s_nvs_commits == commits + 1,
          "leaving at the first run: app_state/onboarded is set to 1 and committed");
    Check(folloup::Welcome().seen, "and this boot counts Welcome seen");
    Boot();
    Check(folloup::Welcome().seen, "a boot with the flag stored: Welcome seen");
    s_onboarded_value = 0;
    Boot();
    Check(!folloup::Welcome().seen, "a stored 0: a first run");

    // A failed read is a first run; a failed write still counts this boot seen.
    s_onboarded_stored = true;
    s_nvs_open_err = ESP_FAIL;
    Boot();
    Check(!folloup::Welcome().seen, "NVS will not open: a first run");
    folloup::OpenWelcome(false);
    folloup::MarkWelcomeSeen();
    Check(folloup::Welcome().seen, "a write that fails: this boot still counts Welcome seen");
    s_nvs_open_err = ESP_OK;
    s_onboarded_value = 1;
    Boot();
}

// `welcome` reads and changes nothing; `welcome unset` erases the key and commits, and again with none stored.
void TestWelcomeWords()
{
    s_onboarded_stored = true;
    s_onboarded_value = 1;
    Boot();
    const int commits = s_nvs_commits;
    Check(app_hooks::RunConsoleWord("welcome") && s_onboarded_stored && s_nvs_commits == commits,
          "`welcome` is a word, and changes nothing");
    Check(app_hooks::RunConsoleWord("welcome unset") && !s_onboarded_stored && s_nvs_commits == commits + 1,
          "`welcome unset` erases app_state/onboarded and commits");
    Check(folloup::Welcome().seen, "and this boot keeps Welcome seen until the next");
    Check(app_hooks::RunConsoleWord("welcome unset") && s_nvs_commits == commits + 2,
          "`welcome unset` with nothing stored still commits");
    Boot();
    Check(!folloup::Welcome().seen, "the next boot is a first run");
    s_onboarded_stored = true;
    s_onboarded_value = 1;
    Boot();
}

void TestArchiveEvents()
{
    // Before Home is built, an event fills the data and draws nothing.
    s_footer = nullptr;
    s_counts = Counts(true, 5, 5, 0, 0, 0);
    const int applies = s_applies;
    Fire();
    Check(folloup::Home().notes == 5 && s_applies == applies, "before Home is built: the data, no drawing");

    // Once Home is built, an event redraws it with the new counts, under the display's lock.
    static lv_obj_t *const kBuilt = reinterpret_cast<lv_obj_t *>(&s_footer);
    s_footer = kBuilt;
    s_counts = Counts(true, 6, 4, 2, 1, 3);
    Fire();
    Check(s_applies == applies + 1, "an archive event redraws Home once");
    Check(s_applied.notes == 4 && s_applied.todos == 2 && s_applied.followups == 3 && s_applied.todos_done == 1,
          "Home is drawn with the event's counts");
    Check(s_locks == s_unlocks, "every lock is released");
}

// Slice 4: kReady starts Wi-Fi once, and the glyph it hands back is the bar's, drawn on every bar.
void CheckWifiStarted()
{
    Check(s_wifi_starts == 1 && s_wifi_bar != nullptr, "kReady starts Wi-Fi once, with the bar's hook");
    if (s_wifi_bar != nullptr) {
        const int wifi_bars = s_bar_sets;
        s_wifi_bar(widgets::WifiState::kConnected);
        Check(folloup::Status().wifi == widgets::WifiState::kConnected && s_bar_sets == wifi_bars + 1,
              "Wi-Fi's glyph is the bar's, and every bar is drawn");
        s_wifi_bar(widgets::WifiState::kNotConnected);
        Check(folloup::Status().wifi == widgets::WifiState::kNotConnected, "and follows each change");
    }
    Check(app_hooks::RunConsoleWord("wifi") && s_wifi_words == 1, "`wifi` is a word, answered by live_wifi");
}

// Slice 5: kReady starts Gemini once, before Wi-Fi so its first join is heard, and the star it hands back is the bar's.
void CheckGeminiStarted()
{
    Check(s_gemini_starts == 1 && s_gemini_bar != nullptr, "kReady starts Gemini once, with the bar's hook");
    Check(s_gemini_started_at >= 0 && s_gemini_started_at < s_wifi_started_at, "Gemini starts before Wi-Fi");
    if (s_gemini_bar != nullptr) {
        const int bars = s_bar_sets;
        s_gemini_bar(true);
        Check(folloup::Status().gemini_ready && s_bar_sets == bars + 1, "the star is the bar's, and every bar is drawn");
        s_gemini_bar(false);
        Check(!folloup::Status().gemini_ready, "and follows each change");
    }
    // The key's news: the hook live_gemini raises it by is Settings', and Settings() reads and marks the record live_gemini keeps.
    Check(s_gemini_news != nullptr, "kReady hands Gemini the hook that raises the key's news");
    if (s_gemini_news != nullptr) {
        const int calls = s_key_news_calls;
        s_gemini_news();
        Check(s_key_news_calls == calls + 1, "the key's news is raised on Settings");
    }
    s_key_news = {folloup::KeyNewsKind::kRefused, 7, false};
    Check(folloup::Settings().key.kind == folloup::KeyNewsKind::kRefused && folloup::Settings().key.generation == 7 && !folloup::Settings().key.told, "Settings() carries the key's news");
    folloup::MarkKeyTold();
    Check(s_key_news.told && folloup::Settings().key.told, "MarkKeyTold marks it told in live_gemini's record");
    s_key_news = {folloup::KeyNewsKind::kNone, 0, true};
    Check(app_hooks::RunConsoleWord("gemini") && s_gemini_word.empty(), "`gemini` is a word, answered by live_gemini");
    Check(app_hooks::RunConsoleWord("gemini check") && s_gemini_word == "check", "with what follows it handed on");
}

// A card taken out shows the no-card banner; put back, it is checked once and drawn once, with its counts.
void TestStatusCardOutAndBack()
{
    // A card taken out: the poll draws Home with the no-card banner itself.
    s_mounted = false;
    s_card_changed = true;
    int applies = s_applies;
    RunStatusTask(1);
    Check(s_applied.banner == Banner::kNoCard && s_applies == applies + 1, "a card taken out: Home shows no card");

    s_mounted = true;
    s_counts = Counts(true, 2, 2, 0, 0, 0);
    const int card_checks = s_card_checks;
    const int settings_changes = s_settings_changes;
    applies = s_applies;
    RunStatusTask(1);
    Check(s_card_checks == card_checks + 1 && s_applies == applies + 1 && s_applied.notes == 2 &&
              s_applied.banner == Banner::kNone,
          "a card put back: checked once, and Home drawn once with its counts and no banner");
    Check(s_settings_changes > settings_changes, "and Settings shows its space, so Archive and Format SD see the card");
}

// Swapped for a card whose check fails: the archive keeps the last card's counts, and Home shows none of them, unless
// the flash has an index of the card now in, whose counts they then are.
void TestStatusCheckFails()
{
    s_check_ok = false;
    const int applies = s_applies;
    RunStatusTask(1);
    Check(s_applies == applies + 1 && s_applied.notes == -1 && s_applied.todos_total == 0,
          "a card swapped for one whose check fails: no counts, not the last card's");
    Check(s_applied.banner == Banner::kNone, "a card swapped for one whose check fails: no banner");
    s_copy_known = true;
    RunStatusTask(1);
    Check(s_applied.notes == 2, "one whose check fails with an index of it in the flash: that index's counts");
    s_copy_known = false;
    s_check_ok = true;
    RunStatusTask(1);
    Check(s_applied.notes == 2, "its check reads on the next change: the counts are back");
}

// A check of the card asked for — after a wake, or when what Archive could move is not known — is run by one listing
// at the next poll, and not again.
void TestStatusCheckAsked()
{
    s_card_changed = false;
    RunStatusTask(1);
    int lists = s_lists;
    archive::InvalidateIndex();
    RunStatusTask(2);
    Check(s_lists == lists + 1, "a check asked for lists the card once");

    lists = s_lists;
    const int asked = s_checks_invited;
    int count = 0;
    Check(folloup::CheckArchive(&count) == folloup::ArchiveRefusal::kNothing && s_checks_invited == asked,
          "Archive pressed with the card known asks for no check");
    s_check_ok = false;
    Check(folloup::CheckArchive(&count) == folloup::ArchiveRefusal::kUnchecked && s_checks_invited == asked + 1,
          "Archive pressed with nothing known of the card asks for one");
    s_check_ok = true;
    RunStatusTask(1);
    Check(s_lists == lists + 1, "and the next poll runs it");
    s_card_changed = true;
}

// The battery is read once a minute: not on the 29th poll, on the 30th; a changed one sets every bar.
void TestStatusBattery()
{
    s_card_changed = false;
    s_percent = 63;
    int reads = s_battery_reads;
    RunStatusTask(29);
    Check(s_battery_reads == reads && folloup::Status().battery_percent == 64, "the battery is not read before a minute");
    const int applies = s_applies;
    int bars = s_bar_sets;
    RunStatusTask(30);
    Check(s_battery_reads == reads + 1 && folloup::Status().battery_percent == 63, "a minute on: the battery is read");
    Check(s_bar_sets == bars + 1 && s_applies == applies, "a changed battery sets every bar, and Home's date stays");
    bars = s_bar_sets;
    reads = s_battery_reads;
    RunStatusTask(30);
    Check(s_battery_reads == reads + 1 && s_bar_sets == bars, "an unchanged battery draws nothing");
    Check(s_locks == s_unlocks, "every lock is released");
    s_percent = 64;
}

// The status task from kReady: the card's comings and goings, the checks asked for, and the battery.
void TestStatusTask()
{
    Boot();
    const int card_checks = s_card_checks;
    app_hooks::RunBoot(app_hooks::Phase::kReady);
    Check(s_card_checks == card_checks, "kReady reads no card: the boot's check was the one");
    Check(s_status_task != nullptr, "kReady starts the status task");
    if (s_status_task == nullptr) {
        return;
    }
    CheckWifiStarted();
    CheckGeminiStarted();

    TestStatusCardOutAndBack();
    TestStatusCheckFails();
    TestStatusCheckAsked();
    TestStatusBattery();
}

// USB plugged in or out shows within one poll, with the battery read with it; one bar set each way. After
// TestStatusTask, whose status task and level it keeps.
void TestUsbBolt()
{
    s_percent = 63;
    const int bars = s_bar_sets;
    s_usb = true;
    RunStatusTask(1);
    Check(folloup::Status().charging && s_bar_sets == bars + 1, "USB plugged in: the bolt at the next poll");
    RunStatusTask(1);
    Check(s_bar_sets == bars + 1, "still plugged in: nothing drawn again");
    s_usb = false;
    RunStatusTask(1);
    Check(!folloup::Status().charging && s_bar_sets == bars + 2, "USB out: the bolt goes at the next poll");
    Check(s_locks == s_unlocks, "every lock is released");
    s_percent = 64;
}

std::tm At(int year, int month, int day, int wday, int hour, int minute)
{
    std::tm t = {};
    t.tm_year = year - 1900;
    t.tm_mon = month - 1;
    t.tm_mday = day;
    t.tm_wday = wday;
    t.tm_yday = day;  // a key for the minute, not a true day of the year
    t.tm_hour = hour;
    t.tm_min = minute;
    return t;
}

std::string Words(const char *text)
{
    return text != nullptr ? text : "(none)";
}

void TestClockAtBoot()
{
    // Never set: the bar's "--:--" and Home's date line not set.
    s_clock_valid = false;
    Boot();
    Check(folloup::Status().clock == nullptr, "a clock never set: the bar says --:--");
    Check(!folloup::Home().date_set, "a clock never set: Home's date line says so");
    Check(!folloup::Time().clock_set && !folloup::Time().connected, "a clock never set: Time knows, and has no Wi-Fi");

    // Set from the RTC: the bar's words, the 12-hour way, and Home's date line in the old's form.
    s_clock_valid = true;
    s_now = At(2026, 11, 29, 0, 10, 42);
    Boot();
    Check(Words(folloup::Status().clock) == "10:42 AM", "the bar says 10:42 AM");
    const folloup::HomeData &home = folloup::Home();
    Check(home.date_set && Words(home.weekday) == "Sunday" && Words(home.date) == "Nov 29, 2026",
          "Home's date line: Sunday, Nov 29, 2026");
    const folloup::TimeData &time = folloup::Time();
    Check(time.clock_set && time.clock.year == 2026 && time.clock.month == 11 && time.clock.day == 29 &&
              time.clock.hour == 10 && time.clock.minute == 42 && !time.clock.pm,
          "Time's rollers stand on the clock");

    // Midnight, noon and the last minute of the day, the 12-hour way.
    s_now = At(2026, 3, 5, 4, 0, 5);
    Boot();
    Check(Words(folloup::Status().clock) == "12:05 AM" && Words(folloup::Home().date) == "Mar 5, 2026",
          "just past midnight: 12:05 AM, no leading zero on the day");
    s_now = At(2026, 3, 5, 4, 12, 0);
    Boot();
    Check(Words(folloup::Status().clock) == "12:00 PM" && folloup::Time().clock.pm, "noon: 12:00 PM");
    s_now = At(2026, 3, 5, 4, 23, 59);
    Boot();
    Check(Words(folloup::Status().clock) == "11:59 PM" && folloup::Time().clock.hour == 11, "11:59 PM");
}

void TestTimeSave()
{
    static lv_obj_t *const kBuilt = reinterpret_cast<lv_obj_t *>(&s_footer);
    s_footer = kBuilt;
    s_clock_valid = true;
    s_now = At(2026, 11, 29, 0, 10, 42);
    Boot();

    // Save with no Wi-Fi: the rollers' time, 4:05 PM on Feb 3, 2027, becomes the clock, and every bar follows it.
    const int bars = s_bar_sets;
    const int writes = s_clock_writes;
    s_clock_write_ok = true;
    s_zone = 0;
    s_zone_write_ok = true;
    Check(folloup::Time().zone == 0, "Time's zone is the service's");
    const int8_t zone = 3;
    Check(folloup::SaveTime(zone, {.year = 2027, .month = 2, .day = 3, .hour = 4, .minute = 5, .pm = true}, true),
          "Save is taken");
    Check(s_clock_writes == writes + 1 && s_clock_written.tm_year == 127 && s_clock_written.tm_mon == 1 &&
              s_clock_written.tm_mday == 3 && s_clock_written.tm_hour == 16 && s_clock_written.tm_min == 5,
          "the clock is written 2027-02-03 16:05");
    Check(folloup::Time().save.phase == folloup::TimePhase::kSucceeded && folloup::Time().zone == zone &&
              s_zone == zone,
          "the save lands as done, the zone kept by the service");
    Check(s_bar_sets == bars + 1 && s_bar_clock == "4:05 PM", "every bar says 4:05 PM at once");

    // A Save of the zone alone: the zone is kept and the clock is not written, so it runs on (the person,
    // 2026-12-21: "Write only if edited").
    int clock_writes = s_clock_writes;
    Check(folloup::SaveTime(4, {.year = 2027, .month = 2, .day = 3, .hour = 4, .minute = 5, .pm = true}, false) &&
              folloup::Time().save.phase == folloup::TimePhase::kSucceeded,
          "a zone-only Save lands as done");
    Check(s_clock_writes == clock_writes && s_zone == 4 && folloup::Time().zone == 4,
          "a zone-only Save keeps the zone and writes no clock");

    Check(s_locks == s_unlocks, "every lock is released");
}

// The zone is kept first, then the clock: a refused zone keeps nothing, so the screen's retry is safe, and a refused
// clock keeps the zone, so the retry writes the same rollers again.
void TestTimeSaveRefused()
{
    static lv_obj_t *const kBuilt = reinterpret_cast<lv_obj_t *>(&s_footer);
    s_footer = kBuilt;
    s_clock_valid = true;
    s_now = At(2026, 11, 29, 0, 10, 42);
    Boot();
    s_zone = 4;
    s_zone_write_ok = true;
    s_clock_write_ok = true;
    constexpr folloup::TimeClock kRollers = {.year = 2027, .month = 2, .day = 3, .hour = 4, .minute = 6, .pm = true};

    // A zone NVS refuses, with a roller edited: failed, and neither the zone nor the clock written.
    s_zone_write_ok = false;
    int clock_writes = s_clock_writes;
    folloup::SaveTime(5, kRollers, true);
    Check(folloup::Time().save.phase == folloup::TimePhase::kFailed && folloup::Time().zone == 4 &&
              s_clock_writes == clock_writes,
          "a refused zone: failed, the zone as it was, no clock written");
    s_zone_write_ok = true;

    // A write the RTC refuses: failed, with the zone already kept.
    s_clock_write_ok = false;
    folloup::SaveTime(5, kRollers, true);
    Check(folloup::Time().save.phase == folloup::TimePhase::kFailed && folloup::Time().zone == 5 &&
              s_clock_writes == clock_writes + 1,
          "a refused clock: failed, the zone kept before it");
    s_clock_write_ok = true;

    // The retry: the zone is already kept, so only the clock is written.
    const int zone_writes = s_zone_writes;
    folloup::SaveTime(5, kRollers, true);
    Check(folloup::Time().save.phase == folloup::TimePhase::kSucceeded && s_clock_writes == clock_writes + 2 &&
              s_zone_writes == zone_writes + 1 && s_zone == 5,
          "the retry writes the clock, the zone unchanged");
    Check(s_locks == s_unlocks, "every lock is released");
}

// The rollers beside the network's time: Sync never writes them, and Save writes them on Wi-Fi too.
constexpr folloup::TimeClock kSyncRollers = {.year = 2027, .month = 2, .day = 3, .hour = 4, .minute = 6, .pm = true};

// Booted with the live clock set and the live Wi-Fi joined.
void JoinForSync()
{
    static lv_obj_t *const kBuilt = reinterpret_cast<lv_obj_t *>(&s_footer);
    s_footer = kBuilt;
    s_clock_valid = true;
    s_now = At(2026, 11, 29, 0, 10, 42);
    Boot();
    Check(s_sync_handler != nullptr, "the live clock hears the network's time");
    static folloup::WifiData joined = {};
    joined.wifi = true;
    joined.in_use = 0;
    static const folloup::LiveWifi kJoined = {.read = [] () -> const folloup::WifiData & { return joined; }};
    folloup::SetLiveWifi(&kJoined);
    Check(folloup::Time().connected, "Wi-Fi joined: Time knows");
}

// With Wi-Fi joined, Save keeps the zone and the rollers' time and asks nothing; Sync keeps the zone and asks the
// network, writing no rollers; a sync that cannot start fails (the person, 2026-12-25).
void TestTimeSyncAsked()
{
    JoinForSync();
    constexpr folloup::TimeClock kRollers = kSyncRollers;

    // Save on Wi-Fi: the zone and the rollers' time, landed at once, and the network not asked.
    s_zone_write_ok = true;
    s_clock_write_ok = true;
    int requests = s_sync_requests;
    int clock_writes = s_clock_writes;
    const uint32_t syncs = folloup::Time().sync.generation;
    Check(folloup::SaveTime(1, kRollers, true) && folloup::Time().save.phase == folloup::TimePhase::kSucceeded &&
              s_zone == 1 && s_clock_writes == clock_writes + 1 && s_sync_requests == requests &&
              folloup::Time().sync.generation == syncs,
          "Save with Wi-Fi: the zone and the rollers' time kept, no sync asked");

    // A sync that cannot start: the sync's failure, the rollers not written.
    s_sync_ok = false;
    clock_writes = s_clock_writes;
    Check(folloup::SyncTime(2), "Sync with Wi-Fi is taken");
    Check(folloup::Time().sync.phase == folloup::TimePhase::kFailed && s_clock_writes == clock_writes && s_zone == 2,
          "no sync started: failed, the zone kept, no rollers written");
    s_sync_ok = true;

    // Asked: the zone kept, the network asked, the rollers skipped, and Save and Sync wait.
    requests = s_sync_requests;
    Check(folloup::SyncTime(3) && s_sync_requests == requests + 1 && s_zone == 3 && s_clock_writes == clock_writes &&
              folloup::Time().sync.phase == folloup::TimePhase::kStarted,
          "Sync with Wi-Fi: the zone kept, the network asked, no rollers written, the sync running");
    Check(!folloup::SyncTime(3) && s_sync_requests == requests + 1, "a second Sync waits for it");
    Check(!folloup::SaveTime(4, kRollers, true) && s_zone == 3 && s_clock_writes == clock_writes,
          "Save waits for it too");
}

// The sync's end lands on LVGL's pass: as Sync's outcome when it asked, and a sync that succeeded moves every bar and
// Time's rollers to the clock. Runs after TestTimeSyncAsked, with Sync's sync running.
void TestTimeSyncLands()
{
    // A join's sync that ended before Save started its own, unasked and failed: nothing changes for Save.
    const uint32_t revision = folloup::Time().clock_revision;
    SyncEnds(false, false);
    Check(folloup::Time().sync.phase == folloup::TimePhase::kStarted && folloup::Time().clock_revision == revision,
          "an earlier join's failed sync: Sync still waits, the rollers stay");

    // Sync's sync answers: nothing drawn on the sync's task; on LVGL's pass, done, the bars and the rollers follow.
    s_now = At(2026, 12, 1, 0, 15, 7);
    const int bars = s_bar_sets;
    const int applies = s_time_applies;
    s_sync_handler(true, true);
    Check(s_bar_sets == bars && s_time_applies == applies && folloup::Time().sync.phase == folloup::TimePhase::kStarted,
          "on the sync's own task: nothing drawn, nothing landed");
    Pass();
    Check(folloup::Time().sync.phase == folloup::TimePhase::kSucceeded && folloup::Time().clock_revision != revision,
          "Sync's sync answered: done, and the rollers follow");
    Check(s_bar_sets == bars + 1 && s_bar_clock == "3:07 PM" && s_time_applies == applies + 1,
          "every bar says 3:07 PM, and Time is told");

    // A join's sync that answers with no Sync: the bars follow, no outcome.
    const folloup::TimeRequest sync = folloup::Time().sync;
    s_now = At(2026, 12, 1, 0, 15, 9);
    SyncEnds(true, false);
    Check(folloup::Time().sync.generation == sync.generation && s_bar_clock == "3:09 PM",
          "a join's sync: the bars follow, Sync's news unchanged");

    // Sync with no answer: failed, the clock as it was.
    folloup::SyncTime(3);
    const uint32_t before = folloup::Time().clock_revision;
    SyncEnds(false, true);
    Check(folloup::Time().sync.phase == folloup::TimePhase::kFailed && folloup::Time().clock_revision == before,
          "no answer: failed, the rollers stay");
    folloup::SetLiveWifi(nullptr);
    Check(!folloup::Time().connected, "no live Wi-Fi: Time has none");

    // Sync with no Wi-Fi: offline at once, the zone not kept and the network not asked.
    const int requests = s_sync_requests;
    const uint32_t generation = folloup::Time().sync.generation;
    Check(folloup::SyncTime(5) && folloup::Time().sync.phase == folloup::TimePhase::kOffline &&
              folloup::Time().sync.generation == generation + 1 && !folloup::Time().sync.told && s_zone == 3 &&
              s_sync_requests == requests,
          "Sync with no Wi-Fi: offline, nothing kept, nothing asked");
    Check(folloup::SyncTime(5) && folloup::Time().sync.generation == generation + 2,
          "offline lands at once: the next Sync is taken, a new outcome");
    Check(s_locks == s_unlocks, "every lock is released");
}

void TestMinuteTick()
{
    static lv_obj_t *const kBuilt = reinterpret_cast<lv_obj_t *>(&s_footer);
    s_footer = kBuilt;
    s_card_changed = false;
    s_clock_valid = true;
    s_now = At(2026, 11, 29, 0, 23, 58);
    Boot();

    // The same minute: nothing read, nothing drawn, however many polls (fewer than a minute's).
    int bars = s_bar_sets;
    int reads = s_battery_reads;
    RunStatusTask(29);
    Check(s_bar_sets == bars && s_battery_reads == reads, "the same minute: nothing read or drawn");

    // The minute turns: the battery is read with it, and every bar set once.
    s_turn_to = At(2026, 11, 29, 0, 23, 59);
    s_turn_pending = true;
    int applies = s_applies;
    RunStatusTask(3);
    Check(s_bar_sets == bars + 1 && s_bar_clock == "11:59 PM", "the minute turns: every bar says 11:59 PM, once");
    Check(s_battery_reads == reads + 1, "the battery is read as the minute turns");
    Check(s_applies == applies, "the same day: Home's date line is not redrawn");

    // Midnight: the date line changes, and Home is redrawn with it.
    s_turn_to = At(2026, 11, 30, 1, 0, 0);
    s_turn_pending = true;
    bars = s_bar_sets;
    applies = s_applies;
    RunStatusTask(1);
    Check(s_bar_sets == bars + 1 && s_applies == applies + 1 && Words(s_applied.weekday) == "Monday" &&
              Words(s_applied.date) == "Nov 30, 2026",
          "midnight: Home's date line says Monday, Nov 30, 2026");

    Check(s_locks == s_unlocks, "every lock is released");
    s_clock_valid = false;
}

void TestConsoleClock()
{
    Check(app_hooks::RunConsoleWord("clock"), "`clock` is a word");
    static lv_obj_t *const kBuilt = reinterpret_cast<lv_obj_t *>(&s_footer);
    s_footer = kBuilt;
    s_clock_write_ok = true;
    const int writes = s_clock_writes;
    const int bars = s_bar_sets;
    app_hooks::RunConsoleWord("clock set 2026-12-21 19:05");
    Check(s_clock_writes == writes + 1 && s_clock_written.tm_year == 126 && s_clock_written.tm_mon == 11 &&
              s_clock_written.tm_mday == 21 && s_clock_written.tm_hour == 19 && s_clock_written.tm_min == 5,
          "`clock set 2026-12-21 19:05` writes the clock");
    Check(s_bar_sets == bars + 1 && s_bar_clock == "7:05 PM", "`clock set`: every bar says 7:05 PM");
    app_hooks::RunConsoleWord("clock set tomorrow");
    app_hooks::RunConsoleWord("clock sideways");
    Check(s_clock_writes == writes + 1, "`clock set` with no date, and an unknown word, write nothing");
    Check(s_locks == s_unlocks, "every lock is released");
    s_clock_valid = false;
}

// --- The lists (slice 1) ---

// The row of recording `id` in `data`, or null.
const folloup::FollowupItem *Row(const folloup::FollowupsData &data, const char *id)
{
    for (int d = 0; d < data.day_count; ++d) {
        for (int i = 0; i < data.days[d].count; ++i) {
            if (std::string(data.days[d].items[i].recording_id) == id) {
                return &data.days[d].items[i];
            }
        }
    }
    return nullptr;
}

archive::RecordingEntry Recording(const char *id, int64_t at, const char *date, bool completed)
{
    archive::RecordingEntry entry;
    entry.recording_id = id;
    entry.metadata.recording_id = id;
    entry.metadata.created_unix_seconds = at;
    entry.metadata.created_local_date = date;
    entry.metadata.time_valid = true;
    entry.metadata.duration_ms = 5000;
    entry.metadata.tag = archive::RecordingTag::kTask;
    entry.metadata.follow_up = true;
    entry.metadata.follow_up_completed = completed;
    return entry;
}

// Two follow-ups on 2026-11-29 (09:15 and 16:20 UTC) and one the day before, and a recording that is none.
void CardWithFollowups()
{
    s_mounted = true;
    s_listing = {Recording("rec_a", 1795943700, "2026-11-29", false),
                 Recording("rec_b", 1795969200, "2026-11-29", true),
                 Recording("rec_c", 1795896000, "2026-11-28", false)};
    archive::RecordingEntry plain = Recording("rec_plain", 1795950000, "2026-11-29", false);
    plain.metadata.follow_up = false;
    s_listing.push_back(plain);
    s_clock_valid = true;
    s_now = At(2026, 11, 29, 0, 18, 0);
    s_counts = Counts(true, 4, 0, 4, 0, 3);
}

void TestFollowupsAtBoot()
{
    CardWithFollowups();
    const int lists = s_lists;
    Boot();
    const folloup::FollowupsData &data = folloup::Followups();
    Check(s_lists == lists + 1, "kBoardUp lists the card once, after its scan");
    Check(data.card && data.day_count == 2 && data.days[0].count == 2 && data.days[1].count == 1,
          "Follow-ups is the card's: two today, one yesterday, the recording that is none left out");
    if (data.day_count == 2 && data.days[0].count == 2) {
        Check(std::string(data.days[0].label) == "Today" && std::string(data.days[1].label) == "Yesterday",
              "the day headers from the clock");
        Check(std::string(data.days[0].items[0].recording_id) == "rec_b" && data.days[0].items[0].checked &&
                  std::string(data.days[0].items[0].time) == "4:20 PM",
              "the newest first, its box follow_up_completed, its time in the zone");
    }
    s_mounted = false;
    Boot();
    Check(!folloup::Followups().card && folloup::Followups().day_count == 0, "no card at boot: no card, no rows");
}

void TestFollowupsWrites()
{
    using FW = folloup::FollowupWrite;
    CardWithFollowups();
    Boot();
    // rec_a is a to-do: one done state, in both lists and on the card, its pin kept (FOLLOUP_UI_PORT §5).
    Check(folloup::SetFollowupCompleted("rec_a", true) == FW::kDone && s_completed.back() == "rec_a" &&
              archive::Done(s_listing[0].metadata) && s_listing[0].metadata.follow_up,
          "Mark complete marks the recording done and keeps it a follow-up");
    Check(folloup::Followups().days[0].items[1].checked && Row(folloup::Todos().list, "rec_a")->checked,
          "the box is ticked in place, in Follow-ups and in To-dos");
    Check(folloup::SetFollowupCompleted("rec_a", false) == FW::kDone &&
              !folloup::Followups().days[0].items[1].checked && !Row(folloup::Todos().list, "rec_a")->checked,
          "Mark incomplete clears both");
    const size_t written = s_completed.size();
    Check(folloup::SetFollowupCompleted("rec_plain", true) == FW::kFailed && s_completed.size() == written,
          "a recording not in the list: refused, the card not written");
    s_write_ok = false;
    Check(folloup::SetFollowupCompleted("rec_a", true) == FW::kFailed && !folloup::Followups().days[0].items[1].checked,
          "a write the card refuses: refused, the box as it was");
    Check(folloup::DeleteFollowup("rec_a") == FW::kFailed && folloup::Followups().days[0].count == 2,
          "a delete the card refuses: the row stays");
    s_write_ok = true;
    s_mounted = false;
    Check(folloup::SetFollowupCompleted("rec_a", true) == FW::kNoCard &&
              folloup::DeleteFollowup("rec_a") == FW::kNoCard,
          "no card: both refused for it");
    s_mounted = true;
    Check(folloup::DeleteFollowup("rec_c") == FW::kDone && s_deleted.back() == "rec_c" &&
              folloup::Followups().day_count == 1,
          "Delete: the recording goes from the card, and its day with it");
    Check(s_locks == s_unlocks, "every lock is released");
}

// The card at boot with Follow-ups up and on top, the status task idle.
void FollowupsOpen()
{
    CardWithFollowups();
    Boot();
    static lv_obj_t *const kOpen = reinterpret_cast<lv_obj_t *>(&s_followups_root);
    s_followups_root = kOpen;
    s_on_top = true;
    s_stale = false;
    s_card_changed = false;
}

void TestFollowupsRelisted()
{
    FollowupsOpen();
    const int lists = s_lists;
    const int draws = s_draws;
    RunStatusTask(1);
    Check(s_lists == lists && s_draws == draws, "nothing changed: no listing");

    // A write's own event: the list was changed in place, so the card is not listed again and nothing is drawn.
    folloup::SetFollowupCompleted("rec_c", true);
    RunStatusTask(1);
    Check(s_lists == lists && s_draws == draws, "after a write: no second listing, nothing drawn");

    // A recording the screen did not write, its event: listed and Follow-ups drawn once.
    s_listing.push_back(Recording("rec_d", 1795950000, "2026-11-29", false));
    Fire();
    RunStatusTask(1);
    Check(s_lists == lists + 1 && s_draws == draws + 1 && folloup::Followups().days[0].count == 3,
          "a new follow-up: listed and drawn once");

    // A write landing while the card is listed: the listing is dropped and listed again on the next poll.
    s_listing.push_back(Recording("rec_e", 1795950100, "2026-11-29", false));
    s_while_listing = [] { folloup::SetFollowupCompleted("rec_a", true); };
    Fire();
    RunStatusTask(1);
    s_while_listing = nullptr;
    Check(folloup::Followups().days[0].count == 3, "a listing begun before a write is not swapped in");
    RunStatusTask(1);
    Check(folloup::Followups().days[0].count == 4 && s_draws == draws + 2, "the next poll lists it again");

    // A write the index could not follow: its event comes with a check of the card due, so it is not taken as the
    // write's own, and the card is listed once at the next poll.
    const int lists_before = s_lists;
    recording_archive_service::s_index_stands = false;
    folloup::SetFollowupCompleted("rec_c", false);
    recording_archive_service::s_index_stands = true;
    RunStatusTask(1);
    Check(s_lists == lists_before + 1, "a write with a check due: the card listed once");
    folloup::SetFollowupCompleted("rec_c", true);
    RunStatusTask(1);
    Check(s_lists == lists_before + 1, "the next write with the index standing: no listing");

    s_followups_root = nullptr;
    Check(s_locks == s_unlocks, "every lock is released");
}

// A listing that fails is tried at the next polls, kListTries in all, then not until the next change; a covered
// screen is drawn when it is on top again, not before.
void TestFollowupsRetriedAndCovered()
{
    FollowupsOpen();
    const int draws = s_draws;
    s_list_status = ESP_FAIL;
    s_listing.clear();
    Fire();
    int lists = s_lists;
    RunStatusTask(1);
    Check(s_lists == lists + 1 && folloup::Followups().day_count == 2, "a failed listing keeps the last good list");
    RunStatusTask(2);
    Check(s_lists == lists + 3, "tried again at the next two polls");
    RunStatusTask(1);
    Check(s_lists == lists + 3, "after three tries, not again until the next change");
    s_list_status = ESP_OK;
    Fire();
    RunStatusTask(1);
    Check(s_lists == lists + 4 && folloup::Followups().day_count == 0 && s_draws == draws + 1,
          "the next change lists it, and it is drawn");

    s_on_top = false;  // Details or a sheet over Follow-ups
    s_listing = {Recording("rec_f", 1795950200, "2026-11-29", false)};
    Fire();
    RunStatusTask(1);
    Check(folloup::Followups().day_count == 1 && s_draws == draws + 1, "covered: the list swapped, nothing drawn");
    lists = s_lists;
    s_on_top = true;
    RunStatusTask(1);
    Check(s_draws == draws + 2 && s_lists == lists, "on top again: drawn at the next poll, with no listing");
    s_followups_root = nullptr;
    Check(s_locks == s_unlocks, "every lock is released");
}

// Each change that moves a row with no event of the archive's: the day turning, the zone saved, the card taken out.
void TestFollowupsOtherChanges()
{
    FollowupsOpen();
    const int draws = s_draws;
    s_now = At(2026, 11, 30, 1, 0, 0);
    RunStatusTask(1);
    const folloup::FollowupsData &data = folloup::Followups();
    Check(data.day_count == 2 && std::string(data.days[0].label) == "Yesterday" && s_draws == draws + 1,
          "midnight: the day headers move on, and are drawn");

    int lists = s_lists;
    Check(folloup::SaveTime(4, {.year = 2026, .month = 11, .day = 30, .hour = 12, .minute = 0, .pm = false}, false),
          "the zone saved");
    RunStatusTask(1);
    Check(s_lists == lists + 1, "a zone saved: the card listed again, the rows' times in it");

    s_mounted = false;
    s_card_changed = true;
    RunStatusTask(1);
    s_card_changed = false;
    Check(!folloup::Followups().card && folloup::Followups().day_count == 0, "the card taken out: no card, no rows");
    s_followups_root = nullptr;
    Check(s_locks == s_unlocks, "every lock is released");
}

// The rows a list shows, across every day.
int Rows(const folloup::FollowupsData &data)
{
    int rows = 0;
    for (int d = 0; d < data.day_count; ++d) {
        rows += data.days[d].count;
    }
    return rows;
}

// Details opened on a live recording holds its own copy: the list read again under it changes nothing it shows.
void TestFollowupsDetails()
{
    CardWithFollowups();
    s_listing.push_back(Recording("rec_u", 0, "", false));  // saved before the clock was set
    s_listing.back().metadata.time_valid = false;
    Boot();
    Check(folloup::OpenDetails("rec_b"), "Details opens on a live follow-up");
    const folloup::DetailsItem &item = folloup::Details().item;
    Check(std::string(item.date) == "Today" && std::string(item.time) == "4:20 PM" && item.pinned,
          "its day, its time, a follow-up");
    s_listing.clear();
    Fire();
    RunStatusTask(1);
    Check(folloup::Followups().day_count == 0 && std::string(folloup::Details().item.recording_id) == "rec_b" &&
              std::string(folloup::Details().item.time) == "4:20 PM",
          "the list read again under it: Details keeps its words");
    CardWithFollowups();
    s_listing.push_back(Recording("rec_u", 0, "", false));
    s_listing.back().metadata.time_valid = false;
    Boot();
    Check(folloup::OpenDetails("rec_u") && folloup::Details().item.date == nullptr &&
              folloup::Details().item.time == nullptr,
          "a recording with no date and no time: Details' own title and time line");

    // A follow-up the old firmware completed: `follow_up` cleared, `follow_up_completed` set. It stands in Follow-ups,
    // and Details draws its pin from `follow_up`, as the old's did: none.
    CardWithFollowups();
    s_listing.push_back(Recording("rec_old", 1795950000, "2026-11-29", true));
    s_listing.back().metadata.follow_up = false;
    Boot();
    Check(Row(folloup::Followups(), "rec_old") != nullptr && folloup::OpenDetails("rec_old") &&
              !folloup::Details().item.pinned,
          "a follow-up the old completed: in Follow-ups, and Details shows no pin, the card's follow_up");

    // Opened again, the card pins it: the lists are listed again, once, and it is pinned in both and on the Sticky.
    const int stickies = folloup::Sticky().count, lists = s_lists;
    Check(!Row(folloup::Todos().list, "rec_old")->pinned &&
              folloup::SetTodoCompleted("rec_old", false) == folloup::TodoWrite::kDone,
          "Mark incomplete on it is taken");
    RunStatusTask(1);
    Check(s_lists == lists + 1 && Row(folloup::Todos().list, "rec_old")->pinned &&
              Row(folloup::Followups(), "rec_old")->pinned && folloup::Sticky().count == stickies + 1,
          "listed again: pinned in both lists, and on the Sticky");
    Check(folloup::SetTodoCompleted("rec_old", true) == folloup::TodoWrite::kDone, "marked again");
    RunStatusTask(1);
    Check(s_lists == lists + 1, "pinned already: no listing");
}

// The follow-ups' card with a note that is not a follow-up and an idea that is, both on 2026-11-29: Notes has the two,
// To-dos the four to-dos, Follow-ups the idea with its three. Every screen up, Notes on top, Follow-ups and To-dos
// under it, the status task idle.
void CardWithNotes()
{
    CardWithFollowups();
    archive::RecordingEntry note = Recording("rec_n", 1795947300, "2026-11-29", false);
    note.metadata.tag = archive::RecordingTag::kNote;
    note.metadata.follow_up = false;
    archive::RecordingEntry idea = Recording("rec_i", 1795954500, "2026-11-29", false);
    idea.metadata.tag = archive::RecordingTag::kIdea;
    s_listing.push_back(note);
    s_listing.push_back(idea);
    Boot();
    static int screens[3];
    s_followups_root = reinterpret_cast<lv_obj_t *>(&screens[0]);
    s_on_top = false;
    s_stale = false;
    s_notes_screen = {reinterpret_cast<lv_obj_t *>(&screens[1]), true, false, 0};
    s_todos_screen = {reinterpret_cast<lv_obj_t *>(&screens[2]), false, false, 0};
    s_card_changed = false;
}

void TestNotesAndTodosAtBoot()
{
    const int lists = s_lists;
    CardWithNotes();
    Check(s_lists == lists + 1, "kBoardUp lists the card once for the three lists");
    const folloup::FollowupsData &notes = folloup::Notes().list;
    Check(notes.card && notes.day_count == 1 && notes.days[0].count == 2, "Notes: the note and the idea, one day");
    if (notes.day_count == 1 && notes.days[0].count == 2) {
        Check(std::string(notes.days[0].items[0].recording_id) == "rec_i" && notes.days[0].items[0].pinned &&
                  !notes.days[0].items[1].pinned,
              "the newest first, the pin follow_up");
    }
    const folloup::FollowupsData &todos = folloup::Todos().list;
    Check(Rows(todos) == 4 && Row(todos, "rec_plain") != nullptr && Row(todos, "rec_n") == nullptr,
          "To-dos: the four to-dos, a follow-up or not, and no note");
    Check(Row(todos, "rec_b") != nullptr && Row(todos, "rec_b")->checked,
          "a to-do a card holds done in Follow-ups alone is ticked in To-dos too");
    Check(Rows(folloup::Followups()) == 4 && Row(folloup::Followups(), "rec_i") != nullptr,
          "Follow-ups: the idea with the three");
    s_followups_root = nullptr;
    s_notes_screen.root = s_todos_screen.root = nullptr;
}

// The live model's `page cue: …` log lines, heard while HearCues is on: the bench reads them to tell which sound
// played (FOLLOUP_UI_PORT §19, The setup page's writes on the bench).
std::vector<std::string> s_cue_lines;
void HearCue(const char *tag, const char *line)
{
    if (std::string(tag) == "live" && std::string(line).rfind("page cue: ", 0) == 0) {
        s_cue_lines.emplace_back(line);
    }
}
void HearCues(bool on)
{
    s_cue_lines.clear();
    host_stub::g_log_hook = on ? HearCue : nullptr;
}
int CueLines(const char *line)
{
    return static_cast<int>(std::count(s_cue_lines.begin(), s_cue_lines.end(), std::string(line)));
}

// A setup page write's outcome, as the server's task tells it.
web_portal::WriteOutcome PageOutcome(web_portal::PageWrite write, web_portal::WriteResult result)
{
    web_portal::WriteOutcome outcome;
    outcome.write = write;
    outcome.result = result;
    return outcome;
}

// The page's time write: the clock set to the moment sent, or the zone moved with the wall clock kept.
void PageSetsTime(bool zone_moved)
{
    web_portal::WriteOutcome outcome = PageOutcome(web_portal::PageWrite::kTime, web_portal::WriteResult::kDone);
    outcome.zone_moved = zone_moved;
    outcome.clock_set = !zone_moved;
    s_page_write_handler(outcome);
}

// The setup page's time write: nothing drawn on the server's task; on LVGL's pass every bar follows the clock, Time's
// page follow is marked (page_revision) and Time is told, and no outcome of Save's or Sync's lands, even with a pressed
// Sync running — its rollers move only on Sync's answer (clock_revision). A zone the page moved lists the card again
// at the next poll, as Save's zone does, so the rows' times move with it (FOLLOUP_UI_PORT §19, The setup page's
// server: the time's writes).
void PageTimeDuringSync(uint32_t clock_revision);
void PageTimeUnchangedOrRefused(int ok0, int bad0);

void TestPageTime()
{
    static lv_obj_t *const kBuilt = reinterpret_cast<lv_obj_t *>(&s_footer);
    s_footer = kBuilt;
    CardWithNotes();
    Check(s_page_write_handler != nullptr, "the live model hears the setup page's writes");
    if (s_page_write_handler == nullptr) {
        return;
    }
    RunStatusTask(1);
    const folloup::TimeData before = folloup::Time();
    const int bars = s_bar_sets;
    const int applies = s_time_applies;
    const int ok0 = s_cue_success, bad0 = s_cue_error;
    int lists = s_lists;
    s_now = At(2026, 11, 29, 0, 14, 32);  // the page set the clock first, by hand, on the same day
    PageSetsTime(false);
    Check(s_bar_sets == bars && s_time_applies == applies && s_async != nullptr && s_cue_success == ok0,
          "on the server's task: nothing drawn or sounded, the landing handed to LVGL's pass");
    Pass();
    Check(s_bar_sets == bars + 1 && s_bar_clock == "2:32 PM" && s_time_applies == applies + 1,
          "on LVGL's pass: every bar says 2:32 PM, and Time is told");
    Check(folloup::Time().page_revision == before.page_revision + 1 &&
              folloup::Time().clock_revision == before.clock_revision &&
              folloup::Time().save.generation == before.save.generation &&
              folloup::Time().sync.generation == before.sync.generation,
          "Time follows the page (page_revision), and no Save's or Sync's outcome lands: nothing to toast");
    Check(s_cue_success == ok0 + 1 && s_cue_error == bad0, "the clock set: one success sound");
    RunStatusTask(1);
    Check(s_lists == lists, "a clock set alone lists nothing again");

    s_zone = 5;  // the page moved the zone first; the wall clock reads as it did
    lists = s_lists;
    PageSetsTime(true);
    Pass();
    RunStatusTask(1);
    Check(s_lists == lists + 1, "a zone moved by the page lists the card again at the next poll, as Save's zone does");
    Check(folloup::Time().page_revision == before.page_revision + 2 && s_cue_success == ok0 + 2,
          "and Time follows it, with its success sound");
    PageTimeUnchangedOrRefused(ok0 + 2, bad0);
    PageTimeDuringSync(before.clock_revision);

    Check(s_locks == s_unlocks, "every lock is released");
    s_followups_root = nullptr;
    s_notes_screen.root = s_todos_screen.root = nullptr;
}

// A zone the page sent that the Sticky already had: done, sounded, and nothing to follow. A refused time: the error
// alone; a zone that stayed moved after the clock failed is still followed. `ok0` and `bad0` are the sounds so far.
void PageTimeUnchangedOrRefused(int ok0, int bad0)
{
    const uint32_t pages = folloup::Time().page_revision;
    s_page_write_handler(PageOutcome(web_portal::PageWrite::kTime, web_portal::WriteResult::kDone));
    Pass();
    Check(folloup::Time().page_revision == pages && s_cue_success == ok0 + 1, "a zone unchanged: success, no follow");
    s_page_write_handler(PageOutcome(web_portal::PageWrite::kTime, web_portal::WriteResult::kFailed));
    Pass();
    Check(folloup::Time().page_revision == pages && s_cue_error == bad0 + 1, "a refused time: one error, no follow");
    web_portal::WriteOutcome stayed = PageOutcome(web_portal::PageWrite::kTime, web_portal::WriteResult::kFailed);
    stayed.zone_moved = true;
    s_page_write_handler(stayed);
    Pass();
    Check(folloup::Time().page_revision == pages + 1 && s_cue_error == bad0 + 2,
          "the clock refused and the zone left moved: Time follows the zone, with the error");
}

// A page write while a pressed Sync runs is not Sync's answer: Sync still waits, and its own follow has not come.
void PageTimeDuringSync(uint32_t clock_revision)
{
    static folloup::WifiData joined = {};
    joined.wifi = true;
    joined.in_use = 0;
    static const folloup::LiveWifi kJoined = {.read = [] () -> const folloup::WifiData & { return joined; }};
    folloup::SetLiveWifi(&kJoined);
    s_sync_ok = true;
    Check(folloup::SyncTime(5) && folloup::Time().sync.phase == folloup::TimePhase::kStarted, "Sync is pressed");
    const uint32_t syncs = folloup::Time().sync.generation;
    s_now = At(2026, 11, 29, 0, 14, 40);
    PageSetsTime(false);
    Pass();
    Check(folloup::Time().sync.phase == folloup::TimePhase::kStarted && folloup::Time().sync.generation == syncs &&
              !folloup::Time().sync.told && folloup::Time().clock_revision == clock_revision,
          "a page write during Sync: Sync still waits, nothing told, and Sync's own follow has not come");
    Check(s_bar_clock == "2:40 PM", "and the bars follow the page's clock");
    SyncEnds(false, true);
    folloup::SetLiveWifi(nullptr);
}

// Every other page write sounds its outcome on LVGL's pass: success once it happened, error when it failed. A join
// that answered 202 sounds nothing yet: it is noted for live_wifi, under the lock, with the service's count, and its
// outcome comes back through the page-join cue. Settings' key toast and the page's key cue never both sound: the key's
// news is raised first (live_gemini::CatchUp), and the cue sounds only when no toast did (FOLLOUP_UI_PORT §19, The
// setup page's cue).
void PageCueKey(int ok0, int bad0);

void TestPageCue()
{
    using web_portal::PageWrite;
    using web_portal::WriteResult;
    if (s_page_write_handler == nullptr || s_page_join_cue == nullptr) {
        Check(false, "the live model hears the page's writes and its joins");
        return;
    }
    const int ok0 = s_cue_success, bad0 = s_cue_error;
    HearCues(true);
    for (const PageWrite write : {PageWrite::kDisconnect, PageWrite::kForget}) {
        const int ok = s_cue_success;
        s_page_write_handler(PageOutcome(write, WriteResult::kDone));
        Check(s_async != nullptr && s_cue_success == ok, "nothing sounds on the server's task");
        Pass();
        s_page_write_handler(PageOutcome(write, WriteResult::kFailed));
        Pass();
    }
    Check(s_cue_success == ok0 + 2 && s_cue_error == bad0 + 2, "a disconnect and a forget: success when done, error when refused");

    // A join: refused at once is an error; started is noted, silent, until its outcome.
    s_page_write_handler(PageOutcome(PageWrite::kJoin, WriteResult::kFailed));
    Pass();
    Check(s_cue_error == bad0 + 3, "a join refused at once (busy, unavailable, bad value): one error");
    web_portal::WriteOutcome started = PageOutcome(PageWrite::kJoin, WriteResult::kStarted);
    started.join_generation = 41;
    s_page_joins.clear();
    s_page_write_handler(started);
    Check(s_async == nullptr && s_page_joins == std::vector<uint32_t>{41} && s_page_join_locked &&
              s_cue_success == ok0 + 2 && s_cue_error == bad0 + 3,
          "a join started (202): noted for live_wifi with its count, under the lock, and nothing sounds");
    s_page_join_cue(true);
    s_page_join_cue(false);
    Check(s_cue_success == ok0 + 3 && s_cue_error == bad0 + 4, "its outcome: success when it landed, error when it failed");
    PageCueKey(ok0, bad0);
    Check(CueLines("page cue: success") == s_cue_success - ok0 && CueLines("page cue: error") == s_cue_error - bad0 &&
              CueLines("page cue: silent (toast sounded)") == 2 &&
              static_cast<int>(s_cue_lines.size()) == s_cue_success - ok0 + s_cue_error - bad0 + 2,
          "each cue logged once as it plays, page cue: success or error, and a key's toast that sounded instead as "
          "silent (toast sounded)");
    HearCues(false);
    s_key_news = {folloup::KeyNewsKind::kNone, s_key_news.generation, true};
    Check(s_locks == s_unlocks, "every lock is released");
}

// The key: a toast that sounded on Settings is the one sound; dropped, the page's cue plays alone. `ok0` and `bad0`
// are the counts TestPageCue began with.
void PageCueKey(int ok0, int bad0)
{
    using web_portal::PageWrite;
    using web_portal::WriteResult;
    const int catch_ups = s_catch_ups;
    s_key_news_due = true;
    s_key_toasts = true;
    s_page_write_handler(PageOutcome(PageWrite::kKeySave, WriteResult::kDone));
    Pass();
    Check(s_catch_ups == catch_ups + 1 && s_cue_success == ok0 + 3,
          "a key saved with Settings on top: its news raised first, the toast's sound the only one");
    s_key_news_due = true;
    s_key_toasts = false;
    s_page_write_handler(PageOutcome(PageWrite::kKeySave, WriteResult::kDone));
    Pass();
    Check(s_cue_success == ok0 + 4, "a key saved with Settings covered: the toast dropped, the page's cue alone");
    s_page_write_handler(PageOutcome(PageWrite::kKeyDelete, WriteResult::kDone));
    Pass();
    Check(s_cue_success == ok0 + 5, "a delete that raised no news (no key saved): the page's cue");
    s_key_news_due = true;
    s_key_toasts = true;
    s_page_write_handler(PageOutcome(PageWrite::kKeySave, WriteResult::kDone));
    Pass();
    s_key_toasts = false;
    s_page_write_handler(PageOutcome(PageWrite::kKeyDelete, WriteResult::kDone));
    Pass();
    Check(s_cue_success == ok0 + 6, "a toast is spent by its own write: the next write that raised none sounds");
    s_page_write_handler(PageOutcome(PageWrite::kKeySave, WriteResult::kFailed));
    Pass();
    Check(s_cue_error == bad0 + 5, "a key refused or not stored: one error, never a toast");
    // Settings on top holds the news behind a toast standing on it ("Show it after", 2026-12-28): no toast sounded, so the page's cue plays now, and
    // live_gemini keeps the news untold for Settings to tell when that toast goes.
    s_key_news_due = true;
    s_key_held = true;
    s_page_write_handler(PageOutcome(PageWrite::kKeySave, WriteResult::kDone));
    Pass();
    Check(s_cue_success == ok0 + 7 && !s_key_news.told, "a key saved while a toast stands on Settings: the page's cue plays, and the news is kept untold");
    s_key_held = false;
}

// The page's language write: saved, its success cue and one redraw asked for on LVGL's pass; refused, the error
// alone (APP_ARCHITECTURE §13).
void TestPageLanguage()
{
    using web_portal::PageWrite;
    using web_portal::WriteResult;
    if (s_page_write_handler == nullptr) {
        Check(false, "the live model hears the page's language write");
        return;
    }
    const int ok0 = s_cue_success, bad0 = s_cue_error, applies = s_language_applies;
    s_page_write_handler(PageOutcome(PageWrite::kLanguage, WriteResult::kDone));
    Check(s_language_applies == applies && s_cue_success == ok0, "a language write: nothing on the server's task");
    Pass();
    Check(s_language_applies == applies + 1 && s_cue_success == ok0 + 1 && s_cue_error == bad0,
          "a language saved by the page: one success sound and one redraw asked for");
    s_page_write_handler(PageOutcome(PageWrite::kLanguage, WriteResult::kFailed));
    Pass();
    Check(s_language_applies == applies + 1 && s_cue_error == bad0 + 1, "a language refused: the error, no redraw");
    Check(s_locks == s_unlocks, "every lock is released");
}

void TestNotesWrites()
{
    using NW = folloup::NoteWrite;
    CardWithNotes();
    int lists = s_lists;

    // Follow up: the pin in place; the row joins Follow-ups only by a listing, which Notes draws the same.
    Check(folloup::SetNoteFollowUp("rec_n", true) == NW::kDone && s_follow_args == "rec_n 1",
          "Follow up makes the note a follow-up");
    Check(Row(folloup::Notes().list, "rec_n")->pinned, "the pin set in place");
    RunStatusTask(1);
    Check(s_lists == lists + 1 && Row(folloup::Followups(), "rec_n") != nullptr,
          "listed again: the note joins Follow-ups");
    Check(s_notes_screen.draws == 0 && s_stale, "Notes, on top, not drawn again; Follow-ups, covered, left stale");

    // Remove follow-up on the idea: out of Follow-ups in place; back in Vibe check's deck by a listing.
    lists = s_lists;
    s_stale = false;
    Check(folloup::SetNoteFollowUp("rec_i", false) == NW::kDone && s_follow_args == "rec_i 0", "Remove follow-up");
    Check(!Row(folloup::Notes().list, "rec_i")->pinned && Row(folloup::Followups(), "rec_i") == nullptr && s_stale,
          "the pin cleared, the row gone from Follow-ups in place, Follow-ups stale");
    RunStatusTask(1);
    Check(s_lists == lists + 1 && folloup::Ideas().count == 1,
          "an idea's follow-up removed: listed again, the idea back in Vibe check's deck");
    lists = s_lists;

    // Make it a to-do: out of Notes in place; into To-dos by a listing.
    Check(folloup::MakeNoteATodo("rec_n") == NW::kDone && s_retagged.back() == "rec_n", "Make it a to-do retags it");
    Check(Rows(folloup::Notes().list) == 1 && Row(folloup::Notes().list, "rec_n") == nullptr,
          "gone from Notes at once");
    RunStatusTask(1);
    Check(s_lists == lists + 1 && Row(folloup::Todos().list, "rec_n") != nullptr && s_notes_screen.draws == 0,
          "listed again: in To-dos, Notes not drawn again");
    Check(s_todos_screen.stale && s_todos_screen.draws == 0, "To-dos, covered, stale until on top");
    s_notes_screen.on_top = false;
    s_todos_screen.on_top = true;
    RunStatusTask(1);
    Check(s_todos_screen.draws == 1 && !s_todos_screen.stale, "To-dos on top: drawn at the next poll");
    s_followups_root = nullptr;
    s_notes_screen.root = s_todos_screen.root = nullptr;
    Check(s_locks == s_unlocks, "every lock is released");
}

// A change of language between the list's build and the write: the write decides on the card's kind, not on a word,
// so an idea whose follow-up is removed is still an idea, back in Vibe check's deck (APP_ARCHITECTURE §13).
void TestFollowUpAfterLanguageChange()
{
    CardWithNotes();
    const int lists = s_lists;
    const int rows = folloup::Notes().list.days[0].count;  // the list built and read in English
    language::Show(language::Language::kChinese);
    Check(rows == 2 && folloup::SetNoteFollowUp("rec_i", false) == folloup::NoteWrite::kDone, "Remove follow-up on the idea, after the change");
    RunStatusTask(1);
    Check(s_lists == lists + 1 && folloup::Ideas().count == 1, "it was taken for an idea: listed again, and back in Vibe check's deck");
    language::Show(language::Language::kEnglish);
    s_followups_root = nullptr;
    s_notes_screen.root = s_todos_screen.root = nullptr;
}

// Notes' writes refused — a recording not on Notes, the card refusing, no card — and Delete, out of every list.
void TestNotesRefusedAndDeleted()
{
    using NW = folloup::NoteWrite;
    CardWithNotes();
    const size_t retagged = s_retagged.size();
    Check(folloup::MakeNoteATodo("rec_a") == NW::kFailed && s_retagged.size() == retagged,
          "a to-do is not Notes': refused, the card not written");
    s_write_ok = false;
    Check(folloup::SetNoteFollowUp("rec_n", true) == NW::kFailed && !Row(folloup::Notes().list, "rec_n")->pinned,
          "a write the card refuses: the pin as it was");
    Check(folloup::DeleteNote("rec_i") == NW::kFailed && Rows(folloup::Notes().list) == 2,
          "a delete refused: it stays");
    s_write_ok = true;
    s_mounted = false;
    Check(folloup::SetNoteFollowUp("rec_i", true) == NW::kNoCard && folloup::MakeNoteATodo("rec_i") == NW::kNoCard &&
              folloup::DeleteNote("rec_i") == NW::kNoCard,
          "no card: each refused for it");
    s_mounted = true;
    const int lists = s_lists;
    s_stale = false;
    Check(folloup::DeleteNote("rec_i") == NW::kDone && s_deleted.back() == "rec_i" &&
              Row(folloup::Notes().list, "rec_i") == nullptr && Rows(folloup::Notes().list) == 1,
          "Delete: gone from the card and from Notes");
    Check(Row(folloup::Followups(), "rec_i") == nullptr && s_stale,
          "and from Follow-ups in place, Follow-ups, covered, stale");
    RunStatusTask(1);
    Check(s_lists == lists, "a delete: no listing");
    s_followups_root = nullptr;
    s_notes_screen.root = s_todos_screen.root = nullptr;
    Check(s_locks == s_unlocks, "every lock is released");
}

void TestTodosWrites()
{
    using TW = folloup::TodoWrite;
    CardWithNotes();
    s_notes_screen.on_top = false;
    s_todos_screen.on_top = true;
    int lists = s_lists;

    // Mark complete: one done state, in place in both lists, and a follow-up done leaves the Sticky.
    const int stickies = folloup::Sticky().count;
    Check(folloup::SetTodoCompleted("rec_c", true) == TW::kDone && s_completed.back() == "rec_c",
          "Mark complete marks the recording done");
    Check(Row(folloup::Todos().list, "rec_c")->checked && Row(folloup::Followups(), "rec_c")->checked && s_stale,
          "ticked in To-dos and in Follow-ups, which is shown again when next on top");
    Check(folloup::Sticky().count == stickies - 1, "a to-do done in To-dos leaves the Sticky");
    Check(folloup::SetTodoCompleted("rec_c", false) == TW::kDone && !Row(folloup::Todos().list, "rec_c")->checked &&
              !Row(folloup::Followups(), "rec_c")->checked,
          "Mark incomplete clears both");
    RunStatusTask(1);
    Check(s_lists == lists && s_todos_screen.draws == 0, "no listing, nothing drawn");

    // Follow up from To-dos: a listing; Remove follow-up: in place.
    Check(folloup::SetTodoFollowUp("rec_plain", true) == TW::kDone && s_follow_args == "rec_plain 1" &&
              Row(folloup::Todos().list, "rec_plain")->pinned,
          "Follow up from To-dos");
    RunStatusTask(1);
    Check(s_lists == lists + 1 && Row(folloup::Followups(), "rec_plain") != nullptr && s_todos_screen.draws == 0,
          "listed again: in Follow-ups, To-dos not drawn again");
    lists = s_lists;
    Check(folloup::SetTodoFollowUp("rec_b", false) == TW::kDone && Row(folloup::Followups(), "rec_b") == nullptr,
          "Remove follow-up: gone from Follow-ups in place");

    // Delete: gone from every list in place, the covered ones stale.
    s_stale = false;
    Check(folloup::DeleteTodo("rec_a") == TW::kDone && Row(folloup::Todos().list, "rec_a") == nullptr &&
              Row(folloup::Followups(), "rec_a") == nullptr && s_stale,
          "Delete: gone from To-dos and Follow-ups, Follow-ups stale");
    RunStatusTask(1);
    Check(s_lists == lists, "writes in place: no listing");

    s_write_ok = false;
    Check(folloup::SetTodoCompleted("rec_c", true) == TW::kFailed && !Row(folloup::Todos().list, "rec_c")->checked,
          "a write the card refuses: the box as it was");
    s_write_ok = true;
    Check(folloup::SetTodoCompleted("rec_i", true) == TW::kFailed, "an idea is not To-dos': refused");

    s_followups_root = nullptr;
    s_notes_screen.root = s_todos_screen.root = nullptr;
    Check(s_locks == s_unlocks, "every lock is released");
}

}  // namespace

namespace {

// The Sticky through the model, as the card opens it: Follow-ups' open rows, every write already in it, built with no
// listing of the card.
void TestSticky()
{
    using FW = folloup::FollowupWrite;
    CardWithFollowups();
    Boot();
    const int lists = s_lists;
    const folloup::StickyData *sticky = &folloup::Sticky();
    Check(sticky->count == 2 && !sticky->no_card && std::string(sticky->items[0].date) == "Today" &&
              std::string(sticky->items[0].time) == "9:15 AM" && std::string(sticky->items[1].date) == "Yesterday",
          "the card's open follow-ups, newest first: rec_b, completed, is not on it");
    Check(sticky->items[0].tag == folloup::StickyTag::kTodo && !sticky->items[0].transcript_glyph &&
              sticky->items[0].words_state == folloup::StickyWords::kNone,
          "a to-do with no transcript: the audio glyph and \"No transcript\"");
    Check(folloup::SetFollowupCompleted("rec_a", true) == FW::kDone && folloup::Sticky().count == 1,
          "Mark complete: off the Sticky at its next opening");
    Check(folloup::DeleteFollowup("rec_c") == FW::kDone, "Delete the last open one");
    sticky = &folloup::Sticky();
    Check(sticky->count == 0 && !sticky->no_card, "none open: the empty page, the card in");
    Check(s_lists == lists, "the Sticky lists no card: built from the list in memory");
    s_mounted = false;
    s_listing.clear();
    Boot();
    Check(folloup::Sticky().count == 0 && folloup::Sticky().no_card, "no card at boot: the page says so");
    s_mounted = true;
}

// Three ideas still to check, a followed-up idea that is not one, and a note, beside the follow-ups.
void CardWithIdeas()
{
    CardWithFollowups();
    for (int i = 0; i < 3; ++i) {
        const std::string id = "rec_i" + std::to_string(i + 1);
        archive::RecordingEntry idea = Recording(id.c_str(), 1795940000 + i * 600, "2026-11-29", false);
        idea.metadata.tag = archive::RecordingTag::kIdea;
        idea.metadata.follow_up = false;
        s_listing.push_back(idea);
    }
    archive::RecordingEntry pinned = Recording("rec_ip", 1795954500, "2026-11-29", false);
    pinned.metadata.tag = archive::RecordingTag::kIdea;
    archive::RecordingEntry note = Recording("rec_n", 1795947300, "2026-11-29", false);
    note.metadata.tag = archive::RecordingTag::kNote;
    note.metadata.follow_up = false;
    s_listing.push_back(pinned);
    s_listing.push_back(note);
    Boot();
    s_card_changed = false;
}

std::string ShownIdea()
{
    const folloup::IdeasData &deck = folloup::Ideas();
    return deck.shown < 0 ? std::string() : std::string(deck.items[deck.shown].recording_id);
}

// Vibe check's deck from the card: the ideas left, Refresh, Delete and Follow up written to the card, a deck
// that changes under the screen, refused writes and no card.
void TestVibe()
{
    using IW = folloup::IdeaWrite;
    CardWithIdeas();
    int lists = s_lists;
    folloup::BeginIdeas();
    const folloup::IdeasData &deck = folloup::Ideas();
    Check(deck.card && deck.count == 3 && deck.shown >= 0 && !deck.wifi && !deck.gemini,
          "Vibe check opens on the card's three ideas, the followed-up idea and the note left out");
    Check(s_lists == lists, "the deck lists no card: built from the listing at boot");
    const std::string first = ShownIdea();
    Check(folloup::ShowAnotherIdea() && ShownIdea() != first && folloup::Ideas().count == 3,
          "Refresh: another idea, never the same, still three left");

    // Delete: the recording goes from the card and from every list, in place.
    const std::string gone = ShownIdea();
    Check(folloup::DeleteIdea(gone.c_str()) == IW::kDone && s_deleted.back() == gone, "Delete deletes it");
    Check(folloup::Ideas().count == 2 && ShownIdea() != gone && !ShownIdea().empty() &&
              Row(folloup::Notes().list, gone.c_str()) == nullptr,
          "two left, another on show, gone from Notes in place");

    // Follow up: flagged on the card, its kind kept; out of the deck and pinned on Notes in place; into Follow-ups
    // by a listing.
    // It is given the deck's own string for the id, as a screen may pass: the row it names is erased by the write, and
    // the next idea's id moves into its place, so a write reading it after would pin the wrong note.
    for (int tries = 0; tries < 2 && folloup::Ideas().shown != 0; ++tries) {
        folloup::ShowAnotherIdea();  // with two ideas, Refresh always changes the one on show
    }
    Check(folloup::Ideas().shown == 0, "the first of the two on show");
    const std::string followed = ShownIdea();
    const std::string other = folloup::Ideas().items[1].recording_id;
    lists = s_lists;
    Check(folloup::FollowUpIdea(folloup::Ideas().items[0].recording_id) == IW::kDone &&
              s_follow_args == followed + " 1",
          "Follow up makes the idea a follow-up, as the old's PinCurrentIdea did");
    Check(folloup::Ideas().count == 1 && ShownIdea() == other &&
              Row(folloup::Notes().list, followed.c_str())->pinned &&
              !Row(folloup::Notes().list, other.c_str())->pinned,
          "one left, the other on show; the pin on Notes in place, on the idea followed up and no other");
    RunStatusTask(1);
    Check(s_lists == lists + 1 && Row(folloup::Followups(), followed.c_str()) != nullptr &&
              folloup::Ideas().count == 1,
          "listed again: the idea in Follow-ups, not back in the deck");
    Check(!folloup::ShowAnotherIdea(), "Refresh with one idea: nothing to change to");
}

// Vibe check's deck after TestVibe's writes, one idea of three left: a deck a listing changes under a covered screen,
// refused writes and no card.
void TestVibeListed()
{
    using IW = folloup::IdeaWrite;
    // An idea saved while Vibe check is covered: the deck stale, drawn when it is on top again.
    static int screen;
    s_vibe_screen = {reinterpret_cast<lv_obj_t *>(&screen), false, false, 0};
    archive::RecordingEntry fresh = Recording("rec_i9", 1795959000, "2026-11-29", false);
    fresh.metadata.tag = archive::RecordingTag::kIdea;
    fresh.metadata.follow_up = false;
    s_listing.push_back(fresh);
    Fire();
    RunStatusTask(1);
    Check(s_vibe_screen.stale && s_vibe_screen.draws == 0, "a new idea under a covered Vibe check: stale");
    Check(folloup::Ideas().count == 2, "a new idea counts: two left");
    s_vibe_screen.on_top = true;
    RunStatusTask(1);
    Check(s_vibe_screen.draws == 1 && !s_vibe_screen.stale, "Vibe check on top: drawn at the next poll");
    s_vibe_screen.root = nullptr;

    // Refused: a recording not in the deck, the card refusing.
    Check(folloup::DeleteIdea("rec_a") == IW::kFailed && folloup::FollowUpIdea("rec_zz") == IW::kFailed,
          "a recording not in the deck is refused");
    s_write_ok = false;
    const std::string kept = ShownIdea();
    Check(folloup::DeleteIdea(kept.c_str()) == IW::kFailed && folloup::Ideas().count == 2 && ShownIdea() == kept,
          "the card refuses Delete: the deck unchanged");
    Check(folloup::FollowUpIdea(kept.c_str()) == IW::kFailed && folloup::Ideas().count == 2,
          "the card refuses Follow up: the deck unchanged");
    s_write_ok = true;

    s_mounted = false;
    Check(folloup::DeleteIdea(kept.c_str()) == IW::kNoCard, "the card gone: Delete says so");
    s_listing.clear();
    Boot();
    folloup::BeginIdeas();
    Check(folloup::Ideas().count == 0 && !folloup::Ideas().card, "no card at boot: the page says so");
    s_mounted = true;
    Check(s_locks == s_unlocks, "every lock is released");
}

}  // namespace

bool FreeIs(const char *words)
{
    const folloup::SettingsData &data = folloup::Settings();
    return data.card && data.free_words != nullptr && std::string(data.free_words) == words;
}

// Settings' card at boot and after a change: its space read off LVGL's task, only when due, not while a write holds
// the card, and Settings told only when the reading changed.
void TestSettingsStorage()
{
    s_free_bytes = 30494613504ULL;
    s_used_percent = 12;
    CardWithNotes();
    Check(FreeIs("28.4 GB free") && folloup::Settings().used_percent == 12, "boot reads the card's space");
    int reads = s_stats_reads;
    RunStatusTask(1);
    Check(s_stats_reads == reads, "not read again until the card or the archive changes");

    const int changes = s_settings_changes;
    s_free_bytes = 1024ULL * 1024 * 1024;
    s_used_percent = 96;
    Fire();
    RunStatusTask(1);
    Check(s_stats_reads == reads + 1 && FreeIs("1.0 GB free") && folloup::Settings().used_percent == 96,
          "an archive event: read again at the next poll");
    Check(s_settings_changes == changes + 1, "a new reading tells Settings once");
    Fire();
    RunStatusTask(1);
    Check(s_stats_reads == reads + 2 && s_settings_changes == changes + 1, "the same reading tells Settings nothing");

    reads = s_stats_reads;
    s_write_busy = true;
    Fire();
    RunStatusTask(1);
    Check(s_stats_reads == reads, "not read while a write holds the card");
    s_write_busy = false;
    RunStatusTask(1);
    Check(s_stats_reads == reads + 1, "read once the write is done");

    s_stats_ok = false;
    Fire();
    RunStatusTask(1);
    const folloup::SettingsData &data = folloup::Settings();
    Check(!data.card && data.free_words == nullptr && data.used_percent == 0, "no space read: no card, the old's rule");
    s_stats_ok = true;

    s_mounted = false;
    Boot();
    Check(!folloup::Settings().card, "no card at boot: Settings has none");
    Check(s_locks == s_unlocks, "every lock is released");
}

// Format SD on the card: asked once, the card left alone while it runs, and its outcome ended on the status task once
// the worker lets the card go — the archive empty and the lists listed again.
void TestFormatSd()
{
    s_free_bytes = 30494613504ULL;
    CardWithNotes();
    const uint32_t generation = folloup::Settings().format.generation;
    const int requests = s_format_requests;
    Check(folloup::StartFormat() && s_format_requests == requests, "Format SD's yes asks the card nothing yet");
    Check(folloup::Settings().format.phase == folloup::FormatPhase::kStarted &&
              folloup::Settings().format.generation == generation + 1,
          "the request started, its generation up one");
    Check(s_input_held && s_after_frame != nullptr, "every press held from the yes; the card asked after the frame");
    RunStatusTask(1);
    Check(s_format_requests == requests, "a poll before the wait's frame asks nothing");
    DrawFrame();
    Check(s_format_requests == requests + 1, "the wait's frame drawn: the card asked once");
    Check(!folloup::StartFormat() && s_format_requests == requests + 1, "no second format while one runs");
    DrawFrame();
    Check(s_format_requests == requests + 1 && s_input_held, "a later frame asks nothing; presses still held");

    const int lists = s_lists;
    const int reads = s_stats_reads;
    const size_t deleted = s_deleted.size();
    Fire();
    RunStatusTask(1);
    Check(s_lists == lists && s_stats_reads == reads, "while it formats the card is neither listed nor read");
    Check(folloup::DeleteNote("rec_n") == folloup::NoteWrite::kFailed && s_deleted.size() == deleted,
          "a write while it formats fails at once and touches nothing");

    s_formatting = false;
    s_write_busy = true;  // the worker has told its outcome and not yet let the card go
    storage_service::Tell(storage_service::OperationPhase::kSucceeded, ESP_OK);
    RunStatusTask(1);
    Check(folloup::Settings().format.phase == folloup::FormatPhase::kStarted, "not ended while the worker holds it");
    const int listed = s_lists;  // the lists the event made due were listed at that poll
    const int summary_resets = s_ss_resets;
    s_write_busy = false;
    s_free_bytes = 32212254720ULL;  // 30.0 GB, all of it free
    s_used_percent = 0;
    const int changes = s_settings_changes;
    RunStatusTask(1);
    const folloup::FormatRequest &format = folloup::Settings().format;
    Check(format.phase == folloup::FormatPhase::kSucceeded && format.generation == generation + 2 && !format.told,
          "formatted: the outcome, its generation up one, not yet told");
    Check(s_archive_resets == 1 && folloup::Home().banner == Banner::kFirstCapture, "the archive empty: Home invites");
    Check(s_ss_resets == summary_resets + 1, "the summaries dropped with it, as the old's app_shell did");
    Check(FreeIs("30.0 GB free") && s_settings_changes == changes + 1, "the space read with it: Settings told once");
    Check(s_lists == listed + 1 && folloup::Notes().list.day_count == 0, "the lists listed again, empty");
    Check(!s_input_held, "presses act again with the outcome");
    folloup::MarkFormatTold();
    Check(folloup::Settings().format.told, "the outcome told");
    Check(s_locks == s_unlocks, "every lock is released");
}

// The card answers this many seconds after the yes, its outcome told (the format's own test, TestFormatSd, holds the
// card busy between): the request ends, presses act again, and the outcome is marked told.
void FormatOutcomeAfter(int64_t seconds)
{
    host_stub::g_now_us += seconds * 1000 * 1000;
    s_formatting = false;
    storage_service::Tell(storage_service::OperationPhase::kSucceeded, ESP_OK);
    RunStatusTask(1);
    Check(folloup::Settings().format.phase == folloup::FormatPhase::kSucceeded && !s_input_held,
          "the card's outcome ends it, presses act again");
    folloup::MarkFormatTold();
}

// Format SD's wait: its seconds from the card's size, set once at the yes, which a reading before the card is asked
// leaves.
void TestFormatSdWait()
{
    CardWithNotes();
    s_total_bytes = 30421ULL << 20;
    RunStatusTask(1);  // the card read: its size gives the wait
    Check(folloup::StartFormat() && folloup::Settings().format.wait_seconds == 25, "the walked card's wait: about 25 s");
    s_total_bytes = 64ULL << 30;
    Fire();  // an archive event makes the space due: read again before the card is asked
    RunStatusTask(1);
    Check(folloup::Settings().format.wait_seconds == 25, "a reading meanwhile leaves the started wait's seconds");
    DrawFrame();
    FormatOutcomeAfter(1);
    s_total_bytes = 30421ULL << 20;
    Check(s_locks == s_unlocks, "every lock is released");
}

// "Wait for the card" (the person, 2026-12-28): once the card is asked, no bound gives the format up, since a slow
// card and a stuck one look the same. The request stays started and every press held however long the card takes:
// past the bound, once the worker has let the bus go and not yet told, and once it has told and still holds the card.
// The card's own outcome ends it, told as ever.
void TestFormatSdWaitsForCard()
{
    using folloup::FormatPhase;
    CardWithNotes();
    Check(folloup::StartFormat(), "Format SD");
    DrawFrame();
    const uint32_t started = folloup::Settings().format.generation;
    const int changes = s_settings_changes;
    const auto waiting = [started]() {
        const folloup::FormatRequest &format = folloup::Settings().format;
        return format.phase == FormatPhase::kStarted && format.generation == started && s_input_held &&
               folloup::Formatting();
    };
    host_stub::g_now_us += 600LL * 1000 * 1000;  // ten minutes: five times the bound
    RunStatusTask(1);
    Check(waiting(), "the card asked, ten minutes with no outcome: not given up, presses held");
    s_formatting = false;  // the worker let the bus go and has not yet told: the window at the bound
    RunStatusTask(1);
    Check(waiting(), "the bus let go with no outcome yet: still not given up");
    s_write_busy = true;  // told, the card not yet let go
    storage_service::Tell(storage_service::OperationPhase::kSucceeded, ESP_OK);
    RunStatusTask(1);
    Check(waiting() && s_settings_changes == changes, "an outcome told with the card still held waits to end it");
    s_write_busy = false;
    RunStatusTask(1);
    const folloup::FormatRequest &format = folloup::Settings().format;
    Check(format.phase == FormatPhase::kSucceeded && format.generation == started + 1 && !format.told && !s_input_held,
          "the card let go: its outcome ends it, its generation up one, not yet told, presses act");
    folloup::MarkFormatTold();
    Check(folloup::StartFormat() && s_input_held, "Format SD again, presses held");
    DrawFrame();
    FormatOutcomeAfter(1);
    Check(s_locks == s_unlocks, "every lock is released");
}

// "It should fail and give up" (the person, 2026-12-28), for a format whose card was never asked — the wait's frame
// never whole: nothing was erased, so past its bound it is given up as failed, once, and presses act again. A frame
// after asks the card nothing, and Format SD runs again at once.
void TestFormatSdNeverAsked()
{
    using folloup::FormatPhase;
    CardWithNotes();
    const int requests = s_format_requests;
    Check(folloup::StartFormat() && s_input_held, "Format SD, presses held");
    const uint32_t started = folloup::Settings().format.generation;
    const int changes = s_settings_changes;
    host_stub::g_now_us += 119LL * 1000 * 1000;
    RunStatusTask(1);
    Check(s_input_held && folloup::Settings().format.phase == FormatPhase::kStarted,
          "119 s, the card not asked: presses held, the format runs (the bound is 3 x 25 s, at least 120 s)");
    host_stub::g_now_us += 2LL * 1000 * 1000;
    RunStatusTask(1);
    const folloup::FormatRequest &given_up = folloup::Settings().format;
    Check(given_up.phase == FormatPhase::kFailed && given_up.failure == folloup::FormatFailure::kGeneric &&
              given_up.generation == started + 1 && !given_up.told,
          "past the bound, the card never asked: given up as failed, its generation up one, not yet told");
    Check(!s_input_held && !folloup::Formatting() && s_settings_changes == changes + 1,
          "presses act again; Settings told once, with the failure");
    folloup::MarkFormatTold();
    RunStatusTask(1);
    Check(folloup::Settings().format.generation == started + 1, "given up once");
    DrawFrame();
    Check(s_format_requests == requests, "a frame after the give-up asks the card nothing");
    Check(folloup::StartFormat() && folloup::Settings().format.phase == FormatPhase::kStarted && s_input_held,
          "nothing awaited: Format SD runs again at once");
    DrawFrame();
    Check(s_format_requests == requests + 1, "the card asked");
    FormatOutcomeAfter(1);
    Check(s_locks == s_unlocks, "every lock is released");
}

// Whether Format SD's request has ended failed, and with which failure: TestFormatSdFails's scenarios share it.
using FormatFailedFn = bool (*)(folloup::FormatFailure);

// The card gone mid-format, or out between the yes and the frame, is no card; any other error is a failure.
void TestFormatSdFailsMidFormat(FormatFailedFn failed)
{
    using folloup::FormatFailure;
    const int resets = s_archive_resets;
    const int card_checks = s_card_checks;
    Check(folloup::StartFormat(), "Format SD asked");
    DrawFrame();
    s_formatting = false;
    storage_service::Tell(storage_service::OperationPhase::kFailed, ESP_ERR_NOT_FOUND);
    RunStatusTask(1);
    Check(failed(FormatFailure::kNoCard) && s_archive_resets == resets, "the card not found: no card, nothing reset");
    Check(s_card_checks == card_checks + 1, "a failed format may have wiped the card: it is checked");
    Check(!s_input_held, "presses act again with the failure");
    s_mounted = true;
    RunStatusTask(1);
    Check(folloup::StartFormat(), "the yes, the card in");
    s_mounted = false;  // taken out before the wait's frame: the card refuses, as the service does when not mounted
    s_format_answer = ESP_ERR_INVALID_STATE;
    DrawFrame();
    RunStatusTask(1);
    Check(failed(FormatFailure::kNoCard) && !s_input_held, "the card out between the yes and the frame: no card");
    s_format_answer = ESP_OK;
    s_mounted = true;
    s_card_changed = true;
    RunStatusTask(1);
    s_card_changed = false;
    Check(folloup::StartFormat(), "asked again after a failure");
    DrawFrame();
    s_formatting = false;
    storage_service::Tell(storage_service::OperationPhase::kFailed, ESP_FAIL);
    RunStatusTask(1);
    Check(failed(FormatFailure::kGeneric), "another error: a failure");
}

// A card not ready at the yes fails at once; one that refuses after the frame, or fails to queue, is ended once.
void TestFormatSdFailsAtTheYes(FormatFailedFn failed)
{
    using folloup::FormatFailure;
    using folloup::FormatPhase;
    uint32_t generation = folloup::Settings().format.generation;
    s_formatting = true;  // the card busy at the yes
    Check(folloup::StartFormat() && failed(FormatFailure::kGeneric), "a card not ready at the yes: failed at once");
    Check(folloup::Settings().format.generation == generation + 1 && !s_input_held && s_after_frame == nullptr,
          "its generation up one, no hold on presses, nothing waiting for a frame");
    s_formatting = false;
    s_format_answer = ESP_ERR_INVALID_STATE;
    generation = folloup::Settings().format.generation;
    Check(folloup::StartFormat(), "the yes, the card ready");
    DrawFrame();
    Check(folloup::Settings().format.phase == FormatPhase::kStarted, "refused after the frame: not ended on LVGL's task");
    RunStatusTask(1);
    Check(failed(FormatFailure::kGeneric) && folloup::Settings().format.generation == generation + 2 && !s_input_held,
          "the status task ends it as failed, once, and presses act again");
    s_format_answer = ESP_ERR_TIMEOUT;
    generation = folloup::Settings().format.generation;
    Check(folloup::StartFormat(), "the yes again");
    DrawFrame();
    RunStatusTask(1);
    Check(failed(FormatFailure::kGeneric) && folloup::Settings().format.generation == generation + 2,
          "not queued: ended as failed once, its own failure event not told again");
    storage_service::Tell(storage_service::OperationPhase::kFailed, ESP_ERR_TIMEOUT);  // late, from another task
    RunStatusTask(1);
    Check(folloup::Settings().format.generation == generation + 2, "an outcome with no format running ends nothing");
}

// The card out at the yes is no card at once, and with no card read Format SD asks nothing.
void TestFormatSdFailsCardOut(FormatFailedFn failed)
{
    using folloup::FormatFailure;
    s_format_answer = ESP_ERR_INVALID_STATE;
    s_mounted = false;  // taken out since Settings read it
    Check(folloup::StartFormat() && failed(FormatFailure::kNoCard), "the card out at the yes: no card, at once");
    s_format_answer = ESP_OK;
    s_card_changed = true;  // the poll finds it gone and reads the card again
    RunStatusTask(1);
    s_card_changed = false;
    const int requests = s_format_requests;
    Check(!folloup::StartFormat() && s_format_requests == requests, "with no card read, Format SD asks nothing");
    s_mounted = true;
}

// Format SD failing: the card gone mid-format is no card, as the old's mapping; any other error is a failure; a card
// not ready at the yes ends it at once with no hold on presses; one that refuses after the frame, or fails to queue,
// is ended by the status task once, and presses act again.
void TestFormatSdFails()
{
    CardWithNotes();
    using folloup::FormatFailure;
    using folloup::FormatPhase;
    const auto failed = [](FormatFailure failure) {
        const folloup::FormatRequest &format = folloup::Settings().format;
        return format.phase == FormatPhase::kFailed && format.failure == failure;
    };
    TestFormatSdFailsMidFormat(failed);
    TestFormatSdFailsAtTheYes(failed);
    TestFormatSdFailsCardOut(failed);
    Check(s_locks == s_unlocks, "every lock is released");
}

// --- Recording (slice 3) --------------------------------------------------------------------------------------------

using folloup::RecordPhase;
using folloup::RecordStart;
using folloup::RecordStop;
using folloup::RecordTag;

std::string Calls()
{
    std::string all;
    for (const std::string &call : s_session_calls) {
        all += (all.empty() ? "" : ", ") + call;
    }
    return all;
}

// A recording held to its release, the session answering the release with `phase` (and `code` for a failed check).
RecordStop HoldAndRelease(session::Phase phase, const char *code = "", uint32_t duration_ms = 3000)
{
    s_after_press_up = {};
    s_after_press_up.phase = phase;
    s_after_press_up.last_error_code = code;
    s_after_press_up.duration_ms = duration_ms;
    if (folloup::StartRecording() != RecordStart::kStarted) {
        return RecordStop::kNotRecording;
    }
    return folloup::StopRecording(9999);
}

// The release of TestRecordLive's recording: the session's check picks the sheet, a row of the sheet saves once the
// wait is on the glass, and the lists are listed again for the new row.
void TestRecordLiveSave()
{
    s_after_press_up = {};
    s_after_press_up.phase = session::Phase::kAwaitingTagSelection;
    s_after_press_up.duration_ms = 3400;
    Check(folloup::StopRecording(9999) == RecordStop::kChoose && folloup::Record().phase == RecordPhase::kChoosing,
          "an accepted clip opens the sheet");
    Check(folloup::Record().seconds == 4, "the length is the clip's own, rounded up, not the hold's");

    const int lands = s_lands;
    s_after_frame = nullptr;
    Check(folloup::SaveRecording(RecordTag::kTask) && folloup::Record().phase == RecordPhase::kSaving,
          "a row of the sheet: saving");
    Check(s_after_frame != nullptr && s_lands == lands && s_session_calls.back() == "up",
          "the card is not written until the wait is on the glass");
    const int lists = s_lists;
    DrawFrame();
    Check(s_session_calls.back() == "tag 1" && s_lands == lands + 1 && s_landed,
          "a to-do is the session's Task, index 1, and the outcome lands at once");
    Check(folloup::Record().phase == RecordPhase::kIdle && folloup::LastSavedRecording() != nullptr &&
              std::string(folloup::LastSavedRecording()) == "20261222-101500-ab12" &&
              folloup::LastSavedTag() == RecordTag::kTask,
          "saved: idle, with the archive's id and the tag");
    RunStatusTask(1);
    Check(s_lists == lists + 1, "the new row is one only a listing builds: listed again at the next poll");
}

// Holding OK records through the ported session: the hold arms and starts it, the release ends it and the session's
// check picks the sheet or the news, a row of the sheet saves once the wait is on the glass, and the lists are listed
// again for the new row (TestRecordLiveSave).
void TestRecordLive()
{
    Check(s_recorder_inits == 1 && s_session_inits == 1 && s_recording_handler != nullptr,
          "kReady starts the recorder and the session, and the capture's events reach the session");
    CardWithNotes();
    s_press_down_ok = s_long_press_ok = s_tag_saves = true;
    s_session = {};
    s_session_calls.clear();
    Check(folloup::Record().card && !folloup::Record().gemini, "a mounted card records; Gemini is off while not ready");

    // The lock screen up: the session's context says so, and its refusal (kLockScreenActive) is a hold not now.
    s_lock_screen_up = true;
    s_press_down_ok = false;
    Check(folloup::StartRecording() == RecordStart::kNotNow && s_session_context.lock_screen_active,
          "a hold over the lock screen reaches the session as lock_screen_active, and is not started");
    s_lock_screen_up = false;
    s_press_down_ok = true;
    s_session_calls.clear();

    Check(folloup::StartRecording() == RecordStart::kStarted && folloup::Record().phase == RecordPhase::kRecording,
          "the hold starts a recording");
    Check(Calls() == "down, long", "the old's press and long press, at once (" + Calls() + ")");
    Check(!s_session_context.transcription_in_flight && !s_session_context.overlay_visible &&
              !s_session_context.lock_screen_active,
          "with no transcription running the context blocks nothing");
    Check(folloup::StartRecording() == RecordStart::kNotNow && Calls() == "down, long",
          "a hold while recording asks the session nothing");
    if (s_page_write_handler != nullptr) {
        const int ok = s_cue_success, bad = s_cue_error;
        HearCues(true);
        s_page_write_handler(PageOutcome(web_portal::PageWrite::kDisconnect, web_portal::WriteResult::kDone));
        Pass();
        Check(s_cue_success == ok && s_cue_error == bad &&
                  s_cue_lines == std::vector<std::string>{"page cue: silent (recording)"},
              "a page write while recording: no sound into the clip, logged page cue: silent (recording)");
        HearCues(false);
    }
    TestRecordLiveSave();
}

// The release's other outcomes: a save the card refused, Discard, no speech, too short and an empty clip.
void TestRecordLiveOutcomes()
{
    CardWithNotes();
    s_press_down_ok = s_long_press_ok = true;
    s_session = {};
    s_tag_saves = false;
    Check(HoldAndRelease(session::Phase::kAwaitingTagSelection) == RecordStop::kChoose &&
              folloup::SaveRecording(RecordTag::kIdea),
          "another clip, saved as an idea");
    DrawFrame();
    Check(s_session_calls.back() == "tag 2" && !s_landed && folloup::Record().phase == RecordPhase::kIdle,
          "a save the card refused lands as failed, and the phase is idle");
    Check(std::string(folloup::LastSavedRecording()) == "20261222-101500-ab12", "a failed save keeps the last id");
    s_tag_saves = true;

    Check(HoldAndRelease(session::Phase::kAwaitingTagSelection) == RecordStop::kChoose && folloup::DiscardRecording(),
          "Discard");
    Check(s_session_calls.back() == "tag 3" && folloup::Record().phase == RecordPhase::kIdle,
          "Discard is the session's fourth option, and the phase is idle");

    Check(HoldAndRelease(session::Phase::kFailed, "recording_too_quiet") == RecordStop::kNoSpeech &&
              folloup::Record().phase == RecordPhase::kIdle,
          "a clip with no speech in it: No speech, the phase idle");
    Check(HoldAndRelease(session::Phase::kFailed, "recording_too_short", 400) == RecordStop::kTooShort,
          "a clip under 500 ms: too short");
    Check(HoldAndRelease(session::Phase::kSaving, "", 0) == RecordStop::kTooShort &&
              folloup::Record().phase == RecordPhase::kIdle,
          "a clip with no samples, which the session leaves Saving: too short");
}

// The holds that never record: blocked by the session, a recorder that cannot arm or start, no card, a card that is
// formatting.
void TestRecordLiveRefusals()
{
    CardWithNotes();
    s_session = {};
    s_session_calls.clear();
    s_press_down_ok = false;
    s_session.blocked_reason = session::BlockedReason::kStorageBusy;
    Check(folloup::StartRecording() == RecordStart::kNotNow && folloup::Record().phase == RecordPhase::kIdle,
          "a press the session blocks does nothing");
    s_session.blocked_reason = session::BlockedReason::kRecorderUnavailable;
    Check(folloup::StartRecording() == RecordStart::kFailed && Calls() == "down, down",
          "a recorder that cannot arm: the recording failed");
    s_press_down_ok = true;
    s_long_press_ok = false;
    const int cancels = s_recorder_cancels;
    Check(folloup::StartRecording() == RecordStart::kFailed && folloup::Record().phase == RecordPhase::kIdle,
          "a start that fails after the arm: the recording failed");
    Check(s_session_calls.back() == "up" && s_recorder_cancels == cancels + 1,
          "and the arm is undone: the release, and the capture cancelled");
    s_long_press_ok = true;

    s_session_calls.clear();
    s_mounted = false;
    Check(!folloup::Record().card && folloup::StartRecording() == RecordStart::kNotNow && s_session_calls.empty(),
          "no card: nothing starts, and the session is not asked");
    s_mounted = true;
    s_formatting = true;
    Check(!folloup::Record().card && folloup::StartRecording() == RecordStart::kNotNow,
          "a card that is formatting records nothing");
    s_formatting = false;

    Check(s_locks == s_unlocks, "every lock is released");
}

// The release's wait for a cap's event: the session answers Saving with a clip held, and the event lands after
// `s_cap_lands_after` polls of 5 ms (never when negative).
int s_cap_polls = 0;
int s_cap_lands_after = -1;
bool s_cap_poll_ticks_ok = true;
void CapPoll(TickType_t ticks)
{
    s_cap_poll_ticks_ok = s_cap_poll_ticks_ok && ticks == 5;
    if (++s_cap_polls == s_cap_lands_after) {
        s_session.phase = session::Phase::kAwaitingTagSelection;
    }
}

// The cap and the release in each other's way, a clip no sheet asked for, and Format SD beside a save.
void TestRecordRaces()
{
    CardWithNotes();
    s_press_down_ok = s_long_press_ok = s_tag_saves = true;
    s_session = {};
    host_stub::g_task_delay = CapPoll;

    s_recorder_has_clip = true;
    s_cap_polls = 0;
    s_cap_lands_after = 3;
    Check(HoldAndRelease(session::Phase::kSaving, "", 9800) == RecordStop::kChoose &&
              folloup::Record().phase == RecordPhase::kChoosing,
          "the cap took the clip just before the release: its event is waited for, and the sheet opens");
    Check(s_cap_polls == 3 && s_cap_poll_ticks_ok, "polled each 5 ms until it landed");
    Check(folloup::DiscardRecording(), "Discard");

    s_cap_polls = 0;
    s_cap_lands_after = -1;
    Check(HoldAndRelease(session::Phase::kSaving, "", 9800) == RecordStop::kTooShort && s_cap_polls == 50,
          "an event that never lands is waited for 250 ms, no longer");
    s_recorder_has_clip = false;
    s_cap_polls = 0;
    Check(HoldAndRelease(session::Phase::kSaving, "", 0) == RecordStop::kTooShort && s_cap_polls == 0,
          "an empty clip, with none held, waits for nothing");
    host_stub::g_task_delay = CountDelay;

    s_session.phase = session::Phase::kAwaitingTagSelection;  // the event landed after the release gave up
    s_session_calls.clear();
    Check(folloup::StartRecording() == RecordStart::kStarted && Calls() == "tag 3, down, long",
          "the next hold discards the clip no sheet asked for, then records");
    s_after_press_up = {};
    s_after_press_up.phase = session::Phase::kAwaitingTagSelection;
    Check(folloup::StopRecording(9999) == RecordStop::kChoose, "and its own clip opens the sheet");

    s_after_frame = nullptr;
    const uint32_t generation = folloup::Settings().format.generation;
    Check(folloup::SaveRecording(RecordTag::kNote) && s_after_frame != nullptr, "a save waits for its frame");
    Check(folloup::StartFormat() && folloup::Settings().format.phase == folloup::FormatPhase::kFailed &&
              folloup::Settings().format.generation == generation + 1 && !s_input_held,
          "Format SD confirmed while it waits is refused, and holds no press");
    const int lands = s_lands;
    DrawFrame();
    Check(s_lands == lands + 1 && s_landed && s_session_calls.back() == "tag 0",
          "the save still runs after its frame");
    Check(folloup::StartFormat() && folloup::Settings().format.phase == folloup::FormatPhase::kStarted && s_input_held,
          "once the save has run, Format SD starts again");
    s_after_frame = nullptr;  // the format's request is left unasked: the test ends here
    Check(s_locks == s_unlocks, "every lock is released");
}

// --- Transcription (slice 5) ----------------------------------------------------------------------------------------

using folloup::FollowupBody;
using folloup::TranscribeFailure;
using folloup::TranscribePhase;

// The transcription's task ends it: the end is handed to LVGL, whose next pass lands it.
void TranscriptionEnds(const char *transcript, const char *code = "", int http = 200)
{
    s_ts_in_flight = false;
    transcription_service::Event event;
    event.snapshot.initialized = true;
    event.snapshot.request_in_flight = false;
    event.snapshot.last_http_status = http;
    event.snapshot.last_transcript = transcript;
    event.snapshot.last_error_code = code;
    s_ts_handler(event, nullptr);
    Check(s_async != nullptr, "the transcription's end is handed to LVGL's pass");
    Pass();
}

const folloup::IdeaItem *Idea(const char *id)
{
    const folloup::IdeasData &deck = folloup::Ideas();
    for (int i = 0; i < deck.count; ++i) {
        if (std::string(deck.items[i].recording_id) == id) {
            return &deck.items[i];
        }
    }
    return nullptr;
}

// Vibe check's Transcribe on the device: refused while Gemini is not ready, then the session's start, the rows saying
// "Transcribing…" through a listing, and the transcript in place in every list, its own event costing no listing.
void TestTranscribeIdea()
{
    using IW = folloup::IdeaWords;
    Check(s_ts_inits == 1 && s_ts_handler != nullptr, "kReady starts the transcription service and hears its events");
    CardWithIdeas();
    static int screen;
    s_vibe_screen = {reinterpret_cast<lv_obj_t *>(&screen), true, false, 0};
    folloup::BeginIdeas();
    const std::string shown = ShownIdea();
    Check(!folloup::Ideas().wifi && !folloup::Ideas().gemini && !folloup::StartTranscribe(shown.c_str()) &&
              s_archived.empty(),
          "with no Wi-Fi and Gemini not ready, Transcribe starts nothing");
    s_gemini_network = true;
    Check(folloup::Ideas().wifi && !folloup::Ideas().gemini && !folloup::StartTranscribe(shown.c_str()),
          "Wi-Fi joined, Gemini not ready: the box says which, and nothing starts");
    s_gemini_ready = true;
    Check(folloup::Ideas().gemini && Idea(shown.c_str())->words_state == IW::kNone, "both: the idea on show is audio only");

    const int draws = s_vibe_screen.draws;
    // The deck's own string, as the screen passes it: the start changes the lists under it.
    Check(folloup::StartTranscribe(folloup::Ideas().items[folloup::Ideas().shown].recording_id) &&
              s_archived.size() == 1 && s_archived.back() == shown,
          "Transcribe starts the session's archived transcription of the idea on show");
    Check(folloup::Ideas().transcribe.phase == TranscribePhase::kStarted &&
              std::string(folloup::Ideas().transcribe.recording_id) == shown &&
              Idea(shown.c_str())->words_state == IW::kPending,
          "the request runs, and the idea says Transcribing…");
    Check(Row(folloup::Notes().list, shown.c_str())->body == FollowupBody::kTranscribing && s_vibe_screen.draws > draws,
          "Notes' row says so too, and Vibe check on top is drawn");
    Check(folloup::TranscriptionRunning(), "a transcription runs, so a hold is refused");
    const std::string other = folloup::Ideas().items[folloup::Ideas().shown == 0 ? 1 : 0].recording_id;
    Check(!folloup::StartTranscribe(other.c_str()) && s_archived.size() == 1, "one at a time: another idea waits");

    const int lists = s_lists;
    Fire();  // another change on the card: listed again while it runs
    RunStatusTask(1);
    Check(s_lists == lists + 1 && Row(folloup::Notes().list, shown.c_str())->body == FollowupBody::kTranscribing,
          "a listing while it runs keeps the row's mark");

    TranscriptionEnds("Pick up the print from the market.");
    Check(!s_transcribed.empty() && s_transcribed.back() == shown, "its end writes the transcript to the card");
    Check(folloup::Ideas().transcribe.phase == TranscribePhase::kSucceeded && !folloup::Ideas().transcribe.told &&
              Idea(shown.c_str())->words_state == IW::kTranscript &&
              std::string(Idea(shown.c_str())->words) == "Pick up the print from the market.",
          "Vibe check's request lands, the idea with its words");
    const folloup::FollowupItem *row = Row(folloup::Notes().list, shown.c_str());
    Check(row->body == FollowupBody::kTranscript && !row->audio_only &&
              std::string(row->words) == "Pick up the print from the market.",
          "Notes' row has the words in place, the audio glyph gone");
    Check(!folloup::TranscriptionRunning(), "nothing runs now");
    const int after = s_lists;
    RunStatusTask(1);
    Check(s_lists == after + 1, "a transcript saved lists the card again, so the summaries' sources count it");
    folloup::MarkTranscribeTold();
}

// Details' Transcribe on a Follow-ups recording: Google's limit lands as kLimit with the mark cleared and nothing
// written; a second start lands the words, which Details takes from the live lists.
void TestTranscribeDetails()
{
    CardWithFollowups();
    Boot();
    static int screen;
    s_details_root = reinterpret_cast<lv_obj_t *>(&screen);
    s_active_screen = s_details_root;
    s_gemini_ready = false;
    Check(folloup::OpenDetails("rec_a") && !folloup::Details().gemini && !folloup::StartDetailsTranscription(),
          "Gemini not ready: Details' Transcribe starts nothing");
    s_gemini_ready = s_gemini_network = true;
    Check(folloup::Details().gemini && !folloup::Details().item.has_transcript, "Gemini ready: an audio-only recording");
    const size_t started = s_archived.size();
    Check(folloup::StartDetailsTranscription() && s_archived.size() == started + 1 && s_archived.back() == "rec_a",
          "Transcribe starts the session's archived transcription");
    Check(folloup::Details().transcribe.phase == TranscribePhase::kStarted &&
              Row(folloup::Followups(), "rec_a")->body == FollowupBody::kTranscribing,
          "Details' own request runs, and Follow-ups' row says Transcribing…");

    const size_t written = s_transcribed.size();
    const int applies = s_details_applies;
    TranscriptionEnds("", "RESOURCE_EXHAUSTED", 429);
    Check(folloup::Details().transcribe.phase == TranscribePhase::kFailed &&
              folloup::Details().transcribe.failure == TranscribeFailure::kLimit,
          "Google's RESOURCE_EXHAUSTED lands as Gemini's limit");
    Check(s_transcribed.size() == written && Row(folloup::Followups(), "rec_a")->body == FollowupBody::kNone &&
              s_details_applies > applies && !folloup::Details().item.has_transcript,
          "nothing written, the row audio only again, Details on top drawn");
    folloup::MarkDetailsTold();

    Check(folloup::StartDetailsTranscription(), "Transcribe again");
    TranscriptionEnds("Call the bank about the card limit.");
    Check(folloup::Details().transcribe.phase == TranscribePhase::kSucceeded && folloup::Details().item.has_transcript &&
              std::string(folloup::Details().item.words) == "Call the bank about the card limit." &&
              s_details_drawn_words == "Call the bank about the card limit.",
          "the words land in Details from the live lists, and it is drawn with them");
    Check(std::string(Row(folloup::Followups(), "rec_a")->words) == "Call the bank about the card limit.",
          "Follow-ups' row has them too");
    folloup::MarkDetailsTold();
    s_details_root = nullptr;
    s_active_screen = nullptr;
}

// The words a recording shows whole are the card's, read as it is shown (FOLLOUP_UI_PORT §19, Whole words): Details'
// Open and a transcript landing in it, the Sticky's follow-up, and Vibe check's idea on show, the list's words, which
// stand for the index's, kept when the card cannot give them; an audio-only recording reads nothing.

// The follow-ups' card with rec_c, yesterday's, transcribed: the index holds "Call the vet", the card more.
void CardWithWholeWords()
{
    CardWithFollowups();
    s_listing[2].snippet = "Call the vet";
    s_listing[2].metadata.has_transcript = true;
    s_card_words = {{"rec_c", "Call the vet about the dog's shots on Friday"}};
    s_words_fail = false;
    Boot();
    s_words_reads.clear();
}

void TestWholeWordsDetails()
{
    CardWithWholeWords();
    Check(folloup::OpenDetails("rec_c") &&
              std::string(folloup::Details().item.words) == "Call the vet about the dog's shots on Friday" &&
              s_words_reads == std::vector<std::string>{"rec_c"},
          "Details opens on the card's whole words, read once");
    Check(std::string(Row(folloup::Followups(), "rec_c")->words) == "Call the vet",
          "Follow-ups' row keeps the list's words");
    Check(folloup::OpenDetails("rec_a") && !folloup::Details().item.has_transcript && s_words_reads.size() == 1,
          "an audio-only recording: Details reads nothing");
    s_words_fail = true;
    Check(folloup::OpenDetails("rec_c") && std::string(folloup::Details().item.words) == "Call the vet" &&
              s_words_reads.size() == 2,
          "the card cannot give them: Details shows the list's words");
    s_words_fail = false;
    s_card_words.clear();
}

// The Sticky: rec_a today, audio only, then rec_c.
void TestWholeWordsSticky()
{
    CardWithWholeWords();
    const folloup::StickyData &sticky = folloup::Sticky();
    Check(sticky.count == 2 && std::string(sticky.items[1].words) == "Call the vet", "the Sticky's own words, the list's");
    const char *whole = folloup::StickyTranscript(1);
    Check(whole != nullptr && std::string(whole) == "Call the vet about the dog's shots on Friday" &&
              s_words_reads == std::vector<std::string>{"rec_c"},
          "the Sticky's follow-up shown: the card's whole words");
    Check(folloup::StickyTranscript(1) != nullptr && s_words_reads.size() == 1, "shown again: not read again");
    Check(folloup::StickyTranscript(0) == nullptr && folloup::StickyTranscript(2) == nullptr && s_words_reads.size() == 1,
          "audio only, or no follow-up there: nothing read");
    folloup::Sticky();
    Check(folloup::StickyTranscript(1) != nullptr && s_words_reads.size() == 2, "the Sticky opened again: read again");
    s_card_words.clear();
}

// A transcript landing in Details: the card's words, just written.
void TestWholeWordsLanding()
{
    CardWithWholeWords();
    static int screen;
    s_details_root = reinterpret_cast<lv_obj_t *>(&screen);
    s_active_screen = s_details_root;
    s_gemini_ready = s_gemini_network = true;
    Check(folloup::OpenDetails("rec_a") && folloup::StartDetailsTranscription(), "Transcribe on the audio-only to-do");
    const std::string whole = "Buy milk, eggs and bread, and ask at the counter whether the rye loaf can be kept for Friday.";
    s_card_words["rec_a"] = whole;
    s_words_reads.clear();
    TranscriptionEnds(whole.c_str());
    Check(folloup::Details().item.has_transcript && std::string(folloup::Details().item.words) == whole &&
              s_details_drawn_words == whole && !s_words_reads.empty() && s_words_reads.back() == "rec_a",
          "the words land in Details from the card, and it is drawn with them");
    Check(std::string(Row(folloup::Followups(), "rec_a")->words) == archive::SnippetOf(whole),
          "and its row takes the snippet the next listing gives, so that listing changes nothing");
    folloup::MarkDetailsTold();
    s_details_root = nullptr;
    s_active_screen = nullptr;
    s_card_words.clear();
    s_gemini_ready = s_gemini_network = false;
}

// Vibe check: the idea on show carries the card's words.
void TestWholeWordsVibe()
{
    CardWithIdeas();
    for (archive::RecordingEntry &entry : s_listing) {
        if (entry.recording_id.rfind("rec_i", 0) == 0) {
            entry.snippet = "An idea";
            entry.metadata.has_transcript = true;
            s_card_words[entry.recording_id] = "The whole of " + entry.recording_id;
        }
    }
    Boot();
    s_words_reads.clear();
    folloup::BeginIdeas();
    const std::string shown = ShownIdea();
    Check(!shown.empty() && std::string(folloup::Ideas().items[folloup::Ideas().shown].words) == "The whole of " + shown &&
              s_words_reads == std::vector<std::string>{shown},
          "Vibe check opens on the idea's whole words from the card");
    Check(folloup::ShowAnotherIdea() &&
              std::string(folloup::Ideas().items[folloup::Ideas().shown].words) == "The whole of " + ShownIdea() &&
              s_words_reads.size() == 2,
          "Refresh: the next idea's whole words");
    s_card_words.clear();
    s_words_reads.clear();
    s_gemini_ready = s_gemini_network = false;
}

// Details opened from Notes on a live note: its Transcribe is Notes' request, landed as Notes' with the list due to
// draw it (FOLLOUP_UI_PORT §13); the next Open, from no list, is Details' own; and the Gemini star changing draws
// Details on top again, so Transcribe follows it.
void TestTranscribeDetailsFromNotes()
{
    CardWithNotes();
    static int screen;
    s_details_root = reinterpret_cast<lv_obj_t *>(&screen);
    s_active_screen = s_details_root;
    s_gemini_ready = s_gemini_network = true;
    folloup::OpenDetailsFrom(folloup::DetailsFrom::kNotes);
    Check(folloup::OpenDetails("rec_n") && !folloup::Details().item.has_transcript, "Details opens from Notes on an audio-only note");
    Check(folloup::StartDetailsTranscription() && folloup::RunningTranscription() == folloup::TranscribeOwner::kNotes &&
              folloup::Notes().transcribe.phase == TranscribePhase::kStarted && !folloup::Notes().transcribe.after_save &&
              folloup::Details().transcribe.generation == folloup::Notes().transcribe.generation,
          "Transcribe starts Notes' request, no save's, and Details shows it");
    s_notes_screen.on_top = false;  // Details covers it
    s_notes_screen.stale = false;
    const int applies = s_details_applies;
    TranscriptionEnds("");
    Check(folloup::Notes().transcribe.phase == TranscribePhase::kFailed && folloup::Notes().transcribe.failure == TranscribeFailure::kGeneric &&
              s_notes_screen.stale && s_details_applies > applies && folloup::Details().transcribe.phase == TranscribePhase::kFailed,
          "its end lands as Notes': the list due to draw it, and Details on top drawn with it");
    folloup::MarkDetailsTold();
    Check(folloup::Notes().transcribe.told, "told on Details, it is told for Notes too");
    Check(folloup::OpenDetails("rec_n") && folloup::StartDetailsTranscription() && folloup::RunningTranscription() == folloup::TranscribeOwner::kDetails,
          "opened again from no list: Details' own request");
    TranscriptionEnds("Order the compost.");
    folloup::MarkDetailsTold();
    const int before = s_details_applies;
    if (s_gemini_bar != nullptr) {
        s_gemini_ready = false;
        s_gemini_bar(false);
        Check(s_details_applies == before + 1 && !folloup::Details().gemini, "the star going off draws Details on top again, Gemini not ready");
        s_gemini_ready = true;
        s_gemini_bar(true);
        Check(s_details_applies == before + 2 && folloup::Details().gemini, "and coming back draws it again");
    }
    s_active_screen = nullptr;
    if (s_gemini_bar != nullptr) {
        s_gemini_bar(false);
        Check(s_details_applies == before + 2, "Details not on top is not drawn");
        s_gemini_bar(true);
    }
    s_details_root = nullptr;
}

// A note saved with Gemini ready: the session starts its transcription, the model's request is Notes', after the
// save, the row joins at the next listing already marked, and the end lands through Record.
void TestTranscribeAfterSave()
{
    CardWithNotes();
    s_gemini_ready = s_gemini_network = true;
    s_press_down_ok = s_long_press_ok = s_tag_saves = true;
    s_tag_transcribes = true;
    s_session = {};
    Check(folloup::Record().gemini, "Record's Gemini is ready");
    Check(HoldAndRelease(session::Phase::kAwaitingTagSelection) == RecordStop::kChoose &&
              folloup::SaveRecording(RecordTag::kNote),
          "a note recorded and saved");
    DrawFrame();
    const folloup::TranscribeRequest *req = folloup::RecordTranscription();
    Check(req != nullptr && req->phase == TranscribePhase::kStarted && req->after_save &&
              std::string(req->recording_id) == "20261222-101500-ab12",
          "the save started its transcription: Notes' request, after the save");
    Check(folloup::TranscriptionRunning(), "and a hold is refused while it runs");

    archive::RecordingEntry saved = Recording("20261222-101500-ab12", 1795960000, "2026-11-29", false);
    saved.metadata.tag = archive::RecordingTag::kNote;
    saved.metadata.follow_up = false;
    s_listing.push_back(saved);
    RunStatusTask(1);
    Check(Row(folloup::Notes().list, "20261222-101500-ab12") != nullptr &&
              Row(folloup::Notes().list, "20261222-101500-ab12")->body == FollowupBody::kTranscribing,
          "the saved row joins at the next listing, saying Transcribing…");

    const int lands = s_record_transcription_lands;
    TranscriptionEnds("Order the compost.");
    Check(s_record_transcription_lands == lands + 1 && folloup::RecordTranscription()->phase == TranscribePhase::kSucceeded,
          "the end lands through Record, which tells it on the screen on top");
    Check(std::string(Row(folloup::Notes().list, "20261222-101500-ab12")->words) == "Order the compost.",
          "the row has its words");
    folloup::MarkRecordTold();
    s_tag_transcribes = false;
}

// Events the session is not waiting on are dropped, and a start the session refuses changes nothing.
void TestTranscribeStale()
{
    CardWithIdeas();
    s_gemini_ready = s_gemini_network = true;
    folloup::BeginIdeas();
    s_session = {};
    s_session.phase = session::Phase::kFailed;
    const int events = s_ts_events;
    TranscriptionEnds("Stray words.");
    Check(s_ts_events == events, "an end with no transcription running is dropped before the session");

    s_archived_ok = false;
    const std::string shown = ShownIdea();
    Check(!folloup::StartTranscribe(shown.c_str()) && folloup::Ideas().transcribe.phase != TranscribePhase::kStarted &&
              Row(folloup::Notes().list, shown.c_str())->body == FollowupBody::kNone,
          "a start the session refuses: no request, no mark");
    s_archived_ok = true;

    // An end that lands after another request began is that request's no longer.
    Check(folloup::StartTranscribe(shown.c_str()), "a start");
    s_ts_in_flight = false;
    transcription_service::Event event;
    s_ts_handler(event, nullptr);
    s_ts_in_flight = true;  // a later request runs by the time the pass lands it
    Pass();
    Check(folloup::Ideas().transcribe.phase == TranscribePhase::kStarted && s_ts_events == events,
          "an end that lands while the service runs a request is dropped");
    TranscriptionEnds("The last words.");
    folloup::MarkTranscribeTold();
    s_gemini_ready = s_gemini_network = false;
}

// --- Summaries (slice 5 part 3) --------------------------------------------------------------------------------------

using folloup::SummaryFailure;
using folloup::SummaryKind;
using folloup::SummaryPhase;
using ServicePhase = summary_service::RequestPhase;

// The summary service tells a state; LVGL's next pass lands it. `notes` and `todos` are the summaries it holds, nullptr
// for none; the request is the notes' unless `todos_asked`.
void SummaryNews(uint32_t generation, ServicePhase phase, const char *notes, const char *todos, const char *code = "",
                 bool todos_asked = false, uint32_t sequence = 0)
{
    static uint32_t told = 0;  // the service numbers each event it tells; 0 here means the next number
    summary_service::Event event;
    event.sequence = sequence != 0 ? sequence : ++told;
    event.snapshot.initialized = true;
    event.snapshot.notes = {notes != nullptr, notes != nullptr ? notes : "", {}};
    event.snapshot.todos = {todos != nullptr, todos != nullptr ? todos : "", {}};
    event.snapshot.request.in_flight = phase == ServicePhase::kStarted;
    event.snapshot.request.kind = todos_asked ? summary_service::SummaryKind::kTodos : summary_service::SummaryKind::kNotes;
    event.snapshot.request.phase = phase;
    event.snapshot.request.error_code = code;
    event.snapshot.request_generation = generation;
    s_ss_handler(event, nullptr);
    Check(s_async != nullptr, "the summary's news is handed to LVGL's pass");
    Pass();
}

bool NotesSay(const char *words)
{
    const char *text = folloup::Summary().notes.text;
    return words == nullptr ? text == nullptr : text != nullptr && std::string(text) == words;
}

// The card's summaries at kReady, the sources a listing counts, and Summarize refused with no Wi-Fi or Gemini.
void TestSummaryRead()
{
    Check(s_ss_inits == 1 && s_ss_handler != nullptr, "kReady starts the summary service and hears its events");
    s_gemini_ready = s_gemini_network = false;
    SummaryNews(0, ServicePhase::kIdle, "The card's summary.", nullptr);
    Check(NotesSay("The card's summary.") && folloup::Summary().todos.text == nullptr,
          "the summaries kept on the card reach Summary, a kind with none says none");
    Check(folloup::Summary().request.phase == SummaryPhase::kIdle, "the card's read lands no outcome");
    SummaryNews(0, ServicePhase::kIdle, "The card's summary.", nullptr);  // the second told, so the first is older
    SummaryNews(0, ServicePhase::kIdle, "An older summary.", nullptr, "", false, 1);
    Check(NotesSay("The card's summary."), "an event older than one landed is dropped, its words with it");
    CardWithNotes();
    s_listing[0].snippet = "A to-do's words.";
    s_listing.back().snippet = "An idea's words.";
    Boot();
    Check(folloup::Summary().notes.sources == 1 && folloup::Summary().todos.sources == 1,
          "the boot listing counts the transcribed notes and to-dos that would feed each summary");
    Check(folloup::Summary().card && !folloup::Summary().wifi && !folloup::Summary().gemini &&
              !folloup::RequestSummary(SummaryKind::kNotes) && s_ss_requests.empty(),
          "with no Wi-Fi and Gemini not ready, Summarize asks the service nothing");
    s_mounted = false;
    Boot();
    Check(!folloup::Summary().card && folloup::Summary().notes.sources == -1 && folloup::Summary().todos.sources == -1,
          "with no card, the card is gone from Summary and the sources are unknown");
    s_mounted = true;
    const int refreshes = s_ss_refreshes;
    s_card_changed = true;
    RunStatusTask(1);
    s_card_changed = false;
    Check(s_ss_refreshes == refreshes + 1, "a card put in or taken out reads its summaries again");
    s_unseen_card = 7;
    RunStatusTask(2);
    Check(s_ss_refreshes == refreshes + 2, "a card found to be one not seen before reads them again, once");
    s_unseen_card = 0;
    recording_archive_service::s_index_stands = false;
    RunStatusTask(2);
    Check(s_ss_refreshes == refreshes + 2, "nothing is read while the index does not stand, as during a format");
    recording_archive_service::s_index_stands = true;
    RunStatusTask(2);
    Check(s_ss_refreshes == refreshes + 3, "and Scan files listing the card reads them again, once");
}

// The cards told of are read back at the boot, so a card not seen before is told of once, not at every boot.
void TestToldCardAtBoot()
{
    s_unseen_card = s_told_card = 7;
    Boot();
    Check(!folloup::UnseenCard(), "a card told of before the restart is not told again");
    s_unseen_card = 8;
    Check(folloup::UnseenCard(), "another card is");
    s_unseen_card = s_told_card = 0;
    Boot();
}

// Summarize on the device: the service asked, the start's news landing nothing, the outcome landed once and drawn with
// Summary on top, Google's limit, none to summarize counted again, and a request the service cannot start.
void TestSummaryRequest()
{
    s_gemini_ready = s_gemini_network = true;
    static int screen;
    s_summary_root = s_active_screen = reinterpret_cast<lv_obj_t *>(&screen);
    Check(folloup::RequestSummary(SummaryKind::kNotes) && s_ss_requests.size() == 1 &&
              s_ss_requests.back() == summary_service::SummaryKind::kNotes &&
              folloup::Summary().request.phase == SummaryPhase::kStarted,
          "Summarize asks the service for the notes' summary, and the request starts");
    const uint32_t generation = folloup::Summary().request.generation;
    const int before_start = s_summary_applies;
    SummaryNews(1, ServicePhase::kStarted, "The card's summary.", nullptr);
    Check(folloup::Summary().request.phase == SummaryPhase::kStarted && s_summary_applies == before_start,
          "the start's news lands no outcome, and with the same words draws nothing, so a reader keeps their page");
    const int applies = s_summary_applies;
    SummaryNews(2, ServicePhase::kSucceeded, "A new summary.", nullptr);
    Check(folloup::Summary().request.phase == SummaryPhase::kSucceeded &&
              folloup::Summary().request.generation == generation + 1 && !folloup::Summary().request.told &&
              NotesSay("A new summary.") && s_summary_applies == applies + 1,
          "the outcome lands once on LVGL's task: the new summary in Summary, which is drawn");
    folloup::MarkSummaryTold();
    SummaryNews(2, ServicePhase::kSucceeded, "A new summary.", nullptr);
    Check(folloup::Summary().request.told && folloup::Summary().request.generation == generation + 1,
          "news of an outcome already landed lands nothing again");

    Check(folloup::RequestSummary(SummaryKind::kTodos), "the to-dos' summary asked");
    SummaryNews(2, ServicePhase::kSucceeded, "A new summary.", nullptr);
    Check(folloup::Summary().request.phase == SummaryPhase::kStarted,
          "the last outcome told again, as a card's read tells it, does not end the request just asked");
    SummaryNews(4, ServicePhase::kFailed, "A new summary.", nullptr, "RESOURCE_EXHAUSTED", true);
    Check(folloup::Summary().request.phase == SummaryPhase::kFailed &&
              folloup::Summary().request.failure == SummaryFailure::kLimit && NotesSay("A new summary."),
          "Google's limit is the Gemini-limit failure, and the summaries stay");

    const int lists = s_lists;
    Check(folloup::RequestSummary(SummaryKind::kNotes), "the notes' asked again");
    SummaryNews(6, ServicePhase::kFailed, "A new summary.", nullptr, "no_summary_source");
    Check(folloup::Summary().request.failure == SummaryFailure::kGeneric, "none to summarize is a failure");
    RunStatusTask(1);
    Check(s_lists == lists + 1, "and the card is listed again, so the sources are counted again");
}

// The leaving that Ok on "Shut down device?" runs (power_off has held every press already): on the poll the RTC cleared, the panel
// asleep and the latch released on battery, or soft-off on USB; a card write is waited out, at most 10 s (FOLLOUP_UI_PORT §19).
// The stand-ins return from both, so each run ends in the fall-through.
void Leave()
{
    s_leave_steps.clear();
    s_input_held = false;
    s_leaving->leave();
}

void TestPowerOff()
{
    host_stub::g_task_delay = [](TickType_t) {};  // the buzzer's settle before sleep: no status task here
    Check(s_leaving != nullptr && s_leaving->busy != nullptr && s_leaving->leave != nullptr, "Install hands power-off the device's leaving");
    s_write_busy = true;
    Check(s_leaving->busy(), "a card write is busy");
    s_write_busy = false;
    s_formatting = true;
    Check(s_leaving->busy(), "and so is a format");
    s_formatting = false;
    Check(!s_leaving->busy(), "and nothing else");

    s_usb = false;
    Leave();
    Check(!s_input_held && s_timer_cb != nullptr && s_leave_steps.empty(),
          "the leaving waits for LVGL's poll, and holds no input itself: power_off did at Ok");
    s_timer_cb(nullptr);
    Check(s_timer_cb == nullptr, "the poll runs once with no write");
    Check(s_leave_steps == "silence copy rtc panel silence power-off rtc sleep failed ",
          "on battery: the index's copy written while the rail is up, the RTC cleared, the panel asleep, the latch released; the rail stays, so the RTC cleared again, soft-off, "
          "and a board still running gets its keys back (" + s_leave_steps + ")");

    s_usb = true;
    recording_archive_service::s_flush_ok = false;
    Leave();
    s_timer_cb(nullptr);
    recording_archive_service::s_flush_ok = true;
    Check(s_leave_steps == "silence copy rtc panel silence sleep failed ",
          "on USB: soft-off, no latch released, and a copy that does not write holds nothing up (" + s_leave_steps + ")");

    s_write_busy = true;
    Leave();
    s_timer_cb(nullptr);
    Check(s_timer_cb != nullptr && s_leave_steps.empty(), "a card write is waited out");
    s_write_busy = false;
    s_timer_cb(nullptr);
    Check(s_timer_cb == nullptr && !s_leave_steps.empty(), "and the board leaves once it ends");

    s_write_busy = true;
    Leave();
    for (int i = 0; i < 200 && s_timer_cb != nullptr; ++i) {
        s_timer_cb(nullptr);
    }
    Check(s_timer_cb != nullptr && s_leave_steps.empty(), "for 10 s of polls");
    s_timer_cb(nullptr);
    Check(s_timer_cb == nullptr && !s_leave_steps.empty(), "and then the board leaves anyway");
    s_write_busy = false;
    s_usb = false;
    s_input_held = false;
    host_stub::g_task_delay = CountDelay;
}

// A request never started, refused at once or told by the service, and Summary drawn again only on top.
void TestSummaryNotStartedAndLinks()
{
    s_ss_request_ok = false;
    Check(folloup::RequestSummary(SummaryKind::kNotes) && folloup::Summary().request.phase == SummaryPhase::kFailed &&
              folloup::Summary().request.failure == SummaryFailure::kNotStarted,
          "a request the service cannot start ends at once, as not started");
    s_ss_request_ok = true;
    Check(folloup::RequestSummary(SummaryKind::kNotes), "the notes' asked once more");
    SummaryNews(8, ServicePhase::kFailed, "A new summary.", nullptr, "task_start_failed");
    Check(folloup::Summary().request.failure == SummaryFailure::kNotStarted,
          "a request whose task would not start, told by the service, is not started too");
    const int drawn = s_summary_applies;
    s_wifi_bar(widgets::WifiState::kNotConnected);
    Check(s_summary_applies == drawn + 1, "Wi-Fi changing redraws Summary on top, so its cause shows");
    folloup::live_summary::LinkChanged();
    folloup::live_summary::SetSources(folloup::Summary().notes.sources, folloup::Summary().todos.sources);
    Check(s_summary_applies == drawn + 2, "a link told changed draws Summary, the same sources told again do not");
    s_active_screen = nullptr;
    s_wifi_bar(widgets::WifiState::kConnected);
    Check(s_summary_applies == drawn + 2, "and draws nothing with Summary under another screen");
    s_summary_root = nullptr;
    s_gemini_ready = s_gemini_network = false;
    Check(s_locks == s_unlocks, "every lock is released");
}

// Follow-ups, Notes, To-dos and the screens their rows open, as the lists fill at boot and change.
void TestLists()
{
    TestFollowupsAtBoot();
    TestFollowupsWrites();
    TestFollowupsRelisted();
    TestFollowupsRetriedAndCovered();
    TestFollowupsOtherChanges();
    TestFollowupsDetails();
    TestNotesAndTodosAtBoot();
    TestPageTime();
    TestPageCue();
    TestPageLanguage();
    TestNotesWrites();
    TestFollowUpAfterLanguageChange();
    TestNotesRefusedAndDeleted();
    TestTodosWrites();
    TestSticky();
    TestVibe();
    TestVibeListed();
}

int main()
{
    host_stub::g_task_create = NoteTask;
    host_stub::g_task_delay = CountDelay;
    folloup::live_model::Install();
    TestNoTables();
    TestHomeFromTheArchive();
    TestCharging();
    TestWelcomeFlag();
    TestWelcomeWords();
    TestArchiveEvents();
    TestStatusTask();
    TestUsbBolt();
    TestClockAtBoot();
    TestTimeSave();
    TestTimeSaveRefused();
    TestTimeSyncAsked();
    TestTimeSyncLands();
    TestMinuteTick();
    TestConsoleClock();
    TestLists();
    TestSettingsStorage();
    TestFormatSd();
    TestFormatSdWait();
    TestFormatSdWaitsForCard();
    TestFormatSdNeverAsked();
    TestFormatSdFails();
    TestRecordLive();
    TestRecordLiveOutcomes();
    TestRecordLiveRefusals();
    TestRecordRaces();
    TestTranscribeIdea();
    TestTranscribeDetails();
    TestWholeWordsDetails();
    TestWholeWordsSticky();
    TestWholeWordsLanding();
    TestWholeWordsVibe();
    TestTranscribeDetailsFromNotes();
    TestTranscribeAfterSave();
    TestTranscribeStale();
    TestSummaryRead();
    TestToldCardAtBoot();
    TestSummaryRequest();
    TestSummaryNotStartedAndLinks();
    TestPowerOff();
    std::printf("live model test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
