---
name: motion
description: How change reaches FolloUp's e-paper glass on the reTerminal Sticky, where nothing animates and the refresh is the motion, carried in the skill (references/motion.md) — whether a change is worth a refresh at all (frequency, purpose, a key landing at once, the still frame carrying everything), no curves and no durations (every motion token is steps(1, start)) and the places LVGL animates by default turned off (LV_ANIM_ON scrolls, scroll on focus, a switch's anim_duration, momentum, screen-load animations, spinners, a blinking caret), the delays that remain as tokens (the wait's words after 1 s, self-updates no faster than 5 s, the clock, the password reveal, the held key's 600 and 500 ms), the press look on a touch (P-fill, P-edge, its own partial, what it costs on a V1.0 and a V2.0, OK never drawing it), one change in one refresh, input kept and replayed during a refresh (the OK gate, a held key at the glass's pace, a refresh never dropped), the refresh budget in place of a frame budget (partial, scans, new screen, full and greyscale refreshes on the SSD1677 and the SSD2677, the twenty partials, the keyboard's counting, the V1.0's clean-up, ghosts and prints), safe by design with no reduced-motion setting (a full refresh as a flash, never back to back), the refresh brief, debugging on the glass, the review of a change that redraws, and a glossary; plus motion_check.py for what the firmware's LVGL code can show (LV_ANIM_ON, scroll on focus, anything set to animate, literal durations, linear travel, fades, animated sizes). Use when deciding how a change shows on the glass, building or fixing a screen change, a press look, a page turn, a wait or a self-updating value, when the glass shows steps, ghosts, flashes too often or a tap feels slow, when reviewing a change that redraws, or asked "what's it called when…".
metadata:
  scope: project
---

# Motion

How change reaches FolloUp's e-paper glass, where nothing animates and the refresh is the motion. The principles and
their reasons are kept in this skill at [references/motion.md](references/motion.md) (cited `MOTION §n`); this page
indexes them in one-line rules and holds the steps: the refresh brief, the build, the debugging loop and the review.
The decisions are FolloUp's own: [DESIGN.md](../../../DESIGN.md#motion) → Motion holds them,
[STICKY_EPAPER_WAVEFORMS §3.7](../../../docs/STICKY_EPAPER_WAVEFORMS.md#37-the-refresh-policy-what-counts-what-draws-full-what-waits)
and [MOTION §13](references/motion.md#13-the-firmwares-timers) how the firmware keeps them, and [STICKY_EPAPER_WAVEFORMS](../../../docs/STICKY_EPAPER_WAVEFORMS.md) how each controller refreshes and what it
costs. Those win over the reference, and the reference over this page.

**The target.** The reTerminal Sticky: an ESP32-S3R8 and a 3.97-inch e-paper glass of 480 × 800 in portrait, one to
one at 235 ppi — the SSD1677 on V1.0, the SSD2677 on V2.0, one image for both — drawn by LVGL 9 in one-bit frames, with
GT911 touch, the UP, DOWN and OK keys, and the buzzer. The figures are STICKY_EPAPER_WAVEFORMS §4's.

**Builds on.** What a press, a hold and a swipe mean, and what the buzzer says, are the `input-and-feedback` skill's;
the floor on flashing is the `accessibility` skill's; the tokens are the `design-system` skill's. In the kit, the
`ui-designer` skill and agent apply this skill at their gates, and `verify.py run` runs the check.

## When to use

- Deciding how a change shows on the glass — a screen change, a page turn, a selection, a wait, a value that updates
  itself.
- Building or changing anything that redraws, a press look, or a call that LVGL would animate by default.
- The glass shows a change in steps, ghosts, prints, fades, flashes full too often, or a tap feels slow.
- Reviewing a change that redraws.
- Naming an effect on the glass — "what's it called when…" (MOTION §12).

## Rules

### Do

1. **Let nothing animate: a change is the next frame, and the refresh is the motion** (MOTION §1; DESIGN → Motion →
   Nothing animates).
2. **Decide by frequency and purpose whether a change is worth a refresh, and give the frequent ones the cheapest**
   (MOTION §1).
3. **Land a key at once** — the ring reaches its new control in the next refresh, never through a place between
   (MOTION §1).
4. **Make the still frame carry the whole change** — in words, glyphs and states, never in a sequence of frames
   (MOTION §1).
5. **Turn off every place LVGL animates by default** — scroll with `LV_ANIM_OFF`, scroll on focus off, a switch's
   `anim_duration` 0, momentum off on a band a finger drags, screens loaded with no transition (MOTION §2).
6. **Take every delay from a motion token in `design_tokens.h`** — the wait's words, a self-update, the clock, the
   password reveal, the held key's repeat (MOTION §3).
7. **Answer a press with the tick first; give a touch its press look in a frame of its own, and act once it lands**
   (MOTION §4; DESIGN → Motion → Press).
8. **Keep the press look a touch's alone — through `router::PressedLookForTouchOnly`; OK and a hold never draw it, an
   ignored press ticks only** (MOTION §4).
9. **Land one change in one refresh** — a surface with its content in place, no second wave, no stagger (MOTION §5).
10. **Keep every press made during a refresh; move UP and DOWN to the latest place; gate a second OK; step a held key
    only once its frame has landed** (MOTION §6).
11. **Never drop a refresh: one that must wait, waits, and shows the latest state** (MOTION §6).
12. **Count a change's refreshes on both boards before building it** — what it adds to the twenty, whether a V1.0
    scans it, whether it is a new screen's one partial (MOTION §7, §7.1).
13. **Keep slow work off LVGL's task, and stop what a covered screen updates by itself** (MOTION §7).
14. **Draw grey on a screen that takes input as a dither**; keep the greyscale full refresh for an image on a still
    screen (MOTION §7).
15. **Keep full refreshes to the occasions DESIGN.md names, and never two back to back** (MOTION §8).
16. **Fill the refresh brief before the screen's mock is approved**, one question at a time, each with a recommended
    answer (MOTION §9).
17. **Judge on the glass of a V1.0 and a V2.0** — by eye or in a photograph, at arm's length and after use; never from
    a frame the firmware sends (MOTION §10).

### Never

- **Animate anything** — a slide, a fade, a scale, a spinner, a blinking caret, a marquee, a progress animation
  (MOTION §1, §2).
- **Pass `LV_ANIM_ON`, or turn scroll on focus back on** — a partial for every step (MOTION §2, §7.1).
- **Scroll by pixel** — a page turns whole, by the keys or one swipe (MOTION §7.1; DESIGN → Layout → Paging).
- **Write a duration or a delay as a number at the call** (MOTION §3).
- **Draw the press look for OK, a hold, a key on the keyboard, a list view's or a sheet's row, or the mic**
  (MOTION §4).
- **Update a screen by itself faster than every 5 s, or while an overlay covers it** (MOTION §7, §8).
- **Redraw the whole screen for a small change** — each extra partial brings the full refresh nearer (MOTION §7.1).
- **Put a decorative gradient, fade or blur on the glass** — it collapses to black or white at the next partial
  (MOTION §7.1).
- **Claim the glass looks right from code, a host test or a screenshot** — ghosts, prints and fades are seen on the
  ink.

## Procedure

### Deciding how a change shows — the refresh brief

1. **Read before asking** — the two states and the trigger, DESIGN.md's motion and sound tokens, what sibling screens
   do, and what each refresh costs (MOTION §7.1).
2. **Ask frequency and purpose first** — either can end the brief at "no change on the glass", which is a complete
   answer: record it as a decision.
3. **Settle the rest one question at a time, each with your recommendation** — the area, the refresh on each board,
   the press look and its sound, waits, edges. An unanswered question takes the recommendation, marked *assumed*.
4. **Write the brief** beside the screen's mock as `<screen>_motion<n>.md`; no field blank. The person approves it
   with the mock — in the kit, `verify.py approve <file> --kind motion`.

### Building and fixing

1. **Build from the approved brief**, every delay a token, every scroll `LV_ANIM_OFF`.
2. **Run the motion check** (below), the host tests that hold the press, keys and refresh rules
   (`bash tests/host/run.sh` — `press_lvgl_test`, `key_rules_test`, `glass_rules_test`), and the project's own checks.
3. **When the glass looks wrong, run the debugging loop** (MOTION §10): reproduce on the board, watch the glass or
   photograph it, name the symptom, change one thing, compare. Record each cause found as a lesson.

### Reviewing a change that redraws

1. **Walk every redraw through the review categories** (MOTION §11): purpose and frequency, nothing animates, delays,
   the press, one refresh, input in flight, cost, safe by design.
2. **Leave alone what is right by design**; **rank accessibility first**; prefer fewer refreshes over more.
3. **Hand the glass to the person** — what to watch on a V1.0 and a V2.0, and after a day's use.

## Checks

```sh
python3 .agents/skills/motion/scripts/motion_check.py            # every UI file, against the baseline
python3 .agents/skills/motion/scripts/motion_check.py <file> …   # the files a change touched
python3 .agents/skills/motion/scripts/motion_check.py --test     # the self-test
```

- [ ] (script) **M7** a duration written as a number in an LVGL call — 0 hits
- [ ] (script) **M8** something that travels on the linear path — an `lv_anim_t` moving x, y or translate with no
  path, an `lv_screen_load_anim` slide — 0 hits
- [ ] (script) **M9** a full-screen opacity fade — 0 hits
- [ ] (script) **M10** a scale, rotation or size animated — 0 hits
- [ ] (script) **M11** `LV_ANIM_ON` anywhere, or scroll on focus turned on — 0 hits
- [ ] (script) **M12** something set to animate — `lv_anim_start`, a timeline, a spinner, a fade, a style transition,
  a screen-load animation, an `anim_duration` that is not 0 — 0 hits, or a bench animation marked
- [ ] The run read the UI files you expected — its last line counts the C and C++ files it read; "read no UI files"
  means nothing was checked
- [ ] Every redraw has a frequency and a purpose in its brief, and the still carries the change (Do 1, 2, 4)
- [ ] Every delay is a token; no self-update under 5 s; a covered screen holds its updates (Do 6, 13)
- [ ] The press look a touch's alone, its frame before the press acts; OK never draws it (Do 7, 8)
- [ ] One change in one refresh; presses during a refresh kept and replayed (Do 9, 10)
- [ ] The change's refreshes counted on a V1.0 and a V2.0 (Do 12)
- [ ] Full refreshes only on DESIGN's occasions, never back to back (Do 15)
- [ ] The glass handed to the person — never claimed from code (Do 17)

M1–M6 are reserved numbers, never reused. The check reads C and C++ files (`.c`, `.cc`, `.cpp`, `.cxx`, `.h`, `.hh`,
`.hpp`, `.hxx`) in `UI_PATHS` and skips their comments, never a `/*` inside a string. M7 passes a duration of 0 and any
argument that names something. M8 reads one `lv_anim_t` from `lv_anim_init` to `lv_anim_start` in one file and knows
only LVGL's own x, y and translate setters. M10 knows only LVGL's own setters and an `lv_style_prop_t` array. M11 reads
the `LV_ANIM_ON` token in code, never in a comment or a string. M12 passes an `anim_duration` of a literal 0 only. A
sanctioned hit carries `motion-exception` on its line with the reason — a bench tool's bar that moves to measure the
refresh is the kind meant. No line in the firmware carries one: the hardware test's benchmark bar, in the bench build's
`components/hw_test`, outside `UI_PATHS`, moves on an `lv_timer`, which the check does not read. The check cannot see a redraw larger than the change, a self-update written as an `lv_timer` period, a pressed
frame a change did not need, a ghost or a print — the brief, the review and the glass find those.

## Traps

- **A page turn shows the list sliding in steps** → the band scrolled with `LV_ANIM_ON` → `LV_ANIM_OFF`, one jump to
  the page's first row (Do 5).
- **Focus moving down a long page scrolls it in several refreshes** → LVGL's scroll on focus, which animates → leave
  it off and use `ui::ShowWhenFocused` (Do 5).
- **A switch's knob draws three or four frames across** → the theme's `anim_duration` on the switch → set it to 0
  (Do 5).
- **The glass flashes full after a handful of taps** → each tap that acts is two partials on both boards, so the
  twenty come sooner → count the press look's frame in the brief (Do 12).
- **The old page's ghost stays after a screen change on a V1.0** → a new screen is one ordinary frame, by scans and
  the clean-up at rest, or one partial (the person's choice, 2026-12-23) → name the screen and look at the glass; the
  open item is in STICKY_EPAPER_WAVEFORMS §7 (MOTION §10).
- **A second OK acts on what the first one opened before the person saw it** → it was taken before the first OK's
  frame landed → the OK gate (`OkGate` in `key_rules.h`) ticks it and drops it (Do 10).
- **A held DOWN runs past the row the person wanted** → steps sent faster than the glass draws them → `KeyRepeat`
  steps only once the last frame has landed (Do 10).
- **A screen's own values redraw behind a sheet** → its timer runs while covered → pause it in `OnCovered(true)` and
  read at once when uncovered (Do 13).
- **The screenshot is clean but the glass ghosts** → `screenshot.py` sends the frame asked for, not the ink → judge
  the glass (Do 17).

## Sources

| Topic | Where |
| --- | --- |
| The principles, the brief, debugging, review, glossary | [references/motion.md](references/motion.md) |
| FolloUp's motion, press, waits and sound | [DESIGN.md](../../../DESIGN.md#motion) → Motion |
| The refresh rules as the firmware keeps them | [STICKY_EPAPER_WAVEFORMS §3.7](../../../docs/STICKY_EPAPER_WAVEFORMS.md#37-the-refresh-policy-what-counts-what-draws-full-what-waits), [MOTION §13](references/motion.md#13-the-firmwares-timers) |
| Each controller's refreshes, presets, measurements and traps | [STICKY_EPAPER_WAVEFORMS](../../../docs/STICKY_EPAPER_WAVEFORMS.md) |
| Screens, the press look in code, slide-off, overlays | [APP_ARCHITECTURE §7](../../../docs/APP_ARCHITECTURE.md#7-screens-routes-and-focus) |
| Animations, paths, scrolls, style transitions | LVGL 9 source and docs — `lv_anim.h`, `lv_anim.c`, `lv_obj_scroll.h`, `lv_style.h`, `lv_display.c`; renamed functions in its `api_map` headers |
| Flashing | WCAG 2.2 — 2.3.1 Three Flashes or Below Threshold |
