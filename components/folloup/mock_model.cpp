#include "mock_model.h"

#include <cstring>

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

// The working copy of the variant on show: what Followups() returns, and what a completed or deleted recording changes. Sixteen recordings over six days
// are the most the mock holds (F1 has twelve); the ported logic has no such bound, and the timeline's cost per row is FOLLOUP_UI_PORT §7's.
constexpr int kMaxItems = 16, kMaxDays = 6;
FollowupItem s_items[kMaxItems];
FollowupDay s_days[kMaxDays];
FollowupsData s_followups = {true, s_days, 0};
bool s_followups_loaded = false;

// Points each day at its recordings in the working copy, which stand one day after another.
void Relink()
{
    int at = 0;
    for (int d = 0; d < s_followups.day_count; ++d) {
        s_days[d].items = &s_items[at];
        at += s_days[d].count;
    }
}

// Loads a variant's table, a constexpr one and never the working copy, into the working copy.
void Load(const FollowupDay *days, int day_count)
{
    std::memset(s_items, 0, sizeof s_items);
    std::memset(s_days, 0, sizeof s_days);
    int n = 0, d = 0;
    for (int i = 0; i < day_count && d < kMaxDays; ++i) {
        const int first = n;
        for (int k = 0; k < days[i].count && n < kMaxItems; ++k) {
            s_items[n++] = days[i].items[k];
        }
        if (n > first) {
            s_days[d++] = {days[i].label, nullptr, n - first};
        }
    }
    s_followups.day_count = d;
    Relink();
}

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

}  // namespace

const HomeData &Home()
{
    return *s_home;
}

const DeviceStatus &Status()
{
    return *s_status;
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

const FollowupsData &Followups()
{
    if (!s_followups_loaded) {
        Use(FollowupsVariant::kF1);  // F1 until a variant is chosen, as Home's is P1
    }
    return s_followups;
}

void Use(FollowupsVariant variant)
{
    // In the enum's order: whether the card is in, and the days.
    static const struct {
        bool card;
        const FollowupDay *days;
        int day_count;
    } kVariants[] = {{true, kF1Days, 4}, {true, nullptr, 0}, {false, nullptr, 0}, {true, kF4Days, 2}};
    const auto &row = kVariants[static_cast<size_t>(variant)];
    s_followups_loaded = true;
    s_status = &kB1;
    s_followups.card = row.card;
    Load(row.days, row.day_count);
}

bool SetFollowupCompleted(const char *recording_id, bool completed)
{
    (void)Followups();
    for (int i = 0; i < kMaxItems; ++i) {
        if (s_items[i].recording_id != nullptr && std::strcmp(s_items[i].recording_id, recording_id) == 0) {
            s_items[i].checked = completed;
            return true;
        }
    }
    return false;
}

bool DeleteFollowup(const char *recording_id)
{
    (void)Followups();
    for (int d = 0; d < s_followups.day_count; ++d) {
        for (int k = 0; k < s_days[d].count; ++k) {
            if (std::strcmp(s_days[d].items[k].recording_id, recording_id) != 0) {
                continue;
            }
            FollowupItem *gone = &s_items[s_days[d].items - s_items + k];
            const int last = static_cast<int>(s_days[s_followups.day_count - 1].items - s_items) + s_days[s_followups.day_count - 1].count - 1;
            std::memmove(gone, gone + 1, sizeof(FollowupItem) * static_cast<size_t>(last - (gone - s_items)));  // the rest stand one place nearer
            std::memset(&s_items[last], 0, sizeof(FollowupItem));
            if (--s_days[d].count == 0) {  // the day's last recording takes the day with it
                std::memmove(&s_days[d], &s_days[d + 1], sizeof(FollowupDay) * static_cast<size_t>(s_followups.day_count - d - 1));
                std::memset(&s_days[--s_followups.day_count], 0, sizeof(FollowupDay));
            }
            Relink();
            return true;
        }
    }
    return false;
}

const StickyData &Sticky()
{
    return *s_sticky;
}

void Use(StickyVariant variant)
{
    static const StickyData *const kVariants[] = {&kS1, &kS2, &kS3, &kS4, &kS5, &kS6};  // in the enum's order
    s_sticky = kVariants[static_cast<size_t>(variant)];
}

const SummaryData &Summary()
{
    if (!s_summary_loaded) {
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
    if (succeeded) {
        (req.kind == SummaryKind::kNotes ? s_summary.notes : s_summary.todos).text = req.kind == SummaryKind::kNotes ? kNotesNew : kTodosNew;
    }
    return true;
}

const IdeasData &Ideas()
{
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

void UseStatus(Bar bar)
{
    s_status = kBars[static_cast<size_t>(bar)];
}

}  // namespace folloup
