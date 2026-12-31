// The world the live model reads on the computer (world.h): each service's stand-in answers from the fields a screen
// test sets, as the service's own does, and Boot() runs the live model's own steps over them through app_hooks.

#include "world.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <utility>

#include "app_hooks.h"
#include "board.h"
#include "devices.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "nvs.h"
#include "recording_service.h"
#include "timezone_service.h"
#include "transcription_service.h"
#include "web_portal.h"
#include "../../../components/folloup/live_model.h"

namespace world {

bool mounted, card_changed, write_ok, write_busy, formatting, stats_ok;
std::vector<archive::RecordingEntry> listing;
std::map<std::string, std::string> card_words;
bool words_read_ok;
std::vector<std::string> words_reads;
esp_err_t list_status, format_answer;
int save_fails_at, used_percent;
uint64_t free_bytes, total_bytes;
archive::Snapshot counts;
bool clock_valid, clock_write_ok, sync_ok, gauge, usb, onboarded_stored;
std::tm now;
int zone, percent, current_ma;
esp_err_t battery_err;
uint8_t onboarded_value;
bool arch_mark_stored;
uint8_t arch_mark_value;
int voice_reads;
bool index_stands, archive_starts;
int archive_started, checks_asked;
uint64_t unseen_card;
bool scan_starts;
int scans_started, scan_stops;
recording_session_service::Snapshot session;
bool press_down_ok, long_press_ok, tag_saves, transcription_in_flight, gemini_ready, gemini_network;
bool gemini_configured, gemini_refused;
uint32_t gemini_stores;
std::string gemini_status;
bool summary_request_ok;
bool tag_writes_card, tag_transcribes;
std::string transcribing_id;
summary_service::Snapshot summaries;
wifi_service::UiState wifi;
wifi_service::ScanSnapshot scan;
bool wifi_accept, wifi_erase_ok;
uint8_t mac[6];
char ap_password[13];
bool board_up_only = false;

namespace {
// What the live model handed the services, and the tasks it started.
archive::EventHandler s_archive_handler = nullptr;
void *s_archive_context = nullptr;
storage_service::EventHandler s_storage_handler = nullptr;
summary_service::EventHandler s_summary_handler = nullptr;
wifi_service::EventHandler s_wifi_handler = nullptr;
gemini_service::EventHandler s_gemini_handler = nullptr;
transcription_service::EventHandler s_transcription_handler = nullptr;
timezone_service::SyncHandler s_sync_handler = nullptr;
web_portal::WriteHandler s_page_write_handler = nullptr;
void (*s_status_task)(void *) = nullptr;
void (*s_after_frame)() = nullptr;
bool s_installed = false;
bool s_ready = false;
int s_saves = 0;
struct StopTask {};
archive::ArchiveHandler s_move_handler = nullptr;  // the Archive under way: whom it tells, and its counts
void *s_move_context = nullptr;
int s_moved = 0, s_to_move = 0;
archive::ScanHandler s_scan_handler = nullptr;  // the scan under way: whom it tells
void *s_scan_context = nullptr;
bool s_check_untold = false;           // a check asked for that TakeCheckAsked has not yet told
std::vector<uint8_t> s_cards_told;     // NVS's app_state/scan_told; empty with none kept

// The movable recordings' ids, oldest first: those past the newest kKeptRecordings that Archive lets go.
std::vector<std::string> Movable()
{
    std::vector<const archive::RecordingEntry *> order;
    for (const archive::RecordingEntry &entry : listing) {
        order.push_back(&entry);
    }
    std::sort(order.begin(), order.end(), [](const archive::RecordingEntry *a, const archive::RecordingEntry *b) {
        return archive::Newer(a->metadata, a->recording_id.c_str(), b->metadata, b->recording_id.c_str());
    });
    std::vector<std::string> ids;
    for (size_t i = order.size(); i > archive::kKeptRecordings; --i) {
        if (archive::Archivable(order[i - 1]->metadata)) {
            ids.push_back(order[i - 1]->recording_id);
        }
    }
    return ids;
}

void Move(int count)
{
    for (const std::string &id : Movable()) {
        if (count-- <= 0) {
            break;
        }
        std::erase_if(listing, [&id](const archive::RecordingEntry &entry) { return entry.recording_id == id; });
        ++s_moved;
    }
}

void Tell()
{
    if (s_archive_handler != nullptr) {
        archive::Event event;
        event.snapshot = counts;
        s_archive_handler(event, s_archive_context);
    }
}

// Counted again and told, as the archive counts and tells after each write.
void Rescan()
{
    Count();
    Tell();
}

BaseType_t NoteTask(void (*task)(void *), const char *name, void *)
{
    if (std::string(name) == "live_status") {
        s_status_task = task;
    }
    return pdPASS;  // never run on its own: Poll() runs the status task's loop once
}

int s_delays = 0;
bool s_turning = false;  // PollAsMinuteTurns: the clock moves on during the poll's wait
std::tm s_turn_to = {};
bool s_turn_valid = true;
void OnePoll(TickType_t)
{
    if (++s_delays > 1) {
        throw StopTask{};
    }
    if (s_turning) {
        s_turning = false;
        world::now = s_turn_to;
        world::clock_valid = s_turn_valid;
    }
}
}  // namespace

void Count()
{
    counts = {};
    counts.initialized = true;
    counts.available = mounted;
    if (!counts.available) {
        return;
    }
    for (const archive::RecordingEntry &entry : listing) {
        const archive::RecordingMetadata &m = entry.metadata;
        ++counts.recording_count;
        counts.follow_up_recording_count += m.follow_up || m.follow_up_completed ? 1 : 0;
        if (m.tag == archive::RecordingTag::kTask) {
            ++counts.todo_recording_count;
            ++(m.completed ? counts.completed_todo_count : counts.incomplete_todo_count);
        } else {
            ++counts.notes_recording_count;
        }
    }
}

bool ArchiveRunning() { return s_move_handler != nullptr; }

void ArchiveMoves(int count)
{
    if (s_move_handler == nullptr) {
        return;
    }
    Move(count);
    archive::ArchiveProgress progress;
    progress.moved = s_moved;
    progress.total = s_to_move;
    s_move_handler(progress, s_move_context);
}

void ArchiveEnds(archive::ArchiveOutcome outcome)
{
    if (s_move_handler == nullptr) {
        return;
    }
    if (outcome == archive::ArchiveOutcome::kDone) {
        Move(s_to_move - s_moved);
    }
    const archive::ArchiveHandler handler = s_move_handler;
    s_move_handler = nullptr;
    if (s_moved > 0) {
        Rescan();
    }
    archive::ArchiveProgress progress;
    progress.outcome = outcome;
    progress.moved = s_moved;
    progress.total = s_to_move;
    handler(progress, s_move_context);
}

bool ScanRunning() { return s_scan_handler != nullptr; }

void ScanReads(int read, int total)
{
    if (s_scan_handler == nullptr) {
        return;
    }
    archive::ScanProgress progress;
    progress.read = read;
    progress.total = total;
    s_scan_handler(progress, s_scan_context);
}

void ScanEnds(archive::ScanOutcome outcome, int found, int unread)
{
    if (s_scan_handler == nullptr) {
        return;
    }
    const archive::ScanHandler handler = s_scan_handler;
    s_scan_handler = nullptr;
    if (outcome == archive::ScanOutcome::kDone || outcome == archive::ScanOutcome::kNone) {
        Rescan();
    }
    archive::ScanProgress progress;
    progress.outcome = outcome;
    progress.found = found;
    progress.unread = unread;
    handler(progress, s_scan_context);
}

std::tm At(int year, int month, int day, int hour, int minute)
{
    std::tm t = {};
    t.tm_year = year - 1900;
    t.tm_mon = month - 1;
    t.tm_mday = day;
    t.tm_hour = hour;
    t.tm_min = minute;
    std::time_t when = timegm(&t);  // the stand-in clock keeps local time as UTC, so LocalTimeOf gives it back
    gmtime_r(&when, &t);            // weekday and day of the year filled in
    return t;
}

archive::RecordingEntry Recording(const char *id, archive::RecordingTag tag, const std::tm &started, uint32_t ms,
                                  const char *transcript, bool follow_up, bool completed, bool follow_up_completed)
{
    std::tm local = started;
    char date[16];
    std::snprintf(date, sizeof(date), "%04d-%02d-%02d", local.tm_year + 1900, local.tm_mon + 1, local.tm_mday);
    archive::RecordingEntry entry;
    entry.recording_id = id;
    entry.snippet = transcript != nullptr ? transcript : "";
    entry.metadata.recording_id = id;
    entry.metadata.created_unix_seconds = static_cast<int64_t>(timegm(&local));
    entry.metadata.created_local_date = date;
    entry.metadata.time_valid = local.tm_year + 1900 >= 2024;
    entry.metadata.duration_ms = ms;
    entry.metadata.has_transcript = !entry.snippet.empty();
    entry.metadata.tag = tag;
    entry.metadata.completed = completed;
    entry.metadata.follow_up = follow_up;
    entry.metadata.follow_up_completed = follow_up_completed;
    entry.modified_unix_seconds = entry.metadata.created_unix_seconds;
    return entry;
}

namespace {

// The finger and the panel: nothing on the glass, no refresh running, the panel never slept.
void ResetGlass()
{
    input_down = false;
    refresh_busy = false;
    stale_marks = 0;
    panel_sleeps = 0;
    panel_sleep_answer = ESP_OK;
}

// The card: mounted, empty, every write and scan answering, its space a 32 GB card's.
void ResetCard()
{
    mounted = true;
    card_changed = false;
    listing.clear();
    card_words.clear();
    words_read_ok = true;
    words_reads.clear();
    list_status = ESP_OK;
    write_ok = true;
    save_fails_at = 0;
    write_busy = false;
    formatting = false;
    stats_ok = true;
    free_bytes = 30494613504ULL;     // 28.4 GB
    total_bytes = 30421ULL << 20;    // a 32 GB card's 30421 MiB
    used_percent = 12;
    format_answer = ESP_OK;
}

// The clock not yet set, and the gauge reading half a battery off USB.
void ResetClockAndPower()
{
    clock_valid = false;
    now = {};
    clock_write_ok = true;
    zone = 0;
    sync_ok = true;
    gauge = true;
    battery_err = ESP_OK;
    percent = 50;
    current_ma = 0;
    usb = false;
}

// The marks kept in NVS, and the archive's index and Archive standing ready.
void ResetMarksAndArchive()
{
    onboarded_stored = true;
    onboarded_value = 1;
    arch_mark_stored = false;
    arch_mark_value = 0;
    s_cards_told.clear();
    index_stands = true;
    checks_asked = 0;
    s_check_untold = false;
    unseen_card = 0;
    archive_starts = true;
    archive_started = 0;
    s_move_handler = nullptr;
    scan_starts = true;
    scans_started = scan_stops = 0;
    s_scan_handler = nullptr;
}

// No recording session, presses and saves answering, and nothing transcribing.
void ResetRecording()
{
    session = {};
    press_down_ok = true;
    long_press_ok = true;
    tag_saves = true;
    tag_writes_card = false;
    tag_transcribes = false;
    transcription_in_flight = false;
    transcribing_id.clear();
}

// Gemini with no key and no summaries, Wi-Fi with no network, and the board's own access point.
void ResetGeminiAndWifi()
{
    gemini_ready = false;
    gemini_network = false;
    gemini_configured = false;
    gemini_refused = false;
    gemini_status = "No Gemini API key configured";
    summary_request_ok = true;
    summaries = {};
    wifi = {};
    scan = {};
    wifi_accept = true;
    wifi_erase_ok = true;
    // The access point "Followup-A1B2C3", as the approved frames draw it.
    const uint8_t board_mac[6] = {0x24, 0x0A, 0xC4, 0xA1, 0xB2, 0xC3};
    std::memcpy(mac, board_mac, sizeof mac);
    std::snprintf(ap_password, sizeof ap_password, "%s", "k7m2x9pq4rtn");
}

}  // namespace

void Reset()
{
    ResetGlass();
    ResetCard();
    ResetClockAndPower();
    ResetMarksAndArchive();
    ResetRecording();
    ResetGeminiAndWifi();
    s_saves = 0;
    board_up_only = false;
    Count();
}

void LiveInstalled() { s_installed = true; }

void Boot()
{
    host_stub::g_task_create = NoteTask;
    if (!s_installed) {
        s_installed = true;
        folloup::live_model::Install();
    }
    Count();
    app_hooks::RunBoot(app_hooks::Phase::kBoardUp);
    if (!s_ready && !board_up_only) {
        s_ready = true;
        app_hooks::RunBoot(app_hooks::Phase::kReady);
    }
    Poll();
}

void Poll()
{
    if (s_status_task == nullptr) {
        return;
    }
    void (*const saved)(TickType_t) = host_stub::g_task_delay;
    host_stub::g_task_delay = OnePoll;
    s_delays = 0;
    try {
        s_status_task(nullptr);
    } catch (const StopTask &) {
    }
    host_stub::g_task_delay = saved;
}

void PollAsMinuteTurns(const std::tm &next, bool valid)
{
    s_turning = true;
    s_turn_to = next;
    s_turn_valid = valid;
    Poll();
    s_turning = false;
}

void ArchiveChanged() { Rescan(); }

void FormatStep(storage_service::OperationPhase phase, esp_err_t error)
{
    if (s_storage_handler == nullptr) {
        return;
    }
    storage_service::Event event;
    event.snapshot = storage_service::GetSnapshot();
    event.snapshot.operation = storage_service::Operation::kFormatSd;
    event.snapshot.phase = phase;
    event.snapshot.last_error = error;
    s_storage_handler(event, nullptr);
}

void SummaryEvent(const summary_service::Event &event)
{
    summaries = event.snapshot;
    if (s_summary_handler != nullptr) {
        s_summary_handler(event, nullptr);
    }
}

void WifiEvent(wifi_service::State state, const char *detail)
{
    if (s_wifi_handler != nullptr) {
        s_wifi_handler(wifi_service::Event{state, detail, wifi}, nullptr);
    }
}

void GeminiEvent()
{
    if (s_gemini_handler != nullptr) {
        gemini_service::Event event;
        event.snapshot = gemini_service::GetSnapshot();
        s_gemini_handler(event, nullptr);
    }
}

void GeminiAnswers(GeminiAnswer answer)
{
    gemini_ready = answer == GeminiAnswer::kAccepted;
    gemini_refused = answer == GeminiAnswer::kRefused;
    gemini_status = answer == GeminiAnswer::kAccepted ? "Gemini 2.5 Flash" : "Authentication failed";
    GeminiEvent();
}

void SyncEnds(bool succeeded, bool asked)
{
    if (s_sync_handler != nullptr) {
        s_sync_handler(succeeded, asked);
    }
}

void PageWrites(const web_portal::WriteOutcome &outcome)
{
    if (s_page_write_handler != nullptr) {
        s_page_write_handler(outcome);
    }
}

void PageSetsTime(bool zone_changed)
{
    web_portal::WriteOutcome outcome;
    outcome.write = web_portal::PageWrite::kTime;
    outcome.result = web_portal::WriteResult::kDone;
    outcome.zone_moved = zone_changed;
    outcome.clock_set = !zone_changed;
    PageWrites(outcome);
}

void TranscriptionEnds(const char *transcript, const char *error_code)
{
    transcription_in_flight = false;
    if (s_transcription_handler != nullptr) {
        transcription_service::Event event;
        event.snapshot.initialized = true;
        event.snapshot.request_in_flight = false;
        event.snapshot.last_http_status = 200;
        event.snapshot.last_transcript = transcript != nullptr ? transcript : "";
        event.snapshot.last_error_code = error_code != nullptr ? error_code : "";
        s_transcription_handler(event, nullptr);
    }
}

void DrawFrame()
{
    void (*run)() = s_after_frame;
    s_after_frame = nullptr;
    if (run != nullptr) {
        run();
    }
}

}  // namespace world

using namespace world;  // NOLINT: the stand-ins below read the world's fields by name

// --- The card -----------------------------------------------------------------------------------------------------------
namespace storage_service {
esp_err_t Init() { return ESP_OK; }
Snapshot GetSnapshot()
{
    Snapshot snapshot;
    snapshot.initialized = true;
    snapshot.inserted = mounted;
    snapshot.mounted = mounted;
    snapshot.mode = formatting ? Mode::kFormatting : Mode::kAppMounted;
    return snapshot;
}
bool IsMounted() { return mounted; }
bool ReconcileCard() { return card_changed; }
void SetEventHandler(EventHandler handler, void *) { world::s_storage_handler = handler; }
bool IsWriteBusy() { return write_busy; }
bool GetStorageStats(StorageStats *stats)
{
    *stats = {};
    if (!mounted || !stats_ok) {
        return false;
    }
    stats->available = true;
    stats->free_bytes = free_bytes;
    stats->total_bytes = total_bytes;
    stats->used_percent = used_percent;
    return true;
}
// As the service's own: the start is told on the caller's task; a request that fails to queue is told failed there
// too, and one refused while the card is not idle tells nothing.
esp_err_t RequestFormatSdCard()
{
    if (format_answer == ESP_ERR_INVALID_STATE) {
        return format_answer;
    }
    formatting = true;
    world::FormatStep(OperationPhase::kStarted);
    if (format_answer != ESP_OK) {
        formatting = false;
        world::FormatStep(OperationPhase::kFailed, format_answer);
    }
    return format_answer;
}
}  // namespace storage_service

// --- The archive --------------------------------------------------------------------------------------------------------
namespace recording_archive_service {
void Init() {}
void InvalidateIndex()
{
    ++checks_asked;
    world::s_check_untold = true;
}
bool TakeCheckAsked() { return std::exchange(world::s_check_untold, false); }
bool IndexStands() { return index_stands; }  // true unless set aside: its writes tell the handler before they return
bool UnseenCard(uint64_t *card)
{
    *card = unseen_card;
    return mounted && unseen_card != 0;
}
bool FlushCache() { return true; }  // no flash here, so no copy due
int CountArchivable()
{
    return mounted && index_stands ? static_cast<int>(world::Movable().size()) : -1;
}
bool StartArchive(ArchiveHandler handler, void *context)
{
    if (!archive_starts || world::s_move_handler != nullptr) {
        return false;
    }
    ++archive_started;
    world::s_moved = 0;
    world::s_to_move = CountArchivable();
    world::s_move_handler = handler;
    world::s_move_context = context;
    return true;
}
bool StartScan(ScanHandler handler, void *context)
{
    if (!scan_starts || world::s_scan_handler != nullptr) {
        return false;
    }
    ++scans_started;
    world::s_scan_handler = handler;
    world::s_scan_context = context;
    return true;
}
bool StopScan()
{
    if (world::s_scan_handler == nullptr) {
        return false;
    }
    ++scan_stops;
    return true;
}
void SetEventHandler(EventHandler handler, void *context)
{
    world::s_archive_handler = handler;
    world::s_archive_context = context;
}
Snapshot GetSnapshot() { return counts; }
// The world's card as it now is, the handler told.
bool CheckCard()
{
    world::Rescan();
    return true;
}
SaveResult SaveClip(const recording_service::RecordedClip &, const SaveOptions &options)
{
    ++world::s_saves;
    SaveResult result;
    result.success = world::s_saves != save_fails_at;
    result.recording_id = "rec_" + std::to_string(world::s_saves);
    if (result.success) {
        listing.push_back(Recording(result.recording_id.c_str(), options.tag, now, 3000, ""));
        world::Rescan();
    }
    return result;
}
SaveResult SaveTranscript(const std::string &recording_id, const std::string &transcript)
{
    for (RecordingEntry &entry : listing) {
        if (entry.recording_id == recording_id) {
            entry.snippet = transcript;
            entry.metadata.has_transcript = !transcript.empty();
        }
    }
    world::Rescan();
    SaveResult result;
    result.success = true;
    return result;
}
std::vector<RecordingEntry> ListRecordings(esp_err_t *status)
{
    if (status != nullptr) {
        *status = list_status;
    }
    std::vector<RecordingEntry> listed;
    if (list_status == ESP_OK && mounted) {
        listed = listing;
    }
    for (RecordingEntry &entry : listed) {
        entry.snippet = SnippetOf(entry.snippet);  // as the archive's index gives it; `listing` holds the card's words
    }
    return listed;
}
// As the archive's own: refused with no card or during a format, before any read; otherwise one read, logged in
// words_reads, of card_words' entry for the id, else the listed recording's transcript; nothing there fails.
bool ReadTranscript(const std::string &recording_id, std::string *words)
{
    if (recording_id.empty() || words == nullptr || !mounted || formatting) {
        return false;
    }
    words_reads.push_back(recording_id);
    if (!words_read_ok) {
        return false;
    }
    if (const auto found = card_words.find(recording_id); found != card_words.end()) {
        if (found->second.empty()) {
            return false;
        }
        *words = found->second;
        return true;
    }
    for (const RecordingEntry &entry : listing) {
        if (entry.recording_id == recording_id && entry.metadata.has_transcript && !entry.snippet.empty()) {
            *words = entry.snippet;
            return true;
        }
    }
    return false;
}
namespace {
template <typename Change>
bool Write(const std::string &recording_id, Change change)
{
    if (!write_ok) {
        return false;
    }
    for (RecordingEntry &entry : listing) {
        if (entry.recording_id == recording_id) {
            change(entry);
        }
    }
    world::Rescan();
    return true;
}
}  // namespace
bool MarkRecordingFollowUp(const std::string &recording_id, bool follow_up, bool follow_up_completed)
{
    return Write(recording_id, [&](RecordingEntry &entry) {
        entry.metadata.follow_up = follow_up;
        entry.metadata.follow_up_completed = follow_up_completed;
    });
}
bool MarkRecordingCompleted(const std::string &recording_id, bool completed)
{
    return Write(recording_id, [&](RecordingEntry &entry) { entry.metadata.completed = completed; });
}
bool UpdateRecordingTag(const std::string &recording_id, RecordingTag tag)
{
    return Write(recording_id, [&](RecordingEntry &entry) { entry.metadata.tag = tag; });
}
bool DeleteRecording(const std::string &recording_id)
{
    if (!write_ok) {
        return false;
    }
    for (auto it = listing.begin(); it != listing.end(); ++it) {
        if (it->recording_id == recording_id) {
            listing.erase(it);
            break;
        }
    }
    world::Rescan();
    return true;
}
const char *TagName(RecordingTag tag)
{
    return tag == RecordingTag::kTask ? "task" : (tag == RecordingTag::kIdea ? "idea" : "note");
}
// As the archive's own: empty, counted with no scan, and the handler told.
void ResetForFormat()
{
    listing.clear();
    world::Rescan();
}
}  // namespace recording_archive_service

// --- The gauge, USB and the board's leaving -----------------------------------------------------------------------------
namespace devices {
Present Found()
{
    Present present;
    present.gauge = gauge;
    return present;
}
esp_err_t ReadBattery(Battery *out)
{
    out->current_ma = current_ma;
    out->percent = percent;
    return battery_err;
}
void Silence() {}
esp_err_t ClearRtcWake() { return ESP_OK; }
}  // namespace devices

namespace board {
bool UsbPresent() { return usb; }
esp_err_t PowerOff() { return ESP_OK; }  // the rail never falls here: PowerOff returns, as on a board where it did not
esp_err_t EnterDeepSleep(bool) { return ESP_OK; }
}  // namespace board

// --- NVS: only app_state's onboarded, arch_told and scan_told are kept; a read of the voice namespace is counted -----
esp_err_t nvs_open(const char *name_space, nvs_open_mode_t mode, nvs_handle_t *out_handle)
{
    *out_handle = 7;
    if (std::string(name_space) == "voice" && mode == NVS_READONLY) {
        ++world::voice_reads;
    }
    return std::string(name_space) == "app_state" ? ESP_OK : ESP_ERR_NVS_NOT_FOUND;
}
esp_err_t nvs_get_u8(nvs_handle_t, const char *key, uint8_t *out_value)
{
    if (std::string(key) == "arch_told" && arch_mark_stored) {
        *out_value = arch_mark_value;
        return ESP_OK;
    }
    if (std::string(key) != "onboarded" || !onboarded_stored) {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    *out_value = onboarded_value;
    return ESP_OK;
}
esp_err_t nvs_set_u8(nvs_handle_t, const char *key, uint8_t value)
{
    if (std::string(key) == "onboarded") {
        onboarded_stored = true;
        onboarded_value = value;
    } else if (std::string(key) == "arch_told") {
        arch_mark_stored = true;
        arch_mark_value = value;
    }
    return ESP_OK;
}
// The one blob is scan_told, the cards told of (unseen_card.cpp).
esp_err_t nvs_get_blob(nvs_handle_t, const char *key, void *out_value, size_t *length)
{
    const std::vector<uint8_t> &told = world::s_cards_told;
    if (std::string(key) != "scan_told" || told.empty() || told.size() > *length) {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    std::memcpy(out_value, told.data(), told.size());
    *length = told.size();
    return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t, const char *key, const void *value, size_t length)
{
    if (std::string(key) == "scan_told") {
        const auto *bytes = static_cast<const uint8_t *>(value);
        world::s_cards_told.assign(bytes, bytes + length);
    }
    return ESP_OK;
}
esp_err_t nvs_erase_key(nvs_handle_t, const char *key)
{
    if (std::string(key) != "onboarded" || !onboarded_stored) {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    onboarded_stored = false;
    return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t) { return ESP_OK; }
void nvs_close(nvs_handle_t) {}

// --- The clock ----------------------------------------------------------------------------------------------------------
namespace timezone_service {
esp_err_t Init() { return clock_valid ? ESP_OK : ESP_ERR_INVALID_STATE; }
RuntimeSnapshot GetSnapshot()
{
    RuntimeSnapshot snapshot;
    snapshot.time_valid = clock_valid;
    return snapshot;
}
bool ReadLocalTime(std::tm *out)
{
    if (clock_valid) {
        *out = now;
    }
    return clock_valid;
}
bool SetManualDateTime(const std::tm &local)
{
    if (!clock_write_ok) {
        return false;
    }
    now = local;
    clock_valid = true;
    return true;
}
bool LocalTimeOf(std::time_t when, std::tm *out) { return gmtime_r(&when, out) != nullptr; }
const char *TimeSourceName(TimeSource) { return "rtc"; }
int ZoneIndex() { return zone; }
const char *ZoneName(int) { return "North_America_Eastern"; }
bool SetZone(int index)
{
    zone = index;
    return true;
}
void SetSyncHandler(SyncHandler handler) { world::s_sync_handler = handler; }
void SetNetworkConnected(bool) {}
bool RequestSync() { return sync_ok; }
bool IsSyncInProgress() { return false; }
bool IsOverridden() { return false; }
}  // namespace timezone_service

// --- The recorder, the session and the transcription --------------------------------------------------------------------
namespace recording_service {
UiState GetUiState()
{
    UiState state;
    state.initialized = true;
    return state;
}
esp_err_t Init() { return ESP_OK; }
void SetEventHandler(EventHandler, void *) {}
esp_err_t Cancel() { return ESP_OK; }
}  // namespace recording_service

namespace recording_session_service {
esp_err_t Init() { return ESP_OK; }
Snapshot GetSnapshot() { return session; }
bool HandlePowerPressDown(const Context &) { return press_down_ok; }
bool HandlePowerLongPressStart(const Context &) { return long_press_ok; }
bool HandlePowerPressUp(const Context &) { return true; }
bool SubmitTagSelection(int selected_index)
{
    if (selected_index == 3) {
        return true;
    }
    if (tag_writes_card && tag_saves) {  // world.h: the clip written to the card as the archive's SaveClip does
        const recording_archive_service::RecordingTag tag =
            selected_index == 1   ? recording_archive_service::RecordingTag::kTask
            : selected_index == 2 ? recording_archive_service::RecordingTag::kIdea
                                  : recording_archive_service::RecordingTag::kNote;
        ++world::s_saves;
        const std::string id = "rec_" + std::to_string(world::s_saves);
        const bool saved = world::s_saves != save_fails_at;
        if (saved) {
            listing.push_back(Recording(id.c_str(), tag, now, session.duration_ms > 0 ? session.duration_ms : 3000, ""));
            world::Rescan();
        }
        session.last_saved_recording_id = saved ? id : "";
    } else {
        session.last_saved_recording_id = tag_saves ? "20261222-101500-ab12" : "";
    }
    const bool landed = !session.last_saved_recording_id.empty();
    if (landed && tag_transcribes) {  // world.h: the session starts the clip's transcription with the save
        session.phase = Phase::kTranscribing;
        transcription_in_flight = true;
        world::transcribing_id = session.last_saved_recording_id;
    }
    return landed;
}
void HandleRecordingEvent(const recording_service::Event &) {}
const char *PhaseName(Phase) { return "phase"; }
bool BeginArchivedTranscription(const std::string &recording_id)
{
    if (transcription_in_flight) {
        return false;  // as the session's own: a transcription already running refuses, and the snapshot is left alone
    }
    session.phase = Phase::kTranscribing;
    transcription_in_flight = true;
    world::transcribing_id = recording_id;
    return true;
}
// As the session's own (live_model_test's copy): an end while Transcribing writes the transcript beside the recording
// it began, or keeps none when the end brought no words. Reached only through world::TranscriptionEnds.
void HandleTranscriptionEvent(const transcription_service::Event &event)
{
    if (session.phase != Phase::kTranscribing || event.snapshot.request_in_flight) {
        return;
    }
    session.phase = Phase::kComplete;
    session.request_in_flight = false;
    session.last_error_code = event.snapshot.last_error_code;
    session.transcript_saved = !event.snapshot.last_transcript.empty();
    session.last_transcript = session.transcript_saved ? event.snapshot.last_transcript : "";
    if (session.transcript_saved) {
        (void)recording_archive_service::SaveTranscript(world::transcribing_id, event.snapshot.last_transcript);
    }
}
}  // namespace recording_session_service

namespace transcription_service {
esp_err_t Init() { return ESP_OK; }
void SetEventHandler(EventHandler handler, void *) { world::s_transcription_handler = handler; }
Snapshot GetSnapshot()
{
    Snapshot snapshot;
    snapshot.request_in_flight = transcription_in_flight;
    return snapshot;
}
bool RequestInFlight() { return transcription_in_flight; }
}  // namespace transcription_service

// --- The summaries ------------------------------------------------------------------------------------------------------
namespace summary_service {
esp_err_t Init() { return ESP_OK; }
void SetEventHandler(EventHandler handler, void *) { world::s_summary_handler = handler; }
Snapshot GetSnapshot() { return summaries; }
bool RequestSummary(SummaryKind) { return summary_request_ok; }
bool RefreshCachedSummaries() { return true; }
void ResetForFormat() { summaries = {}; }
// The kind's transcribed recordings, with no window: the service's own window is tested in summary_service_test.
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

// --- Gemini -------------------------------------------------------------------------------------------------------------
namespace gemini_service {
esp_err_t Init() { return ESP_OK; }
void SetEventHandler(EventHandler handler, void *) { world::s_gemini_handler = handler; }
Snapshot GetSnapshot()
{
    Snapshot snapshot;
    snapshot.settings.configured = gemini_configured;
    snapshot.settings.stores = gemini_stores;
    snapshot.runtime.ready = gemini_ready;
    snapshot.runtime.network_connected = gemini_network;
    snapshot.runtime.key_refused = gemini_refused;
    snapshot.runtime.last_status_message = gemini_status;
    return snapshot;
}
// As the service's own: a key stored, or erased, starts the check again from nothing and tells it; the key's text is never kept.
KeyResult SetApiKey(const char *)
{
    gemini_configured = true;
    ++gemini_stores;
    gemini_ready = false;
    gemini_refused = false;
    gemini_status = "Gemini API key stored";
    world::GeminiEvent();
    return KeyResult::kStored;
}
bool ClearStoredApiKey()
{
    gemini_configured = false;
    gemini_ready = false;
    gemini_refused = false;
    gemini_status = "Gemini API key cleared";
    world::GeminiEvent();
    return true;
}
bool BeginAuthentication() { return false; }
void SetNetworkState(bool connected) { gemini_network = connected; }
}  // namespace gemini_service

// --- The setup page's server: the live Wi-Fi starts and stops it, and no screen shows it ----------------------------------
namespace web_portal {
namespace {
bool s_portal = false;
}  // namespace
esp_err_t Start()
{
    s_portal = true;
    return ESP_OK;
}
void Stop() { s_portal = false; }
bool Running() { return s_portal; }
void SetWriteHandler(WriteHandler handler) { world::s_page_write_handler = handler; }
}  // namespace web_portal

// --- Wi-Fi --------------------------------------------------------------------------------------------------------------
namespace wifi_service {
esp_err_t Init() { return ESP_OK; }
void Start() {}
void SetEventHandler(EventHandler handler, void *) { world::s_wifi_handler = handler; }
bool SetWifiEnabled(bool enabled)
{
    if (wifi_accept) {
        wifi.wifi_enabled = enabled;
        wifi.access_point = wifi.access_point && enabled;  // the radio off ends the access point
        wifi.access_point_up = wifi.access_point;
    }
    return wifi_accept;
}
bool ConnectToNetwork(const std::string &ssid, const std::string &, bool, JoinStart)
{
    if (wifi_accept) {
        ++wifi.join_generation;
        wifi.joining = true;
        wifi.ssid = ssid;
    }
    return wifi_accept;
}
bool ConnectToSavedNetwork(const std::string &ssid, JoinStart)
{
    if (!wifi_accept || ssid != wifi.saved_ssid) {
        return false;
    }
    ++wifi.join_generation;
    wifi.joining = true;
    return true;
}
bool DisconnectFromNetwork(bool) { return wifi_accept; }
bool ForgetSavedNetwork(const std::string &ssid)
{
    if (ssid != wifi.saved_ssid) {
        return true;  // not the saved one: nothing to erase
    }
    if (wifi_erase_ok) {
        wifi.saved_ssid.clear();
    }
    return wifi_erase_ok;
}
bool StartNetworkScan() { return wifi_accept; }
UiState GetUiState() { return wifi; }
ScanSnapshot GetScanSnapshot() { return scan; }
esp_err_t ReadStationMac(uint8_t (&out)[6])
{
    std::memcpy(out, world::mac, sizeof out);
    return ESP_OK;
}
void SetAccessPointName(const char *) {}
bool SetAccessPointEnabled(bool on)
{
    if (!wifi_accept || (on && !wifi.wifi_enabled)) {
        return false;
    }
    wifi.access_point = on;
    wifi.access_point_up = on;  // up at once: the stand-in has no worker to raise it
    return true;
}
bool IsAccessPointOn() { return wifi.access_point; }
bool ReadAccessPointPassword(char *out, size_t size)
{
    std::snprintf(out, size, "%s", world::ap_password);
    return world::ap_password[0] != '\0';
}
}  // namespace wifi_service

// --- The display's side the live model and the screens' hooks reach -----------------------------------------------------
// The keys' group, the cues and the read hooks stay each screen test's own; these are the calls the live model makes and
// the handlers the screens' Install hooks hand the display, kept in world.h for a test to fire.
namespace world {
void (*ok_hold_start)() = nullptr;
void (*ok_hold_end)() = nullptr;
void (*up_ok_chord)() = nullptr;
bool (*ok_double_live)() = nullptr;
void (*ok_double)() = nullptr;
bool (*press_gate)(lvgl_display::Press) = nullptr;
bool glass_held = false;
bool input_held = false;
lvgl_display::InputHold hold;
bool input_down = false;
bool refresh_busy = false;
int stale_marks = 0;
int panel_sleeps = 0;
esp_err_t panel_sleep_answer = ESP_OK;
bool FrameWaiting() { return s_after_frame != nullptr; }
int timers_made_locked = 0;
namespace {
int s_lock_depth = 0;
int s_timers_at_lock = 0;
}  // namespace
int TimerCount()
{
    int n = 0;
    for (lv_timer_t *t = lv_timer_get_next(nullptr); t != nullptr; t = lv_timer_get_next(t)) {
        ++n;
    }
    return n;
}
}  // namespace world
namespace lvgl_display {
bool Lock(uint32_t)
{
    if (world::s_lock_depth++ == 0) {
        world::s_timers_at_lock = world::TimerCount();
    }
    return true;
}
void Unlock()
{
    if (world::s_lock_depth > 0 && --world::s_lock_depth == 0) {
        world::timers_made_locked += world::TimerCount() - world::s_timers_at_lock;
    }
}
void AfterNextFrame(void (*run)()) { world::s_after_frame = run; }
bool RefreshBusy() { return world::refresh_busy; }
void HoldInput(bool held, const HeldControl *through)
{
    world::input_held = held;
    world::hold = {held, through != nullptr ? *through : HeldControl{}};
}
void DropStalePresses() { ++world::stale_marks; }
bool InputDown() { return world::input_down; }
esp_err_t SleepPanel()
{
    ++world::panel_sleeps;
    return world::panel_sleep_answer;
}
void SetOkHoldHandlers(void (*start)(), void (*end)())
{
    world::ok_hold_start = start;
    world::ok_hold_end = end;
}
void SetUpOkChordHandler(void (*chord)()) { world::up_ok_chord = chord; }
void SetOkDoublePressHandlers(bool (*live)(), void (*pressed)())
{
    world::ok_double_live = live;
    world::ok_double = pressed;
}
void SetPressGate(bool (*gate)(Press)) { world::press_gate = gate; }
void HoldGlass(bool held) { world::glass_held = held; }
}  // namespace lvgl_display
