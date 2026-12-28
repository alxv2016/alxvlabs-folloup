#include "request_button.h"

#include "router/router.h"
#include "widgets/toast.h"

namespace folloup {

void SetButtonOff(lv_obj_t *button, bool off, bool busy, lv_obj_t *beside, lv_obj_t *&parked, bool park_unringed)
{
    const bool was = lv_obj_has_state(button, LV_STATE_DISABLED);
    lv_group_t *group = lv_obj_get_group(button);
    if (off && !was) {
        if (lv_group_get_focused(group) == button) {
            const bool ringed = lv_obj_has_state(button, LV_STATE_FOCUS_KEY);
            if (ringed) {
                router::Ring(beside);  // the ring was showing on the button: it goes on showing, beside
            } else {
                router::Focus(beside);
            }
            parked = busy && (ringed || park_unringed) ? beside : nullptr;
        }
        lv_obj_add_state(button, LV_STATE_DISABLED);
    } else if (!off && was) {
        lv_obj_remove_state(button, LV_STATE_DISABLED);
        // Opened for editing, the control the ring waited on is the person's act, not a wait: the ring stays with it.
        if (parked != nullptr && lv_group_get_focused(group) == parked && !lv_group_get_editing(group)) {
            // Beside, the ring shows, or a toast over that control holds it: either way it was left there, and it goes back to the button. With
            // `park_unringed` a held ring is not asked about: the focus goes back below.
            if (lv_obj_has_state(parked, LV_STATE_FOCUS_KEY) || (!park_unringed && widgets::ToastHoldsRing(parked))) {
                router::Ring(button);
            } else if (park_unringed) {
                // No ring showed — a toast covered the control, or a finger was the last input: the focus goes back.
                // LVGL marks a control the group focuses with the keys' state, since the keypad is the group's input,
                // so the outcome toast the screen tells next takes that ring and owes it: it shows again when the
                // toast goes, by its 5 s or a press, if the buttons were the input, and after a finger it does not
                // (widgets::ShowToast).
                lv_group_focus_obj(button);
            }
        }
        parked = nullptr;
    }
    if (!busy) {
        parked = nullptr;  // the request ended: a focus waiting for it is let go, whether or not the button is enabled again
    }
}

}  // namespace folloup
