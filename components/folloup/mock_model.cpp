#include "mock_model.h"

#include <cstring>

namespace folloup {
namespace {

using widgets::DeviceStatus;
using widgets::WifiState;

constexpr HomeData kP1 = {true, "Sunday", "Nov 29, 2026", 2, 5, 3, 12, 5, Banner::kNone, -1};
constexpr HomeData kP2 = {true, "Sunday", "Nov 29, 2026", 0, 0, -1, 3, -1, Banner::kNone, -1};
// The extremes: the date unset, the widest counts, and a greeting of two lines ("What's on your mind?").
constexpr HomeData kP3 = {false, "", "", 12, 128, 99, 128, 128, Banner::kNone, 0};
constexpr HomeData kE = {true, "Sunday", "Nov 29, 2026", 0, 0, -1, -1, -1, Banner::kFirstCapture, -1};
constexpr HomeData kN = {true, "Sunday", "Nov 29, 2026", 0, 0, -1, -1, -1, Banner::kNoCard, -1};

// B1 to B5 (the brief's mock data).
const DeviceStatus kB1 = {"10:42 AM", WifiState::kConnected, true, 82, false};
const DeviceStatus kB2 = {"9:05 AM", WifiState::kOff, false, 15, false};
const DeviceStatus kB3 = {"12:00 PM", WifiState::kPhoneSetup, false, 100, true};
const DeviceStatus kB4 = {nullptr, WifiState::kNotConnected, false, -1, false};
const DeviceStatus kB5 = {"12:00 PM", WifiState::kConnected, true, 100, false};

const HomeData *s_home = &kP1;
const DeviceStatus *s_status = &kB1;

// --- Follow-ups -------------------------------------------------------------------------------------------------------------------------

using B = FollowupBody;

// F1: twelve over four days. A completed recording keeps its place (the third of Today, the last of Tue 24 Nov).
constexpr FollowupItem kToday[] = {
    {"rec-01", false, "9:15 AM", "8 s", "To-do", B::kTranscript, "Send Maya the revised budget by Friday", false},
    {"rec-02", false, "8:40 AM", "4 s", "Idea", B::kTranscript, "A shared list for the team offsite", false},
    {"rec-03", false, "8:02 AM", "10 s", "To-do", B::kTranscript, "Call the bank about the card limit", true}};
constexpr FollowupItem kSat28[] = {
    {"rec-04", false, "6:30 PM", "6 s", "To-do", B::kTranscript, "Ask Sam for the design files", false},
    {"rec-05", true, "4:10 PM", "2 s", "Note", B::kNone, "", false},
    {"rec-06", false, "11:05 AM", "9 s", "Note", B::kTranscript, "Water the plants on the balcony", false},
    {"rec-07", false, "9:20 AM", "5 s", "Idea", B::kTranscript, "Book the venue before the price goes up", false}};
constexpr FollowupItem kThu26[] = {
    {"rec-08", false, "5:45 PM", "7 s", "To-do", B::kTranscript, "Renew the parking permit online", false},
    {"rec-09", true, "1:15 PM", "3 s", "Note", B::kTranscribing, "", false}};
constexpr FollowupItem kTue24[] = {
    {"rec-10", false, "7:50 PM", "1 s", "Idea", B::kTranscript, "A reading corner by the window", false},
    {"rec-11", false, "3:30 PM", "6 s", "To-do", B::kTranscript, "Send the signed lease back to Priya", false},
    {"rec-12", false, "10:00 AM", "10 s", "To-do", B::kTranscript, "Pick up the dry cleaning on Thursday", true}};
constexpr FollowupDay kF1Days[] = {{"Today", kToday, 3}, {"Sat 28 Nov", kSat28, 4}, {"Thu 26 Nov", kThu26, 2}, {"Tue 24 Nov", kTue24, 3}};

// F4: the widest header line (an 8-character time, "10 s" and "To-do"), a completed row, "Transcribing…", a day of another year.
constexpr FollowupItem kExtremeToday[] = {
    {"rec-41", false, "10:42 AM", "10 s", "To-do", B::kTranscript, "Send Maya the revised budget by Friday", false},
    {"rec-42", false, "12:00 PM", "10 s", "To-do", B::kTranscript, "Call the bank about the card limit", true},
    {"rec-43", true, "11:30 AM", "10 s", "Note", B::kTranscribing, "", false}};
constexpr FollowupItem kExtremeOld[] = {
    {"rec-44", false, "11:30 AM", "7 s", "Idea", B::kTranscript, "A reading corner by the window", false}};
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
    switch (variant) {
    case Variant::kP1: s_home = &kP1; s_status = &kB1; break;
    case Variant::kP2: s_home = &kP2; s_status = &kB2; break;
    case Variant::kP3: s_home = &kP3; s_status = &kB4; break;
    case Variant::kE:  s_home = &kE;  s_status = &kB3; break;
    case Variant::kN:  s_home = &kN;  s_status = &kB1; break;
    }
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
    s_followups_loaded = true;
    s_status = &kB1;
    switch (variant) {
    case FollowupsVariant::kF1: s_followups.card = true;  Load(kF1Days, 4); break;
    case FollowupsVariant::kF2: s_followups.card = true;  Load(nullptr, 0); break;
    case FollowupsVariant::kF3: s_followups.card = false; Load(nullptr, 0); break;
    case FollowupsVariant::kF4: s_followups.card = true;  Load(kF4Days, 2); break;
    }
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
    switch (variant) {
    case StickyVariant::kS1: s_sticky = &kS1; break;
    case StickyVariant::kS2: s_sticky = &kS2; break;
    case StickyVariant::kS3: s_sticky = &kS3; break;
    case StickyVariant::kS4: s_sticky = &kS4; break;
    case StickyVariant::kS5: s_sticky = &kS5; break;
    case StickyVariant::kS6: s_sticky = &kS6; break;
    }
}

void UseStatus(Bar bar)
{
    switch (bar) {
    case Bar::kB1: s_status = &kB1; break;
    case Bar::kB2: s_status = &kB2; break;
    case Bar::kB3: s_status = &kB3; break;
    case Bar::kB4: s_status = &kB4; break;
    case Bar::kB5: s_status = &kB5; break;
    }
}

}  // namespace folloup
