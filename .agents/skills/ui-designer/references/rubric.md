# UI Review Rubric

How a review of a UI change to FolloUp is scored — by the `ui-designer` agent in review mode, or anyone following the
`ui-designer` skill's review. It holds the verdict, the evidence each result needs, and one item per rule the review
checks. The screens are drawn on the reTerminal Sticky's 480 × 800 portrait e-paper glass on both refreshes, driven by
UP, DOWN, OK and GT911 touch. People read it to know what a UI review will pass or block; coding agents read it before they score one.

**Where it lives.** In the `ui-designer` skill, beside the gates it checks — [its SKILL.md](../SKILL.md) and
[gates.md](gates.md) (DESIGN_GATES). The items cite the rules of the skills the review applies by name: `ui-designer`,
`accessibility`, `design-system` (its layout and typography rules included), `motion`, `input-and-feedback`,
`ux-content`. Items learned from what the person found on the glass live in the Learned table of
`.agents/rubrics/ui-designer.md`, and a review scores them too.

**Stability.** This rubric is cited as `UI_REVIEW_RUBRIC §n`, and an item by its number, `R1`–`R20`. A number never
changes; a new item takes the next free number.

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [Verdict](#1-verdict) | When a review blocks, when it passes, what never blocks |
| 2 | [Evidence](#2-evidence) | What each result must show |
| 3 | [Items](#3-items) | R1–R20, each with the rule it rests on and the review step that scores it |
| 4 | [The report](#4-the-report) | The shape a review returns |
| 5 | [Quality](#5-quality) | The score beside the verdict: dimensions, anchors, proxies, the Score block |
| 6 | [The screen audit](#6-the-screen-audit) | How screen_audit.py draws every screen on the host and measures it for the `ui-designer` and `ux-designer` scores |

---

## 1. Verdict

**A review blocks when an item fails on an added or changed line, or the build skipped a gate; otherwise it passes.**

- **blocking** — an item fails on an added or changed line against a skill's rule or DESIGN.md, or the build skipped a
  gate. A gate is skipped when a screen or component changed with no draft approved by name before the code that built
  it, or with no yes on the built frame beside it — and no recorded "no visible change" or "design given".
- **pass** — every item passes, is n/a or unsure; should-fix findings and notes block nothing. A pass never covers what
  only the glass shows: it stays on the "Judge on the glass" list.
- **The person's recorded decisions are settled** — a decision in `verify.py status`. The review notes it and never
  blocks on it. A line marked `token-exception` with its subsection in DESIGN → Exceptions is not a finding.

## 2. Evidence

**A result without evidence counts as unsure.**

| Result | Shows |
| --- | --- |
| fail | The file and line, the line quoted, and the rule (the skill's Do or Never, or the DESIGN.md section) |
| pass | What was read or run: the files and lines checked, the record of yeses, the command and its hits on changed lines, the host frame read |
| unsure | What could not be settled, and what would settle it: the host frame, the glass of a V1.0 or a V2.0, the person |
| n/a | Why the item does not touch this change |

## 3. Items

**One item per rule the review checks; the step column is the `ui-designer` skill's review step that scores it.**

The record of yeses is `verify.py status` (DESIGN_GATES §3).

| Item | Looks for | Review step |
| --- | --- | --- |
| R1 | Gate 1, the draft: the record shows the person's yes on a draft file unchanged since, given before the code that built the change — or a "design given" or "no visible change"; a request, silence or a reviewer's pass is never the yes; for a screen or component with no precedent, the person's pick among two or three options recorded before that draft, and the pick never taken as the yes (ui-designer Do 2, Do 13, Never); the draft is 480 × 800 in both its partial and its full form, and carries the spacing overlays on a copy beside the clean frame — margins yellow or orange, padding green, each band labelled in px (Do 15) — and a draft without them fails | 2 |
| R2 | Built from the draft's values: the components, tokens and focus order in `<screen>_mock<n>.md` equal the code; a layout that differs came back as a new draft and a new yes (ui-designer Do 5); nothing built that the draft did not draw (Never); the built sheet carries the same spacing overlays, and a sheet without them fails (Do 15) | 2 |
| R3 | Gate 2, the built frame: a yes on the side-by-side of the host frame (`build/host/**`) and the draft, the code unchanged since, or the same frames drawn by a passing `host` run on the tree as it is (ui-designer Do 6; HARNESS §13) | 2 |
| R4 | The script checks: the design check (DESIGN.md's pairs and tokens) at 0, and no hit from the token, accessibility, layout, typography, motion, input and string checks or the `host` tests on an added or changed line (ui-designer review step 1; design-system Checks) | 1 |
| R5 | Contrast: text 4.5:1 and non-text 3:1 against what the glass paints on both refreshes — a grey solid through each refresh, a dither as its average — with `contrast.py --refresh partial` and `full`; only a disabled control, decoration and a logotype exempt; words only black on white, white on black, or black on the light dither or `chrome` with the keyline (accessibility Do 1–3, Never) | 2 |
| R6 | Focus and input: every action reachable by UP, DOWN and OK alone, focus in reading order and always visible, no trap; the keys work without sight, grasping, force or two at once; and the focus model holds — the position apart from the ring, no ring from a touch, the first press only rings, the next step from the last place, the page turned to a focused stop with the ring's reach in view, the ring outside the control apart from the chosen inversion, each key one job on every screen (accessibility Do 4–5, Do 25–27, Do 29–30, Do 32) | 2 |
| R7 | Names and states in words: every control that carries meaning has a visible word, or a glyph in DESIGN → Exceptions' closed set; every screen a `headline` no other screen shares; with no screen reader, names, states and outcomes carried on the glass and in the buzzer's sounds; no key legend or instruction on any screen but Welcome (accessibility Do 6, 11, 12, 24, 35) | 2 |
| R8 | Grey never the only signal, and text and change sized for the glass: nothing under `caption`, 26 px, words people read wrapped, and the large-text mode's room kept; nothing animates — the end state carries the change in one refresh, a self-update no faster than every 5 s, a wait in still words — so there is no reduced-motion setting to honour; every touch target 64 px; the charge LED's state said on the glass too (accessibility Do 7–10, Do 34) | 2 |
| R9 | Tokens: every value one of DESIGN.md's tokens, roles at the call site, no literal, every state its token, a grey on a UI element as its dither through `ui::Fill`, exceptions registered under DESIGN → Exceptions; every type role a Bitcount size compiled at one bit a pixel with the glyphs its strings use (design-system Do 2–3, Do 7, Do 10, Do 18) | 2 |
| R10 | Components: a widget from `components/widgets` reused; a one-off moved into the kit on its second caller; each control chosen by what it does — a destructive action asks first in a dialog that opens on Cancel, never a list row (design-system Do 12, Do 19; ui-designer Do 8) | 2 |
| R11 | DESIGN.md in the same change: a new token decided there first, then STICKY_DESIGN_TOKENS and the header; a new pair in its contrast pairs; a new component in DESIGN → Components; an exception under DESIGN → Exceptions (design-system Do 4, Do 6, Do 10) | 2 |
| R12 | Gate 3, the glass: the bench-runner's evidence for each changed screen — the flash, `boot_check.py` exiting 0, the key walk by `console_word.py`, `screenshot.py`'s frame of the glass — on a V1.0 and a V2.0 where the change reaches both; what only the glass shows handed to the person and never claimed from code; the sign-off, or the passing walk that stands for it, in the record — unsure while the review runs before it (ui-designer Gate 3) | 4 |
| R13 | Principles: the change follows DESIGN.md's principles in their order — accessible by default, black and white first, still and changed sparingly, glanceable and calm, one system, concentric corners; a principle broken on purpose is the person's recorded decision (ui-designer Do 1; design-system Do 1) | 2 |
| R14 | A key path for every touch: every swipe and drag reaches the same result by UP, DOWN and OK — a page turned by DOWN as a swipe turns it, a slider opened by OK and stepped; a tap acts on the lift over the control, and slide-off cancels; holding OK or pressing it twice has an untimed path or is the person's recorded decision (accessibility Do 13–14, Do 36; input-and-feedback Do and Never). Hover does not apply: the GT911 has none (accessibility Do 15, Do 16) | 2 |
| R15 | Hidden content, overlays and status: hidden things out of the group; an overlay takes focus in, closes by Cancel and returns focus to its opener, with the ring if it wore one; a value control one stop opened and closed by OK; a change that appears without moving focus said in the status line or a toast with its sound; nothing timed to leave but a toast's outcome after 5 s, a password's last character and a hands-free recording's save sheet, which saves as Note 5 s after it shows or the last press or touch; an error in words with what to do next, an entry checked when committed; the one portrait orientation; no ring on arrival; only controls and pages of facts as stops; a toast that takes no focus (accessibility Do 17–22, Do 28, Do 31, Do 33) | 2 |
| R16 | Change on the glass: nothing animates — every motion token a step, no `LV_ANIM_ON`, no scroll on focus, no spinner, fade or blinking caret; one change in one refresh, over the smallest area; a pressed look on a touch only, never OK's; a refresh never dropped and input kept during one; the full refreshes only where DESIGN → Motion lists them and never back to back; the refresh brief approved before the build where a change redraws differently; no motion-check hit on a changed line (motion Do and Never; ui-designer Do 10) | 2 |
| R17 | Input and feedback: each key and touch has its spec and, where the person feels it, their recorded yes on its prototype on the Sticky; one outcome per press; UP, DOWN and OK one job each, a held UP or DOWN walking at the glass's pace; the tick within 100 ms of every press before the glass changes, `sound.at-end` at an end, an outcome's sound as its words are set, success only once it happened, a wait shown and its outcome said; the buzzer through its one player; no input-check hit on a changed line. The floors are R6, R14 and R15's, never scored twice here (input-and-feedback Do and Never) | 2 |
| R18 | Words: each changed string passes the four tests and its element's pattern — the meaning first, plain and short, a button one verb for its result within its room, an error that says what happened and what to do, an empty state that names what is empty and never how to fill it, success said only once it happened; one name for one thing from DESIGN's word list; every glyph that carries meaning given a word or its exception; every glyph in Bitcount's ranges; no string-check hit on a changed line; the person's yes on the copy draft when the words are the change (ux-content Do 1–19, Never) | 2 |
| R19 | Layout: the draft's layout spec on the one glass, 480 × 800 portrait, judged at its physical size (LAYOUT §16), and the build equal to it; one primary item per screen; the status bar, the optional status band, the content inside `spacing.edge` and the footer in their places; pages in place of scroll, a page showing only its own rows; every inset and gap a spacing token on the scale, named by role, with internal ≤ external and each level 2–3× the one inside it, a one-off value argued as an exception (LAYOUT §7.1–§7.5); room for the focus ring's 8 px reach in every clipping parent and at the glass's edge; focus stops `spacing.md` apart; no layout-check hit (G4, G6, G7) on a changed line (design-system → layout rules, Do and Never) | 2 |
| R20 | Type: the draft's type spec and the build equal to it; every text a role from DESIGN's scale, used for its job, never a size or weight of its own; one top level, ranked by size, weight, inversion and space, never grey alone; Bitcount at one bit a pixel, nothing under `caption`; 24 characters of `body` a line, wrapping before truncating; figures that keep their width where numbers change; every text pairing checked against TYPOGRAPHY §17 — size ratio, weight contrast, the secondary never heavier than the primary, the glued gap inside the pair against the spaced gap between pairs, and with no reliable grey a named substitute; no typography-check hit (Y8) on a changed line (design-system → typography rules, Do and Never) | 2 |

## 4. The report

**A review returns this shape, beginning with the Verdict line; one Rubric row per item, the learned items included.**

```text
Verdict: pass | blocking — <n> blocking, <n> should-fix, <n> unsure

## Rubric
| Item | Result | Evidence |
| --- | --- | --- |
| R1 … L<n> | pass / fail / unsure / n/a | <quoted line, command output, host frame, or why> |

## Findings
- <blocking | should-fix | note> — `file:line` — rule broken (the skill's Do or Never) — fix; most severe first,
  accessibility highest; "No findings" when clean

## Judge on the glass
- <ghosting, the dithers and the 26 px words on a V1.0 and a V2.0, a partial left part-way, the buzzer's note, how a
  press feels at the glass's pace — a pass never covers them>
```

## 5. Quality

**Beside its verdict, a review scores how good the change is: each quality dimension 0–4 against its anchors, weighted
to a score of 0–100.** The verdict says whether anything is broken or skipped; the score says how far the work is from
what the person calls good. A pass with a low score is still a pass; the hand-over holds the score to the project's bar,
and below it the person raises the work or accepts the score by name.

| Dimension | What it scores | Starting weight |
| --- | --- | --- |
| `hierarchy` | Hierarchy and type pairing: one top level, each title and its description, each label and its value told apart by one property, the secondary never heavier (`design-system` → typography rules) | 20 |
| `spacing` | Spacing rhythm and grouping: pair gap < inset ≤ group gap < section gap, each a clear step, every value from the scale (`design-system` → layout rules) | 20 |
| `consistency` | Consistency across screens: one widget, one inset, one glyph and one word for one thing | 15 |
| `balance` | Balance, alignment and white space: shared edges, nothing crowded or floating | 15 |
| `state` | Clarity of state and feedback: chosen, focused, open, pressed, disabled, waiting and done each seen at a glance in black and white, with its reason | 15 |
| `medium` | Fit to e-paper: what each change redraws and refreshes, ghosting, the partial form first, the full refreshes it asks for | 15 |

- **The ui-designer's scoring follows HARNESS §12**, with the dimensions above; `.agents/evals/weights.json` holds the
  weights, `.agents/evals/anchors/ui-designer/` the anchors.
- A ui-designer review scores what the change touches; `verify.py audit` scores the whole product.
- Evidence for the ui-designer is a quoted line, a host frame, a frame of the glass or a measured value. `na` fits a
  dimension the change cannot touch, such as consistency across screens for a change that adds nothing another screen
  shares.

The ui-designer's report ends with this block, after the Rubric table. `verify.py review ui-designer <verdict> --score
dim=n,… --note "dim: why; …"` records it and computes the score.

```text
## Score — quality <n>/100 (bar <bar>)
| Dimension | Weight | Score | Evidence |
| --- | --- | --- | --- |
| hierarchy … medium | <weight> | 0–4 / na (capped: <metric>) | <quoted line, host frame or measured value; the anchor held against> |

To raise: <dimension> — <what would lift it>   (below the bar only)
```

## 6. The screen audit

**[scripts/screen_audit.py](../scripts/screen_audit.py) draws every screen with the firmware's own code on LVGL's
renderer on the host, measures the layout it produced, and writes the numbers the `ui-designer` and `ux-designer` scores
are capped by** — `PROXIES` in `.agents/project.py` names it for both.

- **It draws with the real code, at 480 × 800.** `tests/host/screen_audit_lvgl_test.cpp` builds each screen, the UI kit
  page a glass-full at a time and its overlays, with the functions that build them on the board. It writes a one-bit
  PNG of each view to `build/host/audit/` and of each ringed stop to `build/host/audit/rings/`.
- **It reads the layout LVGL computed**, never the source's constants: each text's box, font size and weight; each
  object's padding, margins and the gaps between siblings; which object takes focus and what it draws focused.
- **It measures what a reviewer otherwise judges by eye, each with a range:**

  | Dimension | Measures |
  | --- | --- |
  | `hierarchy` | Type sizes per view; each text pair's size ratio and weight order (TYPOGRAPHY §17.1) |
  | `spacing` | A pair's gap against the gap round its group; padding, margins and gaps off the spacing tokens (LAYOUT §7.1, §7.5) |
  | `consistency` | A size and weight that is no type role; one pair of roles spaced alike on every view |
  | `balance` | Distinct left edges of start-aligned text per view; words cut off by their box |
  | `state` | Every stop draws its ring, uncut, let out of its parents; every disabled control says why in words |
  | `medium` | What a focus move redraws, as a share of the glass |
  | `flow` (`ux-designer`) | Screens opened from Home to each screen; the most presses to reach one |
  | `clear`, `short`, `human`, `next-step` (`ux-designer`) | The words' room and rule hits, from the `ux-content` skill's `ux_proxies.py` (UX_CONTENT_RUBRIC §5) |

- **A review measures the change; an audit measures the product.** Bare, it keeps only the screens whose sources the
  change touched. Each screen is mapped to the function that builds it, and a function is touched when the change wrote
  in it or in one it calls, so a widget's change reaches every screen that uses it. A change to the foundation — `ui`,
  `lvgl_display`, `router`, the tokens — touches every screen. `app_hooks` is read like the widgets: a hook touches the
  screens that call it, and a hook table's size none. A deletion after a whole statement blames no line beside it. A
  change to no UI source touches none.
  `--all` keeps every screen. Each metric carries its `base`, its value where HEAD draws the same place, so only what the
  change made worse caps (HARNESS §12.5).
- **It proves the measure first** — a fixture of labels at known gaps and rings cut, let out and doubled is drawn and
  read before any screen; when it misreads, the run exits 1 and caps nothing.
- **It writes the kit's proxy format** — `.cache/harness/proxies/ui-designer.json` and `ux-designer.json` (HARNESS
  §12.2) — and exits 0 when it ran. A metric out of its range caps its dimension at 2; it never fails the run.
