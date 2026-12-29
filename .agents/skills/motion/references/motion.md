# Motion

How change shows on FolloUp's e-paper glass, where nothing animates and the refresh is the motion. It covers whether a
change is worth a refresh and why there are no curves or durations. It covers how a press looks and what it costs, and
how one change lands in one refresh. It covers how input survives a refresh in flight and what each refresh costs on
each controller. It ends with how the glass stays safe without a setting and the words to name it. People read it to decide how a change reaches the glass;
coding agents read it, through the `motion` skill, before they build, debug or review anything that redraws.

**Where it lives.** It is part of the `motion` skill, with the steps and checks that apply it: [its SKILL.md](../SKILL.md).
The rules it applies are FolloUp's own: DESIGN → Motion (Nothing animates, Press, Waits and things that update on
their own, Sound) holds the decisions, and STICKY_EPAPER_WAVEFORMS how the firmware picks a refresh (§3.7) and what each
costs on each controller; §13 here says where each delay is timed. Those win over this reference. What a press means and what the
buzzer says are the `input-and-feedback` skill's (`INPUT`, `FEEDBACK`); the floors on flashing are the
`accessibility` skill's.

**The target.** The Seeed reTerminal Sticky: an ESP32-S3R8 driving a 3.97-inch e-paper glass of 480 × 800 in
portrait, one to one at 235 ppi — the SSD1677 on a V1.0 board, the SSD2677 on a V2.0, one image for both. LVGL 9 draws one-bit
frames; the display driver turns each into a refresh. Input is GT911 touch and three keys, UP, DOWN and OK; the
answer is the buzzer and the glass. The calls named are LVGL 9.6's, labelled **LVGL**; the figures are the
measurements in STICKY_EPAPER_WAVEFORMS §4.

**Stability.** Cite this doc as `MOTION §n`. Do not renumber; add new material under the next free number.

| Tag | Meaning |
| --- | --- |
| `[HOST]` | Run on the computer, not the board: a host test |
| `[?]` | Unverified — the bullet says what settles it |

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [Whether a change moves](#1-whether-a-change-moves) | Nothing animates, the refresh is the motion, frequency and purpose as the cost of a refresh, keys land at once, the still says everything |
| 2 | [Easing](#2-easing) | No curves on the glass; the places LVGL animates by default, and how each is turned off |
| 3 | [Duration](#3-duration) | Every duration is 0; the delays that remain are tokens; the refresh's own time is the real one |
| 4 | [The press and where a change comes from](#4-the-press-and-where-a-change-comes-from) | The press look, its frame and its cost; a change in place; no hover, nothing grows |
| 5 | [One change, one refresh](#5-one-change-one-refresh) | Parts of a change land together; no second wave; the hold drawn at its edges |
| 6 | [Input during a refresh](#6-input-during-a-refresh) | Presses kept and replayed, the OK gate, a held key at the glass's pace, a refresh that waits shows the latest state |
| 7 | [Rendering and the refresh budget](#7-rendering-and-the-refresh-budget) | What a change costs, the twenty, ghosting and the clean-up, the UI task, covered screens; the numbers and the cheap alternatives (§7.1) |
| 8 | [Safe by design](#8-safe-by-design) | No reduced-motion setting; the full refresh as a flash; nothing self-updates fast or forever |
| 9 | [The refresh brief](#9-the-refresh-brief) | What is settled before a change that redraws is built |
| 10 | [Debugging on the glass](#10-debugging-on-the-glass) | Symptoms mapped to causes, the refresh log, the frame against the ink |
| 11 | [Reviewing a change that redraws](#11-reviewing-a-change-that-redraws) | What a review checks, what it leaves alone, the order of fixes |
| 12 | [Glossary](#12-glossary) | The words for refreshes and the press, so a brief and a review mean the same thing |
| 13 | [The firmware's timers](#13-the-firmwares-timers) | Each delay's symbol and the code that times it |

---

## 1. Whether a change moves

**Nothing animates: a change is the next frame, and the refresh that draws it is the only motion the glass shows
(DESIGN → Motion → Nothing animates).**

- **No slide, fade, scale, spinner, blinking caret or marquee** — e-paper cannot show them, and every step of one is a
  refresh: a partial takes 381–433 ms on a V2.0 and 508–519 ms on a V1.0 (STICKY_EPAPER_WAVEFORMS §4), leaves a trace
  that builds up, and costs battery.
- **Frequency and purpose decide whether a change is worth a refresh**, not whether it moves. A change met many times a
  session — a ring moving, a typed character — gets the cheapest refresh the glass has; a change nobody asked for waits
  for one that happens anyway (the clock redraws on the minute and with any redraw, DESIGN → Layout → Regions).
- **A key lands at once** — the ring reaches its new control in the refresh that follows the press, never through an
  intermediate place, so the person never sees focus where it is not.
- **A state the product sets lands with the screen it belongs to** — a setting read at boot is drawn in the screen's
  first frame, never changed in a second one after it.
- **The still says everything** — the frame after a change carries it whole, in words, glyphs and the press look's
  absence. A fact is never carried by a sequence of frames, since the person sees each frame for as long as it stands.
- **"No change on the glass" is a complete answer** — written down as a decision, so a later review does not reopen it.

## 2. Easing

**There are no curves on this glass: every motion token in DESIGN.md is `steps(1, start)` with no duration, so a
change jumps to its end state in one frame.**

- **LVGL animates by default in several places, and each is turned off on FolloUp:**

  | LVGL default | What it would draw on the glass | FolloUp's setting |
  | --- | --- | --- |
  | A scroll called with `LV_ANIM_ON` | A run of partials, one per step of the scroll | Every scroll is `LV_ANIM_OFF` — the list view's, text view's, section view's, timeline's and pager's page turns, the swipe's put-back |
  | `LV_OBJ_FLAG_SCROLL_ON_FOCUS`, on by default | Focus scrolling the page with `LV_ANIM_ON` | Removed; `ui::ShowWhenFocused` scrolls the page at once (`ui.cpp`) |
  | A switch's knob (`anim_duration` on its style) | The knob sliding across | `lv_obj_set_style_anim_duration(toggle, 0, 0)` (`toggle.cpp`) |
  | Scroll momentum and elastic, on by default | A throw and a bounce after the finger lifts | Momentum removed on every band a finger drags; a swipe turns one page on lift (`INPUT §7`) |
  | `lv_screen_load_anim` | A slide or a fade between screens | The router loads a screen with no transition (APP_ARCHITECTURE §7) |
  | A textarea's cursor, a spinner, a value set with `LV_ANIM_ON` | A blink, a spin, a glide | The text input draws a still caret; a wait says still words; a value is set with `LV_ANIM_OFF` |

- **The motion check finds the ones code can show** (the skill's M11 and M12): an `LV_ANIM_ON`, scroll-on-focus added
  back, an `lv_anim_t` started, a style transition, a spinner, a fade, a screen-load animation.
- **An approved exception still follows LVGL's rules** — a bench tool that moves a bar on a timer to measure the
  refresh is the kind, and an `lv_anim_t` in an exception sets its path, since `lv_anim_init` leaves
  `lv_anim_path_linear` and `lv_screen_load_anim` never sets one (LVGL source, `lv_anim.c`, `lv_display.c`).

## 3. Duration

**Every duration is 0; what remains are delays — how long before something is drawn — and each is a token from
DESIGN.md, carried by `design_tokens.h`.**

| Delay | Token | Value | What waits |
| --- | --- | --- | --- |
| A wait's words | `motion.wait-indicator` | 1000 ms | A wait shows nothing for its first second, then still words of what is happening |
| A self-update | `motion.self-update` | 5000 ms | The shortest gap between two redraws nobody asked for — a recording's timer, a wait's progress |
| The clock | `motion.clock-tick` | 60000 ms | The status bar's clock |
| A masked character | `motion.password-reveal` | 1500 ms | A typed password's last character, before it becomes a bullet |
| A held key | `motion.key-repeat-delay`, `motion.key-repeat-period` | 600 ms, then 500 ms | A held UP or DOWN stepping again, each step drawn first |
| A toast's outcome | `motion.toast-dwell` | 5000 ms | An outcome toast, before it leaves by itself (DESIGN → Exceptions → The toast's outcome leaves by itself) |
| The hands-free save sheet | `motion.save-dwell` | 5000 ms | A hands-free recording's save sheet, after it shows or the last press or touch, before it saves the clip as a Note (DESIGN → Exceptions → The hands-free save sheet saves as Note) |

- **The refresh's own time is the real duration** — a change takes as long as the refresh that draws it.
  A partial takes about 0.4 s on a V2.0 and 0.5 s on a V1.0, and a new screen is one of them on both. A full refresh
  takes about 1 s on a V2.0 and 1.6 s on a V1.0 (STICKY_EPAPER_WAVEFORMS §4). Design for those, never for a figure from an LCD.
- **Feedback within a tenth of a second comes from the buzzer, not the glass** — the tick sounds within 100 ms of
  every press (`kFeedbackTickMs`), before any refresh can land (DESIGN → Motion → Press; `FEEDBACK §3`).
- **A duration or a delay is a named constant** from `design_tokens.h`, never a number written at the call; the motion
  check's M7 finds one in an LVGL call.

## 4. The press and where a change comes from

**A touch is answered twice — the tick within 100 ms, then the control's pressed look in a frame of its own — and the
press acts once that frame has landed (DESIGN → Motion → Press).**

- **The press look is a touch's alone** — P-fill (black with white words) or P-edge (a white face inside an edge),
  from DESIGN → Components → States → Pressed. OK never draws it, nor a hold of OK, and the keyboard's keys, a list
  view's rows, a select sheet's rows and the mic are never press-looked. A disabled control, a locked screen and the
  footer's tile of the screen the person is on get the tick alone.
- **The pressed frame is a partial, and it costs time** — a tap that acts is two partials on both boards,
  so a full refresh comes after ten such taps. A 100 ms tap acts 291 ms (V2.0, a partial of 381 ms) or 425 ms (V1.0,
  515 ms) later than without the frame `[HOST]` `[?]`: the host's event order, unchecked on a board; a slower tap pays
  less. On a V1.0 under a scan preset a pressed frame that changes at most 15 % of the glass is drawn by scans, about
  85 ms. The person accepted the cost as the tell that a tap registered.
- **A finger that slides off cancels at the lift**, and a second partial undraws the look; nothing acts
  (APP_ARCHITECTURE §7, Slide-off).
- **With the keyboard open the pressed frame counts as typing** (`router::PressedLookForTouchOnly` calls
  `NoteTyping`), though the ring moves round it count none.
- **`TestPressedFrameCounts` in `tests/host/glass_rules_test.cpp` holds the counts** of a tap that acts and of a
  cancelled press `[HOST]`.
- **A hold in progress is the one press drawn while it lasts** — the footer's mic becomes the black tile while OK's
  hold records (DESIGN → Focus and input).
- **A change appears where it belongs** — a sheet or a dialog stands on its page in one partial, the keyboard covers
  the glass, a change of screen is a cut. Direction of travel never says where the person is: the screen's title and
  the footer's tiles do.
- **Nothing grows and nothing hovers** — a touch panel has no hover, and what a pointer would reveal, focus or a press
  reveals.
- **LVGL:** the look is a style on `LV_STATE_PRESSED`, and LVGL sets that state for the keypad's OK as well as a
  finger. A widget with a press look therefore hands it to `router::PressedLookForTouchOnly` (through the kit's
  `StylePressed`), which takes the state off again for any press that is not the touch panel's.

## 5. One change, one refresh

**The parts of one change land in one frame: LVGL gathers every area a change marks and the driver draws them in one
refresh.**

- **A surface arrives with its content in place** — a second wave of child changes is a second refresh, and the person
  reads the first frame as finished.
- **No stagger, no sequence** — a list's rows appear together; a sequence of frames costs one refresh each and reads
  as flicker.
- **A change waits for the frame it belongs to** — news under an overlay is drawn when the overlay closes, in the frame
  that uncovers the screen, and sounded then (`FEEDBACK §10`).
- **A held action is drawn at its edges** — the hold's start and its end, never a fill between, since each step of a
  fill would be a refresh.
- **The product has one motion personality: still.** No screen asks for an effect another does not have.

## 6. Input during a refresh

**A press made while the glass refreshes is kept, ticked and replayed when the refresh ends; a refresh that must wait,
waits, and shows the latest state when it runs (DESIGN → Motion; `INPUT §11.1`; STICKY_EPAPER_WAVEFORMS §3.7).**

- **The input watcher reads the keys and the touch panel every 10 ms**, a task of its own above LVGL's, ticks on each
  press and queues each press and release, so a short press inside a refresh is never lost and moves focus once.
- **UP and DOWN move focus to the latest place**; the frame after the refresh shows where the presses left it, never
  each step on the way.
- **An OK pressed before the last OK's frame has landed is ignored, though it ticks** (`OkGate` in `key_rules.h`); a
  queued OK acts where the moves queued before it left focus.
- **A held UP or DOWN steps at the glass's pace** — `KeyRepeat` in `key_rules.h` steps only once the last step's frame
  is on the glass and the SSD1677's scans are no longer driving it, so a walk never runs ahead of what is drawn.
- **A refresh is never dropped** — two full refreshes never run back to back (`WaitAfterFlash` holds the second for the
  first one's own measured time), and the held one draws the frame LVGL has by then.
- **Nothing follows a finger** — a swipe is decided on lift (`INPUT §7`), so there is no drag to
  interrupt and nothing to retarget.
- **LVGL, in an exception only:** `lv_anim_start` replaces a running animation on the same variable and exec
  callback, so a retarget starts a new `lv_anim_t` from the current value.

## 7. Rendering and the refresh budget

**A change costs refreshes and area: the fewer refreshes, the smaller the area, the less the glass flashes, ghosts and
drains the battery.**

- **The budget is refreshes, not frames.** LVGL's refresh period is 10 ms (`CONFIG_LV_DEF_REFR_PERIOD` in
  `sdkconfig.defaults`), but a frame waits for the glass, so the glass paces LVGL. The flush runs on LVGL's task, and LVGL starts no
  frame while one is being sent. On a V1.0 a frame waits for the first scan of its change
  (STICKY_EPAPER_WAVEFORMS §1, §3.7).
- **Partials build up a trace** — the twentieth partial by the controller's waveform is followed by a full refresh
  (`kRefreshPartialLimit`), and a full refresh flashes the whole glass. Every extra partial brings that flash nearer.
- **On a V1.0, small changes are scans** — a change of at most 15 % of the glass, between 15 and 35 °C, under a scan
  preset, is drawn by scans of about 85 ms a frame and counts toward neither the twenty nor the sixty. After 150 scan
  frames the next pause of 2 s gets a full refresh. `P6 Clean-up` drives the moved pixels by one partial once the
  scans rest 2 s (STICKY_EPAPER_WAVEFORMS §3.3, §3.4).
- **The keyboard counts only typing** — while it is open, only a typing press and a page switch count toward the twenty;
  ring moves count toward `kUncountedPartialLimit`, 60, and the frame past it is drawn full.
- **Slow work never runs on LVGL's task** — a decode, a flash write or a wait there holds every press's answer; the
  watcher still ticks, but nothing is drawn.
- **Work nobody sees stops** — a covered screen pauses its own updates (`OnCovered(true)`) and reads again at once when
  uncovered; an update a screen makes behind an overlay would cost a refresh the person cannot see.
- **A grey is a dither on any screen that takes input** — the true greys of a greyscale full refresh are for an image
  on a still screen, and collapse to black or white at the next partial (DESIGN → Colors → The four levels).

### 7.1 The refresh budget on the Sticky

**Each controller's refreshes and their measured times decide what a change costs; the numbers are
STICKY_EPAPER_WAVEFORMS §4's, and the rules that pick a refresh are §3.4's.**

| Refresh | V2.0 (SSD2677) | V1.0 (SSD1677) | When it runs |
| --- | --- | --- | --- |
| Partial | 381–433 ms; 408 ms a frame at 85 Hz, the default | 508–519 ms | Any change that is not scanned or full |
| Scans | None | 27–39 ms a scan, 85 ms a frame at 2 × 12 | A change of at most 15 % under a scan preset, 15–35 °C |
| New screen | One partial | An ordinary frame: scans when at most 15 %, then the clean-up at rest, or one partial; counted as one | None of its own (the person's choice, 2026-12-23) |
| Full | 1007–1050 ms (about 1.15 s with the whole application running) | 1572–1579 ms | The first frame, after twenty partials, a manual clear, closing the keyboard, locking and unlocking, after 150 scan frames and a 2 s pause, after a failed refresh |
| Greyscale full | 1237–1253 ms | 1312 ms | An image on a still screen |
| Sending a whole frame | 39 ms at 20 MHz | — | Every refresh |

| Move | Cost on the glass | Instead |
| --- | --- | --- |
| A pixel scroll, or a scroll with `LV_ANIM_ON` | A partial for every step | A page turn: the band jumps with `LV_ANIM_OFF` (DESIGN → Layout → Paging) |
| A throw or a bounce after a swipe | A run of partials after the lift | Momentum off; one swipe, one page |
| A spinner, a progress animation, a blinking caret, a marquee | A partial every step, forever | Still words after `motion.wait-indicator`; a still caret; a label cut where its full words are one press away |
| A fade, a slide or a scale between screens | Many partials, or a full | A cut: the next screen in its first frame |
| A gradient, a fade or a blur as decoration | Collapses to black or white at the next partial | A dither from DESIGN.md's levels, drawn once |
| A self-update faster than every 5 s | A partial each time, and the full after twenty | `motion.self-update` |
| A redraw of the whole screen for a small change | A partial the size of the glass | Invalidate only the objects that changed |

- **Standby follows 1 s with nothing drawn** (`kStandbyAfterMs`) — the SSD1677's drive supply goes off; the SSD2677
  stays powered, since its black fades when it is not (STICKY_EPAPER_WAVEFORMS §3.4, §6.2).
- **The SSD2677 has no scans** — its RAM waveform faded held pixels on the glass, so every change there is a partial
  (STICKY_EPAPER_WAVEFORMS §3.6, §5).

## 8. Safe by design

**The glass offers no reduced-motion setting and needs none: nothing moves, and the one flash it makes — the full
refresh — is kept rare and never repeated back to back.**

- **No setting is offered** — WCAG 2.3.3 (Animation from Interactions) is AAA, and there is no motion to reduce
  (`ACCESSIBILITY §8`).
- **A full refresh is a flash** — the whole glass through black and white for about 1 s on a V2.0 and 1.6 s on a V1.0.
  It runs only on the occasions DESIGN → Motion → Nothing animates lists, and `WaitAfterFlash` keeps two from running
  back to back, so the glass never flashes more than once in a second (WCAG 2.3.1).
- **Nothing updates itself faster than every 5 s**, the clock once a minute. A toast's outcome leaves once, 5 s after
  it shows (`motion.toast-dwell`), in one partial refresh with no press behind it, which counts toward the twenty; every
  other message stays until the next change of screen or its caller retracts it (DESIGN → Motion → Waits and things that
  update on their own).
- **Every change's end state carries its meaning on its own**, so nothing is lost by looking away.

## 9. The refresh brief

**Before a change that redraws is built, a short brief settles what reaches the glass and what it costs; no field is
left blank.**

| Field | Settled by |
| --- | --- |
| The change | The two states and the trigger — a key, a touch, a timer, data — read from the repo, never asked |
| Frequency | How often one person meets it in a session; constant repeat asks for the cheapest refresh or none |
| Purpose | What the change tells the person; none ends the brief at "no change on the glass" |
| Area | Which objects change, and only those; whether it passes 15 % of the glass |
| Refresh on each board | What §7.1 gives it on a V2.0 and on a V1.0, and whether it counts toward the twenty |
| The press | Whether a touch draws the press look, and what is heard: the tick, `sound.at-end`, an outcome (`FEEDBACK §2`) |
| Waits | What shows after `motion.wait-indicator`, and what a covered screen holds back |
| Edges | Many items (a page turn), the keyboard's counting, a refresh in flight, the scan window's temperature |

- **One question at a time, each with a recommended answer**; an unanswered question takes the recommendation, marked
  *assumed*.
- **Recon before questions** — DESIGN.md's motion and sound tokens, what sibling screens do, the costs in §7.1.
- **The brief sits beside the screen's mock** (`<screen>_motion<n>.md`, the name the `ui-designer`'s gates look for)
  and is what the person approves with it.

## 10. Debugging on the glass

**Reproduce on the board, watch the glass or film it, name the symptom, change one thing, compare.**

| Symptom | Usual causes, most likely first |
| --- | --- |
| A change draws as several steps | An `LV_ANIM_ON` scroll, scroll on focus left on, a switch's `anim_duration`, momentum after a swipe (§2) |
| The old page's ghost stays after a change of screen on a V1.0 | A new screen too large for scans, drawn by one OTP partial; no ghost was seen with scans and the clean-up, and the larger case is an open item (STICKY_EPAPER_WAVEFORMS §3.4, §7) |
| The glass flashes full more often than expected | Extra partials — a pressed frame, a self-update, a redraw of the whole screen — bringing the twentieth sooner |
| A tap feels slow | The pressed frame's partial before the press acts (§4); slow work on LVGL's task |
| A walk with a held key skips or runs ahead | A repeat not gated on the landed frame (§6) |
| A dithered grey keeps a print of an earlier image | A drive faster than the controller's own partial, or one dithered animation looping for hours (STICKY_EPAPER_WAVEFORMS §6.2) |
| Black fades to grey a few seconds after a refresh | A V2.0 standby that powers the panel off, or black drawn by a full refresh relaxing (STICKY_EPAPER_WAVEFORMS §6.2) |
| Touch and keys dead for 8 s on a V1.0 | A standby retried with the clock already off (STICKY_EPAPER_WAVEFORMS §6.1) |
| Motion on a V1.0 jumps | The `Keep waveform` preset: every frame a whole partial |

- **Change one thing at a time** — a preset, the area, the
  refresh a frame asks for — and compare the glass before and after.
- **Measure on the board** — the refresh log names each refresh and its time, `eink_display: <kind> refresh: <n> ms`
  with its render, stream and drive parts; a walk by `tests/bench/console_word.py`'s `key` words catches them. In the
  bench build, `bench` times the hardware test's moving bar on every preset, one `animation` line each, and `anim`
  keeps it moving for a photo until `stop`.
- **Judge the ink, not the frame** — `tests/bench/screenshot.py` sends the frame the firmware asked for, which is clean
  even where the glass ghosts; ghosting, prints and fading are seen by eye or in a photograph.
- **Each cause found is a lesson for the repo**, not just a fix.

## 11. Reviewing a change that redraws

**A review checks each change against §1–§8, ranks accessibility first, and prefers fewer refreshes over more.**

| Category | Asks |
| --- | --- |
| Purpose and frequency | Is the change worth its refresh; is it on something met constantly; does the still carry it? |
| Nothing animates | No `LV_ANIM_ON`, no scroll on focus, no `lv_anim_t`, transition, spinner, fade or screen-load animation outside a marked exception (§2) |
| Delays | Each delay a token from `design_tokens.h`; no self-update under 5 s (§3, §8) |
| The press | The look a touch's alone, through `router::PressedLookForTouchOnly`; OK never draws it; an ignored press ticks only (§4) |
| One refresh | One change in one frame; nothing drawn behind an overlay (§5, §7) |
| Input in flight | Presses kept, the OK gate, a held key at the glass's pace (§6) |
| Cost | The area small; what it adds to the twenty on each board; the keyboard's counting (§7.1) |
| Safe by design | Full refreshes only on DESIGN's occasions, never back to back (§8) |

- **Leave alone what is right by design** — a full refresh on a change of screen DESIGN names, a new screen as one
  ordinary frame on either board, the pressed frame's cost the person accepted.
- **Fix in this order**: remove the redraw; shrink its area; merge it into a refresh that happens anyway; make it a
  scan on a V1.0; polish.
- **Accessibility findings rank first**, whatever their size.
- **Hand the glass to the person** — what to watch on a V1.0 and a V2.0, at arm's length and after a day's use.

## 12. Glossary

**These terms name the motion the glass allows; each means exactly what its row says.**

| Term | Means |
| --- | --- |
| Refresh | The controller driving the glass from one image to the next |
| Partial refresh | Only the changed pixels driven, by the controller's partial waveform; no flash |
| Full refresh | Every pixel driven through black and white to its level; the glass flashes, and traces are cleared |
| Greyscale refresh | A full refresh that draws all four levels, for an image on a still screen |
| Waveform | The sequence of voltages that moves the ink; the controllers keep theirs in OTP |
| Scans | Our short waveform on the SSD1677, run scan after scan until each changed pixel has its whole drive |
| Budget | The scans a changed pixel is owed toward its new colour |
| Preset | A controller's refresh setting: 85 Hz on the V2.0, `P6 Clean-up` on the V1.0 by default |
| Clean-up | `P6 Clean-up`'s one partial over the pixels scans moved, once they rest 2 s |
| Standby | The controller's drive idle after 1 s with nothing drawn |
| The twenty | `kRefreshPartialLimit`: the partials after which the next update is drawn full |
| Ghost | A faint trace of an earlier image after partial refreshes; a full refresh clears it |
| Print | A trace that a full refresh does not clear, left by one image held or looped for hours |
| Dither | A grey drawn as a pattern of black and white pixels, which every refresh keeps |
| Cut | A change with no motion: the next frame shows the new state |
| Press look | The control's pressed frame for a touch: P-fill or P-edge |
| Tick | `sound.tick`, the buzzer's answer to every press within 100 ms |
| Refresh period | How often LVGL runs its timers and reads input; 10 ms here, though the glass paces the frames |
| Flush | LVGL handing a finished frame to the display driver, which starts its refresh |

---

## 13. The firmware's timers

**Each delay in §3 is timed in one place, or in none; the token header carries every value.**

| Symbol in `design_tokens.h` | Timed by |
| --- | --- |
| `kMotionWaitIndicatorDelayMs` (`kWaitIndicatorDelayMs`) | Nothing: no screen has a wait indicator |
| `kMotionSelfUpdateDelayMs` (`kSelfUpdateMinMs`) | No code enforces the floor. The bench build's sensor and power pages refresh at it (`hw_test.cpp`); a focused Wi-Fi network row with the ring showing pages a long name at it, once through (`network_row.cpp`) |
| `kMotionClockTickDelayMs` (`kClockTickMs`) | No timer of this period: the status task reads the clock every 2 s and redraws the bars when the minute turns, so the tick stays on the minute (`live_model.cpp`) |
| `kMotionPasswordRevealDelayMs` | An LVGL timer in `text_input.cpp` |
| `kMotionKeyRepeatDelayMs`, `kMotionKeyRepeatPeriodMs` | `kKeyRepeatDelayUs` and `kKeyRepeatPeriodUs` in `key_rules.h`; a step that drew nothing is followed only after the delay |
| `kMotionToastDwellDelayMs` | An LVGL timer in `toast.cpp`, its time from `ToastDwellMs` in `toast_rules.h`: 0 for a wait |
| `kMotionSaveDwellDelayMs` | An LVGL timer in `record.cpp`, read every 100 ms: from the end of the sheet's frame, or the last press or touch, never under a key, a finger or a dialog |

- **A toast's leaving, a password's last character hiding and the hands-free save sheet closing redraw once** and never
  repeat.
