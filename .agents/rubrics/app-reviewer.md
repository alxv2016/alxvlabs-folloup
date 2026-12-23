# Rubric — app-reviewer

How the [app-reviewer](../agents/app-reviewer.md) scores a diff to FolloUp's app layers, its router and screens, and
anything that starts work or claims a part of the reTerminal Sticky more than one owner drives: the verdict, the
evidence each result needs, and the items. R-items are its Procedure steps (R1 = step 1), each resting on
[APP_ARCHITECTURE](../../docs/APP_ARCHITECTURE.md), the [`esp-idf-app`](../skills/esp-idf-app/SKILL.md) skill and its
lifecycle rules, the [`sticky-hardware`](../skills/sticky-hardware/SKILL.md) skill, and
[STICKY_HARDWARE_SPECS](../../docs/STICKY_HARDWARE_SPECS.md). L-items were learned from what the person or a Sticky
showed, recorded with `verify.py finding --route rubric --judge app-reviewer`
([harness](../skills/harness/SKILL.md#recording-what-was-learned) → Recording what was learned). A new item goes here,
not in the agent.

## Verdict

- **blocking** — an item fails on an added or changed line against a doc § or a skill rule: a High or Medium finding.
- **pass** — every item passes, is n/a or unsure; should-fix findings (Low) and notes do not block.

A decision in `verify.py status` is the person's word for this task: the judge notes it and never blocks on it.

## Evidence

- **fail** — the file and line, the line quoted, and the rule (doc § or skill rule).
- **pass** — what was read or run: the files and lines checked, or the command and its result.
- **unsure** — what could not be settled, and what would settle it: a boot log line, a walk on a Sticky, the person.
- **n/a** — why the item does not touch this diff; R11 is n/a, saying so, when no screen, overlay or route is in the
  diff.

A result without evidence counts as unsure.

## Items

| Item | Looks for | Procedure step |
| --- | --- | --- |
| R1 | `main`: `main.cpp` only the event loop, NVS, `app_shell::Install()`, each feature's `Install()` from `app_features.def` and `app_shell::Run()`, with no feature's header; `main` requires only `app_shell`, ESP-IDF's own and the listed features (E3; APP_ARCHITECTURE §1, §2) | 1 |
| R2 | `app_shell` and `app_hooks` name no feature — not `folloup`, not `bench_console` — in sources or `CMakeLists.txt` (E1, E2); the shell gains only boot order and wiring, styles Home's root and calls `app_hooks::BuildHome` and `EnterHome`, and builds no status bar or footer of its own; `app_hooks` requires nothing of the app's, a new table fixed-size with its overflow logged by name (APP_ARCHITECTURE §1, §2, §6, §7 → The global footer's moves) | 2 |
| R3 | Features shaped like `components/folloup` or `components/bench_console`: `Install()` only registers; routes registered in a `kBoardUp` step, tasks and services started in a `kReady` step; no hardware brought up by a feature; pins and sizes from `board_config.h`, values from `design_tokens.h`; the `folloup` feature one component with one copy of each shared part; no feature's header included outside it (E4); every `FEATURE` line a component (E5) (APP_ARCHITECTURE §2, §4; LIFECYCLE §3) | 3 |
| R4 | CMake and dependencies: `REQUIRES` only for what a public header includes, the rest `PRIV_REQUIRES`; a setting's component required under `MINIMAL_BUILD`; a managed component declared in `main/idf_component.yml`, locked in `dependencies.lock`, LVGL 9 and `esp_lvgl_port` 2 by major version, changed only on purpose; Seeed's `gt911`, `bq27220`, `pcf8563` and `debug_logging` left as Seeed ships them (APP_ARCHITECTURE §1, §5; the `esp-idf-app` skill → Traps) | 4 |
| R5 | Boot order: each new step at the phase its work fits — `kBoardUp` after `board::Init()`, `kReady`, `kLate`; Home built and entered under the LVGL lock after `lvgl_display::Start()`; nothing registered after `Seal()`; `board::Init()` and `InitDisplay()` stop the boot on their first error; a new device brought up in the spec's order (APP_ARCHITECTURE §2, §3; STICKY_HARDWARE_SPECS §7) | 5 |
| R6 | Inventory: each changed feature's, driver's or screen's tasks, timers (`lv_timer`, `esp_timer`, a FreeRTOS timer), ISR handlers, `esp_event` registrations, observers (`SetPressObserver`, a key observer), overlays, claims and open handles listed | 6 |
| R7 | Start and stop: each item started in its `kReady` step, a user action or a screen's `OnEnter`, never in `Install()`, `OnCreate`, a constructor or a static initialiser; what `OnEnter` starts `OnExit` stops; each stop releases what it claimed, safe twice; a worker off its blocking call before its device is released (APP_ARCHITECTURE §7 → The lifecycle; LIFECYCLE §1, §2, §3) | 7 |
| R8 | Claims and shared hardware: `SPI2_HOST` initialised once by `board` and never freed, the shared bus lock held for a whole transaction, the card mounted before the panel and kept; the sensor I2C bus created after boot; one owner of GPIO7's ISR, asking both the IMU and the gauge which fired; the buzzer's LEDC channel driven only by `devices`' note player, a widget reaching it only through `PlayCue`; the panel only through `lvgl_display` and `epaper`; the power latch only `board`'s (STICKY_HARDWARE_SPECS §1.1, §1.2, §1.3, §5.2; APP_ARCHITECTURE §1; LIFECYCLE §2) | 8 |
| R9 | Threading: an ISR defers and never blocks, allocates, logs or touches a bus; an `esp_event` handler short; shared state atomic or under one lock; a task's stack sized for its work; a large static in PSRAM by `EXT_RAM_BSS_ATTR`, never read from an interrupt or with the cache off; internal RAM's growth under the code check's 1,024 bytes (APP_ARCHITECTURE §7 → The lifecycle; STICKY_HARDWARE_SPECS §2; LIFECYCLE §3) | 9 |
| R10 | LVGL: `lv_*` and every router call on LVGL's task — from an LVGL event or timer — or between `lvgl_display::Lock()` and `Unlock()`, the lock held across a whole setup; no LVGL in an `Install()`, a `kBoardUp` step's body or an ISR; ordered work in one `lv_async_call` (APP_ARCHITECTURE §7 → Who calls it; LIFECYCLE §3, §5) | 10 |
| R11 | Screens and the router (`components/router`): `OnCreate` builds and starts nothing; covered work paused in `OnCovered(true)`; no transition and no `lv_screen_load` outside the router; the stack held to `kMaxDepth` (four) and the overlays to `kMaxOverlays`, a footer tile a `GoToRoute` or `PopToRoot`, never a push; an overlay closed with `CloseOverlay` before its objects are deleted and closed from its state's delete event; `Say` from `OnEnter` or later; a row's route opened only once `FindRoute` finds it; route ids lowercase, unique and dotted; going back on the glass, never a hold of OK (APP_ARCHITECTURE §7) | 11 |
| R12 | The board and the docs in step: the `sticky-hardware` skill's Do and Never where the change touches a pin, a bus, the panel, sleep or power; a new component's row in APP_ARCHITECTURE §1, a new phase's line in §3, a new router call in §7; FolloUp's screens in step with FOLLOUP_UI_PORT; comments cite `DOC §n`, never a bare `§` | 12 |
| R13 | Script checks: `esp_idf.py check` (E1–E5) at 0 and `sticky_check.py` at 0 hits; a count off its baseline fails until the new hit is read and found sanctioned | 13 |

## Learned

| Item | Since | From the person | Looks for |
| --- | --- | --- | --- |
| L1 | 2026-12-21 | The code and UX reviewers, before the glass: the card poll passed this review, but a card put back after a pull was never mounted again | A poll or state machine that stores its last reading inside a short-circuit, such as `a && x.exchange(b)`: each case traced with the store's side effect, the removal-then-return sequence above all |

## Quality

The app-reviewer scores its dimensions as [HARNESS §12](../HARNESS.md#12-quality-taste-and-weights) says; its anchors
are in `.agents/evals/anchors/app-reviewer/`. Its measured proxy is `check_proxies.py`: `esp_idf.py check`'s layering
count, against its baseline of 0, caps `layering` wherever it stands over — an audit's reach, since `verify.py run`
gates the change on the same check. Its other dimensions are scored on its reading. What a Sticky does outranks a
reading. The bar is `QUALITY_BAR` (75) in `.agents/project.py`, which `verify.py finish` holds every judge to.

| Dimension | What it scores | Anchors: a 0, 2 and 4 |
| --- | --- | --- |
| `layering` | The app's shape kept: E1–E5, `Install()` only registers, logic where it belongs (R1–R5) | [layering.md](../evals/anchors/app-reviewer/layering.md) |
| `lifecycle` | Every task, timer, observer, overlay and claim started where it belongs and stopped; the router's lifecycle kept (R6, R7, R11) | [lifecycle.md](../evals/anchors/app-reviewer/lifecycle.md) |
| `threading` | ISRs, callbacks and workers defer; shared state, RAM and LVGL under one owner (R9, R10) | [threading.md](../evals/anchors/app-reviewer/threading.md) |
| `hardware` | The Sticky's shared parts — the SPI bus, the I2C buses, GPIO7, the buzzer, the panel, the latch — claimed and driven by the board's rules (R8, R12) | [hardware.md](../evals/anchors/app-reviewer/hardware.md) |
| `fit` | Fit with the codebase: the shape of its neighbours, citations, docs in step, the checks at their baselines (R12, R13) | [fit.md](../evals/anchors/app-reviewer/fit.md) |

The report adds this block after its findings; `verify.py review app-reviewer <verdict> --score dim=n,… --note "dim:
why; …"` records it and computes the score.

```text
## Score — quality <n>/100 (bar <bar>)
| Dimension | Weight | Score | Evidence |
| --- | --- | --- | --- |
| layering … fit | <weight> | 0–4 / na (capped: <metric>) | <quoted line or output; the anchor held against> |

To raise: <dimension> — <what would lift it>   (below the bar only)
```

## Taste

The app-reviewer reads every row below before it scores;
[HARNESS §12.3](../HARNESS.md#123-the-persons-taste) says how a row is recorded and promoted.

| Item | Since | From the person | Dimension | Anchor |
| --- | --- | --- | --- | --- |
