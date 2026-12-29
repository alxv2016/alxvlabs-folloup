// The select sheet: a dropdown's options as a bottom sheet over the lower part of the page — full width, anchored to the glass's
// bottom, its top corners `rounded.2xl`, a `spacing.stroke.strong` outline and an offset on its top edge — BYTE-90's sheet
// ported (DESIGN → Components → The kit). A title names the field, the options are a list view of rows `spacing.md` apart, and the
// foot, in the footer's place, holds Cancel alone, centred — never a key legend (DESIGN → Accessibility). It appears in the next frame, closes the same way,
// and the page above stays as it was.
//
// It is an overlay on the router's stack (router/router.h): its own focus group while it is open, and
// focus back on the field, ringed if it was, when it closes. Its objects stand on the screen it covers.

#pragma once

#include "lvgl.h"
#include "widgets/dropdown.h"

namespace widgets {

// Opens the sheet for `dropdown` on the active screen: the field's name for a title, a row for each option — the option in
// `label`, about 20 characters to a line, wrapping to a second line and growing the row when a third is needed, never cut
// — the chosen one inverted with the check beside its words, and a foot with Cancel alone. It takes
// focus on the chosen row, on its page. Rows a page: four, or three when four would cover the field that opened it. OK on a row
// chooses it (ChooseDropdown: LV_EVENT_VALUE_CHANGED once for a new option, then LV_EVENT_READY for any row, the checked
// one too) and closes; Cancel closes with nothing changed and nothing sent; focus goes back to the field. A touch above
// the sheet is eaten. One sheet at a time.
void OpenSelectSheet(Dropdown *dropdown);
// Closes the sheet as Cancel does; does nothing when none is open.
void CloseSelectSheet();
bool SelectSheetOpen();

// The actions sheet: the select sheet for the actions a row offers, with no field under it and no option chosen — a title naming the row,
// an option for each action in `label` (no check, no inversion), and Cancel alone in the foot (unless `no_foot`, below). It stands as high as its options need, at
// most four rows, and takes focus on the first option. OK on an option closes the sheet and reports its index; Cancel, or holding nothing,
// closes it with nothing reported; focus goes back to the row that opened it, ringed if it was. One sheet at a time.
using ActionPicked = void (*)(int index, void *user);
using ActionCancelled = void (*)(void *user);
struct ActionsSheet {
    const char *title;                // the row's name: copied
    const char *const *options;       // each action's words: copied
    int count;
    ActionPicked picked;              // runs under the lock, after the sheet has closed and focus is back
    void *user;
    // The caller's choice: no foot and no Cancel, for a choice the person must make whose list carries its own way out (Record's Save recording as, whose last row
    // is Discard). The last row stands `spacing.edge` above the glass; no press but a row's closes the sheet — a touch above is eaten (DESIGN → Exceptions → The save sheet
    // has no Cancel) — and its caller may close it with CloseSelectSheet, as Record's hands-free clock does (FOLLOUP_UI_PORT §20).
    bool no_foot = false;
    // Runs under the lock, after the sheet has closed with no row chosen: a screen change, a lock or CloseSelectSheet closed it. nullptr: none.
    ActionCancelled cancelled = nullptr;
};
// False, and nothing opened, when another sheet is open or the router's overlay stack is full. It shares
// OpenSelectSheet's sheet — its height for the options it has (three: 408 px, its top at y 392), its overlay and its
// Cancel. With `no_foot`, sheet::Height(rows, false) swaps the foot and the 16 px over it for `spacing.edge`;
// sheet_rules_test.cpp and record_lvgl_test.cpp hold that sheet's size and rows.
bool OpenActionsSheet(const ActionsSheet &sheet);

// How many rows a page holds for a field whose bottom edge is at `field_bottom` on a glass `glass_height` tall: four when the sheet
// of four rows leaves the field clear — its bottom, the ring's 8, 8 of white and the offset's 6 above the sheet's top — otherwise
// three (never fewer: two would turn pages too often; a field below three rows' reach is covered, and the title names it).
int SelectSheetRowsPerPage(int32_t field_bottom, int32_t glass_height);

}  // namespace widgets
