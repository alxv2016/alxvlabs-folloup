// The archive of recordings on the MicroSD card: each recording a `<id>.wav`, its metadata `<id>.json` and, once
// transcribed, its `<id>.txt`, under `recordings/` (Notes and Ideas) or `todos/` (To-dos), a deleted one moved to
// `trash/<folder>/`; and the counts Home shows, from a scan of the metadata. Ported from the earlier firmware's
// recording_archive_service with its logic kept, so a card it wrote reads as it is (FOLLOUP_UI_PORT §19); its counts
// are no longer cached in NVS, and arrive with the first scan.
//
// Threads: every call but GetSnapshot, SetEventHandler and TagName runs its SD I/O on the caller's task, through
// storage_service::RunWithMountedFilesystem, with the shared bus held. Refresh and ListRecordings scan synchronously on
// the caller's task — the boot scan runs at kBoardUp on the main task; RefreshAsync runs one on a worker of its own.
// Every write (SaveClip, SaveTranscript, DeleteRecording, the Mark* calls, UpdateRecordingTag) rescans on the caller's
// task before it returns, as the old did, which FOLLOUP_UI_PORT §19 rule 3 measures before a screen's writes go live.
// The event handler runs on the task that changed the archive, and may be called with the LVGL lock held when that
// task is LVGL's.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "esp_err.h"
#include "recording_service.h"

namespace recording_archive_service {

// Written to the metadata as "note", "task" and "idea" (TagName). A Task is a To-do and lives in `todos/`; a Note and
// an Idea live in `recordings/`.
enum class RecordingTag : uint8_t {
    kNote = 0,
    kTask,
    kIdea,
};

// A recording's metadata, as its `<id>.json` holds it: one key a field, under the same names.
struct RecordingMetadata {
    int version = 1;
    std::string recording_id = {};
    int64_t created_unix_seconds = 0;
    std::string created_local_date = {};  // YYYY-MM-DD in local time; empty when the clock was not set
    bool time_valid = false;              // the clock read 2024 or later when it was saved
    uint32_t duration_ms = 0;
    bool has_transcript = false;
    RecordingTag tag = RecordingTag::kNote;
    bool completed = false;
    bool follow_up = false;
    bool follow_up_completed = false;
};

// A recording found on the card. `transcript_text` is read with it, and is empty when there is no transcript.
struct RecordingEntry {
    std::string recording_id = {};
    std::string recording_path = {};
    std::string transcript_path = {};
    std::string metadata_path = {};
    std::string transcript_text = {};
    int64_t modified_unix_seconds = 0;  // the metadata file's modification time
    RecordingMetadata metadata = {};
};

struct SaveOptions {
    RecordingTag tag = RecordingTag::kNote;
};

// What a save did, file by file. `error_code` is a short machine word ("clip_write_failed"); `status_message` and
// `error_message` are the old's log lines, not copy for the glass.
struct SaveResult {
    bool success = false;
    bool clip_saved = false;
    bool metadata_saved = false;
    bool transcript_saved = false;
    std::string recording_id = {};
    std::string status_message = {};
    std::string recording_path = {};
    std::string transcript_path = {};
    std::string metadata_path = {};
    std::string error_code = {};
    std::string error_message = {};
};

// The counts over the archive, from the last scan that read the whole card. `available` is false until one has; a scan
// that fails keeps the counts it had.
struct Snapshot {
    bool initialized = false;
    bool available = false;
    int recording_count = 0;
    int notes_recording_count = 0;  // Notes and Ideas
    int todo_recording_count = 0;
    int follow_up_recording_count = 0;
    int completed_todo_count = 0;
    int incomplete_todo_count = 0;
};

struct Event {
    Snapshot snapshot = {};
};

// Runs on the task whose scan changed the counts — the caller's, or RefreshAsync's worker. The archive takes no LVGL
// lock: a handler that draws takes lvgl_display::Lock() itself, which is recursive, so a write from LVGL's task with
// the lock held calls it with the lock held.
using EventHandler = void (*)(const Event &event, void *context);

// Marks the archive initialized with no counts yet; touches no card. Call once at boot, then RefreshAsync for the
// counts.
void Init();
void SetEventHandler(EventHandler handler, void *context);
Snapshot GetSnapshot();
// Scans the card on the caller's task and adopts the counts; the handler fires whether or not they changed. False when
// the scan failed, and the counts are kept.
bool Refresh();
// Scans on a worker task and returns at once; the handler fires only when the counts or their availability changed. A
// call while a scan is running does nothing.
void RefreshAsync();
// After Format SD: the archive is empty, counted without a scan, and the handler fires.
void ResetForFormat();

// Every recording on the card, Notes, Ideas and To-dos, unsorted, each with its metadata and transcript. A failed read
// returns an empty list and sets *status, so an empty archive and a failed read can be told apart.
std::vector<RecordingEntry> ListRecordings(esp_err_t *status = nullptr);
// Moves the recording's files to `trash/<folder>/`, then re-scans. True when it is gone from the archive, or already
// was.
bool DeleteRecording(const std::string &recording_id);
// Reads a recording's WAV back into a clip (to transcribe it again); nullptr when it cannot be read.
recording_service::RecordedClipPtr LoadClip(const std::string &recording_id);

// Each rewrites one recording's metadata, then re-scans. False when the recording's `.wav` is not found or the write
// failed.
bool MarkRecordingCompleted(const std::string &recording_id, bool completed);
bool MarkRecordingFollowUp(const std::string &recording_id, bool follow_up, bool follow_up_completed);
bool UpdateRecordingTag(const std::string &recording_id, RecordingTag tag);

// Writes the clip as a new recording, its folder made if the card has none, then re-scans.
SaveResult SaveClip(const recording_service::RecordedClip &clip, const SaveOptions &options = {});
// Writes a recording's transcript and sets `has_transcript` in its metadata, then re-scans.
SaveResult SaveTranscript(const std::string &recording_id, const std::string &transcript);

const char *TagName(RecordingTag tag);

}  // namespace recording_archive_service
