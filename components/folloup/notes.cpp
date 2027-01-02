#include "notes.h"

#include "language/strings.h"
#include "news.h"
#include "router/router.h"
#include "timeline_page.h"

namespace folloup::notes {

namespace {

// The screen's parts and the acting recording: the shared RecordingsPage (timeline_page.h), with the steps it shares with To-dos.
RecordingsPage s;

// Notes' transcription news, as the list tells it next.
const TranscribeRequest &News() { return Notes().transcribe; }

// A write's answer as news. Refused, an error says why — for no reason the logic knows, or for the card gone — and the screen is as it was; done, the screen shows the list as it
// now is, on the recording that stands where the acted-on one did (`leaves`: the recording is gone from the list) and says so.
void TellWrite(NoteWrite answer, bool leaves, const char *done, const char *failed, const char *no_card)
{
    if (!AnswerWrite(s, answer, failed, no_card)) {
        return;
    }
    const NotesData &data = Notes();
    s.hold_news = true;  // the write's own news comes first; an outcome not yet told follows it
    Apply(data, Status(), FocusAfter(s, data.list, leaves));
    s.hold_news = false;
    TellDone(s, done);  // an outcome held follows this toast (OnToastGone)
}

// A toast has gone, at a press or after its 5 s: an outcome held for Notes is told next, or the wait shows again while
// the transcription runs.
void OnToastGone()
{
    TellAfterToast(s, News, MarkNotesTold);
}

// Delete was answered: the recording goes if the model takes it.
void OnDeleted(bool accepted, void *)
{
    if (accepted && s.root != nullptr) {
        TellWrite(DeleteNote(s.acting.c_str()), true, tr::kNotesDeleted, tr::kNotesDeleteFailed, tr::kDeleteNoCard);
    }
}

// Follow up sets the pin and Remove follow-up clears it; the recording keeps its kind and its place (`[P]` 2026-11-30).
void TogglePin()
{
    const FollowupItem *item = ActingItem(s, Notes().list, s.acting_pinned ? tr::kFollowupRemoveFailed : tr::kFollowupAddFailed);
    if (item == nullptr) {
        return;
    }
    const bool want = !item->pinned;
    TellWrite(SetNoteFollowUp(s.acting.c_str(), want), false, want ? tr::kFollowupAdded : tr::kFollowupRemoved,
              want ? tr::kFollowupAddFailed : tr::kFollowupRemoveFailed, want ? tr::kFollowupAddNoCard : tr::kCommonNoCardUnchanged);
}

void OnPicked(int index, void *)
{
    if (s.root == nullptr) {
        return;
    }
    if (index == 0) {
        OpenActingDetails(s, DetailsFrom::kNotes);
    } else if (index == 1) {
        TogglePin();
    } else if (index == 2) {
        TellWrite(MakeNoteATodo(s.acting.c_str()), true, tr::kNotesMoved, tr::kNotesMoveFailed, tr::kCommonNoCardUnchanged);
    } else if (index == 3) {
        OpenDeleteDialog(tr::kNotesDeleteTitle, OnDeleted);
    }
}

// OK or a tap on a recording: its actions.
void OnOpen(int day, int item, void *)
{
    const FollowupsData &data = Notes().list;
    const FollowupItem *it = BeginActing(s, data, day, item);
    if (it == nullptr) {
        return;
    }
    const char *options[4] = {tr::kCommonOpen, it->pinned ? tr::kActionRemoveFollowup : tr::kActionFollowUp, tr::kActionMakeTodo, tr::kCommonDelete};
    OpenRecordingActions(data, day, *it, options, OnPicked);
}

// Notes is on top again after Details was popped: its rows follow the model (a transcript Details saved shows at once), its toast callback is armed again, and the wait of a
// transcription that still runs shows again. The first entry is the build's own.
void OnEnter(void *)
{
    if (ReturnedTo(s)) {
        Reload();
    }
}

// An overlay over Notes closed: a list that changed under it shows now, and an outcome not yet told waits for what
// the overlay was opened for — a sheet's pick acts after its close (TellAfterOverlay).
void OnCovered(bool covered, void *)
{
    if (!covered) {
        s.hold_news = true;
        ShowIfStale();
        s.hold_news = false;
        TellAfterOverlay(s, News, MarkNotesTold);
    }
}

void Create(lv_obj_t *root, lv_group_t *, void *)
{
    // A note has no box.
    CreateRecordingsPage(s, root, tr::kKindNotes, true, OnOpen, widgets::Glyph::kIdeaEmpty, tr::kNotesEmpty, OnToastGone);
    Apply(Notes(), Status(), s.top);
    FocusFirstRow(s.timeline);
}

}  // namespace

std::unique_ptr<router::Screen> Make()
{
    s.entered = false;
    s.top = -1;
    return router::MakeScreen(Create, OnEnter, nullptr, OnCovered);
}

void Apply(const NotesData &data, const widgets::DeviceStatus &status, int focus, bool hold_news)
{
    const bool held = s.hold_news;
    s.hold_news = held || hold_news;
    ApplyRecordingsPage(s, data.list, data.transcribe, status, focus, tr::kNotesEmpty, MarkNotesTold);
    s.hold_news = held;
}

void Reload()
{
    if (s.root == nullptr) {
        return;
    }
    s.stale = false;
    const NotesData &data = Notes();
    Apply(data, Status(), KeptFocus(s.timeline, s.row_ids, data.list));
}

bool ListChanged()
{
    if (s.root == nullptr) {
        return false;
    }
    s.stale = true;
    return ShowIfStale();
}

bool ShowIfStale()
{
    if (!s.stale || !OnTop(s.root)) {
        return false;
    }
    Reload();
    return true;
}

bool OutcomeStanding() { return OutcomeStands(s); }

lv_obj_t *Root() { return s.root; }
lv_obj_t *Footer() { return s.footer; }
const widgets::Timeline *TimelineParts() { return s.root != nullptr ? &s.timeline : nullptr; }
lv_obj_t *EmptyState() { return s.empty; }

}  // namespace folloup::notes
