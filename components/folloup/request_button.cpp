#include "request_button.h"

#include "router/router.h"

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
        if (parked != nullptr && lv_group_get_focused(group) == parked) {
            if (lv_obj_has_state(parked, LV_STATE_FOCUS_KEY)) {
                router::Ring(button);  // the ring was showing beside, as it was left: it goes back to the button
            } else if (park_unringed) {
                lv_group_focus_obj(button);  // the ring was off under a toast: the focus goes back, and the next press shows the ring there
            }
        }
        parked = nullptr;
    }
    if (!busy) {
        parked = nullptr;  // the request ended: a focus waiting for it is let go, whether or not the button is enabled again
    }
}

}  // namespace folloup
