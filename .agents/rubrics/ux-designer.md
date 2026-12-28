# Rubric — ux-designer

How the [ux-designer](../agents/ux-designer.md) scores FolloUp's experience and its words in review mode — on a UX
brief, and on every UI change `verify.py run` names it for. The verdict, the evidence rules, the items X1–X14 and the
report's shape are the skill's, in [`ux-designer/references/rubric.md`](../skills/ux-designer/references/rubric.md)
(UX_REVIEW_RUBRIC); the words' items C1–C6 and their quality score the `ux-content` skill's, in
[`ux-content/references/rubric.md`](../skills/ux-content/references/rubric.md) (UX_CONTENT_RUBRIC). This file holds what
FolloUp adds: the items learned from what the person found on the glass or in a draft
([harness](../skills/harness/SKILL.md#recording-what-was-learned) → Recording what was learned, route `rubric`). Each
item is a flow, structure, behaviour or word the person said no to or found wrong — from `verify.py decline` or
`verify.py finding --route rubric --judge ux-designer` — and the ux-designer reads them before its next brief or string
table as well as in review. A review scores the skills' items and every item here. A new learned item goes here, not in
a skill or the agent.

## Learned

| Item | Since | From the person | Looks for |
| --- | --- | --- | --- |
| L1 | 2026-12-23 | ""Ok" this is still a clear word, the title of the modal already tells the user it's Shut down process the description is a question the user clicks OK to confirm the action." | A confirm button labelled "Ok" scored down although its title names the action and its message asks the question (T1; DESIGN.md → Labels and states); a bare "OK" fails only where neither says what it does |
| L2 | 2026-12-27 | "Why are we calling it "save" you're toggling a hardware feature not saving a file, why did the UX content recommended this?" | A string that says "save" or "saved" about a control that switches a device feature — a Mic or Wake word flip, refused or kept — where nothing the person made is being kept; the words name the switch's own act, "turn on" or "turn off" (T3) |

## Quality

The ux-designer scores its dimensions as [HARNESS §12](../HARNESS.md#12-quality-taste-and-weights) says; its anchors
are in `.agents/evals/anchors/ux-designer/`. The experience's five — `flow`, `learnability`, `errors`, `feedback`,
`model` — come from UX_REVIEW_RUBRIC §5; the words' four — `clear`, `short`, `human`, `next-step` — from
UX_CONTENT_RUBRIC §5, with the measured proxies of `ux_proxies.py`. The words' four are `na` when no string changed; a
change to words alone still scores `learnability`, `errors` and `feedback`, which the words carry, so at least 60 % of
the weight is scored (HARNESS §12.2). The ux-designer's review scores what the change touches, and `verify.py audit`
scores the whole product.

| Dimension | What it scores | Anchors: a 0, 2 and 4 |
| --- | --- | --- |
| `flow` | The task's path by key and by touch: the fewest presses, screens and refreshes from intent to done (UX_REVIEW_RUBRIC §5) | [flow.md](../evals/anchors/ux-designer/flow.md) |
| `learnability` | The next step obvious on the glass, with Welcome the one place that teaches the keys (UX_REVIEW_RUBRIC §5) | [learnability.md](../evals/anchors/ux-designer/learnability.md) |
| `errors` | Errors prevented, and recovered from on the glass (UX_REVIEW_RUBRIC §5) | [errors.md](../evals/anchors/ux-designer/errors.md) |
| `feedback` | Every press answered by the glass or a sound; status visible when it matters (UX_REVIEW_RUBRIC §5) | [feedback.md](../evals/anchors/ux-designer/feedback.md) |
| `model` | Consistency with FolloUp's model: the same thing named, placed and behaving the same across screens (UX_REVIEW_RUBRIC §5) | [model.md](../evals/anchors/ux-designer/model.md) |
| `clear` | Each string one meaning, the important words first, DESIGN.md's word list (C2, C4) | [clear.md](../evals/anchors/ux-designer/clear.md) |
| `short` | As few words as hold the meaning, within the element's room on the glass (C2, C6) | [short.md](../evals/anchors/ux-designer/short.md) |
| `human` | FolloUp's voice: calm, plain and warm, sentence case, never blaming (C2) | [human.md](../evals/anchors/ux-designer/human.md) |
| `next-step` | An error, a wait, an empty state or news says what happened and what to do (C3) | [next-step.md](../evals/anchors/ux-designer/next-step.md) |

## Taste

The ux-designer reads every row below before it scores; [HARNESS §12.3](../HARNESS.md#123-the-persons-taste) says how
a row is recorded and promoted.

| Item | Since | From the person | Dimension | Anchor |
| --- | --- | --- | --- | --- |
| T1 | 2026-12-23 | ""Ok" this is still a clear word, the title of the modal already tells the user it's Shut down process the description is a question the user clicks OK to confirm the action." (good) | `clear` | [.agents/evals/anchors/ux-designer/clear.md](../evals/anchors/ux-designer/clear.md) |
| T2 | 2026-12-23 | "Up + Ok is not hidden as it's part of the onboarding screen that teaches the user the button interaction." (good) | `learnability` | [.agents/evals/anchors/ux-designer/learnability.md](../evals/anchors/ux-designer/learnability.md) |
| T3 | 2026-12-27 | "Why are we calling it "save" you're toggling a hardware feature not saving a file, why did the UX content recommended this?" (poor; a miss — the judge had scored it 4) | `clear` | [.agents/evals/anchors/ux-designer/clear.md](../evals/anchors/ux-designer/clear.md) |
| T4 | 2026-12-27 | "there should be a sound cue on device with any change in the web portal; pressing Sync time in the web portal happens too quick, it's a flash of button change not enough to realize what has happened" (poor; a miss — the judge had scored it 3) | `feedback` | [.agents/evals/anchors/ux-designer/feedback.md](../evals/anchors/ux-designer/feedback.md) |
| T5 | 2026-12-27 | "the web portal is not displaying in 12hr time; when I change the time zone on the web portal the device's time zone should also change in the time page in real time not when I refresh the device page" (poor; a miss — the judge had scored it 3) | `model` | [.agents/evals/anchors/ux-designer/model.md](../evals/anchors/ux-designer/model.md) |
