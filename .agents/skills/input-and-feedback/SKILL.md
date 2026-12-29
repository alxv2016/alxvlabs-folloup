---
name: input-and-feedback
description: How FolloUp on the reTerminal Sticky is driven and how it answers, carried in the skill (references/input.md and references/feedback.md) — GT911 touch through LVGL on the 480 × 800 e-paper glass and the three keys, UP, DOWN and OK (GPIO5, GPIO6 and the power button on GPIO4), read by one watcher task at LVGL's 10 ms period while the glass refreshes; the press vocabulary decided by time (press, release, click, OK held 1 s records, UP and DOWN repeat at 600 and 500 ms, OK twice locks, OK and UP turns off, a swipe on lift); one outcome per press (LV_EVENT_CLICKED, SHORT_CLICKED beside a long press, the hold taking its press, the OK gate, slide-off pressing nothing, a press across a screen change doing nothing, the wake press only waking); stepping focus with three keys (the first press only rings, a touch drops the ring and keeps the place, LVGL's own long press and repeat off on the keypad, never LV_INDEV_TYPE_BUTTON); select and back (Back, Cancel and Skip on the glass, holding OK never going back, a touch outside an overlay eaten); an untimed path for every timed press; touch where nothing follows the finger (ClaimSwipe and PageTurn — 64 px or a flick, one page, decided on LV_EVENT_SCROLL_THROW_BEGIN — one axis claimed, no momentum, no LV_EVENT_GESTURE, who owns a drag, 64 px targets, decoration not clickable); feedback by the buzzer and the press look — the eight sounds of sound_rules.h and DESIGN.md → Sound, every press ticking within 100 ms even when ignored, success only once it happened, a wait shown and an outcome said in words, no haptics and no status light but the charger's, the buzzer's one owner and devices::Play, lvgl_display::PlayCue; the input spec, the walk on a V1.0 and a V2.0 with tests/bench/console_word.py's key words and the host tests, and the review of an input change; plus input_check.py for what the firmware's LVGL code can show (I1–I9). Use when specifying, building or reviewing what a key, a press, a hold, a swipe or a drag does, a press look, a sound for an event, a wait or an outcome, focus with the keys, going back, an overlay's input, or when a press lands twice, a tap does nothing, OK draws a touch's look, a swipe turns two pages or fights the page's scroll, or the buzzer clicks or stays silent.
metadata:
  scope: project
---

# Input and feedback

How FolloUp is driven by touch and three keys, and how it answers with the buzzer and the glass. The rules and their
reasons are kept in this skill at [references/input.md](references/input.md) (cited `INPUT §n`) and
[references/feedback.md](references/feedback.md) (cited `FEEDBACK §n`); this page indexes them in one-line rules and
holds the steps: the input spec, the build, the walk on the board and the review. The decisions are FolloUp's own:
[DESIGN.md](../../../DESIGN.md#focus-and-input) → Focus and input, → Motion → Press and → Sound hold them;
[INPUT §11](references/input.md#11-the-firmwares-input-paging-and-swipe) and
[STICKY_EPAPER_WAVEFORMS §3.7](../../../docs/STICKY_EPAPER_WAVEFORMS.md#37-the-refresh-policy-what-counts-what-draws-full-what-waits)
how the firmware keeps them;
[APP_ARCHITECTURE §7](../../../docs/APP_ARCHITECTURE.md#7-screens-routes-and-focus) the router's focus, slide-off, press
look and going back; [STICKY_HARDWARE_SPECS](../../../docs/STICKY_HARDWARE_SPECS.md) §3.4 the keys and §8.2 the
GT911's traps. Those win over the references, and the references over this page.

**The target.** The reTerminal Sticky: a 480 × 800 e-paper glass in portrait, GT911 touch on it, UP and DOWN on GPIO5
and GPIO6, OK on the power button (GPIO4, which also wakes the board), and a passive buzzer — on a V1.0 (SSD1677) and
a V2.0 (SSD2677), one image for both. There is no encoder, no haptic motor and no light of FolloUp's own; nothing on
the glass follows a finger, since every moved pixel is a refresh.

**Builds on.** The focus model the keys drive — the position apart from the ring, overlays, edit mode — is the
`accessibility` skill's (`FOCUS`), with its floors for keys, touch and closed functionality (`ACCESSIBILITY §5`,
`ACCESSIBILITY §6`, `ACCESSIBILITY §14`); how a change reaches the glass, the press look's refresh among it, is the
`motion` skill's (`MOTION §4`, `MOTION §6`); the sound tokens are the `design-system` skill's; the pins and the
watcher's task are the `sticky-hardware` skill's. In the kit, the `ui-designer` skill and agent apply this skill at
their gates, the `bench-runner` agent walks the keys, and `verify.py run` runs the check.

## When to use

- Specifying, building or reviewing what a key, a press, a hold, a swipe or a drag does on a screen or an overlay.
- Focus with UP, DOWN and OK; the first press; going back; an overlay's Cancel; a value open for editing.
- A press look, a sound for an event, a wait, a success or a failure.
- A press lands twice or not at all, a tap does nothing, OK draws a touch's look, a swipe turns two pages or fights
  the page's scroll, a held key runs ahead of the glass, the buzzer clicks, plays over itself or stays silent.

## Rules

### Do

1. **Read every key and touch through the watcher task and LVGL's keypad and pointer, never a pin or the bus from a
   screen** (INPUT §1).
2. **Speak the press vocabulary — press, release, click, hold, repeat, swipe — each decided by its time from a token
   or a named constant in `key_rules.h` or `swipe_rules.h`** (INPUT §2).
3. **Act on the release: `LV_EVENT_CLICKED`, or `LV_EVENT_SHORT_CLICKED` beside a long press; `LV_EVENT_PRESSED` only
   starts feedback or a drag, which ends on `RELEASED` and `PRESS_LOST`** (INPUT §3).
4. **Give a press one outcome: a hold takes its press, a second OK before the frame lands is dropped, a slide-off and a
   press across a screen change press nothing, the wake press only wakes** (INPUT §3).
5. **Make every screen and overlay work by UP, DOWN and OK: the first press with no ring only rings, a touch drops the
   ring and keeps the place, focus wraps** (INPUT §4; `FOCUS`).
6. **Keep the keys a keypad with LVGL's long press and repeat off; the product's hold and repeat are `key_rules.h`'s**
   (INPUT §4).
7. **Put back on the glass — a screen's Back, an overlay's Cancel, the carousel's Skip — one level a press; a
   destructive choice asks first with focus on keeping things** (INPUT §5).
8. **Give every hold, repeat, chord and swipe an untimed path, and tell a timed action where it is needed** (INPUT §6).
9. **Turn one page per swipe, decided on lift by `ClaimSwipe` and `PageTurn`, on a band that claims only its own
   axis, with no momentum** (INPUT §7, §11.3).
10. **Give every touch target 64 px, and let decoration and indicators take no press** (INPUT §7).
11. **Write the input spec beside the screen's mock, every time from DESIGN.md** (INPUT §8).
12. **Answer every press within 100 ms with the tick — an ignored press too — and a touch on a control with the press
    look, kept to a touch by `router::PressedLookForTouchOnly`** (FEEDBACK §3; MOTION §4).
13. **Play one of the eight sounds, from `sound_rules.h` and DESIGN → Sound, for the event it names; an event with no
    sound stays silent** (FEEDBACK §2).
14. **Sound success only once it happened, show a wait in words after 1 s, and say every outcome on the glass** —
    but a setup page write's, whose words are on the page (FEEDBACK §5;
    DESIGN → Exceptions → A setup page write sounds on the Sticky).
15. **Play by word (`devices::Play`) from a screen or by cue (`lvgl_display::PlayCue`) from a widget; the buzzer has one
    owner** (FEEDBACK §8).
16. **Walk every changed input on a V1.0 and a V2.0 — the keys by the bench's `key` words, touch by the person — and
    hand over what only the glass shows** (INPUT §9).

### Never

- **Act on the press, or let a long press also fire the click** (INPUT §3; I1, I2).
- **Drive the keys as `LV_INDEV_TYPE_BUTTON`** — it presses a screen point and skips the focus group (INPUT §4; I4).
- **Go back on a hold, or let holding OK close an edit or an overlay** (INPUT §5).
- **Take a swipe from `LV_EVENT_GESTURE`, turn on momentum or elastic, or turn off scroll chaining on both axes**
  (INPUT §7; I5–I7).
- **Strip a button's styles without a pressed look, or give a pressed look that OK draws too** (FEEDBACK §2; I3, I9).
- **Drive LEDC from a UI file, or play a sound outside the eight** (FEEDBACK §2, §8; I8).
- **Tell anything by sound alone, sound while waiting, or sound success for a request** — a setup page write has its
  words on the page (FEEDBACK §1, §4, §5; DESIGN → Exceptions → A setup page write sounds on the Sticky).
- **Claim a press, a swipe or a sound feels right from code, a host test or a frame** — it is judged at the glass.

## Procedure

### Specifying input

1. **Read before asking** — DESIGN → Focus and input, → Motion → Press and → Sound; what sibling screens do; the
   router's helpers (APP_ARCHITECTURE §7).
2. **Fill the input spec** (INPUT §8) — one question at a time to the person, each with a recommended answer.
3. **Write it beside the mock and the refresh brief** as `<screen>_input<n>.md`; a new time or sound goes to DESIGN.md
   first.

### Building

1. **Build from the spec**, with the router's and the kit's helpers — `Focus`, `Ring`, `ClaimSwipe`, `StylePressed`,
   `PressedLookForTouchOnly`, `devices::Play`, `lvgl_display::PlayCue` — never by hand.
2. **Run the host tests that drive LVGL's real input**: `bash tests/host/run.sh` — `press_lvgl_test`,
   `slide_off_lvgl_test`, `swipe_lvgl_test`, `focus_rules_lvgl_test`, `ok_hold_lvgl_test`, `key_rules_test`,
   `sound_rules_test` among them.
3. **Run the input check** (below), and the motion and accessibility checks.

### Walking it on the board

1. **Flash and walk the keys with the `bench-runner` agent** — `python3 tests/bench/console_word.py key up|down|ok|hold
   [n]`, one extra press per fresh screen, a frame of the glass after each step (INPUT §9).
2. **Hand the person the touch walks and the sounds** — the table in INPUT §9; never claim one passed from code.

### Reviewing an input change

1. **Read each input against its spec and the review table** (INPUT §10), the `accessibility` skill's floors first.
2. **Run the input check on the changed UI files.**
3. **List the walks the change needs on each board.**

## Checks

```sh
python3 .agents/skills/input-and-feedback/scripts/input_check.py            # every UI file, against the baseline
python3 .agents/skills/input-and-feedback/scripts/input_check.py <file> …   # the files a change touched
python3 .agents/skills/input-and-feedback/scripts/input_check.py --test     # the self-test
```

- [ ] (script) **I1** an object whose only press handler is `LV_EVENT_PRESSED` — 0 hits
- [ ] (script) **I2** `LV_EVENT_CLICKED` on an object that also has a long press — 0 hits
- [ ] (script) **I3** a button stripped of its styles in a file that gives no pressed look — 0 hits
- [ ] (script) **I4** an input device of type `LV_INDEV_TYPE_BUTTON` — 0 hits
- [ ] (script) **I5** scroll chaining off on both axes of one object — 0 hits
- [ ] (script) **I6** scroll momentum or elastic turned on — 0 hits
- [ ] (script) **I7** `LV_EVENT_GESTURE` or `lv_indev_get_gesture_dir` — 0 hits
- [ ] (script) **I8** an LEDC call in a UI file — 0 hits
- [ ] (script) **I9** a style on `LV_STATE_PRESSED` in a file that never keeps it to a touch — 0 hits
- [ ] An input spec for the screen, every time from DESIGN.md (Do 11)
- [ ] Every screen and overlay by UP, DOWN and OK, the first press only ringing, back on the glass (Do 5, 7)
- [ ] An untimed path for every timed press (Do 8)
- [ ] Every press ticks, success only once it happened, every outcome in words — a setup page write's on the page
  (Do 12–14)
- [ ] The key walks run on a V1.0 and a V2.0, and the touch walks handed to the person (Do 16)

The check reads C and C++ files in `UI_PATHS` on LVGL 9 (and LVGL 8's names). It reports how many files it read, and
says plainly when it read none. I1, I2, I3 and I9 look across one file, so a handler or a style in another file is not
seen, and they match an object by the text of its expression. A sanctioned hit carries `input-exception` on its line
with the reason — the firmware's existing lines carry `touch-exception`, which the check also takes: a band that claims
its one axis for a swipe, a button whose pressed look comes from the kit's `StylePressed`.

## Traps

- **A long press on a row also opens it** → the row acts on `LV_EVENT_CLICKED`, which LVGL sends after a long press
  too → `LV_EVENT_SHORT_CLICKED` (Do 3).
- **The first UP on a new screen does nothing** → it rang the focused control, as it should with no ring on the glass →
  count one extra press in a walk (Do 5).
- **OK opens a control twice during a full refresh** → the second OK came before the first one's frame → the OK gate
  drops it; never bypass `OkGate` (Do 4).
- **A held DOWN runs past the row the person wanted** → steps queued faster than the glass draws → `KeyRepeat` steps only
  once the last frame is on the glass (Do 6; MOTION §6).
- **Holding OK on a slider toggles its edit mode** → LVGL's own long press on enter → long press off on the keypad
  (Do 6).
- **OK draws the dark fill a touch draws** → a style on `LV_STATE_PRESSED`, which LVGL sets for the keypad's enter too
  → `router::PressedLookForTouchOnly` (Do 12).
- **A vertical drag on a horizontal band scrolls nothing** → scroll chaining off on both axes → only the band's axis
  (Do 9).
- **A flick reads as a rested finger** → the swipe decided on `LV_EVENT_SCROLL_END`, after the throw and a refresh →
  decide on `LV_EVENT_SCROLL_THROW_BEGIN` (Do 9).
- **The touch reports 2048 × 2048 or nothing after reset or wake** → the GT911's INT sync pulse was skipped, or it lost
  its scan state in light sleep (STICKY_HARDWARE_SPECS §8.2).
- **The press that woke the board also pressed the screen** → GPIO4 is wake and OK → mark the wake press consumed
  before sleeping (Do 4).
- **Two sounds play over each other, or one is cut short** → a second caller drove LEDC → play by word or cue through
  the one owner (Do 15).
- **The buzzer whines after the screen sleeps** → a note still held → `devices::Silence` before sleep (FEEDBACK §8).

## Sources

| Topic | Where |
| --- | --- |
| The inputs, the press vocabulary, one outcome, focus, back, untimed paths, touch, the spec, the walk, the review | [references/input.md](references/input.md) |
| The eight sounds, when they fire, pending, done and failed, the buzzer's owner and notes | [references/feedback.md](references/feedback.md) |
| FolloUp's decisions | [DESIGN.md](../../../DESIGN.md) → Focus and input, Motion → Press, Sound |
| The firmware's paging, swipe, press feedback and input during a refresh | [INPUT §11](references/input.md#11-the-firmwares-input-paging-and-swipe); [STICKY_EPAPER_WAVEFORMS §3.7](../../../docs/STICKY_EPAPER_WAVEFORMS.md#37-the-refresh-policy-what-counts-what-draws-full-what-waits) |
| The router: focus, slide-off, the press look, going back, overlays | [APP_ARCHITECTURE §7](../../../docs/APP_ARCHITECTURE.md#7-screens-routes-and-focus) |
| The keys' and the GT911's pins, sleep and wake, traps | [STICKY_HARDWARE_SPECS](../../../docs/STICKY_HARDWARE_SPECS.md) §3.4, §8.2, §8.3 |
| Input devices, events, scrolling, groups | LVGL 9.6 documentation and source (`lv_indev.h`, `lv_event.h`, `lv_obj.h`, `lv_group.h`) |
| Response-time limits | Nielsen Norman Group, "Response Times: The 3 Important Limits" |
