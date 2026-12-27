// The steps Summary's Summarize and Vibe check's Transcribe share: a button that a request in flight, or a cause, disables, and where the focus waits meanwhile
// (FOLLOUP_UI_PORT §9, §10). One copy, so the two screens cannot drift.

#pragma once

#include "lvgl.h"

namespace folloup {

// Disables `button` when `off` and enables it when not. A disabled button is never focused: when it holds the focus, the ring (or, with none showing, the focus alone)
// moves to `beside`. While `busy` the focus waits there, noted in `parked`, and goes back to `button` when the button is enabled again, if the person has not moved it:
// the ring if it was showing, and with `park_unringed` the focus alone as well. Without `park_unringed` only a ringed focus waits, and a ring a toast over `beside`
// holds is showing still (widgets::ToastHoldsRing). A button disabled for a cause gets no focus back when the cause clears. `parked` is let go when the request is
// not `busy`.
void SetButtonOff(lv_obj_t *button, bool off, bool busy, lv_obj_t *beside, lv_obj_t *&parked, bool park_unringed);

}  // namespace folloup
