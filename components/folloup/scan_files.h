// Settings' "Scan files": what its button does, and what Settings shows and lets through while a scan runs
// (APP_ARCHITECTURE §12; DESIGN → Focus and input). From the press to the outcome every press is dropped. The first
// second draws nothing. Then, in one refresh, the button reads "Stop", the wait toast counts, and the page moves as far
// as Stop needs to stand clear above it; once that frame is on the glass Stop alone takes presses
// (lvgl_display::HoldInput's one control). The outcome comes as the kit's Toast, the button back to "Scan files".
//
// One Settings at a time: Begin takes the screen just built, Forget lets it go. All on LVGL's task, under its lock.

#pragma once

#include "lvgl.h"
#include "model.h"
#include "widgets/section_view.h"

namespace folloup::scan_files {

inline constexpr const char *kScanFiles = "Scan files";  // the button's words at rest (scan_files_strings1.md)

// Settings' root, its section view and the button in it, as Create built them; the button's click stays Settings' to
// pass on as Pressed.
void Begin(lv_obj_t *root, const widgets::SectionView &view, lv_obj_t *button);
// The screen is going: its timer is deleted, and Stop takes no more presses.
void Forget();
// The button's OK or tap: a refusal toast, or the scan's start; "Stop", once a scan runs.
void Pressed();
// Draws the button for `request` and, with `tell`, its news, once for each generation; Settings' Apply calls it. `tell`
// is false while another screen covers Settings.
void Show(const FileScanRequest &request, bool tell);
// Settings is on top again: the news is told afresh at the next Show, the wait if it runs, an outcome if untold.
void Enter();
// The wait shown again after another toast took its place; nothing in the first second.
void ShowWaitAgain();
// Whether the toast standing is a scan's outcome, told once and never again.
bool OutcomeShowing();

}  // namespace folloup::scan_files
