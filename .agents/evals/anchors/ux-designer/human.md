# ux-designer — Human, the product's voice

What scores of 0, 2 and 4 look like on this dimension, for the `ux-designer` judge. FolloUp's voice: calm, plain and warm, sentence case, speaking to the person, never blaming — the glass is read in passing (C2; DESIGN.md → Voice; UX_CONTENT_RUBRIC §5). Its weight is in `.agents/evals/weights.json`; how it is scored is the judge's rubric, Quality (.agents/HARNESS.md §12).

**Measured proxies — built.** `ux_proxies.py` measures the share of strings with "please", "!", "oops", title case, "the user" or capitals (none). `verify.py proxies --judge ux-designer` runs them; a value out of its range caps this dimension at 2.

**How to use it.** Find the level the work sits nearest, quote the evidence — a file and line, a frame of the glass, a measured value — and give 1 or 3 when it sits between two. The person's own examples, under From the person, outrank the ones written here.

## 4 — what good looks like

- Welcome's "Say it, and it is kept" — short, everyday words, no exclamation mark, speaking to the person (components/hw_test/hw_test.cpp, `kWelcomeCards`, the bench's Welcome carousel; DESIGN.md → Voice; UX_CONTENT §1).

## 2 — acceptable, with a clear gap

- Correct but mechanical — "Operation complete" — or a tone that does not fit the moment (written — no case yet).

## 0 — what fails it

- Blames the person ("You entered an invalid…"), shouts in capitals or with "!", or speaks as the system to itself (written — no case yet).
