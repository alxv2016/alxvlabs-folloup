// The timeline: one list of recordings grouped by day, newest first — a black header for each day, a rail down its rows, and a row for each
// recording: a box that shows whether it is done, the record line (what it holds, its time and length, a pin and its kind) and the first of
// its words on one line, struck through once the box is ticked. It is walked recording by recording across every day and turned by page, a
// day that runs onto the next page headed again with a word saying so; a counter band under the page says which recording of how many
// (DESIGN → Components → Timeline).
//
// It is a kit widget: plain structs of caller-owned strings, a Make that returns the parts, a Set that fills them again, and a callback with
// `void *user`. Its look is fixed here and not passed in: a row's inset `spacing.sm`, its corner `rounded.md`, rows `spacing.step-gap`
// apart, the rail in the light dither with none on the last day, headers that are not stops.

#pragma once

#include <cstdint>

#include "lvgl.h"
#include "widgets/scroll_indicator.h"

namespace widgets {

struct TimelineItem {
    bool audio_only;        // the audio glyph; false: the transcript glyph
    const char *time;       // "9:15 AM"; the caller formats it
    const char *duration;   // "8 s"
    const char *tag;        // "To-do", "Idea", "Note"; nullptr for none
    bool pinned;            // the pin before the tag (every follow-up)
    bool checked;           // the box ticked: a completed follow-up keeps its place
    const char *words;      // what is under the line: one line, cut with LVGL's three full stops
    bool state_words = false;  // `words` says a state ("No transcript", "Transcribing…"), not what the person said: never struck through
};

struct TimelineDay {
    const char *label;      // "Today", "Sat 28 Nov"; the caller decides what today is
    const TimelineItem *items;
    int count;
};

struct TimelineConfig {
    const char *continued_word;  // beside a day's header on the page it runs onto: "continued"
    // Notes' rows (FOLLOUP_UI_PORT §11): no box, so the record line and the words stand at the row's inset where the box stood. Every row's `checked` is then ignored.
    bool no_checkbox;
};

struct Timeline {
    lv_obj_t *frame;            // the band, the counter and the lane: 480 wide, `band` + `step-gap` + the counter tall; the caller places it
    lv_obj_t *band;             // the pages' window
    lv_obj_t *counter;          // the keylined band under the page
    ScrollIndicator indicator;
};

// OK or a tap on a recording: the caller opens its actions. `day` and `item` index the arrays SetTimeline was given.
using TimelineOpen = void (*)(int day, int item, void *user);

// The window the pages show through is 530 tall (`kTimelineBand`) and a page holds the whole rows that fit it: with the record line and one line
// of words a row is 81 px and a day's header and its gap 44, so four rows and a header or two to a page. Rows join the focus group where the
// timeline stood in it when it was made, in order across every day; focus on a row on another page turns the page, and a swipe turns one.
//
// Only a window of pages is built, so a list opens as fast with 500 recordings as with 10 (APP_ARCHITECTURE §12): the
// page shown and its neighbours, so UP and DOWN always find the next row, and the first and the last, where the group's
// walk wraps to. Turning a page builds what came into the window, in its place in the walk, and deletes what left it.
inline constexpr int32_t kTimelineBand = 530;

Timeline MakeTimeline(lv_obj_t *parent, const TimelineConfig &config);
// Fills the timeline with `days` (newest first; the arrays and their strings need only outlive the call), pages it, and lands on the page of
// recording `focus` (across every day; -1 or past the end: the first) with the focus on it — ringed if the focus that was in the timeline
// was. With -1 and the focus on a control outside the timeline, the page shown stays. The timeline keeps its own copy of the data; call it again to change it.
void SetTimeline(const Timeline &timeline, const TimelineDay *days, int day_count, int focus = -1);
// Ticks or unticks the box of recording `index` in place, strikes its words through or clears the line, and says the counter again: a completed
// follow-up keeps its row, so nothing else moves.
void SetTimelineChecked(const Timeline &timeline, int index, bool checked);
void SetTimelineOpener(const Timeline &timeline, TimelineOpen open, void *user);
// The row of recording `index` across every day, for the screen and the tests; nullptr past the end, and for a
// recording whose page is not built. The page shown, and the first and the last, always are.
lv_obj_t *TimelineRow(const Timeline &timeline, int index);
int TimelineRows(const Timeline &timeline);  // every recording, built or not
int TimelinePage(const Timeline &timeline);   // 0-based
int TimelinePages(const Timeline &timeline);
int TimelineTop(const Timeline &timeline);    // the first recording of the page shown, across every day; -1 with none

}  // namespace widgets
