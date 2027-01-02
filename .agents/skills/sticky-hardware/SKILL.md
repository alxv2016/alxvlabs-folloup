---
name: sticky-hardware
description: Works on the firmware for the Seeed reTerminal Sticky — the ESP32-S3R8 board with a 3.97-inch 800 x 480 e-paper panel (SSD1677 on V1.0, SSD2677 on V2.0), GT911 touch, the UP, DOWN and OK keys, BQ27220 fuel gauge, BQ25616 charger, PCF8563 RTC, LSM6DS3TR-C IMU, SHT40, PDM microphone, buzzer, MicroSD on a shared SPI bus, and a PWR_HOLD/PWR_LOCK power latch — from docs/STICKY_HARDWARE_SPECS.md and docs/STICKY_EPAPER_WAVEFORMS.md — the Never list first (a GPIO outside board_config.h, a build per revision, spi_bus_free, a windowed SSD1677 image refresh, an OTP-programming or voltage command, an SSD2677 command off its allow-list, the gauge's data memory, the strapping pins, an eFuse or one-time memory), a task lookup to the one section by subsystem, one-line rules, the bring-up, display, peripheral and sleep steps, the review steps the sticky-hardware judge runs (R1–R8), diagnosing a symptom, keeping the spec true, and sticky_check.py (the spec's pins against board_config.h, the shared-bus and pin rules in C/C++, and the commands the display drivers may send); render cost, memory placement and the stress walk are the render-perf skill's. Use when writing, changing or reviewing board bring-up, a driver or service for any of those parts, a pin, the e-paper refresh, controller detection, sleep, wake or power-off, battery or charging code; when supporting V1.0 and V2.0 in one image; when a symptom matches the spec's traps (ghosting, touch reporting 2048 x 2048, sensors failing after the display starts, BUSY timeouts on V2.0, battery current ten times too high, the board staying on after shutdown); when a hardware fact is learned; or asked about a Sticky pin, part, rail or revision.
metadata:
  scope: project
---

# reTerminal Sticky hardware

How firmware meets the reTerminal Sticky: the rules that keep the board, the boot, the glass and the shared bus
working, the steps for bring-up, display, power and sleep work, the review of a change to any of them, and the check
that keeps code and spec in step. The facts and their reasons live in
[STICKY_HARDWARE_SPECS](../../../docs/STICKY_HARDWARE_SPECS.md), cited `STICKY_HARDWARE_SPECS §n`, and how the glass
is refreshed in [STICKY_EPAPER_WAVEFORMS](../../../docs/STICKY_EPAPER_WAVEFORMS.md), cited `STICKY_EPAPER_WAVEFORMS
§n`; this page condenses them in one-line rules and holds the steps. The docs win if this skill and one disagree — fix
the skill. The `sticky-hardware` agent works from this skill, and in review it is the judge `verify.py run` names when
the board, a display driver, the devices, the spec or `sdkconfig.defaults` change, scored against
[its rubric](../../rubrics/sticky-hardware.md). The firmware's structure, layering and lifecycle rules are the
[`esp-idf-app`](../esp-idf-app/SKILL.md) skill's; what a frame costs, where memory and stacks go, and the stress walk
are [`render-perf`](../render-perf/SKILL.md)'s; building and flashing are
[`build-run-test`](../build-run-test/SKILL.md)'s; every change runs through [`harness`](../harness/SKILL.md).

**ESP-IDF facts come from the Espressif docs MCP** (`esp-en-docs`, `search_espressif_sources`) — APIs, Kconfig, SPI,
LEDC, sleep and wake — before a web search or memory; the spec still wins for the board's own facts.

## When to use

- Bringing the board up, or changing what `board::Init()` does or the order it does it in.
- Writing or changing a driver or service for the panel, touch, keys, gauge, charger, RTC, IMU, SHT40, microphone,
  buzzer or MicroSD card.
- Choosing, moving or reading a pin; adding a peripheral.
- Any e-paper refresh work, and anything that must run on both V1.0 (SSD1677, glossy) and V2.0 (SSD2677, matte).
- Light sleep, deep sleep, wake sources, power-off, the power latch, charging and battery readings.
- Reviewing a diff that touches any of the above — the review steps below.
- A symptom listed in the spec's traps, or a new one on the board; a hardware fact learned.

## Task lookup

Find the row, read that one section; never the whole spec to wire one driver.

| I need… | Section |
| --- | --- |
| What breaks the board, the boot or the bus | STICKY_HARDWARE_SPECS §1 — §1.1 pins and boot, §1.2 the shared SPI bus and display, §1.3 power, sensors and touch |
| The chip, flash, PSRAM, the console, the panel's facts, revisions | STICKY_HARDWARE_SPECS §2 |
| **Pins and boot** — a GPIO, its level and pulls; whether a pin is free (none is) | STICKY_HARDWARE_SPECS §3, §1.1 |
| **The glass** — the panel's pins | STICKY_HARDWARE_SPECS §3.1 |
| The SSD1677 and the SSD2677 side by side: ID, BUSY, reset, timeout | STICKY_HARDWARE_SPECS §4.5 |
| Display timing, the clocks | STICKY_HARDWARE_SPECS §4.3; STICKY_EPAPER_WAVEFORMS §2 |
| What a driver may send each controller | STICKY_EPAPER_WAVEFORMS §2 |
| The SSD2677's partial window, the SSD1677's OTP waveforms and scans | STICKY_EPAPER_WAVEFORMS §3.1, §3.2, §3.3 |
| Which refresh a frame gets; presets | STICKY_EPAPER_WAVEFORMS §3.4, §3.5 |
| The SSD2677's RAM waveform | STICKY_EPAPER_WAVEFORMS §3.6 |
| A refresh's measured time | STICKY_EPAPER_WAVEFORMS §4.1 (V2.0), §4.2 (V1.0) |
| Ghosting, fading black, the screenshot against the ink | STICKY_EPAPER_WAVEFORMS §6.1, §6.2 |
| **Touch** — the GT911's pins, address, reset | STICKY_HARDWARE_SPECS §3.2, §4.2 |
| **The keys** — UP (GPIO5), DOWN (GPIO6), OK, the power key (GPIO4) | STICKY_HARDWARE_SPECS §3.4, §3.5, §9 |
| **The buzzer and the microphone** | STICKY_HARDWARE_SPECS §3.4, §4.2 |
| **The MicroSD card** and its detection | STICKY_HARDWARE_SPECS §3.3, §1.2 |
| **Sensors** — the I2C buses, addresses, the IMU, SHT40, RTC, gauge | STICKY_HARDWARE_SPECS §4.1, §4.2, §4.4 |
| **Power** — rails, the latch, power-off, the charger | STICKY_HARDWARE_SPECS §5.1, §5.2, §5.3, §5.4 |
| **Sleep and wake** — light sleep, deep sleep, the IMU, the chip's light sleep until OK and what its caller holds | STICKY_HARDWARE_SPECS §6.1, §6.2, §6.3, §6.4, §6.5 |
| Bring-up order | STICKY_HARDWARE_SPECS §7 |
| A symptom and its cause | STICKY_HARDWARE_SPECS §8.1 display and bus, §8.2 touch, §8.3 power, battery and boot |
| The enclosure and its controls | STICKY_HARDWARE_SPECS §9 |
| What is unverified | STICKY_HARDWARE_SPECS §10; STICKY_EPAPER_WAVEFORMS §7 |

## Rules

### Never

- **Hard-code a GPIO number outside `board_config.h`** — this skill's rule, which `sticky_check.py code` enforces — or
  pick a pin without checking the spec, where every GPIO is taken.
- **Build per revision or choose the controller at compile time** — one image runs on both.
- **Call `spi_bus_free()` or a second `spi_bus_initialize()`** from the panel or the card.
- **Write a windowed image refresh on the SSD1677** — stale RAM outside the window lights up on the next refresh; its
  scans upload a window only because each clears the last scan's masks with it (STICKY_EPAPER_WAVEFORMS §3.3). The
  SSD2677's partial window is its own: partial mode drives the box alone (STICKY_EPAPER_WAVEFORMS §3.1).
- **Send an OTP-programming command or a gate, source or VCOM voltage to either controller, or the SSD2677 a command
  off its allow-list** — Seeed's sends, its partial window (`0x83`), the RAM waveform (`0x20`) and the OTP read
  (`0x92`, in a bench build only); `sticky_check.py otp` enforces it (STICKY_EPAPER_WAVEFORMS §2).
- **Write the BQ27220's data memory** — the stock profile is read, scaled, and left alone (STICKY_HARDWARE_SPECS §1.3).
- **Add a pull to GPIO0, GPIO3, GPIO45 or GPIO46, or drive them before boot completes** (STICKY_HARDWARE_SPECS §1.1).
- **Plan on native USB or external JTAG** — GPIO19 and GPIO20 carry the microphone, GPIO39–42 the charger and touch
  (STICKY_HARDWARE_SPECS §1.1).
- **Claim power-off, an RTC wake or a V2.0 behaviour works from reading code** — those are open items until a board
  shows them.
- **Burn an eFuse or any one-time memory, or ask to** — by a command, a setting that burns one at the first boot, or a
  controller's OTP program; the guard denies it, and only the person brings it up (AGENTS.md rule 14). Flashing,
  erasing and writing below the app need no yes; the guard logs each.
- **Write a suspected fault into the spec as fact** — what a board does wins; track it as an open item.

### Do

1. **Take every pin from `board_config.h`, and change the spec's pin table first** — the code follows the doc, never
   the reverse (STICKY_HARDWARE_SPECS §3; ESP_IDF_SETUP §2, in the `esp-idf-app` skill).
2. **Ship one image for V1.0 and V2.0** — read the controller's ID at start-up (`0x70`, one byte; `0x07` is the
   SSD2677) and start that controller's driver; a failed read is an error (STICKY_HARDWARE_SPECS §1.2).
3. **Set BUSY's polarity, the reset pulse and the busy timeout from the detected controller** — they differ, and a
   wrong BUSY level times out or returns at once (STICKY_HARDWARE_SPECS §4.5).
4. **Initialise `SPI2_HOST` once at board start-up, with every unused data pin `-1`, and never free it** — a 0 hands
   GPIO0 to the bus and breaks the sensors (STICKY_HARDWARE_SPECS §1.2).
5. **Hold the shared bus lock for a whole transaction, and, with a card inserted, mount it before the panel starts and
   keep it mounted** — an SD transaction inside a refresh ghosts the panel (STICKY_HARDWARE_SPECS §1.2, §7).
6. **Send the SSD1677 the whole frame on every image refresh, the SSD2677 a partial's changed box through its partial
   window, and force a full refresh after 20 partials** — the SSD1677 drives whatever its RAM holds, the SSD2677's
   partial mode drives the box alone; the 20-partials rule is proven on the SSD1677, and no ghost was seen before it on
   the SSD2677 (STICKY_HARDWARE_SPECS §1.2, §4.2; STICKY_EPAPER_WAVEFORMS §3.1, §3.4).
7. **Hold the power latch first in bring-up, and pulse it with `gpio_set_level()` on pins configured once** — GPIO45
   and GPIO46 are strapping pins (STICKY_HARDWARE_SPECS §5.2, §7).
8. **Clear and disable the PCF8563's alarm and timer interrupts before releasing the latch** — `RTC_INTn` is
   `VDD_3V3_ENn`, and an asserted interrupt powers the board on, as the RTC wake shows (STICKY_HARDWARE_SPECS §5.2,
   §5.3). One release leaves them: a failed PSRAM test's, before the sensor bus is up (STICKY_HARDWARE_SPECS §7.1).
9. **Drive `PWR_HOLD` and `PWR_LOCK` high through light sleep** — the board loses power on battery otherwise
   (STICKY_HARDWARE_SPECS §6).
10. **Hold every output through deep sleep and release the holds on wake** — Seeed's practice; ours holds `EP_PWR_EN`
    low, the panel unpowered — the glass keeps its image and the board wakes on both boards (STICKY_HARDWARE_SPECS
    §6).
11. **Reset the GT911 with the INT sync pulse, and again after light sleep** — without it the controller answers its ID
    but never scans (STICKY_HARDWARE_SPECS §7, §8.2).
12. **Divide the BQ27220's current and capacity by 10 when `DesignCapacity` reads 7500, and never reprogram the gauge**
    (STICKY_HARDWARE_SPECS §1.3).
13. **Create the sensor I2C bus only after boot, and give GPIO7 one owner** — GPIO0 is a boot strap, GPIO7 carries two
    interrupts (STICKY_HARDWARE_SPECS §1.1, §1.3).
14. **Enable GPIO11's internal pull-up for card detection** — the board fits none (STICKY_HARDWARE_SPECS §3.3).
15. **Leave the touch pins low or floating while `TP_3V3` is off** — their pull-ups would back-power the panel
    (STICKY_HARDWARE_SPECS §1.3).
16. **Run every display change on a V1.0 and a V2.0 board before handing it over** — this skill's gate, because the
    controllers share no command set and V2.0's behaviour is still open (STICKY_HARDWARE_SPECS §4.5, §10).
17. **Write what the board showed into the spec** — a new trap to its traps; a settled open item to its owning section,
    the item deleted (STICKY_HARDWARE_SPECS §8, §10; DOCUMENTATION_GUIDELINES §4.3).

## Procedure

### Bringing the board up

1. Generate or read `board::Init()` against the order in STICKY_HARDWARE_SPECS §7: the latch, power and the sensor bus,
   the buzzer, the card, the panel (detect, then its driver), touch, the IMU and SHT40, Wi-Fi, the microphone, the
   buttons.
2. Take each step's pins, levels and delays from STICKY_HARDWARE_SPECS §3 and §4; a value the spec lacks is a question
   for the person, written to the spec before the code.
3. `python3 .agents/skills/sticky-hardware/scripts/sticky_check.py` — 0 hits.
4. Build and flash through `build-run-test` — no yes needed, the guard logs it; read the boot log for the detected
   controller, the GT911's resolution (480 x 800) and the sensors.

### Display work

1. Keep both drivers behind one panel interface; the detection and the per-controller values come from
   STICKY_HARDWARE_SPECS §4.5.
2. Feed the SSD2677 a waveform temperature — the SHT40's at start-up, or the controller's own (STICKY_HARDWARE_SPECS
   §4.5).
3. Run the change on a V1.0 and a V2.0 board: a full refresh, partials up to the forced full refresh, greyscale, sleep
   and wake — the bench build's hardware test has a screen for each and times every preset with `bench` (Sources). A walk by the bench scripts that passes stands for the sign-off on each board; what only the ink shows —
   ghosting, the greys, a pale edge, black fading — goes on the "Judge on the target" list for the person
   (STICKY_EPAPER_WAVEFORMS §6.2). What V2.0 shows settles its open items (STICKY_HARDWARE_SPECS §10).

### Adding a peripheral or moving a pin

1. Read STICKY_HARDWARE_SPECS §1.1 and §3 — find the pin the change gives up, or plan an I/O expander.
2. Change the spec's pin table, then `board_config.h`, in the same change.
3. `sticky_check.py pins` — 0 hits.

### Sleep and power-off

1. Follow STICKY_HARDWARE_SPECS §5.3 for the order before the latch release and §6 for the sleep holds and wake
   sources; a light sleep follows §6.4 and §6.5 — the panel asleep, the glass held, LVGL's lock taken and its tick
   stopped, the touch bus held, OK alone armed, and touch restarted after the wake.
2. Test on battery alone — USB keeps the rail up through D2, so on the bench a power-off never cuts the rail and a
   latch let go in light sleep goes unseen (STICKY_HARDWARE_SPECS §5.3, §6).
3. What the board shows settles the matching open item in STICKY_HARDWARE_SPECS §10: write the result into the owning
   section and delete the row; the `doc-writer` agent's curate mode proposes it.

### Reviewing a change

The `sticky-hardware` judge's steps; each scores as its R-item in [the rubric](../../rubrics/sticky-hardware.md).
Review edits nothing; every finding quotes the line and names the rule.

1. **The script checks** — `sticky_check.py` (pins, code, otp) and its `--test`, each at its baseline of 0 (R1).
2. **The Never list** — every pin, bus call, command, register and strap the diff touches read against Never and
   STICKY_EPAPER_WAVEFORMS §2; a breach is blocking whatever else passes (R2).
3. **The spec first** — every pin, address, level, delay and timing the diff writes found in STICKY_HARDWARE_SPECS and
   taken through `board_config.h`; a new fact written into the spec in the same change (R3; Do 1).
4. **The controller and the part** — each command against its datasheet, Seeed's sequence or the person's exception;
   BUSY, reset and timeout from the detected controller; the clocks; the gauge's scaling; the GT911's sync pulse
   (R4; Do 2, 3, 11, 12).
5. **Bring-up and sharing** — the order of STICKY_HARDWARE_SPECS §7; the shared SPI bus, its lock and the card before
   the panel; the sensor bus after boot and GPIO7's one owner; the latch, the RTC's interrupts, the sleep holds; the
   refresh rules (R5; Do 4–15). Claims on the bus, the buzzer and the refresh task are the `esp-idf-app` skill's
   lifecycle rules, which the `app-reviewer` judges.
6. **Failure paths** — a device absent, a failed ID read (an error, never a fallback), a bus or BUSY wait that hangs:
   each answered without a spin, a stall of LVGL's task or a retry loop; the traps of STICKY_HARDWARE_SPECS §8 and
   STICKY_EPAPER_WAVEFORMS §6 read for each part touched (R6).
7. **Tags** — every figure tagged by how it is known, and none stretched: a `screenshot.py` frame is not the ink, a
   boot that ran is `[FW]` and not `[SEEN]`, one board is not both (R7; STICKY_EPAPER_WAVEFORMS §6.2).
8. **The spec kept true** — a suspected fault an open item; a closed item's outcome in its section; a display, sleep or
   power change named for a V1.0 and a V2.0 under "For the unit" (R8; Do 16, 17).

### A symptom on the board

1. Find it in STICKY_HARDWARE_SPECS §8 (or STICKY_EPAPER_WAVEFORMS §6 for the glass) and apply its fix.
2. On any glass symptom, flash Seeed's demo before a bisect or a driver change — the panel may show it too
   (STICKY_HARDWARE_SPECS §8.1).
3. A new one: find the cause, name the one measurement that tells it apart, then add it to §8 as symptom → cause → fix,
   with its source tag, and record the lesson with `verify.py finding`.

### Keeping the spec true

1. Find the fact's owning section in the task lookup; a fact never gets a second home.
2. Write it with its tag and source, and close the open item it answers: its outcome goes into the section, and the row
   leaves §10 (DOCUMENTATION_GUIDELINES §4.3).
3. Change `board_config.h` when a pin or a value changes, then run the doc checks and `sticky_check.py`, and hand the
   doc to the `doc-reviewer`.

## Checks

```sh
python3 .agents/skills/sticky-hardware/scripts/sticky_check.py          # pins, code and otp — 0 hits (baseline 0)
python3 .agents/skills/sticky-hardware/scripts/sticky_check.py pins     # the spec's pin table against board_config.h
python3 .agents/skills/sticky-hardware/scripts/sticky_check.py code     # the shared-bus and pin rules in C/C++
python3 .agents/skills/sticky-hardware/scripts/sticky_check.py otp      # the commands the display drivers send
python3 .agents/skills/sticky-hardware/scripts/sticky_check.py --test   # the script's own cases
```

`verify.py run` runs it when the spec, `components/`, `main/` or this skill change. Until the firmware exists, each
check says it was skipped and passes.

- [ ] (script) **Pins** — `python3 .agents/skills/sticky-hardware/scripts/sticky_check.py pins` prints `sticky pins —
  0 hits (baseline 0)`: every `| SIGNAL | GPIOn |` row under the spec's `## 3.` has its `k<Signal>` constant in
  `components/board_config/include/board_config.h` at the same GPIO, the header has no pin the spec lacks, each signal
  has one GPIO, and firmware with C/C++ has the header at all.
- [ ] (script) **Code** — `python3 .agents/skills/sticky-hardware/scripts/sticky_check.py code` prints `sticky code —
  0 hits (baseline 0)`: no `spi_bus_free()`; one `spi_bus_initialize()`; every `spi_bus_config_t` sets
  `quadwp_io_num`, `quadhd_io_num` and `data4_io_num`–`data7_io_num` to `-1`; no `GPIO_NUM_<n>` outside
  `board_config.h`.
- [ ] (script) **OTP** — `python3 .agents/skills/sticky-hardware/scripts/sticky_check.py otp` prints `sticky otp —
  0 hits (baseline 0)`: `components/ssd2677` sends only Seeed's SSD2677 commands, `0x83`, the RAM waveform `0x20` and the OTP read
  `0x92`, and never `0x90`, `0x91`, `0x4D` or `0xA0`–`0xA2`; `components/ssd1677` never sends
  `0x30`, `0x36`, `0x2A`, `0x08`, `0x03`, `0x04` or `0x2C`, and `components/epaper` sends only `0x70`
  (STICKY_EPAPER_WAVEFORMS §2).
- [ ] (script) **Self-test** — `python3 .agents/skills/sticky-hardware/scripts/sticky_check.py --test` prints
  `sticky_check self-test: PASS`.
- [ ] `0x92` sent only from a bench build — review holds it, the check cannot (STICKY_EPAPER_WAVEFORMS §2).
- [ ] Bring-up follows STICKY_HARDWARE_SPECS §7, and each step's values match STICKY_HARDWARE_SPECS §3 and §4.
- [ ] A display change ran on a V1.0 and a V2.0 board, each signed off by the person or by a walk that passed — this
  skill's gate (STICKY_HARDWARE_SPECS §4.5, §10).
- [ ] A power or sleep change ran on battery alone (STICKY_HARDWARE_SPECS §5.3, §6).
- [ ] What the board showed is in the spec: a new trap in its traps, a closed item out of its open items
  (STICKY_HARDWARE_SPECS §8, §10).

## Traps

- **The sensors work until the display starts, then fail** → an unused SPI data pin was left at 0 and claimed GPIO0 →
  set it to `-1` (STICKY_HARDWARE_SPECS §8.1).
- **Every refresh times out, or returns at once, on V2.0 only** → BUSY was set for the SSD1677 → set it from the
  detected controller (STICKY_HARDWARE_SPECS §8.1).
- **The GT911 answers `911` but reports 2048 x 2048 and no touches** → the reset lacks the INT sync pulse → add it
  (STICKY_HARDWARE_SPECS §8.2).
- **The board stays on after shutdown on USB** → D2 feeds `PWR_EN` from `VIN_5V`, so the rail cannot be cut → expected:
  it enters deep sleep; test a power-off on battery alone, where whether the rail collapses is still open
  (STICKY_HARDWARE_SPECS §5.3, §8.3, §10).
- **A V2.0 full refresh's black flash shows a pale right edge** → the panel, Seeed's demo shows it too → a full that
  starts with the supply off lessens it; on any glass symptom, flash Seeed's demo before a bisect or a driver change
  (STICKY_HARDWARE_SPECS §8.1).
- **The frame is clean but the glass is not** → `screenshot.py` takes the frame sent, not the ink → judge the glass by
  eye or a photo (STICKY_EPAPER_WAVEFORMS §6.2).
- More, by where the symptom shows, in STICKY_HARDWARE_SPECS §8 and STICKY_EPAPER_WAVEFORMS §6; a refresh that grew,
  a smear in the frame or a leak across a walk in the [`render-perf`](../render-perf/SKILL.md) skill's traps.

## Sources

| Topic | Where |
| --- | --- |
| What breaks the board, the boot or the bus | [STICKY_HARDWARE_SPECS §1](../../../docs/STICKY_HARDWARE_SPECS.md#1-critical-constraints) |
| The chip, memory, console, panel, battery, revisions | [STICKY_HARDWARE_SPECS §2](../../../docs/STICKY_HARDWARE_SPECS.md#2-firmware-facts) |
| Every pin, its level and its pulls | [STICKY_HARDWARE_SPECS §3](../../../docs/STICKY_HARDWARE_SPECS.md#3-pins) |
| Buses, devices, addresses, parts | [STICKY_HARDWARE_SPECS §4](../../../docs/STICKY_HARDWARE_SPECS.md#4-buses-and-devices) |
| The SSD1677 and the SSD2677 side by side | [STICKY_HARDWARE_SPECS §4.5](../../../docs/STICKY_HARDWARE_SPECS.md#45-display-controllers) |
| What a driver may send, the panel's safety rules | [STICKY_EPAPER_WAVEFORMS §2](../../../docs/STICKY_EPAPER_WAVEFORMS.md#2-rules) |
| How each controller is refreshed: waveforms, the SSD1677's scans, presets, measured times | [STICKY_EPAPER_WAVEFORMS](../../../docs/STICKY_EPAPER_WAVEFORMS.md) |
| Rails, the latch, power-off, charging | [STICKY_HARDWARE_SPECS §5](../../../docs/STICKY_HARDWARE_SPECS.md#5-power) |
| Sleep and wake | [STICKY_HARDWARE_SPECS §6](../../../docs/STICKY_HARDWARE_SPECS.md#6-sleep-and-wake) |
| Bring-up order | [STICKY_HARDWARE_SPECS §7](../../../docs/STICKY_HARDWARE_SPECS.md#7-bring-up-order) |
| Traps | [STICKY_HARDWARE_SPECS §8](../../../docs/STICKY_HARDWARE_SPECS.md#8-traps), [STICKY_EPAPER_WAVEFORMS §6](../../../docs/STICKY_EPAPER_WAVEFORMS.md#6-traps) |
| The enclosure and its controls | [STICKY_HARDWARE_SPECS §9](../../../docs/STICKY_HARDWARE_SPECS.md#9-enclosure-and-controls) |
| What is still unverified | [STICKY_HARDWARE_SPECS §10](../../../docs/STICKY_HARDWARE_SPECS.md#10-open-items), [STICKY_EPAPER_WAVEFORMS §7](../../../docs/STICKY_EPAPER_WAVEFORMS.md#7-open-items) |
| What keeps a frame cheap, where memory goes, the stress walk | [`render-perf`](../render-perf/SKILL.md) |
| How the judge scores a review | [rubrics/sticky-hardware.md](../../rubrics/sticky-hardware.md) |
| The schematic and the block diagram | [STICKY_assets/](../../../STICKY_assets/) |
| The 3D model, kept out of git | [Seeed's download](https://files.seeedstudio.com/wiki/reterminal_sticky/res/reTerminal_Sticky_3D.stp), linked in STICKY_HARDWARE_SPECS §9 |
| Exercising each part of the board in this firmware — a screen per part (display, greys, touch, buttons and buzzer, sensors, clock, power, storage, microphone), the refresh benchmark, the `bench`, `anim`, `pages`, `stop` and `speed` words; in the bench build only | [`components/hw_test`](../../../components/hw_test/hw_test.cpp), flashed as build-run-test → The bench build says |
| Seeed's ESP-IDF demos, the reference for both controllers | [sticky-esp-idf-peripherals](https://github.com/Seeed-Projects/sticky-esp-idf-peripherals), [sticky-esp-idf-dashboard](https://github.com/Seeed-Projects/sticky-esp-idf-dashboard) |
| The ESP-IDF project, its layering and lifecycle rules | [`esp-idf-app`](../esp-idf-app/SKILL.md) |
| The design system on the glass, and how the firmware implements it | [DESIGN.md](../../../DESIGN.md), [CONTRAST](../design-system/references/contrast.md), [DESIGN_BRIEF §15](../design-system/references/brief.md#15-tokens-in-code) |
