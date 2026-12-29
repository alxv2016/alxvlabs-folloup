# Design Gates

How FolloUp's UI reaches the person at the moments only they can judge: a draft they say yes to before anything is
built, the built frame shown beside that draft, and the glass of a reTerminal Sticky. What counts as their yes, how it
is recorded so it cannot drift from the file it approved, how a draft is made so it costs nothing, how a build is held
to it, and what a review of a UI change reads first. People read it to know where they will be asked and why; coding
agents read it, through the `ui-designer` skill, before any UI work.

**Where it lives.** This file sits in the `ui-designer` skill, next to the steps and checks that apply it —
[its SKILL.md](../SKILL.md). `verify.py` records each yes and refuses a hand-over that skipped one. The values come from
[DESIGN.md](../../../../DESIGN.md) and the panel's from [STICKY_HARDWARE_SPECS](../../../../docs/STICKY_HARDWARE_SPECS.md);
the floors, the tokens, layout, type, change on the glass, input and the mock come from the `accessibility`,
`design-system` (with its layout and typography rules), `motion`, `input-and-feedback` and `show-me` skills.

**The target.** The Sticky's 3.97-inch e-paper glass, 480 × 800 portrait, one to one, at 235 ppi (DESIGN → Layout → The
one glass) — the 800 × 480 panel turned on its side. Every screen is designed in its partial-refresh form first, one bit
a pixel with greys as dithers, and in a host greyscale render beside it, which no product refresh draws (DESIGN →
Colors → The four levels). It is driven
by UP, DOWN, OK and GT911 touch, answered by the buzzer, and there are two boards: a V1.0 on the SSD1677 and a V2.0 on
the SSD2677, one image for both.

**Stability.** Cite this doc as `DESIGN_GATES §n`. Do not renumber; add new material under the next free number.

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [The three gates](#1-the-three-gates) | What each gate settles, its artifact, when it passes, where an answer goes back to; the UX brief before them |
| 2 | [The person's yes](#2-the-persons-yes) | What approves and what never does; the kinds of draft; a no; a design handed over |
| 3 | [Recording a yes](#3-recording-a-yes) | With verify.py; checking the record before the hand-over |
| 4 | [The draft](#4-the-draft) | Where and how a draft is made; the values file beside it; options before a draft with no precedent |
| 5 | [The build](#5-the-build) | Building from the draft unchanged; the host frame beside the draft |
| 6 | [The target](#6-the-target) | The glass: the bench-runner's evidence, the walks, the sign-off |
| 7 | [The modes of UI work](#7-the-modes-of-ui-work) | What drafting, building, staging and reviewing each may and may not do |
| 8 | [Reviewing a UI change](#8-reviewing-a-ui-change) | The order a review reads in, how findings rank, what it hands over |

---

## 1. The three gates

**A screen, component or style passes three gates, each its own step with its own yes: a draft, the host frame beside
it, the glass.**

| Gate | Settles | Artifact | Passes when |
| --- | --- | --- | --- |
| 1. Draft | Layout, look, words; what changes on the glass and when; how each key and touch behaves | A mock at 480 × 800 in its partial and full forms, with its values file, in the scratchpad; a refresh brief; an input spec and a prototype on the Sticky | The person's yes names the draft — after their pick among options, when nothing in FolloUp sets a precedent |
| 2. Built | That the real screen holds the draft and passes the checks | The screen built from the draft's values; its host frame from `build/host/**` beside the draft | The checks pass, then the person's yes on the side-by-side — carried from the draft's when the frame is 0 px against it (§5) |
| 3. Glass | Ghosting, the dithers, the 26 px words, the refresh's pace, each key and touch, the buzzer | The bench-runner's flash, boot check, key walk and frame of the glass, on a V1.0 and a V2.0 | The person's sign-off in their words, or a passing walk that stands for it |

- **Each answer goes back to the gate that owns it** — what it should look like or say to gate 1; a logic, layout or
  focus fault to gate 2; the glass, the pace and how a press feels to gate 3. A change from the glass never goes
  straight into code.
- **A design the person handed over starts at gate 2** — it is the approved draft.
- **A new flow, feature or screen starts with a UX brief** — the task, the flow, the states and the behaviour, approved
  by the person before gate 1 (the `ux-designer` skill); the draft follows it, and a change to how it works is a new
  brief. A change to how an existing screen looks starts at gate 1. A port keeps the old screen's items
  (FOLLOUP_UI_PORT); an addition is shown as one.
- **A token or a principle in DESIGN.md is a draft too** — a specimen of the old and new values on the screens that
  use them, at 480 × 800 on both refreshes, approved before DESIGN.md or the token header changes.
- **A look only the glass can show is drafted on the glass** — a dither, a refresh mode, a waveform's ghost: the first
  specimen on the Sticky is the draft, shown and approved by name before the build goes past it.

## 2. The person's yes

**Only the person's own yes approves, and it names the draft it approves.**

- **A yes covers exactly the draft it names** — a changed draft needs a new yes; an unchanged draft keeps it.
- **An approved design changes only where the person says** — their word to change one part of it moves that part
  and nothing else. A gap, a position or a value it would move is reported and left as approved until they say
  otherwise. The person, 2026-12-26: "Don't make any design changes to designs that's already approved".
- **Never a yes**: a request to build, silence, a yes to something else, a reviewer's pass, a check that passed, or the
  agent's own reading of the draft.
- **The kinds of draft** are six:
  - a mock — a still at 480 × 800, in its partial and its full form;
  - a refresh brief — what changes on the glass, in which refresh, over which area, since nothing animates (the
    `motion` skill);
  - copy — the words in place, when the words are the change;
  - a specimen — tokens;
  - an input prototype — tried on the Sticky, since a frame approves the look, not how a hold or a swipe feels;
  - after the build, the built frame beside its draft.
- **A no is kept too, in the person's words** — what they said no to, what it is about, and where the lesson goes, so
  the next draft and the next task avoid it; the same file unchanged is never approved after it (§3).
- **A pick among options is not a yes** — it chooses which option becomes the draft; the yes still names the full
  draft (§4).
- **Two words stand in for a draft**: "design given: <where>" when the person handed the design over, and "no visible
  change: <why>" when a change to UI files shows nothing.
- **The glass's yes may be a walk** — a bench-runner walk that passed with a clean boot stands for the sign-off by the
  person's standing yes of 2026-12-21 (the `build-run-test` skill). The yes on a mock and on the built frame stays
  theirs, and what only the glass shows stays on their list (§6).

## 3. Recording a yes

**Record the yes the moment it is given, with the file it names and that file's hash, so a later change to the file
is visible.**

| Event | The record |
| --- | --- |
| A yes on a UX brief | `verify.py approve <flow>_ux<n>.md --kind ux` |
| A yes on a draft | `verify.py approve <file> --kind mock\|motion\|copy` |
| A no to a brief, an option, a draft or the built frame | `verify.py decline <file> "<their words>" --kind ux\|option\|mock\|motion\|copy\|built --about <area> --route <route> [--judge <agent>]` |
| An option picked from several | `verify.py decision "option picked: <screen>_option<x>.png — <their words>"` |
| A yes on the built frame | `verify.py approve <side-by-side> --kind built` — it keeps a digest of the host frames (`BUILT_FRAMES`), so a refactor that draws the same bytes keeps the yes |
| An input prototype | `verify.py decision "input prototype approved on the Sticky: <screen> — <their words>"` |
| A design handed over | `verify.py decision "design given: <where>"` |
| Nothing visible changed | `verify.py decision "no visible change: <why>"` |
| The glass | `verify.py target … --health-exit 0 --walk "<what>" --walk-exit 0`, then `verify.py signoff "<their words>"` or the walk that stands for it |

- **Before the hand-over, check the record.** Every gate the change needs has its yes, each approved file's hash still
  matches, and the draft's yes came before the code that built it. The code is unchanged since the built yes, or a
  passing `host` run on the tree draws the same frames. It is unchanged since the glass yes too, or they are taken
  again. `verify.py finish` does this and refuses a hand-over with a gate open.
- **A yes from an earlier task is recorded again** before the build, or named as "design given" — a new task starts
  with no approvals.

## 4. The draft

**A draft is a mock made with the `show-me` skill → Making a mock.** It lives in a scratch folder, at 480 × 800 in
DESIGN's tokens and Bitcount compiled at one bit a pixel, never as a change to the product. An approved draft is copied
with its values file and sources to `.cache/mocks/<screen>/`, which outlives the session (`show-me` Do 8). That skill
holds how a mock is drawn, its states, its values file and its overlays. This section holds what the gate asks of it.

- **The values file is the gate's record** — the build reads it unchanged (§5); a value the draft did not fix is not
  built.
- **A mock is drawn from the real widgets, never from a value forced on one.** A focus, a page or a pressed state set by
  hand shows what the draft wants, not what the widget does. Then the build differs, or the person's yes covers a frame
  no key reaches. Render each state by the keys that reach it, or by the widget's own call — an open, a select, a page
  turn — and name any value the render had to set.
- **Both refreshes, every time** — the partial form (one bit a pixel; greys as their dithers, a grey text or line drawn
  solid) beside the full form; a screen that reads only in the full form fails.
- **Caption the full form as what it is.** A product screen's partial and ordinary full refresh are both one bit; only
  the bench build's hardware test asks for greyscale (STICKY_EPAPER_WAVEFORMS §3.7). Label the one-bit half "on the Sticky"
  and the grey half a host greyscale render, never "full refresh".
- **A built sheet and a review specimen get the overlays too**, on a copy of the built frame: overlays on the mock's
  side alone measure the draft, not the build. They carry every band the draft's overlays carry, the footer's
  included, and a sheet for a kit page gets them as well.
- **Change and input are drafted as themselves** — the refresh brief (the `motion` skill); the input spec,
  `<screen>_input<n>.md`, and a prototype on the Sticky (`input-and-feedback`, INPUT §8).
- **With no precedent, options come before the draft** — when no FolloUp screen and no convention of the Sticky already
  does the job. Give two or three options that differ in kind (surface, structure or interaction model, never one
  value). Draw each at 480 × 800 in the real tokens with the states that tell them apart, and say what each gets the
  person and costs; the agent recommends one. The person's pick is recorded (§3); only the picked option is drawn as the
  full draft, and the yes goes on that draft. With a precedent, the draft follows it — consistency beats novelty.
- **No key legend and no instruction in any draft** — Welcome alone teaches the keys (DESIGN → Accessibility); a legend
  the code draws today is a defect to flag, never a precedent to copy.
- **A diagram or a sketch from `show-me` is no draft** — it explains a flow or places a new part; only a mock passes
  gate 1.
- **A change is a new draft, `n + 1`, and a new yes.**

## 5. The build

**Build from the approved draft's values, unchanged, and show the host frame beside the draft before asking for a yes, which is asked only when the frame differs.**

- **The values file is the build's input** — no value from memory, no value the draft did not fix, no suggestion from
  the draft's notes.
- **A layout that must differ is a new draft and a new yes**, never a quiet change during the build.
- **An approval answer that conflicts with the approved draft is a question for the person**, listed with the
  side-by-side — never settled by following either one.
- **DESIGN.md changes in the same change** — a new component's entry, a new contrast pair, an exception with its reason.
- **A diff that is not zero is first a scenario difference.** The mock's data may hold a row the build's model lacks; a
  state may be opened another way. Give the build's render the draft's inputs before reading the pixels as a build
  fault. A frame the build cannot reach is named, never drawn.
- **The side-by-side** — the host frame beside the draft, both at 480 × 800, in one image; read it, and fix or name
  every difference before showing it.
  - **The host frame** — the `host` check (`tests/host/run.sh`) draws each screen with the firmware's own code on LVGL's
    renderer, as the glass shows it: `build/host/<test>/*_partial.pgm` and `*_full.pgm`, and the screen audit's PNGs in
    `build/host/audit/`. `side_by_side.py` lays it beside the draft; `frame_diff.py` proves "0 px against the approved
    frames".
  - **A frame of the glass is evidence for gate 3, not a host frame** — `screenshot.py` returns the one-bit frame the
    last refresh drew, which shows the board's state, never its ghosting or its dither on the real glass.
- **A build at 0 px against the draft the person approved carries that yes** — once the checks pass, record it with
  `approve --kind built`, quoting their yes to the draft, and show the sheet without asking again (`[P]` 2026-12-23).
  Ask at gate 2 only when the built frame differs from the draft.
- **Every side-by-side is drawn from the current frames before the yes is asked** — a review round that changes a frame
  makes every sheet drawn before it stale.
- **The approved frames are a committed record** — `tests/host/approved_frames.sha` holds the hash of every frame the audit draws: each
  screen and overlay, the status line, each page of the kit. The screen audit fails on a frame that differs, one new or one gone. It fails too on a
  record that is missing, empty or malformed (the frames gate, DESIGN → Components → The kit → Layout pieces). A
  build that must move a frame has its yes at gate 2 first; only then does the run's `build/host/audit/approved_frames.proposed`
  replace the record, written with the Write tool, and the hand-over names each view that moved. A build with no yes for a moved
  frame leaves the record as it is, and the gate stays red.

## 6. The target

**Run the change on the Sticky, gather the evidence, and hand the person what only the glass shows.**

- **The bench-runner agent stages it** — `tests/bench/flash.py` flashes the app. `boot_check.py` reads the boot with
  the panel line and every device `ok`. `console_word.py key up|down|ok|hold` walks to the changed screen through the
  real input path; one extra press on a fresh screen only rings. `screenshot.py` takes the glass's one-bit
  frame as a PNG. Flashing and walking pass without asking, each logged (the `build-run-test` skill).
- **The walks** — each input in the order a person meets it:
  - **The key walk** — every screen reached and every action taken with UP, DOWN and OK alone, the first press only
    ringing, focus always seen, a held key walking at the glass's pace, holding OK recording.
  - **The touch walk** — each tap acting on the lift, a slide-off cancelling, each swipe turning one page, its key path
    beside it.
  - **Both boards** — a V1.0 and a V2.0 where the change reaches both, since their refreshes differ.
  - **What only the glass shows** — ghosting after many partials, the dithers and the 26 px words in the room's light
    and from where the Sticky hangs, a partial left part-way, the full refreshes' flashes, the buzzer's note.
- **The sign-off** — a walk that passed with a clean boot stands for it, recorded with `verify.py target`; what only the
  glass shows goes on the "Judge on the glass" list for the person, never claimed from code or a frame. What they report
  wrong goes back to the gate that owns it (§1).

## 7. The modes of UI work

**A UI agent or skill carries the gates in its own modes, so no session skips them.**

| Mode | May | Never |
| --- | --- | --- |
| Draft | Read the repo; render drafts and their values in a scratch folder from a scratch copy of the code; ask open questions | Edit the repo; build what nobody approved |
| Build | Build from a named, approved draft; run the checks and the host tests; make the side-by-side | Change a value the draft fixed; skip the side-by-side |
| Stage | Flash and walk the Sticky through the bench-runner; gather the frames and the log | Claim what only the glass shows; call it done before the walk passed |
| Review | Read the diff, the record of yeses, the checks and the host frames; score findings | Edit anything; overrule a decision the person recorded |

## 8. Reviewing a UI change

**A review reads in a fixed order — accessibility first — and ranks its findings the same way.**

1. **The scripts** — the design and token checks, the accessibility, layout, typography, motion, input and string
   checks, the `host` tests; a hit counts only on an added or changed line.
2. **The record** — each gate's yes, its file unchanged since, the draft's yes before the build (§3). A decision the
   person recorded is settled and never blocks.
3. **Accessibility** — contrast as the glass paints it on both refreshes, focus order and visibility, the key path to
   everything, the 64 px target, words on every control, no legend outside Welcome (the `accessibility` skill).
4. **DESIGN.md's principles**, then **tokens and components** (the `design-system` skill), then **layout** at 480 × 800
   with the ring's room (`design-system`, `references/layout-rules.md`), then **type** in Bitcount at its compiled sizes
   (`design-system`, `references/typography-rules.md`).
5. **The input model** — UP, DOWN, OK and touch, each with its tick and sound, against its input spec (the
   `input-and-feedback` skill, INPUT §8 and §10) — then **change on the glass**: what each change redraws and in which refresh (the
   `motion` skill).
6. **The gates** — built from the draft's values; the side-by-side shown.

- **Each finding**: the file and symbol, the rule broken with its source, the fix. Accessibility ranks highest.
- **What needs the glass** is listed for the person, never claimed from reading code.
