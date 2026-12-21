# harness-reviewer — Fit: the kit's docs describe the kit as it is, each rule in one home

What scores of 0, 2 and 4 look like on this dimension, for the `harness-reviewer` judge. Whether HARNESS, AGENTS.md, `.agents/README.md` and AGENT_HARNESS say what the kit now does — its agents and skills, routing, models, weights, what the guard allows, asks and denies — in the same change as the kit, each rule in one home, and whether each skill holds FolloUp's knowledge, never a copy of its sources (R11). Its weight is in `.agents/evals/weights.json`; how it is scored is the judge's rubric, Quality (.agents/HARNESS.md §12).

**Measured proxies — none.** The judge scores this dimension on its reading alone; `kit_health.py`'s counts are a floor for the others, never for this one.

**How to use it.** Find the level the work sits nearest, quote the evidence — a file and line, a `kit_health.py` count, a `verify.py status` line — and give 1 or 3 when it sits between two. The person's own examples, under From the person, outrank the ones written here.

## 4 — what good looks like

- The guard's `cd` rule, told in full in four places, gets one home: HARNESS §2.1, with the guard's docstring and AGENT_HARNESS pointing to it (judgements.jsonl 2026-12-02, doc).
- The guard's new ask on `sed -i` and `perl -i` lands with its docs in the same change — HARNESS §1 Do 6 and §2.1, AGENTS.md rule 12, the ui-designer skill's Traps and agent (26642e4).

## 2 — acceptable, with a clear gap

- The guard's `cd` rule told in full in four places that had drifted apart — the `;` exception, the words it does not follow (judgements.jsonl 2026-12-02, doc).
- HARNESS's growth open item quoted measurements from a repo that cannot be checked here (judgements.jsonl 2026-11-29, doc).

## 0 — what fails it

- HARNESS §4 and §8 still name `verify-change`, `open-items-curator` and `target-runner` after the fold, and still say the guard asks before a flash's erase, so an agent reading them loads a skill and calls an agent that are gone and asks for what the person already allowed (written — no case yet).
