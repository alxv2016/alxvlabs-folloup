// The archive of recordings on the card, ported from the earlier firmware's recording_archive_service with its logic
// kept (FOLLOUP_UI_PORT §19). Every SD operation is a handler run by storage_service::RunWithMountedFilesystem, which
// holds the shared bus and retries once after a remount; so each handler starts from a clean result, and a retry never
// counts or lists twice.

#include "recording_archive_service.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <memory>
#include <mutex>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>
#include <vector>

#include "cJSON.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "index_cache.h"
#include "storage_service.h"

namespace recording_archive_service {
namespace {

constexpr const char *kTag = "RecordingArchive";
constexpr int64_t kMinValidEpoch = 1704067200;  // 2024-01-01 UTC: an earlier clock was never set

// The card's two tasks, Archive's and Scan files'. Priority 2, under LVGL's task (4), the key and touch watcher (5) and
// the panel's scan task (3), so work that waits on the card never delays a refresh or a press; the bench console shares
// 2. Not pinned, as none of this firmware's tasks is. 6144 bytes in PSRAM: they read and move files on the SD card,
// never the flash, and the event handler runs on them, where the live model's fills Home, which LVGL's task then
// renders (APP_ARCHITECTURE §11).
constexpr uint32_t kCardTaskStack = 6144;
constexpr UBaseType_t kCardTaskPriority = 2;

// The metadata on the card is the public RecordingMetadata, one shape for the scan, the listing and the writes.
using ArchiveMetadata = RecordingMetadata;

std::mutex s_mutex;
Snapshot s_snapshot = {};
EventHandler s_event_handler = nullptr;
void *s_event_context = nullptr;

// The index's memory, in PSRAM: under CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL=512 a std::string's buffer of under 512
// bytes lands in internal RAM, a cost for every recording on the card (APP_ARCHITECTURE §11, "Where an allocation
// goes"). The recording service's allocator, which falls back to internal RAM and aborts only when both are full.
using recording_service::PsramAllocator;
using PsramString = std::basic_string<char, std::char_traits<char>, PsramAllocator<char>>;
using storage_service::FileStamp;

// A file on the card that did not read: no file's stamp, so each check of the card reads its recording again.
constexpr FileStamp kUnreadStamp = {.size = UINT32_MAX};

// One recording as the index keeps it: what ListRecordings gives, with the paths left to be joined again from the
// folder and the file's base name. `metadata.recording_id` is kept empty, its id held in PSRAM in `id`; `has_id` says
// whether the metadata named one (a listing's entry takes its id from the file's name when it does not). The stamps are
// its two small files' as the index last read or wrote them, so a check of the card can tell which changed:
// kUnreadStamp for one that did not read, and a transcript's is empty with none on the card.
struct Indexed {
    PsramString id;
    PsramString base;  // the file's name without its extension: what the writes find a recording by
    PsramString snippet;  // SnippetOf its transcript
    FileStamp metadata_stamp = {};
    FileStamp transcript_stamp = {};
    RecordingMetadata metadata = {};
    bool has_id = false;
    bool in_todos = false;  // in `todos/`; else `recordings/`
};
using Index = std::vector<Indexed, PsramAllocator<Indexed>>;

// The recordings the Sticky lists, kept in step by every write the archive makes, so a write needs no scan and a listing
// no read of the card (APP_ARCHITECTURE §12). It is one card's, `s_index_card`, and stands for one mount of it; after
// another, a check of the card takes it up again when the same card is in, else that card's copy in the flash, else an
// empty one. Under s_mutex, and replaced whole only with s_check_mutex held too.
Index s_index;
bool s_index_valid = false;
std::string s_index_mount;  // the mount point the index's paths are joined from
uint32_t s_index_mount_generation = 0;  // storage_service::MountGeneration() as the index was last taken up
uint64_t s_index_card = 0;  // storage_service::CardIdentity() of the card the index lists
bool s_unseen = false;  // the card holds recordings and had neither an index nor a copy: only Scan files lists them

// The check of the card (CheckCard): one at a time, on any task, with s_check_mutex held, which is taken before s_mutex
// and never by LVGL's task. The rest under s_mutex. A check is due while more were asked for than the last one that
// read the card had seen; `s_ask_untold` until TakeCheckAsked hears of one.
std::mutex s_check_mutex;
bool s_checking = false;
uint32_t s_checks_asked = 0;
uint32_t s_checks_met = 0;
bool s_ask_untold = false;
// The recordings the next check reads whatever their files' stamps say, listed or not: each written with no standing
// index to follow it, or by a write that failed. Any other recording the index lacks is left to Scan files.
std::vector<std::string> s_reread;
// The recordings written while a check or a Scan files reads: their entries in the index win over what it read.
std::vector<std::string> s_touched;
// The recordings changed on the card a check reads again, at most: the rest keep their entries and their old stamps, so
// the next check finds them. Few, as they are read in one hold of the bus (APP_ARCHITECTURE §12).
constexpr size_t kMostChanged = 8;

// The index's copy in the flash (index_cache.h; APP_ARCHITECTURE §12). Under s_mutex. Every change to the index marks
// the copy due; the cache task writes it once no change has come for kCacheQuietUs, or at once with a new recording in
// it: a check never brings in a recording the copy lacks, so one lost to a power cut would be gone from the lists.
bool s_cache_due = false;  // the index changed since the copy was written
bool s_cache_now = false;  // a write or a check added a recording since: the copy waits for no quiet
std::vector<uint64_t> s_cache_clear;  // the cards a format emptied: no copy of theirs may load
bool s_cache_running = false;
int64_t s_cache_change_us = 0;
std::mutex s_cache_write_mutex;  // one writer of the flash at a time: the task, or FlushCache
constexpr int64_t kCacheQuietUs = 3000000;
constexpr int64_t kCachePollUs = 100000;  // how often a task waiting for quiet looks for a new recording
// The cache task: its stack in internal RAM, since a flash write turns off the cache PSRAM is read through
// (APP_ARCHITECTURE §11). Priority 1, under every other task of the app, as the flash's erases are slow. Only the
// power-off's FlushCache waits on them, and s_cache_write_mutex then lends this task LVGL's priority.
constexpr const char *kCacheTaskName = "arc_cache";
constexpr uint32_t kCacheTaskStack = 4096;
constexpr UBaseType_t kCacheTaskPriority = 1;
// The task that reads a card's copy for a check, which waits for it: a flash read turns off the same cache, and the
// check runs on tasks whose stacks are in PSRAM. Its stack is the cache task's size, in internal RAM; its priority the
// card tasks'.
constexpr const char *kLoadTaskName = "arc_load";
// The rest after each of a scan's holds. Its task outranks the main task, so with no rest it takes the card's lock again
// the moment it lets it go, and a lower task waiting on that lock waits out the whole scan (APP_ARCHITECTURE §12).
constexpr uint32_t kScanRestMs = 50;

// A recording Archive moves: its files' base name, the folder it is in, and the month it goes under.
struct Victim {
    std::string base;
    bool in_todos = false;
    std::string month;  // `YYYY-MM` from its local date, or `undated`
};
// What a move of one recording's files did: every file moved; refused before any moved, a file of the same name being
// there; or failed partway, the ones done put back.
enum class Moved : uint8_t { kMoved, kRefused, kFailed };
// The recordings the archive refused this boot, a file of the same name in its folder: never picked again until the
// next boot, so one refusal never stops an Archive. Under s_mutex.
std::vector<std::string> s_refused;
// The moves to the archive in one hold of the bus, between which the panel can refresh. A move is three renames, each a
// search of a folder that grows with the card: on a V1.0 holds of 10 grew from 3.3 s to 12.2 s as 106 moved, so five a
// hold keep Archive's "N of M" near its 5 s step (APP_ARCHITECTURE §12).
constexpr size_t kArchivePerHold = 5;
// The hold's moves, written before them and removed after: `<folder>/<base> <month>` a line (FinishMoves).
constexpr const char *kMovingName = "moving";
constexpr const char *kArchiveTaskName = "arc_move";
bool s_archiving = false;  // an Archive is running; under s_mutex

constexpr const char *kScanTaskName = "arc_scan";
bool s_scanning = false;  // a Scan files is running; under s_mutex
// What the scan running now reads may still become the index: since it began, each write was one the index followed,
// in s_touched, and no check was asked for. Else the scan ends as failed. Under s_mutex.
bool s_scan_stands = false;
std::atomic<bool> s_scan_stop = false;  // StopScan was called: read between two recordings, with the bus held
// A scan's hold of the bus takes recordings until this long has passed, at least one: a count of them would hold the
// bus longer the further into a folder it reads (APP_ARCHITECTURE §12).
constexpr int64_t kScanHoldUs = 900000;

struct WavHeader {
    char riff[4];
    uint32_t chunk_size;
    char wave[4];
    char fmt[4];
    uint32_t subchunk1_size;
    uint16_t audio_format;
    uint16_t num_channels;
    uint32_t sample_rate;
    uint32_t byte_rate;
    uint16_t block_align;
    uint16_t bits_per_sample;
    char data[4];
    uint32_t data_size;
};

static_assert(sizeof(WavHeader) == 44, "WAV header must be 44 bytes");

// The one split between To-dos and Notes: the folder a save goes to and the counts both come from it. Callers branch on
// it with a plain else, so a tag added later lands under Notes rather than going uncounted; a second predicate for
// Notes could drift from it.
bool IsTodoRecordingTag(RecordingTag tag)
{
    return tag == RecordingTag::kTask;
}

const char *ArchiveSubdirectory(RecordingTag tag)
{
    return IsTodoRecordingTag(tag) ? "todos" : "recordings";
}

std::string JoinPath(const std::string &left, const std::string &right)
{
    if (left.empty()) {
        return right;
    }
    if (right.empty()) {
        return left;
    }
    if (left.back() == '/') {
        return left + right;
    }
    return left + "/" + right;
}

bool EnsureDirectoryExists(const std::string &path)
{
    if (path.empty()) {
        return false;
    }

    errno = 0;
    if (mkdir(path.c_str(), 0775) == 0 || errno == EEXIST) {
        return true;
    }

    ESP_LOGW(kTag, "Create directory failed: path=%s errno=%d (%s)", path.c_str(), errno, std::strerror(errno));
    return false;
}

void LogFileStat(const char *label, const std::string &path)
{
    struct stat st = {};
    if (stat(path.c_str(), &st) != 0) {
        ESP_LOGW(kTag, "%s stat failed: path=%s errno=%d", label, path.c_str(), errno);
        return;
    }

    ESP_LOGI(kTag, "%s ready: path=%s size=%llu", label, path.c_str(), static_cast<unsigned long long>(st.st_size));
}

// rec_<seconds>_<microseconds>, from the time since boot.
std::string GenerateRecordingId()
{
    const int64_t now_us = esp_timer_get_time();
    const int64_t now_s = now_us / 1000000LL;
    const uint32_t micros_part = static_cast<uint32_t>(now_us % 1000000LL);

    char buffer[48] = {};
    std::snprintf(buffer, sizeof(buffer), "rec_%lld_%06u", static_cast<long long>(now_s),
                  static_cast<unsigned>(micros_part));
    return buffer;
}

std::string FormatLocalDate(int64_t unix_seconds, bool *time_valid_out)
{
    const bool time_valid = unix_seconds >= kMinValidEpoch;
    if (time_valid_out != nullptr) {
        *time_valid_out = time_valid;
    }
    if (!time_valid) {
        return {};
    }

    const time_t raw_time = static_cast<time_t>(unix_seconds);
    struct tm local_time = {};
    if (localtime_r(&raw_time, &local_time) == nullptr) {
        return {};
    }

    // The date alone groups recordings by day on the timeline; created_unix_seconds carries the time.
    char buffer[16] = {};
    if (std::strftime(buffer, sizeof(buffer), "%Y-%m-%d", &local_time) == 0) {
        return {};
    }
    return buffer;
}

WavHeader BuildWavHeader(const recording_service::RecordedClip &clip)
{
    const uint32_t data_size = static_cast<uint32_t>(clip.pcm16_byte_count());
    WavHeader header = {};
    std::memcpy(header.riff, "RIFF", sizeof(header.riff));
    header.chunk_size = static_cast<uint32_t>(36U + data_size);
    std::memcpy(header.wave, "WAVE", sizeof(header.wave));
    std::memcpy(header.fmt, "fmt ", sizeof(header.fmt));
    header.subchunk1_size = 16;
    header.audio_format = 1;
    header.num_channels = 1;
    header.sample_rate = clip.sample_rate_hz();
    header.byte_rate = clip.sample_rate_hz() * sizeof(int16_t);
    header.block_align = sizeof(int16_t);
    header.bits_per_sample = 16;
    std::memcpy(header.data, "data", sizeof(header.data));
    header.data_size = data_size;
    return header;
}

bool WriteFileBytes(const std::string &path, const void *data, size_t size)
{
    errno = 0;
    FILE *file = std::fopen(path.c_str(), "wb");
    if (file == nullptr) {
        ESP_LOGW(kTag, "Open file for write failed: %s errno=%d (%s)", path.c_str(), errno, std::strerror(errno));
        return false;
    }

    bool ok = size == 0 || std::fwrite(data, 1, size, file) == size;
    int write_errno = errno;
    // The buffered tail and FATFS's directory entry are written at the close, which a full or failing card refuses: a
    // write is whole only once it closes, as the index takes it to be (APP_ARCHITECTURE §12).
    if (std::fclose(file) != 0 && ok) {
        ok = false;
        write_errno = errno;
    }
    if (!ok) {
        ESP_LOGW(kTag, "Write file failed: %s errno=%d (%s)", path.c_str(), write_errno, std::strerror(write_errno));
    }
    return ok;
}

bool WriteClipWav(const std::string &path, const recording_service::RecordedClip &clip)
{
    errno = 0;
    FILE *file = std::fopen(path.c_str(), "wb");
    if (file == nullptr) {
        ESP_LOGW(kTag, "Open WAV failed: %s errno=%d (%s)", path.c_str(), errno, std::strerror(errno));
        return false;
    }

    const WavHeader header = BuildWavHeader(clip);
    bool ok = std::fwrite(&header, sizeof(header), 1, file) == 1;
    clip.ForEachChunk([&](const int16_t *samples, size_t sample_count) {
        if (!ok || samples == nullptr || sample_count == 0) {
            return;
        }
        ok = std::fwrite(samples, sizeof(int16_t), sample_count, file) == sample_count;
    });

    int write_errno = errno;
    if (std::fclose(file) != 0 && ok) {  // the tail goes to the card at the close, as WriteFileBytes's does
        ok = false;
        write_errno = errno;
    }
    if (!ok) {
        ESP_LOGW(kTag, "Write WAV failed: %s errno=%d (%s)", path.c_str(), write_errno, std::strerror(write_errno));
    }
    return ok;
}

std::string SerializeMetadata(const ArchiveMetadata &metadata)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddNumberToObject(root, "version", metadata.version);
    cJSON_AddStringToObject(root, "recording_id", metadata.recording_id.c_str());
    cJSON_AddNumberToObject(root, "created_unix_seconds", static_cast<double>(metadata.created_unix_seconds));
    cJSON_AddStringToObject(root, "created_local_date", metadata.created_local_date.c_str());
    cJSON_AddBoolToObject(root, "time_valid", metadata.time_valid);
    cJSON_AddNumberToObject(root, "duration_ms", metadata.duration_ms);
    cJSON_AddBoolToObject(root, "has_transcript", metadata.has_transcript);
    cJSON_AddStringToObject(root, "tag", TagName(metadata.tag));
    cJSON_AddBoolToObject(root, "completed", metadata.completed);
    cJSON_AddBoolToObject(root, "follow_up", metadata.follow_up);
    cJSON_AddBoolToObject(root, "follow_up_completed", metadata.follow_up_completed);

    char *raw = cJSON_PrintUnformatted(root);
    std::string json = raw != nullptr ? raw : "";
    if (raw != nullptr) {
        cJSON_free(raw);
    }
    cJSON_Delete(root);
    return json;
}

// A string key, kept only when it is present and a string.
void ReadString(const cJSON *root, const char *key, std::string *out)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(root, key);
    if (cJSON_IsString(item) && item->valuestring != nullptr) {
        *out = item->valuestring;
    }
}

// The tag as the old wrote it: "task", "idea", anything else a Note.
RecordingTag ParseTag(const char *tag)
{
    if (std::strcmp(tag, "task") == 0) {
        return RecordingTag::kTask;
    }
    return std::strcmp(tag, "idea") == 0 ? RecordingTag::kIdea : RecordingTag::kNote;
}

// A key that is missing or of the wrong type keeps the default; an unknown tag reads as a Note.
bool ParseMetadata(const std::string &json, ArchiveMetadata *metadata)
{
    if (metadata == nullptr) {
        return false;
    }

    cJSON *root = cJSON_ParseWithLength(json.c_str(), json.size());
    if (root == nullptr) {
        return false;
    }

    ArchiveMetadata parsed = {};
    const cJSON *version = cJSON_GetObjectItemCaseSensitive(root, "version");
    if (cJSON_IsNumber(version)) {
        parsed.version = version->valueint;
    }
    ReadString(root, "recording_id", &parsed.recording_id);
    const cJSON *created_unix_seconds = cJSON_GetObjectItemCaseSensitive(root, "created_unix_seconds");
    if (cJSON_IsNumber(created_unix_seconds)) {
        parsed.created_unix_seconds = static_cast<int64_t>(created_unix_seconds->valuedouble);
    }
    ReadString(root, "created_local_date", &parsed.created_local_date);
    parsed.time_valid = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root, "time_valid"));
    const cJSON *duration_ms = cJSON_GetObjectItemCaseSensitive(root, "duration_ms");
    if (cJSON_IsNumber(duration_ms)) {
        parsed.duration_ms = static_cast<uint32_t>(duration_ms->valueint);
    }
    parsed.has_transcript = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root, "has_transcript"));
    const cJSON *tag = cJSON_GetObjectItemCaseSensitive(root, "tag");
    if (cJSON_IsString(tag) && tag->valuestring != nullptr) {
        parsed.tag = ParseTag(tag->valuestring);
    }
    parsed.completed = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root, "completed"));
    parsed.follow_up = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root, "follow_up"));
    parsed.follow_up_completed = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root, "follow_up_completed"));

    cJSON_Delete(root);
    *metadata = parsed;
    return true;
}

bool ReadTextFile(const std::string &path, std::string *text)
{
    if (text == nullptr) {
        return false;
    }

    FILE *file = std::fopen(path.c_str(), "rb");
    if (file == nullptr) {
        return false;
    }

    if (std::fseek(file, 0, SEEK_END) != 0) {
        std::fclose(file);
        return false;
    }
    const long size = std::ftell(file);
    if (size < 0 || std::fseek(file, 0, SEEK_SET) != 0) {
        std::fclose(file);
        return false;
    }

    std::string content(static_cast<size_t>(size), '\0');
    const size_t read = size == 0 ? 0 : std::fread(content.data(), 1, content.size(), file);
    std::fclose(file);
    if (read != content.size()) {
        return false;
    }

    *text = std::move(content);
    return true;
}

// No card to read: none in, or one in that did not mount. Card detect is read too, as a card pulled stays mounted until
// the status task's next poll, up to 2 s later, and a read that fails meanwhile is its going, not the card's failure.
bool CardGone()
{
    return !storage_service::IsCardInserted() || !storage_service::GetSnapshot().mounted;
}

std::array<std::string, 2> CandidateBasePaths(const std::string &mount_point, const std::string &recording_id)
{
    return {
        JoinPath(JoinPath(mount_point, "recordings"), recording_id),
        JoinPath(JoinPath(mount_point, "todos"), recording_id),
    };
}

// Finds the folder that holds the recording by its `.wav`.
bool ResolveExistingBasePath(const std::string &mount_point, const std::string &recording_id, std::string *base_path)
{
    if (base_path == nullptr) {
        return false;
    }

    for (const std::string &candidate : CandidateBasePaths(mount_point, recording_id)) {
        struct stat st = {};
        if (stat((candidate + ".wav").c_str(), &st) == 0) {
            *base_path = candidate;
            return true;
        }
    }
    return false;
}

// The stamp of a file just written, by its path from the mount point's; empty when it does not read, so a check of the
// card reads that file again.
FileStamp StampOf(const char *mount_point, const std::string &path)
{
    FileStamp stamp = {};
    const size_t below = std::strlen(mount_point) + 1;  // less "<mount point>/", as JoinPath joined it
    if (path.size() <= below || storage_service::StampOnMounted(path.c_str() + below, &stamp) != ESP_OK) {
        return {};
    }
    return stamp;
}

// Each write's context carries back the metadata it wrote and its files' new stamps, for the index.
struct SaveClipContext {
    const recording_service::RecordedClip *clip = nullptr;
    SaveOptions options = {};
    SaveResult *result = nullptr;
    ArchiveMetadata written = {};
    FileStamp metadata_stamp = {};
};

esp_err_t SaveClipOnMountedFilesystem(const char *mount_point, void *context)
{
    auto *save = static_cast<SaveClipContext *>(context);
    if (mount_point == nullptr || save == nullptr || save->clip == nullptr || save->result == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }

    SaveResult &result = *save->result;
    const std::string directory = JoinPath(mount_point, ArchiveSubdirectory(save->options.tag));
    if (!EnsureDirectoryExists(directory)) {
        result.error_code = "directory_create_failed";
        result.error_message = "Failed to prepare SD archive directory";
        return ESP_FAIL;
    }

    result.recording_id = GenerateRecordingId();
    const std::string base_path = JoinPath(directory, result.recording_id);
    result.recording_path = base_path + ".wav";
    result.metadata_path = base_path + ".json";

    ESP_LOGI(kTag, "Saving recording to SD: id=%s tag=%s wav_path=%s metadata_path=%s", result.recording_id.c_str(),
             TagName(save->options.tag), result.recording_path.c_str(), result.metadata_path.c_str());

    const int64_t now_s = static_cast<int64_t>(std::time(nullptr));
    ArchiveMetadata metadata = {};
    metadata.recording_id = result.recording_id;
    metadata.created_unix_seconds = now_s;
    metadata.created_local_date = FormatLocalDate(now_s, &metadata.time_valid);
    metadata.duration_ms = save->clip->duration_ms();
    metadata.has_transcript = false;
    metadata.tag = save->options.tag;

    result.clip_saved = WriteClipWav(result.recording_path, *save->clip);
    if (!result.clip_saved) {
        result.error_code = "clip_write_failed";
        result.error_message = "Failed to save WAV to SD";
        return ESP_FAIL;
    }

    const std::string metadata_json = SerializeMetadata(metadata);
    ESP_LOGI(kTag, "Writing metadata JSON: id=%s bytes=%u has_transcript=%d time_valid=%d", result.recording_id.c_str(),
             static_cast<unsigned>(metadata_json.size()), metadata.has_transcript ? 1 : 0, metadata.time_valid ? 1 : 0);
    result.metadata_saved = WriteFileBytes(result.metadata_path, metadata_json.data(), metadata_json.size());
    result.success = result.clip_saved && result.metadata_saved;
    result.status_message = result.success ? "Recording saved" : "Recording saved with metadata issue";
    if (!result.metadata_saved) {
        result.error_code = "metadata_write_failed";
        result.error_message = "Failed to save recording metadata";
        return ESP_FAIL;
    }

    ESP_LOGI(kTag, "Saved recording: id=%s tag=%s duration_ms=%lu path=%s", result.recording_id.c_str(),
             TagName(save->options.tag), static_cast<unsigned long>(metadata.duration_ms),
             result.recording_path.c_str());
    LogFileStat("WAV file", result.recording_path);
    LogFileStat("Metadata JSON", result.metadata_path);
    save->written = metadata;
    save->metadata_stamp = StampOf(mount_point, result.metadata_path);
    return ESP_OK;
}

struct SaveTranscriptContext {
    const char *recording_id = nullptr;
    const char *transcript = nullptr;
    SaveResult *result = nullptr;
    ArchiveMetadata written = {};
    FileStamp metadata_stamp = {};
    FileStamp transcript_stamp = {};
};

// Sets has_transcript in the recording's metadata, which goes back through `written`; false when it could not be read,
// parsed or written.
bool MarkTranscriptInMetadata(const SaveResult &result, ArchiveMetadata *written)
{
    ArchiveMetadata metadata = {};
    std::string metadata_json;
    if (!ReadTextFile(result.metadata_path, &metadata_json) || !ParseMetadata(metadata_json, &metadata)) {
        return false;
    }
    metadata.has_transcript = true;
    const std::string updated_json = SerializeMetadata(metadata);
    ESP_LOGI(kTag, "Updating metadata JSON for transcript: id=%s bytes=%u", result.recording_id.c_str(),
             static_cast<unsigned>(updated_json.size()));
    if (!WriteFileBytes(result.metadata_path, updated_json.data(), updated_json.size())) {
        return false;
    }
    *written = std::move(metadata);
    return true;
}

void LogTranscriptSaved(const SaveResult &result)
{
    ESP_LOGI(kTag, "Saved transcript: id=%s transcript_path=%s metadata_saved=%d", result.recording_id.c_str(),
             result.transcript_path.c_str(), result.metadata_saved ? 1 : 0);
    LogFileStat("Transcript TXT", result.transcript_path);
    LogFileStat("Metadata JSON", result.metadata_path);
    if (result.metadata_saved) {
        ESP_LOGI(kTag, "Transcript metadata update complete: id=%s has_transcript=1", result.recording_id.c_str());
    } else {
        ESP_LOGW(kTag, "Transcript metadata update incomplete: id=%s error=%s", result.recording_id.c_str(),
                 result.error_code.empty() ? "<none>" : result.error_code.c_str());
    }
}

// The transcript counts as saved once its `.txt` is written; a metadata file that could not be updated is reported, not
// a failure.
esp_err_t SaveTranscriptOnMountedFilesystem(const char *mount_point, void *context)
{
    auto *save = static_cast<SaveTranscriptContext *>(context);
    if (mount_point == nullptr || save == nullptr || save->recording_id == nullptr || save->transcript == nullptr ||
        save->result == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }

    SaveResult &result = *save->result;
    result.recording_id = save->recording_id;

    std::string base_path;
    if (!ResolveExistingBasePath(mount_point, save->recording_id, &base_path)) {
        result.error_code = "recording_not_found";
        result.error_message = "Saved recording was not found on SD";
        return ESP_ERR_NOT_FOUND;
    }

    result.recording_path = base_path + ".wav";
    result.transcript_path = base_path + ".txt";
    result.metadata_path = base_path + ".json";

    ESP_LOGI(kTag, "Saving transcript to SD: id=%s transcript_path=%s metadata_path=%s chars=%u",
             result.recording_id.c_str(), result.transcript_path.c_str(), result.metadata_path.c_str(),
             static_cast<unsigned>(std::strlen(save->transcript)));

    result.transcript_saved = WriteFileBytes(result.transcript_path, save->transcript, std::strlen(save->transcript));
    if (!result.transcript_saved) {
        result.error_code = "transcript_write_failed";
        result.error_message = "Failed to save transcript to SD";
        return ESP_FAIL;
    }

    result.metadata_saved = MarkTranscriptInMetadata(result, &save->written);
    if (result.metadata_saved) {
        save->metadata_stamp = StampOf(mount_point, result.metadata_path);
        save->transcript_stamp = StampOf(mount_point, result.transcript_path);
    }
    result.success = result.transcript_saved;
    result.status_message = result.transcript_saved ? "Transcript ready" : "Transcript save failed";
    if (!result.metadata_saved) {
        result.error_code = "metadata_update_failed";
        result.error_message = "Transcript saved, but metadata update failed";
    }
    LogTranscriptSaved(result);
    return ESP_OK;
}

// Calls the handler outside the mutex, so a handler may call GetSnapshot.
void NotifyHandler()
{
    EventHandler handler = nullptr;
    void *context = nullptr;
    Event event = {};
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        handler = s_event_handler;
        context = s_event_context;
        event.snapshot = s_snapshot;
    }
    if (handler != nullptr) {
        handler(event, context);
    }
}

// One recording in the counts. Follow-ups lists a completed follow-up in
// its place, and Home's badge counts every row it lists (FOLLOUP_UI_PORT §5): the old counted `follow_up` alone, and
// its complete cleared that flag.
void CountRecording(const ArchiveMetadata &metadata, Snapshot *snapshot)
{
    snapshot->recording_count++;
    if (metadata.follow_up || metadata.follow_up_completed) {
        snapshot->follow_up_recording_count++;
    }
    if (IsTodoRecordingTag(metadata.tag)) {
        snapshot->todo_recording_count++;
        if (metadata.completed) {
            snapshot->completed_todo_count++;
        } else {
            snapshot->incomplete_todo_count++;
        }
    } else {
        snapshot->notes_recording_count++;  // a Note or an Idea
    }
}

struct MutateContext {
    const char *recording_id = nullptr;
    bool set_completed = false;
    bool completed = false;
    bool set_follow_up = false;
    bool follow_up = false;
    bool follow_up_completed = false;
    bool set_tag = false;
    RecordingTag tag = RecordingTag::kNote;
    bool applied = false;
    ArchiveMetadata written = {};
    FileStamp metadata_stamp = {};
};

// Rewrites the metadata in place: a recording whose tag changes stays in the folder it was saved to.
esp_err_t MutateMetadataOnMountedFilesystem(const char *mount_point, void *context)
{
    auto *mutate = static_cast<MutateContext *>(context);
    if (mount_point == nullptr || mutate == nullptr || mutate->recording_id == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }

    std::string base_path;
    if (!ResolveExistingBasePath(mount_point, mutate->recording_id, &base_path)) {
        return ESP_ERR_NOT_FOUND;
    }

    const std::string metadata_path = base_path + ".json";
    std::string json;
    ArchiveMetadata metadata = {};
    if (!ReadTextFile(metadata_path, &json) || !ParseMetadata(json, &metadata)) {
        return ESP_FAIL;
    }

    if (mutate->set_completed) {
        metadata.completed = mutate->completed;
    }
    if (mutate->set_follow_up) {
        metadata.follow_up = mutate->follow_up;
        metadata.follow_up_completed = mutate->follow_up_completed;
    }
    if (mutate->set_tag) {
        metadata.tag = mutate->tag;
    }

    const std::string updated = SerializeMetadata(metadata);
    mutate->applied = WriteFileBytes(metadata_path, updated.data(), updated.size());
    if (!mutate->applied) {
        return ESP_FAIL;
    }
    mutate->written = std::move(metadata);
    mutate->metadata_stamp = StampOf(mount_point, metadata_path);
    return ESP_OK;
}

// A recording's small files as one pass of the folders gives them: its `.json`'s name, and both stamps with neither
// file opened. An entry read from them is kept beside them (ListEntriesContext::files).
struct CardFile {
    PsramString base;  // the `.json`'s name without its extension
    bool in_todos = false;
    FileStamp metadata = {};
    FileStamp transcript = {};  // empty with no `.txt` in the folder
    bool unread = false;        // the card holds a transcript that would not read
};
using CardFiles = std::vector<CardFile, PsramAllocator<CardFile>>;

const char *FolderName(bool in_todos)
{
    return in_todos ? "todos" : "recordings";
}

enum class EntryRead : uint8_t { kListed, kSkipped, kFailed };

// One recording's `.json` as a listing's entry, with its transcript's snippet when it has one. One whose metadata is
// corrupt is skipped; one that cannot be read is the caller's to look into. A transcript on the card that cannot be
// read lists the entry with no words and marks the file `unread`, so the index keeps the words it has for it.
EntryRead ReadEntry(const char *mount_point, CardFile *file, RecordingEntry *entry)
{
    const std::string base(file->base.c_str(), file->base.size());
    const std::string base_path = JoinPath(JoinPath(mount_point, FolderName(file->in_todos)), base);
    const std::string metadata_path = base_path + ".json";
    std::string json;
    if (!ReadTextFile(metadata_path, &json)) {
        ESP_LOGW(kTag, "Read failed for %s", metadata_path.c_str());
        return EntryRead::kFailed;
    }
    ArchiveMetadata metadata = {};
    if (!ParseMetadata(json, &metadata)) {
        return EntryRead::kSkipped;  // corrupt metadata: not listed
    }
    entry->recording_id = !metadata.recording_id.empty() ? metadata.recording_id : base;
    entry->recording_path = base_path + ".wav";
    entry->transcript_path = base_path + ".txt";
    entry->metadata_path = metadata_path;
    entry->modified_unix_seconds = storage_service::StampSeconds(file->metadata);
    entry->metadata = metadata;
    if (metadata.has_transcript) {
        std::string transcript;
        if (ReadTextFile(entry->transcript_path, &transcript)) {
            entry->snippet = SnippetOf(transcript);
        } else {
            errno = 0;
            struct stat st = {};
            // The words may be on the card and were not read: kept only with the index's.
            file->unread = stat(entry->transcript_path.c_str(), &st) == 0 || errno != ENOENT;
        }
    }
    return EntryRead::kListed;
}

// The recordings of the card, before any of their files is opened.
struct NamesContext {
    CardFiles files;
    std::string mount;
    uint32_t mount_generation = 0;  // the mount the card was read under
    uint64_t card = 0;              // storage_service::CardIdentity() then
    bool writes = true;  // an Archive cut short is finished first; false for Scan files, which never writes the card
};

// One folder's files as the pass goes over them: `<base>.txt` may come before its `.json`, so they are matched after.
struct FolderPass {
    CardFiles jsons;
    CardFiles texts;  // `metadata` holds the `.txt`'s stamp
};

bool NoteFile(const char *name, const FileStamp &stamp, void *context)
{
    auto *pass = static_cast<FolderPass *>(context);
    const size_t length = std::strlen(name);
    const auto ends = [&](const char *extension) {
        const size_t size = std::strlen(extension);
        return length > size && std::strcmp(name + length - size, extension) == 0;
    };
    CardFiles *to = ends(".json") ? &pass->jsons : ends(".txt") ? &pass->texts : nullptr;
    if (to != nullptr) {
        CardFile file;
        file.base.assign(name, static_cast<size_t>(std::strrchr(name, '.') - name));
        file.metadata = stamp;
        to->push_back(std::move(file));
    }
    return true;
}

int FinishMoves(const char *mount_point);

// Every recording's `.json`, `recordings/` first, with its files' stamps: one pass of each folder, no file opened. A
// folder not there holds none, as the first save into it makes it; any other error is the card's, so a caller can tell
// an empty archive from a failed read.
esp_err_t ListNamesOnMountedFilesystem(const char *mount_point, void *context)
{
    auto *names = static_cast<NamesContext *>(context);
    if (mount_point == nullptr || names == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }
    names->files.clear();  // a retry after a remount lists again from empty
    if (names->writes) {
        (void)FinishMoves(mount_point);  // an Archive cut short is finished before the card is read
    }
    names->mount = mount_point;
    names->mount_generation = storage_service::MountGeneration();  // the bus is held: no mount changes meanwhile
    names->card = storage_service::CardIdentity();
    const auto by_base = [](const CardFile &a, const CardFile &b) { return a.base < b.base; };
    for (const bool in_todos : {false, true}) {
        FolderPass pass;
        const esp_err_t err = storage_service::VisitFolderOnMounted(FolderName(in_todos), NoteFile, &pass);
        if (err == ESP_ERR_NOT_FOUND) {
            continue;
        }
        if (err != ESP_OK) {
            ESP_LOGW(kTag, "Listing %s failed: %s", FolderName(in_todos), esp_err_to_name(err));
            return err;
        }
        std::sort(pass.texts.begin(), pass.texts.end(), by_base);
        for (CardFile &file : pass.jsons) {
            file.in_todos = in_todos;
            const auto text = std::lower_bound(pass.texts.begin(), pass.texts.end(), file, by_base);
            if (text != pass.texts.end() && text->base == file.base) {
                file.transcript = text->metadata;
            }
            names->files.push_back(std::move(file));
        }
    }
    return ESP_OK;
}

// What a Scan files read.
struct ListEntriesContext {
    std::vector<RecordingEntry> *entries = nullptr;
    CardFiles files;  // each entry's own, in the entries' order
    std::string mount;
    uint32_t mount_generation = 0;  // the mount the card was read under
    uint64_t card = 0;              // storage_service::CardIdentity() then
    int holds = 0;                  // the holds of the bus it took
};

// What the card says of a `.json` that did not read: ESP_ERR_NOT_FOUND when it is gone since the pass of its folder,
// ESP_OK when it is there, so the file is bad and not the card, ESP_FAIL when the card does not answer.
esp_err_t LookForJson(const char *mount_point, const CardFile &file)
{
    const std::string path = JoinPath(JoinPath(mount_point, FolderName(file.in_todos)), file.base.c_str()) + ".json";
    errno = 0;
    struct stat info = {};
    if (stat(path.c_str(), &info) == 0) {
        return ESP_OK;
    }
    return errno == ENOENT ? ESP_ERR_NOT_FOUND : ESP_FAIL;
}

// --- The index ------------------------------------------------------------------------------------------------------

// The metadata a recording's file holds, kept with its id in PSRAM and `metadata.recording_id` released.
void SetIndexedMetadata(Indexed *indexed, const ArchiveMetadata &metadata)
{
    indexed->has_id = !metadata.recording_id.empty();
    indexed->id.assign(indexed->has_id ? metadata.recording_id.c_str() : indexed->base.c_str());
    indexed->metadata = metadata;
    std::string().swap(indexed->metadata.recording_id);
}

// A listing's entry as the index keeps it, with the file it was read from.
Indexed IndexedFromEntry(const RecordingEntry &entry, const CardFile &file)
{
    Indexed indexed;
    indexed.base = file.base;
    indexed.snippet.assign(entry.snippet.c_str(), entry.snippet.size());
    indexed.metadata_stamp = file.metadata;
    indexed.transcript_stamp = file.transcript;
    indexed.in_todos = file.in_todos;
    SetIndexedMetadata(&indexed, entry.metadata);
    return indexed;
}

// The words an index holds for a recording whose transcript did not read now, taken into `indexed`: false when it has
// none.
bool TakeKeptWords(const Index &index, Indexed *indexed)
{
    for (const Indexed &kept : index) {
        if (kept.base == indexed->base) {
            indexed->snippet = kept.snippet;
            return !kept.snippet.empty();
        }
    }
    return false;
}

// The entry a read of its files would give, as ReadEntry builds it.
RecordingEntry EntryFromIndexed(const Indexed &indexed)
{
    const std::string base_path =
        JoinPath(JoinPath(s_index_mount, FolderName(indexed.in_todos)), indexed.base.c_str());
    RecordingEntry entry;
    entry.recording_id = indexed.id.c_str();
    entry.recording_path = base_path + ".wav";
    entry.transcript_path = base_path + ".txt";
    entry.metadata_path = base_path + ".json";
    entry.snippet.assign(indexed.snippet.c_str(), indexed.snippet.size());
    entry.modified_unix_seconds = storage_service::StampSeconds(indexed.metadata_stamp);
    entry.metadata = indexed.metadata;
    if (indexed.has_id) {
        entry.metadata.recording_id = entry.recording_id;
    }
    return entry;
}

// The counts over the index. Under s_mutex.
Snapshot CountIndex()
{
    Snapshot counts = {};
    counts.initialized = true;
    counts.available = true;
    for (const Indexed &indexed : s_index) {
        CountRecording(indexed.metadata, &counts);
    }
    return counts;
}

// The recording whose files are named `base`, as the writes find one on the card; null when the index has none.
Indexed *FindIndexed(const char *base)
{
    for (Indexed &indexed : s_index) {
        if (std::strcmp(indexed.base.c_str(), base) == 0) {
            return &indexed;
        }
    }
    return nullptr;
}

// The card may no longer be as the index says: a check is due, and TakeCheckAsked hears of it. `base`, when given, is a
// recording the check reads whatever its stamps say. A scan reading now may lack what changed, so it ends as failed.
// Under s_mutex.
void AskCheckLocked(const std::string &base = {})
{
    if (!base.empty() && std::find(s_reread.begin(), s_reread.end(), base) == s_reread.end()) {
        s_reread.push_back(base);
    }
    ++s_checks_asked;
    s_ask_untold = true;
    s_scan_stands = false;
}

void AskCheck(const std::string &base = {})
{
    std::lock_guard<std::mutex> lock(s_mutex);
    AskCheckLocked(base);
}

// `fresh` becomes the index, for the card `card` as mounted. Under s_check_mutex and s_mutex.
void TakeIndexLocked(Index *fresh, uint64_t card, uint32_t mount_generation, const std::string &mount)
{
    s_index.swap(*fresh);
    s_index_mount = mount;
    s_index_mount_generation = mount_generation;
    s_index_card = card;
    s_index_valid = true;
    s_unseen = false;
}

// The standing index changed: its copy in the flash is due. Under s_mutex; KickCache, after it is let go, starts the
// writer.
void MarkCacheDueLocked()
{
    if (s_index_valid) {
        s_cache_due = true;
        s_cache_change_us = esp_timer_get_time();
    }
}

void KickCache();

// The index stands for the card now mounted: it was taken up under this mount. A check may be due all the same. Under
// s_mutex; `mount_generation` is storage_service::MountGeneration(), read before s_mutex is taken.
bool IndexStandsLocked(uint32_t mount_generation)
{
    return s_index_valid && mount_generation == s_index_mount_generation;
}

// A write the index follows while a check or a scan reads: that read keeps the index's entry for the recording. Under
// s_mutex.
void TouchLocked(const std::string &base)
{
    if (s_checking || s_scan_stands) {
        s_touched.push_back(base);
    }
}

// A check or a scan has ended: what was written meanwhile is forgotten once neither reads. Under s_mutex.
void ReadEndedLocked()
{
    if (!s_checking && !s_scan_stands) {
        s_touched.clear();
    }
}

// After a write the card took: `follow` brings the index in step with it, the counts are taken from the index, and the
// handler is told, with no read of the card. With no standing index, or one `follow` cannot bring in step (it returns
// false), a check is asked for that reads `base`, the recording written; it runs on a later task, never on the
// caller's, which is LVGL's (APP_ARCHITECTURE §12), and tells the handler then.
template <typename Follow>
void FollowWrite(const std::string &base, Follow follow)
{
    const uint32_t mount_generation = storage_service::MountGeneration();
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (!IndexStandsLocked(mount_generation) || !follow()) {
            AskCheckLocked(base);
            return;
        }
        s_snapshot = CountIndex();
        TouchLocked(base);
        MarkCacheDueLocked();
    }
    KickCache();
    NotifyHandler();
}

// A mark's rewrite of one recording's metadata, and the index brought in step with it. A recording not on the card
// changed nothing; any other failure may have left the file half-written, so a check reads it again.
bool RunMutate(MutateContext *context)
{
    const esp_err_t err = storage_service::RunWithMountedFilesystem(MutateMetadataOnMountedFilesystem, context);
    if (!context->applied) {
        if (err != ESP_ERR_NOT_FOUND) {
            AskCheck(context->recording_id);
        }
        return false;
    }
    FollowWrite(context->recording_id, [&] {
        Indexed *indexed = FindIndexed(context->recording_id);
        if (indexed == nullptr) {
            return false;
        }
        SetIndexedMetadata(indexed, context->written);
        indexed->metadata_stamp = context->metadata_stamp;
        return true;
    });
    return true;
}

struct ReadTranscriptContext {
    const char *base = nullptr;      // the file's name without its extension
    bool todos_first = false;        // the index has it in `todos/`: look there first
    std::string *words = nullptr;
};

// One `.txt` read whole, from the folder the index names first, then the other. Never ESP_FAIL, ESP_ERR_INVALID_STATE
// or ESP_ERR_TIMEOUT: RunWithMountedFilesystem retries those after a remount, which moves the mount's generation, so one
// unreadable file would cost a remount and a check of the card on every show (APP_ARCHITECTURE §12).
esp_err_t ReadTranscriptOnMountedFilesystem(const char *mount_point, void *context)
{
    auto *read = static_cast<ReadTranscriptContext *>(context);
    if (mount_point == nullptr || read == nullptr || read->base == nullptr || read->words == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }
    const char *folders[2] = {"recordings", "todos"};
    if (read->todos_first) {
        std::swap(folders[0], folders[1]);
    }
    for (const char *folder : folders) {
        const std::string path = JoinPath(JoinPath(mount_point, folder), read->base) + ".txt";
        errno = 0;
        FILE *file = std::fopen(path.c_str(), "rb");
        if (file == nullptr) {
            if (errno == ENOENT) {
                continue;
            }
            ESP_LOGD(kTag, "Transcript of %s did not open: errno %d", read->base, errno);
            return ESP_ERR_INVALID_RESPONSE;
        }
        long size = -1;
        if (std::fseek(file, 0, SEEK_END) == 0) {
            size = std::ftell(file);
        }
        if (size <= 0 || static_cast<size_t>(size) > kMaxTranscriptBytes) {
            std::fclose(file);
            return size < 0 ? ESP_ERR_INVALID_RESPONSE : ESP_ERR_INVALID_SIZE;
        }
        std::string words(static_cast<size_t>(size), '\0');
        const bool whole = std::fseek(file, 0, SEEK_SET) == 0 &&
                           std::fread(words.data(), 1, words.size(), file) == words.size();
        std::fclose(file);
        if (!whole) {
            ESP_LOGD(kTag, "Transcript of %s did not read", read->base);
            return ESP_ERR_INVALID_RESPONSE;
        }
        *read->words = std::move(words);
        return ESP_OK;
    }
    return ESP_ERR_NOT_FOUND;
}

struct LoadClipContext {
    const char *recording_id = nullptr;
    recording_service::RecordedClipPtr *out_clip = nullptr;
};

// Reads a 16-bit mono WAV the archive wrote back into one chunk of a clip.
esp_err_t LoadClipOnMountedFilesystem(const char *mount_point, void *context)
{
    auto *load = static_cast<LoadClipContext *>(context);
    if (mount_point == nullptr || load == nullptr || load->recording_id == nullptr || load->out_clip == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }

    std::string base_path;
    if (!ResolveExistingBasePath(mount_point, load->recording_id, &base_path)) {
        return ESP_ERR_NOT_FOUND;
    }

    const std::string wav_path = base_path + ".wav";
    FILE *file = std::fopen(wav_path.c_str(), "rb");
    if (file == nullptr) {
        return ESP_ERR_NOT_FOUND;
    }

    WavHeader header = {};
    if (std::fread(&header, 1, sizeof(header), file) != sizeof(header) || std::memcmp(header.riff, "RIFF", 4) != 0 ||
        std::memcmp(header.wave, "WAVE", 4) != 0) {
        std::fclose(file);
        return ESP_FAIL;
    }

    // The header's data size, held to what the file has.
    long file_size = 0;
    if (std::fseek(file, 0, SEEK_END) == 0) {
        file_size = std::ftell(file);
    }
    const size_t available_bytes =
        file_size > static_cast<long>(sizeof(header)) ? static_cast<size_t>(file_size) - sizeof(header) : 0;
    const size_t data_bytes = std::min(static_cast<size_t>(header.data_size), available_bytes);
    const size_t sample_count = data_bytes / sizeof(int16_t);
    if (sample_count == 0 || std::fseek(file, sizeof(header), SEEK_SET) != 0) {
        std::fclose(file);
        return ESP_FAIL;
    }

    recording_service::RecordedClip::Chunk chunk;
    chunk.resize(sample_count);
    const size_t read = std::fread(chunk.data(), sizeof(int16_t), sample_count, file);
    std::fclose(file);
    if (read == 0) {
        return ESP_FAIL;
    }
    chunk.resize(read);

    const uint32_t sample_rate = header.sample_rate != 0 ? header.sample_rate : 16000;
    recording_service::RecordedClip::ChunkList chunks;
    chunks.push_back(std::move(chunk));
    *load->out_clip = std::make_shared<recording_service::RecordedClip>(sample_rate, read, std::move(chunks));
    return ESP_OK;
}

struct DeleteContext {
    const char *recording_id = nullptr;
    bool deleted = false;
};

bool FileExists(const std::string &path)
{
    struct stat st = {};
    return stat(path.c_str(), &st) == 0;
}

constexpr std::array<const char *, 3> kRecordingSuffixes = {".wav", ".json", ".txt"};

// The folder a recording sits in, found by any of its three files, not the `.wav` alone, so a recording that lost its
// audio can still be deleted. Null when it is in neither.
const char *FindRecordingFolder(const char *mount_point, const char *recording_id, std::string *base_path)
{
    for (const char *subdir : {"recordings", "todos"}) {
        const std::string candidate = JoinPath(JoinPath(mount_point, subdir), recording_id);
        for (const char *suffix : kRecordingSuffixes) {
            if (FileExists(candidate + suffix)) {
                *base_path = candidate;
                return subdir;
            }
        }
    }
    return nullptr;
}

// Moves each file of the recording that exists from base_path to target_base, in the trash or the archive. A file of
// the same id already there is refused, never overwritten, before any moves; a move that fails puts back the ones done.
// A recording with no file left in its folder moves nothing, and is moved.
Moved MoveRecordingFiles(const std::string &base_path, const std::string &target_base)
{
    std::array<bool, kRecordingSuffixes.size()> source_exists = {};
    for (size_t index = 0; index < kRecordingSuffixes.size(); ++index) {
        source_exists[index] = FileExists(base_path + kRecordingSuffixes[index]);
        if (source_exists[index] && FileExists(target_base + kRecordingSuffixes[index])) {
            ESP_LOGW(kTag, "Move target already exists: %s%s", target_base.c_str(), kRecordingSuffixes[index]);
            return Moved::kRefused;
        }
    }
    std::array<bool, kRecordingSuffixes.size()> moved = {};
    for (size_t index = 0; index < kRecordingSuffixes.size(); ++index) {
        if (!source_exists[index]) {
            continue;
        }
        const std::string src = base_path + kRecordingSuffixes[index];
        const std::string dst = target_base + kRecordingSuffixes[index];
        errno = 0;
        if (std::rename(src.c_str(), dst.c_str()) != 0) {
            ESP_LOGW(kTag, "Move failed: %s -> %s errno=%d (%s)", src.c_str(), dst.c_str(), errno,
                     std::strerror(errno));
            for (size_t rollback = 0; rollback < index; ++rollback) {
                if (moved[rollback]) {
                    (void)std::rename((target_base + kRecordingSuffixes[rollback]).c_str(),
                                      (base_path + kRecordingSuffixes[rollback]).c_str());
                }
            }
            return Moved::kFailed;
        }
        moved[index] = true;
    }
    return Moved::kMoved;
}

// Never unlinks: the recording's files move to `trash/<folder>/` under the same id, out of the check's and the scan's
// reach and still on the card. A move that fails puts back the ones done, so a recording is never split between the
// archive and the trash.
esp_err_t DeleteRecordingOnMountedFilesystem(const char *mount_point, void *context)
{
    auto *del = static_cast<DeleteContext *>(context);
    if (mount_point == nullptr || del == nullptr || del->recording_id == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }
    std::string base_path;
    const char *subdir = FindRecordingFolder(mount_point, del->recording_id, &base_path);
    if (subdir == nullptr) {
        // Already gone from the archive: a delete that succeeds, so a caller can drop it from its list.
        del->deleted = true;
        return ESP_OK;
    }
    const std::string trash_root = JoinPath(mount_point, "trash");
    const std::string trash_dir = JoinPath(trash_root, subdir);
    if (!EnsureDirectoryExists(trash_root) || !EnsureDirectoryExists(trash_dir)) {
        return ESP_FAIL;
    }
    del->deleted = MoveRecordingFiles(base_path, JoinPath(trash_dir, del->recording_id)) == Moved::kMoved;
    return del->deleted ? ESP_OK : ESP_FAIL;
}

// The archive's folder for a recording: `YYYY-MM` from its local date, read as digits so no metadata names a path, or
// `undated`.
std::string MonthOf(const ArchiveMetadata &metadata)
{
    const std::string &date = metadata.created_local_date;
    const auto digits = [&](size_t from, size_t to) {
        for (size_t at = from; at < to; ++at) {
            if (date[at] < '0' || date[at] > '9') {
                return false;
            }
        }
        return true;
    };
    if (date.size() >= 7 && digits(0, 4) && date[4] == '-' && digits(5, 7)) {
        return date.substr(0, 7);
    }
    return "undated";
}

// A folder name a journal line may give: digits and dashes, as MonthOf makes, or `undated`; never a path.
bool PlainMonth(const std::string &month)
{
    if (month == "undated") {
        return true;
    }
    return month.size() == 7 && std::all_of(month.begin(), month.end(), [](char c) {
               return (c >= '0' && c <= '9') || c == '-';
           });
}

// Finishes the moves a journal names, left by a power cut or a failed hold: each recording's files still in its folder
// move on to the archive, unless one of them is there already, which a move refuses. Then the journal goes, unless a
// move failed: kept, the next check finishes it, so no recording stays split between its folder and the archive. A
// check runs it before it lists the folders, so no recording is listed with part of its files gone. Returns how many
// finished.
int FinishMoves(const char *mount_point)
{
    const std::string journal = JoinPath(JoinPath(mount_point, "archive"), kMovingName);
    if (!FileExists(journal)) {
        return 0;
    }
    std::string text;
    if (!ReadTextFile(journal, &text)) {
        return 0;  // the card's error: the next check tries again
    }
    int finished = 0;
    bool failed = false;
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) {
            end = text.size();
        }
        const std::string line = text.substr(at, end - at);
        at = end + 1;
        const size_t slash = line.find('/');
        const size_t space = line.rfind(' ');
        if (slash == std::string::npos || space == std::string::npos || space < slash) {
            continue;
        }
        const std::string folder = line.substr(0, slash);
        const std::string base = line.substr(slash + 1, space - slash - 1);
        const std::string month = line.substr(space + 1);
        if ((folder != "recordings" && folder != "todos") || base.empty() || base.find('/') != std::string::npos ||
            base.find("..") != std::string::npos || !PlainMonth(month)) {
            continue;
        }
        const std::string from = JoinPath(JoinPath(mount_point, folder), base);
        const std::string target_folder = JoinPath(JoinPath(mount_point, "archive"), month);
        bool left = false;
        for (const char *suffix : kRecordingSuffixes) {
            left = left || FileExists(from + suffix);
        }
        if (!left) {
            continue;  // moved whole, or never begun and gone some other way
        }
        if (!EnsureDirectoryExists(target_folder)) {
            failed = true;
            continue;
        }
        const Moved moved = MoveRecordingFiles(from, JoinPath(target_folder, base));
        if (moved == Moved::kMoved) {
            ESP_LOGW(kTag, "Finished moving %s to archive/%s", base.c_str(), month.c_str());
            ++finished;
        }
        failed = failed || moved == Moved::kFailed;
    }
    if (failed) {
        ESP_LOGW(kTag, "A move the journal names failed; keeping it for the next check");
    } else {
        (void)std::remove(journal.c_str());
    }
    return finished;
}

// Moves each victim's files from its folder to `archive/<month>/`, the hold's journal written first and removed once
// every move moved or was refused; a failed one leaves it for the next check. A card that fails leaves every move
// kFailed.
std::vector<Moved> ArchiveVictims(const char *mount_point, const std::vector<Victim> &victims)
{
    std::vector<Moved> moved(victims.size(), Moved::kFailed);
    const std::string root = JoinPath(mount_point, "archive");
    if (victims.empty() || !EnsureDirectoryExists(root)) {
        return moved;
    }
    std::string lines;
    for (const Victim &victim : victims) {
        lines += std::string(victim.in_todos ? "todos/" : "recordings/") + victim.base + " " + victim.month + "\n";
    }
    const std::string journal = JoinPath(root, kMovingName);
    if (!WriteFileBytes(journal, lines.data(), lines.size())) {
        return moved;  // no journal, no moves: a power cut could split one
    }
    for (size_t index = 0; index < victims.size(); ++index) {
        const Victim &victim = victims[index];
        const std::string folder = JoinPath(root, victim.month);
        if (!EnsureDirectoryExists(folder)) {
            continue;
        }
        const std::string from = JoinPath(JoinPath(mount_point, victim.in_todos ? "todos" : "recordings"), victim.base);
        moved[index] = MoveRecordingFiles(from, JoinPath(folder, victim.base));
        if (moved[index] == Moved::kMoved) {
            ESP_LOGI(kTag, "Archived %s to archive/%s", victim.base.c_str(), victim.month.c_str());
        }
    }
    if (std::none_of(moved.begin(), moved.end(), [](Moved m) { return m == Moved::kFailed; })) {
        (void)std::remove(journal.c_str());
    }
    return moved;
}

struct ArchiveContext {
    const std::vector<Victim> *victims = nullptr;
    std::vector<Moved> moved;
};

// Returns ESP_OK whatever the moves did, which `moved` carries: an error would have the storage service run it again
// after a remount, and a move is never retried in the dark.
esp_err_t ArchiveOnMountedFilesystem(const char *mount_point, void *context)
{
    auto *archive = static_cast<ArchiveContext *>(context);
    if (mount_point == nullptr || archive == nullptr || archive->victims == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }
    archive->moved = ArchiveVictims(mount_point, *archive->victims);
    return ESP_OK;
}

// The recordings Archive may move, oldest first: past the newest kKeptRecordings in the lists' order, Archivable, and
// not refused this boot. Under s_mutex, the index standing.
std::vector<const Indexed *> OlderLocked()
{
    std::vector<const Indexed *> ranked;
    ranked.reserve(s_index.size());
    for (const Indexed &indexed : s_index) {
        ranked.push_back(&indexed);
    }
    std::vector<const Indexed *> older;
    if (ranked.size() <= kKeptRecordings) {
        return older;
    }
    std::sort(ranked.begin(), ranked.end(), [](const Indexed *a, const Indexed *b) {
        return Newer(a->metadata, a->id.c_str(), b->metadata, b->id.c_str());
    });
    for (size_t index = ranked.size(); index-- > kKeptRecordings;) {
        const Indexed &indexed = *ranked[index];
        if (Archivable(indexed.metadata) &&
            std::find(s_refused.begin(), s_refused.end(), indexed.base.c_str()) == s_refused.end()) {
            older.push_back(&indexed);
        }
    }
    return older;
}

// The next `most` of them, as the moves name them. Under s_mutex, the index standing.
std::vector<Victim> PickOlderLocked(size_t most)
{
    std::vector<Victim> victims;
    for (const Indexed *indexed : OlderLocked()) {
        if (victims.size() == most) {
            break;
        }
        victims.push_back({std::string(indexed->base.c_str()), indexed->in_todos, MonthOf(indexed->metadata)});
    }
    return victims;
}

// The index follows the moves to the archive: the moved leave it, and one refused is not picked again until the next
// boot. False when a move failed, which may have left a recording split between its folder and the archive: a check is
// asked for, which finishes the moves the journal names and reads it. `*archived` counts the moved. Under s_mutex.
bool FollowMovesLocked(const std::vector<Victim> &victims, const std::vector<Moved> &moved, int *archived)
{
    bool ok = true;
    for (size_t index = 0; index < victims.size(); ++index) {
        const Moved outcome = index < moved.size() ? moved[index] : Moved::kFailed;
        const std::string &base = victims[index].base;
        if (outcome == Moved::kMoved) {
            std::erase_if(s_index, [&](const Indexed &indexed) { return indexed.base == base.c_str(); });
            TouchLocked(base);
            ++*archived;
        } else if (outcome == Moved::kRefused) {
            s_refused.push_back(base);
        } else {
            AskCheckLocked(base);
            ok = false;
        }
    }
    MarkCacheDueLocked();
    return ok;
}

struct ArchiveTaskArgs {
    ArchiveHandler handler = nullptr;
    void *context = nullptr;
};
ArchiveTaskArgs s_archive_args;  // under s_mutex, set by StartArchive for its task

void ArchiveTask(void *)
{
    ArchiveTaskArgs args;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        args = s_archive_args;
    }
    (void)ArchiveOlder(args.handler, args.context);
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_archiving = false;
    }
    const unsigned left = static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr));
    ESP_LOGI(kTag, "%s: %u B of stack never used", kArchiveTaskName, left);
    vTaskDeleteWithCaps(nullptr);
}

// One recording of the archive as the bench's restore moves it back: its month's folder, its base name, its folder.
struct Archived {
    std::string month;
    std::string base;
    bool to_todos = false;
};

struct RestoreContext {
    std::vector<Archived> found;  // filled by the first hold
    const std::vector<Archived> *moving = nullptr;  // a later hold's
    int moved = 0;
};

// The first hold: finishes any journal's moves, then reads each `archive/<month>/<id>.json` for the folder its tag
// sends it back to. The names are gathered before any move, as a folder is never renamed into while it is read.
esp_err_t FindArchivedOnMountedFilesystem(const char *mount_point, void *context)
{
    auto *restore = static_cast<RestoreContext *>(context);
    restore->found.clear();
    (void)FinishMoves(mount_point);
    const std::string root = JoinPath(mount_point, "archive");
    std::vector<std::string> months;
    if (DIR *dir = opendir(root.c_str())) {
        while (struct dirent *entry = readdir(dir)) {
            const std::string name = entry->d_name;
            if (PlainMonth(name)) {
                months.push_back(name);
            }
        }
        closedir(dir);
    } else {
        return errno == ENOENT ? ESP_OK : ESP_FAIL;
    }
    for (const std::string &month : months) {
        const std::string folder = JoinPath(root, month);
        std::vector<std::string> bases;
        if (DIR *dir = opendir(folder.c_str())) {
            while (struct dirent *entry = readdir(dir)) {
                const std::string name = entry->d_name;
                if (name.size() > 5 && name.compare(name.size() - 5, 5, ".json") == 0) {
                    bases.push_back(name.substr(0, name.size() - 5));
                }
            }
            closedir(dir);
        }
        for (const std::string &base : bases) {
            std::string json;
            ArchiveMetadata metadata = {};
            if (ReadTextFile(JoinPath(folder, base + ".json"), &json) && ParseMetadata(json, &metadata)) {
                restore->found.push_back({month, base, IsTodoRecordingTag(metadata.tag)});
            }
        }
    }
    return ESP_OK;
}

// A later hold: moves its share back. Always ESP_OK, as Archive's holds, so no move is run twice after a remount.
esp_err_t RestoreOnMountedFilesystem(const char *mount_point, void *context)
{
    auto *restore = static_cast<RestoreContext *>(context);
    for (const Archived &archived : *restore->moving) {
        const std::string folder = JoinPath(mount_point, archived.to_todos ? "todos" : "recordings");
        if (!EnsureDirectoryExists(folder)) {
            continue;
        }
        const std::string from = JoinPath(JoinPath(JoinPath(mount_point, "archive"), archived.month), archived.base);
        if (MoveRecordingFiles(from, JoinPath(folder, archived.base)) == Moved::kMoved) {
            ++restore->moved;
        }
    }
    return ESP_OK;
}

// --- The index's copy in the flash ----------------------------------------------------------------------------------

// The payload (index_cache::kFormat 2): a u32 count, then each recording as flags (bit 0 has_id, 1 in_todos, 2
// time_valid, 3 has_transcript, 4 completed, 5 follow_up, 6 follow_up_completed), the tag, the metadata's version, its
// instant, its duration, the metadata file's stamp and the transcript's (each a u32 size, u16 date and u16 time), then
// its base name, its id when it has one, its local date and its snippet, each a u16 length and the bytes.
// Little-endian, as the chip is.
static_assert(sizeof(FileStamp) == 8, "a stamp is written whole, with no padding");

void Put(index_cache::Bytes *out, const void *data, size_t length)
{
    const auto *bytes = static_cast<const uint8_t *>(data);
    out->insert(out->end(), bytes, bytes + length);
}

template <typename T>
void PutValue(index_cache::Bytes *out, T value)
{
    Put(out, &value, sizeof(value));
}

void PutText(index_cache::Bytes *out, const char *text, size_t length)
{
    length = std::min<size_t>(length, UINT16_MAX);
    PutValue<uint16_t>(out, static_cast<uint16_t>(length));
    Put(out, text, length);
}

void EncodeIndexLocked(index_cache::Bytes *out)
{
    out->clear();
    PutValue<uint32_t>(out, static_cast<uint32_t>(s_index.size()));
    for (const Indexed &indexed : s_index) {
        const RecordingMetadata &m = indexed.metadata;
        const uint8_t flags = (indexed.has_id ? 1 : 0) | (indexed.in_todos ? 2 : 0) | (m.time_valid ? 4 : 0) |
                              (m.has_transcript ? 8 : 0) | (m.completed ? 16 : 0) | (m.follow_up ? 32 : 0) |
                              (m.follow_up_completed ? 64 : 0);
        PutValue<uint8_t>(out, flags);
        PutValue<uint8_t>(out, static_cast<uint8_t>(m.tag));
        PutValue<int32_t>(out, m.version);
        PutValue<int64_t>(out, m.created_unix_seconds);
        PutValue<uint32_t>(out, m.duration_ms);
        PutValue(out, indexed.metadata_stamp);
        PutValue(out, indexed.transcript_stamp);
        PutText(out, indexed.base.c_str(), indexed.base.size());
        if (indexed.has_id) {
            PutText(out, indexed.id.c_str(), indexed.id.size());
        }
        PutText(out, m.created_local_date.c_str(), m.created_local_date.size());
        PutText(out, indexed.snippet.c_str(), indexed.snippet.size());
    }
}

// Reads the payload back; false at the first field that runs past its end or does not make sense.
class PayloadReader {
public:
    explicit PayloadReader(const index_cache::Bytes &bytes) : at_(bytes.data()), left_(bytes.size()) {}

    template <typename T>
    bool Value(T *value)
    {
        if (left_ < sizeof(T)) {
            return false;
        }
        std::memcpy(value, at_, sizeof(T));
        at_ += sizeof(T);
        left_ -= sizeof(T);
        return true;
    }

    template <typename String>
    bool Text(String *text)
    {
        uint16_t length = 0;
        if (!Value(&length) || left_ < length) {
            return false;
        }
        text->assign(reinterpret_cast<const char *>(at_), length);
        at_ += length;
        left_ -= length;
        return true;
    }

    bool AtEnd() const { return left_ == 0; }

private:
    const uint8_t *at_;
    size_t left_;
};

bool DecodeIndex(const index_cache::Bytes &payload, Index *index)
{
    PayloadReader reader(payload);
    uint32_t count = 0;
    if (!reader.Value(&count) || count > payload.size()) {
        return false;
    }
    index->clear();
    index->reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        Indexed indexed;
        RecordingMetadata &m = indexed.metadata;
        uint8_t flags = 0, tag = 0;
        if (!reader.Value(&flags) || !reader.Value(&tag) || tag > static_cast<uint8_t>(RecordingTag::kIdea) ||
            !reader.Value(&m.version) || !reader.Value(&m.created_unix_seconds) || !reader.Value(&m.duration_ms) ||
            !reader.Value(&indexed.metadata_stamp) || !reader.Value(&indexed.transcript_stamp) ||
            !reader.Text(&indexed.base) || indexed.base.empty()) {
            return false;
        }
        indexed.has_id = (flags & 1) != 0;
        indexed.in_todos = (flags & 2) != 0;
        m.time_valid = (flags & 4) != 0;
        m.has_transcript = (flags & 8) != 0;
        m.completed = (flags & 16) != 0;
        m.follow_up = (flags & 32) != 0;
        m.follow_up_completed = (flags & 64) != 0;
        m.tag = static_cast<RecordingTag>(tag);
        if (!indexed.has_id) {
            indexed.id.assign(indexed.base.c_str());  // a listing's entry takes its id from the file's name
        } else if (!reader.Text(&indexed.id)) {
            return false;
        }
        if (!reader.Text(&m.created_local_date) || !reader.Text(&indexed.snippet)) {
            return false;
        }
        index->push_back(std::move(indexed));
    }
    return reader.AtEnd();
}

// Writes what is due: the formatted cards' copies cleared, then the index for its card, which may be out by now: a
// recording saved just before it was pulled is in its copy when it comes back. Holds s_cache_write_mutex, so the task
// and FlushCache never write at once. On the board, call it only from a task whose stack is in internal RAM.
bool WriteCache()
{
    const index_cache::Store *store = index_cache::DefaultStore();
    std::lock_guard<std::mutex> writing(s_cache_write_mutex);
    std::vector<uint64_t> clear;
    bool save = false;
    uint64_t card = 0;
    size_t count = 0;
    index_cache::Bytes payload;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        clear.swap(s_cache_clear);
        save = s_cache_due && s_index_valid && s_index_card != 0;
        s_cache_due = false;
        s_cache_now = false;
        if (save) {
            EncodeIndexLocked(&payload);
            card = s_index_card;
            count = s_index.size();
        }
    }
    if (clear.empty() && !save) {
        return true;  // nothing due, or no index to write
    }
    if (store == nullptr) {
        return false;
    }
    const int64_t start = esp_timer_get_time();
    std::vector<uint64_t> uncleared;
    for (const uint64_t formatted : clear) {
        if (!index_cache::Clear(*store, formatted)) {
            uncleared.push_back(formatted);
        }
    }
    const bool saved = !save || index_cache::Save(*store, card, payload);
    const bool ok = saved && uncleared.empty();
    if (!ok) {  // still due: the next change tries again, or the power-off
        std::lock_guard<std::mutex> lock(s_mutex);
        s_cache_due = s_cache_due || !saved;
        s_cache_clear.insert(s_cache_clear.end(), uncleared.begin(), uncleared.end());
    }
    ESP_LOGI(kTag, "Index %s the flash: %u recordings, %u bytes in %lld ms", ok ? "written to" : "NOT written to",
             static_cast<unsigned>(count), static_cast<unsigned>(payload.size()),
             static_cast<long long>((esp_timer_get_time() - start) / 1000));
    return ok;
}

// Writes the copy once the index has had no change for kCacheQuietUs, at once with a new recording in it, and again
// while changes keep coming.
void CacheTask(void *)
{
    for (;;) {
        int64_t wait_us = 0;
        {
            std::lock_guard<std::mutex> lock(s_mutex);
            if (!s_cache_due && s_cache_clear.empty()) {
                s_cache_running = false;
                break;
            }
            wait_us = s_cache_now ? 0 : s_cache_change_us + kCacheQuietUs - esp_timer_get_time();
        }
        if (wait_us > 0) {
            vTaskDelay(pdMS_TO_TICKS(std::min(wait_us, kCachePollUs) / 1000) + 1);
            continue;
        }
        if (!WriteCache()) {  // what it could not write stays due; ending here, the task never spins on a bad flash
            std::lock_guard<std::mutex> lock(s_mutex);
            s_cache_running = false;
            break;
        }
    }
    const unsigned left = static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr));
    ESP_LOGI(kTag, "%s: %u B of stack never used", kCacheTaskName, left);
    vTaskDelete(nullptr);
}

void KickCache()
{
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (s_cache_running || (!s_cache_due && s_cache_clear.empty())) {
            return;
        }
        s_cache_running = true;
    }
    // Its stack in internal RAM: a write to the flash turns off the cache that PSRAM is read through.
    if (index_cache::DefaultStore() == nullptr ||
        xTaskCreate(CacheTask, kCacheTaskName, kCacheTaskStack, nullptr, kCacheTaskPriority, nullptr) != pdPASS) {
        if (index_cache::DefaultStore() != nullptr) {
            ESP_LOGW(kTag, "Failed to start %s: the copy waits for the next change", kCacheTaskName);
        }
        std::lock_guard<std::mutex> lock(s_mutex);
        s_cache_running = false;
    }
}

// The index's entries by their files' names, for a search or a comparison.
std::vector<const Indexed *> ByBase(const Index &index)
{
    std::vector<const Indexed *> sorted;
    sorted.reserve(index.size());
    for (const Indexed &indexed : index) {
        sorted.push_back(&indexed);
    }
    std::sort(sorted.begin(), sorted.end(), [](const Indexed *x, const Indexed *y) { return x->base < y->base; });
    return sorted;
}

bool SameRecording(const Indexed &x, const Indexed &y)
{
    const RecordingMetadata &m = x.metadata, &n = y.metadata;
    return x.base == y.base && x.id == y.id && x.has_id == y.has_id && x.in_todos == y.in_todos &&
           x.snippet == y.snippet && x.metadata_stamp == y.metadata_stamp &&
           x.transcript_stamp == y.transcript_stamp && m.version == n.version &&
           m.created_unix_seconds == n.created_unix_seconds && m.created_local_date == n.created_local_date &&
           m.time_valid == n.time_valid && m.duration_ms == n.duration_ms && m.has_transcript == n.has_transcript &&
           m.tag == n.tag && m.completed == n.completed && m.follow_up == n.follow_up &&
           m.follow_up_completed == n.follow_up_completed;
}

// The same recordings, in any order: what decides whether a scan changed the lists.
bool SameIndex(const Index &a, const Index &b)
{
    const std::vector<const Indexed *> left = ByBase(a), right = ByBase(b);
    return std::equal(left.begin(), left.end(), right.begin(), right.end(),
                      [](const Indexed *x, const Indexed *y) { return SameRecording(*x, *y); });
}

// Written while the check or the scan reading now read: the index's entry wins. Under s_mutex.
bool Touched(const char *base)
{
    return std::find(s_touched.begin(), s_touched.end(), base) != s_touched.end();
}

// --- The check of the card ------------------------------------------------------------------------------------------

// A card's copy in the flash, as arc_load reads it for the check that waits for it. Under s_check_mutex: one load runs
// at a time.
struct CopyLoad {
    uint64_t card = 0;
    bool found = false;
    bool last_used = false;
    Index index;
    SemaphoreHandle_t done = nullptr;  // made once, never deleted
};
CopyLoad s_load;

void LoadTask(void *)
{
    {
        const index_cache::Store *store = index_cache::DefaultStore();
        index_cache::Bytes payload;
        s_load.found = store != nullptr && index_cache::Load(*store, s_load.card, &payload, &s_load.last_used) &&
                       DecodeIndex(payload, &s_load.index);
    }
    const unsigned left = static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr));
    ESP_LOGI(kTag, "%s: %u B of stack never used", kLoadTaskName, left);
    xSemaphoreGive(s_load.done);
    vTaskDelete(nullptr);
}

// The index taken up for the card mounted under `mount_generation`, before the card is listed: the one in RAM when it is
// this card's, else the card's copy in the flash. With neither, none stands yet. False when the copy could not be
// looked for, so a card with one is never taken for an unseen card. Under s_check_mutex.
bool TakeUpIndex(uint32_t mount_generation)
{
    const uint64_t card = storage_service::CardIdentity();
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (IndexStandsLocked(mount_generation)) {
            return true;
        }
        // Identity 0 is a card whose serial did not read, so two zeros need not be one card.
        if (s_index_valid && card != 0 && s_index_card == card) {
            s_index_mount_generation = mount_generation;
            s_index_mount = storage_service::MountPoint();
            ++s_checks_asked;  // it stands, not yet checked under this mount
            return true;
        }
    }
    if (card == 0) {
        return true;
    }
    const int64_t start = esp_timer_get_time();
    static StaticSemaphore_t done;
    if (s_load.done == nullptr) {
        s_load.done = xSemaphoreCreateBinaryStatic(&done);
    }
    s_load.card = card;
    s_load.found = false;
    if (xTaskCreate(LoadTask, kLoadTaskName, kCacheTaskStack, nullptr, kCardTaskPriority, nullptr) != pdPASS) {
        ESP_LOGW(kTag, "Failed to start %s: the card is not checked", kLoadTaskName);
        return false;
    }
    (void)xSemaphoreTake(s_load.done, portMAX_DELAY);
    if (s_load.found) {
        std::lock_guard<std::mutex> lock(s_mutex);
        TakeIndexLocked(&s_load.index, card, mount_generation, storage_service::MountPoint());
        ++s_checks_asked;
        s_snapshot = CountIndex();
        if (!s_load.last_used) {
            MarkCacheDueLocked();  // another card was used since: saved again, this one is the last to lose its slot
        }
    }
    ESP_LOGI(kTag, "%s in %lld ms", s_load.found ? "Index loaded from the flash" : "No index of this card in the flash",
             static_cast<long long>((esp_timer_get_time() - start) / 1000));
    Index().swap(s_load.index);  // the index it replaced, or what a copy that did not decode left
    return true;
}

// What a check found, for its log line.
struct CheckCounts {
    int gone = 0;      // left the index: no longer on the card
    int changed = 0;   // took what the card now holds, or joined the index
    int later = 0;     // changed past kMostChanged: for the next check
    int unlisted = 0;  // on the card and not in the index: only Scan files lists them
};

// The recordings a check reads again: those the last writes left to it, and the first kMostChanged whose folder or
// files' stamps are not the index's. `names.files` is in the order of their names. Those that did not read last time
// take only the places left, so eight that never read keep no other change waiting.
CardFiles PickChanged(const NamesContext &names, const std::vector<std::string> &reread, CheckCounts *counts)
{
    CardFiles again;
    CardFiles unread;
    size_t changed = 0;
    const auto pick = [&](const CardFile &file) {
        if (changed++ < kMostChanged) {
            again.push_back(file);
        } else {
            ++counts->later;
        }
    };
    std::lock_guard<std::mutex> lock(s_mutex);
    std::vector<const Indexed *> listed;
    if (IndexStandsLocked(names.mount_generation)) {
        listed = ByBase(s_index);
    }
    for (const CardFile &file : names.files) {
        const auto at = std::lower_bound(listed.begin(), listed.end(), file.base,
                                         [](const Indexed *x, const PsramString &base) { return x->base < base; });
        const Indexed *indexed = at != listed.end() && (*at)->base == file.base ? *at : nullptr;
        if (std::find(reread.begin(), reread.end(), file.base.c_str()) != reread.end()) {
            again.push_back(file);
        } else if (indexed == nullptr) {
            ++counts->unlisted;
        } else if (indexed->metadata_stamp == kUnreadStamp || indexed->transcript_stamp == kUnreadStamp) {
            unread.push_back(file);
        } else if (indexed->in_todos != file.in_todos || indexed->metadata_stamp != file.metadata ||
                   indexed->transcript_stamp != file.transcript) {
            pick(file);
        }
    }
    for (const CardFile &file : unread) {
        pick(file);
    }
    return again;
}

// A recording a check read again.
struct ReadAgain {
    enum class Outcome : uint8_t {
        kListed,
        kDropped,  // gone since the folder was listed, or its metadata corrupt: not listed, as Scan files has it
        kKept,     // there and did not read: the index's entry stays, stamped as unread, for the next check
    };
    CardFile file;
    RecordingEntry entry = {};
    Outcome outcome = Outcome::kListed;
};

struct ReadAgainContext {
    const CardFiles *files = nullptr;
    std::vector<ReadAgain> read;
};

esp_err_t ReadAgainOnMountedFilesystem(const char *mount_point, void *context)
{
    auto *again = static_cast<ReadAgainContext *>(context);
    again->read.clear();  // a retry after a remount reads them from the first
    for (const CardFile &file : *again->files) {
        ReadAgain read = {.file = file};
        switch (ReadEntry(mount_point, &read.file, &read.entry)) {
            case EntryRead::kListed:
                break;
            case EntryRead::kSkipped:
                read.outcome = ReadAgain::Outcome::kDropped;
                break;
            case EntryRead::kFailed: {
                const esp_err_t there = LookForJson(mount_point, file);
                if (there == ESP_FAIL) {
                    return ESP_FAIL;
                }
                read.outcome = there == ESP_OK ? ReadAgain::Outcome::kKept : ReadAgain::Outcome::kDropped;
                break;
            }
        }
        again->read.push_back(std::move(read));
    }
    return ESP_OK;
}

// The index brought in step with the card: with none for this card an empty one is taken up, then what left the card
// leaves it and what was read again is replaced. A recording written meanwhile keeps the write's entry. Under
// s_check_mutex and s_mutex.
void ApplyCheckLocked(const NamesContext &names, const std::vector<ReadAgain> &read, CheckCounts *counts)
{
    if (!IndexStandsLocked(names.mount_generation)) {
        Index none;
        TakeIndexLocked(&none, names.card, names.mount_generation, names.mount);
        s_unseen = !names.files.empty();
        s_cache_due = false;  // what was due was another card's: an empty copy of this one would make it a card seen
    }
    const auto on_card = [&](const PsramString &base) {
        const auto at = std::lower_bound(names.files.begin(), names.files.end(), base,
                                         [](const CardFile &file, const PsramString &name) { return file.base < name; });
        return at != names.files.end() && at->base == base;
    };
    counts->gone = static_cast<int>(std::erase_if(s_index, [&](const Indexed &indexed) {
        return !on_card(indexed.base) && !Touched(indexed.base.c_str());
    }));
    for (const ReadAgain &again : read) {
        const PsramString &base = again.file.base;
        if (Touched(base.c_str())) {
            continue;
        }
        if (again.outcome == ReadAgain::Outcome::kKept) {
            if (Indexed *kept = FindIndexed(base.c_str()); kept != nullptr) {
                kept->metadata_stamp = kUnreadStamp;
            } else {  // no stamp to tell the next check by: left to it by name
                s_reread.emplace_back(base.c_str());
            }
            continue;
        }
        if (again.outcome == ReadAgain::Outcome::kDropped) {
            counts->changed +=
                static_cast<int>(std::erase_if(s_index, [&](const Indexed &indexed) { return indexed.base == base; }));
            continue;
        }
        Indexed fresh = IndexedFromEntry(again.entry, again.file);
        if (again.file.unread) {  // the words the index has for it, or none, and the file read again by the next check
            (void)TakeKeptWords(s_index, &fresh);
            fresh.transcript_stamp = kUnreadStamp;
        }
        Indexed *indexed = FindIndexed(base.c_str());
        if (indexed == nullptr) {
            s_index.push_back(std::move(fresh));
            s_cache_now = true;
            ++counts->changed;
        } else if (!SameRecording(*indexed, fresh)) {
            *indexed = std::move(fresh);
            ++counts->changed;
        }
    }
    s_snapshot = CountIndex();
    if (counts->gone > 0 || counts->changed > 0) {
        MarkCacheDueLocked();
    }
}

enum class Checked : uint8_t {
    kDone,
    kFailed,
    kRemounted,  // part way: the card may be another, so the check starts again
};

// The card's folders listed once in one hold of the bus, then what changed read in a second, and the index brought in
// step. Under s_check_mutex.
Checked ReadCheck(uint32_t mount_generation, const std::vector<std::string> &reread, CheckCounts *counts)
{
    const auto failed = [&] {
        return storage_service::MountGeneration() != mount_generation ? Checked::kRemounted : Checked::kFailed;
    };
    NamesContext names;
    if (storage_service::RunWithMountedFilesystem(ListNamesOnMountedFilesystem, &names) != ESP_OK) {
        return failed();
    }
    if (names.mount_generation != mount_generation) {
        return Checked::kRemounted;
    }
    std::sort(names.files.begin(), names.files.end(),
              [](const CardFile &a, const CardFile &b) { return a.base < b.base; });
    const CardFiles again = PickChanged(names, reread, counts);
    ReadAgainContext read = {.files = &again, .read = {}};
    if (!again.empty() &&
        storage_service::RunWithMountedFilesystem(ReadAgainOnMountedFilesystem, &read) != ESP_OK) {
        return failed();
    }
    if (storage_service::MountGeneration() != mount_generation) {
        return Checked::kRemounted;
    }
    std::lock_guard<std::mutex> lock(s_mutex);
    ApplyCheckLocked(names, read.read, counts);
    return Checked::kDone;
}

// One check from the index it takes up to how it ended, which it logs. Under s_check_mutex.
Checked CheckOnce(bool *changed)
{
    const int64_t start = esp_timer_get_time();
    const uint32_t mount_generation = storage_service::MountGeneration();
    if (!TakeUpIndex(mount_generation)) {
        return Checked::kFailed;
    }
    std::vector<std::string> reread;
    uint32_t asked = 0;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        asked = s_checks_asked;
        reread.swap(s_reread);
        s_checking = true;
    }
    CheckCounts counts;
    const Checked checked = ReadCheck(mount_generation, reread, &counts);
    size_t recordings = 0;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_checking = false;
        ReadEndedLocked();
        if (checked == Checked::kDone) {
            s_checks_met = asked;  // one asked for since is still due
        } else {
            s_reread.insert(s_reread.end(), reread.begin(), reread.end());
        }
        recordings = s_index.size();
    }
    if (checked != Checked::kDone) {
        ESP_LOGW(kTag, "Checking the card failed%s", checked == Checked::kRemounted ? ": it was remounted" : "");
        return checked;
    }
    *changed = counts.gone > 0 || counts.changed > 0;
    ESP_LOGI(kTag, "Card checked: %u recordings, %d gone, %d changed, %d more for the next check, %d not listed, in %lld ms",
             static_cast<unsigned>(recordings), counts.gone, counts.changed, counts.later, counts.unlisted,
             static_cast<long long>((esp_timer_get_time() - start) / 1000));
    return Checked::kDone;
}

// CheckCard's work, under s_check_mutex. `*tell`: the handler is to be told, once that mutex is let go.
bool CheckHeld(bool *tell)
{
    if (!storage_service::GetSnapshot().mounted) {
        return false;
    }
    const auto stands = [] {
        const uint32_t mount_generation = storage_service::MountGeneration();
        std::lock_guard<std::mutex> lock(s_mutex);
        return IndexStandsLocked(mount_generation);
    };
    const bool stood = stands();
    bool changed = false;
    Checked checked = CheckOnce(&changed);
    const bool remounted = checked == Checked::kRemounted;
    if (remounted) {
        checked = CheckOnce(&changed);
    }
    KickCache();
    // A card whose check failed is told too: its copy's index, if it has one, is the best there is.
    *tell = (!stood || remounted || changed) && stands();
    return checked == Checked::kDone;
}

// No check is due: the index stands and nothing asked for one since the last. Under s_mutex.
bool CheckedLocked(uint32_t mount_generation)
{
    return IndexStandsLocked(mount_generation) && s_checks_met == s_checks_asked;
}

// A check run now, or with `only_due` only when one is due; one running on another task is waited for first, and with
// `only_due` its result taken.
bool RunCheck(bool only_due)
{
    bool tell = false;
    bool checked = false;
    {
        std::lock_guard<std::mutex> checking(s_check_mutex);
        {
            const uint32_t mount_generation = storage_service::MountGeneration();
            std::lock_guard<std::mutex> lock(s_mutex);
            if (only_due) {
                checked = CheckedLocked(mount_generation);
            } else {
                ++s_checks_asked;  // so one that fails is still due
            }
        }
        checked = checked || CheckHeld(&tell);
    }
    if (tell) {
        NotifyHandler();
    }
    return checked;
}

// --- Scan files -----------------------------------------------------------------------------------------------------

// The index made of what the scan read: its entries, but for the recordings written meanwhile, whose entries the index
// keeps. A transcript on the card that did not read takes the words the index holds for it on this card, or none, and
// kUnreadStamp. Under s_mutex.
void FreshFromReadLocked(const ListEntriesContext &list, Index *fresh)
{
    // Identity 0 is a card whose serial did not read, so two zeros need not be one card.
    const bool same_card = list.card != 0 && s_index_card == list.card;
    const std::vector<RecordingEntry> &entries = *list.entries;
    fresh->reserve(entries.size());
    int unread = 0, kept = 0;  // logged once: s_mutex is held, which LVGL's task may wait on
    for (size_t i = 0; i < entries.size(); ++i) {
        Indexed indexed = IndexedFromEntry(entries[i], list.files[i]);
        if (Touched(indexed.base.c_str())) {
            continue;
        }
        if (list.files[i].unread) {
            ++unread;
            kept += same_card && TakeKeptWords(s_index, &indexed) ? 1 : 0;
            indexed.transcript_stamp = kUnreadStamp;
        }
        fresh->push_back(std::move(indexed));
    }
    if (unread > 0) {
        ESP_LOGW(kTag, "%d transcripts on the card did not read; %d keep the index's words", unread, kept);
    }
    for (const Indexed &indexed : s_index) {
        if (Touched(indexed.base.c_str())) {
            fresh->push_back(indexed);  // written since: the index has it as the card does now
        }
    }
}

// The scan's read may no longer become the index: it may lack something the index does not follow.
bool ScanOvertaken()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return !s_scan_stands;
}

// One hold of a scan: the files from `from`, until kScanHoldUs has passed, Stop is asked or none is left.
struct ScanHoldContext {
    const CardFiles *files = nullptr;
    size_t from = 0;
    ListEntriesContext *list = nullptr;
    size_t kept = 0;  // the entries before this hold: a retry after a remount starts from them again
    size_t next = 0;  // the first file it did not read
    int unread = 0;   // the files it skipped: there, but not read or not metadata
    int64_t took_us = 0;
};

esp_err_t ReadScanHoldOnMountedFilesystem(const char *mount_point, void *context)
{
    auto *hold = static_cast<ScanHoldContext *>(context);
    const int64_t start = esp_timer_get_time();
    hold->list->entries->resize(hold->kept);
    hold->list->files.resize(hold->kept);
    hold->next = hold->from;
    hold->unread = 0;
    do {
        CardFile file = (*hold->files)[hold->next];
        RecordingEntry entry = {};
        const EntryRead outcome = ReadEntry(mount_point, &file, &entry);
        if (outcome == EntryRead::kListed) {
            hold->list->entries->push_back(std::move(entry));
            hold->list->files.push_back(std::move(file));
        } else if (outcome == EntryRead::kSkipped) {
            ++hold->unread;
        } else {
            const esp_err_t there = LookForJson(mount_point, file);
            if (there == ESP_FAIL) {
                return ESP_FAIL;
            }
            hold->unread += there == ESP_OK ? 1 : 0;  // one gone since the names were listed is not the card's any more
        }
        ++hold->next;
        hold->took_us = esp_timer_get_time() - start;
    } while (hold->next < hold->files->size() && hold->took_us < kScanHoldUs && !s_scan_stop);
    return ESP_OK;
}

// The card read aside, the index as it was: the names in one hold, so the total is known at once, then the recordings
// in holds of about kScanHoldUs with a rest before each, the handler told before the rest. kReading when every file was
// read; else how the scan ended. `list->mount_generation` is the mount the scan began under: a remount in any hold, the
// names' included, ends it.
ScanOutcome ReadForScan(ListEntriesContext *list, ScanProgress *progress, ScanHandler handler, void *context)
{
    NamesContext names;
    names.writes = false;
    storage_service::CachedReads reads;  // each file is found by name, which reads its folder from the start
    if (reads.Run(ListNamesOnMountedFilesystem, &names) != ESP_OK) {
        return ScanOutcome::kFailed;
    }
    list->mount = names.mount;
    list->card = names.card;
    list->holds = 1;
    progress->total = static_cast<int>(names.files.size());
    int64_t longest_us = 0;
    for (size_t at = 0; at < names.files.size() && !s_scan_stop;) {
        if (handler != nullptr) {
            handler(*progress, context);
        }
        vTaskDelay(pdMS_TO_TICKS(kScanRestMs));  // after the names' hold too: each lets a lower task through
        if (s_scan_stop) {
            break;
        }
        if (storage_service::MountGeneration() != list->mount_generation || ScanOvertaken()) {
            return ScanOutcome::kFailed;
        }
        ScanHoldContext hold = {.files = &names.files, .from = at, .list = list, .kept = list->entries->size()};
        if (reads.Run(ReadScanHoldOnMountedFilesystem, &hold) != ESP_OK) {
            return ScanOutcome::kFailed;
        }
        ++list->holds;
        longest_us = std::max(longest_us, hold.took_us);
        at = hold.next;
        progress->read = static_cast<int>(at);
        progress->unread += hold.unread;
    }
    ESP_LOGI(kTag, "Scan read %d of %d recordings in %d holds, the longest %lld ms", progress->read, progress->total,
             list->holds, static_cast<long long>(longest_us / 1000));
    return s_scan_stop ? ScanOutcome::kStopped : ScanOutcome::kReading;
}

// The scan's read made the index, but for the recordings written meanwhile, and the handler told when it changed
// anything or no index stood. No check is due after it. False, and the index as it was, when something overtook the
// read.
bool AdoptScan(const ListEntriesContext &list, ScanProgress *progress)
{
    bool changed = false;
    {
        std::lock_guard<std::mutex> checking(s_check_mutex);  // a check running ends first: it brings the index in step
        const uint32_t mount_generation = storage_service::MountGeneration();
        std::lock_guard<std::mutex> lock(s_mutex);
        if (!s_scan_stands || mount_generation != list.mount_generation) {
            return false;
        }
        Index fresh;
        FreshFromReadLocked(list, &fresh);
        // An unseen card's index is due its copy even with nothing found: the card is then one seen.
        changed = !IndexStandsLocked(mount_generation) || s_unseen || !SameIndex(fresh, s_index);
        TakeIndexLocked(&fresh, list.card, list.mount_generation, list.mount);
        s_checks_met = s_checks_asked;  // one asked for since the scan began would have ended it
        s_reread.clear();
        s_snapshot = CountIndex();
        progress->found = static_cast<int>(s_index.size());
        if (changed) {
            MarkCacheDueLocked();
        }
    }
    KickCache();
    if (changed) {
        NotifyHandler();
    }
    return true;
}

// A scan from its start to how it ended, on its task.
ScanOutcome RunScan(ScanProgress *progress, ScanHandler handler, void *context)
{
    if (CardGone()) {
        return ScanOutcome::kNoCard;
    }
    while (!s_check_mutex.try_lock()) {  // a check running ends first, so the scan's names are read after its moves
        if (s_scan_stop) {
            return ScanOutcome::kStopped;
        }
        vTaskDelay(pdMS_TO_TICKS(kScanRestMs));
    }
    s_check_mutex.unlock();
    std::vector<RecordingEntry> entries;
    ListEntriesContext list;
    list.entries = &entries;
    list.mount_generation = storage_service::MountGeneration();
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_scan_stands = true;
    }
    ScanOutcome outcome = ReadForScan(&list, progress, handler, context);
    if (outcome == ScanOutcome::kReading) {
        // Every recording unreadable is the card's failure, never an empty archive.
        const bool none_read = entries.empty() && progress->unread > 0;
        if (none_read || CardGone() || !AdoptScan(list, progress)) {  // pulled as the last hold ended: not adopted
            outcome = ScanOutcome::kFailed;
        } else {
            outcome = progress->found > 0 || progress->unread > 0 ? ScanOutcome::kDone : ScanOutcome::kNone;
        }
    }
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_scan_stands = false;
        ReadEndedLocked();
    }
    return outcome == ScanOutcome::kFailed && CardGone() ? ScanOutcome::kPulled : outcome;
}

struct ScanTaskArgs {
    ScanHandler handler = nullptr;
    void *context = nullptr;
};
ScanTaskArgs s_scan_args;  // under s_mutex, set by StartScan for its task

void ScanTask(void *)
{
    ScanTaskArgs args;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        args = s_scan_args;
    }
    const int64_t start = esp_timer_get_time();
    ScanProgress progress;
    progress.outcome = RunScan(&progress, args.handler, args.context);
    ESP_LOGI(kTag, "Scan ended (%d): %d of %d read, %d found, %d unread, in %lld ms",
             static_cast<int>(progress.outcome), progress.read, progress.total, progress.found, progress.unread,
             static_cast<long long>((esp_timer_get_time() - start) / 1000));
    if (args.handler != nullptr) {
        args.handler(progress, args.context);
    }
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_scanning = false;
    }
    const unsigned left = static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr));
    ESP_LOGI(kTag, "%s: %u B of stack never used", kScanTaskName, left);
    vTaskDeleteWithCaps(nullptr);
}

}  // namespace

SaveResult SaveClip(const recording_service::RecordedClip &clip, const SaveOptions &options)
{
    SaveResult result = {};
    if (clip.empty()) {
        result.error_code = "empty_audio";
        result.error_message = "Recording clip was empty";
        return result;
    }

    SaveClipContext context = {};
    context.clip = &clip;
    context.options = options;
    context.result = &result;
    const esp_err_t err = storage_service::RunWithMountedFilesystem(SaveClipOnMountedFilesystem, &context);
    if (err != ESP_OK && result.error_code.empty()) {
        result.error_code = "storage_error";
        result.error_message = esp_err_to_name(err);
    }
    if (result.success) {
        FollowWrite(result.recording_id, [&] {
            // A scan on another task may have read the new clip from the card, and been kept, between the write and
            // this: it is replaced, never listed twice.
            std::erase_if(s_index, [&](const Indexed &indexed) { return indexed.base == result.recording_id.c_str(); });
            Indexed saved;
            saved.base.assign(result.recording_id.c_str());
            saved.metadata_stamp = context.metadata_stamp;
            saved.in_todos = IsTodoRecordingTag(options.tag);
            SetIndexedMetadata(&saved, context.written);
            s_index.push_back(std::move(saved));
            s_cache_now = true;
            return true;
        });
    } else {
        AskCheck(result.recording_id);  // a clip written without its metadata, or a card that failed
    }
    return result;
}

SaveResult SaveTranscript(const std::string &recording_id, const std::string &transcript)
{
    SaveResult result = {};
    if (recording_id.empty()) {
        result.error_code = "recording_id_missing";
        result.error_message = "Recording ID was missing";
        return result;
    }
    if (transcript.empty()) {
        result.error_code = "empty_transcript";
        result.error_message = "Transcript text was empty";
        return result;
    }

    SaveTranscriptContext context = {};
    context.recording_id = recording_id.c_str();
    context.transcript = transcript.c_str();
    context.result = &result;
    const esp_err_t err = storage_service::RunWithMountedFilesystem(SaveTranscriptOnMountedFilesystem, &context);
    if (err != ESP_OK && result.error_code.empty()) {
        result.error_code = "storage_error";
        result.error_message = esp_err_to_name(err);
    }
    if (result.transcript_saved && result.metadata_saved) {
        // has_transcript is now true: the event lets an open screen show the transcript in place of the audio.
        FollowWrite(recording_id, [&] {
            Indexed *indexed = FindIndexed(recording_id.c_str());
            if (indexed == nullptr) {
                return false;
            }
            SetIndexedMetadata(indexed, context.written);
            indexed->snippet.assign(SnippetOf(transcript).c_str());
            indexed->metadata_stamp = context.metadata_stamp;
            indexed->transcript_stamp = context.transcript_stamp;
            return true;
        });
    } else if (result.transcript_saved || (err != ESP_OK && err != ESP_ERR_NOT_FOUND)) {
        AskCheck(recording_id);  // the words without has_transcript, or a file left half-written: read again
    }
    return result;
}

std::vector<RecordingEntry> ListRecordings(esp_err_t *status)
{
    std::vector<RecordingEntry> entries;
    const bool mounted = storage_service::GetSnapshot().mounted;
    if (mounted) {
        (void)RunCheck(true);  // one that fails leaves the index it has, if any, which is served
    }
    const uint32_t mount_generation = storage_service::MountGeneration();
    std::lock_guard<std::mutex> lock(s_mutex);
    const bool stands = mounted && IndexStandsLocked(mount_generation);
    if (stands) {
        entries.reserve(s_index.size());
        for (const Indexed &indexed : s_index) {
            entries.push_back(EntryFromIndexed(indexed));
        }
    }
    if (status != nullptr) {
        *status = stands ? ESP_OK : ESP_FAIL;
    }
    return entries;
}

bool CheckCard()
{
    return RunCheck(false);
}

void InvalidateIndex()
{
    AskCheck();
}

bool TakeCheckAsked()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return std::exchange(s_ask_untold, false);
}

bool IndexStands()
{
    const uint32_t mount_generation = storage_service::MountGeneration();
    std::lock_guard<std::mutex> lock(s_mutex);
    return CheckedLocked(mount_generation);
}

bool UnseenCard(uint64_t *card)
{
    const uint32_t mount_generation = storage_service::MountGeneration();
    std::lock_guard<std::mutex> lock(s_mutex);
    if (!s_unseen || !IndexStandsLocked(mount_generation)) {
        return false;
    }
    *card = s_index_card;
    return true;
}

bool DeleteRecording(const std::string &recording_id)
{
    if (recording_id.empty()) {
        return false;
    }
    DeleteContext context = {};
    context.recording_id = recording_id.c_str();
    (void)storage_service::RunWithMountedFilesystem(DeleteRecordingOnMountedFilesystem, &context);
    if (context.deleted) {
        FollowWrite(recording_id, [&] {
            std::erase_if(s_index, [&](const Indexed &indexed) { return indexed.base == recording_id.c_str(); });
            return true;
        });
    } else {
        AskCheck(recording_id);  // a move to the trash refused or put back, or a card that failed
    }
    return context.deleted;
}

recording_service::RecordedClipPtr LoadClip(const std::string &recording_id)
{
    if (recording_id.empty()) {
        return nullptr;
    }
    recording_service::RecordedClipPtr clip;
    LoadClipContext context = {};
    context.recording_id = recording_id.c_str();
    context.out_clip = &clip;
    (void)storage_service::RunWithMountedFilesystem(LoadClipOnMountedFilesystem, &context);
    return clip;
}

bool ReadTranscript(const std::string &recording_id, std::string *words)
{
    if (recording_id.empty() || words == nullptr) {
        return false;
    }
    // No card, or Format SD running: answered at once, never waiting on the card's mutex or trying a mount.
    const storage_service::Snapshot card = storage_service::GetSnapshot();
    if (!card.mounted || card.mode == storage_service::Mode::kFormatting) {
        return false;
    }
    std::string base = recording_id;
    bool todos_first = false;
    {
        // An index of an earlier mount is still the best first guess at the folder.
        std::lock_guard<std::mutex> lock(s_mutex);
        for (const Indexed &indexed : s_index) {
            if (indexed.id.size() == recording_id.size() &&
                std::equal(indexed.id.begin(), indexed.id.end(), recording_id.begin())) {
                base.assign(indexed.base.begin(), indexed.base.end());
                todos_first = indexed.in_todos;
                break;
            }
        }
    }
    std::string read;
    ReadTranscriptContext context = {};
    context.base = base.c_str();
    context.todos_first = todos_first;
    context.words = &read;
    const int64_t started_us = esp_timer_get_time();
    const esp_err_t err = storage_service::RunWithMountedFilesystem(ReadTranscriptOnMountedFilesystem, &context);
    // The read's size and time, never its words: what showing a recording whole costs (APP_ARCHITECTURE §12).
    ESP_LOGI(kTag, "Transcript read: %s, %u bytes in %lld ms", err == ESP_OK ? "ok" : esp_err_to_name(err),
             static_cast<unsigned>(read.size()), static_cast<long long>((esp_timer_get_time() - started_us) / 1000));
    if (err != ESP_OK) {
        return false;
    }
    *words = std::move(read);
    return true;
}

const char *TagName(RecordingTag tag)
{
    switch (tag) {
        case RecordingTag::kTask:
            return "task";
        case RecordingTag::kIdea:
            return "idea";
        case RecordingTag::kNote:
        default:
            return "note";
    }
}

void SetEventHandler(EventHandler handler, void *context)
{
    std::lock_guard<std::mutex> lock(s_mutex);
    s_event_handler = handler;
    s_event_context = context;
}

Snapshot GetSnapshot()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_snapshot;
}

void ResetForFormat()
{
    // A format empties the card: its index and counts are known without reading it, and the handler fires so Home drops
    // what it showed.
    // The formatted card's copy in the flash would list what the format took. The format gave the card a new identity,
    // so that copy is under the one it had, which the index holds when it was read under the mount the format ended:
    // the format unmounts and mounts once. Cleared under the new one too, which is the same when the serial, made from
    // the date and time, came out the same, as with the clock never set. The other cards' copies stay.
    {
        std::lock_guard<std::mutex> checking(s_check_mutex);
        const uint32_t mount_generation = storage_service::MountGeneration();
        const uint64_t card = storage_service::CardIdentity();
        std::lock_guard<std::mutex> lock(s_mutex);
        if (s_index_mount_generation + 2 == mount_generation && s_index_card != 0) {
            s_cache_clear.push_back(s_index_card);
        }
        if (card != 0) {
            s_cache_clear.push_back(card);
        }
        Index none;
        TakeIndexLocked(&none, card, mount_generation, storage_service::MountPoint());
        s_cache_due = false;  // what was due listed what the format took
        s_checks_met = s_checks_asked;
        s_reread.clear();
        s_refused.clear();  // the archive's folder went with the rest
        s_snapshot = CountIndex();
    }
    KickCache();
    NotifyHandler();
}

void Init()
{
    // The counts arrive with the boot's check of the card (CheckCard). The old read them from an NVS cache here.
    Snapshot unread = {};
    unread.initialized = true;
    std::lock_guard<std::mutex> lock(s_mutex);
    s_snapshot = unread;
}

bool MarkRecordingCompleted(const std::string &recording_id, bool completed)
{
    if (recording_id.empty()) {
        return false;
    }
    MutateContext context = {};
    context.recording_id = recording_id.c_str();
    context.set_completed = true;
    context.completed = completed;
    return RunMutate(&context);
}

bool MarkRecordingFollowUp(const std::string &recording_id, bool follow_up, bool follow_up_completed)
{
    if (recording_id.empty()) {
        return false;
    }
    MutateContext context = {};
    context.recording_id = recording_id.c_str();
    context.set_follow_up = true;
    context.follow_up = follow_up;
    context.follow_up_completed = follow_up_completed;
    return RunMutate(&context);
}

bool UpdateRecordingTag(const std::string &recording_id, RecordingTag tag)
{
    if (recording_id.empty()) {
        return false;
    }
    MutateContext context = {};
    context.recording_id = recording_id.c_str();
    context.set_tag = true;
    context.tag = tag;
    return RunMutate(&context);  // a Note made a Task moves between the counts, which the index's count follows
}

bool FlushCache()
{
    return WriteCache();
}

int CountArchivable()
{
    const uint32_t mount_generation = storage_service::MountGeneration();
    std::lock_guard<std::mutex> lock(s_mutex);
    if (!IndexStandsLocked(mount_generation)) {
        return -1;
    }
    return static_cast<int>(OlderLocked().size());
}

// Archive's moves, kArchivePerHold a hold of the bus, the handler told before each hold after the first. True when they
// stopped short: a hold failed, or the card went or was remounted. Fewer moved than picked were refused, a file of that
// name already in the archive: the rest still move, and the end tells what moved as done, the refused ones left in the
// lists and never picked again this boot. Said as "Try again for the rest", the retry would find nothing to move (the
// person's "Report what moved", 2026-12-30; APP_ARCHITECTURE §12).
bool MoveOlder(ArchiveProgress *progress, ArchiveHandler handler, void *context)
{
    while (progress->moved < progress->total) {
        const uint32_t mount_generation = storage_service::MountGeneration();
        std::vector<Victim> victims;
        {
            std::lock_guard<std::mutex> lock(s_mutex);
            if (!IndexStandsLocked(mount_generation)) {
                return true;
            }
            victims =
                PickOlderLocked(std::min(kArchivePerHold, static_cast<size_t>(progress->total - progress->moved)));
        }
        if (victims.empty()) {
            return false;  // fewer than counted: a write between holds kept one, or one was refused
        }
        if (handler != nullptr && progress->moved > 0) {
            handler(*progress, context);  // only before a hold that will run, so the end is never a step behind
        }
        ArchiveContext hold = {.victims = &victims, .moved = {}};
        const esp_err_t err = storage_service::RunWithMountedFilesystem(ArchiveOnMountedFilesystem, &hold);
        int moved = 0;
        bool whole = true;
        {
            std::lock_guard<std::mutex> lock(s_mutex);
            whole = FollowMovesLocked(victims, hold.moved, &moved);
            s_snapshot = CountIndex();
        }
        progress->moved += moved;
        if (err != ESP_OK || !whole) {
            return true;
        }
    }
    return false;
}

ArchiveProgress ArchiveOlder(ArchiveHandler handler, void *context)
{
    ArchiveProgress progress;
    const auto end = [&](ArchiveOutcome outcome) {
        progress.outcome = outcome;
        if (handler != nullptr) {
            handler(progress, context);
        }
        return progress;
    };
    if (CardGone()) {
        return end(ArchiveOutcome::kNoCard);  // pulled after the press found it: told as gone, not as failed
    }
    // A check still due runs first: the index may name files the card no longer has.
    if (!RunCheck(true)) {
        return end(CardGone() ? ArchiveOutcome::kNoCard : ArchiveOutcome::kFailed);
    }
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        progress.total = static_cast<int>(OlderLocked().size());
    }
    if (progress.total == 0) {
        return end(ArchiveOutcome::kNothing);  // the handler is called outside s_mutex, as NotifyHandler's are
    }
    const int64_t start = esp_timer_get_time();
    const bool stopped = MoveOlder(&progress, handler, context);  // a move failed, or the card gone
    ESP_LOGI(kTag, "Archived %d of %d recordings in %lld ms", progress.moved, progress.total,
             static_cast<long long>((esp_timer_get_time() - start) / 1000));
    if (progress.moved > 0) {
        KickCache();  // the next boot's lists lack what moved
        NotifyHandler();
    }
    if (!stopped) {
        progress.total = progress.moved;  // all that was left to move moved, but any the archive refused
        return end(progress.moved > 0 ? ArchiveOutcome::kDone : ArchiveOutcome::kNothing);
    }
    if (CardGone()) {
        return end(ArchiveOutcome::kNoCard);
    }
    return end(progress.moved > 0 ? ArchiveOutcome::kStopped : ArchiveOutcome::kFailed);
}

bool StartArchive(ArchiveHandler handler, void *context)
{
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (s_archiving || s_scanning) {
            return false;
        }
        s_archiving = true;
        s_archive_args = {.handler = handler, .context = context};
    }
    // Its stack in PSRAM: it moves files on the SD card, never the flash (APP_ARCHITECTURE §11).
    if (xTaskCreateWithCaps(ArchiveTask, kArchiveTaskName, kCardTaskStack, nullptr, kCardTaskPriority, nullptr,
                            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        ESP_LOGW(kTag, "Failed to start %s", kArchiveTaskName);
        std::lock_guard<std::mutex> lock(s_mutex);
        s_archiving = false;
        return false;
    }
    return true;
}

bool StartScan(ScanHandler handler, void *context)
{
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (s_scanning || s_archiving) {
            return false;
        }
        s_scanning = true;
        s_scan_stop = false;
        s_scan_args = {.handler = handler, .context = context};
    }
    // Its stack in PSRAM: it reads the SD card, never the flash (APP_ARCHITECTURE §11).
    if (xTaskCreateWithCaps(ScanTask, kScanTaskName, kCardTaskStack, nullptr, kCardTaskPriority, nullptr,
                            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        ESP_LOGW(kTag, "Failed to start %s", kScanTaskName);
        std::lock_guard<std::mutex> lock(s_mutex);
        s_scanning = false;
        return false;
    }
    return true;
}

bool StopScan()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    if (!s_scanning) {
        return false;
    }
    ESP_LOGI(kTag, "Scan: stop asked");
    s_scan_stop = true;
    return true;
}

int RestoreArchived()
{
    RestoreContext restore;
    if (storage_service::RunWithMountedFilesystem(FindArchivedOnMountedFilesystem, &restore) != ESP_OK) {
        return -1;
    }
    for (size_t at = 0; at < restore.found.size(); at += kArchivePerHold) {
        const auto first = restore.found.begin() + static_cast<std::ptrdiff_t>(at);
        const std::vector<Archived> hold(first, first + static_cast<std::ptrdiff_t>(
                                                            std::min(kArchivePerHold, restore.found.size() - at)));
        restore.moving = &hold;
        (void)storage_service::RunWithMountedFilesystem(RestoreOnMountedFilesystem, &restore);
    }
    ESP_LOGI(kTag, "Restored %d of %u archived recordings", restore.moved, static_cast<unsigned>(restore.found.size()));
    if (restore.moved > 0 && !StartScan(nullptr, nullptr)) {  // a check lists no recording the index never had
        ESP_LOGW(kTag, "The restored recordings are not listed: scan the card's files");
    }
    return restore.moved;
}

}  // namespace recording_archive_service
