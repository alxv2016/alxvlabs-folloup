// The summary service (summary_service.h): the earlier firmware's, ported with its names, prompts, budgets, card files
// and messages kept (FOLLOUP_UI_PORT §19, slice 5 part 3). What changed from the old's, and why: a request runs on a
// task of its own that ends with it, as transcription_service's does, so no worker's stack is held between requests,
// and a task that cannot start is the old's queue failure; the handler is told with no lock held, so a handler may
// read the snapshot; the old's two split loops and two grouping loops are one each; CountSources tells the screens how
// many recordings would feed a summary; and no line logged holds a transcript's or a summary's words — only lengths.

#include "summary_service.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <ctime>
#include <deque>
#include <functional>
#include <mutex>
#include <sys/stat.h>
#include <utility>

#include "cJSON.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "gemini_service.h"
#include "language/language.h"
#include "storage_service.h"

namespace summary_service {
namespace {

namespace archive = recording_archive_service;

constexpr const char *kTag = "summary";
constexpr int kSummaryWindowDays = 3;
constexpr int64_t kDaySeconds = 24 * 60 * 60;
constexpr size_t kSummaryInputTokenBudget = 120000;
constexpr size_t kSummaryChunkTokenBudget = 60000;
constexpr size_t kSummaryRollupTokenBudget = 120000;
constexpr int kMaxRollupDepth = 4;
constexpr size_t kMinSplittableChars = 1024;
// The old's 8192 bytes: one TLS session at a time, the card's listing and the answer's JSON. The room never used is
// logged at each end (FOLLOUP_UI_PORT §19).
constexpr uint32_t kWorkerStackBytes = 8192;
constexpr UBaseType_t kWorkerPriority = 2;  // the old's kPriorityGemini: under LVGL's task and the input watcher

struct SourceEntry {
    int64_t unix_seconds = 0;
    std::string text;
    archive::RecordingMetadata metadata = {};
    int part_index = 0;
    int part_count = 0;
};

struct Failure {
    std::string code;
    std::string message;
};

struct GenerationResult {
    bool success = false;
    std::string text;
    CacheMetadata metadata = {};
    Failure failure;
};

std::mutex s_mutex;
EventHandler s_event_handler = nullptr;
void *s_event_context = nullptr;
uint32_t s_event_sequence = 0;  // under s_mutex
Snapshot s_snapshot = {};

// --- Small helpers -----------------------------------------------------------------------------------------------------

std::string TrimCopy(std::string value)
{
    const auto not_space = [](unsigned char ch) { return std::isspace(ch) == 0; };
    value.erase(value.begin(), std::find_if(value.begin(), value.end(), not_space));
    value.erase(std::find_if(value.rbegin(), value.rend(), not_space).base(), value.end());
    return value;
}

const char *SegmentLabelForKind(SummaryKind kind)
{
    return kind == SummaryKind::kTodos ? "Todos" : "Notes";
}

// The archive's buckets: a Task is a To-do, and a Note or an Idea is a note.
bool IsTodoRecordingTag(archive::RecordingTag tag)
{
    return tag == archive::RecordingTag::kTask;
}

bool MatchesKind(const archive::RecordingEntry &entry, SummaryKind kind)
{
    return IsTodoRecordingTag(entry.metadata.tag) == (kind == SummaryKind::kTodos);
}

size_t EstimateTokenCount(const std::string &text)
{
    return std::max<size_t>(1, text.size() / 4);
}

// --- Gemini, blocking, on the summary's task ------------------------------------------------------------------------

// Google's count, or the old's estimate of four characters a token when it does not answer.
size_t CountPromptTokens(const std::string &prompt)
{
    const gemini_service::TokenCountResult result = gemini_service::CountTokens(prompt);
    return result.success ? static_cast<size_t>(result.total_tokens) : EstimateTokenCount(prompt);
}

bool GeneratePromptText(const std::string &prompt, std::string *text, Failure *failure)
{
    const gemini_service::TextResult result = gemini_service::GenerateText(prompt);
    std::string normalized = TrimCopy(result.text);
    if (!result.success || normalized.empty()) {
        failure->code = result.error_code.empty() ? "summary_failed" : result.error_code;
        failure->message = result.error_message.empty() ? "Gemini summary request failed" : result.error_message;
        return false;
    }
    *text = std::move(normalized);
    return true;
}

// --- The prompts, the old's words ----------------------------------------------------------------------------------

const char *SummaryInstruction(SummaryKind kind, bool intermediate)
{
    if (kind == SummaryKind::kNotes) {
        return intermediate
                   ? "Summarize the notes captured within the available transcripts. Create a compact intermediate "
                     "summary that faithfully captures the main themes, decisions, follow-ups, open questions, and "
                     "ideas. Keep it factual, plain text, and easy to merge later. Avoid markdown tables.\n\n"
                   : "Summarize the notes captured within the available transcripts. Create a summary capturing the "
                     "main themes, decisions, follow-ups, open questions, and ideas in plain text. Keep it concise, and "
                     "write it in an encouraging and optimistic tone so it feels insightful and motivating to look "
                     "back on. Use short paragraphs and avoid markdown tables.\n\n";
    }
    return intermediate
               ? "Summarize the todos captured within the available transcripts. Create a compact intermediate summary "
                 "that faithfully captures the priorities, completed work, remaining tasks, and blockers, noting "
                 "completion state when it is clear from the source. Keep it factual, plain text, and easy to merge "
                 "later. Avoid markdown tables.\n\n"
               : "Summarize the todos captured within the available transcripts. Create a summary of the priorities, "
                 "completed work, remaining tasks, and any blockers, noting completion state when it is clear from the "
                 "source. Keep it concise and easy to skim, and write it in an encouraging and optimistic tone that "
                 "celebrates progress and motivates the next steps. Avoid markdown tables.\n\n";
}

// The instruction, then the chosen language, whatever the transcripts are spoken in (APP_ARCHITECTURE §13).
std::string BuildSummaryInstructionText(SummaryKind kind, bool intermediate)
{
    return std::string(SummaryInstruction(kind, intermediate)) +
           (language::Chosen() == language::Language::kChinese ? "Write it in Simplified Chinese.\n\n"
                                                               : "Write it in English.\n\n");
}

void AppendSourceEntriesToPrompt(std::string *prompt, const std::vector<SourceEntry> &entries)
{
    prompt->append("Source entries:\n\n");
    for (size_t index = 0; index < entries.size(); ++index) {
        const SourceEntry &entry = entries[index];
        prompt->append("Entry " + std::to_string(index + 1));
        if (entry.part_count > 1) {
            prompt->append(" (part " + std::to_string(entry.part_index) + "/" + std::to_string(entry.part_count) + ")");
        }
        prompt->append(":\n");
        if (!entry.metadata.created_local_date.empty()) {
            prompt->append("Date: " + entry.metadata.created_local_date + "\n");
        }
        if (IsTodoRecordingTag(entry.metadata.tag)) {
            prompt->append(archive::Done(entry.metadata) ? "Completed: Yes\n" : "Completed: No\n");
        }
        prompt->append("Transcript:\n");
        prompt->append(entry.text);
        prompt->append("\n\n");
    }
}

std::string BuildPromptText(SummaryKind kind, const std::vector<SourceEntry> &entries)
{
    std::string prompt = BuildSummaryInstructionText(kind, false);
    AppendSourceEntriesToPrompt(&prompt, entries);
    prompt += "Now write the final summary for the ";
    prompt += SegmentLabelForKind(kind);
    prompt += ". Put the summary only in the response.";
    return prompt;
}

std::string BuildChunkSummaryPrompt(SummaryKind kind, const std::vector<SourceEntry> &entries, int chunk_index,
                                    int chunk_count)
{
    std::string prompt = BuildSummaryInstructionText(kind, true);
    if (chunk_count > 1) {
        prompt += "This is chunk " + std::to_string(chunk_index) + " of " + std::to_string(chunk_count) + ".\n\n";
    }
    AppendSourceEntriesToPrompt(&prompt, entries);
    prompt += "Now write only the compact intermediate summary for this chunk.";
    return prompt;
}

std::string BuildRollupPrompt(SummaryKind kind, const std::vector<std::string> &partials, bool intermediate)
{
    std::string prompt = BuildSummaryInstructionText(kind, intermediate);
    prompt += intermediate ? "Chunk summaries to merge:\n\n" : "Intermediate summaries:\n\n";
    for (size_t index = 0; index < partials.size(); ++index) {
        prompt += intermediate ? "Chunk summary " : "Intermediate summary ";
        prompt += std::to_string(index + 1) + ":\n" + partials[index] + "\n\n";
    }
    prompt += intermediate ? "Now write only one compact merged intermediate summary."
                           : "Now write the final summary only in the response.";
    return prompt;
}

// --- Splitting and grouping to fit the budget (map-reduce) ---------------------------------------------------------

// Where to cut `text` in two: the paragraph, line, sentence, clause or comma break nearest after the middle, else
// before it, else the middle itself.
size_t FindSplitOffset(const std::string &text)
{
    if (text.size() <= 1) {
        return 0;
    }
    size_t midpoint = text.size() / 2;
    while (midpoint > 0 && (static_cast<unsigned char>(text[midpoint]) & 0xC0) == 0x80) {
        --midpoint;  // inside a character of more than one byte: back to its first
    }
    for (const char *needle : {"\n\n", "\n", ". ", "。", "; ", "；", ", ", "，"}) {
        const std::string n(needle);
        const size_t forward = text.find(n, midpoint);
        if (forward != std::string::npos && forward > 0 && forward + n.size() < text.size()) {
            return forward + n.size();
        }
        const size_t backward = text.rfind(n, midpoint);
        if (backward != std::string::npos && backward > 0 && backward + n.size() < text.size()) {
            return backward + n.size();
        }
    }
    return midpoint;
}

// The old's split loop, for an entry's transcript and a summary alike: `text` cut in two until each part `fits`, in
// order. False when a part too long cannot be cut: under kMinSplittableChars, or a cut that leaves a side empty.
bool SplitTextToFit(const std::string &text, const std::function<bool(const std::string &)> &fits,
                    std::vector<std::string> *out)
{
    std::deque<std::string> pending = {text};
    std::vector<std::string> fragments;
    while (!pending.empty()) {
        std::string next = std::move(pending.front());
        pending.pop_front();
        if (fits(next)) {
            fragments.push_back(std::move(next));
            continue;
        }
        const size_t split = FindSplitOffset(next);
        if (next.size() < kMinSplittableChars || split == 0 || split >= next.size()) {
            return false;
        }
        std::string left = TrimCopy(next.substr(0, split));
        std::string right = TrimCopy(next.substr(split));
        if (left.empty() || right.empty()) {
            return false;
        }
        pending.push_front(std::move(right));
        pending.push_front(std::move(left));
    }
    *out = std::move(fragments);
    return !out->empty();
}

// The old's grouping, for chunks of entries and batches of summaries alike: items taken in order into the group being
// built while the group still `fits`, a new group begun when the next would not.
template <typename T>
std::vector<std::vector<T>> GroupToFit(const std::vector<T> &items, const std::function<bool(const std::vector<T> &)> &fits)
{
    std::vector<std::vector<T>> groups;
    std::vector<T> current;
    for (const T &item : items) {
        std::vector<T> trial = current;
        trial.push_back(item);
        if (current.empty() || fits(trial)) {
            current = std::move(trial);
            continue;
        }
        groups.push_back(std::move(current));
        current = {item};
    }
    if (!current.empty()) {
        groups.push_back(std::move(current));
    }
    return groups;
}

bool EntryFitsChunk(SummaryKind kind, const std::vector<SourceEntry> &entries)
{
    return CountPromptTokens(BuildChunkSummaryPrompt(kind, entries, 1, 1)) <= kSummaryChunkTokenBudget;
}

// Each entry too long for a chunk cut into parts that fit, numbered "part i/n". False when one cannot be cut.
bool PrepareEntries(SummaryKind kind, const std::vector<SourceEntry> &entries, std::vector<SourceEntry> *out)
{
    for (const SourceEntry &entry : entries) {
        if (EntryFitsChunk(kind, {entry})) {
            out->push_back(entry);
            continue;
        }
        std::vector<std::string> texts;
        const auto fits = [&](const std::string &text) {
            SourceEntry candidate = entry;
            candidate.text = text;
            return EntryFitsChunk(kind, {candidate});
        };
        if (!SplitTextToFit(entry.text, fits, &texts)) {
            return false;
        }
        for (size_t index = 0; index < texts.size(); ++index) {
            SourceEntry part = entry;
            part.text = std::move(texts[index]);
            part.part_index = static_cast<int>(index + 1);
            part.part_count = static_cast<int>(texts.size());
            out->push_back(std::move(part));
        }
    }
    return true;
}

// One level of the rollup: each summary cut to fit a batch, the batches merged by Gemini into `merged`.
bool MergeRollupLevel(SummaryKind kind, const std::vector<std::string> &partials, std::vector<std::string> *merged,
                      Failure *failure)
{
    std::vector<std::string> prepared;
    const auto fits_one = [&](const std::string &text) {
        return CountPromptTokens(BuildRollupPrompt(kind, {text}, true)) <= kSummaryChunkTokenBudget;
    };
    for (const std::string &summary : partials) {
        std::vector<std::string> parts;
        if (!SplitTextToFit(summary, fits_one, &parts)) {
            *failure = {"summary_rollup_split_failed", "Summary rollup could not be split"};
            return false;
        }
        prepared.insert(prepared.end(), parts.begin(), parts.end());
    }
    const std::function<bool(const std::vector<std::string> &)> fits_batch = [&](const std::vector<std::string> &batch) {
        return CountPromptTokens(BuildRollupPrompt(kind, batch, true)) <= kSummaryChunkTokenBudget;
    };
    for (const std::vector<std::string> &batch : GroupToFit(prepared, fits_batch)) {
        std::string text;
        if (!GeneratePromptText(BuildRollupPrompt(kind, batch, true), &text, failure)) {
            return false;
        }
        merged->push_back(std::move(text));
    }
    return true;
}

// The partial summaries merged into the final one: at once when they fit the rollup's budget, else merged a level at a
// time, kMaxRollupDepth levels at most.
bool GenerateRollupSummary(SummaryKind kind, std::vector<std::string> partials, std::string *text, Failure *failure)
{
    for (int depth = 0;; ++depth) {
        if (partials.empty()) {
            *failure = {"summary_empty", "No intermediate summaries are available"};
            return false;
        }
        const std::string prompt = BuildRollupPrompt(kind, partials, false);
        if (CountPromptTokens(prompt) <= kSummaryRollupTokenBudget) {
            return GeneratePromptText(prompt, text, failure);
        }
        if (depth >= kMaxRollupDepth) {
            *failure = {"summary_rollup_too_large", "Summary rollup is still too large"};
            return false;
        }
        std::vector<std::string> merged;
        if (!MergeRollupLevel(kind, partials, &merged, failure)) {
            return false;
        }
        partials = std::move(merged);
    }
}

// --- The card's cache, the old's files: summaries/<kind>_latest.txt and .json ----------------------------------------

std::string JoinPath(const std::string &left, const std::string &right)
{
    if (left.empty()) {
        return right;
    }
    return left.back() == '/' ? left + right : left + "/" + right;
}

const char *SummaryFileBase(SummaryKind kind)
{
    return kind == SummaryKind::kTodos ? "todos_latest" : "notes_latest";
}

bool ReadTextFile(const std::string &path, std::string *out)
{
    FILE *file = std::fopen(path.c_str(), "rb");
    if (file == nullptr) {
        return false;
    }
    std::string content;
    char buffer[512];
    size_t read = 0;
    while ((read = std::fread(buffer, 1, sizeof(buffer), file)) > 0) {
        content.append(buffer, read);
    }
    const bool ok = std::ferror(file) == 0;
    std::fclose(file);
    if (ok) {
        *out = std::move(content);
    }
    return ok;
}

bool WriteTextFile(const std::string &path, const std::string &text)
{
    FILE *file = std::fopen(path.c_str(), "wb");
    if (file == nullptr) {
        return false;
    }
    const bool written = text.empty() || std::fwrite(text.data(), 1, text.size(), file) == text.size();
    return std::fclose(file) == 0 && written;
}

void ParseMetadataJson(const std::string &json_text, CacheMetadata *metadata)
{
    cJSON *root = cJSON_ParseWithLength(json_text.c_str(), json_text.size());
    if (root == nullptr) {
        return;
    }
    const auto read_int = [&](const char *key, int *out) {
        cJSON *item = cJSON_GetObjectItemCaseSensitive(root, key);
        if (cJSON_IsNumber(item)) {
            *out = item->valueint;
        }
    };
    const auto read_bool = [&](const char *key, bool *out) {
        cJSON *item = cJSON_GetObjectItemCaseSensitive(root, key);
        if (cJSON_IsBool(item)) {
            *out = cJSON_IsTrue(item);
        }
    };
    cJSON *generated = cJSON_GetObjectItemCaseSensitive(root, "generated_unix_seconds");
    if (cJSON_IsNumber(generated)) {
        metadata->generated_unix_seconds = static_cast<int64_t>(generated->valuedouble);
    }
    read_int("source_item_count", &metadata->source_item_count);
    read_int("transcript_item_count", &metadata->transcript_item_count);
    read_int("missing_transcript_item_count", &metadata->missing_transcript_item_count);
    read_int("window_days", &metadata->window_days);
    read_bool("truncated", &metadata->truncated);
    read_bool("chunked", &metadata->chunked);
    cJSON_Delete(root);
}

std::string BuildMetadataJson(const CacheMetadata &metadata, SummaryKind kind)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "kind", SummaryKindName(kind));
    cJSON_AddNumberToObject(root, "generated_unix_seconds", static_cast<double>(metadata.generated_unix_seconds));
    cJSON_AddNumberToObject(root, "source_item_count", metadata.source_item_count);
    cJSON_AddNumberToObject(root, "transcript_item_count", metadata.transcript_item_count);
    cJSON_AddNumberToObject(root, "missing_transcript_item_count", metadata.missing_transcript_item_count);
    cJSON_AddBoolToObject(root, "truncated", metadata.truncated);
    cJSON_AddBoolToObject(root, "chunked", metadata.chunked);
    cJSON_AddNumberToObject(root, "window_days", metadata.window_days);
    char *raw = cJSON_PrintUnformatted(root);
    std::string json = raw != nullptr ? raw : "";
    cJSON_free(raw);
    cJSON_Delete(root);
    return json;
}

bool EnsureSummaryDirectory(const std::string &dir)
{
    errno = 0;
    return mkdir(dir.c_str(), 0775) == 0 || errno == EEXIST;
}

struct LoadCacheContext {
    bool storage_available = false;
    CacheEntrySnapshot notes = {};
    CacheEntrySnapshot todos = {};
};

void LoadCacheEntry(const std::string &dir, SummaryKind kind, CacheEntrySnapshot *out)
{
    const std::string base = JoinPath(dir, SummaryFileBase(kind));
    std::string text;
    if (!ReadTextFile(base + ".txt", &text) || text.empty()) {
        return;
    }
    out->available = true;
    out->text = std::move(text);
    std::string metadata_json;
    if (ReadTextFile(base + ".json", &metadata_json)) {
        ParseMetadataJson(metadata_json, &out->metadata);
    }
}

esp_err_t LoadCacheOnMountedFilesystem(const char *mount_point, void *raw)
{
    auto *context = static_cast<LoadCacheContext *>(raw);
    const std::string dir = JoinPath(mount_point, "summaries");
    context->storage_available = EnsureSummaryDirectory(dir);
    LoadCacheEntry(dir, SummaryKind::kNotes, &context->notes);
    LoadCacheEntry(dir, SummaryKind::kTodos, &context->todos);
    return ESP_OK;
}

struct SaveCacheContext {
    SummaryKind kind = SummaryKind::kNone;
    const std::string *text = nullptr;
    const std::string *metadata_json = nullptr;
    bool saved = false;
};

esp_err_t SaveCacheOnMountedFilesystem(const char *mount_point, void *raw)
{
    auto *context = static_cast<SaveCacheContext *>(raw);
    const std::string dir = JoinPath(mount_point, "summaries");
    if (!EnsureSummaryDirectory(dir)) {
        return ESP_FAIL;
    }
    const std::string base = JoinPath(dir, SummaryFileBase(context->kind));
    context->saved = WriteTextFile(base + ".txt", *context->text) && WriteTextFile(base + ".json", *context->metadata_json);
    return context->saved ? ESP_OK : ESP_FAIL;
}

// --- The sources: the window's recordings of the kind, with their transcripts ----------------------------------------

int64_t ResolveEntryUnixSeconds(const archive::RecordingEntry &entry)
{
    return entry.metadata.created_unix_seconds > 0 ? entry.metadata.created_unix_seconds : entry.modified_unix_seconds;
}

// The window's start, or 0 for every recording while the clock reads under a week past 1970, as the old's.
int64_t WindowCutoff(int64_t now)
{
    return now > 7 * kDaySeconds ? now - kSummaryWindowDays * kDaySeconds : 0;
}

bool InWindow(const archive::RecordingEntry &entry, int64_t cutoff)
{
    const int64_t when = ResolveEntryUnixSeconds(entry);
    return cutoff <= 0 || when <= 0 || when >= cutoff;
}

// The kind's recordings in the window, oldest first.
std::vector<archive::RecordingEntry> FilterWindowedEntries(const std::vector<archive::RecordingEntry> &entries,
                                                           SummaryKind kind, int64_t now)
{
    const int64_t cutoff = WindowCutoff(now);
    std::vector<archive::RecordingEntry> filtered;
    for (const archive::RecordingEntry &entry : entries) {
        if (MatchesKind(entry, kind) && InWindow(entry, cutoff)) {
            filtered.push_back(entry);
        }
    }
    std::stable_sort(filtered.begin(), filtered.end(), [](const auto &left, const auto &right) {
        return ResolveEntryUnixSeconds(left) < ResolveEntryUnixSeconds(right);
    });
    return filtered;
}

// The transcribed recordings as sources, each one's words whole from the card, one file a hold of the bus. One whose
// file does not read is counted as missing, and in `unread`: the index's snippet is a start of its words, never a
// source (FOLLOUP_UI_PORT §19, Whole words). An audio-only one is counted as missing and skipped, read nowhere:
// summarizing never transcribes, as the old's did not — one Gemini request a recording is slow, and one failure would
// sink the run.
std::vector<SourceEntry> CollectSourceEntries(const std::vector<archive::RecordingEntry> &entries,
                                              CacheMetadata *metadata, int *unread)
{
    std::vector<SourceEntry> sources;
    for (const archive::RecordingEntry &entry : entries) {
        if (TrimCopy(entry.snippet).empty()) {
            ++metadata->missing_transcript_item_count;
            continue;
        }
        std::string whole;
        const bool read = archive::ReadTranscript(entry.recording_id, &whole);
        std::string transcript = read ? TrimCopy(whole) : std::string();
        if (transcript.empty()) {
            ++metadata->missing_transcript_item_count;
            ++*unread;
            continue;
        }
        ++metadata->transcript_item_count;
        sources.push_back({ResolveEntryUnixSeconds(entry), std::move(transcript), entry.metadata, 0, 0});
    }
    return sources;
}

// --- Generation --------------------------------------------------------------------------------------------------

// The entries summarized a chunk at a time, then the chunks' summaries rolled up into one.
GenerationResult GenerateChunkedSummary(SummaryKind kind, const std::vector<SourceEntry> &entries,
                                        CacheMetadata metadata)
{
    GenerationResult result;
    result.metadata = metadata;
    std::vector<SourceEntry> prepared;
    if (!PrepareEntries(kind, entries, &prepared)) {
        result.failure = {"summary_chunk_split_failed", "Summary input could not be chunked"};
        return result;
    }
    const std::function<bool(const std::vector<SourceEntry> &)> fits = [&](const std::vector<SourceEntry> &chunk) {
        return EntryFitsChunk(kind, chunk);
    };
    const std::vector<std::vector<SourceEntry>> chunks = GroupToFit(prepared, fits);
    const bool valid = !chunks.empty() && std::all_of(chunks.begin(), chunks.end(), [&](const auto &chunk) {
        return !chunk.empty() && EntryFitsChunk(kind, chunk);
    });
    if (!valid) {
        result.failure = {"summary_chunk_failed", "Summary input could not be chunked"};
        return result;
    }
    std::vector<std::string> partials;
    for (size_t index = 0; index < chunks.size(); ++index) {
        std::string partial;
        const std::string prompt =
            BuildChunkSummaryPrompt(kind, chunks[index], static_cast<int>(index + 1), static_cast<int>(chunks.size()));
        if (!GeneratePromptText(prompt, &partial, &result.failure)) {
            return result;
        }
        partials.push_back(std::move(partial));
    }
    if (!GenerateRollupSummary(kind, std::move(partials), &result.text, &result.failure)) {
        return result;
    }
    result.metadata.chunked = true;
    result.metadata.generated_unix_seconds = static_cast<int64_t>(std::time(nullptr));
    result.success = true;
    return result;
}

// Gemini must be ready, and the card must list; the sources are the window's transcribed recordings of the kind.
bool GatherSources(SummaryKind kind, std::vector<SourceEntry> *sources, GenerationResult *result)
{
    if (!gemini_service::GetSnapshot().runtime.ready) {
        result->failure = {"gemini_not_ready", "Gemini is not connected"};
        return false;
    }
    if (!gemini_service::HasApiKey()) {
        result->failure = {"gemini_not_configured", "Gemini is not configured"};
        return false;
    }
    esp_err_t status = ESP_OK;
    const std::vector<archive::RecordingEntry> recordings = archive::ListRecordings(&status);
    if (status != ESP_OK) {
        // Not "no recordings": the card did not read, so an empty list cannot be trusted, as the old's said.
        result->failure = {"storage_read_failed", "Couldn't read recordings from SD"};
        return false;
    }
    const std::vector<archive::RecordingEntry> windowed =
        FilterWindowedEntries(recordings, kind, static_cast<int64_t>(std::time(nullptr)));
    result->metadata.window_days = kSummaryWindowDays;
    result->metadata.source_item_count = static_cast<int>(windowed.size());
    int unread = 0;
    *sources = CollectSourceEntries(windowed, &result->metadata, &unread);
    if (unread > 0) {
        ESP_LOGW(kTag, "%s: %d transcripts did not read and are left out", SummaryKindName(kind), unread);
    }
    if (sources->empty() && unread > 0) {
        result->failure = {"storage_read_failed", "Couldn't read recordings from SD"};  // there are words, unread
        return false;
    }
    if (sources->empty()) {
        result->failure = {"no_summary_source", "No transcribed recordings are available for this summary yet"};
        return false;
    }
    return true;
}

// The old's GenerateSummary: one request when the prompt fits the budget, the oldest entries dropped until it does,
// and the chunked path when one entry alone is still too long.
GenerationResult GenerateSummary(SummaryKind kind)
{
    GenerationResult result;
    std::vector<SourceEntry> entries;
    if (!GatherSources(kind, &entries, &result)) {
        ESP_LOGW(kTag, "%s: not asked: %s (in the window %d, with words %d, without %d)", SummaryKindName(kind),
                 result.failure.code.c_str(), result.metadata.source_item_count, result.metadata.transcript_item_count,
                 result.metadata.missing_transcript_item_count);
        return result;
    }
    ESP_LOGI(kTag, "%s: in the window %d, with words %d, without %d", SummaryKindName(kind),
             result.metadata.source_item_count, result.metadata.transcript_item_count,
             result.metadata.missing_transcript_item_count);
    std::string prompt = BuildPromptText(kind, entries);
    size_t tokens = CountPromptTokens(prompt);
    while (tokens > kSummaryInputTokenBudget && entries.size() > 1) {
        result.metadata.truncated = true;
        entries.erase(entries.begin());
        prompt = BuildPromptText(kind, entries);
        tokens = CountPromptTokens(prompt);
    }
    if (tokens > kSummaryInputTokenBudget) {
        result.metadata.truncated = true;
        ESP_LOGI(kTag, "%s: chunked, %u tokens over the budget of %u", SummaryKindName(kind),
                 static_cast<unsigned>(tokens), static_cast<unsigned>(kSummaryInputTokenBudget));
        return GenerateChunkedSummary(kind, entries, result.metadata);
    }
    ESP_LOGI(kTag, "%s: one request, %u tokens", SummaryKindName(kind), static_cast<unsigned>(tokens));
    if (GeneratePromptText(prompt, &result.text, &result.failure)) {
        result.metadata.generated_unix_seconds = static_cast<int64_t>(std::time(nullptr));
        result.success = true;
    }
    return result;
}

// --- The snapshot and the request ------------------------------------------------------------------------------------

// Tells the handler, with no lock held, as the transcription service does.
void Notify()
{
    EventHandler handler = nullptr;
    void *context = nullptr;
    Event event;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        handler = s_event_handler;
        context = s_event_context;
        event.snapshot = s_snapshot;
        event.sequence = ++s_event_sequence;
    }
    if (handler != nullptr) {
        handler(event, context);
    }
}

bool PersistSummary(SummaryKind kind, const GenerationResult &result)
{
    const std::string metadata_json = BuildMetadataJson(result.metadata, kind);
    SaveCacheContext context;
    context.kind = kind;
    context.text = &result.text;
    context.metadata_json = &metadata_json;
    (void)storage_service::RunWithMountedFilesystem(SaveCacheOnMountedFilesystem, &context);
    return context.saved;
}

// The request's end in the snapshot, the old's messages; the kind's summary replaced on success.
void CompleteSummaryRequest(SummaryKind kind, const GenerationResult &result)
{
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        RequestSnapshot &request = s_snapshot.request;
        request.in_flight = false;
        request.kind = kind;
        request.phase = result.success ? RequestPhase::kSucceeded : RequestPhase::kFailed;
        request.status_message = result.success ? std::string(SegmentLabelForKind(kind)) + " summary updated"
                                                : std::string("Unable to summarize ") + SegmentLabelForKind(kind);
        request.error_code = result.failure.code;
        request.error_message = result.failure.message;
        ++s_snapshot.request_generation;
        if (result.success) {
            CacheEntrySnapshot &target = kind == SummaryKind::kTodos ? s_snapshot.todos : s_snapshot.notes;
            target = {true, result.text, result.metadata};
        }
    }
    if (result.success) {
        ESP_LOGI(kTag, "%s: summarized, %u characters, chunked %d", SummaryKindName(kind),
                 static_cast<unsigned>(result.text.size()), result.metadata.chunked ? 1 : 0);
    } else {
        ESP_LOGW(kTag, "%s: failed: %s: %s", SummaryKindName(kind), result.failure.code.c_str(),
                 result.failure.message.c_str());
    }
}

void WorkerTask(void *raw)
{
    const auto kind = static_cast<SummaryKind>(reinterpret_cast<uintptr_t>(raw));
    GenerationResult result = GenerateSummary(kind);
    if (result.success && !PersistSummary(kind, result)) {
        result.success = false;
        result.failure = {"summary_save_failed", "Unable to save summary to SD card"};
    }
    CompleteSummaryRequest(kind, result);
    ESP_LOGI(kTag, "summary: %u bytes of its stack never used",
             static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
    Notify();
    vTaskDeleteWithCaps(nullptr);
}

}  // namespace

esp_err_t Init()
{
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (s_snapshot.initialized) {
            return ESP_OK;
        }
        s_snapshot.initialized = true;
    }
    (void)RefreshCachedSummaries();
    return ESP_OK;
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

bool RefreshCachedSummaries()
{
    LoadCacheContext context;
    (void)storage_service::RunWithMountedFilesystem(LoadCacheOnMountedFilesystem, &context);
    if (uint64_t card = 0; archive::UnseenCard(&card)) {  // its lists are empty, so its old summaries are of nothing
        context.notes = {};
        context.todos = {};
    }
    ESP_LOGI(kTag, "read from the card: notes %s, todos %s", context.notes.available ? "kept" : "none",
             context.todos.available ? "kept" : "none");
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_snapshot.storage_available = context.storage_available;
        s_snapshot.notes = std::move(context.notes);
        s_snapshot.todos = std::move(context.todos);
    }
    Notify();
    return true;
}

void ResetForFormat()
{
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        // Never initialized: the summaries are only on the card the format wiped, and Init reads it empty.
        if (!s_snapshot.initialized) {
            return;
        }
        s_snapshot.notes = {};
        s_snapshot.todos = {};
        s_snapshot.storage_available = false;
    }
    Notify();
}

bool RequestSummary(SummaryKind kind)
{
    if (kind != SummaryKind::kNotes && kind != SummaryKind::kTodos) {
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (!s_snapshot.initialized || s_snapshot.request.in_flight) {
            return false;
        }
        s_snapshot.request = {true, kind, RequestPhase::kStarted, std::string("Summarizing ") + SegmentLabelForKind(kind),
                              "", ""};
        ++s_snapshot.request_generation;
    }
    Notify();
    void *arg = reinterpret_cast<void *>(static_cast<uintptr_t>(kind));
    // Its stack in PSRAM: it reads and writes the SD card, never the flash, and its key is a RAM copy
    // (APP_ARCHITECTURE §11).
    if (xTaskCreateWithCaps(WorkerTask, "summary", kWorkerStackBytes, arg, kWorkerPriority, nullptr,
                            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) == pdPASS) {
        ESP_LOGI(kTag, "%s: started", SummaryKindName(kind));
        return true;
    }
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_snapshot.request = {false, kind, RequestPhase::kFailed, "Unable to queue summary request", "task_start_failed",
                              "Unable to queue summary request"};
        ++s_snapshot.request_generation;
    }
    ESP_LOGE(kTag, "%s: the summary did not start: no task", SummaryKindName(kind));
    Notify();
    return false;
}

// Counted from the index's snippets, reading no card: a recording has one exactly when it has a transcript.
int CountSources(const std::vector<archive::RecordingEntry> &entries, SummaryKind kind, int64_t now)
{
    const int64_t cutoff = WindowCutoff(now);
    return static_cast<int>(std::count_if(entries.begin(), entries.end(), [&](const archive::RecordingEntry &entry) {
        return MatchesKind(entry, kind) && InWindow(entry, cutoff) && !TrimCopy(entry.snippet).empty();
    }));
}

const char *SummaryKindName(SummaryKind kind)
{
    switch (kind) {
    case SummaryKind::kNotes:
        return "notes";
    case SummaryKind::kTodos:
        return "todos";
    case SummaryKind::kNone:
    default:
        return "none";
    }
}

}  // namespace summary_service
