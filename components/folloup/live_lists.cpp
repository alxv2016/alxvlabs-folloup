#include "live_lists.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "time_rules.h"
#include "words.h"

namespace folloup::live_lists {
namespace {

namespace archive = recording_archive_service;

bool Holds(const archive::RecordingMetadata &metadata, Kind kind)
{
    switch (kind) {
        case Kind::kFollowups:
            return metadata.follow_up || metadata.follow_up_completed;
        case Kind::kNotes:
            return metadata.tag == archive::RecordingTag::kNote || metadata.tag == archive::RecordingTag::kIdea;
        case Kind::kIdeas:
            return metadata.tag == archive::RecordingTag::kIdea && !metadata.follow_up &&
                   !metadata.follow_up_completed;
        case Kind::kTodos:
        default:
            return metadata.tag == archive::RecordingTag::kTask;
    }
}

// A Task is drawn "To-do" (FOLLOUP_UI_PORT §5); the old said "Task".
const char *TagWords(archive::RecordingTag tag)
{
    switch (tag) {
        case archive::RecordingTag::kTask:
            return words::kRecordTodo;
        case archive::RecordingTag::kIdea:
            return words::kRecordIdea;
        case archive::RecordingTag::kNote:
        default:
            return words::kRecordNote;
    }
}

// The old's TrimTranscript: the words without the blanks around them.
std::string Trim(const std::string &text)
{
    const size_t begin = text.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) {
        return {};
    }
    return text.substr(begin, text.find_last_not_of(" \t\r\n") - begin + 1);
}

bool Timed(const archive::RecordingEntry &entry)
{
    return entry.metadata.time_valid && entry.metadata.created_unix_seconds > 0;
}

// The id's own order: `rec_<seconds>_<microseconds>` since boot, read as numbers, so within one boot it is the save
// order and it never changes. An id of another form comes after, by its text.
struct IdKey {
    bool parsed = false;
    long long seconds = 0;
    unsigned micros = 0;
};

IdKey KeyOf(const std::string &id)
{
    IdKey key;
    key.parsed = std::sscanf(id.c_str(), "rec_%lld_%u", &key.seconds, &key.micros) == 2;
    return key;
}

// The newest first. A recording with its instant goes by it. One saved with no clock goes by its id, never by the
// file's modification time, which the old used (EntryUnixSeconds): Mark complete rewrites the file, and the row would
// jump (FOLLOUP_UI_PORT §19, the lists). The id breaks every tie, so each listing gives one order.
bool Newer(const archive::RecordingEntry *a, const archive::RecordingEntry *b)
{
    const bool ta = Timed(*a), tb = Timed(*b);
    if (ta != tb) {
        return ta;
    }
    if (ta && a->metadata.created_unix_seconds != b->metadata.created_unix_seconds) {
        return a->metadata.created_unix_seconds > b->metadata.created_unix_seconds;
    }
    const IdKey ka = KeyOf(a->recording_id), kb = KeyOf(b->recording_id);
    if (ka.parsed != kb.parsed) {
        return ka.parsed;
    }
    if (ka.parsed && (ka.seconds != kb.seconds || ka.micros != kb.micros)) {
        return ka.seconds != kb.seconds ? ka.seconds > kb.seconds : ka.micros > kb.micros;
    }
    return a->recording_id > b->recording_id;
}

// The day a recording is grouped under: its local date's ten characters when it had one and it reads as a date,
// whatever follows them, else none.
std::string DayKey(const archive::RecordingMetadata &metadata)
{
    live_rules::CivilDay day;
    return live_rules::ParseCivilDay(metadata.created_local_date.c_str(), &day)
               ? metadata.created_local_date.substr(0, 10)
               : std::string();
}

std::string TimeOf(const archive::RecordingMetadata &metadata, LocalTimeFn local)
{
    std::tm when = {};
    if (!metadata.time_valid || metadata.created_unix_seconds <= 0 || local == nullptr ||
        !local(static_cast<std::time_t>(metadata.created_unix_seconds), &when)) {
        return words::kTimeNotSet;
    }
    char words[12];
    time_rules::ClockWords(words, sizeof words, live_rules::Hour12(when.tm_hour), when.tm_min,
                           live_rules::IsPm(when.tm_hour));
    return words;
}

}  // namespace

List::List()
{
    Link();
}

void List::Build(bool card, const std::vector<archive::RecordingEntry> &entries, Kind kind,
                 const live_rules::CivilDay *today, LocalTimeFn local)
{
    card_ = card;
    days_.clear();
    std::vector<const archive::RecordingEntry *> held;
    for (const archive::RecordingEntry &entry : entries) {
        if (Holds(entry.metadata, kind)) {
            held.push_back(&entry);
        }
    }
    std::sort(held.begin(), held.end(), Newer);
    for (const archive::RecordingEntry *entry : held) {
        const archive::RecordingMetadata &metadata = entry->metadata;
        const std::string key = DayKey(metadata);
        auto day = std::find_if(days_.begin(), days_.end(), [&key](const Day &d) { return d.key == key; });
        if (day == days_.end()) {
            days_.push_back({key, {}, {}});
            day = days_.end() - 1;
        }
        Item item;
        item.id = entry->recording_id;
        item.time = TimeOf(metadata, local);
        char length[16];
        live_rules::DurationWords(metadata.duration_ms, length, sizeof length);
        item.duration = length;
        item.tag = TagWords(metadata.tag);
        const std::string words = Trim(entry->transcript_text);
        const bool transcript = metadata.has_transcript && !words.empty();
        item.words = transcript ? words : std::string();
        item.audio_only = !transcript;
        item.checked = kind == Kind::kFollowups ? metadata.follow_up_completed
                                                : (kind == Kind::kTodos && metadata.completed);
        item.pinned = metadata.follow_up;
        day->items.push_back(std::move(item));
    }
    // The newest day first: "YYYY-MM-DD" sorts as the date does. The undated last: a recording has no date only when
    // the clock was never set, so it is most likely older than any dated one (FOLLOUP_UI_PORT §19).
    std::stable_sort(days_.begin(), days_.end(), [](const Day &a, const Day &b) {
        if (a.key.empty() != b.key.empty()) {
            return b.key.empty();
        }
        return a.key > b.key;
    });
    for (Day &day : days_) {
        live_rules::CivilDay civil;
        if (!live_rules::ParseCivilDay(day.key.c_str(), &civil)) {
            day.label = words::kDateNotSet;
            continue;
        }
        char label[24];
        live_rules::DayLabel(civil, today, label, sizeof label);
        day.label = label;
    }
    Link();
}

void List::Link()
{
    view_items_.clear();
    view_days_.clear();
    size_t total = 0;
    for (const Day &day : days_) {
        total += day.items.size();
    }
    view_items_.reserve(total);  // reserved whole first, so the days' pointers into it never move
    view_days_.reserve(days_.size());
    for (const Day &day : days_) {
        const size_t first = view_items_.size();
        for (const Item &item : day.items) {
            const FollowupBody body = item.transcribing ? FollowupBody::kTranscribing
                                      : item.audio_only ? FollowupBody::kNone
                                                        : FollowupBody::kTranscript;
            view_items_.push_back({item.id.c_str(), item.time.c_str(), item.duration.c_str(), item.tag,
                                   item.words.c_str(), item.audio_only, body, item.checked, item.pinned});
        }
        view_days_.push_back({day.label.c_str(), view_items_.data() + first, static_cast<int>(day.items.size())});
    }
    view_ = {card_, view_days_.data(), static_cast<int>(view_days_.size())};
}

bool List::Has(const char *id) const
{
    for (const Day &day : days_) {
        for (const Item &item : day.items) {
            if (item.id == id) {
                return true;
            }
        }
    }
    return false;
}

const char *List::TagOf(const char *id) const
{
    for (const Day &day : days_) {
        for (const Item &item : day.items) {
            if (item.id == id) {
                return item.tag;
            }
        }
    }
    return nullptr;
}

bool List::SetChecked(const char *id, bool checked)
{
    for (Day &day : days_) {
        for (Item &item : day.items) {
            if (item.id == id) {
                item.checked = checked;
                Link();
                return true;
            }
        }
    }
    return false;
}

bool List::SetPinned(const char *id, bool pinned)
{
    for (Day &day : days_) {
        for (Item &item : day.items) {
            if (item.id == id) {
                item.pinned = pinned;
                Link();
                return true;
            }
        }
    }
    return false;
}

bool List::Remove(const char *id)
{
    for (auto day = days_.begin(); day != days_.end(); ++day) {
        const auto gone =
            std::find_if(day->items.begin(), day->items.end(), [id](const Item &i) { return i.id == id; });
        if (gone == day->items.end()) {
            continue;
        }
        day->items.erase(gone);
        if (day->items.empty()) {
            days_.erase(day);
        }
        Link();
        return true;
    }
    return false;
}

bool List::SetTranscribing(const char *id)
{
    const bool none = id == nullptr || *id == '\0';
    bool changed = false;
    for (Day &day : days_) {
        for (Item &item : day.items) {
            const bool mark = !none && item.id == id;
            changed = changed || item.transcribing != mark;
            item.transcribing = mark;
        }
    }
    if (changed) {
        Link();
    }
    return changed;
}

bool List::SetWords(const char *id, const std::string &words)
{
    for (Day &day : days_) {
        for (Item &item : day.items) {
            if (item.id == id) {
                item.words = words;
                item.audio_only = false;
                item.transcribing = false;
                Link();
                return true;
            }
        }
    }
    return false;
}

bool List::SameAs(const List &other) const
{
    if (card_ != other.card_ || days_.size() != other.days_.size()) {
        return false;
    }
    for (size_t d = 0; d < days_.size(); ++d) {
        const Day &a = days_[d], &b = other.days_[d];
        if (a.label != b.label || a.items.size() != b.items.size()) {
            return false;
        }
        for (size_t i = 0; i < a.items.size(); ++i) {
            const Item &x = a.items[i], &y = b.items[i];
            if (x.id != y.id || x.time != y.time || x.duration != y.duration || std::strcmp(x.tag, y.tag) != 0 ||
                x.words != y.words || x.audio_only != y.audio_only || x.checked != y.checked || x.pinned != y.pinned ||
                x.transcribing != y.transcribing) {
                return false;
            }
        }
    }
    return true;
}

namespace {

// The row's kind back as the Sticky's: the list holds it as words.h's words.
StickyTag StickyTagOf(const char *tag)
{
    if (std::strcmp(tag, words::kRecordTodo) == 0) {
        return StickyTag::kTodo;
    }
    return std::strcmp(tag, words::kRecordIdea) == 0 ? StickyTag::kIdea : StickyTag::kNote;
}

// A row with no transcript says the approved "No transcript", where the old said "Audio only follow-up item."
// (FOLLOUP_UI_PORT §19, the Sticky's follow-ups).
StickyWords StickyWordsOf(FollowupBody body)
{
    switch (body) {
        case FollowupBody::kTranscript:
            return StickyWords::kTranscript;
        case FollowupBody::kTranscribing:
            return StickyWords::kPending;
        case FollowupBody::kNone:
        default:
            return StickyWords::kNone;
    }
}

}  // namespace

StickyList::StickyList()
{
    Build({});
}

void StickyList::Build(const FollowupsData &followups)
{
    items_.clear();
    for (int d = 0; d < followups.day_count; ++d) {
        const FollowupDay &day = followups.days[d];
        for (int i = 0; i < day.count; ++i) {
            const FollowupItem &row = day.items[i];
            // The old's filter, `follow_up` (the pin): the list also holds rows with only `follow_up_completed`,
            // ones the old completed. And not `follow_up_completed` (the box), which Mark complete sets here.
            if (!row.pinned || row.checked) {
                continue;
            }
            items_.push_back({day.label, row.time, row.duration, row.words, StickyTagOf(row.tag), !row.audio_only,
                              StickyWordsOf(row.body)});
        }
    }
    view_items_.clear();
    view_items_.reserve(items_.size());
    for (const Item &item : items_) {
        view_items_.push_back({item.date.c_str(), item.time.c_str(), item.duration.c_str(), item.tag, item.transcript,
                               item.words_state, item.words.c_str()});
    }
    view_ = {view_items_.data(), static_cast<int>(view_items_.size()), !followups.card, false};
}

namespace {

IdeaWords IdeaWordsOf(FollowupBody body)
{
    switch (body) {
        case FollowupBody::kTranscript:
            return IdeaWords::kTranscript;
        case FollowupBody::kTranscribing:
            return IdeaWords::kPending;
        case FollowupBody::kNone:
        default:
            return IdeaWords::kNone;
    }
}

}  // namespace

IdeaDeck::IdeaDeck()
{
    Link({}, nullptr, true);
}

void IdeaDeck::Begin(const FollowupsData &ideas, Random random)
{
    Link(ideas, random, true);
}

void IdeaDeck::Follow(const FollowupsData &ideas, Random random)
{
    Link(ideas, random, false);
}

bool IdeaDeck::Another(Random random)
{
    if (items_.size() < 2) {
        return false;
    }
    const std::string previous = shown_;
    Pick(random, true);
    view_.shown = IndexOfShown();
    return shown_ != previous;
}

int IdeaDeck::IndexOfShown() const
{
    for (size_t i = 0; i < items_.size(); ++i) {
        if (shown_ == items_[i].recording_id) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

// The old's `LoadIdeas`: the deck read again, the session's count set at its start or grown, the idea on show kept
// while it is there, and an empty deck ending the session (`ResetSessionIfEmpty`). The deck's own view keeps Wi-Fi
// and Gemini off and no transcription running: the model's `Ideas()` lays the live link and request over it
// (FOLLOUP_UI_PORT §19, Transcribe).
void IdeaDeck::Link(const FollowupsData &ideas, Random random, bool begin)
{
    items_.clear();
    for (int d = 0; d < ideas.day_count; ++d) {
        const FollowupDay &day = ideas.days[d];
        for (int i = 0; i < day.count; ++i) {
            const FollowupItem &row = day.items[i];
            items_.push_back({row.recording_id, day.label, row.time, row.duration, IdeaWordsOf(row.body), row.words});
        }
    }
    const int count = static_cast<int>(items_.size());
    if (begin || count > initial_) {
        initial_ = count;
    }
    int shown = IndexOfShown();
    if (shown < 0) {
        Pick(random, false);
        shown = IndexOfShown();
    }
    if (count == 0) {
        shown_.clear();
        initial_ = 0;
    }
    view_ = {.card = ideas.card,
             .items = items_.data(),
             .count = count,
             .shown = shown,
             .initial = initial_,
             .repeat = false,
             .wifi = false,
             .gemini = false,
             .transcribe = {TranscribePhase::kIdle, nullptr, TranscribeFailure::kGeneric, 0, false}};
}

// The old's `SelectRandomIdea`: one at random, and the next one round when that is the one on show and another is
// wanted.
void IdeaDeck::Pick(Random random, bool avoid_shown)
{
    if (items_.empty()) {
        shown_.clear();
        return;
    }
    size_t selected = (items_.size() == 1 || random == nullptr) ? 0 : random() % items_.size();
    if (avoid_shown && items_.size() > 1 && shown_ == items_[selected].recording_id) {
        selected = (selected + 1) % items_.size();
    }
    shown_ = items_[selected].recording_id;
}

}  // namespace folloup::live_lists
