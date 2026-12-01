# ui-designer — Clarity of state and feedback

What scores of 0, 2 and 4 look like on this dimension, for the `ui-designer` judge. Whether the person can tell, at a glance, what is chosen, focused, disabled, pending or done — and why. Its weight is in `.agents/evals/weights.json`; how it is scored is the judge's rubric, Quality (.agents/HARNESS.md §12).

**Measured proxies — built.** The screen audit, `screen_audit.py`: every focusable shows a ring when focused, no ring is cut off by a container or the glass's edge, one ring is drawn at a time, and every disabled control says why in words; the a11y and touch checks cover the floors. `verify.py proxies --judge ui-designer` runs them; a value out of its range caps this dimension at 2.

**How to use it.** Find the level the work sits nearest, quote the evidence — a file and line, a screenshot, a measured value — and give 1 or 3 when it sits between two. The person's own examples, under From the person, outrank the ones written here.

## 4 — what good looks like

- [ref-1-nav-groups](../img/ref-1-nav-groups.jpg) — the chosen row at the same size, heavier, on a pill: more than colour.
- On FolloUp: a disabled setting carries its reason in words ("Turn Wi-Fi on first"); the focus ring is an outline apart from selection; a wait says what it waits for, and success is said only once it happened.

## 2 — acceptable, with a clear gap

- Each state shown, but one only by a dither or a grey that a partial refresh may paint black, or a disabled control with no reason.

## 0 — what fails it

- A state the person cannot see: chosen and unchosen alike, focus invisible, an action with no answer.

## From the person

- **2026-11-29, poor** (T16) — "Our rule is focus should never get clipped, the dividers should be a lighter grey" — [2026-11-29-ui-designer-state-home-mock2-options.png](../img/2026-11-29-ui-designer-state-home-mock2-options.png)
- **2026-11-29, poor** (T20) — "Footer, the mic icon shouldn't be focus, it's not a clickable button just a status icon, divider spacing should align with focus ring it should not be seen above the ring" — [2026-11-29-ui-designer-state-8.png](../img/2026-11-29-ui-designer-state-8.png)
- **2026-11-29, poor** (T28) — "Let's make the focus smaller, so it's not touching the line" — [2026-11-29-ui-designer-state-18.png](../img/2026-11-29-ui-designer-state-18.png)
- **2026-11-30, poor** (T36) — "one issue, focus should not overlap the scroll bars" — [2026-11-30-ui-designer-state-26.png](../img/2026-11-30-ui-designer-state-26.png)
