# The agent kit

What the skills and agents in this folder are, what each one is for, and how they work together on a change — in
plain words, for the person who owns the repo and anyone new to it. [AGENTS.md](../AGENTS.md) is where a coding agent
starts: the rules every change follows and a one-line index of everything here. Each skill's `SKILL.md` and each
agent's file hold the full description an agent matches against; [HARNESS.md](HARNESS.md) holds how changes are
guarded, checked and judged. Where this page and one of them disagree, they win — fix this page.

## Skills and agents

- **A skill is knowledge and procedure for one kind of change** — a screen, a token, a doc, a commit. It is a folder in
  `skills/` with a `SKILL.md`: when to use it, its rules (Do and Never), its steps, its checks and its traps, plus
  `scripts/` and `references/` where it needs them. A skill is loaded into the agent's own session when the task
  matches its description; it does nothing on its own.
- **An agent is a focused role with its own session** — a file in `agents/` that names the skills it loads, the tools
  it may use, the model and effort it runs on, and what it returns. The main session hands it a task and gets back its
  report. Builders make things; reviewers judge a diff, read-only; runners operate the board.
- **Every skill and agent is `project`** — written for FolloUp on the reTerminal Sticky alone: the e-paper, held as
  a 480 × 800 portrait glass, and its refresh, GT911 touch, the UP, DOWN and OK keys, the buzzer. The person chose this on 2026-12-21; no web, iOS
  or Android guidance is kept. One skill is `portable` by their choice of 2026-12-23: `gemini-text`, whose folder
  works in any repo. What a scope means, and the check that holds it, is
  [AGENT_HARNESS §7.3](AGENT_HARNESS.md#73-the-harnesss-skills).
- **Some skills are typed, some are applied** — `/teach` and `/harness-help` are typed by the person; the rest load
  when a task matches their description.
- **A reviewer scores against its rubric** — a file in `rubrics/` (the `ui-designer`'s items travel in its
  skill, `references/rubric.md`; its file here holds what this project learned), one item per step of its review, plus
  items learned from what the person found on the glass. It opens its report with `Verdict: pass | blocking`.
- **Skills rest on standards, applied to this device** — WCAG, HCI's principles and laws, ESP-IDF's and LVGL's
  documentation, the Sticky's own measurements. A skill carries that knowledge in its `references/`, written for the
  Sticky, and cites FolloUp's docs as `DOC §n`.
- **One file holds the design** — [`DESIGN.md`](../DESIGN.md) at the repo root: FolloUp's principles and every token by
  role. The design skills and the `ui-designer` read it before any UI work, name its sections by what they hold, and
  the design check keeps it honest.
- **One file holds the project's facts** — [`project.py`](project.py): the checks, the judges' paths, the UI paths and
  the design gates, the secrets, the allowed hosts, the commands that ask and the ones that are logged. Every script
  reads it.
- **What is done without asking leaves a trace** — git's history for what it tracks, and
  [`evals/actions.jsonl`](evals/actions.jsonl) for the rest: a flash, an erase, a walk, a delete, an install. A kit
  edit is named by `verify.py kitlog` ([HARNESS §2.6](HARNESS.md#26-logged-with-no-approval)).

## How a change goes through the kit

```mermaid
flowchart TD
  ask[The person asks for a change] --> skill[The matching skills load]
  skill --> kind{Does it change what is seen?}
  kind -->|a screen, a component, motion, copy| draft[A mock at 480 × 800 in DESIGN.md's tokens, in the scratchpad]
  draft --> yes1{The person's yes, naming the mock}
  yes1 -->|a change| draft
  yes1 -->|yes| build[Build from the mock's values]
  kind -->|nothing visible| build2[Build]
  build --> run[verify.py run, then the reviewers the files call for]
  build2 --> run2[verify.py run, then the reviewers]
  run --> side{The person's yes on the host frame beside the mock}
  side -->|a change| draft
  side -->|yes| target[Flash the Sticky and walk it — logged, not asked]
  target --> signoff{A walk that passed, or the person's sign-off on the glass}
  signoff -->|a change| draft
  signoff -->|yes| finish[verify.py finish: the hand-over gate]
  run2 --> finish
  finish --> commit[Commit, when the person asks]
```

The gates, the checks per path and what `finish` refuses: [HARNESS.md](HARNESS.md) §4, §5 and §9.

## What lives where

| Folder | Holds |
| --- | --- |
| [`project.py`](project.py) | The project's facts every script reads |
| [`skills/`](skills/) | The 22 skills, each a `SKILL.md` with its `scripts/` and `references/` |
| [`agents/`](agents/) | The 9 agents, one prompt each |
| [`rubrics/`](rubrics/) | What each reviewer scores |
| [`hooks/`](hooks/) | The guard before every tool call, and the injection flag after reading outside content |
| [`githooks/`](githooks/) | The pre-commit hook; CI runs the same rules on every push |
| [`evals/`](evals/) | `judgements.jsonl` — what each reviewer caught, missed or flagged wrongly, read by `verify.py calibration`; `weights.json`, `anchors/` and `scores.jsonl` — each reviewer's quality dimensions, what a 0, 2 and 4 look like, and every score and taste ([HARNESS §12](HARNESS.md#12-quality-taste-and-weights)); `actions.jsonl` — what was done without asking |
| [`HARNESS.md`](HARNESS.md) | How agents are guarded, checked and judged here, and every point that needs the person |

`.claude/` links to `agents/` and `skills/`; `.codex/` names each agent for Codex.

## Skills

### Process — how any change is made, checked and handed over

| Skill | What it is for | Loaded by | Scope |
| --- | --- | --- | --- |
| [`harness`](skills/harness/SKILL.md) | The loop every change runs: `verify.py` picks the checks and reviewers, records the person's approvals, the target and a walk that signs off, names each kit edit (`kitlog`), and refuses a hand-over while anything is open; `kit_health.py` and `check_proxies.py` | Every session; the reviewers | `project` |
| [`build-run-test`](skills/build-run-test/SKILL.md) | Building, the host tests and their frames, flashing a Sticky and reading its boot, bench words, screenshots of the glass, a fresh clone | `bench-runner`, `ui-designer`, `sticky-hardware` | `project` |
| [`launchpad-dist`](skills/launchpad-dist/SKILL.md) | A release for flashing from the browser: the reTerminal Sticky's one image (V1.0 and V2.0) into `dist/` for esptool-js, as three parts at `flasher_args.json`'s offsets, so NVS is kept, and the one merged file Seeed's form takes; a new version of ALXV Labs' FolloUp entry on Seeed's Sticky Playground, submitted by the person with the website's form; `make_dist.py` and its `--merged`, `--check` and `--test` | — (loaded by task) | `project` |
| [`docs-authoring-and-sync`](skills/docs-authoring-and-sync/SKILL.md) | Creating docs, writing them and keeping them true to the code: the documentation guidelines (`references/guidelines.md`), a template per doc type, the scaffolder (`new_doc.py`) and the doc checks | `doc-writer`, `doc-reviewer` | `project` |
| [`commit-message`](skills/commit-message/SKILL.md) | The repo's commit format, and stating honestly what was verified | — (loaded by task) | `project` |
| [`principles`](skills/principles/SKILL.md) | The working principles — prove it on the real thing, fix the root cause, small steps, ask only what only the person can answer — and the blast radius of a change (`references/blast-radius.md`) | `code-reviewer`, `app-reviewer`, the main session | `project` |
| [`teach`](skills/teach/SKILL.md) | `/teach`: how something works and why, from the code and the record, with diagrams built up a part at a time; changes nothing | — (typed by the person) | `project` |
| [`harness-help`](skills/harness-help/SKILL.md) | `/harness-help`: which skill or agent fits, what's next on the task, why the guard asked, how to set up | — (typed by the person) | `project` |

### Design

| Skill | What it is for | Loaded by | Scope |
| --- | --- | --- | --- |
| [`ui-designer`](skills/ui-designer/SKILL.md) | **Read first for any UI work.** The three gates — a mock at 480 × 800 in the four levels, the host build's frame beside it, the glass — each yes recorded against its file, and the review of a UI change | `ui-designer` | `project` |
| [`accessibility`](skills/accessibility/SKILL.md) | The WCAG 2.2 AA floors on the Sticky: contrast against what the refresh paints (`contrast.py`), the size floor, targets under a finger, focus by the three keys, a key path for every touch, a full refresh's flash, status heard; the pattern check (`a11y_check.py`) | `ui-designer`, `ux-designer` | `project` |
| [`design-system`](skills/design-system/SKILL.md) | DESIGN.md — principles, tokens by role, the four levels and dither, components, the token header; its layout rules (`references/layout-rules.md`, `layout.md`) and typography rules (`references/typography-rules.md`, `typography.md`); the design, token, layout and typography checks | `ui-designer` | `project` |
| [`motion`](skills/motion/SKILL.md) | Change on e-paper: nothing animates, the refresh as the motion — partial and full, the presets, ghosting and clean-up — the press look, waits, the refresh budget; the motion check (`motion_check.py`) | `ui-designer` | `project` |
| [`input-and-feedback`](skills/input-and-feedback/SKILL.md) | GT911 touch through LVGL, the swipe and paging, the UP, DOWN and OK keys and the ring, hold OK; the buzzer's notes and the press look as feedback (`references/feedback.md`); the input spec and the walk by `key` words; the input check (`input_check.py`) | `ui-designer` | `project` |
| [`ux-designer`](skills/ux-designer/SKILL.md) | How an experience works on a device glanced at on a desk: people, tasks, flows, structure, states and errors, from HCI's principles and laws; research and evaluation methods; the UX brief the person approves before a new flow's mock | `ux-designer`, `ui-designer` | `project` |
| [`ux-content`](skills/ux-content/SKILL.md) | The words on the Sticky: DESIGN.md's voice and word list, the four tests, the pattern for each element, the room a label has, accessible content with no screen reader; the string check (`ux_lint.py`) | `ux-designer`, `ui-designer` | `project` |
| [`show-me`](skills/show-me/SKILL.md) | Every picture, at the lowest fidelity that answers the question: a diagram, a sketch beside the real frames on disk, or a mock at 480 × 800 in the four levels with a values file. A picture approves nothing; the gates decide which mock needs a yes | `ui-designer`, `ux-designer`, the main session, the person on demand | `project` |

### Firmware

| Skill | What it is for | Loaded by | Scope |
| --- | --- | --- | --- |
| [`sticky-hardware`](skills/sticky-hardware/SKILL.md) | The reTerminal Sticky's hardware rules condensed from [STICKY_HARDWARE_SPECS](../docs/STICKY_HARDWARE_SPECS.md): its Never list, bring-up order, one image for the SSD1677 (V1.0) and SSD2677 (V2.0), the shared SPI bus, the power latch, sleep and power-off, the fuel gauge; the pin and shared-bus check (`sticky_check.py`) | `sticky-hardware`, `bench-runner` | `project` |
| [`render-perf`](skills/render-perf/SKILL.md) | What keeps a frame cheap and memory in budget, adapted from Byte 90's render and performance guardrails (`references/render_perf.md`): a refresh's stages, draw only what changed, work stopped on exit, no blend, libm or divide per pixel, PSRAM placement by APP_ARCHITECTURE §11, the stress walk on the device (`tests/bench/stress_walk.py`); the render check (`render_checks.py`) | `sticky-hardware`, `app-reviewer`, `bench-runner` | `project` |
| [`esp-idf-app`](skills/esp-idf-app/SKILL.md) | The firmware's shape from the hardware spec: `main`, `app_shell`, `app_hooks`, the board, LVGL; adding a feature; the layering check (`esp_idf.py`); the lifecycle rules (`references/lifecycle-rules.md`) — start and stop through the router, claims on the shared bus, tasks, ISRs and LVGL's threading rule | `app-reviewer`, `sticky-hardware` | `project` |
| [`gemini-text`](skills/gemini-text/SKILL.md) | Turning a clip into words and many transcripts into one summary through Gemini's REST API: the key check, generateContent, countTokens, the resumable upload, one request a task, the hand-off to LVGL's task, the token budget, split and rollup, the card's copy, the key's copies (`references/text.md`, `GEMINI_TEXT`); no scripts | — (loaded by task) | `portable` |
| [`wake-word`](skills/wake-word/SKILL.md) | "Hey Sticky": the microWakeWord model, the trigger, the listener on `microphone_service`'s one claim, LVGL's task as the trigger's owner, the open-source model in `components/wake_word/model/`, built into every image, the bench word `wake`, and the stress walk with macOS's voices that tunes and judges every model and cutoff (`references/wake-word.md`, `WAKE_WORD`; `tests/bench/wake_walk.py`); the no-model check (`checks.sh`) | — (loaded by task) | `project` |
| [`secrets-handling`](skills/secrets-handling/SKILL.md) | The Sticky's secrets — Wi-Fi credentials and the Gemini key in NVS, encryption and secure boot as the person's decision, bench and CI credentials, after a leak; the secret scan (`secret_scan.py`, counts only) | `code-reviewer` | `project` |

## Agents

### Builders — they make things, drafting for the person's yes first

| Agent | What it is for | Modes | Model / effort | Scope |
| --- | --- | --- | --- | --- |
| [`ui-designer`](agents/ui-designer.md) | Screens, components, styles and the press look through the three gates, from DESIGN.md, accessibility first | mock, build, review | sonnet / high | `project` |
| [`ux-designer`](agents/ux-designer.md) | How an experience works and what it says: a UX brief, a research plan, the words for a screen, and the review of every UI change's experience (X1–X14) and words (C1–C6) | frame, research, write, rewrite, review | sonnet / high | `project` |
| [`doc-writer`](agents/doc-writer.md) | Docs in `docs/` from verified facts and the person's answers, and the open items new results answer, proposed for closing | outline, write, rewrite, curate | sonnet / medium | `project` |
| [`sticky-hardware`](agents/sticky-hardware.md) | The board: drivers built to the spec, every board change judged, a board diagnosed, the spec kept true | build, review, diagnose, spec | sonnet / high | `project` |

### Reviewers — read-only; each scores a diff against its rubric and returns a verdict

`verify.py run` names the ones a change's files call for ([HARNESS.md](HARNESS.md) §4).

| Agent | What it reviews | Model / effort | Scope |
| --- | --- | --- | --- |
| [`code-reviewer`](agents/code-reviewer.md) | The code: correctness, the project's rules, coupled changes, what must never ship, docs in the same change | sonnet / high | `project` |
| [`app-reviewer`](agents/app-reviewer.md) | `main/`, the shell, the hooks, the router and features, the bench build's `hw_test` among them: layering E1–E5, lifecycle, claims, LVGL threading | sonnet / high | `project` |
| [`doc-reviewer`](agents/doc-reviewer.md) | The docs: form against the guidelines, truth against the code | sonnet / medium | `project` |
| [`harness-reviewer`](agents/harness-reviewer.md) | The kit: every agent and skill listed, every judge wired, every lesson, yes and weight recorded | sonnet / medium | `project` |
| [`ui-designer`](agents/ui-designer.md) | UI and DESIGN.md, in review mode: the gates, accessibility, principles, tokens, components | sonnet / high | `project` |
| [`ux-designer`](agents/ux-designer.md) | The experience and the words of a UI change, in review mode | sonnet / high | `project` |
| [`sticky-hardware`](agents/sticky-hardware.md) | The board, its drivers, the bench build's hardware test (`components/hw_test`), the spec, `sdkconfig.defaults` and `sdkconfig.bench`, in review mode | sonnet / high | `project` |

### Runners — they operate the board

| Agent | What it is for | Model / effort | Scope |
| --- | --- | --- | --- |
| [`bench-runner`](agents/bench-runner.md) | Flashes a reTerminal Sticky, checks its boot, drives it by bench words and keys, times the refresh and takes the glass's frame, with the bench scripts in `tests/bench/`; a walk that passes stands for the sign-off | sonnet / medium | `project` |

Why each runs on the model it does: [HARNESS.md](HARNESS.md) §8.

## Keeping this page true

- **It follows the kit** — a skill or an agent added, renamed or removed changes its row here in the same change.
- **It says what each is for and holds no rule** — a rule lives once, in the skill, the agent, a rubric, the harness or
  a doc, and this page links to it.
- **"Loaded by" follows each agent's "Load first" list**; a skill no agent loads is still loaded by any session whose
  task matches its description.
