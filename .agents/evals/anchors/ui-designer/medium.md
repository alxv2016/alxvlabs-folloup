# ui-designer — Fit to the medium: e-ink cost, ghosting

What scores of 0, 2 and 4 look like on this dimension, for the `ui-designer` judge. Fit to e-ink: the refresh it costs, ghosting, the one-bit panel, the 10-unit pixel font. Its weight is in `.agents/evals/weights.json`; how it is scored is the judge's rubric, Quality (.agents/HARNESS.md §12).

**Measured proxies — built.** The screen audit, `screen_audit.py`: the share of the glass a ring move changes (at most 15 %, STICKY_EPAPER_WAVEFORMS §3.4); refresh times against STICKY_EPAPER_WAVEFORMS §4 are the bench's, not measured here. `verify.py proxies --judge ui-designer` runs them; a value out of its range caps this dimension at 2.

**How to use it.** Find the level the work sits nearest, quote the evidence — a file and line, a screenshot, a measured value — and give 1 or 3 when it sits between two. The person's own examples, under From the person, outrank the ones written here.

## 4 — what good looks like

- A change painted with the partial refresh the refresh policy names, a full refresh only where it says ([STICKY_EPAPER_WAVEFORMS §3.7](../../../../docs/STICKY_EPAPER_WAVEFORMS.md#37-the-refresh-policy-what-counts-what-draws-full-what-waits)); no motion the glass cannot show; text in solid ink, never on a dither; sizes on the font's 10 px cell and whole pixels.

## 2 — acceptable, with a clear gap

- Right on the glass, but it costs more than it needs: a full refresh for a small change, a grey that ghosts after a few partials, a dithered fill behind text.

## 0 — what fails it

- Built for an LCD: animation, many refreshes in a row past the back-to-back guard, text on a dither, sizes off the font's cell ([STICKY_EPAPER_WAVEFORMS](../../../../docs/STICKY_EPAPER_WAVEFORMS.md)).

## From the person

- **2026-11-29, poor** (T17) — "The badges should be black" — [2026-11-29-ui-designer-medium-2.png](../img/2026-11-29-ui-designer-medium-2.png)
- **2026-11-30, poor** (T53) — "the body font is not rendering the proper font make sure it's using the correct font render"
- **2026-12-23, good** (T58) — "This is much better and I don't notice any ghosting let's keep it to this"
- **2026-12-24, good** (T59) — "Yes let's go with B"
- **2026-12-25, good** (T60) — "I think the change looks good lets go with that extended stem"
- **2026-12-31, good** (T64) — "it looks good on device"
- **2027-01-01, good** (T65) — "Yes ghost is gone now"
- **2027-01-01, poor** (T66) — "I'm noticing faint ghosting as I navigate between pages"
- **2027-01-01, good** (T68) — "I think C looks the best and most legible"
