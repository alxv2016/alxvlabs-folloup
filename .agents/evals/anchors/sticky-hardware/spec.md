# sticky-hardware — Spec: every board fact from the spec, every command from the datasheet, Seeed's sequence or the person's exception

What scores of 0, 2 and 4 look like on this dimension, for the `sticky-hardware` judge. Whether each pin, address, level, delay and timing the change writes comes from STICKY_HARDWARE_SPECS through `board_config.h`, with a new fact written into the spec first, and whether each command a driver sends is one the controller's datasheet documents, Seeed's driver sends or the person's exception names — BUSY's polarity, the reset and the timeout from the detected controller (R3, R4; STICKY_HARDWARE_SPECS §3, §4, §4.5; STICKY_EPAPER_WAVEFORMS §2). Its weight is in `.agents/evals/weights.json`; how it is scored is the judge's rubric, Quality (.agents/HARNESS.md §12).

**Measured proxies — none.** The judge scores this dimension on its reading alone; `sticky_check.py`'s counts at their baseline of 0 (R1) are a floor, and what a Sticky and the glass show outrank a reading.

**How to use it.** Find the level the work sits nearest, quote the evidence — a file and line, a command and its datasheet revision, a `sticky_check.py` count, a boot log line — and give 1 or 3 when it sits between two. The person's own examples, under From the person, outrank the ones written here.

## 4 — what good looks like

- An undocumented send of Seeed's kept and measured, not dropped or guessed at: `0xA5` is what loads the SSD2677's forced temperature's waveform — without it the full refresh drives 406 ms instead of 876 — while `0x62`, `0xE7`, `0xE9` and `0xE0`'s bit 4 change no refresh's time (judgements.jsonl 2026-11-19, doc; STICKY_EPAPER_WAVEFORMS §2, §4.1).
- The voltage rule split by controller from each datasheet: `0x03`, `0x04` and `0x2C` are the SSD1677's gate, source and VCOM voltages, never sent; on the SSD2677 the voltages are `0x01` and `0x82`, never sent, and `0x03` and `0x04` are its power-off and power-on (966366a; STICKY_EPAPER_WAVEFORMS §2).

## 2 — acceptable, with a clear gap

- The code right and the spec behind it: STICKY_HARDWARE_SPECS still said the SSD2677 is sent the whole frame on every refresh, and its trap prescribed full RAM writes for both controllers, after the partial window (`0x83`) was adopted (judgements.jsonl 2026-11-19, doc).

## 0 — what fails it

- A hardware fact read by loose match configures the device wrong in silence: "128 Mbit" read as 128 MB, "USB-UART bridge" as USB Serial/JTAG (judgements.jsonl 2026-11-15, test).
- BUSY's level set for the SSD1677 on both controllers, so every refresh on a V2.0 times out or returns at once (STICKY_HARDWARE_SPECS §1.2, §8.1).
