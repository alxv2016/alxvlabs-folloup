# Accessibility

The accessibility floors every FolloUp screen meets on the reTerminal Sticky, and how to meet and test each one in its
firmware: an ESP32-S3R8 drawing with LVGL 9 on a 3.97-inch 800 × 480 e-paper glass, held portrait at 480 × 800 and
235 ppi. The floor is WCAG 2.2 at level AA, cited `WCAG <n.n.n>`, read for non-web software as WCAG2ICT reads it; the
Sticky has no accessibility API for assistive technology to use, so EN 301 549, cited `EN 301 549 <clause>`, says what
stands in for the criteria that need one (§14). People read it to know what a screen owes the people using it; coding
agents read it, through the `accessibility` skill, before they draw, build or review a screen.

**The device.** The glass shows four greys and no colour: a greyscale full refresh draws all four levels, and every
other refresh — the partials that draw nearly every frame — draws one bit a pixel, so the two greys reach a UI element
only as dithers (DESIGN → Colors). Nothing animates: the refresh is the motion, and a full refresh flashes the whole
glass black and white for 1 s on a V2.0 (SSD2677) and 1.6 s on a V1.0 (SSD1677) (DESIGN → Motion). The inputs are
three keys on the right edge — UP (GPIO5), DOWN (GPIO6) and OK, the power key (GPIO4) — read as an LVGL keypad, and a
GT911 touch panel under the glass cover. The feedback is the glass and a buzzer that plays a few short sound words
(DESIGN → Motion → Sound). There is no screen reader, no speaker for speech, no haptic motor and no system settings.
The board is [STICKY_HARDWARE_SPECS](../../../../docs/STICKY_HARDWARE_SPECS.md); the design that meets these floors is
[DESIGN.md](../../../../DESIGN.md), whose Accessibility section holds the product's conformance table.

**Where it lives.** In the `accessibility` skill, beside the steps and checks that apply it —
[its SKILL.md](../SKILL.md), and the focus model in [focus.md](focus.md) (FOCUS). DESIGN.md may set a floor above AA,
never below it, and its floor wins over this one.

**Stability.** Cite this doc as `ACCESSIBILITY §n`. Do not renumber; add new material under the next free number.

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [Scope](#1-scope) | The level, the Sticky, the floors DESIGN.md sets above AA |
| 2 | [Contrast and colour](#2-contrast-and-colour) | Text and non-text measured as the glass paints them: the four levels, each refresh, the dithers, `contrast.py --refresh`; the charge LED |
| 3 | [Text size and reflow](#3-text-size-and-reflow) | Sizes at 235 ppi, the `caption` floor, the large-text mode, wrapping on the one glass |
| 4 | [Structure, names and labels](#4-structure-names-and-labels) | The visible word as the name, titles, glyphs with words, the kit's widgets |
| 5 | [Keyboard and focus](#5-keyboard-and-focus) | The UP, DOWN and OK floors: reaching everything, focus order and visibility, no trap, hidden content — the model is FOCUS |
| 6 | [Pointer, touch and gesture](#6-pointer-touch-and-gesture) | The 64 px target on GT911, acting on the lift, slide-off, a key path for the swipe and every gesture |
| 7 | [Content on hover or focus](#7-content-on-hover-or-focus) | Does not apply: the Sticky has no hover |
| 8 | [Time, motion and flashing](#8-time-motion-and-flashing) | No time limits, holding OK, key repeat, nothing animates, the full refresh's flash, why there is no reduced-motion setting |
| 9 | [Forms and errors](#9-forms-and-errors) | Labels, entry on the keyboard and the rollers, errors in words, checking on commit, a password |
| 10 | [Status messages](#10-status-messages) | The status line and the toast: seen and heard, without moving focus |
| 11 | [The walks](#11-the-walks) | The by-hand checks on a V1.0 and a V2.0, and what the host cannot show |
| 12 | [Automated tools](#12-automated-tools) | What the scripts and the host tests catch, and what they cannot |
| 13 | [Media, consistency and links](#13-media-consistency-and-links) | Recorded sound, sensory instructions, the buzzer's sounds, rows that go somewhere, the footer, Help |
| 14 | [Closed functionality and physical controls](#14-closed-functionality-and-physical-controls) | No screen reader or speech: what replaces names, announcements and text scaling; the three keys, holding OK, key repeat, two keys at once |
| 15 | [Every criterion on the Sticky](#15-every-criterion-on-the-sticky) | Each WCAG 2.2 A and AA criterion: met by a rule, closed, not here, or decided in DESIGN.md |

---

## 1. Scope

**Every FolloUp screen meets WCAG 2.2 level AA, on both refreshes and in every state, with EN 301 549's
closed-functionality clauses standing in where a criterion needs an accessibility API.** AA is the level laws and
procurement rules cite (the EU's EN 301 549, the US Section 508, the European Accessibility Act).

- **WCAG is written for the web and applies to the Sticky's firmware too.** The W3C's WCAG2ICT reads each criterion for
  non-web software, and EN 301 549 clause 11 applies it to any software with a user interface; §15 maps every
  criterion to where this doc meets it.
- **The Sticky is closed functionality.** Names, roles and announcements have no reader to reach, and text cannot be
  scaled by a system setting; §14 holds what replaces each. Every other floor here holds unchanged — contrast, colour,
  target size, reflow, focus, time and flashing.
- **The keys reach everything.** UP, DOWN and OK alone do every job a finger does, on every screen and overlay
  (DESIGN → Focus and input); touch adds a way, never the only one (§5, §6). The keys work with wet hands, gloves or a
  tremor where the glass does not (DESIGN → Overview → Principles, 1).
- **DESIGN.md sets these floors above AA, and they win here.** Every touch target is 64 px, 6.9 mm (§6). Every word
  that must read black on white or white on black is 21 : 1 by the levels (§2). Nothing is under `caption`, 26 px (§3).
  Nothing is timed to leave but a toast's outcome, after 5 s, a password's last character, and a hands-free
  recording's save sheet, which saves as Note 5 s after it shows, or after the last press or touch (§8).
- **Conformance is per screen and per state, on both refreshes.** A screen passes only when its focused, open for
  editing, pressed, chosen, disabled, busy, error and empty states pass too. Each is checked after a partial and after a
  full refresh, both one bit a pixel, on a V1.0 and a V2.0.

## 2. Contrast and colour

**Text needs 4.5:1 against what is painted under it, and non-text that carries meaning 3:1 — measured as the glass
paints it on the refresh that draws it.** A token's hex is not what the glass shows: a solid level 1 draws black and a
level 2 white on a partial, and a grey fill draws as its dither on every refresh.

| Criterion | The floor | How to meet it | How to test |
| --- | --- | --- | --- |
| WCAG 1.4.3 Contrast (Minimum) | Text 4.5:1; large text — 24 px regular or 18.66 px bold, converted to the glass (§6) — 3:1 | Words only black on white, white on black, black on the light dither or on `chrome` (DESIGN → Elevation & Depth → Dither); a pair the product keeps painting is a row in CONTRAST §2 | `contrast.py --refresh partial` and `--refresh full` on each pair; the design check recomputes CONTRAST §2's table on every change |
| WCAG 1.4.11 Non-text Contrast | 3:1 for the parts of a control needed to see it is there and what state it is in (a toggle's thumb, a checkbox's box, a slider's fill and knob), the focus ring, glyphs that carry meaning | A `spacing.stroke.default` black outline where a control's face is white or a dither; the black thumb, fill or chosen item where the track is a dither, whose own edge is 1.3:1 and no boundary (CONTRAST §2) | `contrast.py --min 3`, against each ground the part touches |
| WCAG 1.4.1 Use of Colour | Grey is never the only way to tell something | Chosen is an inversion, focus the ring, an error a mark and words, a disabled control its reason in words (DESIGN → Components → States) | Every screen in its partial-refresh form: one bit a pixel, everything still reads |

- **Measure each refresh.** A partial thresholds each solid pixel at half — level 0 and 1 black, 2 and 3 white
  (`PackMono` in `components/lvgl_display/display.cpp`). A greyscale full refresh keeps four levels, the top two
  bits of the 8-bit grey (`PackGray`). `contrast.py --refresh partial|full` paints a solid colour as each does.
  `text-secondary` is 7.5:1 on a greyscale frame and 21:1 on a partial. Dark grey on black is 2.8:1 on a greyscale
  frame and 1:1 on a partial, so it is never painted (DESIGN → Colors → Contrast floors).
- **Measure a dither as its pattern's average in linear light.** A dither is locked to the glass's pixels and survives
  every refresh, so it is not thresholded. Its names in `contrast.py` are `dither-dark` (one white pixel in four),
  `dither-light` (three in four), `eighth`, `eighth-diamond` (`chrome`) and `sixteenth`. Black words on the light
  dither are 16:1. White words on the dark dither are 3.5:1, under the floor, so words never stand there
  (CONTRAST §2).
- **Every word and mark on a dither carries the white keyline**, `spacing.stroke.hairline` round its ink, so the dots
  never touch a stroke (DESIGN → Elevation & Depth → Dither). The ratio assumes the keyline; a word drawn without it
  breaks up however its average measures.
- **The ratios are the levels', not the glass's.** E-paper's white is paper grey and its black is not ink black, so
  every computed ratio is an upper bound; the glass's own is an open item (DESIGN → Open items), and the walk in light
  judges it (§11).
- **Never dim text with opacity.** LVGL blends every `text_opa` with what is under it, and the blend then thresholds to
  black or white, or to a level a partial collapses; a secondary word is `text-secondary`, solid.
- **Only disabled and decorative things are exempt** (WCAG 1.4.3, 1.4.11), and logotypes. A disabled control's words
  are a sparse dither, 1.23:1 on its face and 1.14:1 on the white, held by legibility on the glass and by the reason in
  solid `caption` beside it (DESIGN → Components → States → Disabled). An elevation offset is decoration. A hint, a
  timestamp, the status bar's clock and a count badge's digits carry meaning and meet 4.5:1.
- **A focus ring meets 3:1 against what it touches** — the white between it and the control, and the ground outside
  it: black on white, 21:1, whether the control is chosen or not (FOCUS §7).
- **The charge LED speaks in colour** — yellow-green on USB, red while charging (STICKY_HARDWARE_SPECS §9) — and the
  firmware does not drive it, so the glass says the same in words and glyphs: the status bar's battery and its
  charging state. A status light the firmware drives meets WCAG 1.4.1 and 2.3.1 as the `input-and-feedback` skill's
  FEEDBACK §6 says.

## 3. Text size and reflow

**Text is sized for the glass at 235 ppi and the distance it is read from, never under `caption`; a large-text mode
stands in for the system text size the Sticky does not have; and words wrap on the one glass rather than run off it.**

| Criterion | The floor | How to meet it | How to test |
| --- | --- | --- | --- |
| WCAG 1.4.4 Resize Text | Text can be made larger with nothing cut off or overlapping | No system text size exists, so a large-text mode instead (EN 301 549 5.1.4, below); it is an open item in DESIGN.md | Every screen in the mode, read at the brief's viewing distance |
| WCAG 1.4.10 Reflow | Content reads with one direction of scrolling at a narrow width | The glass is one fixed 480 × 800 column: labels wrap (`LV_LABEL_LONG_MODE_WRAP`) and content turns by page on one axis (DESIGN → Layout → Paging) | The longest string on the glass, in the mode |
| WCAG 1.4.12 Text Spacing | Spacing the person sets breaks nothing | The person cannot set spacing, so the test does not apply; a text box still grows with its words | — |

- **Convert on this glass.** 235 ppi is 9.25 px a millimetre and 3.26 px a point; a capital's height in pixels is its
  millimetres × 9.25.
- **Nothing is set under `caption`, 26 px**, and the regular weight only at `body`'s 30 px and `caption-regular`'s
  26 px — a lighter stroke breaks up at one bit a pixel (DESIGN → Typography → Face).
- **A large-text mode makes a capital H subtend at least 0.7°** at the viewing distance DESIGN.md names
  (EN 301 549 5.1.4). The H's height is the distance × tan 0.7°, about 1.22 % of it: 3.7 mm at 300 mm, 34 px on this
  glass; 4.9 mm at 400 mm, 45 px; 6.1 mm at 500 mm, 56 px. The viewing distance is an open item, and the
  conformance table rates 5.1.4 Partially supports (DESIGN → Accessibility → Conformance).
- **The H is the font's cap height, not its size.** Read Bitcount Single's own metric from the compiled font. Each size
  is a font compiled on its own, at a multiple of 10 px so every cell is whole pixels, so a mode that steps each role up
  costs flash and needs sizes the scale has (DESIGN → Typography → Scale and roles).
- **The mode is a setting kept across restarts** (in NVS), reached without reading small text (§14), and every screen
  is laid out to take it.
- **Wrap words people read; truncate only a label whose full words are one press away** (DESIGN → Typography →
  Reading). `LV_LABEL_LONG_MODE_DOTS` writes three full stops of its own; a scrolling label is motion and never used
  (§8).
- **Text in an image neither resizes nor reflows** — images of text are in §13 (WCAG 1.4.5).

## 4. Structure, names and labels

**With no screen reader, what the glass shows is the name, the role and the state: every control carries a word, every
screen a title, and every state is drawn by more than grey.**

| Criterion | The floor | How to meet it |
| --- | --- | --- |
| WCAG 1.1.1 Non-text Content | An image that carries meaning has a text alternative; a decorative one says nothing | A word beside a glyph that carries meaning, or on the screen it opens; a glyph alone only where DESIGN → Exceptions registers it (the icon button's closed set, the signal glyph, the status glyphs) |
| WCAG 1.3.1 Info and Relationships | Structure shown is structure | No tree to mark: a heading looks like one and a group reads as a group, through the type roles and the spacing's pairs and groups (DESIGN → Layout → Spacing) |
| WCAG 1.3.2 Meaningful Sequence | The reading order is the order it means | The focus order is the reading order (§5) |
| WCAG 2.4.2 Page Titled | Each screen says what it is | Its `headline`, the first line of its content — Notes, To-dos, Follow-ups, Settings, Wi-Fi — no two screens the same |
| WCAG 2.4.6 Headings and Labels | Headings and labels say what follows them | Words from DESIGN → Voice & Content Strategy, never decoration |
| WCAG 2.5.3 Label in Name | A control's name contains its visible label | The visible label is the name |
| WCAG 3.1.1 Language of Page | The language is known | English or Simplified Chinese, one at a time, chosen by the person ([APP_ARCHITECTURE §13](../../../../docs/APP_ARCHITECTURE.md#13-language)) |
| WCAG 4.1.2 Name, Role, Value | Every control's name, role and state are exposed | No API to expose them to, so the criterion gives way to §14 — the visible label and the drawn state carry them |

- **Build every control from the kit** (`components/widgets`, DESIGN → Components → The kit). Its widgets carry their
  states (`LV_STATE_CHECKED`, `LV_STATE_DISABLED`), the ring outside, the pressed look for touch and their place in the
  screen's group; a plain `lv_obj` with an event callback has none of them until it is given them.
- **A glyph that carries meaning has a word with it** — Wi-Fi's signal and padlock beside the network's name, a
  follow-up's glyphs beside its words; a glyph alone is for what the person already knows, and each such case is an
  exception DESIGN.md argues.
- **State is drawn by more than grey** — the inversion of a chosen row, a toggle's thumb, a check, the heavier ring of
  a control open for editing, a word (§2).
- **A mark whose state cannot be told by its look is a word too** — "Done", never a grey; a busy button reads
  "Summarizing…" (DESIGN → Components → States).

## 5. Keyboard and focus

**Everything FolloUp does, UP, DOWN and OK alone can do, in the reading order, with focus always visible and never
trapped.** WCAG's "keyboard" is any key input: here the three keys, an LVGL keypad (`LV_INDEV_TYPE_KEYPAD`,
`components/lvgl_display/input.cpp`). This section holds the floors; the model that meets them — when the ring shows,
where the next step starts, overlays, the ring itself, what takes focus, each key's one job — is FOCUS, in this skill's
[focus.md](focus.md), and the firmware's side is APP_ARCHITECTURE §7.

| Criterion | The floor | How to meet it |
| --- | --- | --- |
| WCAG 2.1.1 Keyboard | Every action works from the keys, without a specific timing for an individual press | Every control is a stop in its screen's or overlay's group, which the router binds to the keys (APP_ARCHITECTURE §7); a page of facts is a stop, so the keys reach every page; holding OK records, and nothing else needs a hold (§8) |
| WCAG 2.1.2 No Keyboard Trap | Focus can always leave by the input that moved it | OK closes a control open for editing; every overlay closes by Cancel, or the save sheet by a row; every screen has Back on the glass (EN 301 549 5.1.6.2) |
| WCAG 2.4.3 Focus Order | Focus moves in an order that keeps meaning | A group focuses in the order objects joined it, so a screen builds its controls top to bottom; the keyboard walks the field, its button, every key from row 1 to the bottom row, Cancel, the action (DESIGN → Focus and input) |
| WCAG 2.4.7 Focus Visible | The focused control shows it | The one ring, `spacing.stroke.focus` black, `spacing.focus-offset` outside the control, styled on `LV_STATE_FOCUS_KEY` by `ui` (FOCUS §7); never an outline or border zeroed there without a replacement |
| WCAG 2.4.11 Focus Not Obscured (Minimum) | The focused control is never wholly hidden by something on top | The status bar, the status band and the footer are regions that never cover content; the page turns to a focused row with the ring's reach (`ui::ShowWhenFocused`); the toast alone covers, and DESIGN → Exceptions declares it |
| WCAG 3.2.1 On Focus | Taking focus changes nothing on its own | The ring passing over a row opens nothing, plays nothing and changes no value |

- **Hidden means out of the group**, not just invisible. An LVGL group skips objects with `LV_OBJ_FLAG_HIDDEN` (on
  themselves or a parent) and `LV_STATE_DISABLED`, and nothing else — an object at opacity 0, moved off the glass or
  on a screen not loaded is still walked. Each screen and each overlay has its own group (APP_ARCHITECTURE §7).
- **An overlay takes focus in, keeps it, closes by Cancel, and hands focus back to what opened it** (WCAG 2.1.2,
  2.4.3) — the router's overlay stack; how, and where focus goes when the opener is gone: FOCUS §5.
- **A value control is one stop, opened by OK** (WCAG 2.1.1) — a range slider, a roller, a text view being read take
  UP and DOWN as their own until OK closes them, drawn with the heavier ring: FOCUS §2, §8.
- **A disabled control is never a stop and never ringed**, and its reason is in words (DESIGN → Components → States).

## 6. Pointer, touch and gesture

**Every target on the GT911 is big enough for a finger, nothing fires until the finger lifts on the control, and
whatever a gesture does, a key does too.**

| Criterion | The floor | How to meet it |
| --- | --- | --- |
| WCAG 2.5.8 Target Size (Minimum) | 24 × 24 CSS px, or a smaller target spaced so a 24 px circle centred on it touches no other target | Every target `spacing.target`, 64 px, 6.9 mm; a control drawn smaller pads its hit area to 64 (`lv_obj_set_ext_click_area`) — a toggle draws 32 high, a checkbox 44, a text input's button 32 (DESIGN → Focus and input → Hit areas) |
| WCAG 2.5.1 Pointer Gestures | A swipe also works with one pointer, without a path | A swipe up or down turns one page of a list view or a text view, or a screenful less one row of a section view, and UP and DOWN move it too; no gesture needs two fingers |
| WCAG 2.5.7 Dragging Movements | Anything dragged can also be done without dragging | A range slider takes a tap on its track and OK then UP and DOWN; a sheet has no drag, throw or handle — its way out is Cancel |
| WCAG 2.5.2 Pointer Cancellation | An action fires on the lift, over the control; sliding off cancels it | Below |
| WCAG 2.5.4 Motion Actuation | Anything triggered by moving the device also has a control, and the motion can be turned off | Auto-sleep polls the IMU, and motion wakes a sleeping panel (FOLLOUP_UI_PORT §19, Auto-sleep); every key and a touch wake it too, so motion is never the only way. The wake by motion has no setting to turn it off: the person's decision, 2026-12-23, as the earlier firmware's. A new function that listens to motion owes a key path |
| WCAG 1.3.4 Orientation | Every screen works in both orientations unless one is essential | The glass is drawn portrait, 480 × 800, the keys on its right edge; one orientation, essential to the keys' place |

- **WCAG's 24 CSS px on this glass** is 6.35 mm at the CSS reference pixel's 96 ppi, 59 px, or 35 px by the
  handheld convention of n × ppi ÷ 160; `spacing.target`'s 64 px clears both, under the 9 mm a fingertip is comfortable
  with. LVGL's `LV_DPX(n)` follows the display's DPI, `LV_DPI_DEF` (130) until `lv_display_set_dpi` sets 235.
- **No two targets overlap**, and focus stops sit `spacing.md` apart, so no ring touches a neighbour (DESIGN → Layout →
  Spacing).
- **Act on `LV_EVENT_CLICKED`.** LVGL sends it on the lift, and not when the press turned into a scroll.
  `LV_EVENT_PRESSED` fires at touch-down and carries only feedback: the pressed look, which the router keeps to a
  finger (APP_ARCHITECTURE §7 → The pressed look), and the tick.
- **Sliding off cancels at the lift.** The router's slide-off finds the control a contact pressed and, past its hit
  area and `spacing.md`, sends it `LV_EVENT_PRESS_LOST` and forgets the contact, so no click reaches it (APP_ARCHITECTURE
  §7 → Slide-off). A range slider lifted off that way keeps the value it had when the finger went down.
- **A key acts on its press as LVGL reads it; holding OK is a hold** — `lvgl_display` takes a hold of OK, so its
  release presses nothing (`OkHold`, `key_rules.h`), and the recording that begins at 1 s is announced by
  `sound.recording-start` (§8).
- **A swipe is decided on the lift and turns one page, never a pixel.** It takes 64 px of travel, or a flick at the end
  of a drag of 24 px. A drag pulled back or a finger that rested turns nothing, and nothing follows the finger
  (INPUT §7). A cancelled swipe commits nothing.
- **A touch outside a dialog or a sheet is eaten** — the tick, and nothing reaches the page behind (DESIGN → Focus and
  input).

## 7. Content on hover or focus

Does not apply on the Sticky: the GT911 reports contact only, so there is no hover, and focus alone shows nothing new
(WCAG 3.2.1, FOCUS §1).

## 8. Time, motion and flashing

**No control or entry times out but a hands-free recording's save sheet, which saves as Note 5 s after it shows, or after the last press or touch; a
recording stops at 10 s, and a hands-free one at a pause. Only a toast's outcome, a password's last character and that
sheet leave on a timer. No press needs a timing but holding OK to record. Nothing moves on its
own faster than every 5 s, nothing animates, and a full refresh is never repeated back to back.**

| Criterion | The floor | How to meet it |
| --- | --- | --- |
| WCAG 2.2.1 Timing Adjustable | A time limit can be turned off, adjusted or extended, unless it is real-time or essential | A hands-free recording's save sheet saves the clip as a Note `motion.save-dwell`, 5 s, after it shows, or after the last press or touch, whatever row has the ring; any press starts the 5 s again, and none runs under a key, a finger or a dialog, but nothing warns of it and no setting turns it off or lengthens it, so it does not meet the criterion: a declared exception (DESIGN → Exceptions → The hands-free save sheet saves as Note). No other control or entry has a time limit: a status line stays until the next change of screen or its caller retracts it, and a toast's wait until its outcome. A recording has limits, with no setting to lengthen them: a clip stops at 10 s, held or not (`recording_service::kMaxRecordingMs`), and a hands-free one also ends after 1.5 s of pause once speech is heard, or after 4 s with no speech (`record_rules.h`; DESIGN → Accessibility → No time limits; FOLLOUP_UI_PORT §20). A toast's outcome leaves 5 s after it shows, or sooner at a press, with no setting to turn that off: a declared exception, so the criterion is met only in part (DESIGN → Exceptions → The toast's outcome leaves by itself). A masked field's last character hides after `motion.password-reveal`, feedback that loses nothing (DESIGN → Exceptions). Sleep never loses work (DESIGN → Accessibility) |
| WCAG 2.1.1 Keyboard, its timing clause | No action needs a specific timing for an individual press | Holding OK records, and recording is reached by nothing else today (below) |
| WCAG 2.2.2 Pause, Stop, Hide | Content that moves, blinks, scrolls or updates on its own for more than 5 s, beside other content, can be paused, stopped or hidden | Nothing animates; a recording's timer and a wait's progress update no faster than every 5 s (`motion.self-update`) and the clock once a minute; a covered screen stops updating itself |
| WCAG 2.3.1 Three Flashes or Below Threshold | Nothing flashes more than 3 times in any second | Below: the full refresh |
| WCAG 2.3.3 Animation from Interactions (AAA) | Motion a person's action sets off can be turned off, unless it is essential | Nothing to turn off: no action sets off motion (below) |

- **Nothing animates** (DESIGN → Motion → Nothing animates). Every motion token is a step, so a change is the next
  frame. No `lv_anim`, fade, style transition, spinner, scrolling label, blinking cursor or `LV_ANIM_ON` scroll: e-paper
  draws each frame as a refresh, so an animation is a run of partials the glass cannot show, each costing battery.
  The `motion` skill's check finds the LVGL calls that animate (§12).
- **So there is no reduced-motion setting.** WCAG 2.3.3 is AAA, and on the Sticky every move is already the reduced
  variant: the end state carries the meaning, in one refresh.
- **A wait shows still words.** Nothing for its first second (`motion.wait-indicator`), then words of what is happening
  — "Transcribing…" — never a spinner, which would read as frozen on a glass that cannot move it.
- **The full refresh flashes the whole glass black and white**: 1 s on a V2.0, 1.6 s on a V1.0. It is drawn on
  waking and after twenty partials. It is drawn on closing the
  keyboard, on locking and unlocking, and on Home pressed on Home (DESIGN → Motion → Nothing animates). Going to sleep
  is no full refresh. The sleep mark is a partial. A full or grey refresh asked for sooner after the last one ended than that one took waits out the rest,
  so two never run back to back (`WaitAfterFlash`, STICKY_EPAPER_WAVEFORMS §3.4). How many times one full refresh's
  waveform flashes within its second, against WCAG's three, is an open item (DESIGN → Open items); until it is
  measured, a change never adds a full refresh where a partial serves, and never shortens the gap.
- **On both boards a new screen is one partial**, so the glass does not flash black as a full refresh does
  (STICKY_EPAPER_WAVEFORMS §5).
- **Holding OK is a timed press.** A hold records from 1 s to its release or 10 s (DESIGN → Focus and input). A person
  with a tremor or who presses slowly can start a recording by mistake, and one who cannot hold cannot record: a
  press-to-start and press-to-stop recording beside the hold is an open item (DESIGN → Open items). The hold's length
  is a setting the product keeps, generous by default, or recording has an untimed path.
- **OK pressed twice locks and unlocks** (DESIGN → Focus and input) — a double press is a timed press too, with an
  untimed path or a window that is a setting; a click on OK waits out no double-press window before it acts.
- **A held UP or DOWN repeats** after `motion.key-repeat-delay`, 600 ms, every `motion.key-repeat-period`, 500 ms,
  each step only once the last is on the glass. Neither can be set or turned off, which EN 301 549 5.7 asks for; the
  conformance table rates it Does not support (§14).

## 9. Forms and errors

**Every field has a visible label and asks for its entry in the fewest presses; an error says what went wrong and what
to do, in words, where the person is.**

| Criterion | The floor | How to meet it |
| --- | --- | --- |
| WCAG 3.3.2 Labels or Instructions | Every field has a visible label; a placeholder is not a label | The keyboard's field and a text input keep their label; the placeholder is `caption` beside it, never the name (DESIGN → Components) |
| WCAG 1.3.5 Identify Input Purpose | A field's purpose can be read by software that fills it | Nothing on the Sticky fills a field for the person; a value the device already knows is filled in — a saved network's name (WCAG 3.3.7) |
| WCAG 3.3.1 Error Identification | An error is named in text, tied to its field | The words on the glass where the field is, or in the status line it raised, and `sound.error` with them |
| WCAG 3.3.3 Error Suggestion | The message says how to fix it, when that is known | "Couldn't reach Wi-Fi. Check the network in Settings." — never "Invalid input" (DESIGN → Voice & Content Strategy) |
| WCAG 3.3.4 Error Prevention (Legal, Financial, Data) | A submission that deletes data can be reviewed, corrected or undone | A destructive action asks first in a dialog that opens on its least destructive button (FOCUS §5) |
| WCAG 3.3.7 Redundant Entry | Information already entered in a process is not asked for again | Prefill it, or offer it to pick in the select sheet |
| WCAG 3.3.8 Accessible Authentication (Minimum) | Signing in never depends on remembering or transcribing | A Wi-Fi password is typed, and its last character shows briefly as typed; the eye shows the whole password (DESIGN → Exceptions → A password's last character) |
| WCAG 3.2.2 On Input | Changing a value changes nothing large on its own | A setting changes where it is; only a row that says it goes somewhere goes. Welcome's Language pick alone moves the focus on, to Next on the same card (`FOCUS §8`) |

- **Check an entry when it is committed** — the keyboard's action pressed, a roller closed by OK — never on every key;
  an error raised mid-entry interrupts the person for a value they have not finished.
- **Ask for an entry in the fewest presses** — a roller for a number or a time (Time's Day, Hour and Minute), a select
  sheet to pick from, never letters to spell. The keyboard walks key by key and costs many presses a letter
  (DESIGN → Focus and input).
- **A disabled control's reason is on the glass** beside it, in solid `caption`, or the control stays enabled and
  explains on press — prefer explaining over disabling (DESIGN → Components → States → Disabled).
- **An enabled control never looks disabled, and a disabled one never looks enabled** — the look is the only state a
  person reads.

## 10. Status messages

**A change that appears without moving focus — "Saved", "Card read.", "Transcribing…", a failure — is seen and heard
where the person is** (WCAG 4.1.3). With no reader to announce to, EN 301 549 11.4.1.3.2 makes the criterion not
applicable, and this section says what stands in.

- **News that asks nothing goes in the status line** — the band a screen that can get news reserves under its title,
  white until news comes, so nothing moves (DESIGN → Layout → Regions; `router::Say`, APP_ARCHITECTURE §7 → The status
  line). It never covers a ring (WCAG 2.4.11).
- **An outcome sounds as its words are set** — `sound.success` once the action has succeeded, `sound.error` when it
  failed, never for a request merely sent; the status line's info is silent (DESIGN → Motion → Sound). The sound
  leads the words by the refresh that draws them, and every sound has its words (EN 301 549 5.1.5). One sound waits.
  A recording thrown away as it stops tells "Recording discarded", and that toast's `sound.success` plays after the
  stop sound (DESIGN → Motion → Sound).
- **The toast covers what is under it** until its outcome goes, after 5 s or at the next press — a declared exception (DESIGN →
  Exceptions → The toast covers what is under it); it takes no focus (FOCUS §9).
- **A message never moves focus**; the person stays where they are (FOCUS §9).
- **One message per change** — the newest line replaces the one showing, with no queue; the same words again draw
  nothing and sound again, so a press always hears its outcome.

## 11. The walks

**An agent checks what code and the host can show; the person walks the screen on a V1.0 and a V2.0 for what only
use can show.** A walk is never claimed as passed from reading code. The `bench-runner` flashes the board and reaches a
screen with `key up|down|ok`; the walk itself is the person's.

| Walk | Steps | Passes when |
| --- | --- | --- |
| The keys | UP, DOWN and OK alone, from a screen's arrival: the first press, every stop, every page, open and close each value control, each overlay, Back from the screen | The first press only rings; every action reachable; the ring whole on every stop and never on a control off the glass; order follows reading order; nothing traps the keys |
| Holding OK and key repeat | Hold OK to 1 s and release; hold it past 10 s; hold UP and DOWN through a long list; then press slowly and press twice quickly | A recording starts only from a hold, with its sound; a slow press is a press; the walk never runs ahead of the glass; two quick presses lock only when meant |
| Touch | Every target with a fingertip; each swipe, a short drag, a drag pulled back, a slide-off | Targets hit first time; a swipe turns one page and a pulled-back one none; sliding off presses nothing; every gesture also done by the keys |
| Both refreshes | Each screen after twenty partials and after a full refresh, on both boards | Every word and ring reads in the one-bit form; no grey is the only difference; no ghost hides a state |
| Flashing | Each path to a full refresh: wake, Home on Home, the keyboard closing, locking and unlocking | One flash at a time, never two back to back |
| Light and angle | The device in daylight and under a lamp, at the angles it hangs and is held, on the glossy V1.0 and the matte V2.0 | Every word and ring reads; no dither or `caption` word lost to glare |
| Hands | Wet or cold hands, gloves, one hand holding the device | Every key found by touch and pressed; the keys do what the glass will not |
| Sound | Each press, each end of a list, each outcome, eyes on the glass and then away | Each has its sound; every outcome sound has its words on the glass, but a setup page write's, on the page (DESIGN → Exceptions → A setup page write sounds on the Sticky) |

**What needs the glass.** The host's LVGL renders layout, focus order and the ring's box, never the glass's paper white,
a dither's look under a keyline, ghosting, the flash, the matte and glossy finishes in light, the GT911's accuracy, the
keys' feel or the buzzer's loudness — those are judged on the device.

## 12. Automated tools

**Automated checks find only part of the failures.** Run them on every change; they never replace the walks (§11).

| Tool | Catches | Misses |
| --- | --- | --- |
| `contrast.py` with `--refresh partial` and `--refresh full`, dithers by name | A pair under its floor as each refresh paints it | The glass's own white and black, glare, a missing keyline |
| The design check (the `design-system` skill) | CONTRAST §2's pairs recomputed against DESIGN.md on every change | A pair never filed |
| `a11y_check.py`, this skill's pattern check on the UI's C and C++ | The focus ring removed (A10), text dimmed with opacity (A11), a keypad with no group (A12), a touch hold that acts (A14) | Focus order, words that make sense, contrast as drawn, holding OK, everything a person sees |
| `motion_check.py`, the `motion` skill's check | Anything set to animate: `LV_ANIM_ON`, scroll on focus, `lv_anim`, fades, spinners, screen-load transitions | A redraw the change did not need, a self-update faster than `motion.self-update` |
| The screen audit, `tests/host/screen_audit_lvgl_test.cpp` | Every stop of every screen and overlay focused as a key does: a ring cut off or a second ring, an instruction on a screen (FOCUS §7) | A sibling or an overlay drawn over a ring; legibility on the glass |
| The focus and press host tests, `focus_rules_lvgl_test.cpp`, `press_lvgl_test.cpp`, `slide_off_lvgl_test.cpp`, `swipe_lvgl_test.cpp` | The first press that only rings, the pressed look kept to a finger, slide-off, one swipe one page | The glass, the GT911, timing under a real refresh |

No accessibility auditor exists for LVGL; the walks find the rest.

## 13. Media, consistency and links

**The rest of AA: recorded speech informs only through its words, instructions never rest on shape or place alone, the
buzzer never plays on its own for long, and the same thing looks, sits and is named the same on every screen.**

| Criterion | The floor | How to meet it |
| --- | --- | --- |
| WCAG 1.2.1–1.2.5 Time-based Media | Recorded audio that carries information has a transcript | A recording's words reach the person as its transcript and its summary on the glass; the Sticky plays no recording back |
| WCAG 1.3.3 Sensory Characteristics | An instruction never rests only on shape, size, position, colour or sound | Keys are named — "UP", "OK" — never "the top key on the right" |
| WCAG 1.4.2 Audio Control | Sound that plays on its own for more than 3 s can be stopped or turned down | Every sound is at most `sound.max`, 600 ms (DESIGN → Motion → Sound); a mute or volume setting is decided with the open item on a press answered without sound |
| WCAG 1.4.5 Images of Text | Text is drawn as text, unless the look is essential | Every word in the compiled fonts, Bitcount's or Noto Sans SC's for Chinese; logotypes are exempt |
| WCAG 2.4.4 Link Purpose (In Context) | A control that goes somewhere says where, alone or with its row | A Home row named for the screen it opens; a footer tile is one of five fixed glyphs at fixed places (DESIGN → Exceptions → The global footer's tiles) |
| WCAG 3.2.3 Consistent Navigation | Navigation repeated across screens keeps its order | The footer's five tiles — Settings, Wi-Fi, Time, Sticky, Home — in one order on every screen but Welcome |
| WCAG 3.2.4 Consistent Identification | The same function has the same name and glyph everywhere | One label per action, from DESIGN → Voice & Content Strategy → Words FolloUp uses |
| WCAG 3.2.6 Consistent Help | Help offered on several screens sits in the same place on each | One Help screen, in one place; it is not built, and Welcome teaches the conventions at first run (§14) |

## 14. Closed functionality and physical controls

**The Sticky has its own screen, no screen reader, no speech and no system settings: it is closed functionality.**
FolloUp teaches its conventions once, in Welcome, draws no instruction anywhere else, pairs each sound with words and
declares the duties it cannot meet. It meets the rest, and its three keys work without vision, grasping, force or two
hands. The standard is EN 301 549 (V3.2.1, which cites WCAG 2.1): clause 5.1 for closed functionality, 5.5–5.9 for
operable parts, 8.4 for mechanical parts. Every other floor in this doc holds unchanged (§1).

| Where a criterion needs an accessibility API | Closed functionality meets instead (EN 301 549) |
| --- | --- |
| Name, Role, Value (WCAG 4.1.2); Status Messages (4.1.3) | Not applicable (11.4.1.2.2, 11.4.1.3.2) — the visible label, the drawn state and the status line carry them (§4, §10) |
| Non-text Content (1.1.1) | Speech output of each meaningful image's alternative (5.1.3.6) — the Sticky has no speech; a visible word beside it |
| Resize Text (1.4.4) | A large-text mode with a capital H at 0.7° at the stated viewing distance (5.1.4; §3) |
| Keyboard (2.1.1), on a device closed to keyboards | Every function operable without vision, through the non-visual mode (5.1.6.1) — none exists |
| No Keyboard Trap (2.1.2) | Focus moved by an input can leave by the same input (5.1.6.2) |
| Info and Relationships (1.3.1), Meaningful Sequence (1.3.2), Label in Name (2.5.3) | Speech that lets the person match what they hear to what is on screen (5.1.3.3, a recommendation) |
| Language (3.1.1); Error Identification (3.3.1) | Speech in the language on screen (5.1.3.14); speech that names the field in error (5.1.3.15) |

- **Never substitute visible instructions for a screen reader.** The duty is non-visual access, by speech or touch
  (EN 301 549 5.1.3.1). Words on the glass reach sighted people, who do not need them, and add the clutter WCAG 3.3.2
  warns against. No key legend or instruction is drawn on any screen but Welcome (DESIGN → Accessibility); the screen
  audit holds it (§12).
- **Teach conventions once.** UP and DOWN move or step, OK presses, holding OK records, held keys repeat, the first
  press shows the ring and moves nothing: taught in Welcome at first run and from Settings' Setup guide, and kept on one
  Help screen in one place (WCAG2ICT best practice for 3.2.6). No other screen repeats them.
- **Hint at nothing.** Label every input; no hint stands for an interaction, unusual or not — the person's decision
  (DESIGN → Accessibility). The interface implies its use: a button looks pressable, a roller shows its neighbours, an
  open control has its heavier ring.
- **Pair each sound with something visual.** Every outcome's sound has its words (5.1.5), a setup page write's on the
  page (DESIGN → Exceptions → A setup page write sounds on the Sticky). The tick and `sound.at-end`
  have nothing on the glass, an open item (DESIGN → Open items → A press answered without sound).
- **Declare unmet duties in DESIGN.md's conformance table.** Rate each Supports, Partially supports, Does not support
  or Not applicable, with a reason, built from §15's map. Without speech, 5.1.3.1 is Does not support, and
  5.1.3.2–5.1.3.16 are Not applicable with it.
- **A non-visual mode is not possible on this hardware**: the buzzer plays tones, never speech. DESIGN.md records that,
  and who it leaves out, as an open item (A spoken mode); a person who cannot see the glass is not served.
- **Without speech, state and outcome are shown by more than words.** Draw state by more than grey (§2), and give each
  outcome its sound word, always with its words.
- **Accessibility settings are reached without the ability they make up for** (EN 301 549 5.2) — a large-text mode, a
  key-repeat setting and a hold's length are reached from a path that needs no small text and no hold: Settings, by
  UP, DOWN and OK, or a first-run screen.
- **The three keys are found and told apart without looking, and without acting** (5.5.2) — by their place on the right
  edge, OK first from the top (STICKY_HARDWARE_SPECS §9). The touch glass and the AI button's role are not found by
  touch, which the conformance table declares.
- **A toggle's state is shown by sight** (5.6.2) — the thumb and the word; with no haptic it is not felt, and the
  conformance table records that with the non-visual mode.
- **Key repeat that cannot be turned off has its delay adjustable to 2 s and its rate down to one per 2 s** (5.7);
  **the time in which a second strike of the same key is ignored is adjustable up to 0.5 s** (5.8). A held UP or DOWN
  repeats at 600 ms then 500 ms, fixed: a setting for it is an open item (DESIGN → Open items → A setting for the keys'
  repeat).
- **No action needs two inputs at once as its only way** (5.9). Holding OK and UP together turns FolloUp off, and
  Settings can too, so the combination is not the only way (DESIGN → Focus and input).
- **A mechanical control needs no more than 22.2 N to operate, or has another way that does** (8.4.2.2) — the keys'
  force is Seeed's.
- **The power key keeps its meaning on every screen** — OK wakes the board and a hold records; no screen gives a hold of
  OK another job (FOCUS §10).

## 15. Every criterion on the Sticky

**Every WCAG 2.2 A and AA criterion, with whether a rule in this doc meets it, it needs an API the Sticky does not have,
it does not apply to the Sticky, or DESIGN.md decides — so none is met by accident or skipped in silence.**
EN 301 549 V3.2.1's clause 11 carries WCAG 2.1's criteria; the six new in 2.2 (2.4.11, 2.5.7, 2.5.8, 3.2.6, 3.3.7,
3.3.8) are met because this doc's floor is 2.2. A criterion marked *Decided* is rated in DESIGN → Accessibility →
Conformance.

| Status | Means |
| --- | --- |
| Rule | Met by the section cited; a change that breaks the rule breaks the criterion |
| Closed | Needs an accessibility API the Sticky does not have; §14 says what stands in |
| Not here | Does not apply to the Sticky, for the reason given |
| Decided | Applies, and DESIGN.md rates how FolloUp meets it |

| Criterion | Status | Where |
| --- | --- | --- |
| 1.1.1 Non-text Content | Closed | A visible word (§4, §14) |
| 1.2.1–1.2.5 Time-based Media | Not here | The Sticky plays no recording back; a recording informs through its transcript (§13) |
| 1.3.1 Info and Relationships | Closed | The visible structure (§4, §14) |
| 1.3.2 Meaningful Sequence | Rule | Focus order is reading order (§5) |
| 1.3.3 Sensory Characteristics | Rule | §13 |
| 1.3.4 Orientation | Not here | One portrait glass, the keys on its edge (§6) |
| 1.3.5 Identify Input Purpose | Not here | Nothing on the Sticky fills a field (§9) |
| 1.4.1 Use of Colour | Rule | §2 |
| 1.4.2 Audio Control | Rule | No sound longer than 600 ms (§13) |
| 1.4.3 Contrast (Minimum) | Rule | §2, both refreshes |
| 1.4.4 Resize Text | Closed; *Decided* | A large-text mode, open (§3, §14) |
| 1.4.5 Images of Text | Rule | §13 |
| 1.4.10 Reflow | Rule | Wrap on the one glass, turn by page (§3) |
| 1.4.11 Non-text Contrast | Rule | §2 |
| 1.4.12 Text Spacing | Not here | The person cannot set spacing (§3) |
| 1.4.13 Content on Hover or Focus | Not here | No hover (§7) |
| 2.1.1 Keyboard | Rule; its timing clause *Decided* for holding OK | §5, §8 |
| 2.1.2 No Keyboard Trap | Rule | §5, FOCUS §5 |
| 2.1.4 Character Key Shortcuts | Not here | No character shortcuts; a key on the keyboard only types |
| 2.2.1 Timing Adjustable | *Decided* | A toast's outcome leaves after 5 s; a hands-free recording's save sheet saves as Note 5 s after it shows, or after the last press or touch, not meeting the criterion; a recording stops at 10 s, and a hands-free one at a pause; no other control or entry has a time limit (§8) |
| 2.2.2 Pause, Stop, Hide | Rule | Nothing animates; self-updates every 5 s or slower (§8) |
| 2.3.1 Three Flashes or Below Threshold | *Decided* | The full refresh's flash, never back to back; its count is open (§8) |
| 2.3.3 Animation from Interactions (AAA) | Rule, above AA | Nothing animates (§8) |
| 2.4.1 Bypass Blocks | Not here | No block repeats across screens; EN 301 549 voids it for software (11.2.4.1) |
| 2.4.2 Page Titled | Rule | §4 |
| 2.4.3 Focus Order | Rule | §5, FOCUS §5 |
| 2.4.4 Link Purpose (In Context) | Rule | §13 |
| 2.4.5 Multiple Ways | Not here | EN 301 549 voids it for software (11.2.4.5) |
| 2.4.6 Headings and Labels | Rule | §4 |
| 2.4.7 Focus Visible | Rule | §5, FOCUS §3, §7 |
| 2.4.11 Focus Not Obscured (Minimum) | Rule; the toast *Decided* as an exception | §5, §10, FOCUS §6 |
| 2.5.1 Pointer Gestures | Rule | §6 |
| 2.5.2 Pointer Cancellation | Rule | Slide-off (§6) |
| 2.5.3 Label in Name | Closed | The visible label is the name (§4, §14) |
| 2.5.4 Motion Actuation | Rule | Motion wakes a sleeping panel, and every key does too (FOLLOUP_UI_PORT §19) |
| 2.5.7 Dragging Movements | Rule | §6 |
| 2.5.8 Target Size (Minimum) | Rule | 64 px (§6) |
| 3.1.1 Language of Page | Closed | One language at a time (§4, §14) |
| 3.1.2 Language of Parts | Not here | No reader to switch voice |
| 3.2.1 On Focus | Rule | §5 |
| 3.2.2 On Input | Rule | §9 |
| 3.2.3 Consistent Navigation | Rule, kept though EN 301 549 voids it for software (11.3.2.3) | The footer (§13) |
| 3.2.4 Consistent Identification | Rule, kept though EN 301 549 voids it for software (11.3.2.4) | §13 |
| 3.2.6 Consistent Help | *Decided* | One Help screen, not built (§13, §14) |
| 3.3.1 Error Identification | Rule | §9 |
| 3.3.2 Labels or Instructions | Rule | §9, §14 |
| 3.3.3 Error Suggestion | Rule | §9 |
| 3.3.4 Error Prevention (Legal, Financial, Data) | Rule | §9 |
| 3.3.7 Redundant Entry | Rule | §9 |
| 3.3.8 Accessible Authentication (Minimum) | Rule | The Wi-Fi password (§9) |
| 4.1.2 Name, Role, Value | Closed | §4, §14 |
| 4.1.3 Status Messages | Closed | §10, §14 |
