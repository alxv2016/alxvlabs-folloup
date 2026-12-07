// Host test of holding OK and of OK on a control open for editing, on LVGL's real keypad, groups and objects, the router's real
// screen and overlay stacks and the real range slider and dialog, on the computer with no board (DESIGN → Focus and input). The
// buttons' read below is input.cpp's for OK: OK reaches LVGL, as a press and a release, only at its release, and only when
// key_rules.h's OkHold (EndsAt) says no hold ends there and OkGate admits it — so holding OK for a second gives LVGL nothing but the hold's
// two handlers, which begin and end a recording (counted and ordered below), and the router has no
// link of a hold's to answer it (router_internal.h): a control open for editing stays open with its value, an overlay stays open,
// and the screen stays on top at every depth. OK on an editable control (components/widgets/src/internal/base.h) opens it for
// editing and closes it again, keeping what was done; a move of the focus closes it; and opening sends the control no event of
// the widgets' own — there is no cancel, so nothing keeps a value to put back.
// run.sh builds LVGL's sources from managed_components once, into build/host/lvgl, and the sources named below, against stand-ins
// for the ESP-IDF headers (tests/host/stubs).
// host-sources: components/ui/ui.cpp components/ui/line_box.cpp components/ui/keyline.cpp components/ui/fonts/bitcount/*.c components/widgets/marks/*.c components/widgets/src/*.cpp components/widgets/src/internal/*.cpp components/router/router.cpp components/router/overlays.cpp components/router/focus.cpp components/router/touch.cpp components/router/routes.cpp components/router/screen.cpp components/router/status.cpp
// Build and run: bash tests/host/run.sh ok_hold

#include <cstdio>
#include <deque>
#include <memory>
#include <string>

#include "internal/base.h"
#include "key_rules.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/widgets.h"

#include "../../components/router/router_internal.h"

// --- The stand-ins for lvgl_display's side ------------------------------------------------------------------------------------

namespace {
lv_indev_t *s_keys = nullptr;
lv_group_t *s_bound = nullptr;
uint32_t s_ms = 0;
int64_t s_frame_end_us = 0;  // when the last frame was flushed: the glass's LastRefreshEndUs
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
void (*s_key_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
void (*s_touch_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
void SetKeyReadHook(void (*hook)(lv_indev_t *, lv_indev_data_t *)) { s_key_hook = hook; }
void SetTouchReadHook(void (*hook)(lv_indev_t *, lv_indev_data_t *)) { s_touch_hook = hook; }
void SetPartialCounting(PartialCounting) {}
void NoteTyping() {}
void RequestFull() {}
void PlayCue(Cue) {}
}  // namespace lvgl_display

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const char *what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what);
    }
}

int64_t NowUs() { return int64_t{s_ms} * 1000; }

void Flush(lv_display_t *display, const lv_area_t *, uint8_t *)
{
    s_frame_end_us = NowUs();
    lv_display_flush_ready(display);
}

uint32_t Ticks() { return s_ms; }

void Wait(uint32_t ms)
{
    s_ms += ms;
    lv_timer_handler();
}

// --- The buttons, read as input.cpp reads them ---------------------------------------------------------------------------------

struct KeyRead {
    uint32_t key;
    bool pressed;
};
std::deque<KeyRead> s_reads;  // what LVGL is given, one a read
uint32_t s_last_key = LV_KEY_ENTER;
lvgl_display::OkHold s_hold;
lvgl_display::OkGate s_gate;
bool s_ok_down = false;
int64_t s_ok_since = 0;
// The hold's two handlers, as input.cpp calls them, in the order they ran: 'b' for the start, 'e' for the end.
std::string s_hold_calls;

// One keypad read: the OK gate and the hold as input.cpp's ReadKeysNow keeps them, then the next queued key, handed to the
// router's read hook as lvgl_display does.
void ReadKeys(lv_indev_t *indev, lv_indev_data_t *data)
{
    s_gate.Update(s_frame_end_us, NowUs());
    if (s_hold.WhileDown(s_ok_down, s_ok_since, NowUs())) {
        s_hold_calls += 'b';  // input.cpp's TakeOkHold: the hold is taken while OK is down, and begins
    }
    bool pressed = false;
    if (!s_reads.empty()) {
        s_last_key = s_reads.front().key;
        pressed = s_reads.front().pressed;
        s_reads.pop_front();
        if (s_last_key == LV_KEY_ENTER && !pressed) {
            s_gate.Sent(NowUs());
        }
    }
    data->key = s_last_key;
    data->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    if (lvgl_display::s_key_hook != nullptr) {
        lvgl_display::s_key_hook(indev, data);
    }
}

void ReadAll()
{
    do {
        lv_indev_read(s_keys);
    } while (!s_reads.empty());
    Wait(0);
}

// OK's release, as input.cpp's TakeKeyEvent takes it: the hold's ending first, which begins the hold too when LVGL never saw it begin; a release that
// ends no hold goes through the OK gate and presses.
void EndOk()
{
    s_ok_down = false;
    const lvgl_display::OkHold::Ending hold = s_hold.EndsAt(s_ok_since, NowUs());
    if (hold.ended) {
        if (hold.began_here) {
            s_hold_calls += 'b';
        }
        s_hold_calls += 'e';
    } else if (s_gate.Admits(s_ok_since)) {
        s_reads.push_back({LV_KEY_ENTER, true});
        s_reads.push_back({LV_KEY_ENTER, false});
    }
}

// OK down for `ms`, read every 10 ms as the watcher polls; at its release LVGL gets a press only if it is no hold. Then long
// enough for the OK gate to open again, so the next OK is never a second one.
void OkFor(uint32_t ms)
{
    s_ok_down = true;
    s_ok_since = NowUs();
    for (uint32_t t = 0; t < ms; t += 10) {
        Wait(10);
        ReadAll();
    }
    EndOk();
    ReadAll();
    Wait(lvgl_display::kOkNoFrameUs / 1000 + 50);
    ReadAll();
}

void Ok() { OkFor(80); }
void HoldOk() { OkFor(1500); }

bool Editing() { return s_bound != nullptr && lv_group_get_editing(s_bound); }

// UP or DOWN, pressed and released: they never wait on the OK gate. While a control is open for editing they are its own keys,
// as input.cpp's KeyFor maps them.
void Press(uint32_t key)
{
    if (Editing()) {
        key = key == LV_KEY_PREV ? static_cast<uint32_t>(LV_KEY_UP) : static_cast<uint32_t>(LV_KEY_DOWN);
    }
    s_reads.push_back({key, true});
    s_reads.push_back({key, false});
    ReadAll();
}

// --- A screen with a range slider and a button ----------------------------------------------------------------------------

struct Page {
    lv_obj_t *root = nullptr;
    widgets::RangeSlider slider{};
    lv_obj_t *button = nullptr;
};
Page s_page;

class Probe final : public router::Screen {
public:
    void OnCreate(lv_obj_t *root, lv_group_t *) override
    {
        ui::StyleScreen(root);
        lv_obj_set_flex_flow(root, LV_FLEX_FLOW_COLUMN);
        s_page.root = root;
        s_page.slider = widgets::MakeRangeSlider(root, 0, 100, 10, 50, "%");
        s_page.button = widgets::MakeButton(root, "Save", widgets::ButtonVariant::kAction);
    }
};

// Every event code a control hears beyond LVGL's own — one the widgets registered: there must be none.
int s_own_events = 0;
void CountOwnEvents(lv_event_t *e)
{
    if (lv_event_get_code(e) >= LV_EVENT_LAST && lv_event_get_code(e) < LV_EVENT_PREPROCESS) {
        ++s_own_events;
    }
}

// --- The tests --------------------------------------------------------------------------------------------------------------

void TestOkOpensAndClosesEditing()
{
    Ok();  // the screen opened with no ring: the first OK only rings
    Check(lv_group_get_focused(s_bound) == s_page.slider.root && !Editing(), "the first OK rings the slider and opens nothing");
    Check(router::detail::KeysWereLast(), "a key read is the buttons' input");
    lv_obj_add_event_cb(s_page.slider.root, CountOwnEvents, LV_EVENT_ALL, nullptr);
    Ok();
    Check(Editing(), "OK on the slider opens it for editing");
    Check(s_own_events == 0, "and sends it no event of the widgets' own: there is no cancel, so nothing keeps a value to put back");
    Press(LV_KEY_PREV);
    Check(widgets::RangeSliderValue(s_page.slider) == 60, "UP, open for editing, steps the slider");
    Ok();
    Check(!Editing() && widgets::RangeSliderValue(s_page.slider) == 60, "OK again closes it, keeping what was done");
    Ok();
    Check(Editing(), "OK opens it again");
    lv_group_focus_obj(s_page.button);
    Check(!Editing() && widgets::RangeSliderValue(s_page.slider) == 60, "a move of the focus closes it, keeping its value");
    lv_group_focus_obj(s_page.slider.root);
}

void TestHoldPutsNothingBack()
{
    Ok();
    Check(Editing(), "the slider is open for editing");
    Press(LV_KEY_PREV);
    Press(LV_KEY_PREV);
    HoldOk();
    Check(Editing(), "holding OK leaves the slider open for editing: a hold is no OK");
    Check(widgets::RangeSliderValue(s_page.slider) == 80, "and puts no value back");
    Check(s_own_events == 0, "the slider hears no event of the widgets' own");
    Ok();
    Check(!Editing() && widgets::RangeSliderValue(s_page.slider) == 80, "a short OK after the hold still closes it");
}

void TestHoldNeverGoesBack()
{
    router::Screen *home = router::detail::TopScreen();
    Check(home != nullptr && router::Depth() == 1, "home is the one screen on the stack");
    HoldOk();
    Check(router::detail::TopScreen() == home && router::Depth() == 1, "holding OK at home does nothing");

    router::Push(std::make_unique<Probe>());
    Wait(10);
    router::Screen *top = router::detail::TopScreen();
    Check(top != nullptr && top != home && router::Depth() == 2, "a pushed screen is on top");
    HoldOk();
    Check(router::detail::TopScreen() == top && router::Depth() == 2, "holding OK on it never goes back: the screen stays");
}

// The hold's two handlers, in the order input.cpp calls them.
void TestHoldHandlers()
{
    s_hold_calls.clear();
    HoldOk();
    Check(s_hold_calls == "be", "a hold the read saw begin calls its start once, then its end once");
    s_hold_calls.clear();
    Ok();
    Check(s_hold_calls.empty(), "a short OK calls neither");
    // A hold LVGL first sees at its release — the read never saw OK down for a second: the release begins it, then ends it.
    s_ok_since = NowUs();
    Wait(1200);
    EndOk();
    ReadAll();
    Check(s_hold_calls == "be", "a hold LVGL first sees at its release calls its start, then its end");
    s_hold_calls.clear();
    Wait(lvgl_display::kOkNoFrameUs / 1000 + 50);
    Ok();
    Check(s_hold_calls.empty(), "and the next short OK calls neither");
}

int s_answers = 0;

void TestHoldLeavesTheOverlayOpen()
{
    widgets::DialogConfig config{};
    config.title = "Delete this note?";
    config.message = "It goes from the device.";
    config.action = "Delete";
    config.destructive = true;
    config.done = [](bool, void *) { ++s_answers; };
    widgets::OpenDialog(config);
    Check(router::OverlayOpen() && widgets::DialogOpen(), "the dialog is an open overlay");
    lv_group_t *dialog = s_bound;
    HoldOk();
    Check(router::OverlayOpen() && widgets::DialogOpen() && s_bound == dialog, "holding OK leaves the dialog open, with the buttons");
    Check(s_answers == 0, "and answers nothing: its way out is its Cancel, on the glass");
    if (!widgets::DialogOpen()) {
        return;  // a hold that closed it: the checks above say so
    }
    if (!lv_obj_has_state(lv_group_get_focused(s_bound), LV_STATE_FOCUS_KEY)) {
        Ok();  // a dialog with no ring: the first OK only rings Cancel
    }
    Ok();
    Check(!router::OverlayOpen() && s_answers == 1, "OK on Cancel closes it, answering once");
}

}  // namespace

int main()
{
    lv_init();
    lv_tick_set_cb(Ticks);
    lv_display_t *display = lv_display_create(480, 800);
    static uint8_t buffer[480 * 800];
    lv_display_set_color_format(display, LV_COLOR_FORMAT_L8);
    lv_display_set_buffers(display, buffer, nullptr, sizeof buffer, LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display, Flush);
    lv_display_set_theme(display, nullptr);
    // The buttons: a keypad read only when a test reads it, with LVGL's own long press and repeat off, as input.cpp sets them.
    s_keys = lv_indev_create();
    lv_indev_set_type(s_keys, LV_INDEV_TYPE_KEYPAD);
    lv_indev_set_read_cb(s_keys, ReadKeys);
    lv_indev_set_mode(s_keys, LV_INDEV_MODE_EVENT);
    lv_indev_set_long_press_time(s_keys, UINT16_MAX);
    lv_indev_set_long_press_repeat_time(s_keys, UINT16_MAX);
    if (ui::Start() != ESP_OK) {
        std::printf("ui::Start failed\n");
        return 1;
    }
    router::Init();
    router::SetRoot(std::make_unique<Probe>());
    TestOkOpensAndClosesEditing();
    TestHoldPutsNothingBack();
    TestHoldNeverGoesBack();
    TestHoldHandlers();
    TestHoldLeavesTheOverlayOpen();
    std::printf("holding OK on LVGL: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
