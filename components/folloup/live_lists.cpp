#include "live_lists.h"

#include <algorithm>
#include <cstring>

#include "language/strings.h"
#include "time_rules.h"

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

// The archive's kind as the model's, which the screens word (APP_ARCHITECTURE §13): no logic reads a word.
RecordTag KindOf(archive::RecordingTag tag)
{
    switch (tag) {
        case archive::RecordingTag::kTask:
            return RecordTag::kTask;
        case archive::RecordingTag::kIdea:
            return RecordTag::kIdea;
        case archive::RecordingTag::kNote:
        default:
            return RecordTag::kNote;
    }
}

// The newest first, in the archive's order, which its cap archives from the end of (archive::Newer): the lists and the
// cap never disagree on which recording is the oldest.
bool Newer(const archive::RecordingEntry *a, const archive::RecordingEntry *b)
{
    return archive::Newer(a->metadata, a->recording_id.c_str(), b->metadata, b->recording_id.c_str());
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

// The local minute of the day a recording was saved, or -1 when it has no time.
int MinuteOf(const archive::RecordingMetadata &metadata, LocalTimeFn local)
{
    std::tm when = {};
    if (!metadata.time_valid || metadata.created_unix_seconds <= 0 || local == nullptr ||
        !local(static_cast<std::time_t>(metadata.created_unix_seconds), &when)) {
        return -1;
    }
    return when.tm_hour * 60 + when.tm_min;
}

// That minute in the shown language's words, "--:--" when it has none.
std::string TimeWords(int minute_of_day)
{
    if (minute_of_day < 0) {
        return static_cast<const char *>(tr::kCommonTimeUnknown);
    }
    char words[time_rules::kClockWordsSize];
    time_rules::ClockWords(words, sizeof words, live_rules::Hour12(minute_of_day / 60), minute_of_day % 60,
                           live_rules::IsPm(minute_of_day / 60));
    return words;
}

}  // namespace

std::string Trim(const std::string &text)
{
    const size_t begin = text.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) {
        return {};
    }
    return text.substr(begin, text.find_last_not_of(" \t\r\n") - begin + 1);
}

List::List()
{
    Link();
}

void List::Build(bool card, const std::vector<archive::RecordingEntry> &entries, Kind kind,
                 const live_rules::CivilDay *today, LocalTimeFn local)
{
    card_ = card;
    dated_ = today != nullptr;
    today_ = today != nullptr ? *today : live_rules::CivilDay{};
    worded_ = false;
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
        item.minute_of_day = MinuteOf(metadata, local);
        item.duration_ms = metadata.duration_ms;
        item.tag = metadata.tag;
        const std::string words = Trim(entry->snippet);
        const bool transcript = metadata.has_transcript && !words.empty();
        item.words = transcript ? words : std::string();
        item.audio_only = !transcript;
        item.checked = (kind == Kind::kFollowups || kind == Kind::kTodos) && archive::Done(metadata);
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
    Link();
}

const FollowupsData &List::View()
{
    if (!worded_ || language_ != language::Shown()) {
        Word();
    }
    return view_;
}

void List::Word()
{
    for (Day &day : days_) {
        live_rules::CivilDay civil;
        if (!live_rules::ParseCivilDay(day.key.c_str(), &civil)) {
            day.label = static_cast<const char *>(tr::kCommonDateNotSet);
        } else {
            char label[live_rules::kDayLabelSize];
            live_rules::DayLabel(civil, dated_ ? &today_ : nullptr, label, sizeof label);
            day.label = label;
        }
        for (Item &item : day.items) {
            item.time = TimeWords(item.minute_of_day);
            char length[16];
            live_rules::DurationWords(item.duration_ms, length, sizeof length);
            item.duration = length;
        }
    }
    worded_ = true;
    language_ = language::Shown();
    Link();
}

int List::Rows() const
{
    int rows = 0;
    for (const Day &day : days_) {
        rows += static_cast<int>(day.items.size());
    }
    return rows;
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
            view_items_.push_back({item.id.c_str(), item.time.c_str(), item.duration.c_str(), item.words.c_str(),
                                   item.audio_only, body, item.checked, item.pinned, KindOf(item.tag)});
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

std::optional<archive::RecordingTag> List::TagOf(const char *id) const
{
    for (const Day &day : days_) {
        for (const Item &item : day.items) {
            if (item.id == id) {
                return item.tag;
            }
        }
    }
    return std::nullopt;
}

bool List::Pinned(const char *id) const
{
    for (const Day &day : days_) {
        for (const Item &item : day.items) {
            if (item.id == id) {
                return item.pinned;
            }
        }
    }
    return false;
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
    // What the words are made from, not the words: the same day read against another today can head it differently.
    for (size_t d = 0; d < days_.size(); ++d) {
        const Day &a = days_[d], &b = other.days_[d];
        if (a.key != b.key || a.items.size() != b.items.size()) {
            return false;
        }
        live_rules::CivilDay civil;
        if (live_rules::ParseCivilDay(a.key.c_str(), &civil) &&
            live_rules::FormOfDay(civil, dated_ ? &today_ : nullptr) !=
                live_rules::FormOfDay(civil, other.dated_ ? &other.today_ : nullptr)) {
            return false;
        }
        for (size_t i = 0; i < a.items.size(); ++i) {
            const Item &x = a.items[i], &y = b.items[i];
            if (x.id != y.id || x.minute_of_day != y.minute_of_day ||
                live_rules::DurationSeconds(x.duration_ms) != live_rules::DurationSeconds(y.duration_ms) ||
                x.tag != y.tag || x.words != y.words || x.audio_only != y.audio_only || x.checked != y.checked ||
                x.pinned != y.pinned || x.transcribing != y.transcribing) {
                return false;
            }
        }
    }
    return true;
}

namespace {

// The row's kind as the Sticky's.
StickyTag StickyTagOf(RecordTag kind)
{
    return kind == RecordTag::kTask ? StickyTag::kTodo : kind == RecordTag::kIdea ? StickyTag::kIdea : StickyTag::kNote;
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
            // ones the old completed. And not done (the box), whichever list marked it.
            if (!row.pinned || row.checked) {
                continue;
            }
            items_.push_back({row.recording_id, day.label, row.time, row.duration, row.words, {},
                              StickyTagOf(row.kind), !row.audio_only, StickyWordsOf(row.body)});
        }
    }
    view_items_.clear();
    view_items_.reserve(items_.size());
    for (const Item &item : items_) {
        view_items_.push_back({item.date.c_str(), item.time.c_str(), item.duration.c_str(), item.tag, item.transcript,
                               item.words_state, item.words.c_str()});
    }
    view_ = {view_items_.data(), static_cast<int>(view_items_.size()), !followups.card};
}

const char *StickyList::Whole(int index, ReadWords read)
{
    if (index < 0 || index >= static_cast<int>(items_.size()) || read == nullptr) {
        return nullptr;
    }
    Item &item = items_[static_cast<size_t>(index)];
    if (item.words_state != StickyWords::kTranscript) {
        return nullptr;
    }
    if (!item.asked) {
        item.asked = true;
        const char *whole = read(item.id.c_str());
        item.whole = whole != nullptr ? whole : "";
    }
    return item.whole.empty() ? nullptr : item.whole.c_str();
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
    Link({}, nullptr);
}

void IdeaDeck::Begin(const FollowupsData &ideas, Random random)
{
    whole_id_.clear();  // a session reads the card again: its words may have changed since the last
    Link(ideas, random);
}

void IdeaDeck::Follow(const FollowupsData &ideas, Random random)
{
    Link(ideas, random);
}

bool IdeaDeck::Another(Random random)
{
    if (items_.size() < 2) {
        return false;
    }
    const std::string previous = shown_;
    Pick(random, true);
    view_.shown = IndexOfShown();
    TakeWhole();
    return shown_ != previous;
}

// The idea on show with a transcript gets its whole words: read the first time it is on show, the answer kept, a
// failure too, while it stays; the card is read again when another idea, or none, is shown and it comes back, or a
// session begins. The idea that last carried them gets its list's words back first, so no item points at words
// that are gone.
void IdeaDeck::TakeWhole()
{
    if (whole_at_ >= 0 && whole_at_ < static_cast<int>(items_.size())) {
        items_[static_cast<size_t>(whole_at_)].words = list_words_;
    }
    whole_at_ = -1;
    const int shown = view_.shown;
    if (read_ == nullptr || shown < 0) {
        whole_id_.clear();
        return;
    }
    if (whole_id_ != shown_) {
        whole_id_ = shown_;
        asked_ = false;
    }
    IdeaItem &item = items_[static_cast<size_t>(shown)];
    if (item.words_state != IdeaWords::kTranscript) {
        return;
    }
    if (!asked_) {
        asked_ = true;
        const char *whole = read_(shown_.c_str());
        whole_ok_ = whole != nullptr;
        whole_ = whole_ok_ ? whole : "";
    }
    if (whole_ok_) {
        list_words_ = item.words;
        item.words = whole_.c_str();
        whole_at_ = shown;
    }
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

// The old's `LoadIdeas`: the deck read again, the idea on show kept while it is there, and none on show in an empty
// deck. The deck's own view keeps Wi-Fi and Gemini off and no transcription running: the model's `Ideas()` lays the
// live link and request over it (FOLLOUP_UI_PORT §19, Transcribe).
void IdeaDeck::Link(const FollowupsData &ideas, Random random)
{
    items_.clear();
    whole_at_ = -1;  // the items are the list's again
    for (int d = 0; d < ideas.day_count; ++d) {
        const FollowupDay &day = ideas.days[d];
        for (int i = 0; i < day.count; ++i) {
            const FollowupItem &row = day.items[i];
            items_.push_back({row.recording_id, day.label, row.time, row.duration, IdeaWordsOf(row.body), row.words});
        }
    }
    const int count = static_cast<int>(items_.size());
    int shown = IndexOfShown();
    if (shown < 0) {
        Pick(random, false);  // with no idea it leaves none on show
        shown = IndexOfShown();
    }
    view_ = {.card = ideas.card,
             .items = items_.data(),
             .count = count,
             .shown = shown,
             .wifi = false,
             .gemini = false,
             .transcribe = {TranscribePhase::kIdle, nullptr, TranscribeFailure::kGeneric, 0, false},
             .other_busy = false};
    TakeWhole();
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
