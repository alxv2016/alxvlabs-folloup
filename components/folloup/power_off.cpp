#include "power_off.h"

#include "app_hooks.h"
#include "esp_log.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "model.h"
#include "router/router.h"
#include "widgets/widgets.h"

namespace folloup::power_off {
namespace {

constexpr const char *kTag = "folloup_power";

// The earlier firmware's words (`overlay_runtime.cpp`), the action "Ok" by the person's word (FOLLOUP_UI_PORT §19).
constexpr const char *kTitle = "Shut down device?";
constexpr const char *kMessage = "Your device will power off. Do you want to continue?";
constexpr const char *kAction = "Ok";  // ux-exception: the person's word, FOLLOUP_UI_PORT §19

const Leaving *s_leaving = nullptr;
lv_obj_t *s_ok = nullptr;  // "Shut down device?"'s Ok while it stands: the open dialog is ours only while this is set
bool s_going = false;      // Ok was chosen: the board is leaving, and nothing opens again

void Leave()
{
    if (s_leaving != nullptr && s_leaving->leave != nullptr) {
        s_leaving->leave();
    }
}

// Whether the open dialog is "Shut down device?". One closed under a deleted screen never answers, so the Ok kept is forgotten
// when it is deleted, however that happens; a later dialog's button at the same address is then never read as ours.
bool Asking()
{
    return s_ok != nullptr && widgets::DialogOpen();
}

void OnOkDeleted(lv_event_t *) { s_ok = nullptr; }

// Ok: every press is dropped from now on, and the bar takes its power mark in the partial refresh that closes the dialog, so the
// glass the board leaves says it is off; the leaving follows once that frame is whole on the glass.
void OnAnswered(bool accepted, void *)
{
    s_ok = nullptr;
    if (!accepted) {
        return;
    }
    ESP_LOGW(kTag, "shut down chosen");
    s_going = true;
    lvgl_display::HoldInput(true);
    MarkPoweringOff(true);
    widgets::SetStatusBars(Status());
    lvgl_display::AfterNextFrame(Leave);
}

void RunOpen(void *) { Open(); }

void Hook() { lvgl_display::SetUpOkChordHandler(OnChord); }

}  // namespace

void Install()
{
    app_hooks::OnBoot(app_hooks::Phase::kReady, Hook);
}

void SetLeaving(const Leaving *leaving)
{
    s_leaving = leaving;
}

void OnChord() { lv_async_call(RunOpen, nullptr); }

void Open()
{
    if (s_going) {
        return;
    }
    if (s_leaving != nullptr && s_leaving->busy != nullptr && s_leaving->busy()) {
        ESP_LOGI(kTag, "chord ignored: the card is being written");
        return;
    }
    if (Asking()) {
        // The chord again over its own dialog: its UP press has moved the ring, which goes back to Cancel, where it opened.
        router::Focus(lv_group_get_obj_by_index(lvgl_display::Group(), 0));
        ESP_LOGI(kTag, "chord ignored: the dialog is open; the ring back on Cancel");
        return;
    }
    if (widgets::DialogOpen() || widgets::KeyboardOpen()) {
        ESP_LOGI(kTag, "chord ignored: a dialog or the keyboard is open");
        return;
    }
    ESP_LOGW(kTag, "chord: UP held while OK pressed");
    widgets::DialogConfig dialog{};
    dialog.title = kTitle;
    dialog.message = kMessage;
    dialog.action = kAction;
    dialog.destructive = true;  // opens on Cancel: the chord is a held key, easy to make by accident
    dialog.done = OnAnswered;
    widgets::OpenDialog(dialog);
    s_ok = widgets::DialogOpen() ? lv_group_get_obj_by_index(lvgl_display::Group(), 1) : nullptr;
    if (s_ok != nullptr) {
        lv_obj_add_event_cb(s_ok, OnOkDeleted, LV_EVENT_DELETE, nullptr);
    }
}

void Failed()
{
    ESP_LOGE(kTag, "power-off failed: the keys back, the power mark cleared");
    s_going = false;
    MarkPoweringOff(false);
    widgets::SetStatusBars(Status());  // the next refresh wakes the panel from its sleep
    lvgl_display::HoldInput(false);
}

}  // namespace folloup::power_off
