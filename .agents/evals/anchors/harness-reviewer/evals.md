# harness-reviewer — The evals: anchor cases sourced and placed, weights changed only with history, the logs appended

What scores of 0, 2 and 4 look like on this dimension, for the `harness-reviewer` judge. Whether the evals stay the person's and the record's: each anchor case ends with its source or "(written — no case yet)", the source holding the claim in its own words, and sits under the dimension that scores its R-item; each weight changed with a `history` entry quoting the person; `judgements.jsonl`, `scores.jsonl` and `actions.jsonl` only appended (R9, R10). Its weight is in `.agents/evals/weights.json`; how it is scored is the judge's rubric, Quality (.agents/HARNESS.md §12).

**Measured proxies — built.** `kit_health.py` counts the anchor cases with no source and the weights changed with no history entry. `verify.py proxies --judge harness-reviewer` runs it; a value out of its range caps this dimension at 2.

**How to use it.** Find the level the work sits nearest, quote the evidence — a file and line, a `kit_health.py` count, a `verify.py status` line — and give 1 or 3 when it sits between two. The person's own examples, under From the person, outrank the ones written here.

## 4 — what good looks like

- The `ui-designer`'s consistency anchors hold the person's own words as Taste rows, each with its date and the frame it was said of under `evals/anchors/img/` — T5's "You need to follow the original design more closely", T13's port — so the 0 they hold up is the person's (`.agents/evals/anchors/ui-designer/consistency.md`).
- A taste miss moves a weight with its `history` entry in the person's words: `consistency` 29.8 to 35.8, "the X icon in the close button doesn't match the size and weight for the Prev and Next Chevrons" (weights.json history, 2026-12-21).

## 2 — acceptable, with a clear gap

- The person's first three taste misses moved `hierarchy` and `spacing`, but their `history` entries were "recorded after the fact with verify.py weight: the review passed it before scores" (weights.json history, 2026-11-23).

## 0 — what fails it

- Anchors named measured proxies as if built while every `PROXIES` entry was a placeholder, so each held a judge to a measure that did not run (judgements.jsonl 2026-11-23, doc).
- Today's fold moves the `ux-content-writer`'s four anchors under the `ux-designer`, but leaves their title and proxy line naming the judge that is gone (written — no case yet).
