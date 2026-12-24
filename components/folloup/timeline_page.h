// The steps Follow-ups, Notes and To-dos share, each a day-by-day timeline of recordings with an empty page in its place and a Delete that asks first (FOLLOUP_UI_PORT §8, §11, §12):
// the window and the empty page under the title, the model's days into the timeline, where a recording stands across every day, and the dialog. Notes and To-dos
// share more — the screen's parts, its build and its apply, the actions sheet and a write's answer as news (RecordingsPage, below). One copy, so the screens cannot
// drift; what differs — the box, the pin, the words, the actions — is passed in.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "lvgl.h"
#include "mock_model.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"

namespace folloup {

struct TimelinePage {
    widgets::Timeline timeline{};
    lv_obj_t *empty = nullptr;
};

// The timeline's window stands `lg` under the title, in the port's side margin, with the empty page in the same place; `open` is OK or a tap on a recording. `no_checkbox`:
// Notes' rows have no box. The empty page is `glyph` over `empty_words`.
TimelinePage MakeTimelinePage(lv_obj_t *root, bool no_checkbox, widgets::TimelineOpen open, widgets::Glyph glyph, const char *empty_words);
// Shows `data` in the page — its days into the timeline, landing on recording `focus` across every day (-1: the first) — or, with no recording or no card, the empty
// page, saying `empty_words` with the card in and "No SD card" without. `every_row_pinned`: Follow-ups' rows are all follow-ups; Notes' show the pin where `pinned`.
void ShowTimelinePage(const TimelinePage &page, const FollowupsData &data, int focus, bool every_row_pinned, const char *empty_words);
// Where item `item` of day `day` stands across every day, the walk's index.
int AcrossDays(const FollowupsData &data, int day, int item);
// The recording the focus is on across every day, the walk's index; -1 when the focus is on none of the timeline's rows.
int FocusedRow(const widgets::Timeline &timeline);
// How many recordings the days hold.
int TotalRows(const FollowupsData &data);
// The recording each row shows, across every day, in `out`: none with no card.
void RowIds(const FollowupsData &data, std::vector<std::string> &out);
// Where the recording `id` stands across every day of `data`, or -1.
int RowOf(const FollowupsData &data, const std::string &id);
// The row a list shown again focuses (FOLLOUP_UI_PORT §19): the recording the focused row showed (`row_ids`, as last
// applied), wherever `data` now puts it; the row in its place, or the last row, when it went; -1 on no row.
int KeptFocus(const widgets::Timeline &timeline, const std::vector<std::string> &row_ids, const FollowupsData &data);
// Whether `root` is the screen on the glass with no overlay over it: a list changed under it is drawn only then, so a
// covered screen is never redrawn and an open sheet keeps the rows it was opened on (APP_ARCHITECTURE §7).
bool OnTop(lv_obj_t *root);
// The Delete dialog, opening on Cancel: `title` and "The recording goes for good."; `done` runs under the lock with whether Delete was chosen.
void OpenDeleteDialog(const char *title, void (*done)(bool accepted, void *user), void *user = nullptr);

// --- Notes' and To-dos' screens (FOLLOUP_UI_PORT §11, §12) ---------------------------------------------------------------------------------
//
// What the two screens keep, each its own: the status bar, the title, the timeline or the empty page, the footer, and the recording whose actions are open.
struct RecordingsPage {
    lv_obj_t *root = nullptr;
    lv_obj_t *bar = nullptr;
    widgets::Timeline timeline{};
    lv_obj_t *empty = nullptr;
    lv_obj_t *footer = nullptr;
    // The recording whose actions are open: its id, copied whole, and where it stands across every day.
    std::string acting;
    int acting_at = -1;
    bool acting_pinned = false;   // its pin and its box as the sheet showed them, so a write on a recording gone since
    bool acting_checked = false;  // is refused in the words of the option that was picked
    std::vector<std::string> row_ids;  // the recording each row shows, across every day, as last applied
    bool stale = false;                // the model's list changed while the screen was covered: shown when it is on top

    bool entered = false;          // the router has entered the screen once; an entry after that is a return from the screen that covered it
    bool generation_seen = false;  // this screen has looked at the request's `generation` (the model's `told` is another thing: the outcome was shown)
    uint32_t generation = 0;
    void (*toast_gone)() = nullptr;  // the screen's own, set while it stands
};

// Builds the screen on `page`, reset first: its status bar, `title`, the timeline or its empty page (`glyph` over `empty_words`; `no_checkbox` as MakeTimelinePage's), and the
// footer, with `toast_gone` called when an outcome toast has gone. The caller applies the model's list next, then FocusFirstRow. The screen's own delete clears `page`.
void CreateRecordingsPage(RecordingsPage &page, lv_obj_t *root, const char *title, bool no_checkbox, widgets::TimelineOpen open, widgets::Glyph glyph, const char *empty_words,
                          void (*toast_gone)());
// The screen opens on its first recording, with no ring: the footer was made before the rows were placed ahead of it, so the group named a tile.
void FocusFirstRow(const RecordingsPage &page);
// The router entered the screen. False for the first entry, after the build. True for a return from the screen that covered it (Details, popped): the screen's toast callback is armed
// again, the one that screen set having been cleared with it, and its `generation` forgotten, so the wait of a transcription that still runs shows again and an outcome nobody has told
// is told; the caller applies the model's list next, `focus` -1 (FOLLOUP_UI_PORT §5, §11).
bool ReturnedTo(RecordingsPage &page);
// Shows `list` on the page: the status bar, the recording `focus` across every day (-1: where the focus is now, so a transcript that arrives changes its row in place and
// moves nothing), the mic, which says what is true — with no card recording cannot happen — and, once for each `generation` of `transcribe`, its news (TellTranscription;
// `mark_told` is the model's). Nothing before the screen is built.
void ApplyRecordingsPage(RecordingsPage &page, const FollowupsData &list, const TranscribeRequest &transcribe, const widgets::DeviceStatus &status, int focus,
                         const char *empty_words, void (*mark_told)());
// `words` as a toast of `kind` on the screen, over the footer.
void PageNews(const RecordingsPage &page, widgets::ToastKind kind, const char *words);
// OK or a tap on recording `item` of `day`: it becomes the acting one, and it is returned; nullptr, and nothing changes, for a place the list does not have.
const FollowupItem *BeginActing(RecordingsPage &page, const FollowupsData &data, int day, int item);
// The actions sheet, titled "<the day's label>, <the time>", with the four `options`; `picked` is told the index.
void OpenRecordingActions(const FollowupsData &data, int day, const FollowupItem &item, const char *const *options, void (*picked)(int index, void *user));
// Open: the recording's details, the route `details` with its id, the model told first which list it is `from`, so a transcription Details starts is that list's (FOLLOUP_UI_PORT §13).
// A build that registered no such route, a host test of one list alone, ticks and opens nothing.
void OpenActingDetails(const RecordingsPage &page, DetailsFrom from);
// The acting recording in `data`. Gone from the list, it answers as a refusal for no reason the logic knows, in the picked option's `failed` words, and returns nullptr, so
// every write is answered.
const FollowupItem *ActingItem(const RecordingsPage &page, const FollowupsData &data, const char *failed);
// A write's answer, the one convention: refused, an error says why — `failed` for no reason the logic knows, `no_card` for the card gone — and false is returned with the screen
// as it was; done, true, and the caller shows the list (as it now is) and says `done` (TellDone).
bool AnswerWrite(const RecordingsPage &page, IdeaWrite answer, const char *failed, const char *no_card);
// The same for Follow-ups, which keeps its own parts: the error toast goes on `screen`.
bool AnswerWrite(lv_obj_t *screen, IdeaWrite answer, const char *failed, const char *no_card);
void TellDone(const RecordingsPage &page, const char *done);
// After a done write, the recording to focus: the one that stands where the acted-on one did (`leaves`: it is gone from the list), or the acted-on one itself.
int FocusAfter(const RecordingsPage &page, const FollowupsData &data, bool leaves);

}  // namespace folloup
