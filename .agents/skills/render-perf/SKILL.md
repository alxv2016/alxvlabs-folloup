---
name: render-perf
description: Keeps FolloUp's frames on the reTerminal Sticky's e-paper glass cheap and its memory and stacks in budget, carried in the skill (references/render_perf.md, adapted from Byte 90's render and performance guardrails for a glass where nothing animates and the refresh is the motion) — what a refresh costs stage by stage from LVGL's render to the waveform (render, pack, latch, stream, power on, drive) and the refresh log's line, invalidating only what changed and one refresh per outcome, a still screen that draws nothing, timers, esp_timers and tasks stopped on exit and paused on cover, greys as dither codes and no blend mode or layered opacity on a render surface, no libm or run-time divide per pixel in the pack, dither or encode, every frame buffer and task stack in PSRAM unless DMA, an interrupt, flash or sleep needs internal RAM (APP_ARCHITECTURE §11), finding what costs a refresh one change at a time on a V1.0 and a V2.0, and the stress walk on the device (tests/bench/stress_walk.py with the bench console's heap, heap mark, stacks and route words) that holds internal RAM's low, its largest block, every stack and the refresh times to a pass; with render_checks.py (R1 blend, R2 libm, R3 a divide per pixel). Use when changing the frame path — LVGL's render, the pack, the dither, a driver's encode — a display buffer, a task or its stack, a screen's timers or lifecycle, anything that redraws on a timer; when a refresh grew, internal RAM leaks across a walk or a stack runs short; when running or reading the stress walk; or when reviewing such a change.
metadata:
  scope: project
---

# Render and performance

What keeps a frame on the reTerminal Sticky's glass correct and cheap, and the board's internal RAM and stacks inside
their budgets while it runs. The rules and their reasons are kept in this skill at
[references/render_perf.md](references/render_perf.md), cited `RENDER_PERF §n`; this page condenses them in one-line
rules and holds the steps. Where memory goes is [APP_ARCHITECTURE §11](../../../docs/APP_ARCHITECTURE.md#11-memory-placement)'s,
each refresh and its measured times [STICKY_EPAPER_WAVEFORMS](../../../docs/STICKY_EPAPER_WAVEFORMS.md)'s, and what a
change costs on the glass the [`motion`](../motion/SKILL.md) skill's. Those win over the reference, and the reference
over this page — fix the skill if they disagree.

**The target.** The reTerminal Sticky: an ESP32-S3R8 with about 300 KB of internal RAM and 8 MB of PSRAM, a 480 × 800
portrait e-paper glass on the SSD1677 (V1.0) or the SSD2677 (V2.0), one image for both, drawn by LVGL 9. The board's
own rules are the [`sticky-hardware`](../sticky-hardware/SKILL.md) skill's; a screen's lifecycle and LVGL's threading
are [`esp-idf-app`](../esp-idf-app/SKILL.md)'s; flashing and the bench scripts are
[`build-run-test`](../build-run-test/SKILL.md)'s; every change runs through [`harness`](../harness/SKILL.md).

## When to use

- Changing the frame path — LVGL's render, the pack, the dither, a driver's encode — or a display buffer.
- Adding or changing a task or its stack, or deciding whether an allocation is internal or PSRAM.
- A screen that starts a timer, an `esp_timer` or a task, or redraws on a timer.
- A refresh that grew, internal RAM that falls across a walk, a stack running short.
- Running the stress walk, reading its result, or setting one of its floors.
- Reviewing a diff that touches any of the above.

## Task lookup

| Task | Read |
| --- | --- |
| What a refresh costs, stage by stage; the refresh log's line | RENDER_PERF §1 |
| Invalidating, one refresh per outcome, a still screen | RENDER_PERF §2 |
| Timers and tasks on exit and cover | RENDER_PERF §3 |
| Render surfaces, greys and overlap | RENDER_PERF §4 |
| The pack, encode and dither paths | RENDER_PERF §5 |
| Where a buffer or a stack goes — PSRAM or internal | APP_ARCHITECTURE §11; the frame path's buffers RENDER_PERF §6 |
| What costs a refresh, and how to find it | RENDER_PERF §7, §8 |
| The stress walk's budgets and what passes | RENDER_PERF §9 |
| Tagging a figure | RENDER_PERF §10 |
| A symptom | RENDER_PERF §11 |
| What does not carry over from Byte 90 | RENDER_PERF §12 |
| What is unmeasured | RENDER_PERF §13 |

## Rules

### Do

1. **Read a refresh by its stages before changing it** — render, pack, latch, stream, power on, drive, from the
   refresh log; the drive is the controller's, the render and the pack the firmware's (RENDER_PERF §1).
2. **Invalidate only the objects that changed** — and keep the invalidated areas under LVGL's 32 (RENDER_PERF §2.1).
3. **Land one outcome in one refresh** — every object's new state set under one lock (RENDER_PERF §2.2).
4. **Let a still screen draw nothing** — a self-update no faster than 5 s, the clock once a minute (RENDER_PERF §2.3).
5. **Stop what `OnEnter` started in `OnExit`, pause look-only work on `OnCovered(true)`, and free buffers in the
   destructor** — LVGL timers, `esp_timer`s, tasks (RENDER_PERF §3).
6. **Draw a grey as a dither code, and overlap by geometry** (RENDER_PERF §4).
7. **Hoist libm and divides out of every loop that runs per pixel or per byte** — tables, shifts, masks, a
   reciprocal; mark a once-a-frame line `render-exception: <when it runs>` (RENDER_PERF §5).
8. **Put every frame buffer, render buffer and task stack in PSRAM, asked for by capability** — internal RAM only for
   what DMA or an interrupt reads, or a stack whose task touches flash or sleeps, with a comment saying which
   (APP_ARCHITECTURE §11; RENDER_PERF §6).
9. **Find what costs a refresh with the cheap control first, the build's settings next, then one change at a time on
   a V1.0 and a V2.0** (RENDER_PERF §8).
10. **Pass the stress walk on a V1.0 and a V2.0 before handing over a change to the frame path, a buffer, a task or a
    screen's lifecycle** — no reset, internal RAM back after the loops, the low, the largest block and every stack over
    their floors, every stack where APP_ARCHITECTURE §11 puts it, refreshes within the waveform doc's times
    (RENDER_PERF §9).
11. **Tag every performance figure, with its conditions; measure, never derive or scale one** (RENDER_PERF §10).

### Never

- **Put a blend mode or layered opacity on anything drawn to the glass** — an intermediate layer every frame, and one
  bit of it shows (RENDER_PERF §4).
- **Call libm, or divide by a run-time value, per pixel in the pack, the dither or an encode** (RENDER_PERF §5).
- **Invalidate the whole screen when part of it changed** (RENDER_PERF §2.1).
- **Redraw an unchanged value on a timer, or update a screen an overlay covers** (RENDER_PERF §2.3, §3).
- **Allocate a buffer "in internal RAM when it fits"** — it takes what the radio's join and a DMA buffer need later
  (APP_ARCHITECTURE §11; RENDER_PERF §6).
- **Give a task that touches flash or sleeps a PSRAM stack** — ESP-IDF's cache-off check aborts it
  (APP_ARCHITECTURE §11; RENDER_PERF §6).
- **Set `ESP_INTR_FLAG_IRAM` on the shared SPI bus** — PSRAM-stack tasks keep its transactions on their stacks
  (APP_ARCHITECTURE §11).
- **Set a floor or a tolerance for the stress walk without measuring it** — each is `[?]` until a walk reads it
  (RENDER_PERF §13).

## Procedure

### Render and performance work

1. Read RENDER_PERF's section for the change — §1 for a refresh, §2 for a redraw, §3 for a timer or a task, §5 for the
   pack or an encode, §6 and APP_ARCHITECTURE §11 for a buffer or a stack.
2. `python3 .agents/skills/render-perf/scripts/render_checks.py` — 0 hits; with `--divide <regex>` for a divide the
   change adds to a loop.
3. Chasing a cost: RENDER_PERF §8 — the refresh log's stages with the suspect present and absent, then the build's
   settings, then one change at a time, each measured on a V1.0 and a V2.0 with its conditions.

### The stress walk

1. Flash the board (no yes needed, the guard logs it; `build-run-test`), shipping build for the loops, the bench build
   (`sdkconfig.bench`) for `--ap`, whose `wifi ap on|off` word only that build has.
2. `python3 tests/bench/stress_walk.py --loops 10 --ap 0 --csv <file> --log <file>` — it opens every screen by `route`,
   reads `heap` after each loop and `stacks` at the end, and prints a PASS or FAIL per budget and a `RESULT` line
   (RENDER_PERF §9.2). `--test` is its self-test.
3. Compare against the last walk's figures in APP_ARCHITECTURE §11 (What the placement gives back) and RENDER_PERF
   §9.1; a walk that passes stands for the sign-off on what it walked. Ghosts and prints stay on the person's "Judge on
   the target" list.
4. Write what the walk measured with its tag and conditions — a floor or tolerance into RENDER_PERF §9.1 and out of
   §13; a placement's figures into APP_ARCHITECTURE §11; a refresh time into STICKY_EPAPER_WAVEFORMS §4.

### Reviewing a change

1. Run the render checks; read the diff for the review-only items in Checks.
2. A new task or buffer: its placement against APP_ARCHITECTURE §11's tables, and the table updated in the same change.
3. A change to the frame path, a buffer, a task or a lifecycle: the stress walk's result on the board, or the reason
   it was not run.

## Checks

```sh
python3 .agents/skills/render-perf/scripts/render_checks.py         # R1 blend, R2 libm over the render paths — 0 hits
python3 .agents/skills/render-perf/scripts/render_checks.py --divide '[/%] ?width\b'   # R3, a divide the regex names
python3 .agents/skills/render-perf/scripts/render_checks.py --test  # the script's own cases
python3 tests/bench/stress_walk.py --test                           # the walk's own cases, no board
```

`render_checks.py` is run by hand: `.agents/project.py` sets no `RENDER_PATHS` and wires no check to it, so with no
path given it reads the render paths listed in the script — `components/lvgl_display`, `epaper`, `ssd1677`, `ssd2677`,
`widgets` and `ui`.

- [ ] (script) **Render** — `python3 .agents/skills/render-perf/scripts/render_checks.py` prints R1 and R2 at
  `0 hits (baseline 0)`: no `lv_obj_set_style_blend_mode`, `…_opa_layered` or their `lv_style_set_…` forms, and no libm
  call outside a comment or a line marked `render-exception: <reason>`, in the render paths (RENDER_PERF §4, §5).
- [ ] (script) **Render self-test** — `python3 .agents/skills/render-perf/scripts/render_checks.py --test` prints
  `self-test: 50 of 50 cases pass`.
- [ ] No whole-screen invalidation for a part, no timer redrawing an unchanged value, and every timer and task a screen
  starts stopped on exit or cover — review holds these, the script cannot (RENDER_PERF §2, §3).
- [ ] Every new buffer and stack asked for by capability, PSRAM unless DMA, an interrupt, flash or sleep needs
  internal, the reason in a comment, and APP_ARCHITECTURE §11's table updated (RENDER_PERF §6).
- [ ] A change to the frame path, a buffer, a task or a screen's lifecycle passed the stress walk on a V1.0 and a V2.0
  (RENDER_PERF §9.2).
- [ ] Every performance figure tagged, with its conditions, and none scaled from an old one (RENDER_PERF §10).

## Traps

- **A widget smears into diagonal lines inside its own box** → shear, a stride mismatch in the render or the pack →
  if `screenshot.py`'s frame shows it, it is the firmware's: find the area's resize or the pack's arithmetic. **A faint
  earlier image on the glass with a clean frame** → a ghost or print, the ink's → the refresh policy, never the render
  path (RENDER_PERF §11; STICKY_EPAPER_WAVEFORMS §6).
- **A refresh grew** → read its stages in the log: render or pack grew is the firmware's (an area invalidated wider, a
  blend, a libm call, a buffer moved); drive grew is the waveform's (a preset, the temperature, the supply's power-on)
  → compare with STICKY_EPAPER_WAVEFORMS §4, change one thing (RENDER_PERF §11).
- **Internal free falls on every loop of the walk** → a leak: a timer, task, object or buffer made on enter and never
  freed on exit → walk one screen at a time, `heap` after each (RENDER_PERF §3, §11).
- **`Cache disabled but cached memory region accessed`, or an abort in a flash write or a sleep** → a task on a PSRAM
  stack wrote NVS or slept → give it an internal stack, or hand the write to an internal task (APP_ARCHITECTURE §11).
- **The least since boot reads lower than any moment** → it sums each region's own low → `heap mark` for one walk's
  window (APP_ARCHITECTURE §11, Measuring).
- More, by where the symptom shows, in RENDER_PERF §11 and STICKY_EPAPER_WAVEFORMS §6.

## Sources

| Topic | Where |
| --- | --- |
| What keeps a frame cheap; the stress walk's budgets | [RENDER_PERF](references/render_perf.md) |
| Where memory goes — PSRAM, internal, stacks — and what the placement measures | [APP_ARCHITECTURE §11](../../../docs/APP_ARCHITECTURE.md#11-memory-placement) |
| Each refresh, its presets and measured times | [STICKY_EPAPER_WAVEFORMS](../../../docs/STICKY_EPAPER_WAVEFORMS.md) |
| The chip and its memory | [STICKY_HARDWARE_SPECS §2](../../../docs/STICKY_HARDWARE_SPECS.md#2-firmware-facts) |
| What a change costs on the glass; nothing animates | [`motion`](../motion/SKILL.md) |
| The render checks | [`scripts/render_checks.py`](scripts/render_checks.py) |
| The stress walk and the console's `heap`, `heap mark`, `stacks` and `route` | [`tests/bench/stress_walk.py`](../../../tests/bench/stress_walk.py), [`components/bench_console`](../../../components/bench_console/bench_console.cpp), [`components/folloup/folloup.cpp`](../../../components/folloup/folloup.cpp) |
| A screen's lifecycle, claims and LVGL's threading | [`esp-idf-app`](../esp-idf-app/SKILL.md) |
