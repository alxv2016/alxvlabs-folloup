#include "record.h"

#include "app_hooks.h"
#include "details.h"
#include "footer.h"
#include "lvgl_display.h"
#include "network_details.h"
#include "news.h"
#include "notes.h"
#include "record_rules.h"
#include "router/router.h"
#include "summary.h"
#include "time_page.h"
#include "timeline_page.h"
#include "todos.h"
#include "vibe.h"
#include "wifi.h"
#include "widgets/select_sheet.h"
#include "widgets/toast.h"
#include "words.h"

namespace folloup::record {

namespace {

lv_timer_t *s_cap = nullptr;  // the clip's cap, kMaxRecordingMs after the hold began
uint32_t s_began_ms = 0;      // LVGL's tick when the hold began

// Where the news stands over the screen on top: at the footer's tiles, as every toast over a screen with the global footer does (kFooterToastLowest). Over Summary, Details or Vibe check
// its foot stands on the foot of the screen's foot buttons, so the toast covers them whole and no corner shows round it (DESIGN → Exceptions → A recording's news covers a screen's foot buttons).
// Over Time and Wi-Fi it is `kFootButtonToastLowest`, the foot of Save and of Scan and Connect. Summarize and Details' Back end where the footer begins and are never hidden, so their foot plus `spacing.lg` is the lowest top; Vibe check's is its own (vibe.h).
// Over Welcome it is `kFooterToastLowest` too: Welcome has no footer of tiles, and that foot, y 720, stands above Back and Next, which the toast never covers (FOLLOUP_UI_PORT §18).
constexpr int32_t kButtonToastLowest = kGlassH - design_tokens::kSpacingFooter + design_tokens::kSpacingLg;

int32_t LowestTop()
{
    lv_obj_t *screen = lv_screen_active();
    if (screen == vibe::Root()) {
        return vibe::kToastLowest;
    }
    if (screen == time_page::Root() || screen == wifi::Root() || screen == network_details::Root()) {
        return kFootButtonToastLowest;  // Save's and Scan and Connect's foot, `xl` over the tiles
    }
    return screen == summary::Root() || screen == details::Root() ? kButtonToastLowest : kFooterToastLowest;
}

// News over the screen on top.
void Tell(widgets::ToastKind kind, const char *words)
{
    ShowNews(lv_screen_active(), kind, words, LowestTop());
}

// The saved recording stands in its deck: the list on top applies it, the focus staying on the recording it was on (a new row stands above it). `kind` is the deck that took a
// row, or kNone when only a row's words changed.
enum class Took : uint8_t { kNone, kNotes, kTodos };
void RefreshLists(Took took)
{
    lv_obj_t *active = lv_screen_active();
    if (notes::Root() == active) {
        const int at = FocusedRow(*notes::TimelineParts());
        notes::Apply(Notes(), Status(), took == Took::kNotes && at >= 0 ? at + 1 : -1);
    } else if (todos::Root() == active) {
        const int at = FocusedRow(*todos::TimelineParts());
        todos::Apply(Todos(), Status(), took == Took::kTodos && at >= 0 ? at + 1 : -1);
    }
}

// The saved recording's transcription, told once as the Toast: the screen on top tells a wait, "Transcript saved" or "Saved, no transcript" (TellTranscription).
void TellRequest()
{
    if (const TranscribeRequest *req = RecordTranscription(); req != nullptr) {
        TellTranscription(lv_screen_active(), LowestTop(), *req, MarkRecordTold);
    }
}

constexpr const char *kOptions[] = {words::kRecordNote, words::kRecordTodo, words::kRecordIdea, words::kRecordDiscard};
constexpr RecordTag kTags[] = {RecordTag::kNote, RecordTag::kTask, RecordTag::kIdea};

// A row of the sheet. Discard throws the clip away with no confirm; the others write it, and the wait stands until the write lands.
void TellDiscarded(void *) { Tell(widgets::ToastKind::kDone, words::kRecordingDiscarded); }

// The clip is thrown away and the news told at once; false when there was none to throw.
bool DiscardAndTell()
{
    const bool discarded = DiscardRecording();
    if (discarded) {
        TellDiscarded(nullptr);
    }
    return discarded;
}

void OnPicked(int index, void *)
{
    if (index == 3) {
        DiscardAndTell();
    } else if (index >= 0 && index < 3 && SaveRecording(kTags[index])) {
        Tell(widgets::ToastKind::kWait, words::kSaving);
    }
}

// The sheet closed with no row chosen — a screen change or a lock took it: the clip is thrown away at once. The news waits for LVGL's next pass, so it stands on the screen that took
// the sheet's place.
void OnClosedUnanswered(void *)
{
    if (DiscardRecording()) {
        lv_async_call(TellDiscarded, nullptr);
    }
}

// "Save recording as" on Note, with no foot and no Cancel: Discard is the way out, and only a row closes it. False when nothing opened.
bool OpenSheet()
{
    widgets::ActionsSheet sheet{};
    sheet.title = words::kSaveAs;
    sheet.options = kOptions;
    sheet.count = 4;
    sheet.picked = OnPicked;
    sheet.no_foot = true;
    sheet.cancelled = OnClosedUnanswered;
    return widgets::OpenActionsSheet(sheet);
}

void OnCap(lv_timer_t *)
{
    s_cap = nullptr;  // LVGL deletes a timer with one run, so End has none to delete
    End();
}

void StopCap()
{
    if (s_cap != nullptr) {
        lv_timer_delete(s_cap);
        s_cap = nullptr;
    }
}

void StartCap()
{
    StopCap();
    s_cap = lv_timer_create(OnCap, static_cast<uint32_t>(record_rules::kMaxRecordingMs), nullptr);
    lv_timer_set_repeat_count(s_cap, 1);
}

void RunBegan(void *) { Begin(); }
void RunEnded(void *) { End(); }

void Hook() { lvgl_display::SetOkHoldHandlers(OnHoldBegan, OnHoldEnded); }

}  // namespace

void Install()
{
    app_hooks::OnBoot(app_hooks::Phase::kReady, Hook);
}

void TellHeld(widgets::ToastKind kind, const char *words)
{
    Tell(kind, words);
}

void OnHoldBegan() { lv_async_call(RunBegan, nullptr); }
void OnHoldEnded() { lv_async_call(RunEnded, nullptr); }

void Begin()
{
    if (router::OverlayOpen()) {
        return;  // nothing starts while a dialog, a sheet, the keyboard or the Sticky is open
    }
    if (Record().phase == RecordPhase::kChoosing && !widgets::SelectSheetOpen()) {
        (void)DiscardRecording();  // a screen change closed the sheet: its clip is thrown away
    }
    switch (StartRecording()) {
    case RecordStart::kNotNow:
        if (Record().card) {  // a clip being written or a transcription running refuses the hold; no card is the mic's slash alone
            lvgl_display::PlayCue(lvgl_display::Cue::kError);
        }
        return;
    case RecordStart::kFailed:
        Tell(widgets::ToastKind::kError, words::kRecordFailed);
        return;
    case RecordStart::kStarted:
        break;
    }
    s_began_ms = lv_tick_get();
    if (!widgets::ToastWaiting()) {
        widgets::ClearToast();  // the hold is a press: an outcome standing goes; a wait stays, since it is a disabled control's reason (FOLLOUP_UI_PORT §5)
    }
    SetRecordingMic(true);
    lvgl_display::PlayCue(lvgl_display::Cue::kRecordingStart);
    StartCap();
}

void End()
{
    if (Record().phase != RecordPhase::kRecording) {
        return;  // the cap ended it already, or nothing was recording
    }
    StopCap();
    SetRecordingMic(false);
    const RecordStop stop = StopRecording(static_cast<int32_t>(lv_tick_elaps(s_began_ms)));
    if (stop == RecordStop::kChoose) {
        lvgl_display::PlayCue(lvgl_display::Cue::kRecordingStop);
        if (!OpenSheet()) {  // another sheet holds the glass: the clip has no place to be answered
            DiscardAndTell();
        } else {
            // A hold is the buttons, though no key reached LVGL: the sheet opens ringed on Note, so the next key moves
            // (FOLLOUP_UI_PORT §19, Record's hold and save).
            router::Ring(lv_group_get_focused(lvgl_display::Group()));
        }
    } else if (stop != RecordStop::kNotRecording) {  // a recording that fails closes on sound.error, which the toast sounds
        Tell(widgets::ToastKind::kError, stop == RecordStop::kTooShort ? words::kTooShort : words::kNoSpeech);
    }
}

void Apply()
{
    StopCap();
    const RecordData &data = Record();
    SetRecordingMic(data.phase == RecordPhase::kRecording);
    if (data.phase == RecordPhase::kRecording) {
        s_began_ms = lv_tick_get();
        StartCap();
    } else if (data.phase == RecordPhase::kChoosing) {
        (void)OpenSheet();
    } else if (data.phase == RecordPhase::kSaving) {
        Tell(widgets::ToastKind::kWait, words::kSaving);
    } else {
        RefreshLists(Took::kNone);
        TellRequest();
    }
}

bool LandSave(bool succeeded)
{
    const RecordTag tag = Record().tag;
    // The list's rows before the write lands: the live lists take the row only with their next listing (FOLLOUP_UI_PORT
    // §19), and the focus steps down only past a row that is there.
    const bool todo = tag == RecordTag::kTask;
    const int rows_before = TotalRows(todo ? Todos().list : Notes().list);
    const RecordSaved saved = FinishRecordSave(succeeded);
    if (saved == RecordSaved::kNone) {
        return false;
    }
    if (saved == RecordSaved::kFailed) {
        Tell(widgets::ToastKind::kError, words::kSaveFailed);
        return true;
    }
    const bool took = TotalRows(todo ? Todos().list : Notes().list) > rows_before;
    RefreshLists(!took ? Took::kNone : todo ? Took::kTodos : Took::kNotes);
    if (saved == RecordSaved::kSaved) {
        Tell(widgets::ToastKind::kDone, words::kRecordingSaved);
    } else {
        TellRequest();
    }
    return true;
}

bool LandTranscription(bool succeeded, TranscribeFailure failure)
{
    if (!FinishRecordTranscription(succeeded, failure)) {
        return false;
    }
    RefreshLists(Took::kNone);
    TellRequest();
    return true;
}

}  // namespace folloup::record
