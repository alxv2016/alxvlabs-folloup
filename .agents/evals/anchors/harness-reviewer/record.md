# harness-reviewer — The record: every lesson routed with its edit, the person's every yes, no and decision recorded

What scores of 0, 2 and 4 look like on this dimension, for the `harness-reviewer` judge. Whether the change's own record is whole: every lesson routed with the edit its route names, a judge's miss on its rubric as a Learned row, the person's every yes, no and decision recorded against the file it names, a skill or agent edit logged by file with `kitlog` in `actions.jsonl`, its line true to the diff, a board run recorded against the board it ran on, and the change following the rules it adds (R6, R7, R8). Its weight is in `.agents/evals/weights.json`; how it is scored is the judge's rubric, Quality (.agents/HARNESS.md §12).

**Measured proxies — built.** `kit_health.py` counts the rubric problems, the lessons routed to a judge with no rubric or with fewer Learned rows than lessons, and — in an audit — the kit commits with neither a kit yes nor a kitlog line. `verify.py proxies --judge harness-reviewer` runs it; a value out of its range caps this dimension at 2.

**How to use it.** Find the level the work sits nearest, quote the evidence — a file and line, a `kit_health.py` count, a `verify.py status` line, an `actions.jsonl` line — and give 1 or 3 when it sits between two. The person's own examples, under From the person, outrank the ones written here.

## 4 — what good looks like

- The `code-reviewer` ran `verify.py run` from its own shell without ESP-IDF activated, and the failed build counted against the task's retry limit; the lesson is routed with its edit — its Boundaries now allow only `verify.py status` (judgements.jsonl 2026-11-19, skill).
- Builders' `sed -i` slips are routed to the guard and the edit lands with them: `in_place_write` asks on any repo file, with 7 new self-test cases, and the ui-designer agent and skill name the trap (26642e4).

## 2 — acceptable, with a clear gap

- A board run recorded as the V1.0 on its old port while `flash.py` had found and flashed the V2.0, the only Sticky attached; the lesson was kept, but the target record named the wrong board until it was (judgements.jsonl 2026-11-21, skill).
- A builder tagged nine of the person's rulings `[P]` with the source "the Time build's brief" and no date — a brief is not the person's words; the second time a builder mis-sourced a `[P]` (judgements.jsonl 2026-12-07, skill).

## 0 — what fails it

- Any agent could run `verify.py approve`, `signoff`, `accept`, `taste`, `weight` or `rate`, and edit `.agents/evals/` weights and anchors, without the guard asking — the record of the person's words rested on a text rule (judgements.jsonl 2026-11-23, guard).
- A builder edited a repo file with an inline `python3 -` heredoc; the guard returned `ask`, yet no prompt reached anyone — auto mode resolved the ask itself, so an ask did not stop a subagent (judgements.jsonl 2026-12-07, guard).
