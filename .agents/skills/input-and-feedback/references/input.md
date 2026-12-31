# Input

How FolloUp on the reTerminal Sticky is driven: GT911 touch on the e-paper glass, and three keys — UP, DOWN and OK. It
defines what a press, a click, a hold, a repeat and a swipe are on this device, gives one outcome per press, and says
how the keys and the touch panel are read while the glass refreshes. It covers stepping focus with three keys, select
and back, an untimed path for every timed press, touch on a glass where nothing follows the finger, the input spec and
the walk on the board. People read it to decide what each key and each touch does; coding agents read it, through the
`input-and-feedback` skill, before they spec, build or review input.

**Where it lives.** In the `input-and-feedback` skill, beside the feedback reference (`references/feedback.md`, cited
`FEEDBACK §n`) and [its SKILL.md](../SKILL.md). FolloUp's decisions are DESIGN → Focus and input and DESIGN → Motion →
Press; the firmware's side is §11 here (input during a refresh, the held key, paging and the swipe), APP_ARCHITECTURE
§7 (focus, slide-off, the press look, going back, overlays), and the board's pins STICKY_HARDWARE_SPECS §3.2 and §3.4.
DESIGN.md, those docs and the code win over this reference.

**What it builds on.** The focus model every key drives — the position apart from the ring, when the ring shows, edit
mode, overlays and back one level — is the `accessibility` skill's focus reference (`FOCUS`), and the floors for keys,
touch and closed functionality are its criteria (`ACCESSIBILITY §5`, `ACCESSIBILITY §6`, `ACCESSIBILITY §14`). What a
press is answered with — the buzzer's tick, the press look — is `FEEDBACK`'s; how the glass shows a change is
`MOTION`'s. This doc does not restate them.

**The board.** UP is GPIO5 and DOWN GPIO6, each low when pressed, with a 10 kΩ pull-up and 100 nF to ground; OK is the
power button on GPIO4, which also powers the board on and wakes it. The GT911 is on its own I2C bus (`I2C_NUM_0`,
GPIO2 and GPIO3) with its interrupt on GPIO21. There is no encoder, and the IMU is probed but takes no input
(STICKY_HARDWARE_SPECS §6.3). LVGL names are LVGL 9.6's.

**Stability.** Cite this doc as `INPUT §n`. Do not renumber; add new material under the next free number.

| Tag | Meaning |
| --- | --- |
| `[SEEN]` | Seen on the glass, or felt under a finger, by the person on a V1.0 or V2.0 board running this repo's firmware |
| `[HOST]` | Run on the computer, not the board: LVGL's real input and the real widgets, or the pure rule, under a host test |
| `[?]` | Unverified — the bullet says what settles it |

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [The inputs and how they are read](#1-the-inputs-and-how-they-are-read) | The watcher task, the queue, the tick, the keypad and pointer devices, reading during a refresh, the GT911's traps |
| 2 | [The press vocabulary](#2-the-press-vocabulary) | Press, release, click, hold, repeat, OK twice, OK and UP together; each time a token |
| 3 | [One outcome per press](#3-one-outcome-per-press) | LVGL's click events, a press that began elsewhere, the wake press, slide-off, a hold that takes the press |
| 4 | [Stepping focus with three keys](#4-stepping-focus-with-three-keys) | UP and DOWN move, OK acts; the first press only rings; a touch drops the ring; edit mode; LVGL's long press off |
| 5 | [Select and back](#5-select-and-back) | OK on the focused control, going back on the glass, overlays, a touch outside eaten |
| 6 | [An untimed path for every timed press](#6-an-untimed-path-for-every-timed-press) | The hold, the repeat, OK twice, OK and UP, a swipe — each with a path that needs no timing |
| 7 | [Touch on the glass](#7-touch-on-the-glass) | Nothing follows the finger; the swipe decided on lift; claiming one axis; who owns a drag; targets and decoration |
| 8 | [The input spec](#8-the-input-spec) | What a design writes down before input is built |
| 9 | [Walking it on the board](#9-walking-it-on-the-board) | What only the board shows, the console's `key` words, and how each walk passes |
| 10 | [Reviewing an input change](#10-reviewing-an-input-change) | What a review checks, and what it hands to the person |
| 11 | [The firmware's input, paging and swipe](#11-the-firmwares-input-paging-and-swipe) | Input during a refresh and held keys, how each view pages, the lift, the ends and who owns a drag |

---

## 1. The inputs and how they are read

**One task, the input watcher, reads the three keys and the touch panel every 10 ms whatever LVGL is doing, ticks on
each press, and queues each change for LVGL to replay (§11.1; `components/lvgl_display/input.cpp`).**

- **The watcher runs above LVGL's task**, so a press made while a refresh holds LVGL's task is still read, ticked
  within 100 ms and kept; LVGL replays the queue when the refresh ends, and a short press inside a refresh is never
  lost and moves focus once. An exception is a control that changes under the person, Scan files' Stop turning
  back: an OK or a finger that went down before the changed frame is whole reaches nothing (`DropStalePresses`).
- **A press is queued only with room left for its release**, so a release is never lost; a change that finds no room
  is read again at the next poll.
- **A hold on input drops every press that begins under it, but those on the one control a screen names**
  (`HoldInput`; `PressDrop` and `InputHold` in `key_rules.h`). A dropped press makes no tick and queues nothing, up to
  its release, and a bench `key` word presses only what the hold lets through. A press already down when the hold began still ends, and a held
  UP or DOWN stops stepping. The hold is for a wait. Format SD's and Archive's name no control, so nothing cuts through.
  Scan files' names its Stop, once "Stop" is on the glass (FOLLOUP_UI_PORT §15 and §19).
- **The control let through takes a finger inside it, and the keys the router would use** (`HeldControl`): with no ring,
  one first UP, DOWN or OK, which rings it; with the ring, OK. The screen hands its place over again whenever the
  layout or the ring changes. OK with UP down never passes, and no double press is read under a hold.
- **The watcher is the only reader of the GT911 and the key pins** — no screen reads a pin or the touch bus itself.
- **LVGL sees two input devices**: a keypad (`LV_INDEV_TYPE_KEYPAD`) that takes `LV_KEY_PREV` for UP, `LV_KEY_NEXT` for
  DOWN and `LV_KEY_ENTER` for OK, bound to the top screen's or overlay's focus group; and a pointer
  (`LV_INDEV_TYPE_POINTER`) for the touch panel. Both read the watcher's queues, at LVGL's refresh period of 10 ms.
- **The router's read hooks see every read first** (`SetKeyReadHook`, `SetTouchReadHook`) — the first press that only
  rings, a touch that drops the ring, slide-off (APP_ARCHITECTURE §7).
- **The touch point is mapped to the portrait screen in the watcher** — the GT911 reports the panel's own 800 × 480 points, read onto the 480 × 800 glass, x
  across the short edge and y inverted, and turned 180° with the display when `CONFIG_FOLLOUP_DISPLAY_FLIP_180` is set.
- **The GT911's traps are the board's** (STICKY_HARDWARE_SPECS §8.2): it reports 2048 × 2048 or 0 × 0 and no touches
  without the INT sync pulse after reset. A status of `0x80` with no points is a ready report, not an error. It loses
  its scan state in light sleep and is reset on wake.

## 2. The press vocabulary

**Every key and every touch speaks one small vocabulary, decided by time; each term means one thing everywhere in
FolloUp, and each time is a DESIGN.md token or a named constant.**

| Term | What it is | Decided when |
| --- | --- | --- |
| Press | A key goes down, or a finger lands | At once: it ticks, and a touch draws the press look (`FEEDBACK §5`); it decides nothing else |
| Release | The key comes up, or the finger lifts | At once |
| Click | A press released before it becomes a hold or a drag | On the release — the action runs then |
| Hold | OK held 1 s (`kOkHoldUs` in `key_rules.h`) | At 1 s, while OK is still down: it starts a recording, and its release ends it and presses nothing |
| Repeat | A held UP or DOWN stepping again | After `motion.key-repeat-delay`, 600 ms, then every `motion.key-repeat-period`, 500 ms, each step drawn first |
| OK twice | Two presses of OK | Locks the screen, and unlocks it (DESIGN → Focus and input) |
| OK and UP together | Held together | Turns FolloUp off; on USB, off restarts it (STICKY_HARDWARE_SPECS §5.3) |
| Swipe | A drag on a paged view: a list, text or section view, the timeline, a carousel, an open roller or a pager (§11.2) | On the lift, by distance or a flick (§7) |

- **A click acts on the release, never on the press** — the press cannot know yet whether it becomes a hold or a drag,
  and a press held across a screen change must be able to do nothing.
- **Repeat is for stepping only** — UP and DOWN, and a value open for editing; OK never repeats: held, it is a hold.
- **The hold's length is an open decision** — how a hold is told from a press, a wake and power-off is in DESIGN →
  Open items; the code's 1 s is the value until it is decided.

## 3. One outcome per press

**One physical press gives exactly one result — nothing, a click, a hold or a swipe — and the person can tell which
before letting go.**

- **LVGL: which event acts** (LVGL, `lv_event.h`, `lv_indev.c`). `LV_EVENT_PRESSED` fires on the press. On the release,
  `LV_EVENT_RELEASED` always fires, `LV_EVENT_CLICKED` fires only if the press did not scroll — and also after a long
  press — and `LV_EVENT_SHORT_CLICKED` only when no long press fired. A control acts on `LV_EVENT_CLICKED`, or on
  `LV_EVENT_SHORT_CLICKED` beside a long press. `LV_EVENT_PRESSED` only starts feedback or a drag, which ends on
  `LV_EVENT_RELEASED` and `LV_EVENT_PRESS_LOST`. The input check finds both mistakes (I1, I2).
- **A hold takes its press** — `OkHold` in `key_rules.h` takes OK at 1 s whether or not LVGL saw the press begin, so
  its release presses nothing, and a hold never goes back or cancels.
- **A second OK before the last OK's frame has landed is dropped**, though it ticks (`OkGate`), so OK never presses
  what the person has not yet seen chosen.
- **A finger that slides off presses nothing** — at the lift, past the control's hit area and `spacing.md`, the router
  sends `LV_EVENT_PRESS_LOST` and `lv_indev_reset` makes LVGL forget the contact, so no `LV_EVENT_CLICKED` arrives
  (APP_ARCHITECTURE §7, Slide-off; WCAG 2.5.2). Every root is press-locked, so a press keeps its control however far the
  finger slides.
- **A press that began before the screen changed does nothing on its release** — `lv_indev_reset` ends a press with no
  click, and `lv_indev_wait_release` makes the rest of it do nothing.
- **The press that wakes the board only wakes it** — GPIO4 is both the wake source and OK, so the wake press is marked
  consumed before sleeping (STICKY_HARDWARE_SPECS §8.3).
- **A disabled control, a locked screen and the footer's tile of the screen the person is on get the tick alone** — no
  press look and no action.

## 4. Stepping focus with three keys

**UP and DOWN move focus, OK acts — on every screen and every overlay; anything touchable is reachable this way
(DESIGN → Focus and input).**

- **The first press only shows the ring** — with no ring on the glass (a screen just opened, an overlay opened by
  touch, after a touch) the first UP, DOWN or OK rings the focused control and moves and presses nothing; the press
  still ticks. When the focused control is off the glass, it rings the first control in view. The router's key read
  hook does this (APP_ARCHITECTURE §7, Focus).
- **A touch drops the ring and keeps the place** — the next key press rings the control the finger last pressed, and
  walks on from there.
- **Focus wraps at both ends of a group**, and leaving the glass turns the page; a page of facts with nothing to focus
  is one stop that UP and DOWN turn.
- **A control open for editing takes UP and DOWN at once** — a range slider, a roller, a text view being read —
  until OK closes it, keeping the change.
- **A step lands at once** — the ring reaches the next control in the next refresh, and a held key steps only once the
  last step's frame is on the glass (`KeyRepeat`, `MOTION §6`).
- **LVGL's long press and repeat are off on the keypad** — `lv_indev_set_long_press_time` and
  `lv_indev_set_long_press_repeat_time` at `UINT16_MAX` — since LVGL's own long press on enter toggles a control's edit
  mode and its repeat steps every 100 ms after 400 ms; the product's repeat and hold are `key_rules.h`'s.
- **Never `LV_INDEV_TYPE_BUTTON` for the keys** — it presses a fixed point on the screen, outside the focus group, with
  no ring and no order (the input check's I4).
- **The focus model — the ring, where the next step starts, overlays — is `FOCUS`'s**; the helpers that move focus by
  hand are the router's (`Focus`, `Ring`, `ClearRing`, APP_ARCHITECTURE §7).

## 5. Select and back

**OK acts on the focused control on its release — where a double press is live, 180 ms after its release; going back
is on the glass — a screen's Back, an overlay's Cancel, the carousel's Skip — never a hold (DESIGN → Focus and input; APP_ARCHITECTURE §7, Going back).**

- **OK gives the result a tap gives the same control** — a button acts, a toggle turns, a row opens, a value control
  opens for editing.
- **Back closes one level a press**: an overlay's Cancel closes it and gives focus back to what opened it, with the
  ring if it wore one; a screen's Back pops to the screen under it. The save sheet has no Cancel: a row closes it,
  or, for a hands-free recording, its clock (DESIGN → Exceptions → The save sheet has no Cancel, The hands-free save
  sheet saves as Note).
- **Holding OK never goes back** — it records, on every screen; Back, Cancel and Skip are focus stops OK reaches.
- **A touch outside a dialog or a sheet is eaten** — the tick, and nothing else: a full-glass catcher takes it, so no
  tap reaches the page behind and no drag moves it.
- **A destructive action asks first, with focus on the choice that keeps things as they are**, so a second OK never
  confirms by accident.
- **A screen change closes the overlays first**, since an overlay belongs to the screen it stands on.

## 6. An untimed path for every timed press

**Every action reached by a hold, a repeat, OK twice, OK and UP together, or a swipe can also be reached without
timing.** WCAG 2.1.1 asks that every function work without timed keystrokes, 2.5.1 that every path gesture has a
single-pointer path, and EN 301 549 §5 the same of a closed device (`ACCESSIBILITY §14`).

| Timed or path input | Untimed path |
| --- | --- |
| A swipe up or down on a list, a text or a section view | DOWN and UP turn the same page, or move a section view by its items |
| A held UP or DOWN | Single presses, one step each |
| OK and UP held together, to turn off | None: Settings has no Turn off (FOLLOUP_UI_PORT §5), though DESIGN → Focus and input says it can — a chord with no single-key path, for the person to decide |
| OK held, to record | Press-to-start recording is an open decision (DESIGN → Open items) |
| OK twice, to lock | — the lock screen's open decisions are DESIGN's |
| A horizontal drag on a slider | The slider opened by OK, stepped by UP and DOWN |

- **A timed action is told where it is needed** — Welcome's carousel says "Hold OK and speak" and "Press OK twice to
  lock the screen"; a footer holds no legend of the keys (DESIGN → Layout → Regions).
- **A repeat setting for the keys is an open decision** (DESIGN → Open items).

## 7. Touch on the glass

**Nothing follows the finger: a drag on a paged view (each is in §11.2's table) is read on the lift. It turns one
page, since every pixel a drag moved would be a refresh (DESIGN → Layout → Paging; §11).**

- **A swipe turns one page, decided by `widgets::detail::ClaimSwipe` and the pure rule `PageTurn` in
  `swipe_rules.h`**:

  | Rule | Value |
  | --- | --- |
  | Commit by distance | Net travel of at least 64 px, one target (`kTouchSwipeDistance`) |
  | Or by a flick | Net travel of at least 24 px and 12 px the same way in the last 100 ms before the lift (`kTouchFlickDistance`, `kTouchFlickMovement`, `kTouchFlickWindowMs`) |
  | A finger that rested | Nothing moved in the window: it places, and turns nothing |
  | A pull-back | Net travel counts moves back: a drag pulled under 64 px turns nothing |
  | One swipe, one page | However far or fast; at either end nothing turns, nothing wraps, nothing resists |

- **The thresholds hold under a finger on a V1.0 and a V2.0** `[SEEN]`. DESIGN.md names the 64 and 24 px; the 12 px and
  the 100 ms have no DESIGN.md token, by the person's choice, and live in `design_tokens.h`.
- **The window slides** — it is the movement between the finger's place 100 ms before the lift and at the lift, from the
  latest 32 moves; a move exactly 100 ms old is inside (`Drag`, `MovedWithin`). Up is the next page, down the previous.
- **The lift is `LV_EVENT_SCROLL_THROW_BEGIN`**, sent inside the touch read as the finger leaves; `LV_EVENT_SCROLL_END`
  comes after the throw's animation and a refresh, and would read a flick as a finger that rested.
- **The band claims only its own axis** — scroll chaining off on that axis alone (`LV_OBJ_FLAG_SCROLL_CHAIN_VER` or
  `_HOR`), so a drag on the other axis chains to the page behind. Momentum is off, so no throw moves the band. The band
  is put back under the finger at once, so nothing moves until the page turns. The lines carry `touch-exception`
  with their reasons.
- **LVGL's `LV_EVENT_GESTURE` is not used** — it fires during the press, cannot be refused on lift, and does not fire
  while another object scrolls (the input check's I7).
- **LVGL starts a drag after its scroll limit**, `LV_INDEV_DEF_SCROLL_LIMIT`, 10 px; the swipe's distances are measured
  from there.
- **The band owns a vertical drag that starts on it; a slider owns only a horizontal one.** The firmware's rule and its
  slide-off are §11.3's. A sheet has no drag, throw or handle.
- **Every touch target is 64 px, 6.9 mm** (`spacing.target`) — a control may draw smaller and pad its hit area; focus
  stops sit `spacing.md` apart so no ring touches a neighbour (DESIGN → Focus and input → Hit areas).
- **Decoration and indicators take no press** — page dots, a scroll indicator, a progress bar and a status block pass
  the press on; on LVGL, remove `LV_OBJ_FLAG_CLICKABLE`, which `lv_obj_create` sets on every object.
- **A double tap during a refresh is two taps**, replayed in order (DESIGN → Motion → Press).
- **There is no hover and no second finger** — a touch panel has no hover, and FolloUp reads one point.

## 8. The input spec

**Before input is built, a short spec settles what every key and touch does on the screen; it sits beside the
screen's mock, and its values go to DESIGN.md.**

| Field | Settles |
| --- | --- |
| Stops and order | The focus stops, their order on the glass, the first stop, where focus returns from an overlay (`FOCUS`) |
| OK on each stop | What OK does on each; which stops open for editing, and what UP and DOWN do there (§4, §5) |
| The way back | The screen's Back, an overlay's Cancel, or the save sheet's rows (§5) |
| The first press | Which control the first press rings, and what is off the glass (§4) |
| Touch | What each control does on a tap; which band takes a swipe and on which axis; who owns a drag (§7) |
| Timed input | The hold, a repeat, and the untimed path for each (§6) |
| One outcome | What a press across a screen change, a refresh or a hold does — nothing (§3) |
| Feedback | The sound each accepted input plays and whether a touch draws the press look (`FEEDBACK §2`, `FEEDBACK §5`) |
| Times | Every time from DESIGN.md's tokens; a new one proposed there first |

## 9. Walking it on the board

**Input is judged on a V1.0 and a V2.0 board — their glass, touch, keys and buzzer — with the shipping configuration;
a check, a host test or a build log never passes a walk.**

- **The bench walks the keys through the real input path** — `python3 tests/bench/console_word.py key up|down|ok|hold
  [n]` presses a button n times (1 to 20). Each press lasts 80 ms and never repeats, and each waits out a full refresh
  before the next, so no OK lands inside one. `key hold` holds OK past the hold, which records and presses nothing.
  `key chord` presses OK while UP is held, once: the power chord, which asks "Shut down device?" (FOLLOUP_UI_PORT §19).
  `key double` presses OK twice, 80 ms down and 80 ms between: the lock screen's toggle (FOLLOUP_UI_PORT §19, The
  lock screen). Where a double press is live a single `key ok` acts 180 ms after its release, so a walk that reads the
  glass waits that long.
  With no ring on the glass the first `key` press only rings, so count one extra press per fresh screen. The
  `bench-runner` agent runs these walks and takes the glass's frame (`tests/bench/screenshot.py`).
- **Touch is walked by the person** — the bench has no finger; a host test drives LVGL's real input with a scripted
  finger (`tests/host/swipe_lvgl_test.cpp`, `slide_off_lvgl_test.cpp`, `press_lvgl_test.cpp`,
  `focus_rules_lvgl_test.cpp`), which proves the order of events, not the feel.

| Walk | Passes when |
| --- | --- |
| Keys alone | Every screen and action is reached by UP, DOWN and OK; back is on the glass on every screen |
| The first press | On a fresh screen and after a touch, the first press rings and moves nothing; it ticks |
| Presses during a refresh | Quick presses during a full refresh each tick and land once; a second OK before the frame is dropped |
| A held key | A held UP or DOWN steps after 600 ms, then every 500 ms, each step on the glass first; letting go stops it |
| The hold | Holding OK records at 1 s and its release presses nothing; a hold never goes back |
| Tap | A tap acts once, after its press look; sliding off before the lift presses nothing and undraws the look |
| Swipe | A 64 px drag turns one page; a flick turns one; a drag pulled back or rested places; at the ends nothing turns |
| A drag on a slider | Vertical scrolls the page and leaves the value; horizontal lands it on lift |
| Overlays | A touch outside a sheet or dialog only ticks; Cancel gives focus back with the ring as it was |
| The wake press | The press that wakes the board only wakes it |

## 10. Reviewing an input change

**A review reads each input against its spec and §1–§7, ranks the `accessibility` skill's floors first, and hands the
feel to the person.**

| Asks | Against |
| --- | --- |
| Is there an input spec, with every time from DESIGN.md? | §8 |
| Is every key and touch read through the watcher, never a pin or the bus from a screen? | §1 |
| Does a click act on release, a hold take its press, a slide-off press nothing? | §2, §3 |
| Does every screen and overlay work by UP, DOWN and OK, with the first press only ringing? | §4 |
| Is back on the glass, one level a press, and never a hold? | §5 |
| Does every timed or path input have an untimed path? | §6 |
| Does a swipe decide on lift, claim one axis, and turn one page with no throw? | §7 |

- **Report what needs the board** — the walks in §9 for each changed screen and input; never claim one passed from
  code.

---

## 11. The firmware's input, paging and swipe

**The firmware keeps each press made while the glass is busy, and turns a view by whole pages or positions, deciding a
swipe on the lift.** What the person gets is §1–§7's; this section is what the code does underneath.

### 11.1 Input during a refresh and held keys

**A press made during a refresh is queued and replayed, and a step or an OK never runs ahead of the glass (DESIGN →
Motion → Press; §1).**

- **A queued OK acts where the moves queued before it left focus** — an OK pressed before the last OK's frame has
  landed is dropped, though it ticks (`OkGate` in `key_rules.h`).
- **A double tap replays as two taps** — the person's choice, from the glass.
- **The tick sounds at once during a full refresh** `[SEEN]`.
- **A hold of OK is taken once, at 1 s, whether or not LVGL saw the press begin**, so its release presses nothing
  (`OkHold` in `key_rules.h`). `OkHold::EndsAt` says whether a release ends a hold, and whether this release is the
  first to see it. What a hold does is DESIGN → Focus and input's; how its edges reach a recording is FOLLOUP_UI_PORT
  §14's.
- **A held UP or DOWN steps by `KeyRepeat` in `key_rules.h`, at the glass's pace** — 600 ms, then every 500 ms, and
  every step ticks. Each step is a release and a press. The release of the key stops it at once, with nothing queued.
  The gates that hold a step until its frame is on the glass are in that type's comment.
- **The last step is timed from when LVGL acted on it**, not from when the watcher saw the press, so a press replayed
  after a refresh waits for its own frame.
- **A first press that only rings ticks at once, and its frame is the ring's partial** (§4). `OkGate` treats that frame
  as the OK's, so an OK pressed once the ring is on the glass acts. A held UP or DOWN whose press only rang steps at
  `motion.key-repeat-delay`.
- **`tests/host/key_rules_test.cpp` checks** the delay, the period, the gates, the release, one hold per press and the OK
  gate `[HOST]`.

### 11.2 Pages

**A view holds whole pages and turns in one refresh, with no animation (DESIGN → Layout → Paging).**

| View | A page | A turn |
| --- | --- | --- |
| List view (`list_view.cpp`) | The whole rows that fit, `spacing.md` apart; a row grown by its words takes more room, so its page holds fewer | The band scrolls to the page's first row, and is cut to the page's last row and the ring's reach, so the next page never shows |
| Text view (`text_view.cpp`) | Its lines less one: a page's last line is the next page's first | The band scrolls to the page's first line |
| Timeline (`timeline.cpp`) | The whole rows that fit `kTimelineBand`, 530 px, under their days' headers; a day that runs on is headed again | The band scrolls to the page; after a swipe, focus on a row moves to the new page's first |
| Carousel (`carousel.cpp`) | One card | A swipe left or right, Back or Next redraws the card in place |
| Roller (`roller.cpp`) | No pages: one value between its neighbours | Only an open roller takes a swipe: up or down steps one value and redraws the three rows. A circular roller (hours, minutes, month) wraps, so it has no end; any other stops at its end with `sound.at-end` |
| Horizontal pager (`horizontal_pager.cpp`), kit only: no screen uses it | The whole items that fit `spacing.content`, on a band `spacing.content` + 2 × `spacing.sm`, 448 px, wide | The band scrolls a band's width, so no item of the next page shows at the edge |
| Section view (`section_view.cpp`) | Positions, not pages: a position is an offset that is an item's top | A swipe moves a screenful less one row, `spacing.target`; a key's focus moves it only as far as keeps the stop and its neighbours whole |

- **A horizontal swipe is the vertical one with the axis swapped** — `ClaimSwipe` with `SwipeAxis::kHorizontal` reads
  the band's x scroll, a finger moving left turns forward, and `swipe_rules.h` is unchanged.

### 11.3 The lift, the ends and who owns a drag

**Only a finger's drag is read, once, on the lift (`components/widgets/src/internal/swipe.cpp`).**

- **A key's or a focus's scroll is never a drag** — a move counts only while `lv_indev_active()` holds the band as its
  scroll object.
- **The swipe's own scrolls are ignored** — the put-back and the page turn send the same scroll events a finger does, so
  a `settling` flag is set round each. Without it the put-back starts a drag, which puts the band back, until the stack
  overflows.
- **A drag that began on a disabled child is read at `LV_EVENT_SCROLL_END`** — LVGL sends a disabled object no release
  and no throw, so a flick at its end may read as a rested finger when the task is busy.
- **At an end nothing turns, wraps or resists** — the press has ticked, and `sound.at-end` follows at the lift
  (`FEEDBACK §10`).
- **A swipe made during a refresh is read when LVGL's task runs again**; what the glass then does is unchecked `[?]` —
  a swipe made inside a full refresh on a V1.0 and a V2.0 settles it.
- **The band owns a vertical drag that starts on it**, on a row or between rows: the tap is cancelled and the page turns
  on the lift. A page behind a view never takes a drag that starts on the view.
- **A slider takes only a horizontal drag**, its value landing on the lift, on the track, its hit area or within
  `spacing.md` of them. A lift farther off is slide-off, and the slider keeps the value the press found
  (APP_ARCHITECTURE §7, Slide-off).
- **A slider's release after any scroll sets nothing**, so a vertical drag that starts on one is the page's.
- **`tests/host/swipe_lvgl_test.cpp` and `slide_off_lvgl_test.cpp` drive these** with LVGL's real input and a scripted
  finger `[HOST]`.
