---
name: principles
description: The working principles behind every change to FolloUp's firmware for the reTerminal Sticky, carried in the skill (references/principles.md), with the blast radius (references/blast-radius.md — what a change could break outside its diff on the Sticky, such as a token in DESIGN.md and design_tokens.h, a route id, a console word a bench script sends, NVS on boards in use, the shared SPI bus, the LVGL lock, both display controllers — and the one fact it is safe because of, proven by running real code), each a named rule with when it applies, a test and what applying it leaves — Prove it on the real thing (the glass and the serial log on a V1.0 and a V2.0, never the build's exit code), Fix the root cause, Test the behaviour not the implementation (the two imagined edits; host tests through LVGL's real input), Explain the number (a refresh time with its controller, waveform, temperature and spread), Small steps each checked, Question the premise, Get the data shape first (the model before the screen), Model the domain (a screen's states as one value), Check at the boundary and trust inside, Separate before sharing (tasks, ISRs, the LVGL lock, the buzzer's one owner, the shared SPI bus), Make it safe to run twice (NVS, the boot), Keep it easy to read, Subtract before you add, Redesign as if it were always there, Move every caller then delete the old way (a token rename in one change), Build the lever, Experience first (on e-paper the refresh is the motion), Try more than one before committing, Ask only what only the person can answer, Keep the lesson in the structure, Guard the context window. Use before shaping code or data, when debugging, writing or reviewing a test, measuring a refresh or the heap, planning a migration or a multi-step change, after two failed fixes, before declaring a task done, when tempted to ask "should I?", when asked what a change could break or whether it is safe to merge, or when the person names a principle — "apply prove it works", "subtract before you add", "test behaviour".
user-invocable: false
metadata:
  scope: project
---

# Principles

The rules behind how a change to FolloUp's firmware is shaped, sequenced, proved and handed over. They are kept in this
skill at [references/principles.md](references/principles.md) (cited `PRINCIPLES §n`); this page condenses them into
one-line rules and says when each applies. FolloUp's docs in [docs/](../../../docs/), [DESIGN.md](../../../DESIGN.md)
and the person's recorded decisions win over a principle; the reference wins over this page — fix the page.

**The target.** A reTerminal Sticky: an ESP32-S3R8 with a 480 × 800 portrait e-paper glass in four grey levels, refreshed by
waveforms (SSD1677 on V1.0, SSD2677 on V2.0, one image for both), GT911 touch, the UP, DOWN and OK keys and a buzzer.
The reference's examples come from FolloUp's own code and docs.

**With the other skills.** The design skills carry the principles of their own field (HCI, accessibility, motion,
layout, type); these are the principles of the work itself. Experience first (PRINCIPLES §18) is the tie-breaker the
`ux-designer` and `ui-designer` skills apply; Try more than one (§19) is how the `ui-designer` skill's first gate offers
options before a draft with no precedent. It has no script — a principle is applied by judgment, and the checks that
enforce one belong to the skills that own them.

## When to use

- Before writing logic, a type, a stored format, a driver's frame or a screen's state.
- Debugging a failure — a crash, a ghost, a reset — or after a second fix fails for the same reason.
- Writing, reviewing or keeping a host test or a bench check.
- Measuring a refresh time, the internal heap or the binary's size.
- Planning a migration, a rename, a refactor, a screen's port or any multi-step change.
- Before declaring a task done, or reporting a result.
- Tempted to ask the person "should I do X?".
- The person names a principle to steer the work.
- "What could this break?", "is this safe to merge?", or before renaming a token, a route, a console word, a stored key
  or a format: [references/blast-radius.md](references/blast-radius.md).

## Rules

### Do

1. **Read a principle's section before applying it, and name each one that changed a decision, with the decision**
   (PRINCIPLES §1).
2. **Prove it on the real thing** — the screen on the glass, the serial log, the stored value, on both boards when the
   refresh or a driver changes; suspect the observation before the system (PRINCIPLES §2).
3. **Fix the first place the system went wrong**, after reproducing it; a guard is a fix only when the state it handles
   is legitimate (PRINCIPLES §3).
4. **Keep a test that fails when the behaviour breaks and passes when only the internals change**; drive LVGL's real
   input in a host test (PRINCIPLES §4).
5. **Name what limits a measured number and rule out what else it could be measuring** — the controller, the
   waveform, the temperature, a full counted as a partial — before reporting it (PRINCIPLES §5).
6. **End each unit of work in a check, and start the next only when it passes**; beside each step left for later,
   say what the person will notice missing until it lands (PRINCIPLES §6).
7. **After two failed fixes on one assumption, write the assumption down and test it** before a third (PRINCIPLES §7).
8. **Settle the data shape before the logic**, and the groundwork before the features (PRINCIPLES §8).
9. **Encode a repeated rule in one structure** — a screen's states as one value, not booleans that must agree
   (PRINCIPLES §9).
10. **Parse input once where it enters, and trust the types inside** (PRINCIPLES §10).
11. **Give each concurrent writer its own target before adding a lock**; LVGL under its lock, never from an ISR; one
    owner for the buzzer and for each device on the shared SPI bus (PRINCIPLES §11).
12. **Make every state-changing step converge however often it runs and wherever it stopped** (PRINCIPLES §12).
13. **Cut the layers a reader must trace and the state they must hold** (PRINCIPLES §13).
14. **Delete the dead weight first, then make the smallest change that does the job** (PRINCIPLES §14).
15. **Fit a new requirement into the design as if it had always been there** (PRINCIPLES §15).
16. **Migrate every caller of a replaced function, token or component, and delete the old one in the same change** —
    unless it lives outside the code (PRINCIPLES §16).
17. **Build the small script that does or proves non-trivial work** (PRINCIPLES §17).
18. **Choose the person's experience over the builder's convenience** (PRINCIPLES §18).
19. **For a decision with no precedent, compare two or three options** before choosing (PRINCIPLES §19).
20. **Proceed on what is reversible; ask only about cost, taste and direction**, once, with the options and your pick;
    flashing and walking a Sticky are logged, not asked, and an eFuse is never asked for (PRINCIPLES §20).
21. **Turn a mistake made twice into a check that fails, before writing it as advice**; prove the check fails on the
    real mistake (PRINCIPLES §21).
22. **Keep bulk out of the conversation** — search, then read the range; long output through a wrapper (PRINCIPLES
    §22).

### Never

- **Cite a principle that changed no decision** — the citation then claims work that was not done (PRINCIPLES §1).
- **Apply a principle over the project's own rule or the person's decision** — raise the conflict instead
  (PRINCIPLES §1).
- **Call a task done on a proxy** — a green build, a compile, a host test alone for what only ink shows, a helper's
  summary (PRINCIPLES §2).
- **Hide a bug behind a guard, a retry, a clamp or a longer timeout** (PRINCIPLES §3).
- **Compute a test's expected value with the code under test** (PRINCIPLES §4).
- **Report a number without its run count, spread and limiter** (PRINCIPLES §5).
- **Leave a compatibility layer behind an internal rename** (PRINCIPLES §16).
- **Ask the person what reading, running or a prototype can answer** (PRINCIPLES §20).

## Procedure

### Applying the principles to a task

1. **Match the task to the When lines** — the index in the reference's contents table; usually two to four apply.
2. **Read each matching section in full.**
3. **Do the work the section asks for**, and keep what it leaves: a test, a script, a written premise, a measurement
   with its spread.
4. **In the hand-over, name each principle that changed a decision**, with the decision — one line each.

### When the person steers by name

1. **Find the section** by its name or its number.
2. **Do what it says on the work in hand**, and say which decision it changed.
3. **If the principle does not fit the task**, say why in one line instead of applying it for show.

## Checks

No script reads a principle; these are read.

- [ ] Each principle named in the hand-over has the decision it changed (PRINCIPLES §1)
- [ ] "Done" rests on the real result, and what was not checked is named (PRINCIPLES §2)
- [ ] Each new or changed test survives both imagined edits (PRINCIPLES §4)
- [ ] A reported number carries its run count, spread and limiter (PRINCIPLES §5)
- [ ] A replaced internal name has no callers and no compatibility layer left (PRINCIPLES §16)
- [ ] A repeated mistake became a check before it became words (PRINCIPLES §21)

## Traps

- **A hand-over cites five principles and changes nothing** → names used as decoration → cite only what changed a
  decision (Do 1).
- **The fix passes the check and the bug comes back** → the symptom was guarded, not the cause → find the state's
  origin (Do 3).
- **A deleted component's words still taught by the kit** → the sweep searched for its name alone → grep the console
  words, screens and routes it owned too ([blast radius](references/blast-radius.md) → Traps).
- **Every refactor breaks a dozen tests that check nothing a user sees** → tests pinned to internals → rewrite them
  against the interface (Do 4).
- **A partial "twice as fast" that vanishes on the next run** → the other controller, another temperature's waveform,
  or a full refresh in the count → name the board, the waveform and the spread (Do 5).
- **A screen right in the host test and wrong on the glass** → the frame proves the layout, not the ink → look at the
  glass, on both boards when the refresh changed (Do 2).
- **A third fix on the same theory** → the premise was never tested → write it down and test it (Do 7).
- **A setting lost on every board after an update** → an NVS key renamed as if it were internal → migrate stored data
  (Do 16; PRINCIPLES §12).
- **The agent stops every few minutes to ask** → reversible steps treated as the person's call → proceed and report
  (Do 20).

## Sources

| Topic | Where |
| --- | --- |
| Every principle, its test and its sources | [references/principles.md](references/principles.md) |
| What a change could break outside its diff, and its proof | [references/blast-radius.md](references/blast-radius.md) |
| The firmware's shape, the hardware, the refresh, the tokens and the screens the examples come from | [APP_ARCHITECTURE](../../../docs/APP_ARCHITECTURE.md), [STICKY_HARDWARE_SPECS](../../../docs/STICKY_HARDWARE_SPECS.md), [STICKY_EPAPER_WAVEFORMS](../../../docs/STICKY_EPAPER_WAVEFORMS.md), [STICKY_DESIGN_TOKENS](../../../docs/STICKY_DESIGN_TOKENS.md), [FOLLOUP_UI_PORT](../../../docs/FOLLOUP_UI_PORT.md) |
| Principles as named rules an agent cites | pstack, a Cursor plugin by Lauren Tan (MIT licence) |
