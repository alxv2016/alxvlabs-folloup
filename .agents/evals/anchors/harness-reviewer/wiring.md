# harness-reviewer — Wiring: every judge whole and routed true, every check's script there, the numbers lined up

What scores of 0, 2 and 4 look like on this dimension, for the `harness-reviewer` judge. Whether each judge has its agent, rubric, weights summing to 100 with an anchors file per dimension and its HARNESS §12.1 row; whether `JUDGES`, `PROXIES`, `CHECK_PROXIES` and every check's script still point where the files are and route each judge to the paths its Use when names; and whether the rubric's R-items, the agent's review steps and the anchors' dimensions line up (R3, R4, R5). Its weight is in `.agents/evals/weights.json`; how it is scored is the judge's rubric, Quality (.agents/HARNESS.md §12).

**Measured proxies — built.** `kit_health.py` counts the judges not wired whole, the anchors or proxies for no judge, and the scripts a check runs that are gone. `verify.py proxies --judge harness-reviewer` runs it; a value out of its range caps this dimension at 2.

**How to use it.** Find the level the work sits nearest, quote the evidence — a file and line, a `kit_health.py` count, a `verify.py status` line — and give 1 or 3 when it sits between two. The person's own examples, under From the person, outrank the ones written here.

## 4 — what good looks like

- The quality layer lands whole for every judge at once: `weights.json` and anchors for the `ui-designer`, `ux-designer`, `code-reviewer`, `doc-reviewer` and `ux-content-writer`, and a Quality and a Taste section in every rubric (73e0694).
- After a check that read no file passed as "at baseline", each UI check says when it read nothing and `verify.py`'s run line shows it, so a check pointed at the wrong paths can no longer pass silently (judgements.jsonl 2026-11-15, skill).

## 2 — acceptable, with a clear gap

- A token-file change with no visible change — compile-time asserts — puts the `ui-designer` in scope and holds it to the bar, yet every UI dimension is `na` and `review` refuses a score under 60 % of the weight, so `finish` can pass only by the person's `accept` (judgements.jsonl 2026-11-23, test).

## 0 — what fails it

- A check that reads no file passes silently, and the loop shows it as "at baseline" (judgements.jsonl 2026-11-15, skill).
- Reviews of a kit-only change are scored and blocked on the whole product: the proxies measured whole files and every screen, and a learned item blocked on screens the change never touched (judgements.jsonl 2026-11-23, test).
- A judge folded away — the `ux-content-writer` — left in `JUDGES` with its weights and anchors, or the `ux-designer` not named for `UI_PATHS` though its prompt says it judges every UI change (written — no case yet).
