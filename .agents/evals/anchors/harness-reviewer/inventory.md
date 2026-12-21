# harness-reviewer — Inventory: every agent and skill listed where the kit lists them, no name left on what is gone

What scores of 0, 2 and 4 look like on this dimension, for the `harness-reviewer` judge. Whether the kit's indexes hold exactly what is in its folders — AGENTS.md's tables, `.agents/README.md`'s tables and counts, the `harness-help` skill's routing, a Codex TOML for every agent, HARNESS §8's models table — README.md, FolloUp's product page, names no agent or skill, and no name is left on an agent or skill that was removed, renamed or folded (R1, R2). Its weight is in `.agents/evals/weights.json`; how it is scored is the judge's rubric, Quality (.agents/HARNESS.md §12).

**Measured proxies — built.** `kit_health.py` counts the agents and skills missing from an index, and the indexes naming one that is gone. `verify.py proxies --judge harness-reviewer` runs it; a value out of its range caps this dimension at 2.

**How to use it.** Find the level the work sits nearest, quote the evidence — a file and line, a `kit_health.py` count, a `verify.py status` line — and give 1 or 3 when it sits between two. The person's own examples, under From the person, outrank the ones written here.

## 4 — what good looks like

- The agent harness guide moves from `docs/` to `.agents/AGENT_HARNESS.md` "with every reference updated", and README becomes FolloUp's product page, which AGENTS.md rule 11 keeps so — no index left pointing at the old path (0c600de).
- Today's fold — `verify-change` renamed `harness`, `ux-content-writer` folded into the `ux-designer`, `open-items-curator` into the `doc-writer`, `target-runner` dropped — leaves every index listing the nine agents, a Codex TOML for each and none for the three gone, and the old names only in the `.jsonl` logs and past anchor sources (written — no case yet).

## 2 — acceptable, with a clear gap

- Every index lists the agents, but HARNESS §8's models table has no row for the `ux-designer` or the `ux-content-writer`, so the model and effort the kit runs them on are written nowhere but their frontmatter (HARNESS §8 at 1ccc9ae).
- Every skill and agent is listed, but seven of their frontmatter descriptions held an unquoted `: `, which YAML reads as a nested mapping — the IDE failed to parse `show-me`'s, and no check parsed the frontmatter (judgements.jsonl 2026-11-24, test).

## 0 — what fails it

- README carries the port in progress and the agent harness instead of selling the finished firmware — the person had to say it four times before AGENTS.md rule 11 and the guide's move out of `docs/` held it (judgements.jsonl 2026-11-30, doc).
- A skill folded away — `touch-and-gesture`, `layout` or `typography` — still listed in AGENTS.md and routed by `harness-help`, so an agent asked to load it finds no `SKILL.md` (written — no case yet).
