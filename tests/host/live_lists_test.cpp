// Host test of the lists the archive's listing becomes (components/folloup/live_lists.cpp), slice 1's lists, on the
// computer with no board: entries made here, as the archive lists them, become Follow-ups', Notes' and To-dos' days and
// rows (FOLLOUP_UI_PORT §19). It checks which recordings each list holds, the newest day first and the undated last
// under "Date not set", the newest first in a day, the day headers, the 12-hour times and "--:--" for none, the lengths,
// the kinds' words, the transcript or the audio glyph, the box and the pin, a box ticked and a row removed in place
// with its day going when it was the last, and that a list read again unchanged compares the same. Then the Sticky:
// Follow-ups' open rows in its order, dated by their day, kept while the list changes, and its empty and no-card pages.
// host-sources: components/folloup/live_lists.cpp
// Build and run: bash tests/host/run.sh live_lists

#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

#include "../../components/folloup/live_lists.h"
#include "recording_archive_service.h"

namespace archive = recording_archive_service;
using folloup::FollowupBody;
using folloup::FollowupsData;
using folloup::live_lists::Kind;
using folloup::live_lists::List;
using folloup::live_lists::StickyList;
using folloup::live_rules::CivilDay;

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}

// The zone the test reads in: UTC, so an instant's hour is plain arithmetic.
bool Utc(std::time_t when, std::tm *out)
{
    return gmtime_r(&when, out) != nullptr;
}

// 2026-11-29 00:00:00 UTC, a Sunday.
constexpr int64_t kSunday = 1795910400;
constexpr int64_t kHour = 3600, kDay = 24 * kHour;
const CivilDay kToday = {2026, 11, 29};

struct Spec {
    const char *id;
    int64_t at;  // the save's instant; 0: saved with no clock
    const char *date;
    archive::RecordingTag tag;
    bool follow_up, follow_up_completed, completed;
    const char *transcript;
    uint32_t ms = 8000;
    int64_t modified = 0;
};

archive::RecordingEntry Entry(const Spec &spec)
{
    archive::RecordingEntry entry;
    entry.recording_id = spec.id;
    entry.snippet = archive::SnippetOf(spec.transcript);
    entry.modified_unix_seconds = spec.modified;
    entry.metadata.recording_id = spec.id;
    entry.metadata.created_unix_seconds = spec.at;
    entry.metadata.created_local_date = spec.date;
    entry.metadata.time_valid = spec.at != 0;
    entry.metadata.duration_ms = spec.ms;
    entry.metadata.has_transcript = spec.transcript[0] != '\0';
    entry.metadata.tag = spec.tag;
    entry.metadata.follow_up = spec.follow_up;
    entry.metadata.follow_up_completed = spec.follow_up_completed;
    entry.metadata.completed = spec.completed;
    return entry;
}

using T = archive::RecordingTag;

// A card's listing, in no order, as the archive gives it: two of today's, one of yesterday's, one of last year's, two
// saved with no clock, and recordings of each kind and flag.
std::vector<archive::RecordingEntry> Card()
{
    const Spec specs[] = {
        {"rec_y", kSunday - kDay + 14 * kHour + 5 * 60, "2026-11-28", T::kNote, true, false, false, "Call the vet"},
        // A date with its time after a space, which the old's DateKey cut: grouped with the day's other.
        {"rec_a", kSunday + 9 * kHour + 15 * 60, "2026-11-29 09:15", T::kTask, true, false, false, "  Buy milk \n",
         8400},
        {"rec_b", kSunday + 16 * kHour + 20 * 60, "2026-11-29", T::kIdea, false, true, false, "", 600},
        {"rec_old", kSunday - 368 * kDay, "2025-11-26", T::kTask, true, false, true, "Last year's"},
        // Saved with no clock: rec_100 after rec_99 as numbers, though rec_99's file was written last (a tick).
        {"rec_99_000500", 0, "", T::kNote, true, false, false, "", 3000, 200},
        {"rec_100_000001", 0, "", T::kNote, true, false, false, "Undated", 3000, 100},
        {"rec_plain", kSunday + 10 * kHour, "2026-11-29", T::kNote, false, false, false, "Not a follow-up"},
        {"rec_todo", kSunday + 11 * kHour, "2026-11-29", T::kTask, false, false, true, "A to-do done"},
    };
    std::vector<archive::RecordingEntry> entries;
    for (const Spec &spec : specs) {
        entries.push_back(Entry(spec));
    }
    return entries;
}

std::string Row(const FollowupsData &data, int day, int item)
{
    const folloup::FollowupItem &it = data.days[day].items[item];
    return std::string(it.recording_id) + " " + it.time + " " + it.duration + " " + static_cast<const char *>(folloup::KindWords(it.kind));
}

void TestFollowups()
{
    List list;
    list.Build(true, Card(), Kind::kFollowups, &kToday, Utc);
    const FollowupsData &data = list.View();
    Check(data.card, "a mounted card's list has its card");
    Check(data.day_count == 4, "four days: today, yesterday, last year, and the undated");
    if (data.day_count != 4) {
        return;
    }
    Check(std::strcmp(data.days[0].label, "Today") == 0 && data.days[0].count == 2, "Today holds two follow-ups");
    Check(Row(data, 0, 0) == "rec_b 4:20 PM 1 s Idea", "the newest first: 4:20 PM, under a second is 1 s");
    Check(Row(data, 0, 1) == "rec_a 9:15 AM 8 s To-do", "then 9:15 AM, a Task drawn To-do, 8.4 s is 8 s");
    Check(std::strcmp(data.days[1].label, "Yesterday") == 0 && Row(data, 1, 0) == "rec_y 2:05 PM 8 s Note",
          "Yesterday's note");
    Check(std::strcmp(data.days[2].label, "Wed 26 Nov 2025") == 0, "last year's day has its year");
    Check(std::strcmp(data.days[3].label, "Date not set") == 0 && data.days[3].count == 2,
          "the undated last, under Date not set");
    Check(Row(data, 3, 0) == "rec_100_000001 --:-- 3 s Note" && Row(data, 3, 1) == "rec_99_000500 --:-- 3 s Note",
          "the undated by the id's numbers, newest first, never by the file's time, with no time");

    const folloup::FollowupItem &milk = data.days[0].items[1];
    Check(!milk.audio_only && milk.body == FollowupBody::kTranscript && std::strcmp(milk.words, "Buy milk") == 0,
          "a transcript, trimmed");
    const folloup::FollowupItem &idea = data.days[0].items[0];
    Check(idea.audio_only && idea.body == FollowupBody::kNone && idea.words[0] == '\0',
          "no transcript: the audio glyph and no words");
    Check(idea.checked && !milk.checked, "an idea's box is follow_up_completed");
    Check(data.days[2].items[0].checked, "a to-do done in To-dos is ticked in Follow-ups");
}

void TestNotesAndTodos()
{
    List notes;
    notes.Build(true, Card(), Kind::kNotes, &kToday, Utc);
    int rows = 0;
    bool pinned_right = true;
    for (int d = 0; d < notes.View().day_count; ++d) {
        for (int i = 0; i < notes.View().days[d].count; ++i) {
            ++rows;
            const folloup::FollowupItem &it = notes.View().days[d].items[i];
            pinned_right = pinned_right && it.pinned == (std::strcmp(it.recording_id, "rec_plain") != 0 &&
                                                         std::strcmp(it.recording_id, "rec_b") != 0);
            Check(!it.checked, std::string("Notes has no box: ") + it.recording_id);
        }
    }
    Check(rows == 5, "Notes holds the Notes and the Idea, follow-up or not");
    Check(pinned_right, "Notes' pin is follow_up");

    List todos;
    todos.Build(true, Card(), Kind::kTodos, &kToday, Utc);
    const FollowupsData &data = todos.View();
    Check(data.day_count == 2 && data.days[0].count == 2 && data.days[1].count == 1, "To-dos holds the three Tasks");
    if (data.day_count == 2 && data.days[0].count == 2) {
        Check(std::strcmp(data.days[0].items[0].recording_id, "rec_todo") == 0 && data.days[0].items[0].checked &&
                  !data.days[0].items[0].pinned,
              "a to-do done is ticked, and with no follow-up has no pin");
        Check(!data.days[0].items[1].checked && data.days[0].items[1].pinned, "an open to-do that is a follow-up");
    }
}

void TestNoClockAndNoCard()
{
    List list;
    list.Build(true, Card(), Kind::kFollowups, nullptr, Utc);
    Check(list.View().day_count == 4 && std::strcmp(list.View().days[0].label, "Sun 29 Nov 2026") == 0,
          "with no clock, no Today: every day has its date and year");

    List none;
    Check(!none.View().card && none.View().day_count == 0, "a list never built has no card and no days");
    none.Build(false, {}, Kind::kFollowups, &kToday, Utc);
    Check(!none.View().card && none.View().day_count == 0, "no card: no card and no days");

    List empty;
    empty.Build(true, {}, Kind::kFollowups, &kToday, Utc);
    Check(empty.View().card && empty.View().day_count == 0, "an empty card: the card and no days");

    // A date that does not read as one groups with the undated.
    std::vector<archive::RecordingEntry> odd = {Entry({"rec_odd", kSunday, "29/11/2026", T::kNote, true, false, false,
                                                       ""})};
    List oddity;
    oddity.Build(true, odd, Kind::kFollowups, &kToday, Utc);
    Check(oddity.View().day_count == 1 && std::strcmp(oddity.View().days[0].label, "Date not set") == 0,
          "a date the archive wrote some other way is undated");
}

void TestInPlace()
{
    List list;
    list.Build(true, Card(), Kind::kFollowups, &kToday, Utc);
    List again;
    again.Build(true, Card(), Kind::kFollowups, &kToday, Utc);
    Check(list.SameAs(again), "the same listing compares the same: no refresh");

    Check(list.Has("rec_a") && !list.Has("rec_plain") && !list.Has("rec_missing"), "Has finds only the list's rows");
    Check(list.SetChecked("rec_a", true) && list.View().days[0].items[1].checked, "a box ticked in place");
    Check(!list.SameAs(again), "a ticked box is a change");
    Check(!list.SetChecked("rec_missing", true), "no row: nothing ticked");
    const bool pinned = list.View().days[0].items[1].pinned;
    Check(list.SetPinned("rec_a", !pinned) && list.View().days[0].items[1].pinned == !pinned, "a pin set in place");
    Check(!list.SameAs(again), "a pin changed is a change");
    Check(list.SetPinned("rec_a", pinned) && !list.SetPinned("rec_missing", true), "set back; no row: nothing pinned");

    Check(list.Remove("rec_y") && list.View().day_count == 3 &&
              std::strcmp(list.View().days[1].label, "Wed 26 Nov 2025") == 0,
          "the day's last recording removed: the day goes too");
    Check(list.Remove("rec_b") && list.View().days[0].count == 1 &&
              std::strcmp(list.View().days[0].items[0].recording_id, "rec_a") == 0,
          "a recording removed from a day of two: the other stays");
    Check(!list.Remove("rec_b"), "a row removed twice: the second finds none");

    List moved;
    moved.Build(true, Card(), Kind::kFollowups, &kToday, Utc);
    const CivilDay tomorrow = {2026, 11, 30};
    List next_day;
    next_day.Build(true, Card(), Kind::kFollowups, &tomorrow, Utc);
    Check(!moved.SameAs(next_day) && std::strcmp(next_day.View().days[0].label, "Yesterday") == 0,
          "the day turned: the labels move, and that is a change");
}

std::string StickyRow(const folloup::StickyData &data, int index)
{
    const folloup::StickyItem &it = data.items[index];
    return std::string(it.date) + " | " + it.time + " | " + it.duration + " | " +
           std::to_string(static_cast<int>(it.tag)) + " | " + (it.transcript_glyph ? "glyph" : "audio") + " | " +
           std::to_string(static_cast<int>(it.words_state)) + " | " + it.words;
}

// The Sticky: Follow-ups' open rows, `follow_up` set and not completed, in the list's order, each dated by its day.
void TestSticky()
{
    using folloup::StickyTag;
    List followups;
    followups.Build(true, Card(), Kind::kFollowups, &kToday, Utc);
    StickyList sticky;
    sticky.Build(followups.View());
    const folloup::StickyData &data = sticky.View();
    Check(!data.no_card, "a mounted card's Sticky has its card");
    Check(data.count == 4, "four open follow-ups: rec_b, completed by the old with `follow_up` cleared, and rec_old, a to-do done, are not");
    followups.SetChecked("rec_old", false);
    sticky.Build(followups.View());
    Check(data.count == 5, "the to-do open again is back");
    if (data.count != 5) {
        return;
    }
    Check(StickyRow(data, 0) == "Today | 9:15 AM | 8 s | 0 | glyph | 0 | Buy milk",
          "the newest first: today's to-do, its words trimmed (" + StickyRow(data, 0) + ")");
    Check(StickyRow(data, 1) == "Yesterday | 2:05 PM | 8 s | 2 | glyph | 0 | Call the vet",
          "then yesterday's note, dated by its day's header (" + StickyRow(data, 1) + ")");
    Check(std::strcmp(data.items[2].date, "Wed 26 Nov 2025") == 0 && data.items[2].tag == StickyTag::kTodo,
          "then last year's to-do, its date with its year");
    Check(StickyRow(data, 3) == "Date not set | --:-- | 3 s | 2 | glyph | 0 | Undated",
          "then the undated, newest first by id (" + StickyRow(data, 3) + ")");
    Check(StickyRow(data, 4) == "Date not set | --:-- | 3 s | 2 | audio | 2 | ",
          "audio only: the audio glyph and \"No transcript\"'s state (" + StickyRow(data, 4) + ")");

    Check(followups.Remove("rec_a") && std::strcmp(data.items[0].words, "Buy milk") == 0 &&
              std::strcmp(data.items[0].date, "Today") == 0,
          "the list changed under it: the Sticky keeps its own copies");

    followups.SetChecked("rec_y", true);  // Mark complete keeps `follow_up` set (FOLLOUP_UI_PORT §5)
    sticky.Build(followups.View());
    Check(sticky.View().count == 3 && std::strcmp(sticky.View().items[0].words, "Last year's") == 0,
          "built again: the removed and the completed are gone");

    List idea;
    std::vector<archive::RecordingEntry> one = {Entry({"rec_i", kSunday + kHour, "2026-11-29", T::kIdea, true, false,
                                                       false, "An idea"})};
    idea.Build(true, one, Kind::kFollowups, &kToday, Utc);
    sticky.Build(idea.View());
    Check(sticky.View().count == 1 && sticky.View().items[0].tag == StickyTag::kIdea, "an idea is the Sticky's Idea");

    List none;
    none.Build(false, {}, Kind::kFollowups, &kToday, Utc);
    sticky.Build(none.View());
    Check(sticky.View().count == 0 && sticky.View().no_card, "no card: no follow-ups, and the page says so");
    List empty;
    empty.Build(true, {}, Kind::kFollowups, &kToday, Utc);
    sticky.Build(empty.View());
    Check(sticky.View().count == 0 && !sticky.View().no_card, "a card with no follow-up: the empty page");
}

// A change of language between a list's build and what reads it: the kind is the card's, never the word the row draws
// (APP_ARCHITECTURE §13).
void TestKindAfterLanguageChange()
{
    using folloup::RecordTag;
    using folloup::StickyTag;
    const std::vector<archive::RecordingEntry> entries = {
        Entry({"rec_t", kSunday + 3 * kHour, "2026-11-29", T::kTask, true, false, false, "Buy milk"}),
        Entry({"rec_i", kSunday + 2 * kHour, "2026-11-29", T::kIdea, true, false, false, "An idea"}),
        Entry({"rec_n", kSunday + kHour, "2026-11-29", T::kNote, true, false, false, "Call the vet"}),
    };
    List list;
    list.Build(true, entries, Kind::kFollowups, &kToday, Utc);
    const FollowupsData &data = list.View();  // its words made in English
    language::Show(language::Language::kChinese);

    // The rows as read before the change still say what they are.
    StickyList sticky;
    sticky.Build(data);
    Check(sticky.View().count == 3 && sticky.View().items[0].tag == StickyTag::kTodo && sticky.View().items[1].tag == StickyTag::kIdea &&
              sticky.View().items[2].tag == StickyTag::kNote,
          "a Sticky built after a change of language keeps each row's kind");
    Check(list.TagOf("rec_i") == archive::RecordingTag::kIdea && list.TagOf("rec_t") == archive::RecordingTag::kTask,
          "TagOf answers the card's kind, whatever the language");

    // Read again, the words are Chinese and the kinds are the same.
    const FollowupsData &chinese = list.View();
    Check(chinese.days[0].items[0].kind == RecordTag::kTask && chinese.days[0].items[1].kind == RecordTag::kIdea &&
              chinese.days[0].items[2].kind == RecordTag::kNote,
          "each row's kind after the words are made again");
    const auto word = [&chinese](int item) { return std::string(static_cast<const char *>(folloup::KindWords(chinese.days[0].items[item].kind))); };
    Check(word(0) == "待办" && word(1) == "灵感" && word(2) == "笔记", "and each kind is drawn in Chinese: " + word(0) + ", " + word(1) + ", " + word(2));
    language::Show(language::Language::kEnglish);
}

// Vibe check's random source: a test sets what it returns next.
uint32_t s_random = 0;
uint32_t NextRandom()
{
    return s_random;
}

// Which recordings are ideas to check: the kind Idea with neither follow-up flag (the old's `IsIdeaCandidate`).
void TestIdeasList()
{
    const Spec specs[] = {
        {"rec_i1", kSunday + 9 * kHour, "2026-11-29", T::kIdea, false, false, false, "First idea"},
        {"rec_i2", kSunday - kDay + 8 * kHour, "2026-11-28", T::kIdea, false, false, false, ""},
        {"rec_i3", kSunday + 10 * kHour, "2026-11-29", T::kIdea, true, false, false, "A follow-up"},
        {"rec_i4", kSunday + 11 * kHour, "2026-11-29", T::kIdea, false, true, false, "Completed by the old"},
        {"rec_n1", kSunday + 12 * kHour, "2026-11-29", T::kNote, false, false, false, "A note"},
    };
    std::vector<archive::RecordingEntry> entries;
    for (const Spec &spec : specs) {
        entries.push_back(Entry(spec));
    }
    List ideas;
    ideas.Build(true, entries, Kind::kIdeas, &kToday, Utc);
    const FollowupsData &data = ideas.View();
    Check(data.day_count == 2 && Row(data, 0, 0) == "rec_i1 9:00 AM 8 s Idea" &&
              std::strcmp(data.days[1].items[0].recording_id, "rec_i2") == 0,
          "ideas: the two with no follow-up flag, a note and the followed-up left out");
    Check(!data.days[0].items[0].pinned && !data.days[0].items[0].checked, "an idea's row has no pin and no box");
    Check(ideas.TagOf("rec_i1") == archive::RecordingTag::kIdea && !ideas.TagOf("rec_n1"),
          "TagOf: the row's kind as the card has it, none for a recording not in the list");
}

// Four ideas, rec_1 to rec_4 at 1:00 to 4:00 today, rec_4 with no words.
std::vector<archive::RecordingEntry> FourIdeas()
{
    std::vector<archive::RecordingEntry> entries;
    for (int i = 0; i < 4; ++i) {
        const std::string id = "rec_" + std::to_string(i + 1) + "_000000";
        archive::RecordingEntry entry = Entry({"", kSunday + (i + 1) * kHour, "2026-11-29", T::kIdea, false, false,
                                               false, i == 3 ? "" : "Words"});
        entry.recording_id = id;
        entries.push_back(entry);
    }
    return entries;
}

// Vibe check's deck over the ideas list: the ideas left, the one on show, Refresh and ideas that leave.
void TestIdeaDeck()
{
    const std::vector<archive::RecordingEntry> entries = FourIdeas();
    List ideas;
    ideas.Build(true, entries, Kind::kIdeas, &kToday, Utc);
    folloup::live_lists::IdeaDeck deck;
    Check(deck.View().count == 0 && deck.View().shown == -1 && !deck.View().card, "a deck never begun is empty");
    s_random = 2;
    deck.Begin(ideas.View(), NextRandom);
    const folloup::IdeasData &view = deck.View();
    Check(view.card && view.count == 4 && view.shown == 2, "a session begins: four ideas, the one at random on show");
    Check(!view.wifi && !view.gemini && view.transcribe.phase == folloup::TranscribePhase::kIdle,
          "the deck's own view has no Wi-Fi or Gemini and none runs: the model lays the live ones over it");
    const folloup::IdeaItem &shown = view.items[view.shown];
    // Newest first: rec_4, rec_3, rec_2, rec_1 — the third is rec_2, recorded at 2:00.
    Check(std::strcmp(shown.recording_id, "rec_2_000000") == 0 && std::strcmp(shown.date, "Today") == 0 &&
              std::strcmp(shown.time, "2:00 AM") == 0 &&
              shown.words_state == folloup::IdeaWords::kTranscript && std::strcmp(shown.words, "Words") == 0,
          "the idea on show: its day, time and words, from its row");
    Check(view.items[0].words_state == folloup::IdeaWords::kNone, "one with no words is audio only");

    s_random = 2;  // the one on show again: Refresh takes the next one round
    Check(deck.Another(NextRandom) && view.shown == 3, "Refresh: never the same idea, the next one round");
    const std::string on_show = view.items[view.shown].recording_id;

    ideas.Remove("rec_2_000000");
    deck.Follow(ideas.View(), NextRandom);
    Check(view.count == 3 && on_show == view.items[view.shown].recording_id,
          "another idea leaves: three left, the one on show kept");
    ideas.Remove(on_show.c_str());
    s_random = 0;
    deck.Follow(ideas.View(), NextRandom);
    Check(view.count == 2 && view.shown == 0, "the one on show leaves: two left, another at random");
}

// Vibe check's deck as the card changes: the count follows the deck, a new session, an empty deck, one idea, no card.
void TestIdeaDeckGrowsAndEnds()
{
    std::vector<archive::RecordingEntry> entries = FourIdeas();
    List ideas;
    ideas.Build(true, entries, Kind::kIdeas, &kToday, Utc);
    ideas.Remove("rec_1_000000");
    ideas.Remove("rec_2_000000");
    folloup::live_lists::IdeaDeck deck;
    deck.Begin(ideas.View(), NextRandom);
    const folloup::IdeasData &view = deck.View();
    Check(view.count == 2, "a session begins on two");
    List more;
    more.Build(true, entries, Kind::kIdeas, &kToday, Utc);
    deck.Follow(more.View(), NextRandom);
    Check(view.count == 4, "the deck grows: the count grows with it, to 4");
    deck.Follow(ideas.View(), NextRandom);
    Check(view.count == 2, "two leave: two left");
    deck.Follow(more.View(), NextRandom);
    Check(view.count == 4, "back to four");
    entries.push_back(Entry({"rec_5_000000", kSunday + 6 * kHour, "2026-11-29", T::kIdea, false, false, false, "New"}));
    more.Build(true, entries, Kind::kIdeas, &kToday, Utc);
    deck.Follow(more.View(), NextRandom);
    Check(view.count == 5, "a new idea: five");
    deck.Begin(ideas.View(), NextRandom);
    Check(view.count == 2, "a new session begins on the deck as it is");

    List none;
    none.Build(true, {}, Kind::kIdeas, &kToday, Utc);
    deck.Follow(none.View(), NextRandom);
    Check(view.count == 0 && view.shown == -1 && view.card, "empty: none left and none on show");
    Check(!deck.Another(NextRandom), "Refresh with none: nothing");
    List one;
    one.Build(true, {entries[0]}, Kind::kIdeas, &kToday, Utc);
    deck.Follow(one.View(), NextRandom);
    Check(view.count == 1 && view.shown == 0 && !deck.Another(NextRandom), "one idea: on show, and Refresh changes nothing");
    List no_card;
    no_card.Build(false, {}, Kind::kIdeas, &kToday, Utc);
    deck.Follow(no_card.View(), NextRandom);
    Check(view.count == 0 && !view.card, "no card: the empty page says so");
}

// The card's whole words as a reader gives them (FOLLOUP_UI_PORT §19, Whole words): each id's answer, nullptr where
// the map holds none, and every read logged.
std::vector<std::string> s_reads;
std::vector<std::pair<std::string, const char *>> s_whole;
const char *ReadWhole(const char *recording_id)
{
    s_reads.emplace_back(recording_id);
    for (const auto &[id, words] : s_whole) {
        if (id == recording_id) {
            return words;
        }
    }
    return nullptr;
}

void TestTrim()
{
    using folloup::live_lists::Trim;
    Check(Trim("  Buy milk \n") == "Buy milk" && Trim("\t\r\n ") == "" && Trim("") == "" && Trim("a") == "a",
          "Trim: the blanks around the words go, the words' own stay");
    Check(Trim(" one\ntwo ") == "one\ntwo", "Trim: a line break inside the words stays");
}

// The Sticky's whole words: read the first time each is asked for, kept until the next Build, a failure kept too.
void TestStickyWhole()
{
    List followups;
    followups.Build(true, Card(), Kind::kFollowups, &kToday, Utc);
    StickyList sticky;
    sticky.Build(followups.View());
    s_reads.clear();
    s_whole = {{"rec_a", "Buy milk, eggs and bread"}};
    Check(sticky.Whole(0, nullptr) == nullptr && s_reads.empty(), "no reader: no whole words, and nothing read");
    const char *whole = sticky.Whole(0, ReadWhole);
    Check(whole != nullptr && std::strcmp(whole, "Buy milk, eggs and bread") == 0 && s_reads.size() == 1 &&
              s_reads[0] == "rec_a",
          "the to-do's whole words, read by its id");
    Check(std::strcmp(sticky.View().items[0].words, "Buy milk") == 0,
          "the Sticky's own words stay the list's: the whole words come beside them");
    s_whole = {{"rec_a", "Changed"}};
    whole = sticky.Whole(0, ReadWhole);
    Check(whole != nullptr && std::strcmp(whole, "Buy milk, eggs and bread") == 0 && s_reads.size() == 1,
          "asked again: the kept answer, the card not read again");
    Check(sticky.Whole(1, ReadWhole) == nullptr && sticky.Whole(1, ReadWhole) == nullptr && s_reads.size() == 2,
          "the card gives none: nullptr, and the failure kept, read once");
    Check(sticky.Whole(4, ReadWhole) == nullptr && s_reads.size() == 2, "audio only: nothing read");
    Check(sticky.Whole(-1, ReadWhole) == nullptr && sticky.Whole(5, ReadWhole) == nullptr && s_reads.size() == 2,
          "no follow-up there: nothing read");
    sticky.Build(followups.View());
    whole = sticky.Whole(0, ReadWhole);
    Check(whole != nullptr && std::strcmp(whole, "Changed") == 0 && s_reads.size() == 3,
          "built again: the card read again");
}

// Vibe check's whole words: the idea on show read once while it stays, a failure too; again when it comes back or a
// session begins.
void TestIdeaDeckWhole()
{
    const std::vector<archive::RecordingEntry> entries = FourIdeas();
    List ideas;
    ideas.Build(true, entries, Kind::kIdeas, &kToday, Utc);
    folloup::live_lists::IdeaDeck deck;
    deck.SetReader(ReadWhole);
    s_reads.clear();
    s_whole = {{"rec_2_000000", "The whole of idea two"}, {"rec_1_000000", "The whole of idea one"}};
    s_random = 2;
    deck.Begin(ideas.View(), NextRandom);
    const folloup::IdeasData &view = deck.View();
    Check(view.shown == 2 && std::strcmp(view.items[2].words, "The whole of idea two") == 0 && s_reads.size() == 1 &&
              s_reads[0] == "rec_2_000000",
          "a session begins: the idea on show carries its whole words, read once");
    Check(std::strcmp(view.items[1].words, "Words") == 0, "an idea not on show keeps the list's words");
    deck.Follow(ideas.View(), NextRandom);
    Check(std::strcmp(view.items[2].words, "The whole of idea two") == 0 && s_reads.size() == 1,
          "the card changes under it: the kept words, not read again");
    s_random = 3;
    Check(deck.Another(NextRandom) && view.shown == 3 && std::strcmp(view.items[3].words, "The whole of idea one") == 0 &&
              s_reads.size() == 2,
          "Refresh: the next idea's whole words read");
    Check(std::strcmp(view.items[2].words, "Words") == 0, "the idea no longer on show has its list's words back");
    s_random = 0;
    Check(deck.Another(NextRandom) && view.shown == 0 && s_reads.size() == 2, "audio only on show: nothing read");
    Check(std::strcmp(view.items[3].words, "Words") == 0, "and the one before it has its list's words back");
    s_random = 3;
    Check(deck.Another(NextRandom) && view.shown == 3 && std::strcmp(view.items[3].words, "The whole of idea one") == 0 &&
              s_reads.size() == 3,
          "back from an audio-only idea: the card read again");
    s_random = 1;
    s_whole = {};
    Check(deck.Another(NextRandom) && view.shown == 1 && std::strcmp(view.items[1].words, "Words") == 0 &&
              s_reads.size() == 4,
          "the card gives none: the list's words stand");
    deck.Follow(ideas.View(), NextRandom);
    Check(std::strcmp(view.items[1].words, "Words") == 0 && s_reads.size() == 4, "the failure kept: not read again");
    s_whole = {{"rec_3_000000", "Now on the card"}};
    deck.Begin(ideas.View(), NextRandom);
    Check(view.shown == 1 && std::strcmp(view.items[1].words, "Now on the card") == 0 && s_reads.size() == 5,
          "a new session: the card read again");
    List none;
    none.Build(false, {}, Kind::kIdeas, &kToday, Utc);
    deck.Follow(none.View(), NextRandom);
    Check(view.shown == -1 && s_reads.size() == 5, "the card out: no idea on show, nothing read");
    deck.Follow(ideas.View(), NextRandom);
    Check(view.shown == 1 && std::strcmp(view.items[1].words, "Now on the card") == 0 && s_reads.size() == 6,
          "the card back: the idea on show read again, not the answer kept from before");

    folloup::live_lists::IdeaDeck plain;
    s_reads.clear();
    plain.Begin(ideas.View(), NextRandom);
    Check(s_reads.empty() && std::strcmp(plain.View().items[plain.View().shown].words, "Words") == 0,
          "no reader: the list's words, nothing read");
}

}  // namespace

int main()
{
    TestFollowups();
    TestNotesAndTodos();
    TestNoClockAndNoCard();
    TestInPlace();
    TestSticky();
    TestKindAfterLanguageChange();
    TestIdeasList();
    TestIdeaDeck();
    TestIdeaDeckGrowsAndEnds();
    TestTrim();
    TestStickyWhole();
    TestIdeaDeckWhole();
    std::printf("live lists test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
