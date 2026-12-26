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
#include "freertos/task.h"
#include "storage_service.h"

namespace recording_archive_service {
namespace {

constexpr const char *kTag = "RecordingArchive";
constexpr int64_t kMinValidEpoch = 1704067200;  // 2024-01-01 UTC: an earlier clock was never set

// The scan's worker. Priority 2, under LVGL's task (4), the key and touch watcher (5) and the panel's scan task (3), so
// a scan that waits on the card never delays a refresh or a press; the bench console shares 2. Not pinned: the old
// pinned it to its "system" core by its own task table, for no reason tied to the card, and this firmware pins none of
// its tasks. 6144 bytes: the event handler runs on it, and the live model's lays out and draws Home
// (FOLLOUP_UI_PORT §19).
constexpr const char *kRefreshTaskName = "arc_refresh";
constexpr uint32_t kRefreshTaskStack = 6144;
constexpr UBaseType_t kRefreshTaskPriority = 2;

// The metadata on the card is the public RecordingMetadata, one shape for the scan, the listing and the writes.
using ArchiveMetadata = RecordingMetadata;

std::mutex s_mutex;
Snapshot s_snapshot = {};
EventHandler s_event_handler = nullptr;
void *s_event_context = nullptr;
std::atomic<bool> s_refresh_in_flight{false};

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

    const bool ok = size == 0 || std::fwrite(data, 1, size, file) == size;
    const int write_errno = errno;
    std::fclose(file);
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

    const int write_errno = errno;
    std::fclose(file);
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

struct SaveClipContext {
    const recording_service::RecordedClip *clip = nullptr;
    SaveOptions options = {};
    SaveResult *result = nullptr;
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
    return ESP_OK;
}

struct SaveTranscriptContext {
    const char *recording_id = nullptr;
    const char *transcript = nullptr;
    SaveResult *result = nullptr;
};

// Sets has_transcript in the recording's metadata; false when it could not be read, parsed or written.
bool MarkTranscriptInMetadata(const SaveResult &result)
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
    return WriteFileBytes(result.metadata_path, updated_json.data(), updated_json.size());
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

    result.metadata_saved = MarkTranscriptInMetadata(result);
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

// ESP_OK when the folder was counted whole, or is absent; an error when the card failed partway, so a passing failure
// is never taken for an emptied archive.
esp_err_t ScanDirectoryInto(const std::string &directory, Snapshot *snapshot)
{
    errno = 0;
    DIR *dir = opendir(directory.c_str());
    if (dir == nullptr) {
        if (errno == ENOENT) {
            return ESP_OK;  // the folder is made by the first save into it
        }
        ESP_LOGW(kTag, "opendir(%s) failed: errno=%d", directory.c_str(), errno);
        return ESP_FAIL;
    }

    esp_err_t status = ESP_OK;
    while (true) {
        errno = 0;
        struct dirent *entry = readdir(dir);
        if (entry == nullptr) {
            if (errno != 0) {
                ESP_LOGW(kTag, "readdir(%s) failed: errno=%d", directory.c_str(), errno);
                status = ESP_FAIL;
            }
            break;
        }

        const std::string name = entry->d_name;
        if (name.size() < 6 || name.compare(name.size() - 5, 5, ".json") != 0) {
            continue;
        }

        std::string json;
        if (!ReadTextFile(JoinPath(directory, name), &json)) {
            ESP_LOGW(kTag, "Read failed for %s during scan", name.c_str());
            status = ESP_FAIL;
            break;
        }
        ArchiveMetadata metadata = {};
        if (!ParseMetadata(json, &metadata)) {
            continue;  // corrupt metadata: not counted
        }

        snapshot->recording_count++;
        // Follow-ups lists a completed follow-up in its place, and Home's badge counts every row it lists
        // (FOLLOUP_UI_PORT §5): the old counted `follow_up` alone, and its complete cleared that flag.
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
    closedir(dir);
    return status;
}

struct ScanContext {
    Snapshot *snapshot = nullptr;
};

esp_err_t ScanArchiveOnMountedFilesystem(const char *mount_point, void *context)
{
    auto *scan = static_cast<ScanContext *>(context);
    if (mount_point == nullptr || scan == nullptr || scan->snapshot == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }
    *scan->snapshot = {};  // a retry after a remount starts the count again
    scan->snapshot->initialized = true;
    esp_err_t err = ScanDirectoryInto(JoinPath(mount_point, "recordings"), scan->snapshot);
    if (err == ESP_OK) {
        err = ScanDirectoryInto(JoinPath(mount_point, "todos"), scan->snapshot);
    }
    if (err == ESP_OK) {
        scan->snapshot->available = true;
    }
    return err;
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
    return mutate->applied ? ESP_OK : ESP_FAIL;
}

int64_t FileModifiedSeconds(const std::string &path)
{
    struct stat st = {};
    if (stat(path.c_str(), &st) != 0) {
        return 0;
    }
    return static_cast<int64_t>(st.st_mtime);
}

enum class EntryRead : uint8_t { kListed, kSkipped, kFailed };

// One `<id>.json` of a folder as a listing's entry, with its transcript when it has one. A file that is not metadata,
// or whose metadata is corrupt, is skipped; one that cannot be read is the card's error.
EntryRead ReadEntry(const std::string &directory, const std::string &name, RecordingEntry *entry)
{
    if (name.size() < 6 || name.compare(name.size() - 5, 5, ".json") != 0) {
        return EntryRead::kSkipped;
    }
    const std::string metadata_path = JoinPath(directory, name);
    std::string json;
    if (!ReadTextFile(metadata_path, &json)) {
        // readdir has just listed the file, so a failed read is the card's error: stop, and let the caller retry.
        ESP_LOGW(kTag, "Read failed for %s during listing", metadata_path.c_str());
        return EntryRead::kFailed;
    }
    ArchiveMetadata metadata = {};
    if (!ParseMetadata(json, &metadata)) {
        return EntryRead::kSkipped;  // corrupt metadata: not listed
    }
    const std::string base_path = JoinPath(directory, name.substr(0, name.size() - 5));
    entry->recording_id = !metadata.recording_id.empty() ? metadata.recording_id : name.substr(0, name.size() - 5);
    entry->recording_path = base_path + ".wav";
    entry->transcript_path = base_path + ".txt";
    entry->metadata_path = metadata_path;
    entry->modified_unix_seconds = FileModifiedSeconds(metadata_path);
    entry->metadata = metadata;
    if (metadata.has_transcript) {
        std::string transcript;
        if (ReadTextFile(entry->transcript_path, &transcript)) {
            entry->transcript_text = std::move(transcript);
        }
    }
    return EntryRead::kListed;
}

// ESP_OK when the folder was read whole, or is absent; an error when the card failed partway, so a caller can tell an
// empty archive from a failed read.
esp_err_t ListEntriesInDirectory(const std::string &directory, std::vector<RecordingEntry> *entries)
{
    errno = 0;
    DIR *dir = opendir(directory.c_str());
    if (dir == nullptr) {
        if (errno == ENOENT) {
            return ESP_OK;  // the folder is made by the first save into it
        }
        ESP_LOGW(kTag, "opendir(%s) failed: errno=%d", directory.c_str(), errno);
        return ESP_FAIL;
    }

    esp_err_t status = ESP_OK;
    while (true) {
        errno = 0;
        struct dirent *dir_entry = readdir(dir);
        if (dir_entry == nullptr) {
            // readdir returns nullptr at the end and on an error; errno tells them apart.
            if (errno != 0) {
                ESP_LOGW(kTag, "readdir(%s) failed: errno=%d", directory.c_str(), errno);
                status = ESP_FAIL;
            }
            break;
        }

        RecordingEntry entry = {};
        const EntryRead read = ReadEntry(directory, dir_entry->d_name, &entry);
        if (read == EntryRead::kFailed) {
            status = ESP_FAIL;
            break;
        }
        if (read == EntryRead::kListed) {
            entries->push_back(std::move(entry));
        }
    }
    closedir(dir);
    return status;
}

struct ListEntriesContext {
    std::vector<RecordingEntry> *entries = nullptr;
};

esp_err_t ListEntriesOnMountedFilesystem(const char *mount_point, void *context)
{
    auto *list = static_cast<ListEntriesContext *>(context);
    if (mount_point == nullptr || list == nullptr || list->entries == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }
    list->entries->clear();  // a retry after a remount lists again from empty
    esp_err_t err = ListEntriesInDirectory(JoinPath(mount_point, "recordings"), list->entries);
    if (err == ESP_OK) {
        err = ListEntriesInDirectory(JoinPath(mount_point, "todos"), list->entries);
    }
    return err;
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

// Moves each file of the recording that exists from base_path to trash_base. A file of the same id already in the
// trash is refused, never overwritten; a move that fails puts back the ones done.
bool MoveRecordingFiles(const std::string &base_path, const std::string &trash_base)
{
    std::array<bool, kRecordingSuffixes.size()> source_exists = {};
    for (size_t index = 0; index < kRecordingSuffixes.size(); ++index) {
        source_exists[index] = FileExists(base_path + kRecordingSuffixes[index]);
        if (source_exists[index] && FileExists(trash_base + kRecordingSuffixes[index])) {
            ESP_LOGW(kTag, "Trash target already exists: %s%s", trash_base.c_str(), kRecordingSuffixes[index]);
            return false;
        }
    }
    std::array<bool, kRecordingSuffixes.size()> moved = {};
    for (size_t index = 0; index < kRecordingSuffixes.size(); ++index) {
        if (!source_exists[index]) {
            continue;
        }
        const std::string src = base_path + kRecordingSuffixes[index];
        const std::string dst = trash_base + kRecordingSuffixes[index];
        errno = 0;
        if (std::rename(src.c_str(), dst.c_str()) != 0) {
            ESP_LOGW(kTag, "Move to trash failed: %s -> %s errno=%d (%s)", src.c_str(), dst.c_str(), errno,
                     std::strerror(errno));
            for (size_t rollback = 0; rollback < index; ++rollback) {
                if (moved[rollback]) {
                    (void)std::rename((trash_base + kRecordingSuffixes[rollback]).c_str(),
                                      (base_path + kRecordingSuffixes[rollback]).c_str());
                }
            }
            return false;
        }
        moved[index] = true;
    }
    return true;
}

// Never unlinks: the recording's files move to `trash/<folder>/` under the same id, out of the scan's and the listing's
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
    del->deleted = MoveRecordingFiles(base_path, JoinPath(trash_dir, del->recording_id));
    return del->deleted ? ESP_OK : ESP_FAIL;
}

bool SnapshotCountsEqual(const Snapshot &lhs, const Snapshot &rhs)
{
    return lhs.recording_count == rhs.recording_count && lhs.notes_recording_count == rhs.notes_recording_count &&
           lhs.todo_recording_count == rhs.todo_recording_count &&
           lhs.follow_up_recording_count == rhs.follow_up_recording_count &&
           lhs.completed_todo_count == rhs.completed_todo_count &&
           lhs.incomplete_todo_count == rhs.incomplete_todo_count;
}

// Scans the card and adopts the result; notifies when the counts or their availability changed, or always with
// force_notify (after a write the caller knows of). The old also compared against counts cached in NVS at boot; with no
// cache, the first scan after boot turns `available` true, and that is a change too, even on an empty card whose counts
// stay zero (FOLLOUP_UI_PORT §19).
bool ScanAndApply(bool force_notify)
{
    Snapshot scanned = {};
    scanned.initialized = true;
    ScanContext context = {.snapshot = &scanned};
    const esp_err_t err = storage_service::RunWithMountedFilesystem(ScanArchiveOnMountedFilesystem, &context);
    if (err != ESP_OK) {
        // A failed scan never replaces counts known good with a partial or empty one.
        ESP_LOGW(kTag, "Archive scan failed: %s; keeping existing counts", esp_err_to_name(err));
        return false;
    }

    bool changed = false;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        changed = !s_snapshot.initialized || s_snapshot.available != scanned.available ||
                  !SnapshotCountsEqual(s_snapshot, scanned);
        s_snapshot = scanned;
    }
    if (changed || force_notify) {
        NotifyHandler();
    }
    return true;
}

void RefreshWorkerTask(void *)
{
    (void)ScanAndApply(false);
    s_refresh_in_flight.store(false, std::memory_order_release);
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
        (void)Refresh();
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
    if (result.transcript_saved) {
        // has_transcript is now true: the event lets an open screen show the transcript in place of the audio.
        (void)Refresh();
    }
    return result;
}

std::vector<RecordingEntry> ListRecordings(esp_err_t *status)
{
    std::vector<RecordingEntry> entries;
    ListEntriesContext context = {.entries = &entries};
    const esp_err_t err = storage_service::RunWithMountedFilesystem(ListEntriesOnMountedFilesystem, &context);
    if (status != nullptr) {
        *status = err;
    }
    if (err != ESP_OK) {
        // A partial listing is never handed back as the whole archive.
        ESP_LOGW(kTag, "ListRecordings failed: %s", esp_err_to_name(err));
        entries.clear();
    }
    return entries;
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
        (void)Refresh();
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

bool Refresh()
{
    return ScanAndApply(true);  // after a write: always notify, so a screen redraws
}

void ResetForFormat()
{
    // A format empties the card: the counts are known without scanning it, and the handler fires so Home drops what it
    // showed.
    Snapshot empty = {};
    empty.initialized = true;
    empty.available = true;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_snapshot = empty;
    }
    NotifyHandler();
}

void RefreshAsync()
{
    bool expected = false;
    if (!s_refresh_in_flight.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
        return;  // a scan is already running
    }
    // Its stack in PSRAM: it scans the SD card, never the flash (APP_ARCHITECTURE §11).
    if (xTaskCreateWithCaps(RefreshWorkerTask, kRefreshTaskName, kRefreshTaskStack, nullptr, kRefreshTaskPriority,
                            nullptr, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        s_refresh_in_flight.store(false, std::memory_order_release);
        ESP_LOGW(kTag, "Failed to start archive refresh worker");
    }
}

void Init()
{
    // The old read its counts from an NVS cache here, so Home drew them before any card I/O. This firmware stores
    // nothing in NVS until the person decides it (FOLLOUP_UI_PORT §19): the archive starts unscanned, and the counts
    // arrive with RefreshAsync's scan.
    Snapshot unscanned = {};
    unscanned.initialized = true;
    std::lock_guard<std::mutex> lock(s_mutex);
    s_snapshot = unscanned;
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
    (void)storage_service::RunWithMountedFilesystem(MutateMetadataOnMountedFilesystem, &context);
    if (context.applied) {
        (void)Refresh();
    }
    return context.applied;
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
    (void)storage_service::RunWithMountedFilesystem(MutateMetadataOnMountedFilesystem, &context);
    if (context.applied) {
        (void)Refresh();
    }
    return context.applied;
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
    (void)storage_service::RunWithMountedFilesystem(MutateMetadataOnMountedFilesystem, &context);
    if (context.applied) {
        (void)Refresh();  // a Note made a Task moves between the counts
    }
    return context.applied;
}

}  // namespace recording_archive_service
