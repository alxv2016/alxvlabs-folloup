#include "language_change.h"

#include "esp_log.h"
#include "language/language.h"
#include "language/strings.h"
#include "lock_screen.h"
#include "model.h"
#include "router/router.h"
#include "widgets/toast.h"

namespace folloup::language_change {
namespace {

constexpr const char *kTag = "folloup_language";

// A redraw that is held is asked again this often: no hook tells that an overlay closed or a wait ended.
constexpr uint32_t kHeldMs = 100;

// The list's two rows. Each language is named in its own words, so they read the same in both.
const char *s_names[language::kLanguageCount] = {};

lv_timer_t *s_timer = nullptr;  // only while a redraw is due
bool s_owed = false;            // the lock screen changed, and the screens under it are still to be built again
bool s_refused = false;         // the router refused the last rebuild: logged once, and asked again

// The lock screen is an overlay and holds nothing: it is drawn at once, and the rest as it is unlocked.
bool Held()
{
    return router::OverlayCount() > (lock_screen::Locked() ? 1u : 0u) || Record().phase != RecordPhase::kIdle ||
           NothingResponds() || (widgets::ToastShowing() && !widgets::ToastWaiting());
}

void Stop()
{
    if (s_timer != nullptr) {
        lv_timer_delete(s_timer);
        s_timer = nullptr;
    }
}

// The lock screen is leaving the glass: the screens under it are built again before the unlock's frame.
void OnLockLeft(lv_event_t *)
{
    Apply();
}

// On LVGL's task, from the timer: never inside an event of an object the redraw would delete.
void Step(lv_timer_t *)
{
    if (language::Chosen() == language::Shown() && !s_owed) {
        Stop();
        return;
    }
    if (Held()) {
        return;
    }
    language::Show(language::Chosen());
    if (lock_screen::Locked()) {
        s_owed = true;
        lock_screen::Apply();
        lv_obj_t *locked = lv_screen_active();
        lv_obj_remove_event_cb(locked, OnLockLeft);
        lv_obj_add_event_cb(locked, OnLockLeft, LV_EVENT_SCREEN_UNLOADED, nullptr);
        Stop();
        return;
    }
    const esp_err_t err = router::Rebuild();
    if (err != ESP_OK) {
        if (!s_refused) {
            ESP_LOGW(kTag, "the screens were not built again: %s", esp_err_to_name(err));
        }
        s_refused = true;
        s_owed = true;  // the words are already in the new language
        return;
    }
    s_refused = false;
    s_owed = false;
    Stop();
}

}  // namespace

widgets::Dropdown *MakeField(lv_obj_t *parent, widgets::DropdownName where)
{
    s_names[static_cast<int>(language::Language::kEnglish)] = tr::kLanguageEnglish;
    s_names[static_cast<int>(language::Language::kChinese)] = tr::kLanguageChinese;
    return widgets::MakeDropdown(parent, tr::kLanguageLabel, s_names, language::kLanguageCount,
                                 static_cast<int>(language::Shown()), where);
}

bool Picked(widgets::Dropdown *field, int32_t lowest_top)
{
    // NVS is written here, on LVGL's task, whose stack is in internal RAM, as Mic's and Wake word's switches are kept.
    if (!language::Choose(static_cast<language::Language>(widgets::DropdownSelected(field)))) {
        widgets::SetDropdownSelected(field, static_cast<int>(language::Shown()));
        // Raised by the field: OK on it again opens the list.
        widgets::ShowToast(lv_obj_get_screen(field->field), widgets::ToastKind::kError, tr::kLanguageChangeFailed,
                           lowest_top, field->field);
        return false;
    }
    if (widgets::ToastSays(tr::kLanguageChangeFailed)) {
        widgets::ClearToast();  // no longer true
    }
    Apply();
    return true;
}

void Apply()
{
    if (language::Chosen() == language::Shown() && !s_owed) {
        return;
    }
    if (s_timer == nullptr) {
        s_timer = lv_timer_create(Step, kHeldMs, nullptr);
    }
    if (s_timer != nullptr) {
        lv_timer_ready(s_timer);  // this pass, before the frame: the list's closing and the new words are one refresh
    }
}

}  // namespace folloup::language_change
