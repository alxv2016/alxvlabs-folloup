---
name: esp-idf-app
description: FolloUp's ESP-IDF 6.1.1 app on the reTerminal Sticky (ESP32-S3R8, 32 MB flash, 8 MB octal PSRAM, the e-paper glass on SSD1677 or SSD2677, GT911 touch, the UP, DOWN and OK keys, the buzzer) — how it is set up, extended and kept, carried in the skill (references/esp-idf.md) — the ESP-IDF installed (the Espressif Installation Manager's record, the version each tree declares, the latest stable release) and the 6.1 series pinned; docs/STICKY_HARDWARE_SPECS.md as the spec, a pin changed there before board_config.h; the app's shape — main with app_features.def, app_hooks, app_shell, board_config, board, the features folloup and bench_console — and the layering rules E1–E5; adding a feature; LVGL 9 through lvgl_display with esp_lvgl_port's task, tick and lock only; with its lifecycle rules (references/lifecycle-rules.md and lifecycle.md — a screen's OnCreate, OnEnter, OnExit and OnCovered through the router, Push or GoTo, the shared SPI bus the panel and the microSD card hold one lock for, the buzzer's one player, the microphone's one listener, the keys' and the GT911's one reader, the tasks and their priorities, the refresh on LVGL's task, ISRs that defer, the LVGL lock); plus esp_idf.py (doctor, spec, generate, check). Use when adding a feature or a screen's start and stop, writing a task, timer, ISR or boot step, touching the shared bus, the buzzer or the microphone, calling LVGL or the router from outside LVGL's task, when idf.py, the ESP-IDF version or the app's layering is in question, or when the person reports jitter, a ghost after a card read, a bus error or a use-after-free.
metadata:
  scope: project
---

# ESP-IDF app

How FolloUp's firmware for the reTerminal Sticky is set up, how a feature is added to it, and how its features and
screens start, stop and share the board. The setup's principles and their reasons are kept in this skill at
[references/esp-idf.md](references/esp-idf.md) (cited `ESP_IDF_SETUP §n`); the lifecycle rules — start and stop
through the router, the shared parts, tasks, ISRs, the LVGL lock — at
[references/lifecycle-rules.md](references/lifecycle-rules.md), with their reasons in
[references/lifecycle.md](references/lifecycle.md) (cited `LIFECYCLE §n`). This page indexes the setup in one-line
rules and holds its steps. The board's facts come from
[STICKY_HARDWARE_SPECS](../../../docs/STICKY_HARDWARE_SPECS.md) and the app's shape from
[APP_ARCHITECTURE](../../../docs/APP_ARCHITECTURE.md); those docs win over the references, and the references over
this page.

**In the kit.** The script ([scripts/esp_idf.py](scripts/esp_idf.py)) reads the doc prefix and the project's name from
`.agents/project.py`; `verify.py run` runs its layering check when `main/` or `components/` change (ESP_IDF_SETUP §7).
The board's own pin, bus and driver checks are the [`sticky-hardware`](../sticky-hardware/SKILL.md) skill's.

## When to use

- A feature is added — one `FEATURE(<name>)` line in `main/app_features.def`, or in `main/bench_features.def` for a
  bench-only one such as `hw_test` — or a screen joins `components/folloup`.
- A screen's `OnEnter`, `OnExit` or `OnCovered`, a task, an `lv_timer`, an ISR or a boot step is written:
  [references/lifecycle-rules.md](references/lifecycle-rules.md).
- A change touches the shared SPI bus, the buzzer, the microphone, the keys or the GT911.
- LVGL, the router or a widget is called from a console word, a task or an event handler.
- `idf.py` will not run, the ESP-IDF version is in question, or a change crosses the app's layers.

## Rules

### Do

1. **Check ESP-IDF first, and never install it** — `esp_idf.py doctor --latest`; with none, say how to install it
   with EIM and stop (ESP_IDF_SETUP §1).
2. **Keep ESP-IDF on the 6.1.1 series; move to a newer release only with the person's yes**, its migration notes read
   (ESP_IDF_SETUP §1; APP_ARCHITECTURE §5).
3. **Change a pin or a size in STICKY_HARDWARE_SPECS first, then in `board_config.h`** (ESP_IDF_SETUP §2).
4. **Keep the app's shape**: `main` composes, `app_shell` sequences, a feature is one `FEATURE(<name>)` line and
   registers with `app_hooks`, `board` brings the hardware up (ESP_IDF_SETUP §4; APP_ARCHITECTURE §1).
5. **Register, never act, in a feature's `Install()`** — routes in a `kBoardUp` step, tasks in a `kReady` step
   (ESP_IDF_SETUP §4; LIFECYCLE §3). A shared service a feature starts at `kBoardUp`, as the card's mount, makes
   its own tasks at `kReady` or at first use, never in its `Init()`.
6. **Start in `OnEnter`, stop in `OnExit`, and stop look-only work while covered** (LIFECYCLE §1).
7. **Go through each shared part's one owner** — the bus lock, the buzzer's player, the microphone's listener, the
   input watcher (LIFECYCLE §2).
8. **Call LVGL and the router only on LVGL's task or under `lvgl_display::Lock()`** (LIFECYCLE §3).
9. **Edit `sdkconfig.defaults`, never `sdkconfig`**, and change a managed component's version only on purpose, with
   `idf.py update-dependencies` (ESP_IDF_SETUP §3).
10. **Look up ESP-IDF APIs, Kconfig options and components with the Espressif MCP servers** before a web search or
    memory (ESP_IDF_SETUP §6).

### Never

- **Overwrite a file that exists** — the script keeps it and says so; a change to it is a change of its own.
- **Break a layering rule, E1–E5** — features meet only through `app_hooks` (ESP_IDF_SETUP §4).
- **Put driver logic, a protocol or a feature's loop in `app_shell`.**
- **Run an SD transaction inside a refresh, or free `SPI2_HOST`** (LIFECYCLE §2).
- **Register or unregister an event handler while holding a lock a handler takes** — the two wait on each other for
  good (LIFECYCLE §3).
- **Burn an eFuse, or flash a build that would** — the guard denies it, and it is never asked for.

## Procedure

### Adding a feature

1. Create `components/<name>/` shaped like `components/bench_console` (a bench feature) or `components/folloup`
   (FolloUp's screens): `CMakeLists.txt` with `PRIV_REQUIRES app_hooks …`, and `<name>.cpp` defining `<name>::Install()`, which
   registers with `app_hooks` (APP_ARCHITECTURE §4).
2. Register its routes in a `kBoardUp` step and start its tasks in a `kReady` step; write each screen's start and stop
   to [references/lifecycle-rules.md](references/lifecycle-rules.md).
3. Add `FEATURE(<name>)` to `main/app_features.def`, and its row to APP_ARCHITECTURE §1. A bench-only feature — a
   tool for the bench, never shipped, as `components/hw_test` is — goes in `main/bench_features.def` instead: every
   build compiles it, and only the bench build (`sdkconfig.bench`) installs it (APP_ARCHITECTURE §4).
4. `esp_idf.py check`, then the build through `build-run-test` — and the bench build too for a bench-only feature.

### A fresh clone, or a broken environment

1. **ESP-IDF.** `python3 .agents/skills/esp-idf-app/scripts/esp_idf.py doctor --latest`. None: tell the person how to
   install it and stop. A newer release than 6.1.1: tell the person; the pin moves only with their yes.
2. **The spec.** `esp_idf.py spec` reads STICKY_HARDWARE_SPECS' facts and pins; a fact it lacks is a question for the
   person, written to the spec before code.
3. **Build.** In a shell with ESP-IDF activated (the line `doctor` prints): `idf.py set-target esp32s3` once,
   `idf.py reconfigure`, then the build as `build-run-test` gives it. Read the first error, fix it, build again.
4. **On the Sticky**: `build-run-test` and the `bench-runner` agent flash, check the boot and take the glass's frame.

### Generating a new tree

`esp_idf.py generate` writes a project from the templates for a board with no firmware yet — an ST7789 on `esp_lcd`
with the LVGL port, or no display. FolloUp's tree exists and holds the e-paper drivers in the template panel's place, so
`generate` only ever adds missing files here, and never overwrites (ESP_IDF_SETUP §5).

## Checks

```sh
python3 .agents/skills/esp-idf-app/scripts/esp_idf.py doctor --latest   # ESP-IDF on this machine, the latest
python3 .agents/skills/esp-idf-app/scripts/esp_idf.py spec              # STICKY_HARDWARE_SPECS' facts, and what it lacks
python3 .agents/skills/esp-idf-app/scripts/esp_idf.py check             # the layering, E1–E5
python3 .agents/skills/esp-idf-app/scripts/esp_idf.py --test            # the script's own cases
```

The lifecycle rules' own checks — a stop for every start, one owner per shared part, LVGL under its lock — are read,
in [references/lifecycle-rules.md](references/lifecycle-rules.md) → Checks.

- [ ] (script) ESP-IDF found, and its version in the series `main/idf_component.yml` pins
- [ ] (script) The layering rules **E1–E5** (ESP_IDF_SETUP §4) — `check` reports 0 hits
- [ ] Every line of `sdkconfig.defaults` is in the resolved `sdkconfig` after `idf.py reconfigure` — a setting whose
  component the build left out is dropped without a warning
- [ ] `idf.py build` passes with no warning in `main/` or `components/`
- [ ] Every timer and task a changed screen starts in `OnEnter` stops in `OnExit` (LIFECYCLE §1)

## Traps

- **PSRAM, LZ4 or a font is off though `sdkconfig.defaults` turns it on** → under `MINIMAL_BUILD` nothing requires the
  component that defines the option, so it is dropped without a warning → require it where it is used; compare
  `sdkconfig.defaults` with the resolved `sdkconfig` after `idf.py reconfigure` (ESP_IDF_SETUP §8).
- **A feature's network start fails with `ESP_ERR_INVALID_STATE`** → it also calls `esp_event_loop_create_default()`,
  which `main` already made → `main` owns the default loop (ESP_IDF_SETUP §8).
- **A function marked `IRAM_ATTR` no longer links** → IRAM is full (APP_ARCHITECTURE §5) → keep it in flash.
- More traps — the shell, `sdkconfig`, the compile database, `MINIMAL_BUILD`, the shared SPI bus's pins — in
  ESP_IDF_SETUP §8.
- Start, stop, shared-part and threading traps — a timer with no stop, a card read inside a refresh, LVGL off its task
  — in [references/lifecycle-rules.md](references/lifecycle-rules.md) → Traps.

## Sources

| Topic | Where |
| --- | --- |
| The setup's principles, the spec's facts, the app's structure, the rules | [references/esp-idf.md](references/esp-idf.md) |
| Start and stop, shared parts, tasks, ISRs, the LVGL lock | [references/lifecycle-rules.md](references/lifecycle-rules.md), [references/lifecycle.md](references/lifecycle.md) (`LIFECYCLE`) |
| FolloUp's parts, boot order, routes and focus, dependencies | [APP_ARCHITECTURE](../../../docs/APP_ARCHITECTURE.md) §1–§7 |
| The Sticky's chip, memory, pins, the shared bus | [STICKY_HARDWARE_SPECS](../../../docs/STICKY_HARDWARE_SPECS.md) §1–§4 |
| Installing ESP-IDF, EIM, activation | ESP-IDF Programming Guide, Get Started; Espressif Installation Manager docs |
| The build system, `MINIMAL_BUILD`, components, `REQUIRES` | ESP-IDF Programming Guide, Build System |
| Managed components, `idf_component.yml`, `dependencies.lock` | IDF Component Manager docs; ESP Component Registry |
| `sdkconfig.defaults`, Kconfig, partition tables | ESP-IDF Programming Guide, Project Configuration, Partition Tables |
| The LVGL port, LVGL 9 | `espressif/esp_lvgl_port` README; LVGL documentation |
| Releases | github.com/espressif/esp-idf, latest release |
