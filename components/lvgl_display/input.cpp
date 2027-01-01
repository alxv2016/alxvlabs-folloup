// The inputs: the GT911 as a pointer, and UP, DOWN and OK as a keypad that moves the focus ring
// (DESIGN → Focus and input). A task of their own watches them, apart from LVGL's: a refresh holds LVGL's task for up
// to 1.6 s, and a press made inside it would wait, or be missed. The watcher ticks at the press and queues each press
// and release, as PressButton does for the bench console; LVGL replays the queue when it next reads
// (INPUT §11.1). A held UP or DOWN steps again by key_rules.h's KeyRepeat, not by LVGL's own long-press
// repeat, which is off.

#include <algorithm>
#include <atomic>
#include <mutex>

#include "board.h"
#include "board_config.h"
#include "driver/gpio.h"
#include "key_rules.h"
#include "lvgl_display.h"
#include "lvgl_display_priv.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "gt911.h"
#include "sdkconfig.h"

namespace lvgl_display {
namespace {

namespace bc = board_config;
constexpr const char *kTag = "eink_input";

// How often the watcher reads the buttons and the touch panel; LVGL's own read was as often.
constexpr uint32_t kWatchMs = 10;

struct KeyEvent {
    uint32_t key;       // LV_KEY_PREV (UP), LV_KEY_NEXT (DOWN), LV_KEY_ENTER (OK)
    bool pressed;
    int64_t since_us;   // when this press began
    int64_t at_us;      // when this event happened
};
QueueHandle_t s_key_events = nullptr;
QueueHandle_t s_touch_events = nullptr;  // TouchPoint, one per change
std::atomic<bool> s_ok_held{false};
std::atomic<int64_t> s_ok_since{0};
// UP and DOWN as the watcher sees them now — index 0 UP, 1 DOWN — so a step is never sent for a key that has come up while
// its release waits in the queue. Since is written before held, as OK's are.
std::atomic<bool> s_step_held[2] = {};
std::atomic<int64_t> s_step_since[2] = {};
std::atomic<bool> s_input_held{false};  // HoldInput: presses that begin now are dropped by the watcher
InputHold s_hold;        // HoldInput's word and the one control it lets through; under s_hold_lock
std::mutex s_hold_lock;  // written on any task, read on the input task and a bench press's
OkGate s_stale;          // DropStalePresses', on LVGL's task: OK and a finger pressed before the change was drawn
// InputDown: each pin and the touch panel as the watcher last read them, whatever became of the press — queued, swallowed by the gate or
// dropped by HoldInput — so a press LVGL never sees still counts as a key or a finger down.
std::atomic<bool> s_pin_down[3] = {};
std::atomic<bool> s_finger_down{false};

GT911 s_touch;
std::mutex s_touch_lock;  // the watcher reads the GT911 under it, RestartTouch resets it under it
bool s_touch_ready = false;
TouchPoint s_last;
lv_indev_t *s_keys = nullptr;
lv_group_t *s_boot_group = nullptr;  // the group until SetGroup binds a screen's
lv_group_t *s_group = nullptr;       // the group the keypad moves through now
using ReadHook = void (*)(lv_indev_t *indev, lv_indev_data_t *data);
ReadHook s_key_hook = nullptr;
ReadHook s_touch_hook = nullptr;
std::atomic<void (*)()> s_tick{nullptr};  // called from the input task: any task may run it
std::atomic<void (*)(Cue)> s_cue{nullptr};
void (*s_key_seen)(uint32_t key) = nullptr;
void (*s_hold_began)() = nullptr;  // OK's hold has begun, and has ended: the recording's (FOLLOUP_UI_PORT §14)
void (*s_hold_ended)() = nullptr;
void (*s_chord)() = nullptr;       // OK pressed while UP is held: power-off's (FOLLOUP_UI_PORT §19)
std::atomic<bool (*)()> s_double_live{nullptr};   // whether OK pressed twice means something now: asked on the input task and on LVGL's, so it must be safe from either
std::atomic<void (*)()> s_double_pressed{nullptr};  // OK pressed twice: runs on LVGL's task
std::atomic<bool (*)(Press)> s_gate{nullptr};  // SetPressGate: auto-sleep's (FOLLOUP_UI_PORT §19)
void (*s_ok_key)(bool down) = nullptr;  // SetOkKeyHook: OK's key down and up, on LVGL's task

// Whether OK pressed twice means something now: the lock's answer, asked on the input task at a press and on LVGL's at
// a release. Never while input is held: the one OK a hold lets through presses at its release, and no pair locks over
// the wait.
bool DoubleLive()
{
    bool (*live)() = s_double_live;
    return !s_input_held && live != nullptr && live();
}

// Tells the gate of a press that begins, or of a touch's move; true when it swallows the press.
bool Gated(Press press)
{
    bool (*gate)(Press) = s_gate;
    return gate != nullptr && gate(press);
}

Press PressOfKey(uint32_t key)
{
    return key == LV_KEY_PREV ? Press::kUp : key == LV_KEY_NEXT ? Press::kDown : Press::kOk;
}

// Whether a key press that begins now is dropped by a hold on input; UP's pin makes an OK the power chord's.
bool KeyDropped(Key key)
{
    std::lock_guard<std::mutex> lock(s_hold_lock);
    return s_hold.DropsKey(key, s_pin_down[0]);
}

// Likewise a touch, by where it lands.
bool TouchDropped(int32_t x, int32_t y)
{
    std::lock_guard<std::mutex> lock(s_hold_lock);
    return s_hold.DropsTouch(x, y);
}

// Every button's press, before LVGL turns UP and DOWN into focus moves that no object sees.
void KeySeen(uint32_t key)
{
    if (s_key_seen != nullptr) {
        s_key_seen(key);
    }
}

// UP's and DOWN's slot in s_step_held; -1 for OK.
int StepSlot(uint32_t key)
{
    return key == LV_KEY_PREV ? 0 : key == LV_KEY_NEXT ? 1 : -1;
}

// The button an LVGL key comes from, as key_rules.h names it.
Key KeyOf(uint32_t key)
{
    return key == LV_KEY_PREV ? Key::kUp : key == LV_KEY_NEXT ? Key::kDown : Key::kOk;
}

void Tick()
{
    void (*tick)() = s_tick;
    if (tick != nullptr) {
        tick();
    }
}

// Seeed's mapping from the GT911's native 800 x 480 to the portrait screen: x across the short edge, y inverted.
int16_t Scale(int value, int source_max, int target_max)
{
    value = std::clamp(value, 0, source_max);
    return static_cast<int16_t>((value * target_max + source_max / 2) / source_max);
}

// The touch panel as the watcher last saw it, in its own coordinates and the screen's.
TouchPoint ReadPanel(const TouchPoint &last)
{
    GTPoint points[GT911::kMaxTouchPoints] = {};
    const int8_t count = s_touch.read_points(points, GT911::kMaxTouchPoints);
    TouchPoint now = last;
    if (count == GT911::kNoUpdate || count < 0) {
        return now;  // no new sample, or a read that failed: the last report stands
    }
    if (count <= 0) {
        now.pressed = false;
        return now;
    }
    now.pressed = true;
    now.raw_x = static_cast<int16_t>(points[0].x);
    now.raw_y = static_cast<int16_t>(points[0].y);
    int16_t x = Scale(points[0].x, bc::kPanelWidth, bc::kScreenWidth - 1);
    int16_t y = Scale(bc::kPanelHeight - std::min<int>(points[0].y, bc::kPanelHeight), bc::kPanelHeight,
                      bc::kScreenHeight - 1);
#if CONFIG_FOLLOUP_DISPLAY_FLIP_180
    x = static_cast<int16_t>(bc::kScreenWidth - 1 - x);
    y = static_cast<int16_t>(bc::kScreenHeight - 1 - y);
#endif
    now.x = x;
    now.y = y;
    return now;
}

// The panel as ReadPanel reads it, unless RestartTouch holds the GT911: then the last report stands, and the watcher goes
// on to the buttons rather than wait on a reset that takes a second.
TouchPoint ReadPanelUnlessRestarting(const TouchPoint &last)
{
    std::unique_lock<std::mutex> lock(s_touch_lock, std::try_to_lock);
    return lock.owns_lock() ? ReadPanel(last) : last;
}

// The watcher's touch half, each poll: reads the panel against the last report `touch`, tells the press gate, and queues
// the change for LVGL, ticking on a press — or follows a press input held drops to its release (`drop`).
void WatchTouch(TouchPoint &touch, PressDrop &drop)
{
    TouchPoint next = ReadPanelUnlessRestarting(touch);
    s_finger_down = next.pressed;
    const bool edge = next.pressed != touch.pressed;
    if (edge && next.pressed) {
        next.since_us = esp_timer_get_time();  // the contact's moves and lift carry it on
    }
    const bool moved = next.pressed && (next.x != touch.x || next.y != touch.y);
    const bool held = edge && next.pressed && TouchDropped(next.x, next.y);
    const bool swallowed = edge && next.pressed && !held && Gated(Press::kTouch);
    const bool passes = !edge ? drop.Continues() : next.pressed ? drop.Begins(held || swallowed) : drop.Ends();
    if (swallowed) {
        Tick();
    } else if (passes && moved && !edge) {
        (void)Gated(Press::kTouchMove);
    }
    // A press needs room for its release too, and so does a move, so a release always finds a place: the GT911 reports a
    // lift once. A change that finds no room waits for the next poll.
    const UBaseType_t room = uxQueueSpacesAvailable(s_touch_events);
    if (!passes) {
        touch = next;
    } else if ((edge && (next.pressed ? room > 1 : room > 0)) || (!edge && moved && room > 1)) {
        xQueueSend(s_touch_events, &next, 0);
        if (edge && next.pressed) {
            Tick();
            ESP_LOGI(kTag, "touch raw (%d, %d) → screen (%d, %d)", next.raw_x, next.raw_y, next.x, next.y);
        }
        touch = next;
    }
}

// Ticks for a button's change, as a press does — except the second OK of a pair, whose tick `pair` holds back (key_rules.h, OkPairTick): its release gives the tick late when the
// press ran as long as the window.
void TickForKey(OkPairTick &pair, uint32_t key, bool down, int64_t began, int64_t now)
{
    bool ticks = down;
    if (key == LV_KEY_ENTER) {
        ticks = down ? pair.Down(now, DoubleLive(), s_step_held[StepSlot(LV_KEY_PREV)]) : pair.Up(began, now, DoubleLive());
    }
    if (ticks) {
        Tick();
    }
}

// The watcher: reads the buttons and the touch panel every kWatchMs whatever LVGL is doing, ticks on each press, and
// queues each change for LVGL to replay. The only reader of the GT911 and the button pins. While input is held, a press
// that begins is followed to its release and neither queued nor ticked (PressDrop).
void WatchTask(void *)
{
    const gpio_num_t pins[3] = {bc::kButtonUp, bc::kButtonDown, bc::kPwrButton};
    const uint32_t keys[3] = {LV_KEY_PREV, LV_KEY_NEXT, LV_KEY_ENTER};
    bool was[3] = {};
    int64_t since[3] = {};
    OkPairTick ok_tick;  // whether an OK press ticks at its press: the second of a pair gives its tick to the lock sound
    PressDrop drop[3];
    TouchPoint touch;
    PressDrop touch_drop;
    for (;;) {
        const int64_t now = esp_timer_get_time();
        for (int i = 0; i < 3; ++i) {
            const bool down = gpio_get_level(pins[i]) == 0;
            s_pin_down[i] = down;  // every read, before the gate runs: whatever becomes of the press, InputDown sees the pin
            if (down == was[i]) {
                continue;
            }
            const bool held = down && KeyDropped(KeyOf(keys[i]));
            const bool swallowed = down && !held && Gated(PressOfKey(keys[i]));
            if (!(down ? drop[i].Begins(held || swallowed) : drop[i].Ends())) {
                if (swallowed) {
                    // The gate took the press — a wake, a press that ends a hands-free recording, or one while its save sheet closes itself
                    // (FOLLOUP_UI_PORT §20) — and it still ticks.
                    Tick();
                }
                was[i] = down;
                continue;
            }
            const int64_t began = down ? now : since[i];
            const KeyEvent e = {keys[i], down, began, now};
            if (xQueueSend(s_key_events, &e, 0) != pdTRUE) {
                continue;  // the queue is full: the change is read again next poll, never lost
            }
            was[i] = down;
            since[i] = began;
            if (keys[i] == LV_KEY_ENTER) {
                s_ok_since = began;  // before held: a reader that sees held sees this press's start
                s_ok_held = down;
            } else {
                s_step_since[StepSlot(keys[i])] = began;
                s_step_held[StepSlot(keys[i])] = down;
            }
            TickForKey(ok_tick, keys[i], down, began, now);
        }
        if (ok_tick.Due(now)) {
            Tick();  // the second OK has been held as long as the window: no pair, so its tick comes now
        }
        if (s_touch_ready) {
            WatchTouch(touch, touch_drop);
        }
        vTaskDelay(pdMS_TO_TICKS(kWatchMs));
    }
}

// LVGL's touch read: the watcher's changes in order, one a read, so a tap made during a refresh still presses and
// releases.
void ReadTouchNow(lv_indev_data_t *data)
{
    TouchPoint next;
    if (xQueueReceive(s_touch_events, &next, 0) == pdTRUE) {
        s_last = next;
        data->continue_reading = uxQueueMessagesWaiting(s_touch_events) > 0;
    }
    data->point.x = s_last.x;
    data->point.y = s_last.y;
    data->state = s_last.pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

// The stale gate opens at the end of the first frame after DropStalePresses, never while a scan preset's scans drive it.
void UpdateStale()
{
    if (!RefreshBusy()) {
        s_stale.Update(LastRefreshEndUs(), esp_timer_get_time());
    }
}

void ReadTouch(lv_indev_t *indev, lv_indev_data_t *data)
{
    const bool was_down = s_last.pressed;
    ReadTouchNow(data);
    UpdateStale();
    // A stale finger is told as up, and LVGL waits for its lift: a press it already holds is lost, never clicked.
    // Before the hook, so a stale press takes no ring either.
    if ((was_down || s_last.pressed) && !s_stale.Admits(s_last.since_us)) {
        lv_indev_wait_release(indev);
        data->state = LV_INDEV_STATE_RELEASED;
    }
    if (ReadHook hook = s_touch_hook; hook != nullptr) {
        hook(indev, data);
    }
}

// UP and DOWN as LVGL takes them: focus moves, or — while a control OK opened for editing has them, a range slider, a text
// view being read — that control's own keys, so they step it rather than move the focus; OK closes it (DESIGN → Components →
// The kit).
uint32_t KeyFor(uint32_t key)
{
    if (!lv_group_get_editing(Group())) {
        return key;
    }
    if (key == LV_KEY_PREV) {
        return LV_KEY_UP;
    }
    return key == LV_KEY_NEXT ? static_cast<uint32_t>(LV_KEY_DOWN) : key;
}

// The keypad read's state from one read to the next.
struct Keypad {
    uint32_t key = LV_KEY_ENTER;  // the last UP or DOWN LVGL was given, as KeyFor mapped it
    bool key_down = false;
    bool enter_pending = false;  // an OK's release pressed: LVGL is given its press, then its release
    bool enter_sent = false;     // the pending OK's press has gone out
    OkHold ok_hold;              // the OK press a hold has already taken: it records and never presses
    int64_t stale_hold_us = -1;  // when the press of a hold taken and never told began (DropStalePresses)
    OkGate ok_gate;             // drops an OK pressed before the last OK's frame was drawn
    UpOkChord chord;             // OK pressed while UP is held: its OK presses and holds nothing
    OkDoublePress double_press;  // the OK that waits for a second: it presses once the window has run out, or never, when a second comes
    KeyRepeat repeat;            // the held UP or DOWN
    uint32_t repeat_key = LV_KEY_NEXT;
    bool repeat_press_next = false;  // a step's release went out: its press is the next read
};
Keypad s_pad;

// A hold still down: taken once it has lasted kOkHoldUs, whether or not LVGL saw it begin, so its release presses nothing. It
// tells the app it has begun — a recording starts — and never goes back (DESIGN → Focus and input). Held is read first: the
// watcher writes the press's start before it. One begun at what has since changed (DropStalePresses) is taken and never
// told, neither its beginning nor its end.
void TakeOkHold(Keypad &pad)
{
    const bool held = s_ok_held;
    const int64_t since = s_ok_since;
    if (pad.chord.Spent(since)) {
        return;  // the chord's OK records nothing
    }
    if (!pad.ok_hold.WhileDown(held, since, esp_timer_get_time())) {
        return;
    }
    if (!s_stale.Admits(since)) {
        pad.stale_hold_us = since;
    } else if (s_hold_began != nullptr) {
        s_hold_began();
    }
}

// The pending OK, over two reads: its press, then its release, which starts the wait for its frame (OkGate).
void SendPendingEnter(Keypad &pad, lv_indev_data_t *data)
{
    data->key = LV_KEY_ENTER;
    data->state = pad.enter_sent ? LV_INDEV_STATE_RELEASED : LV_INDEV_STATE_PRESSED;
    if (pad.enter_sent) {
        pad.enter_pending = false;
        pad.ok_gate.Sent(esp_timer_get_time());
    }
    pad.enter_sent = !pad.enter_sent;
    data->continue_reading = true;
}

// The step's press: a move as the first press was, with its tick, as every press has (DESIGN → Focus and input;
// INPUT §11.1). No event is taken between the two reads, so the key is still the held one.
void SendStepPress(Keypad &pad, lv_indev_data_t *data)
{
    pad.repeat_press_next = false;
    KeySeen(pad.repeat_key);
    Tick();
    pad.key = KeyFor(pad.repeat_key);
    data->key = pad.key;
    data->state = LV_INDEV_STATE_PRESSED;
}

// An OK that is no hold and that the gate lets through comes up: pressed at once where a double press means nothing, else it waits for a second
// (OkDoublePress). The second of a pair tells the app, and neither OK presses; a pair whose first began at what has
// since changed (DropStalePresses) tells nothing.
void TakeOkUp(Keypad &pad, const KeyEvent &e)
{
    const int64_t first_since_us = pad.double_press.first_since_us;  // read before Up forgets the pair
    switch (pad.double_press.Up(e.since_us, e.at_us, DoubleLive())) {
    case OkDoublePress::Take::kWait:
        break;
    case OkDoublePress::Take::kPress:
    case OkDoublePress::Take::kPressFirst:
        pad.enter_pending = true;
        pad.enter_sent = false;
        break;
    case OkDoublePress::Take::kDouble:
        if (void (*pressed)() = s_double_pressed; pressed != nullptr && s_stale.Admits(first_since_us)) {
            pressed();
        }
        break;
    }
}

// An UP or DOWN pressed while an OK waits for a second: the OK, pressed first, acts first, and the key is taken at the next read. True when the event went back to the front of the
// queue for it. Before the chord, which would otherwise see UP's press twice.
bool FlushWaitingOk(Keypad &pad, const KeyEvent &e, lv_indev_data_t *data)
{
    if (!e.pressed || e.key == LV_KEY_ENTER || !pad.double_press.Waiting()) {
        return false;
    }
    pad.double_press.Flush();
    if (xQueueSendToFront(s_key_events, &e, 0) != pdTRUE) {
        return false;
    }
    pad.enter_pending = true;
    pad.enter_sent = false;
    data->continue_reading = true;
    return true;
}

// OK comes up: the end of a hold, which tells the recording where it began and ended, or a press the gate admits, or one it drops.
void TakeOkRelease(Keypad &pad, const KeyEvent &e)
{
    const OkHold::Ending hold = pad.ok_hold.EndsAt(e.since_us, e.at_us);
    if (hold.ended) {
        pad.double_press.Dropped(e.since_us);
        // One begun at what has since changed tells nothing: judged here when this release is the first to see it, and
        // already by TakeOkHold when that took it.
        if (hold.began_here ? !s_stale.Admits(e.since_us) : e.since_us == pad.stale_hold_us) {
            return;
        }
        // A hold ended before the read saw it begin tells both, in order; a hold the read did see begin tells only its end.
        if (hold.began_here && s_hold_began != nullptr) {
            s_hold_began();
        }
        if (s_hold_ended != nullptr) {
            s_hold_ended();
        }
    } else if (pad.ok_gate.Admits(e.since_us)) {
        TakeOkUp(pad, e);
    } else {
        pad.double_press.Dropped(e.since_us);
    }
}

// One press or release from the watcher's queue. UP and DOWN press and release as they happened; a press of either starts
// KeyRepeat, timed from when LVGL acts on it. OK presses on its release, unless the OK gate drops it or it ends a hold — one
// taken while OK was down, or one that ended before LVGL could see it, taken here (OkHold::EndsAt).
void TakeKeyEvent(Keypad &pad, const KeyEvent &e, lv_indev_data_t *data)
{
    if (FlushWaitingOk(pad, e, data)) {
        return;
    }
    // The power chord: its OK reaches nothing else, and the UP it rides on steps no more — a held UP stepping on would walk the
    // dialog the chord opens. UP's own press has already reached LVGL; its release still does.
    if (pad.chord.Take(KeyOf(e.key), e.pressed, e.since_us)) {
        pad.repeat.Release();
        if (s_chord != nullptr) {
            s_chord();
        }
        data->continue_reading = true;
        return;
    }
    if (e.key == LV_KEY_ENTER && pad.chord.Spent(e.since_us)) {
        data->continue_reading = true;  // the chord's OK coming up: no press, no hold's end
        return;
    }
    if (e.pressed) {
        KeySeen(e.key);
        if (KeyRepeats(KeyOf(e.key))) {
            pad.repeat.Press(e.since_us, esp_timer_get_time());
            pad.repeat_key = e.key;
        } else {
            pad.double_press.Down(e.since_us);
        }
    } else if (e.key == pad.repeat_key) {
        pad.repeat.Release();  // the release stops the stepping at once
    }
    if (e.key == LV_KEY_ENTER) {
        if (s_ok_key != nullptr) {
            s_ok_key(e.pressed);  // the key-down at once; the key-up before the release's own press, read next
        }
        if (!e.pressed) {
            TakeOkRelease(pad, e);
        }
    } else {
        if (e.pressed) {
            pad.key = KeyFor(e.key);
        }
        pad.key_down = e.pressed;
    }
    data->continue_reading = true;
}

// The held UP or DOWN, still down by the watcher's word as well as the queue's: true when key_rules.h says a step is due, and
// its release goes out now — its press is the next read, in this same read cycle.
bool SendStepRelease(Keypad &pad, lv_indev_data_t *data)
{
    const int slot = StepSlot(pad.repeat_key);
    const bool still = slot >= 0 && s_step_held[slot] && s_step_since[slot] == pad.repeat.since_us;
    // Under a hold on input a key held from before it steps no more; its release still passes.
    if (!still || s_input_held || !pad.repeat.Step(esp_timer_get_time(), LastRefreshEndUs(), RefreshBusy())) {
        return false;
    }
    pad.repeat_press_next = true;
    data->key = pad.key;
    data->state = LV_INDEV_STATE_RELEASED;
    data->continue_reading = true;
    return true;
}

// LVGL's keypad read, from the watcher's queue. UP and DOWN press and release as they happened, each moving focus
// once; held, they step again by KeyRepeat — after `motion.key-repeat-delay`, then every `motion.key-repeat-period`, each
// step a release and a press that ticks as a press does, and only once the last step's frame is on the glass
// (key_rules.h; DESIGN → Focus and input). OK presses on release, so a hold can be told from a press before anything is
// pressed, and never repeats. An OK pressed before the frame the last OK caused has been drawn — a second OK during a
// refresh — is dropped (OkGate; DESIGN → Motion → Press).
void ReadKeysNow(lv_indev_data_t *data)
{
    Keypad &pad = s_pad;
    pad.ok_gate.Update(LastRefreshEndUs(), esp_timer_get_time());
    UpdateStale();
    TakeOkHold(pad);
    // Here, so an OK that waited for a second is judged too.
    if (pad.enter_pending && !pad.enter_sent && !s_stale.Admits(pad.double_press.acts_since_us)) {
        pad.enter_pending = false;  // made at what has since changed: nothing is pressed (DropStalePresses)
    }
    if (pad.enter_pending) {
        SendPendingEnter(pad, data);
        return;
    }
    if (pad.repeat_press_next) {
        SendStepPress(pad, data);
        return;
    }
    KeyEvent e;
    if (xQueueReceive(s_key_events, &e, 0) == pdTRUE) {
        TakeKeyEvent(pad, e, data);
    } else if (pad.double_press.Expired(esp_timer_get_time())) {
        // The OK that waited has no second: it presses now (a power-off's hold on input has dropped what comes after, and this with it).
        if (!s_input_held) {
            pad.enter_pending = true;
            pad.enter_sent = false;
        }
        data->continue_reading = true;
    } else if (pad.key_down && pad.repeat.held && SendStepRelease(pad, data)) {
        return;
    }
    data->key = pad.key;
    data->state = pad.key_down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

void ReadKeys(lv_indev_t *indev, lv_indev_data_t *data)
{
    ReadKeysNow(data);
    if (ReadHook hook = s_key_hook; hook != nullptr) {
        hook(indev, data);
    }
}

}  // namespace

esp_err_t StartInput(bool *touch_ok)
{
    s_boot_group = lv_group_create();
    s_group = s_boot_group;
    lv_group_set_default(s_group);
    lv_group_set_wrap(s_group, true);

    s_key_events = xQueueCreate(32, sizeof(KeyEvent));
    s_touch_events = xQueueCreate(32, sizeof(TouchPoint));
    ESP_RETURN_ON_FALSE(s_key_events != nullptr && s_touch_events != nullptr, ESP_ERR_NO_MEM, kTag, "input queues");

    s_keys = lv_indev_create();
    lv_indev_set_type(s_keys, LV_INDEV_TYPE_KEYPAD);
    lv_indev_set_read_cb(s_keys, ReadKeys);
    lv_indev_set_group(s_keys, s_group);
    // LVGL's own long-press repeat is off: it stepped every 100 ms after 400 ms and turned editing off on each repeat of
    // UP and DOWN. KeyRepeat steps instead, paced by the glass (key_rules.h).
    lv_indev_set_long_press_time(s_keys, UINT16_MAX);
    lv_indev_set_long_press_repeat_time(s_keys, UINT16_MAX);

    board::PowerTouch(true);
    // The GT911 driver tries its other address first, and the I2C driver logs that miss as an error: quiet it for the
    // probe, so the boot log's errors are real ones (tests/bench/boot_check.py).
    esp_log_level_set("i2c.master", ESP_LOG_NONE);
    s_touch_ready = s_touch.begin(bc::kTpInt, bc::kTpRst, bc::kPanelWidth, bc::kPanelHeight, board::TouchBus());
    esp_log_level_set("i2c.master", ESP_LOG_WARN);
    if (s_touch_ready) {
        lv_indev_t *touch = lv_indev_create();
        lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
        lv_indev_set_read_cb(touch, ReadTouch);
        ESP_LOGI(kTag, "GT911 at 0x%02X", s_touch.address());
    } else {
        ESP_LOGW(kTag, "GT911 did not answer: buttons only");
    }
    if (touch_ok != nullptr) {
        *touch_ok = s_touch_ready;
    }
    // Above LVGL's task (esp_lvgl_port's 4), so a press is read and ticked while a refresh holds LVGL's.
    // Its stack in PSRAM: GPIO and the GT911 over I2C, and callbacks that only queue; never flash (APP_ARCHITECTURE §11).
    ESP_RETURN_ON_FALSE(xTaskCreateWithCaps(WatchTask, "eink_input", 3072, nullptr, 5, nullptr,
                                            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) == pdPASS,
                        ESP_ERR_NO_MEM, kTag, "input task");
    return ESP_OK;
}

lv_group_t *Group()
{
    return s_group;
}

void SetGroup(lv_group_t *group)
{
    s_group = group != nullptr ? group : s_boot_group;
    if (s_keys != nullptr) {
        lv_indev_set_group(s_keys, s_group);
    }
    lv_group_set_default(s_group);  // a control LVGL adds to the default group as it is made joins this one
}

void SetKeyReadHook(void (*hook)(lv_indev_t *indev, lv_indev_data_t *data))
{
    s_key_hook = hook;
}

void SetOkHoldHandlers(void (*began)(), void (*ended)())
{
    s_hold_began = began;
    s_hold_ended = ended;
}

void SetUpOkChordHandler(void (*chord)())
{
    s_chord = chord;
}

void SetOkKeyHook(void (*hook)(bool down))
{
    s_ok_key = hook;
}

void SetOkDoublePressHandlers(bool (*live)(), void (*pressed)())
{
    s_double_live = live;
    s_double_pressed = pressed;
}

void SetTouchReadHook(void (*hook)(lv_indev_t *indev, lv_indev_data_t *data))
{
    s_touch_hook = hook;
}

void ClearGroup()
{
    // A screen that goes while a control is open for editing must not leave the group editing: its next screen's UP and
    // DOWN would reach the focused control as keys instead of moving the focus (DESIGN → Focus and input).
    lv_group_set_editing(s_group, false);
    lv_group_remove_all_objs(s_group);
}

void SetPressFeedback(void (*tick)())
{
    s_tick = tick;
}

void SetCuePlayer(void (*play)(Cue cue))
{
    s_cue = play;
}

void PlayCue(Cue cue)
{
    void (*play)(Cue) = s_cue;
    if (play != nullptr) {
        play(cue);
    }
}

void SetKeyObserver(void (*seen)(uint32_t key))
{
    s_key_seen = seen;
}

void DropStalePresses()
{
    s_stale.Sent(esp_timer_get_time());
}

void HoldInput(bool held, const HeldControl *through)
{
    std::lock_guard<std::mutex> lock(s_hold_lock);
    s_hold = {held, through != nullptr ? *through : HeldControl{}};
    s_input_held = held;
}

void SetPressGate(bool (*seen)(Press press))
{
    s_gate = seen;
}

bool InputDown()
{
    return s_pin_down[0] || s_pin_down[1] || s_pin_down[2] || s_finger_down || s_ok_held || s_step_held[0] || s_step_held[1];
}

void HoldTouch(bool held)
{
    if (held) {
        s_touch_lock.lock();  // the watcher's read holds it: this waits that read out, and the watcher's try_lock skips after
    } else {
        s_touch_lock.unlock();
    }
}

esp_err_t RestartTouch()
{
    if (!s_touch_ready) {
        return ESP_OK;  // no GT911 answered at boot: there is nothing to restart
    }
    // The GT911 keeps its power in light sleep but forgets its scan state (STICKY_HARDWARE_SPECS §6.1, §8.2). begin() is
    // the boot's own reset — the INT sync pulse and the ID read — and no TP_INT interrupt is attached here: the watcher
    // polls. The same quiet for the probe's other-address miss as StartInput's.
    std::lock_guard<std::mutex> lock(s_touch_lock);
    esp_log_level_set("i2c.master", ESP_LOG_NONE);
    const bool ok = s_touch.begin(bc::kTpInt, bc::kTpRst, bc::kPanelWidth, bc::kPanelHeight, board::TouchBus());
    esp_log_level_set("i2c.master", ESP_LOG_WARN);
    if (!ok) {
        ESP_LOGW(kTag, "GT911 did not answer after the restart");
        return ESP_ERR_NOT_FOUND;
    }
    ESP_LOGI(kTag, "GT911 restarted at 0x%02X", s_touch.address());
    return ESP_OK;
}

namespace {

constexpr int64_t kPressUs = 80 * 1000;  // a bench press: quick, well under the back hold

uint32_t KeyOfButton(Button button)
{
    return button == Button::kUp ? LV_KEY_PREV : button == Button::kDown ? LV_KEY_NEXT : LV_KEY_ENTER;
}

OkPairTick s_bench_tick;  // the bench's OK presses tick as the watcher's do; only the bench task presses, with no finger on the pins

// A bench press's down, as the watcher queues one: returns when it began. An OK's tick is the pair rule's (OkPairTick); `chord`: UP is held.
int64_t BenchDown(uint32_t key, bool chord = false)
{
    const int64_t began = esp_timer_get_time();
    const bool ticks = key != LV_KEY_ENTER || s_bench_tick.Down(began, DoubleLive(), chord);
    const KeyEvent down = {key, true, began, began};
    xQueueSend(s_key_events, &down, portMAX_DELAY);
    if (key == LV_KEY_ENTER) {
        s_ok_since = began;  // as the watcher: the start before held, so a reader that sees held sees this press's start
        s_ok_held = true;
    } else {
        s_step_since[StepSlot(key)] = began;
        s_step_held[StepSlot(key)] = true;
    }
    if (ticks) {
        Tick();
    }
    return began;
}

// A bench press held for `us`; an OK whose tick was held back as the second of a pair gives it when it passes the window, as the watcher's poll does.
void BenchWait(int64_t us)
{
    if (us > kOkDoublePressUs) {
        vTaskDelay(pdMS_TO_TICKS(kOkDoublePressUs / 1000));
        if (s_bench_tick.Due(esp_timer_get_time())) {
            Tick();
        }
        us -= kOkDoublePressUs;
    }
    vTaskDelay(pdMS_TO_TICKS(us / 1000));
}

void BenchUp(uint32_t key, int64_t began)
{
    if (key == LV_KEY_ENTER) {
        s_ok_held = false;
        if (s_bench_tick.Up(began, esp_timer_get_time(), DoubleLive())) {
            Tick();  // the second OK ran as long as the window: no pair, its tick comes late
        }
    } else {
        s_step_held[StepSlot(key)] = false;
    }
    const KeyEvent up = {key, false, began, esp_timer_get_time()};
    xQueueSend(s_key_events, &up, portMAX_DELAY);
}

}  // namespace

void PressButton(Button button, bool hold, uint32_t hold_ms)
{
    constexpr int64_t kPastHoldUs = 100 * 1000;  // a hold that clearly passes it
    const uint32_t key = KeyOfButton(button);
    if (s_key_events == nullptr || KeyDropped(KeyOf(key))) {
        return;  // held: dropped as the watcher drops a press that begins now
    }
    const bool ok = key == LV_KEY_ENTER;
    if (Gated(PressOfKey(key))) {
        Tick();  // swallowed, as the watcher swallows a pin's press: it ticks and presses nothing
        vTaskDelay(pdMS_TO_TICKS(kPressUs / 1000));
        return;
    }
    const int64_t began = BenchDown(key);
    const int64_t held_us = hold_ms > 0 ? static_cast<int64_t>(hold_ms) * 1000 : kOkHoldUs + kPastHoldUs;
    BenchWait(ok && hold ? held_us : kPressUs);
    BenchUp(key, began);
}

void PressChord()
{
    if (s_key_events == nullptr || s_input_held) {
        return;
    }
    const int64_t up_began = BenchDown(LV_KEY_PREV);
    vTaskDelay(pdMS_TO_TICKS(kPressUs / 1000));
    const int64_t ok_began = BenchDown(LV_KEY_ENTER, true);  // UP is held: the chord's OK ticks, whatever the window
    vTaskDelay(pdMS_TO_TICKS(kPressUs / 1000));
    BenchUp(LV_KEY_ENTER, ok_began);
    BenchUp(LV_KEY_PREV, up_began);
}

void PressOkTwice()
{
    constexpr int64_t kGapUs = 80 * 1000;  // well inside key_rules.h's window, 180 ms
    if (s_key_events == nullptr || s_input_held) {
        return;
    }
    for (int press = 0; press < 2; ++press) {
        if (Gated(Press::kOk)) {
            Tick();  // swallowed, as the watcher swallows a pin's press: it ticks and presses nothing
            vTaskDelay(pdMS_TO_TICKS(kPressUs / 1000));
            continue;
        }
        const int64_t began = BenchDown(LV_KEY_ENTER);
        vTaskDelay(pdMS_TO_TICKS(kPressUs / 1000));
        BenchUp(LV_KEY_ENTER, began);
        vTaskDelay(pdMS_TO_TICKS(kGapUs / 1000));
    }
}

TouchPoint LastTouch()
{
    return s_last;
}

bool TouchReady()
{
    return s_touch_ready;
}

}  // namespace lvgl_display
