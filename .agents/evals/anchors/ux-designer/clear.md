# ux-designer — Clear, one meaning

What scores of 0, 2 and 4 look like on this dimension, for the `ux-designer` judge. Each string on the glass has one meaning, the important words first, in the person's words and in DESIGN.md's word list (C2, C4; UX_CONTENT_RUBRIC §5). Its weight is in `.agents/evals/weights.json`; how it is scored is the judge's rubric, Quality (.agents/HARNESS.md §12).

**Measured proxies — built.** `ux_proxies.py` measures the share of strings with a generic button, "invalid", "e.g.", "click here" or "enable" (none). `verify.py proxies --judge ux-designer` runs them; a value out of its range caps this dimension at 2.

**How to use it.** Find the level the work sits nearest, quote the evidence — a file and line, a frame of the glass, a measured value — and give 1 or 3 when it sits between two. The person's own examples, under From the person, outrank the ones written here.

## 4 — what good looks like

- "Turn Wi-Fi on first" — one meaning, the action first, the reason a disabled row gives (components/hw_test/hw_test.cpp, the kit page's toggle row; UX_CONTENT §2).
- **Record**, never "capture" or "dictate", on a button; an Idea, a To-do and a Note each one name across every screen (DESIGN.md → Words FolloUp uses; UX_CONTENT §4).

## 2 — acceptable, with a clear gap

- Understood on a second read; a word that could mean two things here — a "Save" on a screen where it could keep the note or the setting (written — no case yet).

## 0 — what fails it

- Ambiguous or misleading: "Error", "Invalid", an `esp_err_t` name the person cannot read, a button labelled "OK" where the title and message do not name the action — OK is the key's name, never a label on its own (DESIGN.md → Labels and states). Where the title names the action and the message asks the question, "Ok" confirms it and is clear (T1; DESIGN.md → Labels and states).

## From the person

- **2026-12-23, good** (T1) — ""Ok" this is still a clear word, the title of the modal already tells the user it's Shut down process the description is a question the user clicks OK to confirm the action."
- **2026-12-27, poor** (T3) — "Why are we calling it "save" you're toggling a hardware feature not saving a file, why did the UX content recommended this?"
