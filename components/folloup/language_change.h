// A change of language, from Settings' and Welcome's Language field or from the setup page: the field, and the redraw
// that shows the chosen language on every screen (APP_ARCHITECTURE §13). The redraw is every screen built again in one
// frame (router::Rebuild), and waits while something it would take with it stands: a recording or its save, a sheet, a
// dialog or the keyboard, a Format SD, an Archive or a Scan files, and a toast's outcome, told once. Locked, the lock
// screen changes at once and the screens under it as it is unlocked. Everything here runs under the LVGL lock.

#pragma once

#include <cstdint>

#include "lvgl.h"
#include "widgets/dropdown.h"

namespace folloup::language_change {

// The Language field in `parent`: a drop-down of the two languages, each in its own name, the one the glass shows
// chosen. `where` is kNone under Settings' heading and kAbove on Welcome's first card. The page gives the field's
// LV_EVENT_READY to Picked.
widgets::Dropdown *MakeField(lv_obj_t *parent, widgets::DropdownName where);

// A row of `field`'s list was picked. The choice is kept and drawn, and true answered. A choice NVS refuses is not: the
// field keeps the language shown, the error toast says so, its foot `lg` above `lowest_top`, and false is answered.
bool Picked(widgets::Dropdown *field, int32_t lowest_top);

// The chosen language may differ from the one the screens are drawn in (language::Chosen): draws it on LVGL's next
// pass, or when what holds it has ended. Nothing when they are the same. Safe from an event of any object.
void Apply();

}  // namespace folloup::language_change
