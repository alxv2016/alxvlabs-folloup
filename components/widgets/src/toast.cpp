#include "widgets/toast.h"

#include <atomic>

#include "design_tokens.h"
#include "esp_log.h"
#include "internal/base.h"
#include "internal/marks.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/wrap.h"

namespace widgets {
namespace dt = design_tokens;

namespace {

constexpr const char *kTag = "toast";
// How far a focused control's ring reaches beyond its box at its widest, `focus-offset` and the ring open for reading.
constexpr int32_t kRingReach = dt::kSpacingFocusOffset + dt::kSpacingStrokeEdit;

ToastState s_state;
ToastParts s_parts;
bool s_observing = false;
lv_obj_t *s_raiser = nullptr;  // the control whose press raised the toast showing, or nullptr; held until LVGL deletes it
lv_obj_t *s_tap_target = nullptr;  // what a finger presses to press the raiser: itself, or the row round it
lv_obj_t *s_unringed = nullptr;    // the focused control whose ring this toast took, owed back to it, or nullptr
int s_draws = 0;                   // boxes built, for a test
lv_timer_t *s_dwell = nullptr;     // the outcome's `motion.toast-dwell`, running; nullptr: none runs
bool s_dwell_held = false;         // HoldToastDwell: the glass is held, so no dwell runs
bool s_frame_due = false;          // the glass released, its frame not yet whole on it: no dwell runs until it is (OnFrameReady)
lv_display_t *s_frame_display = nullptr;  // the display whose refresh-ready OnFrameReady waits for, or nullptr
// ToastUnseen: an outcome stands on the held glass. Read by auto-sleep's press gate on the input task, and on the console's task for a bench press.
std::atomic<bool> s_unseen{false};
lv_timer_t *s_sound_wait = nullptr;               // ShowToast's `sound_delay_ms`, running; nullptr: no sound waits
ToastSound s_sound_waiting = ToastSound::kNone;   // the sound it holds back

// An outcome stands: a done, an info or an error, which has a dwell; a wait has none.
bool OutcomeUp()
{
    return s_state.Showing() && s_parts.box != nullptr && ToastDwellMs(s_state.Kind()) > 0;
}

// Called after anything that changes the toast or the hold, so the input task reads it true.
void NoteUnseen()
{
    s_unseen = s_dwell_held && OutcomeUp();
}

// The three marks are the person's own art, cut by make_marks.py from marks/source/ (info.png, task_alt.png,
// warning.png): a wait and an info draw the info mark, a done the task mark and an error the warning — never the cross,
// which is Close's. Each stands centred by its ink in the 32 px mark slot (`spacing.xl`), `kToastGap` (`step-gap`, 12
// px) from the words.
const lv_image_dsc_t *MarkOf(ToastKind kind)
{
    switch (kind) {
    case ToastKind::kWait:
    case ToastKind::kInfo:  return &widgets_mark_glyph_toast_info;
    case ToastKind::kDone:  return &widgets_mark_glyph_toast_done;
    case ToastKind::kError: break;
    }
    return &widgets_mark_glyph_toast_warning;
}

lv_obj_t *Focused()
{
    lv_group_t *group = lvgl_display::Group();
    return group != nullptr ? lv_group_get_focused(group) : nullptr;
}

// Whether the box stands over `control` or the reach of its ring; only a control of the box's own screen can be under it.
bool Covers(lv_obj_t *control)
{
    if (s_parts.box == nullptr || control == nullptr) {
        return false;
    }
    lv_obj_t *screen = lv_obj_get_parent(s_parts.box);
    lv_obj_t *o = control;
    while (o != nullptr && o != screen) {
        o = lv_obj_get_parent(o);
    }
    if (o == nullptr) {
        return false;
    }
    lv_obj_update_layout(screen);
    lv_area_t under{}, at{};
    lv_obj_get_coords(s_parts.box, &under);
    lv_obj_get_coords(control, &at);
    return at.x1 - kRingReach <= under.x2 && at.x2 + kRingReach >= under.x1 && at.y1 - kRingReach <= under.y2 && at.y2 + kRingReach >= under.y1;
}

// The focused control under the toast is not focused while it stands: its ring comes off, so none peeks out round the box, and is owed back to it.
// A control open for editing keeps its ring, as router::ClearRing has it (DESIGN → Exceptions → The toast covers what is under it).
void TakeRing()
{
    lv_obj_t *focused = Focused();
    if (focused == nullptr || !lv_obj_has_state(focused, LV_STATE_FOCUS_KEY) || !Covers(focused)) {
        return;
    }
    router::ClearRing();
    if (!lv_obj_has_state(focused, LV_STATE_FOCUS_KEY)) {
        router::Hold(&s_unringed, focused);
    }
}

// The ring goes back to the control it was taken from, in the pass that takes the toast down, while the focus still rests there and the buttons
// are the input: after a touch no ring shows (DESIGN → Exceptions → The toast covers what is under it).
void GiveRingBack()
{
    lv_obj_t *control = s_unringed;
    router::Hold(&s_unringed, nullptr);
    if (control != nullptr && control == Focused() && router::LastInputWasKeys() && !lv_obj_has_state(control, LV_STATE_DISABLED)) {
        router::Ring(control);
    }
}

void StopDwell()
{
    if (s_dwell != nullptr) {
        lv_timer_delete(s_dwell);
        s_dwell = nullptr;
    }
}

void StopSoundWait()
{
    if (s_sound_wait != nullptr) {
        lv_timer_delete(s_sound_wait);
        s_sound_wait = nullptr;
    }
}

// The box goes, a sound still waiting with it, and the ring it took comes back: the caller has moved the state already.
void Remove()
{
    StopDwell();
    StopSoundWait();
    lv_obj_t *box = s_parts.box;
    s_parts = ToastParts{};
    router::Hold(&s_raiser, nullptr);
    router::Hold(&s_tap_target, nullptr);
    if (box != nullptr) {
        lv_obj_delete(box);
    }
    NoteUnseen();
    GiveRingBack();
}

void (*s_gone)() = nullptr;  // the screen's word that an outcome left without the screen taking it

// A press, the focus leaving the raiser, or the end of the dwell takes the outcome away; the screen is told, since it
// may show again what the outcome replaced.
void Dismiss()
{
    Remove();
    if (s_gone != nullptr) {
        s_gone();
    }
}

// The dwell ran out: the outcome leaves as a press takes it down, in one pass, and the ring it took goes back.
void OnDwellOver(lv_timer_t *)
{
    StopDwell();
    if (s_state.Retract().draw == ToastDraw::kRemove) {
        Dismiss();
    }
}

// The dwell of the toast that is up, from now: a whole `motion.toast-dwell` for an outcome, none for a wait, none
// while it is held or its wake's frame is still being drawn, and none while OK's key is down — known from boot
// (router::OkKeyIsDown), so the first toast to land under a held OK waits too.
void StartDwell()
{
    StopDwell();
    NoteUnseen();
    const uint32_t ms = s_state.Showing() && s_parts.box != nullptr ? ToastDwellMs(s_state.Kind()) : 0;
    if (ms == 0 || s_dwell_held || s_frame_due || router::OkKeyIsDown()) {
        return;
    }
    s_dwell = lv_timer_create(OnDwellOver, ms, nullptr);
    if (s_dwell == nullptr) {
        ESP_LOGW(kTag, "toast: no memory for its dwell: it stands until a press");
    }
}

// The screen the toast stood on was deleted: its box went with it.
void OnBoxDelete(lv_event_t *e)
{
    if (s_parts.box != nullptr && lv_event_get_target_obj(e) == s_parts.box) {
        StopDwell();
        StopSoundWait();
        s_parts = ToastParts{};
        router::Hold(&s_raiser, nullptr);
        router::Hold(&s_tap_target, nullptr);
        router::Hold(&s_unringed, nullptr);
        s_state.Gone();
        NoteUnseen();
    }
}

// The focus moved off the control that raised the toast, which a button press that stood through its key-down or a finger's focus has now done:
// the outcome goes, in the same pass as the press's own work.
void OnRaiserDefocus(lv_event_t *e)
{
    if (s_raiser != nullptr && lv_event_get_target_obj(e) == s_raiser && s_state.Retract().draw == ToastDraw::kRemove) {
        if (s_unringed == s_raiser) {
            router::Hold(&s_unringed, nullptr);  // the focus is leaving it: the group still names it here, and it gets no ring back
        }
        Dismiss();
    }
}

// The control that raised the toast, and what a finger presses to press it: kept while it stands, with a hook on the control's losing the focus.
void RaisedBy(lv_obj_t *control, lv_obj_t *tap_target)
{
    if (control != nullptr) {
        lv_obj_remove_event_cb(control, OnRaiserDefocus);
        lv_obj_add_event_cb(control, OnRaiserDefocus, LV_EVENT_DEFOCUSED, nullptr);
    }
    router::Hold(&s_raiser, control);
    router::Hold(&s_tap_target, tap_target != nullptr ? tap_target : control);
}

void Play(ToastSound sound)
{
    if (sound == ToastSound::kSuccess) {
        lvgl_display::PlayCue(lvgl_display::Cue::kSuccess);
    } else if (sound == ToastSound::kError) {
        lvgl_display::PlayCue(lvgl_display::Cue::kError);
    } else if (sound == ToastSound::kComplete) {
        lvgl_display::PlayCue(lvgl_display::Cue::kComplete);
    }
}

void OnSoundWaitOver(lv_timer_t *)
{
    StopSoundWait();
    Play(s_sound_waiting);
}

// The sound of the news just told, now or `delay_ms` from now (ShowToast). It takes the place of one still waiting:
// the newest news wins, as in the buzzer's player.
void Cue(ToastSound sound, uint32_t delay_ms)
{
    StopSoundWait();
    if (sound != ToastSound::kNone && delay_ms > 0) {
        s_sound_waiting = sound;
        s_sound_wait = lv_timer_create(OnSoundWaitOver, delay_ms, nullptr);
        if (s_sound_wait != nullptr) {
            return;
        }
        ESP_LOGW(kTag, "toast: no memory for its sound's wait: it sounds now");
    }
    Play(sound);
}

// Whether the press being made is on the control that raised the toast: for a button, the control has the focus and the toast does not stand over
// it, which leaves it no focus to press; for a finger, it landed on the control or inside what presses it — read from where the finger is, since
// LVGL moves no focus before this.
bool OnRaiser()
{
    if (s_raiser == nullptr) {
        return false;
    }
    if (router::LastInputWasKeys()) {
        lv_group_t *group = lv_obj_get_group(s_raiser);
        return group != nullptr && lv_group_get_focused(group) == s_raiser && !Covers(s_raiser);
    }
    for (lv_obj_t *o = router::PressedObject(); o != nullptr; o = lv_obj_get_parent(o)) {
        if (o == s_tap_target) {
            return true;
        }
    }
    return false;
}

// A button went down or a finger landed: an outcome goes, in the same pass as the press's own work; a wait stays, and so does an outcome whose own
// control is the one pressed. A finger that landed on the card itself presses nothing under it, whatever the kind: the card may go now, so LVGL,
// which has yet to look for what the finger is on, is told to forget the contact until it lifts (DESIGN → Components → The kit → Toast).
void OnPress()
{
    if (!router::LastInputWasKeys() && s_parts.box != nullptr && router::PressedObject() == s_parts.box) {
        lv_indev_wait_release(lv_indev_active());
    }
    if (s_state.Press(OnRaiser()).draw == ToastDraw::kRemove) {
        // A press rings nothing here: with no ring on the glass the router rings the focused control after this and presses nothing, so a
        // button's press that takes a covering toast down does only that; a finger takes the ring anyway.
        router::Hold(&s_unringed, nullptr);
        Dismiss();
    } else if (s_dwell != nullptr) {
        // An outcome the press leaves standing, on the control that raised it: its 5 s start again. OK's press is told here only at its release,
        // and no 5 s ran while its key was down (OnOkKey), so it never leaves under OK. A finger is told as it lands: one lifted within 5 s cannot see
        // it leave first, and one held past 5 s lets it leave, so its release tells and draws it again.
        lv_timer_reset(s_dwell);
    }
}

// OK's key went down or came up (router::SetOkKeyObserver, set at the first toast; router::OkKeyIsDown keeps the key's state from boot). Its press
// comes only at its release, so while the key is down no 5 s run and an outcome cannot leave under it; at the key-up a whole 5 s start, and the
// release's press, told next, takes the toast down or, on the raiser, keeps it and starts them again. A hold presses nothing: the toast keeps the 5 s
// its key-up started (DESIGN → Components → The kit → Toast).
void OnOkKey(bool)
{
    StartDwell();
}

void OnFrameReady(lv_event_t *);

// No frame is waited for any more: it came, or the glass is held again before it did. Safe inside OnFrameReady's own event: LVGL marks the callback
// and skips it.
void StopWaitingForFrame()
{
    if (s_frame_display != nullptr) {
        lv_display_remove_event_cb_with_user_data(s_frame_display, OnFrameReady, nullptr);
        s_frame_display = nullptr;
    }
    s_frame_due = false;
}

// The wake's frame has ended: LVGL's refresh-ready comes after the panel's call returns, so the whole screen is on the glass, and the 5 s of an
// outcome standing start now (DESIGN → Components → The kit → Toast).
void OnFrameReady(lv_event_t *)
{
    StopWaitingForFrame();
    StartDwell();
}

// The glass released: the release draws the whole screen in one full refresh, which keeps LVGL's task in the panel's call for about 1 s on a V2.0
// and 1.6 s on a V1.0 (STICKY_EPAPER_WAVEFORMS §4), so an outcome's 5 s wait for that frame's end. LVGL's refresh-ready is waited for, not lvgl_display::AfterNextFrame, whose one slot auto-sleep, Record's
// save, Format SD and Shut down share. The screen is invalidated too, so a frame comes even where no release asked for one.
void WaitForFrame()
{
    lv_display_t *display = lv_display_get_default();
    if (display == nullptr) {
        return;  // no glass: the 5 s run from now
    }
    s_frame_due = true;
    if (s_frame_display == nullptr) {
        s_frame_display = display;
        lv_display_add_event_cb(display, OnFrameReady, LV_EVENT_REFR_READY, nullptr);
    }
    lv_obj_invalidate(lv_screen_active());
}

int32_t LineSpare()
{
    return ui::LineBox(ui::Type::kCaption) - lv_font_get_line_height(ui::Font(ui::Type::kCaption));
}

int32_t GlassWidth(lv_obj_t *on)
{
    return lv_display_get_horizontal_resolution(on != nullptr ? lv_obj_get_display(on) : nullptr);
}

// The box, its mark and its words, built to what the words need: the card at `md` in from the glass's sides and its foot `lg` above `lowest_top`.
void Build(lv_obj_t *screen, ToastKind kind, const char *words, int32_t lowest_top)
{
    const ui::Type role = ui::Type::kCaption;
    const int32_t line = ui::LineBox(role);
    const int32_t w = ToastWidth(GlassWidth(screen));
    const int32_t words_w = ToastWordsWidth(w);
    // Children stand from the box's content, inside the outline, so a distance from the box's outer edge is less the outline.
    const int32_t inner = kToastPad - dt::kSpacingStrokeStrong;

    lv_obj_t *box = detail::Bare(screen);
    lv_obj_add_flag(box, LV_OBJ_FLAG_FLOATING);  // out of the screen's flow; the foot is where the screen says
    lv_obj_add_flag(box, LV_OBJ_FLAG_OVERFLOW_VISIBLE);  // its offset stands outside the box
    lv_obj_add_flag(box, LV_OBJ_FLAG_CLICKABLE);  // no stop and no action: it is found under a finger, which OnPress then drops
    lv_obj_set_style_radius(box, dt::kRoundedMd, 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(box, ui::Level(dt::kColorBackground), 0);
    detail::Outline(box, dt::kSpacingStrokeStrong);
    ui::AddOffset(box, ui::Elevation::kRaised, ui::OffsetSide::kBottomRight);
    lv_obj_add_event_cb(box, OnBoxDelete, LV_EVENT_DELETE, nullptr);

    // The words wrap in what the mark leaves and the box grows to the lines they take, three at most for any approved string; nothing is cut.
    lv_obj_t *label = ui::NewLabel(box, role, words);
    ui::FitLineBox(label, role);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(label, words_w);
    lv_obj_set_height(label, LV_SIZE_CONTENT);
    lv_obj_remove_flag(label, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(label, inner + kToastMark + kToastGap, inner);
    lv_obj_set_size(box, w, 100);
    SetWrappedWords(label, words);
    lv_obj_update_layout(box);
    const int lines = static_cast<int>(lv_obj_get_height(label) / line);
    const int32_t h = ToastHeight(lines, line);
    lv_obj_set_size(box, w, h);
    lv_obj_set_pos(box, dt::kSpacingMd, lowest_top - kToastAbove - h);

    // The mark, centred by its ink on the cap height of the words' first line, and across its 32 px slot.
    const lv_image_dsc_t *art = MarkOf(kind);
    lv_obj_t *mark = lv_image_create(box);
    lv_image_set_src(mark, art);
    lv_obj_remove_flag(mark, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_image_recolor(mark, ui::Level(dt::kColorTextPrimary), 0);
    lv_obj_set_style_image_recolor_opa(mark, LV_OPA_COVER, 0);
    const lv_area_t cap = ui::TextInk(ui::Font(role), "H");
    const int32_t spare = LineSpare();
    const int32_t centre2 = 2 * ((spare + 1) / 2) + cap.y1 + cap.y2 + 1;  // twice the cap height's middle, from the line's top
    lv_obj_set_pos(mark, inner + (kToastMark - static_cast<int32_t>(art->header.w)) / 2,
                   inner + (centre2 - static_cast<int32_t>(art->header.h)) / 2);

    s_parts = ToastParts{box, mark, label};
    ++s_draws;
}

}  // namespace

void ShowToast(lv_obj_t *screen, ToastKind kind, const char *words, int32_t lowest_top, lv_obj_t *raised_by,
               lv_obj_t *tap_target, uint32_t sound_delay_ms, ToastSound sound)
{
    if (screen == nullptr) {
        return;
    }
    if (!s_observing) {
        router::SetPressObserver(OnPress);
        router::SetOkKeyObserver(OnOkKey);
        s_observing = true;
    }
    if (s_parts.box != nullptr && lv_obj_get_parent(s_parts.box) != screen) {
        Remove();  // another screen's toast, still alive until the router deletes that screen: this screen's own is new
        s_state.Gone();
    }
    const ToastStep step = s_state.Show(kind, words, sound);
    if (step.draw == ToastDraw::kNothing) {
        if (s_state.Showing()) {
            Cue(step.sound, sound_delay_ms);
            RaisedBy(raised_by, tap_target);  // the same news again, from this control
            TakeRing();                       // a ring a press showed over a wait comes off again
            StartDwell();                     // told again, sounded again: it stands its 5 s again
        }
        return;
    }
    if (const int lines = ToastLinesFor(words); lines > kToastMaxLines) {
        ESP_LOGW(kTag, "toast: %d lines at %d px wide, over the %d it is drawn for: the box grows, nothing is cut", lines,
                 static_cast<int>(ToastWordsWidth(ToastWidth(GlassWidth(screen)))), kToastMaxLines);
    }
    Remove();
    Cue(step.sound, sound_delay_ms);  // after Remove, which drops the sound the toast before this one still held back
    Build(screen, kind, words, lowest_top);
    RaisedBy(raised_by, tap_target);
    TakeRing();
    StartDwell();
}

void SetToastGone(void (*gone)())
{
    s_gone = gone;
}

void ClearToastGone(void (*gone)())
{
    if (s_gone == gone) {
        s_gone = nullptr;
    }
}

void ClearToast()
{
    if (s_state.Retract().draw == ToastDraw::kRemove) {
        Remove();
    }
}

bool ToastShowing()
{
    return s_state.Showing() && s_parts.box != nullptr;
}

bool ToastWaiting()
{
    return ToastShowing() && s_state.Kind() == ToastKind::kWait;
}

bool ToastTimed()
{
    // Running, or waiting for the wake's frame or for OK's key to come up.
    return s_dwell != nullptr || (!s_dwell_held && (s_frame_due || router::OkKeyIsDown()) && OutcomeUp());
}

void HoldToastDwell(bool held)
{
    if (held == s_dwell_held) {
        return;
    }
    s_dwell_held = held;
    if (held) {
        StopWaitingForFrame();
    } else {
        WaitForFrame();
    }
    StartDwell();  // held: stops it; released: none until the frame, then a whole dwell for an outcome standing (OnFrameReady)
}

bool ToastUnseen()
{
    return s_unseen;
}

ToastParts ToastNow()
{
    return s_parts;
}

bool ToastSays(const char *words)
{
    return ToastShowing() && words != nullptr && s_state.Words() == words;
}

bool ToastHoldsRing(const lv_obj_t *control)
{
    return control != nullptr && control == s_unringed && router::LastInputWasKeys();
}

int ToastDraws()
{
    return s_draws;
}

int ToastLinesFor(const char *words)
{
    if (words == nullptr || words[0] == '\0') {
        return 0;
    }
    const lv_font_t *font = ui::Font(ui::Type::kCaption);
    const int32_t spare = LineSpare();
    const int32_t width = ToastWordsWidth(ToastWidth(GlassWidth(nullptr)));
    lv_point_t size;
    lv_text_get_size(&size, WrappedWords(words, font, 0, width).c_str(), font, 0, spare > 0 ? spare : 0, width, LV_TEXT_FLAG_NONE);
    return static_cast<int>((size.y + spare) / ui::LineBox(ui::Type::kCaption));
}

}  // namespace widgets
