# sticky-hardware — Evidence: every figure tagged by how it is known, no tag stretched

What scores of 0, 2 and 4 look like on this dimension, for the `sticky-hardware` judge. Whether each figure the change writes carries the tag of how it is known — `[SCH]`, `[DOC]`, `[SRC]`, `[TEAM]`, `[DS]`, `[FW]`, `[MEAS]`, `[SEEN]`, `[D]`, `[?]`, and the waveform doc's `[INK]` and `[OSS]` — with its date, build and board where the tag asks, and whether any tag claims more than was seen: a frame from `screenshot.py` is not the ink, a boot that ran is not the glass seen, one board is not both (R7; the tag legends of STICKY_HARDWARE_SPECS and STICKY_EPAPER_WAVEFORMS; STICKY_EPAPER_WAVEFORMS §6.2). Its weight is in `.agents/evals/weights.json`; how it is scored is the judge's rubric, Quality (.agents/HARNESS.md §12).

**Measured proxies — none.** The judge scores this dimension on its reading alone; `sticky_check.py`'s counts at their baseline of 0 (R1) are a floor, and what a Sticky and the glass show outrank a reading.

**How to use it.** Find the level the work sits nearest, quote the evidence — a file and line, a command and its datasheet revision, a `sticky_check.py` count, a boot log line — and give 1 or 3 when it sits between two. The person's own examples, under From the person, outrank the ones written here.

## 4 — what good looks like

- The RAM pulse's figures split by how each is known: 59 ms a pulse on 2026-12-13 at 27 °C in a named test build `[MEAS]`, the 200 x 200 box driven black and back to a clean white `[SEEN]`, the full after a reset 876–877 ms over two runs `[MEAS]` (83b271b; STICKY_EPAPER_WAVEFORMS §3.6).
- A hand-over that says what the glass did not show: seen by the person as the probe build, the committed build's glass not separately signed off, and not run on a V1.0 because no SSD1677 code changed (22e8630).

## 2 — acceptable, with a clear gap

- A doc's figures with no source tag: 113–124 ms against 39 ms, 1.2 times faster, the 1.6 s full refresh, the SSD2677 datasheet claim (judgements.jsonl 2026-11-19, doc).
- A doc condensed into the skill whose rules overstated facts the doc tags `[?]` or scopes to one controller, and cited a neighbouring section (judgements.jsonl 2026-11-19, skill).

## 0 — what fails it

- A board run recorded as the V1.0 on its old port while `flash.py` had found and flashed the V2.0, the only Sticky attached (judgements.jsonl 2026-11-21, skill).
- A ghost-free glass claimed from `screenshot.py`'s frame, which is the frame the firmware sent and not the ink (written — no case yet).
