# ux-designer — Short

What scores of 0, 2 and 4 look like on this dimension, for the `ux-designer` judge. As few words as hold the meaning, within the room the element gives on the glass — a button's 22, 10 or 6 characters of `label`, one line, never cut off (C2, C6; DESIGN.md → Labels and states; UX_CONTENT_RUBRIC §5). Its weight is in `.agents/evals/weights.json`; how it is scored is the judge's rubric, Quality (.agents/HARNESS.md §12).

**Measured proxies — built.** `ux_proxies.py` measures strings longer than their element's room (none), and the share with three full stops or "successfully". `verify.py proxies --judge ux-designer` runs them; a value out of its range caps this dimension at 2.

**How to use it.** Find the level the work sits nearest, quote the evidence — a file and line, a frame of the glass, a measured value — and give 1 or 3 when it sits between two. The person's own examples, under From the person, outrank the ones written here.

## 4 — what good looks like

- A button that names what happens in one word — "Save", "Keep", "Discard", "Record" — and under "Delete this note?" the button is "Delete", never restating the title (DESIGN.md → Labels and states; UX_CONTENT §2.2, §2.4).

## 2 — acceptable, with a clear gap

- Clear but padded: "please", "successfully", a sentence where a phrase would do (written — no case yet).

## 0 — what fails it

- A paragraph where a label belongs; a label cut off or wrapped on the glass; three full stops where the one "…" belongs (DESIGN.md → Labels and states).
- A key legend on a screen other than Welcome — "UP or DOWN picks. OK chooses." — words the screen does not need (DESIGN.md → Accessibility; `ui-designer` → Never).
