// Host test of the summary service (components/summary_service/summary_service.cpp), slice 5 part 3 of the port, on the
// computer with no board and no network: the card is a mkdtemp folder, the archive's listing and Gemini are stand-ins
// the test scripts, and the worker task is held until the test runs it. Gemini's token count is 50 for each `j` in a
// prompt — the old's words have none — so a case reaches the budgets by the j's it writes. It checks the old's guard
// (no kind, before Init, while one runs, a task that cannot start); the summaries read from `summaries/` at Init and
// again after a card change, dropped at a format; the window of three days, the kinds (an idea is a note), the
// transcribed sources oldest first and the audio-only counted; the old's prompts word for word; the outcome with its
// metadata, saved to the card as the old's files; each failure with its code, the summary before it kept; the oldest
// entries dropped to fit, the chunked path's parts, chunks and rollup, and a rollup that never fits; CountSources; the
// chosen language asked for, and a Chinese transcript cut between characters; the handler told with no lock held; and that no line logged holds a transcript's or a summary's words
// (FOLLOUP_UI_PORT §19).
// host-sources: components/summary_service/summary_service.cpp managed_components/espressif__cjson/cJSON/cJSON.c
// Build and run: bash tests/host/run.sh summary_service

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <unistd.h>
#include <vector>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "gemini_service.h"
#include "language/language.h"
#include "recording_archive_service.h"
#include "storage_service.h"
#include "summary_service.h"

namespace ss = summary_service;
namespace archive = recording_archive_service;
namespace fs = std::filesystem;

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what.c_str());
        std::fflush(stdout);
    }
}

constexpr int64_t kDay = 24 * 60 * 60;

// The card, the listing and Gemini, as a case sets them.
std::string s_mount;
bool s_card_fails = false;
bool s_card_unseen = false;  // UnseenCard's: the card was never listed
std::vector<archive::RecordingEntry> s_listing;
esp_err_t s_list_status = ESP_OK;
int s_list_calls = 0;
// A recording's words as the card holds them, when they differ from the listing's (the index's); "" fails the read.
std::map<std::string, std::string> s_card_words;
bool s_words_fail = false;            // every ReadTranscript fails
std::vector<std::string> s_words_reads;  // each ReadTranscript's id, in order
bool s_gemini_ready = true;
bool s_has_key = true;
std::vector<std::string> s_generated;  // every prompt GenerateText was asked
std::vector<std::string> s_counted;    // every prompt CountTokens was asked
bool s_count_fails = false;
// GenerateText's answer to a prompt: a chunk's, a rollup's or the final's, by what the prompt asks.
std::string s_answer = "  Your week, in short.\n";
std::string s_chunk_answer = "A part's summary.";
std::string s_merge_answer = "A merged summary.";
std::string s_error_code;  // GenerateText fails with it when set

// The worker, held until the test runs it.
struct Held {
    void (*task)(void *);
    void *arg;
};
std::vector<Held> s_held;
std::vector<std::string> s_task_names;
bool s_task_refused = false;

std::vector<ss::Snapshot> s_events;
std::vector<bool> s_in_flight_read;
std::vector<std::string> s_log;

}  // namespace

namespace gemini_service {
Snapshot GetSnapshot()
{
    Snapshot snapshot;
    snapshot.settings.configured = true;
    snapshot.runtime.ready = s_gemini_ready;
    snapshot.runtime.network_connected = s_gemini_ready;
    return snapshot;
}
bool HasApiKey() { return s_has_key; }
TextResult GenerateText(const std::string &prompt)
{
    s_generated.push_back(prompt);
    TextResult result;
    if (!s_error_code.empty()) {
        result.http_status = 429;
        result.error_code = s_error_code;
        result.error_message = "Quota exceeded.";
        return result;
    }
    result.success = true;
    result.http_status = 200;
    if (prompt.find("Now write only the compact intermediate summary for this chunk.") != std::string::npos) {
        result.text = s_chunk_answer;
    } else if (prompt.find("Now write only one compact merged intermediate summary.") != std::string::npos) {
        result.text = s_merge_answer;
    } else {
        result.text = s_answer;
    }
    return result;
}
TokenCountResult CountTokens(const std::string &prompt)
{
    s_counted.push_back(prompt);
    TokenCountResult result;
    if (s_count_fails) {
        result.error_code = "UNAVAILABLE";
        return result;
    }
    result.success = true;
    result.total_tokens = static_cast<int>(std::count(prompt.begin(), prompt.end(), 'j')) * 50;
    return result;
}
}  // namespace gemini_service

namespace recording_archive_service {
bool UnseenCard(uint64_t *) { return s_card_unseen; }
std::vector<RecordingEntry> ListRecordings(esp_err_t *status)
{
    ++s_list_calls;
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
}  // namespace recording_archive_service

namespace storage_service {
esp_err_t RunWithMountedFilesystem(MountedFilesystemHandler handler, void *context)
{
    return s_card_fails ? ESP_FAIL : handler(s_mount.c_str(), context);
}
}  // namespace storage_service

namespace {

BaseType_t HoldTask(void (*task)(void *), const char *name, void *arg)
{
    s_task_names.push_back(name);
    if (s_task_refused) {
        return pdFAIL;
    }
    s_held.push_back({task, arg});
    return pdPASS;
}

void RunHeld()
{
    if (!s_held.empty()) {
        const Held held = s_held.front();
        s_held.erase(s_held.begin());
        held.task(held.arg);
    }
}

void OnEvent(const ss::Event &event, void *)
{
    s_events.push_back(event.snapshot);
    s_in_flight_read.push_back(ss::GetSnapshot().request.in_flight);  // would deadlock were the lock held
}

void Logged(const char *tag, const char *line)
{
    s_log.push_back(std::string(tag) + ": " + line);
}

std::string ReadAll(const fs::path &path)
{
    std::ifstream in(path, std::ios::binary);
    std::stringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

void WriteAll(const fs::path &path, const std::string &text)
{
    std::ofstream(path, std::ios::binary) << text;
}

int64_t Now()
{
    return static_cast<int64_t>(std::time(nullptr));
}

archive::RecordingEntry Entry(const char *id, archive::RecordingTag tag, int64_t at, const char *words,
                              const char *date = "")
{
    archive::RecordingEntry entry;
    entry.recording_id = id;
    entry.metadata.recording_id = id;
    entry.metadata.tag = tag;
    entry.metadata.created_unix_seconds = at;
    entry.metadata.created_local_date = date;
    entry.snippet = words;
    return entry;
}

// A note and an idea in the window, a note too old, a note with no transcript, and a to-do done.
void WeekListing()
{
    s_listing = {Entry("rec_idea", archive::RecordingTag::kIdea, Now() - kDay, "Paint the fence.", "2026-12-22"),
                 Entry("rec_old", archive::RecordingTag::kNote, Now() - 5 * kDay, "Old words.", "2026-12-18"),
                 Entry("rec_note", archive::RecordingTag::kNote, Now() - 2 * kDay, " Call the bank. ", "2026-12-21"),
                 Entry("rec_audio", archive::RecordingTag::kNote, Now() - kDay, "", "2026-12-22"),
                 Entry("rec_todo", archive::RecordingTag::kTask, Now() - kDay, "Send the budget.", "2026-12-22")};
    s_listing.back().metadata.completed = true;
}

void Reset()
{
    s_events.clear();
    s_in_flight_read.clear();
    s_task_names.clear();
    s_generated.clear();
    s_counted.clear();
    s_list_calls = 0;
    s_gemini_ready = true;
    s_has_key = true;
    s_card_fails = false;
    s_count_fails = false;
    s_task_refused = false;
    s_list_status = ESP_OK;
    s_error_code.clear();
    s_answer = "  Your week, in short.\n";
    s_chunk_answer = "A part's summary.";
    s_merge_answer = "A merged summary.";
    WeekListing();
}

// Asks for `kind` and runs its worker: the outcome's snapshot.
ss::Snapshot Summarize(ss::SummaryKind kind)
{
    Check(ss::RequestSummary(kind), std::string("the request starts: ") + ss::SummaryKindName(kind));
    RunHeld();
    return ss::GetSnapshot();
}

void TestBeforeInit()
{
    Check(!ss::RequestSummary(ss::SummaryKind::kNotes) && s_task_names.empty(), "before Init no request starts");
}

// The card's summaries at Init: the notes' with its metadata, no to-dos'.
void TestInit()
{
    fs::create_directories(fs::path(s_mount) / "summaries");
    WriteAll(fs::path(s_mount) / "summaries" / "notes_latest.txt", "Kept on the card.");
    WriteAll(fs::path(s_mount) / "summaries" / "notes_latest.json",
             R"({"kind":"notes","generated_unix_seconds":1766000000,"source_item_count":4,"transcript_item_count":3,)"
             R"("missing_transcript_item_count":1,"truncated":false,"chunked":true,"window_days":3})");
    Check(ss::Init() == ESP_OK, "Init");
    const ss::Snapshot snap = ss::GetSnapshot();
    Check(snap.initialized && snap.storage_available, "the service starts, and the card's summaries folder is there");
    Check(snap.notes.available && snap.notes.text == "Kept on the card." && !snap.todos.available,
          "the notes' summary is read from the card, and there is no to-dos' one");
    Check(snap.notes.metadata.generated_unix_seconds == 1766000000 && snap.notes.metadata.source_item_count == 4 &&
              snap.notes.metadata.transcript_item_count == 3 && snap.notes.metadata.missing_transcript_item_count == 1 &&
              snap.notes.metadata.chunked && snap.notes.metadata.window_days == 3,
          "its metadata is read with it");
    Check(s_events.size() == 1 && !s_events[0].request.in_flight, "the read is told once");
    Check(ss::Init() == ESP_OK && s_events.size() == 1, "a second Init reads nothing again");
}

void TestRefusals()
{
    Reset();
    Check(!ss::RequestSummary(ss::SummaryKind::kNone) && s_events.empty(), "no kind starts nothing");
    s_task_refused = true;
    const uint32_t generation = ss::GetSnapshot().request_generation;
    Check(!ss::RequestSummary(ss::SummaryKind::kNotes), "a task that cannot start: false");
    const ss::Snapshot snap = ss::GetSnapshot();
    Check(!snap.request.in_flight && snap.request.phase == ss::RequestPhase::kFailed &&
              snap.request.error_code == "task_start_failed" &&
              snap.request.status_message == "Unable to queue summary request" &&
              snap.request_generation == generation + 2,
          "and it ends as the old's queue failure, its start and end each a generation");
    Check(s_events.size() == 2 && s_events.back().request.phase == ss::RequestPhase::kFailed, "both are told");
}

// The notes' summary in one request: the window's note and idea, oldest first, the old's words, saved to the card.
void TestNotes()
{
    Reset();
    const uint32_t generation = ss::GetSnapshot().request_generation;
    Check(ss::RequestSummary(ss::SummaryKind::kNotes), "Summarize the notes");
    Check(s_task_names.size() == 1 && s_task_names[0] == "summary", "it runs on a task named `summary`");
    const ss::Snapshot started = ss::GetSnapshot();
    Check(started.request.in_flight && started.request.phase == ss::RequestPhase::kStarted &&
              started.request.kind == ss::SummaryKind::kNotes && started.request.status_message == "Summarizing Notes" &&
              started.request_generation == generation + 1,
          "the start: in flight, the old's status, the generation up one");
    Check(s_events.size() == 1 && s_in_flight_read.back(), "the start is told at once, no lock held");
    Check(!ss::RequestSummary(ss::SummaryKind::kTodos) && s_task_names.size() == 1 &&
              ss::GetSnapshot().request.kind == ss::SummaryKind::kNotes,
          "while one runs another is refused, and the running one stays");
    RunHeld();
    Check(s_generated.size() == 1, "one request for the words");
    const std::string prompt = s_generated.empty() ? "" : s_generated[0];
    Check(prompt.rfind("Summarize the notes captured within the available transcripts. Create a summary capturing the "
                       "main themes, decisions, follow-ups, open questions, and ideas in plain text.",
                       0) == 0,
          "the prompt opens with the old's notes instruction");
    Check(prompt.find("Source entries:\n\nEntry 1:\nDate: 2026-12-21\nTranscript:\nCall the bank.\n\nEntry 2:\n"
                      "Date: 2026-12-22\nTranscript:\nPaint the fence.\n\n") != std::string::npos,
          "the note and the idea, oldest first, dated, trimmed");
    Check(prompt.find("Old words.") == std::string::npos && prompt.find("Send the budget.") == std::string::npos &&
              prompt.find("Completed:") == std::string::npos,
          "the note past three days and the to-do are left out");
    const std::string ask = "Now write the final summary for the Notes. Put the summary only in the response.";
    Check(prompt.size() > ask.size() && prompt.compare(prompt.size() - ask.size(), ask.size(), ask) == 0,
          "the prompt ends with the old's ask");
    const ss::Snapshot snap = ss::GetSnapshot();
    Check(!snap.request.in_flight && snap.request.phase == ss::RequestPhase::kSucceeded &&
              snap.request.status_message == "Notes summary updated" && snap.request.error_code.empty() &&
              snap.request_generation == generation + 2,
          "the outcome: succeeded, the old's status, the generation up one more");
    Check(snap.notes.available && snap.notes.text == "Your week, in short.", "the summary is trimmed and kept");
    const ss::CacheMetadata &m = snap.notes.metadata;
    Check(m.source_item_count == 3 && m.transcript_item_count == 2 && m.missing_transcript_item_count == 1 &&
              m.window_days == 3 && !m.truncated && !m.chunked && m.generated_unix_seconds >= Now() - 5,
          "its metadata: three in the window, two transcribed, one audio only");
    const fs::path dir = fs::path(s_mount) / "summaries";
    Check(ReadAll(dir / "notes_latest.txt") == "Your week, in short.", "saved to the card as the old's file");
    const std::string json = ReadAll(dir / "notes_latest.json");
    Check(json.find(R"("kind":"notes")") != std::string::npos &&
              json.find(R"("transcript_item_count":2)") != std::string::npos &&
              json.find(R"("missing_transcript_item_count":1)") != std::string::npos,
          "with the old's metadata beside it");
    Check(s_events.size() == 2 && !s_events.back().request.in_flight && !s_in_flight_read.back(),
          "the outcome is told once, no lock held");
}

void TestTodos()
{
    Reset();
    const ss::Snapshot snap = Summarize(ss::SummaryKind::kTodos);
    const std::string prompt = s_generated.empty() ? "" : s_generated[0];
    Check(prompt.rfind("Summarize the todos captured within the available transcripts.", 0) == 0 &&
              prompt.find("Transcript:\nSend the budget.") != std::string::npos &&
              prompt.find("Completed: Yes\n") != std::string::npos &&
              prompt.find("Now write the final summary for the Todos.") != std::string::npos &&
              prompt.find("Call the bank.") == std::string::npos,
          "the to-dos' prompt: the old's instruction, the to-do with its state, no notes");
    Check(snap.todos.available && snap.request.status_message == "Todos summary updated" &&
              snap.notes.text == "Your week, in short.",
          "the to-dos' summary kept, the notes' untouched");
    Check(ReadAll(fs::path(s_mount) / "summaries" / "todos_latest.txt") == "Your week, in short.", "saved as todos_latest");
}

void TestFailures()
{
    Reset();
    s_error_code = "RESOURCE_EXHAUSTED";
    ss::Snapshot snap = Summarize(ss::SummaryKind::kNotes);
    Check(snap.request.phase == ss::RequestPhase::kFailed && snap.request.error_code == "RESOURCE_EXHAUSTED" &&
              snap.request.status_message == "Unable to summarize Notes" && snap.notes.text == "Your week, in short.",
          "Google's limit: its status kept as the code, the old's message, the summary before it kept");

    Reset();
    s_listing = {Entry("rec_audio", archive::RecordingTag::kNote, Now(), "   ")};
    snap = Summarize(ss::SummaryKind::kNotes);
    Check(snap.request.error_code == "no_summary_source" && s_generated.empty() &&
              snap.notes.text == "Your week, in short.",
          "nothing transcribed: none to summarize, and Gemini is asked nothing");

    Reset();
    s_gemini_ready = false;
    snap = Summarize(ss::SummaryKind::kNotes);
    Check(snap.request.error_code == "gemini_not_ready" && s_list_calls == 0 && s_generated.empty(),
          "Gemini not ready: the card is not listed and nothing asked");

    Reset();
    s_has_key = false;
    snap = Summarize(ss::SummaryKind::kNotes);
    Check(snap.request.error_code == "gemini_not_configured" && s_list_calls == 0 && s_generated.empty(),
          "no key: the card is not listed and nothing asked");

    Reset();
    s_list_status = ESP_FAIL;
    snap = Summarize(ss::SummaryKind::kNotes);
    Check(snap.request.error_code == "storage_read_failed" && s_generated.empty(),
          "a card that does not list is not taken for an empty one");

    Reset();
    s_answer = "   ";
    snap = Summarize(ss::SummaryKind::kNotes);
    Check(snap.request.error_code == "summary_failed" && snap.notes.text == "Your week, in short.",
          "blank words are a failure, the old's code");

    Reset();
    s_answer = "Words the card will not take.";
    s_card_fails = true;
    snap = Summarize(ss::SummaryKind::kNotes);
    Check(snap.request.phase == ss::RequestPhase::kFailed && snap.request.error_code == "summary_save_failed" &&
              snap.notes.text == "Your week, in short.",
          "a summary the card will not take is a failure, and the one before it stays");
}

// The prompt over the budget: the oldest entries dropped until it fits.
void TestTruncated()
{
    Reset();
    const std::string many_j(1000, 'j');  // 50 000 tokens each: three are 150 000, over the 120 000
    s_listing = {Entry("rec_1", archive::RecordingTag::kNote, Now() - 3000, ("First " + many_j).c_str()),
                 Entry("rec_2", archive::RecordingTag::kNote, Now() - 2000, ("Second " + many_j).c_str()),
                 Entry("rec_3", archive::RecordingTag::kNote, Now() - 1000, ("Third " + many_j).c_str())};
    const ss::Snapshot snap = Summarize(ss::SummaryKind::kNotes);
    const std::string prompt = s_generated.empty() ? "" : s_generated[0];
    Check(s_generated.size() == 1 && prompt.find("First") == std::string::npos &&
              prompt.find("Second") != std::string::npos && prompt.find("Third") != std::string::npos,
          "the oldest is dropped, and the two newest go in one request");
    Check(snap.request.phase == ss::RequestPhase::kSucceeded && snap.notes.metadata.truncated &&
              !snap.notes.metadata.chunked && snap.notes.metadata.transcript_item_count == 3,
          "the summary says it was cut, and counts every source");
}

// One entry over the budget alone: cut into parts, a chunk each, then the chunks' summaries rolled up.
void TestChunked()
{
    Reset();
    std::string long_words;
    for (int i = 0; i < 30; ++i) {
        long_words += std::string(100, 'j') + ". ";  // 3000 j's: 150 000 tokens
    }
    s_listing = {Entry("rec_long", archive::RecordingTag::kNote, Now() - 100, long_words.c_str())};
    const ss::Snapshot snap = Summarize(ss::SummaryKind::kNotes);
    const size_t chunks = static_cast<size_t>(std::count_if(s_generated.begin(), s_generated.end(), [](const auto &p) {
        return p.find("Now write only the compact intermediate summary for this chunk.") != std::string::npos;
    }));
    Check(chunks == 4, "the entry is cut in four parts, each its own chunk: " + std::to_string(chunks));
    Check(!s_generated.empty() && s_generated[0].find("This is chunk 1 of 4.") != std::string::npos &&
              s_generated[0].find("Entry 1 (part 1/4):") != std::string::npos,
          "each chunk names itself and its part, as the old's");
    const std::string last = s_generated.empty() ? "" : s_generated.back();
    Check(s_generated.size() == 5 && last.find("Intermediate summaries:\n\nIntermediate summary 1:\nA part's summary.") !=
                                         std::string::npos &&
              last.find("Now write the final summary only in the response.") != std::string::npos,
          "the four chunks' summaries are rolled up in one final request");
    Check(snap.request.phase == ss::RequestPhase::kSucceeded && snap.notes.text == "Your week, in short." &&
              snap.notes.metadata.chunked && snap.notes.metadata.truncated,
          "the rollup is the summary, which says it was chunked");

    Reset();
    s_listing = {Entry("rec_long", archive::RecordingTag::kNote, Now() - 100, long_words.c_str())};
    s_chunk_answer = s_merge_answer = std::string(1000, 'j');  // every summary as long as its source: never fits
    const ss::Snapshot too_large = Summarize(ss::SummaryKind::kNotes);
    Check(too_large.request.error_code == "summary_rollup_too_large" && s_generated.size() == 4 + 4 * 4,
          "a rollup that never fits gives up after four merged levels: " + std::to_string(s_generated.size()));

    Reset();
    s_listing = {Entry("rec_solid", archive::RecordingTag::kNote, Now() - 100, std::string(3000, 'j').c_str())};
    const ss::Snapshot solid = Summarize(ss::SummaryKind::kNotes);
    Check(solid.request.phase == ss::RequestPhase::kSucceeded && s_generated.size() == 5 &&
              s_generated[0].find("Entry 1 (part 1/4):") != std::string::npos,
          "words with no break are cut at their middle, as the old's were");
}

void TestCountFallback()
{
    Reset();
    s_count_fails = true;
    const ss::Snapshot snap = Summarize(ss::SummaryKind::kNotes);
    Check(!s_counted.empty() && s_generated.size() == 1 && snap.request.phase == ss::RequestPhase::kSucceeded,
          "a count Google refuses falls back to the old's estimate, and the summary is still asked");
}

void TestRefreshAndReset()
{
    Reset();
    s_card_fails = true;
    Check(ss::RefreshCachedSummaries(), "the card read again");
    ss::Snapshot snap = ss::GetSnapshot();
    Check(!snap.notes.available && !snap.todos.available && !snap.storage_available && s_events.size() == 1,
          "with the card out there are no summaries, and it is told");
    s_card_fails = false;
    Check(ss::RefreshCachedSummaries() && ss::GetSnapshot().notes.text == "Your week, in short." &&
              ss::GetSnapshot().todos.available,
          "with the card back its summaries are read again");
    s_card_unseen = true;
    (void)ss::RefreshCachedSummaries();
    snap = ss::GetSnapshot();
    Check(!snap.notes.available && !snap.todos.available && snap.storage_available,
          "a card the archive has not seen: its old summaries are not shown over its empty lists");
    s_card_unseen = false;
    (void)ss::RefreshCachedSummaries();
    Check(ss::GetSnapshot().notes.available && ss::GetSnapshot().todos.available, "once it is scanned they are");
    ss::ResetForFormat();
    snap = ss::GetSnapshot();
    Check(!snap.notes.available && !snap.todos.available && !snap.storage_available && s_events.size() == 5,
          "a format drops both, and it is told");
}

void TestCountSources()
{
    WeekListing();
    Check(ss::CountSources(s_listing, ss::SummaryKind::kNotes, Now()) == 2,
          "the notes' sources: the note and the idea in the window with words");
    Check(ss::CountSources(s_listing, ss::SummaryKind::kTodos, Now()) == 1, "the to-dos': the one to-do");
    Check(ss::CountSources(s_listing, ss::SummaryKind::kNotes, 0) == 3,
          "with the clock not set the window takes every recording, as the old's did");
    Check(ss::CountSources({}, ss::SummaryKind::kNotes, Now()) == 0, "an empty card: none");
}

// The sources' words are the card's, read whole for each transcribed recording in the window (FOLLOUP_UI_PORT §19,
// Whole words); one whose file does not read is left out and counted as missing, its snippet never sent, and an
// audio-only recording is read nowhere.
void TestWholeWords()
{
    Reset();
    const std::string whole =
        "Call the bank about the card limit before Friday, then ask for the new terms in writing by the end of March.";
    s_card_words = {{"rec_note", "  " + whole + "\n"}, {"rec_idea", ""}};
    s_words_reads.clear();
    Summarize(ss::SummaryKind::kNotes);
    const std::string prompt = s_generated.empty() ? "" : s_generated[0];
    Check(prompt.find("Transcript:\n" + whole + "\n\n") != std::string::npos,
          "the note's whole words from the card, trimmed");
    Check(!prompt.empty() && prompt.find("Paint the fence.") == std::string::npos &&
              prompt.find("Entry 2:") == std::string::npos,
          "the idea, its file unreadable, is left out: its snippet is not sent");
    std::vector<std::string> read = s_words_reads;
    std::sort(read.begin(), read.end());
    Check(read == std::vector<std::string>{"rec_idea", "rec_note"},
          "each transcribed recording in the window read once: the audio-only, the old and the to-do not");
    const ss::CacheMetadata &m = ss::GetSnapshot().notes.metadata;
    Check(m.transcript_item_count == 1 && m.missing_transcript_item_count == 2,
          "the one that did not read is counted as missing, beside the audio-only one");

    // Not "no transcribed recordings": there are, and none read.
    Reset();
    s_words_fail = true;
    const ss::Snapshot failed = Summarize(ss::SummaryKind::kNotes);
    Check(failed.request.error_code == "storage_read_failed" && s_generated.empty(),
          "no file read at all: the summary fails as a card that does not read, and Gemini is not asked");
    s_words_fail = false;
    Reset();
    s_card_words = {{"rec_note", " \n "}};
    Summarize(ss::SummaryKind::kNotes);
    Check(!s_generated.empty() && s_generated[0].find("Call the bank.") == std::string::npos &&
              s_generated[0].find("Transcript:\nPaint the fence.\n") != std::string::npos,
          "a file now only blanks is left out, and the other is summarized");
    s_card_words.clear();
    s_words_reads.clear();
}

// The chosen language is asked for in every prompt, whatever the transcripts are spoken in (APP_ARCHITECTURE §13), and a
// Chinese transcript too long for one request is cut at its own full stop, or between two characters when it has none.
void TestLanguage()
{
    const auto asks = [](const char *sentence) {
        return !s_generated.empty() && std::all_of(s_generated.begin(), s_generated.end(), [&](const std::string &prompt) {
            return prompt.find(sentence) != std::string::npos;
        });
    };
    Reset();
    Summarize(ss::SummaryKind::kNotes);
    Check(asks("Write it in English."), "in English when English is chosen");
    language::Choose(language::Language::kChinese);
    Reset();
    Summarize(ss::SummaryKind::kTodos);
    Check(asks("Write it in Simplified Chinese.") && !asks("Write it in English."), "in Chinese when Chinese is");

    Reset();
    std::string sentences;
    for (int i = 0; i < 30; ++i) {
        sentences += "你" + std::string(100, 'j') + "。";
    }
    s_listing = {Entry("rec_long", archive::RecordingTag::kNote, Now() - 100, sentences.c_str())};
    Summarize(ss::SummaryKind::kNotes);
    Check(s_generated.size() == 5 && asks("Write it in Simplified Chinese."), "each chunk and the rollup ask it too");
    Check(s_generated[0].find("j。\n\n") != std::string::npos, "the first part ends at a full stop");

    for (int lead = 0; lead < 5; ++lead) {
        Reset();
        std::string solid(static_cast<size_t>(lead), 'a');
        for (int i = 0; i < 3000; ++i) {
            solid += "你j";
        }
        s_listing = {Entry("rec_solid", archive::RecordingTag::kNote, Now() - 100, solid.c_str())};
        Summarize(ss::SummaryKind::kNotes);
        std::string joined;
        for (const std::string &prompt : s_generated) {
            const size_t from = prompt.find("Transcript:\n");
            if (from != std::string::npos) {
                joined += prompt.substr(from + 12, prompt.find("\n\n", from) - from - 12);
                const unsigned char first = static_cast<unsigned char>(prompt[from + 12]);
                Check((first & 0xC0) != 0x80, "a part begins with a whole character, " + std::to_string(lead));
            }
        }
        Check(s_generated.size() == 5 && joined == solid, "and the parts hold every character, " + std::to_string(lead));
    }
    language::Choose(language::Language::kEnglish);
}

void TestLogHoldsNoWords()
{
    bool clean = true;
    for (const std::string &line : s_log) {
        clean = clean && line.find("bank") == std::string::npos && line.find("fence") == std::string::npos &&
                line.find("Your week") == std::string::npos && line.find("Send the") == std::string::npos;
    }
    Check(!s_log.empty() && clean, "no line logged holds a transcript's or a summary's words");
}

}  // namespace

int main()
{
    std::error_code ec;
    std::string folder = (fs::temp_directory_path(ec) / "folloup_summary_XXXXXX").string();
    if (ec || mkdtemp(folder.data()) == nullptr) {
        std::printf("summary service test: no temporary folder\n");
        return 1;
    }
    s_mount = folder;
    host_stub::g_task_create = HoldTask;
    host_stub::g_log_hook = Logged;
    ss::SetEventHandler(OnEvent, nullptr);
    TestBeforeInit();
    TestInit();
    TestRefusals();
    TestNotes();
    TestTodos();
    TestFailures();
    TestTruncated();
    TestChunked();
    TestCountFallback();
    TestRefreshAndReset();
    TestCountSources();
    TestWholeWords();
    TestLanguage();
    TestLogHoldsNoWords();
    fs::remove_all(folder, ec);
    std::printf("summary service: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
