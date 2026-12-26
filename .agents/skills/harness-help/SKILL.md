---
name: harness-help
description: Answers questions about FolloUp's agent harness and hands back a prompt to send — which of its 20 skills or 9 agents fits a task on the reTerminal Sticky's firmware, how the verify loop works and what comes next on the current task, why the guard denied, asked or only logged a call (board writes, repo deletes, kit edits and installs pass with a line in .agents/evals/actions.jsonl; commits and pushes ask; an eFuse burn is denied), how a bench walk that passes with a clean boot stands for the sign-off, how to set up a fresh clone, how to steer with a principle's name, how to add a skill or an agent, and what to do when a run went wrong (exit 3, a refused hand-over, a skill that did not load, the stop reminder). Reads the repo's state first — the git hooks path, the specs in docs/, verify.py status — and mentions it only where it changes the answer; links the file each answer came from; never starts the work. Use when the person asks "which skill do I use for…", "how do I…", "what's next?", "why was this blocked?", "how do I set this up?", "what can this harness do?", or types /harness-help.
disable-model-invocation: true
metadata:
  scope: project
---

# Harness help

Answers the person's question about FolloUp's harness, hands them a prompt they can send, and links the file the answer
came from. For a help question it does not start the work: the person asked how, and a run spends real time and
tokens, so they send the prompt. A message that asks for work — "add a Notes filter" — is not a help question: do the
work under [`harness`](../harness/SKILL.md), and say once that `/harness-help` answers questions about the kit.

This page is a map to the files that hold the answers: [AGENTS.md](../../../AGENTS.md) (the rules and the index),
[.agents/README.md](../../README.md) (the kit in plain words), [HARNESS](../../HARNESS.md) (the guard, the checks, the
gate) and [AGENT_HARNESS](../../AGENT_HARNESS.md) (how a harness works). Read the file an answer routes to before
quoting it; where it and this page disagree, it wins — fix this page.

## When to use

- "Which skill or agent do I use for…?"
- "How do I…?" — set up, start a task, approve a mock, flash a Sticky, sign off, commit, add a skill.
- "What's next?" or "where does my task stand?"
- "Why did the guard block this?", "why did it not ask?" or "why won't it hand over?"
- "What can this harness do?" — an overview for someone new.

## Rules

### Do

1. **Infer the need from the message and the conversation**; if it is still unclear, ask one multiple-choice question
   — get set up, start a task, pick a skill or agent, fix a run that went wrong, change the kit — and answer only the
   part they pick.
2. **Read the state that changes the answer, and mention it only when it does** (State, below).
3. **Lead with the answer**, then at most one example prompt in a code block, then the link to the file it came from.
4. **Read the file you route to before quoting it** — skills, agents and docs own the details.
5. **Make every file, doc section and URL a link the person can click**
   ([AGENT_HARNESS §10.4](../../AGENT_HARNESS.md#104-the-hand-over)).
6. **Keep it short** unless the person asked for the whole map.

### Never

- **Start the work a help question asks about** — hand over the prompt instead.
- **Run anything that writes state** — of `verify.py`, only `status`; `doctor` only when the person asks for it.
- **Tell the person to work round the guard** — a deny or an ask is a rule from AGENTS.md; they approve it or run it
  themselves ([HARNESS §2](../../HARNESS.md#2-the-guard)).
- **Offer to burn an eFuse, or to ask the person for one** — it is denied even with a yes, and never asked for.
- **Answer from this page alone when the file it routes to says otherwise.**

## Procedure

### State

Read only what the question needs; each line is read-only.

| Read | Command | Changes the answer when |
| --- | --- | --- |
| The git hooks | `git config core.hooksPath` | Not `.agents/githooks` — the pre-commit hook is not wired; the person runs `git config core.hooksPath .agents/githooks` once |
| The specs | `ls docs/` | A doc the answer leans on is missing — the hardware spec, the waveforms, the tokens, the screens |
| The task | `python3 .agents/skills/harness/scripts/verify.py status` | A task is open — what it waits on: a run, a judge, the person's yes, the board, a sign-off or a passed walk |
| A board | `ls /dev/cu.wchusbserial*` | No Sticky on USB — a change that needs the board waits for one, or the person installs WCH's CH34x driver |

### Get set up

1. Install ESP-IDF 6.1.1 with `eim` — it passes without a yes and leaves a line in `.agents/evals/actions.jsonl`.
2. Wire the git hooks once: `git config core.hooksPath .agents/githooks`.
3. Check the wiring: `python3 .agents/skills/harness/scripts/verify.py doctor`.
4. Build and run the host tests from a fresh clone ([`build-run-test`](../build-run-test/SKILL.md)).
5. Plug in a Sticky — a V1.0 (SSD1677) or a V2.0 (SSD2677) on its CH343P — and start a real task with its goal and how
   to tell it is done.

### Start a task

Every change runs through [`harness`](../harness/SKILL.md): `start`, a draft and the person's yes for anything they
must like, the edit, `run`, the judges it names, the board, the sign-off, `finish`. A good prompt states the goal, how
to tell it is done, and the proof to show; it does not list skills — the agent loads them by the task.

### What the guard does

The guard runs before every tool call and answers deny, ask, log or nothing
([HARNESS §2](../../HARNESS.md#2-the-guard); the person's decision of 2026-12-21).

| Answer | For | What the person sees |
| --- | --- | --- |
| **Denied**, even with a yes | Reading a credential or a secret file; burning or protecting an eFuse; printing a registry token; an OTP-programming command to a display controller | A refusal; the person runs it themselves, if ever |
| **Asks** | A commit, a push, `--no-verify`, discarding changes; a fetch from a host off the allow-list or any upload; publishing | A prompt; their yes lets it through |
| **Logged**, no yes ([HARNESS §2.6](../../HARNESS.md#26-logged-with-no-approval)) | Writing the board — flashing, erasing, a write below the app, resetting, walking it with the bench scripts; deleting repo files; writing generated files; editing the skills and agents; installing ESP-IDF or its tools | Nothing; a line in `.agents/evals/actions.jsonl`, committed with the next change, or git's own history |
| **Allowed** | Reading, building, testing, running the host tests | Nothing |

- **A walk by the bench scripts that passes with a clean boot stands for the person's sign-off** — the
  [`bench-runner`](../../agents/bench-runner.md) records it; what only a person at the glass can judge (a ghost, the
  ink's contrast, the press's feel) still goes to them.
- **A kit edit is logged by file** — `verify.py kitlog "<file: what it now does; …>"` before `finish`.
- **The answers stack** — a logged action beside a push still asks, and beside a credential is still denied.

### Pick a skill or an agent

The skills load by their description; name one only to insist on it. The full index is
[AGENTS.md → Skills](../../../AGENTS.md#skills) and [→ Agents](../../../AGENTS.md#agents).

| The person wants to | Skill or agent |
| --- | --- |
| Run any change through the loop — checks, judges, approvals, the board, the hand-over | [`harness`](../harness/SKILL.md) |
| Decide how a new flow, feature or screen works | [`ux-designer`](../ux-designer/SKILL.md) skill and the [`ux-designer`](../../agents/ux-designer.md) agent's frame mode — the UX brief, before the mock |
| Design, build or review a screen or widget on the glass | [`ui-designer`](../ui-designer/SKILL.md) skill and [agent](../../agents/ui-designer.md) — the three gates |
| Write the words on a screen — a label, a toast, an empty state | [`ux-content`](../ux-content/SKILL.md), the [`ux-designer`](../../agents/ux-designer.md) agent's write and rewrite modes |
| Draw a diagram, a sketch or a mock at 480 × 800 | [`show-me`](../show-me/SKILL.md) |
| Decide or change a token in DESIGN.md, lay out a screen, set type | [`design-system`](../design-system/SKILL.md) — its [layout](../design-system/references/layout-rules.md) and [typography](../design-system/references/typography-rules.md) rules |
| Meet the accessibility floors — contrast on both refreshes, focus, target size, alternatives to a swipe | [`accessibility`](../accessibility/SKILL.md) |
| Decide what a refresh shows in place of motion | [`motion`](../motion/SKILL.md) |
| Change the frame path, a buffer, a task or its stack; chase a refresh that grew, a leak or a short stack; run the stress walk | [`render-perf`](../render-perf/SKILL.md) |
| Specify touch, a swipe, the UP, DOWN and OK keys, the press look or a buzzer sound | [`input-and-feedback`](../input-and-feedback/SKILL.md) |
| Add a feature or a screen's route, a task, an ISR, or a claim on the shared SPI bus or the buzzer | [`esp-idf-app`](../esp-idf-app/SKILL.md) → [lifecycle rules](../esp-idf-app/references/lifecycle-rules.md); reviewed by the [`app-reviewer`](../../agents/app-reviewer.md) |
| Write, review or debug board code — bring-up, a pin, a driver, the e-paper refresh on either controller, sleep, power, a symptom in the spec's traps | [`sticky-hardware`](../sticky-hardware/SKILL.md) skill and the [`sticky-hardware`](../../agents/sticky-hardware.md) agent |
| Build, run the host tests, set up a fresh clone | [`build-run-test`](../build-run-test/SKILL.md) |
| Flash a Sticky, check its boot, walk a screen, time the refresh, take a frame of the glass | The [`bench-runner`](../../agents/bench-runner.md), with [`build-run-test`](../build-run-test/SKILL.md)'s bench scripts |
| Package a release for flashing from the browser, or a new Sticky Playground version | [`launchpad-dist`](../launchpad-dist/SKILL.md) |
| Transcribe a clip or summarize transcripts through Gemini — the key check, the requests, the token budget | [`gemini-text`](../gemini-text/SKILL.md) |
| Change "Hey Sticky" — the model, the listener, when it listens — or stress-test and tune the wake word's cutoff | [`wake-word`](../wake-word/SKILL.md) |
| Handle a Wi-Fi password or another secret in the firmware | [`secrets-handling`](../secrets-handling/SKILL.md) |
| Understand how something works and why | [`teach`](../teach/SKILL.md) — type `/teach` |
| Know what a change could break beyond its diff | [`principles`](../principles/SKILL.md) → [blast radius](../principles/references/blast-radius.md) |
| Steer the work with a rule — "apply prove it works" | [`principles`](../principles/SKILL.md) |
| Write or fix a doc | [`docs-authoring-and-sync`](../docs-authoring-and-sync/SKILL.md), the [`doc-writer`](../../agents/doc-writer.md) |
| Find the answers to the docs' open items | The [`doc-writer`](../../agents/doc-writer.md)'s curate mode |
| Review a code diff | The [`code-reviewer`](../../agents/code-reviewer.md); the [`app-reviewer`](../../agents/app-reviewer.md) for `main/`, the shell, a feature, a task or a claim on shared hardware |
| Check the docs against the guidelines and the code | The [`doc-reviewer`](../../agents/doc-reviewer.md) |
| Commit | [`commit-message`](../commit-message/SKILL.md) — only when the person asks |
| Check the harness's health — drift, a rule not followed, a lesson or eval not recorded — or list the agents, skills and judges | The [`harness-reviewer`](../../agents/harness-reviewer.md), or [`kit_health.py`](../harness/scripts/kit_health.py) `--all` or `--ledger` |
| Ask about the harness | `harness-help` — this page |

Close calls:

- **`ux-designer` decides how it works; `ui-designer` decides how it looks** and builds it.
- **`sticky-hardware` holds the board; `esp-idf-app` holds the firmware's shape** — a driver is the first, a feature's
  start and stop the second.
- **`teach` explains; the `principles` skill's blast radius hunts breakage outside the diff; the `code-reviewer` scores
  the diff** against FolloUp's rules.
- **`verify.py finding` is a lesson to route; `decision` is the person's word on this task; `dispute` is a judge's
  false alarm** ([`harness`](../harness/SKILL.md)).
- **The design skills hold their field's principles; [`principles`](../principles/SKILL.md) holds the work's** —
  proof, shape, sequencing, when to ask.

### Fix a run that went wrong

| Symptom | What it means, and what to do |
| --- | --- |
| The guard denied a call | Denied even with a yes — a secret or an eFuse; the person runs it themselves, if ever ([HARNESS §2](../../HARNESS.md#2-the-guard)) |
| The guard asked | A commit, a push, a fetch off the allow-list or a publish; approve it, or run it yourself — never reworded |
| The guard did not ask before a flash or a delete | Expected: board writes, repo deletes, kit edits and installs are logged in `.agents/evals/actions.jsonl`, not asked ([HARNESS §2.6](../../HARNESS.md#26-logged-with-no-approval)) |
| `verify.py run` exited 3 | Three failed builds or tests in a row: the plan is wrong; the agent reports the shared premise and the failures, and you choose the next approach ([`harness`](../harness/SKILL.md)) |
| `finish` exits 1 | Something is open; it lists what — a judge, a yes, the board, a lesson, a kit log ([HARNESS §5](../../HARNESS.md#5-the-hand-over-gate)) |
| "the file changed since the yes" | The approved mock was redrawn; look at the new one and say yes again ([`harness`](../harness/SKILL.md) Traps) |
| "came after the first run that built it" | The mock was approved after the code was built; the draft comes first ([`ui-designer`](../ui-designer/SKILL.md)) |
| The walk passed but something looks wrong on the glass | The walk stands for the sign-off on what a script can see; tell the agent what you saw — it goes to `verify.py finding` |
| The stop reminder asks about unrun changes | Edits no run has seen; the agent runs `verify.py run` or says why not ([HARNESS §10](../../HARNESS.md#10-the-stop-reminder)) |
| A skill did not load | Its description did not match the request; name the skill, or tune its description ([AGENT_HARNESS §7.1](../../AGENT_HARNESS.md#71-format)) |
| The reply claims success from a green build | Ask for the real result — "apply prove it works" ([`principles`](../principles/SKILL.md)) |

### Change the kit

- **A new skill or agent** — the agent asks whether it is `portable` or `project` first, and the guard holds the file
  until it carries `metadata: scope:` ([AGENT_HARNESS §7.3](../../AGENT_HARNESS.md#73-the-harnesss-skills)). Every
  skill and agent here is `project`, specialised to the Sticky's e-ink, but `gemini-text`, which is `portable`.
- **A lesson** — `verify.py finding --route …` turns it into a check, a rubric item, a guard rule, a skill line or a doc
  rule ([AGENT_HARNESS §9.2](../../AGENT_HARNESS.md#92-recording-what-was-learned)).
- **The project's own facts** — the checks, judges, UI paths, gates and the guard's logged and asked commands live in
  [project.py](../../project.py).

### Prompts worth copying

Swap in the real names; informal wording works.

- New screen: `add a <screen> where people can <task>. start with the UX brief, then a mock at 480 x 800 for my yes.`
- Bug: `<symptom> on <screen> on the <V1.0|V2.0>. reproduce it first, then fix the cause and walk it on the board.`
- Refresh: `time the partial refresh on both boards from the refresh log and explain the number.`
- Understand: `/teach how the refresh policy decides a full refresh, and why.`
- Risk: `what could this change break outside the diff? prove the one fact it's safe because of.`
- Steer: `apply prove it works. show me the frame from the glass, not the build log.`
- Status: `where does my task stand, and what's waiting on me?`

## Checks

No script reads a help answer; these are read.

- [ ] The answer leads, with at most one prompt and the link to its source (Do 3)
- [ ] Any state mentioned changes the answer (Do 2)
- [ ] Nothing was started or written (Never)

## Traps

- **"How do I add a screen?" turned into a screen** → a help question read as work → answer and hand over the prompt.
- **A setup answer that skips the hooks** → the hooks path never read → read the state first (Do 2).
- **"Should I approve the flash?"** → the guard no longer asks for board writes → say it is logged, and where.
- **An answer that contradicts AGENTS.md** → this page drifted → the file wins; fix this page (Do 4).

## Sources

| Topic | Where |
| --- | --- |
| The rules and the index | [AGENTS.md](../../../AGENTS.md) |
| The kit in plain words | [.agents/README.md](../../README.md) |
| The guard, the checks, the gate | [HARNESS](../../HARNESS.md) |
| How a harness works | [AGENT_HARNESS](../../AGENT_HARNESS.md) |
| A help skill that routes and hands back a prompt | pstack's `poteto-help` skill, a Cursor plugin by Lauren Tan (MIT licence), rewritten for this kit |
