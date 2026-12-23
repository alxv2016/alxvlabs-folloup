# Lifecycle, claims and threading

When a FolloUp screen or feature may start and must stop work, how it shares the Sticky's parts, and which task may
touch LVGL. [lifecycle.md](lifecycle.md) (`LIFECYCLE`) owns the knowledge; this page indexes it, each rule one line
citing the § that holds it. The router's API and its rules are
[APP_ARCHITECTURE §7](../../../../docs/APP_ARCHITECTURE.md#7-screens-routes-and-focus), the board's shared parts
[STICKY_HARDWARE_SPECS §1](../../../../docs/STICKY_HARDWARE_SPECS.md#1-critical-constraints). Those docs win over the
reference, and the reference over this page.

The lifecycle rules of the [`esp-idf-app`](../SKILL.md) skill. The screen rules apply to every route on the router's
stack and every overlay; the shared-part, threading and boot-phase rules apply from the first task a feature starts.

## When to use

- Writing a screen's `OnCreate`, `OnEnter`, `OnExit` or `OnCovered`, its `lv_timer`s or its tasks — Home, Notes,
  To-dos, Follow-ups, Settings, Wi-Fi, Time.
- Starting a task or a timer from a feature, with or without a screen.
- Driving a part others also drive — the panel and the microSD card on the shared SPI bus, the buzzer, the
  microphone, the keys and the GT911, GPIO7's two interrupts.
- Calling LVGL, the router or a widget from a console word, a task, an event-loop handler or an input hook.
- Choosing `PushRoute` or `GoToRoute`; opening an overlay; measuring a widget; deferring work with `lv_async_call`.
- Writing a boot step or an OK hold handler.

## Rules

### Do

1. **Start in `OnEnter`, stop in `OnExit`** — timers, the key observer, tasks, a tuning preset; a leak shows on the
   next screen (LIFECYCLE §1).
2. **Stop look-only work in `OnCovered(true)`, and restart it and read at once on `OnCovered(false)`** (LIFECYCLE §1).
3. **Make every stop safe twice** — a null check that clears the handle (LIFECYCLE §1).
4. **Build controls from what is fitted in `OnCreate`; start nothing there** (LIFECYCLE §1, §6).
5. **Hold `board::LockSharedBus()` for every whole transaction on `SPI2_HOST`, panel or card** (LIFECYCLE §2).
6. **Take the refresh engine before the bus lock, never the reverse** (LIFECYCLE §2).
7. **Sound through `devices::Play` or `lvgl_display::PlayCue`; the buzzer task alone writes LEDC** (LIFECYCLE §2).
8. **Read the keys and the GT911 only through `lvgl_display`'s watcher, observer and hooks** (LIFECYCLE §2).
9. **Set the person's Wi-Fi and Access point switches only from Settings' controls**; put back any panel mode the
   person did not choose (LIFECYCLE §2).
10. **Poll a quick read on an `lv_timer` made in `OnEnter`; put slow work on a task the timer reads** (LIFECYCLE §1).
11. **Call `lv_*`, the router and the widgets only on LVGL's task or between `lvgl_display::Lock()` and `Unlock()`**,
    and hold the lock across a whole setup (LIFECYCLE §3).
12. **Defer from an ISR, a task or an event-loop handler** to a task that takes the lock, or to an `lv_timer` that
    reads the result (LIFECYCLE §3).
13. **Know the boot phase a step runs at** — `kBoardUp` no LVGL, home's builders under the held lock, `kReady` and
    `kLate` take it (LIFECYCLE §3).
14. **Defer building or deleting objects from an input read** — the key observer, a read hook, an OK hold handler —
    with `lv_async_call` (LIFECYCLE §3, §5).
15. **`PushRoute` from a row, `GoToRoute` from a footer tile, `PopToRoot` for Home; keep under `kMaxDepth`**
    (LIFECYCLE §4).
16. **Run layout before measuring in `OnCreate`; put ordered work in one `lv_async_call`** (LIFECYCLE §5).
17. **Keep a pointer across events with `router::Hold`** (LIFECYCLE §5).

### Never

- **Start work, take a part or touch LVGL in a constructor, a route factory or `Install()`** (LIFECYCLE §1, §3, §4).
- **Run an SD transaction inside a refresh, or free `SPI2_HOST`** (LIFECYCLE §2).
- **Write LEDC, read a key pin or poll the GT911 from a feature** (LIFECYCLE §2).
- **Flip the person's Wi-Fi or Access point switch to make room** (LIFECYCLE §2).
- **Call the router, `lv_*` or `devices::Play` from an ISR**, or `lv_*` from a worker task (LIFECYCLE §3).
- **Register or unregister an `esp_event` handler while holding a lock a handler takes** (LIFECYCLE §3).
- **Load screens from a screen, or pass `auto_del = true`** — the router owns transitions (LIFECYCLE §4).
- **Free a popped screen on a timer** (LIFECYCLE §4).
- **Ask `lv_obj_is_valid` of an object that may be gone** (LIFECYCLE §5).

## Procedure — a screen that drives a shared part

LIFECYCLE §6: `OnCreate` builds from what is fitted; `OnEnter` starts through the part's owner; `OnCovered` stops and
restarts look-only work; `OnExit` stops timers and tasks, then lets the part go. `StartCap` and `StopCap` in
`components/folloup/record.cpp` are the timer shape, and Settings' Format SD, asked of `storage_service`, the card on the
shared bus.

## Checks

- [ ] Every timer, task and part a screen starts has its stop in `OnExit`, and in `OnCovered(true)` where it is
  look-only (LIFECYCLE §1).
- [ ] Every panel and card transaction holds the shared bus lock, the engine first (LIFECYCLE §2).
- [ ] Every `lv_*` or router call off LVGL's task sits between `Lock()` and `Unlock()` (LIFECYCLE §3).
- [ ] Every ISR leaves its result for a task and calls nothing that blocks, logs, sounds or touches LVGL or a bus
  (LIFECYCLE §3).
- [ ] `esp_idf.py check` reports 0 hits, and `sticky_check.py` passes (the `sticky-hardware` skill).

## Traps

- **A timer fires into a screen that is gone, or a bench walk crashes on the next tick** → the screen left an
  `lv_timer` running → start in `OnEnter`, stop in `OnExit` (LIFECYCLE §1).
- **The glass ghosts after a card read or write** → an SD transaction ran inside a refresh → hold the shared bus lock
  for the whole transaction (LIFECYCLE §2; STICKY_HARDWARE_SPECS §8.1).
- **The panel stops answering after an SD read** → the SD code freed the bus the panel shares → remove only the card's
  device (LIFECYCLE §2).
- **A tick or a sound stutters or cuts out** → a caller wrote LEDC beside the buzzer task → ask the player
  (LIFECYCLE §2).
- **LVGL state corrupts while appearing to work, or a `LoadProhibited` on an unrelated delete** → `lv_*` from a task
  without the lock, or the lock taken per call → hold it across the whole setup (LIFECYCLE §3).
- **A press feels late while the glass refreshes** → work that belongs on a task ran in an `lv_timer`, or a frame is
  refreshing on LVGL's task → move the work off LVGL's task; the watcher still ticks the press (LIFECYCLE §3).
- **The boot or a task hangs for good, now and then, as an event arrives** → its registration holds the lock its
  handler takes → register outside the lock (LIFECYCLE §3).
- **A crash a moment after an OK hold starts Record** → the handler built objects inside the keypad's read → defer with
  `lv_async_call` (LIFECYCLE §3, §5).
- **A size worked out in `OnCreate` is negative and nothing draws** → measured before layout (LIFECYCLE §5).
- **A push is refused with `ESP_ERR_INVALID_STATE`** → the stack is at `kMaxDepth` → a footer move is `GoToRoute`,
  not `PushRoute` (LIFECYCLE §4).
