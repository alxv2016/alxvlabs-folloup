# app-reviewer — Threading: ISRs, callbacks and workers defer; shared state has one owner

What scores of 0, 2 and 4 look like on this dimension, for the `app-reviewer` judge. Which task touches what: an ISR leaves its result for a task, a handler stays short, state shared between tasks — the display engine, a callback pointer — is atomic or under one lock, `lv_*` and every router call run on LVGL's task or between `lvgl_display::Lock()` and `Unlock()`, nothing blocks LVGL's task on the glass, and a large static stands in PSRAM, never read from an interrupt (R9, R10; APP_ARCHITECTURE §7; STICKY_HARDWARE_SPECS §2; LIFECYCLE §3). Its weight is in `.agents/evals/weights.json`; how it is scored is the judge's rubric, Quality (.agents/HARNESS.md §12).

**Measured proxies — none.** The judge scores this dimension on its reading alone; `esp_idf.py check` (E1–E5) and `sticky_check.py` are a floor its R13 reads, not a score.

**How to use it.** Find the level the work sits nearest, quote the evidence — a file and line, a boot log line, a measured value — and give 1 or 3 when it sits between two. The person's own examples, under From the person, outrank the ones written here.

## 4 — what good looks like

- Every take of the display engine outside the scan task goes through `TakeEngine`, a count, so two waiters cannot clear each other's `s_frame_waiting` and a taker never stalls through the scan's budget (judgements.jsonl 2026-12-13, rubric; STICKY_EPAPER_WAVEFORMS §6.1).
- The mocked model's working decks stand in PSRAM by `EXT_RAM_BSS_ATTR`, so internal RAM is 144 bytes under the base (2e6800d; APP_ARCHITECTURE §7 → The lifecycle).

## 2 — acceptable, with a clear gap

- Deferred right, with one shared value left plain: the tick callback read by the input task as a plain pointer the app task writes — made atomic, its header saying it runs on the input task (judgements.jsonl 2026-11-20, none).
- One lock rule kept everywhere but a new path: the glass lab's map read and switch-off took the engine without counting as waiting, the trap the temperature read had hit; and the lab's statics grew internal RAM by 1,124 B against the 1 KiB cap (scores.jsonl 2026-12-13, code-reviewer; judgements.jsonl 2026-12-13, rubric).
- The console's screenshot `printf`ing line after line until the task watchdog fired on a starved idle task — fixed by a `vTaskDelay(1)` a line (judgements.jsonl 2026-11-19, none).

## 0 — what fails it

- The V1.0 frozen 8 s at a time, touch and buttons dead: a standby driven with the clock already off held BUSY to its timeout, and the failed standby was retried every 8 s on LVGL's task (judgements.jsonl 2026-11-19, rubric; STICKY_EPAPER_WAVEFORMS §6.1).
- A bench word's handler calling `router::PushRoute` from the console task with no `lvgl_display::Lock()`, beside LVGL's own task redrawing the screen (APP_ARCHITECTURE §7 → Who calls it; written — no case yet).
