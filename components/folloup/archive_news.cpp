#include "archive_news.h"

#include "app_hooks.h"
#include "archive_rules.h"
#include "lock_screen.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "model.h"
#include "record.h"
#include "router/router.h"
#include "settings.h"
#include "welcome.h"
#include "widgets/toast.h"

namespace folloup::archive_news {

namespace {

// The words (the person's yes, archive_mock1, 2026-12-30, and scan_files_strings1, its string 13).
constexpr const char *kArchiveOlder = "Archive older recordings in Settings.";
constexpr const char *kUnseenCard = "Recordings on the card.\nScan files in Settings.";
// How often the card, the count and the glass are looked at: the news follows what was in its way within this.
constexpr uint32_t kPollMs = 500;

// Whether the glass can take the news: it waits for the save's own news to leave, never lands under or over anything,
// and never tells on Settings, where it would cover the buttons the news names, or on Welcome. A dialog, a sheet, the
// Sticky card, the keyboard and the lock screen are each the router's overlay.
bool Free()
{
    lv_obj_t *screen = lv_screen_active();
    return Record().phase == RecordPhase::kIdle && !TranscriptionRunning() && !widgets::ToastShowing() &&
           !router::OverlayOpen() && !lock_screen::Locked() && !lock_screen::UnlockSounding() && !NothingResponds() &&
           screen != settings::Root() && screen != welcome::Root() && !lvgl_display::InputDown();
}

void OnTimer(lv_timer_t *)
{
    Poll();
}

// A kReady step runs on the main task, with LVGL's task already running, so the timer list is LVGL's to guard.
void Hook()
{
    lvgl_display::Lock();
    lv_timer_create(OnTimer, kPollMs, nullptr);
    lvgl_display::Unlock();
}

// At the screen's own toast spot, as a recording's news is (record.cpp's LowestTop).
void Tell(const char *words)
{
    record::TellHeld(widgets::ToastKind::kInfo, words);
}

// The mark comes down with the count, whatever else is due or in the way.
int LoweredMark(int count)
{
    const int mark = ArchiveToldMark();
    const int kept = archive_rules::Lowered(count, mark);
    if (kept != mark) {
        KeepArchiveToldMark(kept);
    }
    return kept;
}

}  // namespace

void Install()
{
    app_hooks::OnBoot(app_hooks::Phase::kReady, Hook);
}

void Poll()
{
    const int count = ArchivableCount();  // -1 while not known: no card, a card not checked, or an Archive running
    const int mark = count < 0 ? 0 : LoweredMark(count);
    // A card never listed comes first: its recordings are in no list until Scan files reads them. The archive's news
    // waits for a later look.
    if (UnseenCard()) {
        if (Free()) {
            Tell(kUnseenCard);
            MarkUnseenCardTold();
        }
        return;
    }
    if (count >= 0 && archive_rules::Due(count, mark) && Free()) {
        Tell(kArchiveOlder);
        KeepArchiveToldMark(archive_rules::Reached(count));
    }
}

}  // namespace folloup::archive_news
