# ux-designer — Says what happened and what to do

What scores of 0, 2 and 4 look like on this dimension, for the `ux-designer` judge. An error, a wait, an empty state or the status line's news says what happened and, for an error, what to do next (C3; DESIGN.md → Labels and states; UX_CONTENT_RUBRIC §5). Its weight is in `.agents/evals/weights.json`; how it is scored is the judge's rubric, Quality (.agents/HARNESS.md §12).

**Measured proxies — built.** `ux_proxies.py` measures the share of strings titled "Error" (none). `verify.py proxies --judge ux-designer` runs them; a value out of its range caps this dimension at 2.

**How to use it.** Find the level the work sits nearest, quote the evidence — a file and line, a frame of the glass, a measured value — and give 1 or 3 when it sits between two. The person's own examples, under From the person, outrank the ones written here.

## 4 — what good looks like

- "Wrong password. Check it and try again." — what happened, then the one next action, with Retry and Cancel (components/hw_test/hw_test.cpp, the kit page's dialog; UX_CONTENT §5.7).
- "Couldn't reach Wi-Fi. Check the network in Settings."; a wait that says "Transcribing…", never "Loading"; an empty screen that names what is empty — "No follow-ups yet" — and never how to fill it (DESIGN.md → Labels and states).

## 2 — acceptable, with a clear gap

- Says what happened, not what to do; or the action without the reason (written — no case yet).

## 0 — what fails it

- "Something went wrong" — nothing the person can act on (written — no case yet).
- An empty state that teaches a key or a gesture — "Hold OK to record" — where only Welcome teaches the keys (DESIGN.md → Labels and states, Accessibility).
