#include "model.h"

#include <atomic>
#include <cstring>
#include <list>
#include <string>

#include "language/language.h"
#include "language/strings.h"

// Details' working copy and its own request stand in PSRAM by EXT_RAM_BSS_ATTR, with
// CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY (FOLLOUP_UI_PORT §4). They are 76 bytes, well under internal RAM's growth
// cap, so the cap is not why: it keeps those bytes for the radio, which is short of internal RAM (STICKY_HARDWARE_SPECS
// §2). Neither is read from an interrupt or by a flash write. The host has no esp_attr.h; there they stay where the
// compiler puts them.
#if __has_include("esp_attr.h")
#include "esp_attr.h"
#else
#define EXT_RAM_BSS_ATTR
#endif

namespace folloup {
namespace {

using widgets::DeviceStatus;

// What a read returns before its part's hooks are installed: nothing (model.h).
constexpr HomeData kNoHome = {.weekday = "", .date = "", .todos_done = 0, .todos_total = 0, .followups = -1, .notes = -1,
                              .todos = -1, .greeting = -1, .date_set = false, .banner = Banner::kNone};
const DeviceStatus kNoStatus = {};
constexpr FollowupsData kNoList = {false, nullptr, 0};
constexpr StickyData kNoSticky = {nullptr, 0, false};
constexpr TranscribeRequest kNoRequest = {TranscribePhase::kIdle, nullptr, TranscribeFailure::kGeneric, 0, false};

// The hooks the live model installs (FOLLOUP_UI_PORT §19); nullptr until it does.
const HomeData *s_live_home = nullptr;
const DeviceStatus *s_live_status = nullptr;
void (*s_live_word)() = nullptr;  // writes the words of both in the language shown, before either is read
const LiveFollowups *s_live_followups = nullptr;
const LiveNotes *s_live_notes = nullptr;
const LiveTodos *s_live_todos = nullptr;
const LiveIdeas *s_live_ideas = nullptr;
const LiveSticky *s_live_sticky = nullptr;
const LiveWords *s_live_words = nullptr;
const LiveSummary *s_live_summary = nullptr;
const LiveTranscribe *s_live_transcribe = nullptr;
const LiveRecord *s_live_record = nullptr;
const LiveSettings *s_live_settings = nullptr;
const LiveWifi *s_live_wifi = nullptr;
const LiveClock *s_live_clock = nullptr;
const LiveWelcome *s_live_welcome = nullptr;
const LiveVoice *s_live_voice = nullptr;
VoiceData s_voice = {true, true};  // a new Sticky's, until the live voice loads what was kept

std::atomic<bool> s_powering_off = false;  // MarkPoweringOff: set at Ok, cleared only by a leaving that fell through
std::atomic<bool> s_asleep = false;        // MarkAsleep: set as auto-sleep puts the panel to sleep, cleared at the wake
DeviceStatus s_marked_status;

// The live transcription's link, both off while none is set.
void LiveLink(bool *wifi, bool *gemini)
{
    *wifi = false;
    *gemini = false;
    if (s_live_transcribe != nullptr) {
        s_live_transcribe->link(wifi, gemini);
    }
}

// Details' and Record's one flag: a transcription can be asked for, Wi-Fi joined and Gemini ready.
bool LiveGeminiReady()
{
    bool wifi = false, gemini = false;
    LiveLink(&wifi, &gemini);
    return wifi && gemini;
}

// Each owner's request names its recording by its own copy: a row's string goes with the list's next change, and a
// request outlives it (one for Vibe check's, Notes', To-dos' and Details' own, in that order).
enum LiveOwner : uint8_t { kLiveIdeas, kLiveNotes, kLiveTodos, kLiveDetails, kLiveOwners };
std::string s_live_request_ids[kLiveOwners];
const char *KeepLiveId(LiveOwner owner, const char *recording_id)
{
    s_live_request_ids[owner] = recording_id;
    return s_live_request_ids[owner].c_str();
}

// A request's outcome lands: its phase, its failure, a new generation, not yet told.
void Land(TranscribeRequest &req, bool succeeded, TranscribeFailure failure)
{
    req.phase = succeeded ? TranscribePhase::kSucceeded : TranscribePhase::kFailed;
    req.failure = succeeded ? TranscribeFailure::kGeneric : failure;
    ++req.generation;
    req.told = false;
}

// The model's own requests, one for each owner, and the views the screens read. A list's view holds the news the list
// tells next (ListNews), which is the list's request unless an outcome is held ahead of it.
TranscribeRequest s_ideas_request = kNoRequest;
TranscribeRequest s_notes_request = kNoRequest;
TranscribeRequest s_todos_request = kNoRequest;
NotesData s_notes = {kNoList, kNoRequest};
TodosData s_todos = {kNoList, kNoRequest};
SummaryData s_summary;  // the request is the model's; the rest is `read`'s at each Summary()

// A list's outcome not yet shown, held when a newer request starts on that list, with its own copy of the recording's
// id: the list tells it first, then the newer request's news (the person, 2026-12-29: "Keep it until shown";
// FOLLOUP_UI_PORT §11). Held only while nobody has seen the list since it landed, so a few at most; past kMaxHeld the
// oldest goes. A list, so a push or a pop moves no other held outcome and its id stays where its request points; an
// empty one allocates nothing, where a deque takes internal RAM for its first block at boot.
struct HeldOutcome {
    TranscribeRequest request;
    std::string id;
};
constexpr size_t kMaxHeld = 4;
std::list<HeldOutcome> s_notes_held;
std::list<HeldOutcome> s_todos_held;

bool Untold(const TranscribeRequest &req)
{
    return (req.phase == TranscribePhase::kSucceeded || req.phase == TranscribePhase::kFailed) && !req.told;
}

// The news the list tells next: its oldest held outcome, or its own request.
const TranscribeRequest &ListNews(const TranscribeRequest &req, const std::list<HeldOutcome> &held)
{
    return held.empty() ? req : held.front().request;
}

// The list has shown its next news: a held outcome goes, or its own request's outcome is told.
void MarkListTold(TranscribeRequest &req, std::list<HeldOutcome> &held)
{
    if (!held.empty()) {
        held.pop_front();
    } else {
        req.told = true;
    }
}

// A list's request starts for `recording_id`, Notes' or To-dos' by `owner`. An outcome on it not yet shown is held
// first, before the owner's id is kept again. The new request takes the generation the list will have seen once the
// held outcomes are told, so the list tells its wait after them, when their toast goes (TellAfterToast), and never over
// them at a redraw; with none held it is the next generation, as any start.
void StartListRequest(LiveOwner owner, const char *recording_id, bool after_save)
{
    TranscribeRequest &req = owner == kLiveTodos ? s_todos_request : s_notes_request;
    std::list<HeldOutcome> &held = owner == kLiveTodos ? s_todos_held : s_notes_held;
    if (Untold(req)) {
        if (held.size() == kMaxHeld) {
            held.pop_front();
        }
        held.push_back({req, req.recording_id != nullptr ? req.recording_id : ""});
        held.back().request.recording_id = held.back().id.c_str();
    }
    const uint32_t generation = held.empty() ? req.generation + 1 : held.back().request.generation;
    req = {TranscribePhase::kStarted, KeepLiveId(owner, recording_id), TranscribeFailure::kGeneric, generation, false,
           after_save};
}

}  // namespace

const HomeData &Home()
{
    if (s_live_word != nullptr) {
        s_live_word();
    }
    return s_live_home != nullptr ? *s_live_home : kNoHome;
}

const DeviceStatus &Status()
{
    if (s_live_word != nullptr) {
        s_live_word();
    }
    const DeviceStatus &base = s_live_status != nullptr ? *s_live_status : kNoStatus;
    if (!s_powering_off && !s_asleep) {
        return base;
    }
    s_marked_status = base;  // the bar's own copy: the base is the live model's
    s_marked_status.powering_off = s_powering_off;
    s_marked_status.asleep = s_asleep;
    return s_marked_status;
}

void MarkPoweringOff(bool on)
{
    s_powering_off = on;
}

void MarkAsleep(bool on)
{
    s_asleep = on;
}

bool Asleep()
{
    return s_asleep;
}

void SetLive(const HomeData *home, const DeviceStatus *status, void (*word)())
{
    s_live_home = home;
    s_live_status = status;
    s_live_word = word;
}

// --- Follow-ups, Notes, To-dos and the Sticky --------------------------------------------------------------------------

void SetLiveTranscribe(const LiveTranscribe *live)
{
    s_live_transcribe = live;
}

void SetLiveFollowups(const LiveFollowups *live)
{
    s_live_followups = live;
}

void SetLiveNotes(const LiveNotes *live)
{
    s_live_notes = live;
}

void SetLiveTodos(const LiveTodos *live)
{
    s_live_todos = live;
}

const FollowupsData &Followups()
{
    return s_live_followups != nullptr ? s_live_followups->read() : kNoList;
}

FollowupWrite SetFollowupCompleted(const char *recording_id, bool completed)
{
    return s_live_followups != nullptr ? s_live_followups->set_completed(recording_id, completed) : FollowupWrite::kFailed;
}

FollowupWrite DeleteFollowup(const char *recording_id)
{
    return s_live_followups != nullptr ? s_live_followups->remove(recording_id) : FollowupWrite::kFailed;
}

const StickyData &Sticky()
{
    return s_live_sticky != nullptr ? s_live_sticky->read() : kNoSticky;
}

const char *StickyTranscript(int index)
{
    return s_live_sticky != nullptr && s_live_sticky->whole != nullptr ? s_live_sticky->whole(index) : nullptr;
}

void SetLiveSticky(const LiveSticky *live)
{
    s_live_sticky = live;
}

void SetLiveWords(const LiveWords *live)
{
    s_live_words = live;
}

// The card's list, and the request a save or an Open started (FOLLOUP_UI_PORT §19, slice 5).
const NotesData &Notes()
{
    s_notes.list = s_live_notes != nullptr ? s_live_notes->read() : kNoList;
    s_notes.transcribe = ListNews(s_notes_request, s_notes_held);
    return s_notes;
}

NoteWrite SetNoteFollowUp(const char *recording_id, bool pinned)
{
    return s_live_notes != nullptr ? s_live_notes->set_follow_up(recording_id, pinned) : NoteWrite::kFailed;
}

NoteWrite DeleteNote(const char *recording_id)
{
    return s_live_notes != nullptr ? s_live_notes->remove(recording_id) : NoteWrite::kFailed;
}

NoteWrite MakeNoteATodo(const char *recording_id)
{
    return s_live_notes != nullptr ? s_live_notes->make_todo(recording_id) : NoteWrite::kFailed;
}

// A note deleted, or made a to-do, while it was transcribed has no row to give its words to, so only the request lands;
// the screen still tells the outcome as news. A row's words come with the lists.
bool FinishNoteTranscription(bool succeeded, TranscribeFailure failure)
{
    if (s_notes_request.phase != TranscribePhase::kStarted) {
        return false;
    }
    Land(s_notes_request, succeeded, failure);
    return true;
}

void MarkNotesTold()
{
    MarkListTold(s_notes_request, s_notes_held);
}

const TodosData &Todos()
{
    s_todos.list = s_live_todos != nullptr ? s_live_todos->read() : kNoList;
    s_todos.transcribe = ListNews(s_todos_request, s_todos_held);
    return s_todos;
}

TodoWrite SetTodoFollowUp(const char *recording_id, bool pinned)
{
    return s_live_todos != nullptr ? s_live_todos->set_follow_up(recording_id, pinned) : TodoWrite::kFailed;
}

TodoWrite SetTodoCompleted(const char *recording_id, bool completed)
{
    return s_live_todos != nullptr ? s_live_todos->set_completed(recording_id, completed) : TodoWrite::kFailed;
}

TodoWrite DeleteTodo(const char *recording_id)
{
    return s_live_todos != nullptr ? s_live_todos->remove(recording_id) : TodoWrite::kFailed;
}

// As Notes': a to-do deleted while it was transcribed has no row to give its words to, so only the request lands.
bool FinishTodoTranscription(bool succeeded, TranscribeFailure failure)
{
    if (s_todos_request.phase != TranscribePhase::kStarted) {
        return false;
    }
    Land(s_todos_request, succeeded, failure);
    return true;
}

void MarkTodosTold()
{
    MarkListTold(s_todos_request, s_todos_held);
}

// --- Summary ----------------------------------------------------------------------------------------------------------

void SetLiveSummary(const LiveSummary *live)
{
    s_live_summary = live;
}

// All but the request is read afresh each time; the request is the model's own. With no LiveSummary, no card, no link
// and no summaries.
const SummaryData &Summary()
{
    if (s_live_summary != nullptr) {
        s_live_summary->read(&s_summary);
    }
    return s_summary;
}

bool RequestSummary(SummaryKind kind)
{
    (void)Summary();
    if (s_live_summary == nullptr || !s_summary.wifi || !s_summary.gemini || s_summary.request.phase == SummaryPhase::kStarted) {
        return false;
    }
    s_summary.request = {SummaryPhase::kStarted, kind, SummaryFailure::kGeneric, s_summary.request.generation + 1, false};
    if (!s_live_summary->request(kind)) {
        (void)FinishSummary(false, SummaryFailure::kNotStarted);
    }
    return true;
}

void MarkSummaryTold()
{
    s_summary.request.told = true;
}

// The summaries themselves are `read`'s: the service holds the new one before its outcome lands.
bool FinishSummary(bool succeeded, SummaryFailure failure)
{
    SummaryRequest &req = s_summary.request;
    if (req.phase != SummaryPhase::kStarted) {
        return false;
    }
    req.phase = succeeded ? SummaryPhase::kSucceeded : SummaryPhase::kFailed;
    req.failure = succeeded ? SummaryFailure::kGeneric : failure;
    ++req.generation;
    req.told = false;
    return true;
}

// --- Vibe check -------------------------------------------------------------------------------------------------------

void SetLiveIdeas(const LiveIdeas *live)
{
    s_live_ideas = live;
}

void BeginIdeas()
{
    if (s_live_ideas != nullptr) {
        s_live_ideas->begin();
    }
}

// The live deck with the live link, and Vibe check's request, which the model keeps. With no LiveIdeas, no card and no deck.
const IdeasData &Ideas()
{
    static IdeasData view;
    if (s_live_ideas != nullptr) {
        view = s_live_ideas->read();
    } else {
        view = {.card = false, .items = nullptr, .count = 0, .shown = -1, .wifi = false, .gemini = false,
                .transcribe = kNoRequest, .other_busy = false};
    }
    LiveLink(&view.wifi, &view.gemini);
    view.transcribe = s_ideas_request;
    // From the request that runs, never a row's "Transcribing…" mark: whose it is says whether it is Vibe check's own.
    const TranscribeOwner running = RunningTranscription();
    view.other_busy = running != TranscribeOwner::kNone && running != TranscribeOwner::kIdeas;
    return view;
}

bool ShowAnotherIdea()
{
    return s_live_ideas != nullptr && s_live_ideas->another();
}

IdeaWrite DeleteIdea(const char *recording_id)
{
    return s_live_ideas != nullptr ? s_live_ideas->remove(recording_id) : IdeaWrite::kFailed;
}

IdeaWrite FollowUpIdea(const char *recording_id)
{
    return s_live_ideas != nullptr ? s_live_ideas->follow_up(recording_id) : IdeaWrite::kFailed;
}

// The old's guard on the live deck, then the session's start; its rows say "Transcribing…" (FOLLOUP_UI_PORT §19, slice
// 5). The id is kept first: the start changes the lists, whose strings a caller may pass.
bool StartTranscribe(const char *recording_id)
{
    if (recording_id == nullptr || s_live_ideas == nullptr || s_live_transcribe == nullptr || TranscriptionRunning()) {
        return false;
    }
    const IdeasData &deck = Ideas();
    const IdeaItem *idea = nullptr;
    for (int i = 0; i < deck.count; ++i) {
        if (std::strcmp(deck.items[i].recording_id, recording_id) == 0) {
            idea = &deck.items[i];
        }
    }
    if (idea == nullptr || idea->words_state == IdeaWords::kTranscript || !deck.wifi || !deck.gemini) {
        return false;
    }
    const char *id = KeepLiveId(kLiveIdeas, recording_id);
    if (!s_live_transcribe->begin(id)) {
        return false;
    }
    s_ideas_request = {TranscribePhase::kStarted, id, TranscribeFailure::kGeneric, s_ideas_request.generation + 1, false};
    return true;
}

// The idea's words come with the deck's next read: the request alone lands here.
bool FinishTranscribe(bool succeeded, TranscribeFailure failure)
{
    if (s_ideas_request.phase != TranscribePhase::kStarted) {
        return false;
    }
    Land(s_ideas_request, succeeded, failure);
    return true;
}

void MarkTranscribeTold()
{
    s_ideas_request.told = true;
}

// --- Details ----------------------------------------------------------------------------------------------------------

namespace {

constexpr DetailsItem kNoDetails = {.recording_id = "", .date = nullptr, .time = nullptr, .duration = "", .words = "",
                                    .has_transcript = false, .pinned = false, .kind = RecordTag::kNote};

EXT_RAM_BSS_ATTR DetailsData s_details;           // zero until an Open fills it
EXT_RAM_BSS_ATTR TranscribeRequest s_details_own;  // the request of a recording no list holds a request for: Follow-ups'; it outlives an Open
bool s_details_loaded = false;
DetailsFrom s_details_from = DetailsFrom::kNone;  // the list the next Open is from (OpenDetailsFrom), taken by it
LiveOwner s_details_owner = kLiveDetails;         // whose request the recording on show follows, chosen at its Open

// The recording `id` in a live list, and the day it stands in; nullptr when none holds it. A recording in two of them
// has the same day, time, length, kind, words and pin in each, so the first serves.
const FollowupItem *FindInLists(const char *id, const char *&day)
{
    const FollowupsData *lists[3] = {s_live_followups != nullptr ? &s_live_followups->read() : nullptr,
                                     s_live_notes != nullptr ? &s_live_notes->read() : nullptr,
                                     s_live_todos != nullptr ? &s_live_todos->read() : nullptr};
    for (const FollowupsData *list : lists) {
        for (int d = 0; list != nullptr && d < list->day_count; ++d) {
            for (int i = 0; i < list->days[d].count; ++i) {
                if (std::strcmp(list->days[d].items[i].recording_id, id) == 0) {
                    day = list->days[d].label;
                    return &list->days[d].items[i];
                }
            }
        }
    }
    return nullptr;
}

// The request the recording on show belongs to: the request of the list it was opened from, which Notes and To-dos
// keep, so the list and Details tell and follow one request, or Vibe check's when its request was running for it;
// Follow-ups' recordings have no list request, and Details keeps its own. The owner is the one its Open chose.
TranscribeRequest &RequestOfDetails()
{
    switch (s_details_owner) {
    case kLiveNotes:
        return s_notes_request;
    case kLiveTodos:
        return s_todos_request;
    case kLiveIdeas:
        return s_ideas_request;
    default:
        return s_details_own;
    }
}

// The request that is running now, whichever owner holds it: Vibe check's, Notes', To-dos' or Details' own, since the
// one transcription service runs them all. The archive has one request in flight (the earlier firmware's
// `request_in_flight`), so a request started under one owner holds Transcribe back under the others.
const TranscribeRequest *RunningRequest()
{
    const TranscribeRequest *const owners[] = {&s_ideas_request, &s_notes_request, &s_todos_request, &s_details_own};
    for (const TranscribeRequest *req : owners) {
        if (req->phase == TranscribePhase::kStarted) {
            return req;
        }
    }
    return nullptr;
}

// The owner whose request `req` is, of those RunningRequest names.
LiveOwner OwnerOf(const TranscribeRequest *req)
{
    return req == &s_ideas_request   ? kLiveIdeas
           : req == &s_notes_request ? kLiveNotes
           : req == &s_todos_request ? kLiveTodos
                                     : kLiveDetails;
}

// The live list's recording copied whole, so Details keeps its words while the list is read again under it. The undated
// group and a row with no time become Details' own: no date titles it "Details", no time reads "Time not set"
// (FOLLOUP_UI_PORT §13). On LVGL's task, with the display's lock held.
struct LiveCopy {
    FollowupItem item{};
    std::string id, time, duration, words, day;
    const char *date = nullptr;  // `day`, or nullptr for the undated
    language::Language language = language::Language::kEnglish;  // what the header's words are in
};
LiveCopy s_live_copy;

// The copy's header from `found`, whose words and day's label are in the language shown.
void CopyHeader(const FollowupItem &found, const char *day)
{
    s_live_copy.time = found.time;
    s_live_copy.duration = found.duration;
    s_live_copy.day = day;
    s_live_copy.item.time = s_live_copy.time == static_cast<const char *>(tr::kCommonTimeUnknown) ? nullptr : s_live_copy.time.c_str();
    s_live_copy.item.duration = s_live_copy.duration.c_str();
    s_live_copy.item.kind = found.kind;
    s_live_copy.date = s_live_copy.day == static_cast<const char *>(tr::kCommonDateNotSet) ? nullptr : s_live_copy.day.c_str();
    s_live_copy.language = language::Shown();
}

const FollowupItem *CopyLive(const FollowupItem &found, const char *&day)
{
    s_live_copy.id = found.recording_id;
    s_live_copy.words = found.words;
    s_live_copy.item = found;
    s_live_copy.item.recording_id = s_live_copy.id.c_str();
    s_live_copy.item.words = s_live_copy.words.c_str();
    CopyHeader(found, day);
    day = s_live_copy.date;
    return &s_live_copy.item;
}

// After a change of language the copy's header is read again from the lists, which have it in the new one; a recording
// no list holds any more keeps the words it has (APP_ARCHITECTURE §13).
void RewordCopy()
{
    if (s_live_copy.language == language::Shown()) {
        return;
    }
    const char *day = nullptr;
    if (const FollowupItem *found = FindInLists(s_details.item.recording_id, day); found != nullptr) {
        CopyHeader(*found, day);
        s_details.item.date = s_live_copy.date;
        s_details.item.time = s_live_copy.item.time;
        s_details.item.duration = s_live_copy.item.duration;
        s_details.item.kind = s_live_copy.item.kind;
    }
    s_live_copy.language = language::Shown();
}

// The card's whole words for the recording, or nullptr: the list's then stand.
const char *ReadWhole(const char *recording_id)
{
    return s_live_words != nullptr && s_live_words->read != nullptr ? s_live_words->read(recording_id) : nullptr;
}

// A recording's transcript, copied into Details' own copy.
void TakeLiveWords(const char *words)
{
    s_live_copy.words = words;
    s_live_copy.item.words = s_live_copy.words.c_str();
    s_details.item.words = s_live_copy.words.c_str();
    s_details.item.has_transcript = true;
}

// The copy as its owners have it. A recording's transcript arrives in the live lists, in place: Details takes its words
// from there. One request runs at a time, whichever recording and owner it is for, so a request for another recording
// is no news here: it leaves the request idle and says only that Transcribe has to wait. So does one for this recording
// that another owner holds, which an Open follows (OpenDetails) and so is met only if it began after.
void SyncDetails()
{
    RewordCopy();
    if (!s_details.item.has_transcript) {
        const char *day = nullptr;
        const FollowupItem *found = FindInLists(s_details.item.recording_id, day);
        if (found != nullptr && found->body == FollowupBody::kTranscript) {
            const char *whole = ReadWhole(s_details.item.recording_id);  // the words just written to the card
            TakeLiveWords(whole != nullptr ? whole : found->words);
        }
    }
    s_details.gemini = LiveGeminiReady();
    const TranscribeRequest &owner = RequestOfDetails();
    const bool mine = owner.recording_id != nullptr && std::strcmp(owner.recording_id, s_details.item.recording_id) == 0;
    s_details.transcribe = mine ? owner : kNoRequest;
    const TranscribeRequest *running = RunningRequest();
    s_details.other_busy = running != nullptr && (running != &owner || !mine);
}

}  // namespace

const DetailsData &Details()
{
    if (!s_details_loaded) {
        s_details = {kNoDetails, false, kNoRequest, false};
        return s_details;
    }
    SyncDetails();
    return s_details;
}

void OpenDetailsFrom(DetailsFrom from)
{
    s_details_from = from;
}

bool OpenDetails(const char *recording_id)
{
    const DetailsFrom from = s_details_from;  // this Open's alone: the next push says its own, or nothing
    s_details_from = DetailsFrom::kNone;
    if (recording_id == nullptr) {
        return false;
    }
    const char *day = nullptr;
    const FollowupItem *found = FindInLists(recording_id, day);
    if (found == nullptr) {
        return false;
    }
    const bool transcript = found->body == FollowupBody::kTranscript;
    // A row's pin is the card's `follow_up` in every list, taken as it stands, as the old's Details drew its pin
    // (FOLLOUP_UI_PORT §19): a follow-up the old completed, `follow_up` cleared, stands in Follow-ups with no pin.
    const bool pinned = found->pinned;
    found = CopyLive(*found, day);
    // Details shows the words whole: the card's, the list's when the card cannot give them (FOLLOUP_UI_PORT §19).
    if (const char *whole = transcript ? ReadWhole(found->recording_id) : nullptr; whole != nullptr) {
        s_live_copy.words = whole;
        s_live_copy.item.words = s_live_copy.words.c_str();
    }
    // An outcome of Details' own that was told is over: no Open shows it again. Its generation stays, so the next request's is new.
    if ((s_details_own.phase == TranscribePhase::kSucceeded || s_details_own.phase == TranscribePhase::kFailed) && s_details_own.told) {
        s_details_own = {TranscribePhase::kIdle, nullptr, TranscribeFailure::kGeneric, s_details_own.generation, false};
    }
    // The request is the list's it was opened from, Details' own with none; one that runs for it already is followed,
    // whoever holds it — a save's, Vibe check's, or a list's when opened from elsewhere — so its wait shows here and
    // Transcribe waits (FOLLOUP_UI_PORT §13).
    s_details_owner = from == DetailsFrom::kNotes ? kLiveNotes : from == DetailsFrom::kTodos ? kLiveTodos : kLiveDetails;
    if (const TranscribeRequest *running = RunningRequest(); running != nullptr && std::strcmp(running->recording_id, found->recording_id) == 0) {
        s_details_owner = OwnerOf(running);
    }
    s_details_loaded = true;
    s_details = {{found->recording_id, day, found->time, found->duration, transcript ? found->words : "", transcript, pinned, found->kind}, true, kNoRequest, false};
    SyncDetails();
    return true;
}

// The session's start, on the request of the list the recording was opened from, or Details' own; the live rows say
// "Transcribing…" (FOLLOUP_UI_PORT §19, slice 5).
bool StartDetailsTranscription()
{
    (void)Details();
    if (!s_details_loaded || s_details.item.has_transcript || !s_details.gemini || RunningRequest() != nullptr) {
        return false;
    }
    if (s_live_transcribe == nullptr || TranscriptionRunning() || !s_live_transcribe->begin(s_details.item.recording_id)) {
        return false;
    }
    if (s_details_owner == kLiveNotes || s_details_owner == kLiveTodos) {
        // A list's outcome nobody has seen is held, not replaced.
        StartListRequest(s_details_owner, s_details.item.recording_id, false);
    } else {
        TranscribeRequest &req = RequestOfDetails();
        req = {TranscribePhase::kStarted, KeepLiveId(s_details_owner, s_details.item.recording_id),
               TranscribeFailure::kGeneric, req.generation + 1, false};
    }
    SyncDetails();
    return true;
}

// A list's request lands as the list lands it, and Vibe check's as Vibe check lands it; Follow-ups' recordings have
// Details' own, which also lands here while it runs under a recording another owner's request is shown for.
bool FinishDetailsTranscription(bool succeeded, TranscribeFailure failure)
{
    (void)Details();
    const TranscribeRequest &owner = RequestOfDetails();
    const bool runs = owner.phase == TranscribePhase::kStarted;
    if (&owner == &s_notes_request && (runs || s_details_own.phase != TranscribePhase::kStarted)) {
        return FinishNoteTranscription(succeeded, failure);
    }
    if (&owner == &s_todos_request && (runs || s_details_own.phase != TranscribePhase::kStarted)) {
        return FinishTodoTranscription(succeeded, failure);
    }
    if (&owner == &s_ideas_request && runs) {
        return FinishTranscribe(succeeded, failure);
    }
    if (s_details_own.phase != TranscribePhase::kStarted) {
        return false;
    }
    Land(s_details_own, succeeded, failure);  // the words come from the live lists, which have them before the outcome lands
    SyncDetails();
    return true;
}

void MarkDetailsTold()
{
    (void)Details();
    RequestOfDetails().told = true;
    if (s_details_loaded) {
        SyncDetails();
    }
}

// --- Record -----------------------------------------------------------------------------------------------------------

namespace {

RecordData s_record = {RecordPhase::kIdle, false, false, RecordTag::kNote, 1};
const char *s_last_saved = nullptr;
RecordTag s_last_tag = RecordTag::kNote;

// A to-do goes to To-dos' list; a note and an idea to Notes', which lists both kinds (FOLLOUP_UI_PORT §14).
bool IsTodo(RecordTag tag) { return tag == RecordTag::kTask; }

TranscribeRequest &ListRequest(RecordTag tag)
{
    return IsTodo(tag) ? s_todos_request : s_notes_request;
}

}  // namespace

// On the device the service's own request counts too: it starts before the model's and ends a moment before its
// outcome lands.
bool TranscriptionRunning()
{
    return RunningRequest() != nullptr || (s_live_transcribe != nullptr && s_live_transcribe->running());
}

TranscribeOwner RunningTranscription()
{
    if (s_ideas_request.phase == TranscribePhase::kStarted) {
        return TranscribeOwner::kIdeas;
    }
    if (s_notes_request.phase == TranscribePhase::kStarted) {
        return TranscribeOwner::kNotes;
    }
    if (s_todos_request.phase == TranscribePhase::kStarted) {
        return TranscribeOwner::kTodos;
    }
    return s_details_own.phase == TranscribePhase::kStarted ? TranscribeOwner::kDetails : TranscribeOwner::kNone;
}

const RecordData &Record()
{
    s_record.card = s_live_record != nullptr && s_live_record->card();
    s_record.gemini = LiveGeminiReady();
    return s_record;
}

void SetLiveRecord(const LiveRecord *live)
{
    s_live_record = live;
}

RecordStart StartRecording()
{
    (void)Record();
    if (!s_voice.mic && s_record.card && s_record.phase == RecordPhase::kIdle) {
        return RecordStart::kMicOff;  // only where a hold would otherwise start: no card stays the mic's slash alone
    }
    if (!s_record.card || s_record.phase != RecordPhase::kIdle) {
        return RecordStart::kNotNow;
    }
    const RecordStart started = s_live_record->start(TranscriptionRunning());
    if (started == RecordStart::kStarted) {
        s_record.phase = RecordPhase::kRecording;
    }
    return started;
}

// `held_ms` is the press's: the recorder times the clip itself.
RecordStop StopRecording(int32_t held_ms)
{
    (void)held_ms;
    if (s_record.phase != RecordPhase::kRecording || s_live_record == nullptr) {
        return RecordStop::kNotRecording;
    }
    int8_t seconds = 1;
    const RecordStop stopped = s_live_record->stop(&seconds);
    s_record.seconds = seconds;
    s_record.phase = stopped == RecordStop::kChoose ? RecordPhase::kChoosing : RecordPhase::kIdle;
    return stopped;
}

bool DiscardRecording()
{
    if (s_record.phase != RecordPhase::kChoosing) {
        return false;
    }
    s_record.phase = RecordPhase::kIdle;
    if (s_live_record != nullptr) {
        s_live_record->discard();
    }
    return true;
}

bool SaveRecording(RecordTag tag)
{
    if (s_record.phase != RecordPhase::kChoosing) {
        return false;
    }
    s_record.phase = RecordPhase::kSaving;
    s_record.tag = tag;
    if (s_live_record != nullptr) {
        s_live_record->save(tag);
    }
    return true;
}

// The card holds the recording now; its row comes with the lists' next listing. With Gemini ready the session started
// its transcription with the save: the list's request, so its one-at-a-time guard sees it.
RecordSaved FinishRecordSave(bool succeeded)
{
    if (s_record.phase != RecordPhase::kSaving) {
        return RecordSaved::kNone;
    }
    s_record.phase = RecordPhase::kIdle;
    if (!succeeded || s_live_record == nullptr) {
        return RecordSaved::kFailed;
    }
    const RecordTag tag = s_record.tag;
    s_last_saved = s_live_record->saved_id();
    s_last_tag = tag;
    if (s_last_saved == nullptr || s_live_transcribe == nullptr || !s_live_transcribe->after_save()) {
        return RecordSaved::kSaved;
    }
    // The list's outcome nobody has seen is held.
    StartListRequest(IsTodo(tag) ? kLiveTodos : kLiveNotes, s_last_saved, true);
    return RecordSaved::kTranscribing;
}

const TranscribeRequest *RecordTranscription()
{
    if (s_last_saved == nullptr) {
        return nullptr;
    }
    const TranscribeRequest &req = ListRequest(s_last_tag);
    return req.after_save && req.recording_id != nullptr && std::strcmp(req.recording_id, s_last_saved) == 0 ? &req : nullptr;
}

bool FinishRecordTranscription(bool succeeded, TranscribeFailure failure)
{
    const TranscribeRequest *req = RecordTranscription();
    if (req == nullptr || req->phase != TranscribePhase::kStarted) {
        return false;
    }
    return IsTodo(s_last_tag) ? FinishTodoTranscription(succeeded, failure) : FinishNoteTranscription(succeeded, failure);
}

// Record tells its own request, on whatever screen is on top: that request's outcome is told, and an outcome the list
// holds ahead of it waits for the list (MarkNotesTold would take that one instead).
void MarkRecordTold()
{
    ListRequest(s_last_tag).told = true;
}

const char *LastSavedRecording()
{
    return s_last_saved;
}

RecordTag LastSavedTag()
{
    return s_last_tag;
}

// --- Settings ---------------------------------------------------------------------------------------------------------

namespace {

SettingsData s_settings;

bool Radio()
{
    return s_live_wifi != nullptr && s_live_wifi->radio();
}

}  // namespace

// With no LiveSettings no card, and with no LiveWifi the radio and the access point off and the access point unnamed.
const SettingsData &Settings()
{
    s_settings = {.wifi = Radio(),
                  .access_point = false,
                  .ap_name = "",
                  .ap_address = "",
                  .ap_password = "",
                  .card = false,
                  .free_words = nullptr,
                  .used_percent = 0,
                  .format = {FormatPhase::kIdle, FormatFailure::kGeneric, 0, false}};
    if (s_live_settings != nullptr) {
        s_live_settings->storage(&s_settings);
    }
    if (s_live_wifi != nullptr) {
        s_live_wifi->access_point(&s_settings);
    }
    return s_settings;
}

void SetLiveSettings(const LiveSettings *live)
{
    s_live_settings = live;
}

const VoiceData &Voice()
{
    return s_voice;
}

bool SetMic(bool on)
{
    if (s_live_voice != nullptr && !s_live_voice->store(VoiceSetting::kMic, on)) {
        return false;  // refused: the mic stays as it was, kept and in use
    }
    s_voice.mic = on;
    return true;
}

bool SetWakeWord(bool on)
{
    if (s_live_voice != nullptr && !s_live_voice->store(VoiceSetting::kWakeWord, on)) {
        return false;
    }
    s_voice.wake_word = on;
    return true;
}

// The kept settings are read once, as the live voice is set at boot.
void SetLiveVoice(const LiveVoice *live)
{
    s_live_voice = live;
    if (live != nullptr) {
        live->load(&s_voice);
    }
}

bool ListenForWakeWord(bool want)
{
    return s_live_voice != nullptr && s_live_voice->listen(want);
}

bool TakeWakeWord()
{
    return s_live_voice != nullptr && s_live_voice->heard();
}

uint16_t MicSwing()
{
    return s_live_voice != nullptr ? s_live_voice->swing() : 0;
}

void ReleaseWakeWordMic()
{
    if (s_live_voice != nullptr) {
        s_live_voice->release();
    }
}

// Off ends the access point with the station (`StopWifiNow`).
void SetWifi(bool on)
{
    if (s_live_wifi != nullptr) {
        s_live_wifi->set_radio(on);
    }
}

// The earlier firmware's `SetAccessPointEnabled(true)` sets `s_wifi_enabled`: the radio comes on first, and an access
// point whose radio cannot come on stays off.
void SetAccessPoint(bool on)
{
    if (s_live_wifi == nullptr) {
        return;
    }
    if (on && !Radio()) {
        s_live_wifi->set_radio(true);
    }
    s_live_wifi->set_access_point(on && Radio());
}

bool StartFormat()
{
    return s_live_settings != nullptr && s_live_settings->start_format();
}

// Read into a copy of its own, so a screen's reference to Settings()' data is left as it was.
bool Formatting()
{
    if (s_live_settings == nullptr) {
        return false;
    }
    SettingsData data = {};
    s_live_settings->storage(&data);
    return data.format.phase == FormatPhase::kStarted;
}

void MarkFormatTold()
{
    if (s_live_settings != nullptr) {
        s_live_settings->told();
    }
}

// --- Archive --------------------------------------------------------------------------------------------------------

bool Archiving()
{
    if (s_live_settings == nullptr) {
        return false;
    }
    SettingsData data = {};
    s_live_settings->storage(&data);
    return data.archive.phase == ArchivePhase::kMoving;
}

bool FileScanning()
{
    if (s_live_settings == nullptr) {
        return false;
    }
    SettingsData data = {};
    s_live_settings->storage(&data);
    return data.scan.phase == FileScanPhase::kStarting || data.scan.phase == FileScanPhase::kScanning;
}

bool NothingResponds()
{
    return Formatting() || Archiving() || FileScanning();
}

FileScanRefusal CheckFileScan()
{
    if (s_live_settings == nullptr || !Settings().card) {
        return FileScanRefusal::kNoCard;
    }
    return TranscriptionRunning() ? FileScanRefusal::kTranscribing : FileScanRefusal::kNone;
}

bool StartFileScan()
{
    return s_live_settings != nullptr && s_live_settings->start_scan != nullptr && s_live_settings->start_scan();
}

void StopFileScan()
{
    if (s_live_settings != nullptr && s_live_settings->stop_scan != nullptr) {
        s_live_settings->stop_scan();
    }
}

bool ShowFileScan()
{
    return s_live_settings != nullptr && s_live_settings->show_scan != nullptr && s_live_settings->show_scan();
}

void MarkFileScanTold()
{
    if (s_live_settings != nullptr && s_live_settings->scan_told != nullptr) {
        s_live_settings->scan_told();
    }
}

ArchiveRefusal CheckArchive(int *count)
{
    *count = 0;
    if (s_live_settings == nullptr || s_live_settings->archivable_now == nullptr || !Settings().card) {
        return ArchiveRefusal::kNoCard;
    }
    *count = s_live_settings->archivable_now();
    if (*count < 0) {
        return ArchiveRefusal::kUnchecked;
    }
    if (TranscriptionRunning()) {
        return ArchiveRefusal::kTranscribing;
    }
    return *count == 0 ? ArchiveRefusal::kNothing : ArchiveRefusal::kNone;
}

bool StartArchive(int count)
{
    return s_live_settings != nullptr && s_live_settings->start_archive != nullptr &&
           s_live_settings->start_archive(count);
}

void MarkArchiveTold()
{
    if (s_live_settings != nullptr && s_live_settings->archive_told != nullptr) {
        s_live_settings->archive_told();
    }
}

int ArchivableCount()
{
    return s_live_settings != nullptr && s_live_settings->archivable != nullptr ? s_live_settings->archivable() : -1;
}

int ArchiveToldMark()
{
    return s_live_settings != nullptr && s_live_settings->told_mark != nullptr ? s_live_settings->told_mark() : 0;
}

void KeepArchiveToldMark(int mark)
{
    if (s_live_settings != nullptr && s_live_settings->keep_mark != nullptr) {
        s_live_settings->keep_mark(mark);
    }
}

bool UnseenCard()
{
    return s_live_settings != nullptr && s_live_settings->unseen_card != nullptr && s_live_settings->unseen_card();
}

void MarkUnseenCardTold()
{
    if (s_live_settings != nullptr && s_live_settings->unseen_told != nullptr) {
        s_live_settings->unseen_told();
    }
}

void MarkKeyTold()
{
    if (s_live_settings != nullptr && s_live_settings->key_told != nullptr) {
        s_live_settings->key_told();
    }
}

// --- Wi-Fi ------------------------------------------------------------------------------------------------------------

namespace {

constexpr WifiData kNoWifi = {false, ScanPhase::kDone, nullptr, 0, -1, 0, {ConnectPhase::kIdle, ConnectFailure::kGeneric, nullptr, 0, false},
                              {nullptr, 0, false, false}, "", ""};

}  // namespace

const WifiData &Wifi()
{
    return s_live_wifi != nullptr ? s_live_wifi->read() : kNoWifi;
}

bool StartScan()
{
    return s_live_wifi != nullptr && s_live_wifi->scan();
}

bool StartConnect(const char *ssid, const char *password)
{
    return s_live_wifi != nullptr && s_live_wifi->connect(ssid, password);
}

bool Disconnect()
{
    return s_live_wifi != nullptr && s_live_wifi->disconnect();
}

bool Forget(const char *ssid)
{
    return s_live_wifi != nullptr && s_live_wifi->forget(ssid);
}

void MarkConnectTold()
{
    if (s_live_wifi != nullptr) {
        s_live_wifi->connect_told();
    }
}

void MarkDisconnectTold()
{
    if (s_live_wifi != nullptr) {
        s_live_wifi->disconnect_told();
    }
}

bool WifiSaved(const char *ssid)
{
    return s_live_wifi != nullptr && s_live_wifi->saved(ssid);
}

void WifiOpened()
{
    if (s_live_wifi != nullptr) {
        (void)s_live_wifi->scan();  // the old's page scanned as it opened; the scan's own state says what it does
    }
}

void SetLiveWifi(const LiveWifi *live)
{
    s_live_wifi = live;
}

// --- Time -------------------------------------------------------------------------------------------------------------

namespace {

// The earlier firmware's catalogue of zones in its order (`kTimezones` in `timezone_service.cpp`), in the words `time_strings2.md` gives: the Australian three without "Time", the two Europes at 19
// characters the widest.
constexpr const language::Text *kZones[kTimeZoneCount] = {
    &tr::kZoneEastern, &tr::kZoneCentral, &tr::kZoneMountain, &tr::kZonePacific, &tr::kZoneAlaska, &tr::kZoneHawaii, &tr::kZoneUtc,
    &tr::kZoneUk, &tr::kZoneEuropeCentral, &tr::kZoneEuropeEastern, &tr::kZoneJapan, &tr::kZoneChina, &tr::kZoneAuEast,
    &tr::kZoneAuCentral, &tr::kZoneAuWest,
};

constexpr TimeClock kNeverSet = {2020, 1, 1, 12, 0, false};  // the rollers' start when the clock was never set: 12:00 AM, 01/01/2020 (the person, 2026-11-30)

TimeData s_time = {0, false, kNeverSet, 0, false, {TimePhase::kIdle, 0, false}, {TimePhase::kIdle, 0, false}, 0};  // the save and the sync are the model's
TimeData s_time_view;
uint32_t s_time_revision = 0;
uint32_t s_page_time_revision = 0;

// A network joined on the live Wi-Fi.
bool WifiConnected()
{
    if (s_live_wifi == nullptr) {
        return false;
    }
    const WifiData &wifi = s_live_wifi->read();
    return wifi.wifi && wifi.in_use >= 0;
}

}  // namespace

const char *const *TimeZoneNames()
{
    static const char *names[kTimeZoneCount];
    for (int i = 0; i < kTimeZoneCount; ++i) {
        names[i] = *kZones[i];
    }
    return names;
}

const TimeData &Time()
{
    s_time_view = s_time;
    s_time_view.connected = WifiConnected();
    if (s_live_clock != nullptr) {
        s_time_view.zone = static_cast<int8_t>(s_live_clock->zone());
        s_time_view.clock_set = s_live_clock->read(&s_time_view.clock);
    }
    if (!s_time_view.clock_set) {
        s_time_view.clock = kNeverSet;  // the rollers start where a clock never set starts
    }
    s_time_view.clock_revision = s_time_revision;
    s_time_view.page_revision = s_page_time_revision;
    return s_time_view;
}

// The zone first, keeping the wall clock. With Wi-Fi joined the network is asked and the rollers are skipped, as the
// old's ApplySettingsPatch did; a zone NVS refuses, or a sync that cannot start, is the sync's failure. With none, the
// clock when a roller was edited: the rollers are a wall time in the zone just kept. A refused zone keeps nothing, so a
// retry is safe; a refused clock keeps the zone, and the retry writes the same rollers.
bool SaveTime(int zone, const TimeClock &rollers, bool time_edited)
{
    const TimeData &now = Time();
    if (s_live_clock == nullptr || s_time.sync.phase == TimePhase::kStarted) {
        return false;
    }
    const bool picked = zone >= 0 && zone < kTimeZoneCount;  // none picked: the zone as it is, never written back
    time_edited = time_edited || !now.clock_set;  // a clock never set has no time to leave running: the rollers' is kept
    bool written = !picked || s_live_clock->write_zone(static_cast<int8_t>(zone));
    written = written && (!time_edited || s_live_clock->write(rollers));
    s_time.save = {written ? TimePhase::kSucceeded : TimePhase::kFailed, s_time.save.generation + 1, false};
    return true;
}

bool SyncTime(int zone)
{
    const TimeData &now = Time();
    if (s_live_clock == nullptr || s_time.sync.phase == TimePhase::kStarted) {
        return false;
    }
    if (!now.connected) {
        s_time.sync = {TimePhase::kOffline, s_time.sync.generation + 1, false};
        return true;
    }
    const bool picked = zone >= 0 && zone < kTimeZoneCount;  // none picked: the zone as it is, never written back
    const bool asked = (!picked || s_live_clock->write_zone(static_cast<int8_t>(zone))) && s_live_clock->sync();
    s_time.sync = {asked ? TimePhase::kStarted : TimePhase::kFailed, s_time.sync.generation + 1, false};
    return true;
}

void SetLiveClock(const LiveClock *clock)
{
    s_live_clock = clock;
}

bool LandNetworkTime(bool succeeded, bool asked)
{
    if (s_live_clock == nullptr) {
        return false;
    }
    bool changed = false;
    const bool pressed = asked && s_time.sync.phase == TimePhase::kStarted;  // the person's Sync asked for this time
    if (pressed) {
        s_time.sync = {succeeded ? TimePhase::kSucceeded : TimePhase::kFailed, s_time.sync.generation + 1, false};
        changed = true;
    }
    // Time's rollers move only on entering the page and on a Sync the person pressed (FOLLOUP_UI_PORT §17): a network
    // time that lands unasked, as at a Wi-Fi join, sets the clock and leaves them where they stand.
    if (succeeded && pressed) {
        ++s_time_revision;
    }
    return changed || succeeded;
}

void LandPageTime()
{
    ++s_page_time_revision;
}

void MarkTimeSaveTold()
{
    s_time.save.told = true;
}

void MarkTimeSyncTold()
{
    s_time.sync.told = true;
}

// --- Welcome (FOLLOUP_UI_PORT §18) ------------------------------------------------------------------------------------

namespace {

WelcomeData s_welcome = {false, false, 0};  // how Welcome was opened and its card; the flag is LiveWelcome's

}  // namespace

const WelcomeData &Welcome()
{
    s_welcome.seen = s_live_welcome != nullptr && s_live_welcome->seen();
    return s_welcome;
}

void SetLiveWelcome(const LiveWelcome *live)
{
    s_live_welcome = live;
}

void OpenWelcome(bool from_settings)
{
    s_welcome.from_settings = from_settings;
    s_welcome.card = 0;
}

void MarkWelcomeSeen()
{
    if (s_welcome.from_settings || s_live_welcome == nullptr) {
        return;
    }
    s_live_welcome->mark_seen();
}

}  // namespace folloup
