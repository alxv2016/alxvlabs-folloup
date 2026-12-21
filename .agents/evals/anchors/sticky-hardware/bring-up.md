# sticky-hardware — Bring-up: order, the shared bus, the latch, sleep and wake, and every failure path answered

What scores of 0, 2 and 4 look like on this dimension, for the `sticky-hardware` judge. Whether the board comes up in the spec's order with the latch first, `SPI2_HOST` is set up once with its shared lock held for a whole transaction and the card before the panel, the PCF8563 is cleared before the latch is let go, sleep holds what it must, and each failure — a device absent, a read that fails, a bus or a BUSY wait that hangs — is answered without a spin, a stall of LVGL's task, a retry in a loop or a write reported as landed (R5, R6; STICKY_HARDWARE_SPECS §1, §5.2, §5.3, §6, §7, §8; STICKY_EPAPER_WAVEFORMS §6). Its weight is in `.agents/evals/weights.json`; how it is scored is the judge's rubric, Quality (.agents/HARNESS.md §12).

**Measured proxies — none.** The judge scores this dimension on its reading alone; `sticky_check.py`'s counts at their baseline of 0 (R1) are a floor, and what a Sticky and the glass show outrank a reading.

**How to use it.** Find the level the work sits nearest, quote the evidence — a file and line, a command and its datasheet revision, a `sticky_check.py` count, a boot log line — and give 1 or 3 when it sits between two. The person's own examples, under From the person, outrank the ones written here.

## 4 — what good looks like

- A leave sequence that clears what the next step does not arm: `ClearRtcWake` stops the PCF8563's timer and alarm and clears their flags before every release and at every start, a power-off on battery whose rail does not fall falls back to deep sleep with the RTC cleared, and the person saw power-off, the RTC power-on and deep sleep with the panel unpowered work on a V2.0 on battery (2b1a32b).
- A V1.0 standby that drives nothing when the supply is already off, and a failed standby not retried: the next refresh resets the controller and is drawn full (STICKY_EPAPER_WAVEFORMS §6.1).

## 2 — acceptable, with a clear gap

- The power-off fallback to deep sleep left the RTC countdown running and the glass promising a self power-on, and every power-down step's result was dropped (judgements.jsonl 2026-11-20, rubric).
- The back-to-back wait set from a failed refresh too, so a retry after a busy timeout would wait the timeout again on LVGL's task (judgements.jsonl 2026-11-20, none).

## 0 — what fails it

- The V1.0 froze 8 s at a time on a page: after a `0xFF` partial turned the clock off, the idle standby drove `0x03` and BUSY never fell, and the failed standby was retried every 8 s on LVGL's task (judgements.jsonl 2026-11-19, rubric).
- `epaper`'s `Bus::Stream` set queued after a failed `spi_device_queue_trans`, so the last wait blocked forever with the shared bus and the engine held (judgements.jsonl 2026-11-19, none).
