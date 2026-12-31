// Host test of the recording archive (components/recording_archive_service) against a real folder on the computer,
// with no board: the storage service is stood in for by a mkdtemp folder as the card's mount point, and the archive's
// own code writes, scans, lists, marks, loads and moves to the trash there with cJSON's real source
// (FOLLOUP_UI_PORT §19). It checks that a save lands in recordings/ or todos/ by its tag, that the scan's counts follow
// each save, mark and delete, that a delete moves the files to trash/<folder>/ and never overwrites one there, that a
// corrupt metadata file is skipped, that an absent folder lists as empty with ESP_OK, that a failed scan keeps the
// counts it had, and that the event handler fires when a count changes. TestIndex holds the index to its promise:
// each write runs once on the card with no rescan, a listing from the index runs none, the index lists and counts
// what a fresh read of the card does, and a failed write, a card taken out and a write during a listing each send
// the next listing to the card.
// TestCache holds the index's copy in the flash to its promise, on a stand-in for the flash that keeps NOR's rules:
// a boot from the copy reads no card, the read against the card keeps what was written meanwhile, and a copy cut short,
// corrupt, too big or of another card never loads; eight cards' copies stand apart, a ninth takes the slot of the one
// used longest ago, and a format clears one card's.
// TestScanFiles holds Scan files to its promise: the lists match the card only once the whole card is read, any other
// end leaves them as they were, and nothing on the card is written.
// host-sources: components/recording_archive_service/recording_archive_service.cpp
// host-sources: components/recording_archive_service/index_cache.cpp
// host-sources: components/recording_service/recording_service.cpp managed_components/espressif__cjson/cJSON/cJSON.c
// Build and run: bash tests/host/run.sh archive

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include "../../components/recording_archive_service/index_cache.h"
#include "esp_rom_crc.h"
#include "esp_timer.h"
#include "freertos/task.h"
#include "recording_archive_service.h"
#include "recording_service.h"
#include "storage_service.h"

namespace fs = std::filesystem;
namespace archive = recording_archive_service;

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

// The card as the stand-in storage service has it: the folder it mounts at, and whether a handler's run fails.
std::string s_mount;
bool s_card_fails = false;
bool s_card_out = false;  // the card taken out: the storage service says it is not mounted
bool s_card_pulled = false;  // taken out since the status task's last poll: card detect says so, and it stays mounted
bool s_card_unmounted = false;  // a card in that did not mount
bool s_formatting = false;  // Format SD running: the storage service's mode says so
int s_card_runs = 0;      // each handler the archive ran on the card: a read or a write of it
esp_err_t s_last_handler_err = ESP_OK;  // what the last handler returned, before any retry the service would make
std::function<void()> s_mid_listing;  // run once, after the next run on the card
uint32_t s_mount_generation = 1;      // storage_service::MountGeneration(): a remount adds one
uint64_t s_card_identity = 0x5d1c0ffee;  // storage_service::CardIdentity(): another card, another value

// Each event the archive sent, with the counts it carried.
std::vector<archive::Snapshot> s_events;

void OnEvent(const archive::Event &event, void *context)
{
    Check(context == &s_events, "the handler gets the context it was set with");
    s_events.push_back(event.snapshot);
}

// The refresh worker's tasks started: a scan after a write runs there, never on the writer's task.
int s_worker_runs = 0;
bool s_worker_fails = false;  // the next task the archive starts is refused, as xTaskCreateWithCaps refuses one

int s_cache_kicks = 0;  // the cache task asked for: not run when asked, as it waits for quiet; FlushCache writes instead
void (*s_cache_task)(void *) = nullptr;  // that task, for a test to run

// RefreshAsync's worker, run inline on the test's thread, so its scan has ended when RefreshAsync returns.
BaseType_t RunInline(void (*task)(void *), const char *name, void *arg)
{
    if (std::string(name) == "arc_cache") {
        ++s_cache_kicks;
        s_cache_task = task;
        return pdPASS;
    }
    if (s_worker_fails) {
        s_worker_fails = false;
        return pdFAIL;
    }
    ++s_worker_runs;
    task(arg);
    return pdPASS;
}

// A new recording id each save: the archive names one by the time since boot.
void Tick()
{
    host_stub::g_now_us += 1500000;
}

bool Exists(const fs::path &path)
{
    std::error_code ec;
    return fs::exists(path, ec);
}

std::string ReadAll(const fs::path &path)
{
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

void WriteAll(const fs::path &path, const std::string &text)
{
    std::ofstream out(path, std::ios::binary);
    out << text;
}

archive::SaveResult Save(archive::RecordingTag tag)
{
    Tick();
    archive::SaveOptions options;
    options.tag = tag;
    // A second of silence at the microphone's 16 kHz, saved as a recording is.
    recording_service::RecordedClip::ChunkList chunks;
    chunks.emplace_back(16000, int16_t{0});
    const recording_service::RecordedClip second(16000, 16000, std::move(chunks));
    return archive::SaveClip(second, options);
}

bool Counts(const archive::Snapshot &s, int recordings, int notes, int todos, int done, int followups)
{
    return s.available && s.recording_count == recordings && s.notes_recording_count == notes &&
           s.todo_recording_count == todos && s.completed_todo_count == done &&
           s.incomplete_todo_count == todos - done && s.follow_up_recording_count == followups;
}

}  // namespace

// --- The stand-in storage service: only the call the archive makes ---------------------------------------------------

namespace storage_service {
esp_err_t RunWithMountedFilesystem(MountedFilesystemHandler handler, void *context)
{
    ++s_card_runs;
    if (s_card_fails) {
        return ESP_FAIL;
    }
    const esp_err_t err = handler(s_mount.c_str(), context);
    s_last_handler_err = err;
    if (s_mid_listing) {  // a write from another task, landing as this run's reading of the card ends
        std::function<void()> write = std::move(s_mid_listing);
        s_mid_listing = nullptr;
        write();
    }
    return err;
}

bool IsCardInserted() { return !s_card_out && !s_card_pulled; }

Snapshot GetSnapshot()
{
    Snapshot snapshot;
    snapshot.initialized = true;
    snapshot.inserted = IsCardInserted();
    snapshot.mounted = !s_card_out && !s_card_unmounted;
    snapshot.mode = s_formatting ? Mode::kFormatting : Mode::kAppMounted;
    return snapshot;
}

uint32_t MountGeneration() { return s_mount_generation; }
const char *MountPoint() { return s_mount.c_str(); }
uint64_t CardIdentity() { return s_card_out ? 0 : s_card_identity; }

// A file's size and time as FatFS's entry holds them, from the computer's folder.
static FileStamp StampOfFile(const fs::path &path)
{
    struct stat st = {};
    if (stat(path.c_str(), &st) != 0) {
        return {};
    }
    struct tm at = {};
    localtime_r(&st.st_mtime, &at);
    return {.size = static_cast<uint32_t>(st.st_size),
            .date = static_cast<uint16_t>((at.tm_year - 80) << 9 | (at.tm_mon + 1) << 5 | at.tm_mday),
            .time = static_cast<uint16_t>(at.tm_hour << 11 | at.tm_min << 5 | at.tm_sec / 2)};
}

int64_t StampSeconds(const FileStamp &stamp)
{
    if (stamp.date == 0) {
        return 0;
    }
    struct tm at = {};
    at.tm_year = (stamp.date >> 9) + 80;
    at.tm_mon = ((stamp.date >> 5) & 15) - 1;
    at.tm_mday = stamp.date & 31;
    at.tm_hour = stamp.time >> 11;
    at.tm_min = (stamp.time >> 5) & 63;
    at.tm_sec = (stamp.time & 31) * 2;
    at.tm_isdst = -1;
    return mktime(&at);
}

esp_err_t VisitFolderOnMounted(const char *folder, FolderVisitor visitor, void *context)
{
    std::error_code ec;
    const fs::path path = fs::path(s_mount) / folder;
    if (!fs::exists(path, ec)) {
        return ESP_ERR_NOT_FOUND;
    }
    fs::directory_iterator files(path, ec);
    if (ec) {
        return ESP_FAIL;
    }
    for (const auto &file : files) {
        if (!file.is_directory(ec) &&
            !visitor(file.path().filename().c_str(), StampOfFile(file.path()), context)) {
            break;
        }
    }
    return ESP_OK;
}

esp_err_t StampOnMounted(const char *path, FileStamp *stamp)
{
    std::error_code ec;
    if (!fs::exists(fs::path(s_mount) / path, ec)) {
        return ESP_ERR_NOT_FOUND;
    }
    *stamp = StampOfFile(fs::path(s_mount) / path);
    return ESP_OK;
}
}  // namespace storage_service

// --- The stand-in flash: the idxcache partition, with NOR's rules ----------------------------------------------------

namespace {
constexpr size_t kHalf = 3 * archive::index_cache::kSector;  // a header's sector and 8 KB of payload
std::vector<uint8_t> s_flash(2 * archive::index_cache::kCards * kHalf, 0xFF);  // eight cards' slots of two halves
long s_flash_budget = -1;  // bytes a write may still program before the power is cut; -1 for no cut

bool FlashRead(size_t offset, void *out, size_t length)
{
    if (offset + length > s_flash.size()) {
        return false;
    }
    std::memcpy(out, s_flash.data() + offset, length);
    return true;
}

// A write only clears bits, as NOR's does: a write over bytes not erased shows as a corrupt copy.
bool FlashWrite(size_t offset, const void *data, size_t length)
{
    if (offset + length > s_flash.size()) {
        return false;
    }
    const auto *bytes = static_cast<const uint8_t *>(data);
    for (size_t i = 0; i < length; ++i) {
        if (s_flash_budget == 0) {
            return false;  // the power went here
        }
        if (s_flash_budget > 0) {
            --s_flash_budget;
        }
        s_flash[offset + i] &= bytes[i];
    }
    return true;
}

bool FlashErase(size_t offset, size_t length)
{
    if (s_flash_budget == 0 || offset % archive::index_cache::kSector != 0 ||
        length % archive::index_cache::kSector != 0 || offset + length > s_flash.size()) {
        return false;
    }
    std::fill(s_flash.begin() + static_cast<std::ptrdiff_t>(offset),
              s_flash.begin() + static_cast<std::ptrdiff_t>(offset + length), 0xFF);
    return true;
}

archive::index_cache::Store s_store = {
    .size = 2 * archive::index_cache::kCards * kHalf, .read = FlashRead, .write = FlashWrite, .erase = FlashErase};
}  // namespace

namespace recording_archive_service::index_cache {
const Store *DefaultStore() { return &s_store; }
}  // namespace recording_archive_service::index_cache

// The ROM's CRC-32 as zlib's, bit by bit.
uint32_t esp_rom_crc32_le(uint32_t crc, const uint8_t *buf, uint32_t len)
{
    crc = ~crc;
    for (uint32_t i = 0; i < len; ++i) {
        crc ^= buf[i];
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}

namespace {

void TestEmptyCard()
{
    archive::Init();
    archive::SetEventHandler(OnEvent, &s_events);
    Check(archive::GetSnapshot().initialized && !archive::GetSnapshot().available, "Init: initialized, no counts yet");

    // A card with neither folder yet: the scan reads it as empty, and the listing too, with ESP_OK.
    Check(archive::Refresh(), "an empty card scans");
    Check(Counts(archive::GetSnapshot(), 0, 0, 0, 0, 0), "an empty card counts nothing");
    Check(s_events.size() == 1, "Refresh tells the handler");
    esp_err_t status = ESP_FAIL;
    Check(archive::ListRecordings(&status).empty() && status == ESP_OK, "absent folders list as empty with ESP_OK");

    // The scan that runs on a worker tells the handler only of a change: none here.
    archive::RefreshAsync();
    Check(s_events.size() == 1, "RefreshAsync with nothing changed sends no event");
}

void TestSaves(std::string *note_id, std::string *task_id, std::string *idea_id)
{
    const fs::path root = s_mount;
    s_events.clear();
    const archive::SaveResult note = Save(archive::RecordingTag::kNote);
    Check(note.success && note.clip_saved && note.metadata_saved, "a Note saves");
    Check(Exists(root / "recordings" / (note.recording_id + ".wav")), "a Note's .wav is in recordings/");
    Check(Exists(root / "recordings" / (note.recording_id + ".json")), "a Note's .json is in recordings/");
    Check(fs::file_size(root / "recordings" / (note.recording_id + ".wav")) == 44 + 32000,
          "a second at 16 kHz is a 44-byte header and 32000 bytes of samples");
    Check(ReadAll(root / "recordings" / (note.recording_id + ".json")).find("\"tag\":\"note\"") != std::string::npos,
          "a Note's metadata says note");
    Check(s_events.size() == 1 && Counts(s_events.back(), 1, 1, 0, 0, 0), "a save tells the handler its counts");

    const archive::SaveResult task = Save(archive::RecordingTag::kTask);
    Check(task.success && Exists(root / "todos" / (task.recording_id + ".wav")) &&
              Exists(root / "todos" / (task.recording_id + ".json")),
          "a To-do's files are in todos/");
    Check(!Exists(root / "recordings" / (task.recording_id + ".wav")), "a To-do is not in recordings/");

    const archive::SaveResult idea = Save(archive::RecordingTag::kIdea);
    Check(idea.success && Exists(root / "recordings" / (idea.recording_id + ".json")), "an Idea is in recordings/");
    Check(note.recording_id != task.recording_id && task.recording_id != idea.recording_id, "each save has its own id");

    Check(Counts(archive::GetSnapshot(), 3, 2, 1, 0, 0), "three saved: two notes, one open to-do");

    const recording_service::RecordedClip empty(16000, 0, {});
    Check(archive::SaveClip(empty).error_code == "empty_audio", "an empty clip is refused");
    *note_id = note.recording_id;
    *task_id = task.recording_id;
    *idea_id = idea.recording_id;
}

void TestMarks(const std::string &note_id, const std::string &task_id, const std::string &idea_id)
{
    s_events.clear();
    Check(archive::MarkRecordingCompleted(task_id, true), "a To-do is marked done");
    Check(Counts(archive::GetSnapshot(), 3, 2, 1, 1, 0), "the done count follows the mark");
    Check(!s_events.empty() && s_events.back().completed_todo_count == 1, "the handler hears the to-do done");

    Check(archive::MarkRecordingFollowUp(note_id, true, false), "a Note is made a follow-up");
    Check(Counts(archive::GetSnapshot(), 3, 2, 1, 1, 1), "the follow-up count follows the mark");
    Check(s_events.back().follow_up_recording_count == 1, "the handler hears the follow-up");
    // A completed follow-up stays a row of Follow-ups, so it is still counted, whichever of the flags is set: the old's
    // complete cleared `follow_up`, the port's keeps it (FOLLOUP_UI_PORT §5).
    Check(archive::MarkRecordingFollowUp(note_id, false, true), "a follow-up is completed as the old did");
    Check(Counts(archive::GetSnapshot(), 3, 2, 1, 1, 1), "a completed follow-up is still counted");
    Check(archive::MarkRecordingFollowUp(note_id, true, false), "and made open again");

    Check(archive::MarkRecordingCompleted(task_id, false), "a To-do is marked open again");
    Check(Counts(archive::GetSnapshot(), 3, 2, 1, 0, 1), "the to-do is open again");

    Check(!archive::MarkRecordingCompleted("rec_missing", true), "a mark on a recording not on the card fails");
    Check(!archive::MarkRecordingFollowUp("", true, false), "a mark with no id fails");

    // A tag changed in place: the Idea stays in recordings/ and is counted as a To-do.
    Check(archive::UpdateRecordingTag(idea_id, archive::RecordingTag::kTask), "an Idea is made a To-do");
    Check(Exists(fs::path(s_mount) / "recordings" / (idea_id + ".json")), "a retagged recording stays where it was");
    Check(Counts(archive::GetSnapshot(), 3, 1, 2, 0, 1), "a retagged recording moves between the counts");
    Check(archive::UpdateRecordingTag(idea_id, archive::RecordingTag::kIdea), "and back to an Idea");
}

void TestTranscriptAndLoad(const std::string &note_id)
{
    const archive::SaveResult saved = archive::SaveTranscript(note_id, "Buy milk");
    Check(saved.success && saved.transcript_saved && saved.metadata_saved, "a transcript saves");
    Check(ReadAll(fs::path(s_mount) / "recordings" / (note_id + ".txt")) == "Buy milk", "the .txt holds the words");
    esp_err_t status = ESP_FAIL;
    const std::vector<archive::RecordingEntry> entries = archive::ListRecordings(&status);
    Check(status == ESP_OK && entries.size() == 3, "the listing has the three recordings");
    bool found = false;
    for (const archive::RecordingEntry &entry : entries) {
        if (entry.recording_id == note_id) {
            found = true;
            Check(entry.metadata.has_transcript && entry.snippet == "Buy milk",
                  "the listing reads the transcript with its metadata");
            Check(entry.metadata.follow_up && entry.metadata.tag == archive::RecordingTag::kNote,
                  "the listing reads the marks back");
            Check(entry.metadata.duration_ms == 1000, "the listing reads the duration back");
        }
    }
    Check(found, "the Note is listed");
    Check(archive::SaveTranscript("rec_missing", "x").error_code == "recording_not_found",
          "a transcript for no recording is refused");

    const recording_service::RecordedClipPtr clip = archive::LoadClip(note_id);
    Check(clip != nullptr && clip->sample_count() == 16000 && clip->sample_rate_hz() == 16000,
          "a saved clip loads back whole");
    Check(archive::LoadClip("rec_missing") == nullptr, "a clip not on the card loads as nothing");
}

void TestCorruptMetadata()
{
    // A metadata file that is not JSON: neither counted nor listed, and the rest still are.
    WriteAll(fs::path(s_mount) / "recordings" / "rec_bad.json", "{not json");
    WriteAll(fs::path(s_mount) / "todos" / "notes.txt", "not metadata");
    s_events.clear();
    Check(archive::Refresh(), "a card with a corrupt file still scans");
    Check(Counts(archive::GetSnapshot(), 3, 2, 1, 0, 1), "a corrupt .json is not counted");
    esp_err_t status = ESP_FAIL;
    Check(archive::ListRecordings(&status).size() == 3 && status == ESP_OK, "a corrupt .json is not listed");

    // A file written behind the archive's back is a change the worker's scan tells.
    archive::RefreshAsync();
    Check(s_events.size() == 1, "Refresh always tells the handler; RefreshAsync with no change does not add to it");
    WriteAll(fs::path(s_mount) / "todos" / "rec_extra.json", "{\"tag\":\"task\",\"completed\":true}");
    archive::RefreshAsync();
    Check(s_events.size() == 2 && Counts(s_events.back(), 4, 2, 2, 1, 1), "RefreshAsync tells a changed count");
    std::error_code ec;
    fs::remove(fs::path(s_mount) / "todos" / "rec_extra.json", ec);
    archive::RefreshAsync();
    Check(s_events.size() == 3 && Counts(s_events.back(), 3, 2, 1, 0, 1), "and tells it going back");
}

void TestFailedScanKeepsCounts()
{
    s_events.clear();
    s_card_fails = true;
    Check(!archive::Refresh(), "a scan the card fails reports it");
    Check(Counts(archive::GetSnapshot(), 3, 2, 1, 0, 1), "a failed scan keeps the counts it had");
    Check(s_events.empty(), "a failed scan sends no event");
    esp_err_t status = ESP_OK;
    Check(archive::ListRecordings(&status).empty() && status == ESP_FAIL, "a failed listing says so");
    s_card_fails = false;
}

void TestDelete(const std::string &note_id, const std::string &task_id)
{
    const fs::path root = s_mount;
    const std::uintmax_t wav_size = fs::file_size(root / "recordings" / (note_id + ".wav"));
    s_events.clear();
    Check(archive::DeleteRecording(note_id), "a Note is deleted");
    for (const char *suffix : {".wav", ".json", ".txt"}) {
        Check(!Exists(root / "recordings" / (note_id + suffix)), std::string("a deleted ") + suffix + " leaves");
        Check(Exists(root / "trash" / "recordings" / (note_id + suffix)),
              std::string("a deleted ") + suffix + " is in trash/recordings/");
    }
    Check(fs::file_size(root / "trash" / "recordings" / (note_id + ".wav")) == wav_size, "moved, not rewritten");
    Check(Counts(archive::GetSnapshot(), 2, 1, 1, 0, 0), "a deleted recording leaves the counts");
    Check(!s_events.empty() && s_events.back().recording_count == 2, "the handler hears the delete");
    Check(archive::DeleteRecording(note_id), "deleting what is already gone succeeds");

    // A To-do whose id is already in the trash: refused, and neither copy is touched.
    std::error_code ec;
    fs::create_directories(root / "trash" / "todos", ec);
    WriteAll(root / "trash" / "todos" / (task_id + ".json"), "older");
    Check(!archive::DeleteRecording(task_id), "a delete onto a file in the trash is refused");
    Check(ReadAll(root / "trash" / "todos" / (task_id + ".json")) == "older", "the file in the trash is kept");
    Check(Exists(root / "todos" / (task_id + ".wav")) && Exists(root / "todos" / (task_id + ".json")),
          "the refused recording stays in todos/");
    Check(Counts(archive::GetSnapshot(), 2, 1, 1, 0, 0), "a refused delete leaves the counts");
    fs::remove(root / "trash" / "todos" / (task_id + ".json"), ec);
    Check(archive::DeleteRecording(task_id) && Exists(root / "trash" / "todos" / (task_id + ".wav")),
          "with the trash clear, the To-do moves to trash/todos/");
    Check(Counts(archive::GetSnapshot(), 1, 1, 0, 0, 0), "one Idea left");
}

// The listing sorted by id, so one read of the card and one from the index compare entry by entry.
std::vector<archive::RecordingEntry> Sorted(std::vector<archive::RecordingEntry> entries)
{
    std::sort(entries.begin(), entries.end(), [](const archive::RecordingEntry &a, const archive::RecordingEntry &b) {
        return a.recording_id < b.recording_id;
    });
    return entries;
}

bool SameEntry(const archive::RecordingEntry &a, const archive::RecordingEntry &b)
{
    const archive::RecordingMetadata &m = a.metadata, &n = b.metadata;
    return a.recording_id == b.recording_id && a.recording_path == b.recording_path &&
           a.transcript_path == b.transcript_path && a.metadata_path == b.metadata_path &&
           a.snippet == b.snippet && a.modified_unix_seconds == b.modified_unix_seconds &&
           m.version == n.version && m.recording_id == n.recording_id &&
           m.created_unix_seconds == n.created_unix_seconds && m.created_local_date == n.created_local_date &&
           m.time_valid == n.time_valid && m.duration_ms == n.duration_ms && m.has_transcript == n.has_transcript &&
           m.tag == n.tag && m.completed == n.completed && m.follow_up == n.follow_up &&
           m.follow_up_completed == n.follow_up_completed;
}

// The recordings' metadata files on the card now, Notes and Ideas then To-dos.
int JsonsOnCard()
{
    int n = 0;
    for (const char *folder : {"recordings", "todos"}) {
        std::error_code ec;
        for (const auto &file : fs::directory_iterator(fs::path(s_mount) / folder, ec)) {
            n += file.path().extension() == ".json" ? 1 : 0;
        }
    }
    return n;
}

// The holds of the bus a read of the card in holds takes for `recordings` — the refresh worker's scan, or a listing
// with the index set aside: the names, then eight a hold.
int WorkerScanRuns(int recordings)
{
    return 1 + (recordings + 7) / 8;
}

// What the index gives against what the card holds: the listing entry for entry, and the counts against a scan's.
void CheckIndexMatchesCard(const std::string &when)
{
    esp_err_t status = ESP_FAIL;
    const archive::Snapshot indexed_counts = archive::GetSnapshot();
    const std::vector<archive::RecordingEntry> indexed = Sorted(archive::ListRecordings(&status));
    Check(status == ESP_OK, when + ": the index lists");
    Check(archive::Refresh(), when + ": the card scans");  // a whole listing, kept as the index
    const archive::Snapshot scanned = archive::GetSnapshot();
    Check(Counts(indexed_counts, scanned.recording_count, scanned.notes_recording_count, scanned.todo_recording_count,
                 scanned.completed_todo_count, scanned.follow_up_recording_count),
          when + ": the index's counts are a scan's");
    int runs = s_card_runs;
    const std::vector<archive::RecordingEntry> rescanned = Sorted(archive::ListRecordings(&status));
    Check(status == ESP_OK && s_card_runs == runs, when + ": after a scan the listing is the scan's: no card read");
    archive::InvalidateIndex();
    runs = s_card_runs;
    const std::vector<archive::RecordingEntry> read = Sorted(archive::ListRecordings(&status));
    Check(status == ESP_OK && s_card_runs == runs + WorkerScanRuns(JsonsOnCard()),
          when + ": with the index set aside the listing reads the card, a few recordings a hold");
    bool same = indexed.size() == read.size() && rescanned.size() == read.size();
    for (size_t i = 0; same && i < read.size(); ++i) {
        same = SameEntry(indexed[i], read[i]) && SameEntry(rescanned[i], read[i]);
    }
    Check(same, when + ": the index and the scan's list what the card holds (" + std::to_string(indexed.size()) +
                    ", " + std::to_string(rescanned.size()) + " and " + std::to_string(read.size()) + ")");
}

// A write runs once on the card and tells the handler, with no rescan; a listing from the index runs none
// (APP_ARCHITECTURE §12).
void TestIndex()
{
    esp_err_t status = ESP_FAIL;
    Check(archive::Refresh(), "the card scans before the index");
    int runs = s_card_runs;
    const size_t before = archive::ListRecordings(&status).size();
    Check(status == ESP_OK && s_card_runs == runs, "the scan's listing is the index: the first listing reads no card");
    runs = s_card_runs;
    Check(archive::ListRecordings(&status).size() == before && status == ESP_OK && s_card_runs == runs,
          "a listing with the index reads no card");

    // Each write: one run on the card, one event, and the listing still none.
    auto one_run = [&](bool wrote, const std::string &what) {
        Check(wrote, what);
        Check(s_card_runs == runs + 1,
              what + ": one run on the card, no scan (" + std::to_string(s_card_runs - runs) + ")");
        Check(!s_events.empty(), what + ": the handler is told");
        s_events.clear();
        runs = s_card_runs;
        (void)archive::ListRecordings(&status);
        Check(status == ESP_OK && s_card_runs == runs, what + ": the listing after it reads no card");
    };
    s_events.clear();
    const archive::SaveResult note = Save(archive::RecordingTag::kNote);
    one_run(note.success, "a Note saved into the index");
    const archive::SaveResult task = Save(archive::RecordingTag::kTask);
    one_run(task.success, "a To-do saved into the index");
    one_run(archive::SaveTranscript(note.recording_id, "Sketch the case in Fusion").transcript_saved,
            "a transcript saved into the index");
    one_run(archive::MarkRecordingFollowUp(note.recording_id, true, false), "a follow-up marked in the index");
    one_run(archive::MarkRecordingCompleted(task.recording_id, true), "a To-do done in the index");
    one_run(archive::UpdateRecordingTag(note.recording_id, archive::RecordingTag::kIdea), "a retag in the index");
    const archive::SaveResult gone = Save(archive::RecordingTag::kNote);
    one_run(gone.success, "a Note saved to delete");
    one_run(archive::DeleteRecording(gone.recording_id), "a delete in the index");
    bool found = false;
    for (const archive::RecordingEntry &entry : archive::ListRecordings(&status)) {
        if (entry.recording_id == note.recording_id) {
            found = entry.metadata.has_transcript && entry.snippet == "Sketch the case in Fusion" &&
                    entry.metadata.follow_up && entry.metadata.tag == archive::RecordingTag::kIdea;
        }
        Check(entry.recording_id != gone.recording_id, "the deleted Note is not listed");
    }
    Check(found, "the index lists the Note's transcript, follow-up and new tag");
    CheckIndexMatchesCard("after eight writes");
}

// What sets the index aside, and what does not: a mark on no recording keeps it, a failed write, no card and a write
// landing during a listing send the next listing to the card.
void TestIndexSetAside()
{
    esp_err_t status = ESP_FAIL;
    const archive::SaveResult task = Save(archive::RecordingTag::kTask);
    Check(task.success, "a To-do to mark");

    // A mark not on the card changes nothing: the index stands.
    (void)archive::ListRecordings(&status);
    int runs = s_card_runs;
    Check(!archive::MarkRecordingCompleted("rec_missing", true), "a mark on no recording fails");
    (void)archive::ListRecordings(&status);
    Check(s_card_runs == runs + 1, "a mark on no recording leaves the index standing");

    // A write the card fails may have left a file half-written: the next listing reads the card.
    s_card_fails = true;
    Check(!archive::MarkRecordingCompleted(task.recording_id, false), "a mark the card fails is refused");
    s_card_fails = false;
    runs = s_card_runs;
    (void)archive::ListRecordings(&status);
    Check(status == ESP_OK && s_card_runs == runs + WorkerScanRuns(JsonsOnCard()),
          "after a failed write the listing reads the card");

    // With the card out, the index is never given as the card's listing.
    runs = s_card_runs;
    s_card_out = true;
    (void)archive::ListRecordings(&status);
    Check(s_card_runs == runs + WorkerScanRuns(JsonsOnCard()),
          "with no card mounted the listing asks the card, not the index");
    s_card_out = false;

    // A write landing while a listing reads the card: the listing does not adopt what it read, which lacks the write.
    // The write's own scan, on the worker, makes the index with the write in it.
    archive::InvalidateIndex();
    s_mid_listing = [] { (void)Save(archive::RecordingTag::kNote); };
    const size_t listed = archive::ListRecordings(&status).size();
    Check(!s_mid_listing, "the write landed during the listing");
    const size_t after = archive::ListRecordings(&status).size();
    Check(after == listed + 1, "a listing a write overtook is not adopted: the next holds the write (" +
                                   std::to_string(listed) + ", then " + std::to_string(after) + ")");
    CheckIndexMatchesCard("after a write during a listing");
}

// A listing whose next read of the card is due: after `runs` it reads the card once more, or not.
bool ListsFromCard(const std::string &what)
{
    esp_err_t status = ESP_FAIL;
    const int runs = s_card_runs;
    (void)archive::ListRecordings(&status);
    const bool read = s_card_runs == runs + WorkerScanRuns(JsonsOnCard());  // the names, then eight a hold
    Check(status == ESP_OK, what + ": it lists");
    return read;
}

// A remount and a wake each set the index aside, and the write after scans on the worker; returns the Note it saved.
std::string TestIndexRemountAndWake()
{
    (void)archive::Refresh();
    Check(!ListsFromCard("the scan's listing"), "after a scan the listing is the scan's, and reads no card");
    Check(!ListsFromCard("the index stands"), "then the listing is the index's");

    // Another mount: the card may be another, so the index is not served and a write scans as before it.
    ++s_mount_generation;
    Check(ListsFromCard("a remount"), "after a remount the listing reads the card");
    Check(!ListsFromCard("the index read again"), "and the listing it read is the index under the new mount");
    ++s_mount_generation;
    int runs = s_card_runs;
    int workers = s_worker_runs;
    size_t events = s_events.size();
    const archive::SaveResult saved = Save(archive::RecordingTag::kNote);
    Check(saved.success && s_card_runs == runs + 1 + WorkerScanRuns(JsonsOnCard()),
          "a save under another mount scans the card as well, a few recordings a hold (" +
                                                        std::to_string(s_card_runs - runs) + " runs)");
    Check(s_worker_runs == workers + 1, "that scan runs on the refresh worker, not on the saving task");
    Check(s_events.size() == events + 1, "and the handler hears of the save once");

    // The chip woke from light sleep: the card may have been swapped with no mount, so the next listing reads it.
    Check(!ListsFromCard("before the sleep"), "the save's scan is the index: the listing after it reads no card");
    archive::InvalidateIndex();
    Check(ListsFromCard("after the wake"), "after InvalidateIndex the listing reads the card");
    archive::InvalidateIndex();
    workers = s_worker_runs;
    events = s_events.size();
    Check(archive::MarkRecordingCompleted(saved.recording_id, true), "a mark after a wake");
    Check(s_worker_runs == workers + 1 && s_events.size() == events + 1,
          "a write after a wake scans on the refresh worker and tells the handler once");
    (void)archive::MarkRecordingCompleted(saved.recording_id, false);
    return saved.recording_id;
}

// After a wake the worker reads the card in holds, and the read stands as the index unless the card remounts.
void TestIndexReadInHolds()
{
    // The read an Archive press asks after a wake: on the worker, a few recordings a hold, so the panel refreshes
    // between them, and it stands as the index (the person's "Read in holds").
    archive::InvalidateIndex();
    const int runs = s_card_runs;
    archive::RefreshAsync();
    Check(s_card_runs == runs + WorkerScanRuns(JsonsOnCard()) && s_card_runs > runs + 1,
          "after a wake the worker reads the card in holds: the names, then eight a hold (" +
              std::to_string(s_card_runs - runs) + " runs)");
    Check(archive::IndexStands() && !ListsFromCard("after the read in holds") && archive::CountArchivable() >= 0,
          "and the read stands as the index: Archive can count, and the listing reads no card");
    CheckIndexMatchesCard("after a read in holds");
    // The card remounted between holds: the read is dropped, the counts kept, and the index stays set aside.
    archive::InvalidateIndex();
    s_mid_listing = [] { ++s_mount_generation; };
    archive::RefreshAsync();
    Check(!archive::IndexStands() && archive::CountArchivable() < 0,
          "a remount between holds drops the read: nothing stands on a card read across two mounts");
    archive::RefreshAsync();
    Check(archive::IndexStands(), "and the next read stands");
}

// A listing in holds counts as reading while it runs, and a remount in its last hold fails it.
void TestIndexListingInHolds()
{
    // A listing in holds on another task — the status task's, with the index set aside — counts as reading, so an
    // Archive press meanwhile starts no second read.
    archive::InvalidateIndex();
    bool reading_seen = false;
    s_mid_listing = [&reading_seen] { reading_seen = archive::Reading(); };
    esp_err_t status = ESP_FAIL;
    (void)archive::ListRecordings(&status);
    Check(reading_seen && !archive::Reading(), "a listing in holds is Reading() while it runs, and not after");

    // The card remounted during the last hold: what the hold read may be of either mount, so the listing fails.
    archive::InvalidateIndex();
    int holds_left = WorkerScanRuns(JsonsOnCard());
    std::function<void()> after_hold;
    after_hold = [&] {
        if (--holds_left == 0) {
            ++s_mount_generation;
        } else {
            s_mid_listing = after_hold;
        }
    };
    s_mid_listing = after_hold;
    (void)archive::ListRecordings(&status);
    Check(holds_left == 0 && status != ESP_OK && !archive::IndexStands(),
          "a remount in the last hold fails the listing: nothing stands on a card read across two mounts");
    s_mid_listing = nullptr;
    archive::RefreshAsync();
    Check(archive::IndexStands(), "and the next read stands");
}

// The index stands for one card: a remount and a wake from light sleep each keep it from serving another card's rows,
// and the write that follows scans on the refresh worker. Returns a Note saved under the new mount.
std::string TestIndexEdges()
{
    const std::string note_id = TestIndexRemountAndWake();
    TestIndexReadInHolds();
    TestIndexListingInHolds();
    return note_id;
}

// A transcript it could not read, and a listing that keeps a save before the save's own step, each keep the index from
// serving a listing short of words or one with a recording twice.
void TestIndexKept(const std::string &note_id)
{
    esp_err_t status = ESP_FAIL;
    // A transcript on the card that cannot be read takes the words the index set aside held for it, so the scan stands;
    // with none to take — another card's index — the listing gives the entry with no words, and is not kept.
    const fs::path words = fs::path(s_mount) / "recordings" / (note_id + ".txt");
    Check(archive::SaveTranscript(note_id, "Print the bracket in PETG").transcript_saved,
          "a transcript to make unreadable");
    std::error_code ec;
    fs::permissions(words, fs::perms::none, ec);
    archive::InvalidateIndex();  // as a wake leaves it
    Check(archive::Refresh(), "a scan with a transcript unreadable counts the card");
    Check(!ListsFromCard("an unreadable transcript, words kept") && archive::IndexStands() &&
              archive::CountArchivable() >= 0,
          "and stands as the index with the words it last held: the listing reads no card, and Archive can count");
    bool kept_words = false;
    for (const archive::RecordingEntry &entry : archive::ListRecordings(&status)) {
        kept_words = kept_words || (entry.recording_id == note_id &&
                                    entry.snippet == "Print the bracket in PETG");
    }
    Check(kept_words, "the unreadable transcript's words are the index's");
    s_card_identity += 1;  // the index set aside is another card's: no words to take
    ++s_mount_generation;
    Check(archive::Refresh(), "another card's scan with a transcript unreadable counts the card");
    Check(ListsFromCard("an unreadable transcript"), "and is not kept as the index: the listing reads the card");
    Check(ListsFromCard("still unreadable"), "and is not kept as the index: the next reads the card again");
    fs::permissions(words, fs::perms::owner_read | fs::perms::owner_write, ec);
    Check(ListsFromCard("readable again"), "with the transcript readable the listing reads the card");
    bool words_back = false;
    for (const archive::RecordingEntry &entry : archive::ListRecordings(&status)) {
        words_back = words_back || (entry.recording_id == note_id &&
                                    entry.snippet == "Print the bracket in PETG");
    }
    Check(words_back, "and that listing is the index, with the words");
    // Identity 0 is a serial that did not read: two of them need not be one card, so no words are taken.
    const uint64_t identity = s_card_identity;
    s_card_identity = 0;
    ++s_mount_generation;
    Check(archive::Refresh(), "a card with no identity is read");
    fs::permissions(words, fs::perms::none, ec);
    archive::InvalidateIndex();
    Check(archive::Refresh() && ListsFromCard("unreadable, on a card with no identity"),
          "with no identity an unreadable transcript takes no words, and the listing is not kept");
    fs::permissions(words, fs::perms::owner_read | fs::perms::owner_write, ec);
    s_card_identity = identity;
    ++s_mount_generation;

    // A listing on another task that reads the card between a save's write and its step into the index, with the index
    // set aside, keeps the new clip itself: the save then replaces it, and it is listed once.
    archive::InvalidateIndex();
    s_mid_listing = [] { (void)archive::ListRecordings(); };
    const archive::SaveResult raced = Save(archive::RecordingTag::kTask);
    Check(!s_mid_listing && raced.success, "a listing ran between the save's write and its step into the index");
    int listed = 0;
    for (const archive::RecordingEntry &entry : archive::ListRecordings(&status)) {
        listed += entry.recording_id == raced.recording_id ? 1 : 0;
    }
    Check(listed == 1, "the save a listing overtook is listed once (" + std::to_string(listed) + ")");
    CheckIndexMatchesCard("after a save a listing overtook");
}

// A write that waited for the bus while the refresh worker scanned lands after the scan's read of the card: the worker
// scans once more, so the counts hold that write too.
void TestScanInFlight()
{
    archive::InvalidateIndex();
    // The first save's write, then its scan on the worker; the second save lands as that scan's read ends.
    s_mid_listing = [] { s_mid_listing = [] { (void)Save(archive::RecordingTag::kTask); }; };
    const int workers = s_worker_runs;
    const int runs = s_card_runs;
    const int before = JsonsOnCard();
    const archive::SaveResult first = Save(archive::RecordingTag::kNote);
    Check(first.success && !s_mid_listing, "a second save landed while the worker scanned");
    // Each save one run; the first scan lists the first save's recording, the second both.
    Check(s_worker_runs == workers + 1 &&
              s_card_runs == runs + 2 + WorkerScanRuns(before + 1) + WorkerScanRuns(before + 2),
          "one worker scanned twice: the first save, its scan, the second save, the scan again (" +
              std::to_string(s_card_runs - runs) + " runs)");
    const archive::Snapshot counted = archive::GetSnapshot();
    Check(archive::Refresh(), "the card scans");
    const archive::Snapshot scanned = archive::GetSnapshot();
    Check(Counts(counted, scanned.recording_count, scanned.notes_recording_count, scanned.todo_recording_count,
                 scanned.completed_todo_count, scanned.follow_up_recording_count),
          "the counts after the worker hold both saves (" + std::to_string(counted.recording_count) + " against " +
              std::to_string(scanned.recording_count) + ")");
}

// A worker the chip cannot start: the write's handler is still told, so the lists are listed from the card, and the
// next write starts a worker again.
void TestWorkerRefused()
{
    (void)archive::ListRecordings();
    Check(archive::IndexStands(), "a listing makes the index stand");
    archive::InvalidateIndex();
    Check(!archive::IndexStands(), "a wake sets it aside");
    s_worker_fails = true;
    const int workers = s_worker_runs;
    const size_t events = s_events.size();
    const archive::SaveResult saved = Save(archive::RecordingTag::kNote);
    Check(saved.success && !s_worker_fails && s_worker_runs == workers,
          "a save whose worker could not start is kept, with no scan");
    Check(s_events.size() == events + 1 && !archive::IndexStands(),
          "and the handler is told of it with the index set aside, so the lists list the card");
    Check(archive::MarkRecordingCompleted(saved.recording_id, true), "a mark after it");
    Check(s_worker_runs == workers + 1, "starts a worker again: the refused one left none running");
}

// A write whose scan on the worker fails: the save is kept, the handler is not told, the counts stay, and the index
// stays aside, so the next listing reads the card; the next scan that reads it counts the save.
void TestWorkerScanFails()
{
    archive::InvalidateIndex();
    const size_t events = s_events.size();
    const archive::Snapshot before = archive::GetSnapshot();
    s_mid_listing = [] { s_card_fails = true; };  // the save's write lands, then the worker's scan fails
    const archive::SaveResult saved = Save(archive::RecordingTag::kNote);
    s_card_fails = false;
    Check(saved.success && s_events.size() == events && !archive::IndexStands(),
          "a save whose scan fails is kept, tells no one, and leaves the index aside");
    Check(archive::GetSnapshot().recording_count == before.recording_count, "and the counts stay as they were");
    archive::RefreshAsync();
    Check(archive::GetSnapshot().recording_count == before.recording_count + 1 && s_events.size() == events + 1,
          "the next scan counts it and tells");
}

// Where the archive put a recording: its `.wav` under `archive/`, in whichever month folder; empty when it is not
// there.
fs::path ArchivedAt(const std::string &id)
{
    std::error_code ec;
    const fs::path root = fs::path(s_mount) / "archive";
    if (!fs::exists(root, ec)) {
        return {};
    }
    for (const fs::directory_entry &entry : fs::recursive_directory_iterator(root, ec)) {
        if (entry.path().filename() == id + ".wav") {
            return entry.path();
        }
    }
    return {};
}

bool Listed(const std::string &id)
{
    for (const archive::RecordingEntry &entry : archive::ListRecordings()) {
        if (entry.recording_id == id) {
            return true;
        }
    }
    return false;
}

// Each report Archive's handler was given.
std::vector<archive::ArchiveProgress> s_reports;

void OnArchive(const archive::ArchiveProgress &progress, void *context)
{
    Check(context == &s_reports, "Archive's handler gets its context");
    s_reports.push_back(progress);
}

std::string Reports()
{
    std::string text;
    for (const archive::ArchiveProgress &report : s_reports) {
        text += std::to_string(static_cast<int>(report.outcome)) + ":" + std::to_string(report.moved) + "/" +
                std::to_string(report.total) + " ";
    }
    return text;
}

bool Reported(std::initializer_list<archive::ArchiveProgress> expected)
{
    if (s_reports.size() != expected.size()) {
        return false;
    }
    size_t at = 0;
    for (const archive::ArchiveProgress &want : expected) {
        const archive::ArchiveProgress &got = s_reports[at++];
        if (got.outcome != want.outcome || got.moved != want.moved || got.total != want.total) {
            return false;
        }
    }
    return true;
}

// The ids listed, oldest first in the lists' order.
std::vector<std::string> OldestFirst()
{
    std::vector<archive::RecordingEntry> listed = archive::ListRecordings();
    std::sort(listed.begin(), listed.end(), [](const archive::RecordingEntry &a, const archive::RecordingEntry &b) {
        return archive::Newer(b.metadata, b.recording_id.c_str(), a.metadata, a.recording_id.c_str());
    });
    std::vector<std::string> ids;
    for (const archive::RecordingEntry &entry : listed) {
        ids.push_back(entry.recording_id);
    }
    return ids;
}

// The recordings TestArchive's scenarios share on Archive's card, the count it keeps, and the month it moves to.
struct ArchiveCard
{
    std::string open_todo;
    std::string follow_up;
    std::string note;
    std::string done_todo;
    int kept = 0;
    fs::path month;
};

// The card filled to 100 with the five oldest marked, and Archive at 100 moving none and touching no card.
ArchiveCard TestArchiveAtHundred()
{
    // The five oldest: an open To-do, an open follow-up, a Note, a done To-do, a done follow-up — marked as Mark
    // complete marks one, `follow_up` kept with `follow_up_completed` — then the rest to 100.
    ArchiveCard card;
    card.open_todo = Save(archive::RecordingTag::kTask).recording_id;
    card.follow_up = Save(archive::RecordingTag::kNote).recording_id;
    card.note = Save(archive::RecordingTag::kNote).recording_id;
    card.done_todo = Save(archive::RecordingTag::kTask).recording_id;
    const std::string done_follow_up = Save(archive::RecordingTag::kNote).recording_id;
    Check(archive::MarkRecordingFollowUp(card.follow_up, true, false) &&
              archive::MarkRecordingCompleted(card.done_todo, true) &&
              archive::MarkRecordingFollowUp(done_follow_up, true, true),
          "the oldest marked a follow-up, done, and a follow-up done");
    card.kept = static_cast<int>(archive::kKeptRecordings);
    while (archive::GetSnapshot().recording_count < card.kept) {
        if (!Save(archive::RecordingTag::kNote).success) {
            Check(false, "a save to 100");
            break;
        }
    }
    Check(archive::CountArchivable() == 0, "at 100 Archive would move none");
    s_reports.clear();
    const int runs = s_card_runs;
    (void)archive::ArchiveOlder(OnArchive, &s_reports);
    Check(Reported({{.outcome = archive::ArchiveOutcome::kNothing, .moved = 0, .total = 0}}) && s_card_runs == runs,
          "and Archive says so, touching no card: " + Reports());
    return card;
}

// Past 100 nothing moves by itself; Archive then moves the 13 older ones but the open two, five a hold.
void TestArchiveMovesOlder(ArchiveCard *card)
{
    const std::string &open_todo = card->open_todo;
    const std::string &follow_up = card->follow_up;
    const std::string &note = card->note;
    const std::string &done_todo = card->done_todo;
    const int kept = card->kept;
    // 15 more: the saves and a scan archive nothing, whatever the count.
    for (int extra = 0; extra < 15; ++extra) {
        (void)Save(archive::RecordingTag::kNote);
    }
    Check(archive::Refresh() && archive::GetSnapshot().recording_count == kept + 15 &&
              !Exists(fs::path(s_mount) / "archive"),
          "past 100 nothing moves by itself: a save and a scan keep all 115");
    // Past the newest 100 are the 15 oldest, the open To-do and the open follow-up among them, which stay.
    Check(archive::CountArchivable() == 13, "Archive would move 13: the 15 oldest but the two open ones (" +
                                                std::to_string(archive::CountArchivable()) + ")");

    // Archive: five a hold, then three; a report before each hold after the first and one at the end; one event.
    s_reports.clear();
    int runs = s_card_runs;
    const size_t events = s_events.size();
    const archive::ArchiveProgress done = archive::ArchiveOlder(OnArchive, &s_reports);
    Check(done.outcome == archive::ArchiveOutcome::kDone &&
              Reported({{.outcome = archive::ArchiveOutcome::kMoving, .moved = 5, .total = 13},
                        {.outcome = archive::ArchiveOutcome::kMoving, .moved = 10, .total = 13},
                        {.outcome = archive::ArchiveOutcome::kDone, .moved = 13, .total = 13}}),
          "Archive moves 13 and reports each hold and the end: " + Reports());
    Check(s_card_runs == runs + 3, "in three holds of the card (" + std::to_string(s_card_runs - runs) + ")");
    Check(s_events.size() == events + 1 && archive::GetSnapshot().recording_count == kept + 2,
          "and tells the handler once, with 102 left");
    const fs::path moved = ArchivedAt(note);
    Check(!moved.empty() && Exists(fs::path(moved).replace_extension(".json")) &&
              !Exists(fs::path(s_mount) / "recordings" / (note + ".wav")) && !Listed(note),
          "the oldest Note is in archive/, its files out of recordings/ and its row gone");
    Check(moved.parent_path().filename().string().size() == 7,
          "under its month, YYYY-MM (" + moved.parent_path().filename().string() + ")");
    Check(!ArchivedAt(done_todo).empty() && !Exists(fs::path(s_mount) / "todos" / (done_todo + ".wav")),
          "the done To-do moves from todos/");
    Check(Listed(open_todo) && Listed(follow_up) && ArchivedAt(open_todo).empty() && ArchivedAt(follow_up).empty(),
          "the open To-do and the open follow-up stay, though older");
    Check(!Exists(fs::path(s_mount) / "archive" / "moving"), "no journal is left once every move moved");
    runs = s_card_runs;
    Check(archive::ListRecordings().size() == static_cast<size_t>(kept + 2) && s_card_runs == runs,
          "the listing after it is the index, read from no card");
    Check(archive::CountArchivable() == 0, "and nothing is left to move");
    card->month = moved.parent_path();
}

// A file of the same name already in the archive: that one is refused and stays; the others move. Returns its id.
std::string TestArchiveRefusedMove(const ArchiveCard &card)
{
    std::error_code ec;
    for (int extra = 0; extra < 3; ++extra) {
        (void)Save(archive::RecordingTag::kNote);
    }
    std::string oldest;
    for (const std::string &id : OldestFirst()) {
        if (id != card.open_todo && id != card.follow_up) {
            oldest = id;
            break;
        }
    }
    const fs::path &month = card.month;
    WriteAll(month / (oldest + ".json"), "{}");  // as if it were archived before, on another boot
    s_reports.clear();
    (void)archive::ArchiveOlder(OnArchive, &s_reports);
    Check(Reported({{.outcome = archive::ArchiveOutcome::kDone, .moved = 2, .total = 2}}) && Listed(oldest),
          "a refused move is told as what moved, done: 2, the refused one listed: " + Reports());
    Check(archive::CountArchivable() == 0, "and it is not counted again this boot");
    s_reports.clear();
    (void)archive::ArchiveOlder(OnArchive, &s_reports);
    Check(Reported({{.outcome = archive::ArchiveOutcome::kNothing, .moved = 0, .total = 0}}),
          "so the press after it finds nothing to move, as the toast said: " + Reports());
    fs::remove(month / (oldest + ".json"), ec);
    return oldest;
}

// Every pick refused: nothing moved is told as nothing to move, and the recording stays listed.
void TestArchiveEveryPickRefused(const ArchiveCard &card, const std::string &oldest)
{
    std::error_code ec;
    (void)Save(archive::RecordingTag::kNote);
    std::string refused;
    for (const std::string &id : OldestFirst()) {
        // `oldest` was refused this boot, so is not picked
        if (id != card.open_todo && id != card.follow_up && id != oldest) {
            refused = id;
            break;
        }
    }
    WriteAll(card.month / (refused + ".json"), "{}");
    Check(archive::CountArchivable() == 1, "one to move, its name already in the archive");
    s_reports.clear();
    (void)archive::ArchiveOlder(OnArchive, &s_reports);
    Check(Reported({{.outcome = archive::ArchiveOutcome::kNothing, .moved = 0, .total = 0}}) && Listed(refused),
          "every pick refused is told as nothing to move, the refused one listed: " + Reports());
    fs::remove(card.month / (refused + ".json"), ec);
}

// A move that fails: nothing moved, the index set aside and the card read again.
void TestArchiveMoveFails()
{
    std::error_code ec;
    (void)Save(archive::RecordingTag::kNote);
    Check(archive::CountArchivable() == 1, "one more to move");
    const fs::path saved_archive = fs::path(s_mount).string() + "_archive";
    fs::rename(fs::path(s_mount) / "archive", saved_archive, ec);
    WriteAll(fs::path(s_mount) / "archive", "not a folder");
    s_reports.clear();
    const int runs = s_card_runs;
    (void)archive::ArchiveOlder(OnArchive, &s_reports);
    Check(Reported({{.outcome = archive::ArchiveOutcome::kFailed, .moved = 0, .total = 1}}),
          "a move that fails says none moved: " + Reports());
    Check(s_card_runs == runs + 1 + WorkerScanRuns(JsonsOnCard()) && archive::IndexStands(),
          "and the card is read again on the worker, a few recordings a hold (" +
                                                                 std::to_string(s_card_runs - runs) + " runs)");
    s_reports.clear();
    s_mid_listing = [] { s_card_pulled = true; };
    (void)archive::ArchiveOlder(OnArchive, &s_reports);
    s_card_pulled = false;
    Check(Reported({{.outcome = archive::ArchiveOutcome::kNoCard, .moved = 0, .total = 1}}),
          "one that fails as the card is pulled, still mounted, says it is gone: " + Reports());
    fs::remove(fs::path(s_mount) / "archive", ec);
    fs::rename(saved_archive, fs::path(s_mount) / "archive", ec);
}

// A power cut part way through a hold: one recording's `.wav` moved, the rest not; the next listing finishes it.
void TestArchiveCutMove(const ArchiveCard &card)
{
    std::error_code ec;
    const fs::path &month = card.month;
    const std::string cut = OldestFirst()[2];  // past the open To-do and the open follow-up
    const fs::path cut_from = fs::path(s_mount) / "recordings" / cut;
    fs::rename(fs::path(cut_from).replace_extension(".wav"), month / (cut + ".wav"), ec);
    const std::string clash = OldestFirst()[3];
    WriteAll(month / (clash + ".json"), "{}");  // a name already archived: this line is left alone
    WriteAll(fs::path(s_mount) / "archive" / "moving",
             "recordings/" + cut + " " + month.filename().string() + "\nrecordings/" + clash + " " +
                 month.filename().string() + "\nrecordings/../escape 2026-12\ntodos/x ../up\nnonsense\n");
    archive::InvalidateIndex();
    Check(!Listed(cut) && Exists(month / (cut + ".json")) && !Exists(fs::path(cut_from).replace_extension(".json")),
          "the next listing finishes the cut move: the recording is whole in archive/ and not listed");
    Check(Listed(clash) && Exists(fs::path(s_mount) / "recordings" / (clash + ".wav")),
          "a line whose target is there already moves nothing");
    Check(!Exists(fs::path(s_mount) / "archive" / "moving") && !Exists(fs::path(s_mount) / "escape.wav"),
          "the journal goes, and a line naming a path outside the folders is passed over");
    fs::remove(month / (clash + ".json"), ec);
}

// The bench's restore: every archived recording back in its list by its tag.
void TestArchiveRestore(const ArchiveCard &card)
{
    const int listed_before = static_cast<int>(archive::ListRecordings().size());
    const int restored = archive::RestoreArchived();
    Check(restored == 16, "restore moves the 16 archived back (" + std::to_string(restored) + ")");
    Check(archive::GetSnapshot().recording_count == listed_before + 16 && Listed(card.note) &&
              Listed(card.done_todo) && Exists(fs::path(s_mount) / "todos" / (card.done_todo + ".wav")) &&
              ArchivedAt(card.note).empty(),
          "and the card is read again: the Note in recordings/, the done To-do in todos/");
}

// On its own task: StartArchive runs it there, and refuses while one runs or when the task does not start.
void TestArchiveOnItsTask()
{
    s_reports.clear();
    s_worker_fails = true;
    Check(!archive::StartArchive(OnArchive, &s_reports) && s_reports.empty(), "a task refused starts no Archive");
    Check(archive::StartArchive(OnArchive, &s_reports) && !s_reports.empty() &&
              s_reports.back().outcome == archive::ArchiveOutcome::kDone,
          "the next starts, and runs to its end: " + Reports());
    Check(archive::StartArchive(OnArchive, &s_reports), "and one after it may start: the first let go");
}

// Archive on a card of its own (APP_ARCHITECTURE §12): nothing moves until the person asks; then the newest
// kKeptRecordings stay, with every older open follow-up and open To-do, and the rest move to `archive/<month>/`, five
// a hold, each hold's journal first; a power cut's half-move is finished by the next listing; the bench's restore moves
// them back.
void TestArchive()
{
    Check(!archive::Archivable({.tag = archive::RecordingTag::kTask}) &&
              !archive::Archivable({.tag = archive::RecordingTag::kNote, .follow_up = true}),
          "Archive never moves an open To-do or an open follow-up");
    Check(archive::Archivable({.tag = archive::RecordingTag::kTask, .completed = true}) &&
              archive::Archivable({.tag = archive::RecordingTag::kIdea, .follow_up_completed = true}) &&
              archive::Archivable(
                  {.tag = archive::RecordingTag::kNote, .follow_up = true, .follow_up_completed = true}) &&
              archive::Archivable({.tag = archive::RecordingTag::kNote}),
          "it may move a done To-do, a done follow-up, a Note and an Idea");

    std::error_code ec;
    std::string folder = (fs::temp_directory_path(ec) / "folloup_archive_older_XXXXXX").string();
    if (ec || mkdtemp(folder.data()) == nullptr) {
        Check(false, "Archive's card: a temporary folder");
        return;
    }
    const std::string old_mount = s_mount;
    s_mount = folder;
    ++s_mount_generation;  // another card
    Check(archive::CountArchivable() == -1, "with the card not read, what Archive would move is not known");
    s_reports.clear();
    (void)archive::ArchiveOlder(OnArchive, &s_reports);
    Check(Reported({{.outcome = archive::ArchiveOutcome::kUnread, .moved = 0, .total = 0}}),
          "and Archive says the card is not read: " + Reports());
    Check(archive::Refresh(), "Archive's empty card scans");

    ArchiveCard card = TestArchiveAtHundred();
    TestArchiveMovesOlder(&card);
    const std::string oldest = TestArchiveRefusedMove(card);
    TestArchiveEveryPickRefused(card, oldest);
    TestArchiveMoveFails();
    TestArchiveCutMove(card);
    TestArchiveRestore(card);
    TestArchiveOnItsTask();

    fs::remove_all(folder, ec);
    s_mount = old_mount;
    ++s_mount_generation;
    (void)archive::Refresh();
}

// The ids, words, file dates and marks a listing gives, sorted, to hold two listings to each other.
std::vector<std::string> Rows()
{
    std::vector<std::string> rows;
    for (const archive::RecordingEntry &entry : archive::ListRecordings()) {
        rows.push_back(entry.recording_id + "|" + entry.snippet + "|" + archive::TagName(entry.metadata.tag) + "|" +
                       std::to_string(entry.modified_unix_seconds) + (entry.metadata.follow_up ? "|follow" : "") +
                       (entry.metadata.completed ? "|done" : ""));
    }
    std::sort(rows.begin(), rows.end());
    return rows;
}

// A boot: the index from the copy, with no read of the card, and the handler told; Archive waits for the card.
void TestCacheBoot(const std::vector<std::string> &rows, const archive::Snapshot &counts)
{
    archive::InvalidateIndex();
    const int runs = s_card_runs;
    const size_t events = s_events.size();
    Check(archive::LoadCache(), "the next boot loads the copy");
    Check(s_card_runs == runs && s_events.size() == events + 1, "reading no card, and telling the handler once");
    Check(Rows() == rows && s_card_runs == runs, "the lists from it are the card's, words and marks, with no read");
    Check(Counts(archive::GetSnapshot(), counts.recording_count, counts.notes_recording_count,
                 counts.todo_recording_count, counts.completed_todo_count, counts.follow_up_recording_count),
          "and so are the counts");
    Check(!archive::CardRead() && archive::CountArchivable() == -1, "the card is not read yet: Archive waits");
    s_reports.clear();
    (void)archive::ArchiveOlder(OnArchive, &s_reports);
    Check(Reported({{.outcome = archive::ArchiveOutcome::kUnread, .moved = 0, .total = 0}}),
          "Archive on the copy alone says the card is not read: " + Reports());
}

// The read behind the copy, in holds with a rest between, keeps a save and a mark made meanwhile.
void TestCacheReadBehind(const std::vector<std::string> &ids, const archive::Snapshot &counts)
{
    std::error_code ec;
    // The card changed behind the copy (a computer took a recording), and a mark came before the read.
    for (const char *suffix : {".wav", ".json", ".txt"}) {
        fs::remove(fs::path(s_mount) / "recordings" / (ids[2] + suffix), ec);
    }
    Check(archive::MarkRecordingFollowUp(ids[4], true, false), "a mark on the copy's index writes the card");
    // A save lands once the read has the folders' names, so the read never sees its file: the index keeps it.
    std::string saved_during;
    s_mid_listing = [&] { saved_during = Save(archive::RecordingTag::kIdea).recording_id; };
    const int runs = s_card_runs;
    const size_t events = s_events.size();
    static int rests = 0;
    rests = 0;
    host_stub::g_task_delay = [](TickType_t ticks) { rests += ticks > 0 ? 1 : 0; };
    archive::RefreshAsync();
    host_stub::g_task_delay = nullptr;
    const int holds = s_card_runs - runs - 1;  // less the save's own
    Check(holds == 1 + (19 + 7) / 8, "the read against the card: the names, then 8 a hold (" +
                                         std::to_string(holds) + " holds)");
    // The worker outranks the boot's main task: with no rest after each hold, it takes the card's lock straight back.
    Check(rests == holds - 1, "a rest before each hold after the names' (" + std::to_string(rests) + ")");
    Check(!saved_during.empty() && Listed(saved_during), "a recording saved during the read stays in the lists");
    Check(archive::CardRead() && s_events.size() == events + 2,
          "then the card is read, and the handler told once for it and once for the save");
    Check(!Listed(ids[2]) && archive::GetSnapshot().recording_count == counts.recording_count,
          "what the card lost is gone from the lists and counts, and the save is in them");
    bool marked = false;
    for (const archive::RecordingEntry &entry : archive::ListRecordings()) {
        marked = marked || (entry.recording_id == ids[4] && entry.metadata.follow_up);
    }
    Check(marked, "the mark written meanwhile stands");
    Check(archive::FlushCache(), "the changed index is written to the slot's other half");
}

// A corrupt newest copy, or one the power cut mid-write, falls back to the one in the slot's other half.
void TestCacheFallsBack(const std::vector<std::string> &ids)
{
    // A copy whose payload does not check falls back to the one before it, which still lists the one taken.
    const size_t half = kHalf;  // the newest is in the second half of the first slot
    s_flash[half + archive::index_cache::kSector + 9] ^= 0x01;
    archive::InvalidateIndex();
    Check(archive::LoadCache() && Listed(ids[2]), "a corrupt newest copy falls back to the one before it");
    s_flash[half + archive::index_cache::kSector + 9] ^= 0x01;
    archive::InvalidateIndex();
    Check(archive::LoadCache() && !Listed(ids[2]), "and whole again, the newest loads");
    archive::RefreshAsync();

    // The power cut part way through a write: that half never loads, and the other stands.
    Check(archive::MarkRecordingCompleted(ids[0], true), "another change");
    s_flash_budget = 100;
    Check(!archive::FlushCache(), "a write the power cuts fails");
    s_flash_budget = -1;
    archive::InvalidateIndex();
    Check(archive::LoadCache() && !Listed(ids[2]), "the copy before it loads, whole");
    archive::RefreshAsync();

    // The cache task meets a flash that refuses: it ends, and the change stays due for the power-off's flush.
    const auto followed = [&ids] {
        const std::vector<archive::RecordingEntry> listed = archive::ListRecordings();
        return std::any_of(listed.begin(), listed.end(), [&ids](const archive::RecordingEntry &entry) {
            return entry.recording_id == ids[0] && entry.metadata.follow_up;
        });
    };
    Check(archive::FlushCache() && !followed(), "the copy in step, the recording no follow-up yet");
    Check(archive::MarkRecordingFollowUp(ids[0], true, false), "a change the flash will refuse");
    host_stub::g_now_us += 4000000;  // past the quiet time
    s_flash_budget = 100;
    s_cache_task(nullptr);
    s_flash_budget = -1;
    Check(archive::FlushCache(), "the flush after a refused write");
    archive::InvalidateIndex();
    Check(archive::LoadCache() && followed(), "writes the change the task could not");
    archive::RefreshAsync();
}

// The read behind a copy of a card that has not changed finds each file's size and date the same, the transcript's too,
// and leaves the flash alone. A transcript changed past its snippet differs by its size and date alone, and is written.
void TestCacheUnchangedCard()
{
    const std::string id = Save(archive::RecordingTag::kNote).recording_id;
    const std::string text(archive::kSnippetCharacters + 10, 'm');
    Check(archive::SaveTranscript(id, text).transcript_saved && archive::FlushCache(),
          "a recording and its words, saved by the archive into the copy");
    archive::InvalidateIndex();
    Check(archive::LoadCache(), "the copy loads");
    const std::vector<uint8_t> flash = s_flash;
    archive::RefreshAsync();
    Check(archive::CardRead() && archive::FlushCache() && s_flash == flash,
          "the read of the unchanged card finds it the same: nothing is written");
    const fs::path words = fs::path(s_mount) / "recordings" / (id + ".txt");
    WriteAll(words, text + ", then deburr them");
    archive::InvalidateIndex();
    Check(archive::LoadCache(), "the copy loads again");
    archive::RefreshAsync();
    Check(archive::CardRead() && archive::FlushCache() && s_flash != flash,
          "and once the transcript changed past its snippet, the copy is written again");
}

// No copy loads for another card or after a format, and a copy too big for its half is not written.
void TestCacheRefused(const std::vector<std::string> &ids)
{
    // Another card reads no copy; nor does this one after a format.
    Check(archive::FlushCache(), "written again");
    s_card_identity += 1;
    archive::InvalidateIndex();
    Check(!archive::LoadCache(), "another card loads no copy of this one");
    s_card_identity -= 1;
    archive::ResetForFormat();
    Check(archive::FlushCache(), "a format clears the copy");
    Check(!archive::LoadCache(), "and after it no copy loads");

    // A long transcript costs the copy its snippet alone.
    Check(archive::Refresh(), "read again");
    const std::string words(40 * 1024, 'w');
    Check(archive::SaveTranscript(ids[3], words).transcript_saved && archive::FlushCache(),
          "a transcript larger than the whole slot: its copy is written, as only the snippet is in it");

    // A copy too big for its half is not written, and the one before it is kept.
    std::string wide;
    for (size_t i = 0; i < archive::kSnippetCharacters; ++i) {
        wide += "\U0001F527";
    }
    std::string last_kept, last;
    bool fits = true;
    for (int i = 0; fits && i < 60; ++i) {
        last_kept = last;
        last = Save(archive::RecordingTag::kNote).recording_id;
        (void)archive::SaveTranscript(last, wide);
        fits = archive::FlushCache();
    }
    Check(!fits && !last_kept.empty(), "a copy that does not fit is not written");
    archive::InvalidateIndex();
    Check(archive::LoadCache() && Listed(last_kept) && !Listed(last), "the copy before it still loads");
}

// The store keeps eight cards' copies: a ninth takes the slot of the card used longest ago, and a clear is one card's.
void TestCacheEightCards()
{
    namespace cache = archive::index_cache;
    std::fill(s_flash.begin(), s_flash.end(), 0xFF);
    const auto payload = [](uint64_t card, uint8_t version) {
        return cache::Bytes(5000, static_cast<uint8_t>(card * 16 + version));
    };
    cache::Bytes read;
    bool last_used = false;
    const auto loads = [&](uint64_t card, uint8_t version) {
        return cache::Load(s_store, card, &read, &last_used) && read == payload(card, version);
    };
    Check(!cache::Load(s_store, 1, &read, &last_used), "an empty store loads nothing");
    bool saved = true, loaded = true;
    for (uint64_t card = 1; card <= 8; ++card) {
        saved = cache::Save(s_store, card, payload(card, 1)) && saved;
    }
    for (uint64_t card = 1; card <= 8; ++card) {
        loaded = loads(card, 1) && last_used == (card == 8) && loaded;
    }
    Check(saved && loaded, "eight cards' copies are kept apart, and only the last saved is the last used");
    Check(cache::Save(s_store, 1, payload(1, 2)) && loads(1, 2) && last_used && loads(2, 1) && !last_used,
          "the first card saved again is the last used, in its own slot");
    // The second card was used longest ago: the ninth takes its slot, and has it whole at its next save.
    Check(cache::Save(s_store, 9, payload(9, 1)) && cache::Save(s_store, 9, payload(9, 2)), "a ninth card's saves");
    Check(loads(9, 2) && !cache::Load(s_store, 2, &read, &last_used), "the card used longest ago gave its slot");
    loaded = loads(1, 2);
    for (uint64_t card = 3; card <= 8; ++card) {
        loaded = loads(card, 1) && loaded;
    }
    Check(loaded, "and the other seven keep theirs");
    Check(cache::Clear(s_store, 1) && !cache::Load(s_store, 1, &read, &last_used) && loads(3, 1) && loads(9, 2),
          "a clear takes both copies of one card and no other's");
    Check(cache::Save(s_store, 2, payload(2, 3)) && loads(2, 3) && loads(3, 1),
          "the slot it left is the next new card's, with no other put out");
    Check(!cache::Save(s_store, 0, payload(1, 1)) && !cache::Load(s_store, 0, &read, &last_used),
          "no card has no copy");
    std::fill(s_flash.begin(), s_flash.end(), 0xFF);
}

// Two cards in turn: each boots from its own copy, the one put in is saved again as the last used, and Format SD clears
// the formatted card's copy alone, under the identity it had before the format.
void TestCacheTwoCards()
{
    namespace cache = archive::index_cache;
    cache::Bytes read;
    bool last_used = false;
    std::fill(s_flash.begin(), s_flash.end(), 0xFF);
    const uint64_t first = s_card_identity, second = first + 1;
    archive::InvalidateIndex();
    Check(archive::Refresh() && archive::FlushCache(), "the first card's copy");
    const auto swap_to = [](uint64_t card) {
        s_card_identity = card;
        ++s_mount_generation;
        archive::InvalidateIndex();
    };
    swap_to(second);
    Check(archive::Refresh() && archive::FlushCache(), "the second card's copy");
    swap_to(first);
    Check(archive::LoadCache() && archive::FlushCache() && cache::Load(s_store, first, &read, &last_used) && last_used,
          "the first card back loads its copy, saved again as the last used");
    swap_to(first);
    std::vector<uint8_t> flash = s_flash;
    Check(archive::LoadCache() && archive::FlushCache() && s_flash == flash,
          "the last card used loads with no write of the flash");

    // The second card in with nothing read of it, then formatted: the first card's index, set aside, is not cleared.
    swap_to(second);
    s_card_identity = second + 100;
    s_mount_generation += 2;
    archive::ResetForFormat();
    Check(archive::FlushCache() && cache::Load(s_store, first, &read, &last_used),
          "a format of a card not read leaves the other card's copy");
    // The first card read, then formatted: its copy goes, and the second's stays.
    swap_to(first);
    Check(archive::Refresh() && archive::FlushCache(), "the first card read again");
    s_card_identity = first + 100;
    s_mount_generation += 2;
    archive::ResetForFormat();
    s_flash_budget = 0;
    Check(!archive::FlushCache() && cache::Load(s_store, first, &read, &last_used),
          "a clear the flash refuses is not done");
    s_flash_budget = -1;
    Check(archive::FlushCache() && !cache::Load(s_store, first, &read, &last_used) &&
              cache::Load(s_store, second, &read, &last_used),
          "and stays due: the next write clears the formatted card's copy, under the identity it had, and no other's");
    std::fill(s_flash.begin(), s_flash.end(), 0xFF);
    swap_to(first);
    Check(archive::Refresh(), "the first card read once more");
}

// The words the index keeps of a transcript.
void TestSnippetOf()
{
    const std::string sixty_four(archive::kSnippetCharacters, 'a');
    Check(archive::SnippetOf(" \n Buy milk\t\n") == "Buy milk" && archive::SnippetOf(" \n\t").empty() &&
              archive::SnippetOf("").empty(),
          "a short transcript is its own snippet, trimmed; blanks have none");
    Check(archive::SnippetOf(sixty_four) == sixty_four && archive::SnippetOf(sixty_four + " \n") == sixty_four,
          "64 characters are kept whole");
    Check(archive::SnippetOf(sixty_four + "b") == sixty_four + "…", "the 65th is cut, and … says so");
    std::string accented, spaced = std::string(63, 'a') + " then more";
    for (int i = 0; i < 70; ++i) {
        accented += "é";
    }
    Check(archive::SnippetOf(accented) == accented.substr(0, 128) + "…", "the cut falls between characters");
    Check(archive::SnippetOf(spaced) == std::string(63, 'a') + "…", "with no blank before the …");
    bool same = true;
    for (const std::string &words : {sixty_four + "b", accented, spaced, std::string("Buy milk")}) {
        same = same && archive::SnippetOf(archive::SnippetOf(words)) == archive::SnippetOf(words);
    }
    Check(same, "a snippet's snippet is itself");
    Check(archive::SnippetOf(std::string(5000, '\x80')).size() < 300, "bytes that are no characters are bounded");
}

// The index's copy in the flash (APP_ARCHITECTURE §12), on a card of its own.
void TestCache()
{
    std::error_code ec;
    std::string folder = (fs::temp_directory_path(ec) / "folloup_cache_XXXXXX").string();
    if (ec || mkdtemp(folder.data()) == nullptr) {
        Check(false, "the cache's card: a temporary folder");
        return;
    }
    const std::string old_mount = s_mount;
    s_mount = folder;
    ++s_mount_generation;
    std::fill(s_flash.begin(), s_flash.end(), 0xFF);
    Check(!archive::LoadCache(), "an empty flash loads no copy");
    Check(archive::Refresh(), "the card is read");
    std::vector<std::string> ids;
    for (int i = 0; i < 20; ++i) {
        ids.push_back(Save(i % 3 == 0 ? archive::RecordingTag::kTask : archive::RecordingTag::kNote).recording_id);
    }
    Check(archive::SaveTranscript(ids[1], "solder the header first").transcript_saved, "a transcript saved");
    Check(s_cache_kicks > 0, "a change to the index starts the cache task");
    Check(archive::FlushCache(), "the copy is written");
    const std::vector<std::string> rows = Rows();
    const archive::Snapshot counts = archive::GetSnapshot();

    TestCacheBoot(rows, counts);
    TestCacheReadBehind(ids, counts);
    TestCacheFallsBack(ids);
    TestCacheUnchangedCard();
    TestCacheTwoCards();
    TestCacheRefused(ids);
    TestCacheEightCards();

    fs::remove_all(folder, ec);
    s_mount = old_mount;
    ++s_mount_generation;
    (void)archive::Refresh();
}

// A journal's move whose rename the card refuses (its month folder read-only): MoveRecordingFiles fails, so the files
// stay in their folder and the journal stays for the next listing, which finishes the move once the folder takes it.
void TestJournalMoveFails()
{
    std::error_code ec;
    std::string folder = (fs::temp_directory_path(ec) / "folloup_journal_XXXXXX").string();
    if (ec || mkdtemp(folder.data()) == nullptr) {
        Check(false, "the journal's card: a temporary folder");
        return;
    }
    const std::string old_mount = s_mount;
    s_mount = folder;
    ++s_mount_generation;
    Check(archive::Refresh(), "the journal's card is read");
    const std::string id = Save(archive::RecordingTag::kNote).recording_id;
    const fs::path month = fs::path(s_mount) / "archive" / "2026-11";
    fs::create_directories(month, ec);
    { std::ofstream(fs::path(s_mount) / "archive" / "moving") << "recordings/" << id << " 2026-11\n"; }
    fs::permissions(month, fs::perms::owner_read | fs::perms::owner_exec, ec);
    (void)archive::Refresh();
    const fs::path json = fs::path(s_mount) / "recordings" / (id + ".json");
    Check(Exists(fs::path(s_mount) / "archive" / "moving") && Exists(json) && !Exists(month / (id + ".json")),
          "a move the card refuses to rename keeps the journal, and the recording whole in its folder");
    fs::permissions(month, fs::perms::owner_all, ec);
    (void)archive::Refresh();
    Check(!Exists(fs::path(s_mount) / "archive" / "moving") && !Exists(json) && Exists(month / (id + ".json")),
          "and once the folder takes it, the next listing finishes the move and lets the journal go");
    fs::remove_all(folder, ec);
    s_mount = old_mount;
    ++s_mount_generation;
    (void)archive::Refresh();
}

// The read behind the copy ends in the card read with a delete during it and a transcript that will not read.
void TestReadBehindDeleteAndUnread(const std::vector<std::string> &ids)
{
    std::error_code ec;
    // The boot: the copy, then the card read behind it. Its transcript is now a folder, so it cannot be read, and a
    // delete lands once the read has the names, before it reads that file.
    archive::InvalidateIndex();
    Check(archive::LoadCache(), "the copy loads");
    const fs::path words = fs::path(s_mount) / "recordings" / (ids[1] + ".txt");
    fs::remove(words, ec);
    fs::create_directory(words, ec);
    s_mid_listing = [&] { (void)archive::DeleteRecording(ids[5]); };
    archive::RefreshAsync();
    Check(archive::CardRead() && archive::CountArchivable() >= 0,
          "a delete during the read and a transcript that will not read still end in the card read");
    std::string kept_words;
    for (const archive::RecordingEntry &entry : archive::ListRecordings()) {
        kept_words = entry.recording_id == ids[1] ? entry.snippet : kept_words;
    }
    Check(!Listed(ids[5]) && kept_words == "print the bracket at 0.2 mm",
          "the deleted one is gone, and the unread transcript keeps the copy's words (" + kept_words + ")");
    fs::remove(words, ec);
}

// A journal naming a move whose month folder cannot be made: the move fails, and the journal stays for the next.
void TestReadBehindJournalFails(const std::vector<std::string> &ids)
{
    std::error_code ec;
    const fs::path archive_folder = fs::path(s_mount) / "archive";
    fs::create_directories(archive_folder, ec);
    { std::ofstream(archive_folder / "2026-11") << "not a folder"; }
    { std::ofstream(archive_folder / "moving") << "recordings/" << ids[0] << " 2026-11\n"; }
    (void)archive::Refresh();
    Check(Exists(archive_folder / "moving") && Exists(fs::path(s_mount) / "recordings" / (ids[0] + ".json")),
          "a journal's move that fails keeps the journal and the files");
    fs::remove(archive_folder / "2026-11", ec);
    (void)archive::Refresh();
    Check(!Exists(archive_folder / "moving") && Exists(archive_folder / "2026-11" / (ids[0] + ".json")),
          "and the next listing finishes it and lets the journal go");
}

// The read behind the copy fails: the copy's index is kept, unread, unless the card remounted, when it is scanned.
void TestReadBehindCheckFails(const std::vector<std::string> &ids)
{
    archive::InvalidateIndex();
    Check(archive::LoadCache(), "the copy loads for a read that fails");
    s_card_fails = true;
    const int runs = s_card_runs;
    archive::RefreshAsync();
    s_card_fails = false;
    Check(s_card_runs == runs + 1 && archive::IndexStands() && !archive::CardRead() &&
              archive::CountArchivable() < 0,
          "a card that fails the read behind the copy keeps the copy standing, unread, so Archive still waits");
    Check(!ListsFromCard("the copy kept") && Listed(ids[2]), "and the copy still lists, reading no card");
    // The card remounted between the copy's holds: the read is dropped, and the card is scanned whole in its place.
    s_mid_listing = [] { ++s_mount_generation; };
    const int scan_runs = s_card_runs;
    archive::RefreshAsync();
    Check(s_card_runs == scan_runs + 1 + WorkerScanRuns(JsonsOnCard()) && archive::CardRead() &&
              archive::CountArchivable() >= 0,
          "a remount during the read behind the copy scans the card instead (" +
              std::to_string(s_card_runs - scan_runs) + " runs)");
    CheckIndexMatchesCard("after a remount during the read behind the copy");
}

// The read behind the copy gives way to a whole scan of the card when the index is set aside during it, as a wake
// does, or when a transcript does not read and the copy holds no words for it.
void TestReadBehindScansInstead(const std::vector<std::string> &ids)
{
    std::error_code ec;
    archive::InvalidateIndex();
    Check(archive::LoadCache(), "the copy loads for a read the index is set aside during");
    s_mid_listing = [] { archive::InvalidateIndex(); };
    int runs = s_card_runs;
    archive::RefreshAsync();
    Check(s_card_runs == runs + 2 * WorkerScanRuns(JsonsOnCard()) && archive::CardRead(),
          "an index set aside during the read behind the copy scans the card instead (" +
              std::to_string(s_card_runs - runs) + " runs)");
    // Words saved after the copy was last written, so the copy has none for them, then made unreadable on the card.
    Check(archive::SaveTranscript(ids[4], "sand the hinge pin").transcript_saved, "words the copy will not hold");
    const fs::path words = fs::path(s_mount) / "recordings" / (ids[4] + ".txt");
    fs::remove(words, ec);
    fs::create_directory(words, ec);
    archive::InvalidateIndex();
    Check(archive::LoadCache(), "the copy with no words for the unread transcript loads");
    runs = s_card_runs;
    archive::RefreshAsync();
    // The scan instead reads the file no better, so it is not kept either: Archive waits while the file stays
    // unreadable (APP_ARCHITECTURE §12, What is open), the counts as they were.
    Check(s_card_runs == runs + 2 * WorkerScanRuns(JsonsOnCard()) && !archive::IndexStands() &&
              archive::CountArchivable() < 0 && archive::GetSnapshot().available,
          "a transcript that will not read, with no words in the copy, scans the card instead, which is not kept (" +
              std::to_string(s_card_runs - runs) + " runs)");
    fs::remove(words, ec);
    { std::ofstream(words) << "sand the hinge pin"; }
    archive::RefreshAsync();
    Check(archive::CardRead() && archive::CountArchivable() >= 0, "once the file reads, the next read stands");
}

// The card pulled between the press and the move.
void TestReadBehindCardPulled()
{
    s_card_out = true;
    s_reports.clear();
    (void)archive::ArchiveOlder(OnArchive, &s_reports);
    Check(Reported({{.outcome = archive::ArchiveOutcome::kNoCard, .moved = 0, .total = 0}}),
          "a card pulled before Archive starts is told as gone: " + Reports());
    s_card_out = false;
    s_card_pulled = true;  // and before the status task has seen it go
    s_reports.clear();
    (void)archive::ArchiveOlder(OnArchive, &s_reports);
    s_card_pulled = false;
    Check(Reported({{.outcome = archive::ArchiveOutcome::kNoCard, .moved = 0, .total = 0}}),
          "so is one still mounted: " + Reports());
}

// The read behind the flash's copy meets the card as a person leaves it (APP_ARCHITECTURE §12): a recording deleted
// from a list between its holds, and a transcript that will not read, still end in the card read; a journal whose move
// fails is kept for the next listing; a card pulled before Archive starts is told as gone.
void TestReadBehindMeetsCard()
{
    std::error_code ec;
    std::string folder = (fs::temp_directory_path(ec) / "folloup_behind_XXXXXX").string();
    if (ec || mkdtemp(folder.data()) == nullptr) {
        Check(false, "the read behind's card: a temporary folder");
        return;
    }
    const std::string old_mount = s_mount;
    s_mount = folder;
    ++s_mount_generation;
    std::fill(s_flash.begin(), s_flash.end(), 0xFF);
    Check(archive::Refresh(), "the read behind's card is read");
    std::vector<std::string> ids;
    for (int i = 0; i < 12; ++i) {
        ids.push_back(Save(archive::RecordingTag::kNote).recording_id);
    }
    Check(archive::SaveTranscript(ids[1], "print the bracket at 0.2 mm").transcript_saved, "words to keep");
    Check(archive::FlushCache(), "the copy is written");

    TestReadBehindDeleteAndUnread(ids);
    TestReadBehindJournalFails(ids);
    Check(archive::FlushCache(), "the copy is written again");
    TestReadBehindCheckFails(ids);
    TestReadBehindScansInstead(ids);
    TestReadBehindCardPulled();

    fs::remove_all(folder, ec);
    s_mount = old_mount;
    ++s_mount_generation;
    (void)archive::Refresh();
}

// ReadTranscript: the words as the card's `.txt` holds them now, in one run on the card, from either folder, whatever
// the index holds; refused at once with no card or a format running; false for a file missing, empty, too big or
// unreadable, never with a code the storage service would remount for.
void TestReadTranscript()
{
    const archive::SaveResult note = Save(archive::RecordingTag::kNote);
    const archive::SaveResult todo = Save(archive::RecordingTag::kTask);
    Check(archive::SaveTranscript(note.recording_id, "Order the M3 inserts").transcript_saved &&
              archive::SaveTranscript(todo.recording_id, "Reflow the board").transcript_saved,
          "two transcripts saved");
    const fs::path note_txt = fs::path(s_mount) / "recordings" / (note.recording_id + ".txt");
    const fs::path todo_txt = fs::path(s_mount) / "todos" / (todo.recording_id + ".txt");

    std::string words;
    int runs = s_card_runs;
    Check(archive::ReadTranscript(note.recording_id, &words) && words == "Order the M3 inserts" &&
              s_card_runs == runs + 1,
          "a Note's words read from recordings/ in one run on the card");
    Check(archive::ReadTranscript(todo.recording_id, &words) && words == "Reflow the board",
          "a To-do's words read from todos/");

    // The card's words, not the index's: the file rewritten behind the archive's back reads as it is now.
    WriteAll(note_txt, "Order the M2 inserts\n");
    Check(archive::ReadTranscript(note.recording_id, &words) && words == "Order the M2 inserts\n",
          "the card's words, untrimmed, whatever the index holds");
    bool indexed = false;
    for (const archive::RecordingEntry &entry : archive::ListRecordings()) {
        indexed = indexed || (entry.recording_id == note.recording_id && entry.snippet == "Order the M3 inserts");
    }
    Check(indexed, "while the listing still gives the index's snippet");

    words = "kept";
    runs = s_card_runs;
    s_card_out = true;
    Check(!archive::ReadTranscript(note.recording_id, &words) && words == "kept" && s_card_runs == runs,
          "no card: refused at once, the words untouched, no run on the card");
    s_card_out = false;
    s_formatting = true;
    Check(!archive::ReadTranscript(note.recording_id, &words) && s_card_runs == runs,
          "a format running: refused at once, no run on the card");
    s_formatting = false;

    Check(!archive::ReadTranscript("rec_missing", &words) && s_last_handler_err == ESP_ERR_NOT_FOUND,
          "an id on neither folder is not found");
    WriteAll(todo_txt, "");
    Check(!archive::ReadTranscript(todo.recording_id, &words) && s_last_handler_err == ESP_ERR_INVALID_SIZE,
          "an empty file gives nothing");
    WriteAll(todo_txt, std::string(archive::kMaxTranscriptBytes + 1, 'x'));
    Check(!archive::ReadTranscript(todo.recording_id, &words) && words == "kept",
          "a file over the cap gives nothing");
    WriteAll(todo_txt, std::string(archive::kMaxTranscriptBytes, 'x'));
    Check(archive::ReadTranscript(todo.recording_id, &words) && words.size() == archive::kMaxTranscriptBytes,
          "a file of the cap reads whole");

    // A file the card will not give: false with a code the storage service never remounts for, so the index stands.
    fs::permissions(note_txt, fs::perms::none);
    const bool unreadable = !archive::ReadTranscript(note.recording_id, &words);
    const esp_err_t err = s_last_handler_err;
    fs::permissions(note_txt, fs::perms::owner_read | fs::perms::owner_write);
    Check(unreadable && err != ESP_FAIL && err != ESP_ERR_INVALID_STATE && err != ESP_ERR_TIMEOUT,
          "an unreadable file fails with no code the service retries after a remount");
    Check(archive::IndexStands(), "and the index still stands");
    s_card_fails = true;
    Check(!archive::ReadTranscript(note.recording_id, &words), "a card that fails gives nothing");
    s_card_fails = false;

    fs::remove(note_txt);
    Check(!archive::ReadTranscript(note.recording_id, &words), "a transcript gone from the card gives nothing");
    WriteAll(note_txt, "Order the M2 inserts");
    archive::InvalidateIndex();
    Check(archive::ReadTranscript(note.recording_id, &words) && words == "Order the M2 inserts",
          "the index set aside: still found");
    Check(!archive::ReadTranscript("", &words) && !archive::ReadTranscript(note.recording_id, nullptr),
          "no id or nowhere to put the words is refused");
}

// Each report the scan's handler was given, and what a test does at each.
std::vector<archive::ScanProgress> s_scans;
std::function<void(const archive::ScanProgress &)> s_on_scan;

void OnScan(const archive::ScanProgress &progress, void *context)
{
    Check(context == &s_scans, "the scan's handler gets its context");
    s_scans.push_back(progress);
    if (s_on_scan) {
        s_on_scan(progress);
    }
}

// Runs Scan files to its end, inline, and gives how it ended.
archive::ScanProgress Scan()
{
    s_scans.clear();
    if (!archive::StartScan(OnScan, &s_scans) || s_scans.empty()) {
        Check(false, "a scan starts and reports its end");
        return {};
    }
    return s_scans.back();
}

bool Ended(const archive::ScanProgress &end, archive::ScanOutcome outcome, int read, int total, int found, int unread)
{
    return end.outcome == outcome && end.read == read && end.total == total && end.found == found &&
           end.unread == unread;
}

std::string Said(const archive::ScanProgress &end)
{
    return " (" + std::to_string(static_cast<int>(end.outcome)) + ": " + std::to_string(end.read) + " of " +
           std::to_string(end.total) + ", " + std::to_string(end.found) + " found, " + std::to_string(end.unread) +
           " unread)";
}

fs::path OnCard(const std::string &id, const char *suffix)
{
    return fs::path(s_mount) / "recordings" / (id + suffix);
}

// Every file on the card with its words and time, to show a scan wrote none.
std::vector<std::string> CardFiles()
{
    std::vector<std::string> files;
    std::error_code ec;
    for (const auto &file : fs::recursive_directory_iterator(s_mount, ec)) {
        if (file.is_regular_file(ec)) {
            const auto time = static_cast<long long>(file.last_write_time(ec).time_since_epoch().count());
            files.push_back(file.path().string() + "|" + std::to_string(time) + "|" + ReadAll(file.path()));
        }
    }
    std::sort(files.begin(), files.end());
    return files;
}

// A scan of an unchanged card finds every recording and changes nothing; of one changed on a computer, its lists match
// the card. It reads neither the archive's folder nor finishes the move a journal there names, and writes nothing.
void TestScanMatchesCard(const std::vector<std::string> &ids)
{
    std::error_code ec;
    const int count = static_cast<int>(ids.size());
    Check(archive::FlushCache(), "the copy in step before the scan");
    std::vector<uint8_t> flash = s_flash;
    size_t events = s_events.size();
    archive::ScanProgress end = Scan();
    Check(Ended(end, archive::ScanOutcome::kDone, count, count, count, 0), "every recording is found" + Said(end));
    Check(s_events.size() == events && archive::FlushCache() && s_flash == flash,
          "an unchanged card tells no one and writes no copy");

    fs::create_directories(fs::path(s_mount) / "archive" / "2026-11", ec);
    WriteAll(fs::path(s_mount) / "archive" / "2026-11" / "rec_9_9.json", ReadAll(OnCard(ids[0], ".json")));
    WriteAll(fs::path(s_mount) / "archive" / "moving", "recordings/" + ids[0] + " 2026-11\n");
    fs::remove(OnCard(ids[2], ".json"), ec);
    std::string json = ReadAll(OnCard(ids[3], ".json"));
    json.replace(json.find(ids[3]), ids[3].size(), "rec_7_7");
    WriteAll(OnCard("rec_7_7", ".json"), json);
    const std::vector<std::string> card = CardFiles();
    events = s_events.size();
    end = Scan();
    Check(Ended(end, archive::ScanOutcome::kDone, count, count, count, 0) && Listed("rec_7_7") && !Listed(ids[2]) &&
              !Listed("rec_9_9") && Listed(ids[0]),
          "the lists match recordings/ and todos/: one added, one gone, none from archive/" + Said(end));
    Check(s_events.size() == events + 1 && archive::GetSnapshot().recording_count == count && archive::FlushCache() &&
              s_flash != flash,
          "the handler hears it once, and the copy is written");
    Check(CardFiles() == card, "and nothing on the card is written, moved or removed, the journal's move included");
    fs::remove_all(fs::path(s_mount) / "archive", ec);
}

// The holds are timed: with each recording taking 200 ms, one hold takes the five that pass 900 ms, a report before it.
void TestScanHolds(int count)
{
    host_stub::g_on_time = [] { host_stub::g_now_us += 200000; };
    const int runs = s_card_runs;
    static std::vector<int> rests;  // the card's holds so far, at each rest
    rests.clear();
    host_stub::g_task_delay = [](TickType_t ticks) {
        if (ticks > 0) {
            rests.push_back(s_card_runs);
        }
    };
    const archive::ScanProgress end = Scan();
    host_stub::g_task_delay = nullptr;
    host_stub::g_on_time = nullptr;
    bool rested = rests.size() == static_cast<size_t>((count + 4) / 5);
    for (size_t i = 0; rested && i < rests.size(); ++i) {
        rested = rests[i] == runs + 1 + static_cast<int>(i);
    }
    Check(rested, "the card is let go before each hold of recordings (" + std::to_string(rests.size()) + ")");
    bool stepped = s_scans.size() == static_cast<size_t>((count + 4) / 5) + 1;
    for (size_t i = 0; stepped && i + 1 < s_scans.size(); ++i) {
        stepped = s_scans[i].outcome == archive::ScanOutcome::kReading && s_scans[i].total == count &&
                  s_scans[i].read == static_cast<int>(i) * 5;
    }
    Check(end.outcome == archive::ScanOutcome::kDone && stepped,
          "each hold reads for 900 ms, told before it with the total known (" + std::to_string(s_scans.size()) + ")");
    Check(s_card_runs == runs + 1 + (count + 4) / 5, "after one hold for the names");
}

// Runs `what` as the scan's only hold of the recordings ends, the last moment before its read would be the index.
archive::ScanProgress ScanWithLast(std::function<void()> what)
{
    s_on_scan = [&](const archive::ScanProgress &progress) {
        if (progress.outcome == archive::ScanOutcome::kReading) {
            s_mid_listing = what;
        }
    };
    const archive::ScanProgress end = Scan();
    s_on_scan = nullptr;
    return end;
}

// Stop, part way and as the last hold ends. `as_before` says whether the lists are as they were.
void TestScanStopped(const std::function<bool()> &as_before, int count)
{
    // Stop part way through the first hold: asked at the clock's fourth reading, two recordings in.
    static int readings = 0;
    readings = 0;
    host_stub::g_on_time = [] {
        if (++readings == 4) {
            Check(archive::StopScan(), "Stop reaches the scan");
        }
    };
    archive::ScanProgress end = Scan();
    host_stub::g_on_time = nullptr;
    Check(end.outcome == archive::ScanOutcome::kStopped && end.read == 2 && s_scans.size() == 2 && as_before(),
          "Stop ends it once the recording it reads is read, the end told next, the lists as they were" + Said(end));
    Check(!archive::StopScan(), "and with none running Stop says so");
    s_on_scan = [&](const archive::ScanProgress &progress) {
        if (progress.outcome == archive::ScanOutcome::kReading) {
            s_mid_listing = [] { (void)archive::StopScan(); };  // as the last hold ends
        }
    };
    end = Scan();
    s_on_scan = nullptr;
    Check(end.outcome == archive::ScanOutcome::kStopped && end.read == count - 1 && as_before(),
          "Stop after the last recording still leaves the lists" + Said(end));
}

// A card that fails, and one that is out. A pulled card reads as mounted until the status task's next poll, so it is
// told as gone by card detect alone.
void TestScanNoCard(const std::function<bool()> &as_before)
{
    s_card_fails = true;
    archive::ScanProgress end = Scan();
    s_card_fails = false;
    Check(Ended(end, archive::ScanOutcome::kFailed, 0, 0, 0, 0) && as_before(), "a card that fails" + Said(end));
    s_mid_listing = [] { s_card_fails = s_card_pulled = true; };
    end = Scan();
    s_card_fails = s_card_pulled = false;
    Check(end.outcome == archive::ScanOutcome::kPulled && as_before(),
          "a card pulled part way, still mounted" + Said(end));
    s_mid_listing = [] { s_card_fails = s_card_out = true; };
    end = Scan();
    s_card_fails = s_card_out = false;
    Check(end.outcome == archive::ScanOutcome::kPulled && as_before(), "and one the poll has seen go" + Said(end));
    end = ScanWithLast([] { s_card_pulled = true; });
    s_card_pulled = false;
    Check(end.outcome == archive::ScanOutcome::kPulled && as_before(),
          "and one pulled as the last hold ends, every recording read" + Said(end));
    for (bool *gone : {&s_card_out, &s_card_pulled, &s_card_unmounted}) {
        *gone = true;
        const int runs = s_card_runs;
        end = Scan();
        *gone = false;
        Check(end.outcome == archive::ScanOutcome::kNoCard && s_card_runs == runs && as_before(),
              "no card, the bus not taken" + Said(end));
    }
}

// Stop, a failure, a card pulled and a read overtaken each leave the lists as they were, whatever the card holds.
void TestScanLeavesLists(const std::vector<std::string> &ids, int count)
{
    const std::string json = ReadAll(OnCard(ids[4], ".json"));
    fs::remove(OnCard(ids[4], ".json"));
    const std::vector<std::string> rows = Rows();
    const size_t events = s_events.size();
    const auto as_before = [&] { return archive::IndexStands() && Rows() == rows && s_events.size() == events; };
    TestScanStopped(as_before, count);
    TestScanNoCard(as_before);

    archive::ScanProgress end;
    s_mid_listing = [] { ++s_mount_generation; };
    end = Scan();
    --s_mount_generation;
    Check(end.outcome == archive::ScanOutcome::kFailed && end.read == 0 && as_before(),
          "a remount after the names ends it before the next hold" + Said(end));
    // The folder answers no longer once its names are read: the card's failure, never files that are gone.
    const fs::path recordings = fs::path(s_mount) / "recordings";
    s_mid_listing = [&] { fs::permissions(recordings, fs::perms::none); };
    end = Scan();
    fs::permissions(recordings, fs::perms::owner_all);
    Check(end.outcome == archive::ScanOutcome::kFailed && as_before(), "a card that stops answering" + Said(end));
    s_mid_listing = [] { archive::InvalidateIndex(); };
    end = Scan();
    Check(end.outcome == archive::ScanOutcome::kFailed && end.read == 0 && s_events.size() == events &&
              !archive::IndexStands(),
          "an index set aside after the names ends it too, and it does not stand in its place" + Said(end));
    WriteAll(OnCard(ids[4], ".json"), json);
    Check(Scan().outcome == archive::ScanOutcome::kDone && archive::IndexStands() && Listed(ids[4]),
          "and with no index standing the next scan makes one");
}

// A scan overtaken never becomes the index, even as its last hold ends, and a write it may lack is never lost.
void TestScanOvertaken(const std::vector<std::string> &ids)
{
    archive::ScanProgress end = ScanWithLast([] { archive::InvalidateIndex(); });
    Check(end.outcome == archive::ScanOutcome::kFailed && !archive::IndexStands(),
          "an index set aside in the last hold fails the scan" + Said(end));
    Check(Scan().outcome == archive::ScanOutcome::kDone, "the next makes the index");
    end = ScanWithLast([] { ++s_mount_generation; });
    Check(end.outcome == archive::ScanOutcome::kFailed && !archive::IndexStands(),
          "so does a remount in it" + Said(end));

    // No index standing and the refresh worker refused: the save is in no index, so the scan must not stand without it.
    std::string saved;
    end = ScanWithLast([&] {
        s_worker_fails = true;
        saved = Save(archive::RecordingTag::kNote).recording_id;
    });
    s_worker_fails = false;
    Check(end.outcome == archive::ScanOutcome::kFailed && Listed(saved), "a save no index holds" + Said(end));
    Check(archive::FlushCache(), "the copy is written");

    // The read behind the copy ends beside the scan, a save before it: the scan's read lacks the save.
    archive::InvalidateIndex();
    Check(archive::LoadCache(), "the copy loads");
    std::string beside;
    end = ScanWithLast([&] {
        beside = Save(archive::RecordingTag::kNote).recording_id;
        archive::RefreshAsync();
    });
    Check(end.outcome == archive::ScanOutcome::kFailed && Listed(beside), "another read adopted meanwhile" + Said(end));
    Check(archive::FlushCache(), "the copy is written again");

    // A write on the copy, then a remount: that write's entry is not this mount's, so the card's own stands.
    archive::InvalidateIndex();
    const std::string unmarked = ReadAll(OnCard(ids[8], ".json"));
    Check(archive::LoadCache() && archive::MarkRecordingCompleted(ids[8], true), "a mark on the copy's index");
    ++s_mount_generation;
    WriteAll(OnCard(ids[8], ".json"), unmarked);
    end = Scan();
    Check(end.outcome == archive::ScanOutcome::kDone, "after a remount the scan makes the index" + Said(end));
    CheckIndexMatchesCard("after a remount and a scan");

    // A mark during a scan that stops is that scan's alone: the next takes the file as the card then has it.
    end = ScanWithLast([&] {
        (void)archive::MarkRecordingFollowUp(ids[8], true, false);
        (void)archive::StopScan();
    });
    std::string json = ReadAll(OnCard(ids[8], ".json"));
    const std::string yes = "\"follow_up\":true", spaced = "\"follow_up\":\ttrue";
    const std::string &found = json.find(yes) != std::string::npos ? yes : spaced;
    Check(end.outcome == archive::ScanOutcome::kStopped && json.find(found) != std::string::npos,
          "stopped" + Said(end));
    json.replace(json.find(found), found.size(), "\"follow_up\":false");
    WriteAll(OnCard(ids[8], ".json"), json);
    (void)Scan();
    CheckIndexMatchesCard("after a computer unmarks what was marked during a stopped scan");
    for (const std::string &id : {saved, beside}) {
        (void)archive::DeleteRecording(id);
    }
}

// Files that do not read: a `.json` is counted and skipped, a transcript costs the recording its words alone, and a
// card with not one recording that reads is a failure.
void TestScanUnread(const std::vector<std::string> &ids, int count)
{
    const std::string json = ReadAll(OnCard(ids[5], ".json"));
    WriteAll(OnCard(ids[5], ".json"), "{ not metadata");
    fs::permissions(OnCard(ids[6], ".json"), fs::perms::none);
    fs::permissions(OnCard(ids[1], ".txt"), fs::perms::none);
    archive::ScanProgress end = Scan();
    const auto words = [&ids] {
        for (const archive::RecordingEntry &entry : archive::ListRecordings()) {
            if (entry.recording_id == ids[1]) {
                return entry.snippet;
            }
        }
        return std::string("not listed");
    };
    Check(Ended(end, archive::ScanOutcome::kDone, count, count, count - 2, 2) && !Listed(ids[5]) && !Listed(ids[6]),
          "two that would not read are counted and skipped" + Said(end));
    Check(words() == "tap the M3 holes", "a transcript that would not read keeps the index's words: " + words());
    s_card_identity += 1;  // another card, holding the same names: the index's words are not its own
    end = Scan();
    Check(end.outcome == archive::ScanOutcome::kDone && words().empty(), "or, on another card, has none: " + words());
    s_card_identity -= 1;
    fs::permissions(OnCard(ids[1], ".txt"), fs::perms::owner_read | fs::perms::owner_write);
    fs::permissions(OnCard(ids[6], ".json"), fs::perms::owner_read | fs::perms::owner_write);
    WriteAll(OnCard(ids[5], ".json"), json);
    Check(Ended(Scan(), archive::ScanOutcome::kDone, count, count, count, 0) && words() == "tap the M3 holes",
          "once they read, the next scan finds them all");

    std::error_code ec;
    const std::vector<std::string> rows = Rows();
    const std::string card = s_mount;
    s_mount += "_bad";
    fs::create_directories(fs::path(s_mount) / "recordings", ec);
    WriteAll(OnCard("rec_1_1", ".json"), "{ not metadata");
    end = Scan();
    Check(Ended(end, archive::ScanOutcome::kFailed, 1, 1, 0, 1), "none that reads is a failure" + Said(end));
    fs::remove(OnCard("rec_1_1", ".json"), ec);
    Check(archive::GetSnapshot().recording_count == count, "with the counts as they were");
    end = Scan();
    Check(Ended(end, archive::ScanOutcome::kNone, 0, 0, 0, 0) && archive::ListRecordings().empty() &&
              archive::GetSnapshot().recording_count == 0,
          "a card with no recording empties the lists" + Said(end));
    fs::remove_all(s_mount, ec);
    s_mount = card;
    Check(Scan().found == count && Rows() == rows, "the first card scanned again");
}

// With no index standing: a scan tells the handler even when the card is as the index set aside had it, and a listing
// does not adopt what it read once another read of the card became the index meanwhile.
void TestScanNoIndex(const std::vector<std::string> &ids)
{
    archive::InvalidateIndex();
    const size_t events = s_events.size();
    Check(Scan().outcome == archive::ScanOutcome::kDone && archive::IndexStands() && s_events.size() == events + 1,
          "a scan with no index standing tells the handler");

    const std::string words = ReadAll(OnCard(ids[1], ".txt"));
    archive::InvalidateIndex();
    s_mid_listing = [&] {  // the names read; then the first recordings, ids[1] among them, before its words change
        s_mid_listing = [&] {
            WriteAll(OnCard(ids[1], ".txt"), "turn the M3 nuts");
            (void)archive::ListRecordings();
        };
    };
    (void)archive::ListRecordings();
    std::string snippet;
    for (const archive::RecordingEntry &entry : archive::ListRecordings()) {
        snippet = entry.recording_id == ids[1] ? entry.snippet : snippet;
    }
    Check(archive::IndexStands() && snippet == "turn the M3 nuts", "the later read stands: " + snippet);
    WriteAll(OnCard(ids[1], ".txt"), words);
    Check(Scan().outcome == archive::ScanOutcome::kDone, "and the words are put back");
}

// A save, a mark and a delete made while it reads are kept as they were written.
void TestScanKeepsWrites(const std::vector<std::string> &ids, int count)
{
    std::string saved;
    s_mid_listing = [&] {
        saved = Save(archive::RecordingTag::kIdea).recording_id;
        (void)archive::DeleteRecording(ids[7]);
    };
    // The mark lands after its recording was read, so the read has the metadata of before it.
    host_stub::g_on_time = [] { host_stub::g_now_us += 200000; };
    bool marked = false;
    s_on_scan = [&](const archive::ScanProgress &progress) {
        if (!marked && progress.outcome == archive::ScanOutcome::kReading && progress.read > 0) {
            marked = true;
            for (const std::string &id : ids) {
                if (id != ids[2]) {  // its `.json` is gone: a mark that fails sets the index aside
                    (void)archive::MarkRecordingFollowUp(id, true, false);
                }
            }
        }
    };
    const archive::ScanProgress end = Scan();
    s_on_scan = nullptr;
    host_stub::g_on_time = nullptr;
    int followed = 0;
    for (const archive::RecordingEntry &entry : archive::ListRecordings()) {
        followed += entry.metadata.follow_up ? 1 : 0;
    }
    Check(marked && end.outcome == archive::ScanOutcome::kDone && end.found == count && Listed(saved) &&
              !Listed(ids[7]),
          "a save during the scan is listed, and a delete is not" + Said(end));
    Check(followed == static_cast<int>(ids.size()) - 2, "each mark stands: " + std::to_string(followed));
    CheckIndexMatchesCard("after a scan with writes during it");
}

// One at a time, and never beside an Archive; Reading() while it runs; and it waits for another read to end.
void TestScanAlone()
{
    s_worker_fails = true;
    s_scans.clear();
    Check(!archive::StartScan(OnScan, &s_scans) && s_scans.empty(), "a task refused starts no scan");
    bool second = true, archived = true, reading = false;
    s_on_scan = [&](const archive::ScanProgress &progress) {
        if (progress.outcome == archive::ScanOutcome::kReading) {
            second = archive::StartScan(OnScan, &s_scans);
            archived = archive::StartArchive(OnArchive, &s_reports);
            reading = archive::Reading();
        }
    };
    Check(Scan().outcome == archive::ScanOutcome::kDone && !second && !archived && reading && !archive::Reading(),
          "a scan refuses a second and an Archive, and is Reading() until it ends");
    s_on_scan = nullptr;
    bool beside = true;
    s_reports.clear();
    Check(archive::StartArchive(
              [](const archive::ArchiveProgress &, void *started) {
                  *static_cast<bool *>(started) = archive::StartScan(OnScan, &s_scans);
              },
              &beside) &&
              !beside,
          "and an Archive refuses a scan");

    archive::InvalidateIndex();
    static int waits = 0;
    waits = 0;
    int runs = 0;
    s_mid_listing = [&runs] {
        const int before = s_card_runs;
        host_stub::g_task_delay = [](TickType_t) {
            if (++waits == 3) {
                (void)archive::StopScan();
            }
        };
        Check(Scan().outcome == archive::ScanOutcome::kStopped, "Stop ends a scan that waits for another read");
        host_stub::g_task_delay = nullptr;
        runs = s_card_runs - before;
    };
    (void)archive::ListRecordings();
    Check(waits == 3 && runs == 0, "while a listing reads, the scan waits and takes no hold of its own");
}

// Scan files (APP_ARCHITECTURE §12), on a card of its own.
void TestScanFiles()
{
    std::error_code ec;
    std::string folder = (fs::temp_directory_path(ec) / "folloup_scan_XXXXXX").string();
    if (ec || mkdtemp(folder.data()) == nullptr) {
        Check(false, "the scan's card: a temporary folder");
        return;
    }
    const std::string old_mount = s_mount;
    s_mount = folder;
    ++s_mount_generation;
    std::fill(s_flash.begin(), s_flash.end(), 0xFF);
    Check(archive::Refresh(), "the scan's card is read");
    std::vector<std::string> ids;
    for (int i = 0; i < 12; ++i) {
        ids.push_back(Save(archive::RecordingTag::kNote).recording_id);
    }
    Check(archive::SaveTranscript(ids[1], "tap the M3 holes").transcript_saved, "words to keep");
    TestScanMatchesCard(ids);  // leaves the card one of ids less and one more
    TestScanHolds(12);
    TestScanLeavesLists(ids, 12);
    TestScanOvertaken(ids);
    TestScanUnread(ids, 12);
    TestScanNoIndex(ids);

    // From the flash's copy alone, a scan is the card's read too: the handler hears it, with nothing changed.
    Check(archive::FlushCache(), "the copy is written");
    archive::InvalidateIndex();
    Check(archive::LoadCache() && !archive::CardRead(), "the copy loads, the card not read");
    const size_t events = s_events.size();
    Check(Scan().outcome == archive::ScanOutcome::kDone && archive::CardRead() && s_events.size() == events + 1,
          "a scan reads the card against it, and tells the handler");
    TestScanKeepsWrites(ids, 12);
    TestScanAlone();

    fs::remove_all(folder, ec);
    s_mount = old_mount;
    ++s_mount_generation;
    (void)archive::Refresh();
}

void TestResetForFormat()
{
    s_events.clear();
    archive::ResetForFormat();
    Check(Counts(archive::GetSnapshot(), 0, 0, 0, 0, 0), "after a format the counts are empty");
    Check(s_events.size() == 1 && Counts(s_events.back(), 0, 0, 0, 0, 0), "and the handler hears it");
}

}  // namespace

int main()
{
    std::error_code ec;
    std::string folder = (fs::temp_directory_path(ec) / "folloup_archive_XXXXXX").string();
    if (ec || mkdtemp(folder.data()) == nullptr) {
        std::printf("archive test: no temporary folder\n");
        return 1;
    }
    s_mount = folder;
    host_stub::g_task_create = RunInline;

    std::string note_id, task_id, idea_id;
    TestSnippetOf();
    TestEmptyCard();
    TestSaves(&note_id, &task_id, &idea_id);
    TestMarks(note_id, task_id, idea_id);
    TestTranscriptAndLoad(note_id);
    TestCorruptMetadata();
    TestFailedScanKeepsCounts();
    TestDelete(note_id, task_id);
    TestIndex();
    TestIndexSetAside();
    TestIndexKept(TestIndexEdges());
    TestScanInFlight();
    TestWorkerRefused();
    TestWorkerScanFails();
    TestArchive();
    TestCache();
    TestReadBehindMeetsCard();
    TestJournalMoveFails();
    TestReadTranscript();
    TestScanFiles();
    TestResetForFormat();

    fs::remove_all(folder, ec);
    std::printf("archive test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
