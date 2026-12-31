// The summary service: the earlier firmware's summary_service, ported with its names kept (FOLLOUP_UI_PORT §19, slice 5
// part 3). Two summaries, of the notes (Notes and Ideas) and of the to-dos, each Gemini's words about the transcripts
// of the last three days. RequestSummary starts one on a task of its own, and the outcome is told to the handler. Each
// summary is kept on the card in `summaries/` and read back at Init.
//
// Every call is safe from any task. The handler runs on the task that changed the state — the caller's for a start, a
// refusal, a refresh or a reset, the summary's own for the outcome — with no lock of the service held: hand any drawing
// to LVGL's task.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "esp_err.h"
#include "recording_archive_service.h"

namespace summary_service {

enum class SummaryKind : uint8_t {
    kNone = 0,
    kNotes,
    kTodos,
};

enum class RequestPhase : uint8_t {
    kIdle = 0,
    kStarted,
    kSucceeded,
    kFailed,
};

// Where a summary came from: how many recordings were in the window, how many had transcripts, and whether the input
// was cut or split to fit the model's budget.
struct CacheMetadata {
    int64_t generated_unix_seconds = 0;
    int source_item_count = 0;
    int transcript_item_count = 0;
    int missing_transcript_item_count = 0;
    bool truncated = false;
    bool chunked = false;
    int window_days = 0;
};

struct CacheEntrySnapshot {
    bool available = false;
    std::string text;
    CacheMetadata metadata = {};
};

struct RequestSnapshot {
    bool in_flight = false;
    SummaryKind kind = SummaryKind::kNone;
    RequestPhase phase = RequestPhase::kIdle;
    std::string status_message;
    std::string error_code;  // Google's status (`RESOURCE_EXHAUSTED` at its limit) or the service's own
    std::string error_message;
};

struct Snapshot {
    bool initialized = false;
    bool storage_available = false;  // the card's `summaries/` was there, or made, at the last read
    CacheEntrySnapshot notes = {};
    CacheEntrySnapshot todos = {};
    RequestSnapshot request = {};
    uint32_t request_generation = 0;  // up one at each start and each outcome
};

struct Event {
    Snapshot snapshot = {};
    uint32_t sequence = 0;  // up one at each event told, from 1: a handler landing events out of order drops the older
};

using EventHandler = void (*)(const Event &event, void *context);

// Reads the summaries kept on the card into the snapshot, on the caller's task. Once; later calls do nothing.
esp_err_t Init();
void SetEventHandler(EventHandler handler, void *context);
Snapshot GetSnapshot();

// Reads the summaries kept on the card again, on the caller's task: after a card put in was checked, one was taken out,
// or Scan files listed one not seen before. None are taken from a card the archive has not seen (UnseenCard).
bool RefreshCachedSummaries();
// Drops the summaries after a format wiped the card, so Summary shows none.
void ResetForFormat();
// Starts the kind's summary on a task of its own. False, with nothing changed, for no kind, before Init or while one
// runs; false, with the failure told, when the task cannot start.
bool RequestSummary(SummaryKind kind);

// How many recordings of `kind` would feed its summary now: those in the window with a transcript. `now` is the Unix
// time, or 0 or less while the clock is not set, when the window takes every recording, as the old's did.
int CountSources(const std::vector<recording_archive_service::RecordingEntry> &entries, SummaryKind kind,
                 int64_t now);

const char *SummaryKindName(SummaryKind kind);

}  // namespace summary_service
