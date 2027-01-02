// Host test of power-off (components/folloup/power_off.cpp) on LVGL's real objects, the real widgets, the real router and the kit's Dialog and
// actions sheet, on the computer with no board: the chord opens "Shut down device?" with the earlier firmware's words, Cancel and Ok, the ring on
// Cancel; Cancel leaves nothing behind; Ok puts the power mark into the bar's status and leaves once its frame is on the glass, once; and the chord
// does nothing while the card is being written, a dialog or the keyboard is open, and opens over an actions sheet (FOLLOUP_UI_PORT §19).
// The device's side is the live model's over the services' stand-ins (tests/host/stand_ins/world.h; FOLLOUP_UI_PORT §6, step 3b): the
// card's writing, the bar it draws, and the leaving — the panel put to sleep, then a board whose rail does not fall here, which falls
// through to power_off::Failed as on a board where it did not.
// host-sources: @tests/host/stand_ins/live.sources
// Build and run: bash tests/host/run.sh power_off

#include <cstdio>
#include <cstring>
#include <string>

#include "app_hooks.h"
#include "../../components/folloup/model.h"
#include "../../components/folloup/power_off.h"
#include "language/language.h"
#include "language/strings.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "stand_ins/glass_words.h"
#include "stand_ins/world.h"
#include "ui.h"
#include "widgets/widgets.h"

namespace po = folloup::power_off;

// --- The stand-ins for lvgl_display's side ----------------------------------------------------------------------------------------
// The chord's handler, the input hold and the wait for the next frame are world.cpp's (world::up_ok_chord, world::input_held,
// world::FrameWaiting and world::DrawFrame).

namespace {
lv_indev_t *s_keys = nullptr;
lv_group_t *s_bound = nullptr;
uint32_t s_ms = 0;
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

// One pass of LVGL's task, 20 ms on: what the services told lands, and the live model's leave timer (50 ms) does not yet fire.
void Pass()
{
    s_ms += 20;
    lv_timer_handler();
}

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

// The dialog in Chinese: the string table's words, whole (APP_ARCHITECTURE §13).
void TestChinese()
{
    language::Show(language::Language::kChinese);
    po::Open();
    Settle();
    Check(widgets::DialogOpen() && Words(Stop(0)) == static_cast<const char *>(tr::kCommonCancel) &&
              Words(Stop(1)) == static_cast<const char *>(tr::kCommonOk),
          "the dialog in Chinese: Cancel then Ok");
    const std::string faults = glass_words::Faults();
    Check(faults.empty(), "and whole" + faults);
    Click(Stop(0));
    language::Show(language::Language::kEnglish);
}

void TestChordOpens()
{
    Check(world::up_ok_chord != nullptr, "kReady registers the chord's handler");
    world::up_ok_chord();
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
    Check(!widgets::DialogOpen() && !world::FrameWaiting() && !world::input_held && world::panel_sleeps == 0,
          "Cancel closes it and leaves nothing behind");
    Check(!folloup::Status().powering_off, "and the bar has no power mark");
}

void TestBlocked()
{
    world::write_busy = true;
    po::Open();
    Check(!widgets::DialogOpen(), "the chord does nothing while the card is being written");
    world::write_busy = false;
    world::formatting = true;
    po::Open();
    Check(!widgets::DialogOpen(), "nor while the card is being formatted");
    world::formatting = false;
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
    Check(world::input_held, "and every press is dropped from Ok, before the frame");
    Check(folloup::Status().powering_off, "and the bar's status carries the power mark");
    Check(world::FrameWaiting() && world::panel_sleeps == 0, "the board leaves only once that frame is on the glass");
    po::Open();
    Settle();
    Check(!widgets::DialogOpen() && world::FrameWaiting() && world::panel_sleeps == 0, "the chord opens nothing once Ok was chosen");
    world::DrawFrame();
    Check(!world::FrameWaiting() && world::panel_sleeps == 0, "the frame on the glass starts the leaving, which waits for no write");
    // The bar drawn from the world's next state, B2's (9:05 AM, Wi-Fi off, no star, 15 %): the radio goes off as Settings' toggle
    // turns it, the station drops and Gemini's service hears the network go; and the status task reads the clock with the gauge. Its poll
    // ticks the bar as the minute turns, which a fresh run of the task (world::Poll) never sees, or at once when USB comes or goes: the
    // cable plugged in and pulled out, a poll each.
    folloup::SetWifi(false);
    world::wifi.connected = false;
    world::wifi.ssid.clear();
    world::WifiEvent(wifi_service::State::kDisconnected);
    world::GeminiEvent();
    world::now = world::At(2026, 11, 29, 9, 5);
    world::percent = 15;
    world::usb = true;
    world::Poll();
    world::usb = false;
    world::Poll();
    Pass();
    const widgets::DeviceStatus &bar = folloup::Status();
    Check(bar.clock != nullptr && std::strcmp(bar.clock, "9:05 AM") == 0 && bar.wifi == widgets::WifiState::kOff &&
              !bar.gemini_ready && bar.battery_percent == 15 && !bar.charging,
          "the bar is drawn from B2's state next");
    Check(bar.powering_off, "the mark stays whatever the bar is drawn from next");
    Settle();
    Check(world::panel_sleeps == 1, "then it leaves, once: the panel put to sleep");
}

// A leaving that fell through, the board still running: the earlier firmware's ShutdownTask gave the keys back and cleared its mark. The
// world's board returns from PowerOff and from deep sleep, as a board where the rail did not fall, so the live model's leaving ends in
// power_off::Failed.
void TestFailed()
{
    Check(!world::input_held && !folloup::Status().powering_off, "a leaving that fell through gives the keys back and clears the mark");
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
    // The feature registers power-off's chord, and the live model its boot steps and the leaving (world::Boot's Install); the board
    // comes up under B1's bar — 10:42 AM, the gauge at 82 % — joined, with Gemini's key checked.
    po::Install();
    world::Reset();
    world::clock_valid = true;
    world::now = world::At(2026, 11, 29, 10, 42);
    world::percent = 82;
    world::Boot();
    app_hooks::Seal();
    world::wifi.connected = true;
    world::wifi.ssid = "Home";
    world::WifiEvent(wifi_service::State::kConnected);
    world::gemini_ready = true;
    world::GeminiEvent();
    if (router::SetRoot(Blank()) != ESP_OK) {
        std::printf("power-off test: the root did not build\n");
        return 1;
    }
    Settle();
    const widgets::DeviceStatus &bar = folloup::Status();
    Check(bar.clock != nullptr && std::strcmp(bar.clock, "10:42 AM") == 0 && bar.wifi == widgets::WifiState::kConnected &&
              bar.gemini_ready && bar.battery_percent == 82 && !bar.powering_off,
          "the bar is B1's, from the live model");
    TestChordOpens();
    TestCancel();
    TestChinese();
    TestBlocked();
    TestDeletedUnanswered();
    TestOk();
    TestFailed();
    std::printf("power-off: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
