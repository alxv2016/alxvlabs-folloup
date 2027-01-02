// The model the screens read: Home(), Status(), Followups() and the rest, and the writes they make. The screens read
// only what is declared here, so the ported logic behind it changes no screen (FOLLOUP_UI_PORT §4).
//
// The data is the live model's (FOLLOUP_UI_PORT §19). Each part arrives through a `SetLive...` table of hooks that
// live_model, live_wifi and live_summary install at boot (kBoardUp for the card, the lists, the clock and Welcome's
// flag; kReady for the recorder, the transcription, the summaries and Wi-Fi). That table is the model's one hand-off
// from the live model: this file includes no service's header, so a screen reaches a service only through it. Until a
// part's table is installed, its read is empty — no card, no list, no network, the clock unset — and its write
// changes nothing. What the model keeps of its own is what the screens share across rebuilds: each request's phase,
// generation and told flag, which list Details was opened from, Record's step, the access point's toggle, and how
// Welcome was opened.

#pragma once

#include "live_rules.h"  // Banner
#include "widgets/status_bar.h"

namespace folloup {

// The pointers first and the small fields together after them, so the data is 24 bytes and not 40.
struct HomeData {
    const char *weekday;   // "Sunday"
    const char *date;      // "Nov 29, 2026"
    int16_t todos_done, todos_total;  // the tracker; a total of 0 says there are none yet
    int16_t followups, notes, todos;  // the rows' counts; -1 shows none
    int8_t greeting;       // an index into kGreetings the data forces (a two-line one for a test), or -1: Home picks one
    bool date_set;         // false: the date line says it is not set
    Banner banner;         // the first capture, or no card: the tracker gives way
};

const HomeData &Home();
// The device status in the bar.
const widgets::DeviceStatus &Status();
// The power-off dialog's Ok was chosen (`true`): from then on Status() carries the bar's power mark, whatever it is drawn from, until the board
// turns off; `false` only when the leaving fell through and the board still runs (FOLLOUP_UI_PORT §19).
void MarkPoweringOff(bool on);
// Auto-sleep has put the panel to sleep (`true`): Status() carries the bar's sleep mark until the wake (FOLLOUP_UI_PORT §19).
void MarkAsleep(bool on);
// The panel is asleep: from MarkAsleep(true) to the wake. Safe from any task.
bool Asleep();

// --- The live data (FOLLOUP_UI_PORT §19) -----------------------------------------------------------------------------
// Home() and Status() return these once set: live_model sets them at kBoardUp. The pointers outlive the screens
// (live_model's statics). `word`, when the data holds words, writes them in the language shown before Home() and
// Status() answer (APP_ARCHITECTURE §13).
void SetLive(const HomeData *home, const widgets::DeviceStatus *status, void (*word)() = nullptr);

// --- Follow-ups (FOLLOUP_UI_PORT §8) --------------------------------------------------------------------------------------------------

// A recording's kind, the model's mirror of the archive's `RecordingTag`, which the card keeps as "note", "task" and
// "idea". Logic decides on this; the word is only drawn (APP_ARCHITECTURE §13). A to-do is stored as `kTask` and drawn
// "To-do".
enum class RecordTag : uint8_t { kNote, kTask, kIdea };

// The kind's word, in the language shown when it is drawn.
inline const language::Text &KindWords(RecordTag kind)
{
    return kind == RecordTag::kTask ? tr::kKindTodo : kind == RecordTag::kIdea ? tr::kKindIdea : tr::kKindNote;
}

// What a recording's line under its header says: its transcript, that it is being transcribed, or that it has none.
enum class FollowupBody : uint8_t { kTranscript, kTranscribing, kNone };

// The pointers first and the small fields together after them, so an item is 24 bytes and not 32.
struct FollowupItem {
    const char *recording_id;  // for Open, Mark complete and Delete; never drawn
    const char *time;          // the caller formats it in the person's 12 or 24-hour setting: "9:15 AM"
    const char *duration;      // "1 s" to "10 s": a recording runs 10 s at most (the earlier firmware's `kMaxRecordingMs`)
    const char *words;         // the transcript, whole; the screen cuts it (body == kTranscript)
    bool audio_only;           // the audio glyph until a transcript arrives (and when none will)
    FollowupBody body;
    bool checked;              // the box ticked, the row kept in its place: done, one state a to-do shows in Follow-ups and To-dos alike (FOLLOUP_UI_PORT §5); Notes has no box
    bool pinned = false;       // Notes' and To-dos' rows only (FOLLOUP_UI_PORT §11, §12): the recording is also a follow-up, so its pin shows; every Follow-ups row is one and Follow-ups ignores it
    RecordTag kind = RecordTag::kNote;  // drawn as KindWords(kind)
};

struct FollowupDay {
    const char *label;  // "Today", "Yesterday", "Sat 28 Nov", "Wed 26 Nov 2025": the caller decides what today is
    const FollowupItem *items;
    int count;
};

struct FollowupsData {
    bool card;                // false: the no-card state
    const FollowupDay *days;  // newest day first, each day's recordings newest first
    int day_count;
};

// What a write the screen makes answers: done, refused for no reason the logic knows (the earlier firmware's `DeleteRecording` or `MarkRecordingFollowUp`
// returning false), or refused because the card is gone.
enum class IdeaWrite : uint8_t { kDone, kFailed, kNoCard };
using FollowupWrite = IdeaWrite;

// Follow-ups reads this, and Status(), and nothing else: the card's follow-ups, newest day first.
const FollowupsData &Followups();
// Mark complete and Mark incomplete: `checked` is the box. kFailed for an unknown id, kNoCard with the card gone, changing nothing.
FollowupWrite SetFollowupCompleted(const char *recording_id, bool completed);
// Delete: the recording goes, and its day with it when it was the day's last. Answers as above.
FollowupWrite DeleteFollowup(const char *recording_id);
// The live list (FOLLOUP_UI_PORT §19, slice 1's lists): Followups() returns `read`'s list, and Mark complete, Mark
// incomplete and Delete write the card through `set_completed` and `remove`, which change the list in place and answer
// kNoCard with no card. Details opened from it copies the recording, so a list read again under it changes nothing there.
struct LiveFollowups {
    const FollowupsData &(*read)();
    FollowupWrite (*set_completed)(const char *recording_id, bool completed);
    FollowupWrite (*remove)(const char *recording_id);
};
void SetLiveFollowups(const LiveFollowups *live);
// Notes' and To-dos' live lists, the same way: Notes() and Todos() read `read`'s list, with the request a save started
// (LiveTranscribe), and their writes go to the card.
struct LiveNotes {
    const FollowupsData &(*read)();
    IdeaWrite (*set_follow_up)(const char *recording_id, bool pinned);
    IdeaWrite (*remove)(const char *recording_id);
    IdeaWrite (*make_todo)(const char *recording_id);
};
void SetLiveNotes(const LiveNotes *live);
struct LiveTodos {
    const FollowupsData &(*read)();
    IdeaWrite (*set_follow_up)(const char *recording_id, bool pinned);
    IdeaWrite (*set_completed)(const char *recording_id, bool completed);
    IdeaWrite (*remove)(const char *recording_id);
};
void SetLiveTodos(const LiveTodos *live);

// --- The Sticky ---------------------------------------------------------------------------------------------------------------------

enum class StickyWords : uint8_t { kTranscript, kPending, kNone };  // the transcript, "Transcribing…", "No transcript"
enum class StickyTag : uint8_t { kTodo, kIdea, kNote };

struct StickyItem {
    const char *date;       // "Today", "Sat 28 Nov", "Wed 26 Nov 2025" (the year only when it is not this year)
    const char *time;       // "9:15 AM", or "09:15" on the 24-hour setting
    const char *duration;   // "1 s" to "10 s": a recording is 10 s at most
    StickyTag tag;
    bool transcript_glyph;  // false: the audio-only glyph (the earlier firmware's `has_transcription`)
    StickyWords words_state;
    const char *words;      // the transcript, trimmed; used when words_state is kTranscript
};

struct StickyData {
    const StickyItem *items;  // follow-ups, newest first (the earlier firmware's order)
    int count;                // 0 with no follow-ups
    bool no_card;             // the empty page says "No SD card"
};
// The follow-up at `index` of `data`, 0-based.
inline const StickyItem &StickyAt(const StickyData &data, int index)
{
    return data.items[index];
}

// `read`'s follow-ups (FOLLOUP_UI_PORT §19, the Sticky's follow-ups), built anew at each call and good until the next:
// the card calls it once, as it opens, and never while one is up.
const StickyData &Sticky();
// The follow-up at `index` of the last Sticky()'s whole words, as the card holds them (FOLLOUP_UI_PORT §19, Whole
// words), read the first time the card shows it: nullptr when the card cannot give them, and its `words` stand.
const char *StickyTranscript(int index);
struct LiveSticky {
    const StickyData &(*read)();
    const char *(*whole)(int index) = nullptr;
};
void SetLiveSticky(const LiveSticky *live);

// Where Details' whole words come from: the card's, read as a recording opens or its transcript lands, nullptr when the
// card cannot give them and the list's words stand (FOLLOUP_UI_PORT §19, Whole words). Good until the next read.
struct LiveWords {
    const char *(*read)(const char *recording_id);
};
void SetLiveWords(const LiveWords *live);

// --- Summary (FOLLOUP_UI_PORT §9) ----------------------------------------------------------------------------------------------------

// The two summaries the screen holds, one a segment each (the earlier firmware's `summary_service::SummaryKind`).
enum class SummaryKind : uint8_t { kNotes, kTodos };
// Where a summary request stands (the earlier firmware's `RequestPhase`), and why one failed: for no reason the logic knows, because Gemini's limit is
// reached, or because the request was never queued (the earlier firmware's "Unable to queue summary request").
enum class SummaryPhase : uint8_t { kIdle, kStarted, kSucceeded, kFailed };
enum class SummaryFailure : uint8_t { kGeneric, kLimit, kNotStarted };

struct SummaryText {
    const char *text;  // the summary, whole; nullptr when there is none yet (the earlier firmware's `available`)
    int sources;       // how many notes or to-dos feed it: -1 when the logic does not know, and 0 says there is nothing to summarize
};

struct SummaryRequest {
    SummaryPhase phase;
    SummaryKind kind;         // which summary the request is for
    SummaryFailure failure;   // when the phase is kFailed
    uint32_t generation;      // bumps at each start and each outcome (`request_generation`): a screen shows the news once a change
    bool told;                // the outcome of this generation has been shown as a toast: a screen built again after it shows nothing and sounds nothing
};

struct SummaryData {
    bool card;     // the SD card is in: summaries are kept on it
    bool wifi;     // Wi-Fi is connected
    bool gemini;   // Gemini is set up and ready (`gemini_service` runtime ready): a summary can be asked for
    SummaryText notes, todos;
    SummaryRequest request;
};

// Summary reads this, and Status(), and nothing else: `read`'s card, link and summaries, with the model's request.
const SummaryData &Summary();
// The request starts (phase kStarted, the generation up one) through LiveSummary's `request`; false when it cannot, as the earlier firmware's
// `RequestSummary`: no Wi-Fi or Gemini, or a request in flight. A request `request` cannot start ends at once as not started.
bool RequestSummary(SummaryKind kind);
// The outcome of the request in flight lands (live_summary tells it); false when none is in flight.
bool FinishSummary(bool succeeded, SummaryFailure failure = SummaryFailure::kGeneric);
// The screen has shown the outcome of the current generation as a toast (`told`): once for each outcome, whatever the screen's rebuilds.
void MarkSummaryTold();
// The live summaries (FOLLOUP_UI_PORT §19, slice 5 part 3): Summary()'s card, Wi-Fi, Gemini, the two summaries and
// their sources are `read`'s, and RequestSummary starts the ported summary_service's request through `request`.
struct LiveSummary {
    void (*read)(SummaryData *data);
    bool (*request)(SummaryKind kind);
};
void SetLiveSummary(const LiveSummary *live);

// --- Vibe check (FOLLOUP_UI_PORT §10) -------------------------------------------------------------------------------------------------

// What the box under an idea's header line says: its transcript, "Transcribing…" while one is made, or "No transcript". An idea with no transcript is
// audio only — the audio glyph and a Transcribe action (the earlier firmware's `has_transcript`).
enum class IdeaWords : uint8_t { kTranscript, kPending, kNone };

struct IdeaItem {
    const char *recording_id;  // for Delete, Follow up and Transcribe; never drawn
    const char *date;          // "Today", "Yesterday", "Sat 28 Nov", "Wed 26 Nov 2025": the caller decides what today is
    const char *time;          // "4:20 PM", or "16:20" on the 24-hour setting
    const char *duration;      // "1 s" to "10 s": a recording is 10 s at most (the earlier firmware's `kMaxRecordingMs`)
    IdeaWords words_state;
    const char *words;         // the transcript, trimmed; used when words_state is kTranscript
};

// Where a transcription stands (the earlier firmware's `BeginArchivedTranscription` and its pipeline's outcome), and why one failed: for no reason the logic
// knows, or because Gemini's limit is reached.
enum class TranscribePhase : uint8_t { kIdle, kStarted, kSucceeded, kFailed };
enum class TranscribeFailure : uint8_t { kGeneric, kLimit };

struct TranscribeRequest {
    TranscribePhase phase;
    const char *recording_id;    // the idea it is for; nullptr when idle
    TranscribeFailure failure;   // when the phase is kFailed
    uint32_t generation;         // changes at each start and each outcome: a screen shows the news once a change. A list's start with an outcome held takes that outcome's, so its wait follows it (FOLLOUP_UI_PORT §11)
    bool told;                   // the outcome of this generation has been shown as a toast: a screen built again after it shows nothing and sounds nothing
    bool after_save = false;     // Record's: the recording was saved a moment ago, so a failure is told as "Saved, no transcript" (FOLLOUP_UI_PORT §14)
};

// The deck the screen draws from: the ideas still to be checked — recordings of the kind Idea that are not a follow-up (the earlier firmware's
// `IsIdeaCandidate`) — and one on show. The counter is `count`.
struct IdeasData {
    bool card;                 // false: the empty page says "No SD card"
    const IdeaItem *items;
    int count;                 // ideas in the deck; 0 shows the empty page
    int shown;                 // the one on show, 0-based; -1 with none
    bool wifi;                 // Wi-Fi is connected: a transcription can be asked for
    bool gemini;               // Gemini is set up and ready: a transcription can be asked for
    TranscribeRequest transcribe;
    bool other_busy;           // another owner's request runs: one runs at a time, so Transcribe waits
                               // (FOLLOUP_UI_PORT §10)
};
inline const IdeaItem &IdeaAt(const IdeasData &data, int index)
{
    return data.items[index];
}

// Vibe check reads this, and Status(), and nothing else: `read`'s deck, the live transcription's link, and the model's request.
const IdeasData &Ideas();
// The writes the screen makes, through LiveIdeas. ShowAnotherIdea (Refresh): a different idea on show; false with fewer than two. DeleteIdea: the
// recording goes and the idea with it. FollowUpIdea: the recording is flagged a follow-up and keeps its kind, and it leaves the deck. Each answers kFailed
// for an unknown id and kNoCard with the card gone, changing nothing.
bool ShowAnotherIdea();
IdeaWrite DeleteIdea(const char *recording_id);
IdeaWrite FollowUpIdea(const char *recording_id);
// StartTranscribe: the request starts through LiveTranscribe's `begin`; false for an unknown idea, one that has its transcript, no Wi-Fi or Gemini,
// or a transcription already in flight (the earlier firmware's guard). FinishTranscribe: the outcome lands, and false when none is in flight.
bool StartTranscribe(const char *recording_id);
bool FinishTranscribe(bool succeeded, TranscribeFailure failure = TranscribeFailure::kGeneric);
// The screen has shown the outcome of the current generation as a toast: once for each outcome, whatever the screen's rebuilds.
void MarkTranscribeTold();
// A session of Vibe check begins: the screen calls it as it is built, so the idea on show reads its words from the
// card again (the earlier firmware's `PrepareForShow`).
void BeginIdeas();
// The live deck (FOLLOUP_UI_PORT §19, Vibe check's deck): Ideas() returns `read`'s deck, and Refresh, Delete and
// Follow up go to the card through `another`, `remove` and `follow_up`. Its Wi-Fi, Gemini and Transcribe are the live
// transcription's (LiveTranscribe), off while none is set.
struct LiveIdeas {
    const IdeasData &(*read)();
    void (*begin)();
    bool (*another)();
    IdeaWrite (*remove)(const char *recording_id);
    IdeaWrite (*follow_up)(const char *recording_id);
};
void SetLiveIdeas(const LiveIdeas *live);

// --- Notes (FOLLOUP_UI_PORT §11) ---------------------------------------------------------------------------------------------------------

// A note's write answers as an idea's does: done, refused for no reason the logic knows, or refused because the card is gone.
using NoteWrite = IdeaWrite;

// Notes is Follow-ups' list of recordings by day, newest first, of the kinds Note and Idea, with `pinned` on those that are also follow-ups (the earlier firmware's
// flag on any recording), and the transcription of one note that has none, in the request Vibe check's transcription uses.
struct NotesData {
    FollowupsData list;
    TranscribeRequest transcribe;
};

// Notes reads this, and Status(), and nothing else: LiveNotes' list and the model's request.
const NotesData &Notes();
// The writes the screen makes, through LiveNotes. SetNoteFollowUp (Follow up, Remove follow-up): the pin is set or cleared and the kind kept; the note stays in
// Notes. DeleteNote: the recording goes, and its day with it when it was the day's last. MakeNoteATodo: the recording's kind becomes To-do, so it leaves Notes
// (the one write that changes a kind). Each answers kFailed for an unknown id and kNoCard with the card gone, changing nothing.
NoteWrite SetNoteFollowUp(const char *recording_id, bool pinned);
NoteWrite DeleteNote(const char *recording_id);
NoteWrite MakeNoteATodo(const char *recording_id);
// The transcription in flight lands. False when none is in flight. MarkNotesTold: the screen has shown the outcome of the
// current generation as a toast, once for each outcome, whatever the screen's rebuilds. `transcribe` is the news Notes
// tells next: an outcome nobody has seen, held when a newer request started on the list, until it is marked, then the
// list's own request (FOLLOUP_UI_PORT §11).
bool FinishNoteTranscription(bool succeeded, TranscribeFailure failure = TranscribeFailure::kGeneric);
void MarkNotesTold();

// --- To-dos (FOLLOUP_UI_PORT §12) ----------------------------------------------------------------------------------------------------------
//
// To-dos is Follow-ups' list of recordings by day, newest first, of the kind To-do (the earlier firmware's `RecordingTag::kTask`, `todos_page_coordinator.cpp`), with
// `checked` whether it is done, the state Follow-ups shows too, and `pinned` the follow-up flag, and the transcription of one to-do that has
// none, in the request Notes' and Vibe check's use.

// A to-do's write answers as a note's does: done, refused for no reason the logic knows, or refused because the card is gone.
using TodoWrite = IdeaWrite;

struct TodosData {
    FollowupsData list;
    TranscribeRequest transcribe;
};

// To-dos reads this, and Status(), and nothing else: LiveTodos' list and the model's request.
const TodosData &Todos();
// The writes the screen makes, through LiveTodos. SetTodoFollowUp (Follow up, Remove follow-up): the pin is set or cleared and the to-do keeps its place.
// SetTodoCompleted (Mark complete, Mark incomplete): `checked` is the box, and the to-do keeps its place. DeleteTodo: the recording goes, and its day with it
// when it was the day's last. Each answers kFailed for an unknown id and kNoCard with the card gone, changing nothing.
TodoWrite SetTodoFollowUp(const char *recording_id, bool pinned);
TodoWrite SetTodoCompleted(const char *recording_id, bool completed);
TodoWrite DeleteTodo(const char *recording_id);
// The transcription in flight lands. False when none is in flight. MarkTodosTold: the screen has shown the outcome of the
// current generation as a toast, once for each outcome, whatever the screen's rebuilds. `transcribe` holds an outcome
// nobody has seen ahead of a newer request, as Notes' does.
bool FinishTodoTranscription(bool succeeded, TranscribeFailure failure = TranscribeFailure::kGeneric);
void MarkTodosTold();

// --- Details (FOLLOUP_UI_PORT §13) ---------------------------------------------------------------------------------------------------------
//
// Details is one recording, opened from Follow-ups', Notes' or To-dos' Open: the date as the title, its header line, the transcript or the empty block, Back and, for audio only,
// Transcribe. The earlier firmware's `DetailsPageCoordinator` reads the recording by id from the archive; here the id is looked up in the live list that holds it.

struct DetailsItem {
    const char *recording_id;
    const char *date;      // the title, as a day's label: "Today", "Yesterday", "Sat 28 Nov", "Wed 26 Nov 2025"; nullptr: the recording has no date, and the title reads "Details"
    const char *time;      // "4:20 PM", or "16:20" on the 24-hour setting; nullptr: the recording has no time, and the line reads "Time not set"
    const char *duration;  // "1 s" to "10 s": a recording is 10 s at most
    const char *words;     // the transcript, trimmed; used when `has_transcript`
    bool has_transcript;   // false: audio only (the earlier firmware's `has_transcript` and a non-empty transcript), with a Transcribe button
    bool pinned;           // a follow-up (the earlier firmware's `follow_up`)
    RecordTag kind;        // drawn as KindWords(kind)
};

struct DetailsData {
    DetailsItem item;
    bool gemini;                 // Gemini is set up and ready (the transcription service's `runtime.ready` and a key): a transcription can be asked for
    // The request, when it is this recording's (idle otherwise, so a wait or an outcome is news only for the recording on show). It is the request of the list the recording was
    // opened from (Notes' or To-dos'), shared with it; Follow-ups' recordings have Details' own.
    TranscribeRequest transcribe;
    bool other_busy;             // a request for another recording runs: one runs at a time, so Transcribe waits (the earlier firmware's `request_in_flight`)
};

// Details reads this, and Status(), and nothing else: the recording the last Open copied, and its request. Before any Open, an empty recording.
const DetailsData &Details();
// Open: the recording `recording_id` as the live list that holds it has it (Follow-ups', Notes' or To-dos'), its date the label of the day it stands in,
// copied so a list read again under it changes nothing; a recording that is being transcribed there is being transcribed here. False, and nothing changes,
// when no list holds the id.
bool OpenDetails(const char *recording_id);
// The list a live recording is opened from, which a recording in more than one list cannot tell: Notes and To-dos say so just before they push `details`, and the next OpenDetails
// takes it, so a transcription Details starts there is that list's request, its wait and its outcome told on the list in the list's words (FOLLOUP_UI_PORT §13). Any other push —
// Follow-ups', a test's — leaves it kNone: Details' own request. A request already running for the recording is the one Details follows, whichever owner holds it.
enum class DetailsFrom : uint8_t { kNone, kNotes, kTodos };
void OpenDetailsFrom(DetailsFrom from);
// Transcribe: the request starts through LiveTranscribe's `begin` (the generation up one); false for a recording with its transcript, no Gemini, or a
// request already in flight (the earlier firmware's guard, `BeginArchivedTranscription` and `transcription_service` `request_in_flight`). The request is the list's own where the list has
// one (Notes', To-dos'), so a transcription that runs survives Back and a new Open, and the list follows it. FinishDetailsTranscription: the outcome lands, and false when none is in
// flight. MarkDetailsTold: the screen has shown the outcome of the current generation as a toast, once for each outcome, whatever the screen's rebuilds and whichever screen of the
// request showed it.
bool StartDetailsTranscription();
bool FinishDetailsTranscription(bool succeeded, TranscribeFailure failure = TranscribeFailure::kGeneric);
void MarkDetailsTold();

// --- Record (FOLLOUP_UI_PORT §14) ----------------------------------------------------------------------------------------------------------
//
// Holding OK records over any screen. The earlier firmware's `recording_session_service` has phases idle, armed, recording, awaiting the tag, saving, transcribing and done; the
// port keeps those a person can tell apart: idle, recording (the hold), choosing (the "Save recording as" sheet), saving (the write) — and a transcription after a save is the
// request of the list the recording went to (Notes' or To-dos'), so the one-at-a-time guard of Notes, To-dos, Vibe check and Details sees it.

enum class RecordPhase : uint8_t { kIdle, kRecording, kChoosing, kSaving };

struct RecordData {
    RecordPhase phase;
    bool card;             // the SD card is in: recording cannot happen without it
    bool gemini;           // Gemini is ready: a saved recording is transcribed
    RecordTag tag;         // the kind chosen, while saving
    int8_t seconds;        // the clip's length, 1 to 10, while choosing or saving
};

// Record reads this, and Status(), and nothing else: the model's step, with the card from LiveRecord and Gemini from LiveTranscribe.
const RecordData &Record();

// The hold began. kNotNow: nothing happens — no card, or a recording, a choice, a save or a transcription still under way (the earlier firmware's `EvaluateBlockedReason`,
// without the lock screen and the storage's busy flag, which this build has no stand-in for). kFailed: the recorder cannot start; the phase stays idle.
// kMicOff: Settings' Mic is off, so nothing records until it is on again (FOLLOUP_UI_PORT §20).
enum class RecordStart : uint8_t { kStarted, kNotNow, kFailed, kMicOff };
RecordStart StartRecording();
// The hold ended, or hit the clip's cap, after `held_ms` (at most kMaxRecordingMs, 10 s): the clip is checked as the earlier firmware's `ValidateClip` does.
// kChoose: the sheet opens. kTooShort and kNoSpeech: the clip is thrown away and the phase is idle. kNotRecording: no change.
enum class RecordStop : uint8_t { kNotRecording, kChoose, kTooShort, kNoSpeech };
RecordStop StopRecording(int32_t held_ms);
// Discard: no confirm; the clip is thrown away and the phase is idle. False when no clip was waiting.
bool DiscardRecording();
// A row of the sheet: the clip is being written, the phase kSaving. False when no clip was waiting.
bool SaveRecording(RecordTag tag);
// The write lands. Saved: the recording is on the card, and its row reaches its list — a note or an idea Notes', a to-do To-dos' — with the lists' next
// listing; the phase is idle. When the session started its transcription with the save, that list's request starts (`after_save`). Failed: the
// recording is not kept and the phase is idle. kNone: no save was under way.
enum class RecordSaved : uint8_t { kNone, kSaved, kTranscribing, kFailed };
RecordSaved FinishRecordSave(bool succeeded);
// The saved recording's transcription lands: Notes' or To-dos' request, whichever holds it. False when none is running.
bool FinishRecordTranscription(bool succeeded, TranscribeFailure failure = TranscribeFailure::kGeneric);
// A transcription runs: Notes', To-dos', Details' own or Vibe check's request, or the service's own. A recording cannot start while one does (the earlier firmware's single
// `request_in_flight`).
bool TranscriptionRunning();
// The request of the recording that was saved last — Notes' or To-dos' — and its `told`: for the news a screen tells; nullptr while none was started.
// MarkRecordTold marks that request alone: an outcome the list holds ahead of it waits for the list.
const TranscribeRequest *RecordTranscription();
void MarkRecordTold();
// The most recent save's recording id, and the tag it was stored with (a to-do is `kTask`): nullptr before the first.
const char *LastSavedRecording();
RecordTag LastSavedTag();
// The live recorder (FOLLOUP_UI_PORT §19, slice 3): Record() takes the card from `card` and Gemini from the live transcription (LiveTranscribe), and the
// steps go through the ported recording session. `start` arms the capture and starts the clip; `stop` ends it and
// answers what the clip's check found, with the clip's length in seconds; `discard` throws it away; `save` writes it
// once the wait is on the glass and lands the outcome through record::LandSave. FinishRecordSave then takes the
// outcome, `saved_id` the recording's id; the saved row reaches its list with the lists' next listing, not here.
struct LiveRecord {
    bool (*card)();
    RecordStart (*start)(bool transcription_running);
    RecordStop (*stop)(int8_t *seconds);
    void (*discard)();
    void (*save)(RecordTag tag);
    const char *(*saved_id)();
};
void SetLiveRecord(const LiveRecord *live);

// The live transcription (FOLLOUP_UI_PORT §19, slice 5): Vibe check's, Details' and Record's Wi-Fi and Gemini are `link`'s; Vibe check's and Details'
// Transcribe start the ported session's BeginArchivedTranscription through `begin`, false when it did not start; a
// save tells through `after_save` that its transcription started; and `running` is the transcription service's
// request in flight. Each request keeps its owner — Vibe check's, Notes' or To-dos' after a save or an Open from
// them, or Details' own — and its outcome lands through the owner's Finish*. Details is told the transcript by the
// live lists.
struct LiveTranscribe {
    void (*link)(bool *wifi, bool *gemini);
    bool (*begin)(const char *recording_id);
    bool (*after_save)();
    bool (*running)();
};
void SetLiveTranscribe(const LiveTranscribe *live);
// Whose request runs: Vibe check's, Notes' or To-dos' (a save's, or one Details opened from those lists), or Details'
// own. One at a time, so the first found is the one; kNone when none runs.
enum class TranscribeOwner : uint8_t { kNone, kIdeas, kNotes, kTodos, kDetails };
TranscribeOwner RunningTranscription();

// --- Settings (FOLLOUP_UI_PORT §15) ------------------------------------------------------------------------------------------------------------
//
// Settings is the earlier firmware's page on the kit: the Wi-Fi and Access point toggles (`wifi_service`'s `SetWifiEnabled` and `SetAccessPointEnabled`), the SD card's status and
// Format SD (`storage_service`) and the Setup guide. The radio and the access point are LiveWifi's and the card LiveSettings'; the access point is Byte 90's, WPA2 with a
// password made per board, shown under the row while it is on (the person, 2026-12-24).

// Where a format stands, and why one failed: for no reason the logic knows, or because the card was taken out after the person confirmed.
enum class FormatPhase : uint8_t { kIdle, kStarted, kSucceeded, kFailed };
enum class FormatFailure : uint8_t { kGeneric, kNoCard };

struct FormatRequest {
    FormatPhase phase;
    FormatFailure failure;   // when the phase is kFailed
    uint32_t generation;     // bumps at each start and each outcome: a screen shows the news once a change
    bool told;               // the outcome of this generation has been shown as a toast: a screen built again after it shows nothing and sounds nothing
    uint16_t wait_seconds = 0;  // while started: the wait's estimate from the card's size (live_rules::FormatWaitSeconds), set once at the start
};

// The Gemini key's news, told on Settings as a Toast (the person, 2026-12-26): the key stored ("Gemini key saved"), erased ("Gemini key deleted") or turned away by Google
// ("Gemini didn’t accept the key…", for a 400, 401 or 403 alone). Raised by live_gemini on LVGL's task, one record, the latest: a saved or deleted is told only while Settings is on top,
// held there while something holds it (a toast standing on it, the lock screen's news, the unlock sound, a press still at work; FOLLOUP_UI_PORT §19, What holds the key's news),
// and dropped otherwise; a refusal is held until Settings is on top. `told`: Settings has shown this generation's news (or it was dropped).
enum class KeyNewsKind : uint8_t { kNone, kSaved, kDeleted, kRefused };

struct KeyNews {
    KeyNewsKind kind;
    uint32_t generation;  // bumps at each news
    bool told;
};

// Archive (APP_ARCHITECTURE §12): where one stands, and how the last ended. kMoving from the yes in "Archive
// recordings?" to the outcome; kNothing none was left to move, kNoCard the card taken out part way, kStopped some moved
// and not the rest, kFailed none moved.
enum class ArchivePhase : uint8_t { kIdle, kMoving, kDone, kNothing, kNoCard, kStopped, kFailed };

struct ArchiveRequest {
    ArchivePhase phase;
    bool told;             // the outcome of this generation has been shown as a toast
    uint16_t moved, total;  // how many have moved, of how many
    uint32_t generation;   // bumps at the start, at each step of the count and at the outcome
};

// Scan files (APP_ARCHITECTURE §12): every recording on the card read again, and the lists made to match it. kStarting
// from the press until the scan's task has started, kScanning from then to the outcome: kDone, the lists match the
// card; kNone, it holds no recording; kStopped; kPulled, the card gone; kFailed. In every outcome but the first two
// the lists are as they were.
enum class FileScanPhase : uint8_t { kIdle, kStarting, kScanning, kDone, kNone, kStopped, kPulled, kFailed };

struct FileScanRequest {
    FileScanPhase phase;
    bool told;                 // the outcome of this generation has been shown as a toast
    uint16_t read, total;      // the recordings gone through, of how many; total 0 until that is known
    uint16_t found, unread;    // at kDone: the lists' recordings, and those the card would not read
    uint32_t generation;       // bumps at the press, as the wait shows, at each step of its count and at the outcome
};

struct SettingsData {
    bool wifi;                  // the Wi-Fi toggle (`s_wifi_enabled`)
    bool access_point;          // the Access point toggle (`s_access_point_mode`)
    const char *ap_name;        // the access point's network: the prefix "Followup", a hyphen and the last three bytes of the board's MAC in upper case
    const char *ap_address;     // the setup page's address, `ap_url` less "http://"
    const char *ap_password;    // the access point's password while it is on, else "": shown in clear, a written exception to SECRETS §3 (the person, 2026-12-24)
    bool card;                  // the SD card is in
    const char *free_words;     // "28.4 GB free": the old's `%.1f GB free`, or MB, KB and B; used only with a card
    int8_t used_percent;        // the bar's fill, 0 to 100; 0 with no card
    FormatRequest format;
    KeyNews key = {KeyNewsKind::kNone, 0, true};  // the Gemini key's latest news, from live_gemini
    ArchiveRequest archive = {ArchivePhase::kIdle, false, 0, 0, 0};
    FileScanRequest scan = {FileScanPhase::kIdle, false, 0, 0, 0, 0, 0};
};

// Settings reads this, and Status(), and nothing else: the radio and the access point from LiveWifi, the card and the format's request from LiveSettings.
const SettingsData &Settings();
// The writes the screen makes, as the earlier firmware's `wifi_service` has them: turning the access point on turns Wi-Fi on, and turning Wi-Fi off turns the access point off.
void SetWifi(bool on);
void SetAccessPoint(bool on);
// Format SD, once the person confirmed: the card is asked through LiveSettings' `start_format`. False with no card or a format already running (a press with no card is told on
// the screen, and never starts one). MarkFormatTold: the screen has shown the outcome of the current generation as a toast, once for each outcome, whatever the screen's rebuilds.
bool StartFormat();
void MarkFormatTold();
// A format runs: from the yes in "Format SD card?" until the card's outcome lands, however long, or until one whose card was never asked is given up
// as failed past its bound. Meanwhile nothing leaves Settings, covers it, locks the Sticky or sleeps it ("This should not be possible during a SD
// format", the person, 2026-12-28; FOLLOUP_UI_PORT §19, Settings' storage and Format SD): every press is dropped (lvgl_display::HoldInput), and what no
// press starts asks NothingResponds, below. Under the display's lock.
bool Formatting();
// An Archive runs: from the yes in "Archive recordings?" until its outcome, every press is dropped as for a format.
// Under the display's lock.
bool Archiving();
// A Scan files runs, from the press to its outcome. Every press is dropped but Stop's, once "Stop" is on the glass
// (DESIGN → Focus and input). Under the display's lock.
bool FileScanning();
// Nothing responds: a format, an Archive or a Scan files runs, the last but for its Stop. What no press starts — the
// wake word, a recording, the bench's `route`, auto-sleep and the bench's `sleep now` — asks this, as the threshold
// toast does. Under the display's lock.
bool NothingResponds();
// Why Scan files cannot start now, or kNone when it can: no card, or a recording transcribing. A card being checked is
// no refusal: the scan waits for the check to end (APP_ARCHITECTURE §12). On LVGL's task.
enum class FileScanRefusal : uint8_t { kNone, kNoCard, kTranscribing };
FileScanRefusal CheckFileScan();
// Scan files: started once the press's frame is on the glass, through LiveSettings' `start_scan`. False when it did
// not.
bool StartFileScan();
// Stop: the scan ends once the recording it reads is read, and its outcome follows.
void StopFileScan();
// The wait's first second is over: the request takes the counts as they now are, for the wait to show. False when there
// is no wait to show: the scan has ended, or has not started.
bool ShowFileScan();
// The screen has shown the outcome as a toast.
void MarkFileScanTold();
// Why Archive cannot run now, or kNone when it can, with `count` the recordings it would move: no card, a card whose
// recordings are not known, which is then asked to be checked, a transcription running, or nothing past the newest 100
// to move (APP_ARCHITECTURE §12). On LVGL's task.
enum class ArchiveRefusal : uint8_t { kNone, kNoCard, kUnchecked, kTranscribing, kNothing };
ArchiveRefusal CheckArchive(int *count);
// Archive, once the person confirmed `count`: the moves begin once the wait is on the glass, through LiveSettings'
// `start_archive`. False when it did not start. MarkArchiveTold: the screen has shown the outcome as a toast.
bool StartArchive(int count);
void MarkArchiveTold();
// For the threshold toast: how many Archive would move, -1 while that is not known, and the last mark told, which is
// kept through restarts (archive_rules.h).
int ArchivableCount();
int ArchiveToldMark();
void KeepArchiveToldMark(int mark);
// The card in holds recordings the lists lack, since the Sticky has never listed it, and the person has not been told:
// only Scan files brings them in. MarkUnseenCardTold: the card has been told of, once a card, kept through restarts
// (unseen_card.h). On LVGL's task.
bool UnseenCard();
void MarkUnseenCardTold();
// The screen has shown the key's current news as a toast, or it was dropped: `told`, once for each news, whatever the screen's rebuilds.
void MarkKeyTold();
// The live card (FOLLOUP_UI_PORT §19, Settings' storage and Format SD): Settings() takes the card, its free words, the
// bar's fill and the format's request from `storage`; StartFormat asks the card through `start_format` and
// MarkFormatTold goes to `told`. The card's worker sends the outcome.
struct LiveSettings {
    void (*storage)(SettingsData *data);  // fills card, free_words, used_percent, format and the key's news
    bool (*start_format)();
    void (*told)();
    void (*key_told)() = nullptr;  // MarkKeyTold goes here
    // Archive (APP_ARCHITECTURE §12): `archivable_now` counts for CheckArchive, `start_archive` and `archive_told` are
    // StartArchive's and MarkArchiveTold's, `archivable`, `told_mark` and `keep_mark` the threshold toast's.
    int (*archivable_now)() = nullptr;
    bool (*start_archive)(int count) = nullptr;
    void (*archive_told)() = nullptr;
    int (*archivable)() = nullptr;
    int (*told_mark)() = nullptr;
    void (*keep_mark)(int mark) = nullptr;
    // Scan files: StartFileScan's, StopFileScan's, ShowFileScan's and MarkFileScanTold's.
    bool (*start_scan)() = nullptr;
    void (*stop_scan)() = nullptr;
    bool (*show_scan)() = nullptr;
    void (*scan_told)() = nullptr;
    // UnseenCard's and MarkUnseenCardTold's.
    bool (*unseen_card)() = nullptr;
    void (*unseen_told)() = nullptr;
};
void SetLiveSettings(const LiveSettings *live);

// --- Voice (FOLLOUP_UI_PORT §20) -------------------------------------------------------------------------------------------------------------
//
// Settings' Mic and Wake word, and the wake word's listener. Mic off refuses every recording, a hold and the phrase alike, and stops the listener; Wake word
// off stops the listener alone. Both are kept through restarts; a new Sticky has both on (the person, 2026-12-26).

struct VoiceData {
    bool mic;        // Mic: the microphone may record
    bool wake_word;  // Wake word: "Hey Sticky" starts a recording while the Sticky can listen; kept while Mic is off, and acts only with it on
};
const VoiceData &Voice();
// The writes Settings makes: each is kept at once, and acts only once it is kept. False when the write was refused: the
// setting stays as it was, and Settings flips the switch back and says so (FOLLOUP_UI_PORT §20).
bool SetMic(bool on);
bool SetWakeWord(bool on);
// The two settings the live voice keeps, each under its own key.
enum class VoiceSetting : uint8_t { kMic, kWakeWord };
// The live voice: `load` fills the settings kept at the last write; `store` keeps one setting under its own key, and
// answers false when the write was refused, leaving the kept value as it was; `listen` asks the listener to listen
// (true) or to stop (false),
// and answers false when it cannot start — no memory; `heard` is true once for each time the phrase was heard; `swing` is the microphone's last
// block's swing about its mean in raw samples, which a hands-free recording's pause is read from (record_rules::Pause); `release` asks the listener to stop
// and returns once it has let the microphone go, for a recording about to take it (FOLLOUP_UI_PORT §20).
struct LiveVoice {
    void (*load)(VoiceData *data);
    bool (*store)(VoiceSetting which, bool on);
    bool (*listen)(bool want);
    bool (*heard)();
    uint16_t (*swing)();
    void (*release)();
};
void SetLiveVoice(const LiveVoice *live);
// The listener asked to listen or to stop (false when it cannot start, or with no live voice); the phrase heard since the last ask; the microphone's swing;
// the listener stopped and the microphone free of it.
bool ListenForWakeWord(bool want);
bool TakeWakeWord();
uint16_t MicSwing();
void ReleaseWakeWordMic();

// --- Wi-Fi (FOLLOUP_UI_PORT §16) ---------------------------------------------------------------------------------------------------------------
//
// The Wi-Fi screen is the earlier firmware's page on the kit: the scan's networks (`wifi_service`'s `GetScanSnapshot`), the one in use (`GetUiState`), `StartNetworkScan`,
// `ConnectToNetwork` and `DisconnectFromNetwork`. The radio is Settings' Wi-Fi toggle: one state, so a toggle there shows here and the bar follows both.

// A network in range: its name, whether it needs a password, and its signal as 0 to 3 bars.
struct WifiNetwork {
    const char *ssid;
    bool secured;
    int8_t signal;
};

enum class ScanPhase : uint8_t { kRunning, kDone, kFailed };
enum class ConnectPhase : uint8_t { kIdle, kStarted, kSucceeded, kFailed };

struct ConnectRequest {
    ConnectPhase phase;
    ConnectFailure failure;  // when the phase is kFailed
    const char *ssid;        // the network the request is for
    uint32_t generation;     // bumps at each start and each outcome: a screen shows the news once a change
    bool told;               // the outcome of this generation has been shown as a toast: a screen built again after it shows nothing and sounds nothing
};

// The network the last Disconnect or Forget left, for its toast: told once for each generation.
struct DisconnectNews {
    const char *ssid;
    uint32_t generation;  // 0: nothing has been disconnected
    bool told;
    bool forgot;          // the leave was a Forget: its password went too, and the list says so instead
};

inline constexpr int kMaxListedNetworks = 10;

struct WifiData {
    bool wifi;                    // the radio is on: Settings' toggle. Off lists nothing
    ScanPhase scan;
    const WifiNetwork *networks;  // what the page lists, in order: the scan's, then the one in use when the scan missed it
    int count;
    int in_use;                   // the index of the network that is joined, or -1
    uint32_t revision;            // bumps whenever the list changes, so a screen builds its rows again only then
    ConnectRequest connect;
    DisconnectNews disconnect;
    const char *ip_address;       // the network in use's address and subnet mask, dotted; "" when none is in use
    const char *netmask;
};

// The Wi-Fi screen reads this, and Status(), and nothing else: LiveWifi's networks, join and leave. Off, with nothing listed, until LiveWifi is set.
const WifiData &Wifi();
// Scan: the list empties but for the network in use and the scan runs (phase kRunning); false with Wi-Fi off or a scan already running.
bool StartScan();
// Join `ssid`, with `password` for a secured one (the model keeps none: the logic hands it to the service and wipes it): the network in use is dropped and the request
// starts. False with Wi-Fi off, no such network listed or a join already running. The service sends the outcome.
bool StartConnect(const char *ssid, const char *password);
// Leaves the network in use, and notes it for the toast; false when none is in use.
bool Disconnect();
// Forgets `ssid`: its saved password goes first (`ForgetSavedNetwork`), so Connect asks for one again, then it is left
// when it is in use; a network that dropped is still forgotten, with the radio off too. Noted for the toast as a
// Forget, one news. False when the erase failed or the service refused the leave. One the Sticky neither joined nor
// keeps has nothing to forget, and is told as forgotten. The network details page's Forget (FOLLOUP_UI_PORT §16).
bool Forget(const char *ssid);
// The screen has shown the outcome of the current join, or the current disconnect, as a toast.
void MarkConnectTold();
void MarkDisconnectTold();
// Whether `ssid` is the network the logic keeps a password for, so Connect with none typed joins it with that password,
// and asks for one otherwise (the person, 2026-12-22). A saved password refused since asks again, as for a network not
// saved ("Keyboard after refusal").
bool WifiSaved(const char *ssid);
// The Wi-Fi screen opened: the earlier firmware scanned each time its page opened.
void WifiOpened();
// The live Wi-Fi (FOLLOUP_UI_PORT §19, slice 4): Wifi() is `read`'s, and Settings()' Wi-Fi toggle `radio`'s; the
// screen's scan, join, Disconnect and told marks, WifiSaved, WifiOpened and Settings' SetWifi go to it.
// `access_point` fills Settings()' access point: its toggle, its name from the board's MAC, its setup address and, while
// it is on, its password; `set_access_point` is the toggle's write. The service sends the scan's and the join's outcomes.
struct LiveWifi {
    const WifiData &(*read)();
    bool (*radio)();
    void (*set_radio)(bool on);
    bool (*scan)();
    bool (*connect)(const char *ssid, const char *password);
    bool (*disconnect)();
    bool (*forget)(const char *ssid);
    void (*connect_told)();
    void (*disconnect_told)();
    bool (*saved)(const char *ssid);
    void (*access_point)(SettingsData *data);  // fills access_point, ap_name, ap_address and ap_password
    void (*set_access_point)(bool on);
};
void SetLiveWifi(const LiveWifi *live);

// --- Time (FOLLOUP_UI_PORT §17) ----------------------------------------------------------------------------------------------------------------
//
// The Time screen is the earlier firmware's page on the kit: a time zone, the rollers' hour, minute, AM or PM, month, day and year, Save (`timezone_service`'s `ListTimezones`, `GetSnapshot`,
// `ApplySettingsPatch`), and Sync beside it (`SyncNow`; the person, 2026-12-25). The zone and the clock are LiveClock's, the connection LiveWifi's; the model holds a save's and a sync's request.

inline constexpr int kTimeZoneCount = 15;
// The zones the dropdown lists, in the earlier firmware's order, the names `time_strings2.md` gives, in the language shown at the call: ask again
// after a change. Each name lives in flash for good.
const char *const *TimeZoneNames();

// The clock as the rollers show it, the 12-hour way: the hour is 1 to 12, 12 AM being just past midnight.
struct TimeClock {
    int16_t year;
    int8_t month, day;
    int8_t hour;
    int8_t minute;
    bool pm;
};

// Where a save or a sync stands. A save lands at once, so it is never kStarted; a sync is kStarted while the network is asked, and kOffline when Sync was
// pressed with no network joined, which lands at once and changes nothing.
enum class TimePhase : uint8_t { kIdle, kStarted, kSucceeded, kFailed, kOffline };

struct TimeRequest {
    TimePhase phase;
    uint32_t generation;  // bumps at each start and each outcome: a screen shows the news once a change
    bool told;            // the outcome of this generation has been shown as a toast: a screen built again after it shows nothing and sounds nothing
};

struct TimeData {
    int8_t zone;               // the zone the service holds: an index into TimeZoneNames()
    bool clock_set;            // false: the clock was never set, the bar says --:-- and the rollers start on 12:00 AM, 01/01/2020 (`clock` holds those)
    TimeClock clock;           // the device's clock
    uint32_t clock_revision;   // the person's Sync landed the network's time: the open rollers follow, unless edited
    bool connected;            // Wi-Fi is connected: the radio is on and a network is joined (the shared state Settings' toggle and the Wi-Fi screen keep)
    TimeRequest save;          // Save: the zone and the rollers' time
    TimeRequest sync;          // Sync: the network's time
    uint32_t page_revision;    // the setup page set the zone or the clock: the field and the rollers follow it
};

// Time reads this, and Status(), and nothing else: LiveClock's zone and clock, LiveWifi's connection, and the model's save and sync.
const TimeData &Time();
// Save, as the earlier firmware's `ApplySettingsPatch` with no network does, on Wi-Fi too: the zone is kept first, keeping the wall clock, and the save lands at once, as done
// or failed (a refused zone keeps nothing; a refused clock keeps the zone). The rollers' time becomes the clock only when `time_edited`, a date or time roller kept a change
// since the last Save, or when the clock was never set; a Save of the zone alone leaves a set clock as it runs (the person, 2026-12-21: "Write only if edited"). A time
// written overrides the network until Sync (the person, 2026-12-25). A `zone` outside the list, -1 when none was picked on Time, writes no zone, so a zone the setup page
// set while Time stood open is never written back (the person, 2026-12-27: "Write only a picked zone"). False, and nothing changes, while a sync is running or before
// LiveClock is set.
bool SaveTime(int zone, const TimeClock &rollers, bool time_edited);
// Sync: with Wi-Fi connected the zone is kept, keeping the wall clock, and the network is asked for the time (phase kStarted); a zone not kept, or a sync that cannot start,
// is the sync's failure. With none it lands at once as kOffline and keeps nothing. The rollers' time is never used. A `zone` outside the list writes no zone, as for Save.
// False, and nothing changes, while a sync is running or before LiveClock is set.
bool SyncTime(int zone);
// The live clock (FOLLOUP_UI_PORT §19, slice 2): Time() reads the clock through `read` and the zone through `zone`;
// Save and Sync keep the zone through `write_zone`, which leaves the wall clock as it reads; Save writes the rollers'
// time through `write` when a roller was edited, and Sync asks the network through `sync`.
struct LiveClock {
    bool (*read)(TimeClock *out);           // false while the clock is not set
    bool (*write)(const TimeClock &clock);  // false when the clock refused it
    int (*zone)();                          // the applied zone: an index into TimeZoneNames()
    bool (*write_zone)(int zone);           // false when the zone was not kept
    bool (*sync)();                         // asks the network for the time; false when no sync could start
};
void SetLiveClock(const LiveClock *clock);
// The live clock's sync ended (LiveClock::sync's, or a join's): `asked` lands the outcome of the sync Sync started,
// and a sync that `succeeded` moves the bars to the clock, the rollers only when `asked` (FOLLOUP_UI_PORT §17). True
// when Time's data changed. With the live
// clock on only; under the display's lock.
bool LandNetworkTime(bool succeeded, bool asked);
// The setup page set the zone, the clock or both (FOLLOUP_UI_PORT §17, What follows the setup page): Time's zone field
// and rollers follow it, each unless the person edited it. No save's or sync's outcome lands. Under the display's lock.
void LandPageTime();
// The screen has shown the outcome of the current save, or the current sync, as a toast.
void MarkTimeSaveTold();
void MarkTimeSyncTold();

// --- Welcome (FOLLOUP_UI_PORT §18) -------------------------------------------------------------------------------------------------------------
//
// Welcome is the earlier firmware's onboarding carousel on the kit: six cards, shown at the first run until they were finished or skipped (the flag the old keeps in NVS, `app_state/onboarded`,
// read by `OnboardingViewed` and written by `MarkOnboardingViewed`) and again from Settings' Setup guide, which leaves the flag alone (`s_onboarding_from_settings`). The model holds the flag
// as the live model read it from NVS (`LiveWelcome`), how Welcome was opened and the card it starts on.

struct WelcomeData {
    bool seen;           // the first-run flag: onboarding was finished or skipped at the first run. False until LiveWelcome is set, as the old's failed read is a first run
    bool from_settings;  // Welcome was opened by Settings' Setup guide: leaving returns to Settings and the flag is untouched
    int8_t card;         // the card the screen starts on, 0 to 5
};

// Welcome reads this, and Status(), and nothing else.
const WelcomeData &Welcome();
// Welcome is about to open, on its first card: from Settings' Setup guide (`from_settings`) or at the first run. The flag is not touched.
void OpenWelcome(bool from_settings);
// Finishing or skipping Welcome at the first run: the flag is set through LiveWelcome's `mark_seen`, as `MarkOnboardingViewed` sets it. Opened from Settings it changes nothing.
void MarkWelcomeSeen();
// The live first-run flag (FOLLOUP_UI_PORT §19, slice 6 part 1): Welcome()'s flag is `seen`'s, and MarkWelcomeSeen at
// the first run calls `mark_seen`, which keeps it in NVS. How Welcome opened and its card are the model's.
struct LiveWelcome {
    bool (*seen)();
    void (*mark_seen)();
};
void SetLiveWelcome(const LiveWelcome *live);

}  // namespace folloup
