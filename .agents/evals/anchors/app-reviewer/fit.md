# app-reviewer — Fit with the codebase: the shape of its neighbours, citations, docs in step

What scores of 0, 2 and 4 look like on this dimension, for the `app-reviewer` judge. The change reads as the codebase's author would write it: names and layout like its neighbours in `folloup`, `bench_console` and the bench build's `hw_test`, comments citing `DOC §n`, a new component's row in APP_ARCHITECTURE §1, a new router call in §7, FolloUp's screens in step with FOLLOUP_UI_PORT, and the script checks at their baselines (R12, R13). Its weight is in `.agents/evals/weights.json`; how it is scored is the judge's rubric, Quality (.agents/HARNESS.md §12).

**Measured proxies — none.** The judge scores this dimension on its reading alone; `esp_idf.py check` (E1–E5) and `sticky_check.py` are a floor its R13 reads, not a score.

**How to use it.** Find the level the work sits nearest, quote the evidence — a file and line, a boot log line, a measured value — and give 1 or 3 when it sits between two. The person's own examples, under From the person, outrank the ones written here.

## 4 — what good looks like

- A new screen built in the routed-screen pattern of its neighbours, with its tokens and its docs alongside (bbc25ce; scores.jsonl 2026-12-07, code-reviewer); another whose layering and naming match and whose docs and comments agree (26642e4; scores.jsonl 2026-12-07, code-reviewer).

## 2 — acceptable, with a clear gap

- Layered right, with the docs a step behind: APP_ARCHITECTURE's router table lacking `SetPressObserver`, and two stale page comments in `mock_model` (judgements.jsonl 2026-12-06, doc; scores.jsonl 2026-12-06, code-reviewer).
- A citation that does not resolve to a doc: `record_rules.h` citing a line number, and the glass lab's comments citing scratch files not in the repo (scores.jsonl 2026-12-06, code-reviewer; scores.jsonl 2026-12-13, code-reviewer).

## 0 — what fails it

- A feature writing a GPIO number or a panel size of its own instead of `board_config.h`, so `sticky_check.py code` reports a hit off its baseline of 0, left unexplained, with no row in STICKY_HARDWARE_SPECS §3 (written — no case yet).
