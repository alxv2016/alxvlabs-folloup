# Rubric — harness-reviewer

How the [harness-reviewer](../agents/harness-reviewer.md) scores FolloUp's kit in review and audit mode: the verdict,
the evidence each result needs, and the items. R-items follow its Procedure — R1–R2 step 2, R3–R5 step 3, R6–R8 step
4, R9–R10 step 5, R11 step 6, R12 step 7 — each resting on AGENTS.md's rules, the [harness](../skills/harness/SKILL.md)
skill, or the [HARNESS](../HARNESS.md) § it cites. R5, R6, R9 and R11 also hold the kit lessons this judge learned in
its first runs in BYTE-90, the kit's sibling, as rules. L-items were learned from what the person found wrong in
FolloUp's kit, recorded with `verify.py finding --route rubric --judge harness-reviewer`
([harness](../skills/harness/SKILL.md#recording-what-was-learned) → Recording what was learned). A new item goes here,
not in the agent; a check `kit_health.py` can make goes into the script with a self-test case.

## Verdict

- **blocking** — an item fails against a rule it cites: a kit index or a judge left pointing at what is gone, a lesson,
  a kit change or a yes the loop requires left unrecorded, a weight changed with no history entry.
- **pass** — every item passes, is n/a or unsure; should-fix findings and notes do not block. An audit's notes on the
  ledger never block.

A decision in `verify.py status` is the person's word for this task: the judge notes it and never blocks on it.

## Evidence

- **fail** — the file and line, the line quoted, what is there instead, and the rule (AGENTS.md rule n, HARNESS §n,
  the harness skill's Do or trap).
- **pass** — what was read or run: `kit_health.py`'s counts against HEAD's, the greps and their hits, the `verify.py
  status` lines, the `actions.jsonl` lines.
- **unsure** — what could not be settled, and what would: the person's word, a run of `verify.py`.
- **n/a** — why the item does not touch this change.

A result without evidence counts as unsure.

## Items

| Item | Looks for | Procedure step |
| --- | --- | --- |
| R1 | The indexes whole: every agent and skill in AGENTS.md's tables, `.agents/README.md`'s tables and counts, the `harness-help` skill's routing, a Codex TOML in `.codex/agents/` for every agent, a HARNESS §8 models row; no index naming one that is gone; README.md, FolloUp's product page, naming no agent or skill — `kit_health.py` inventory at 0 new (AGENTS.md → Agents, Skills, rule 11; HARNESS §8; AGENT_HARNESS §8.1) | 2 |
| R2 | No stale name: an agent or skill removed, renamed or folded — `verify-change`, `esp-idf-setup`, `touch-and-gesture`, `layout`, `typography`, `react-vite-setup`, `open-items-curator`, `ux-content-writer`, `target-runner` today — named nowhere but the `.jsonl` logs and a past case's source in an anchor: not in another agent's Scope or Load first, a skill's Sources, a rubric, `project.py`, a code comment or AGENT_HARNESS (the harness skill's trap on folds; AGENTS.md rule 5) | 2 |
| R3 | Every judge whole: its agent, its rubric, its weights summing to 100 with each 5–40, an anchors file per dimension, its HARNESS §12.1 row showing its starting weights — the live ones are `weights.json`'s, moved by the person's taste, and a difference is no finding; no anchors folder, weights or proxy for a judge that is gone (HARNESS §12.1; `verify.py doctor`) | 3 |
| R4 | The routing true: `JUDGES` in `verify.py` and `project.py` match HARNESS §4's table and each agent's own Use when — the `ux-designer` on `UI_PATHS`, the `app-reviewer` on `main/` and the app's components, the `sticky-hardware` agent on the board, its drivers, the spec and `sdkconfig.defaults`, the `harness-reviewer` on the kit; each `PROXIES` and `CHECK_PROXIES` entry a judge's, its script there, naming the dimensions it measures; every script a check runs still there, every constant or path a fold moved repointed (HARNESS §4, §12.2; the harness skill's trap on folds) | 3 |
| R5 | The numbers line up: each R-item the agent's step its rubric's step column names; every dimension in the rubric's Quality table mapped to the R-items its anchors cite; a skill rubric's items added or renamed — UI_REVIEW_RUBRIC's, UX_REVIEW_RUBRIC's, UX_CONTENT_RUBRIC's — mapped into the kit rubric of the judge that applies them; no § renumbered (AGENTS.md rule 6; HARNESS §12.1) | 3 |
| R6 | Every lesson routed: each finding of the task with its route and the edit that route names made in this change; a judge's miss routed to its rubric with a Learned row, one row per lesson in the person's words, never merged into another — `kit_health.py`'s record count; a mis-routed lesson corrected with `--supersedes`, never dropped (AGENTS.md rule 8; harness → Recording what was learned) | 4 |
| R7 | The person's word and the kit's trace recorded: a skill or agent edit logged by file with `verify.py kitlog`, its line in `.agents/evals/actions.jsonl` true to the diff and naming what each file now does; a new skill's or agent's scope asked and written as `metadata: scope:`; a no recorded before the next draft; a mock and a built screen under the person's yes, never a walk's; a walk standing for a sign-off recorded with `verify.py target … --walk` and a clean boot; a change with nothing visible under its decision (AGENTS.md rules 2, 8, 9, 14; HARNESS §2.6, §9) | 4 |
| R8 | The change keeps its own rules: a rule, check or gate the change adds is followed by the change itself — its doc in the same change, its self-test case, its lesson recorded; an agent's prompt saying what the guard now does — a flash, an erase, a kit edit passing and logged, a commit and a push still asked, an eFuse denied and never asked for (AGENTS.md rules 1, 5, 8, 14; HARNESS §2) | 4 |
| R9 | Anchor cases sourced and placed: each case the change writes ends with its source — a commit, a `judgements.jsonl` or `scores.jsonl` row, a Learned or Taste row, a doc § — or "(written — no case yet)"; the source opened and holding the claim in its own words, each part of a case that claims several facts found there; a case merged or moved sits under the dimension that scores its R-item (HARNESS §12.1) | 5 |
| R10 | Weights and logs kept: a weight changed with a `history` entry quoting the person; `judgements.jsonl`, `scores.jsonl` and `actions.jsonl` changed only by appending (HARNESS §12.1, §12.3) | 5 |
| R11 | The kit's docs in step: HARNESS, AGENTS.md, `.agents/README.md` and AGENT_HARNESS say what the kit now does — counts, names, routing, models, weights, what the guard allows, asks and denies — each rule in one home; a skill holding FolloUp's knowledge, steps, checks and short examples, never a copy of its sources — a component's `.cpp`, `.h` or `CMakeLists.txt`, a test copied from `tests/` (AGENTS.md rule 5; GUIDELINES §5) | 6 |
| R12 | Audit only — the ledger read for the person: agents long unrun, Learned rows a check could hold, skills no agent requires or routes to, past kit commits with neither a kit yes nor a kitlog line; notes, never a fail; n/a in review | 7 |

## Learned

| Item | Since | From the person | Looks for |
| --- | --- | --- | --- |
| L1 | 2026-12-30 | "Finish label": the agent's own walks were printed as "Decided by the person" | In `status`, a `decision` the person never gave — a walk, a measurement, the agent's own result — recorded without `--by agent`: a record finding under `record` |

## Quality

The harness-reviewer scores its dimensions as [HARNESS §12](../HARNESS.md#12-quality-taste-and-weights) says; its
anchors are in `.agents/evals/anchors/harness-reviewer/`. Its proxy, `kit_health.py`, measures `inventory`, `wiring`,
`record` and `evals` as counts of problems, each out of range above 0; `fit` is read. Every dimension holds for the
whole kit, not only the lines a change wrote, so all five are scored on every kit change. The bar is `QUALITY_BAR` (75)
in `.agents/project.py`, which `verify.py finish` holds every judge to.

| Dimension | What it scores | Anchors: a 0, 2 and 4 |
| --- | --- | --- |
| `inventory` | Every agent and skill listed where the kit lists them, and no name left on what is gone (R1, R2) | [inventory.md](../evals/anchors/harness-reviewer/inventory.md) |
| `wiring` | Every judge whole and routed true, every script a check runs there, the numbers lined up (R3, R4, R5) | [wiring.md](../evals/anchors/harness-reviewer/wiring.md) |
| `record` | Every lesson routed with its edit, the person's every yes, no and decision and every kit change recorded, the change keeping its own rules (R6, R7, R8) | [record.md](../evals/anchors/harness-reviewer/record.md) |
| `evals` | Anchor cases sourced and placed, weights changed only with history, the logs appended (R9, R10) | [evals.md](../evals/anchors/harness-reviewer/evals.md) |
| `fit` | The kit's docs describing the kit as it is, each rule in one home, skills holding knowledge (R11) | [fit.md](../evals/anchors/harness-reviewer/fit.md) |

The report adds this block after its findings; `verify.py review harness-reviewer <verdict> --score dim=n,… --note
"dim: why; …"` records it and computes the score.

```text
## Score — quality <n>/100 (bar <bar>)
| Dimension | Weight | Score | Evidence |
| --- | --- | --- | --- |
| inventory … fit | <weight> | 0–4 / na (capped: <metric>) | <the file and line, a count; the anchor held against> |

To raise: <dimension> — <what would lift it>   (below the bar only)
```

## Taste

The harness-reviewer reads every row below before it scores;
[HARNESS §12.3](../HARNESS.md#123-the-persons-taste) says how a row is recorded and promoted.

| Item | Since | From the person | Dimension | Anchor |
| --- | --- | --- | --- | --- |
