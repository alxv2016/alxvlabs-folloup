#include "mock_model.h"

#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>

#include "record_rules.h"
#include "time_rules.h"
#include "words.h"

// The working decks stand in PSRAM, not internal RAM (FOLLOUP_UI_PORT §4): EXT_RAM_BSS_ATTR with CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY. The host has no esp_attr.h and the
// decks stay where the compiler puts them.
#if __has_include("esp_attr.h")
#include "esp_attr.h"
#else
#define EXT_RAM_BSS_ATTR
#endif

namespace folloup {
namespace {

using widgets::DeviceStatus;
using widgets::WifiState;

// Each field by name, in the struct's order: the counts are the same type and a positional list could swap them.
constexpr HomeData kP1 = {.weekday = "Sunday", .date = "Nov 29, 2026", .todos_done = 2, .todos_total = 5, .followups = 3, .notes = 12, .todos = 5,
                          .greeting = -1, .date_set = true, .banner = Banner::kNone};
constexpr HomeData kP2 = {.weekday = "Sunday", .date = "Nov 29, 2026", .todos_done = 0, .todos_total = 0, .followups = -1, .notes = 3, .todos = -1,
                          .greeting = -1, .date_set = true, .banner = Banner::kNone};
// The extremes: the date unset, the widest counts, and a greeting of two lines ("What's on your mind?").
constexpr HomeData kP3 = {.weekday = "", .date = "", .todos_done = 12, .todos_total = 128, .followups = 99, .notes = 128, .todos = 128,
                          .greeting = 0, .date_set = false, .banner = Banner::kNone};
constexpr HomeData kE = {.weekday = "Sunday", .date = "Nov 29, 2026", .todos_done = 0, .todos_total = 0, .followups = -1, .notes = -1, .todos = -1,
                         .greeting = -1, .date_set = true, .banner = Banner::kFirstCapture};
constexpr HomeData kN = {.weekday = "Sunday", .date = "Nov 29, 2026", .todos_done = 0, .todos_total = 0, .followups = -1, .notes = -1, .todos = -1,
                         .greeting = -1, .date_set = true, .banner = Banner::kNoCard};

// B1 to B5 (the brief's mock data).
const DeviceStatus kB1 = {"10:42 AM", WifiState::kConnected, true, 82, false};
const DeviceStatus kB2 = {"9:05 AM", WifiState::kOff, false, 15, false};
const DeviceStatus kB3 = {"12:00 PM", WifiState::kPhoneSetup, false, 100, true};
const DeviceStatus kB4 = {nullptr, WifiState::kNotConnected, false, -1, false};
const DeviceStatus kB5 = {"12:00 PM", WifiState::kConnected, true, 100, false};
// What each variant sets Status() to; the bar says Gemini is not ready with no star. B6 is Summary's and Vibe check's own: connected, no Gemini.
const DeviceStatus kB6 = {"10:42 AM", WifiState::kConnected, false, 82, false};
// The bars in `Bar`'s order, then B6: a table row names its bar by a byte.
const DeviceStatus *const kBars[] = {&kB1, &kB2, &kB3, &kB4, &kB5, &kB6};
constexpr Bar kBarB6 = static_cast<Bar>(5);

const HomeData *s_home = &kP1;
const DeviceStatus *s_status = &kB1;

// --- Follow-ups -------------------------------------------------------------------------------------------------------------------------

using B = FollowupBody;

// F1: twelve over four days. A completed recording keeps its place (the third of Today, the last of Tue 24 Nov).
// Each item by field name, in the struct's order: the strings are the same type and the two flags are too, so a positional list could swap them.
constexpr FollowupItem kToday[] = {
    {.recording_id = "rec-01", .time = "9:15 AM", .duration = "8 s", .tag = "To-do", .words = "Send Maya the revised budget by Friday",
     .audio_only = false, .body = B::kTranscript, .checked = false},
    {.recording_id = "rec-02", .time = "8:40 AM", .duration = "4 s", .tag = "Idea", .words = "A shared list for the team offsite",
     .audio_only = false, .body = B::kTranscript, .checked = false},
    {.recording_id = "rec-03", .time = "8:02 AM", .duration = "10 s", .tag = "To-do", .words = "Call the bank about the card limit",
     .audio_only = false, .body = B::kTranscript, .checked = true}};
constexpr FollowupItem kSat28[] = {
    {.recording_id = "rec-04", .time = "6:30 PM", .duration = "6 s", .tag = "To-do", .words = "Ask Sam for the design files",
     .audio_only = false, .body = B::kTranscript, .checked = false},
    {.recording_id = "rec-05", .time = "4:10 PM", .duration = "2 s", .tag = "Note", .words = "",
     .audio_only = true, .body = B::kNone, .checked = false},
    {.recording_id = "rec-06", .time = "11:05 AM", .duration = "9 s", .tag = "Note", .words = "Water the plants on the balcony",
     .audio_only = false, .body = B::kTranscript, .checked = false},
    {.recording_id = "rec-07", .time = "9:20 AM", .duration = "5 s", .tag = "Idea", .words = "Book the venue before the price goes up",
     .audio_only = false, .body = B::kTranscript, .checked = false}};
constexpr FollowupItem kThu26[] = {
    {.recording_id = "rec-08", .time = "5:45 PM", .duration = "7 s", .tag = "To-do", .words = "Renew the parking permit online",
     .audio_only = false, .body = B::kTranscript, .checked = false},
    {.recording_id = "rec-09", .time = "1:15 PM", .duration = "3 s", .tag = "Note", .words = "",
     .audio_only = true, .body = B::kTranscribing, .checked = false}};
constexpr FollowupItem kTue24[] = {
    {.recording_id = "rec-10", .time = "7:50 PM", .duration = "1 s", .tag = "Idea", .words = "A reading corner by the window",
     .audio_only = false, .body = B::kTranscript, .checked = false},
    {.recording_id = "rec-11", .time = "3:30 PM", .duration = "6 s", .tag = "To-do", .words = "Send the signed lease back to Priya",
     .audio_only = false, .body = B::kTranscript, .checked = false},
    {.recording_id = "rec-12", .time = "10:00 AM", .duration = "10 s", .tag = "To-do", .words = "Pick up the dry cleaning on Thursday",
     .audio_only = false, .body = B::kTranscript, .checked = true}};
constexpr FollowupDay kF1Days[] = {{"Today", kToday, 3}, {"Sat 28 Nov", kSat28, 4}, {"Thu 26 Nov", kThu26, 2}, {"Tue 24 Nov", kTue24, 3}};

// F4: the widest header line (an 8-character time, "10 s" and "To-do"), a completed row, "Transcribing…", a day of another year.
constexpr FollowupItem kExtremeToday[] = {
    {.recording_id = "rec-41", .time = "10:42 AM", .duration = "10 s", .tag = "To-do", .words = "Send Maya the revised budget by Friday",
     .audio_only = false, .body = B::kTranscript, .checked = false},
    {.recording_id = "rec-42", .time = "12:00 PM", .duration = "10 s", .tag = "To-do", .words = "Call the bank about the card limit",
     .audio_only = false, .body = B::kTranscript, .checked = true},
    {.recording_id = "rec-43", .time = "11:30 AM", .duration = "10 s", .tag = "Note", .words = "",
     .audio_only = true, .body = B::kTranscribing, .checked = false}};
constexpr FollowupItem kExtremeOld[] = {
    {.recording_id = "rec-44", .time = "11:30 AM", .duration = "7 s", .tag = "Idea", .words = "A reading corner by the window",
     .audio_only = false, .body = B::kTranscript, .checked = false}};
constexpr FollowupDay kF4Days[] = {{"Today", kExtremeToday, 3}, {"Wed 26 Nov 2025", kExtremeOld, 1}};

// A working copy of a variant's list: what Followups() or Notes() returns, and what a recording completed, flagged or deleted changes. Sixteen recordings over six days
// are the most the mock holds (F1 has twelve, N1 eleven); the ported logic has no such bound, and the timeline's cost per row is FOLLOUP_UI_PORT §7's. Follow-ups,
// Notes and To-dos each keep one, and the one set of steps below serves all three. A deck is all zeros until Load() fills it, which a PSRAM variable must be (it is zero initialized,
// never given a value at start), so `data.days` is set by Load() and the screens read a deck only after Use() has loaded it.
constexpr int kMaxItems = 16, kMaxDays = 6;
struct Deck {
    FollowupItem items[kMaxItems]{};
    FollowupDay days[kMaxDays]{};
    FollowupsData data{};

    // Points each day at its recordings in the working copy, which stand one day after another.
    void Relink()
    {
        int at = 0;
        for (int d = 0; d < data.day_count; ++d) {
            days[d].items = &items[at];
            at += days[d].count;
        }
    }

    // Loads a variant's table, a constexpr one and never the working copy, into the working copy.
    void Load(const FollowupDay *src, int day_count)
    {
        std::memset(items, 0, sizeof items);
        std::memset(days, 0, sizeof days);
        int n = 0, d = 0;
        for (int i = 0; i < day_count && d < kMaxDays; ++i) {
            const int first = n;
            for (int k = 0; k < src[i].count && n < kMaxItems; ++k) {
                items[n++] = src[i].items[k];
            }
            if (n > first) {
                days[d++] = {src[i].label, nullptr, n - first};
            }
        }
        data.days = days;
        data.day_count = d;
        Relink();
    }

    // The recording `id` in the working copy, or nullptr.
    FollowupItem *Find(const char *id)
    {
        for (FollowupItem &item : items) {
            if (item.recording_id != nullptr && std::strcmp(item.recording_id, id) == 0) {
                return &item;
            }
        }
        return nullptr;
    }

    // A transcription of the recording `id` lands: its `words` and the transcript glyph when it succeeded, audio only with no words when it did not. A recording gone from the deck, deleted
    // or moved while it was transcribed, has no row to give them to.
    void LandTranscript(const char *id, bool succeeded, const char *words)
    {
        if (FollowupItem *item = Find(id); item != nullptr) {
            item->audio_only = !succeeded;
            item->body = succeeded ? B::kTranscript : B::kNone;
            item->words = succeeded ? words : "";
        }
    }

    // A recording saved now stands first, in "Today": the day's first, or a day of its own above the rest. False when the mock's bound holds no more.
    bool AddToday(const FollowupItem &item)
    {
        int total = 0;
        for (int d = 0; d < data.day_count; ++d) {
            total += days[d].count;
        }
        const bool today = data.day_count > 0 && std::strcmp(days[0].label, "Today") == 0;
        if (total >= kMaxItems || (!today && data.day_count >= kMaxDays)) {
            return false;
        }
        std::memmove(&items[1], &items[0], sizeof(FollowupItem) * static_cast<size_t>(total));
        items[0] = item;
        if (today) {
            ++days[0].count;
        } else {
            std::memmove(&days[1], &days[0], sizeof(FollowupDay) * static_cast<size_t>(data.day_count));
            days[0] = {"Today", nullptr, 1};
            ++data.day_count;
        }
        Relink();
        return true;
    }

    // The recording goes, and its day with it when it was the day's last; the rest stand one place nearer. False when no recording has the id.
    bool Remove(const char *id)
    {
        FollowupItem *gone = Find(id);
        if (gone == nullptr) {
            return false;
        }
        const FollowupDay &last_day = days[data.day_count - 1];
        const int last = static_cast<int>(last_day.items - items) + last_day.count - 1;
        int d = 0;
        for (int first = 0; first + days[d].count <= gone - items; ++d) {
            first += days[d].count;
        }
        std::memmove(gone, gone + 1, sizeof(FollowupItem) * static_cast<size_t>(last - (gone - items)));
        std::memset(&items[last], 0, sizeof(FollowupItem));
        if (--days[d].count == 0) {
            std::memmove(&days[d], &days[d + 1], sizeof(FollowupDay) * static_cast<size_t>(data.day_count - d - 1));
            std::memset(&days[--data.day_count], 0, sizeof(FollowupDay));
        }
        Relink();
        return true;
    }
};
EXT_RAM_BSS_ATTR Deck s_followups;
bool s_followups_loaded = false;
const LiveFollowups *s_live_followups = nullptr;  // set by live_model on the device (FOLLOUP_UI_PORT §19)
const LiveNotes *s_live_notes = nullptr;
const LiveTodos *s_live_todos = nullptr;
const LiveIdeas *s_live_ideas = nullptr;
const LiveTranscribe *s_live_transcribe = nullptr;
bool LiveFollowupsOn();
bool LiveNotesOn();
bool LiveTodosOn();
bool LiveIdeasOn();
bool LiveTranscribeOn();
// The live transcription's link, both off while none is set.
void LiveLink(bool *wifi, bool *gemini);
// Each owner's live request names its recording by its own copy: a row's string goes with the list's next change, and
// a request outlives it (one for Vibe check's, Notes', To-dos' and Details' own, in that order).
enum LiveOwner : uint8_t { kLiveIdeas, kLiveNotes, kLiveTodos, kLiveDetails, kLiveOwners };
std::string s_live_request_ids[kLiveOwners];
const char *KeepLiveId(LiveOwner owner, const char *recording_id)
{
    s_live_request_ids[owner] = recording_id;
    return s_live_request_ids[owner].c_str();
}
FollowupWrite s_followup_delete = FollowupWrite::kDone, s_followup_complete = FollowupWrite::kDone;  // what the variant answers Delete and Mark complete

// --- The Sticky -------------------------------------------------------------------------------------------------------------------------

using W = StickyWords;
using T = StickyTag;
constexpr StickyItem kSticky5[5] = {
    {"Today", "9:15 AM", "8 s", T::kTodo, true, W::kTranscript, "Send Maya the revised budget by Friday"},
    {"Today", "8:40 AM", "6 s", T::kIdea, true, W::kTranscript,
     "A shared list for the team offsite, so everyone can add what they want to bring and we stop doubling up on snacks"},
    {"Today", "8:02 AM", "2 s", T::kNote, false, W::kNone, ""},
    {"Sat 28 Nov", "6:30 PM", "1 s", T::kTodo, true, W::kTranscript, "Call the bank about the card limit"},
    {"Sat 28 Nov", "4:10 PM", "5 s", T::kTodo, true, W::kTranscript, "Ask Sam for the design files"}};
// S5: the second follow-up's transcript runs to three pages of the card's thirteen lines.
constexpr StickyItem kStickyLong[5] = {
    kSticky5[0],
    {"Today", "8:40 AM", "6 s", T::kIdea, true, W::kTranscript,
     "A shared list for the team offsite, so everyone can add what they want to bring and we stop doubling up on snacks. Ask Priya whether the "
     "venue has a fridge we can use, and whether we can get in the night before to set up the tables. Remind everyone about the parking: the lot "
     "by the lake fills by nine, so car pools from the office leave at eight. Bring the spare extension leads from the cupboard, the speaker, and "
     "the printed maps for the walk in the afternoon. Last year the walk ran long, so plan the lunch for one and keep the talks short."},
    kSticky5[2], kSticky5[3], kSticky5[4]};
// S6: ninety-nine follow-ups, every one the widest — one item stands for them all (`repeat`), so the ninety-nine cost no RAM.
constexpr StickyItem kExtreme = {"Wed 26 Nov 2025", "10:42 AM", "10 s", T::kTodo, true, W::kTranscript, "Send Maya the revised budget by Friday"};
constexpr int kExtremeCount = 99;

constexpr StickyData kS1 = {kSticky5, 5, false, false};
constexpr StickyData kS2 = {kSticky5, 1, false, false};
constexpr StickyData kS3 = {nullptr, 0, false, false};
constexpr StickyData kS4 = {nullptr, 0, true, false};
constexpr StickyData kS5 = {kStickyLong, 5, false, false};
constexpr StickyData kS6 = {&kExtreme, kExtremeCount, false, true};
const StickyData *s_sticky = &kS1;
const LiveSticky *s_live_sticky = nullptr;  // set by live_model on the device (FOLLOUP_UI_PORT §19)

// --- Summary ----------------------------------------------------------------------------------------------------------------------------

// The earlier firmware's summaries are Gemini's own words about the person's notes and to-dos; these are placeholders of the right length.
constexpr const char *kNotesShort =
    "You planned the team offsite: a shared list for what to bring, a fridge at the venue, car pools at eight, and maps for the afternoon walk. Maya needs "
    "the revised budget by Friday.";
constexpr const char *kNotesNew =
    "You planned the team offsite and the budget: a shared list for what to bring, car pools at eight, maps for the walk. Maya needs the revised budget by "
    "Friday, with finance copied in.";
constexpr const char *kTodosShort =
    "Send Maya the revised budget by Friday. Call the bank about the card limit. Ask Sam for the design files. Renew the parking permit online.";
constexpr const char *kTodosNew =
    "Five things are open: the budget for Maya by Friday, the call to the bank, the design files from Sam, the parking permit and the lease for Priya.";
constexpr const char *kNotesLong =
    "You planned the team offsite: a shared list for what to bring, so nobody doubles up on snacks; a fridge at the venue, and getting in the night before to "
    "set up the tables; car pools from the office at eight, because the lot by the lake fills by nine; the spare extension leads, the speaker and printed "
    "maps for the afternoon walk. Last year the walk ran long, so lunch is at one and the talks stay short. Maya needs the revised budget by Friday, with the "
    "finance team copied in before the review. Sam still has the design files, and the bank wants a call about the card limit. The parking permit runs out at "
    "the end of the month, and the dry cleaning is ready on Thursday. Ask Priya about the fridge, and book the minibus for the walk.";
constexpr const char *kTodosLong =
    "Five things are open and two are done. The budget for Maya is due Friday, and the finance team is copied in before the review. The bank wants a call "
    "about the card limit, and Sam still has the design files. The parking permit runs out at the end of the month, so renew it online this week. The signed "
    "lease goes back to Priya once the dry cleaning is picked up on Thursday. Done: the minibus is booked and the venue's fridge is confirmed.";
// The extremes: the longest summaries the mock holds, eight pages for the notes' and four for the to-dos' at 26 px.
constexpr const char *kNotesExtreme =
    "You planned the team offsite: a shared list for what to bring, so nobody doubles up on snacks; a fridge at the venue, and getting in the night before to "
    "set up the tables; car pools from the office at eight, because the lot by the lake fills by nine; the spare extension leads, the speaker and printed "
    "maps for the afternoon walk. Last year the walk ran long, so lunch is at one and the talks stay short. Maya needs the revised budget by Friday, with the "
    "finance team copied in before the review. Sam still has the design files, and the bank wants a call about the card limit. The parking permit runs out at "
    "the end of the month, and the dry cleaning is ready on Thursday. Ask Priya about the fridge, and book the minibus for the walk. You also thought about "
    "the welcome sign for the door, the name tags and the pens, and whether the speaker needs a longer lead. The schedule runs from nine to four: arrivals "
    "and coffee, the budget review, a walk by the lake, lunch at one, two short talks, and the wrap-up with next steps. Priya will take notes, Sam will "
    "handle the files, and Maya will present the budget. A few ideas came up for later: a shared photo album, a reading corner in the office, a monthly "
    "walk, and a list of what worked this year. You wanted to check the minibus times, confirm the venue's key pickup, and send the schedule on Wednesday so "
    "everyone has it before Thursday. Remember the dry cleaning, the parking permit, the lease for Priya and the card limit call.";
constexpr const char *kTodosExtreme =
    "Five things are open and two are done. The budget for Maya is due Friday, and the finance team is copied in before the review. The bank wants a call "
    "about the card limit, and Sam still has the design files. The parking permit runs out at the end of the month, so renew it online this week. The signed "
    "lease goes back to Priya once the dry cleaning is picked up on Thursday. Done: the minibus is booked and the venue's fridge is confirmed. Next week: "
    "the photo album, the welcome sign, the name tags and a longer lead for the speaker. Later this month: the monthly walk, the reading corner by the "
    "window, and the list of what worked this year, which Priya will keep on the shared page for everyone to add to.";

SummaryData s_summary;  // zero until Use() fills it, which Summary() and every write call first: so it is in RAM only, and not in the image
bool s_summary_loaded = false;
const LiveSummary *s_live_summary = nullptr;  // set by live_model on the device (FOLLOUP_UI_PORT §19, slice 5 part 3)
bool LiveSummaryOn();

// One row for each variant, in the enum's order, kept small: a row names only what differs from the populated, idle one. The two summaries (nullptr: none yet)
// and how many notes or to-dos feed each (-1: unknown), whether the card, Wi-Fi and Gemini are there, the request (idle; its generation is 1 while it waits and
// 2 once it has an outcome, and it is never told) and the bar.
struct SummaryRow {
    const char *notes = nullptr, *todos = nullptr;
    int16_t notes_sources = -1, todos_sources = -1;
    bool card = true, wifi = true, gemini = true;
    SummaryPhase phase = SummaryPhase::kIdle;
    SummaryKind kind = SummaryKind::kNotes;
    SummaryFailure failure = SummaryFailure::kGeneric;
    uint8_t generation = 0;
    Bar bar = Bar::kB1;
};
constexpr SummaryRow kSummaryRows[] = {
    /* U1  populated        */ {.notes = kNotesLong, .todos = kTodosLong},
    /* U2  one page each    */ {.notes = kNotesShort, .todos = kTodosShort},
    /* U3  empty            */ {},
    /* U4  no Gemini        */ {.gemini = false, .bar = kBarB6},
    /* U5  no card          */ {.card = false},
    /* U6  waiting          */ {.notes = kNotesLong, .todos = kTodosLong, .phase = SummaryPhase::kStarted, .generation = 1},
    /* U7  done             */ {.notes = kNotesNew, .todos = kTodosLong, .phase = SummaryPhase::kSucceeded, .generation = 2},
    /* U8  failed           */ {.notes = kNotesLong, .todos = kTodosLong, .phase = SummaryPhase::kFailed, .generation = 2},
    /* U9  the extremes     */ {.notes = kNotesExtreme, .todos = kTodosExtreme, .notes_sources = 128, .todos_sources = 128, .phase = SummaryPhase::kFailed,
                                .kind = SummaryKind::kTodos, .failure = SummaryFailure::kLimit, .generation = 2, .bar = Bar::kB5},
    /* U10 no Wi-Fi         */ {.wifi = false, .bar = Bar::kB2},
    /* U11 nothing to feed  */ {.notes_sources = 0, .todos_sources = 0},
    /* U12 summary, no Wi-Fi  */ {.notes = kNotesLong, .todos = kTodosLong, .wifi = false, .bar = Bar::kB2},
    /* U13 summary, no Gemini */ {.notes = kNotesLong, .todos = kTodosLong, .gemini = false, .bar = kBarB6},
    /* U14 summary, no source */ {.notes = kNotesLong, .todos = kTodosLong, .notes_sources = 0, .todos_sources = 0},
};
static_assert(sizeof(kSummaryRows) / sizeof(kSummaryRows[0]) == static_cast<size_t>(SummaryVariant::kU14) + 1, "one row for each Summary variant");

// --- Vibe check -------------------------------------------------------------------------------------------------------------------------

// The approved draw's words for the first two ideas; the rest are placeholders of the right length. The first of V3 is the draw's long idea, which pages.
constexpr const char *kIdeaReading = "A reading corner by the window, with the old armchair and a lamp on a timer.";
constexpr const char *kIdeaReadingLong =
    "A reading corner by the window, with the old armchair, a lamp on a timer and a shelf for the books we keep meaning to read. Paint the wall behind it a "
    "dark green, hang the print from the market above the shelf, and put a small rug under the chair so the floor stays warm in winter. Ask Sam whether the "
    "spare side table still fits.";
constexpr const char *kIdeaTranscribed = "Pick up the print from the market, and ask Sam whether the spare side table still fits.";
constexpr const char *kIdeaExtreme = "A reading corner by the window, with the old armchair and a lamp on a timer.";

using IW = IdeaWords;
// Each idea by field name: the five strings are the same type and a positional list could swap them.
constexpr IdeaItem kDeck[6] = {
    {.recording_id = "idea-1", .date = "Today", .time = "4:20 PM", .duration = "4 s", .words_state = IW::kTranscript, .words = kIdeaReading},
    {.recording_id = "idea-2", .date = "Today", .time = "9:05 AM", .duration = "7 s", .words_state = IW::kTranscript,
     .words = "A shared list for the team offsite, so everyone can add what they want to bring."},
    {.recording_id = "idea-3", .date = "Yesterday", .time = "6:40 PM", .duration = "3 s", .words_state = IW::kNone, .words = ""},
    {.recording_id = "idea-4", .date = "Yesterday", .time = "11:12 AM", .duration = "9 s", .words_state = IW::kTranscript,
     .words = "Ask the neighbours about a shared herb garden on the roof."},
    {.recording_id = "idea-5", .date = "Thu 26 Nov", .time = "8:30 AM", .duration = "5 s", .words_state = IW::kTranscript,
     .words = "A monthly walk with the team, somewhere without screens."},
    {.recording_id = "idea-6", .date = "Wed 25 Nov", .time = "2:15 PM", .duration = "2 s", .words_state = IW::kTranscript,
     .words = "Name tags with a small drawing instead of a job title."}};
// V8: ninety-nine ideas, every one the widest — one idea stands for them all (`repeat`).
constexpr IdeaItem kDeckExtreme = {.recording_id = "idea-x", .date = "Wed 26 Nov 2025", .time = "10:42 AM", .duration = "10 s",
                                   .words_state = IW::kTranscript, .words = kIdeaExtreme};

using TR = TranscribeRequest;
constexpr TR kNoRequest = {TranscribePhase::kIdle, nullptr, TranscribeFailure::kGeneric, 0, false};

// How a row differs from the six ideas as the deck has them: V3's first idea is the draw's long one, which pages; V5's audio-only idea is being transcribed, the
// request started (generation 1).
enum class Tweak : uint8_t { kNone, kLongFirst, kTranscribing };

// One row for each variant, kept small: the deck is the six ideas of `kDeck`, or the one a repeating row stands for (V8), the first `count` of them (none for V6 and
// V7), and a row names only what differs from V1. Each field by name: the counts and the flags are the same type and a positional list could swap them.
struct IdeasRow {
    int8_t count = 6, shown = 0, initial = 9;
    bool card = true, repeat = false;
    IdeaWrite delete_result = IdeaWrite::kDone, follow_result = IdeaWrite::kDone;
    bool wifi = true, gemini = true;  // a transcription can be asked for unless a variant says it cannot
    Tweak tweak = Tweak::kNone;
    Bar bar = Bar::kB1;
};
constexpr IdeasRow kIdeasRows[] = {
    /* V1  six of nine       */ {},
    /* V2  one left          */ {.count = 1},
    /* V3  a long idea       */ {.tweak = Tweak::kLongFirst},
    /* V4  audio only        */ {.shown = 2},
    /* V5  transcribing      */ {.shown = 2, .tweak = Tweak::kTranscribing},
    /* V6  none              */ {.count = 0, .shown = -1, .initial = 0},
    /* V7  no card           */ {.count = 0, .shown = -1, .initial = 0, .card = false},
    /* V8  the extremes      */ {.count = 99, .initial = 99, .repeat = true, .bar = Bar::kB5},
    /* V9  Delete refused    */ {.delete_result = IdeaWrite::kFailed},
    /* V10 Follow up refused */ {.follow_result = IdeaWrite::kFailed},
    /* V11 the card gone     */ {.delete_result = IdeaWrite::kNoCard, .follow_result = IdeaWrite::kNoCard},
    /* V12 no Gemini         */ {.shown = 2, .gemini = false, .bar = kBarB6},
    /* V13 no Wi-Fi          */ {.shown = 2, .wifi = false, .bar = Bar::kB2},
};
static_assert(sizeof(kIdeasRows) / sizeof(kIdeasRows[0]) == static_cast<size_t>(IdeasVariant::kV13) + 1, "one row for each Vibe check variant");

// The working copy of the variant on show: what Ideas() returns, and what a deleted, followed-up or transcribed idea changes. A repeating deck keeps its one
// idea in slot 0.
constexpr int kMaxIdeas = 8;
// Whether the working copy holds every row's ideas: a row's deck is `count` of its own, or the one a repeating row stands for.
constexpr bool RowsFit()
{
    for (const IdeasRow &row : kIdeasRows) {
        if ((row.repeat ? 1 : row.count) > kMaxIdeas) {
            return false;
        }
    }
    return true;
}
static_assert(RowsFit(), "kMaxIdeas must hold the ideas of every Vibe check variant");
// Whether every row that tweaks the third idea (V5's transcribing one: `s_deck[2]`) has a deck of at least three.
constexpr bool TranscribingDeckHasThree()
{
    for (const IdeasRow &row : kIdeasRows) {
        if (row.tweak == Tweak::kTranscribing && (row.repeat ? 1 : row.count) < 3) {
            return false;
        }
    }
    return true;
}
static_assert(TranscribingDeckHasThree(), "the kTranscribing tweak marks the third idea, so its deck holds at least three");
IdeaItem s_deck[kMaxIdeas];
IdeasData s_ideas;  // zero until Use() fills it, which Ideas() and every write call first: so it is in RAM only, and not in the image
IdeaWrite s_delete_result = IdeaWrite::kDone, s_follow_result = IdeaWrite::kDone;
bool s_ideas_loaded = false;
uint32_t s_seed = 1;

// A linear congruential step: the mock's random, repeatable (SeedIdeas).
uint32_t NextRandom()
{
    s_seed = s_seed * 1664525u + 1013904223u;
    return s_seed >> 8;
}

// The index of the idea with `id` in the working copy, or -1. A repeating deck has one idea for every slot, so any id of it is index 0.
int FindIdea(const char *id)
{
    if (s_ideas.repeat) {
        return s_ideas.count > 0 && std::strcmp(s_deck[0].recording_id, id) == 0 ? 0 : -1;
    }
    for (int i = 0; i < s_ideas.count; ++i) {
        if (std::strcmp(s_deck[i].recording_id, id) == 0) {
            return i;
        }
    }
    return -1;
}

// The idea has its transcript, the mock's, or none: audio only.
void SetTranscript(IdeaItem &idea, bool transcript)
{
    idea.words_state = transcript ? IdeaWords::kTranscript : IdeaWords::kNone;
    idea.words = transcript ? kIdeaTranscribed : "";
}

// An idea leaves the deck: the rest stand one place nearer, another is picked at random, and an empty deck begins the next session afresh (the earlier
// firmware's `ResetSessionIfEmpty`).
void RemoveIdea(int at)
{
    if (!s_ideas.repeat) {
        for (int i = at; i + 1 < s_ideas.count; ++i) {
            s_deck[i] = s_deck[i + 1];
        }
        std::memset(&s_deck[s_ideas.count - 1], 0, sizeof(IdeaItem));
    }
    --s_ideas.count;
    if (s_ideas.count == 0) {
        s_ideas.shown = -1;
        s_ideas.initial = 0;
    } else {
        s_ideas.shown = static_cast<int>(NextRandom() % static_cast<uint32_t>(s_ideas.count));
    }
}

// --- Notes ------------------------------------------------------------------------------------------------------------------------------

// N1: the approved draw's eleven notes over four days, as Follow-ups' F1 has twelve: the Notes timeline's rows are the kinds Note and Idea, a follow-up among them
// pinned. Placeholders of the draw's words; each duration is 1 to 10 s.
constexpr const char *kNoteTranscribed = "Order the compost and the cedar boards before the weekend.";
constexpr const char *kNoteLong =
    "Ideas for the garden: raised beds by the fence, a compost bin behind the shed, a bench under the apple tree, and a path of flat stones to the gate.";
// Each by field name, in the struct's order, as Follow-ups' rows are.
constexpr FollowupItem kNoteToday[] = {
    {.recording_id = "note-01", .time = "9:30 AM", .duration = "2 s", .tag = "Note", .words = "Ideas for the garden: raised beds by the fence",
     .audio_only = false, .body = B::kTranscript, .checked = false, .pinned = false},
    {.recording_id = "note-02", .time = "8:40 AM", .duration = "4 s", .tag = "Idea", .words = "A shared list for the team offsite",
     .audio_only = false, .body = B::kTranscript, .checked = false, .pinned = true},
    {.recording_id = "note-03", .time = "8:02 AM", .duration = "3 s", .tag = "Note", .words = "",
     .audio_only = true, .body = B::kNone, .checked = false, .pinned = false}};
constexpr FollowupItem kNoteSat28[] = {
    {.recording_id = "note-04", .time = "6:30 PM", .duration = "1 s", .tag = "Note", .words = "Notes from the call with the landlord",
     .audio_only = false, .body = B::kTranscript, .checked = false, .pinned = false},
    {.recording_id = "note-05", .time = "4:10 PM", .duration = "3 s", .tag = "Idea", .words = "A podcast about old maps",
     .audio_only = false, .body = B::kTranscript, .checked = false, .pinned = false},
    {.recording_id = "note-06", .time = "11:05 AM", .duration = "9 s", .tag = "Note", .words = "Water the plants on the balcony",
     .audio_only = false, .body = B::kTranscript, .checked = false, .pinned = true},
    {.recording_id = "note-07", .time = "9:20 AM", .duration = "4 s", .tag = "Idea", .words = "Book the venue before the price goes up",
     .audio_only = false, .body = B::kTranscript, .checked = false, .pinned = false}};
constexpr FollowupItem kNoteThu26[] = {
    {.recording_id = "note-08", .time = "5:45 PM", .duration = "2 s", .tag = "Note", .words = "Renew the parking permit online",
     .audio_only = false, .body = B::kTranscript, .checked = false, .pinned = false},
    {.recording_id = "note-09", .time = "1:15 PM", .duration = "8 s", .tag = "Note", .words = "",
     .audio_only = true, .body = B::kNone, .checked = false, .pinned = false}};
constexpr FollowupItem kNoteTue24[] = {
    {.recording_id = "note-10", .time = "7:50 PM", .duration = "1 s", .tag = "Idea", .words = "A reading corner by the window",
     .audio_only = false, .body = B::kTranscript, .checked = false, .pinned = false},
    {.recording_id = "note-11", .time = "3:30 PM", .duration = "3 s", .tag = "Note", .words = "Send the signed lease back to Priya",
     .audio_only = false, .body = B::kTranscript, .checked = false, .pinned = false}};
constexpr FollowupDay kN1Days[] = {{"Today", kNoteToday, 3}, {"Sat 28 Nov", kNoteSat28, 4}, {"Thu 26 Nov", kNoteThu26, 2}, {"Tue 24 Nov", kNoteTue24, 2}};
constexpr FollowupDay kN2Days[] = {{"Today", kNoteToday, 1}};
// N4: two audio-only notes first, the second still with no transcript to come.
constexpr FollowupItem kNoteAudio[] = {kNoteToday[2],
                                       {.recording_id = "note-12", .time = "7:15 AM", .duration = "5 s", .tag = "Note", .words = "",
                                        .audio_only = true, .body = B::kNone, .checked = false, .pinned = true},
                                       kNoteToday[0]};
constexpr FollowupDay kN4Days[] = {{"Today", kNoteAudio, 3}};
// N8: the widest header line (an 8-character time, "10 s", the pin and "Note"), "Transcribing…", a day of another year.
constexpr FollowupItem kNoteExtremeToday[] = {
    {.recording_id = "note-41", .time = "10:42 AM", .duration = "10 s", .tag = "Note", .words = "Ideas for the garden: raised beds by the fence",
     .audio_only = false, .body = B::kTranscript, .checked = false, .pinned = true},
    {.recording_id = "note-42", .time = "12:00 PM", .duration = "10 s", .tag = "Idea", .words = "A shared list for the team offsite",
     .audio_only = false, .body = B::kTranscript, .checked = false, .pinned = true},
    {.recording_id = "note-43", .time = "11:30 AM", .duration = "10 s", .tag = "Note", .words = "",
     .audio_only = true, .body = B::kTranscribing, .checked = false, .pinned = false}};
constexpr FollowupItem kNoteExtremeOld[] = {
    {.recording_id = "note-44", .time = "11:30 AM", .duration = "7 s", .tag = "Idea", .words = "A reading corner by the window",
     .audio_only = false, .body = B::kTranscript, .checked = false, .pinned = false}};
constexpr FollowupDay kN8Days[] = {{"Today", kNoteExtremeToday, 3}, {"Wed 26 Nov 2025", kNoteExtremeOld, 1}};

// How a row differs from N1's list: N3's first note has long words, N5's audio-only note (the third of Today) is being transcribed, the request started (generation 1).
enum class NoteTweak : uint8_t { kNone, kLongFirst, kTranscribing };
// One row for each variant, kept small: a row names only what differs from N1. Each field by name: the results are the same type and a positional list could swap them.
struct NotesRow {
    const FollowupDay *days = kN1Days;
    int8_t day_count = 4;
    bool card = true;
    NoteWrite delete_result = NoteWrite::kDone, follow_result = NoteWrite::kDone, todo_result = NoteWrite::kDone;
    NoteTweak tweak = NoteTweak::kNone;
    Bar bar = Bar::kB1;
};
constexpr NotesRow kNotesRows[] = {
    /* N1  populated         */ {},
    /* N2  one left          */ {.days = kN2Days, .day_count = 1},
    /* N3  long words        */ {.tweak = NoteTweak::kLongFirst},
    /* N4  audio only first  */ {.days = kN4Days, .day_count = 1},
    /* N5  transcribing      */ {.tweak = NoteTweak::kTranscribing},
    /* N6  none              */ {.days = nullptr, .day_count = 0},
    /* N7  no card           */ {.days = nullptr, .day_count = 0, .card = false},
    /* N8  the extremes      */ {.days = kN8Days, .day_count = 2, .bar = Bar::kB5},
    /* N9  Delete refused    */ {.delete_result = NoteWrite::kFailed},
    /* N10 Follow up refused */ {.follow_result = NoteWrite::kFailed},
    /* N11 Make it a to-do refused */ {.todo_result = NoteWrite::kFailed},
    /* N12 the card gone     */ {.delete_result = NoteWrite::kNoCard, .follow_result = NoteWrite::kNoCard, .todo_result = NoteWrite::kNoCard},
};
static_assert(sizeof(kNotesRows) / sizeof(kNotesRows[0]) == static_cast<size_t>(NotesVariant::kN12) + 1, "one row for each Notes variant");

EXT_RAM_BSS_ATTR Deck s_notes_deck;
NotesData s_notes;  // zero until Use() fills it, which Notes() and every write call first
NoteWrite s_note_delete = NoteWrite::kDone, s_note_follow = NoteWrite::kDone, s_note_todo = NoteWrite::kDone;
bool s_notes_loaded = false;

// A write on the recording `id`: its answer when the variant refuses it, else the recording in the working copy for the caller to change.
NoteWrite NoteAnswer(const char *id, NoteWrite refusal, FollowupItem *&item)
{
    (void)Notes();
    item = s_notes_deck.Find(id);
    return item == nullptr ? NoteWrite::kFailed : refusal;
}

// --- To-dos -----------------------------------------------------------------------------------------------------------------------------

// D1: the approved draw's nine to-dos over three days (its second page has the continued day), as Notes' N1 has eleven notes: each is the kind To-do, a follow-up among them pinned and
// a done one checked. Placeholders of the draw's words; each duration is 1 to 10 s. Each by field name, in the struct's order, as Notes' rows are.
constexpr const char *kTodoTranscribed = "Order the compost and the cedar boards before the weekend.";
constexpr const char *kTodoLong =
    "Send Maya the revised budget by Friday, with the cost of the new boards, the delivery date and the two quotes she asked for last week.";
constexpr FollowupItem kTodoToday[] = {
    {.recording_id = "todo-01", .time = "9:15 AM", .duration = "8 s", .tag = "To-do", .words = "Send Maya the revised budget by Friday",
     .audio_only = false, .body = B::kTranscript, .checked = false, .pinned = false},
    {.recording_id = "todo-02", .time = "8:40 AM", .duration = "4 s", .tag = "To-do", .words = "Call the bank about the card limit",
     .audio_only = false, .body = B::kTranscript, .checked = false, .pinned = true},
    {.recording_id = "todo-03", .time = "8:02 AM", .duration = "10 s", .tag = "To-do", .words = "Ask Sam for the design files",
     .audio_only = false, .body = B::kTranscript, .checked = true, .pinned = false}};
constexpr FollowupItem kTodoSat28[] = {
    {.recording_id = "todo-04", .time = "6:30 PM", .duration = "6 s", .tag = "To-do", .words = "",
     .audio_only = true, .body = B::kNone, .checked = false, .pinned = false},
    {.recording_id = "todo-05", .time = "4:10 PM", .duration = "2 s", .tag = "To-do", .words = "Renew the parking permit online",
     .audio_only = false, .body = B::kTranscript, .checked = true, .pinned = false},
    {.recording_id = "todo-06", .time = "11:05 AM", .duration = "9 s", .tag = "To-do", .words = "Water the plants on the balcony",
     .audio_only = false, .body = B::kTranscript, .checked = false, .pinned = false},
    {.recording_id = "todo-07", .time = "9:20 AM", .duration = "4 s", .tag = "To-do", .words = "Book the venue before the price goes up",
     .audio_only = false, .body = B::kTranscript, .checked = false, .pinned = true}};
constexpr FollowupItem kTodoThu26[] = {
    {.recording_id = "todo-08", .time = "5:45 PM", .duration = "2 s", .tag = "To-do", .words = "Pick up the dry cleaning on Thursday",
     .audio_only = false, .body = B::kTranscript, .checked = false, .pinned = false},
    {.recording_id = "todo-09", .time = "1:15 PM", .duration = "8 s", .tag = "To-do", .words = "Send the signed lease back to Priya",
     .audio_only = false, .body = B::kTranscript, .checked = true, .pinned = false}};
constexpr FollowupDay kD1Days[] = {{"Today", kTodoToday, 3}, {"Sat 28 Nov", kTodoSat28, 4}, {"Thu 26 Nov", kTodoThu26, 2}};
constexpr FollowupDay kD2Days[] = {{"Today", kTodoToday, 1}};
// D4: two audio-only to-dos first, the second a follow-up with no transcript to come.
constexpr FollowupItem kTodoAudio[] = {kTodoSat28[0],
                                       {.recording_id = "todo-10", .time = "7:15 AM", .duration = "5 s", .tag = "To-do", .words = "",
                                        .audio_only = true, .body = B::kNone, .checked = false, .pinned = true},
                                       kTodoToday[0]};
constexpr FollowupDay kD4Days[] = {{"Today", kTodoAudio, 3}};
// D8: the widest header line (an 8-character time, "10 s", the pin and "To-do"), a done follow-up, "Transcribing…", a day of another year.
constexpr FollowupItem kTodoExtremeToday[] = {
    {.recording_id = "todo-41", .time = "10:42 AM", .duration = "10 s", .tag = "To-do", .words = "Send Maya the revised budget by Friday",
     .audio_only = false, .body = B::kTranscript, .checked = false, .pinned = true},
    {.recording_id = "todo-42", .time = "12:00 PM", .duration = "10 s", .tag = "To-do", .words = "Call the bank about the card limit",
     .audio_only = false, .body = B::kTranscript, .checked = true, .pinned = true},
    {.recording_id = "todo-43", .time = "11:30 AM", .duration = "10 s", .tag = "To-do", .words = "",
     .audio_only = true, .body = B::kTranscribing, .checked = false, .pinned = false}};
constexpr FollowupItem kTodoExtremeOld[] = {
    {.recording_id = "todo-44", .time = "11:30 AM", .duration = "7 s", .tag = "To-do", .words = "Pick up the dry cleaning on Thursday",
     .audio_only = false, .body = B::kTranscript, .checked = true, .pinned = false}};
constexpr FollowupDay kD8Days[] = {{"Today", kTodoExtremeToday, 3}, {"Wed 26 Nov 2025", kTodoExtremeOld, 1}};

// How a row differs from D1's list: D3's first to-do has long words, D5's audio-only to-do (the fourth in the walk, the first of Sat 28 Nov) is being transcribed, the request started (generation 1).
enum class TodoTweak : uint8_t { kNone, kLongFirst, kTranscribing };
// One row for each variant, kept small: a row names only what differs from D1. Each field by name: the results are the same type and a positional list could swap them.
struct TodosRow {
    const FollowupDay *days = kD1Days;
    int8_t day_count = 3;
    bool card = true;
    TodoWrite delete_result = TodoWrite::kDone, follow_result = TodoWrite::kDone, complete_result = TodoWrite::kDone;
    TodoTweak tweak = TodoTweak::kNone;
    Bar bar = Bar::kB1;
};
constexpr TodosRow kTodosRows[] = {
    /* D1  populated          */ {},
    /* D2  one left           */ {.days = kD2Days, .day_count = 1},
    /* D3  long words         */ {.tweak = TodoTweak::kLongFirst},
    /* D4  audio only first   */ {.days = kD4Days, .day_count = 1},
    /* D5  transcribing       */ {.tweak = TodoTweak::kTranscribing},
    /* D6  none               */ {.days = nullptr, .day_count = 0},
    /* D7  no card            */ {.days = nullptr, .day_count = 0, .card = false},
    /* D8  the extremes       */ {.days = kD8Days, .day_count = 2, .bar = Bar::kB5},
    /* D9  Delete refused     */ {.delete_result = TodoWrite::kFailed},
    /* D10 Follow up refused  */ {.follow_result = TodoWrite::kFailed},
    /* D11 Mark complete refused */ {.complete_result = TodoWrite::kFailed},
    /* D12 the card gone      */ {.delete_result = TodoWrite::kNoCard, .follow_result = TodoWrite::kNoCard, .complete_result = TodoWrite::kNoCard},
};
static_assert(sizeof(kTodosRows) / sizeof(kTodosRows[0]) == static_cast<size_t>(TodosVariant::kD12) + 1, "one row for each To-dos variant");

EXT_RAM_BSS_ATTR Deck s_todos_deck;
TodosData s_todos;  // zero until Use() fills it, which Todos() and every write call first
TodoWrite s_todo_delete = TodoWrite::kDone, s_todo_follow = TodoWrite::kDone, s_todo_complete = TodoWrite::kDone;
bool s_todos_loaded = false;

// A write on the recording `id`: its answer when the variant refuses it, else the recording in the working copy for the caller to change.
TodoWrite TodoAnswer(const char *id, TodoWrite refusal, FollowupItem *&item)
{
    (void)Todos();
    item = s_todos_deck.Find(id);
    return item == nullptr ? TodoWrite::kFailed : refusal;
}

// --- Details ----------------------------------------------------------------------------------------------------------------------------

// The approved draw's words for the short transcript, and its long one, which pages (the Sticky's long idea, read in the Details view's twelve lines).
constexpr const char *kDetailsShort = "Send Maya the revised budget by Friday, with the finance team copied in before the review.";
constexpr const char *kDetailsLong =
    "A shared list for the team offsite, so everyone can add what they want to bring and we stop doubling up on snacks. Ask Priya whether the "
    "venue has a fridge we can use, and whether we can get in the night before to set up the tables. Remind everyone about the parking: the lot "
    "by the lake fills by nine, so car pools from the office leave at eight. Bring the spare extension leads from the cupboard, the speaker, and "
    "the printed maps for the walk in the afternoon. Last year the walk ran long, so plan the lunch for one and keep the talks short.";

// Each by field name, in the struct's order. Every duration is 1 to 10 s.
constexpr DetailsItem kDetailShort = {.recording_id = "detail-01", .date = "Today", .time = "4:20 PM", .duration = "4 s", .tag = "Idea", .words = kDetailsShort,
                                      .has_transcript = true, .pinned = false};
constexpr DetailsItem kDetailLong = {.recording_id = "detail-02", .date = "Today", .time = "4:20 PM", .duration = "9 s", .tag = "Idea", .words = kDetailsLong,
                                     .has_transcript = true, .pinned = false};
constexpr DetailsItem kDetailAudio = {.recording_id = "detail-03", .date = "Today", .time = "4:20 PM", .duration = "8 s", .tag = "Idea", .words = "",
                                      .has_transcript = false, .pinned = false};
constexpr DetailsItem kDetailPinned = {.recording_id = "detail-04", .date = "Today", .time = "4:20 PM", .duration = "4 s", .tag = "Idea", .words = kDetailsShort,
                                       .has_transcript = true, .pinned = true};
constexpr DetailsItem kDetailUndated = {.recording_id = "detail-05", .date = nullptr, .time = nullptr, .duration = "6 s", .tag = "Note", .words = kDetailsShort,
                                        .has_transcript = true, .pinned = false};
// I8: the widest title ("Wed 26 Nov 2025", 15 characters), the widest line (an 8-character time, "10 s", the pin) and the widest tag, "To-do".
constexpr DetailsItem kDetailExtreme = {.recording_id = "detail-06", .date = "Wed 26 Nov 2025", .time = "10:42 AM", .duration = "10 s", .tag = "To-do", .words = kDetailsShort,
                                        .has_transcript = true, .pinned = true};

// One row for each variant, kept small: the recording, whether Gemini is ready, whether a transcription of it is running (the request started, generation 1) and the bar.
struct DetailsRow {
    const DetailsItem *item;
    bool gemini = true;
    bool transcribing = false;
    Bar bar = Bar::kB1;
};
constexpr DetailsRow kDetailsRows[] = {
    /* I1 a transcript      */ {.item = &kDetailShort},
    /* I2 a long transcript */ {.item = &kDetailLong},
    /* I3 audio only        */ {.item = &kDetailAudio},
    /* I4 transcribing      */ {.item = &kDetailAudio, .transcribing = true},
    /* I5 no Gemini         */ {.item = &kDetailAudio, .gemini = false, .bar = kBarB6},
    /* I6 a follow-up       */ {.item = &kDetailPinned},
    /* I7 no date, no time  */ {.item = &kDetailUndated},
    /* I8 the extremes      */ {.item = &kDetailExtreme, .bar = Bar::kB5},
};
static_assert(sizeof(kDetailsRows) / sizeof(kDetailsRows[0]) == static_cast<size_t>(DetailsVariant::kI8) + 1, "one row for each Details variant");

EXT_RAM_BSS_ATTR DetailsData s_details;  // zero until Use() or OpenDetails() fills it
EXT_RAM_BSS_ATTR TranscribeRequest s_details_own;  // the request of a recording no list holds a request for: Follow-ups' and a variant's; it outlives an Open
bool s_details_loaded = false;
bool s_details_variant = false;      // the recording on show is a variant's own, which no deck holds
Deck *s_details_deck = nullptr;      // the deck an Open found the recording in, to give it its transcript too
DetailsFrom s_details_from = DetailsFrom::kNone;  // the list the next Open is from (OpenDetailsFrom), taken by it
LiveOwner s_details_owner = kLiveDetails;         // whose request a live recording on show follows, chosen at its Open

// The recording `id` in a live list or a deck that was built, and the day it stands in; nullptr when none holds it.
// A deck never built was never opened from, and loading it would change the bar.
const FollowupItem *FindInDecks(const char *id, Deck *&deck, const char *&day)
{
    // The live lists first: they stand in for the decks on the device, and OpenDetails copies their strings. A
    // recording in two of them has the same day, time, length, kind, words and pin in each, so the first serves.
    const FollowupsData *live_lists[3] = {LiveFollowupsOn() ? &Followups() : nullptr,
                                          LiveNotesOn() ? &s_live_notes->read() : nullptr,
                                          LiveTodosOn() ? &s_live_todos->read() : nullptr};
    for (const FollowupsData *live : live_lists) {
        for (int d = 0; live != nullptr && d < live->day_count; ++d) {
            for (int i = 0; i < live->days[d].count; ++i) {
                if (std::strcmp(live->days[d].items[i].recording_id, id) == 0) {
                    deck = nullptr;
                    day = live->days[d].label;
                    return &live->days[d].items[i];
                }
            }
        }
    }
    struct Source {
        Deck *deck;
        bool loaded;
    };
    const Source sources[] = {{&s_followups, s_followups_loaded}, {&s_notes_deck, s_notes_loaded}, {&s_todos_deck, s_todos_loaded}};
    for (const Source &source : sources) {
        if (!source.loaded) {
            continue;
        }
        for (int d = 0; d < source.deck->data.day_count; ++d) {
            for (int i = 0; i < source.deck->days[d].count; ++i) {
                const FollowupItem &item = source.deck->days[d].items[i];
                if (item.recording_id != nullptr && std::strcmp(item.recording_id, id) == 0) {
                    deck = source.deck;
                    day = source.deck->days[d].label;
                    return &item;
                }
            }
        }
    }
    return nullptr;
}

}  // namespace

namespace {

// The live data (FOLLOUP_UI_PORT §19).
const HomeData *s_live_home = nullptr;
const DeviceStatus *s_live_status = nullptr;
std::atomic<bool> s_powering_off = false;  // MarkPoweringOff: set at Ok, cleared only by a leaving that fell through
std::atomic<bool> s_asleep = false;        // MarkAsleep: set as auto-sleep puts the panel to sleep, cleared at the wake
DeviceStatus s_marked_status;

}  // namespace

const HomeData &Home()
{
    return s_live_home != nullptr ? *s_live_home : *s_home;
}

const DeviceStatus &Status()
{
    const DeviceStatus &base = s_live_status != nullptr ? *s_live_status : *s_status;
    if (!s_powering_off && !s_asleep) {
        return base;
    }
    s_marked_status = base;  // the bar's own copy: the base is the variant's or the live model's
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

void SetLive(const HomeData *home, const DeviceStatus *status)
{
    s_live_home = home;
    s_live_status = status;
}

void Use(Variant variant)
{
    // In the enum's order: each variant's data and its bar.
    static const struct {
        const HomeData *home;
        const DeviceStatus *status;
    } kVariants[] = {{&kP1, &kB1}, {&kP2, &kB2}, {&kP3, &kB4}, {&kE, &kB3}, {&kN, &kB1}};
    s_home = kVariants[static_cast<size_t>(variant)].home;
    s_status = kVariants[static_cast<size_t>(variant)].status;
}

void Use(FollowupsVariant variant);

namespace {

bool LiveFollowupsOn()
{
    return s_live_followups != nullptr;
}

bool LiveNotesOn()
{
    return s_live_notes != nullptr;
}

bool LiveTodosOn()
{
    return s_live_todos != nullptr;
}

bool LiveIdeasOn()
{
    return s_live_ideas != nullptr;
}

bool LiveTranscribeOn()
{
    return s_live_transcribe != nullptr;
}

void LiveLink(bool *wifi, bool *gemini)
{
    *wifi = false;
    *gemini = false;
    if (LiveTranscribeOn()) {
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

}  // namespace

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
    if (LiveFollowupsOn()) {
        return s_live_followups->read();
    }
    if (!s_followups_loaded) {
        Use(FollowupsVariant::kF1);  // F1 until a variant is chosen, as Home's is P1
    }
    return s_followups.data;
}

void Use(FollowupsVariant variant)
{
    // In the enum's order: whether the card is in, the days, and what Delete and Mark complete answer (F5 to F7 refuse, as N9 to N12 and D9 to D12 do).
    using FW = FollowupWrite;
    static const struct {
        bool card;
        const FollowupDay *days;
        int day_count;
        FW delete_result, complete_result;
    } kVariants[] = {{true, kF1Days, 4, FW::kDone, FW::kDone},
                     {true, nullptr, 0, FW::kDone, FW::kDone},
                     {false, nullptr, 0, FW::kDone, FW::kDone},
                     {true, kF4Days, 2, FW::kDone, FW::kDone},
                     {true, kF1Days, 4, FW::kFailed, FW::kDone},
                     {true, kF1Days, 4, FW::kDone, FW::kFailed},
                     {true, kF1Days, 4, FW::kNoCard, FW::kNoCard}};
    static_assert(sizeof(kVariants) / sizeof(kVariants[0]) == static_cast<size_t>(FollowupsVariant::kF7) + 1, "one row for each Follow-ups variant");
    const auto &row = kVariants[static_cast<size_t>(variant)];
    s_followups_loaded = true;
    s_status = &kB1;
    s_followups.data.card = row.card;
    s_followups.Load(row.days, row.day_count);
    s_followup_delete = row.delete_result;
    s_followup_complete = row.complete_result;
}

FollowupWrite SetFollowupCompleted(const char *recording_id, bool completed)
{
    if (LiveFollowupsOn()) {
        return s_live_followups->set_completed(recording_id, completed);
    }
    (void)Followups();
    FollowupItem *item = s_followups.Find(recording_id);
    if (item == nullptr) {
        return FollowupWrite::kFailed;
    }
    if (s_followup_complete != FollowupWrite::kDone) {
        return s_followup_complete;
    }
    item->checked = completed;
    return FollowupWrite::kDone;
}

FollowupWrite DeleteFollowup(const char *recording_id)
{
    if (LiveFollowupsOn()) {
        return s_live_followups->remove(recording_id);
    }
    (void)Followups();
    if (s_followups.Find(recording_id) == nullptr) {
        return FollowupWrite::kFailed;
    }
    if (s_followup_delete != FollowupWrite::kDone) {
        return s_followup_delete;
    }
    return s_followups.Remove(recording_id) ? FollowupWrite::kDone : FollowupWrite::kFailed;
}

const StickyData &Sticky()
{
    if (s_live_sticky != nullptr) {
        return s_live_sticky->read();
    }
    return *s_sticky;
}

void SetLiveSticky(const LiveSticky *live)
{
    s_live_sticky = live;
}

void Use(StickyVariant variant)
{
    static const StickyData *const kVariants[] = {&kS1, &kS2, &kS3, &kS4, &kS5, &kS6};  // in the enum's order
    s_sticky = kVariants[static_cast<size_t>(variant)];
}

namespace {
bool LiveSummaryOn()
{
    return s_live_summary != nullptr;
}
}  // namespace

void SetLiveSummary(const LiveSummary *live)
{
    s_live_summary = live;
}

// Live, all but the request is read afresh each time; the request is the model's own.
const SummaryData &Summary()
{
    if (LiveSummaryOn()) {
        s_live_summary->read(&s_summary);
    } else if (!s_summary_loaded) {
        Use(SummaryVariant::kU1);  // U1 until a variant is chosen, as Home's is P1
    }
    return s_summary;
}

void Use(SummaryVariant variant)
{
    const SummaryRow &row = kSummaryRows[static_cast<size_t>(variant)];
    s_summary_loaded = true;
    s_status = kBars[static_cast<size_t>(row.bar)];
    s_summary = {row.card, row.wifi, row.gemini, {row.notes, row.notes_sources}, {row.todos, row.todos_sources}, {row.phase, row.kind, row.failure, row.generation, false}};
}

bool RequestSummary(SummaryKind kind)
{
    (void)Summary();
    if (!s_summary.wifi || !s_summary.gemini || s_summary.request.phase == SummaryPhase::kStarted) {
        return false;
    }
    s_summary.request = {SummaryPhase::kStarted, kind, SummaryFailure::kGeneric, s_summary.request.generation + 1, false};
    if (LiveSummaryOn() && !s_live_summary->request(kind)) {
        (void)FinishSummary(false, SummaryFailure::kNotStarted);
    }
    return true;
}

void MarkSummaryTold()
{
    (void)Summary();
    s_summary.request.told = true;
}

void SetSummaryLink(bool wifi, bool gemini)
{
    (void)Summary();
    s_summary.wifi = wifi;
    s_summary.gemini = gemini;
}

bool FinishSummary(bool succeeded, SummaryFailure failure)
{
    (void)Summary();
    if (s_summary.request.phase != SummaryPhase::kStarted) {
        return false;
    }
    SummaryRequest &req = s_summary.request;
    req.phase = succeeded ? SummaryPhase::kSucceeded : SummaryPhase::kFailed;
    req.failure = succeeded ? SummaryFailure::kGeneric : failure;
    ++req.generation;
    req.told = false;
    if (succeeded && !LiveSummaryOn()) {
        (req.kind == SummaryKind::kNotes ? s_summary.notes : s_summary.todos).text = req.kind == SummaryKind::kNotes ? kNotesNew : kTodosNew;
    }
    return true;
}

void SetLiveIdeas(const LiveIdeas *live)
{
    s_live_ideas = live;
}

void BeginIdeas()
{
    if (LiveIdeasOn()) {
        s_live_ideas->begin();
    }
}

const IdeasData &Ideas()
{
    if (LiveIdeasOn()) {
        // The live deck with the live link, and Vibe check's request, which the model keeps as the mock's.
        static IdeasData live;
        live = s_live_ideas->read();
        LiveLink(&live.wifi, &live.gemini);
        live.transcribe = s_ideas.transcribe;
        return live;
    }
    if (!s_ideas_loaded) {
        Use(IdeasVariant::kV1);  // V1 until a variant is chosen, as Home's is P1
    }
    return s_ideas;
}

void Use(IdeasVariant variant)
{
    const IdeasRow &row = kIdeasRows[static_cast<size_t>(variant)];
    s_ideas_loaded = true;
    s_status = kBars[static_cast<size_t>(row.bar)];
    std::memset(s_deck, 0, sizeof s_deck);
    const IdeaItem *items = row.repeat ? &kDeckExtreme : kDeck;
    const int held = row.repeat ? 1 : row.count;
    for (int i = 0; i < held && i < kMaxIdeas; ++i) {
        s_deck[i] = items[i];
    }
    s_ideas = {.card = row.card, .items = s_deck, .count = row.count, .shown = row.shown, .initial = row.initial, .repeat = row.repeat,
               .wifi = row.wifi, .gemini = row.gemini, .transcribe = kNoRequest};
    if (row.tweak == Tweak::kLongFirst) {
        s_deck[0].words = kIdeaReadingLong;
    } else if (row.tweak == Tweak::kTranscribing) {
        s_deck[2].words_state = IW::kPending;
        s_ideas.transcribe = {TranscribePhase::kStarted, s_deck[2].recording_id, TranscribeFailure::kGeneric, 1, false};
    }
    s_delete_result = row.delete_result;
    s_follow_result = row.follow_result;
}

bool ShowAnotherIdea()
{
    if (LiveIdeasOn()) {
        return s_live_ideas->another();
    }
    (void)Ideas();
    if (s_ideas.count < 2) {
        return false;
    }
    // One of the others, never the one on show: a step of 1 to count - 1 round the deck.
    const int step = 1 + static_cast<int>(NextRandom() % static_cast<uint32_t>(s_ideas.count - 1));
    s_ideas.shown = (s_ideas.shown + step) % s_ideas.count;
    return true;
}

IdeaWrite DeleteIdea(const char *recording_id)
{
    if (LiveIdeasOn()) {
        return s_live_ideas->remove(recording_id);
    }
    (void)Ideas();
    const int at = FindIdea(recording_id);
    if (at < 0) {
        return IdeaWrite::kFailed;
    }
    if (s_delete_result != IdeaWrite::kDone) {
        return s_delete_result;
    }
    RemoveIdea(at);
    return IdeaWrite::kDone;
}

IdeaWrite FollowUpIdea(const char *recording_id)
{
    if (LiveIdeasOn()) {
        return s_live_ideas->follow_up(recording_id);
    }
    (void)Ideas();
    const int at = FindIdea(recording_id);
    if (at < 0) {
        return IdeaWrite::kFailed;
    }
    if (s_follow_result != IdeaWrite::kDone) {
        return s_follow_result;
    }
    RemoveIdea(at);  // flagged a follow-up with its kind kept: it is no longer an idea to check
    return IdeaWrite::kDone;
}

bool StartTranscribe(const char *recording_id)
{
    if (LiveIdeasOn()) {
        // The old's guard on the live deck, then the session's start; its rows say "Transcribing…" (FOLLOUP_UI_PORT
        // §19, slice 5). The id is kept first: the start changes the lists, whose strings a caller may pass.
        if (recording_id == nullptr || !LiveTranscribeOn() || TranscriptionRunning()) {
            return false;
        }
        const IdeasData &deck = Ideas();
        const IdeaItem *idea = nullptr;
        for (int i = 0; i < deck.count && !deck.repeat; ++i) {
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
        s_ideas.transcribe = {TranscribePhase::kStarted, id, TranscribeFailure::kGeneric, s_ideas.transcribe.generation + 1, false};
        return true;
    }
    (void)Ideas();
    const int at = FindIdea(recording_id);
    if (at < 0 || s_deck[at].words_state == IdeaWords::kTranscript || s_ideas.transcribe.phase == TranscribePhase::kStarted || !s_ideas.wifi || !s_ideas.gemini) {
        return false;
    }
    s_deck[at].words_state = IdeaWords::kPending;
    s_ideas.transcribe = {TranscribePhase::kStarted, s_deck[at].recording_id, TranscribeFailure::kGeneric, s_ideas.transcribe.generation + 1, false};
    return true;
}

bool FinishTranscribe(bool succeeded, TranscribeFailure failure)
{
    (void)Ideas();
    TranscribeRequest &req = s_ideas.transcribe;
    if (req.phase != TranscribePhase::kStarted) {
        return false;
    }
    if (const int at = FindIdea(req.recording_id); at >= 0) {  // the idea may have gone while it was made
        SetTranscript(s_deck[at], succeeded);
    }
    req.phase = succeeded ? TranscribePhase::kSucceeded : TranscribePhase::kFailed;
    req.failure = succeeded ? TranscribeFailure::kGeneric : failure;
    ++req.generation;
    req.told = false;
    return true;
}

void MarkTranscribeTold()
{
    (void)Ideas();
    s_ideas.transcribe.told = true;
}

void SeedIdeas(uint32_t seed)
{
    s_seed = seed;
}

void SetIdeasLink(bool wifi, bool gemini)
{
    (void)Ideas();
    s_ideas.wifi = wifi;
    s_ideas.gemini = gemini;
}

bool SetIdeaAudioOnly(const char *recording_id, bool audio_only)
{
    (void)Ideas();
    const int at = FindIdea(recording_id);
    if (at < 0) {
        return false;
    }
    SetTranscript(s_deck[at], !audio_only);
    return true;
}

const NotesData &Notes()
{
    if (!s_notes_loaded) {
        Use(NotesVariant::kN1);  // N1 until a variant is chosen, as Home's is P1
    }
    // A recording gone takes its day's count with it. On the device, the card's list, and the request a save started
    // (FOLLOUP_UI_PORT §19, slice 5).
    s_notes.list = LiveNotesOn() ? s_live_notes->read() : s_notes_deck.data;
    return s_notes;
}

void Use(NotesVariant variant)
{
    const NotesRow &row = kNotesRows[static_cast<size_t>(variant)];
    s_notes_loaded = true;
    s_status = kBars[static_cast<size_t>(row.bar)];
    s_notes_deck.data.card = row.card;
    s_notes_deck.Load(row.days, row.day_count);
    s_notes = {s_notes_deck.data, kNoRequest};
    if (row.tweak == NoteTweak::kLongFirst) {
        s_notes_deck.items[0].words = kNoteLong;
    } else if (row.tweak == NoteTweak::kTranscribing) {
        s_notes_deck.items[2].body = B::kTranscribing;
        s_notes.transcribe = {TranscribePhase::kStarted, s_notes_deck.items[2].recording_id, TranscribeFailure::kGeneric, 1, false};
    }
    s_note_delete = row.delete_result;
    s_note_follow = row.follow_result;
    s_note_todo = row.todo_result;
}

NoteWrite SetNoteFollowUp(const char *recording_id, bool pinned)
{
    if (LiveNotesOn()) {
        return s_live_notes->set_follow_up(recording_id, pinned);
    }
    FollowupItem *item = nullptr;
    const NoteWrite answer = NoteAnswer(recording_id, s_note_follow, item);
    if (answer == NoteWrite::kDone) {
        item->pinned = pinned;
    }
    return answer;
}

NoteWrite DeleteNote(const char *recording_id)
{
    if (LiveNotesOn()) {
        return s_live_notes->remove(recording_id);
    }
    FollowupItem *item = nullptr;
    const NoteWrite answer = NoteAnswer(recording_id, s_note_delete, item);
    if (answer == NoteWrite::kDone) {
        s_notes_deck.Remove(recording_id);
    }
    return answer;
}

NoteWrite MakeNoteATodo(const char *recording_id)
{
    if (LiveNotesOn()) {
        return s_live_notes->make_todo(recording_id);
    }
    FollowupItem *item = nullptr;
    const NoteWrite answer = NoteAnswer(recording_id, s_note_todo, item);
    if (answer == NoteWrite::kDone) {
        s_notes_deck.Remove(recording_id);  // its kind is now To-do, so it is no note: Notes lists the kinds Note and Idea
    }
    return answer;
}

bool FinishNoteTranscription(bool succeeded, TranscribeFailure failure)
{
    (void)Notes();
    TranscribeRequest &req = s_notes.transcribe;
    if (req.phase != TranscribePhase::kStarted) {
        return false;
    }
    // A note deleted, or made a to-do, while it was transcribed has no row to give its words to, so only the request lands. The screen still tells the outcome as news.
    s_notes_deck.LandTranscript(req.recording_id, succeeded, kNoteTranscribed);
    req.phase = succeeded ? TranscribePhase::kSucceeded : TranscribePhase::kFailed;
    req.failure = succeeded ? TranscribeFailure::kGeneric : failure;
    ++req.generation;
    req.told = false;
    return true;
}

void MarkNotesTold()
{
    (void)Notes();
    s_notes.transcribe.told = true;
}

const TodosData &Todos()
{
    if (!s_todos_loaded) {
        Use(TodosVariant::kD1);  // D1 until a variant is chosen, as Home's is P1
    }
    // A recording gone takes its day's count with it; on the device, the card's list, as Notes' is.
    s_todos.list = LiveTodosOn() ? s_live_todos->read() : s_todos_deck.data;
    return s_todos;
}

void Use(TodosVariant variant)
{
    const TodosRow &row = kTodosRows[static_cast<size_t>(variant)];
    s_todos_loaded = true;
    s_status = kBars[static_cast<size_t>(row.bar)];
    s_todos_deck.data.card = row.card;
    s_todos_deck.Load(row.days, row.day_count);
    s_todos = {s_todos_deck.data, kNoRequest};
    if (row.tweak == TodoTweak::kLongFirst) {
        s_todos_deck.items[0].words = kTodoLong;
    } else if (row.tweak == TodoTweak::kTranscribing) {
        s_todos_deck.items[3].body = B::kTranscribing;
        s_todos.transcribe = {TranscribePhase::kStarted, s_todos_deck.items[3].recording_id, TranscribeFailure::kGeneric, 1, false};
    }
    s_todo_delete = row.delete_result;
    s_todo_follow = row.follow_result;
    s_todo_complete = row.complete_result;
}

TodoWrite SetTodoFollowUp(const char *recording_id, bool pinned)
{
    if (LiveTodosOn()) {
        return s_live_todos->set_follow_up(recording_id, pinned);
    }
    FollowupItem *item = nullptr;
    const TodoWrite answer = TodoAnswer(recording_id, s_todo_follow, item);
    if (answer == TodoWrite::kDone) {
        item->pinned = pinned;
    }
    return answer;
}

TodoWrite SetTodoCompleted(const char *recording_id, bool completed)
{
    if (LiveTodosOn()) {
        return s_live_todos->set_completed(recording_id, completed);
    }
    FollowupItem *item = nullptr;
    const TodoWrite answer = TodoAnswer(recording_id, s_todo_complete, item);
    if (answer == TodoWrite::kDone) {
        item->checked = completed;
    }
    return answer;
}

TodoWrite DeleteTodo(const char *recording_id)
{
    if (LiveTodosOn()) {
        return s_live_todos->remove(recording_id);
    }
    FollowupItem *item = nullptr;
    const TodoWrite answer = TodoAnswer(recording_id, s_todo_delete, item);
    if (answer == TodoWrite::kDone) {
        s_todos_deck.Remove(recording_id);
    }
    return answer;
}

bool FinishTodoTranscription(bool succeeded, TranscribeFailure failure)
{
    (void)Todos();
    TranscribeRequest &req = s_todos.transcribe;
    if (req.phase != TranscribePhase::kStarted) {
        return false;
    }
    // A to-do deleted while it was transcribed has no row to give its words to, so only the request lands. The screen still tells the outcome as news.
    s_todos_deck.LandTranscript(req.recording_id, succeeded, kTodoTranscribed);
    req.phase = succeeded ? TranscribePhase::kSucceeded : TranscribePhase::kFailed;
    req.failure = succeeded ? TranscribeFailure::kGeneric : failure;
    ++req.generation;
    req.told = false;
    return true;
}

void MarkTodosTold()
{
    (void)Todos();
    s_todos.transcribe.told = true;
}

namespace {

// Details opened on a live list's recording: its copy is its own (CopyLive), and no deck holds it.
bool DetailsLive()
{
    return s_details_loaded && !s_details_variant && s_details_deck == nullptr;
}

// The request the recording on show belongs to: the request of the deck it was opened from, which Notes and To-dos keep, so the list and Details tell and follow one request;
// Follow-ups' deck and a variant's own recording have no list request, and Details keeps its own. A live recording's is the owner its Open chose (s_details_owner).
TranscribeRequest &RequestOfDetails()
{
    const bool live = DetailsLive();
    if (s_details_deck == &s_notes_deck || (live && s_details_owner == kLiveNotes)) {
        (void)Notes();  // loads Notes' working copy if it is not (a deck is only found once built, so this changes nothing), so `s_notes` is the one the list reads
        return s_notes.transcribe;
    }
    if (s_details_deck == &s_todos_deck || (live && s_details_owner == kLiveTodos)) {
        (void)Todos();  // as above for To-dos
        return s_todos.transcribe;
    }
    if (live && s_details_owner == kLiveIdeas) {
        return s_ideas.transcribe;
    }
    return s_details_own;
}

// The request that is running now, whichever owner holds it: Notes', To-dos' or Details' own, and on the device Vibe check's too, since the one transcription service runs them all.
// The archive has one request in flight (the earlier firmware's `request_in_flight`), so a request started under one owner holds Transcribe back under the others. A deck never
// loaded holds no request.
const TranscribeRequest *RunningRequest()
{
    if (LiveTranscribeOn() && s_ideas.transcribe.phase == TranscribePhase::kStarted) {
        return &s_ideas.transcribe;
    }
    if (s_notes_loaded && s_notes.transcribe.phase == TranscribePhase::kStarted) {
        return &s_notes.transcribe;
    }
    if (s_todos_loaded && s_todos.transcribe.phase == TranscribePhase::kStarted) {
        return &s_todos.transcribe;
    }
    return s_details_own.phase == TranscribePhase::kStarted ? &s_details_own : nullptr;
}

// An outcome that has ended a request and not yet been shown: the next screen built tells it, so a new request must not take its place.
bool UntoldOutcome(const TranscribeRequest &req)
{
    return (req.phase == TranscribePhase::kSucceeded || req.phase == TranscribePhase::kFailed) && !req.told;
}

// The owner whose request `req` is, of those RunningRequest names.
LiveOwner OwnerOf(const TranscribeRequest *req)
{
    return req == &s_ideas.transcribe ? kLiveIdeas : req == &s_notes.transcribe ? kLiveNotes : req == &s_todos.transcribe ? kLiveTodos : kLiveDetails;
}

void TakeLiveWords(const char *words);

// The working copy as its owners have it: the recording from the deck it was opened from, and the request as this recording's. One request runs at a time, whichever recording and
// owner it is for, so a request for another recording is no news here: it leaves the request idle and says only that Transcribe has to wait. So does one for this recording that
// another owner holds, which an Open follows (OpenDetails) and so is met only if it began after.
void SyncDetails()
{
    if (s_details_deck != nullptr) {
        if (const FollowupItem *found = s_details_deck->Find(s_details.item.recording_id); found != nullptr) {
            s_details.item.has_transcript = found->body == B::kTranscript;
            s_details.item.words = s_details.item.has_transcript ? found->words : "";
        }
    } else if (DetailsLive() && !s_details.item.has_transcript) {
        // A live recording's transcript arrives in the live lists, in place: Details takes its words from there.
        Deck *deck = nullptr;
        const char *day = nullptr;
        const FollowupItem *found = FindInDecks(s_details.item.recording_id, deck, day);
        if (found != nullptr && deck == nullptr && found->body == B::kTranscript) {
            TakeLiveWords(found->words);
        }
    }
    s_details.gemini = DetailsLive() ? LiveGeminiReady() : s_details.gemini;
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
        Use(DetailsVariant::kI1);  // I1 until a variant or an Open is chosen, as Home's is P1
    }
    SyncDetails();
    return s_details;
}

void Use(DetailsVariant variant)
{
    const DetailsRow &row = kDetailsRows[static_cast<size_t>(variant)];
    s_details_loaded = true;
    s_details_variant = true;
    s_details_deck = nullptr;
    s_status = kBars[static_cast<size_t>(row.bar)];
    s_details = {*row.item, row.gemini, kNoRequest, false};
    s_details_own = row.transcribing ? TR{TranscribePhase::kStarted, row.item->recording_id, TranscribeFailure::kGeneric, 1, false} : kNoRequest;
    SyncDetails();
}

namespace {

// The live list's recording copied whole, so Details keeps its words while the list is read again under it. The undated
// group and a row with no time become Details' own: no date titles it "Details", no time reads "Time not set"
// (FOLLOUP_UI_PORT §13). On LVGL's task, with the display's lock held.
struct LiveCopy {
    FollowupItem item{};
    std::string id, time, duration, tag, words, day;
};
LiveCopy s_live_copy;

const FollowupItem *CopyLive(const FollowupItem &found, const char *&day)
{
    s_live_copy.id = found.recording_id;
    s_live_copy.time = found.time;
    s_live_copy.duration = found.duration;
    s_live_copy.tag = found.tag;
    s_live_copy.words = found.words;
    s_live_copy.day = day;
    s_live_copy.item = found;
    s_live_copy.item.recording_id = s_live_copy.id.c_str();
    s_live_copy.item.time = s_live_copy.time == words::kTimeNotSet ? nullptr : s_live_copy.time.c_str();
    s_live_copy.item.duration = s_live_copy.duration.c_str();
    s_live_copy.item.tag = s_live_copy.tag.c_str();
    s_live_copy.item.words = s_live_copy.words.c_str();
    day = s_live_copy.day == words::kDateNotSet ? nullptr : s_live_copy.day.c_str();
    return &s_live_copy.item;
}

// A live recording's transcript, copied into Details' own copy.
void TakeLiveWords(const char *words)
{
    s_live_copy.words = words;
    s_live_copy.item.words = s_live_copy.words.c_str();
    s_details.item.words = s_live_copy.words.c_str();
    s_details.item.has_transcript = true;
}

}  // namespace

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
    if (s_details_loaded && s_details_variant && std::strcmp(s_details.item.recording_id, recording_id) == 0) {
        return true;  // the variant's own recording, as the variant has it
    }
    Deck *deck = nullptr;
    const char *day = nullptr;
    const FollowupItem *found = FindInDecks(recording_id, deck, day);
    if (found == nullptr) {
        return false;
    }
    const bool transcript = found->body == B::kTranscript;
    // The mock's Follow-ups deck sets no `pinned`, its rows being follow-ups all, so it is pinned here. A live row's
    // pin is the card's `follow_up` in every list, taken as it stands, as the old's Details drew its pin
    // (FOLLOUP_UI_PORT §19): a follow-up the old completed, `follow_up` cleared, stands in Follow-ups with no pin.
    const bool live = deck == nullptr;
    const bool pinned = found->pinned || deck == &s_followups;
    if (live) {
        found = CopyLive(*found, day);
    }
    // Details' own request outlives an Open, so a recording whose transcription runs is still being transcribed when Details is opened again; a variant's does not outlive the variant.
    if (s_details_variant) {
        s_details_own = kNoRequest;
    }
    // An outcome of Details' own that was told is over: no Open shows it again. Its generation stays, so the next request's is new.
    if ((s_details_own.phase == TranscribePhase::kSucceeded || s_details_own.phase == TranscribePhase::kFailed) && s_details_own.told) {
        s_details_own = {TranscribePhase::kIdle, nullptr, TranscribeFailure::kGeneric, s_details_own.generation, false};
    }
    // A live recording's request is the list's it was opened from, Details' own with none; one that runs for it already is followed, whoever holds it — a save's, Vibe check's, or
    // a list's when opened from elsewhere — so its wait shows here and Transcribe waits (FOLLOUP_UI_PORT §13).
    s_details_owner = from == DetailsFrom::kNotes ? kLiveNotes : from == DetailsFrom::kTodos ? kLiveTodos : kLiveDetails;
    if (const TranscribeRequest *running = live ? RunningRequest() : nullptr; running != nullptr && std::strcmp(running->recording_id, found->recording_id) == 0) {
        s_details_owner = OwnerOf(running);
    }
    s_details_loaded = true;
    s_details_variant = false;
    s_details_deck = deck;
    s_details = {{found->recording_id, day, found->time, found->duration, found->tag, transcript ? found->words : "", transcript, pinned}, true, kNoRequest, false};
    // A row that says it is being transcribed, with no request running anywhere, is a transcription Details has not been told of: it starts a request of its own, a new generation whose
    // wait is news. An outcome told before stays told: it belongs to the request that ended, and only a running request shows a wait. An outcome not yet told is never taken
    // over: the screen that tells it comes first. A live row says so only while the live request of its owner runs, so it starts none.
    TranscribeRequest &req = RequestOfDetails();
    if (!live && found->body == B::kTranscribing && RunningRequest() == nullptr && !UntoldOutcome(req)) {
        req = {TranscribePhase::kStarted, found->recording_id, TranscribeFailure::kGeneric, req.generation + 1, false};
    }
    SyncDetails();
    return true;
}

bool StartDetailsTranscription()
{
    (void)Details();
    TranscribeRequest &req = RequestOfDetails();
    if (s_details.item.has_transcript || !s_details.gemini || RunningRequest() != nullptr) {
        return false;
    }
    if (DetailsLive()) {
        // The session's start, on the request of the list the recording was opened from, or Details' own; the live rows say "Transcribing…" (FOLLOUP_UI_PORT §19, slice 5).
        if (TranscriptionRunning() || !s_live_transcribe->begin(s_details.item.recording_id)) {
            return false;
        }
        req = {TranscribePhase::kStarted, KeepLiveId(s_details_owner, s_details.item.recording_id), TranscribeFailure::kGeneric, req.generation + 1, false};
        SyncDetails();
        return true;
    }
    req = {TranscribePhase::kStarted, s_details.item.recording_id, TranscribeFailure::kGeneric, req.generation + 1, false};
    // The list the recording came from shows it transcribing.
    if (FollowupItem *item = s_details_deck != nullptr ? s_details_deck->Find(req.recording_id) : nullptr; item != nullptr) {
        item->body = B::kTranscribing;
    }
    SyncDetails();
    return true;
}

bool FinishDetailsTranscription(bool succeeded, TranscribeFailure failure)
{
    (void)Details();
    // A list's request lands as the list lands it, with the transcript in its deck, and Vibe check's as Vibe check lands it; Follow-ups' deck and a variant have Details' own,
    // which also lands here while it runs under a recording another owner's request is shown for.
    const TranscribeRequest &owner = RequestOfDetails();
    const bool runs = owner.phase == TranscribePhase::kStarted;
    if (&owner == &s_notes.transcribe && (runs || s_details_own.phase != TranscribePhase::kStarted)) {
        return FinishNoteTranscription(succeeded, failure);
    }
    if (&owner == &s_todos.transcribe && (runs || s_details_own.phase != TranscribePhase::kStarted)) {
        return FinishTodoTranscription(succeeded, failure);
    }
    if (&owner == &s_ideas.transcribe && runs) {
        return FinishTranscribe(succeeded, failure);
    }
    TranscribeRequest &req = s_details_own;
    if (req.phase != TranscribePhase::kStarted) {
        return false;
    }
    if (s_details_deck != nullptr) {
        s_details_deck->LandTranscript(req.recording_id, succeeded, kDetailsShort);
    }
    // A live recording's words come from the live lists, which have them before the outcome lands (SyncDetails).
    if (succeeded && !DetailsLive() && std::strcmp(req.recording_id, s_details.item.recording_id) == 0) {
        s_details.item.has_transcript = true;
        s_details.item.words = kDetailsShort;
    }
    req.phase = succeeded ? TranscribePhase::kSucceeded : TranscribePhase::kFailed;
    req.failure = succeeded ? TranscribeFailure::kGeneric : failure;
    ++req.generation;
    req.told = false;
    SyncDetails();
    return true;
}

void MarkDetailsTold()
{
    (void)Details();
    RequestOfDetails().told = true;
    SyncDetails();
}

void SetDetailsGemini(bool ready)
{
    (void)Details();
    s_details.gemini = ready;
}

// --- Record -----------------------------------------------------------------------------------------------------------------------------------

namespace {

// One row for each variant, kept small: the flags, what the next clip is, and how far into a recording the variant stands.
enum class RecordStep : uint8_t { kRest, kHold, kSheet, kWrite, kTranscribe };
struct RecordRow {
    bool card = true, gemini = true;
    RecordClip next = RecordClip::kGood;
    RecordStep step = RecordStep::kRest;
    Bar bar = Bar::kB1;
};
constexpr RecordRow kRecordRows[] = {
    /* R1  ready              */ {},
    /* R2  recording          */ {.step = RecordStep::kHold},
    /* R3  over Summary       */ {.step = RecordStep::kHold},
    /* R4  the sheet          */ {.step = RecordStep::kSheet},
    /* R5  saving             */ {.step = RecordStep::kWrite},
    /* R6  transcribing       */ {.step = RecordStep::kTranscribe},
    /* R7  no card            */ {.card = false},
    /* R8  no Gemini          */ {.gemini = false, .bar = kBarB6},
    /* R9  too short          */ {.next = RecordClip::kTooShort},
    /* R10 no speech          */ {.next = RecordClip::kNoSpeech},
    /* R11 recorder fails     */ {.next = RecordClip::kCannotStart},
    /* R12 over Notes         */ {.step = RecordStep::kHold},
};
static_assert(sizeof(kRecordRows) / sizeof(kRecordRows[0]) == static_cast<size_t>(RecordVariant::kR12) + 1, "one row for each Record variant");

constexpr int kSavedIds = 32;  // the ids the saves are given, each used once
constexpr int kSavedIdBytes = 12;
EXT_RAM_BSS_ATTR char s_saved_ids[kSavedIds][kSavedIdBytes];
constexpr const char *kSeconds[] = {"", "1 s", "2 s", "3 s", "4 s", "5 s", "6 s", "7 s", "8 s", "9 s", "10 s"};
static_assert(sizeof(kSeconds) / sizeof(kSeconds[0]) == static_cast<size_t>(record_rules::kMaxSeconds) + 1, "a length for each second of a clip");
constexpr const char *kRecordTags[] = {"Note", "To-do", "Idea"};  // the tag's words, in RecordTag's order; the stored tag of a to-do is kTask

RecordData s_record = {};
bool s_record_loaded = false;
uint16_t s_saved_count = 0;
const char *s_last_saved = nullptr;
RecordTag s_last_tag = RecordTag::kNote;
const LiveRecord *s_live_record = nullptr;  // set by live_model on the device (FOLLOUP_UI_PORT §19, slice 3)

bool LiveRecordOn()
{
    return s_live_record != nullptr;
}

// A to-do goes to To-dos' deck; a note and an idea to Notes', which lists both kinds (FOLLOUP_UI_PORT §14).
bool IsTodo(RecordTag tag) { return tag == RecordTag::kTask; }

// The deck is loaded (N1 or D1 until a variant is chosen) before a save lands in it.
void LoadDeck(RecordTag tag)
{
    if (IsTodo(tag)) {
        (void)Todos();
    } else {
        (void)Notes();
    }
}

TranscribeRequest &DeckRequest(RecordTag tag)
{
    return IsTodo(tag) ? s_todos.transcribe : s_notes.transcribe;
}

}  // namespace

bool TranscriptionRunning()
{
    // On the device the service's own request counts too: it starts before the model's and ends a moment before its outcome lands.
    return RunningRequest() != nullptr || (s_ideas_loaded && s_ideas.transcribe.phase == TranscribePhase::kStarted) ||
           (LiveTranscribeOn() && s_live_transcribe->running());
}

TranscribeOwner RunningTranscription()
{
    if ((s_ideas_loaded || LiveTranscribeOn()) && s_ideas.transcribe.phase == TranscribePhase::kStarted) {
        return TranscribeOwner::kIdeas;
    }
    if (s_notes_loaded && s_notes.transcribe.phase == TranscribePhase::kStarted) {
        return TranscribeOwner::kNotes;
    }
    if (s_todos_loaded && s_todos.transcribe.phase == TranscribePhase::kStarted) {
        return TranscribeOwner::kTodos;
    }
    return s_details_own.phase == TranscribePhase::kStarted ? TranscribeOwner::kDetails : TranscribeOwner::kNone;
}

const RecordData &Record()
{
    if (!s_record_loaded) {
        Use(RecordVariant::kR1);
    }
    if (LiveRecordOn()) {
        s_record.card = s_live_record->card();
        s_record.gemini = LiveGeminiReady();
    }
    return s_record;
}

void SetLiveRecord(const LiveRecord *live)
{
    s_live_record = live;
}

void Use(RecordVariant variant)
{
    const RecordRow &row = kRecordRows[static_cast<size_t>(variant)];
    s_record_loaded = true;
    s_record = {RecordPhase::kIdle, row.next, row.card, row.gemini, RecordTag::kNote, 1};
    if (row.step == RecordStep::kTranscribe) {
        Use(NotesVariant::kN1);  // no request running: the saved note's is the one that runs
    }
    if (row.step >= RecordStep::kHold) {
        (void)StartRecording();
    }
    if (row.step >= RecordStep::kSheet) {
        (void)StopRecording(3000);
    }
    if (row.step >= RecordStep::kWrite) {
        (void)SaveRecording(RecordTag::kNote);
    }
    if (row.step >= RecordStep::kTranscribe) {
        (void)FinishRecordSave(true);
    }
    s_status = kBars[static_cast<size_t>(row.bar)];
}

RecordStart StartRecording()
{
    (void)Record();
    if (LiveRecordOn()) {
        if (!s_record.card || s_record.phase != RecordPhase::kIdle) {
            return RecordStart::kNotNow;
        }
        const RecordStart started = s_live_record->start(TranscriptionRunning());
        if (started == RecordStart::kStarted) {
            s_record.phase = RecordPhase::kRecording;
        }
        return started;
    }
    if (!s_record.card || s_record.phase != RecordPhase::kIdle || TranscriptionRunning()) {
        return RecordStart::kNotNow;
    }
    if (s_record.next_clip == RecordClip::kCannotStart) {
        s_record.next_clip = RecordClip::kGood;
        return RecordStart::kFailed;
    }
    s_record.phase = RecordPhase::kRecording;
    return RecordStart::kStarted;
}

RecordStop StopRecording(int32_t held_ms)
{
    (void)Record();
    if (s_record.phase != RecordPhase::kRecording) {
        return RecordStop::kNotRecording;
    }
    if (LiveRecordOn()) {
        int8_t seconds = 1;
        const RecordStop stopped = s_live_record->stop(&seconds);
        s_record.seconds = seconds;
        s_record.phase = stopped == RecordStop::kChoose ? RecordPhase::kChoosing : RecordPhase::kIdle;
        return stopped;
    }
    const RecordClip clip = s_record.next_clip;
    s_record.next_clip = RecordClip::kGood;
    s_record.seconds = static_cast<int8_t>(record_rules::ClipSeconds(held_ms));
    if (clip == RecordClip::kTooShort || clip == RecordClip::kNoSpeech) {
        s_record.phase = RecordPhase::kIdle;  // the clip is thrown away
        return clip == RecordClip::kTooShort ? RecordStop::kTooShort : RecordStop::kNoSpeech;
    }
    s_record.phase = RecordPhase::kChoosing;
    return RecordStop::kChoose;
}

bool DiscardRecording()
{
    (void)Record();
    if (s_record.phase != RecordPhase::kChoosing) {
        return false;
    }
    s_record.phase = RecordPhase::kIdle;
    if (LiveRecordOn()) {
        s_live_record->discard();
    }
    return true;
}

bool SaveRecording(RecordTag tag)
{
    (void)Record();
    if (s_record.phase != RecordPhase::kChoosing) {
        return false;
    }
    s_record.phase = RecordPhase::kSaving;
    s_record.tag = tag;
    if (LiveRecordOn()) {
        s_live_record->save(tag);
    }
    return true;
}

RecordSaved FinishRecordSave(bool succeeded)
{
    (void)Record();
    if (s_record.phase != RecordPhase::kSaving) {
        return RecordSaved::kNone;
    }
    s_record.phase = RecordPhase::kIdle;
    const RecordTag tag = s_record.tag;
    if (LiveRecordOn()) {
        // The card holds the recording now; its row comes with the lists' next listing. With Gemini ready the session
        // started its transcription with the save: the deck's request, as the mock's, so its one-at-a-time guard sees it.
        if (!succeeded) {
            return RecordSaved::kFailed;
        }
        s_last_saved = s_live_record->saved_id();
        s_last_tag = tag;
        if (s_last_saved == nullptr || !LiveTranscribeOn() || !s_live_transcribe->after_save()) {
            return RecordSaved::kSaved;
        }
        LoadDeck(tag);
        TranscribeRequest &req = DeckRequest(tag);
        const char *id = KeepLiveId(IsTodo(tag) ? kLiveTodos : kLiveNotes, s_last_saved);
        req = {TranscribePhase::kStarted, id, TranscribeFailure::kGeneric, req.generation + 1, false, true};
        return RecordSaved::kTranscribing;
    }
    Deck &deck = IsTodo(tag) ? s_todos_deck : s_notes_deck;
    LoadDeck(tag);  // a deck no one built is the variant's first, as Home's is P1
    if (!succeeded || s_saved_count >= kSavedIds) {
        return RecordSaved::kFailed;  // the mock has an id for each of 32 saves in all and never reuses one (FOLLOUP_UI_PORT §7)
    }
    char *id = s_saved_ids[s_saved_count];
    std::snprintf(id, kSavedIdBytes, "saved-%03u", static_cast<unsigned>(s_saved_count + 1));
    const FollowupItem item = {.recording_id = id, .time = "10:42 AM", .duration = kSeconds[s_record.seconds], .tag = kRecordTags[static_cast<size_t>(tag)],
                               .words = "", .audio_only = true, .body = B::kNone, .checked = false, .pinned = false};
    if (!deck.AddToday(item)) {
        return RecordSaved::kFailed;
    }
    ++s_saved_count;
    s_last_saved = id;
    s_last_tag = tag;
    // With Gemini ready and no transcription running, the saved recording is transcribed: the deck's request, so the one-at-a-time guard of Notes, To-dos and Details sees it.
    if (!s_record.gemini || TranscriptionRunning()) {
        return RecordSaved::kSaved;
    }
    deck.items[0].body = B::kTranscribing;
    TranscribeRequest &req = DeckRequest(tag);
    req = {TranscribePhase::kStarted, id, TranscribeFailure::kGeneric, req.generation + 1, false, true};
    return RecordSaved::kTranscribing;
}

const TranscribeRequest *RecordTranscription()
{
    if (s_last_saved == nullptr) {
        return nullptr;
    }
    LoadDeck(s_last_tag);
    const TranscribeRequest &req = DeckRequest(s_last_tag);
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

void MarkRecordTold()
{
    if (IsTodo(s_last_tag)) {
        MarkTodosTold();
    } else {
        MarkNotesTold();
    }
}

const char *LastSavedRecording()
{
    return s_last_saved;
}

RecordTag LastSavedTag()
{
    return s_last_tag;
}

// --- Settings ---------------------------------------------------------------------------------------------------------------------------------

namespace {

// The access point's network, the prefix "Followup" (`CONFIG_FOLLOWUP_WIFI_AP_PREFIX`), a hyphen and the last three bytes of the board's MAC in upper case, and the setup page's address
// without "http://" (the earlier firmware's `wifi_service.cpp`, `ap_url`).
constexpr const char *kApName = "Followup-A1B2C3";
constexpr const char *kApAddress = "192.168.4.1";
constexpr const char *kFreeRoomy = "28.4 GB free";
constexpr const char *kFreeEmptied = "32.0 GB free";  // a formatted card is all free: the card of G1, 28.4 GB free at 12 %, is about 32.3 GB
constexpr const char *kFreeNearlyFull = "512.0 MB free";
constexpr uint16_t kFormatWaitS = live_rules::FormatWaitSeconds(32300000000ULL);  // the G1 card's wait: about 25 s

// The networks of the Wi-Fi screen's variants (FOLLOUP_UI_PORT §16): the first six are W1's, 0 to 7 are W2's, and 8 is W7's name that is too long for its row. The one joined is an index
// into this table, which Settings' bar reads: Wi-Fi on and joined is "connected", on and joined to none "not connected". Wi-Fi off hides the connection and keeps it, as the earlier
// firmware joins the last network again when the radio comes back.
constexpr WifiNetwork kNets[] = {
    {"Home Studio", true, 3},       {"Maple Cafe Guest", false, 3}, {"Office-5G", true, 3},   {"NETGEAR42", true, 2},
    {"Pixel_7731", true, 1},        {"Library Free WiFi", false, 3}, {"Apt 3B", true, 2},      {"xfinitywifi", false, 1},
    {"Library Free WiFi Guest Network 5", true, 2},
};
constexpr int kNetCount = static_cast<int>(sizeof(kNets) / sizeof(kNets[0]));
constexpr int kHomeStudio = 0;
constexpr int kOffice5G = 2;
int s_in_use_net = kHomeStudio;

// One row for each variant, in the enum's order: the toggles, the card, the format in flight (its generation is 1 while it runs) and, for the dialog, nothing more: that
// state is the screen's own.
struct SettingsRow {
    bool wifi = true, access_point = false, card = true;
    const char *free_words = kFreeRoomy;
    int8_t used_percent = 12;
    FormatPhase phase = FormatPhase::kIdle;
    uint8_t generation = 0;
};
constexpr SettingsRow kSettingsRows[] = {
    /* G1 at rest            */ {},
    /* G2 Wi-Fi off          */ {.wifi = false},
    /* G3 access point on    */ {.access_point = true},
    /* G4 no card            */ {.card = false, .free_words = nullptr, .used_percent = 0},
    /* G5 formatting         */ {.phase = FormatPhase::kStarted, .generation = 1},
    /* G6 Format SD asked    */ {},
    /* G7 the extremes       */ {.access_point = true, .free_words = kFreeNearlyFull, .used_percent = 96},
};
static_assert(sizeof(kSettingsRows) / sizeof(kSettingsRows[0]) == static_cast<size_t>(SettingsVariant::kG7) + 1, "one row for each Settings variant");

SettingsData s_settings;  // zero until Use() fills it, which Settings() and every write call first
bool s_settings_loaded = false;
const LiveSettings *s_live_settings = nullptr;  // set by live_model on the device (FOLLOUP_UI_PORT §19)
// What Settings() returns while live: the card's own over the mock's toggles, a copy, so the variant in s_settings
// stays whole for the host tests.
SettingsData s_settings_live;

bool LiveSettingsOn()
{
    return s_live_settings != nullptr;
}

const LiveWifi *s_live_wifi = nullptr;  // set by live_model on the device (FOLLOUP_UI_PORT §19, slice 4)

bool LiveWifiOn()
{
    return s_live_wifi != nullptr;
}
// The bar's own: the Wi-Fi glyph says the access point (phone setup), Wi-Fi on or Wi-Fi off, and the star shows while Wi-Fi is on (Gemini needs it). The rest is B1's.
DeviceStatus s_settings_bar = {"10:42 AM", WifiState::kConnected, true, 82, false};

void SyncSettingsBar()
{
    const bool joined = s_settings.wifi && s_in_use_net >= 0;
    s_settings_bar.wifi = s_settings.access_point ? WifiState::kPhoneSetup : !s_settings.wifi ? WifiState::kOff : joined ? WifiState::kConnected : WifiState::kNotConnected;
    s_settings_bar.gemini_ready = joined;
    s_status = &s_settings_bar;
}

void SeedWifi(WifiVariant variant);
void CancelJoin();

}  // namespace

const SettingsData &Settings()
{
    if (!s_settings_loaded) {
        Use(SettingsVariant::kG1);  // G1 until a variant is chosen, as Home's is P1
    }
    if (!LiveSettingsOn() && !LiveWifiOn()) {
        return s_settings;
    }
    s_settings_live = s_settings;
    if (LiveSettingsOn()) {
        s_live_settings->storage(&s_settings_live);
    }
    if (LiveWifiOn()) {
        s_settings_live.wifi = s_live_wifi->radio();
    }
    return s_settings_live;
}

void SetLiveSettings(const LiveSettings *live)
{
    s_live_settings = live;
}

void Use(SettingsVariant variant)
{
    const SettingsRow &row = kSettingsRows[static_cast<size_t>(variant)];
    s_settings_loaded = true;
    s_settings = {row.wifi,
                  row.access_point,
                  kApName,
                  kApAddress,
                  row.card,
                  row.free_words,
                  row.used_percent,
                  {row.phase, FormatFailure::kGeneric, row.generation, false, kFormatWaitS}};
    SeedWifi(WifiVariant::kW1);  // each mock stands apart: Settings' variants have the connection as W1 has it
    SyncSettingsBar();
}

void SetWifi(bool on)
{
    (void)Settings();
    s_settings.wifi = on;
    if (!on) {
        s_settings.access_point = false;  // `StopWifiNow` ends the access point with the station
        CancelJoin();                     // and a join in flight with it
    }
    if (LiveWifiOn()) {
        s_live_wifi->set_radio(on);
    }
    SyncSettingsBar();
}

void SetAccessPoint(bool on)
{
    (void)Settings();
    s_settings.access_point = on;
    if (on) {
        s_settings.wifi = true;  // `SetAccessPointEnabled(true)` sets `s_wifi_enabled`
    }
    if (LiveWifiOn()) {
        // The radio is the service's and the access point stays the mock's: either way the bar's glyph is redrawn.
        s_live_wifi->set_radio(s_settings.wifi);
    }
    SyncSettingsBar();
}

bool StartFormat()
{
    if (LiveSettingsOn()) {
        return s_live_settings->start_format();
    }
    (void)Settings();
    if (!s_settings.card || s_settings.format.phase == FormatPhase::kStarted) {
        return false;
    }
    s_settings.format = {FormatPhase::kStarted, FormatFailure::kGeneric, s_settings.format.generation + 1, false,
                         kFormatWaitS};
    return true;
}

bool FinishFormat(bool succeeded, FormatFailure failure)
{
    (void)Settings();
    FormatRequest &req = s_settings.format;
    if (req.phase != FormatPhase::kStarted) {
        return false;
    }
    req.phase = succeeded ? FormatPhase::kSucceeded : FormatPhase::kFailed;
    req.failure = succeeded ? FormatFailure::kGeneric : failure;
    ++req.generation;
    req.told = false;
    if (succeeded) {
        s_settings.free_words = kFreeEmptied;
        s_settings.used_percent = 1;
    } else if (failure == FormatFailure::kNoCard) {
        s_settings.card = false;
        s_settings.free_words = nullptr;
        s_settings.used_percent = 0;
    }
    return true;
}

void MarkFormatTold()
{
    if (LiveSettingsOn()) {
        s_live_settings->told();
        return;
    }
    (void)Settings();
    s_settings.format.told = true;
}

// --- Wi-Fi ------------------------------------------------------------------------------------------------------------------------------------

namespace {

// What a variant sets: the scan's networks as indexes into kNets, the one joined and the request in flight.
struct WifiRow {
    int8_t found[kMaxListedNetworks];
    int8_t found_count;
    ScanPhase scan;
    int8_t in_use;
    ConnectPhase phase;
    ConnectFailure failure;
    uint8_t generation;
};
constexpr WifiRow kWifiRows[] = {
    /* W1 at rest      */ {{0, 1, 2, 3, 4, 5}, 6, ScanPhase::kDone, kHomeStudio, ConnectPhase::kIdle, ConnectFailure::kGeneric, 0},
    /* W2 eight        */ {{0, 1, 2, 3, 4, 5, 6, 7}, 8, ScanPhase::kDone, kHomeStudio, ConnectPhase::kIdle, ConnectFailure::kGeneric, 0},
    /* W3 scanning     */ {{}, 0, ScanPhase::kRunning, -1, ConnectPhase::kIdle, ConnectFailure::kGeneric, 0},
    /* W4 none found   */ {{}, 0, ScanPhase::kDone, -1, ConnectPhase::kIdle, ConnectFailure::kGeneric, 0},
    /* W5 scan failed  */ {{}, 0, ScanPhase::kFailed, -1, ConnectPhase::kIdle, ConnectFailure::kGeneric, 0},
    /* W6 Wi-Fi off    */ {{0, 1, 2, 3, 4, 5}, 6, ScanPhase::kDone, kHomeStudio, ConnectPhase::kIdle, ConnectFailure::kGeneric, 0},
    /* W7 a long name  */ {{0, 1, 2, 8, 3, 4}, 6, ScanPhase::kDone, kHomeStudio, ConnectPhase::kIdle, ConnectFailure::kGeneric, 0},
    /* W8 joining      */ {{0, 1, 2, 3, 4, 5}, 6, ScanPhase::kDone, -1, ConnectPhase::kStarted, ConnectFailure::kGeneric, 1},
    /* W9 joined       */ {{0, 1, 2, 3, 4, 5}, 6, ScanPhase::kDone, kOffice5G, ConnectPhase::kSucceeded, ConnectFailure::kGeneric, 2},
    /* W10 refused     */ {{0, 1, 2, 3, 4, 5}, 6, ScanPhase::kDone, -1, ConnectPhase::kFailed, ConnectFailure::kPassword, 2},
};
static_assert(sizeof(kWifiRows) / sizeof(kWifiRows[0]) == static_cast<size_t>(WifiVariant::kW10) + 1, "one row for each Wi-Fi variant");

ScanPhase s_scan = ScanPhase::kDone;
int8_t s_found[kMaxListedNetworks];
int s_found_count = 0;
WifiNetwork s_list[kMaxListedNetworks];
int s_list_count = 0;
int s_list_in_use = -1;
uint32_t s_revision = 0;
ConnectRequest s_connect = {};
DisconnectNews s_disconnect = {};
WifiData s_wifi_view;
int s_saved_net = kHomeStudio;  // the network the logic keeps a password for: the one last joined, -1 once forgotten
bool s_saved_refused = false;   // its saved password refused since: Connect asks for one again (the person, 2026-12-22)
bool s_forget_refused = false;  // RefuseForgets: the page's error frame
// The mock's address for whichever network is in use: one home network's, as the service would report it.
constexpr const char *kMockIpAddress = "192.168.1.42";
constexpr const char *kMockNetmask = "255.255.255.0";

// Connect with none typed joins this network with its saved password.
bool JoinsSaved(int net)
{
    return net >= 0 && net == s_saved_net && !s_saved_refused;
}

// The list the page shows: the scan's networks, then the one joined when the scan missed it, as the earlier firmware's coordinator adds it.
void RebuildList()
{
    s_list_count = 0;
    s_list_in_use = -1;
    for (int i = 0; i < s_found_count; ++i) {
        s_list[s_list_count++] = kNets[s_found[i]];
        if (s_found[i] == s_in_use_net) {
            s_list_in_use = s_list_count - 1;
        }
    }
    if (s_in_use_net >= 0 && s_list_in_use < 0) {
        s_list[s_list_count++] = kNets[s_in_use_net];
        s_list_in_use = s_list_count - 1;
    }
    ++s_revision;
}

int NetOf(const char *ssid)
{
    for (int i = 0; i < kNetCount; ++i) {
        if (std::strcmp(kNets[i].ssid, ssid) == 0) {
            return i;
        }
    }
    return -1;
}

void SeedWifi(WifiVariant variant)
{
    const WifiRow &row = kWifiRows[static_cast<size_t>(variant)];
    s_scan = row.scan;
    s_found_count = row.found_count;
    for (int i = 0; i < row.found_count; ++i) {
        s_found[i] = row.found[i];
    }
    s_in_use_net = row.in_use;
    s_saved_net = row.in_use >= 0 ? row.in_use : kHomeStudio;
    s_saved_refused = false;
    s_forget_refused = false;
    s_connect = {row.phase, row.failure, row.generation > 0 ? kNets[kOffice5G].ssid : nullptr, row.generation, false};
    s_disconnect = {};
    RebuildList();
}

void CancelJoin()
{
    if (s_connect.phase == ConnectPhase::kStarted) {
        s_connect.phase = ConnectPhase::kIdle;
    }
}

}  // namespace

const WifiData &Wifi()
{
    if (LiveWifiOn()) {
        return s_live_wifi->read();
    }
    const bool on = Settings().wifi;
    const bool joined = on && s_in_use_net >= 0;
    s_wifi_view = {on,          s_scan,      s_list, on ? s_list_count : 0, on ? s_list_in_use : -1, (s_revision << 1) | (on ? 1u : 0u),
                   s_connect,   s_disconnect, joined ? kMockIpAddress : "", joined ? kMockNetmask : ""};
    return s_wifi_view;
}

void Use(WifiVariant variant)
{
    (void)Settings();
    SeedWifi(variant);
    s_settings.wifi = variant != WifiVariant::kW6;
    s_settings.access_point = false;
    SyncSettingsBar();
}

bool StartScan()
{
    if (LiveWifiOn()) {
        return s_live_wifi->scan();
    }
    if (!Settings().wifi || s_scan == ScanPhase::kRunning) {
        return false;
    }
    s_scan = ScanPhase::kRunning;
    s_found_count = 0;
    RebuildList();
    return true;
}

bool FinishScan(ScanResult result)
{
    if (s_scan != ScanPhase::kRunning) {
        return false;
    }
    s_scan = result == ScanResult::kFailed ? ScanPhase::kFailed : ScanPhase::kDone;
    s_found_count = result == ScanResult::kFound ? kWifiRows[0].found_count : 0;
    for (int i = 0; i < s_found_count; ++i) {
        s_found[i] = kWifiRows[0].found[i];
    }
    RebuildList();
    return true;
}

bool StartConnect(const char *ssid, const char *password)
{
    if (LiveWifiOn()) {
        return s_live_wifi->connect(ssid, password);
    }
    const int net = NetOf(ssid);
    if (!Settings().wifi || net < 0 || s_connect.phase == ConnectPhase::kStarted) {
        return false;
    }
    // The password is handed to the service by the logic, and the mock keeps none; with none typed, a secured network
    // joins only when it is the saved one, with its saved password, and that password was not refused since.
    if (kNets[net].secured && (password == nullptr || password[0] == '\0') && !JoinsSaved(net)) {
        return false;
    }
    s_in_use_net = -1;  // the earlier firmware leaves the network it was on to join another
    s_connect = {ConnectPhase::kStarted, ConnectFailure::kGeneric, kNets[net].ssid, s_connect.generation + 1, false};
    RebuildList();
    SyncSettingsBar();
    return true;
}

bool FinishConnect(bool succeeded, ConnectFailure failure)
{
    if (s_connect.phase != ConnectPhase::kStarted) {
        return false;
    }
    s_connect.phase = succeeded ? ConnectPhase::kSucceeded : ConnectPhase::kFailed;
    s_connect.failure = succeeded ? ConnectFailure::kGeneric : failure;
    ++s_connect.generation;
    s_connect.told = false;
    if (succeeded) {
        s_in_use_net = NetOf(s_connect.ssid);
        s_saved_net = s_in_use_net;  // the old saves a join's network on success
        s_saved_refused = false;
    } else if (failure == ConnectFailure::kPassword && NetOf(s_connect.ssid) == s_saved_net) {
        s_saved_refused = true;
    }
    RebuildList();
    SyncSettingsBar();
    return true;
}

bool Disconnect()
{
    if (LiveWifiOn()) {
        return s_live_wifi->disconnect();
    }
    if (!Settings().wifi || s_in_use_net < 0) {
        return false;
    }
    s_disconnect = {kNets[s_in_use_net].ssid, s_disconnect.generation + 1, false, false};
    s_in_use_net = -1;
    RebuildList();
    SyncSettingsBar();
    return true;
}

bool Forget(const char *ssid)
{
    if (LiveWifiOn()) {
        return s_live_wifi->forget(ssid);
    }
    const int net = ssid != nullptr ? NetOf(ssid) : -1;
    if (net < 0 || s_forget_refused) {
        s_forget_refused = false;  // `wdeny` refuses one Forget
        return false;
    }
    s_disconnect = {kNets[net].ssid, s_disconnect.generation + 1, false, true};
    if (s_saved_net == net) {
        s_saved_net = -1;
        s_saved_refused = false;
    }
    if (s_in_use_net == net) {
        s_in_use_net = -1;
    }
    RebuildList();
    SyncSettingsBar();
    return true;
}

void RefuseForgets(bool refuse)
{
    s_forget_refused = refuse;
}

void MarkConnectTold()
{
    if (LiveWifiOn()) {
        s_live_wifi->connect_told();
        return;
    }
    s_connect.told = true;
}

void MarkDisconnectTold()
{
    if (LiveWifiOn()) {
        s_live_wifi->disconnect_told();
        return;
    }
    s_disconnect.told = true;
}

bool WifiSaved(const char *ssid)
{
    if (LiveWifiOn()) {
        return s_live_wifi->saved(ssid);
    }
    return ssid != nullptr && JoinsSaved(NetOf(ssid));
}

void WifiOpened()
{
    if (LiveWifiOn()) {
        (void)s_live_wifi->scan();  // the old's page scanned as it opened; the scan's own state says what it does
    }
}

void SetLiveWifi(const LiveWifi *live)
{
    s_live_wifi = live;
}

// --- Time -------------------------------------------------------------------------------------------------------------------------------------

namespace {

// The earlier firmware's catalogue of zones in its order (`kTimezones` in `timezone_service.cpp`), in the words `time_strings2.md` gives: the Australian three without "Time", the two Europes at 19
// characters the widest.
constexpr const char *kZones[kTimeZoneCount] = {
    "Eastern Time", "Central Time", "Mountain Time",     "Pacific Time",        "Alaska Time",         "Hawaii Time",       "UTC",          "UK Time",
    "Central Europe Time", "Eastern Europe Time", "Japan Time", "China Time", "Australia Eastern", "Australia Central", "Australia Western",
};
constexpr int kPacificTime = 3;
constexpr int kEasternEuropeTime = 9;

constexpr TimeClock kRestClock = {2026, 11, 29, 10, 42, false};   // 10:42 AM on 11/29/2026, the bar's time on every other screen
constexpr TimeClock kNetworkClock = {2026, 12, 1, 3, 7, true};    // what the network gives: every roller differs from the rest clock, so a roller that follows shows it
constexpr TimeClock kNeverSet = {2020, 1, 1, 12, 0, false};       // the rollers' start when the clock was never set: 12:00 AM, 01/01/2020 (the person, 2026-11-30)
constexpr TimeClock kLeapClock = {2028, 2, 29, 9, 15, true};      // the last day of February in a leap year
constexpr TimeClock kExtremeClock = {2079, 12, 31, 12, 59, true}; // the widest digits, and the last year the Year roller holds

// One row for each variant, in the enum's order.
struct TimeRow {
    int8_t zone;
    bool clock_set;
    TimeClock clock;
    bool wifi;   // the radio is on: Settings' toggle; the joined network stays as W1 has it
    TimePhase save_phase;
    uint8_t save_generation;
    TimePhase sync_phase;
    uint8_t sync_generation;
};
constexpr TimeRow kTimeRows[] = {
    /* T1 at rest        */ {kPacificTime, true, kRestClock, true, TimePhase::kIdle, 0, TimePhase::kIdle, 0},
    /* T2 Wi-Fi off      */ {kPacificTime, true, kRestClock, false, TimePhase::kIdle, 0, TimePhase::kIdle, 0},
    /* T3 never set      */ {kPacificTime, false, kNeverSet, false, TimePhase::kIdle, 0, TimePhase::kIdle, 0},
    /* T4 syncing        */ {kPacificTime, true, kRestClock, true, TimePhase::kIdle, 0, TimePhase::kStarted, 1},
    /* T5 synced         */ {kPacificTime, true, kNetworkClock, true, TimePhase::kIdle, 0, TimePhase::kSucceeded, 2},
    /* T6 sync failed    */ {kPacificTime, true, kRestClock, true, TimePhase::kIdle, 0, TimePhase::kFailed, 2},
    /* T7 saved          */ {kPacificTime, true, kRestClock, false, TimePhase::kSucceeded, 1, TimePhase::kIdle, 0},
    /* T8 save failed    */ {kPacificTime, true, kRestClock, false, TimePhase::kFailed, 1, TimePhase::kIdle, 0},
    /* T9 leap February  */ {kPacificTime, true, kLeapClock, false, TimePhase::kIdle, 0, TimePhase::kIdle, 0},
    /* T10 the extremes  */ {kEasternEuropeTime, true, kExtremeClock, true, TimePhase::kIdle, 0, TimePhase::kIdle, 0},
};
static_assert(sizeof(kTimeRows) / sizeof(kTimeRows[0]) == static_cast<size_t>(TimeVariant::kT10) + 1, "one row for each Time variant");

TimeData s_time;  // zero until Use() fills it, which Time() and every write call first
TimeData s_time_view;
bool s_time_loaded = false;
bool s_next_save_fails = false;
uint32_t s_time_revision = 0;
// The bar's own while Time is the screen: Settings' (the Wi-Fi glyph and the star follow the two toggles and the joined network) with the clock this model keeps, --:-- until it is set.
DeviceStatus s_time_bar;
char s_time_bar_clock[12];
const LiveClock *s_live_clock = nullptr;

// The live clock stands in for the variant's once live_model sets it.
bool LiveClockOn()
{
    return s_live_clock != nullptr;
}

bool WifiConnected()
{
    return Settings().wifi && s_in_use_net >= 0;
}

// With the live clock: a network joined on the live Wi-Fi; none while the Wi-Fi is the mock's.
bool LiveWifiConnected()
{
    if (!LiveWifiOn()) {
        return false;
    }
    const WifiData &wifi = s_live_wifi->read();
    return wifi.wifi && wifi.in_use >= 0;
}

void SyncTimeBar()
{
    SyncSettingsBar();
    s_time_bar = s_settings_bar;
    if (s_time.clock_set) {
        time_rules::ClockWords(s_time_bar_clock, sizeof s_time_bar_clock, s_time.clock.hour, s_time.clock.minute, s_time.clock.pm);
        s_time_bar.clock = s_time_bar_clock;
    } else {
        s_time_bar.clock = nullptr;
    }
    s_status = &s_time_bar;
}

void SetClock(const TimeClock &clock)
{
    s_time.clock = clock;
    s_time.clock_set = true;
    ++s_time_revision;
    SyncTimeBar();
}

}  // namespace

const char *const *TimeZoneNames()
{
    return kZones;
}

const TimeData &Time()
{
    if (!s_time_loaded) {
        Use(TimeVariant::kT1);  // T1 until a variant is chosen, as Home's is P1
    }
    s_time_view = s_time;
    s_time_view.connected = LiveClockOn() ? LiveWifiConnected() : WifiConnected();
    if (LiveClockOn()) {
        s_time_view.zone = static_cast<int8_t>(s_live_clock->zone());
        s_time_view.clock_set = s_live_clock->read(&s_time_view.clock);
        if (!s_time_view.clock_set) {
            s_time_view.clock = kNeverSet;  // the rollers start where T3's do
        }
    }
    s_time_view.clock_revision = s_time_revision;
    SyncTimeBar();  // the connection may have changed under another screen: the bar says what is true now
    return s_time_view;
}

void Use(TimeVariant variant)
{
    const TimeRow &row = kTimeRows[static_cast<size_t>(variant)];
    (void)Settings();
    SeedWifi(WifiVariant::kW1);  // each mock stands apart: the connection is W1's, the radio the variant's
    s_settings.wifi = row.wifi;
    s_settings.access_point = false;
    s_time_loaded = true;
    s_next_save_fails = false;
    ++s_time_revision;
    s_time = {row.zone, row.clock_set, row.clock, s_time_revision, false, {row.save_phase, row.save_generation, false}, {row.sync_phase, row.sync_generation, false}};
    SyncTimeBar();
}

bool SaveTime(int zone, const TimeClock &rollers, bool time_edited)
{
    const TimeData &now = Time();
    if (s_time.sync.phase == TimePhase::kStarted) {
        return false;
    }
    const int8_t kept = zone >= 0 && zone < kTimeZoneCount ? static_cast<int8_t>(zone) : now.zone;
    time_edited = time_edited || !now.clock_set;  // a clock never set has no time to leave running: the rollers' is kept
    if (LiveClockOn()) {
        // The zone first, keeping the wall clock. With Wi-Fi joined the network is asked and the rollers are skipped, as
        // the old's ApplySettingsPatch did; a zone NVS refuses, or a sync that cannot start, is the sync's failure.
        // With none, the clock when a roller was edited: the rollers are a wall time in the zone just kept. A refused
        // zone keeps nothing, so a retry is safe; a refused clock keeps the zone, and the retry writes the same rollers.
        if (now.connected) {
            const bool asked = s_live_clock->write_zone(kept) && s_live_clock->sync();
            s_time.sync = {asked ? TimePhase::kStarted : TimePhase::kFailed, s_time.sync.generation + 1, false};
            return true;
        }
        bool written = s_live_clock->write_zone(kept);
        written = written && (!time_edited || s_live_clock->write(rollers));
        s_time.save = {written ? TimePhase::kSucceeded : TimePhase::kFailed, s_time.save.generation + 1, false};
        return true;
    }
    if (WifiConnected()) {
        s_time.zone = kept;  // the zone is kept and the network is asked for the time: the manual time is skipped (`ApplySettingsPatch`)
        s_time.sync = {TimePhase::kStarted, s_time.sync.generation + 1, false};
        return true;
    }
    if (s_next_save_fails) {
        s_next_save_fails = false;
        s_time.save = {TimePhase::kFailed, s_time.save.generation + 1, false};
        return true;
    }
    s_time.zone = kept;
    if (time_edited) {
        s_time.clock = rollers;
        s_time.clock_set = true;
    }
    s_time.save = {TimePhase::kSucceeded, s_time.save.generation + 1, false};
    SyncTimeBar();
    return true;
}

bool FinishTimeSync(bool succeeded)
{
    (void)Time();
    if (s_time.sync.phase != TimePhase::kStarted) {
        return false;
    }
    s_time.sync = {succeeded ? TimePhase::kSucceeded : TimePhase::kFailed, s_time.sync.generation + 1, false};
    if (succeeded) {
        SetClock(kNetworkClock);
    }
    return true;
}

void SetLiveClock(const LiveClock *clock)
{
    s_live_clock = clock;
}

bool LandNetworkTime(bool succeeded, bool asked)
{
    (void)Time();
    if (!LiveClockOn()) {
        return false;
    }
    bool changed = false;
    if (asked && s_time.sync.phase == TimePhase::kStarted) {
        s_time.sync = {succeeded ? TimePhase::kSucceeded : TimePhase::kFailed, s_time.sync.generation + 1, false};
        changed = true;
    }
    if (succeeded) {
        ++s_time_revision;  // the clock Time() reads moved: the rollers follow it, unless the page is edited
        changed = true;
    }
    return changed;
}

bool NetworkTime()
{
    (void)Time();
    if (LiveClockOn() || !WifiConnected()) {
        return false;
    }
    SetClock(kNetworkClock);
    return true;
}

void SetNextSaveFails(bool fails)
{
    s_next_save_fails = fails;
}

void MarkTimeSaveTold()
{
    s_time.save.told = true;
}

void MarkTimeSyncTold()
{
    s_time.sync.told = true;
}

// --- Welcome (FOLLOUP_UI_PORT §18) ---------------------------------------------------------------------------------------------------------------

namespace {
// One row for each variant, in the enum's order: the flag, how Welcome opened, the card it starts on.
constexpr WelcomeData kWelcomeRows[] = {
    /* O1 first run, card 1     */ {false, false, 0},
    /* O2 first run, card 2     */ {false, false, 1},
    /* O3 first run, card 3     */ {false, false, 2},
    /* O4 first run, card 4     */ {false, false, 3},
    /* O5 first run, card 5     */ {false, false, 4},
    /* O6 first run, card 6     */ {false, false, 5},
    /* O7 Setup guide, card 1   */ {true, true, 0},
    /* O8 Setup guide, card 6   */ {true, true, 5},
};
static_assert(sizeof(kWelcomeRows) / sizeof(kWelcomeRows[0]) == static_cast<size_t>(WelcomeVariant::kO8) + 1, "one row for each Welcome variant");

// Seen until a first-run variant is chosen: the host reads no flag, and a boot that showed Welcome would change every screen's first frame.
WelcomeData s_welcome = {true, false, 0};
// The device's stored flag, once live_model sets it (SetLiveWelcome); s_welcome_live is what Welcome() returns then.
const LiveWelcome *s_live_welcome = nullptr;
WelcomeData s_welcome_live = {true, false, 0};

bool LiveWelcomeOn()
{
    return s_live_welcome != nullptr;
}
}  // namespace

const WelcomeData &Welcome()
{
    if (!LiveWelcomeOn()) {
        return s_welcome;
    }
    s_welcome_live = s_welcome;
    s_welcome_live.seen = s_live_welcome->seen();
    return s_welcome_live;
}

void SetLiveWelcome(const LiveWelcome *live)
{
    s_live_welcome = live;
}

void Use(WelcomeVariant variant)
{
    s_welcome = kWelcomeRows[static_cast<size_t>(variant)];
    s_status = &kB1;  // the bar Welcome's mocks draw: 10:42 AM, Wi-Fi connected, Gemini, 82 %
}

void OpenWelcome(bool from_settings)
{
    s_welcome.from_settings = from_settings;
    s_welcome.card = 0;
}

void MarkWelcomeSeen()
{
    if (s_welcome.from_settings) {
        return;
    }
    if (LiveWelcomeOn()) {
        s_live_welcome->mark_seen();
        return;
    }
    s_welcome.seen = true;
}

void UseStatus(Bar bar)
{
    s_status = kBars[static_cast<size_t>(bar)];
}

}  // namespace folloup
