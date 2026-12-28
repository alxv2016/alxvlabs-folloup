---
name: ux-designer
description: Decides and reviews how a FolloUp experience works on the reTerminal Sticky — the person at a desk, a fridge or a wall who glances at an always-on e-paper glass, catches an idea, a to-do or a note by holding OK, and keeps the ones that matter in view as stickies; their tasks, the flow, the structure, the interaction model, states and errors, with touch and the UP, DOWN and OK keys, the buzzer's eight sounds, no screen reader, and a refresh that costs time and battery for every change — from the principles of human–computer interaction, carried in the skill — references/hci.md (usability in a context of use, ISO 9241-11; Nielsen's ten heuristics; Shneiderman's eight golden rules; ISO 9241-110's seven interaction principles; Norman's visibility, affordances, signifiers, mapping, feedback, constraints and conceptual model; the seven stages and the gulfs of execution and evaluation; direct manipulation; GOMS and the keystroke-level model, timed in presses and refreshes on the Sticky; mental models; perception and attention; memory and cognitive load; decisions and complexity; movement and time; motivation and the peak-end rule; slips and mistakes; and every law on Laws of UX — Aesthetic-Usability, Choice Overload, Chunking, Cognitive Bias, Cognitive Load, Doherty Threshold, Fitts's, Flow, Goal-Gradient, Hick's, Jakob's, Common Region, Prägnanz, Proximity, Similarity, Uniform Connectedness, Mental Model, Miller's, Occam's Razor, Paradox of the Active User, Pareto, Parkinson's, Peak-End, Postel's, Selective Attention, Serial Position, Tesler's, Von Restorff, Working Memory, Zeigarnik — each with the decision it informs), references/methods.md (human-centred design, the Double Diamond, choosing a research method, interviews, personas and jobs to be done, journey maps, task analysis, card sorting, tree testing, heuristic evaluation, cognitive walkthrough, usability testing with five people at the glass, severity ratings 0–4, task success, SEQ and SUS, what an agent can and cannot do) and references/rubric.md (X1–X14, and the words' four dimensions beside the experience's five); plus the UX brief template for a flow on the Sticky. Writes the UX brief the person approves before the ui-designer skill drafts the screen, plans research, and reviews a brief, a flow or a built experience; the ux-designer agent applies it in its frame, research and review modes, and writes the words in its write and rewrite modes from the ux-content skill. Use when designing a new FolloUp flow, feature or screen, deciding how something should work with three keys and touch, structuring Home, the footer and the overlays, choosing an interaction model, handling states, waits and errors, Welcome, planning a usability test at the glass, running a heuristic evaluation or walkthrough, or asked "does this flow make sense?", "which law applies?" or "how should this work?".
metadata:
  scope: project
---

# UX designer

How a FolloUp experience works, decided before its screens are drawn and checked after they are built. The principles,
models and laws are kept in this skill at [references/hci.md](references/hci.md) (cited `HCI §n`), the research and
evaluation methods at [references/methods.md](references/methods.md) (`UX_METHODS §n`) and the review items at
[references/rubric.md](references/rubric.md) (`UX_REVIEW_RUBRIC`); this page holds the rules and the steps.
[DESIGN.md](../../../DESIGN.md)'s principles win over this skill where they rank two good options — accessible by
default, black and white first, still and changed sparingly, glanceable and calm, one system — and the references win
over this page.

**The person and the device.** FolloUp is a voice-first place to catch an idea, a to-do or a note at the moment it
arrives: Gemini transcribes and summarises it, the MicroSD card keeps it, and the ones that matter stay in view as
stickies (DESIGN → Overview). The person glances at it from where it hangs or stands — a fridge, a desk, a wall — and
acts on it in a few presses. The Sticky gives them:

- **a 480 × 800 portrait e-paper glass** that holds its last frame with no power, where every change is a refresh —
  a partial of about 381 ms on a V2.0 and 515 ms on a V1.0 (STICKY_EPAPER_WAVEFORMS §4.1, §4.2), a full refresh
  flashing the glass for 1 s or 1.6 s, and a tap that acts two partials (DESIGN → Motion → Press, Nothing
  animates);
- **touch on the GT911 and three keys** — UP and DOWN move focus and turn pages, OK acts, holding OK records, pressing
  OK twice locks, holding OK and UP turns FolloUp off (DESIGN → Focus and input);
- **a buzzer** whose tick answers every press within 100 ms and whose eight sounds tell an outcome's kind
  (DESIGN → Motion → Sound);
- **no screen reader, no speech and no haptics** — every outcome in words on the glass, and in sound where DESIGN lists
  it (DESIGN → Accessibility); a setup page write's words are on the page
  (DESIGN → Exceptions → A setup page write sounds on the Sticky).

**With the `ui-designer` skill.** This skill decides the task, the flow, the structure, the interaction model, the
states and the behaviour — the UX brief; the `ui-designer` skill draws the screen that carries them in DESIGN's tokens
and the widgets kit, and builds it. For a new flow, feature or screen, the person's yes on the UX brief comes first, and
the `ui-designer`'s draft follows it; a change to how an existing screen looks skips the brief. Each reviews its own
half: this skill the experience, the `ui-designer` skill the screen. The words are the `ux-content` skill's, which the
`ux-designer` agent writes in its write and rewrite modes and judges in review; the floors are the `accessibility`
skill's; layout and type the `design-system` skill's; what changes on the glass and when the `motion` skill's; what each
key and touch does and the sound it gives the `input-and-feedback` skill's.

## When to use

- A new flow, feature or screen — before its screen is drafted: the UX brief. FolloUp's screens are ported in the
  order [FOLLOUP_UI_PORT](../../../docs/FOLLOUP_UI_PORT.md) sets; a port keeps the old screen's items and nothing more.
- Deciding how something should work: the interaction model, the steps, the defaults, what can be undone.
- Structuring the product: Home's rows, the footer's five tiles, what is an overlay and what is a screen, what things
  are called.
- States and errors: empty, waiting, error, success, no SD card, no Wi-Fi, Gemini unreachable, a covered screen, sleep.
- Welcome, the end of a task, and the last frame the glass keeps while it sleeps.
- Planning a usability test at the glass; analysing what the person brings back.
- Reviewing a brief, a flow or a built experience — "does this make sense?", "which law applies?".

## Rules

### Do

1. **Start from the person, their task and where the Sticky is** — who, what job, from what distance, how often, with
   which input: a press of a key, a tap, a hold of OK (HCI §1; UX_METHODS §3, §4).
2. **Write the UX brief before the screen for a new flow, feature or screen**, from the template, and stop for the
   person's yes naming it (UX_METHODS §10).
3. **Map the whole flow** — every entry (Home's rows, the footer's tiles, OK held anywhere), step, decision, exit and
   back path on the glass — a screen's Back, an overlay's Cancel, Welcome's Skip; no dead ends; the top tasks shortest
   (HCI §2 H3).
4. **Choose the interaction model by the task, and state the conceptual model in one sentence** — "a follow-up is a
   note kept in view; the Sticky shows them one card at a time" (HCI §4, §5.2).
5. **Follow the Sticky's own conventions; break one only with a reason written down** — UP and DOWN move, OK acts, the
   first press only shows the ring, holding OK records everywhere, content turns by page and never scrolls by pixel
   (HCI §6, §9 Jakob's law; DESIGN → Focus and input, Layout → Paging).
6. **Answer every press first by sound, then by the glass** — the tick within 100 ms, the pressed look on a touch, the
   result in the next partial; a wait shows nothing for its first second, then still words (HCI §2 H1, §10;
   DESIGN → Motion).
7. **Give every state a way out on the glass, undo where it can be, and an end that says the task is done** — a hold of
   OK never goes back (HCI §3 S4–S7).
8. **Prevent slips with constraints, defaults and forgiving input; prevent mistakes with conventions and previews; ask
   first, in a dialog that opens on Cancel, only for what cannot be undone** (HCI §12).
9. **Make the system carry the memory and the complexity** — recognition over recall, what the person chose kept across
   a refresh and a sleep, one task a screen, at most two levels below Home (HCI §8, §9).
10. **Count the cost of every step in presses and refreshes** — a step is a press, a tick and a partial; a new screen is
    one partial on either board; prefer the flow that redraws least (HCI §5.3, §10; DESIGN principle 3).
11. **Put frequent actions few presses from where focus lands, and keep capture one action away everywhere** — holding
    OK, the AI button (HCI §2 H7, §10; DESIGN principle 4).
12. **Group what belongs together and make one primary action distinct** — one per screen, black (HCI §7).
13. **Design the peak and the end — the last frame stays on the glass while it sleeps** (HCI §11; DESIGN principle 4).
14. **Put help where it is needed: Welcome teaches the keys once, and no other screen carries an instruction**
    (HCI §11, paradox of the active user; DESIGN → Accessibility).
15. **Cite the principle behind each decision and each finding** — `HCI §2 H6`, `HCI §9 Tesler's law`, `DESIGN → <section>`.
16. **Label every claim about people as research or assumption, and name the research that would settle it**
    (UX_METHODS §11).
17. **Rate review findings 0 to 4, and say one agent is one rater** (UX_METHODS §8).
18. **Learn from every no** — read the Learned table in `.agents/rubrics/ux-designer.md` before a brief and repeat none
    of it; record a no in the person's words before the next draft.

### Never

- **Draw or style the screen** — the look, tokens and components are the `ui-designer` skill's.
- **State what people do, think or feel as a finding without research** — write it as a prediction or an assumption.
- **Use a law against the person's interest** — urgency, nagging, a default that serves only the product, a reminder
  that blinks for attention; FolloUp never asks to be checked (HCI §1; DESIGN → Overview).
- **Treat Miller's "seven, plus or minus two" as a limit on Home's rows** (HCI §8).
- **Add a confirmation where undo would do** (HCI §12).
- **Make a gesture or a touch the only way to anything** — every action has a path by UP, DOWN and OK
  (DESIGN → Focus and input; the `accessibility` skill).
- **Time anything to leave but a toast's outcome, a password's last character or a hands-free recording's save sheet**
  — the outcome leaves after 5 s or at the next press, and the hands-free sheet saves as Note 5 s after it shows, or
  after the last press or touch;
  a status, a wait, a dialog and a held recording's sheet stay (DESIGN → Motion; DESIGN → Exceptions → The toast's
  outcome leaves by itself, The hands-free save sheet saves as Note).
- **Fold an addition into a port** — a ported screen holds the old screen's items; anything new is shown to the person
  as new (FOLLOUP_UI_PORT).
- **Take a request to build, a silence or a judge's pass as the person's yes on a brief.**

## Procedure

### Framing a flow — the UX brief

Input: a feature, a flow or a screen to design. Everything here is written in the scratchpad.

1. **Read what exists** — DESIGN.md's principles and its Focus and input; the screens round this one and how they are
   reached (Home, the footer, the overlays); for a port, the old screen's code and FOLLOUP_UI_PORT's row for it; the
   person's own words; and the Learned table in `.agents/rubrics/ux-designer.md` — the brief repeats none of it.
2. **Name the outcome, the person, their job and context** — where the Sticky is, the distance, how often; mark each as
   research or assumption (UX_METHODS §3).
3. **List the top tasks with their frequency and risk** (UX_METHODS §4).
4. **Map the flow** — entries, steps, decisions, exits, back; a Mermaid flowchart when it branches, drawn with the
   `show-me` skill so the person sees a picture, and a sketch beside the real host frames for a new feature.
5. **Place it in the structure** — a Home row, a footer tile, an overlay, a screen; how it is reached by the keys and
   by touch; what things are called, from DESIGN's word list (UX_METHODS §5).
6. **Choose the interaction model and the defaults**, and write the conceptual model (HCI §4–§6).
7. **Design every state and error** — empty, waiting, partial, error, success, no SD card, no Wi-Fi, covered by an
   overlay, asleep; the sound each outcome makes; slips, mistakes, undo (HCI §12).
8. **Count the walk** — the presses and refreshes for each top task, by the keys and by touch, on a V1.0 and a V2.0
   (HCI §5.3).
9. **Check the brief against the laws and heuristics** — each decision with its principle; X1–X14 are the checklist
   (UX_REVIEW_RUBRIC §3).
10. **Write the open questions with concrete options**, and the research that would settle each.
11. **Show the brief and stop.** The person's yes names `<flow>_ux<n>.md` — `verify.py approve <flow>_ux<n>.md --kind
    ux`. A change is a new draft and a new yes. A no is recorded first, in their words — `verify.py decline
    <flow>_ux<n>.md "<their words>" --kind ux --about flow|states|structure|words --route rubric --judge ux-designer`,
    and its learned item written — then the next draft. Then the `ui-designer` skill drafts the screen from it.

### Writing the words — the agent's write and rewrite modes

The `ux-designer` agent writes a flow's words from the `ux-content` skill once the brief is approved: write mode returns
a string table — element, string, its room, its sound where it is news — and edits nothing until the person says yes;
rewrite mode applies the approved words and runs the string check. The steps are the `ux-content` skill's.

### Planning research

1. **Write the question** — what decision it informs.
2. **Choose the method by the question** — say or do, why or how many, the stage (UX_METHODS §2).
3. **Name the people** — who, how many (five per group for a qualitative test), how to reach them (UX_METHODS §7).
4. **Write the tasks and the script** — realistic tasks at the glass, from where the Sticky hangs, no leading words; for
   a test, what success is.
5. **Hand the plan to the person** — the agent does not recruit, observe or speak to participants.
6. **Analyse what comes back** — group the findings, rate severity, tie each to a principle, and update the brief.

### Reviewing an experience (read-only)

Input: a UX brief, a flow, a mock, a built screen or a diff.

1. **Read the brief and the record first** — the person's decisions are settled and never block.
2. **Walk the top tasks as a new person** — the cognitive walkthrough's four questions at each step, by the keys and by
   touch (UX_METHODS §6.2); the screen audit's host frames in `build/host/audit/` show each view and ringed stop.
3. **Inspect against the heuristics and the laws** — X1–X14 (UX_REVIEW_RUBRIC §3), each finding with its step, what a
   person would experience, the principle, a severity and a fix.
4. **Read the words through the `ux-content` skill's review** — C1–C6 (UX_CONTENT_RUBRIC §3).
5. **Return the report** in the rubric's shape, most severe first, with the research that would settle what
   inspection cannot.

## Checks

The screen audit measures the flow — the screens from Home to each and the most presses to reach one — and the words'
room and rule hits, for the review's cap: `python3 .agents/skills/ui-designer/scripts/screen_audit.py` (`--all` for the
product). The rest is read.

- [ ] The brief names the person, job, context, top tasks — each as research or assumption (Do 1, Do 16)
- [ ] The flow has every entry, step, decision, exit and back path on the glass; no dead end (Do 3)
- [ ] The interaction model and the conceptual model are stated (Do 4)
- [ ] Every press answered by the tick, then the glass; every wait and outcome in words and its sound (Do 6)
- [ ] Every state and error is designed; undo where it can be; a dialog only where it cannot (Do 7, Do 8)
- [ ] The walk counted in presses and refreshes for each top task (Do 10)
- [ ] Each decision cites its principle or law (Do 15)
- [ ] The person's yes on the brief, naming the file, recorded before the screen was drafted (Do 2)
- [ ] A review's findings carry severity, step, principle and fix; the research to settle named (Do 17)

## Traps

- **The screen is drawn before anyone agreed how it works** → the brief was skipped for a new flow → write the brief,
  take the yes, then draft (Do 2).
- **The flow works by touch and not by the keys** → it was walked with a finger → walk every task by UP, DOWN and OK
  alone, counting the first press that only rings (Do 5).
- **A flow that redraws on every step** → each step a new screen → an overlay or a change in place costs one partial;
  count the refreshes (Do 10).
- **"Users want X" with nobody asked** → an assumption written as a finding → label it, and name the study (Do 16).
- **A confirmation on every action, pressed through by habit** → confirmation used in place of undo → undo, and a
  dialog only for what cannot be undone (Do 8).
- **A hint added because the screen felt hard** → "Hold OK to record" in an empty state → the conventions are
  Welcome's; make the screen imply its interaction (Do 14).
- **A port grows a feature** → a brief for a demo or a bench page was folded in → keep the old screen's items, and
  show an addition as one (Never).
- **A clever pattern people do not recognise** → the Sticky's convention broken without a reason → follow it, or test
  the new one (Do 5).

## Sources

| Topic | Where |
| --- | --- |
| Principles, models, laws | [references/hci.md](references/hci.md) |
| Process, methods, measures, the brief | [references/methods.md](references/methods.md) |
| How a UX review is scored | [references/rubric.md](references/rubric.md) |
| The UX brief | [templates/ux-brief.md](templates/ux-brief.md) |
| FolloUp's principles, focus and input, motion, sound, accessibility | [DESIGN.md](../../../DESIGN.md) |
| The screens' port order and each screen's status | [FOLLOUP_UI_PORT](../../../docs/FOLLOUP_UI_PORT.md) |
| Heuristics, mental models, errors, research methods, testing, severity | Nielsen Norman Group |
| The golden rules; direct manipulation | Ben Shneiderman, "The Eight Golden Rules of Interface Design"; *Designing the User Interface* |
| Affordances, signifiers, mapping, the seven stages, the gulfs | Don Norman, *The Design of Everyday Things* |
| The laws of UX | Laws of UX (Jon Yablonski), each law's page and its origins |
| Usability, interaction principles | ISO 9241-11 and -110, as described on Wikipedia |
| Human-centred design's principles and activities | ISO 9241-210:2019 — its introduction and table of contents, in ISO's free preview |
| The Double Diamond | Design Council |
| The keystroke-level model | Card, Moran and Newell, Communications of the ACM 23(7), 1980; its times and rules as given on Wikipedia, "Keystroke-level model" |
| GOMS, the cognitive walkthrough, SUS | Wikipedia — "GOMS", "Cognitive walkthrough", "System usability scale" |
