---
name: ui-designer
description: Designs, builds and reviews FolloUp's UI on the reTerminal Sticky's 480 × 800 e-paper glass (one bit a pixel on every product refresh, partial or full, UP, DOWN and OK, GT911 touch, a buzzer, no screen reader) through three gates, carried in the skill (references/gates.md) — a draft the person says yes to before any code (a mock at 480 × 800 at one bit a pixel and as a host greyscale render, rendered on LVGL's real widgets in DESIGN.md's tokens and Bitcount compiled at one bit a pixel, with its values file, component list, states, focus order, accessibility decisions and spacing overlays; options first when nothing in FolloUp sets a precedent; a refresh brief; an input spec and a prototype on the Sticky), the screen built from the draft's values and its host frame (build/host/**, the host check) shown beside the draft with side_by_side.py and proven with frame_diff.py, then the glass — the bench-runner agent's flash, boot check, key walk and screenshot.py frame on a V1.0 and a V2.0, a passing walk standing for the sign-off — with each yes and each no recorded against the file it names by verify.py, and the review of a UI change in a fixed order, accessibility first, scored on R1–R20 with screen_audit.py's measured proxies. Reads DESIGN.md and applies the accessibility, design-system (with its layout and typography rules), motion, input-and-feedback, show-me and ux-content skills. Read first for any UI work. Use when designing, adding, changing or reviewing a screen, component, style, glyph, refresh, input behaviour or piece of copy, drawing a mock, porting a screen onto the kit, before committing UI work, or when asked "is this screen right?".
metadata:
  scope: project
---

# UI designer — the three gates

The three gates every piece of FolloUp's UI passes — a draft, the built frame beside it, the glass — each its own step
with its own yes, and the review of a UI change. How the gates work and why is kept in this skill at
[references/gates.md](references/gates.md) (cited `DESIGN_GATES §n`); this page holds the rules and the steps. **Read
this first for any UI work, then [DESIGN.md](../../../DESIGN.md)** — its principles and tokens, which every draft and
every build takes its values from — and the skills every gate applies: `accessibility` (contrast on both refreshes,
focus by keys, the 64 px target, the floors), `design-system` (tokens, components, exceptions; its layout rules for the
regions, spacing and the ring's room; its typography rules for roles, hierarchy and Bitcount's compiled sizes),
`motion` (what each change redraws and in which refresh), `input-and-feedback` (what each key and touch does and the
sound it gives), `show-me` (the mock) and `ux-content` (the words). DESIGN.md wins over this skill; the reference wins
over this page.

**The target.** The reTerminal Sticky's e-paper glass, 480 × 800 portrait, one to one, at 235 ppi (DESIGN → Layout →
The one glass): every product refresh at one bit a pixel with greys as dithers (four levels only on the bench build's
greyscale refresh, STICKY_EPAPER_WAVEFORMS §3.7), UP, DOWN and OK with GT911 touch, the buzzer's sounds, no screen
reader. Two boards run one image — a V1.0 on the SSD1677 and a
V2.0 on the SSD2677 — and their refreshes differ (STICKY_EPAPER_WAVEFORMS §4).

`V` below is `python3 .agents/skills/harness/scripts/verify.py`: it records each yes and each no, and `finish` refuses a
hand-over that skipped a gate.

## When to use

- Designing a screen, component, state or flow: a draft for the person's yes before any code (gate 1).
- Porting a screen onto the kit, or turning a design the person handed over into code.
- Adding or changing a screen, a component, a style, a glyph or copy — anything in `UI_PATHS`.
- A change that redraws differently, or how a key or touch behaves: a refresh brief or a prototype on the Sticky for
  the person's yes before it is built.
- Reviewing a UI change, or asked "is this screen right?" before a commit.

## Rules

### Do

1. **Design from DESIGN.md** — where its principles rank, the higher-ranked one decides between two good options;
   every value is one of its tokens; every pair is in its contrast pairs on both refreshes, or is added there before
   the build.
2. **Agree the look on a draft before any code** — gate 1; only the person's yes, naming the draft
   (`<screen>_mock<n>.png`), passes it, recorded against that file; a yes from an earlier task is recorded again
   (DESIGN_GATES §2, §3).
3. **Draw the draft as a mock with the `show-me` skill** → Making a mock — in the scratchpad, at 480 × 800 in its
   partial and its full form, rendered on LVGL's real widgets from a scratch copy of the code, in DESIGN.md's tokens and
   Bitcount compiled at one bit a pixel, every state that changes the layout — never as a change to the product
   (DESIGN_GATES §4).
4. **Write the draft's values down beside it** — `<screen>_mock<n>.md`, as `show-me` → Making a mock lists: each
   element's component, tokens, states, the focus order, and each text's contrast against what the glass paints under
   it on each refresh (DESIGN_GATES §4).
5. **Build from the approved draft's values, unchanged** — a layout change is a new draft and a new yes, back at gate 1
   (DESIGN_GATES §5).
6. **Show the built frame beside the draft** — the host frame the `host` check draws from the firmware's own code
   (`build/host/**`, `*_partial.pgm` and `*_full.pgm`), at 480 × 800, side by side, read against the draft before
   showing it; the person's yes on it is gate 2 (DESIGN_GATES §5). Compare only what is new or changed since the
   person's last built yes; frames they already said yes to and that did not change are not measured again. A build at
   0 px against the approved draft carries the draft's yes once the checks pass: record it with `approve --kind built`
   quoting that yes, show the sheet, and ask only when the frame differs (DESIGN_GATES §5).
7. **Take each answer back to the gate that owns it** — look and words to gate 1; a logic, layout or focus fault to
   gate 2; the glass, the refresh's pace and how a press feels to gate 3 (DESIGN_GATES §1).
8. **Reuse before making** — a widget from `components/widgets` first; a second caller moves a one-off into the kit in
   the same change (the `design-system` skill).
9. **Design for UP, DOWN and OK first, then touch** — every action has a key path; every swipe a key that does the same;
   the focus order is part of the draft (the `accessibility` skill). What each key and touch does, and the sound it
   gives, is the `input-and-feedback` skill's (INPUT §2–§7).
10. **Draft change on the glass as itself** — nothing animates; where a change redraws differently, the refresh brief
    first — what changes, in which refresh, over which area (the `motion` skill); a press the person feels — a hold, a
    double press, a swipe — gets its input spec, `<screen>_input<n>.md`, and a prototype on the Sticky
    (`input-and-feedback`, INPUT §8).
11. **Draft copy as copy** — the words in place in the draft, written to the `ux-content` skill's rules (the
    `ux-designer` agent writes them in its write mode, and judges them on every UI change); a change to meaning is the
    person's.
12. **Ask the open questions with concrete outcomes** (`show-me` → Making a mock); never guess a behaviour the Sticky
    can show, and never put a rule FolloUp already states (DESIGN.md, AGENTS.md, a doc) as a question — apply it in the
    draft and name it in the values file. This is for one question inside a design; a design with no precedent starts
    from options (Do 13).
13. **For a screen or component with no precedent, offer two or three options that differ in kind before the full
    draft** — surface, structure or interaction model, never one value; each at 480 × 800 with what it gets the person
    and what it costs; recommend one. The person picks, then the picked option becomes the full draft and takes the
    yes; with a precedent — a FolloUp screen or a convention of the Sticky — follow it in one draft (DESIGN_GATES §4).
14. **Learn from every no** — read the Learned table in [.agents/rubrics/ui-designer.md](../../rubrics/ui-designer.md)
    before a draft and repeat none; when the person says no to an option, a draft or the built frame, record it in their
    words — what it is about and where the lesson goes, most often a learned item: what in a draft predicts it and what
    to do instead — before drawing the next (DESIGN_GATES §2, §3).
15. **Draw spacing overlays on every mock, built sheet and review specimen**, on a copy beside the clean frame —
    margins yellow or orange, padding green, on every element the frame shows, each band labelled in px (`show-me` →
    Making a mock; DESIGN_GATES §4).

### Never

- **Take a request to build a UI, a silence, a judge's pass or a check that passed as the person's yes** — only their
  yes, naming the draft, approves (DESIGN_GATES §2). A fix the person names ("the eye needs to be smaller") is a
  request, not a yes to a size: draw the options at 480 × 800 and build the one they choose. Building the eye at a
  size no one saw drew "now too small … you've never shown me a draft" (2026-12-22).
- **Write production code just to get the first picture, or put a draft in the repo** — the draft lives in the
  scratchpad, and an approved one in `.cache/mocks/<screen>/`.
- **Change a layer the person did not ask for** — a request for one layer (type, spacing, a grey) leaves every other
  layer pixel-identical, and the mock proves it with a per-control pixel diff against today's host frame.
- **Change a value at gate 2 that the draft fixed** — a different layout is a new draft and a new yes.
- **Claim how it looks or feels on the glass from reading code or a frame** — ghosting, the dithers, the 26 px words in
  the room's light, the refresh's pace, how a press and the buzzer feel are the person's, or the walk's, at gate 3.
- **Build more than the approved draft draws** — a suggestion in the draft's notes or in the mock-mode report ("redraw
  the Wi-Fi arcs") is not approved: it goes back to a draft and the person's yes before it is built, and the gate-2
  sheet shows 0 px against the draft for every control the draft drew. A departure from the approved draft is fixed in
  the build to match, or redrawn as a new draft for a yes — never offered to the person as a built yes.
- **Fold an addition into a port** — a port holds the old screen's items; anything more is shown to
  the person as an addition.
- **Call an element exempt from contrast unless it is disabled, decorative or a logotype** (the `accessibility`
  skill).
- **Use a grey, size or duration that is not a token** — or register it under DESIGN → Exceptions with its reason (the
  `design-system` skill).
- **Draw a key legend or an instruction on any screen but Welcome** — no "UP or DOWN steps", "OK keeps", "Hold OK
  cancels", "Tap each corner mark" in a footer, sheet, roller, dialog, empty state or caption, in any mock or build.
  The rule covers every screen and overlay — the host's kit page and the "Shut down device?" dialog included —
  and a hint the build once allowed is no precedent. The Sticky has no screen reader: an accessible name is never drawn
  as text, and words on the glass never stand in for one (ACCESSIBILITY §14). A legend the existing code draws, or a
  doc line that defers its removal, is a defect to flag, never a precedent to copy. Welcome, the onboarding carousel,
  is the one screen that teaches the keys (DESIGN → Accessibility).

## Procedure — the three gates

UI work passes three gates, each a separate step with its own yes (DESIGN_GATES §1). A design the person handed over
starts at gate 2 — `V decision "design given: <where>"`.

| Gate | Settles | Artifact | Passes when |
| --- | --- | --- | --- |
| 1. Draft | Layout, look, words; what changes on the glass; how each key and touch behaves | `<screen>_mock<n>.png` at 480 × 800 in its partial and full forms, its overlay copy and its `.md`, in the scratchpad; `<screen>_motion<n>.md`, the refresh brief; `<screen>_input<n>.md` and its prototype on the Sticky | The person's yes names the draft — `V approve <file> --kind mock\|motion\|copy` (DESIGN_GATES §3) |
| 2. Built | That the real screen holds the draft and passes the checks | The screen built from the draft's values; `<screen>_side<n>.png`, the host frame beside the draft | The checks pass, then the person's yes on the side-by-side — `V approve <png> --kind built`; at 0 px against the draft, the draft's yes carried (Do 6) |
| 3. Glass | Ghosting, the dithers, the words in the room's light, the refresh's pace, each key and touch, the buzzer | The bench-runner's flash, boot check, key walk and `screenshot.py` frames on a V1.0 and a V2.0 | The person's sign-off — `V signoff "<their words>"` — or a passing walk that stands for it |

### Gate 1 — the draft (no repo edits)

Input: a described screen, component or flow. Everything here is written in the scratchpad.

1. **Read what exists** — the approved UX brief for a new flow, feature or screen (the `ux-designer` skill), whose flow,
   states and behaviour the draft follows; DESIGN.md's principles, tokens and components; the screens nearby; for one
   of FolloUp's screens, its section in FOLLOUP_APP; for a port, the old screen's code and its list of items; today's
   host frame when it is a change; and the Learned table in [.agents/rubrics/ui-designer.md](../../rubrics/ui-designer.md) — each a pattern the person
   said no to or found wrong, and what in a draft predicts it — the draft repeats none of them (Do 14).
2. **Choose the surface and each control by what it does** — a screen, a sheet, a dialog, a toast; a choice of few is
   a list of rows stepped by UP and DOWN, a value a roller or a slider opened by OK and stepped, an action that cannot
   be undone asks in a dialog that opens on Cancel (the `design-system` skill → choose the control).
   - **No precedent — no FolloUp screen and no convention of the Sticky does this job — draw two or three options
     first** (Do 13): each `<screen>_option<a|b|c>.png` at 480 × 800 in DESIGN.md's tokens, with the states that tell
     them apart and a line on what it gets the person and what it costs. Show them with your recommendation and why,
     and stop. Record the pick (DESIGN_GATES §3), then carry on from step 3 with the picked option only.
3. **List the components top to bottom** — each element's widget (existing ones first), its DESIGN.md tokens and
   states; any off-scale value with its reason, for DESIGN → Exceptions.
4. **Write the focus order and the input map** — every stop UP and DOWN reach, in order, and what OK, a hold, a tap and
   a swipe do on this screen, from the `input-and-feedback` skill.
5. **Settle the accessibility decisions** — the `accessibility` skill's "Deciding a screen's accessibility, before it
   is built": contrast pairs on both refreshes (its `contrast.py` for a new one), focus on open and close, a word on
   every control, the 64 px targets, the key path to everything, what is said on the glass and in sound, and that
   nothing leaves on a timer but a toast's outcome, a password's last character and a hands-free recording's save sheet,
   and no other control or entry times out.
6. **Settle the layout at 480 × 800** — the `design-system` skill's layout rules (`references/layout-rules.md`),
   "Deciding a screen's layout": the status bar, the optional status band, the content inside `spacing.edge`, the
   footer, pages in place of scroll, spacing tokens by role, room for the ring's 8 px reach — written into the values
   file as its layout spec.
7. **Give each text its role** — the `design-system` skill's typography rules (`references/typography-rules.md`),
   "Choosing type for a screen": role, emphasis, the 24 characters of `body` a line, wrap and numbers, every glyph in
   Bitcount's compiled ranges, the large-text room — written into the values file as its type spec.
8. **Draw the draft** with the `show-me` skill → Making a mock, and save it as `<screen>_mock<n>.png` — partial and full
   — with its overlay copy and its values in `<screen>_mock<n>.md`. Look at the picture yourself, at 480 × 800 and at
   the Sticky's physical size; fix every contrast failure before showing it.
9. **When a change redraws differently, write its refresh brief** (the `motion` skill → Deciding how a change shows);
   **a press the person feels gets its input spec and a prototype on the Sticky** (the `input-and-feedback` skill →
   Specifying input).
10. **Show the draft and stop.** The gate passes when the person's yes names it, recorded against the file
    (DESIGN_GATES §3). A change is a new draft, `n + 1`, and a new yes. **A no is recorded first** —
    `V decline <file> "<their words>" --kind … --about <area> --route <route>` — then the next draft (Do 14).

### Gate 2 — the built frame

1. **Build from the draft's values, unchanged** (Do 5), with the kit's widgets; tokens only.
2. **Update DESIGN.md in the same change** — a new component's entry, a new contrast pair, an exception and its reason,
   each in its DESIGN.md section, then CONTRAST and the token header (the `design-system` skill).
3. **Run the checks** — `V run`: the design and token checks, the accessibility, layout, typography, motion, input and
   string checks, the build and the `host` tests; leave no new hit.
4. **Put the host frame beside the draft** — the `host` check draws the screen with the firmware's own code
   (`build/host/<test>/*_partial.pgm` and `*_full.pgm`; the screen audit's PNGs in `build/host/audit/`). Lay it beside
   the draft in one image, `<screen>_side<n>.png`, with [scripts/side_by_side.py](scripts/side_by_side.py): the draft
   (cropped with `path@x,y,w,h`) beside the built frame at 1:1 and 2×, a diff panel, a px table per `--region`, and the
   spacing overlays from `--spacing`. Prove "0 px against the approved frames" with
   [scripts/frame_diff.py](scripts/frame_diff.py) — two frames or two folders, PNG or PGM, per file and per region,
   `--json` for the record. Use these two rather than a sheet or diff script of your own. Read the sheet: every
   difference from the draft is fixed or named, and a diff that is not zero is first checked as a scenario difference
   (DESIGN_GATES §5).
5. **Ask for a review** — the judges `V run` names, the `ui-designer` agent in review mode among them. Once every judge
   has reported, fix all their findings in one pass, with every sheet the fixes need, and ask the person their
   questions as one set; then the judges look once more, at the delta — never a pass and a round per judge.
6. **Show the side-by-side and stop.** The gate passes when the checks pass and the person says yes to it, recorded
   against the file; a frame at 0 px against the approved draft carries the draft's yes, recorded without asking
   (Do 6). A layout change goes back to gate 1; a no is recorded as one (Do 14).

### Gate 3 — the glass

1. **Run it on the Sticky** — the `bench-runner` agent flashes the build, runs the boot check, walks to the changed
   screen with `console_word.py key` (one extra press on a fresh screen, which only rings), and takes each state with
   `screenshot.py`, on a V1.0 and a V2.0 where the change reaches both; flashing and walking pass without asking, each
   logged (`build-run-test` → Run on the target, A walk that signs off). Record it with `V target`.
2. **Hand over the evidence, then what only the glass shows** for each changed screen: the frames and what each shows,
   the key walk and the touch walk, and the "Judge on the glass" list — ghosting after many partials, the dithers and
   the 26 px words in the room's light and from where the Sticky hangs, the refresh's pace, the buzzer (DESIGN_GATES §6).
3. **The gate passes on the person's sign-off**, in their words, or on a walk that passed with a clean boot, which
   stands for it (DESIGN_GATES §2, §3). What they report wrong is a finding, routed back to the gate that owns it
   (Do 7).

### Review a UI change (read-only)

Input: a diff — `git diff`, `git diff <base>...HEAD` — or the paths given. Read every changed UI file in full, and the
record of yeses first (`V status`): the person's approvals and decisions are settled, never blocking. Score each step
against [references/rubric.md](references/rubric.md) (UI_REVIEW_RUBRIC) and the Learned table, with the screen audit's
measured proxies, and return its report.

1. **Run the script checks** (Checks, below) on the changed UI files; a hit is a finding only on an added or changed
   line.
2. **Judge what no script can, in DESIGN_GATES §8's order** — the record of yeses, accessibility, DESIGN.md's
   principles, tokens and components, layout and type through the `design-system` skill's layout and typography
   reviews, the input model — keys, focus, touch and each press's sound — through the `input-and-feedback` skill's
   review (INPUT §10), change on the glass through the `motion` skill's review, then the gates.
3. **Rank the findings, accessibility highest**; each one the file and symbol — the rule broken — the fix.
4. **List what needs the glass** — gate 3's hand-over list; never claim it passed from reading code.

## Checks

```sh
python3 .agents/skills/design-system/scripts/design_check.py               # DESIGN.md's pairs and tokens
python3 .agents/skills/design-system/scripts/token_check.py <files>        # literals in UI files
python3 .agents/skills/accessibility/scripts/a11y_check.py <files>         # accessibility patterns
python3 .agents/skills/design-system/scripts/layout_check.py <files>       # layout patterns
python3 .agents/skills/design-system/scripts/typography_check.py <files>   # typography patterns
python3 .agents/skills/motion/scripts/motion_check.py <files>              # motion patterns
python3 .agents/skills/input-and-feedback/scripts/input_check.py <files>   # input and feedback patterns
python3 .agents/skills/ux-content/scripts/ux_lint.py <files>               # the words
python3 .agents/skills/ui-designer/scripts/screen_audit.py                 # the judges' measured proxies, from the host frames
python3 .agents/skills/ui-designer/scripts/frame_diff.py <approved> <built> --region name=x1,y1,x2,y2  # px differing
python3 .agents/skills/ui-designer/scripts/side_by_side.py --draft <img@x,y,w,h> --built <frame> --out <sheet>
python3 .agents/skills/ui-designer/scripts/frame_diff.py --selftest        # its own cases
python3 .agents/skills/ui-designer/scripts/side_by_side.py --selftest      # its own cases
python3 .agents/skills/ui-designer/scripts/screen_audit.py --self-test     # its own cases
```

- [ ] Gate 1: a draft the person said yes to, by name, recorded against its file, before the first repo edit — or
  their recorded "design given" or "no visible change" (Do 2)
- [ ] The draft at 480 × 800 in its partial and full forms, on LVGL's real widgets, in Bitcount compiled (Do 3)
- [ ] With no precedent: two or three options that differ in kind, a recommendation, and the person's pick recorded
  before the full draft (Do 13)
- [ ] Every no the person gave is recorded in their words and routed, and no draft repeats a learned item (Do 14)
- [ ] Spacing overlays on the mock, the built sheet and any review specimen (Do 15)
- [ ] Gate 2: the screen built from the draft's values; the checks pass; the person said yes to the side-by-side of
  the host frame and the draft, or it is 0 px against the draft and carries that yes (Do 5, Do 6)
- [ ] Gate 3: the bench-runner's frames and walks for each changed screen, on a V1.0 and a V2.0 where it reaches both,
  and what only the glass shows handed over
- [ ] The record checked before the hand-over: every gate's yes, each file's hash unchanged (`V finish` shows no open
  gate)
- [ ] (script) The design check at 0, and no literal on a changed UI line
- [ ] (script) No accessibility, layout, typography, motion, input or string hit on a changed UI line
- [ ] The layout spec in the draft at 480 × 800, the ring's room kept, and the build equal to it
- [ ] The type spec in the draft — each text's role from DESIGN.md — every glyph its strings use in the compiled fonts
- [ ] The change follows DESIGN.md's principles, and every value is one of its tokens (Do 1)
- [ ] Every text and glyph pair meets its contrast floor on both refreshes, against what the glass paints
- [ ] Every action reachable by UP, DOWN and OK, the focus order written, every touch with its key path (Do 9)
- [ ] No key legend or instruction on any screen but Welcome
- [ ] A change that redraws differently has its approved refresh brief; a press the person feels has its input spec,
  an approved prototype and its walk on the Sticky (Do 10)

## Traps

- **A long build rewrites a repo file with `sed -i` or a Python snippet** → a mechanical change across many lines or
  files tempts a script, even when the brief says edit tools only → make it several Edit calls, or one Write of the
  whole file; the guard refuses an in-place edit, a script that writes a repo file, and a copy, move, link or
  install over one (AGENTS.md rule 12).
- **A widget drawn outside its host never shows** → LVGL clips a child to its parent's area plus the parent's
  draw-size reach (`LV_EVENT_REFR_EXT_DRAW_SIZE`) → a part that stands outside its host, such as a ring, widens the
  host's reach to cover it, and the built frame is checked for it beside the draft.
- **A focus ring is cut off in a page or a list** → the container's padding was set for the look, under the ring's
  8 px reach → give every clipping parent room for the ring on each side (`ui::LetRingOut`), and turn the page to a ringed stop in the
  still (FOCUS §7; the `design-system` skill's layout rules).
- **The built frame drifts from the draft** → it was built from memory or from other values → build from
  `<screen>_mock<n>.md`; a layout that must differ is a new draft and a new yes, never a quiet change at gate 2.
- **The built frame differs from the mock by a few pixels** → the mock's data or the way a state was opened differed →
  give the build the draft's inputs first (DESIGN_GATES §5).
- **The yes came after the code** → the build started before the draft was approved (`V finish` says the yes came
  after the first run that built it) → draft, take the yes, and rebuild from the draft's values.
- **A look only the glass can show skips the draft** → the person picked an approach (a dither, a refresh mode) and it
  went straight into the build → the first specimen on the Sticky is the draft: show it, take the yes naming it, and
  only then build past it.
- **The draft passes contrast but the glass fails** → the draft measured the full-refresh grey, the partial paints it
  as a dither or solid → measure each refresh as the glass paints it (`contrast.py --refresh partial` and `full`).
- **Text fits in the draft and wraps on the glass** → the draft used another font, size or line height → render it on
  LVGL with Bitcount compiled at its pixel size, and test the longest string at gate 1.
- **The mock looks right on the monitor and small at the Sticky** → it was judged scaled up → judge it at the glass's
  physical size, from where the Sticky hangs.
- **A key legend creeps into a mock** → the existing widget draws one, or a doc says it stays "until Help ships", and
  the draft copies the code → draw what the rule says, not what the code does: no legend, and flag the code's legend as
  a defect.
- **A ported screen gains items the old screen never had** → a draft or brief for another purpose (a demo page, a
  bench tool) was folded into the port, and the build followed the draft → a port holds the old screen's items and
  nothing more; read the old screen's code for its list of items before the build, and show any addition from another
  brief to the person as an addition, never folded in.
- **A frame looks right and the glass looks wrong** → `screenshot.py` returns the one-bit frame sent to the glass, never
  its ghosting, its ink or a pixel left part-way → the glass, at gate 3.
- **The yes is only in the chat** → nobody can check it against the file later → record it with the file's hash
  (DESIGN_GATES §3).

## Sources

| Topic | Where |
| --- | --- |
| The gates, the yes, the record, drafting, building, the glass, review | [references/gates.md](references/gates.md) |
| How a review is scored: verdict, evidence, R1–R20, the screen audit, the report | [references/rubric.md](references/rubric.md) |
| How the experience works — the UX brief, flows, states, the laws of UX | The `ux-designer` skill |
| Principles, tokens, contrast pairs, components, the one glass | [DESIGN.md](../../../DESIGN.md) |
| Each role on both refreshes, the token header, the refresh policy | [CONTRAST](../design-system/references/contrast.md); [DESIGN_BRIEF §15](../design-system/references/brief.md#15-tokens-in-code); [STICKY_EPAPER_WAVEFORMS §3.7](../../../docs/STICKY_EPAPER_WAVEFORMS.md#37-the-refresh-policy-what-counts-what-draws-full-what-waits) |
| The refreshes and their measured times | [STICKY_EPAPER_WAVEFORMS](../../../docs/STICKY_EPAPER_WAVEFORMS.md) |
| FolloUp's own screens, how each is built, the decisions behind them | [FOLLOUP_APP](../../../docs/FOLLOUP_APP.md) |
| Contrast, focus, target size, the floors | The `accessibility` skill |
| Tokens, components, exceptions; layout and typography rules | The `design-system` skill |
| What each change redraws, and in which refresh | The `motion` skill |
| What each key and touch does, and the sound it gives | The `input-and-feedback` skill |
| The mock, the sketch, the diagram | The `show-me` skill |
| The words | The `ux-content` skill |
| Flashing, the boot check, the key walk, the glass's frame | The `build-run-test` skill and the `bench-runner` agent |
