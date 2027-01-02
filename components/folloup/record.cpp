#include "record.h"

#include <atomic>

#include "app_hooks.h"
#include "design_tokens.h"
#include "details.h"
#include "esp_log.h"
#include "footer.h"
#include "hands_free.h"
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
#include "language/strings.h"

namespace folloup::record {

namespace {

lv_timer_t *s_cap = nullptr;  // the clip's cap, kMaxRecordingMs after the hold began
uint32_t s_began_ms = 0;      // LVGL's tick when the hold began

// A hands-free recording, which "Hey Sticky" began (FOLLOUP_UI_PORT §20): its pause is read every kPauseStepMs on LVGL's task, and a press that the
// press gate swallowed (StopOnPress, on the input task) ends it at the next reading.
constexpr uint32_t kPauseStepMs = 100;
std::atomic<bool> s_hands_free{false};
std::atomic<bool> s_press_stop{false};
lv_timer_t *s_pause_timer = nullptr;
record_rules::Pause s_pause;
constexpr const char *kTag = "folloup_record";

// A hands-free recording's save sheet saves the clip as a Note by itself (DESIGN → Exceptions → The hands-free save sheet saves as Note;
// FOLLOUP_UI_PORT §20). Its clock is read every kSaveStepMs on LVGL's task, and counts `motion.save-dwell` from `s_save_since`: the end of the
// sheet's frame on the glass, then each press or touch the gate saw (SheetPress, on the input task or the console's), or the end of
// the frame that press draws. A frame ends once its refresh-ready has come and lvgl_display::RefreshBusy() is false: the
// refresh-ready comes with the drive done, but under a V1.0's scan preset the scans of a small change go on after it. Frames are told
// apart by their start: a press's frame is the first to start after the press, never one the glass was already drawing as it began. A
// press that draws nothing owes no frame. The clock stands still while a key or a finger is down or an overlay stands over the sheet.
// Once it runs out the sheet closes itself, and every press is swallowed until the closed sheet's frame has ended too.
constexpr uint32_t kSaveStepMs = 100;
// A press owes the frame it draws only if one comes by this many readings with no key or finger down; past them it drew nothing, and the 5 s
// stand from the press.
constexpr int kOwedReadings = 2;
lv_timer_t *s_save_timer = nullptr;         // the readings, from the sheet's opening until the clock stops or the closing ends
uint32_t s_save_since = 0;                  // LVGL's tick the 5 s count from
bool s_owed = false;                        // a frame is owed: the sheet's opening, or a press's
uint32_t s_owed_after = 0;                  // s_starts as what owes it began: the first frame to start after that is the owed one
int s_owed_readings = 0;                    // readings since, with no key or finger down and no such frame ended
uint32_t s_frame_tick = 0;                  // LVGL's tick at the last refresh-ready heard
uint32_t s_ended = 0;                       // s_starts as the last frame heard began: the frame whose refresh-ready came last
uint32_t s_closed_after = 0;                // s_starts as the sheet closed itself: the first frame to start after that is the closed sheet's
bool s_self_saving = false;                 // the clock is closing the sheet: that close is no close with no row chosen
lv_display_t *s_save_display = nullptr;     // the display whose refreshes OnSaveFrame hears, or nullptr
std::atomic<uint32_t> s_starts{0};          // refresh starts heard; LVGL draws one frame at a time, so each refresh-ready ends the last to start
std::atomic<uint32_t> s_press_starts{0};    // s_starts as the last press began, written before s_sheet_pressed
std::atomic<bool> s_save_dwell{false};      // the clock runs: the gate notes each press for it
std::atomic<bool> s_sheet_pressed{false};   // a press began while it runs, taken by the next reading
std::atomic<bool> s_self_closing{false};    // the sheet closes itself: the gate swallows every press until the closed sheet's frame has ended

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

// News over the screen on top, its sound `sound_delay_ms` after it is drawn.
void Tell(widgets::ToastKind kind, const language::Text &words, uint32_t sound_delay_ms = 0)
{
    ShowNews(lv_screen_active(), kind, words, LowestTop(), sound_delay_ms);
}

// News told in the same pass as `sound.recording-stop` waits this long to sound, or its own sound cuts the stop sound
// before it is heard: the buzzer's player plays one (DESIGN → Motion → Sound; FEEDBACK §10).
constexpr uint32_t kStopSoundWaitMs = AfterSoundMs(design_tokens::kSoundRecordingStop);

// The saved recording stands in its deck: the list on top applies it, the focus staying on the recording it was on (a new row stands above it). `kind` is the deck that took a
// row, or kNone when only a row's words changed. Vibe check is drawn too, before the news is told: a save's request
// holds its Transcribe back, and the ring that moves off Transcribe then is taken by the toast that follows, never left
// showing over it (FOLLOUP_UI_PORT §10). `hold_news`: the caller tells its own toast next, and the list's outcome not
// yet told follows it (FOLLOUP_UI_PORT §11).
enum class Took : uint8_t { kNone, kNotes, kTodos };
void RefreshLists(Took took, bool hold_news = false)
{
    (void)vibe::DeckChanged();
    lv_obj_t *active = lv_screen_active();
    if (notes::Root() == active) {
        const int at = FocusedRow(*notes::TimelineParts());
        notes::Apply(Notes(), Status(), took == Took::kNotes && at >= 0 ? at + 1 : -1, hold_news);
    } else if (todos::Root() == active) {
        const int at = FocusedRow(*todos::TimelineParts());
        todos::Apply(Todos(), Status(), took == Took::kTodos && at >= 0 ? at + 1 : -1, hold_news);
    }
}

// The saved recording's transcription, told once as the Toast: the screen on top tells a wait, "Transcript saved" or "Saved, no transcript" (TellTranscription).
void TellRequest()
{
    // A list on top that shows a transcription's outcome keeps it: the save's news waits. A save to that list is its next
    // news, told when the outcome goes (TellAfterToast); a save to the other list is told there when it is next shown
    // (FOLLOUP_UI_PORT §11).
    if (notes::OutcomeStanding() || todos::OutcomeStanding()) {
        return;
    }
    if (const TranscribeRequest *req = RecordTranscription(); req != nullptr) {
        TellTranscription(lv_screen_active(), LowestTop(), *req, MarkRecordTold);
    }
}

constexpr RecordTag kTags[] = {RecordTag::kNote, RecordTag::kTask, RecordTag::kIdea};  // the sheet's rows, Discard after them
constexpr int kNoteRow = 0;  // the sheet's Note, which the hands-free clock saves

// A row of the sheet. Discard throws the clip away with no confirm; the others write it, and the wait stands until the write lands.
void TellDiscarded(void *) { Tell(widgets::ToastKind::kInfo, tr::kRecordDiscarded); }

// The clip is thrown away and the news told at once, its sound `sound_delay_ms` later; false when there was none to
// throw.
bool DiscardAndTell(uint32_t sound_delay_ms = 0)
{
    const bool discarded = DiscardRecording();
    if (discarded) {
        Tell(widgets::ToastKind::kInfo, tr::kRecordDiscarded, sound_delay_ms);
    }
    return discarded;
}

// LVGL's refresh start, and its refresh-ready: a frame's render and the panel's call are done, though under a V1.0's scan preset its scans may still drive the
// glass. Both run on LVGL's task inside one refresh, while a press on the input task can come between them. They are only counted here; the
// readings decide when the frame has ended (OwedFrameEnded, and the closing in OnSaveStep).
void OnSaveFrame(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_REFR_START) {
        s_starts.fetch_add(1);
        return;
    }
    s_frame_tick = lv_tick_get();
    s_ended = s_starts.load();
}

// Whether a frame that began after `starts_before` has had its refresh-ready.
bool FrameEndedAfter(uint32_t starts_before)
{
    return static_cast<int32_t>(s_ended - starts_before) > 0;
}

void HearFrames()
{
    if (s_save_display == nullptr) {
        s_save_display = lv_display_get_default();
        if (s_save_display != nullptr) {
            s_ended = s_starts.load();  // heard from outside a refresh: every frame that started has ended
            lv_display_add_event_cb(s_save_display, OnSaveFrame, LV_EVENT_REFR_START, nullptr);
            lv_display_add_event_cb(s_save_display, OnSaveFrame, LV_EVENT_REFR_READY, nullptr);
        }
    }
}

// The readings and the frames stop being heard. Safe inside the readings' own timer, which LVGL lets delete itself.
void StopHearing()
{
    if (s_save_timer != nullptr) {
        lv_timer_delete(s_save_timer);
        s_save_timer = nullptr;
    }
    if (s_save_display != nullptr) {
        lv_display_remove_event_cb_with_user_data(s_save_display, OnSaveFrame, nullptr);  // both of its callbacks
        s_save_display = nullptr;
    }
}

// The clock stops: the sheet was answered, closed, or is closing itself — then the readings and the frames go on until the closed sheet's
// frame has ended (OnSaveStep).
void StopSaveDwell()
{
    s_save_dwell = false;
    s_sheet_pressed = false;
    s_owed = false;
    if (!s_self_closing) {
        StopHearing();
    }
}

// The first frame to start after `starts_before` is owed: the 5 s count from its end, once it has ended.
void Owe(uint32_t starts_before)
{
    s_owed = true;
    s_owed_after = starts_before;
    s_owed_readings = 0;
}

// At a reading with no key or finger down: whether the owed frame, if one is owed, has ended. Not yet heard, it is waited for kOwedReadings,
// then dropped: the press drew nothing. Heard with its scans still driving the glass, the 5 s start again at each reading until they are done,
// and so count from the last reading that found them driving. Heard with none, the 5 s count from its refresh-ready, unless a later press or
// release began them.
bool OwedFrameEnded(uint32_t now)
{
    if (!s_owed) {
        return true;
    }
    if (!FrameEndedAfter(s_owed_after)) {
        if (++s_owed_readings < kOwedReadings) {
            return false;
        }
        s_owed = false;
        return true;
    }
    if (lvgl_display::RefreshBusy()) {
        s_save_since = now;
        return false;
    }
    if (lv_tick_elaps(s_frame_tick) < lv_tick_elaps(s_save_since)) {
        s_save_since = s_frame_tick;
    }
    s_owed = false;
    return true;
}

void OnPicked(int index, void *)
{
    StopSaveDwell();
    if (index == 3) {
        DiscardAndTell();
    } else if (index >= 0 && index < 3 && SaveRecording(kTags[index])) {
        Tell(widgets::ToastKind::kWait, tr::kRecordSaving);
    }
}

// The sheet closed with no row chosen — a screen change or a lock took it: the clip is thrown away at once. The news waits for LVGL's next pass, so it stands on the screen that took
// the sheet's place. The hands-free clock's own close is no such close: it saves (SaveByItself).
void OnClosedUnanswered(void *)
{
    if (s_self_saving) {
        return;
    }
    StopSaveDwell();
    if (DiscardRecording()) {
        lv_async_call(TellDiscarded, nullptr);
    }
}

// The 5 s ran out with no press: the sheet closes as a press on Note closes it, and the clip is saved as a Note whatever row has the ring, with no
// tick and nothing new on the glass. The gate swallows every press from here until the closed sheet's frame has ended (OnSaveStep).
void SaveByItself()
{
    s_closed_after = s_starts;
    StopSaveDwell();  // the readings and the frames go on: s_self_closing is set
    ESP_LOGI(kTag, "the hands-free save sheet saves as Note by itself");
    s_self_saving = true;
    widgets::CloseSelectSheet();
    s_self_saving = false;
    OnPicked(kNoteRow, nullptr);
}

// One reading of the clock, every kSaveStepMs.
void OnSaveStep(lv_timer_t *)
{
    if (s_self_closing) {
        // The closed sheet's frame has ended — heard, and its scans done: a press is a press again.
        if (FrameEndedAfter(s_closed_after) && !lvgl_display::RefreshBusy()) {
            s_self_closing = false;
            StopHearing();
        }
        return;
    }
    if (Record().phase != RecordPhase::kChoosing || !widgets::SelectSheetOpen()) {
        StopSaveDwell();  // a row or a close answered it, and its own path stopped nothing
        return;
    }
    const uint32_t now = lv_tick_get();
    if (s_sheet_pressed.exchange(false)) {
        s_save_since = now;  // a press or a touch: the full 5 s again, from the end of the frame it draws if it draws one
        Owe(s_press_starts);
        return;
    }
    // Never under a key or a finger, nor under a dialog over the sheet: the 5 s start again at the release, the lift or the dialog's close.
    if (lvgl_display::InputDown() || router::OverlayCount() > 1) {
        s_save_since = now;
        return;
    }
    if (!OwedFrameEnded(now) || lv_tick_elaps(s_save_since) < design_tokens::kMotionSaveDwellDelayMs) {
        return;
    }
    // The gate notes a press before it reads the closing, and the clock sets the closing before it reads the press: a press that began before
    // this point keeps the sheet and starts the 5 s again, and one after it is swallowed.
    s_self_closing = s_save_display != nullptr;  // with no glass to wait for, nothing is swallowed
    if (s_sheet_pressed.exchange(false)) {
        s_self_closing = false;
        s_save_since = now;
        Owe(s_press_starts);
        return;
    }
    SaveByItself();
}

// The clock starts as the hands-free recording's sheet opens: 5 s from the end of the sheet's frame on the glass. No memory for the timer
// leaves the sheet waiting, as a held clip's does.
void StartSaveDwell()
{
    s_self_closing = false;  // a closing still waiting for its frame gives way to the new sheet
    StopSaveDwell();
    s_save_since = lv_tick_get();
    s_save_timer = lv_timer_create(OnSaveStep, kSaveStepMs, nullptr);
    if (s_save_timer == nullptr) {
        ESP_LOGW(kTag, "the hands-free save sheet has no clock: no memory for its timer, so it waits for a row");
        return;
    }
    HearFrames();
    Owe(s_starts);  // the sheet's own frame
    s_save_dwell = true;
}

// "Save recording as" on Note, with no foot and no Cancel: Discard is the way out, and only a row closes it — or, for a hands-free clip, the clock
// (StartSaveDwell). False when nothing opened.
bool OpenSheet()
{
    const char *const options[] = {tr::kKindNote, tr::kKindTodo, tr::kKindIdea, tr::kRecordDiscard};
    widgets::ActionsSheet sheet{};
    sheet.title = tr::kRecordSaveAs;
    sheet.options = options;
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

void StopPause()
{
    if (s_pause_timer != nullptr) {
        lv_timer_delete(s_pause_timer);
        s_pause_timer = nullptr;
    }
    s_hands_free = false;
    s_press_stop = false;
}

void OnPauseStep(lv_timer_t *)
{
    const bool pressed = s_press_stop.exchange(false);
    const record_rules::PauseVerdict verdict = s_pause.Step(MicSwing(), static_cast<int32_t>(kPauseStepMs));
    if (pressed || verdict != record_rules::PauseVerdict::kGoOn) {
        // The bench's walk reads this line, and tunes the pause's values from its swings (tests/bench/wake_walk.py, WAKE_WORD §11).
        ESP_LOGI(kTag, "hands-free ends: %s, swing floor %u loudest %u",
                 pressed ? "press" : verdict == record_rules::PauseVerdict::kPaused ? "pause" : "no speech",
                 static_cast<unsigned>(s_pause.Floor()), static_cast<unsigned>(s_pause.Loudest()));
        End();
    }
}

void StartPause()
{
    StopPause();
    s_pause = record_rules::Pause{};
    s_hands_free = true;
    s_pause_timer = lv_timer_create(OnPauseStep, kPauseStepMs, nullptr);
}

void RunBegan(void *) { Begin(); }
void RunEnded(void *) { End(); }

// The shared start of a hold's recording and a hands-free one; true when it started.
bool StartClip()
{
    if (router::OverlayOpen()) {
        return false;  // nothing starts while a dialog, a sheet, the keyboard or the Sticky is open
    }
    if (NothingResponds()) {
        // Nothing responds while a format, an Archive or a Scan files runs, and nothing sounds: an OK down before its
        // start and held past it, or a phrase heard as it began, would cover Settings with the recording and its sheet
        // (FOLLOUP_UI_PORT §19, Settings' storage and Format SD).
        return false;
    }
    if (Record().phase == RecordPhase::kChoosing && !widgets::SelectSheetOpen()) {
        (void)DiscardRecording();  // a screen change closed the sheet: its clip is thrown away
    }
    hands_free::ReleaseMic();  // the wake word's listener holds the one microphone claim while Home is at rest
    switch (StartRecording()) {
    case RecordStart::kNotNow:
        if (Record().card) {  // a clip being written or a transcription running refuses the hold; no card is the mic's slash alone
            lvgl_display::PlayCue(lvgl_display::Cue::kError);
        }
        return false;
    case RecordStart::kMicOff:
        Tell(widgets::ToastKind::kError, tr::kRecordMicOff);  // the toast sounds sound.error (FOLLOUP_UI_PORT §20)
        return false;
    case RecordStart::kFailed:
        Tell(widgets::ToastKind::kError, tr::kRecordFailed);
        return false;
    case RecordStart::kStarted:
        break;
    }
    s_began_ms = lv_tick_get();
    if (!widgets::ToastWaiting()) {
        widgets::ClearToast();  // the hold is a press: an outcome standing goes; a wait stays, since it is a disabled control's reason (FOLLOUP_UI_PORT §5)
    }
    SetRecordingMic(true);
    // The start sound plays once the recorder has started, never before it. The capture drops its first
    // kMicLevelSettleMs, 200 ms counted from Arm (recording_service/capture.cpp), and the sound is 235 ms asked after
    // it, so its last 35 ms or so, more by as long as this cue lags Arm, can be in the clip (DESIGN → Motion →
    // Sound; FEEDBACK §10). End plays the stop sound for a clip that goes to the save sheet, or a hands-free one too
    // short to keep; a recording that fails closes on its toast's sound.error.
    lvgl_display::PlayCue(lvgl_display::Cue::kRecordingStart);
    StartCap();
    return true;
}

void Hook() { lvgl_display::SetOkHoldHandlers(OnHoldBegan, OnHoldEnded); }

}  // namespace

void Install()
{
    app_hooks::OnBoot(app_hooks::Phase::kReady, Hook);
}

void TellHeld(widgets::ToastKind kind, const char *words)
{
    ShowNews(lv_screen_active(), kind, words, LowestTop());
}

void TellHeld(widgets::ToastKind kind, const language::Text &words)
{
    Tell(kind, words);
}

void OnHoldBegan() { lv_async_call(RunBegan, nullptr); }
void OnHoldEnded() { lv_async_call(RunEnded, nullptr); }

void Begin()
{
    if (s_hands_free) {
        return;  // a hold begun during a hands-free recording: its press already ended it (StopOnPress)
    }
    (void)StartClip();
}

void BeginHandsFree()
{
    if (StartClip()) {
        ESP_LOGI(kTag, "hands-free starts: the wake word was heard");
        StartPause();
    }
}

bool StopOnPress()
{
    if (!s_hands_free) {
        return false;
    }
    s_press_stop = true;
    return true;
}

bool HandsFree()
{
    return s_hands_free;
}

bool SheetPress()
{
    if (s_save_dwell) {
        s_press_starts = s_starts.load();  // the frames begun before the press: the first to begin after is the press's own (Owe)
        s_sheet_pressed = true;            // noted before the closing is read (OnSaveStep)
    }
    return s_self_closing;
}

void End()
{
    const bool hands_free = s_hands_free;
    StopPause();
    if (Record().phase != RecordPhase::kRecording) {
        return;  // the cap ended it already, or nothing was recording
    }
    StopCap();
    SetRecordingMic(false);
    const RecordStop stop = StopRecording(static_cast<int32_t>(lv_tick_elaps(s_began_ms)));
    if (hands_free && stop == RecordStop::kTooShort) {
        // Nobody held anything, so "Hold AI longer" would be wrong: a press that ended it at once throws it away (FOLLOUP_UI_PORT §20).
        lvgl_display::PlayCue(lvgl_display::Cue::kRecordingStop);
        Tell(widgets::ToastKind::kInfo, tr::kRecordDiscarded, kStopSoundWaitMs);
        return;
    }
    if (stop == RecordStop::kChoose) {
        lvgl_display::PlayCue(lvgl_display::Cue::kRecordingStop);
        if (!OpenSheet()) {  // another sheet holds the glass: the clip has no place to be answered
            DiscardAndTell(kStopSoundWaitMs);
        } else {
            // A hold is the buttons, though no key reached LVGL: the sheet opens ringed on Note, so the next key moves
            // (FOLLOUP_UI_PORT §19, Record's hold and save).
            router::Ring(lv_group_get_focused(lvgl_display::Group()));
            if (hands_free) {
                StartSaveDwell();  // a hands-free clip is a Note unless the person says otherwise; a held one's sheet waits (FOLLOUP_UI_PORT §20)
            }
        }
    } else if (stop != RecordStop::kNotRecording) {  // a recording that fails closes on sound.error, which the toast sounds
        Tell(widgets::ToastKind::kError, stop == RecordStop::kTooShort ? tr::kRecordTooShort : tr::kRecordNoSpeech);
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
        Tell(widgets::ToastKind::kWait, tr::kRecordSaving);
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
        Tell(widgets::ToastKind::kError, tr::kRecordSaveFailed);
        return true;
    }
    const bool took = TotalRows(todo ? Todos().list : Notes().list) > rows_before;
    // A save with no transcription tells "Recording saved"; an outcome the list holds follows it, never told under it.
    RefreshLists(!took ? Took::kNone : todo ? Took::kTodos : Took::kNotes, saved == RecordSaved::kSaved);
    if (saved == RecordSaved::kSaved) {
        Tell(widgets::ToastKind::kDone, tr::kRecordSaved);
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
