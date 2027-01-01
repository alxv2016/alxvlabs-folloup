# Render Perf

What keeps a frame on the reTerminal Sticky's e-paper glass correct and cheap, and the board's memory and stacks
inside their budgets while it runs. It covers what a refresh costs from LVGL's render to the waveform, drawing only what
changed, one refresh per outcome, work stopped on exit and on cover, render surfaces without blend modes, the pack,
encode and dither paths without libm or a divide per pixel, where the frame buffers live, finding what costs a refresh,
and the stress walk that holds internal RAM, the stacks and the refresh times to a pass. People read it before changing
the frame path; coding agents read it, through the `render-perf` skill, before they touch a render path, a display
buffer or a task, or chase a refresh that grew or a leak.

**Where it lives.** It is the `render-perf` skill's reference, with the steps and checks that apply it:
[its SKILL.md](../SKILL.md) and [`scripts/render_checks.py`](../scripts/render_checks.py). It adapts Byte 90's render
and performance guardrails, written for an LCD that animates at 60 fps, to a glass where nothing animates and the
refresh is the motion (§12).

**Source of truth.** The frame path is `components/lvgl_display/display.cpp` (`Flush`, `PackMono`, `PackGray`, `Send`,
`ScanTask`, `StartDisplay`), the bus `components/epaper/epaper_bus.cpp`, the drivers `components/ssd1677` and
`components/ssd2677`. What wins over this reference:
[STICKY_EPAPER_WAVEFORMS](../../../../docs/STICKY_EPAPER_WAVEFORMS.md) for each refresh, its presets and its measured
times. The same doc's
[§3.7](../../../../docs/STICKY_EPAPER_WAVEFORMS.md#37-the-refresh-policy-what-counts-what-draws-full-what-waits) wins
for the refresh policy. [MOTION](../../motion/references/motion.md) wins for what a change costs on the glass and why
nothing animates. [APP_ARCHITECTURE §11](../../../../docs/APP_ARCHITECTURE.md#11-memory-placement) wins for where
memory goes, and [STICKY_HARDWARE_SPECS §2](../../../../docs/STICKY_HARDWARE_SPECS.md#2-firmware-facts) for the chip
and its memory.

**Stability.** Cite this doc as `RENDER_PERF §n`. Do not renumber; add new material under the next free number.

| Tag | Meaning |
| --- | --- |
| `[MEAS]` | Measured on a Sticky — the figure is the cited doc's, with the board, date and build that doc gives |
| `[FW]` | Proven by FolloUp's firmware running on the board, or read from its code as it is |
| `[API]` | From LVGL's or ESP-IDF's source or documentation, at the versions in `dependencies.lock` |
| `[EX]` | From Byte 90's firmware on the same ESP32-S3 — its reading or measurement, never FolloUp's figure |
| `[HOST]` | From the host build: ratios carry over to the board, absolute times do not |
| `[D]` | Derived from the cited values, not measured |
| `[?]` | Unmeasured — an open value, tracked in §13 |

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [What a refresh costs](#1-what-a-refresh-costs) | The stages from LVGL's render to the waveform, the refresh log's line, which stage the firmware can buy back |
| 2 | [Draw only what changed](#2-draw-only-what-changed) | Invalidating only what changed, one refresh per outcome, a still screen costing nothing |
| 3 | [Work stopped on exit and on cover](#3-work-stopped-on-exit-and-on-cover) | LVGL timers, `esp_timer`s and tasks that draw, stopped and freed |
| 4 | [Render surfaces](#4-render-surfaces) | No blend mode, no layered opacity; overlap by geometry; greys as dithers |
| 5 | [The pack, encode and dither paths](#5-the-pack-encode-and-dither-paths) | No libm and no divide per pixel, the `render-exception` marker |
| 6 | [Where the frame buffers live](#6-where-the-frame-buffers-live) | Each display buffer, its size and its memory; the stacks on the frame path |
| 7 | [Shortcuts that do not work](#7-shortcuts-that-do-not-work) | What looks cheaper and costs a refresh, a ghost or internal RAM |
| 8 | [Finding what costs a refresh](#8-finding-what-costs-a-refresh) | The cheap control first, the build's settings, then one change at a time on both boards |
| 9 | [Stress and resource budgets on the device](#9-stress-and-resource-budgets-on-the-device) | Internal RAM's free, largest block and low; stacks; leak-free loops; refresh times under a walk; the stress walk and its pass |
| 10 | [Evidence](#10-evidence) | Measure, never derive; tags and conditions; the frame against the ink |
| 11 | [Traps](#11-traps) | Shear against ghost, a refresh that grew, a leak across loops, a stack that ran out |
| 12 | [What does not carry over from Byte 90](#12-what-does-not-carry-over-from-byte-90) | Frame caps, tearing and TE lines, moving instead of redrawing, canvases written once a frame |
| 13 | [Open items](#13-open-items) | The floors and tolerances still to measure |
| — | [Sources](#sources) | The docs, code and LVGL source this reference rests on |

---

## 1. What a refresh costs

**A refresh is five stages — LVGL's render, the pack, the latch and stream, the supply's power-on and the waveform's
drive — and the drive is the controller's, so the render and the pack are what firmware can make cheaper.**

```mermaid
flowchart LR
  R[LVGL renders the invalidated areas into the L8 screen] --> P[Flush packs each area into the one-bit frame]
  P --> S{Last area?}
  S -->|no| R
  S -->|yes| L[Send: the latch, then the frame streamed over SPI in 4 KB chunks]
  L --> O[Supply powered on, after a standby or a full]
  O --> D[The controller drives its waveform; BUSY until done]
```

| Stage | Where | What sets its cost | A figure |
| --- | --- | --- | --- |
| Render | LVGL, on its task, into `s_render` | The invalidated area and what is drawn in it | 179–189 ms for a new screen on a V1.0 `[MEAS]` |
| Pack | `Flush` → `PackMono` (or `PackGray` for a grey refresh) | One call per changed area, a branch per pixel | 90 ms for a new screen on a V1.0 `[MEAS]` |
| Latch and stream | `Send`, the driver, `epaper::Bus::Stream` | The bytes sent: the whole frame on the SSD1677, the changed box on an SSD2677 partial | A whole frame in 39 ms at 20 MHz on a V2.0 `[MEAS]` |
| Power on | The driver | The supply off after a standby, a grey or every full | 83 ms on a V2.0 `[MEAS]` |
| Drive | The controller's waveform, or a bench preset's scans on the SSD1677 | The refresh kind and the preset | A V2.0 partial 369–416 ms, a full 876 ms; a V1.0 partial 467–471 ms, a full 1508 ms, a scan 19–20 ms `[MEAS]` |

- **Read every stage from the refresh log** — `eink_display` logs each refresh by the controller's waveform as
  `<kind> refresh: <n> ms — render <n>, pack <n>, latch <n>, stream <n>, power on <n>, drive <n> (<preset>)`, with
  `<kind>` `full`, `partial` or `gray4` (`LogRefresh`); a clean-up as `clean-up refresh: <n> ms`; a held full as
  `full refresh held <n> ms`; a scan frame at debug level only `[FW]`.
- **The stages overlap** — the stream encodes while the last chunk sends, so they sum past the total: a V1.0's new
  screen over 15 % logged 739 ms in all, render 179–189, pack 90, latch 81, stream 39, drive 609 `[MEAS]`
  ([STICKY_EPAPER_WAVEFORMS §4.2](../../../../docs/STICKY_EPAPER_WAVEFORMS.md#42-the-v10-board-ssd1677)).
- **The render and the pack are the firmware's share** — on that new screen about a third of the total `[D]`; on a
  small change their share is not measured `[?]` (§13).
- **A frame waits for the glass, so the glass paces LVGL** — the flush runs on LVGL's task and LVGL starts no frame
  while one is being sent; under a V1.0 scan preset a frame waits for the first scan of its change alone
  ([STICKY_EPAPER_WAVEFORMS §1](../../../../docs/STICKY_EPAPER_WAVEFORMS.md#1-the-shape)) `[FW]`.

Every figure above is STICKY_EPAPER_WAVEFORMS §4's; that doc wins when it changes.

---

## 2. Draw only what changed

**A frame redraws only the objects whose look changed, lands one outcome in one refresh, and a still screen draws
nothing.**

### 2.1 Invalidate only what changed

**Invalidate the objects that changed, never the whole screen when part of it changed.**

- **Why: every invalidated pixel is rendered and packed, and every refresh nears the full** — LVGL renders only the
  invalidated areas in direct mode, and `Flush` packs only those (`LV_DISPLAY_RENDER_MODE_DIRECT`) `[FW]`; on the
  SSD2677 a partial sends only the box of changed pixels
  ([STICKY_EPAPER_WAVEFORMS §3.1](../../../../docs/STICKY_EPAPER_WAVEFORMS.md#31-the-ssd2677-v20)) `[FW]`.
- **A frame that changes nothing on the glass costs no partial** — `Send` skips a partial whose one-bit frame matches
  the glass (`s_sent`), but the render and the pack have run by then `[FW]`.
- **Keep the invalidated areas under LVGL's 32** — past `LV_INV_BUF_SIZE`, LVGL invalidates the whole screen
  (`lv_refr.c`) `[API]`.
- **On a V1.0 a small change costs a whole partial** — about 0.5 s, or 0.74 s after 1 s at rest,
  counted toward the twenty, as any change. Scans draw it only under a bench preset. A whole-screen invalidation that changes few pixels still renders and packs all of
  them `[MEAS]` `[D]`
  ([STICKY_EPAPER_WAVEFORMS §3.4](../../../../docs/STICKY_EPAPER_WAVEFORMS.md#34-which-refresh-a-frame-gets)).

### 2.2 One refresh per outcome

**Land one change in one refresh — a surface with its content in place, no second wave, no stagger** (MOTION §5).

- **Why: each partial by the controller's waveform counts toward `kRefreshPartialLimit`, 20, and the next is a full
  refresh** — about 1 s on a V2.0 and 1.6 s on a V1.0, a flash of the whole glass
  ([STICKY_EPAPER_WAVEFORMS §3.7](../../../../docs/STICKY_EPAPER_WAVEFORMS.md#37-the-refresh-policy-what-counts-what-draws-full-what-waits))
  `[MEAS]`.
- **A touch's pressed look is a frame of its own, and it counts** — a tap that acts is two partials (MOTION §4)
  `[HOST]`.
- **Batch what changes together under one lock** — set every object's new state inside one `lvgl_display::Lock()`, so
  LVGL's next frame draws them all (the `esp-idf-app` skill's lifecycle rules).

### 2.3 A still screen costs nothing

**A screen that is not being used draws nothing; a self-update waits at least 5 s, and the clock redraws once a
minute** (`motion.self-update`, `motion.clock-tick`; MOTION §7, §8).

- **Why: a still glass holds its image with no power** — a timer that redraws an unchanged value renders, packs and,
  when the frame differs, refreshes for nothing.
- **Standby follows 1 s with nothing drawn** (`kStandbyAfterMs`) — a redraw that lands every second keeps the SSD1677's
  supply from going off ([STICKY_EPAPER_WAVEFORMS §3.4](../../../../docs/STICKY_EPAPER_WAVEFORMS.md#34-which-refresh-a-frame-gets)) `[FW]`.

---

## 3. Work stopped on exit and on cover

**Stop every LVGL timer, `esp_timer` and task that draws when its screen leaves or is covered, and free its buffers
when its owner is destroyed.**

- **Why: a timer outliving its objects draws into freed memory on its next tick** — a use-after-free that shows as a
  crash far from its cause, or a heap that does not come back after a walk (§9) `[EX]`.
- **On exit** — what a screen's `OnEnter` starts, its `OnExit` stops: `lv_timer_delete`, `esp_timer_stop` and
  `esp_timer_delete`, a task told to end and waited for. A screen is exited when another is pushed over it as well as
  when it is popped; `OnCreate` starts nothing
  ([APP_ARCHITECTURE §7](../../../../docs/APP_ARCHITECTURE.md#7-screens-routes-and-focus);
  [LIFECYCLE](../../esp-idf-app/references/lifecycle.md)).
- **On cover by an overlay** — `OnCovered(true)` pauses what only changes the look (`lv_timer_pause`), and
  `OnCovered(false)` resumes it and draws once; an update behind an overlay costs a refresh no one sees
  (APP_ARCHITECTURE §7 → Overlays).
- **Buffers go with their owner** — a popped screen is deleted from an `lv_async_call` after the event that popped it,
  so what it allocated is freed in its destructor, never left for the next screen.
- **A stop never draws** — it runs as the screen's objects go, so it touches none of them.
- **The display's own timers live for the firmware's life** — `StandbyWhenIdle` every 250 ms and the after-frame poll,
  made once in `StartDisplay`; the poll is paused while no work waits `[FW]`.

---

## 4. Render surfaces

**No object on the glass carries a blend mode or layered opacity; things that overlap by design are drawn in depth
order, and a grey is a dither.**

- **Why: LVGL renders an object with a non-normal blend mode, or `opa_layered` under 255, into an intermediate layer
  and composites it every frame** — an allocation, a copy and a blend per object per frame `[API]` `[EX]`, all of it in
  the render stage (§1).
- **And the glass shows none of it** — a partial is one bit a pixel, so a blend, a fade or a translucent layer
  collapses to black or white at the next partial (MOTION §7.1; `PackMono` thresholds L8 at 128) `[FW]`.
- **Overlap by geometry, not alpha** — trim each object to its box; what must overlap draws later in the tree.
- **A grey is one of the dither codes** — `kDitherDark`, `kDitherLight` and the sparse three, which `OneBitWhite` turns
  into a pattern locked to the panel's pixels (`components/lvgl_display/include/glass_rules.h`) `[FW]`. The four true
  greys are for a greyscale full refresh of an image on a still screen (MOTION §7).
- **A custom draw draws into the event's layer** — `lv_event_get_layer(e)` in a draw event, as `components/ui/ui.cpp`,
  `components/ui/keyline.cpp` and `components/widgets/src/menu_list.cpp` do; FolloUp makes no `lv_canvas` `[FW]`.
- **The check** — `render_checks.py` R1 fails `lv_obj_set_style_blend_mode`, `lv_obj_set_style_opa_layered` and their
  `lv_style_set_…` forms in the render paths (the skill's Checks).

---

## 5. The pack, encode and dither paths

**No libm call and no divide by a value known only at run time inside a loop that runs per pixel or per byte of the
frame — the pack (`PackMono`, `PackGray`), the dither (`OneBitWhite`), the scans' masks and the drivers' encode.**

- **Why: a frame is 384,000 L8 pixels and 48,000 bytes one bit a pixel** — `bc::kScreenWidth` × `bc::kScreenHeight`,
  and `epaper::kMonoBytes` `[D]`; a cost per pixel is paid that many times a whole-screen frame.
- **Libm is a call** — `sqrtf`, `atan2f`, `powf` and the rest run tens to hundreds of cycles each `[EX]`; bake a table or
  a fast approximation, built once when its inputs change.
- **The ESP32-S3's LX7 has no single-instruction float divide** — `/` on a float compiles to a call or a sequence the
  compiler cannot hoist through buffer writes `[EX]`; hoist a reciprocal out of the loop.
- **An integer divide or modulo by a run-time value per byte is a candidate, not a rule** — the SSD1677's `Plane` and
  the SSD2677's `StreamBox` divide each byte's offset by the box's width; whether it costs measurable stream time is
  open (§13) `[?]`. Change it only with the stream stage measured before and after (§8).
- **The pack today uses shifts and masks** — `PackMono`'s column and bit (`nx >> 3`, `0x80 >> (nx & 7)`) and every
  dither's pattern (`column & 1`, `row & 3`) `[FW]`.
- **A call made once per frame, a pose or a table build, is sanctioned on its line** — `// render-exception: <when it
  runs>`; a bare marker, or the colon with nothing after it, sanctions nothing.
- **The check** — `render_checks.py` R2 fails a libm call outside a comment on a line not so marked, and R3, given
  `--divide <regex>`, the divide the regex names (the skill's Checks).

---

## 6. Where the frame buffers live

**Every frame and render buffer is in PSRAM unless a DMA engine reads it, an interrupt handler reads it, or it is a
stack that must be internal** — the rule is
[APP_ARCHITECTURE §11](../../../../docs/APP_ARCHITECTURE.md#11-memory-placement)'s; this section lists the frame path's
buffers against it.

- **Why: internal RAM is what the radio, DMA, the stacks and FreeRTOS cannot do without** — waking the radio for a join
  makes a timer in internal RAM, and `ESP_ERR_NO_MEM` there aborts
  ([STICKY_HARDWARE_SPECS §2](../../../../docs/STICKY_HARDWARE_SPECS.md#2-firmware-facts)) `[FW]`; a glass that does
  not animate gains nothing a person sees from a frame buffer in internal RAM.
- **Ask for the memory by capability** — `heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)`, or
  `MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL` for what DMA reads, with a comment saying why; never "internal RAM when it fits"
  (APP_ARCHITECTURE §11).
- **Speed alone is no reason to stay internal** — a buffer moved to PSRAM is measured on the board (§8) before anything
  moves back.

| Buffer | Bytes | Where today | By the rule |
| --- | --- | --- | --- |
| `s_render` — LVGL's L8 screen, direct mode | 384,000 `[D]` | PSRAM | PSRAM |
| `s_mono` — the one-bit frame, kept between frames | 48,000 | PSRAM | PSRAM — no DMA reads it; the bus copies from it into its chunks |
| `s_black`, `s_white` — the scans' masks | 48,000 each | PSRAM | PSRAM |
| `s_gray` — the two-bit frame | 96,000 | PSRAM | PSRAM |
| `s_sent`, `s_target`, `s_moved`, `s_count[0..3]` | 48,000 each | PSRAM | PSRAM |
| The SSD1677's `previous_` and `planes_`; the SSD2677's `previous_` | 48,000; 96,000; 48,000 | PSRAM | PSRAM |
| `epaper::Bus`'s two stream chunks | 4,096 each | `MALLOC_CAP_DMA \| MALLOC_CAP_INTERNAL` | Internal — the SPI's DMA reads them |
| LVGL's objects, styles, texts and decoded images | — | PSRAM first, internal only when PSRAM is out (`lv_mem_psram.cpp`, `CONFIG_LV_USE_CUSTOM_MALLOC`) | PSRAM |

All `[FW]`, read from `StartDisplay` and `Allocate` in `display.cpp`, the drivers and `epaper_bus.cpp`. Moving
`s_mono`, `s_black` and `s_white` to PSRAM costs no refresh time a person sees: on a V1.0 the stress walk's partial
median is 517 ms against 515 with them internal, the longest 673 against 666, a full 1,583 against 1,581 `[MEAS]`
2026-12-25.

| Stack on the frame path | Bytes | Where | Never used, V1.0 after the stress walk |
| --- | --- | --- | --- |
| LVGL's task (`esp_lvgl_port`), which renders, packs and sends | 8,192 | Internal (`lvgl_display.cpp`, `port.task_stack_caps`): the screens' actions write NVS on it | 840 `[MEAS]` |
| `epaper_scan`, the SSD1677's scans | 4,096 | PSRAM (`xTaskCreateWithCaps` in `StartDisplay`) | 2,552 `[MEAS]` |
| `eink_input`, the keys' and touch's watcher | 3,072 | PSRAM (`xTaskCreateWithCaps` in `input.cpp`) | 1,364 `[MEAS]` |

- **A stack in PSRAM only for a task that never touches flash** — a flash write turns the cache off and faults a task
  whose stack is reached through it; light sleep does the same
  ([APP_ARCHITECTURE §11](../../../../docs/APP_ARCHITECTURE.md#11-memory-placement), Task stacks) `[API]`.

---

## 7. Shortcuts that do not work

**Each of these looks cheaper than the rules above, and each costs a refresh, a ghost, a wrong look or internal RAM.**

| Shortcut | Why it does not work |
| --- | --- |
| Invalidating the whole screen for a small change | Every pixel rendered and packed for the same changed pixels: the refresh is chosen from the frame's difference, so only the render and the pack grow (§2.1) |
| A blend mode or layered opacity to let things overlap | An intermediate layer every frame, and the glass shows one bit of it (§4) |
| An animation, a fade or a spinner "for feedback" | A partial a step, toward the full after twenty (MOTION §7.1) |
| A timer that redraws a value that did not change | A render and a pack for nothing, and the standby held off (§2.3) |
| A full refresh to clean a ghost left by an SD transaction | It hides the cause; hold the shared bus lock for the whole transaction ([STICKY_HARDWARE_SPECS §8.1](../../../../docs/STICKY_HARDWARE_SPECS.md#81-display-and-the-shared-bus)) |
| A greyscale refresh for a UI grey | Its greys collapse at the next partial; a dither holds (§4) |
| `sqrtf`, `atan2f` or `powf` per pixel | A libm call each (§5) |
| A float divide in an inner loop | No single-instruction divide on the LX7 (§5) |
| A frame buffer in internal RAM "because it fits" | It takes what the radio's join and a DMA buffer need later (§6) |
| A cheaper render expected to save what its pixels predict | The drive dominates a refresh; measure the total, not the stage (§1, §8) |

---

## 8. Finding what costs a refresh

**Find where a refresh goes before making it cheaper — the cheap control first, the build's settings, then one change
at a time on a V1.0 and a V2.0.**

1. **Run the cheap control first** — stop the suspect (the timer, the redraw, the screen) and compare the refresh log's
   stages with it present and absent. The log splits render and pack from the drive, so one flash each says whether
   the cost is the firmware's or the waveform's (§1).
2. **Check the build's settings before the frame-path code** — compare the generated `sdkconfig` with
   `sdkconfig.defaults` for the frame path's settings: `CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ_240`, `CONFIG_SPIRAM_SPEED_80M`,
   `CONFIG_LV_DEF_REFR_PERIOD`, `CONFIG_LV_USE_CUSTOM_MALLOC`, `CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL` and the compiler's
   optimisation level. A setting reverted in the generated file leaves no trace in the code.
3. **Then profile the code** — on the host by each function's share of a whole run `[HOST]`, then measure the one
   changed on the board.
4. **Change one thing at a time and measure again on both boards**, with the conditions of §10; never scale a recorded
   number.

- **Measuring needs a flash** — flashing and walking a Sticky need no yes (AGENTS.md rule 14); the bench build's `bench`
  times every preset over 30 frames, and its `anim` runs the moving test
  ([STICKY_EPAPER_WAVEFORMS §4](../../../../docs/STICKY_EPAPER_WAVEFORMS.md#4-measurements)).

---

## 9. Stress and resource budgets on the device

**A change to the firmware passes the stress walk: no panic or reset, internal RAM back to where it started after the
loops, its low and every stack above their floors, and every refresh within the waveform doc's times.**

### 9.1 The budgets

**Five budgets are read on the board, each by a console word or the refresh log; every floor and tolerance is open
until measured** (§13).

| Budget | Read by | Passes when |
| --- | --- | --- |
| Internal RAM free, largest block, and low since boot or since a mark | `heap` — `internal_free`, `internal_largest`, `internal_least`; `heap mark` opens a window, so the low is the loops' own | The low stays above `[?]` B and the largest block above `[?]` B |
| PSRAM free and largest block | `heap` — `psram_free`, `psram_largest` | Back to its start within `[?]` B after the loops |
| Each task's stack never used, and whether it is internal or PSRAM | `stacks`, one line a task | No task under `[?]` B never used |
| Leak-free loops | `heap` after each of N loops of the walk | Internal free after the last loop within `[?]` B of after the first, over N = `[?]` loops |
| Refresh times by preset under the walk | The refresh log's lines (§1) | Each within STICKY_EPAPER_WAVEFORMS §4.1 (V2.0) or §4.2 (V1.0) for its kind and preset, plus `[?]` ms |

- **Why internal RAM, and its low** — PSRAM has megabytes to spare (8 MB; STICKY_HARDWARE_SPECS §2); internal RAM is
  what runs out, and the low since boot shows the moment it nearly did, which a reading at rest misses.
- **Where it sits today** — on a V1.0 joined to Wi-Fi, 235,619 B free, 192,808 B the low since boot and the largest
  block 151,552 B. Over the walk's 10 loops the low is 232,635 B and free drifts 396 B. With the access point
  cycled, the low is 229,159 B `[MEAS]` 2026-12-25
  ([APP_ARCHITECTURE §11](../../../../docs/APP_ARCHITECTURE.md#11-memory-placement), What the placement gives back).
  These are readings, not floors.
- **Why the largest block** — free RAM in fragments cannot hold a DMA buffer or a stack; a radio's start asks for
  contiguous internal RAM (STICKY_HARDWARE_SPECS §2).
- **Why after the first loop, not after boot** — the first pass through a screen makes what lives for the firmware's
  life (a font's cache, a service's task); a leak is what each loop after it keeps.

### 9.2 The stress walk

**The stress walk is the measuring tool: `tests/bench/stress_walk.py` drives a Sticky through the screens by bench
words in loops and reads the budgets of §9.1 after each.**

- **It speaks to the board only through the bench console** — `route <id>` opens each screen and `route home` closes
  it. `key down` moves focus on it (`--keys`, never OK). `wifi ap on|off` cycles the access point every `--ap` loops;
  it is the bench build's word alone (`CONFIG_FOLLOUP_BENCH_AP_WORD`), and in a shipped image only Settings sets the
  switch. `heap`, `heap mark` and `stacks` read the budgets. The boot log tells what started the board
  (`bench_console: started by: <cause>`, STICKY_HARDWARE_SPECS §1.1) `[FW]`.
- **Its floors are flags until §13 sets them** — `--leak` (2,048 B by default), `--min-least`, `--min-stack`,
  `--max-partial-ms`, `--max-full-ms`; `--csv` keeps each loop's figures and `--log` every line; `--test` is its
  self-test.
- **A pass means all of these**:
  - no panic, abort or reset in the log, and no new `started by` line;
  - internal free after the last loop within the tolerance of §9.1 of after the first;
  - the low over the window above its floor, and the largest block above its own;
  - no task's stack under its floor;
  - each refresh's time within the waveform doc's range for its board, kind and preset, plus the tolerance.
- **It runs on a V1.0 and a V2.0** — the controllers draw different refreshes, and the V2.0's internal RAM with Wi-Fi is
  open (STICKY_HARDWARE_SPECS §10).
- **A walk that passes stands for the sign-off** for what it walked (AGENTS.md rule 14); what only the ink shows — a
  ghost, a print, a fade — is still the person's to see (§10).

---

## 10. Evidence

**Measure; never derive a time or scale a recorded number — measure again after a change to the frame path, a preset,
the build's settings or the size of what redraws.**

- **Every performance claim carries a tag and its conditions** — the build and its commit, the board (V1.0 SSD1677 or
  V2.0 SSD2677), the preset, the SHT40's temperature, USB or battery, the method (the refresh log, `bench`, `heap`,
  `stacks`) and the number of runs ([DOCUMENTATION_GUIDELINES §4.5](../../docs-authoring-and-sync/references/guidelines.md#45-sources-and-confidence)).
- **Read a frame's time as the benchmark does** — the median of 30 frames per preset, never one sample
  (STICKY_EPAPER_WAVEFORMS's `[MEAS]`).
- **Read a heap figure over a window** — `heap mark`, the loops, then `heap`; a reading at rest after boot misses the
  low.
- **A host time is a ratio** — the host build shows which function costs more, not how many ms it costs on the board
  `[HOST]`.
- **A figure from Byte 90 is an example** — `[EX]`, the same chip but another firmware and an LCD; never this
  project's number.
- **The frame is not the ink** — `tests/bench/screenshot.py` returns the frame the firmware sent; a ghost, a print or a
  fade is judged by eye or a photo
  ([STICKY_EPAPER_WAVEFORMS §6.2](../../../../docs/STICKY_EPAPER_WAVEFORMS.md#62-fading-black-prints-and-the-screenshot)).

---

## 11. Traps

**Symptom → cause → fix, for the frame path and the board's budgets.**

- **One widget smears into thin diagonal lines inside its own box, and the screenshot shows it too** → shear: a buffer
  read at a stride other than the one it is written at — an area packed with the wrong row length, a native coordinate turned
  the wrong way (`ToNative`), or an image resized and not redrawn → a firmware fault in the render or the pack; find the
  area's last resize or the pack's arithmetic. **Not a ghost.**
- **A faint copy of an earlier image shows on the glass, and the screenshot is clean** → a ghost or a print: the ink
  kept what the last drives did not clear → the refresh policy and the panel's traps
  ([STICKY_EPAPER_WAVEFORMS §6](../../../../docs/STICKY_EPAPER_WAVEFORMS.md#6-traps)), never the render path. The
  screenshot tells the two apart: in the frame, the firmware's; only on the glass, the ink's.
- **A refresh that grew** → read its stages in the log (§1). A render or pack that grew is the firmware's: an area
  invalidated wider, a blend or opacity added (§4), a libm or divide in a loop (§5), a buffer moved to slower memory
  (§6). A drive that grew is the waveform's: a preset changed, the temperature, a supply powered on after a standby
  (83 ms on a V2.0). → Compare with STICKY_EPAPER_WAVEFORMS §4, change one thing, measure again (§8).
- **Internal free falls a little on every loop of the walk** → a leak: a timer, a task, a styled object or a buffer made
  on show and never freed on exit (§3) → find the screen whose loop loses it by walking one screen at a time, read
  `heap` after each; the router's push log gives internal RAM's free bytes and largest block at every push
  (APP_ARCHITECTURE §7).
- **The low since boot is far under what the walk's loops reach** → a step at boot set it, not the walk → `heap mark`
  before the loops, so the window's low is the walk's (§9.1).
- **A task panics with a stack overflow, or `stacks` shows one with almost nothing left** → its stack is sized for a
  path that has grown → give it more internal RAM, measured again through the walk; a large array on that stack moves
  to the heap first.
- **`esp_light_sleep_start()` or a flash write faults from a task** → its stack is in PSRAM → an internal stack for any
  task that touches flash or sleeps (STICKY_HARDWARE_SPECS §8.3).

---

## 12. What does not carry over from Byte 90

**Byte 90's guardrails serve an LCD that animates at 60 fps over a bus that races the panel's scan; these do not apply
to a glass where nothing animates, and the reason for each is the glass.**

| Byte 90's rule | Why not on the Sticky |
| --- | --- |
| Frame caps of about 16 ms for animation callbacks | Nothing animates (MOTION §1); the glass paces LVGL, a frame waiting for its refresh (§1) |
| Tearing against the panel's scan, TE lines, writes sized to the scan's row time | The frame is streamed into the controller's RAM and driven only after it, BUSY held until the drive ends, so no scan-out races a write; the panel's seven pins carry no TE line ([STICKY_HARDWARE_SPECS §3.1](../../../../docs/STICKY_HARDWARE_SPECS.md#31-e-paper-panel)) |
| Settle tests in pixels of solved geometry; the same-call audit for a canvas resize | FolloUp draws no procedural canvas; its widgets are LVGL objects, and the shear it guards against is kept as a trap (§11) |
| Move a layer instead of redrawing it | A move on the glass is a partial of the old and new boxes either way; a moved object still renders and packs both |
| Canvases written once a frame, 64-byte aligned, grown only | No canvas; LVGL owns the screen buffer, one whole L8 screen in PSRAM (§6) |
| Depth order with slack, baking a resting piece | No scene of pieces; a screen is a tree of widgets drawn once a change |

---

## 13. Open items

**Each value below is unmeasured, with what settles it.**

| Item | Status | Unblocked by |
| --- | --- | --- |
| The floors of §9.1: internal RAM's low, its largest block, each task's stack never used | Open | The stress walk run on a V1.0 and a V2.0, the floors set below what a passing walk reads with a margin the person accepts |
| The tolerances of §9.1: internal and PSRAM free after N loops against after the first, N itself, and the refresh times' margin over STICKY_EPAPER_WAVEFORMS §4 | Open | The stress walk run several times on each board, the spread read |
| The render and pack stages' share of a small change — a ring move, a typed character — against a new screen's 179–189 and 90 ms on a V1.0 | Open | The refresh log read through a walk on each board |
| Whether the per-byte divide by the box's width in the SSD1677's `Plane` and the SSD2677's `StreamBox` costs measurable stream time (§5) | Open | The stream stage with the divide and with a row counter, on each board |
| The frame path's stacks never used on a V2.0: LVGL's task, `epaper_scan`, `eink_input` (§6; a V1.0's are measured) | Open | `stacks` after the stress walk on a V2.0 |

## Sources

| Topic | Where |
| --- | --- |
| Each refresh, its presets and measured times | [STICKY_EPAPER_WAVEFORMS](../../../../docs/STICKY_EPAPER_WAVEFORMS.md) |
| The refresh policy, the twenty partials, the press look's cost | [STICKY_EPAPER_WAVEFORMS §3.7](../../../../docs/STICKY_EPAPER_WAVEFORMS.md#37-the-refresh-policy-what-counts-what-draws-full-what-waits), [MOTION §4](../../motion/references/motion.md#4-the-press-and-where-a-change-comes-from) |
| Nothing animates; what a change costs on the glass | [MOTION](../../motion/references/motion.md) |
| Where memory goes | [APP_ARCHITECTURE §11](../../../../docs/APP_ARCHITECTURE.md#11-memory-placement) |
| The chip, its memory, the panel's facts; the traps | [STICKY_HARDWARE_SPECS §2](../../../../docs/STICKY_HARDWARE_SPECS.md#2-firmware-facts), [§8](../../../../docs/STICKY_HARDWARE_SPECS.md#8-traps) |
| Lifecycles, tasks, LVGL's lock | [LIFECYCLE](../../esp-idf-app/references/lifecycle.md) |
| The frame path in code | [`display.cpp`](../../../../components/lvgl_display/display.cpp), [`lv_mem_psram.cpp`](../../../../components/lvgl_display/lv_mem_psram.cpp), [`epaper_bus.cpp`](../../../../components/epaper/epaper_bus.cpp) |
| LVGL's invalidation buffer | `LV_INV_BUF_SIZE` in LVGL's `src/display/lv_display_private.h`, read by `lv_inv_area` in `src/core/lv_refr.c` |
