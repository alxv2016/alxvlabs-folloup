# ESP-IDF Setup

How FolloUp's ESP-IDF firmware for the reTerminal Sticky is set up from the board's hardware spec, and why it is
shaped as it is. It covers the installed toolchain and the version it pins, the spec the project is generated from
and the questions that fill it, and the files the project holds. It covers the app's structure — `main`, the features,
`app_hooks`, `app_shell`, the board — and the rules that keep it, the e-paper glass with LVGL, the editor and the
Espressif tools. People read it to know what the setup makes and why; coding agents read it, through the `esp-idf-app`
skill, before they add a feature or change how the app is put together.

**Where it lives.** In the `esp-idf-app` skill, beside the steps, the templates, the script and the lifecycle rules
that apply it — [its SKILL.md](../SKILL.md). The Sticky's own facts — the ESP32-S3R8, its 32 MB flash and 8 MB octal
PSRAM, the CH343P console, the two display controllers, every pin — live in `docs/STICKY_HARDWARE_SPECS.md`, never
here; how FolloUp's firmware is put together lives in `docs/APP_ARCHITECTURE.md`. Source of truth: Espressif's ESP-IDF
Programming Guide and the Installation Manager's docs win for how ESP-IDF behaves; `scripts/esp_idf.py` and the
templates win for what the setup writes; the two docs win for the board and the app.

**Stability.** Cite this doc as `ESP_IDF_SETUP §n`. Do not renumber; add new material under the next free number.

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [The environment](#1-the-environment) | Finding ESP-IDF, the version pinned, activating it, what to do when it is missing |
| 2 | [The hardware spec](#2-the-hardware-spec) | STICKY_HARDWARE_SPECS as the spec, the facts the setup reads, asking for a missing one |
| 3 | [The project](#3-the-project) | The files, `sdkconfig.defaults`, the partitions, managed components, the minimal build |
| 4 | [The app's structure](#4-the-apps-structure) | `main`, features, `app_hooks`, `app_shell`, the board; the layering rules E1–E5 |
| 5 | [The display and LVGL](#5-the-display-and-lvgl) | The e-paper glass, the LVGL port's task, tick and lock, `lvgl_display`, the template's panel |
| 6 | [Editor and tools](#6-editor-and-tools) | clangd, VS Code, the Espressif MCP servers |
| 7 | [In the agent-harness kit](#7-in-the-agent-harness-kit) | What the kit holds for the firmware: the settings, the build skill, the docs, the checks |
| 8 | [Traps](#8-traps) | Symptoms, their causes and their fixes |

---

## 1. The environment

**The firmware is built with an ESP-IDF already on the machine: the setup finds it, reads its version, and keeps the
series `main/idf_component.yml` pins — it never installs one.**

- **Where ESP-IDF lives.** The Espressif Installation Manager (EIM, the `eim` command) is the default and recommended
  installer from ESP-IDF v6.0 on, per Espressif's installation guide; it records every install, its activation script
  and the selected one in `~/.espressif/tools/eim_idf.json`. Older installs sit under `~/esp/` or are named by
  `$IDF_PATH`. Each tree states its own version in `tools/cmake/version.cmake`, so reading it needs nothing sourced.
- **Activating it.** `idf.py` is not on `PATH` until the shell sources the install's activation script
  (`activate_idf_v<version>.sh` from EIM) or its `export.sh`. Every build, flash and monitor runs in such a shell.
- **The version pinned.** FolloUp builds on ESP-IDF 6.1.1, pinned to its series in `main/idf_component.yml`
  (`idf: '>=6.1.1,<6.2'`). The newest stable release is the one on GitHub's latest-release page for
  `espressif/esp-idf`; the Espressif docs' examples name older versions, so the number comes from the release.
- **Moved on purpose.** A newer release is adopted as a change of its own, with its migration notes read and the person's
  yes — never by drifting (APP_ARCHITECTURE §5). Install it with `eim install -i v<version>`, which the person runs or
  approves.
- **Missing.** With no ESP-IDF, the setup stops and says how to install it — EIM's `eim install` installs the latest
  stable release — and does not install it itself: an install is gigabytes in the person's home folder, outside the
  repo.

`esp_idf.py doctor --latest` reports the installs, the one to use with its activation command, and the latest release.

## 2. The hardware spec

**The firmware is built from `docs/STICKY_HARDWARE_SPECS.md`; a pin or a size changes there first, then in
`board_config.h`, never only in code.**

- **Which doc it is.** `esp_idf.py spec` finds a doc in `docs/` named like a hardware spec (`*HARDWARE*`,
  `*BOARD*SPEC*`, `*HW*SPEC*`) that names an ESP32 chip outside the template's `<…>` placeholders — here
  STICKY_HARDWARE_SPECS. It reads two tables by their rows, the firmware facts (STICKY_HARDWARE_SPECS §2) and the pins
  (§3), the first row for a fact winning and a second one reported. The skill's template, `templates/HARDWARE_SPECS.md`,
  is the shape a new spec starts from.
- **The facts the setup reads, and the Sticky's answers.**

| Fact | Why | The Sticky |
| --- | --- | --- |
| Chip | The build target, the toolchain, which pins exist | ESP32-S3, a bare ESP32-S3R8 |
| Flash | The flash size option and the partition table | 32 MB QSPI, QIO at 80 MHz |
| PSRAM | Whether it is on, and octal or quad | 8 MB octal, in the package, at 80 MHz |
| Console | USB Serial/JTAG on the chip, or UART through a bridge | UART0 through the CH343P — GPIO19 and 20 carry the microphone |
| Display | Whether there is LVGL (§5), and the panel's bring-up | SSD1677 on V1.0, SSD2677 on V2.0, in one image |
| Display interface, resolution | The bus and the frame | SPI on `SPI2_HOST`, shared with the microSD card; 800 × 480, held as 480 × 800 portrait |
| Pins | `board_config.h`, one constant per signal | Every GPIO is taken (STICKY_HARDWARE_SPECS §1.1) |

- **What the chip rules out is asked, not passed on**: PSRAM on a chip with none, octal PSRAM off the S3, USB
  Serial/JTAG on a chip without it, a console that names both a USB Serial/JTAG and a UART, a flash size in megabits.
  None applies to the Sticky; the check stays for a spec edited by hand.
- **A fact the spec lacks.** `esp_idf.py spec` lists what is missing; each item is a question for the person. What
  nobody knows yet is written with `[?]` and an open item (STICKY_HARDWARE_SPECS §10).
- **A spec in another shape.** STICKY_HARDWARE_SPECS is read by hand where its prose holds a fact the tables do not;
  its facts go to `generate` as a JSON file (`--facts`), and the spec stays the source.

## 3. The project

**FolloUp is a CMake project with `main/`, its components, the build settings and a partition table; the setup writes
each once and never overwrites a file that exists.**

| File | Holds | Committed |
| --- | --- | --- |
| `CMakeLists.txt` | The project: `project.cmake`, `MINIMAL_BUILD`, the firmware's version, `project(folloup)` | Yes |
| `main/` | `main.cpp`, `app_features.def`, `bench_features.def`, `Kconfig.projbuild`, its `CMakeLists.txt`, `idf_component.yml` | Yes |
| `components/` | `app_hooks`, `app_shell`, `board_config`, `board`, the display drivers, `devices`, `lvgl_display`, `ui`, `widgets`, `router`, `design_tokens`, the features | Yes |
| `sdkconfig.defaults` | The settings that differ from ESP-IDF's defaults, each with its reason | Yes |
| `sdkconfig` | The full configuration, generated from the defaults | No |
| `partitions.csv` | The flash layout: NVS at `0x9000`, one factory app, the archive's index cache | Yes |
| `dependencies.lock` | The resolved versions of the managed components | Yes |
| `managed_components/`, `build/` | Downloads and build output | No |

- **`sdkconfig.defaults` is the source.** `idf.py set-target` and `reconfigure` generate `sdkconfig` from it; an edit
  to `sdkconfig` is lost the next time it is regenerated. After a change to the defaults, `rm sdkconfig && idf.py
  reconfigure` applies it.
- **The partition table** holds NVS, the PHY data and one factory app that ends at 16 MB. The last 8 MB is
  `idxcache`, the archive's index kept in the flash (APP_ARCHITECTURE §12). The 8 MB between them is free for data
  alone. Nothing that runs goes above 16 MB: the quad flash maps only the first 16 MB (STICKY_HARDWARE_SPECS §2). So
  over-the-air updates split the factory slot into `otadata` and two app slots inside the first 16 MB, which a release
  that updates in the field decides (APP_ARCHITECTURE §5). Browser flashing writes the bootloader, the table and
  the app as three parts so NVS is kept (APP_ARCHITECTURE §8).
- **Managed components** — LVGL 9 and `espressif/esp_lvgl_port` 2 — are declared in `main/idf_component.yml`,
  resolved once into `dependencies.lock`, and changed on purpose with `idf.py update-dependencies`. A version range
  names a major release (`^2`), so the lock — not the range — decides the build. Seeed's `gt911`, `bq27220`,
  `pcf8563` and `debug_logging` are kept in `components/` as Seeed ships them (APP_ARCHITECTURE §5).
- **`MINIMAL_BUILD`** builds only `main` and what it requires, so every component a file uses is named in its
  `CMakeLists.txt` and a component nobody requires is not built; ESP-IDF's common components are always built.
- **`idf.py reconfigure` before the first build** writes the compile database the editor reads and downloads the
  managed components; `set-target` runs once, since it regenerates `sdkconfig`.

## 4. The app's structure

**`main` composes, `app_shell` sequences, each feature registers with `app_hooks`, and the board brings the hardware
up: every dependency points at the hooks or down at the board, never at a feature.** FolloUp's parts and what each may
depend on are APP_ARCHITECTURE §1.

- **`main`** does what ESP-IDF requires — the default event loop, NVS — then calls `app_shell::Install()`, each
  feature's `Install()`, and `app_shell::Run()`. It includes no feature's header.
- **A feature is one line.** `main/app_features.def` holds one `FEATURE(<component>)` per feature — `folloup` and
  `bench_console`. The preprocessor reads the lines to declare and call each `<component>::Install()`; CMake reads the
  same lines to make each a requirement of `main`. Wiring a feature therefore cannot drift from building it, and
  deleting the line removes it. `main/bench_features.def` holds the bench build's features the same way — `hw_test`,
  the hardware test: every build compiles them, but `main.cpp` installs them only while
  `CONFIG_FOLLOUP_BENCH_FEATURES` is on (`sdkconfig.bench`), so the shipped image holds none of their code
  (APP_ARCHITECTURE §4).
- **`app_hooks`** is the registry: boot steps by phase (`kBoardUp`, `kReady`, `kLate`), what features add to home
  (`OnHomeBuilt`) and do each time it is entered (`OnHomeEntered`), and the bench console's words (`OnConsoleWord`).
  Registration happens in `Install()`, on the main task, before `Run()` seals it; a late or overflowing registration is
  logged by name and dropped. Its tables are fixed-size, so registering allocates nothing. `Install()` only registers;
  a feature registers its routes in a `kBoardUp` step and starts its tasks and services in a `kReady` step
  (the lifecycle rules, [lifecycle.md](lifecycle.md)).
- **`app_shell`** sequences the boot (APP_ARCHITECTURE §3): seal the hooks, bring the board up, start the glass, LVGL
  and the router, build and enter home, run each phase's steps. It is a component rather than a file in `main/` so that
  every dependency it gains is written into its `CMakeLists.txt` and shows in review. It holds no driver logic, no
  protocol and no feature's loop.
- **`board_config`** holds every pin and size from the spec; **`board`** brings the power latch, the shared SPI bus,
  both I2C buses, the charger and the keys up in the spec's order (STICKY_HARDWARE_SPECS §7) and returns the first
  error, so the shell stops the boot with it in the log.
- **Adding a feature**: a component with `<name>.cpp` defining `<name>::Install()`, which registers with `app_hooks`.
  Add `PRIV_REQUIRES` for what it uses and no header unless another component needs one, then the `FEATURE(<name>)`
  line. `components/folloup` is the shape for a FolloUp screen and `components/bench_console` for a bench feature
  (APP_ARCHITECTURE §4); the template's `hello` feature is the bare shape. A feature that must never ship, as
  `components/hw_test`, takes its line in `bench_features.def` instead, and `verify.py run`'s `bench-build` check
  builds it every run.

The layering check, `esp_idf.py check`, holds these rules:

| Rule | Fails when |
| --- | --- |
| E1 | `app_shell` requires a listed feature |
| E2 | `app_hooks` requires a listed feature or `app_shell` |
| E3 | `main` requires a project component other than `app_shell` and the listed features |
| E4 | A file outside a feature includes one of that feature's headers |
| E5 | `app_features.def` lists a feature that is not a component |

## 5. The display and LVGL

**The Sticky's glass is e-paper driven by the firmware's own drivers; LVGL 9 draws it through `lvgl_display`, and
Espressif's LVGL port runs only LVGL's task, tick and lock.**

- **The drivers.** `board::InitDisplay()` reads the controller's ID and creates the `ssd1677` or `ssd2677` driver on
  the `epaper` bus (STICKY_HARDWARE_SPECS §1.2); one image serves both boards. How each refreshes the glass is
  STICKY_EPAPER_WAVEFORMS.
- **The port has no e-paper path.** `espressif/esp_lvgl_port` runs LVGL's task, its tick and its lock. The rest is
  `lvgl_display`'s: the display, its flush and refresh policy, touch (the GT911) and the three keys
  (APP_ARCHITECTURE §1, §5).
  LVGL draws 8-bit grey, folded to the panel's one-bit or four-level frame (CONTRAST §1; when each is drawn,
  STICKY_EPAPER_WAVEFORMS §3.7).
- **LVGL is touched only under the lock** — `lvgl_display::Lock()` and `Unlock()`, which wrap `lvgl_port_lock`, or
  from LVGL's own task, whose events and timers hold it. The lifecycle rules say who may call what, from where
  ([lifecycle.md §3](lifecycle.md#3-threading)).
- **Screens are the router's** — `components/router` keeps the stack, the overlays and the routes, and loads a screen
  with no transition; on e-paper the refresh is the motion (APP_ARCHITECTURE §7).
- **The template's panel.** `esp_idf.py generate` writes an ST7789 on SPI through `esp_lcd` for a new tree, and a
  `board_display.cpp` that stops the build with `#error` for any other controller. FolloUp's `board_display.cpp`
  holds the e-paper bring-up in its place, and `generate` never writes over it.

## 6. Editor and tools

**The editor reads the build's compile database through clangd, and the agent reads Espressif's docs and component
registry through their MCP servers.**

- **clangd.** `.clangd` points at `build/compile_commands.json` and removes the GCC flags clang rejects on the Xtensa
  ESP32-S3. ESP-IDF ships its own `esp-clangd`, which understands the toolchain's standard library; a system clangd may
  not.
- **VS Code.** `.vscode/settings.json` turns the C/C++ extension's engine off in favour of clangd and names the target;
  it holds one machine's ESP-IDF paths, so git ignores it (`build-run-test` → Editor).
- **The Espressif MCP servers**, in `.mcp.json`: `esp-en-docs` (`https://mcp.espressif.com/docs`) searches the
  ESP-IDF and ESP32-S3 documentation, and `esp-component-registry` (`https://components.espressif.com/mcp`) finds
  components and their versions. Facts about ESP-IDF's APIs, Kconfig options and peripherals come from them before a
  web search or memory; FolloUp's own docs still win for the board's decisions.

## 7. In the agent-harness kit

**The kit holds the firmware's settings, its build skill and its docs; its gates for the board — what is generated,
flashing, eFuses, the hold on a project with no spec — are its guard's, set out in its `HARNESS` doc.**

- **`.agents/project.py`**: `CODE_PATHS` holds `main/`, `components/`, `tests/`, `CMakeLists.txt`,
  `sdkconfig.defaults` and `partitions.csv`; `TARGET` names the Sticky over USB; `CHECKS` holds the build.
- **`build-run-test`** holds the commands: activate, `set-target` once, `reconfigure`, `build`, the host tests, and
  `tests/bench/flash.py` and the bench scripts for the board.
- **Docs**: STICKY_HARDWARE_SPECS and APP_ARCHITECTURE are listed in the README; AGENTS.md's layering line says how
  the parts may depend on each other (§4).
- **`verify.py run`** runs the layering check when `main/` or `components/` change.

## 8. Traps

- **`idf.py: command not found`** → the shell has not sourced ESP-IDF → source the activation script `doctor` prints.
- **An edit to `sdkconfig.defaults` changes nothing** → `sdkconfig` already exists and wins → `rm sdkconfig && idf.py
  reconfigure`.
- **PSRAM, a font or LZ4 is off though `sdkconfig.defaults` turns it on** → under `MINIMAL_BUILD` nothing requires the
  component that defines the option, so the setting is dropped without a warning → require the component where it is
  used; compare `sdkconfig.defaults` with the resolved `sdkconfig` after `idf.py reconfigure`.
- **The editor cannot find any include** → no compile database yet, or a stale one → `idf.py reconfigure`, then
  restart clangd.
- **A component's header is not found under `MINIMAL_BUILD`** → the component is not in this file's `REQUIRES` or
  `PRIV_REQUIRES` → name it there; a header in a public header needs `REQUIRES`.
- **A feature's network start fails with `ESP_ERR_INVALID_STATE`** → it also calls `esp_event_loop_create_default()`,
  which refuses a second call, and `main` made the loop first → `main` owns the default loop; a feature never creates
  it.
- **A function marked `IRAM_ATTR` no longer links** → IRAM is full, 16,384 of 16,384 bytes (APP_ARCHITECTURE §5) →
  keep it in flash, or move another out first.
- **The sensors work until the display starts, then fail** → an unused data pin in `spi_bus_config_t` left at 0 hands
  GPIO0 to the SPI bus → every unused pin `-1` (STICKY_HARDWARE_SPECS §1.2, §8.1).
- **A boot step never runs** → it is registered after `Seal()`, outside `Install()` → register it from the feature's
  `Install()`; the log names the late registration.
