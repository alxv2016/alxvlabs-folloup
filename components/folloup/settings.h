// Settings: the earlier firmware's page on the kit, over the model (FOLLOUP_UI_PORT §3, §15, §20). The title, then a
// section view of four sections: Language (its field alone, the walk's first stop; APP_ARCHITECTURE §13), Network (the Wi-Fi and Access point toggles, and under the access point's row the
// network to join and the setup page's address while it is on), Voice (the Mic and Wake word toggles) and Storage (the
// SD card's status, Scan files, Archive recordings, Format SD and Setup guide); the page is taller than its view and
// moves by rows. Under it the global footer, whose Settings tile is its own. Archive recordings (APP_ARCHITECTURE §12)
// and Format SD ask first; Scan files (scan_files.h) starts at once and its button stops it. Their outcomes come as the
// kit's Toast.

#pragma once

#include <memory>

#include "lvgl.h"
#include "model.h"
#include "router/screen.h"
#include "widgets/dropdown.h"
#include "widgets/progress_bar.h"
#include "widgets/section_view.h"
#include "widgets/toggle_row.h"

namespace folloup::settings {

// The route's factory (`settings`): the screen, built when it is pushed or the footer's Settings tile goes to it.
std::unique_ptr<router::Screen> Make();
// Shows `data` and `status` in place — a toggle flipped, a format's start and its outcome. A format's news is told once for each change of `data.format.generation`, an outcome only
// once in all (the model's `told`), and a wait whenever the screen is built while it lasts. Archive's news is told the
// same way, from `data.archive`, and Scan files', from `data.scan`. Does nothing when the screen is not up.
void Apply(const SettingsData &data, const widgets::DeviceStatus &status);

// The live card's reading or the format's request changed under the screen (FOLLOUP_UI_PORT §19, Settings' storage
// and Format SD), or the live Wi-Fi's table was installed under it at the boot (live_wifi::Start): shown at once when the screen is on top with no overlay over it, and otherwise at ShowIfStale once
// the overlay has closed; a screen over it shows it at Enter (APP_ARCHITECTURE §7). Under the display's lock; each
// returns whether it drew.
bool StorageChanged();
bool ShowIfStale();
// The access point's start failed and the toggle is back Off (live_wifi's Draw, on LVGL's task, in place of StorageChanged): Settings is drawn from the model and, in the same call, told once
// as the error Toast, with sound.error, "Access point didn’t start. Try again." — only while Settings is the screen on top with no overlay over it. Under another screen or an overlay it is
// drawn later as StorageChanged's is, silent, and a screen come back to shows no toast. A format's outcome standing keeps the glass: drawn Off, not told. No raiser: any press
// takes it away. Under the display's lock; returns whether it told.
bool AccessPointFailed();
// The Gemini key's news was raised (live_gemini's Draw, on LVGL's task): told once as the Toast, with its sound — "Gemini key saved" (done), "Gemini key deleted" (info), or "Gemini didn’t accept the
// key. Check it on the setup page." (error) — only while Settings is the screen on top with no overlay over it and no recording open or being saved. On top, any news waits untold while a toast
// that is not the key's own stands on Settings (a format's wait or outcome, a recording's news, the error a press raised), the lock screen's own news is still to be told after the unlock, the
// unlock sound plays, or a finger whose press took a toast away is still down; it is told once that has gone, after the press that took it away has done its own work. Covered, a saved or a
// deleted is dropped by the model, and a refusal is held, told when Settings is next on top (at Enter, or after the press that closed an overlay has done its own work). News still held when
// Settings is left is told the next time it is on top (FOLLOUP_UI_PORT §19, What holds the key's news). Under the display's lock; returns whether Settings was on top and drawn.
bool KeyNewsChanged();

// The Format SD dialog: for the tests.
void OpenFormatDialog();

// What the screen holds, for the tests: nullptrs while it is not up.
struct Parts {
    lv_obj_t *root = nullptr;
    lv_obj_t *bar = nullptr;
    lv_obj_t *title = nullptr;
    widgets::SectionView view{};  // its frame is the page, the column wide from the title's foot to the footer's top
    lv_obj_t *h_language = nullptr, *h_network = nullptr, *h_voice = nullptr, *h_storage = nullptr;
    widgets::Dropdown *language = nullptr;  // the field alone under its heading (language_change.h)
    widgets::ToggleRow wifi{}, access_point{}, mic{}, wake_word{};
    lv_obj_t *rule = nullptr, *voice_rule = nullptr;  // the hairline between each section's two toggle rows
    lv_obj_t *description = nullptr;    // the access point's network and address, its own block under the row; hidden while the access point is off
    lv_obj_t *sd_icon = nullptr;
    widgets::ProgressBar sd_bar{};
    lv_obj_t *sd_label = nullptr, *sd_free = nullptr;
    lv_obj_t *scan = nullptr, *archive = nullptr, *format = nullptr, *setup_guide = nullptr;
    lv_obj_t *footer = nullptr;
};
Parts PartsNow();
// The screen's root, nullptr while it is not up.
lv_obj_t *Root();

}  // namespace folloup::settings
