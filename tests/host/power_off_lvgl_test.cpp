// Host test of power-off (components/folloup/power_off.cpp) on LVGL's real objects, the real widgets, the real router and the kit's Dialog and
// actions sheet, on the computer with no board: the chord opens "Shut down device?" with the earlier firmware's words, Cancel and Ok, the ring on
// Cancel; Cancel leaves nothing behind; Ok puts the power mark into the bar's status and leaves once its frame is on the glass, once; and the chord
// does nothing while the card is being written, a dialog or the keyboard is open, and opens over an actions sheet (FOLLOUP_UI_PORT §19).
// host-sources: components/ui/ui.cpp components/ui/line_box.cpp components/ui/keyline.cpp components/ui/fonts/bitcount/*.c components/widgets/marks/*.c components/widgets/src/*.cpp components/widgets/src/internal/*.cpp components/router/router.cpp components/router/overlays.cpp components/router/focus.cpp components/router/touch.cpp components/router/routes.cpp components/router/screen.cpp components/router/status.cpp components/app_hooks/app_hooks.cpp components/folloup/mock_model.cpp components/folloup/power_off.cpp
// Build and run: bash tests/host/run.sh power_off

#include <cstdio>
#include <string>

#include "app_hooks.h"
#include "../../components/folloup/mock_model.h"
#include "../../components/folloup/power_off.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/widgets.h"

namespace po = folloup::power_off;

// --- The stand-ins for lvgl_display's side ----------------------------------------------------------------------------------------

namespace {
lv_indev_t *s_keys = nullptr;
lv_group_t *s_bound = nullptr;
uint32_t s_ms = 0;
void (*s_chord)() = nullptr;
void (*s_after_frame)() = nullptr;
int s_after_frame_calls = 0;
}  // namespace

namespace lvgl_display {
lv_group_t *Group() { return s_bound; }
void SetGroup(lv_group_t *group)
{
    s_bound = group;
    lv_indev_set_group(s_keys, group);
    lv_group_set_default(group);
}
void ClearGroup()
{
    lv_group_set_editing(s_bound, false);
    lv_group_remove_all_objs(s_bound);
}
void SetKeyReadHook(void (*)(lv_indev_t *, lv_indev_data_t *)) {}
void SetTouchReadHook(void (*)(lv_indev_t *, lv_indev_data_t *)) {}
void SetPartialCounting(PartialCounting) {}
void NoteTyping() {}
void RequestFull() {}
void PlayCue(Cue) {}
void SetUpOkChordHandler(void (*chord)()) { s_chord = chord; }
bool s_held = false;
void HoldInput(bool held) { s_held = held; }
void AfterNextFrame(void (*run)())
{
    s_after_frame = run;
    ++s_after_frame_calls;
}
}  // namespace lvgl_display

namespace {

constexpr int kW = 480, kH = 800;
uint8_t s_l8[kW * kH];
int s_failures = 0, s_checks = 0;

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}

void Flush(lv_display_t *display, const lv_area_t *, uint8_t *) { lv_display_flush_ready(display); }
uint32_t Ticks() { return s_ms; }

void Settle()
{
    for (int i = 0; i < 8; ++i) {
        s_ms += 20;
        lv_timer_handler();
    }
}

// The device's side, as the live model sets it: the card's writing, and how many times the board left.
bool s_busy = false;
int s_left = 0;
bool Busy() { return s_busy; }
void Left() { ++s_left; }
constexpr po::Leaving kLeaving = {Busy, Left};

lv_obj_t *Stop(uint32_t k) { return lv_group_get_obj_by_index(s_bound, k); }

// The words of a button: its one label.
std::string Words(lv_obj_t *button)
{
    for (uint32_t i = 0; i < lv_obj_get_child_count(button); ++i) {
        lv_obj_t *child = lv_obj_get_child(button, static_cast<int32_t>(i));
        if (lv_obj_check_type(child, &lv_label_class)) {
            return lv_label_get_text(child);
        }
    }
    return "";
}

// Whether a label reading `text` stands anywhere under `obj`.
bool Shows(lv_obj_t *obj, const std::string &text)
{
    if (lv_obj_check_type(obj, &lv_label_class) && text == lv_label_get_text(obj)) {
        return true;
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(obj); ++i) {
        if (Shows(lv_obj_get_child(obj, static_cast<int32_t>(i)), text)) {
            return true;
        }
    }
    return false;
}

void Click(lv_obj_t *obj)
{
    lv_obj_send_event(obj, LV_EVENT_CLICKED, nullptr);
    Settle();
}

std::unique_ptr<router::Screen> Blank()
{
    return router::MakeScreen([](lv_obj_t *root, lv_group_t *, void *) { ui::StyleScreen(root); });
}

// --- The checks ----------------------------------------------------------------------------------------------------------------------

void TestChordOpens()
{
    Check(s_chord != nullptr, "kReady registers the chord's handler");
    s_chord();
    Check(!widgets::DialogOpen(), "the chord builds nothing in the read: it is deferred");
    Settle();
    Check(widgets::DialogOpen(), "the chord opens the dialog on LVGL's next pass");
    lv_obj_t *top = lv_layer_top();
    Check(Shows(top, "Shut down device?") || Shows(lv_screen_active(), "Shut down device?"), "titled \"Shut down device?\"");
    Check(Shows(top, "Your device will power off. Do you want to continue?") ||
              Shows(lv_screen_active(), "Your device will power off. Do you want to continue?"),
          "with the earlier firmware's message");
    Check(Words(Stop(0)) == "Cancel" && Words(Stop(1)) == "Ok" && lv_group_get_obj_count(s_bound) == 2, "Cancel then Ok, the only stops");
    Check(lv_group_get_focused(s_bound) == Stop(0), "the ring starts on Cancel");
    lv_group_focus_obj(Stop(1));  // the chord again: its UP press moves the ring
    po::Open();
    Settle();
    Check(widgets::DialogOpen() && lv_group_get_focused(s_bound) == Stop(0) && Words(Stop(1)) == "Ok",
          "the chord again over its own dialog puts the ring back on Cancel, and opens no second");
}

void TestCancel()
{
    Click(Stop(0));
    Check(!widgets::DialogOpen() && s_after_frame_calls == 0 && s_left == 0, "Cancel closes it and leaves nothing behind");
    Check(!folloup::Status().powering_off, "and the bar has no power mark");
}

void TestBlocked()
{
    s_busy = true;
    po::Open();
    Check(!widgets::DialogOpen(), "the chord does nothing while the card is being written");
    s_busy = false;
    widgets::DialogConfig other{};
    other.title = "Other";
    other.message = "Another dialog.";
    other.action = "Go";
    widgets::OpenDialog(other);
    Settle();
    po::Open();
    Settle();
    Check(widgets::DialogOpen() && Words(Stop(1)) == "Go", "nor while another dialog is open: that one stays");
    widgets::CloseDialog();
    Settle();
    widgets::KeyboardConfig typing{};
    typing.title = "Device name";
    typing.max_length = 63;
    typing.action = "Save";
    typing.done = [](bool, void *) {};
    const widgets::Keyboard keyboard = widgets::OpenKeyboard(typing);
    Settle();
    po::Open();
    Settle();
    Check(keyboard.screen != nullptr && widgets::KeyboardOpen() && !widgets::DialogOpen(), "nor while the keyboard is open");
    lv_obj_send_event(lv_group_get_obj_by_index(s_bound, lv_group_get_obj_count(s_bound) - 2), LV_EVENT_CLICKED, nullptr);  // its Cancel
    Settle();
    Check(!widgets::KeyboardOpen(), "the keyboard's Cancel closes it");
    static const char *const kOptions[] = {"One", "Two"};
    widgets::ActionsSheet sheet{};
    sheet.title = "Sheet";
    sheet.options = kOptions;
    sheet.count = 2;
    Check(widgets::OpenActionsSheet(sheet), "an actions sheet opens");
    Settle();
    po::Open();
    Settle();
    Check(widgets::DialogOpen() && Words(Stop(1)) == "Ok", "the chord opens the dialog over an actions sheet");
    Click(Stop(0));
    Check(!widgets::DialogOpen() && widgets::SelectSheetOpen(), "and its Cancel gives the keys back to the sheet");
    widgets::CloseSelectSheet();
    Settle();
}

// "Shut down device?" deleted with no answer, as under a deleted screen: a later dialog is never read as ours.
void TestDeletedUnanswered()
{
    po::Open();
    Settle();
    lv_obj_t *catcher = Stop(1);
    while (lv_obj_get_parent(catcher) != nullptr && lv_obj_get_parent(catcher) != lv_layer_top() &&
           lv_obj_get_parent(catcher) != lv_screen_active()) {
        catcher = lv_obj_get_parent(catcher);
    }
    lv_obj_delete(catcher);  // the dialog's own delete closes its overlay and never calls done
    Settle();
    Check(!widgets::DialogOpen(), "the dialog deleted with no answer is gone");
    widgets::DialogConfig other{};
    other.title = "Other";
    other.message = "Another dialog.";
    other.action = "Go";
    widgets::OpenDialog(other);
    Settle();
    lv_group_focus_obj(Stop(1));
    po::Open();
    Settle();
    Check(widgets::DialogOpen() && Words(Stop(1)) == "Go" && lv_group_get_focused(s_bound) == Stop(1),
          "a later dialog is not ours: the chord leaves its ring where it was");
    widgets::CloseDialog();
    Settle();
}

void TestOk()
{
    po::Open();
    Settle();
    Click(Stop(1));
    Check(!widgets::DialogOpen(), "Ok closes the dialog");
    Check(lvgl_display::s_held, "and every press is dropped from Ok, before the frame");
    Check(folloup::Status().powering_off, "and the bar's status carries the power mark");
    Check(s_after_frame_calls == 1 && s_left == 0, "the board leaves only once that frame is on the glass");
    po::Open();
    Settle();
    Check(!widgets::DialogOpen() && s_after_frame_calls == 1, "the chord opens nothing once Ok was chosen");
    s_after_frame();
    Check(s_left == 1, "then it leaves, once");
    folloup::UseStatus(folloup::Bar::kB2);
    Check(folloup::Status().powering_off, "the mark stays whatever the bar is drawn from next");
}

// A leaving that fell through, the board still running: the earlier firmware's ShutdownTask gave the keys back and cleared its mark.
void TestFailed()
{
    po::Failed();
    Check(!lvgl_display::s_held && !folloup::Status().powering_off, "a leaving that fell through gives the keys back and clears the mark");
    po::Open();
    Settle();
    Check(widgets::DialogOpen() && Words(Stop(1)) == "Ok", "and the chord asks again");
    Click(Stop(0));
}

}  // namespace

int main()
{
    lv_init();
    constexpr size_t kPool = 60 * 1024, kPools = 64;
    alignas(16) static uint8_t heap[kPool * kPools];
    for (size_t i = 0; i < kPools; ++i) {
        if (lv_mem_add_pool(heap + i * kPool, kPool) == nullptr) {
            std::printf("power-off test: LVGL took no more memory\n");
            return 1;
        }
    }
    lv_tick_set_cb(Ticks);
    lv_display_t *display = lv_display_create(kW, kH);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_L8);
    lv_display_set_buffers(display, s_l8, nullptr, sizeof s_l8, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(display, Flush);
    lv_display_set_theme(display, nullptr);
    s_keys = lv_indev_create();
    lv_indev_set_type(s_keys, LV_INDEV_TYPE_KEYPAD);
    lv_indev_set_read_cb(s_keys, [](lv_indev_t *, lv_indev_data_t *data) { data->state = LV_INDEV_STATE_RELEASED; });
    s_bound = lv_group_create();
    lv_group_set_default(s_bound);
    lv_indev_set_group(s_keys, s_bound);
    if (ui::Start() != ESP_OK || router::Init() != ESP_OK) {
        std::printf("power-off test: ui or the router did not start\n");
        return 1;
    }
    po::Install();
    po::SetLeaving(&kLeaving);
    app_hooks::Seal();
    if (router::SetRoot(Blank()) != ESP_OK) {
        std::printf("power-off test: the root did not build\n");
        return 1;
    }
    Settle();
    app_hooks::RunBoot(app_hooks::Phase::kReady);
    TestChordOpens();
    TestCancel();
    TestBlocked();
    TestDeletedUnanswered();
    TestOk();
    TestFailed();
    std::printf("power-off: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
