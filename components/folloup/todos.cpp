#include "todos.h"

#include "language/strings.h"
#include "news.h"
#include "router/router.h"
#include "timeline_page.h"

namespace folloup::todos {

namespace {

// The screen's parts and the acting to-do: the shared RecordingsPage (timeline_page.h), with the steps it shares with Notes.
RecordingsPage s;

// To-dos' transcription news, as the list tells it next.
const TranscribeRequest &News() { return Todos().transcribe; }

// A write that changes the list's rows, answered as Notes' are (AnswerWrite): refused, an error and the screen as it was; done, the screen shows the list as it now is, on the
// to-do that stands where the acted-on one did (`leaves`: the to-do is gone from the list) and says so.
void TellWrite(TodoWrite answer, bool leaves, const char *done, const char *failed, const char *no_card)
{
    if (!AnswerWrite(s, answer, failed, no_card)) {
        return;
    }
    const TodosData &data = Todos();
    s.hold_news = true;  // the write's own news comes first; an outcome not yet told follows it
    Apply(data, Status(), FocusAfter(s, data.list, leaves));
    s.hold_news = false;
    TellDone(s, done);  // an outcome held follows this toast (OnToastGone)
}

// A toast has gone, at a press or after its 5 s: an outcome held for To-dos is told next, or the wait shows again while
// the transcription runs.
void OnToastGone()
{
    TellAfterToast(s, News, MarkTodosTold);
}

// Delete was answered: the recording goes if the model takes it.
void OnDeleted(bool accepted, void *)
{
    if (accepted && s.root != nullptr) {
        TellWrite(DeleteTodo(s.acting.c_str()), true, tr::kTodosDeleted, tr::kTodosDeleteFailed, tr::kDeleteNoCard);
    }
}

// Follow up sets the pin and Remove follow-up clears it; the to-do keeps its kind, its place and its done state (the earlier firmware's
// `SetEntryFollowUpState`).
void TogglePin()
{
    const FollowupItem *item = ActingItem(s, Todos().list, s.acting_pinned ? tr::kFollowupRemoveFailed : tr::kFollowupAddFailed);
    if (item == nullptr) {
        return;
    }
    const bool want = !item->pinned;
    TellWrite(SetTodoFollowUp(s.acting.c_str(), want), false, want ? tr::kFollowupAdded : tr::kFollowupRemoved,
              want ? tr::kFollowupAddFailed : tr::kFollowupRemoveFailed, want ? tr::kFollowupAddNoCard : tr::kCommonNoCardUnchanged);
}

// Mark complete makes the to-do done and Mark incomplete opens it again; the box and the line through its words follow in place, as Follow-ups' do, and nothing else moves. A refusal for the card gone says that nothing changed:
// the pattern's own "Couldn’t mark complete: no SD card. …" runs to 61 characters and "mark incomplete" to 63, past the 60 a toast holds (notes_todos_strings1's section 6; FOLLOUP_UI_PORT §12).
void ToggleDone()
{
    const FollowupItem *item = ActingItem(s, Todos().list, s.acting_checked ? tr::kFollowupIncompleteFailed : tr::kFollowupCompleteFailed);
    if (item == nullptr) {
        return;
    }
    const bool want = !item->checked;
    if (AnswerWrite(s, SetTodoCompleted(s.acting.c_str(), want), want ? tr::kFollowupCompleteFailed : tr::kFollowupIncompleteFailed, tr::kCommonNoCardUnchanged)) {
        widgets::SetTimelineChecked(s.timeline, s.acting_at, want);
        if (want) {  // the done's toast, with `sound.complete` in place of success (DESIGN → Motion → Sound)
            ShowNews(s.root, widgets::ToastKind::kDone, tr::kTodosCompleted, kFooterToastLowest, 0, widgets::ToastSound::kComplete);
        } else {
            TellDone(s, tr::kTodosIncompleted);
        }
    }
}

void OnPicked(int index, void *)
{
    if (s.root == nullptr) {
        return;
    }
    if (index == 0) {
        OpenActingDetails(s, DetailsFrom::kTodos);
    } else if (index == 1) {
        TogglePin();
    } else if (index == 2) {
        ToggleDone();
    } else if (index == 3) {
        OpenDeleteDialog(tr::kTodosDeleteTitle, OnDeleted);
    }
}

// OK or a tap on a to-do: its actions.
void OnOpen(int day, int item, void *)
{
    const FollowupsData &data = Todos().list;
    const FollowupItem *it = BeginActing(s, data, day, item);
    if (it == nullptr) {
        return;
    }
    const char *options[4] = {tr::kCommonOpen, it->pinned ? tr::kActionRemoveFollowup : tr::kActionFollowUp,
                              it->checked ? tr::kActionMarkIncomplete : tr::kActionMarkComplete, tr::kCommonDelete};
    OpenRecordingActions(data, day, *it, options, OnPicked);
}

// To-dos is on top again after Details was popped: its rows follow the model (a transcript Details saved shows at once), its toast callback is armed again, and the wait of a
// transcription that still runs shows again. The first entry is the build's own.
void OnEnter(void *)
{
    if (ReturnedTo(s)) {
        Reload();
    }
}

// An overlay over To-dos closed: a list that changed under it shows now, and an outcome not yet told waits for what
// the overlay was opened for — a sheet's pick acts after its close (TellAfterOverlay).
void OnCovered(bool covered, void *)
{
    if (!covered) {
        s.hold_news = true;
        ShowIfStale();
        s.hold_news = false;
        TellAfterOverlay(s, News, MarkTodosTold);
    }
}

void Create(lv_obj_t *root, lv_group_t *, void *)
{
    // A to-do has its box, as a follow-up does.
    CreateRecordingsPage(s, root, tr::kKindTodos, false, OnOpen, widgets::Glyph::kTaskEmpty, tr::kHomeNoTodos, OnToastGone);
    Apply(Todos(), Status(), s.top);
    FocusFirstRow(s.timeline);
}

}  // namespace

std::unique_ptr<router::Screen> Make()
{
    s.entered = false;
    s.top = -1;
    return router::MakeScreen(Create, OnEnter, nullptr, OnCovered);
}

void Apply(const TodosData &data, const widgets::DeviceStatus &status, int focus, bool hold_news)
{
    const bool held = s.hold_news;
    s.hold_news = held || hold_news;
    ApplyRecordingsPage(s, data.list, data.transcribe, status, focus, tr::kHomeNoTodos, MarkTodosTold);
    s.hold_news = held;
}

void Reload()
{
    if (s.root == nullptr) {
        return;
    }
    s.stale = false;
    const TodosData &data = Todos();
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

}  // namespace folloup::todos
