// Host test of the recording archive (components/recording_archive_service) against a real folder on the computer,
// with no board: the storage service is stood in for by a mkdtemp folder as the card's mount point, and the archive's
// own code writes, checks, scans, lists, marks, loads and moves to the trash there with cJSON's real source
// (FOLLOUP_UI_PORT §19). It checks that a save lands in recordings/ or todos/ by its tag, that the counts follow each
// save, mark and delete, that a delete moves the files to trash/<folder>/ and never overwrites one there, that a
// corrupt metadata file is skipped, that an absent folder lists as empty with ESP_OK, that a failed check keeps the
// index it had, and that the event handler fires when the lists change. TestIndex holds the index to its promise: each
// write runs once on the card, a listing from the index runs none, and the index lists and counts what a whole read of
// the card does.
// TestCheck and those after it hold the check of the card to its promise: one listing of the folders in one hold, eight
// changed recordings at most read again in a second, none read that the index never had, and one due after a wake, a
// remount, a failed write and a write no index stood for.
// TestUnseenCard: a card with recordings and no index of it lists none until Scan files, and says so.
// TestCache holds the index's copy in the flash to its promise, on a stand-in for the flash that keeps NOR's rules:
// a boot lists from the copy, the check against the card keeps what was written meanwhile, and a copy cut short,
// corrupt, too big or of another card never loads; a new recording is in it with no wait; eight cards' copies stand
// apart, a ninth takes the slot of the one used longest ago, and a format clears one card's.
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
#include <thread>
#include <unistd.h>
#include <utility>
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
int s_cached_runs = 0;    // those of them that kept the card's sectors for the next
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

bool s_worker_fails = false;  // the next task the archive starts is refused, as xTaskCreateWithCaps refuses one

int s_cache_kicks = 0;  // the cache task asked for: not run when asked, as it may wait for quiet; a test runs it
void (*s_cache_task)(void *) = nullptr;  // that task, for a test to run

// The archive's tasks run inline on the test's thread, so an Archive or a scan has ended when its start returns.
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
    task(arg);
    return pdPASS;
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

// The computer's folder needs no cache: the stand-in counts what goes through one.
class SectorCache {};
CachedReads::CachedReads() = default;
CachedReads::~CachedReads() = default;
esp_err_t CachedReads::Run(MountedFilesystemHandler handler, void *context)
{
    ++s_cached_runs;
    return RunWithMountedFilesystem(handler, context);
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

    // A card with neither folder yet: the check finds it empty, and the listing too, with ESP_OK.
    Check(archive::CheckCard(), "an empty card checks");
    Check(Counts(archive::GetSnapshot(), 0, 0, 0, 0, 0), "an empty card counts nothing");
    Check(s_events.size() == 1, "the first check of a card tells the handler");
    esp_err_t status = ESP_FAIL;
    Check(archive::ListRecordings(&status).empty() && status == ESP_OK, "absent folders list as empty with ESP_OK");
    uint64_t card = 0;
    Check(!archive::UnseenCard(&card), "an empty card has nothing to scan for");
    Check(archive::CheckCard() && s_events.size() == 1, "a check with nothing changed sends no event");
}

// `id` is in the lists, which a check due runs first.
bool Listed(const std::string &id)
{
    for (const archive::RecordingEntry &entry : archive::ListRecordings()) {
        if (entry.recording_id == id) {
            return true;
        }
    }
    return false;
}

// The words the lists show of `id`.
std::string Snippet(const std::string &id)
{
    for (const archive::RecordingEntry &entry : archive::ListRecordings()) {
        if (entry.recording_id == id) {
            return entry.snippet;
        }
    }
    return "not listed";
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

    Check(archive::MarkRecordingFollowUp(note_id, true), "a Note is made a follow-up");
    Check(Counts(archive::GetSnapshot(), 3, 2, 1, 1, 1), "the follow-up count follows the mark");
    Check(s_events.back().follow_up_recording_count == 1, "the handler hears the follow-up");
    // A completed follow-up stays a row of Follow-ups, so it is still counted; a Note's is no To-do done
    // (FOLLOUP_UI_PORT §5).
    Check(archive::MarkRecordingCompleted(note_id, true), "a Note's follow-up is completed");
    Check(Counts(archive::GetSnapshot(), 3, 2, 1, 1, 1), "still counted in Follow-ups, and not as a to-do done");
    Check(archive::MarkRecordingCompleted(note_id, false), "and made open again");

    Check(archive::MarkRecordingCompleted(task_id, false), "a To-do is marked open again");
    Check(Counts(archive::GetSnapshot(), 3, 2, 1, 0, 1), "the to-do is open again");

    // A To-do that is a follow-up has one done state: marked done it counts in the tracker, and the pin coming or going
    // leaves it as it is (FOLLOUP_UI_PORT §5).
    Check(archive::MarkRecordingFollowUp(task_id, true) && archive::MarkRecordingCompleted(task_id, true),
          "a To-do is made a follow-up and marked done");
    Check(Counts(archive::GetSnapshot(), 3, 2, 1, 1, 2), "the tracker counts it done, and Follow-ups still has it");
    Check(archive::MarkRecordingFollowUp(task_id, false), "its follow-up is removed");
    Check(Counts(archive::GetSnapshot(), 3, 2, 1, 1, 1), "it is a to-do done all the same");
    Check(archive::MarkRecordingCompleted(task_id, false), "and it is open again");
    Check(Counts(archive::GetSnapshot(), 3, 2, 1, 0, 1), "the tracker goes back");

    Check(!archive::MarkRecordingCompleted("rec_missing", true), "a mark on a recording not on the card fails");
    Check(!archive::MarkRecordingFollowUp("", true), "a mark with no id fails");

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
    Check(Scan().outcome == archive::ScanOutcome::kDone, "a card with a corrupt file still scans");
    Check(Counts(archive::GetSnapshot(), 3, 2, 1, 0, 1), "a corrupt .json is not counted");
    esp_err_t status = ESP_FAIL;
    Check(archive::ListRecordings(&status).size() == 3 && status == ESP_OK && s_events.empty(),
          "a corrupt .json is not listed");

    // A recording a computer put on the card: the check leaves it out, Scan files brings it in.
    WriteAll(fs::path(s_mount) / "todos" / "rec_extra.json", "{\"tag\":\"task\",\"completed\":true}");
    Check(archive::CheckCard() && s_events.empty() && !Listed("rec_extra"),
          "the check leaves out a recording the index never had");
    Check(Scan().outcome == archive::ScanOutcome::kDone && s_events.size() == 1 &&
              Counts(s_events.back(), 4, 2, 2, 1, 1),
          "Scan files lists it, and tells the changed count");
    std::error_code ec;
    fs::remove(fs::path(s_mount) / "todos" / "rec_extra.json", ec);
    Check(archive::CheckCard() && s_events.size() == 2 && Counts(s_events.back(), 3, 2, 1, 0, 1),
          "and the check tells it gone from the card");
}

void TestFailedCheckKeepsIndex()
{
    s_events.clear();
    s_card_fails = true;
    Check(!archive::CheckCard(), "a check the card fails reports it");
    Check(Counts(archive::GetSnapshot(), 3, 2, 1, 0, 1), "a failed check keeps the counts it had");
    Check(s_events.empty() && !archive::IndexStands(), "it sends no event, and a check is still due");
    esp_err_t status = ESP_FAIL;
    Check(archive::ListRecordings(&status).size() == 3 && status == ESP_OK, "the index it had is still listed");
    s_card_fails = false;
    Check(archive::ListRecordings(&status).size() == 3 && archive::IndexStands(), "the next listing checks the card");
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

// The holds of the bus the next listing takes: none from the index, one for a check that finds nothing changed, two for
// one that reads a recording again.
int HoldsToList(const std::string &what)
{
    esp_err_t status = ESP_FAIL;
    const int runs = s_card_runs;
    (void)archive::ListRecordings(&status);
    Check(status == ESP_OK, what + ": it lists");
    return s_card_runs - runs;
}

// What the index gives against what the card holds, which Scan files reads whole: the listing entry for entry, and the
// counts.
void CheckIndexMatchesCard(const std::string &when)
{
    esp_err_t status = ESP_FAIL;
    const std::vector<archive::RecordingEntry> indexed = Sorted(archive::ListRecordings(&status));
    const archive::Snapshot indexed_counts = archive::GetSnapshot();
    Check(status == ESP_OK, when + ": the index lists");
    Check(Scan().outcome == archive::ScanOutcome::kDone, when + ": the card scans");
    const archive::Snapshot scanned = archive::GetSnapshot();
    Check(Counts(indexed_counts, scanned.recording_count, scanned.notes_recording_count, scanned.todo_recording_count,
                 scanned.completed_todo_count, scanned.follow_up_recording_count),
          when + ": the index's counts are a scan's");
    const std::vector<archive::RecordingEntry> read = Sorted(archive::ListRecordings(&status));
    bool same = indexed.size() == read.size();
    std::string differs;
    for (size_t i = 0; same && i < read.size(); ++i) {
        same = SameEntry(indexed[i], read[i]);
        if (!same) {
            differs = ", " + read[i].recording_id + " \"" + indexed[i].snippet + "\" and \"" + read[i].snippet + "\"";
        }
    }
    Check(same, when + ": the index lists what the card holds (" + std::to_string(indexed.size()) + " and " +
                    std::to_string(read.size()) + differs + ")");
}

// A write runs once on the card and tells the handler, with no other read of it; a listing from the index runs none
// (APP_ARCHITECTURE §12).
void TestIndex()
{
    esp_err_t status = ESP_FAIL;
    Check(archive::CheckCard(), "the card checks before the index");
    int runs = s_card_runs;
    (void)archive::ListRecordings(&status);
    Check(status == ESP_OK && s_card_runs == runs, "a listing with the index reads no card");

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
    one_run(archive::MarkRecordingFollowUp(note.recording_id, true), "a follow-up marked in the index");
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

// A card of a test's own, in a new folder and with a new identity, then the one before it back, whole.
class OwnCard {
public:
    explicit OwnCard(const char *name) : before_(s_mount), identity_(s_card_identity)
    {
        std::error_code ec;
        folder_ = (fs::temp_directory_path(ec) / (std::string("folloup_") + name + "_XXXXXX")).string();
        made_ = !ec && mkdtemp(folder_.data()) != nullptr;
        Check(made_, std::string(name) + ": a temporary folder");
        if (made_) {
            s_mount = folder_;
            s_card_identity += 1000;
            ++s_mount_generation;
        }
    }
    ~OwnCard()
    {
        if (made_) {
            std::error_code ec;
            fs::remove_all(folder_, ec);
            s_mount = before_;
            s_card_identity = identity_;
            ++s_mount_generation;
            Check(Scan().outcome == archive::ScanOutcome::kDone, "the card before it is read again");
        }
    }
    OwnCard(const OwnCard &) = delete;
    OwnCard &operator=(const OwnCard &) = delete;
    bool made() const { return made_; }

private:
    std::string before_, folder_;
    uint64_t identity_;
    bool made_ = false;
};

// When a check of the card is due, and what it costs: one hold to list the folders, a second only to read what changed.
// Returns a Note it saved.
std::string TestCheckDue()
{
    const archive::SaveResult task = Save(archive::RecordingTag::kTask);
    Check(task.success && HoldsToList("the index stands") == 0, "with no check due the listing is the index's");
    (void)archive::TakeCheckAsked();
    Check(!archive::MarkRecordingCompleted("rec_missing", true) && !archive::TakeCheckAsked() &&
              HoldsToList("a mark on no recording") == 0,
          "a mark on no recording makes no check due");

    // The chip woke from light sleep: the card may have been swapped with no mount.
    size_t events = s_events.size();
    archive::InvalidateIndex();
    Check(!archive::IndexStands() && archive::TakeCheckAsked() && !archive::TakeCheckAsked(),
          "a wake makes a check due, which is told once");
    Check(HoldsToList("after the wake") == 1 && archive::IndexStands() && s_events.size() == events,
          "the next listing runs it in one hold, and an unchanged card tells no one");
    archive::InvalidateIndex();
    int runs = s_card_runs;
    Check(archive::MarkRecordingCompleted(task.recording_id, true) && s_card_runs == runs + 1 &&
              s_events.size() == events + 1,
          "a write before that check takes its own hold alone, and the index follows it");
    Check(HoldsToList("the check after it") == 1 && s_events.size() == events + 1,
          "and one check follows, which finds the write's own stamps");

    // A write the card fails may have left a file half-written, whatever its stamps say.
    s_card_fails = true;
    Check(!archive::MarkRecordingCompleted(task.recording_id, false), "a mark the card fails is refused");
    s_card_fails = false;
    Check(archive::TakeCheckAsked() && HoldsToList("after a failed write") == 2, "its recording is read again");

    // With the card out, the index is never given as the card's listing.
    runs = s_card_runs;
    s_card_out = true;
    esp_err_t status = ESP_OK;
    Check(archive::ListRecordings(&status).empty() && status != ESP_OK && s_card_runs == runs,
          "with no card mounted nothing is listed, and the bus not taken");
    s_card_out = false;

    // Another mount of the same card: the index in RAM is checked, not read again.
    ++s_mount_generation;
    events = s_events.size();
    Check(!archive::IndexStands() && HoldsToList("a remount") == 1 && s_events.size() == events + 1,
          "after a remount the listing checks the card, and the handler is told its index stands");
    ++s_mount_generation;
    runs = s_card_runs;
    events = s_events.size();
    const std::string saved = Save(archive::RecordingTag::kNote).recording_id;
    Check(s_card_runs == runs + 1 && s_events.size() == events && archive::TakeCheckAsked(),
          "a save under a mount not yet checked takes its own hold alone, and leaves a check due");
    Check(HoldsToList("the check of that mount") == 2 && Listed(saved) && s_events.size() == events + 1,
          "which reads what was saved, though the index never had it, and tells the handler once");
    CheckIndexMatchesCard("after a wake, a failed write and two remounts");
    return saved;
}

// Writes, remounts and a failure that land while a check has the folders' names.
void TestCheckOvertaken(const std::string &note_id)
{
    std::string saved;
    archive::InvalidateIndex();
    s_mid_listing = [&] {
        saved = Save(archive::RecordingTag::kNote).recording_id;
        (void)archive::DeleteRecording(note_id);
    };
    Check(HoldsToList("writes during a check") == 3 && Listed(saved) && !Listed(note_id) && archive::IndexStands(),
          "a save and a delete during a check stay as they were written, with no other check due");
    CheckIndexMatchesCard("after writes during a check");

    // The status task's check runs between a save's write and its step into an index that does not stand yet.
    ++s_mount_generation;
    s_mid_listing = [] { (void)archive::ListRecordings(); };
    const archive::SaveResult raced = Save(archive::RecordingTag::kTask);
    int listed = 0;
    for (const archive::RecordingEntry &entry : archive::ListRecordings()) {
        listed += entry.recording_id == raced.recording_id ? 1 : 0;
    }
    Check(!s_mid_listing && listed == 1, "a save a check overtook is listed once (" + std::to_string(listed) + ")");

    archive::InvalidateIndex();
    s_mid_listing = [] { ++s_mount_generation; };
    Check(HoldsToList("a remount during a check") == 2 && archive::IndexStands(),
          "a card remounted during a check is checked once more, from the start");
    archive::InvalidateIndex();
    s_mid_listing = [] {
        ++s_mount_generation;
        s_mid_listing = [] { ++s_mount_generation; };
    };
    esp_err_t status = ESP_OK;
    Check(archive::ListRecordings(&status).empty() && status != ESP_OK && !archive::IndexStands(),
          "remounted again, nothing stands on a card read across two mounts");
    Check(HoldsToList("the check after them") == 1, "and the next check makes it stand");

    // The card fails between the check's two holds: the index is as it was, and what it would have read still is due.
    s_card_fails = true;
    (void)archive::MarkRecordingFollowUp(saved, true);
    s_card_fails = false;
    s_mid_listing = [] { s_card_fails = true; };
    Check(!archive::CheckCard() && !archive::IndexStands(), "a card that fails the second hold fails the check");
    s_card_fails = false;
    Check(HoldsToList("the check after a failed one") == 2 && archive::IndexStands(),
          "and the next reads the recording a failed write left");
}

// A write between a check's second hold and what it read being taken, and a check that fails after a remount.
void TestCheckRereadOvertaken()
{
    const std::string saved = Save(archive::RecordingTag::kNote).recording_id;
    // A mark lands as the check has read that recording again, and before what it read is taken: the mark stays.
    const int marked = archive::GetSnapshot().follow_up_recording_count;
    WriteAll(fs::path(s_mount) / "recordings" / (saved + ".txt"), "words from a computer");
    archive::InvalidateIndex();
    s_mid_listing = [&] {
        s_mid_listing = [&] { (void)archive::MarkRecordingFollowUp(saved, true); };
    };
    Check(HoldsToList("a mark as its recording is read again") == 3 &&
              archive::GetSnapshot().follow_up_recording_count == marked + 1,
          "a mark written while a check reads the recording again is not undone by what it read");
    CheckIndexMatchesCard("after a mark during a check's second hold");

    // The same card out and in, failing its check: the index stands, still to be checked.
    ++s_mount_generation;
    s_card_fails = true;
    (void)archive::ListRecordings();
    s_card_fails = false;
    Check(!archive::IndexStands() && HoldsToList("back and failing once") == 1 && archive::IndexStands(),
          "a card put back whose check fails is checked by the next listing");
}

// A save, a transcript or a delete the card fails asks for a check, which reads the recording it named.
void TestCheckAfterFailedWrites()
{
    const std::string id = Save(archive::RecordingTag::kNote).recording_id;
    (void)archive::TakeCheckAsked();
    const auto fails = [](const std::string &what, const std::function<bool()> &write, int holds) {
        Check(archive::IndexStands(), what + ": no check is due before it");
        s_card_fails = true;
        Check(!write(), what + " fails with the card");
        s_card_fails = false;
        Check(archive::TakeCheckAsked() && !archive::IndexStands() && HoldsToList(what) == holds,
              what + " that failed is followed by a check of the card");
    };
    fails("a save", [] { return Save(archive::RecordingTag::kNote).success; }, 1);  // it has no recording to name
    fails("a transcript", [&] { return archive::SaveTranscript(id, "Tap the M3 holes").transcript_saved; }, 2);
    fails("a delete", [&] { return archive::DeleteRecording(id); }, 2);
    Check(archive::DeleteRecording(id), "and with the card back the delete lands");
}

// The recordings changed on the card behind the Sticky's back: at most eight read again a check, by their files' size
// and date alone, and what does not read keeps what the lists had of it.
void TestCheckReadsChanged()
{
    const OwnCard own("check");
    if (!own.made()) {
        return;
    }
    Check(archive::CheckCard(), "the check's card is checked");
    std::vector<std::string> ids;
    for (int i = 0; i < 12; ++i) {
        ids.push_back(Save(archive::RecordingTag::kNote).recording_id);
    }
    const auto json = [](const std::string &id) { return fs::path(s_mount) / "recordings" / (id + ".json"); };
    const auto done = [] { return archive::GetSnapshot().follow_up_recording_count; };
    const std::string follow = "{\"tag\":\"note\",\"follow_up\":true,\"time_valid\":false}";
    for (int i = 0; i < 10; ++i) {
        WriteAll(json(ids[i]), follow);
    }
    const size_t events = s_events.size();
    archive::InvalidateIndex();
    Check(HoldsToList("ten changed") == 2 && done() == 8 && s_events.size() == events + 1,
          "of ten changed the check reads eight, in one hold, and tells once: " + std::to_string(done()));
    archive::InvalidateIndex();
    Check(HoldsToList("the two left") == 2 && done() == 10, "and the next check reads the other two");
    archive::InvalidateIndex();
    Check(HoldsToList("none left") == 1, "then none is read again");

    // One gone, one made a To-do's file on a computer, one no longer metadata, one that does not read.
    std::error_code ec;
    fs::remove(json(ids[0]), ec);
    fs::create_directories(fs::path(s_mount) / "todos", ec);
    fs::rename(json(ids[1]), fs::path(s_mount) / "todos" / (ids[1] + ".json"), ec);
    WriteAll(json(ids[2]), "{ not metadata");
    WriteAll(json(ids[3]), follow + "   ");
    fs::permissions(json(ids[3]), fs::perms::none, ec);
    archive::InvalidateIndex();
    Check(HoldsToList("four changed") == 2 && !Listed(ids[0]) && Listed(ids[1]) && !Listed(ids[2]) && Listed(ids[3]) &&
              archive::GetSnapshot().recording_count == 10,
          "the gone and the corrupt leave the lists, the moved and the unread stay");
    for (const archive::RecordingEntry &entry : archive::ListRecordings()) {
        Check(entry.recording_id != ids[1] || entry.metadata_path.find("/todos/") != std::string::npos,
              "the moved one is listed where it now is");
    }
    archive::InvalidateIndex();
    Check(HoldsToList("the unread one") == 2, "one that did not read is read again by the next check");
    fs::permissions(json(ids[3]), fs::perms::owner_read | fs::perms::owner_write, ec);
    archive::InvalidateIndex();
    (void)HoldsToList("once it reads");
    archive::InvalidateIndex();
    Check(HoldsToList("after it read") == 1, "until it does");
}

// Eight recordings whose files never read, first by name, and a ninth changed: they take only the places it leaves, so
// the next check reads it. Once for eight whose metadata does not read, once for eight whose words do not.
void TestCheckEightUnread(const std::string &suffix)
{
    const OwnCard own("unread");
    if (!own.made()) {
        return;
    }
    Check(archive::CheckCard(), "the unread files' card is checked");
    std::vector<std::string> ids;
    for (int i = 0; i < 9; ++i) {
        ids.push_back(Save(archive::RecordingTag::kNote).recording_id);
        Check(archive::SaveTranscript(ids.back(), "Print the bracket").transcript_saved, "its words");
    }
    const auto file = [](const std::string &id, const std::string &ending) {
        return fs::path(s_mount) / "recordings" / (id + ending);
    };
    std::error_code ec;
    for (int i = 0; i < 8; ++i) {
        WriteAll(file(ids[i], suffix), "changed, and not to be read");
        fs::permissions(file(ids[i], suffix), fs::perms::none, ec);
    }
    archive::InvalidateIndex();
    Check(HoldsToList("eight that do not read") == 2 && archive::GetSnapshot().recording_count == 9,
          "eight whose " + suffix + " does not read stay listed");
    WriteAll(file(ids[8], ".json"), "{\"tag\":\"note\",\"follow_up\":true,\"time_valid\":false}");
    archive::InvalidateIndex();
    Check(HoldsToList("a ninth changed") == 2 && archive::GetSnapshot().follow_up_recording_count == 1,
          "and leave a ninth its place in the next check (" + suffix + ")");
}

// A transcript on the card that does not read keeps the words the lists had of it, and none keeps Archive waiting.
void TestCheckUnreadWords(const std::string &note_id)
{
    const fs::path words = fs::path(s_mount) / "recordings" / (note_id + ".txt");
    Check(archive::SaveTranscript(note_id, "Print the bracket in PETG").transcript_saved, "words to make unreadable");
    std::error_code ec;
    WriteAll(words, "Print the bracket in ABS, slowly");
    fs::permissions(words, fs::perms::none, ec);
    archive::InvalidateIndex();
    Check(HoldsToList("unreadable words") == 2 && Snippet(note_id) == "Print the bracket in PETG" &&
              archive::IndexStands() && archive::CountArchivable() >= 0,
          "unreadable words leave the ones the lists had, the index standing: " + Snippet(note_id));
    archive::InvalidateIndex();
    Check(HoldsToList("still unreadable") == 2, "and are read again by the next check");
    fs::permissions(words, fs::perms::owner_read | fs::perms::owner_write, ec);
    archive::InvalidateIndex();
    Check(HoldsToList("readable again") == 2 && Snippet(note_id) == "Print the bracket in ABS, slowly",
          "until they read: " + Snippet(note_id));
}

// A card with recordings and no index of it, in RAM or in the flash: none is listed until Scan files, and it says so.
void TestUnseenCard()
{
    // The card before it goes with a change its copy in the flash has not taken yet.
    Check(archive::DeleteRecording(Save(archive::RecordingTag::kNote).recording_id), "a change on the card before");
    const OwnCard own("unseen");
    if (!own.made()) {
        return;
    }
    std::fill(s_flash.begin(), s_flash.end(), 0xFF);
    WriteAll(s_mount + "/one", "");
    std::error_code ec;
    fs::create_directories(fs::path(s_mount) / "recordings", ec);
    for (const char *id : {"rec_1_1", "rec_2_2"}) {
        WriteAll(fs::path(s_mount) / "recordings" / (std::string(id) + ".json"), "{\"tag\":\"note\"}");
    }
    // The flash could not be looked in: the card is not taken for one never seen.
    uint64_t card = 0;
    s_worker_fails = true;
    Check(!archive::CheckCard() && !archive::UnseenCard(&card) && archive::CountArchivable() < 0,
          "with no task to read the flash the check fails, and says nothing of the card");

    // A save lands while the first check has the names: no index stands yet, so the check after it reads the save.
    std::string during;
    s_mid_listing = [&] { during = Save(archive::RecordingTag::kNote).recording_id; };
    const size_t events = s_events.size();
    int runs = s_card_runs;
    Check(archive::CheckCard() && s_card_runs == runs + 2 && s_events.size() == events + 1,
          "the check lists the folders in one hold and reads no recording");
    Check(archive::UnseenCard(&card) && card == s_card_identity && archive::GetSnapshot().recording_count == 0,
          "the card holds recordings the lists lack");
    archive::index_cache::Bytes copy;
    bool last_used = false;
    Check(archive::FlushCache() && !archive::index_cache::Load(s_store, s_card_identity, &copy, &last_used),
          "and gets no empty copy for what was due of the card before, which would make it a card seen");
    const fs::path during_json = fs::path(s_mount) / "recordings" / (during + ".json");
    fs::permissions(during_json, fs::perms::none, ec);
    Check(archive::TakeCheckAsked() && !Listed(during), "a save made meanwhile, when it does not read, is not listed");
    fs::permissions(during_json, fs::perms::owner_read | fs::perms::owner_write, ec);
    archive::InvalidateIndex();
    Check(archive::TakeCheckAsked() && Listed(during) && !Listed("rec_1_1"),
          "the next check reads it, and it is listed, alone");
    const std::string saved = Save(archive::RecordingTag::kTask).recording_id;
    Check(archive::ListRecordings().size() == 2 && Listed(saved) && archive::UnseenCard(&card),
          "what is saved from now on is listed, and the card still has more");
    archive::InvalidateIndex();
    ++s_mount_generation;
    Check(!archive::UnseenCard(&card), "taken out, it is not told of");
    ++s_mount_generation;
    Check(HoldsToList("the card out and in") == 1 && archive::UnseenCard(&card), "out and in, it still has");
    s_mid_listing = [] { s_card_fails = true; };
    (void)Scan();
    s_card_fails = false;
    Check(archive::UnseenCard(&card), "a scan that fails brings nothing in");
    const archive::ScanProgress end = Scan();
    Check(end.outcome == archive::ScanOutcome::kDone && end.found == 4 && Listed("rec_1_1") &&
              !archive::UnseenCard(&card),
          "Scan files lists them, and the card is one seen");
}

// A card whose serial did not read has no index in the flash and is never known again.
void TestCardWithNoIdentity()
{
    const OwnCard own("no_identity");
    if (!own.made()) {
        return;
    }
    Check(archive::CheckCard() && Save(archive::RecordingTag::kNote).success, "a card checked, and a recording on it");
    uint64_t card = 1;
    s_card_identity = 0;
    ++s_mount_generation;
    Check(archive::CheckCard() && archive::UnseenCard(&card) && card == 0 && archive::ListRecordings().empty(),
          "a card with no identity is unseen at each mount");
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
    Check(archive::MarkRecordingFollowUp(card.follow_up, true) &&
              archive::MarkRecordingCompleted(card.done_todo, true) &&
              archive::MarkRecordingFollowUp(done_follow_up, true) &&
              archive::MarkRecordingCompleted(done_follow_up, true),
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
    Check(archive::CheckCard() && archive::GetSnapshot().recording_count == kept + 15 &&
              !Exists(fs::path(s_mount) / "archive"),
          "past 100 nothing moves by itself: a save and a check keep all 115");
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

// A move that fails: nothing moved, and a check due that reads the recording again.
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
    Check(s_card_runs == runs + 1 && !archive::IndexStands() && archive::TakeCheckAsked(),
          "and a check of the card is due (" + std::to_string(s_card_runs - runs) + " runs)");
    s_reports.clear();
    s_mid_listing = [] { s_card_pulled = true; };
    (void)archive::ArchiveOlder(OnArchive, &s_reports);
    s_card_pulled = false;
    Check(Reported({{.outcome = archive::ArchiveOutcome::kNoCard, .moved = 0, .total = 1}}),
          "one that fails as the card is pulled, still mounted, says it is gone: " + Reports());
    fs::remove(fs::path(s_mount) / "archive", ec);
    fs::rename(saved_archive, fs::path(s_mount) / "archive", ec);
}

// A power cut part way through a hold: one recording's `.wav` moved, the rest not; the next check finishes it.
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
          "the next check finishes the cut move: the recording is whole in archive/ and not listed");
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
          "and the card is scanned: the Note in recordings/, the done To-do in todos/");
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
// a hold, each hold's journal first; a power cut's half-move is finished by the next check; the bench's restore moves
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
    // A To-do done in one list alone, as a card may hold it, is done; the next mark brings both flags in step.
    for (const bool by_follow_up : {false, true}) {
        archive::RecordingMetadata todo = {.tag = archive::RecordingTag::kTask, .completed = !by_follow_up,
                                           .follow_up = true, .follow_up_completed = by_follow_up};
        Check(archive::Done(todo) && archive::Archivable(todo), "done by either flag");
        archive::SetFollowUp(todo, true);
        Check(todo.completed && todo.follow_up && todo.follow_up_completed, "pinned again, still done, by both flags");
        archive::SetDone(todo, false);
        Check(!archive::Done(todo) && !todo.completed && todo.follow_up, "open again, by both flags, still a follow-up");
    }
    // A follow-up the old firmware completed has `follow_up` cleared: opened again, it is an open follow-up.
    for (const archive::RecordingTag tag : {archive::RecordingTag::kNote, archive::RecordingTag::kTask}) {
        archive::RecordingMetadata old = {.tag = tag, .follow_up_completed = true};
        archive::SetDone(old, false);
        Check(!archive::Done(old) && old.follow_up, "a follow-up the old completed opens again, still a follow-up");
    }
    archive::RecordingMetadata note = {.tag = archive::RecordingTag::kNote, .completed = true, .follow_up = true};
    Check(!archive::Done(note), "a Note is done only as a follow-up");
    archive::SetDone(note, true);
    archive::SetFollowUp(note, true);
    Check(!archive::Done(note) && note.follow_up, "a Note followed up again starts open");

    const OwnCard own("archive_older");
    if (!own.made()) {
        return;
    }
    Check(archive::CountArchivable() == -1, "with the card not checked, what Archive would move is not known");
    s_card_fails = true;
    s_reports.clear();
    (void)archive::ArchiveOlder(OnArchive, &s_reports);
    s_card_fails = false;
    Check(Reported({{.outcome = archive::ArchiveOutcome::kFailed, .moved = 0, .total = 0}}),
          "and on a card that does not check Archive fails: " + Reports());
    s_reports.clear();
    (void)archive::ArchiveOlder(OnArchive, &s_reports);
    Check(Reported({{.outcome = archive::ArchiveOutcome::kNothing, .moved = 0, .total = 0}}),
          "else it checks the card first: " + Reports());

    ArchiveCard card = TestArchiveAtHundred();
    TestArchiveMovesOlder(&card);
    const std::string oldest = TestArchiveRefusedMove(card);
    TestArchiveEveryPickRefused(card, oldest);
    TestArchiveMoveFails();
    TestArchiveCutMove(card);
    TestArchiveRestore(card);
    TestArchiveOnItsTask();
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

// The power off and on, as far as the archive can tell: a card with no identity and no files was in since, so the index
// in RAM is not this card's, and what was not yet written to the flash is lost.
void Reboot()
{
    const std::string mount = s_mount;
    const uint64_t identity = s_card_identity;
    s_mount += "_none";
    s_card_identity = 0;
    ++s_mount_generation;
    Check(archive::CheckCard(), "a card with nothing on it checks");
    s_mount = mount;
    s_card_identity = identity;
    ++s_mount_generation;
}

// What the card's copy in the flash lists, the card itself not answering at the boot.
std::vector<std::string> CopyRows()
{
    Reboot();
    s_card_fails = true;
    Check(!archive::CheckCard(), "a card that does not answer fails the check");
    std::vector<std::string> rows = Rows();
    s_card_fails = false;
    return rows;
}

bool CopyLists(const std::string &id, const std::string &mark = "")
{
    const std::vector<std::string> rows = CopyRows();
    return std::any_of(rows.begin(), rows.end(), [&](const std::string &row) {
        return row.compare(0, id.size() + 1, id + "|") == 0 && row.find(mark) != std::string::npos;
    });
}

// A boot: the index from the copy, held against one listing of the card's folders, and the handler told once.
void TestCacheBoot(const std::vector<std::string> &rows, const archive::Snapshot &counts)
{
    Check(CopyRows() == rows && archive::CountArchivable() == 0, "on a card that fails the copy is listed all the same");
    Reboot();
    const int runs = s_card_runs;
    const size_t events = s_events.size();
    Check(archive::CheckCard() && s_card_runs == runs + 1 && s_events.size() == events + 1,
          "a boot takes one hold of the card, and tells the handler once");
    Check(Rows() == rows && s_card_runs == runs + 1, "the lists are the card's, words and marks, with no other read");
    Check(Counts(archive::GetSnapshot(), counts.recording_count, counts.notes_recording_count,
                 counts.todo_recording_count, counts.completed_todo_count, counts.follow_up_recording_count),
          "and so are the counts");
    uint64_t card = 0;
    Check(!archive::UnseenCard(&card) && archive::CountArchivable() == 0,
          "the card is one seen before, and Archive can count at once");
}

// The check of the card against its copy keeps a save made meanwhile, and lets go what the card lost. Returns the save.
std::string TestCacheChecked(const std::vector<std::string> &ids, const archive::Snapshot &counts)
{
    std::error_code ec;
    for (const char *suffix : {".wav", ".json", ".txt"}) {
        fs::remove(fs::path(s_mount) / "recordings" / (ids[2] + suffix), ec);  // a computer took a recording
    }
    Reboot();
    // A save lands once the check has the folders' names, so it never sees its file: the index keeps it.
    std::string saved;
    s_mid_listing = [&] { saved = Save(archive::RecordingTag::kIdea).recording_id; };
    const size_t events = s_events.size();
    Check(archive::CheckCard() && s_events.size() == events + 2, "the handler is told of the save and of the check");
    Check(Listed(saved) && !Listed(ids[2]) && archive::GetSnapshot().recording_count == counts.recording_count,
          "what the card lost is gone from the lists and counts, and the save is in them");
    Check(archive::FlushCache(), "the changed index is written to the slot's other half");
    return saved;
}

// A corrupt newest copy, or one the power cut mid-write, falls back to the one in the slot's other half.
void TestCacheFallsBack(const std::vector<std::string> &ids, const std::string &saved)
{
    // A copy whose payload does not check falls back to the one before it, which still lists the one taken.
    const size_t half = kHalf;  // the newest is in the second half of the first slot
    s_flash[half + archive::index_cache::kSector + 9] ^= 0x01;
    Check(CopyLists(ids[2]) && !CopyLists(saved), "a corrupt newest copy falls back to the one before it");
    s_flash[half + archive::index_cache::kSector + 9] ^= 0x01;
    Check(!CopyLists(ids[2]) && CopyLists(saved), "and whole again, the newest loads");

    // The power cut part way through a write: that half never loads, and the other stands. The check then reads the
    // change that was not saved.
    Check(archive::CheckCard() && archive::MarkRecordingCompleted(ids[0], true), "another change");
    s_flash_budget = 100;
    Check(!archive::FlushCache(), "a write the power cuts fails");
    s_flash_budget = -1;
    Check(CopyLists(saved) && !CopyLists(ids[0], "|done"), "the copy before it loads, whole");
    Check(HoldsToList("a change the copy lacks") == 2 && archive::GetSnapshot().completed_todo_count == 1,
          "and the check reads the change from the card");

    // The cache task meets a flash that refuses: it ends, and the change stays due for the power-off's flush.
    Check(archive::MarkRecordingFollowUp(ids[0], true), "a change the flash will refuse");
    host_stub::g_now_us += 4000000;  // past the quiet time
    s_flash_budget = 100;
    s_cache_task(nullptr);
    s_flash_budget = -1;
    Check(archive::FlushCache() && CopyLists(ids[0], "|follow"), "the flush after it writes what the task could not");

    // Pulled before its change was written: the copy is still its card's, and holds the change when it is back.
    Check(archive::CheckCard() && archive::MarkRecordingFollowUp(ids[4], true), "a change, then the card pulled");
    s_card_out = true;
    const bool written = archive::FlushCache();
    s_card_out = false;
    Check(written && CopyLists(ids[4], "|follow"), "the copy written with the card out is that card's");
    Check(archive::CheckCard(), "the card checks again");
}

// The check of a card that has not changed finds each file's size and date the same, the transcript's too, and leaves
// the flash alone. A transcript changed past its snippet differs by its size and date alone, and is written.
void TestCacheUnchangedCard()
{
    const std::string id = Save(archive::RecordingTag::kNote).recording_id;
    const std::string text(archive::kSnippetCharacters + 10, 'm');
    Check(archive::SaveTranscript(id, text).transcript_saved && archive::FlushCache(),
          "a recording and its words, saved by the archive into the copy");
    const std::vector<uint8_t> flash = s_flash;
    Reboot();
    Check(HoldsToList("an unchanged card") == 1 && archive::FlushCache() && s_flash == flash,
          "the check of the unchanged card finds it the same: nothing is written");
    const fs::path words = fs::path(s_mount) / "recordings" / (id + ".txt");
    WriteAll(words, text + ", then deburr them");
    Reboot();
    s_cache_task(nullptr);  // the one started before ends, with nothing due
    const int kicks = s_cache_kicks;
    Check(HoldsToList("changed words") == 2 && s_cache_kicks == kicks + 1 && archive::FlushCache() && s_flash != flash,
          "and once the transcript changed past its snippet, the copy is written again, by the task the check starts");
}

int64_t s_quiet_ms = 0;  // how long the cache task has waited, in RunCacheTask
std::function<void()> s_mid_quiet;  // run once, at its first wait

// Runs the cache task to its end, the clock moving on by each of its waits. Returns how long it waited, in ms.
int64_t RunCacheTask()
{
    s_quiet_ms = 0;
    host_stub::g_task_delay = [](TickType_t ticks) {
        s_quiet_ms += ticks;
        host_stub::g_now_us += static_cast<int64_t>(ticks) * 1000;
        if (const std::function<void()> then = std::exchange(s_mid_quiet, nullptr)) {
            then();
        }
    };
    s_cache_task(nullptr);
    host_stub::g_task_delay = nullptr;
    return s_quiet_ms;
}

// A new recording reaches the copy with no wait for quiet, as no check brings in one the copy lacks: the power may be
// cut just after a save. Any other change waits, and so a run of them is written once.
void TestCacheNewRecording()
{
    const OwnCard own("new_recording");
    if (!own.made()) {
        return;
    }
    Check(archive::CheckCard() && RunCacheTask() >= 0, "the new recording's card is checked");
    const std::string first = Save(archive::RecordingTag::kNote).recording_id;
    Check(RunCacheTask() == 0 && CopyLists(first), "a new recording is in the copy with no wait");
    Reboot();
    Check(archive::CheckCard() && Listed(first), "so the power cut just after it leaves it listed");
    (void)RunCacheTask();

    Check(archive::MarkRecordingFollowUp(first, true), "a mark");
    const int64_t quiet = RunCacheTask();
    Check(quiet >= 3000 && quiet < 3500 && CopyLists(first, "|follow"),
          "waits for 3 s of quiet: " + std::to_string(quiet) + " ms");

    std::string second;
    Check(archive::MarkRecordingFollowUp(first, false), "another mark, and a save as the task waits");
    s_mid_quiet = [&] { second = Save(archive::RecordingTag::kTask).recording_id; };
    const int64_t cut_short = RunCacheTask();
    Check(cut_short <= 101 && CopyLists(second), "cuts the wait short: " + std::to_string(cut_short) + " ms");

    // Saved under a mount not checked yet, and an older mark written before that check: the check adds the recording,
    // and its copy waits no longer than a save's.
    Check(archive::CheckCard() && archive::MarkRecordingFollowUp(first, true), "a mark, then a remount");
    ++s_mount_generation;
    const std::string third = Save(archive::RecordingTag::kNote).recording_id;
    Check(RunCacheTask() > 1000, "the mark's copy waits for what is left of its quiet, the recording not in it");
    Check(archive::CheckCard() && RunCacheTask() == 0 && CopyLists(third), "one a check brings in waits no longer");
}

// No copy loads for another card or after a format, and a copy too big for its half is not written.
void TestCacheRefused(const std::vector<std::string> &ids)
{
    // Another card reads no copy; nor does this one after a format.
    Check(archive::FlushCache(), "written again");
    uint64_t card = 0;
    s_card_identity += 1;
    ++s_mount_generation;
    Check(archive::CheckCard() && archive::UnseenCard(&card), "another card loads no copy of this one");
    s_card_identity -= 1;
    ++s_mount_generation;
    Check(archive::CheckCard() && !archive::UnseenCard(&card), "this one back loads its own");
    archive::ResetForFormat();
    Check(archive::FlushCache(), "a format clears the copy");
    Reboot();
    Check(archive::CheckCard() && archive::UnseenCard(&card), "and after it no copy loads");

    // A long transcript costs the copy its snippet alone.
    Check(Scan().outcome == archive::ScanOutcome::kDone, "read again");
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
    Check(CopyLists(last_kept) && !CopyLists(last), "the copy before it still loads");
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
    Check(archive::CheckCard() && Save(archive::RecordingTag::kNote).success && archive::FlushCache(),
          "the first card's copy");
    const auto swap_to = [](uint64_t card) {
        s_card_identity = card;
        ++s_mount_generation;
    };
    swap_to(second);
    Check(Scan().outcome == archive::ScanOutcome::kDone && archive::FlushCache(), "the second card's copy");
    swap_to(first);
    Check(archive::CheckCard() && archive::FlushCache() && cache::Load(s_store, first, &read, &last_used) && last_used,
          "the first card back loads its copy, saved again as the last used");
    std::vector<uint8_t> flash = s_flash;
    Reboot();
    Check(archive::CheckCard() && archive::FlushCache() && s_flash == flash,
          "the last card used loads with no write of the flash");

    // The second card in with nothing read of it, then formatted: the first card's index, set aside, is not cleared.
    swap_to(second);
    s_card_identity = second + 100;
    s_mount_generation += 2;
    archive::ResetForFormat();
    Check(archive::FlushCache() && cache::Load(s_store, first, &read, &last_used),
          "a format of a card not checked leaves the other card's copy");
    // The first card checked, then formatted: its copy goes, and the second's stays.
    swap_to(first);
    Check(archive::CheckCard() && archive::FlushCache(), "the first card checked again");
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
    Check(Scan().outcome == archive::ScanOutcome::kDone && archive::FlushCache(), "the first card read once more");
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
    const OwnCard own("cache");
    if (!own.made()) {
        return;
    }
    std::fill(s_flash.begin(), s_flash.end(), 0xFF);
    Check(archive::CheckCard() && archive::ListRecordings().empty(), "with an empty flash the empty card is checked");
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
    const std::string saved = TestCacheChecked(ids, counts);
    TestCacheFallsBack(ids, saved);
    TestCacheUnchangedCard();
    TestCacheNewRecording();
    TestCacheTwoCards();
    TestCacheRefused(ids);
    TestCacheEightCards();
}

// A journal's move whose rename the card refuses (its month folder read-only): MoveRecordingFiles fails, so the files
// stay in their folder and the journal stays for the next check, which finishes the move once the folder takes it.
void TestJournalMoveFails()
{
    std::error_code ec;
    const OwnCard own("journal");
    if (!own.made()) {
        return;
    }
    Check(archive::CheckCard(), "the journal's card is checked");
    const std::string id = Save(archive::RecordingTag::kNote).recording_id;
    const fs::path month = fs::path(s_mount) / "archive" / "2026-11";
    fs::create_directories(month, ec);
    { std::ofstream(fs::path(s_mount) / "archive" / "moving") << "recordings/" << id << " 2026-11\n"; }
    fs::permissions(month, fs::perms::owner_read | fs::perms::owner_exec, ec);
    (void)archive::CheckCard();
    const fs::path json = fs::path(s_mount) / "recordings" / (id + ".json");
    Check(Exists(fs::path(s_mount) / "archive" / "moving") && Exists(json) && !Exists(month / (id + ".json")),
          "a move the card refuses to rename keeps the journal, and the recording whole in its folder");
    fs::permissions(month, fs::perms::owner_all, ec);
    (void)archive::CheckCard();
    Check(!Exists(fs::path(s_mount) / "archive" / "moving") && !Exists(json) && Exists(month / (id + ".json")),
          "and once the folder takes it, the next check finishes the move and lets the journal go");
}

// A boot's check ends with the card checked for all a delete during it and a transcript that will not read.
void TestBootDeleteAndUnread(const std::vector<std::string> &ids)
{
    std::error_code ec;
    // The transcript is now a folder, so it cannot be read, and a delete lands once the check has the names.
    const fs::path words = fs::path(s_mount) / "recordings" / (ids[1] + ".txt");
    fs::remove(words, ec);
    fs::create_directory(words, ec);
    Reboot();
    s_mid_listing = [&] { (void)archive::DeleteRecording(ids[5]); };
    Check(archive::CheckCard() && archive::IndexStands() && archive::CountArchivable() >= 0,
          "a delete during the check and a transcript that will not read still end in the card checked");
    Check(!Listed(ids[5]) && Snippet(ids[1]) == "print the bracket at 0.2 mm",
          "the deleted one is gone, and the unread transcript keeps the copy's words (" + Snippet(ids[1]) + ")");
    fs::remove(words, ec);
    Check(archive::CheckCard() && Snippet(ids[1]).empty(), "and with its file gone the next check drops its words");
}

// A journal naming a move whose month folder cannot be made: the move fails, and the journal stays for the next.
void TestBootJournalFails(const std::vector<std::string> &ids)
{
    std::error_code ec;
    const fs::path archive_folder = fs::path(s_mount) / "archive";
    fs::create_directories(archive_folder, ec);
    { std::ofstream(archive_folder / "2026-11") << "not a folder"; }
    { std::ofstream(archive_folder / "moving") << "recordings/" << ids[0] << " 2026-11\n"; }
    (void)archive::CheckCard();
    Check(Exists(archive_folder / "moving") && Exists(fs::path(s_mount) / "recordings" / (ids[0] + ".json")),
          "a journal's move that fails keeps the journal and the files");
    fs::remove(archive_folder / "2026-11", ec);
    (void)archive::CheckCard();
    Check(!Exists(archive_folder / "moving") && Exists(archive_folder / "2026-11" / (ids[0] + ".json")),
          "and the next check finishes it and lets the journal go");
}

// The boot's check fails: the copy's index is listed, still to be checked by the next listing.
void TestBootCheckFails(const std::vector<std::string> &ids)
{
    Reboot();
    s_card_fails = true;
    const size_t events = s_events.size();
    Check(!archive::CheckCard() && !archive::IndexStands() && archive::CountArchivable() >= 0 &&
              s_events.size() == events + 1 && Listed(ids[2]),
          "a card that fails the boot's check lists from its copy, the handler told, and a check still due");
    s_card_fails = false;
    Check(HoldsToList("the card answering again") == 1 && archive::IndexStands(), "the next listing checks it");
    Reboot();
    s_card_fails = true;
    Check(Listed(ids[2]) && !archive::IndexStands(), "and so does the one after a listing whose own check failed");
    s_card_fails = false;
    Check(HoldsToList("answering after a listing") == 1 && archive::IndexStands(), "which then stands");
    CheckIndexMatchesCard("after a boot's check that failed");
}

// A transcript that will not read, with no words of it in the copy: the recording is listed with none, and Archive can
// count all the same. The check asked for while another runs follows it.
void TestBootUnreadWithNoWords(const std::vector<std::string> &ids)
{
    std::error_code ec;
    // Words saved after the copy was last written, so the copy has none for them, then made unreadable on the card.
    Check(archive::SaveTranscript(ids[4], "sand the hinge pin").transcript_saved, "words the copy will not hold");
    const fs::path words = fs::path(s_mount) / "recordings" / (ids[4] + ".txt");
    fs::remove(words, ec);
    fs::create_directory(words, ec);
    Reboot();
    Check(archive::CheckCard() && Snippet(ids[4]).empty() && archive::IndexStands() && archive::CountArchivable() >= 0,
          "a transcript that will not read, with no words in the copy, is listed with none, the card checked");
    fs::remove(words, ec);
    { std::ofstream(words) << "sand the hinge pin"; }
    s_mid_listing = [] { archive::InvalidateIndex(); };
    Check(archive::CheckCard() && Snippet(ids[4]) == "sand the hinge pin", "once the file reads, its words are back");
    s_mid_listing = [] { archive::InvalidateIndex(); };
    Check(archive::CheckCard() && !archive::IndexStands() && HoldsToList("asked for during a check") == 1,
          "a check asked for while one runs is still due after it");
}

// The card pulled between the press and the move.
void TestArchiveCardPulled()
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

// The boot's check meets the card as a person leaves it (APP_ARCHITECTURE §12): a recording deleted from a list
// meanwhile, and a transcript that will not read, still end in the card checked; a journal whose move fails is kept for
// the next check; a card pulled before Archive starts is told as gone.
void TestBootMeetsCard()
{
    const OwnCard own("boot");
    if (!own.made()) {
        return;
    }
    std::fill(s_flash.begin(), s_flash.end(), 0xFF);
    Check(archive::CheckCard(), "the boot's card is checked");
    std::vector<std::string> ids;
    for (int i = 0; i < 12; ++i) {
        ids.push_back(Save(archive::RecordingTag::kNote).recording_id);
    }
    Check(archive::SaveTranscript(ids[1], "print the bracket at 0.2 mm").transcript_saved, "words to keep");
    Check(archive::FlushCache(), "the copy is written");

    TestBootDeleteAndUnread(ids);
    TestBootJournalFails(ids);
    Check(archive::FlushCache(), "the copy is written again");
    TestBootCheckFails(ids);
    Check(archive::FlushCache(), "and again");
    TestBootUnreadWithNoWords(ids);
    TestArchiveCardPulled();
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
    const int cached = s_cached_runs;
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
    Check(s_cached_runs - cached == s_card_runs - runs, "and every hold keeps the card's sectors for the next");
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
          "a check asked for after the names ends it too, and is still due" + Said(end));
    WriteAll(OnCard(ids[4], ".json"), json);
    Check(Scan().outcome == archive::ScanOutcome::kDone && archive::IndexStands() && Listed(ids[4]),
          "and the next scan leaves none due");
}

// A scan overtaken never becomes the index, even as its last hold ends, and a write it may lack is never lost.
void TestScanOvertaken(const std::vector<std::string> &ids)
{
    archive::ScanProgress end = ScanWithLast([] { archive::InvalidateIndex(); });
    Check(end.outcome == archive::ScanOutcome::kFailed && !archive::IndexStands(),
          "a check asked for in the last hold fails the scan" + Said(end));
    Check(Scan().outcome == archive::ScanOutcome::kDone, "the next makes the index");
    end = ScanWithLast([] { ++s_mount_generation; });
    Check(end.outcome == archive::ScanOutcome::kFailed && !archive::IndexStands(),
          "so does a remount in it" + Said(end));

    // No index standing under that mount: the save is in none, so the scan must not stand without it.
    std::string saved;
    end = ScanWithLast([&] { saved = Save(archive::RecordingTag::kNote).recording_id; });
    Check(end.outcome == archive::ScanOutcome::kFailed && Listed(saved), "a save no index holds" + Said(end));

    // A check runs beside the scan, a save before it: the scan's read lacks the save, and the index's entry wins.
    std::string beside;
    end = ScanWithLast([&] {
        beside = Save(archive::RecordingTag::kNote).recording_id;
        Check(archive::CheckCard(), "a check beside the scan");
    });
    Check(end.outcome == archive::ScanOutcome::kDone && Listed(beside), "a check runs beside a scan" + Said(end));

    // A mark, then a remount and the file as it was: the mark was not made during the scan, so the card's own stands.
    const std::string unmarked = ReadAll(OnCard(ids[8], ".json"));
    Check(archive::MarkRecordingCompleted(ids[8], true), "a mark before a scan");
    ++s_mount_generation;
    WriteAll(OnCard(ids[8], ".json"), unmarked);
    end = Scan();
    Check(end.outcome == archive::ScanOutcome::kDone, "after a remount the scan makes the index" + Said(end));
    CheckIndexMatchesCard("after a remount and a scan");

    // A mark during a scan that stops is that scan's alone: the next takes the file as the card then has it.
    end = ScanWithLast([&] {
        (void)archive::MarkRecordingFollowUp(ids[8], true);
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

// With no index standing, as before the first check of a mount: a scan tells the handler even when the card is as the
// index of the mount before had it, and leaves no check due.
void TestScanNoIndex()
{
    Reboot();
    const size_t events = s_events.size();
    uint64_t card = 0;
    Check(Scan().outcome == archive::ScanOutcome::kDone && archive::IndexStands() && s_events.size() == events + 1 &&
              !archive::UnseenCard(&card),
          "a scan with no index standing tells the handler");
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
                if (id != ids[2]) {  // its `.json` is gone: a mark that fails asks for a check, which ends the scan
                    (void)archive::MarkRecordingFollowUp(id, true);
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

// One at a time, and never beside an Archive; and it waits for a check that is running to end.
void TestScanAlone()
{
    s_worker_fails = true;
    s_scans.clear();
    Check(!archive::StartScan(OnScan, &s_scans) && s_scans.empty(), "a task refused starts no scan");
    bool second = true, archived = true;
    s_on_scan = [&](const archive::ScanProgress &progress) {
        if (progress.outcome == archive::ScanOutcome::kReading) {
            second = archive::StartScan(OnScan, &s_scans);
            archived = archive::StartArchive(OnArchive, &s_reports);
        }
    };
    Check(Scan().outcome == archive::ScanOutcome::kDone && !second && !archived,
          "a scan refuses a second and an Archive");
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
        archive::ScanOutcome outcome = archive::ScanOutcome::kReading;
        std::thread([&outcome] { outcome = Scan().outcome; }).join();  // on a task of its own, as on the board
        Check(outcome == archive::ScanOutcome::kStopped, "Stop ends a scan that waits for a check");
        host_stub::g_task_delay = nullptr;
        runs = s_card_runs - before;
    };
    (void)archive::ListRecordings();
    Check(waits == 3 && runs == 0, "while a check runs, the scan waits and takes no hold of its own");
}

// Scan files (APP_ARCHITECTURE §12), on a card of its own.
void TestScanFiles()
{
    const OwnCard own("scan");
    if (!own.made()) {
        return;
    }
    std::fill(s_flash.begin(), s_flash.end(), 0xFF);
    Check(archive::CheckCard(), "the scan's card is checked");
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
    TestScanNoIndex();
    TestScanKeepsWrites(ids, 12);
    TestScanAlone();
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
    TestFailedCheckKeepsIndex();
    TestDelete(note_id, task_id);
    TestIndex();
    const std::string saved = TestCheckDue();
    TestCheckUnreadWords(saved);
    TestCheckOvertaken(saved);
    TestCheckRereadOvertaken();
    TestCheckAfterFailedWrites();
    TestCheckReadsChanged();
    TestCheckEightUnread(".json");
    TestCheckEightUnread(".txt");
    TestUnseenCard();
    TestCardWithNoIdentity();
    TestArchive();
    TestCache();
    TestBootMeetsCard();
    TestJournalMoveFails();
    TestReadTranscript();
    TestScanFiles();
    TestResetForFormat();

    fs::remove_all(folder, ec);
    std::printf("archive test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
