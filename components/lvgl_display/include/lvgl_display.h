// LVGL on the e-paper glass — its display and input drivers: a 480 x 800 portrait display kept in 8-bit grey, folded
// onto the native 800 x 480 frame and refreshed by the controller's driver (ssd1677 or ssd2677); the GT911 and the
// three buttons as inputs. Every frame is drawn as a partial refresh will show it (DESIGN → Do's and Don'ts;
// STICKY_EPAPER_WAVEFORMS §3.7). The look — fonts, styles, components — is ui's.
//
// Call LVGL only while holding Lock(), from any task but the LVGL task's own callbacks, which already hold it.

#pragma once

#include <cstdint>

#include "board.h"
#include "esp_err.h"
#include "glass_rules.h"  // kDitherDark, kDitherLight, FillCode
#include "lvgl.h"

namespace lvgl_display {

// Starts LVGL's task and tick, the display on the panel, the touch panel and the buttons, then builds the first screen
// with `first_screen` under the same lock — ui's start belongs there — and draws it as one full refresh. `touch_ok` is false when the GT911 did not
// answer: the buttons still work.
esp_err_t Start(const board::Display &display, bool *touch_ok, void (*first_screen)());

bool Lock(uint32_t timeout_ms = 0);  // 0: wait as long as it takes
void Unlock();

// --- The refresh -------------------------------------------------------------------------------------------------

enum class Refresh : uint8_t { kNone, kPartial, kFull, kGray };

// The next frame is drawn as a full refresh, then partials resume (STICKY_EPAPER_WAVEFORMS §3.7).
void RequestFull();
// The next frame is drawn in four greys as a full refresh; the frame after it is a full one-bit refresh, since the
// SSD1677's greyscale write leaves the driver's one-bit copy stale.
void RequestGray();
// Which partial refreshes count toward `kRefreshPartialLimit` (glass_rules.h `PartialCounting`): every one, or — while the
// keyboard is open — only those a typing press or a page switch caused, which the keyboard says with NoteTyping; the rest
// count toward a ceiling of their own, `kUncountedPartialLimit` (STICKY_EPAPER_WAVEFORMS §3.7).
void SetPartialCounting(PartialCounting counting);
// The press now handled changed the typed text, or switched the keyboard's page: the next frame drawn counts toward the limit
// even when only typing counts.
void NoteTyping();
// Redraws the whole screen now, under the lock the caller holds.
void Redraw();
// The partial refresh's tuning, as named presets for the controller fitted — the SSD2677's frame rates, the SSD1677's
// kept waveform and its scans; preset 0 is Seeed's, and the default is DefaultTuning().
int TuningCount();
const char *TuningName(int preset);
int Tuning();
int DefaultTuning();
esp_err_t SetTuning(int preset);
// Where the room's temperature comes from: read again about once a minute while the glass is idle, and given to the
// panel — the SSD2677's waveform slot, the SSD1677's scan window. Returns false when there is no reading.
void SetTemperatureSource(bool (*read)(float *celsius));

// Runs `run` once, on LVGL's task under the lock, when the next refresh LVGL runs has ended and the SSD1677's scans it
// set going have too: the frame whole on the glass. With no refresh in 3 s, as when nothing was invalidated, the
// screen is drawn again, and `run` follows that frame. For work that takes the shared SPI bus for long — Format SD,
// only once its wait is on the glass, Record's save once "Saving…" is (FOLLOUP_UI_PORT §19), and Archive's moves,
// once their wait is (APP_ARCHITECTURE §12). Call it under the
// lock, after invalidating what must be shown; a second call before the first ran replaces it, so its callers keep
// out of each other's way.
void AfterNextFrame(void (*run)());

// Whether the SSD1677's scans are still driving the glass. Under a scan preset a small change on a V1.0 is drawn by
// scans, and the panel's call returns after the first, so LVGL's refresh-ready comes while the rest still drive it; a
// frame is whole on the glass once its refresh-ready has come and this is false. Always false under the V1.0's default
// preset and on a V2.0, whose partial returns with its drive done.
// For a caller with its own wait for a frame, as AfterNextFrame's one slot is taken by auto-sleep, Format SD, Record's
// save and power-off: the hands-free save sheet's clock (FOLLOUP_UI_PORT §20). Safe from any task.
bool RefreshBusy();

// Puts the controller into deep sleep: the frame on the glass stays. The next refresh wakes it with a reset.
esp_err_t SleepPanel();
// While held, no frame reaches the glass and the panel is left alone: LVGL draws on, and the glass keeps the frame it
// shows — for a panel asleep that a frame would wake (auto-sleep's, FOLLOUP_UI_PORT §19). Releasing draws the whole
// screen as it is then, as one full refresh. On LVGL's task, under the lock.
void HoldGlass(bool held);

struct Stats {
    bool ssd2677 = false;
    Refresh last = Refresh::kNone;
    uint32_t last_ms = 0;      // the last refresh, from the call to the panel's return
    // Where the last refresh's time went, in ms: LVGL's render, our rotation and packing, then the driver's waveform
    // latch, its stream to the controller, powering the drive on, and the drive itself.
    uint32_t render_ms = 0, pack_ms = 0, latch_ms = 0, stream_ms = 0, power_on_ms = 0, drive_ms = 0;
    uint32_t skipped = 0;      // partial frames identical to the glass, not sent
    uint32_t scans = 0;        // SSD1677 scans run
    uint32_t scan_ms = 0;      // the last scan, from its masks to the panel's return
    uint32_t scan_pixels = 0;  // the pixels it drove
    uint32_t partials = 0;     // partials since the last full refresh; a new screen counts one
    uint32_t full_count = 0;
    uint32_t partial_count = 0;
    uint32_t gray_count = 0;
    uint32_t errors = 0;
    int temperature_c = -1;    // the waveform temperature the driver used; -1 when unread
};
Stats GetStats();

// The one-bit frame on the glass now, native 800 x 480, 1 = white; nullptr when the glass shows something else — a
// grey frame, or nothing yet. Read it under Lock().
const uint8_t *GlassFrame();

// --- Input -------------------------------------------------------------------------------------------------------

// The group UP, DOWN and OK move through — the one bound now; a screen adds its controls in focus order after Clear.
lv_group_t *Group();
void ClearGroup();
// Binds `group` to the buttons and makes it LVGL's default group, so a control LVGL adds to the default group as it is made
// joins it. The router calls it for each screen it shows (APP_ARCHITECTURE §7); until it first does, the group made at Start
// is bound. nullptr binds that one again.
void SetGroup(lv_group_t *group);

// Runs within kFeedbackTickMs of every accepted press — touch or button — before its frame is queued, on the input
// task, so it must be safe to call from any task.
void SetPressFeedback(void (*tick)());

// A sound a control asks for beyond the press's tick, by its word in DESIGN.md's sound tokens: a widget asks PlayCue, and the
// shell sets the player that sounds it (devices), so no widget reaches the buzzer itself (FEEDBACK §10).
enum class Cue : uint8_t {
    kAtEnd,    // a step that can go no further: a page turned past the last or first, a slider stepped past its end
    kSuccess,  // news of a thing done, said as its words are drawn: the router's status line (`sound.success`)
    kError,    // news of a thing that failed, likewise (`sound.error`)
    kRecordingStart,  // a recording opened (`sound.recording-start`)
    kRecordingStop,   // a recording closed (`sound.recording-stop`)
    kLock,            // the Sticky locked (`sound.lock`): it replaces the second OK's tick, as at-end replaces a step's
    kUnlock,          // the Sticky unlocked (`sound.unlock`)
    kComplete,        // a Mark complete took (`sound.complete`), in place of success
};
void SetCuePlayer(void (*play)(Cue cue));
// From LVGL's task, under the lock — a widget's event; nothing plays until the shell sets the player.
void PlayCue(Cue cue);

// Runs on every button press — LV_KEY_PREV for UP, LV_KEY_NEXT for DOWN, LV_KEY_ENTER for OK, and each step of a held UP or
// DOWN — under the lock, before LVGL moves focus. nullptr stops it.
void SetKeyObserver(void (*seen)(uint32_t key));

// A hold of OK, which presses nothing (key_rules.h's OkHold): `began` runs once when OK has been down kOkHoldUs, `ended` once when it comes up, a hold that ended
// before the read saw it begin telling both, in that order. On LVGL's task, under the lock, from the keypad's read — a handler that builds or deletes objects defers
// it (lv_async_call). Holding OK records (FOLLOUP_UI_PORT §14); it never goes back. nullptr for either stops it.
void SetOkHoldHandlers(void (*began)(), void (*ended)());

// The power chord — OK pressed while UP is held (key_rules.h's UpOkChord): `chord` runs once at that OK's press, on LVGL's
// task, under the lock, from the keypad's read, so a handler that builds objects defers it (lv_async_call). That OK presses
// and holds nothing, and the held UP steps no more. Power-off's (FOLLOUP_UI_PORT §19). nullptr stops it.
void SetUpOkChordHandler(void (*chord)());

// OK pressed twice (key_rules.h's OkDoublePress, the earlier firmware's double click of POWER_OK: FOLLOUP_UI_PORT §19, slice 8): `pressed` runs once, when the second OK of the
// pair comes up, on LVGL's task, under the lock, from the keypad's read — a handler that builds or deletes objects defers it (lv_async_call). Neither OK presses anything.
// `live` is asked at each OK's press, on the input task (to decide whether that press's tick waits, OkPairTick), and at each OK's release, on LVGL's task: it must be safe from
// either, and quick. While it answers true every OK waits 180 ms for a second before it presses (the first OK of a pair presses nothing, as the earlier firmware's did) and the
// second OK of a pair gives its tick to the sound the feature plays when `pressed` runs; false, an OK presses at its release, at once, and no double press is told. Both are the
// feature that registers them. nullptr for either stops it.
void SetOkDoublePressHandlers(bool (*live)(), void (*pressed)());

// OK's key going down (true) and coming up (false), as the keypad's read takes each from the queue, on LVGL's task, under the lock. OK presses only at its
// release, so the read hook sees nothing of it until then: this tells of the press while it is being made, and of its end before whatever the release
// does — a press, a hold's end, or nothing (a dropped OK, the first of a pair). Not for the power chord's OK, which presses nothing. The shell wires it to
// the router (router::OkKeyChanged). nullptr stops it.
void SetOkKeyHook(void (*hook)(bool down));

// Run on every read of the buttons, and of the touch panel, after the read has filled `data` and before LVGL acts on it, on
// LVGL's task: for a caller that must see each read as LVGL will — the router's focus rules. nullptr stops it.
void SetKeyReadHook(void (*hook)(lv_indev_t *indev, lv_indev_data_t *data));
void SetTouchReadHook(void (*hook)(lv_indev_t *indev, lv_indev_data_t *data));

// While held, the buttons and the touch panel press nothing: a press that begins meanwhile is dropped, with its tick and
// everything up to its release, and a press already down when the hold began still ends (key_rules.h `PressDrop`). For
// a wait no press may cut through: Format SD's and Archive's (FOLLOUP_UI_PORT §19). Safe from any task. One flag with
// one holder: a second holder's release would release the first's too.
//
// `through`, with `held`, names the one control the hold lets through (key_rules.h's HeldControl), as Scan files lets
// its Stop: a finger that lands on it, OK while its ring shows, and UP, DOWN or OK while none does, which only show it.
// Every other press is dropped as above; no key repeats, no OK is told as a pair, and no chord is made. The words are
// copied: call again when the ring comes or goes. Every call without it closes the way.
struct HeldControl;
void HoldInput(bool held, const HeldControl *through = nullptr);

// A control is changing under the person — Scan files' "Stop" turning back: OK, and a finger, whose press began before
// the next frame is whole on the glass (a scan preset's scans done), or kOkNoFrameUs with no frame, reach nothing, however
// long they waited to be read — no click, and no ring lost. Nor does such an OK's hold, neither its beginning nor its
// end, or a double press it is the first of. UP and DOWN pass: they only move the ring. Call it under the lock, on
// LVGL's task, as the change is drawn.
void DropStalePresses();

// Every press as it begins — a button's or a touch's — and every move of a touch, for auto-sleep's countdown and its wake
// (FOLLOUP_UI_PORT §19). `seen` runs on the input task, or a bench press's, before the press's tick, so it must be safe
// from any task and quick. Returning true swallows a press that begins: it ticks, and neither it nor its release reaches
// LVGL; a move's answer is ignored. Not run for a press HoldInput drops. nullptr stops it.
enum class Press : uint8_t { kUp, kDown, kOk, kTouch, kTouchMove };
void SetPressGate(bool (*seen)(Press press));

// Whether a key or a finger is down now, as the watcher last read the pins and the touch panel, or a bench press holds a
// key: true for a press the gate swallowed or HoldInput dropped too, which LVGL never sees. For what must not act under a
// key or a finger, such as the hands-free save sheet's clock (FOLLOUP_UI_PORT §20). Safe from any task.
bool InputDown();

// Stops LVGL's tick — its 2 ms periodic esp_timer — and its timers (true), or starts them again (false), for a chip light
// sleep. esp_timer is advanced by the time slept on the wake and replays every periodic callback it missed, so a 30-minute
// sleep would run 900,000 ticks in a burst and leap LVGL's clock (STICKY_HARDWARE_SPECS §6.5). Under the lock, from the
// task that sleeps the chip; LVGL's own clock is still for as long as it is stopped.
esp_err_t SuspendTick(bool suspended);

// Resets and re-initialises the GT911 after a light sleep, which it comes out of silent (STICKY_HARDWARE_SPECS §6.1, §8.2):
// the boot's own sequence, the INT sync pulse and the ID read. The input task skips the GT911 while it runs — about 0.2 s,
// 0.9 s when it finds nothing: three tries at each of its two addresses — and the keys go on. No TP_INT
// interrupt is attached in this firmware: touch is polled, so there is none to re-attach. ESP_OK too when no GT911 answered
// at boot; ESP_ERR_NOT_FOUND when none answers now, the keys still working. Any task; no retry loop.
esp_err_t RestartTouch();

// Keeps the input task off the touch bus (true) — waiting out a GT911 read in flight, so a light sleep never cuts one —
// or lets it back (false). The input task skips the GT911 while it is held, and the keys go on. Held and released from
// the same task, with RestartTouch called only once it is released.
void HoldTouch(bool held);

enum class Button : uint8_t { kUp, kDown, kOk };
// Presses a button as a finger would, through the same queue, tick and OK gates as the pins: down, then up after a short
// press, or, with `hold`, after OK's back hold — or after `hold_ms`, when it is given, so a bench walk holds OK as long
// as a recording should run. For the bench console's key walks; blocks for the press's length, so call it from a task
// that may wait, never under the lock. While input is held (HoldInput) it presses only what the hold lets through, as
// a finger on the button would (HeldControl).
void PressButton(Button button, bool hold, uint32_t hold_ms = 0);
// The power chord as fingers make it: UP down, then OK pressed and let go while UP is held, then UP up, through the same queue
// and ticks as the pins. For the bench console's `key chord`; blocks for the presses' length, as PressButton does.
void PressChord();
// OK pressed twice as fingers make it — pressed, let go, pressed, let go, a gap well inside the window — through the same queue, ticks (the second OK's held back while a double
// press is live, as the watcher's is) and gates as the pins. For the bench console's `key double`; blocks for the presses' length, as PressButton does. While input is held it presses nothing.
void PressOkTwice();

struct TouchPoint {
    bool pressed = false;
    int16_t raw_x = 0, raw_y = 0;  // as the GT911 reports, native landscape
    int16_t x = 0, y = 0;          // on the portrait screen
    int64_t since_us = 0;          // when this press began, from esp_timer
};
TouchPoint LastTouch();
bool TouchReady();
bool Turned180();  // the build option that turns the frame and touch together

}  // namespace lvgl_display
