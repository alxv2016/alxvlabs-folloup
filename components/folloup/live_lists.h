// The lists the archive's listing becomes (FOLLOUP_UI_PORT §19, slice 1's lists): Follow-ups', Notes' and To-dos'
// recordings by day, newest first, as the FollowupsData the screens read. Ported from the earlier firmware's
// coordinators (`follow_up_page_coordinator.cpp`, `notes_page_coordinator.cpp`, `todos_page_coordinator.cpp`,
// `BuildGroups`). Pure but for the time zone, which the caller passes in, so the host builds lists from entries it
// makes; the live model lists the card off LVGL's task and swaps a built list in under the display's lock.

#pragma once

#include <cstdint>
#include <ctime>
#include <optional>
#include <string>
#include <vector>

#include "language/language.h"
#include "live_rules.h"
#include "model.h"
#include "recording_archive_service.h"

namespace folloup::live_lists {

// Which recordings a list holds, and what its box and pin mean.
enum class Kind : uint8_t {
    kFollowups,  // `follow_up` or `follow_up_completed`; the box is the archive's Done (FOLLOUP_UI_PORT §5)
    kNotes,      // the kinds Note and Idea; the pin is `follow_up`, no box
    kTodos,      // the kind To-do; the box is the archive's Done, as Follow-ups' is, the pin `follow_up`
    kIdeas,      // Vibe check's: the kind Idea with neither `follow_up` nor `follow_up_completed` (the old's
                 // `IsIdeaCandidate`); no box, no pin
};

// An instant as local time in the applied zone: timezone_service::LocalTimeOf on the device.
using LocalTimeFn = bool (*)(std::time_t when, std::tm *out);

// One list, owning every string its view points at. The view is good until the list next changes; the live model
// changes one only under the display's lock, where the screens read it.
//
// A list keeps what its rows are made from and writes their words, the days' headers, times, lengths and kinds, as the
// view is read: in the language shown then, and again after a change of language, so Build needs no lock and View
// needs LVGL's (APP_ARCHITECTURE §13).
class List {
public:
    List();
    List(const List &) = delete;
    List &operator=(const List &) = delete;

    const FollowupsData &View();
    // The days, and the rows in them, with no words made: for a count or a log.
    int Days() const { return static_cast<int>(days_.size()); }
    int Rows() const;
    // Whether a row has the recording `id`.
    bool Has(const char *id) const;
    // The kind of the row of the recording `id`, as the card has it; none when no row has the id. Logic decides on
    // this, never on the word the row draws (APP_ARCHITECTURE §13).
    std::optional<recording_archive_service::RecordingTag> TagOf(const char *id) const;
    // Whether the row of the recording `id` has its pin. False when no row has the id.
    bool Pinned(const char *id) const;
    // The box of the recording `id` ticked or not, in place. False when no row has the id.
    bool SetChecked(const char *id, bool checked);
    // The pin of the recording `id` set or cleared, in place. False when no row has the id.
    bool SetPinned(const char *id, bool pinned);
    // The recording `id` gone, and its day with it when it was the day's last. False when no row has the id.
    bool Remove(const char *id);
    // The row of the recording `id` says "Transcribing…" while its transcription runs, and every other row does not;
    // nullptr or "" clears them all (FOLLOUP_UI_PORT §19, slice 5). True when a row changed.
    bool SetTranscribing(const char *id);
    // The recording `id` has its transcript, in place: its words, no audio glyph, no "Transcribing…". False when no
    // row has the id.
    bool SetWords(const char *id, const std::string &words);
    // Whether two lists draw the same: a listing that changed nothing on the glass costs no refresh.
    bool SameAs(const List &other) const;

    // Fills the list from the archive's listing: `kind`'s recordings, grouped by the local date they were saved on, the
    // newest day first and the undated last; in a day, the newest first by the save's instant, or by the id's own
    // order when it has none. `today` is null while the clock is not set.
    void Build(bool card, const std::vector<recording_archive_service::RecordingEntry> &entries, Kind kind,
               const live_rules::CivilDay *today, LocalTimeFn local);

private:
    struct Item {
        std::string id, words;
        recording_archive_service::RecordingTag tag = recording_archive_service::RecordingTag::kNote;
        int minute_of_day = -1;     // the local time it was saved, or -1 unknown
        uint32_t duration_ms = 0;
        bool audio_only = false;
        bool checked = false;
        bool pinned = false;
        bool transcribing = false;  // the live model's mark, never the card's: its transcription runs
        std::string time, duration;  // the words, written by Word
    };
    struct Day {
        std::string key;  // "YYYY-MM-DD", or empty for the undated
        std::vector<Item> items;
        std::string label;  // the header's words, written by Word
    };

    // Writes every row's and header's words in the language shown, and links the view to them.
    void Word();
    // Points the view at the owned strings, after any change.
    void Link();

    bool card_ = false;
    bool dated_ = false;              // Build had a today
    live_rules::CivilDay today_{};    // that today, which the headers' forms are read against
    bool worded_ = false;             // the words are made, in `language_`
    language::Language language_ = language::Language::kEnglish;
    std::vector<Day> days_;
    std::vector<FollowupItem> view_items_;
    std::vector<FollowupDay> view_days_;
    FollowupsData view_{};
};

// A recording's whole words as the card holds them, trimmed (FOLLOUP_UI_PORT §19, Whole words): nullptr when the card
// cannot give them or they are only blanks, and the list's words stand. Good until the next call.
using ReadWords = const char *(*)(const char *recording_id);
// The old's TrimTranscript: the words without the blanks around them.
std::string Trim(const std::string &text);

// The Sticky's follow-ups (FOLLOUP_UI_PORT §19), ported from the earlier firmware's
// `BuildFollowUpStickyItems` (`app_shell.cpp`): the rows of Follow-ups' list with `follow_up` set and
// not done (archive::Done), in the list's order, each with its day's header as its date. The strings are copied, so
// the card keeps them while the list changes under it.
class StickyList {
public:
    StickyList();
    StickyList(const StickyList &) = delete;
    StickyList &operator=(const StickyList &) = delete;

    const StickyData &View() const { return view_; }
    // Fills the Sticky from `followups`, Follow-ups' list as its screen reads it.
    void Build(const FollowupsData &followups);
    // The follow-up at `index`'s whole words, read by `read` the first time it is asked for until the next Build, the
    // answer kept whether or not the card gave them: nullptr when it did not, or the follow-up has no transcript.
    const char *Whole(int index, ReadWords read);

private:
    struct Item {
        std::string id, date, time, duration, words, whole;
        StickyTag tag = StickyTag::kNote;
        bool transcript = false;
        StickyWords words_state = StickyWords::kNone;
        bool asked = false;  // `read` has been asked for its whole words since the Build
    };

    std::vector<Item> items_;
    std::vector<StickyItem> view_items_;
    StickyData view_{};
};

// Vibe check's deck (FOLLOUP_UI_PORT §19), ported from the earlier firmware's `VibeCheckPageCoordinator`: the ideas
// list's rows one after another, and the one on show. A session begins as the screen is entered (the old's
// `PrepareForShow`). The idea on show stays while it is in the deck; when it goes, another is picked at random. The
// view points into the ideas list's strings, so it is good until that list next changes; Follow takes the change. With
// a reader set, the idea on show with a transcript carries its whole words from the card, read once while it stays on
// show in a session.
class IdeaDeck {
public:
    // A random number: esp_random on the device.
    using Random = uint32_t (*)();

    IdeaDeck();
    IdeaDeck(const IdeaDeck &) = delete;
    IdeaDeck &operator=(const IdeaDeck &) = delete;

    const IdeasData &View() const { return view_; }
    // A session begins over `ideas`: the idea on show reads its words from the card again.
    void Begin(const FollowupsData &ideas, Random random);
    // `ideas` changed: the idea on show is kept while it is still there.
    void Follow(const FollowupsData &ideas, Random random);
    // Refresh: a different idea at random, as the old's `SelectRandomIdea(true)`; false with fewer than two.
    bool Another(Random random);
    // Where the idea on show's whole words come from; nullptr keeps the list's.
    void SetReader(ReadWords read) { read_ = read; }

private:
    void Link(const FollowupsData &ideas, Random random);
    void Pick(Random random, bool avoid_shown);
    int IndexOfShown() const;  // the idea on show's place in items_, or -1
    void TakeWhole();          // the idea on show's whole words, read once while it stays on show

    std::vector<IdeaItem> items_;
    std::string shown_;  // the id on show; empty with none
    ReadWords read_ = nullptr;
    std::string whole_id_, whole_;  // the idea on show the whole words are for, and what the card gave
    bool asked_ = false;            // the card was asked for whole_id_'s words
    bool whole_ok_ = false;         // the card gave them
    int whole_at_ = -1;             // the item now carrying them, or -1
    const char *list_words_ = nullptr;  // that item's own words, given back when another is shown
    IdeasData view_{};
};

}  // namespace folloup::live_lists
