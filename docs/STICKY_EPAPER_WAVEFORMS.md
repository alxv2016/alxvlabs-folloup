# FolloUp — E-Paper Waveforms

How the reTerminal Sticky's e-paper glass is refreshed on each controller, the SSD1677 of V1.0 and the SSD2677 of
V2.0. It covers the waveforms each runs, our scan method on the SSD1677, the speed presets and their defaults, what each
costs on the board, and the rules that keep the panel safe. People read it before changing how the glass is refreshed; coding
agents read it before they touch a display driver or the refresh policy.

**Source of truth.** The code holds the panel interface and the bus in `components/epaper` (`epaper.h`, `epaper_bus.cpp`),
the drivers in `components/ssd1677/ssd1677.cpp` and `components/ssd2677/ssd2677.cpp`, the refresh policy and the
scan engine in `components/lvgl_display/display.cpp`, and the controller's detection in
`components/board/board_display.cpp`. The controllers' datasheets and Seeed's reference driver are the sources of
their command sequences. Related: [STICKY_HARDWARE_SPECS §4.5](STICKY_HARDWARE_SPECS.md#45-display-controllers) holds
the two controllers' facts, which this doc does not restate. The refresh policy the screens depend on is §3.7. The steps
for flashing, the boot check and the refresh log on the board are in the `build-run-test` skill
([.agents/skills/build-run-test/SKILL.md](../.agents/skills/build-run-test/SKILL.md)).

**Stability.** Code comments cite this doc's `§n`. Do not renumber; add new material under the next free number.

| Tag | Meaning |
| --- | --- |
| `[DS]` | From the controller's datasheet — SSD1677 Rev 1.0 (Nov 2018), SSD2677 Rev 1.0 (Mar 2024) |
| `[SRC]` | From Seeed's reference driver for the Sticky (`Seeed-Projects/sticky-esp-idf-peripherals` at `4b7f9a1`), whose sequences our drivers follow command for command |
| `[INK]` | From InkBoy (`github.com/kuslota/InkBoy`), whose scan method our SSD1677 scans adapt |
| `[OSS]` | From the open-source drivers that load a waveform into an SSD2677's RAM: SolarOS (`github.com/nilseuropa/solar_os` at `8147f3e0`), on a Sticky V2.0, and the FreeInk SDK (`github.com/Free-Ink/freeink-sdk` at `9969055`), whose tables come from the Onyx Picco's firmware on a 3.97-inch SSD2677 panel |
| `[FW]` | Proven by our firmware running on the board |
| `[MEAS]` | Measured on the board on the date its line gives, else on 2026-11-19 with firmware `folloup` 0.1.0 (commit `4d6da5c` and the working tree), ESP-IDF v6.1 and LVGL 9.5.0 unless a table's note names v6.1.1 and LVGL 9.6.0 for its animation column, on USB power at room temperature — the SHT40 inside 15–35 °C; the benchmark, a bench screen then and the bench build's `hw_test` now (`bench`, run with `console_word.py --listen 120 bench` on a build from `tests/bench/flash.py --build-dir build-bench`), took the median of 30 partial frames per preset |
| `[SEEN]` | Seen on the glass by the person, on the same day and build as `[MEAS]`, or on the date its line gives; a §3.7 sighting with no date was on a V1.0 or V2.0 board running this repo's firmware |
| `[HOST]` | Measured on the computer, not the glass: a host test or LVGL's software renderer drawing the real widgets |
| `[P]` | The person's decision, recorded with `verify.py decision`, its date in the line |
| `[D]` | Derived from the cited values, not measured |
| `[?]` | Unverified — tracked in Open items |

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [The shape](#1-the-shape) | Which refresh a frame gets, and where each runs |
| 2 | [Rules](#2-rules) | What keeps the panel safe and the glass clean |
| 3 | [How it works](#3-how-it-works) | Each controller's waveforms, the scans, the policy, the presets |
| 4 | [Measurements](#4-measurements) | What each refresh costs on a V1.0 and a V2.0 board |
| 5 | [Decisions](#5-decisions) | Why the drivers and the scans are shaped as they are |
| 6 | [Traps](#6-traps) | Symptoms seen on the glass, their causes and fixes |
| 7 | [Open items](#7-open-items) | What is still unmeasured or unproven |

---

## 1. The shape

**On both boards, every frame LVGL draws becomes one refresh by the controller's own waveform.** A bench scan preset
on the SSD1677 draws a small change by scans of ours instead (§3.3, §3.5).

```mermaid
flowchart TD
  F[LVGL frame, folded into the native 800 x 480 one-bit frame] --> S{Same as the glass?}
  S -->|yes| K[Skipped]
  S -->|no| M{Grey asked, or full due?}
  M -->|grey| G[Grey refresh: the OTP's four-level waveform]
  M -->|full| U[Full refresh: the OTP's waveform]
  M -->|no| Q{SSD1677, a bench scan preset, 15 to 35 C, at most 15 percent changed?}
  Q -->|no| P[Partial refresh: the OTP's waveform, every changed or unfinished pixel driven the whole way]
  Q -->|yes| B[Each changed pixel gets its scan budget]
  B --> T[Scan task: one scan, budgets down by one]
  T -->|budget left| T
  T -->|all spent| H[One all-hold scan, then idle]
```

- **The controller is read once, at start** — command `0x70` answers `0x07` on the SSD2677 and nothing on the SSD1677,
  and the board creates that driver behind `epaper::Panel` (`components/board/board_display.cpp`) `[SRC]` `[FW]`.
- **A frame is whole on the glass when the panel's call returns**, so the glass paces LVGL `[FW]`.
- **Under a scan preset, a frame waits for the first scan of its change alone.** The pixels then keep finishing scan
  after scan while the next frames are drawn `[FW]`.

---

## 2. Rules

- **Never send an OTP-programming command** — on the SSD1677 `0x30`, `0x36`, `0x2A` and `0x08`; on the SSD2677 `0x90`
  (program mode) and `0x91` (burn, with the chip's own programming power) — they change the controller for good
  `[DS]`. Its `VPP` pin is reserved and left floating `[DS]`, so no external voltage is known to guard a burn `[D]`.
  Nor `0x4D` and `0xA0`–`0xA2`: the UC8179's OTP program, burn and read, and the JD79661's burn pre-steps, on chips
  whose command sets the SSD2677 shares `[D]`. `sticky_check.py otp` (the `sticky-hardware` skill) reads every
  command the drivers send: the SSD2677's on its allow-list and none of these, the SSD1677's none of its OTP or
  voltage commands, the shared bus's only the ID probe.
- **Send the SSD2677 only what its datasheet documents, Seeed's driver sends, or an exception names** — the datasheet
  calls every unlisted command reserved `[DS]`. The person's exceptions (2026-12-13): `0x20`, a 535-byte waveform into
  RAM, `LUT_EN` left 0 (§3.6) `[OSS]`; and `0x92`, the OTP read, in a bench build only, which review holds and the
  check cannot `[DS]`.

  Five of Seeed's sends are undocumented, and kept because the person chose Seeed's sequences `[DS]` `[SRC]`:
  - `0xA5` sent as a command; the datasheet has `0xA5` only as the check code of deep sleep (`0x07`) and a parameter of
    the auto sequence (`0x17`).
  - `0x62`, eight bytes Seeed calls timing.
  - `0xE7` and `0xE9`.
  - Bit 4 of `0xE0`, which the datasheet marks 0.

  `0xA5` loads the forced temperature's waveform — without
  it the full refresh drives a partial-length waveform; the other four change no refresh's time (§4.1) `[MEAS]`.
- **Never send UC8179 code to the SSD2677** — the UC8179's partial-window opcodes, `0x90` and `0x91` `[SRC]`, are the
  SSD2677's OTP program and burn `[DS]`; the UC8179 driver is left out of the build `[FW]`. The SSD2677's own partial window
  is `0x83` (PTLW), which every partial uses (§3.1) `[DS]` `[FW]`.
- **Never write the gate, source or VCOM voltages** — on the SSD1677 `0x03`, `0x04` and `0x2C`; our waveform runs on
  the panel's own, which the OTP load sets after each reset (`0x22` = `0xB9`) `[DS]` `[FW]`. On the SSD2677 the
  voltages are `0x01` (PWR) and `0x82` (VDCS), neither sent; `0x03` is the power-off sequence, and `0x04` power-on,
  the only one of the two the driver sends `[DS]` `[FW]`.
- **Give each changed pixel its whole budget in one direction, the two directions equal and opposite** — a pixel that
  goes and comes back nets no charge; an unbalanced drive can leave a ghost image in the panel for good `[INK]` `[DS]`.
- **Run scans only between 15 and 35 °C by the SHT40** — one fixed waveform does not suit every temperature; outside the
  window the OTP's partial waveform runs `[FW]`.
- **Draw every full refresh with the OTP's waveform** — the scans' waveform is for partials only `[FW]`.
- **Keep the full refresh after 20 partials by the OTP's waveform, and after 150 scan frames at the next pause of 2 s**
  — ghosting builds up over many partials, and a full refresh mid-motion would interrupt it (§3.7) `[FW]`.
- **Read the panel at 2 MHz and write it at 20 MHz** — the SSD2677 reads at 2.5 MHz at most and both controllers write
  at 20 MHz at most. The ID probe is the only read once the SHT40 gives the temperature (`kPanelReadHz`,
  `kPanelWriteHz` in `components/board_config/include/board_config.h`) `[DS]` `[FW]`.

---

## 3. How it works

**Each controller refreshes with waveforms stored in its OTP; the SSD1677 can also run a waveform we load, which our
scans use, under a bench preset alone.**

### 3.1 The SSD2677 (V2.0)

**The OTP holds the waveforms; the firmware picks one by a forced temperature and may fix the frame rate of a partial.**

- **Every waveform the firmware drives is the OTP's** — PSR's (`0x00`) second byte, bit 7, `LUT_EN`: 0 loads the LUT
  from the OTP at reset, 1 skips the load. Seeed's `0x0E` leaves it 0 `[DS]` `[SRC]`. A RAM waveform (`0x20`) is
  not sent yet (§3.6).
- **A waveform is picked by forcing the temperature** — `0xE0` (CCSET) bit 1, `TSFIX`, takes the temperature from
  `0xE6` (TS_SET) instead of the internal sensor; TS_SET is a signed byte, 1 °C a step, from `0xE7` (−25 °C) to `0x32`
  (50 °C) `[DS]`. Seeed sends `0xE0` = `0x12` (TSFIX, and bit 4, which the datasheet marks 0), then `0xE6`, then
  `0xA5` as a command, which the datasheet does not list (§2) `[SRC]` — and the forced temperature's waveform loads
  only with `0xA5` (§4.1) `[MEAS]`.
- **Seeed's forced temperatures, by the room's** — full −24, −21, −18 or −15 °C (`0xE8`, `0xEB`, `0xEE`, `0xF1`);
  partial 8, 15, 25 or 35 °C (`0x08`, `0x0F`, `0x19`, `0x23`); grey −15 or −6 °C (`0xF1`, `0xFA`) `[SRC]` `[D]`. The
  full and grey waveforms sit in the cold bands, so the OTP keeps its other waveforms there `[D]`; what each band holds
  is the panel maker's programming, which no public document gives `[?]`.
- **The temperature is the SHT40's**, given at start and again about once a minute while the glass is idle
  (`kTemperatureEveryMs`, `lvgl_display::SetTemperatureSource`); the controller's own sensor (`0x40`) is read only
  when no SHT40 reading has been given `[FW]`.
- **The controller stays powered between refreshes** — off after a greyscale refresh, as Seeed's is, before deep
  sleep, and before a full, lessening V2.0's pale right edge (STICKY_HARDWARE_SPECS §8.1). Its power-off (`0x02`)
  lets black fade within seconds of a refresh; with the supply left on, black holds. PSR's ground ties do not change
  it: NORG off, NORG and TIEG off, and FOPT = `01` all still faded `[SEEN]`. The cost is the supply's idle current,
  unmeasured (§7) `[FW]`.
- **A slot is latched only when it changes** — not before every refresh `[FW]`.
- **The controller is reset and initialised once**, and again only after deep sleep or a failed drive — a refresh
  or a standby (§6); a change of mode is a new latch alone `[FW]`.
- **A partial may run at a fixed frame rate** — `0x30`'s `FR[2:0]`: `0x00` 12.5 Hz, `0x01` 25 Hz, `0x02` 50 Hz (the
  power-on value), `0x03` 65 Hz, `0x04` 75 Hz, `0x05` 85 Hz; bit 3 enables a dynamic frame rate `[DS]`. Seeed
  initialises `0x08` — the dynamic rate on — and the "Waveform rate" preset keeps it `[SRC]`.
- **A partial streams only the box of changed pixels, through the partial window** — `0x83` (PTLW) sets the box and
  partial mode, a full or grey refresh turns partial mode off, and a reset clears it. Source addresses run right to
  left, as the rows stream. The gates still scan the whole glass, so the drive takes as long and only the upload
  shrinks: 4–8 ms against 39 for the benchmark's bar `[DS]` `[MEAS]`. Partial mode drives the box alone, so the
  memory outside it never shows — the window drew cleanly on the glass `[SEEN]`.
- **The frame goes out as two bits a pixel, each row right to left** — the controller does not mirror X; full is the
  frame widened (white `11`, black `00`), partial is old and new interleaved, grey is the four levels `[SRC]`.

Where it lives: `components/ssd2677/ssd2677.cpp`.

### 3.2 The SSD1677 (V1.0) — the OTP's waveforms

**Full, partial and grey refreshes run the OTP's waveforms in Seeed's sequences; a partial may keep the waveform it
loaded.**

- **Full** — `0x22` = `0xF4`, which loads the temperature and the waveform and leaves the clock and the drive's supply
  on `[SRC]`.
- **Partial** — old frame to `0x26`, new to `0x24`, `0x21` = `00 00`, then `0x22` = `0xFC`. From a standby until the
  controller is set up again it is `0xFF`, which also turns the clock and the drive's supply off after, as Seeed's
  driver does (`partial_after_standby`) `[SRC]`. A preset that keeps the waveform sends either only where the next
  bullet says.
- **Kept waveform** — the first partial after a full or a standby loads the temperature and the waveform, with `0xFC` or
  `0xFF`. Each later one drives with `0x22` = `0xCC`, loading neither, and leaves the supply on `[FW]`.
- **Grey** — the two bits a pixel split into two planes, `0x1A` = `67 00` (a forced 103 °C), then `0x22` = `0xD7` `[SRC]`.
- **The controller mirrors X itself** — data entry `0x02` and a RAM X window from 799 down — so frames go in as given
  `[SRC]`.

Where it lives: `components/ssd1677/ssd1677.cpp` — `Full`, `Partial`, `Gray`, `PartialSequence`.

### 3.3 The SSD1677 scans

**The two RAM planes hold masks, not images, and each scan runs a few frames of our own waveform: the pixels set in
`0x26` move toward black, those set in `0x24` toward white, and the rest hold** `[INK]` `[FW]`.

- **No frame is drawn by scans unless a scan preset is chosen** — the bench build's `speed` word chooses one (§3.5)
  `[FW]`. This section describes what those presets do.

| LUT | `0x26`, `0x24` | Drive | Phase A of group 0 |
| --- | --- | --- | --- |
| LUT0 | 0, 0 | Hold | VSS |
| LUT1 | 0, 1 | Toward white | VSL — LUT byte 10 = `0x80` |
| LUT2 | 1, 0 | Toward black | VSH1 — LUT byte 20 = `0x40` |
| LUT3 | 1, 1 | Hold — never sent | VSS |
| LUT4 | — | VCOM | DC |

- **The waveform is 105 bytes written with `0x32`** — bytes 0–49 the five LUTs' phases, two bits each (`00` VSS, `01`
  VSH1, `10` VSL); 50–99 each group's four phase lengths in frames and its repeat; 100–104 the frame rate `[DS]`.
- **One phase drives** — TP[0A] (byte 50) is the scan's frames, every other phase is 0 and so skipped, the group runs
  once; the frame-rate bytes are `0x44`, about 10 ms a frame on this glass `[FW]` `[MEAS]`.
- **The OTP's waveform and voltages load first** — after each reset, `0x22` = `0xB9`, then our table replaces bytes
  0–104 only `[DS]` `[FW]`.
- **A scan is the display step alone** — the clock and the drive's supply are turned on once (`0x22` = `0xC0`) and each
  scan sends `0x22` = `0x0C`. `0xCC` on every scan re-enables them and costs about 80 ms a scan `[INK]` `[MEAS]`.
- **Only the rows and byte columns in play are uploaded**, joined with the last scan's, so the last masks are cleared to
  hold; after an image refresh the whole RAM is rewritten `[FW]`.
- **Each changed pixel gets a budget of scans toward its new colour** — a counter in four bit-planes. Each scan drives
  every pixel with budget left and counts it down. A pixel that changes again before it finishes starts a fresh budget
  the new way `[INK]` `[FW]`. A balanced preset (`P2 Balanced`, `P6 Clean-up`) gives it back only the drive it
  received: the budget less the scans it had left (`StartBudgets`, host-tested) `[FW]` `[HOST]`.
- **A clean-up preset finishes the moved pixels at rest** — `P6 Clean-up` adds every pixel a scan frame changes to a
  moved mask. Once the scans rest `kCleanupRestMs` (2 s) with no new frame, `CleanUpAtRest` drives the mask by one OTP
  partial (`Settle`, about 0.5 s on a V1.0 `[SEEN]`, a partial's time in §4.2) and clears it. Any frame starts the
  rest again: the pass checks 2 s have gone since the last refresh. A full or grey refresh and a new preset clear the
  mask. Sleep (`SleepPanel`) runs the pass at once, without the 2 s rest, then turns the drive's supply off and sends
  deep sleep, so a frame drawn by scans just before is not left part-way on the glass `[FW]`.
  On a V1.0 under `P6 Clean-up`, 2026-12-23, the working tree after `5938485`, the firmware's own log over the bench's
  walks of both sleep stages: that pass took 515 to 657 ms before the panel slept, and the wake's full refresh 1581 to
  1582 ms `[FW]`.
  A full about to come clears it too: after standby, after a failed refresh, or the full after 150 scan
  frames. A pass still due holds off the standby `[FW]`. The pass counts toward neither the 20 partials nor the
  15 % ceiling, as scans do not (§3.7): it drives only the moved pixels, and the full after 150 scan
  frames bounds it `[FW]`. On a V1.0 it ran once, about 2.2 s after a test animation stopped, and never in its motion
  `[SEEN]`.
- **The clean-up waits out a hold within an animation, and never flashes** — the rest is 2 s because an animation
  holds still for up to 1 s between moves, and a shorter rest (500 ms) runs the pass mid-motion `[SEEN]`. The pass
  is one partial: a pass that flashes the moved pixels to their opposite and back, about 2 s, is one the person turned
  down on sight, 2026-12-13 `[SEEN]`.
- **Scans run in a task of their own**, below LVGL's priority, and step aside after each scan while a frame waits for
  the engine — so new changes start while earlier ones finish `[FW]`.
- **The scans end with one all-hold scan** — every mask clear — after the last budget is spent `[INK]` `[FW]`.

Where it lives: `components/ssd1677/ssd1677.cpp` — `Scan`, `DoScan`, `LoadScanWaveform`; the budgets and the task in
`components/lvgl_display/display.cpp` — `StartScans`, `ScanOnce`, `ScanTask`, `CleanUpAtRest`; the budgets' start in
`components/lvgl_display/include/glass_rules.h` — `StartBudgets`, tested in `tests/host/glass_rules_test.cpp`.

### 3.4 Which refresh a frame gets

**A frame is skipped, scanned, or drawn by the OTP's waveform, by the rules below, in this order — the skip applies to
a partial only, so a full or grey refresh is drawn even when the frame is the glass already.**

| When | Refresh | Where it is set |
| --- | --- | --- |
| A partial whose frame is the glass already | None — skipped | `Send` |
| Grey asked for | Grey, by the OTP | `RequestGray` |
| The first frame, a full asked for, or 20 partials by the OTP since the last full | Full, by the OTP — no ghost seen before it on either board, the SSD2677's over a day of page changes, drags and scrolls on a V2.0 `[SEEN]` | `kRefreshPartialLimit` (`design_tokens.h`) |
| A full or grey asked for sooner after the last full or grey ended than that one took | The same refresh, after waiting out the rest of that time — never two back to back, never dropped | `WaitAfterFlash` in `Send` |
| A partial that fails — a recovery, after the attempt | Full, by the OTP, from a reset, in the same frame, without the back-to-back wait; after a failed full or grey, the next frame is full | `Send` |
| A new screen, on either controller | An ordinary frame by the rows around this one: one partial by the OTP, counted as one. No pass through white: the person's choice, 2026-12-23 `[P]` | `Send`, no case of its own |
| SSD1677, a bench scan preset, 15–35 °C, at most 15 % of the pixels changed | Scans | `kScanMaxChanged` |
| Anything else | Partial, by the OTP — after scans, the changed pixels and any still part-way driven the whole way (`Settle`) | `Send` |
| Under a scan preset, 150 frames by scans since the last full, then 2 s with nothing drawn | Full, by the OTP; standby waits for it, and it takes the place of a clean-up | `kScanFramesBeforeFull`, `kFullAfterPauseMs` |
| A clean-up preset's scans at rest 2 s with no new frame | One partial by the OTP over every pixel the scans moved (§3.3) | `kCleanupRestMs`, `CleanUpAtRest` |
| 1 s with nothing drawn, no scan pending, and no full or clean-up due | Standby — on the SSD1677 the drive's supply off, nothing driven when a `0xFF` partial left it off already; the SSD2677 stays powered | `kStandbyAfterMs` |

Where it lives: `components/lvgl_display/display.cpp`.

### 3.5 Presets and defaults

**Each controller has its own presets; the first is Seeed's, and the default is the one judged on the glass.**

| Controller | Preset | What it sets | Default |
| --- | --- | --- | --- |
| SSD2677 | Waveform rate | Seeed's: the dynamic frame rate on (`0x30` = `0x08`) | |
| SSD2677 | 75 Hz | `0x30` = `0x04` for partials | |
| SSD2677 | 85 Hz | `0x30` = `0x05` for partials | Yes — the fastest, no ghosting `[SEEN]` |
| SSD1677 | Seeed | `0xFC` on every partial | |
| SSD1677 | Keep waveform | `0xCC` after the first partial since a full or a standby; every frame a whole partial, about 0.52 s, or 0.74 s after a rest (§4.2), never scans | Yes — the person's choice, 2027-01-01: no ghost after page changes (below) `[SEEN]` `[P]` |
| SSD1677 | Scan 2 x 12 | Scans of 2 frames, a budget of 12 — ghosts over a dithered fill under a fast touch scroll or fast presses `[SEEN]` | No |
| SSD1677 | Scan 3 x 10 | Scans of 3 frames, a budget of 10 — no ghost the person saw under fast input, but too much ghosting over a day's use `[SEEN]` | No |
| SSD1677 | Scan 4 x 10 | Scans of 4 frames, a budget of 10 | |
| SSD1677 | P2 Balanced | Scan 2 x 12, a reversed pixel given back only the drive it received (§3.3) | No |
| SSD1677 | P6 Clean-up | P2 Balanced, then one OTP partial over every pixel the scans moved once they rest 2 s (§3.3) | No — a ghost as pages change (below) `[SEEN]` |

**The V1.0's presets, rated by the person after a test animation stopped**, one run each on a V1.0 at 30–34 °C,
2026-12-13 `[SEEN]`. A sweep moved a rectangle across four lanes (white, light dither, dark dither, black); a bounce
dropped four balls (a sparse eighth, the light dither, the dark dither, black). Both came from a test screen that is
in no firmware today; the moving test that followed, the benchmark's bar (`anim`), is in the bench build only, in
`hw_test`. Frames are those drawn in 20 s.

| Preset | Frames, sweep / bounce | After the sweep: white, light, dark, black | After the bounce: four balls |
| --- | --- | --- | --- |
| Keep waveform | 33 / 26 | none, none, faint, none | none, none, none, none |
| Scan 2 x 12 | 156 / 72 | none, strong, strong, clear | faint, strong, strong, faint |
| P2 Balanced | 158 / 71 | none, faint, clear, clear | faint, clear, faint, faint |
| P6 Clean-up | 159 / 71 | none, none, none, none | none, faint, faint, none |

- **A preset is chosen in code** — `lvgl_display::SetTuning(preset)`, the default `DefaultTuning()`. No screen calls
  it; the bench build's `speed` word does `[FW]`.
- **Each driver refuses a value off its allow-list** — the SSD2677's frame rate `0x02`–`0x05` or `0x08`; the SSD1677's
  scans 1–8 frames and a budget of 2–15 `[FW]`.

- **A faster drive can leave a print on a dithered grey; on the V2.0, hours of one looping dithered animation did at
  85 Hz** — seen by the person on a V2.0, 2026-11-27; this repo's screens have not run that long `[SEEN]` (§6).

Where it lives: `kTunings2677`, `kTunings1677` in `components/lvgl_display/display.cpp`; `SetTuning` in each driver.

#### Why the V1.0 keeps its waveform

**On a V1.0, page changes under `P6 Clean-up` left a faint ghost, and under `Keep waveform` the person saw none.**
The person's decision, 2027-01-01 `[P]`, after "I'm noticing faint ghosting as I navigate between pages" `[SEEN]`.

- **The walk** — a trial build of `06be5c3` with a bench word that opened 27 pages, one asked for every 500 ms, each
  run from a full refresh. The V1.0 held no card, so its pages showed little `[MEAS]` (2027-01-01).

| Setting | On the log `[MEAS]` | The person, on the glass `[SEEN]` |
| --- | --- | --- |
| `P6 Clean-up` | A scanned page got its 12 scans 1.5 to 3.6 s after the move, so the next page came first; its clean-up ran once, after the walk | "ghosting is actually worst" |
| A trial preset, in no build: over 3 % changed by the OTP's partial, less by scans, a clean-up at rest | Pages by the partial done in 0.83 to 0.96 s, the three by scans in 1.4 s, one full 2.0 s | "Still has ghosting, can we match v2.0's refresh" |
| `Keep waveform` | Pages done in 0.83 to 0.97 s, no scans, one full at the 20-partial limit, 1.9 s | "Yes ghost is gone now" |

- **The V2.0 is the reference** — the person: "V2.0 has no ghost issues" `[SEEN]`.
- **Slower scans come no nearer to finishing** — 3 x 12 and 4 x 12 drove pages in 1.5 to 3.8 s `[MEAS]` (2027-01-01).
  Nobody judged them on the glass.
- **The cost** — a ring move, a typed character and a pressed look each take a whole partial. It is about 0.74 s after
  1 s or more at rest, and about 0.52 s before that (§4.2). A scan frame takes about 85 ms. A full refresh comes
  sooner, since every partial counts toward one of its limits (§3.7).
- **The jumpy motion does not count against it** — a test animation under `Keep waveform` looked jumpy, 26 to 33
  frames in 20 s `[SEEN]` (2026-12-13). FolloUp has no animation.
- **Not judged:** a day's use, pages full of text, the cold and the heat (§7).

### 3.6 The SSD2677's RAM waveform

**`0x20` loads a 535-byte waveform into the SSD2677's RAM, which two open-source drivers use; our firmware does not
send it yet** `[OSS]`.

- **The voltages stay the OTP's** — PSR's `LUT_EN` is left 0, and the table replaces only the frames and levels
  `[OSS]`.
- **The table lasts until a reset and an initialisation** — so a full, grey or OTP partial after it needs a reset, an
  initialisation and a latch first `[OSS]`.
- **Its layout** — a 7-byte header, copied as found (`00 78 78 78 78 2C 08`; its sixth byte is `0x10` in FreeInk's
  black-and-white tables); then six tables, VCOM, the four pixel codes `00`, `01`, `10` and `11`, and one SolarOS
  calls power mode, all `0xFF` in the stock tables. Each is eight 11-byte groups. A group's frame counts are
  6 bits, active-low and bit-shuffled; its two level bytes hold four phases each, active-low, of which three are driven
  here, `0xD5` driving white in all three and `0xBA` black `[OSS]`.
- **FreeInk's fast table is balanced** — summed by the encoder, code `01` drives 24 frames white and `10` 24 black, and
  `00` and `11` one frame each toward their own colour `[D]`.
- **SolarOS drives a one-group pulse table this way on a Sticky V2.0** — code `01` drives white, `10` black, `00` and
  `11` follow VCOM, at 85 Hz; a pulse takes about (frames + 1) × 12 ms `[OSS]`.
- **Our V2.0 runs that pulse too** — on 2026-12-13 at 27 °C, in a test build on `faf5412` since removed, the
  encoder's 4-frame pulse, loaded after a reset at 85 Hz, took 59 ms a pulse, the first on code `10` 69 ms `[MEAS]`.
  Eight pulses on `10` drove a 200 × 200 box fully black and eight on `01` back to a clean white `[SEEN]`. A reset then
  brought back the OTP's waveform: the full after it drove 876–877 ms over two runs `[MEAS]`.
- **Held pixels fade toward white under scans of that pulse, so the V2.0 has none** (§5) — tried on 2026-12-14 at
  27–28 °C, in test builds since removed.
- **Scans are three times faster** — on a 3-frame pulse, 12 scans a change, the benchmark's animation draws at 137 ms a
  frame, against 405 ms on the 85 Hz partial `[MEAS]`.
- **Held black fades in motion** — the FPS and Frame lines, the bar's start, and Home's labels and focus fills turn
  faint; the person called it unacceptable `[SEEN]`.
- **The held-pixel test placed it** — a 48 px square stepped across a white channel (rows 0–127, left half), 12 scans
  of 3 frames a step for 30 s, beside 16 px checkers and a row of black blocks held inside the scanned box. The square
  stayed solid with no trail; the held blocks faded, and the checkers across its rows, most toward the right edge
  `[SEEN]`.
- **No level the open tables use holds a pixel undriven** — SolarOS's codes `00` and `11` follow VCOM, as our encoder's do, and
  FreeInk's push one frame toward their own colour `[OSS]`; such a push, at the pulse's strength every scan, would
  break the balance rule (§2) `[D]`.
- **The SSD1677's `0x32` tables do not carry over** — the scans' waveform must be written again in this format, with
  `01` and `10` equal and opposite (§2) `[D]`.

Where it lives: `components/ssd2677/include/ssd2677_lut.h` builds, reads and sums a table, and
`tests/host/ssd2677_lut_test.cpp` checks it against FreeInk's fast table byte for byte and SolarOS's pulse; the driver
sends none yet, and the bench path is in §7.

### 3.7 The refresh policy: what counts, what draws full, what waits

**A frame is a partial unless a full or grey refresh is asked for or due; `lvgl_display` counts the partials since the
last full one and keeps two full refreshes apart.** The order in which a frame's refresh is chosen is §3.4's.
[DESIGN → Motion](../DESIGN.md#nothing-animates) names these full refreshes: after waking, after the
partial limits, as the keyboard closes, on locking and unlocking, and for Home pressed on Home. Under a scan preset, one
follows 150 scan frames too.

#### What draws a full refresh

- **The first frame after boot.**
- **The first frame after the panel sleeps** — releasing `lvgl_display::HoldGlass` draws the whole screen full `[FW]`.
- **A call to `lvgl_display::RequestFull`** — Home's tile pressed on Home, the lock screen as it locks, and
  `router::CloseOverlay` as a full-glass overlay closes: the keyboard, and the lock screen as it unlocks.
- **A limit** — the frame after `kRefreshPartialLimit` (20) counted partials, or after `kUncountedPartialLimit` (60)
  uncounted ones; and under a V1.0 scan preset, a 2 s pause after 150 frames by scans.
- **The one-bit frame after a greyscale refresh.** Greyscale is for a still image
  ([DESIGN → Colors → The four levels](../DESIGN.md#the-four-levels)); only the bench build's screens ask for one.
- **A recovery** — a partial that fails is drawn again in full at once, and the frame after a failed refresh, settle or
  standby is full, since the glass is then unknown.

#### Sleep, sheets and dialogs

- **Going to sleep draws no full refresh** — auto-sleep's mark is drawn, then the panel sleeps.
  - **The mark is one partial**, on both boards.
  - **Under a V1.0 scan preset at 15–35 °C**, scans draw it, and `SleepPanel` runs their clean-up pass at once (§3.3).
  - **The mark changes 335 px in a 27 × 27 box** `[HOST]` — counted over the status bar's rows of the partial frames
    `p1` and `p1_asleep_b1`, which `tests/host/home_lvgl_test.cpp` saves.
- **A bottom sheet and a dialog open and close on a partial** — the router asks no full refresh for them. A sheet's
  close leaves no ghost where its inverted chosen row stood, on a V1.0 and a V2.0 `[SEEN]`.

#### What counts while the keyboard is open

- **Only a typing press, a page switch or a finger's pressed look counts toward the 20** `[P]` 2026-11-21, the pressed
  look `[P]` 2026-12-01 — the keyboard sets `lvgl_display::SetPartialCounting(PartialCounting::kTypingOnly)` as it opens
  and `kEvery` as it closes.
- **`lvgl_display::NoteTyping` marks a frame as counted** — a character or Space, Delete on a non-empty text, the
  field's clear cross, a page switch (Shift, 123, ABC, #+=; one partial), and a finger's pressed look
  ([APP_ARCHITECTURE §7](APP_ARCHITECTURE.md#the-pressed-look)). A ring move and a password's last character hiding
  do not call it.
- **`Send` reads the flag once a frame**, so a frame that joins a ring move and a typing press counts.
- **The arithmetic is `PartialsCounted` and `PartialsOverLimit`** (`glass_rules.h`) — a frame that counts none is never
  forced full by the 20. With the count at 0 as the keyboard opens, and short of the ceiling below, the 21st typed
  character is drawn full.
- **The uncounted frames add to a count of their own** — the 61st uncounted frame since the last full refresh is drawn
  full. The keyboard's opening frame is already one of them. A full or grey refresh resets both counts.
  `tests/host/glass_rules_test.cpp` runs both rules against a counter `[HOST]`.
- **60 is a start** `[P]` 2026-11-21, to be tuned on the glass `[?]` (§7). What the uncounted moves leave, dither
  and black rings, builds up between those full refreshes with no ghost on a V1.0 and a V2.0 `[SEEN]`.
- **Opening the keyboard is not a typing press**; closing it is a full refresh.

#### Scans count nothing on a V1.0

- **`Send` returns from `SendByScans` before either count** — a ring move or a typed character drawn by scans adds to
  neither, and nor does `P6 Clean-up`'s pass at rest (`CleanUpAtRest`). Its bound is the full refresh after 150 scan
  frames. `Keep waveform`, the default, never scans, so both counts apply as on a V2.0 (§3.4, §3.5).

#### Two full refreshes never run back to back

- **A full or grey asked for too soon waits in `Send`** (`WaitAfterFlash`; `FlashWaitMs` in `glass_rules.h`, host
  tested) — the last full or grey refresh's own time, counted from its end, sets the gap. The frame waits out what is
  left of it, then runs with what LVGL drew. It is never dropped.
- **The gap follows the controller and the temperature** — it is the last refresh's measured time: about 1 s after a
  full on a V2.0 and 1.6 s on a V1.0, 1.25 s and 1.31 s after a grey (§4) `[MEAS]`.
- **Held times on the bench build's pages** `[MEAS]` 2026-11-20, from the log's `full refresh held %lu ms` line.
  - Leaving Four greys straight after it lands held the full 546–607 ms on a V2.0 and 587–852 ms on a V1.0.
  - Two Full presses held the second 1443–1523 ms on a V1.0.
- **A press during the wait still ticks**, and is replayed after it, in the frame after the held one.
- **A failed refresh sets no gap**, since it flashed nothing, so a retry never waits on a busy timeout. The full that
  redraws a failed partial runs at once.

#### The status line's refresh

- **A line shown, replaced or retracted is one partial of the band alone, 480 × 80** — the band is
  `spacing.list-row-height` under the status bar, y 44 to 123, and nothing below it moves `[HOST]`
  (`tests/host/status_line_lvgl_test.cpp`; [APP_ARCHITECTURE §7](APP_ARCHITECTURE.md#the-status-line)).
- **Each partial by the OTP counts toward the 20** — under a V1.0 scan preset at 15–35 °C, scans draw the band, so
  it counts none (§3.4). A line that leaves with its screen costs no refresh of its own.
- **Its lower rule leaves no trace** — the 2 px hairline is the thinnest feature on the glass, and a retraction leaves
  none on a V1.0 or a V2.0: the band reads as plain words with no box, so the rule shows only while news does `[SEEN]`.
- **Only the bench build's screens reserve a band**; no product screen does.

Where it lives: `components/lvgl_display/display.cpp`, `components/lvgl_display/include/glass_rules.h` and
`components/widgets/src/keyboard.cpp`.

---

## 4. Measurements

**Times are per refresh, from the call to the panel's return, and per frame of the benchmark's animation — a black bar
growing and shrinking by 36 px a frame on a white track** `[MEAS]`.

### 4.1 The V2.0 board (SSD2677)

**A V2.0 refresh takes 1007–1198 ms full, 377–462 ms partial and 1237–1253 ms grey** `[MEAS]`. The 85 Hz partial is the fastest at 408 ms a frame, the default waveform rate 458 ms `[MEAS]`.

| Refresh | Total | Drive | Frame of the animation | Source |
| --- | --- | --- | --- | --- |
| Full | 1007–1050 ms | 876 ms | — | `[MEAS]` |
| Partial, waveform rate | 429 ms | 416 ms | 458 ms, 2.18 fps | `[MEAS]` |
| Partial, 75 Hz | 433 ms | 416 ms | 456 ms, 2.19 fps | `[MEAS]` |
| Partial, 85 Hz | 381 ms | 369 ms | 408 ms, 2.45 fps | `[MEAS]` |
| Partial, 65 Hz | — | 462 ms | 677 ms | `[?]` — measured on Seeed's driver |
| Partial, a forced 35 °C or 50 °C slot | — | 404 ms | 621 ms — no change | `[?]` — measured on Seeed's driver |
| Grey | 1237–1253 ms | 1036–1052 ms | — | `[MEAS]` on 2026-11-20 (commit `e44bcc8` and the working tree, ESP-IDF v6.1.1, LVGL 9.6.0) — Seeed's driver took 1759 ms |
| Full, at commit `9b02df8`, the whole application running | 1148–1162 ms | 876 ms | — | `[MEAS]` on 2026-12-07 |
| Partial, at commit `9b02df8`, the whole application running | 422–437 ms | 400–417 ms | — | `[MEAS]` on 2026-12-07 |
| Partial, 85 Hz, at commit `9b02df8`, the whole application running | — | — | 405 ms | `[MEAS]` on 2026-12-07 |
| Full, at commit `880fdec`, a tour and a stress walk | 1053–1198 ms | 875–879 ms | — | `[MEAS]` on 2026-12-31, 52 fulls |
| Partial, 85 Hz, at commit `880fdec`, a tour and a stress walk | 377–462 ms | 352–370 ms | — | `[MEAS]` on 2026-12-31, 1002 partials, median 395 ms |

- **The measured rows, and the table below, are on ESP-IDF v6.1.1 and LVGL 9.6.0, the partials through the partial
  window**; the `[?]` rows are Seeed's driver. With the whole frame streamed, the animation runs at 489, 488 and 440 ms a
  frame; on LVGL 9.5.0, at 481, 481 and 432 ms `[MEAS]`.
- **Seeed's undocumented sends, each left out in turn** — the drive's time with all of them, then without each, on
  ESP-IDF v6.1.1 and LVGL 9.6.0 `[MEAS]`:

  | Left out | Full, drive | Partial, drive | Frame at 85 Hz |
  | --- | --- | --- | --- |
  | None — Seeed's sequence, the whole frame streamed | 876 ms | 416 ms | 439 ms |
  | `0xA5` | 406 ms | 405 ms | 428 ms |
  | `0x62`, `0xE7`, `0xE9` or `0xE0`'s bit 4, each alone | 875–876 ms | 416 ms | 440 ms |

- **With the whole application running at commit `9b02df8`, the full's drive is 876 ms** `[MEAS]`.
  - The partial's drive is 400–417 ms against 416 ms, and the 85 Hz frame 405 ms against 408 ms.
  - The full's total is 1148–1162 ms, 98–155 ms over the 1007–1050 ms above. Its cause is not measured (§7).
- **A whole frame goes out in 39 ms** — 96000 bytes at 20 MHz, encoded while the last chunk sends `[MEAS]`.
- **A drive after a standby or a greyscale refresh adds 83 ms** to power the supply on `[MEAS]`. So does every full,
  which powers the supply off first. A repeated full's total is not remeasured `[D]`.

### 4.2 The V1.0 board (SSD1677)

**A V1.0 refresh takes 1572–1579 ms full and 508–519 ms partial, 740–744 ms after 1 s at rest; the scans reach 85 ms a frame at 2 x 12, against 541–543 ms for a partial** `[MEAS]`.

| Refresh | Total | Drive | Frame of the animation | Source |
| --- | --- | --- | --- | --- |
| Full | 1572–1579 ms | 1508 ms | — | `[MEAS]` |
| Partial, Seeed | 512–519 ms | 470–471 ms | 543 ms, 1.84 fps | `[MEAS]` |
| Partial, kept waveform | 508–515 ms | 467 ms | 541 ms, 1.84 fps | `[MEAS]` |
| A new screen drawn by scans under `P6 Clean-up`, then the clean-up at rest | The clean-up's partial 657–658 ms, once the glass rested 2 s; no pass through white, so nothing before the scans' first frame; three changes logged on 2026-12-23, ESP-IDF v6.1.1 and LVGL 9.6.0 | — | — | `[MEAS]` |
| Partial, kept waveform, over a key walk of the shipping build, the working tree after `06be5c3` | 48 of 55 took 740–744 ms, each after the 1 s standby, which `0xC0` ends before the partial's `0xFF` `[D]`; the other 7 took 517–542 ms | about 608 ms; about 470 ms | — | `[MEAS]` on 2027-01-01 |
| A new screen over 15 % changed, one OTP partial | 739 ms, drive 609 of it; the logged stages (render 179–189, pack 90, latch 81, stream 39) overlap, so they sum past the total. Home to Settings and Settings to Home, three changes on one V1.0, 2026-12-23 | — | — | `[MEAS]` |
| Grey | 1312 ms | 1209–1210 ms | — | `[MEAS]` on 2026-11-20 (commit `2b1a32b`, ESP-IDF v6.1.1, LVGL 9.6.0) |
| Partial, a forced 50 °C or 70 °C (`0x1A`) | — | 467 ms | — | `[MEAS]` |
| Partial, a forced 90 °C | — | 1505 ms | — | `[MEAS]` |
| Scans 2 x 12 | 27–39 ms a scan | 19–20 ms | 85 ms, 11.8 fps | `[MEAS]` |
| Scans 3 x 10 | — | — | 107–108 ms, 9.3 fps | `[MEAS]` |
| Scans 4 x 10 | — | — | 124 ms, 8.1 fps | `[MEAS]` |
| Full, at commit `9b02df8` | 1580 ms | 1509 ms | — | `[MEAS]` on 2026-12-07 |
| Partial, Seeed, at commit `9b02df8` | — | — | 545 ms | `[MEAS]` on 2026-12-07 |
| Partial, kept waveform, at commit `9b02df8` | — | — | 545 ms | `[MEAS]` on 2026-12-07 |
| Scans 3 x 10, at commit `9b02df8` | — | — | 106 ms | `[MEAS]` on 2026-12-07 |
| Scans 4 x 10, at commit `9b02df8` | — | — | 122 ms | `[MEAS]` on 2026-12-07 |
| Every refresh of a stress walk, frame buffers in PSRAM (APP_ARCHITECTURE §11) | Partial: 73, median 517 ms, longest 673 ms; full: 1583 ms. The baseline build with them internal: median 515, longest 666, full 1581 | — | — | `[MEAS]` on 2026-12-25, `stress_walk.py`, 10 loops over every screen |

- **The measurements at commit `9b02df8` agree with the ranges above within 4 ms** `[MEAS]`.
  - The full is 1580 ms against 1572–1579.
  - The Seeed partial's frame is 545 ms against 543, and the kept waveform's 545 ms against 541.
  - Scans 3 x 10 are 106 ms against 107–108, and scans 4 x 10 122 ms against 124.
- **The animation column is on ESP-IDF v6.1.1 and LVGL 9.6.0**, measured three times. The same firmware on LVGL
  9.5.0 gives 80, 99 and 119 ms for the scans. LVGL 9.6.0 adds 1–9 ms a frame: 5 ms on scans 2 x 12 and 4 x 10, 8 ms on
  3 x 10, measured twice. The person keeps 9.6 for the newer LVGL `[MEAS]`.

- **The OTP holds one partial waveform from room temperature to 70 °C** — a forced temperature found nothing faster
  `[MEAS]`.
- **A scan's drive is about 10 ms a frame** — 2 frames 19–20 ms, 7 frames 69 ms `[MEAS]`.
- **A scan's upload is 0–10 ms** — only the rows and columns in play `[MEAS]`.
- **A pixel finishes in about 12 scans at the 2 x 12 preset** — about 0.35 s `[D]`.
- **The scans draw clean frames: no earlier position of the bar stays on the glass** `[SEEN]`.

---

## 5. Decisions

**Each driver and scan choice below has a reason and a rejected alternative; the table lists them.**

| Decision | Why | Alternatives that don't work, and why |
| --- | --- | --- |
| Our own drivers, `ssd1677` and `ssd2677`, behind one `epaper::Panel` | One image runs on both revisions; Seeed's sequences are kept command for command while the plumbing is ours | Seeed's driver as vendored — its frame took 113–124 ms to send against our 39 ms on a V2.0 board `[MEAS]`; its core reset the controller on every change of mode and compiled the UC8179 driver, whose opcodes burn the SSD2677's OTP `[SRC]` `[DS]` |
| A new screen on the SSD1677 is an ordinary frame, one partial as on the SSD2677 | The person's choice, 2026-12-23 `[P]`: "This is much better and I don't notice any ghosting let's keep it to this" `[SEEN]`, said of scans and a clean-up; no blank page between | Two partials through white — 1.0–1.25 s (median 1026 ms over 15 changes in use, 1248 ms over 73 each after a standby, `0xFF` both passes), a blank page each time `[MEAS]`; a full refresh for every new screen — clean, but about 1.6 s and a black flash each time `[MEAS]` |
| `Keep waveform` is the SSD1677's default | The person's choice, 2027-01-01 `[P]`: no ghost after page changes (§3.5) `[SEEN]` | `P6 Clean-up`, a trial preset and slower scans — a page's scans had not finished as the next came, or the ghost stayed (§3.5) `[MEAS]` `[SEEN]` |
| Scans on the SSD1677, InkBoy's method, kept as bench presets | A change shows within one scan and every pixel still gets a full drive: 11.8 fps against 1.84 `[MEAS]` | One short pulse per frame — the pulse is all the drive a pixel gets, so a pixel that has not finished is never driven again; a forced temperature — the OTP holds no faster partial waveform (§4.2) |
| No scans on the SSD2677, until its open item in §7 is answered | Its datasheet documents no command to load a waveform, and its documented OTP commands burn with the chip's own power `[DS]`. `0x20` loads one into RAM in two open-source drivers `[OSS]`, allowed (§2); its scans faded held pixels on our V2.0 (§3.6). A frame rate and the partial window are its levers today: 85 Hz is about 1.1 times faster than the dynamic rate, 408 ms a frame against 458 (§4.1) — but 85 Hz printed a looping dithered animation's pose over hours on a V2.0 (§6) `[D]` | A forced hotter temperature — no faster partial on Seeed's driver (§4.1) `[?]`; UC8179-style tables (`0x20`–`0x24`, PSR's register bit) — on the SSD2677 that bit is blanking mode, and its `0x90` and `0x91` burn the OTP `[DS]` |
| A budget in one direction per change, equal both ways | No net charge on a pixel that goes and comes back | Pushing unchanged pixels to re-saturate them — always the same direction, so charge builds |
| Scans only for changes of at most 15 % of the pixels | A change past it, as a new screen's may be, is drawn the whole way at once by the OTP's waveform | Scans for everything — a whole screen's change would need the same 12 scans with nothing to gain |
| The full refresh after 150 scan frames waits for a 2 s pause | Motion is never interrupted by a full refresh — about 1.6 s on a V1.0 board `[D]` | The 20-partials rule counted per scan frame — a full refresh every 2 s of animation `[D]` |

---

## 6. Traps

### 6.1 Scans and standby

**Each trap below is a symptom of the scans or the SSD1677's standby, with its cause and fix.**

- **The scanned area shows the inverse of the frame.** Where a moving bar is now stays white, where it stood turns
  black, and changing text shows white on black → the scan waveform's polarity is reversed. On this glass VSL drives
  white and VSH1 black, the opposite of the Xteink X4 table's sense → LUT1 at VSL, LUT2 at VSH1 (§3.3) `[SEEN]`.
- **Frames stall until the last scan of a change is done, about 450 ms a frame** → the scan task takes the engine back
  the instant it releases it. Lowering its priority below LVGL's does not help. The two tasks are not pinned. A
  task the scheduler runs on the other core can win the lock before the woken frame does `[MEAS]` `[D]` → the scan task
  steps aside after each scan while a frame waits (`s_frame_waiting`), which brings a frame to 80–85 ms (§4.2) `[MEAS]`.
- **Every scan or quick drive costs about 80 ms more than its frames** → `0x22` = `0xCC` re-enables the clock and the
  drive's supply each time → turn them on once and drive with `0x0C` `[MEAS]`.
- **Pixels outside a scan's area move on a later scan** → a windowed upload leaves the last masks in RAM → upload the
  union of this scan's area and the last one's (§3.3) `[FW]`.
- **The V1.0 freezes for 8 s at a time when left on a page, touch and buttons dead** → a partial drawn with `0xFF`
  turns the clock and the drive's supply off at its end. `0x03` driven again with the clock off holds BUSY until the
  8 s timeout. A standby that does so, retried on LVGL's task, freezes the input `[MEAS]` → standby drives nothing
  when the supply is already off. A failed standby is not retried: the next refresh resets the controller and is
  drawn full `[FW]`.

### 6.2 Fading black, prints and the screenshot

**Each trap below is a symptom seen on the glass, with its cause where known.**

- **The V2.0's black fades a few seconds after a refresh** → the idle standby's power-off (`0x02`), Seeed's step too
  — with standby off, black held on the glass `[SEEN]` → the SSD2677 stays powered between refreshes (§3.1) `[FW]`.
- **A faint ghost of the page before stays on a V1.0 as a person moves between pages** → under a scan preset the next
  page comes before the scans end, and the clean-up waits for a rest `[MEAS]`. That this makes the ghost is inferred
  `[D]` → the default is `Keep waveform` (§3.5).
- **A dithered grey keeps a lighter print of an earlier image under every drive faster than the OTP's partial** → a
  dither is lone pixels, and a short drive likely switches them less fully than a solid black `[?]`. Seen by the person
  on a V1.0, 2026-11-25, on a looping dithered animation: the print stayed under scans up to 4 x 15, under clumped
  dithers and a shaken pass at 3.3–4.4 fps. A clean-up at each pause cleared it only at rest, and solid greys cleared
  it but lost the detail `[SEEN]`. The OTP's own partial (`Keep waveform`, §3.5) left none → judge any scan preset on a
  dithered grey for a print before making it the default `[?]`. Judged so (§3.5), `P6 Clean-up` left no ghost on a
  dithered lane after a sweep, and a faint one under two dithered balls after a bounce `[SEEN]`.
- **After hours of one looping animation, a dithered figure keeps a print of a pose through full refreshes and a
  power-off, on both boards** → the dither's pixels retain the pose. On the V2.0, 85 Hz's shorter partial drove them;
  at the dynamic rate (`0x30` = `0x08`) the person saw no print minutes later and called it a fix (2026-11-27).
  Not the temperature: 27.7 °C, the OTP's 25 °C partial (§2) `[SEEN]` → a remedy to use: shift the dither's phase at
  each full refresh, so no pixel is always a lone one, and drift a moving figure a pixel with it. 10 to 40 black and
  white cycles on the V2.0 cleared the print only partly, and "very very faint" after the phase shift `[SEEN]`. On both
  boards the print faded in on the still figure with the board off, and the next start's full refresh hid it (the
  person, 2026-11-28, photographed) `[SEEN]`.
- **A black area drawn by a full refresh relaxes to grey within seconds on both boards; black a partial drove holds**
  → seen by the person on a screen of white on black, 2026-11-28 `[SEEN]`. A remedy to use: a partial over the black
  pixels drives them black again, and once more 3 s after a full. Whether a screen with only some black does the same
  is not tested `[?]`.
- **The board's screenshot is clean but the glass is not** → `tests/bench/screenshot.py` sends the frame the firmware
  asked for, not the ink → judge the glass by eye or photograph `[FW]`.

---

## 7. Open items

**Each item below is unmeasured or unproven, with what unblocks it.**

| Item | Status | Unblocked by |
| --- | --- | --- |
| Whether one short pulse a frame, with the polarity now known, clears as well as the scans — the single-pulse and kick-and-drive presets were tried with the polarity reversed | Open | A single-pulse preset at the corrected polarity, judged on a V1.0 board's glass |
| Whether the SSD2677's glass needs `0x62`, `0xE7`, `0xE9` and `0xE0`'s bit 4 — none changes a refresh's time (§4.1) | Open | A build without each on a V2.0 board, the full and partial refreshes judged on the glass |
| What the SSD2677's OTP holds — on our V2.0 on 2026-12-13, `0x92` (ROTP) gave one dummy byte, then 6144 bytes; two reads in one boot differed in one byte of 6145, and bytes `0x0000`–`0x1175` matched across two boots while the rest changed on each, so it is not data `[MEAS]`. Its halves differ, so the UC8179's two identical 3 KB banks do not fit `[MEAS]` | Open | The dump, `tests/bench/data/ssd2677_otp_v2.bin` — the first boot's 6144 bytes, the dummy byte left out, only `0x0000`–`0x1175` data — decoded against the RAM waveform's format; the module's spec from Seeed |
| How the SSD2677's OTP data is laid out — a marker, `5A` `xx` `0F` `5A` with `xx` `0x5E`, `0x0F` or `0xAF`, opens eight blocks, 455 bytes apart but for two gaps of 870; most bytes are `0xFF` with a few bits cleared, like the RAM waveform's counts (§3.6) `[MEAS]`. No public document gives the layout `[?]` | Open | The same dump, its blocks matched against the RAM waveform's tables and groups |
| Whether a RAM waveform (`0x20`) drives our V2.0 safely and faster than 85 Hz partials `[OSS]` | Open — its scans move pixels 3 times faster but fade the held ones (§3.6) | The level codes from Solomon Systech or Seeed: one that holds a pixel undriven, or a VCOM setting that keeps held pixels unmoved; then the held-pixel test of §3.6 again on a bench V2.0 |
| The SSD2677's idle current with its supply left on between refreshes, against a standby — the battery cost of keeping black from fading (§3.1) | Deferred — until the application is complete (the person's choice) | The fuel gauge's current read on battery, idle on a V2.0 running the application, powered and in standby |
| The SSD2677 at 65 Hz on our driver — measured slower than the dynamic rate on Seeed's driver (§4.1) | Open | A benchmark with a 65 Hz preset on a V2.0 board — the bench build's benchmark (`bench`) holds none, so its `hw_test` gets one |
| Whether a forced hotter slot changes the SSD2677's partial on our driver — no change on Seeed's driver (§4.1) | Open | A benchmark build with a forced 35 °C and 50 °C partial slot on a V2.0 board |
| Ghosting after many scan frames before the full refresh at 150 | Deferred — no product frame is drawn by scans | A long animation on a V1.0 board under a scan preset, then the glass checked before the full refresh |
| Scans 2 x 12 at 124 ms a frame in one benchmark on LVGL 9.6.0, against the 85 ms of §4.2 — scans 3 x 10 gave 107 and 108 ms in two runs `[MEAS]`. On 2026-12-23 the bench build's `bench` on a V1.0, on USB, gave Seeed 547, Keep waveform 546, Scan 2 x 12 106, Scan 3 x 10 125, Scan 4 x 10 144, P2 Balanced 107 and P6 Clean-up 106 ms a frame `[MEAS]`: the full partials within 2–5 ms of §4.2, every scan preset about 20 ms slower — a per-frame offset whose cause (the restored bench screen, LVGL, the board) is not known | Open | A benchmark build run three times on a V1.0 board at room temperature, beside §4.2's commit |
| The scans below 15 °C and above 35 °C — the window is a guess, not a measurement | Deferred — no product frame is drawn by scans | The scans judged on the glass in the cold and the heat |
| Whether the 85 Hz default prints a pose of a looping dithered animation on a V2.0 over a day, and whether the dynamic rate (§3.5) prevents it — the person, minutes after the change: "this seems to fix the issue" (2026-11-27) | Open | A day of a looping dithered animation on a V2.0 board at each rate, the log's °C beside it |
| The V2.0's full total at commit `9b02df8`, 1148–1162 ms, sits 98–155 ms over §4.1's 1007–1050 ms with the same 876 ms drive | Open | Timing the supply's power-up and the application's load beside the drive |
| Whether a V1.0 under `Keep waveform` leaves a print or ghosting over a day's use, on pages full of text, or in the cold or the heat. The first look's one partial, 2026-12-23, left a ghost `[SEEN]`; the 2027-01-01 look saw none on nearly empty pages (§3.5) | Open | A day's use on a V1.0 with a full card, the glass looked at after pages that change most of it, indoors, cold and hot |
| Whether the scan presets' ratings of §3.5 hold at 20–28 °C over three runs each | Deferred — no product frame is drawn by scans | A moving test rated again at 20–28 °C, three runs a preset, on the bench build's moving test (`anim`, in `hw_test`) |
| The panel's life under scans | Deferred — no product frame is drawn by scans | A long run on a V1.0 board, the glass checked against a fresh full refresh |
| Whether 60 uncounted partials while the keyboard is open (`kUncountedPartialLimit`, §3.7) is the right ceiling before a full refresh `[?]` | Open | A long key walk on a V1.0 and a V2.0, the glass looked at for ghosting before the full |
| Whether a V2.0 shows a ghost over a password field after a long password — each character counted once draws two partials there, the second its hiding after `motion.password-reveal` `[?]` | Open | A long password typed on a V2.0, the field looked at |
| Whether auto-sleep's leaf, one partial on a V1.0, reads clean for the minutes before the chip sleeps, and whether a supply left on at deep sleep marked the glass of a V1.0 run that way | Open | The leaf photographed on a V1.0 after the panel sleeps |
