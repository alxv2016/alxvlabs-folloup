// The touch side of the focus rules: a touch shows no ring and drops the one showing, keeping the focus place — the ring is
// the buttons' (DESIGN → Focus and input; APP_ARCHITECTURE §7) — a lift off a pressed control presses nothing (slide-off), and a
// control's pressed look is a finger's alone (PressedLookForTouchOnly). The touch read hook, and which input was given last.

#include "design_tokens.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "router_internal.h"

namespace router {
namespace {

bool s_touch_down = false;
bool s_keys_last = false;  // the last input given was a button press, not a touch
void (*s_lift_observer)() = nullptr;  // SetLiftObserver

// The user flag CancelOnSlideOff sets: LVGL's first of four (`lv_obj_set_user_flag`), used for nothing else in the app.
constexpr uint32_t kSlideOffBit = 0;
// How far past a control's hit area a finger may lift and still press it: `spacing.md`, a fingertip's wobble at the lift.
constexpr int32_t kSlideOffSlop = design_tokens::kSpacingMd;

bool CancelsOnSlideOff(lv_obj_t *obj)
{
    return lv_obj_check_type(obj, &lv_button_class) || lv_obj_get_group(obj) != nullptr || lv_obj_get_user_flag(obj, kSlideOffBit);
}

// The user flag NoPressedLook sets: LVGL's second.
constexpr uint32_t kNoPressedLookBit = 1;

// LV_EVENT_PRESSED on a control with a pressed look: LVGL's own class handler has just set LV_STATE_PRESSED, for a finger and for the
// keypad's OK alike. The look stays for a finger on a control that does something; every other press has the state taken off here,
// before LVGL renders, so no frame ever draws it. A user handler runs after the class's, which the host test holds.
void OnPressed(lv_event_t *e)
{
    lv_obj_t *control = lv_event_get_current_target_obj(e);
    lv_indev_t *indev = lv_event_get_indev(e);
    const bool touch = indev != nullptr && lv_indev_get_type(indev) == LV_INDEV_TYPE_POINTER;
    if (touch && !lv_obj_has_state(control, LV_STATE_DISABLED) && !lv_obj_get_user_flag(control, kNoPressedLookBit)) {
        lvgl_display::NoteTyping();  // the pressed frame counts toward the twenty, with the keyboard open too
        return;
    }
    lv_obj_remove_state(control, LV_STATE_PRESSED);
}

// The control a contact pressed: the object LVGL presses, found as LVGL finds it — the system layer, the top layer, the screen,
// the bottom layer — when the contact begins. The roots are press-locked, as every child is, so the contact keeps it however far
// the finger slides. Held: it may go while the finger is down.
lv_obj_t *s_pressed = nullptr;

lv_obj_t *PressedAt(lv_point_t point)
{
    lv_display_t *display = lv_display_get_default();
    for (lv_obj_t *layer : {lv_display_get_layer_sys(display), lv_display_get_layer_top(display),
                            lv_display_get_screen_active(display), lv_display_get_layer_bottom(display)}) {
        if (lv_obj_t *found = layer != nullptr ? lv_indev_search_obj(layer, &point) : nullptr; found != nullptr) {
            return found;
        }
    }
    return nullptr;
}

// At the lift: the control the contact pressed, when the finger left it — its hit area and the slop — and no scroll took the
// contact, is told the press was lost, and LVGL forgets the contact before it reads the lift, so no RELEASED and no CLICKED
// reach it. Read at the lift, not as the finger moves: a drag the swipe or the page has not claimed yet stays theirs.
void CancelSlidOffPress(lv_indev_t *indev, lv_point_t point)
{
    lv_obj_t *pressed = s_pressed;
    Hold(&s_pressed, nullptr);
    if (indev == nullptr || pressed == nullptr || lv_indev_get_scroll_obj(indev) != nullptr || !CancelsOnSlideOff(pressed)) {
        return;
    }
    lv_area_t area;
    lv_obj_get_click_area(pressed, &area);
    lv_area_increase(&area, kSlideOffSlop, kSlideOffSlop);
    if (point.x >= area.x1 && point.x <= area.x2 && point.y >= area.y1 && point.y <= area.y2) {
        return;
    }
    lv_obj_send_event(pressed, LV_EVENT_PRESS_LOST, indev);
    lv_indev_reset(indev, pressed);
}

}  // namespace

void CancelOnSlideOff(lv_obj_t *obj)
{
    if (obj != nullptr) {
        lv_obj_set_user_flag(obj, kSlideOffBit, true);
    }
}

void PressedLookForTouchOnly(lv_obj_t *control)
{
    if (control != nullptr) {
        lv_obj_add_event_cb(control, OnPressed, LV_EVENT_PRESSED, nullptr);  // input-exception: the pressed look, never the action — the control acts on its own CLICKED
    }
}

void NoPressedLook(lv_obj_t *control)
{
    if (control != nullptr) {
        lv_obj_set_user_flag(control, kNoPressedLookBit, true);
    }
}

namespace detail {

void NoteKeyInput(bool keys)
{
    s_keys_last = keys;
}

bool KeysWereLast()
{
    return s_keys_last;
}

}  // namespace detail

bool LastInputWasKeys()
{
    return detail::KeysWereLast();
}

lv_obj_t *PressedObject()
{
    return s_pressed;
}

namespace detail {

// Every read of the touch panel, before LVGL acts: a contact that begins drops the ring, before LVGL's click focus moves the
// place to what it landed on — which a finger's focus never rings; a lift off the control it pressed presses nothing. What the
// contact landed on is noted first, so the press observer can ask (PressedObject). The lift is told to its observer last.
void TouchReadHook(lv_indev_t *indev, lv_indev_data_t *data)
{
    const bool down = data->state == LV_INDEV_STATE_PRESSED;
    const bool lifted = !down && s_touch_down;
    if (down && !s_touch_down) {
        NoteKeyInput(false);
        Hold(&s_pressed, PressedAt(data->point));
        PressSeen();
        ClearRing();
    } else if (lifted) {
        CancelSlidOffPress(indev, data->point);
    }
    s_touch_down = down;
    if (lifted && s_lift_observer != nullptr) {
        s_lift_observer();
    }
}

}  // namespace detail

void SetLiftObserver(void (*lifted)())
{
    s_lift_observer = lifted;
}

}  // namespace router
