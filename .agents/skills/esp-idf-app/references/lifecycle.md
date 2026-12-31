# Lifecycle

Lifecycle, claims and threading in FolloUp's firmware: when a screen or a feature may start and must stop work, how it
shares the parts of the reTerminal Sticky that others also drive, and which task may touch LVGL. It is cited as
`LIFECYCLE §n`. The screen rules (§1, §4, §5) are the router's
([APP_ARCHITECTURE §7](../../../../docs/APP_ARCHITECTURE.md#7-screens-routes-and-focus)). The shared parts (§2) and
threading (§3) hold from the first task a feature starts. The board's own facts are
[STICKY_HARDWARE_SPECS](../../../../docs/STICKY_HARDWARE_SPECS.md), and the refresh is
[STICKY_EPAPER_WAVEFORMS](../../../../docs/STICKY_EPAPER_WAVEFORMS.md). Those docs win over this one, and this one
over [lifecycle-rules.md](lifecycle-rules.md).

**Stability.** Do not renumber; add new material under the next free number.

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [The screen lifecycle](#1-the-screen-lifecycle) | `OnCreate`, `OnEnter`, `OnExit`, `OnCovered`; the two shapes a screen takes; a feature with no screen; what a leak looks like |
| 2 | [Shared hardware](#2-shared-hardware) | The SPI bus the panel and the microSD card share, the buzzer's one player, the microphone's one listener, the keys and the GT911's one reader, GPIO7's one owner; the person's switches |
| 3 | [Threading](#3-threading) | The LVGL lock, the firmware's tasks and their priorities, the refresh, deferring, ISRs, boot phases, input handlers |
| 4 | [Navigation and screens](#4-navigation-and-screens) | Push, Pop, GoTo, PopToRoot; the depth; who loads and frees screens; route factories; overlays |
| 5 | [LVGL 9 pitfalls](#5-lvgl-9-pitfalls) | Layout before size, `lv_async_call` order, a timer outliving its screen, a pointer into a deleted object, work inside a read |
| 6 | [Procedure — a screen that drives a shared part](#6-procedure--a-screen-that-drives-a-shared-part) | The steps in order |

---

## 1. The screen lifecycle

**A screen builds once, starts its work each time it becomes the top screen, and stops all of it each time it stops
being the top one; covered by an overlay, it stops what exists only to be looked at.** The calls are
`router::Screen`'s (`components/router/include/router/screen.h`), or `router::MakeScreen`'s free functions for a
feature written as functions and statics.

| Call | When | Do |
| --- | --- | --- |
| `OnCreate(root, group)` | Once, before the first `OnEnter`, under the LVGL lock | Build the widgets into `root`; add the controls UP and DOWN walk to `group` in walk order; decide which controls to offer from what is fitted (no card, no touch) — start nothing |
| `OnEnter` | It becomes the top screen — pushed, or uncovered by a pop | Start timers, the key observer, a benchmark's preset; say its news |
| `OnExit` | It stops being the top screen — a push over it, a pop, a `GoTo`, a `PopToRoot` | Stop all of it; always after an `OnEnter`, and the pair may repeat |
| `OnCovered(true / false)` | The first covering overlay opens / the last closes — a select sheet, a dialog, the keyboard, the Sticky | Stop what exists only to be looked at, and restart it on uncover; the screen is still the top one and keeps its objects |

- **What `OnEnter` starts, `OnExit` stops** — a leak shows on the *next* screen: a timer that draws into a screen
  gone, a sensor read on the bus while another screen pages, a use-after-free on the next tick
  (APP_ARCHITECTURE §7 → The lifecycle).
- **`OnCreate` starts nothing.** A factory may build a screen that a full stack then refuses, so a timer or a sound
  started there runs for a screen never shown.
- **The two shapes a screen takes**: a quick read — the RTC, the fuel gauge, the SHT40 — is polled by an `lv_timer`
  made in `OnEnter`. Slow work — a card mount, a microphone level,
  a join or a transcription when the logic comes — runs on a task of its own. That task never touches LVGL; it leaves
  its result, and the screen's timer, or an `lv_async_call` made under the lock, shows it.
- **`OnExit` and `OnCovered` can both run on one change**, so every stop is safe to run twice: an `lv_timer_delete`
  behind a null check that clears the handle, as `StopCap` does in `components/folloup/record.cpp`.
- **A feature with no screen keeps the same discipline**: it registers in `Install()`, starts its tasks in a `kReady`
  step (APP_ARCHITECTURE §2 → Do 4), and whatever it starts has a stop — a sleep it enters, a power-off, a
  restart — that ends it.
- **Sleep and power-off end every screen** — `GoTo` to the sleep or off screen exits what stands above home
  (APP_ARCHITECTURE §7), and the panel is put to sleep with its scans settled (`lvgl_display::SleepPanel`).

## 2. Shared hardware

**FolloUp has no claim registry: each part that more than one caller uses has one owner that serialises it — a lock,
a task or a single reader — and a caller goes through that owner, never round it.**

- **The SPI bus.** The e-paper panel and the microSD card share `SPI2_HOST`
  ([STICKY_HARDWARE_SPECS §1.2](../../../../docs/STICKY_HARDWARE_SPECS.md#12-shared-spi-bus-and-display)). Every
  transaction on it, panel or card, holds `board::LockSharedBus()` for its whole length, a recursive mutex. An SD
  transaction inside a refresh ghosts the glass (STICKY_HARDWARE_SPECS §8.1). The bus is created once in
  `board::Init()` and never freed; the card adds and removes only its own device (`esp_vfs_fat_sdcard_unmount`), never
  the bus. With a card inserted, it is brought up before the panel and kept mounted.
- **The refresh engine before the bus.** `lvgl_display` holds its engine mutex for the panel and the scan state, then
  the bus lock inside it. Take them in that order, never the engine while holding the bus.
- **The buzzer has one player.** One task (`buzzer`, in `components/devices`) alone drives the LEDC channel, since
  `ledc_set_duty` and `ledc_update_duty` are not thread-safe. `devices::Play`, `Tick`, `Tone` and `Silence` return at
  once from any task but an ISR, and a new request cuts the sound playing — a tick never waits behind a melody. No
  caller writes LEDC itself. A widget sounds an outcome through `lvgl_display::PlayCue`, which the shell maps to a
  sound word (APP_ARCHITECTURE §1); the press's tick is the input watcher's (FEEDBACK §10).
- **The microphone has one owner and one user at a time.** `microphone_service` owns the channel and `PDM_EN`
  (STICKY_HARDWARE_SPECS §4.2). `devices::StartListening` to `StopListening`, or `ListenLevel` whole, go through it.
  A second listener while one or a capture holds it gets `ESP_ERR_INVALID_STATE`. A screen that listens stops in
  `OnExit`.
- **The keys and the GT911 have one reader** — the input watcher, `eink_input` in `lvgl_display`. It polls UP
  (GPIO5), DOWN (GPIO6) and OK (GPIO4) and the touch panel every 10 ms, ticks on each press, and queues each change for
  LVGL's read callbacks to replay. No feature reads a key pin or the GT911 itself; it observes through
  `SetKeyObserver`, the read hooks or the OK hold's handlers.
- **GPIO7 has one owner.** The IMU's `INT1` and the BQ27220's `GPOUT` share it; whoever attaches its ISR asks both
  devices which fired (STICKY_HARDWARE_SPECS §1.3). The GPIO ISR service is installed once, in `board::Init()`.
- **An I2C bus is shared through its driver.** One `i2c_master` bus handle per bus — the sensor bus and the touch bus,
  `board::SensorBus()` and `TouchBus()` — and one device handle per part; each transaction is short, and none is
  made from an ISR.
- **The person's switches are theirs.** Settings' Wi-Fi and Access point toggles are set only from that screen's
  controls; no feature flips one to make room for its own work (FOLLOUP_UI_PORT §15). Put back on exit any panel mode
  the person did not choose — a benchmark's tuning preset, a forced grey.

## 3. Threading

**LVGL is single-threaded: call `lv_*`, the router and the widgets only on LVGL's task, or from another task between
`lvgl_display::Lock()` and `Unlock()`.** A call from the wrong task corrupts LVGL's state and usually appears to
work. The lock is `esp_lvgl_port`'s, a recursive mutex; the router takes no lock of its own
(APP_ARCHITECTURE §7 → Who calls it).

- **The firmware's tasks**, by priority:

| Task | Priority | Owner | Does |
| --- | --- | --- | --- |
| `buzzer` | 6 | `devices` | Plays one sound at a time on LEDC; above the watcher, so a tick reaches the coil within a switch of the press |
| `eink_input` | 5 | `lvgl_display` | Polls the keys and the GT911 every 10 ms, ticks, queues changes; above LVGL's, so a press is read while a refresh holds LVGL's |
| LVGL's task | 4 | `esp_lvgl_port` | LVGL's timers and rendering, the read callbacks, and the flush, which sends the frame to the panel; the screens' card writes, and the one `.txt` that Details, the Sticky's follow-up and Vibe check's idea on show read as they are shown (FOLLOUP_UI_PORT §19, Whole words); at power-off, a copy of the archive's index still due to the flash (`archive::FlushCache`; APP_ARCHITECTURE §12) |
| `epaper_scan` | 3 | `lvgl_display` | The SSD1677's scans, the clean-up at rest (STICKY_EPAPER_WAVEFORMS §3.3) |
| `httpd` | 3 | `web_portal` | The setup page's HTTP server on the access point alone, while it is up; under LVGL and the input watcher, so a page load never delays a refresh or a key (APP_ARCHITECTURE §10) |
| `portal_dns` | 3 | `web_portal` | The setup page's captive DNS, answering the access point's address, beside `httpd`; started and stopped with it, and retried by a 2 s `esp_timer` while either half is down (FOLLOUP_UI_PORT §19) |
| `bench_console` | 2 | `bench_console` | The bench console's words on UART0, its own and the features'; takes the lock around any `lv_*` |
| `hw_test_pages` | 2 | `hw_test` | The bench build only: the `pages [n]` walk through the hardware test's screens, started by the word and ended after n or at `stop`; takes the lock around each push and pop |
| `storage` | 2 | `storage_service` | Format SD, from its queue, with the shared bus held a step at a time; created at the first Format SD, not at boot. The card's other operations hold the bus on their caller's task (FOLLOUP_UI_PORT §19) |
| `arc_refresh` | 2 | `recording_archive_service` | The card's scan, or its read against the flash's copy of the index: started by `RefreshAsync()` (at `kReady` behind a boot from the copy, and when Archive's count is unknown), by a write the archive's index cannot follow, and by an Archive whose move failed; one at a time, it scans again for a request made while it ran, and ends with the last; it runs the consumer's event handler — `folloup`'s live model, which takes the lock before drawing Home |
| `arc_move` | 2 | `recording_archive_service` | Archive's moves on the card, five recordings a hold of the bus, on a PSRAM stack; ends with the Archive; runs the progress handler and the event handler (APP_ARCHITECTURE §12) |
| `arc_scan` | 2 | `recording_archive_service` | Scan files: the whole card read again in holds of the bus of about 1 s, on a PSRAM stack; started by `StartScan()`, it waits for any other read of the card, ends with the read or within a recording of `StopScan()`, and runs the progress handler and the event handler; never beside an Archive (APP_ARCHITECTURE §12) |
| `arc_cache` | 1 | `recording_archive_service` | Writes the index's copy to the flash once no change has come for 3 s, on an internal stack; ends when nothing is due |
| `live_status` | 2 | `folloup` | Reads card detect every 2 s, mounting or dropping a card that came or went; reads the battery and charging once a minute; redraws Home under the lock when either changed; lists the card when the lists are due, with no lock held, and swaps Follow-ups', Notes' and To-dos' lists and Vibe check's ideas in and redraws the one on top under the lock; Vibe check redrawn there reads a new idea on show's one `.txt` from the card, in one hold (FOLLOUP_UI_PORT §19, Whole words) |

- **The refresh blocks LVGL's task.** The flush callback sends each frame on LVGL's own task, under the engine mutex
  and the bus lock, so no key read and no `lv_timer` runs while a refresh is on the glass. A long refresh is a long
  pause for every timer; a full refresh is asked with `lvgl_display::RequestFull()`, never by drawing round the policy
  (STICKY_EPAPER_WAVEFORMS §3.7).
- **Defer anything from another task to LVGL**: take the lock around a short, whole piece of work, or leave the result
  (an atomic, a queue, a task notification) for an `lv_timer` to read. A worker task never calls `lv_*`.
- **Hold the lock across all of a setup**, never per call — two tasks inside LVGL at once ends in a `LoadProhibited`
  or a watchdog panic on an unrelated delete.
- **An ISR does the least it can and leaves its result for a task** — a notification, a queue, a semaphore or an
  atomic. It never blocks, allocates, logs, calls `lv_*` or the router, plays a sound or touches a bus. FolloUp's own
  code attaches no ISR today: the keys and the touch panel are polled.
- **Never register or unregister an `esp_event` handler while holding a lock a handler takes.** Both calls wait for the
  loop's own lock, which the loop holds for the whole of each handler, so the two wait on each other for good. An event
  handler runs on the loop's task, never LVGL's, and stays short.
- **Boot phases** (APP_ARCHITECTURE §3): `Install()` only registers. `kBoardUp` steps run before the glass and LVGL
  exist — no `lv_*`; register routes there. `FirstScreen` and each `OnHomeBuilt` builder run inside
  `lvgl_display::Start` with the lock held. Call `lv_*` freely there, but never wait on LVGL's task and never unlock.
  `kReady` and `kLate` steps run on the main task with LVGL's task running, so take the lock around any `lv_*`.
- **An input handler runs where its source runs.** The key observer, the read hooks and the OK hold's handlers run on
  LVGL's task under the lock, inside a read: they stay short, and one that builds or deletes objects defers it with
  `lv_async_call` (`components/folloup/record.cpp`). A bench word arrives on the console task and takes the lock
  itself (`Locked` in `components/folloup/folloup.cpp`).
- **A service's handler runs on the service's task, whose stack is sized for the service's work, not for drawing.**
  It takes the lock only to hand the drawing to LVGL's task with `lv_async_call`, the outcome in the call's argument
  (`OnNetworkTime` in `components/folloup/live_model.cpp`, `DrawSoon` in `components/folloup/live_wifi.cpp`).
- **A large static stands in PSRAM** (`EXT_RAM_BSS_ATTR`) and is never read from an ISR or while a flash write has the
  cache off (STICKY_HARDWARE_SPECS §2).
- **A new task's stack goes in PSRAM unless the task writes or reads flash, NVS among it, or enters light or deep
  sleep** — `xTaskCreateWithCaps(..., MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)`, and `vTaskDeleteWithCaps(nullptr)` if it
  ends itself. A task that must stay internal says why in a comment. Of the tasks above, LVGL's and `bench_console`
  stay internal (APP_ARCHITECTURE §11, Task stacks).

## 4. Navigation and screens

- **A row opens a screen with `PushRoute`; a footer tile moves across with `GoToRoute`**, which replaces every screen
  above home, so the stack does not grow with each visit. Home's tile calls `PopToRoot`. The stack stops at
  `router::kMaxDepth`, four — home, a screen, a sub-screen and one over it (APP_ARCHITECTURE §7).
- **The router owns transitions**: a screen never loads screens itself (`lv_screen_load` is the router's alone), and
  nothing passes `auto_del = true` — LVGL would free the old screen while its timers still tick.
- **A popped screen is freed from an `lv_async_call`**, after the event that popped it — never on a timer, never in
  that event.
- **A route factory constructs and returns** — `{"settings.wifi", factory}`; widgets belong in `OnCreate`. A factory
  returns `nullptr` to refuse a param.
- **Every router call holds the LVGL lock** — from an LVGL event or timer, which hold it, or between `Lock()` and
  `Unlock()` on another task, as the bench console's page walk does.
- **An overlay is not a screen.** The select sheet, the dialog, the keyboard and the Sticky open with `OpenOverlay`
  and close with `CloseOverlay`; the screen under them hears `OnCovered`, never `OnExit`. A screen change dismisses
  the overlays first. An overlay closes its `router::Overlay` from its own state's delete event too, so a screen
  deleted under it never leaves it on the stack.

## 5. LVGL 9 pitfalls

- **`lv_obj_get_width()` and `lv_obj_get_height()` in `OnCreate` read 0** — LVGL 9 runs no layout for them. Call
  `lv_obj_update_layout()` first, as Home's greeting does, or derive the size from `design_tokens.h`. A size worked out
  before layout comes out negative and nothing draws.
- **Work that must run in order goes in one `lv_async_call`** — each call is its own `lv_timer`, inserted at the head
  of the list, so a second call runs first.
- **A timer outliving its screen draws into freed memory** — delete it in `OnExit`, and in the delete event of what it
  points at.
- **Never ask `lv_obj_is_valid` about an object that may be gone** — LVGL 9.6's walks the object's parents, so it
  reads the very memory it asks about. Keep a pointer across reads or events with `router::Hold(&slot, obj)`, which
  clears the slot when LVGL deletes the object, and let go with `Hold(&slot, nullptr)`.
- **Building or deleting objects inside an input read** — a read hook, the key observer, an OK hold's handler —
  changes the tree LVGL is walking for that read → defer it with `lv_async_call`.
- **A screen's root is press-locked**, and a press keeps its control however far the finger slides; slide-off is the
  router's, decided at the lift (APP_ARCHITECTURE §7 → Slide-off).

## 6. Procedure — a screen that drives a shared part

1. **`OnCreate`**: build the controls from what is fitted — a card inserted, touch answering; start nothing.
2. **`OnEnter`**: start the timers and tasks that use the part; a card or the microphone is taken through its owner
   (§2), and a sound is asked of the buzzer's player, never of LEDC.
3. **`OnCovered(true)`**: stop look-only timers. **`OnCovered(false)`**: restart them and read at once
   (`lv_timer_ready`).
4. **`OnExit`**: stop timers and tasks first — a task must be off its blocking read or write — then let go of the part:
   unmount the card's device, `StopListening`, put back a tuning preset.
5. Write what the screen starts and stops in its section of FOLLOUP_UI_PORT, and model it on `StartCap` and `StopCap`
   in `components/folloup/record.cpp` (a timer) and Settings' Format SD, asked of `storage_service` (the card on the
   shared bus).
