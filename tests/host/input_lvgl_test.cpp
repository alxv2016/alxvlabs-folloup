// input.cpp as the board runs it — the watcher's task, its queues and LVGL's two reads — with the pins, the panel, the
// clock and the frame's end stood in: a press begun before DropStalePresses' change was on the glass reaches nothing,
// however long it waited to be read (FOLLOUP_UI_PORT §19, Scan files; DESIGN → Focus and input).
//
// host-sources: components/lvgl_display/input.cpp

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <utility>
#include <vector>

#include "../../components/lvgl_display/lvgl_display_priv.h"
#include "board_config.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "gt911.h"
#include "key_rules.h"
#include "lvgl.h"
#include "lvgl_display.h"

namespace {

namespace bc = board_config;

int s_checks = 0, s_failures = 0;
void Check(bool ok, const char *what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what);
    }
}

// --- What the board would give ----------------------------------------------------------------------------------

bool s_up = false, s_down = false, s_ok = false;  // the three buttons, held
int64_t s_frame_end_us = 0;                       // when the last frame or scan ended
bool s_busy = false;                              // a V1.0's scans still driving the glass

struct Queue {
    size_t item = 0;
    std::deque<std::vector<uint8_t>> items;
};
constexpr size_t kDepth = 32;
std::deque<Queue> s_queues;  // a deque: a handle stays good as more are made

std::vector<uint8_t> Copy(const Queue &q, const void *item)
{
    const auto *bytes = static_cast<const uint8_t *>(item);
    return std::vector<uint8_t>(bytes, bytes + q.item);
}

void (*s_watcher)(void *) = nullptr;

struct StepsDone {};
std::vector<std::function<void()>> s_steps;
size_t s_step = 0;

void OnDelay(TickType_t)
{
    if (s_step == s_steps.size()) {
        throw StepsDone{};
    }
    s_steps[s_step++]();
}

// The watcher runs, one poll between two steps, until the steps are done.
void Run(std::vector<std::function<void()>> steps)
{
    s_steps = std::move(steps);
    s_step = 0;
    try {
        s_watcher(nullptr);
    } catch (const StepsDone &) {
    }
}

// --- LVGL's side ------------------------------------------------------------------------------------------------

lv_indev_t *s_keys = nullptr, *s_touch = nullptr;
lv_obj_t *s_first = nullptr, *s_second = nullptr;
int s_clicks = 0, s_touch_presses = 0;

void OnClicked(lv_event_t *) { ++s_clicks; }
void SeeTouch(lv_indev_t *, lv_indev_data_t *data)
{
    s_touch_presses += data->state == LV_INDEV_STATE_PRESSED;
}

void Read() { lv_indev_read(s_keys); }
void ReadFinger() { lv_indev_read(s_touch); }
void Later(int ms) { host_stub::g_now_us += static_cast<int64_t>(ms) * 1000; }
void Mark() { lvgl_display::DropStalePresses(); }
void FrameEnds()
{
    Later(5);
    s_frame_end_us = host_stub::g_now_us;
    Later(5);
}

// A finger on the middle of a button, in the panel's own coordinates (input.cpp's mapping, turned round).
void FingerDown(lv_obj_t *button = nullptr)
{
    lv_area_t at{};
    lv_obj_get_coords(button != nullptr ? button : s_first, &at);
    const int x = (at.x1 + at.x2) / 2, y = (at.y1 + at.y2) / 2;
    host_stub::g_touch_point.x = static_cast<uint16_t>(x * bc::kPanelWidth / (bc::kScreenWidth - 1));
    const int up = y * bc::kPanelHeight / (bc::kScreenHeight - 1);  // the panel's y runs the other way
    host_stub::g_touch_point.y = static_cast<uint16_t>(bc::kPanelHeight - up);
    host_stub::g_touch_down = true;
}
void FingerUp() { host_stub::g_touch_down = false; }

// Every case starts at rest: nothing held, the last frame on the glass, the ring on the first button.
void Rest()
{
    lvgl_display::HoldInput(false);
    s_up = s_down = s_ok = false;
    s_busy = false;
    host_stub::g_touch_down = false;
    Later(1000);
    FrameEnds();
    Run({[] {}, [] { Read(); ReadFinger(); }, [] { Later(1000); Read(); ReadFinger(); }});
    FrameEnds();
    lv_group_focus_obj(s_first);
    s_clicks = 0;
    s_touch_presses = 0;
}

// --- OK ---------------------------------------------------------------------------------------------------------

void TestOkBeforeTheChange()
{
    Rest();
    Run({[] { s_ok = true; }, [] { Later(50); s_ok = false; }, [] { Read(); }});
    Check(s_clicks == 1, "OK pressed and read with nothing changing: a press");

    Rest();
    Run({[] { s_ok = true; }, [] { Later(50); s_ok = false; }, [] { Later(10); Mark(); }, [] { Read(); }});
    Check(s_clicks == 0, "OK still in the watcher's queue as the change is drawn: nothing");
    Run({[] { FrameEnds(); Read(); }, [] { Read(); }});
    Check(s_clicks == 0, "nor once its frame is whole");

    Rest();
    Run({[] { s_ok = true; }, [] { Read(); Later(30); Mark(); FrameEnds(); }, [] { Later(20); s_ok = false; },
         [] { Read(); }});
    Check(s_clicks == 0, "OK down before the change and up after its frame: nothing, by when it began");

    Run({[] { s_ok = true; }, [] { Later(50); s_ok = false; }, [] { Read(); }});
    Check(s_clicks == 1, "the next fresh press presses as ever");
}

void TestOkWhileTheChangeIsDrawn()
{
    Rest();
    Run({[] { Mark(); Later(10); s_ok = true; }, [] { Later(50); s_ok = false; }, [] { Read(); }});
    Check(s_clicks == 0, "OK pressed before the change's frame is whole: nothing");
    Run({[] { FrameEnds(); Read(); s_ok = true; }, [] { Later(50); s_ok = false; }, [] { Read(); }});
    Check(s_clicks == 1, "and once it is whole a press presses");

    Rest();
    Run({[] { Mark(); Later(10); s_busy = true; s_frame_end_us = host_stub::g_now_us; Later(10); s_ok = true; },
         [] { Later(50); s_ok = false; }, [] { Read(); }});
    Check(s_clicks == 0, "while a V1.0's scans still drive the glass: nothing");
    Run({[] { s_busy = false; FrameEnds(); Read(); s_ok = true; }, [] { Later(50); s_ok = false; }, [] { Read(); }});
    Check(s_clicks == 1, "their end opens it");

    Rest();
    Run({[] { Mark(); Later(200); Read(); s_ok = true; }, [] { Later(50); s_ok = false; }, [] { Read(); }});
    Check(s_clicks == 1, "a change that draws no frame holds OK back no longer than the OK gate would");
}

// OK waiting out the double-press window is judged by when it began too, however it comes to act.
void TestOkWaitingForAPair()
{
    lvgl_display::SetOkDoublePressHandlers([] { return true; }, [] {});
    Rest();
    Run({[] { s_ok = true; }, [] { Later(50); s_ok = false; }, [] { Read(); }, [] { Later(300); Read(); }});
    Check(s_clicks == 1, "with a pair possible, a single OK presses once the window runs out");

    Rest();
    Run({[] { s_ok = true; }, [] { Later(50); s_ok = false; }, [] { Read(); Later(10); Mark(); },
         [] { Later(300); Read(); }, [] { FrameEnds(); Read(); }});
    Check(s_clicks == 0, "one waiting as the change is drawn presses nothing");

    Rest();
    Run({[] { s_ok = true; }, [] { Later(50); s_ok = false; }, [] { Read(); Later(10); Mark(); s_down = true; },
         [] { Later(20); s_down = false; }, [] { Read(); }});
    Check(s_clicks == 0 && lv_group_get_focused(lvgl_display::Group()) == s_second,
          "nor one another key flushes, and that key still moves the ring");
    lvgl_display::SetOkDoublePressHandlers(nullptr, nullptr);
}

void TestUpAndDownPass()
{
    Rest();
    Run({[] { s_down = true; }, [] { Later(20); s_down = false; }, [] { Later(5); Mark(); }, [] { Read(); }});
    Check(lv_group_get_focused(lvgl_display::Group()) == s_second, "DOWN queued as the change is drawn moves the ring");
    Run({[] { s_up = true; }, [] { Later(20); s_up = false; }, [] { Read(); }});
    Check(lv_group_get_focused(lvgl_display::Group()) == s_first && s_clicks == 0, "and UP pressed meanwhile too");
}

// --- A finger ---------------------------------------------------------------------------------------------------

void TestTapBeforeTheChange()
{
    Rest();
    Run({[] { FingerDown(); }, [] { Later(50); FingerUp(); }, [] { ReadFinger(); }});
    Check(s_clicks == 1 && s_touch_presses == 1, "a tap with nothing changing: a press");

    Rest();
    Run({[] { FingerDown(); }, [] { Later(50); FingerUp(); }, [] { Later(10); Mark(); }, [] { ReadFinger(); }});
    Check(s_clicks == 0 && s_touch_presses == 0,
          "a tap still queued as the change is drawn: nothing, and no ring lost");

    Rest();
    Run({[] { FingerDown(); }, [] { ReadFinger(); Later(30); Mark(); }, [] { ReadFinger(); },
         [] { Later(20); FingerUp(); }, [] { FrameEnds(); ReadFinger(); }});
    Check(s_clicks == 0, "a finger LVGL already holds is lost at the change, never clicked");
    Run({[] { FingerDown(); }, [] { Later(50); FingerUp(); }, [] { ReadFinger(); }});
    Check(s_clicks == 1, "the next fresh tap presses");
}

void TestTapWhileTheChangeIsDrawn()
{
    Rest();
    Run({[] { Mark(); Later(10); FingerDown(); }, [] { Later(50); FingerUp(); }, [] { ReadFinger(); }});
    Check(s_clicks == 0 && s_touch_presses == 0, "a tap made before the change's frame is whole: nothing");
    Run({[] { FrameEnds(); ReadFinger(); FingerDown(); }, [] { Later(50); FingerUp(); }, [] { ReadFinger(); }});
    Check(s_clicks == 1, "and after it a tap presses");
}

// --- A hold on input, one control let through (Settings' Stop) -----------------------------------------------------

int s_began = 0, s_ended = 0, s_doubles = 0;

// Input held, the first button let through with its ring showing.
void HoldAllButFirst()
{
    lv_area_t at{};
    lv_obj_get_coords(s_first, &at);
    const lvgl_display::HeldControl stop{at.x1, at.y1, at.x2, at.y2, true};
    lvgl_display::HoldInput(true, &stop);
}

// The hold lifts with the control changing, as Scan files' outcome does both.
void TheOutcomeLands()
{
    lvgl_display::HoldInput(false);
    Mark();
}

void TestHeldTouch()
{
    Rest();
    HoldAllButFirst();
    Run({[] { FingerDown(s_second); }, [] { Later(50); FingerUp(); }, [] { ReadFinger(); ReadFinger(); }});
    Check(s_clicks == 0 && s_touch_presses == 0, "held: a tap outside the control's place reaches nothing");
    Run({[] { FingerDown(); }, [] { Later(50); FingerUp(); }, [] { ReadFinger(); }});
    Check(s_clicks == 1, "and a tap inside it presses");
}

void TestHeldKeys()
{
    Rest();
    HoldAllButFirst();
    Run({[] { s_ok = true; }, [] { Later(50); s_ok = false; }, [] { Read(); }});
    Check(s_clicks == 1, "held: OK on the ringed control presses");

    Rest();
    HoldAllButFirst();
    Run({[] { s_up = true; }, [] { Later(20); s_ok = true; }, [] { Later(50); s_ok = false; },
         [] { Later(20); s_up = false; }, [] { Read(); }});
    Check(s_clicks == 0, "OK with UP held never passes the hold");

    lvgl_display::SetOkDoublePressHandlers([] { return true; }, [] { ++s_doubles; });
    Rest();
    s_doubles = 0;
    HoldAllButFirst();
    Run({[] { s_ok = true; }, [] { Later(40); s_ok = false; }, [] { Read(); FrameEnds(); s_ok = true; },
         [] { Later(40); s_ok = false; }, [] { Read(); }});
    Check(s_doubles == 0 && s_clicks == 2, "two quick OKs on the control press it twice and never lock");
    lvgl_display::SetOkDoublePressHandlers(nullptr, nullptr);

    Rest();
    HoldAllButFirst();
    host_stub::g_task_delay = [](TickType_t ticks) { Later(static_cast<int>(ticks)); };
    lvgl_display::PressButton(lvgl_display::Button::kOk, false);
    host_stub::g_task_delay = OnDelay;
    Read();
    Check(s_clicks == 1, "a bench press reaches the ringed control under the hold, as a finger's OK does");
}

// A hold of OK begun on the control tells nothing once it has changed, and never an end without its beginning.
void TestHoldAcrossTheChange()
{
    lvgl_display::SetOkHoldHandlers([] { ++s_began; }, [] { ++s_ended; });
    const auto from_rest = [] {
        Rest();
        s_began = s_ended = 0;
        HoldAllButFirst();
    };
    from_rest();
    Run({[] { s_ok = true; }, [] { Later(100); Read(); TheOutcomeLands(); FrameEnds(); Read(); },
         [] { Later(1500); Read(); }, [] { s_ok = false; }, [] { Read(); }});
    Check(s_began == 0 && s_ended == 0 && s_clicks == 0,
          "reaching 1 s after the control changed: no hold begins or ends, and no press");

    from_rest();
    Run({[] { s_ok = true; }, [] { Later(100); Read(); TheOutcomeLands(); Later(1500); }, [] { s_ok = false; },
         [] { FrameEnds(); Read(); }});
    Check(s_began == 0 && s_ended == 0 && s_clicks == 0, "nor one LVGL first sees at its release");

    from_rest();
    Run({[] { s_ok = true; }, [] { Later(1100); Read(); TheOutcomeLands(); FrameEnds(); Read(); },
         [] { s_ok = false; }, [] { Read(); }});
    Check(s_began == 1 && s_ended == 1, "one told as begun before the change is still told as ended");

    from_rest();
    Run({[] { TheOutcomeLands(); FrameEnds(); Read(); s_ok = true; }, [] { Later(1100); Read(); },
         [] { s_ok = false; }, [] { Read(); }});
    Check(s_began == 1 && s_ended == 1 && s_clicks == 0, "a fresh hold after it records as ever");

    from_rest();
    Run({[] { TheOutcomeLands(); FrameEnds(); Read(); s_ok = true; }, [] { Later(1100); s_ok = false; },
         [] { Read(); }});
    Check(s_began == 1 && s_ended == 1, "and so does a fresh one LVGL first sees at its release");
    lvgl_display::SetOkHoldHandlers(nullptr, nullptr);
}

// Two OKs on the control, both releases read once it has changed: no lock, no press.
void TestDoubleAcrossTheChange()
{
    lvgl_display::SetOkDoublePressHandlers([] { return true; }, [] { ++s_doubles; });
    const auto two_oks = [](std::function<void()> then) {
        Run({[] { s_ok = true; }, [] { Later(40); s_ok = false; }, [] { Later(40); s_ok = true; },
             [] { Later(40); s_ok = false; }, then});
    };
    Rest();
    s_doubles = 0;
    HoldAllButFirst();
    two_oks([] { TheOutcomeLands(); Read(); });
    Run({[] { FrameEnds(); Read(); }, [] { Later(400); Read(); }});
    Check(s_doubles == 0 && s_clicks == 0, "a double press made on the control, read after it changed: nothing");

    Rest();
    HoldAllButFirst();
    two_oks([] { TheOutcomeLands(); FrameEnds(); Read(); });
    Check(s_doubles == 0 && s_clicks == 0, "nor read once the change's frame is whole");

    two_oks([] { Read(); });
    Check(s_doubles == 1 && s_clicks == 0, "a fresh double press after it locks as ever");
    lvgl_display::SetOkDoublePressHandlers(nullptr, nullptr);
}

// The watcher's two queues, of kDepth items each.
void StubQueues()
{
    host_stub::g_queue_create = [](UBaseType_t, UBaseType_t size) -> QueueHandle_t {
        s_queues.push_back({size, {}});
        return &s_queues.back();
    };
    host_stub::g_queue_send = [](QueueHandle_t h, const void *item) -> BaseType_t {
        auto *q = static_cast<Queue *>(h);
        if (q->items.size() >= kDepth) {
            return pdFALSE;
        }
        q->items.push_back(Copy(*q, item));
        return pdTRUE;
    };
    host_stub::g_queue_send_front = [](QueueHandle_t h, const void *item) -> BaseType_t {
        auto *q = static_cast<Queue *>(h);
        q->items.push_front(Copy(*q, item));
        return pdTRUE;
    };
    host_stub::g_queue_receive = [](QueueHandle_t h, void *item) -> BaseType_t {
        auto *q = static_cast<Queue *>(h);
        if (q->items.empty()) {
            return pdFALSE;
        }
        std::memcpy(item, q->items.front().data(), q->item);
        q->items.pop_front();
        return pdTRUE;
    };
    host_stub::g_queue_spaces = [](QueueHandle_t h) {
        return static_cast<UBaseType_t>(kDepth - static_cast<Queue *>(h)->items.size());
    };
    host_stub::g_queue_waiting = [](QueueHandle_t h) {
        return static_cast<UBaseType_t>(static_cast<Queue *>(h)->items.size());
    };
}

// The watcher's task and LVGL's two inputs, as StartInput makes them, over two buttons.
bool StartAll()
{
    lv_init();
    lv_tick_set_cb([] { return static_cast<uint32_t>(host_stub::g_now_us / 1000); });
    static uint8_t frame[bc::kScreenWidth * bc::kScreenHeight];
    lv_display_t *display = lv_display_create(bc::kScreenWidth, bc::kScreenHeight);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_L8);
    lv_display_set_buffers(display, frame, nullptr, sizeof frame, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(display, [](lv_display_t *d, const lv_area_t *, uint8_t *) { lv_display_flush_ready(d); });
    StubQueues();
    host_stub::g_task_create = [](void (*task)(void *), const char *, void *) -> BaseType_t {
        s_watcher = task;
        return pdPASS;
    };
    host_stub::g_task_delay = OnDelay;
    host_stub::g_now_us = 1000 * 1000;

    bool touch_ok = false;
    if (lvgl_display::StartInput(&touch_ok) != ESP_OK || !touch_ok || s_watcher == nullptr) {
        return false;
    }
    for (lv_indev_t *i = lv_indev_get_next(nullptr); i != nullptr; i = lv_indev_get_next(i)) {
        (lv_indev_get_type(i) == LV_INDEV_TYPE_KEYPAD ? s_keys : s_touch) = i;
    }
    lvgl_display::SetTouchReadHook(SeeTouch);
    for (lv_obj_t **button : {&s_first, &s_second}) {
        *button = lv_button_create(lv_screen_active());
        lv_obj_set_size(*button, 432, 64);
        lv_obj_set_pos(*button, 24, button == &s_first ? 300 : 500);
        lv_obj_add_event_cb(*button, OnClicked, LV_EVENT_CLICKED, nullptr);
    }
    lv_obj_update_layout(lv_screen_active());
    return s_keys != nullptr && s_touch != nullptr;
}

}  // namespace

int gpio_get_level(gpio_num_t pin)
{
    const bool held = pin == bc::kButtonUp ? s_up : pin == bc::kButtonDown ? s_down : pin == bc::kPwrButton && s_ok;
    return held ? 0 : 1;
}

namespace board {
esp_err_t PowerTouch(bool) { return ESP_OK; }
void *TouchBus() { return nullptr; }
}  // namespace board

namespace lvgl_display {
int64_t LastRefreshEndUs() { return s_frame_end_us; }
bool RefreshBusy() { return s_busy; }
}  // namespace lvgl_display

int main()
{
    if (!StartAll()) {
        std::printf("input test: input did not start\n");
        return 1;
    }
    TestOkBeforeTheChange();
    TestOkWhileTheChangeIsDrawn();
    TestOkWaitingForAPair();
    TestUpAndDownPass();
    TestTapBeforeTheChange();
    TestTapWhileTheChangeIsDrawn();
    TestHeldTouch();
    TestHeldKeys();
    TestHoldAcrossTheChange();
    TestDoubleAcrossTheChange();
    std::printf("input: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
