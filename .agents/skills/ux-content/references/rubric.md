# UX Content Review Rubric

How a review of the words on FolloUp's glass is scored — by the `ux-designer` agent in review mode, beside its review of
the experience, or by anyone following the `ux-content` skill's review. It holds the verdict and the evidence each result
needs, one item per step of the review, the report's shape, and the quality score beside the verdict. People read it to
know what a content review will pass or block; coding agents read it before they score one.

**Where it lives.** In the `ux-content` skill, beside [its SKILL.md](../SKILL.md) and the rules it scores, in
[ux-content.md](ux-content.md) (UX_CONTENT). Items learned from what the person found on the Sticky live in the Learned
and Taste tables of `.agents/rubrics/ux-designer.md`, and a review scores them too.

**Stability.** Cite this doc as `UX_CONTENT_RUBRIC §n` and an item by its number, `C1`–`C6`. Never renumber an item; a
new one takes the next free number.

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [Verdict](#1-verdict) | When a review blocks, when it passes, what never blocks |
| 2 | [Evidence](#2-evidence) | What each result must show |
| 3 | [Items](#3-items) | C1–C6, each with the rule it rests on and the review step that scores it |
| 4 | [The report](#4-the-report) | The shape a review returns |
| 5 | [Quality](#5-quality) | The score beside the verdict: dimensions, anchors, proxies, the Score block |

---

## 1. Verdict

**A review blocks when a changed string breaks a floor or misleads; everything else is advice.**

- **blocking** — a string check hit on a changed line. Also a glyph that carries meaning with no word on the glass and no
  exception in DESIGN → Exceptions: with no screen reader, the visible word is its only name. Also an error or a status
  that says nothing the person can act on, or claims success before it happened. Also a string cut off, or drawn with a
  glyph neither Bitcount Single nor, for Chinese, Noto Sans SC is compiled with. Also a key legend or an instruction on any screen but Welcome, and words
  shipped without the person's yes where the words are the change.
- **pass** — every item passes, is n/a or unsure; a should-fix finding or a note does not block.
- **Never blocking** — a decision the person recorded (`verify.py status`); FolloUp's voice, case and word list as
  DESIGN → Voice & Content Strategy sets them; the control or layout round the words, which are the `ui-designer`
  review's.

## 2. Evidence

**A result without evidence counts as unsure.**

| Result | Shows |
| --- | --- |
| fail | The file and line, the string quoted, the rule (`UX_CONTENT §n`, `DESIGN → <section>`, or `ACCESSIBILITY §n` for a floor) and a rewrite |
| pass | What was read or run: the strings checked, the string check's command and its count, the room each string had |
| unsure | What could not be settled, and what would settle it: the host frame, the glass, the person |
| n/a | Why the item does not touch this change |

## 3. Items

**One item per step of the `ux-content` skill's review.**

| Item | Looks for | Review step |
| --- | --- | --- |
| C1 | The string check: no hit (U1–U14) on a changed line (ux-content Checks) | 1 |
| C2 | The four tests: each changed string purposeful, short, human and of one meaning, the important words first (UX_CONTENT §2) | 2 |
| C3 | The element's pattern: a button one verb for its result, an error that says what happened and what to do, an empty state that names what is empty and never how to fill it, success said only once it happened, a wait that says what is happening (UX_CONTENT §5) | 2 |
| C4 | Consistency: one name for one thing, one verb for one action, across FolloUp and DESIGN's word list — Record, never "capture"; Follow-up, Sticky, Vibe check, Summary as DESIGN names them (UX_CONTENT §4) | 3 |
| C5 | Accessible content: every glyph that carries meaning has a word or its exception, every status and toast read alone with the outcome first and its sound by its kind, no key legend or instruction outside Welcome, inclusive words (UX_CONTENT §6) | 4 |
| C6 | Room: the string fits its element's room at its role's size — in Bitcount, a button's 22, 10 or 6 characters of `label`, the status line's 54 of `caption`, the toast's three lines of 23; in Chinese, set in Noto Sans SC, the room its host frame shows — and wraps rather than cuts; every character in the compiled glyph ranges (UX_CONTENT §2.4, §3.4) | 4 |

## 4. The report

**A review returns this shape: the Verdict line first, then one Rubric row per item, learned items included.**

```text
Verdict: pass | blocking — <n> blocking, <n> should-fix, <n> unsure

## Rubric
| Item | Result | Evidence |
| --- | --- | --- |
| C1 … L<n> | pass / fail / unsure / n/a | <the string quoted, the command and its count, or why> |

## Findings
- <blocking | should-fix | note> — `file:line` — "<string>" — rule (UX_CONTENT §n) — rewrite; most severe first;
  "No findings" when clean

## Judge on the glass
- <voice and tone, how the words read on the glass at a glance from where the Sticky hangs, on a V1.0 and a V2.0>
```

## 5. Quality

**Beside its verdict, a review scores how good the words are: each quality dimension 0–4 against its anchors,
weighted to a score of 0–100.** The verdict says whether a string breaks a floor; the score says how far the words are
from what the person calls good. The hand-over holds the score to the project's bar; below it the person raises the
words or accepts the score by name.

| Dimension | What it scores | Starting weight |
| --- | --- | --- |
| `clear` | Clear, one meaning: the important words first, in the person's words (C2, C4) | 30 |
| `short` | Short: as few words as hold the meaning, within the room (C2, C6) | 20 |
| `human` | Human, FolloUp's voice: calm, plain and warm, speaking to the person, never blaming (C2) | 20 |
| `next-step` | Says what happened and what to do next (C3) | 30 |

- **The judge's scoring follows HARNESS §12**, with these four beside the experience's five (UX_REVIEW_RUBRIC §5); the
  weights here are a starting split among the words' four, and `.agents/evals/weights.json` sets them.
- A review of the words scores what the change touches; `verify.py audit` scores the whole product.
- Evidence for the words is the strings quoted. `na` fits a dimension the change cannot touch, such as `next-step` for
  a change that touches only labels.
- **The measured proxies** are [ux_proxies.py](../scripts/ux_proxies.py)'s: the strings over their room, and the share
  with a hit of each dimension's rules. The screen audit adds them to the ux-designer's results, so one run caps both
  halves of the review.

The words' scores join the review's Score block, after the Rubric table. `verify.py review ux-designer <verdict> --score
dim=n,… --note "dim: why; …"` records it and computes the score.

```text
## Score — quality <n>/100 (bar <bar>)
| Dimension | Weight | Score | Evidence |
| --- | --- | --- | --- |
| clear … next-step | <weight> | 0–4 / na (capped: <metric>) | <the strings quoted; the anchor held against> |

To raise: <dimension> — <what would lift it>   (below the bar only)
```
