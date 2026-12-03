// The model Home shows, mocked: what the original firmware's logic will give once it is ported, held here so the screens are built and
// shown first (FOLLOUP_UI_PORT §4). The logic replaces this file's data; the screens read only what is declared
// here, so a screen never changes when it does.

#pragma once

#include "widgets/status_bar.h"

namespace folloup {

// The banner that takes the tracker's place.
enum class Banner : uint8_t { kNone, kFirstCapture, kNoCard };

struct HomeData {
    bool date_set;         // false: the date line says it is not set
    const char *weekday;   // "Sunday"
    const char *date;      // "Nov 29, 2026"
    int todos_done, todos_total;  // the tracker; a total of 0 says there are none yet
    int followups, notes, todos;  // the rows' counts; -1 shows none
    Banner banner;         // the first capture, or no card: the tracker gives way
    int greeting;          // an index into kGreetings the data forces (a two-line one for a test), or -1: Home picks one
};

// The variants the glass is shown in: P1 populated, P2 partial (no to-dos yet), P3 the extremes (the date unset, 12 of 128 done,
// counts at 99 and 128, a two-line greeting), E empty (the first-capture banner), N no card.
enum class Variant : uint8_t { kP1, kP2, kP3, kE, kN };

const HomeData &Home();
// The device status in the bar: B1 normal, B2 low and offline, B3 charging on phone setup, B4 unset, B5 widest. Each variant has its own
// (P1 B1, P2 B2, P3 B4, E B3, N B1); UseStatus sets one by hand, for B5, which no variant has.
const widgets::DeviceStatus &Status();
void Use(Variant variant);
enum class Bar : uint8_t { kB1, kB2, kB3, kB4, kB5 };
void UseStatus(Bar bar);

// --- Follow-ups (FOLLOUP_UI_PORT §4) --------------------------------------------------------------------------------------------------

// What a recording's line under its header says: its transcript, that it is being transcribed, or that it has none.
enum class FollowupBody : uint8_t { kTranscript, kTranscribing, kNone };

struct FollowupItem {
    const char *recording_id;  // for Open, Mark complete and Delete; never drawn
    bool audio_only;           // the audio glyph until a transcript arrives (and when none will)
    const char *time;          // the caller formats it in the person's 12 or 24-hour setting: "9:15 AM"
    const char *duration;      // "1 s" to "10 s": a recording runs 10 s at most (the earlier firmware's `kMaxRecordingMs`)
    const char *tag;           // the recording's kind: "To-do", "Idea", "Note"
    FollowupBody body;
    const char *words;         // the transcript, whole; the screen cuts it (body == kTranscript)
    bool checked;              // completed (the earlier firmware's `follow_up_completed`): the box ticked, the row kept in its place, as a completed to-do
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

// The variants the glass is shown in: F1 populated (12 recordings over four days, three pages, two completed), F2 empty, F3 no card, F4 the
// extremes (the widest header line, a completed row, "Transcribing…", a day of another year).
enum class FollowupsVariant : uint8_t { kF1, kF2, kF3, kF4 };

// Follow-ups reads this, and Status(), and nothing else, so the ported logic replaces the data and no screen changes. It is a working
// copy of the variant, so the two changes the screen makes — a recording completed or not, a recording deleted — show in it.
const FollowupsData &Followups();
void Use(FollowupsVariant variant);
// Mark complete and Mark incomplete: `checked` is the box. False when no recording has the id.
bool SetFollowupCompleted(const char *recording_id, bool completed);
// Delete: the recording goes, and its day with it when it was the day's last. False when no recording has the id.
bool DeleteFollowup(const char *recording_id);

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
const StickyData &Sticky();
void Use(StickyVariant variant);

}  // namespace folloup
