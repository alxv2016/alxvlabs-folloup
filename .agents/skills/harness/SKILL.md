---
name: harness
description: Runs every change to FolloUp's firmware for the reTerminal Sticky through the harness loop, from first edit to hand-over — verify.py start, run (it picks the checks the touched files need — the ESP-IDF build through the quiet wrapper, the bench build with the hardware test, the host tests, the layering check, the Sticky's pin and command checks, the doc lint and links, the design check of DESIGN.md and design_tokens.h, the accessibility, layout, typography, motion and input checks of the screens, the guard's self-tests — runs them in parallel, and stops after 3 failed builds or tests in a row), the judges it names (code-reviewer, app-reviewer, sticky-hardware, doc-reviewer, ui-designer, ux-designer, harness-reviewer) recorded with review and their scores, the person's yes or no to a UX brief, a mock or the built screen recorded with approve or decline and the file's hash, the Sticky recorded with target, a bench walk that passes standing for the sign-off, a skill or agent change logged with kitlog, every lesson routed with finding, the person's standing yes for the session with autonomy, and finish, the hand-over gate that drafts the Verified block and lists what passed without asking. Use when starting a code, design, doc or kit change, before handing one over or committing, when a check keeps failing, when the person approves or declines a draft or reports what they saw on the glass, when the agent learns something worth keeping, or when the person says to stop asking for this session.
metadata:
  scope: project
---

# The harness loop

The loop every change to FolloUp runs, from the first edit to the hand-over. The fixed part is a script anyone can
run — an agent or the person: [scripts/verify.py](scripts/verify.py). This skill is the judgment around it: which
judge to ask, where to stop for the person, what to do with what they saw. What runs for which files, what the gate
refuses, what the guard denies, asks, logs and allows, and every point that needs the person:
[HARNESS](../../HARNESS.md) §2, §4, §5, §9. The generic design behind it: [AGENT_HARNESS](../../AGENT_HARNESS.md)
§9, §10, §20. The docs win if this skill and a doc disagree — fix the skill.

```mermaid
flowchart TD
  start[verify.py start] --> draft{Does it change what is seen on the glass?}
  draft -->|yes| mock[Draft, and the person's yes: approve]
  draft -->|no| edit[Edit]
  mock --> edit
  edit --> run[verify.py run: the checks in parallel]
  run -->|fail, attempt under 3| edit
  run -->|third failure in a row| ask[Stop and ask the person]
  run -->|pass| judges[The judges it names: review]
  judges -->|blocking| edit
  judges -->|pass| gate{Needs the Sticky?}
  gate -->|yes| target[Flash and walk the Sticky: target --walk]
  target --> person[A passing walk, or the person at the glass: signoff or a finding]
  person -->|a fix| edit
  gate -->|no| finish[verify.py finish: the Verified block]
  person -->|yes| finish
```

## When to use

- A change starts: firmware, a screen, a token, copy, sdkconfig, docs, or the kit itself.
- A change is done and about to be handed over or committed.
- A check fails twice — the third failure stops the loop.
- The person approves or declines a draft, reports what the glass showed, or disagrees with a judge.
- The agent learns something worth keeping mid-task: a trap it fell into, a step that misled, an approach that failed.
- The person says to stop asking for approval for this session — their standing yes, below.

## Rules

### Do

1. **Start every task with `verify.py start "<task>"`** — the runs, reviews, approvals, target and failure count
   belong to one task (AGENT_HARNESS §10.1).
2. **Run the checks through `verify.py run`, not one by one** — it picks them from the touched files, runs them in
   parallel, records the run and counts failures (HARNESS §4).
3. **Stop at exit 3** — three failed builds or tests in a row (the checks marked `"counts": True`) mean the plan is
   wrong, not the last edit; a lint, a doc check or a blocking review does not count.
   Record the approach that failed and why (Recording what was learned), report each failure, and ask the person
   (AGENT_HARNESS §1, Do 6).
4. **Ask the judges `verify.py run` names, in parallel, and record each verdict with `verify.py review`.** First run
   `verify.py selfcheck` and fix what it prints: a judge's round is for judgment, not a long line (HARNESS §13). A
   blocking verdict is fixed and asked again, and each item it raised that you fix is logged as a catch — `verify.py
   finding "<what>" --source agent --route <route> --judge <judge> --caught yes`. Record a pass's nits with `--nit
   "path:line words"`; once they are fixed, `verify.py nits-fixed <judge>` keeps the pass. A pass stands until that
   judge's own files change past comments and whitespace — ask again only the judges `finish` names, with `verify.py
   delta <judge>` as the brief: the delta, its last verdict and nits. Each judge scores its rubric in
   `.agents/rubrics/<judge>.md` and opens its report with `Verdict: pass | blocking`; that word is the one `review`
   records (AGENT_HARNESS §8, §9). It ends with the Score block — every quality dimension 0–4 with its evidence —
   recorded with `--score` (Quality and taste, below).
5. **Draft what the person must like before building it, and record their yes with `verify.py approve <file> --kind
   ux|mock|motion|copy` the moment they give it, naming the file** — `ux` for a UX brief, which comes before the
   mock for a new flow (the [`ux-designer`](../ux-designer/SKILL.md) skill). Their no is `verify.py decline <file>
   "<their words>" --kind <kind> --route <route> [--judge <judge>]`: the file is refused for good and the lesson is
   routed. After the build, their yes on the built screen beside the mock is `--kind built`, carried from the
   mock's and not asked again when the frame is 0 px against it (DESIGN_GATES §5). A change with no visible
   effect needs their word instead: `verify.py decision "no visible change: <why>"`; a design they handed over:
   `verify.py decision "design given: <where>"` (HARNESS §9; AGENT_HARNESS §20).
6. **Record the person's word with `verify.py decision`** the moment they decide something a judge may flag; every
   judge reads `status` first and does not block on it. A rule meant to last also goes into the doc that owns it. A
   note of your own, such as a walk on another build, takes `--by agent`, so `finish` never prints it as theirs.
7. **Treat a judge as evidence, not a verdict on its own** — a finding with no quoted line or output is unsure; read
   it yourself before acting.
8. **Put the change on the Sticky when it needs it, without asking** — flashing, erasing, writing below the app,
   resetting and walking a board pass and leave a line in `.agents/evals/actions.jsonl`, by the person's choice of
   2026-12-21 (HARNESS §2.6). "Build only" from the person wins; an eFuse is never burnt, and never asked for.
9. **Record every run on the Sticky with `verify.py target`, the walk with it** — `--walk "<script and words>"
   --walk-exit <n>`. A walk by the bench scripts that exits 0 with a clean boot stands for the person's sign-off
   (`WALK_SIGNS_OFF`, HARNESS §9); what a frame cannot judge — the refresh's flash, ghosting, the buzzer — still goes
   on the "Judge on the target" list, and the person's own words, when they give them, go in `verify.py signoff`.
10. **Log every change to a skill or an agent with `verify.py kitlog "<each file and what it now does>"`** before the
    hand-over — the guard lets the edit through without asking, and `finish` holds the hand-over until the log covers
    the files as they are. Show the person the same bullets; `verify.py kitdiff <out>` writes the whole diff for them.
11. **Record every lesson with `verify.py finding`, routed** — what the person reports, and what the agent learned
    itself with `--source agent` (AGENT_HARNESS §9.2).
12. **Put a project lesson in the repo, never only in an agent's own memory** — per-user memory is one person's on one
    machine; the next agent and the judges never see it (AGENT_HARNESS §19).
13. **Hand over only when `verify.py finish` exits 0**, its Verified block filled in, and the lines it lists as passed
    without asking shown to the person.
14. **Answer the stop reminder** — stopping on changes no run has seen, the Stop hook asks once: run `verify.py run`,
    or tell the person why not (HARNESS §10).
15. **Ask the person whether a re-run's cause is an eval.** Flashing changed code again after they looked at the glass
    almost always follows something they saw: ask whether to record it, then `verify.py finding` (with `--judge …
    --caught no` when a judge reviewed that part), or `verify.py decision` for a change they asked for; your own fix is
    a finding `--source agent`. `finish` refuses two runs of different code with nothing recorded between
    (AGENT_HARNESS §9.4); a lesson recorded after the later run names it, `--for-run N`, as `target` printed it.
16. **Record the person's aesthetic feedback with `verify.py taste` the moment they give it**, in their words, with
    their image as `--anchor` — it becomes an anchor, a Taste row the judge reads, and a weight that moves on a miss
    (HARNESS §12.3). Pass `--good` or `--poor` every time: `--poor` is the default, so praise recorded bare lands as
    a poor miss and raises the weight. On the prompt after a second miss, write the learned item and record their yes
    with `decision`.
17. **Hand over at or above the quality bar** — below it, raise the dimensions the judge names, or ask the person;
    only their words accept the score: `verify.py accept <judge> "<their words>"`. A yes to what caps a dimension —
    a size's growth, say — accepts that cost, not the score: record it with `decision` and raise the rest, so the
    dimension is still met, not waived (HARNESS §12.4).
18. **One fix pass, one review round.** Wait until every judge asked has reported, then gather every finding from
    all of them into one list, and brief one agent to fix them all — and to make every gate-2 sheet the fixes need,
    with the `ui-designer` skill's `frame_diff.py` and `side_by_side.py`. Then run the judges once, on the delta
    (`verify.py delta <judge>`). What only the person can decide goes to them as one question set, in the same
    pause, never one question per round.

### Never

- **Stage fixes across passes and re-judge after each** — a first pass for one judge's findings, a second for
  another's, each followed by a round of every judge: three rounds where one would do.
- **Run a check again unchanged after a failure** — change something first, or stop.
- **Keep going past exit 3** without the person.
- **Record a review the judge did not give, a yes or a no the person did not say, or a walk nobody ran.**
- **Treat a request, a silence, a judge's pass or a check that passed as the person's yes** — only a bench walk that
  passed stands for the sign-off, and only because the person chose so.
- **Give the standing yes yourself** — `autonomy grant` records the person's words, and the guard asks them for it.
- **Put a token, a key, a password or a person's data in a finding** — `judgements.jsonl` is committed.

## Procedure

`V` is `python3 .agents/skills/harness/scripts/verify.py`, from the repo root.

### The loop

1. `V doctor` once per machine — the git hooks wired, the guard, the flag and the stop reminder in both adapters,
   their self-tests passing, Codex's hosts the project's, a standing yes if one holds.
2. `V start "<task in a few words>"`. A visible change: the draft and the person's yes come before the first edit —
   [`ui-designer`](../ui-designer/SKILL.md) gate 1; record it with `V approve <file> --kind mock`.
3. Edit. Then `V run`: each check's PASS or FAIL with the lines that matter, and the judges to ask.
   - exit 1: read the failing lines, fix, run again.
   - exit 3: stop — the retry limit (Do 3).
4. `V selfcheck` — the fast proxies on the changed files, in seconds; fix each `nit:` it prints, then run again.
   Then ask each judge `V run` named, in parallel, with the diff — `V ask <judge>` for each just before briefing it,
   so its review rests on the files it reads; each returns its findings, a Verdict and its Score block. Record each:
   `V review <judge> pass|blocking --score dim=n,… --note "dim: why; dim: why"` (or `--scores-file`), and each nit a
   pass raised with `--nit "path:line[-line] words"`. Blocking or below the bar: once every judge has reported,
   gather all their findings and fix them in one pass, with every gate-2 sheet the fixes need, ask the person their
   questions together, then go back to step 3 and re-ask each judge once with its delta (Do 18).
   - Nits fixed after the pass: `V nits-fixed <judge>` re-stamps it when every hunk lies by a nit; refused, or any
     other edit to its files: `V delta <judge>` is the brief, and the judge re-reviews only that delta.
5. A visible change: show the person the built screen beside the approved mock ([`ui-designer`](../ui-designer/SKILL.md)
   gate 2); their yes, or at 0 px against the mock the mock's yes quoted (DESIGN_GATES §5):
   `V approve <side-by-side> --kind built`, after a `V run` on that tree, so the yes keeps the
   frames' digest and a later edit that draws the same frames keeps it (HARNESS §13).
6. A skill or an agent changed: `V kitlog "<file: what it now does; …>"`, after the last edit to them.
7. The change needs the Sticky? The target, below; then `V target --where "<board>" --build "<which build>"
   --health-exit <n> --walk "<script and words>" --walk-exit <n>` — every flash each (Do 9); a flash that failed is
   no run on the target, so record none for it.
8. A walk that passed signs off. The person's own words on the glass, when they give them: `V signoff "<what they
   judged>"`; what they report wrong, and what you learned, routed (Recording what was learned).
9. `V finish` — the Verified block's draft, the standing yes and what passed under it; exit 1 lists what is still
   open. On exit 0, fill in the `<…>` lines and hand over, every file, frame, doc section and URL a link the person
   can click ([AGENT_HARNESS §10.4](../../AGENT_HARNESS.md#104-the-hand-over)).

### The target

The target is a reTerminal Sticky over USB — a V1.0 (SSD1677) and a V2.0 (SSD2677), both on a CH343P —
`TARGET` in `.agents/project.py`. The steps are [`build-run-test`](../build-run-test/SKILL.md)'s, and the
[`bench-runner`](../../agents/bench-runner.md) agent runs them with the scripts in `tests/bench/`.

**A bench or test screen goes onto the board as soon as the checks pass and the person has said yes to it** — the
judges' items on its look wait for after the glass. The person, 2026-12-13, after three rounds of polish on a
test screen before the board saw it: "Let's focus on getting the test onto the device".

1. **Build** through the quiet wrapper — no warning the change introduced.
2. **Find the board, and check nothing else holds the port** — the agent deck's bridge is borrowed by the bench
   scripts, never stopped; a port another agent is using is left alone and reported.
3. **Flash and walk it without asking** — `tests/bench/flash.py`, `boot_check.py`, `console_word.py key …`,
   `screenshot.py`; each leaves a line in `.agents/evals/actions.jsonl`. A command that would burn an eFuse — flash
   encryption, secure boot, `espefuse` — is denied; stop and tell the person.
4. **Take the evidence** — the boot check, the glass's frame of each changed screen, the console lines. Open each
   frame and say what it shows; a frame cannot judge the refresh's flash, ghosting or the buzzer — those go on the
   "Judge on the target" list.
5. **Clean up** — set any debug switch back, say what is left running.
6. **Record it** — `V target … --walk … --walk-exit …`, then show the person.

### The person's standing yes

When the person says to stop asking for this session, give them the command to run, with their words — the guard
asks them once, and that answer is the grant:

```sh
python3 .agents/skills/harness/scripts/verify.py autonomy grant "<their words>" --hours 12
```

Up to 24 hours. While it holds, each ask the guard would have put to them passes and leaves a line in
`.agents/evals/actions.jsonl` marked `"standing": true`, with the reason it would have asked. It changes nothing for
a deny (an eFuse, a secret, a registry token), a commit or a push, `--no-verify`, the git hooks' path, a skill or
agent's scope, or the commands that record the person's own words (`approve`, `decline`, `signoff`, `accept`,
`taste`, `rate`). `V autonomy` prints the state; `V autonomy revoke` ends it. `finish` lists every line that passed
on it (HARNESS §2.7).

### Recording what was learned

Every lesson leaves the task as something that catches it next time: what the person saw on the glass, and what the
agent found out itself. Record each with `V finding "<what was seen or learned>" --route <route>`, adding `--source
agent` when the agent found it and, when a judge looked at that part, `--judge <judge> --caught yes|no`; a person's
lesson that no judge looked at, `--no-judge`. A judge that flagged something that was not a problem: `V dispute
<judge> "<what>"`. Then make the edit the route names, in the same change; one made before the lesson was recorded
is named with `--edit <file>` (AGENT_HARNESS §9.2).

| The lesson is | Route | Where it goes |
| --- | --- | --- |
| Checkable by a script or a test | `test` | A test case, or a check in `.agents/project.py` → `CHECKS` |
| Something a judge should have caught from the diff | `rubric` | A learned item in that judge's rubric |
| A command the guard let through or blocked wrongly | `guard` | A rule and a self-test case — `.agents/project.py` → `ASK_COMMANDS`, `LOGGED_COMMANDS` and `GUARD_CASES`, or the guard — with a near-miss that must pass |
| A step that misled, a trap in how a task is done | `skill` | That skill's Never or Traps, citing the doc § that holds the reason |
| Settled and true of the product or the code | `doc` | The owning doc: a rule, a Never, a trap, a Decision ([`docs-authoring-and-sync`](../docs-authoring-and-sync/SKILL.md)) |
| Seen once, not yet measured or explained | `open-item` | The owning doc's open items (the [`doc-writer`](../../agents/doc-writer.md)'s curate mode) |
| Only the glass will ever show it | `none` | The Verified block's "Judge on the target" |

- **A `rubric` lesson is a learned item in that judge's Learned table**, added in the change that records the finding:
  `L<n>`, the next free number, never reused; the date; what the person saw, in a few words and no secret; and what in
  a diff predicts it — a symbol, a value, a missing companion change the judge can quote, not the symptom. **Promote**
  it to a check once a script can find it; **fold** it into its R-item once the owning doc states the rule; **retire**
  it when the code it guarded is gone; after a false alarm, **narrow** its "Looks for" (AGENT_HARNESS §9.3).
- **An anti-pattern goes where the mistake would be made** — a product or code mistake in the doc that owns the
  topic, with the skill's one-line Never citing it; a workflow mistake in the skill; a command in the guard.
- **A failed approach is recorded at exit 3** with `V finding "<approach, why it failed>" --source agent --route
  doc|skill|open-item` — the task's most useful lesson, and the one the chat loses first.
- `V calibration` shows, per judge, what it caught, missed and raised in error; the findings only the person could
  see; the count per route.

### Quality and taste

Every judge scores its quality dimensions 0–4 against the anchors in `.agents/evals/anchors/<judge>/`, weighted by
`.agents/evals/weights.json` to 0–100; `finish` holds it to `QUALITY_BAR` (HARNESS §12).

| When | Run |
| --- | --- |
| Before asking the judges | `V selfcheck` — what a judge would flag on the changed files, from the fast proxies; exit 1 lists each |
| Just before briefing each judge | `V ask <judge>` — its files kept as it reads them; its `review` rests on them, and an edit made meanwhile shows in `V delta` |
| Before a judge scores — the judge runs it | `V proxies --judge <judge>` — the measured proxies; one the change made worse than at the base caps its dimension at 2, and one out of range there already is carried debt, reported and never a cap |
| A pass with polish left | `V review <judge> pass --nit "path:line[-line] words" …`; once fixed, `V nits-fixed <judge>` |
| A judge's files changed since its pass | `V delta <judge>` — give the judge that output; it reviews the delta and what it touches, keeps its earlier passes and says so |
| A judge returns its Score block | `V review <judge> <verdict> --score dim=n,… --note "dim: why; …"` |
| A judge named whose measured scope the change never touches | `V review <judge> <verdict> --out-of-scope --note "…"` — the verdict, no score, not held to the bar; refused unless its proxy shows the scope empty |
| The person says a look, a word or a flow is good or poor | `V taste "<their words>" --judge <j> --dimension <d> [--anchor <their image>] --good\|--poor` |
| `taste` prints PROMOTE — the second miss on a dimension | Write `L<n>` in the judge's Learned table (what in a diff predicts it, from the Taste rows), show the person, then `V decision "promote taste on <j> <d> to L<n>: <their words>"` |
| The person scores a file themselves | `V rate <file> --judge <j> --dimension <d> --score <0-4>` |
| The person sets how much a dimension counts | `V weight --judge <j> --dimension <d> --set <5-40> --words "<their words>"` |
| The person gives a judge its dimensions, or a new set | `V weight --judge <j> --define "dim=weight:Label; …" --words "<their words>"` — the weights sum to 100, each 5–40 |
| The person drops a judge's weights | `V weight --judge <j> --drop --words "<their words>"` — its reviews carry a verdict and no score |
| A score under the bar the person accepts | `V accept <judge> "<their words>"` — it carries to a later review of that judge scored the same or higher |
| A thin pass the person accepts — its judge scored all that applies, under 60 % of its weight, kept by `review` as `thin` | `V accept <judge> "<their words>"` — it holds for that review only; a pass recorded with no score is never accepted |
| A whole-product audit | `V audit <judge> --scores-file <file>` — kept in `.agents/evals/scores.jsonl`, with the trend |

### State

`.cache/harness/` (git-ignored): `task.json` — the task, runs, reviews, approvals and declines with each file's
hash, decisions, the target, the walks and the sign-offs, findings, kit logs, failures in a row; `autonomy.json` — the
person's standing yes and when it ends; `nudged` — the tree the stop reminder last asked about; `runs/<n>/` — each
check's log; `logs/` — the quiet wrapper's logs; `history/` — earlier tasks; `proxies/` — each judge's proxy
results, and `proxies/base/<commit>/` the screen audit at the base; `snapshots/` — the files each judge read at its
last review. Committed: `.agents/evals/` — the judgements log, `actions.jsonl` (each action the guard logged in place
of asking, the kit logs, the grants), the weights, the scores and the anchors. Read `V status` instead of searching
the chat for where the task stands.

## Checks

- [ ] (script) `V doctor` prints `doctor: OK`
- [ ] (script) `V run` exits 0 on the final tree
- [ ] Every judge `V run` named has a recorded pass on the final tree
- [ ] Every yes and no the person gave is recorded with `V approve`, `V decline` or `V signoff`, on the file they named
- [ ] Every change to a skill or an agent is logged with `V kitlog`
- [ ] Every finding the person reported, and every lesson the agent learned, is recorded and routed, and the edit its
  route names is in the change
- [ ] (script) `V finish` exits 0, and its Verified block is filled in

## Traps

- **A review is capped by a "stale baseline" on every growth metric** → the size baseline in
  `.cache/harness/proxies/baseline/` was saved at another commit than HEAD, so committed work would count as this
  change's growth → after each commit, `python3 .agents/skills/harness/scripts/code_proxies.py --save-baseline
  --build-dir build` from HEAD's build, before the next change touches the firmware (HARNESS §13).
- **`V finish`: "the tree changed after the last run"** → an edit after the last `V run`, even a doc fix → run again;
  "reviewed an older version of its files" → a file that judge reads changed since its pass, past comments and
  whitespace → the edits fixed its nits: `V nits-fixed <judge>`; else give that judge, only that one, `V delta
  <judge>`.
- **`V finish`: "a skill or an agent changed and the change is not logged", or "changed after it was logged"** → a
  skill or an agent changed with no `V kitlog`, or after the last one → log it as it is now, naming each changed
  file.
- **`V nits-fixed` refuses** → a hunk lies more than 3 lines from every nit, a file was added or removed, or the
  verdict was blocking → the judge re-reviews the delta; a blocking verdict only a new pass clears.
- **`V status`: "the file changed since the yes"** → the approved mock was redrawn → show the person the new file; the
  old yes does not cover it.
- **`V finish`: "came after the first run that built it"** → the mock was approved once the code was already built →
  the draft comes first: show it, take the yes, and rebuild from its values. Only runs whose gated files differ from
  what they held at `start` count, so a gated change an earlier task left uncommitted does not trip it. This holds the
  task's first draft; a later draft trips "came after its build" when no run after its yes built a change.
- **`V finish`: "the code changed after the person's yes"** → an edit to a screen after they approved it built, and
  its frames (`BUILT_FRAMES`) are not byte-identical to those at the yes, or no passing run drew them on this tree →
  `V run`; if the frames still differ, show them again (HARNESS §13).
- **`V finish`: "no sign-off from the person on the target"** → no walk passed on this code, and they have not
  judged it, or the code changed after → flash and walk it again, `V target … --walk`, and show them.
- **A fix reported as done is not in the files** → it was chained with `&&` after `V review <judge> blocking`, which
  exits 1, so the edit never ran → record the verdict as its own step, make each edit as its own
  step, and grep that it landed before saying it is fixed.
- **The guard blocks a command the task needs** → it is a rule from AGENTS.md → ask the person to run or approve it;
  never rephrase the command to get past it.
- **The action log holds a board action that never ran** → a sample command was piped through `guard.py` to learn its
  reason, and the hook logs what it passes → import the module and call `guard.decide(…)`, which writes no row; name
  the stray rows in a `V finding`, and leave them in the log.
- **A harness file was edited and the guard never asked** → a script built the path from parts, or a script kept in the repo
  wrote it — the guard follows `sed`/`perl` in place, a leading `cd`, and
  scripts, inline or a file kept outside the repo, that name the file in quotes and make a known write call, nothing
  else → edit `.agents/hooks/`, `project.py`, `harness/scripts/` and the other harness files with the editor's edit
  tool, so the guard asks the person.
- **`V run` names no checks** → nothing differs from `HEAD`, or only files no check covers → the change is committed
  or not saved, or needs its own check in `.agents/project.py`.
- **A project check fails with "not found"** → its program is not installed on this machine → install it, or ask the
  person; `V doctor` lists each check's program.

## Sources

| Topic | Where |
| --- | --- |
| Checks and judges by path, the hand-over gate, the person in the loop | [HARNESS §4, §5, §9](../../HARNESS.md#4-checks-and-judges-by-path) |
| The guard, what it logs, the standing yes, the hooks, the adapters, each agent's model | [HARNESS §2, §3, §7, §8](../../HARNESS.md#2-the-guard) |
| The loop's design: commands, exit codes, task state, the hand-over | [AGENT_HARNESS §10](../../AGENT_HARNESS.md#10-the-verify-loop) |
| Rubrics, learned items, routes, calibration | [AGENT_HARNESS §9](../../AGENT_HARNESS.md#9-rubrics-learnings-and-calibration) |
| Quality scores, anchors, weights, proxies, carried debt, the person's taste | [HARNESS §12](../../HARNESS.md#12-quality-taste-and-weights), [AGENT_HARNESS §24](../../AGENT_HARNESS.md#24-quality-scores-and-taste) |
| Reviews kept across comment and whitespace edits, nits, `nits-fixed`, `delta`, `selfcheck` | [HARNESS §13](../../HARNESS.md#13-what-a-review-rests-on), [AGENT_HARNESS §10.3](../../AGENT_HARNESS.md#103-task-state) |
| The person in the loop, approval before building | [AGENT_HARNESS §20](../../AGENT_HARNESS.md#20-human-in-the-loop) |
| Build, flash, walk, the Sticky's steps | [`build-run-test`](../build-run-test/SKILL.md) |
| Doc checks | [`docs-authoring-and-sync`](../docs-authoring-and-sync/SKILL.md) |
