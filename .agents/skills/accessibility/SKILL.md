---
name: accessibility
description: >-
  The accessibility floors every FolloUp screen meets on the reTerminal Sticky's 480 × 800 e-paper glass — four grey levels, partial and full refreshes, the UP, DOWN and OK keys, GT911 touch, a buzzer, no screen reader, no speech, no haptics — from WCAG 2.2 AA read for closed functionality under EN 301 549, carried in the skill (references/criteria.md) with how to meet and test each in the firmware — text 4.5:1 and non-text 3:1 measured as the glass paints them on each refresh and as a dither's average, with contrast.py (--refresh partial|full, dithers by name); grey never the only signal; sizes at 235 ppi, nothing under caption's 26 px, a large-text mode; the visible word as each control's name; every action by the three keys, focus order, the ring outside on LV_STATE_FOCUS_KEY, overlays and hidden content (one LVGL group per screen and overlay); the 64 px target on GT911, acting on the lift, slide-off, a key path for the swipe and every gesture; holding OK, a double press and key repeat as timings; no time limits; nothing animates, and a full refresh's flash never back to back; errors in words with sound; the status line and the toast seen and heard without focus; no screen reader, so visible words and the buzzer's eight sounds, no instructions but Welcome, and DESIGN.md's conformance table; the three keys found by touch; every criterion mapped; the focus model in references/focus.md — the position apart from the ring, the first press only rings, a touch takes the ring off and keeps the place, overlays and focus back to the opener, the page turned to the ring, the ring's reach and room, what takes focus, who takes an input, building it once in the router; the walks on a V1.0 and a V2.0; and a11y_check.py for the patterns FolloUp's LVGL C++ can show. Use when designing or reviewing a FolloUp screen, picking a grey or a dither for words or a mark, making a control or an overlay, wiring a key or a touch to a screen, adding a hold, a timer or a refresh, or asked "is this accessible?" or "does this pass contrast?".
metadata:
  scope: project
---

# Accessibility

The floors every FolloUp screen meets on the reTerminal Sticky, and how to check each one. The floors and their
reasons are WCAG 2.2 at level AA, read for a device with no accessibility API under EN 301 549's closed-functionality
clauses, kept in this skill at [references/criteria.md](references/criteria.md) (cited `ACCESSIBILITY §n`), with the
focus model that meets the focus floors at [references/focus.md](references/focus.md) (cited `FOCUS §n`); this page
indexes them — each rule is one line citing the § that holds it — and holds the steps: the Procedure and the Checks.
A reference wins if this page and it disagree — fix this page.

**The device.** An ESP32-S3R8 draws with LVGL 9 on a 3.97-inch 800 × 480 e-paper glass, held portrait at 480 × 800,
235 ppi — an SSD1677 on a V1.0 board, an SSD2677 on a V2.0. The glass shows four greys only on a greyscale full
refresh; every other refresh is one bit a pixel, so a grey reaches a UI element only as a dither, and nothing animates
(DESIGN → Colors, DESIGN → Motion). The inputs are three keys — UP, DOWN and OK, the power key — and the GT911 touch
glass; the feedback is the glass and a buzzer's eight sound words. There is no screen reader, speaker, haptic motor or
system setting. The design that meets these floors is [DESIGN.md](../../../DESIGN.md), with its conformance table in
DESIGN → Accessibility → Conformance, and a floor it sets above AA wins over this skill's.

**In this repo.** `a11y_check.py` reads the C and C++ files `UI_PATHS` in `.agents/project.py` names, and says so when
it read none; `contrast.py` needs nothing, and the `design-system` skill's design check takes its contrast formula from
it. Both need git and Python 3.9+. The `ui-designer` skill applies these floors at its three gates; `design-system`
keeps the pairs in CONTRAST §2; `input-and-feedback` holds what each key and touch does and how the buzzer
answers it; `motion` holds the refresh and finds anything that animates; and the `harness` skill's `verify.py run` runs
both scripts' self-tests and the accessibility check on the UI files.

## When to use

- Picking a grey or a dither for words, a mark, an edge or the ring; checking a pair on both refreshes.
- Making a control or an overlay: a button, a row, a toggle, a range slider, a roller, a text input, the select sheet,
  a dialog, the keyboard; an entry and its errors.
- Wiring UP, DOWN, OK or a touch to a screen; a swipe; a hold; a key observer.
- Ordering focus; hiding or disabling a control; opening or closing an overlay; saying news in the status line or a
  toast.
- Adding a timer, a self-update, a wait, a sound, or anything that asks for a full refresh.
- Deciding what FolloUp shows and sounds with no screen reader; sizing words and targets; keeping the conformance table.
- Reviewing a screen or a mock, or asked "is this accessible?" or "does this pass contrast?".

## Rules

### Do

1. **Give text 4.5:1 against what is painted under it, on both refreshes** — large text, 24 px regular or 18.66 px
   bold converted to the glass, may take 3:1, though DESIGN.md paints every word black on white or white on black
   (WCAG 1.4.3; ACCESSIBILITY §2).
2. **Give non-text 3:1** — the ring, control edges, a toggle's thumb, a slider's fill and knob, a glyph that carries
   meaning; a track's dither edge is no boundary (WCAG 1.4.11; ACCESSIBILITY §2).
3. **Measure as the glass paints it** — a solid grey through each refresh (`contrast.py --refresh partial` and
   `--refresh full`), a dither as its pattern's average, a translucent style composited and then thresholded
   (ACCESSIBILITY §2).
4. **Make every action reachable with UP, DOWN and OK alone**, with no trap — every control a stop in its screen's or
   overlay's group, bound to the keys by the router (WCAG 2.1.1, 2.1.2; ACCESSIBILITY §5).
5. **Keep focus in reading order, always visible, never hidden by the status bar, the band or the footer** — the order
   controls join the group, the ring on `LV_STATE_FOCUS_KEY` (WCAG 2.4.3, 2.4.7, 2.4.11; ACCESSIBILITY §5; FOCUS §7).
   The one way out is an exception DESIGN → Exceptions registers with its reason, its scope and when the cover ends —
   the toast's.
6. **Put a word on every control that carries meaning — with no screen reader, the visible word is its only name** —
   a glyph has a word beside it or on the screen it opens, but for DESIGN → Exceptions' glyphs; a field keeps a visible
   label, not only a placeholder (WCAG 2.5.3, 3.3.2, 4.1.2; ACCESSIBILITY §4, §9, §14).
7. **Make every touch target `spacing.target`, 64 px, with no two overlapping** — a control drawn smaller pads its hit
   area to 64 (WCAG 2.5.8; ACCESSIBILITY §1, §6).
8. **Never let grey be the only signal** — chosen is an inversion, focus the ring, an error a mark and words, a
   disabled control its reason in words (WCAG 1.4.1; ACCESSIBILITY §2).
9. **Set nothing under `caption`, 26 px; wrap words people read; and keep the large-text mode's room** — a capital H
   at 0.7° at the viewing distance (WCAG 1.4.4, 1.4.10; EN 301 549 5.1.4; ACCESSIBILITY §3).
10. **Animate nothing; there is no reduced-motion setting because every change is already one step** — the end state
    carries the meaning in one refresh, a self-update comes no faster than every 5 s, a wait shows still words
    (WCAG 2.2.2, 2.3.1; 2.3.3 is AAA; ACCESSIBILITY §8).
11. **Give a glyph or image that carries meaning a word; give decoration none** (WCAG 1.1.1; ACCESSIBILITY §4).
12. **Show structure by the type roles and the spacing, and give every screen a `headline` title no other screen
    shares** (WCAG 1.3.1, 2.4.2, 2.4.6; ACCESSIBILITY §4).
13. **Give every swipe and drag a key path** — UP and DOWN turn the page a swipe turns; OK then UP and DOWN set a
    slider (WCAG 2.5.1, 2.5.7; ACCESSIBILITY §6).
14. **Fire a tap on the lift, over the control** — act on `LV_EVENT_CLICKED`; slide-off cancels at the lift, through
    the router; a cancelled swipe turns nothing (WCAG 2.5.2; ACCESSIBILITY §6).
15. *Does not apply on the Sticky — the GT911 has no hover* (ACCESSIBILITY §7).
16. *Does not apply on the Sticky — there are no tooltips on hover* (ACCESSIBILITY §7).
17. **Take hidden things out of the group**; an overlay takes focus in, closes by Cancel, and returns focus to its
    opener (WCAG 2.4.3; ACCESSIBILITY §5; FOCUS §5).
18. **Make a value control one stop, opened and closed by OK** — a range slider, a roller, a text view; never an
    editing mode the keys cannot leave (WCAG 2.1.1, 2.1.2; ACCESSIBILITY §5; FOCUS §2, §8).
19. **Say a change that appears without moving focus in the status line, with its sound** — `sound.success` or
    `sound.error` as the words are set, info silent (WCAG 4.1.3; ACCESSIBILITY §10).
20. **Time nothing to leave but what DESIGN.md declares** — a status line stays until the next change of screen or its
    caller retracts it; a toast's outcome, which leaves after 5 s or at the next press not on its raiser, a
    password's last character, and a hands-free recording's save sheet, which saves as Note 5 s after it shows, or
    after the last press or touch, and does not meet 2.2.1, are the three exceptions (WCAG 2.2.1; ACCESSIBILITY §8).
21. **Name each error in words where the person is, with what to do next; ask for an entry in the fewest presses**
    (WCAG 3.3.1, 3.3.3, 3.3.8; ACCESSIBILITY §9).
22. **Keep the one portrait orientation the keys are placed for, and give any function that listens to motion a key
    path and a setting that turns it off** (WCAG 1.3.4, 2.5.4; ACCESSIBILITY §6).
23. **Let no sound play longer than `sound.max`, word instructions so they never rest on shape or place, and keep the
    footer, names and Help the same on every screen** (WCAG 1.2.1–1.2.5, 1.3.3, 1.4.2, 1.4.5, 2.4.4, 3.2.3, 3.2.4, 3.2.6;
    ACCESSIBILITY §13).
24. **With no screen reader, carry on the glass and in sound the names, states and outcomes a reader would say, not
    the instructions** — a word on every control, state drawn by more than grey, a sound word for each outcome, and
    accessibility settings reached without the ability they make up for (EN 301 549 5.1, 5.2; ACCESSIBILITY §14).
25. **Make the keys work without sight, grasping, force or two at once** — told apart by their place, no action only
    by two keys together, key repeat adjustable or off (EN 301 549 5.5–5.9, 8.4.2; ACCESSIBILITY §14).
26. **Keep the focus position apart from the ring** — a key shows the ring, a touch takes it off, and hiding the ring
    keeps the place (WCAG 2.4.7; FOCUS §1, §3).
27. **Start the next press from where the person last was** — the control a finger last pressed, else the focused
    control in view, else the first in view; a swipe leaves no starting point (FOCUS §4).
28. **Open screens with no ring; move focus into an overlay as it opens; close only the topmost overlay per Cancel;
    hand focus back to the opener, or on when it is gone** (WCAG 2.1.2, 2.4.3, 3.2.1; FOCUS §5).
29. **Turn the page to a focused stop for the keys only, at once, with the ring's reach in view** — a touch turns
    nothing (WCAG 2.4.11; FOCUS §6).
30. **Draw the ring outside the control with room around it — in every clipping parent and at the glass's edge — apart
    from chosen, pressed and open for editing** (WCAG 2.4.7; 2.4.13 at AAA; FOCUS §7).
31. **Make only controls and pages of facts stops, hand focus on before a focused control hides or goes, and never
    move focus on a change of state; a message that asks nothing takes no focus** (WCAG 2.4.3, 3.2.1; FOCUS §8, §9).
32. **Give each key one job on every screen, decided once in the router and the key read** — owners in a fixed order,
    holding OK first; the order wraps, and a first press with no ring only rings (FOCUS §2, §10, §11).
33. **Check an entry when it is committed, never on every key** — the error itself is Do 21's (ACCESSIBILITY §9).
34. **Say on the glass what a status light says** — the charge LED's colour is the status bar's battery and charging
    state; a light the firmware drives has more than colour and blinks at most 3 times a second (WCAG 1.4.1, 2.3.1;
    ACCESSIBILITY §2, §8).
35. **Let the interface imply its use, teach the key conventions once in Welcome, and declare what cannot be met** —
    a button looks pressable, a roller shows its neighbours, an open control has its heavier ring; no key legend or hint
    on any other screen; every sound paired with words (EN 301 549 5.1.5); every duty a closed device can meet kept —
    focus never trapped (5.1.6.2), the keys found by touch (5.5.2), text size (5.1.4), key repeat adjustable (5.7), no
    two keys at once (5.9), a toggle's state seen (5.6.2); and DESIGN.md's conformance table kept current from the
    criterion map (EN 301 549 5.1.3.1, 11.4.1.2.2, 11.4.1.3.2; WCAG2ICT closed functionality; WCAG 3.3.2, 3.2.6, 2.1.2;
    ACCESSIBILITY §14, §15).
36. **Give every function reached by holding OK or a double press an untimed path, or make its time a setting —
    generous by default, kept across restarts** (WCAG 2.1.1, 2.2.1; EN 301 549 5.7, 5.8; ACCESSIBILITY §8, §14;
    FOCUS §2).

### Never

- **Call an element exempt from contrast unless it is disabled, decorative or a logotype** — a timestamp, the status
  bar's clock, a count badge's digits and a reason in `caption` all carry meaning (WCAG 1.4.3, 1.4.11;
  ACCESSIBILITY §2).
- **Dim text with opacity, or paint `scale.primary.1` or `.2` solid on a word** — the blend and the grey threshold to
  black or white on a partial; use a role whose painted value passes (ACCESSIBILITY §2).
- **Put words on the dark dither, or white words on any dither** — 3.5:1 (ACCESSIBILITY §2).
- **Remove the focus ring without a replacement at 3:1** — an outline or border set to 0 on a focus state
  (WCAG 2.4.7; ACCESSIBILITY §5).
- **Make an enabled control look disabled**, or a disabled one look enabled; a disabled control's reason is on the glass
  (ACCESSIBILITY §9).
- **Animate anything, or ask for two full refreshes back to back** (WCAG 2.2.2, 2.3.1; ACCESSIBILITY §8).
- **Put anything a person needs only behind a swipe, a touch hold, a double press or a hold of OK** (WCAG 2.1.1, 2.5.1;
  ACCESSIBILITY §6, §8).
- **Use a plain `lv_obj` with a callback where the kit has a widget** — it is not focused, keyed, ringed or drawn in its
  states (ACCESSIBILITY §4).
- **Give a hold of OK another job on any screen** — it records, and never goes back or cancels (FOCUS §10).
- **Draw a key legend, a hint or an instruction on any screen but Welcome** — the standard asks for speech or touch,
  and "too much instruction can be as harmful as too little" (Understanding 3.3.2; Do 35).
- **Work round an unmeetable criterion with imitation, or claim "Supports" for 4.1.2 or 4.1.3** — declare it; the
  standard says Not applicable (Do 35).
- **Claim a walk passed from reading code or a host test** — the walks are the person's, on the glass (ACCESSIBILITY §11).

## Procedure

### Checking a colour pair

```sh
python3 .agents/skills/accessibility/scripts/contrast.py --refresh partial "<fg>" "<bg>"   # text, as most frames paint it
python3 .agents/skills/accessibility/scripts/contrast.py --refresh full "<fg>" "<bg>"      # text, on a greyscale full refresh
python3 .agents/skills/accessibility/scripts/contrast.py --min 3 "<fg>" dither-light      # a mark on the band
```

1. Take the roles the screen paints, from [CONTRAST §1](../design-system/references/contrast.md#1-roles-on-both-refreshes) — in each state, and composited (`#rrggbbaa` over
   its ground) when translucent. A dither fill is named, never its hex: `dither-dark`, `dither-light`, `eighth`,
   `eighth-diamond`, `sixteenth`.
2. Run the pair on both refreshes; a FAIL is a finding, and the fix is a role whose painted value passes, never a
   smaller floor.
3. A pair the product keeps painting is a row in [CONTRAST §2](../design-system/references/contrast.md#2-contrast-pairs), with DESIGN.md's front matter in the same
   change, which the design check recomputes; a mock's pairs go in its values file at the `ui-designer`'s first gate.

### Deciding a screen's accessibility, before it is built

For each screen or component, settle and write down, beside the mock:

1. **Contrast** — every word and mark on its ground, in each state, on both refreshes (Do 1–3).
2. **Focus order** — the stops in reading order, pages of facts included; where focus goes when an overlay opens and
   closes, and when the focused thing goes away (Do 5, Do 17, Do 26–31).
3. **Words** — the word on each control, each glyph's word or its exception, what is decorative, the screen's title
   (Do 6, Do 11, Do 12).
4. **Inputs** — what UP, DOWN and OK do on it, which control opens for editing, each swipe's key path, each target's
   64 px, and anything timed (Do 7, Do 13, Do 18, Do 32, Do 36).
5. **Refreshes** — what changes in one refresh, what self-updates and how often, whether it asks for a full refresh
   (Do 10).
6. **Status and time** — what is said in the status line or a toast, with which sound, and that nothing leaves on a
   timer but a toast's outcome, a password's last character and a hands-free recording's save sheet (Do 19, Do 20,
   Do 34).
7. **With no screen reader** — the sound for each outcome, that no instruction is drawn, and which settings it needs
   (Do 24, Do 25, Do 35).

### Checking the code

```sh
python3 .agents/skills/accessibility/scripts/a11y_check.py            # every UI file, against the baseline
python3 .agents/skills/accessibility/scripts/a11y_check.py <file> …   # the files a change touched
```

It reads FolloUp's LVGL C and C++ and finds what a pattern shows: an outline or border zeroed on a focus state with no
other focus style (A10), text dimmed with `text_opa` (A11), a keypad or encoder input with no group bound to it (A12),
and an action on a touch hold, `LV_EVENT_LONG_PRESSED` (A14); A1–A9 and A13 are reserved numbers, never reused. A
sanctioned hit carries `a11y-exception` on its line with the reason. It prints how many UI files it read, and says so
plainly when it read none — a pass over no files checked nothing.

Its limits: the outline check is per file and the group check per tree, so one rule anywhere clears them; it reads
direct style calls with literal values, so the ring built in `ui` and added for a focus state elsewhere passes; an
action bound to `LV_EVENT_PRESSED` is left to the walks, since the same event rightly carries the pressed look. A pass
says nothing about focus order, words that make sense, contrast as drawn, holding OK or the flash — the screen audit,
the host tests and the walks find those (ACCESSIBILITY §12). Anything that animates is the `motion` skill's check.

### Walking a screen

The walks are in ACCESSIBILITY §11: the keys, holding OK and key repeat, touch, both refreshes, flashing, light and
angle, hands, and sound — on a V1.0 and a V2.0. An agent lists the walks a change needs and hands them to the person,
or to the `bench-runner` to reach the screen with `key up|down|ok`; it never claims one passed from code.

## Checks

- [ ] (script) Every word 4.5:1 and every mark and edge 3:1 — `contrast.py` on both refreshes, a dither by name, in
  each state
- [ ] (script) No pattern that breaks a floor in the UI files — `a11y_check.py`
- [ ] Focus order follows reading order; the ring outside, 21:1, never covered but by the toast; overlays return focus
  (Do 5, Do 17)
- [ ] A word on every control that carries meaning; every field a visible label; every screen a `headline` title
  (Do 6, Do 11, Do 12)
- [ ] Every touch target 64 px, none overlapping (Do 7)
- [ ] No meaning carried by grey alone, in the partial-refresh form (Do 8)
- [ ] Nothing under `caption`; words wrap; room for the large-text mode (Do 9)
- [ ] Nothing animates; self-updates every 5 s or slower; a wait in still words; no full refresh added where a partial
  serves (Do 10, Never)
- [ ] Every swipe and drag has a key path; taps act on the lift; slide-off cancels (Do 13, Do 14)
- [ ] Value controls one stop, opened and closed by OK (Do 18)
- [ ] Outcomes said in the status line with their sound; nothing timed to leave but a toast's outcome, a
  password's last character and a hands-free recording's save sheet (Do 19, Do 20)
- [ ] Errors in words with what to do; entry in the fewest presses (Do 21, Do 33)
- [ ] One orientation; no function on motion without a key path and an off setting (Do 22)
- [ ] No sound past `sound.max`; instructions never by shape or place; the footer, names and Help the same everywhere
  (Do 23)
- [ ] With no screen reader: a word on every control, a sound word per outcome, settings reached without the ability
  they make up for (Do 24)
- [ ] The keys told apart by place, no two at once, repeat adjustable (Do 25)
- [ ] A key shows the ring and a touch takes it off; the place kept; the first press only rings (Do 26, Do 27, Do 32)
- [ ] Screens open with no ring; overlays take focus in, close one level per Cancel and hand focus back (Do 28)
- [ ] The page turned to the ring for the keys only; the ring with room, apart from chosen, pressed and open for
  editing (Do 29, Do 30)
- [ ] Only controls and pages of facts are stops; focus handed on before a control goes; the status line and the toast
  take no focus (Do 31)
- [ ] Holding OK and a double press have an untimed path or a timing setting (Do 36)
- [ ] No instruction but in Welcome; DESIGN.md's conformance table current (Do 35)
- [ ] The walks handed to the person for a V1.0 and a V2.0 — never claimed from code

## Traps

- **Passes in the mock, fails on the glass** → the mock measured the token, and a partial thresholds the grey to black
  or white, or the dither reads under the words → measure on both refreshes, the dither by name (Do 3).
- **Dark grey supporting words vanish on the chosen row** → `text-secondary` on black is 2.82:1 on a greyscale frame and
  1:1 on a partial → words on a fill are `text-on-fill` (ACCESSIBILITY §2).
- **A word on the band breaks up though its average passes** → it was drawn without the keyline → `ui::AddKeyline`
  (ACCESSIBILITY §2).
- **A custom control is skipped by the keys** → a plain `lv_obj` with a callback, in no group → build it from the kit,
  made while its screen's group is the default (Do 4).
- **The first press after arriving opens something the person never saw focused** → the press reached LVGL with no
  ring on the glass → the router's first press only rings (Do 32).
- **A ring given back after an overlay closes never draws** → left to `lv_group_focus_obj`, which takes the GT911 as
  the input → the router sets `LV_STATE_FOCUS_KEY` itself (FOCUS §3).
- **The ring is cut at a list's edge** → the container clips → `ui::LetRingOut`; the screen audit finds it (Do 30).
- **A key press scrolls the page in a run of partials** → `LV_OBJ_FLAG_SCROLL_ON_FOCUS` kept, which scrolls with
  `LV_ANIM_ON` → `ui::ShowWhenFocused` (Do 29).
- **The keys walk onto a control nobody can see** → an object at opacity 0, or moved off the glass, stays in the
  group; LVGL skips only hidden and disabled ones → hide it, or hand focus on first (Do 17).
- **A pressed look shows under OK** → LVGL sets `LV_STATE_PRESSED` for the keypad's enter too →
  `router::PressedLookForTouchOnly` (FOCUS §12).
- **Sliding a finger off a row and lifting still presses it** → the root's press lock keeps the press on the control →
  the router's slide-off at the lift (Do 14).
- **A recording starts when the person meant to press OK** → a slow press reached the hold's 1 s → the hold's length a
  setting, or recording an untimed path too (Do 36).
- **A hint on a screen so it is accessible** → clutter, not non-visual access, and the person's rule forbids it → teach
  once in Welcome, declare the gap (Do 35).

## Sources

| Topic | Where |
| --- | --- |
| The floors, with how to meet and test each on the Sticky, and every criterion mapped | [references/criteria.md](references/criteria.md) |
| The focus model for the three keys and touch | [references/focus.md](references/focus.md); the WAI-ARIA Authoring Practices Guide (*Developing a Keyboard Interface*, *Dialog (Modal) Pattern*) |
| FolloUp's design: greys, dithers, type, motion, sound, focus and input, accessibility and its conformance table | [DESIGN.md](../../../DESIGN.md) |
| The roles on both refreshes and the contrast pairs; the ring outside; paging and the swipe | [CONTRAST §1–§2](../design-system/references/contrast.md); [FOCUS §7](references/focus.md#7-the-focus-ring); [INPUT §11](../input-and-feedback/references/input.md#11-the-firmwares-input-paging-and-swipe) |
| Screens, the router, focus, slide-off, the pressed look, overlays, the status line | [APP_ARCHITECTURE](../../../docs/APP_ARCHITECTURE.md) §7 |
| The refresh, the full refresh and the wait between two | [STICKY_EPAPER_WAVEFORMS](../../../docs/STICKY_EPAPER_WAVEFORMS.md) §3.4 |
| The keys, the GT911, the IMU, the charge LED | [STICKY_HARDWARE_SPECS](../../../docs/STICKY_HARDWARE_SPECS.md) §3, §6.3, §9 |
| WCAG 2.2, the success criteria cited here | The W3C's WCAG 2.2 Recommendation and its Understanding documents |
| WCAG read for software that is not the web | The W3C's WCAG2ICT (closed functionality) |
| Closed functionality, operable parts and mechanical controls | ETSI EN 301 549 V3.2.1, clauses 5, 8 and 11 |
| Closed software, the conformance report and instructions | WCAG2ICT 2.2; Understanding 3.3.2 and 2.4.6; Section 508 402.2 and 407.4; the ITI VPAT 2.x and Section508.gov's ACR guide |
| Groups, the keypad, focus states and style precedence on LVGL | LVGL 9's documentation (Input devices: Groups, Keypad; Styles: States) and headers (`lv_group.h`, `lv_indev.h`, `lv_obj_style.h`, `lv_event.h`) |
| The contrast formula | WCAG 2.2's definitions of contrast ratio and relative luminance — `contrast.py` |
