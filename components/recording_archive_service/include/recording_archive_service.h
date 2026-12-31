// The archive of recordings on the MicroSD card: each recording a `<id>.wav`, its metadata `<id>.json` and, once
// transcribed, its `<id>.txt`, under `recordings/` (Notes and Ideas) or `todos/` (To-dos), a deleted one moved to
// `trash/<folder>/`; and the counts Home shows, from a scan of the card. Ported from the earlier firmware's
// recording_archive_service with its logic kept, so a card it wrote reads as it is (FOLLOUP_UI_PORT §19); its counts
// are no longer cached in NVS, and arrive with the index's copy in the flash (LoadCache) or the first scan.
//
// Archive: the person moves the older recordings to `archive/<YYYY-MM>/`, or `archive/undated/`, which nothing on the
// Sticky reads, from Settings (StartArchive); the Sticky never archives by itself (APP_ARCHITECTURE §12). It keeps the
// newest kKeptRecordings in the lists' order (Newer), and every older open follow-up and open To-do, so the boot's read
// of the card, which grows with every recording kept, shrinks again.
//
// Threads: every call but GetSnapshot, SetEventHandler and TagName runs its SD I/O on the caller's task, through
// storage_service::RunWithMountedFilesystem, with the shared bus held. Refresh scans synchronously on the caller's task
// — the boot scan runs at kBoardUp on the main task when the flash holds no copy; RefreshAsync runs one on a worker of
// its own, as the read behind a copy does. Archive (StartArchive) moves files on a task of its own, `arc_move`, and
// follows the index there after each hold. Settings starts it only with input held, so no write from LVGL's task lands
// meanwhile. The bench's `index archive` holds none: a walk that sends it presses and records nothing until it ends.
// Scan files (StartScan) reads the card on a task of its own too, `arc_scan`; a write that lands meanwhile is kept.
//
// The index: the archive keeps, in PSRAM, the recordings as the last whole listing read them, each with its metadata,
// its transcript's snippet (SnippetOf) and its two small files' sizes and dates, never the whole words; and every write
// (SaveClip, SaveTranscript, DeleteRecording, the Mark* calls, UpdateRecordingTag) brings it in step with what it wrote
// and takes the counts from it, with no rescan; the old rescanned the card after each write (APP_ARCHITECTURE §12,
// FOLLOUP_UI_PORT §19 rule 3). ListRecordings gives the index while it stands and the card is mounted, reading no card;
// it reads the card when there is none — before the first listing or scan, after a format, a remount of the card
// (storage_service::MountGeneration), InvalidateIndex, or a write that failed or that the index could not follow.
// Such a write's scan runs on RefreshAsync's worker, never on the writer's task: the one exception to the caller's-task
// rule above. The worker tells the handler of the write, unless its scan fails; a scan already running scans once more
// after it, so the counts hold a write that landed after its read of the card. A scan (Refresh, RefreshAsync) is a
// whole listing, which becomes the index, so the boot reads each recording once. Writes come from one task at a time
// (LVGL's, in FolloUp): a write follows the index after it lets the card go, so writes from two tasks could land in
// the index out of order. The event handler runs on the task that changed the archive, and may be called with the
// LVGL lock held when that task is LVGL's.

#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>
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

// The newest recordings Archive keeps in `recordings/` and `todos/`, beside every older open follow-up and open To-do:
// the person's rule of 2026-12-30 (APP_ARCHITECTURE §12).
constexpr size_t kKeptRecordings = 100;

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

// The lists' order, newest first, which Archive keeps the head of. A recording with its instant goes by it. One
// saved with no clock comes after, by its id, `rec_<seconds>_<microseconds>` since boot read as numbers, so within one
// boot it is the save order; an id of another form comes after those, by its text. Never by the file's modification
// time, which the old used: Mark complete rewrites the file, and the row would jump (FOLLOUP_UI_PORT §19, the lists).
// The id breaks every tie, so each listing gives one order.
inline bool Newer(const RecordingMetadata &a, const char *a_id, const RecordingMetadata &b, const char *b_id)
{
    const bool ta = a.time_valid && a.created_unix_seconds > 0, tb = b.time_valid && b.created_unix_seconds > 0;
    if (ta != tb) {
        return ta;
    }
    if (ta && a.created_unix_seconds != b.created_unix_seconds) {
        return a.created_unix_seconds > b.created_unix_seconds;
    }
    long long a_seconds = 0, b_seconds = 0;
    unsigned a_micros = 0, b_micros = 0;
    const bool pa = std::sscanf(a_id, "rec_%lld_%u", &a_seconds, &a_micros) == 2;
    const bool pb = std::sscanf(b_id, "rec_%lld_%u", &b_seconds, &b_micros) == 2;
    if (pa != pb) {
        return pa;
    }
    if (pa && (a_seconds != b_seconds || a_micros != b_micros)) {
        return a_seconds != b_seconds ? a_seconds > b_seconds : a_micros > b_micros;
    }
    return std::strcmp(a_id, b_id) > 0;
}

// Archive may move it, past the newest kKeptRecordings: never an open follow-up, nor a To-do not yet done. A follow-up
// marked done may go, as a done To-do may: Mark complete keeps `follow_up` set and sets `follow_up_completed`, so the
// done one is told by the second (FOLLOUP_UI_PORT §5).
inline bool Archivable(const RecordingMetadata &metadata)
{
    return !(metadata.follow_up && !metadata.follow_up_completed) &&
           !(metadata.tag == RecordingTag::kTask && !metadata.completed);
}

// The characters of a transcript the index keeps. A list's row shows at most 27 (a 432 px row at 15.6 px a character),
// so a row drawn from a snippet is the row the whole words would draw (APP_ARCHITECTURE §12).
constexpr size_t kSnippetCharacters = 64;

// The transcript's start as the index keeps it: trimmed, its first kSnippetCharacters, and "…" when that cut it. Never
// cut inside a UTF-8 character. A snippet's snippet is itself.
inline std::string SnippetOf(const std::string &transcript)
{
    constexpr const char *kBlank = " \t\r\n";
    constexpr size_t kMostBytes = kSnippetCharacters * 4;  // four bytes the longest character: a bound on bad UTF-8
    const size_t begin = transcript.find_first_not_of(kBlank);
    if (begin == std::string::npos) {
        return {};
    }
    const size_t end = transcript.find_last_not_of(kBlank) + 1;
    size_t cut = begin;
    for (size_t characters = 0; cut < end && cut - begin < kMostBytes; ++cut) {
        const bool starts = (static_cast<unsigned char>(transcript[cut]) & 0xC0) != 0x80;
        if (starts && characters++ == kSnippetCharacters) {
            break;
        }
    }
    if (cut >= end) {
        return transcript.substr(begin, end - begin);
    }
    std::string snippet = transcript.substr(begin, cut - begin);
    snippet.erase(snippet.find_last_not_of(kBlank) + 1);
    return snippet + "…";
}

// A recording found on the card. `snippet` is SnippetOf its transcript, empty when there is none: enough for a row. The
// whole words are ReadTranscript's.
struct RecordingEntry {
    std::string recording_id = {};
    std::string recording_path = {};
    std::string transcript_path = {};
    std::string metadata_path = {};
    std::string snippet = {};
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

// The counts over the archive, from the index: the flash's copy or the last scan that read the whole card, kept in step
// by every write. `available` is false until one has; a scan that fails keeps the counts it had.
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

// Runs on the task whose write, scan or move changed the counts — the caller's (LoadCache's too), RefreshAsync's
// worker, Archive's `arc_move` or Scan files' `arc_scan`. The archive takes no LVGL lock: a handler that draws takes
// lvgl_display::Lock() itself, which is recursive, so a write from LVGL's task with the lock held calls it with the
// lock held.
using EventHandler = void (*)(const Event &event, void *context);

// Marks the archive initialized with no counts yet; touches no card. Call once at boot, then RefreshAsync for the
// counts.
void Init();
void SetEventHandler(EventHandler handler, void *context);
Snapshot GetSnapshot();
// Scans the card on the caller's task: lists it whole, keeps the listing as the index, and adopts the counts; the
// handler fires once, whether or not they changed. False when the listing failed, and the counts are kept. `in_holds`
// lists it a few recordings a hold of the bus, so the panel refreshes between holds: for a caller while the glass
// draws, as the status task after a card put in or a failed format. Without, one hold: the boot's scan with no flash
// copy, before the panel draws, where it is quicker (APP_ARCHITECTURE §12).
bool Refresh(bool in_holds = false);
// Scans, as Refresh does, on a worker task and returns at once; the handler fires only when the counts or their
// availability changed. A call while a scan is running has the worker scan once more after it.
void RefreshAsync();
// After Format SD: the archive is empty, counted without a scan, that card's copy in the flash cleared and the other
// cards' kept, and the handler fires.
void ResetForFormat();

// The index's copies in the flash, one for each of the eight cards used last (APP_ARCHITECTURE §12): every change to
// the index writes its card's, on a task of its own once no change has come for 3 s; a write the flash refused stays
// due for the next change or FlushCache. At boot, LoadCache makes the copy kept for the card now mounted the index,
// with its counts, and tells the handler, reading no card: the lists and Home stand from it. Then RefreshAsync reads
// the card against it, a few recordings a hold of the bus, and makes what it read the index, keeping the recordings
// written meanwhile as they were written; the handler hears it once that read ends. False, and nothing changed, with
// no copy for this card, no card, or a copy that does not check: the caller then reads the card (Refresh).
bool LoadCache();
// The index stands and the card has been read since the boot: false while the index is the flash's copy alone.
bool CardRead();
// A read of the card is running on the refresh worker or asked of it, or a read in holds runs on another task (a
// listing with the index set aside, Refresh(true), Scan files): RefreshAsync now would only read it again.
bool Reading();
// Writes the copy now if a change is due, waiting for no quiet time; true when nothing is due or it was written. The
// power-off calls it, so a change made just before is not lost. On the board, call it only from a task whose stack is
// in internal RAM: a flash write turns off the cache PSRAM sits behind.
bool FlushCache();

// Every recording on the card, Notes, Ideas and To-dos, unsorted, each with its metadata and its snippet: the index
// while it stands, else a read of the card, which becomes the index unless a write landed while it read or a
// transcript on the card could not be read with no words in the index set aside to stand for it. A failed read
// returns an empty list and sets *status, so an empty archive and a failed read can be told apart.
std::vector<RecordingEntry> ListRecordings(esp_err_t *status = nullptr);
// The card may not be the one the index was read from, with no mount to say so — the chip woke from light sleep, when
// a card can be swapped with card detect reading in before and after: the next listing reads the card, and the next
// write scans it. Touches no card.
void InvalidateIndex();
// The index stands for the card now mounted, so a write the card takes follows it and tells the handler before the
// write returns. False whenever the next listing would read the card (the cases above). Touches no card.
bool IndexStands();
// Moves the recording's files to `trash/<folder>/`, then follows the index (above). True when it is gone from the
// archive, or already was.
bool DeleteRecording(const std::string &recording_id);
// Reads a recording's WAV back into a clip (to transcribe it again); nullptr when it cannot be read.
recording_service::RecordedClipPtr LoadClip(const std::string &recording_id);

// The longest transcript ReadTranscript reads: twice the 32 KB Gemini may answer with (FOLLOUP_UI_PORT §19, Transcribe).
constexpr size_t kMaxTranscriptBytes = 64 * 1024;
// A recording's transcript as its `.txt` on the card holds it, untrimmed: the words a screen or a summary shows whole,
// read from the card on the caller's task in one hold of the bus, never from the index. The folder the index has it in
// is tried first, then the other. False, *words untouched: at once, touching no bus, with no card mounted or Format SD
// running; when neither folder holds the file; when it is empty or over kMaxTranscriptBytes; or when the card fails
// reading it, never retried after a remount, which would set the index aside (APP_ARCHITECTURE §12).
bool ReadTranscript(const std::string &recording_id, std::string *words);

// Each rewrites one recording's metadata, then follows the index. False when the recording's `.wav` is not found or the
// write failed.
bool MarkRecordingCompleted(const std::string &recording_id, bool completed);
bool MarkRecordingFollowUp(const std::string &recording_id, bool follow_up, bool follow_up_completed);
bool UpdateRecordingTag(const std::string &recording_id, RecordingTag tag);

// Writes the clip as a new recording, its folder made if the card has none, then follows the index.
SaveResult SaveClip(const recording_service::RecordedClip &clip, const SaveOptions &options = {});
// Writes a recording's transcript and sets `has_transcript` in its metadata, then follows the index; with the words
// saved and the metadata not, it scans the card.
SaveResult SaveTranscript(const std::string &recording_id, const std::string &transcript);

// How many recordings Archive would move now: those past the newest kKeptRecordings that Archivable lets go, less any
// the archive refused this boot. -1 when the index does not stand — no card, or the card not yet read — or is the
// flash's copy not yet read against the card (CardRead), so the caller can tell "nothing to move" from "not known".
// Touches no card.
int CountArchivable();

// How an Archive ended, or that it is still moving.
enum class ArchiveOutcome : uint8_t {
    kMoving,   // a progress report: `moved` of `total` so far
    kDone,     // every recording picked moved, but any the archive refused (a file of its name there), which stay
    kNothing,  // none to move, or every one picked refused
    kUnread,   // the index does not stand, or is the flash's copy: the card not yet read
    kNoCard,   // the card went away, before the first move or part way
    kStopped,  // some moved, then one failed
    kFailed,   // none moved: the first failed
};

struct ArchiveProgress {
    ArchiveOutcome outcome = ArchiveOutcome::kMoving;
    int moved = 0;
    int total = 0;  // CountArchivable() as the Archive began
};

// Runs on Archive's own task: with kMoving before each hold after the first, then once with how it ended. The archive
// takes no LVGL lock, as for EventHandler.
using ArchiveHandler = void (*)(const ArchiveProgress &progress, void *context);

// Moves the recordings CountArchivable counts to `archive/<YYYY-MM>/`, oldest first, five a hold of the bus so the
// panel refreshes between holds, on a task of its own, then follows the index and tells the event handler once. Each
// hold's moves are written first to `archive/moving`, so a power cut part way leaves no recording split: the next
// listing of the card finishes them. False, and the handler never called, when an Archive or a scan is already running
// or its task could not start.
bool StartArchive(ArchiveHandler handler, void *context);
// Archive's work on the caller's task, StartArchive's task body: the host tests call it.
ArchiveProgress ArchiveOlder(ArchiveHandler handler, void *context);

// How a Scan files ended, or that it is still reading.
enum class ScanOutcome : uint8_t {
    kReading,  // a progress report: `read` of `total` so far
    kDone,     // the lists match the card: `found` recordings, and `unread` more it could not read
    kNone,     // the card was read and holds no recording: the lists are empty
    kStopped,  // StopScan
    kNoCard,   // no card in as it began
    kPulled,   // the card went away part way
    kFailed,   // the card failed, was remounted, or read not one of its recordings; or another read or a write the
               // index could not follow overtook the scan
};

struct ScanProgress {
    ScanOutcome outcome = ScanOutcome::kReading;
    int read = 0;    // the recordings gone through, of `total`, those it could not read among them
    int total = 0;   // the recordings the folders name, known before the first report
    int found = 0;   // the lists' recordings, once kDone
    int unread = 0;  // skipped: a `.json` on the card that would not read, or holds no metadata
};

// Runs on the scan's own task: with kReading before each hold of the recordings, then once with how it ended. The
// archive takes no LVGL lock, as for EventHandler. The bus is not held while it runs, so a handler may hold the next
// read back, as Settings' does for the panel.
using ScanHandler = void (*)(const ScanProgress &progress, void *context);

// Scan files: reads every recording of `recordings/` and `todos/` again, on a task of its own, in holds of the bus of
// about 1 s so the panel refreshes between them, and makes what it read the index, with the event handler told once if
// that changed it or the card had not been read (APP_ARCHITECTURE §12). It waits first for any other read of the card
// to end. It leaves the index alone until the whole card is read, and at any end but kDone and kNone; a card that
// failed may have been remounted, which sets the index aside. A recording written meanwhile is kept as it was written.
// One whose transcript does not read is found, with the words the index held for it, or none. It never reads `archive/`
// and never writes the card: a move a power cut left half done is finished by the next listing. False, and the handler
// never called, when a scan or an Archive is running or its task could not start.
bool StartScan(ScanHandler handler, void *context);
// Asks the scan running to stop, which it does once the recording it reads is read; false with none running.
bool StopScan();

// The bench's way back, never the product's: moves every recording under `archive/*/` back to `recordings/` or
// `todos/` by its tag, refusing one whose name is already there, then scans the card. Returns how many moved, or -1
// when the card could not be read.
int RestoreArchived();

const char *TagName(RecordingTag tag);

}  // namespace recording_archive_service
