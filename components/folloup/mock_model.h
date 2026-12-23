// The model Home shows, mocked: what the original firmware's logic will give once it is ported, held here so the screens are built and
// shown first (FOLLOUP_UI_PORT §4). The logic replaces this file's data; the screens read only what is declared
// here, so a screen never changes when it does.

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

// The variants the glass is shown in: P1 populated, P2 partial (no to-dos yet), P3 the extremes (the date unset, 12 of 128 done,
// counts at 99 and 128, a two-line greeting), E empty (the first-capture banner), N no card.
enum class Variant : uint8_t { kP1, kP2, kP3, kE, kN };

const HomeData &Home();
// The device status in the bar: B1 normal, B2 low and offline, B3 charging on phone setup, B4 unset, B5 widest. Each variant has its own
// (P1 B1, P2 B2, P3 B4, E B3, N B1); UseStatus sets one by hand, for B5, which no variant has.
const widgets::DeviceStatus &Status();
// The power-off dialog's Ok was chosen (`true`): from then on Status() carries the bar's power mark, whatever it is drawn from, until the board
// turns off; `false` only when the leaving fell through and the board still runs (FOLLOUP_UI_PORT §19).
void MarkPoweringOff(bool on);
// Auto-sleep has put the panel to sleep (`true`): Status() carries the bar's sleep mark until the wake (FOLLOUP_UI_PORT §19).
void MarkAsleep(bool on);
void Use(Variant variant);
enum class Bar : uint8_t { kB1, kB2, kB3, kB4, kB5 };
void UseStatus(Bar bar);

// --- The live data (FOLLOUP_UI_PORT §19) -----------------------------------------------------------------------------
// The ported logic's data, which Home() and Status() return once set: live_model sets it at boot on the device, slice
// by slice. The host never sets it, so its frames draw the mock's variants. The pointers outlive the screens
// (live_model's statics).
void SetLive(const HomeData *home, const widgets::DeviceStatus *status);
bool HasLive();
// A `mock` word on the board shows the mock's variants until `mock live` or the next boot.
void ForceMock(bool forced);
bool MockForced();

// --- Follow-ups (FOLLOUP_UI_PORT §4) --------------------------------------------------------------------------------------------------

// What a recording's line under its header says: its transcript, that it is being transcribed, or that it has none.
enum class FollowupBody : uint8_t { kTranscript, kTranscribing, kNone };

// The pointers first and the small fields together after them, so an item is 24 bytes and not 32.
struct FollowupItem {
    const char *recording_id;  // for Open, Mark complete and Delete; never drawn
    const char *time;          // the caller formats it in the person's 12 or 24-hour setting: "9:15 AM"
    const char *duration;      // "1 s" to "10 s": a recording runs 10 s at most (the earlier firmware's `kMaxRecordingMs`)
    const char *tag;           // the recording's kind: "To-do", "Idea", "Note"
    const char *words;         // the transcript, whole; the screen cuts it (body == kTranscript)
    bool audio_only;           // the audio glyph until a transcript arrives (and when none will)
    FollowupBody body;
    bool checked;              // the box ticked, the row kept in its place: Follow-ups' completed (the earlier firmware's `follow_up_completed`), To-dos' done (its `completed`); Notes has no box
    bool pinned = false;       // Notes' and To-dos' rows only (FOLLOUP_UI_PORT §11, §12): the recording is also a follow-up, so its pin shows; every Follow-ups row is one and Follow-ups ignores it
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

// The variants the glass is shown in: F1 populated (12 recordings over four days, three pages, two completed), F2 empty, F3 no card, F4 the
// extremes (the widest header line, a completed row, "Transcribing…", a day of another year), F5 Delete refused, F6 Mark complete and Mark incomplete refused, F7 the card
// gone (Delete, Mark complete and Mark incomplete each refused for it). F5 to F7 show F1's list.
enum class FollowupsVariant : uint8_t { kF1, kF2, kF3, kF4, kF5, kF6, kF7 };
using FollowupWrite = IdeaWrite;

// Follow-ups reads this, and Status(), and nothing else, so the ported logic replaces the data and no screen changes. It is a working
// copy of the variant, so the two changes the screen makes — a recording completed or not, a recording deleted — show in it.
const FollowupsData &Followups();
void Use(FollowupsVariant variant);
// Mark complete and Mark incomplete: `checked` is the box. Answers as Notes' and To-dos' writes do: kFailed for an unknown id, a variant may refuse (F6, F7), changing nothing.
FollowupWrite SetFollowupCompleted(const char *recording_id, bool completed);
// Delete: the recording goes, and its day with it when it was the day's last. Answers as above (F5, F7 refuse).
FollowupWrite DeleteFollowup(const char *recording_id);
// The live list (FOLLOUP_UI_PORT §19, slice 1's lists): once live_model sets it on the device, and while no `mock` word
// forces the mock, Followups() returns `read`'s list, and Mark complete, Mark incomplete and Delete write the card
// through `set_completed` and `remove`, which change the list in place and answer kNoCard with no card. Details opened
// from it copies the recording, so a list read again under it changes nothing there. The host never sets it.
struct LiveFollowups {
    const FollowupsData &(*read)();
    FollowupWrite (*set_completed)(const char *recording_id, bool completed);
    FollowupWrite (*remove)(const char *recording_id);
};
void SetLiveFollowups(const LiveFollowups *live);
// Notes' and To-dos' live lists, the same way: once live_model sets them, Notes() and Todos() read `read`'s list, with
// the request a save started (LiveTranscribe), and their writes go to the card. Each answers as the mock's do.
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
    bool repeat;              // `items` is one follow-up that stands for all `count` of them (S6), so they cost no memory
};
// The follow-up at `index` of `data`, 0-based.
inline const StickyItem &StickyAt(const StickyData &data, int index)
{
    return data.items[data.repeat ? 0 : index];
}

// S1 five follow-ups, S2 one, S3 none, S4 no card, S5 a long transcript on the second (three pages), S6 the extremes (99, the widest date,
// time and length). Every duration is 1 to 10 s.
enum class StickyVariant : uint8_t { kS1, kS2, kS3, kS4, kS5, kS6 };
// The variant's data; on the device, once live_model sets LiveSticky and while no `mock` word forces the mock,
// `read`'s (FOLLOUP_UI_PORT §19, the Sticky's follow-ups), built anew at each call and good until the next: the card
// calls it once, as it opens, and never while one is up.
const StickyData &Sticky();
void Use(StickyVariant variant);
struct LiveSticky {
    const StickyData &(*read)();
};
void SetLiveSticky(const LiveSticky *live);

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

// U1 populated, the notes' summary of four pages at 26 px; U2 one page each; U3 empty; U4 no Gemini; U5 no card; U6 waiting, a request for the notes' started; U7 done,
// the notes' new summary in; U8 failed; U9 the extremes (the widest status bar, the longest summaries, the widest failure); U10 no Wi-Fi; U11 nothing to
// summarize (no notes and no to-dos to feed one); U12 a summary showing and Wi-Fi lost, U13 a summary showing and Gemini lost, U14 a summary showing and nothing
// to feed one (Summarize stays enabled and a press shows the cause as an error toast).
enum class SummaryVariant : uint8_t { kU1, kU2, kU3, kU4, kU5, kU6, kU7, kU8, kU9, kU10, kU11, kU12, kU13, kU14 };

// Summary reads this, and Status(), and nothing else, so the ported logic replaces the data and no screen changes. It is a working copy of the variant, so
// a request's start and its outcome show in it.
const SummaryData &Summary();
void Use(SummaryVariant variant);
// The two writes the screen and the bench make. RequestSummary: the request starts (phase kStarted, the generation up one); false when it cannot, as the
// earlier firmware's `RequestSummary`: no Wi-Fi or Gemini, or a request in flight. FinishSummary: the outcome of the request in flight lands — on success
// the kind's summary is replaced by a new one — and false when none is in flight.
bool RequestSummary(SummaryKind kind);
bool FinishSummary(bool succeeded, SummaryFailure failure = SummaryFailure::kGeneric);
// The screen has shown the outcome of the current generation as a toast (`told`): once for each outcome, whatever the screen's rebuilds. SetSummaryLink: Wi-Fi
// or Gemini comes or goes, as the bench does it while a request is in flight.
void MarkSummaryTold();
void SetSummaryLink(bool wifi, bool gemini);
// The live summaries (FOLLOUP_UI_PORT §19, slice 5 part 3): once live_model sets it on the device, and while no `mock`
// word forces the mock, Summary()'s card, Wi-Fi, Gemini, the two summaries and their sources are `read`'s, and
// RequestSummary starts the ported summary_service's request through `request`. A request `request` cannot start ends at
// once as not started. The request keeps the model's phase, generation and told, and its outcome lands through
// FinishSummary, as the bench's words land the mock's, which then leaves the summaries to `read`. The host never sets
// it but live_model_test.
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
    uint32_t generation;         // bumps at each start and each outcome: a screen shows the news once a change
    bool told;                   // the outcome of this generation has been shown as a toast: a screen built again after it shows nothing and sounds nothing
    bool after_save = false;     // Record's: the recording was saved a moment ago, so a failure is told as "Saved, no transcript" (FOLLOUP_UI_PORT §14)
};

// The deck the screen draws from: the ideas still to be checked — recordings of the kind Idea that are not a follow-up (the earlier firmware's
// `IsIdeaCandidate`) — one on show, and how many the session began with. The counter is `count` of `initial`.
struct IdeasData {
    bool card;                 // false: the empty page says "No SD card"
    const IdeaItem *items;
    int count;                 // ideas in the deck; 0 shows the empty page
    int shown;                 // the one on show, 0-based; -1 with none
    int initial;               // how many the session began with (the earlier firmware's `initial_idea_count_`); it only grows
    bool repeat;               // `items` is one idea that stands for all `count` of them (V8), so they cost no memory
    bool wifi;                 // Wi-Fi is connected: a transcription can be asked for
    bool gemini;               // Gemini is set up and ready: a transcription can be asked for
    TranscribeRequest transcribe;
};
inline const IdeaItem &IdeaAt(const IdeasData &data, int index)
{
    return data.items[data.repeat ? 0 : index];
}

// V1 six ideas of nine ("6 of 9"); V2 one left, the counter hidden; V3 the first a long idea that pages; V4 an audio-only idea on show; V5 the same while a
// transcription runs (the wait toast); V6 none, the empty panel; V7 no card; V8 the extremes (99 of 99, the widest date, time and length); V9 Delete refused;
// V10 Follow up refused; V11 the card gone from the idea on show, every write refused for it; V12 an audio-only idea on show and no Gemini; V13 the same
// and no Wi-Fi (Transcribe disabled, the box saying why).
enum class IdeasVariant : uint8_t { kV1, kV2, kV3, kV4, kV5, kV6, kV7, kV8, kV9, kV10, kV11, kV12, kV13 };

// Vibe check reads this, and Status(), and nothing else, so the ported logic replaces the data and no screen changes. It is a working copy of the variant,
// so a deleted, followed-up or transcribed idea shows in it.
const IdeasData &Ideas();
void Use(IdeasVariant variant);
// The writes the screen makes. ShowAnotherIdea (Refresh): a different idea on show, at random from the rest; false with fewer than two. DeleteIdea: the
// recording goes and the idea with it, and another is picked at random. FollowUpIdea: the recording is flagged a follow-up and keeps its kind, and it leaves the
// deck. Both answer kFailed for an unknown id, and a variant may refuse them (V9 to V11), changing nothing.
bool ShowAnotherIdea();
IdeaWrite DeleteIdea(const char *recording_id);
IdeaWrite FollowUpIdea(const char *recording_id);
// StartTranscribe: the idea's words become "Transcribing…" and the request starts; false for an unknown idea, one that has its transcript, no Wi-Fi or Gemini,
// or a request already in flight (the earlier firmware's guard). FinishTranscribe: the outcome lands — on success the transcript is in — and false when none is in flight.
bool StartTranscribe(const char *recording_id);
bool FinishTranscribe(bool succeeded, TranscribeFailure failure = TranscribeFailure::kGeneric);
// The screen has shown the outcome of the current generation as a toast: once for each outcome, whatever the screen's rebuilds.
void MarkTranscribeTold();
// The random picks run on a seed, so a test sees the same ones each run; the ported logic draws from the hardware's own random source.
void SeedIdeas(uint32_t seed);
// For a test: Wi-Fi or Gemini comes or goes while a request is in flight; and an idea's transcript goes (it is audio only, kNone) or comes
// back (kTranscript, with the mock's transcript). False for an unknown id.
void SetIdeasLink(bool wifi, bool gemini);
bool SetIdeaAudioOnly(const char *recording_id, bool audio_only);
// A session of Vibe check begins: the screen calls it as it is built, so the counter's total is the deck's size then
// (the earlier firmware's `PrepareForShow`). The mock's variant has its own total, so this changes nothing there.
void BeginIdeas();
// The live deck (FOLLOUP_UI_PORT §19, Vibe check's deck): once live_model sets it on the device, and while no
// `mock` word forces the mock, Ideas() returns `read`'s deck, and Refresh, Delete and Follow up go to the card
// through `another`, `remove` and `follow_up`, answering as the mock's do. Its Wi-Fi, Gemini and Transcribe are the
// live transcription's (LiveTranscribe), off while none is set. On the host live_model_test sets the real one through
// the live model, and vibe_lvgl_test a stand-in, which it takes off again.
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

// N1 populated (eleven over four days); N2 one left; N3 long words; N4 an audio-only note first; N5 the audio-only note transcribing (the wait toast); N6 none; N7 no
// card; N8 the extremes (the widest header line, the other year's day); N9 Delete refused; N10 Follow up and Remove follow-up refused; N11 Make it a to-do
// refused; N12 the card gone, every write refused for it.
enum class NotesVariant : uint8_t { kN1, kN2, kN3, kN4, kN5, kN6, kN7, kN8, kN9, kN10, kN11, kN12 };

// Notes reads this, and Status(), and nothing else, so the ported logic replaces the data and no screen changes. It is a working copy of the variant, so a
// recording deleted, flagged or moved to the to-dos, and a transcript that arrives, show in it.
const NotesData &Notes();
void Use(NotesVariant variant);
// The writes the screen makes. SetNoteFollowUp (Follow up, Remove follow-up): the pin is set or cleared and the kind kept; the note stays in Notes. DeleteNote: the
// recording goes, and its day with it when it was the day's last. MakeNoteATodo: the recording's kind becomes To-do, so it leaves Notes (the one write that changes a kind).
// Each answers kFailed for an unknown id, and a variant may refuse (N9 to N12), changing nothing.
NoteWrite SetNoteFollowUp(const char *recording_id, bool pinned);
NoteWrite DeleteNote(const char *recording_id);
NoteWrite MakeNoteATodo(const char *recording_id);
// The transcription in flight lands: on success the note has its transcript. False when none is in flight. MarkNotesTold: the screen has shown the outcome of the
// current generation as a toast, once for each outcome, whatever the screen's rebuilds.
bool FinishNoteTranscription(bool succeeded, TranscribeFailure failure = TranscribeFailure::kGeneric);
void MarkNotesTold();

// --- To-dos (FOLLOUP_UI_PORT §12) ----------------------------------------------------------------------------------------------------------
//
// To-dos is Follow-ups' list of recordings by day, newest first, of the kind To-do (the earlier firmware's `RecordingTag::kTask`, `todos_page_coordinator.cpp`), with
// `checked` the to-do's own done flag (`metadata.completed`, never Follow-ups' `follow_up_completed`) and `pinned` the follow-up flag, and the transcription of one to-do that has
// none, in the request Notes' and Vibe check's use. The mock keeps no `follow_up_completed`: To-dos draws only the pin, and the earlier firmware clears that flag when the pin is set or cleared.

// A to-do's write answers as a note's does: done, refused for no reason the logic knows, or refused because the card is gone.
using TodoWrite = IdeaWrite;

struct TodosData {
    FollowupsData list;
    TranscribeRequest transcribe;
};

// D1 populated (nine over three days, three done, two follow-ups, one audio-only); D2 one left; D3 long words; D4 audio-only to-dos first; D5 the audio-only to-do transcribing (the
// wait toast); D6 none; D7 no card; D8 the extremes (the widest header line, a done follow-up, "Transcribing…", the other year's day); D9 Delete refused; D10 Follow up and
// Remove follow-up refused; D11 Mark complete and Mark incomplete refused; D12 the card gone, every write refused for it.
enum class TodosVariant : uint8_t { kD1, kD2, kD3, kD4, kD5, kD6, kD7, kD8, kD9, kD10, kD11, kD12 };

// To-dos reads this, and Status(), and nothing else, so the ported logic replaces the data and no screen changes. It is a working copy of the variant, so a to-do
// completed, flagged or deleted, and a transcript that arrives, show in it.
const TodosData &Todos();
void Use(TodosVariant variant);
// The writes the screen makes. SetTodoFollowUp (Follow up, Remove follow-up): the pin is set or cleared and the to-do keeps its place. SetTodoCompleted (Mark complete, Mark
// incomplete): `checked` is the box, and the to-do keeps its place. DeleteTodo: the recording goes, and its day with it when it was the day's last. Each answers kFailed for
// an unknown id, and a variant may refuse (D9 to D12), changing nothing.
TodoWrite SetTodoFollowUp(const char *recording_id, bool pinned);
TodoWrite SetTodoCompleted(const char *recording_id, bool completed);
TodoWrite DeleteTodo(const char *recording_id);
// The transcription in flight lands: on success the to-do has its transcript. False when none is in flight. MarkTodosTold: the screen has shown the outcome of the
// current generation as a toast, once for each outcome, whatever the screen's rebuilds.
bool FinishTodoTranscription(bool succeeded, TranscribeFailure failure = TranscribeFailure::kGeneric);
void MarkTodosTold();

// --- Details (FOLLOUP_UI_PORT §13) ---------------------------------------------------------------------------------------------------------
//
// Details is one recording, opened from Follow-ups', Notes' or To-dos' Open: the date as the title, its header line, the transcript or the empty block, Back and, for audio only,
// Transcribe. The earlier firmware's `DetailsPageCoordinator` reads the recording by id from the archive; here the id is looked up in the deck it was opened from.

struct DetailsItem {
    const char *recording_id;
    const char *date;      // the title, as a day's label: "Today", "Yesterday", "Sat 28 Nov", "Wed 26 Nov 2025"; nullptr: the recording has no date, and the title reads "Details"
    const char *time;      // "4:20 PM", or "16:20" on the 24-hour setting; nullptr: the recording has no time, and the line reads "Time not set"
    const char *duration;  // "1 s" to "10 s": a recording is 10 s at most
    const char *tag;       // the recording's kind: "To-do", "Idea", "Note"
    const char *words;     // the transcript, trimmed; used when `has_transcript`
    bool has_transcript;   // false: audio only (the earlier firmware's `has_transcript` and a non-empty transcript), with a Transcribe button
    bool pinned;           // a follow-up (the earlier firmware's `follow_up`)
};

struct DetailsData {
    DetailsItem item;
    bool gemini;                 // Gemini is set up and ready (the transcription service's `runtime.ready` and a key): a transcription can be asked for
    // The request, when it is this recording's (idle otherwise, so a wait or an outcome is news only for the recording on show). It is the request of the list the recording was
    // opened from (Notes' or To-dos'), shared with it; Follow-ups' recordings and a variant's have Details' own.
    TranscribeRequest transcribe;
    bool other_busy;             // a request for another recording runs: one runs at a time, so Transcribe waits (the earlier firmware's `request_in_flight`)
};

// I1 a transcript; I2 a long transcript, three pages; I3 audio only; I4 audio only while a transcription runs (the wait toast); I5 audio only and no Gemini (Transcribe disabled, the
// line saying why); I6 a follow-up; I7 no date and no time; I8 the extremes (another year's day, the widest time and length, a follow-up, "To-do").
enum class DetailsVariant : uint8_t { kI1, kI2, kI3, kI4, kI5, kI6, kI7, kI8 };

// Details reads this, and Status(), and nothing else, so the ported logic replaces the data and no screen changes. It is a working copy, so a transcript that arrives shows in it.
// I1 until a variant or an Open is chosen.
const DetailsData &Details();
void Use(DetailsVariant variant);
// Open: the recording `recording_id` as the deck that holds it has it (Follow-ups', Notes' or To-dos', whichever was built), its date the label of the day it stands in; Gemini is
// ready, and a recording that is being transcribed there is being transcribed here. The recording of the variant on show stays as the variant has it. False, and nothing changes, when no
// deck holds the id.
bool OpenDetails(const char *recording_id);
// Transcribe: the request starts (the generation up one) and the deck it was opened from shows the recording transcribing; false for a recording with its transcript, no Gemini, or a
// request already in flight (the earlier firmware's guard, `BeginArchivedTranscription` and `transcription_service` `request_in_flight`). The request is the list's own where the list has
// one (Notes', To-dos'), so a transcription that runs survives Back and a new Open, and the list follows it. FinishDetailsTranscription: the outcome lands — on success the recording and
// the deck it was opened from have its transcript — and false when none is in flight. MarkDetailsTold: the screen has shown the outcome of the current generation as a toast, once for
// each outcome, whatever the screen's rebuilds and whichever screen of the request showed it.
bool StartDetailsTranscription();
bool FinishDetailsTranscription(bool succeeded, TranscribeFailure failure = TranscribeFailure::kGeneric);
void MarkDetailsTold();
// For a test and the bench: Gemini comes or goes.
void SetDetailsGemini(bool ready);

// --- Record (FOLLOUP_UI_PORT §14) ----------------------------------------------------------------------------------------------------------
//
// Holding OK records over any screen. The earlier firmware's `recording_session_service` has phases idle, armed, recording, awaiting the tag, saving, transcribing and done; the
// port keeps those a person can tell apart: idle, recording (the hold), choosing (the "Save recording as" sheet), saving (the write) — and a transcription after a save is the
// request of the deck the recording went to (Notes' or To-dos'), so the one-at-a-time guard of Notes, To-dos and Details sees it.

enum class RecordPhase : uint8_t { kIdle, kRecording, kChoosing, kSaving };
// What a recording is stored as (the earlier firmware's `RecordingTag`): a to-do is stored as `kTask` and drawn "To-do".
enum class RecordTag : uint8_t { kNote, kTask, kIdea };
// What the next clip turns out to be, which the mock cannot hear: a good one, one under the earlier firmware's 500 ms, one with no speech in it, or a recorder that cannot start.
enum class RecordClip : uint8_t { kGood, kTooShort, kNoSpeech, kCannotStart };

struct RecordData {
    RecordPhase phase;
    RecordClip next_clip;  // what the next recording turns out to be
    bool card;             // the SD card is in: recording cannot happen without it
    bool gemini;           // Gemini is ready: a saved recording is transcribed
    RecordTag tag;         // the kind chosen, while saving
    int8_t seconds;        // the clip's length, 1 to 10, while choosing or saving
};

// R1 ready; R2 recording (the hold's mic tile); R3 recording over Summary; R4 the sheet open; R5 saving; R6 transcribing a saved note; R7 no card; R8 no Gemini; R9 the next clip too
// short; R10 the next clip has no speech; R11 the recorder cannot start; R12 recording over Notes.
enum class RecordVariant : uint8_t { kR1, kR2, kR3, kR4, kR5, kR6, kR7, kR8, kR9, kR10, kR11, kR12 };

// Record reads this, and Status(), and nothing else, so the ported logic replaces the data and no screen changes. R1 until a variant is chosen. A variant sets the flags and replays
// the writes below up to the phase it names, so every state comes from the writes the glass makes.
const RecordData &Record();
void Use(RecordVariant variant);

// The hold began. kNotNow: nothing happens — no card, or a recording, a choice, a save or a transcription still under way (the earlier firmware's `EvaluateBlockedReason`,
// without the lock screen and the storage's busy flag, which this build has no stand-in for). kFailed: the recorder cannot start; the phase stays idle.
enum class RecordStart : uint8_t { kStarted, kNotNow, kFailed };
RecordStart StartRecording();
// The hold ended, or hit the clip's cap, after `held_ms` (at most kMaxRecordingMs, 10 s): the clip is checked as the earlier firmware's `ValidateClip` does, here as the variant
// says. kChoose: the sheet opens. kTooShort and kNoSpeech: the clip is thrown away and the phase is idle. kNotRecording: no change.
enum class RecordStop : uint8_t { kNotRecording, kChoose, kTooShort, kNoSpeech };
RecordStop StopRecording(int32_t held_ms);
// Discard: no confirm; the clip is thrown away and the phase is idle. False when no clip was waiting.
bool DiscardRecording();
// A row of the sheet: the clip is being written, the phase kSaving. False when no clip was waiting.
bool SaveRecording(RecordTag tag);
// The write lands. Saved: the recording stands at the top of its deck — a note or an idea in Notes' (an idea is tagged Idea there, as the earlier firmware lists it), a to-do in To-dos' —
// and the phase is idle. With Gemini ready and no transcription running it is being transcribed: that deck's request starts (`after_save`), the row says "Transcribing…". Failed: the
// recording is not kept and the phase is idle. kNone: no save was under way.
enum class RecordSaved : uint8_t { kNone, kSaved, kTranscribing, kFailed };
RecordSaved FinishRecordSave(bool succeeded);
// The saved recording's transcription lands: Notes' or To-dos' request, whichever holds it. False when none is running.
bool FinishRecordTranscription(bool succeeded, TranscribeFailure failure = TranscribeFailure::kGeneric);
// A transcription runs: Notes', To-dos', Details' own or Vibe check's request. A recording cannot start while one does (the earlier firmware's single `request_in_flight`).
bool TranscriptionRunning();
// The request of the recording that was saved last — Notes' or To-dos' — and its `told`: for the news a screen tells; nullptr while none was started.
const TranscribeRequest *RecordTranscription();
void MarkRecordTold();
// The most recent save's recording id, and the tag it was stored with (a to-do is `kTask`): nullptr before the first.
const char *LastSavedRecording();
RecordTag LastSavedTag();
// The live recorder (FOLLOUP_UI_PORT §19, slice 3): once live_model sets it on the device, and while no `mock` word
// forces the mock, Record() takes the card from `card` and Gemini from the live transcription (LiveTranscribe), and the
// steps go through the ported recording session. `start` arms the capture and starts the clip; `stop` ends it and
// answers what the clip's check found, with the clip's length in seconds; `discard` throws it away; `save` writes it
// once the wait is on the glass and lands the outcome through record::LandSave. FinishRecordSave then takes the
// outcome, `saved_id` the recording's id; the saved row reaches its deck with the lists' next listing, not here.
struct LiveRecord {
    bool (*card)();
    RecordStart (*start)(bool transcription_running);
    RecordStop (*stop)(int8_t *seconds);
    void (*discard)();
    void (*save)(RecordTag tag);
    const char *(*saved_id)();
};
void SetLiveRecord(const LiveRecord *live);

// The live transcription (FOLLOUP_UI_PORT §19, slice 5): once live_model sets it on the device, and while no `mock`
// word forces the mock, Vibe check's, Details' and Record's Wi-Fi and Gemini are `link`'s; Vibe check's and Details'
// Transcribe start the ported session's BeginArchivedTranscription through `begin`, false when it did not start; a
// save tells through `after_save` that its transcription started; and `running` is the transcription service's
// request in flight. Each request keeps the owner the mock gives it — Vibe check's, Notes' or To-dos' after a save, or
// Details' own — and its outcome lands through the owner's Finish*, as the bench's words land the mock's. Live
// Details is told the transcript by the live lists, never the mock's words. The host never sets it but live_model_test.
struct LiveTranscribe {
    void (*link)(bool *wifi, bool *gemini);
    bool (*begin)(const char *recording_id);
    bool (*after_save)();
    bool (*running)();
};
void SetLiveTranscribe(const LiveTranscribe *live);
// Whose request runs: Vibe check's, Notes' or To-dos' (a save's, or one Details opened from those lists in the mock),
// or Details' own. One at a time, so the first found is the one; kNone when none runs.
enum class TranscribeOwner : uint8_t { kNone, kIdeas, kNotes, kTodos, kDetails };
TranscribeOwner RunningTranscription();

// --- Settings (FOLLOUP_UI_PORT §15) ------------------------------------------------------------------------------------------------------------
//
// Settings is the earlier firmware's page on the kit: the Wi-Fi and Access point toggles (`wifi_service`'s `SetWifiEnabled` and `SetAccessPointEnabled`), the SD card's status and
// Format SD (`storage_service`) and the Setup guide. The mock holds the toggles, the card and a format's request.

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

struct SettingsData {
    bool wifi;                  // the Wi-Fi toggle (`s_wifi_enabled`)
    bool access_point;          // the Access point toggle (`s_access_point_mode`)
    const char *ap_name;        // the access point's network: the prefix "Followup", a hyphen and the last three bytes of the board's MAC in upper case
    const char *ap_address;     // the setup page's address, `ap_url` less "http://"
    bool card;                  // the SD card is in
    const char *free_words;     // "28.4 GB free": the old's `%.1f GB free`, or MB, KB and B; used only with a card
    int8_t used_percent;        // the bar's fill, 0 to 100; 0 with no card
    FormatRequest format;
};

// G1 at rest (Wi-Fi on, the access point off, a card with 28.4 GB free); G2 Wi-Fi off; G3 the access point on, its network and address under its row; G4 no SD card; G5 formatting (Format SD
// busy, the wait toast); G6 Format SD asked, the dialog open; G7 the extremes (the card nearly full,
// 512.0 MB free, the access point on).
enum class SettingsVariant : uint8_t { kG1, kG2, kG3, kG4, kG5, kG6, kG7 };

// Settings reads this, and Status(), and nothing else, so the ported logic replaces the data and no screen changes. It is a working copy of the variant, so a toggle flipped and a
// format's start and outcome show in it. The bar's Wi-Fi glyph and Gemini star follow the toggles.
const SettingsData &Settings();
void Use(SettingsVariant variant);
// The writes the screen makes, as the earlier firmware's `wifi_service` has them: turning the access point on turns Wi-Fi on, and turning Wi-Fi off turns the access point off.
void SetWifi(bool on);
void SetAccessPoint(bool on);
// Format SD, once the person confirmed: the request starts (phase kStarted, the generation up one). False with no card or a format already running (a press with no card is told on the
// screen, and never starts one). FinishFormat: the outcome of the format in flight lands — on success the card is empty again; on kNoCard it is gone — and false when none is in flight.
// MarkFormatTold: the screen has shown the outcome of the current generation as a toast, once for each outcome, whatever the screen's rebuilds.
bool StartFormat();
bool FinishFormat(bool succeeded, FormatFailure failure = FormatFailure::kGeneric);
void MarkFormatTold();
// The live card (FOLLOUP_UI_PORT §19, Settings' storage and Format SD): once live_model sets it on the device, and
// while no `mock` word forces the mock, Settings() takes the card, its free words, the bar's fill and the format's
// request from `storage` over the mock's toggles (Wi-Fi's is LiveWifi's); StartFormat asks the card through `start_format`
// and MarkFormatTold goes to `told`. FinishFormat stays the mock's: the card's worker sends the outcome. The host never
// sets it, so its frames draw the variants.
struct LiveSettings {
    void (*storage)(SettingsData *data);  // fills card, free_words, used_percent and format
    bool (*start_format)();
    void (*told)();
};
void SetLiveSettings(const LiveSettings *live);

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
// What a scan lands: its networks, none, or a failure.
enum class ScanResult : uint8_t { kFound, kNone, kFailed };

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

// W1 at rest (six networks, Home Studio in use); W2 eight networks, two pages; W3 scanning; W4 none found; W5 the scan failed; W6 Wi-Fi off; W7 a name too long for its row;
// W8 joining Office-5G (the wait toast); W9 joined Office-5G (the done toast); W10 the join failed (the password was refused).
enum class WifiVariant : uint8_t { kW1, kW2, kW3, kW4, kW5, kW6, kW7, kW8, kW9, kW10 };

// The Wi-Fi screen reads this, and Status(), and nothing else, so the ported logic replaces the data and no screen changes. It is a working copy of the variant, so a scan, a join and a
// Disconnect show in it. Every Settings variant stands the connection as W1 has it.
const WifiData &Wifi();
void Use(WifiVariant variant);
// Scan: the list empties but for the network in use and the scan runs (phase kRunning); false with Wi-Fi off or a scan already running. FinishScan: the scan lands as `result` (the found
// ones are the networks of W1) and false when none runs.
bool StartScan();
bool FinishScan(ScanResult result);
// Join `ssid`, with `password` for a secured one (the mock keeps none: the logic hands it to the service and wipes it): the network in use is dropped and the request starts. False with
// Wi-Fi off, no such network listed or a join already running. FinishConnect: the outcome of the join in flight lands — on success the network is in use — and false when none runs.
bool StartConnect(const char *ssid, const char *password);
bool FinishConnect(bool succeeded, ConnectFailure failure = ConnectFailure::kGeneric);
// Leaves the network in use, and notes it for the toast; false when none is in use.
bool Disconnect();
// Forgets `ssid`: its saved password goes first (`ForgetSavedNetwork`), so Connect asks for one again, then it is left
// when it is in use; a network that dropped is still forgotten, with the radio off too. Noted for the toast as a
// Forget, one news. False when the erase failed or the service refused the leave. One the Sticky neither joined nor
// keeps has nothing to forget, and is told as forgotten. The network details page's Forget (FOLLOUP_UI_PORT §16).
bool Forget(const char *ssid);
// The mock's refused Forget, for the page's error frame: set, the next Forget changes nothing and is false.
void RefuseForgets(bool refuse);
// The screen has shown the outcome of the current join, or the current disconnect, as a toast.
void MarkConnectTold();
void MarkDisconnectTold();
// Whether `ssid` is the network the logic keeps a password for, so Connect with none typed joins it with that password,
// and asks for one otherwise (the person, 2026-12-22). A saved password refused since asks again, as for a network not
// saved ("Keyboard after refusal"). The mock keeps the network it last joined, Home Studio at first.
bool WifiSaved(const char *ssid);
// The Wi-Fi screen opened: the earlier firmware scanned each time its page opened. The mock scans nothing, so its
// variants stand as drawn.
void WifiOpened();
// The live Wi-Fi (FOLLOUP_UI_PORT §19, slice 4): once live_model sets it on the device, and while no `mock` word forces
// the mock, Wifi() is `read`'s, and Settings()' Wi-Fi toggle `radio`'s; the screen's scan, join, Disconnect and told
// marks, WifiSaved, WifiOpened and Settings' SetWifi go to it. The access point stays the mock's while its setup page
// waits (the person, 2026-12-22). FinishScan and FinishConnect stay the mock's: the service sends the outcomes. The
// host never sets it, so its frames draw the variants.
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
};
void SetLiveWifi(const LiveWifi *live);

// --- Time (FOLLOUP_UI_PORT §17) ----------------------------------------------------------------------------------------------------------------
//
// The Time screen is the earlier firmware's page on the kit: a time zone, the rollers' hour, minute, AM or PM, month, day and year, and Save (`timezone_service`'s `ListTimezones`, `GetSnapshot`,
// `ApplySettingsPatch` and `SyncNow`). The mock holds the zone, the clock, whether the clock was ever set, the Wi-Fi connection Settings' toggle and Wi-Fi's network set, and a save and a sync.

inline constexpr int kTimeZoneCount = 15;
// The zones the dropdown lists, in the earlier firmware's order, the names `time_strings2.md` gives; they outlive the program.
const char *const *TimeZoneNames();

// The clock as the rollers show it, the 12-hour way: the hour is 1 to 12, 12 AM being just past midnight.
struct TimeClock {
    int16_t year;
    int8_t month, day;
    int8_t hour;
    int8_t minute;
    bool pm;
};

// Where a save or a sync stands. A save with no Wi-Fi lands at once, so it is never kStarted; a sync is kStarted while the network is asked.
enum class TimePhase : uint8_t { kIdle, kStarted, kSucceeded, kFailed };

struct TimeRequest {
    TimePhase phase;
    uint32_t generation;  // bumps at each start and each outcome: a screen shows the news once a change
    bool told;            // the outcome of this generation has been shown as a toast: a screen built again after it shows nothing and sounds nothing
};

struct TimeData {
    int8_t zone;               // the zone the service holds: an index into TimeZoneNames()
    bool clock_set;            // false: the clock was never set, the bar says --:-- and the rollers start on 12:00 AM, 01/01/2020 (`clock` holds those)
    TimeClock clock;           // the device's clock
    uint32_t clock_revision;   // bumps whenever the clock changes under the screen: the network's time arrives, a variant is chosen
    bool connected;            // Wi-Fi is connected: the radio is on and a network is joined (the shared state Settings' toggle and the Wi-Fi screen keep)
    TimeRequest save;          // a save with no Wi-Fi: the zone and the rollers' time
    TimeRequest sync;          // the network's time, asked for by Save with Wi-Fi connected
};

// T1 at rest (10:42 AM, 11/29/2026, Pacific Time, Wi-Fi connected); T2 Wi-Fi off; T3 the clock never set; T4 a sync running (the wait toast, Save disabled); T5 synced (the done toast, the
// rollers on the network's time); T6 the sync failed; T7 saved with no Wi-Fi (the done toast); T8 the save failed; T9 February 29 in a leap year; T10 the extremes (the widest zone, 12:59 PM,
// 12/31/2079).
enum class TimeVariant : uint8_t { kT1, kT2, kT3, kT4, kT5, kT6, kT7, kT8, kT9, kT10 };

// Time reads this, and Status(), and nothing else, so the ported logic replaces the data and no screen changes. It is a working copy of the variant, so a Save and a sync show in it. The
// bar's clock is the model's: --:-- until the clock is set, and the time Save kept or the network gave after it. T1 until a variant is chosen.
const TimeData &Time();
void Use(TimeVariant variant);
// Save, as the earlier firmware's `ApplySettingsPatch` does: the zone is kept. With Wi-Fi connected the network is asked for the time (a sync starts, phase kStarted) and the rollers' time is not used;
// with none the save lands at once, as done, or as failed when SetNextSaveFails armed it (a failed save keeps nothing). The rollers' time becomes the clock only when `time_edited`, a date or time
// roller kept a change since the last Save, or when the clock was never set; a Save of the zone alone leaves a set clock as it runs (the person, 2026-12-21: "Write only if edited"). False, and nothing changes, while a sync is running.
bool SaveTime(int zone, const TimeClock &rollers, bool time_edited);
// The sync in flight lands: on success the clock is the network's time and the rollers follow it. False when none is in flight.
bool FinishTimeSync(bool succeeded);
// The network's time arrives with no press, as a reconnect's sync gives it: the clock is the network's and the rollers follow it, with no toast. False with no Wi-Fi connected.
bool NetworkTime();
// The live clock (FOLLOUP_UI_PORT §19, slice 2): once live_model sets it on the device, and while no `mock` word
// forces the mock, Time() reads the clock through `read` and the zone through `zone`, and is never connected (Wi-Fi is
// slice 4's); Save keeps the zone through `write_zone`, which leaves the wall clock as it reads, then writes the
// rollers' time through `write` when a roller was edited. The host never sets it, so its frames draw the variants.
struct LiveClock {
    bool (*read)(TimeClock *out);           // false while the clock is not set
    bool (*write)(const TimeClock &clock);  // false when the clock refused it
    int (*zone)();                          // the applied zone: an index into TimeZoneNames()
    bool (*write_zone)(int zone);           // false when the zone was not kept
    bool (*sync)();                         // asks the network for the time; false when no sync could start
};
void SetLiveClock(const LiveClock *clock);
// The live clock's sync ended (LiveClock::sync's, or a join's): `asked` lands the outcome of the sync Save started,
// and a sync that `succeeded` moves the rollers and the bars to the clock, as `tnet` does. True when Time's data
// changed. With the live clock on only; under the display's lock.
bool LandNetworkTime(bool succeeded, bool asked);
// The next Save with no Wi-Fi fails (true) or succeeds (false), the mock's stand-in for a write the storage refuses; one save uses it.
void SetNextSaveFails(bool fails);
// The screen has shown the outcome of the current save, or the current sync, as a toast.
void MarkTimeSaveTold();
void MarkTimeSyncTold();

// --- Welcome (FOLLOUP_UI_PORT §18) -------------------------------------------------------------------------------------------------------------
//
// Welcome is the earlier firmware's onboarding carousel on the kit: six cards, shown at the first run until they were finished or skipped (the flag the old keeps in NVS, `app_state/onboarded`,
// read by `OnboardingViewed` and written by `MarkOnboardingViewed`) and again from Settings' Setup guide, which leaves the flag alone (`s_onboarding_from_settings`). The mock holds the flag,
// how Welcome was opened and the card it starts on.

struct WelcomeData {
    bool seen;           // the first-run flag: onboarding was finished or skipped at the first run. True in every boot but the first-run variants'
    bool from_settings;  // Welcome was opened by Settings' Setup guide: leaving returns to Settings and the flag is untouched
    int8_t card;         // the card the screen starts on, 0 to 5
};

// O1 to O6 the first run on card 1 to card 6 (the flag unset, Home under Welcome); O7 Settings' Setup guide on card 1 (Settings under Welcome); O8 Setup guide on card 6, where Done leaves.
enum class WelcomeVariant : uint8_t { kO1, kO2, kO3, kO4, kO5, kO6, kO7, kO8 };

// Welcome reads this, and Status(), and nothing else, so the ported logic replaces the data and no screen changes. The flag is set (an earlier run finished it) until a first-run variant is chosen.
const WelcomeData &Welcome();
void Use(WelcomeVariant variant);
// Welcome is about to open, on its first card: from Settings' Setup guide (`from_settings`) or at the first run. The flag is not touched.
void OpenWelcome(bool from_settings);
// Finishing or skipping Welcome at the first run: the flag is set, as `MarkOnboardingViewed` sets it. Opened from Settings it changes nothing.
void MarkWelcomeSeen();
// The live first-run flag (FOLLOUP_UI_PORT §19, slice 6 part 1): once live_model sets it on the device, and while no `mock` word forces the mock, Welcome()'s
// flag is `seen`'s, and MarkWelcomeSeen at the first run calls `mark_seen`, which keeps it in NVS. How Welcome opened and its card stay the model's. The host
// never sets it but live_model_test.
struct LiveWelcome {
    bool (*seen)();
    void (*mark_seen)();
};
void SetLiveWelcome(const LiveWelcome *live);

}  // namespace folloup
