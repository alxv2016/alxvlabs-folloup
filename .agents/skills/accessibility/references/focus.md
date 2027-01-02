# Focus

Where focus is, when it shows, and what moves it on the reTerminal Sticky — one model for its two inputs: the three
keys UP, DOWN and OK, and a finger on the GT911 touch glass. The floors focus must meet are ACCESSIBILITY §5, in this
skill's [criteria.md](criteria.md); this reference is the model that meets them, decided once so every FolloUp screen
gets it. People read it to design how FolloUp is driven by its keys; coding agents read it, through the
`accessibility` skill, before they build a screen, an overlay, a list or a control.

**Where it lives.** In the `accessibility` skill, beside the floors in [criteria.md](criteria.md) and the steps in
[its SKILL.md](../SKILL.md). The design it serves is DESIGN → Focus and input and DESIGN → Components → States; the
firmware that builds it is the router, `components/router` (APP_ARCHITECTURE §7), the key read in
`components/lvgl_display/input.cpp` and the ring in `components/ui` (`ui::RingOutside`).

**Source of truth.** WCAG 2.2 (2.1.1, 2.1.2, 2.4.3, 2.4.7, 2.4.11, 2.4.13 at AAA, 3.2.1); the WAI-ARIA Authoring
Practices Guide — *Developing a Keyboard Interface* and the *Dialog (Modal) Pattern*, whose keyboard model the three
keys map onto; LVGL 9's groups, keypad input device and states. A standard wins over this reference where they differ;
DESIGN.md may go further, never below.

**Stability.** Cite this doc as `FOCUS §n`. Do not renumber; add new material under the next free number.

| Tag | Meaning |
| --- | --- |
| `[D]` | Derived — calculated from cited values, not measured |

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [The focus model](#1-the-focus-model) | The focus position and the ring as two things; the words used here; the states a control can be in at once |
| 2 | [Inputs and what each does](#2-inputs-and-what-each-does) | UP, DOWN, OK, holding OK and touch, one job each; wrapping and pages; the first press with no ring; open for editing |
| 3 | [When the ring shows](#3-when-the-ring-shows) | A key shows the ring, a touch takes it off; the ring on `LV_STATE_FOCUS_KEY`; code that moves focus |
| 4 | [Where the next step starts](#4-where-the-next-step-starts) | The starting point after an arrival, a page turn or a touch; what a swipe does to the ring |
| 5 | [Opening and closing screens and overlays](#5-opening-and-closing-screens-and-overlays) | No ring on arrival; focus into a dialog, a sheet or the keyboard; Cancel one level; focus back to the opener, and when the opener is gone |
| 6 | [Keeping focus in view](#6-keeping-focus-in-view) | The page turned to a focused row with the ring's reach, at once; the regions that never cover; touch turns nothing |
| 7 | [The focus ring](#7-the-focus-ring) | The ring outside, its reach and room, the editing ring, focus against chosen and pressed |
| 8 | [What takes focus](#8-what-takes-focus) | Controls and pages of facts; readings and headings; disabled and hidden; handing focus on before a control goes; state changes |
| 9 | [Messages and focus](#9-messages-and-focus) | The status line and the toast take no focus; a message that needs an answer is a dialog |
| 10 | [Who takes an input](#10-who-takes-an-input) | The order of owners, from holding OK to the screen |
| 11 | [Building it once](#11-building-it-once) | One key read, one touch hook, one overlay stack, one ring, one way to hide a focused control |
| 12 | [Traps](#12-traps) | Symptoms that mislead, their causes and fixes |

---

## 1. The focus model

**Each screen has one focus position, shared by the keys and a finger, and one ring that shows it — the position and
the ring are separate, and hiding the ring keeps the position.** The keys move the position and show the ring; a
touch moves the position and takes the ring off (§3).

- **Hiding the ring is not losing the place.** After a touch, the next key press rings the control the finger last
  pressed and walks on from there (DESIGN → Focus and input).
- **One position for both inputs.** If the keys and the finger each kept their own, a press of DOWN after a tap would
  move a ring from somewhere else entirely.
- **Focus alone never acts** — only OK, or a tap, does (WCAG 3.2.1). A ring passing over a Home row opens nothing.

| Term | Means |
| --- | --- |
| Focus position | The control the next OK acts on and the next UP or DOWN moves from, whether or not a ring shows |
| Ring | The focus ring drawn outside the focused control (§7) |
| Stop | A control, or a page of facts, the focus order reaches |
| Step | One move of focus: a press of UP or DOWN, or one repeat of a held one |
| Starting point | Where the next step starts when no ring shows (§4) |
| Open for editing | A focused range slider, roller or text view taking UP and DOWN as its own, until OK closes it |
| Overlay | Anything over the screen that takes the keys while it is up: a dialog, the select sheet, the save sheet, the keyboard, the Sticky's card |
| Reading | Words that show a value or describe; never a stop of their own (§8) |

- **Seven states, each its own**: focused, ringed, chosen, pressed, open for editing, disabled and visible. Any of them
  can be true with any other — a control focused with no ring after a touch, a chosen row not focused, a slider open
  for editing still focused — so none is drawn as the look of another (§7).
- **In LVGL, the position is the bound group's focused object** (`lv_group_get_focused`); the ring is the style on its
  `LV_STATE_FOCUS_KEY` (`ui::RingOutside`). Sending `LV_EVENT_DEFOCUSED` to it removes `FOCUSED`, `FOCUS_KEY` and
  `EDITED` and leaves the group's position unchanged. `lv_group_focus_obj` on the object the group already focuses
  returns without sending anything, and `lv_group_focus_obj(NULL)` is refused — so the router's `Ring` and `ClearRing`
  set and clear the state themselves (APP_ARCHITECTURE §7 → Moving focus by hand).

## 2. Inputs and what each does

**Each input has one job, the same on every screen and overlay; the jobs are the keyboard's, mapped onto three keys and
a finger.**

| Job | Keys | Touch |
| --- | --- | --- |
| Move focus one stop | UP and DOWN — `LV_KEY_PREV` and `LV_KEY_NEXT` | — |
| Turn a page | UP or DOWN leaving the page's first or last stop | A swipe up or down on a list view or a text view, one page, or on a section view, a screenful less one row (INPUT §11.2) |
| Activate what is focused | OK — `LV_KEY_ENTER` | A tap on the control, acting on the lift |
| Change a value inside one stop | UP and DOWN, while it is open for editing; OK opens and closes it | A tap or a horizontal drag on a slider's track; a tap on a roller's row |
| Close the top overlay, one level | OK on its Cancel — or, for the save sheet, a row | A tap on Cancel |
| Go back from a screen | OK on its Back | A tap on Back |
| Record | Hold OK, on every screen | — |

- **One job per input, the same everywhere.** A key that chose on one screen and dismissed on another would make the
  person guess, and each new screen decide it again. DESIGN → Focus and input holds the mapping.
- **Going back is on the glass, never a hold** — Back, Cancel, Skip. Holding OK records and never goes back or cancels
  (APP_ARCHITECTURE §7 → Going back).
- **One physical press is one activation.** OK never repeats: held, it is a hold. A held UP or DOWN steps on after
  `motion.key-repeat-delay`, every `motion.key-repeat-period`, each step only once the last is on the glass — a
  documented repeat, which ACCESSIBILITY §14 asks to be adjustable.
- **A step moves focus, and the page follows (§6); it never scrolls content by a pixel.** Content turns by page, so a
  step that leaves the glass turns the page (DESIGN → Layout → Paging).
- **The focus order wraps at both ends, across pages.** DOWN on the last row of the last page reaches the first row of
  the first page; a swipe at either end turns nothing and wraps nothing (INPUT §7). Every group wraps
  (`lv_group_set_wrap`).
- **A key never acts on something the person cannot see is focused.** With no ring on the glass — a screen just opened,
  an overlay opened by touch, or after a touch — the first UP, DOWN or OK rings the focused control, or the first in
  view when that one is off the glass, and moves and presses nothing; only the next acts. The press still ticks
  (APP_ARCHITECTURE §7 → Focus). A control open for editing takes its keys at once.
- **LVGL gets the job, not the raw key.** `components/lvgl_display/input.cpp` reads the three GPIOs, ticks the
  buzzer, takes a hold of OK for recording, and hands LVGL a keypad (`LV_INDEV_TYPE_KEYPAD`): UP as
  `LV_KEY_PREV`, DOWN as `LV_KEY_NEXT`, OK as `LV_KEY_ENTER`. A hold of OK never reaches LVGL as a press, so its
  release presses nothing (`OkHold`, `key_rules.h`).
- **Open for editing is OK in and OK out** — this section is the one place that says it. OK on a range slider, a roller
  or a text view puts the group in editing (`lv_group_set_editing`, shown as `LV_STATE_EDITED`), and while it edits
  the key read maps UP and DOWN to `LV_KEY_UP` and `LV_KEY_DOWN`, so they step the value or turn the text's page rather
  than move focus (`KeyFor`). OK closes it, keeping the value. So every editable control is left by the keys alone
  (WCAG 2.1.2), and a new editable widget closes on OK the same way.

## 3. When the ring shows

**The ring shows when a key moves focus, or code acting for a key; a touch shows no ring and takes off the one
showing.** WCAG 2.4.7 asks for a mode in which the focus indicator is visible. On the Sticky that is every moment after
the first key press. A ring under a fingertip is noise, since the finger can see what it touched — its mark is the
control's pressed look (DESIGN → Components → States → Pressed).

- **A text input awaiting typing shows that it has focus however it is reached** — the keyboard's field and its typed
  text — because the person has to know where the typing goes.
- **Code that moves focus follows the input that caused it**: after a key, the ring shows; after a touch, it does not.
  The router's `Focus(obj)` rings when the keys are the input being read, or the last input given when none is
  (APP_ARCHITECTURE §7 → Moving focus by hand).
- **A ring once hidden stays hidden until the next key press** — never brought back by a timer or a state change.
- **The ring is styled on `LV_STATE_FOCUS_KEY` alone.** LVGL adds that state beside `LV_STATE_FOCUSED` only when the
  input that focused the object is a keypad or encoder — its own focus-visible — so a tap focuses with no ring. Focus
  set by code (`lv_group_focus_obj`) takes the input LVGL finds for the group, the GT911's pointer, and would carry no
  `FOCUS_KEY`; so a ring given back by code — an overlay closing, a screen popped — is set by the router by hand
  (`Ring`, `CloseOverlay`), never left to LVGL. The touch read hook (`touch.cpp`) takes the ring off as a contact
  begins and keeps the place.

## 4. Where the next step starts

**With no ring on the glass, the next key press rings a starting point and moves nothing: the control the finger last
pressed, else the focused control when it is in view, else the first control in view.**

| Starting point | The first press | The press after it |
| --- | --- | --- |
| A tap on a control (it has the position, no ring) | Rings that control | Steps from it |
| The screen arrived, or an overlay opened by touch | Rings the focused control the group names | Steps from it |
| The focused control is off the glass — a page turned by a swipe | Rings the first control in view | Steps from it |
| A ring is showing | Steps, as always | Steps |

- **A control wholly in view comes first**; a partly visible one only when nothing is wholly in view. On the Sticky a
  list's or a text view's page shows only its own rows (DESIGN → Layout → Paging), so a stop is in view or it is not.
  A section view can cut a control at its foot. That control is not wholly in view, and takes no tap until it is whole.
- **A swipe is not a selection, and leaves no starting point** — where the finger went down says nothing about where
  the page is now; the next press rings what is in view.
- **A swipe drops the ring.** The contact that starts it takes the ring off as any touch does (§3), and nothing during
  the drag brings it back.
- **The footer's tiles are pinned, and are no starting point for the content**; a tap on one moves the place to it like
  any control, and it opens its screen at once.
- **The starting point is spent by the next press**, and forgotten when the screen changes or an overlay opens or
  closes.
- **LVGL steps from the group's focused object wherever it is, on the glass or not.** The router's key read hook
  (`focus.cpp`) reads each press before LVGL acts on it. With no ring on the glass, it rings the starting point and
  reports the key up until it comes up (APP_ARCHITECTURE §7 → Focus). It reads "on the glass" by `lv_obj_is_visible`
  after `lv_obj_update_layout`, so a screen just pushed counts as laid out.

## 5. Opening and closing screens and overlays

**A screen opens with no ring and waits for the first press; an overlay takes focus in as it opens; closing an
overlay hands focus back to what opened it.**

- **A screen opens with nothing ringed.** After `OnCreate` the router takes `LV_STATE_FOCUS_KEY` off the control the
  group names, which a key press opening the screen would ring; the first press rings it (§2, §4).
- **An overlay moves focus to its first stop as it opens** — the select sheet's chosen row, the dialog's first button,
  the keyboard's first key, so typing starts at once. The ring shows when a key opened it; opened by a tap, its stop
  holds the position with no ring.
- **A dialog that asks before something that cannot be undone opens on its least destructive button** — Cancel, not
  Delete — so a press made out of habit changes nothing (WAI-ARIA's dialog pattern; DESIGN → Accessibility).
- **FolloUp may place the ring where one press is clearly next** — only when that press changes nothing that cannot
  be undone, and the ring is taken from no stop the person chose. Focus alone still does nothing (WCAG 3.2.1).
- **Inside an overlay, focus stays in it and wraps, and the screen under it is inert** — no step reaches it, and a
  touch outside a dialog or a sheet is eaten: the tick, and nothing else (DESIGN → Focus and input).
- **Cancel closes only the topmost overlay, one level per press.** A dialog over a sheet closes back to the sheet, and
  the sheet to the page; a half-typed entry is never thrown away with the screen under it. Every overlay closes this
  way — the save sheet by a row (DESIGN → Exceptions → The save sheet has no Cancel); none is a trap (WCAG 2.1.2).
- **Closing hands focus back to the opener, with the ring only if the opener wore it when the overlay opened.** Popping
  a screen does the same: the covered screen's group is untouched, so its focused control is the one that opened the
  screen above. Closing leaves the screen's position and its page unchanged.

| The opener, as the overlay closes | Focus goes to |
| --- | --- |
| Still there and on the glass | The opener |
| Deleted | The next stop in the focus order — "another element that provides logical workflow" (WAI-ARIA) |
| Hidden or disabled | The next stop that can take focus; none, and nothing is ringed |
| On another page | The opener, its page turned to (§6) |
| No other stop | Nothing; the next press rings what is in view (§4) |

- **The router's overlay stack does it** (APP_ARCHITECTURE §7 → Overlays): `OpenOverlay` notes the group bound and
  whether its focused control wore the ring, takes the ring off, and makes and binds the overlay's own wrapping group;
  `CloseOverlay` binds the group beneath again and puts the ring back only if it showed. A full-glass overlay — the
  keyboard — closes on a full refresh.

## 6. Keeping focus in view

**When a key moves focus off the glass, the page turns to bring it in, at once, with the ring's reach clear; focus
moved by a touch turns nothing.**

- **Only the keys need it.** A key can reach a row on the next page; a finger can touch only what is already on the
  glass.
- **Turn to the ring, not to the control's edge.** The ring reaches past the control — 8 px, 10 px open for editing —
  so the page brings the control's box and that reach into view (`ui::ShowWhenFocused`).
- **Turn at once.** LVGL's own `LV_OBJ_FLAG_SCROLL_ON_FOCUS` scrolls with `LV_ANIM_ON`, which the glass would draw
  frame by frame; the kit clears it and scrolls with `LV_ANIM_OFF` (DESIGN → Motion → Nothing animates).
- **Nothing pinned covers a focused control** (WCAG 2.4.11). The status bar, the status band and the footer are regions
  of their own, and content stands between them (DESIGN → Layout → Regions). The toast is the one surface that covers.
  It covers until its outcome goes, after 5 s or at the next press: a declared exception (DESIGN → Exceptions → The
  toast covers what is under it).
- **Focus set by code turns the page only when it acts for a key.**

## 7. The focus ring

**One ring, drawn as the focused control's own state, outside the control, never moving the layout, with room in every
container, and distinct from chosen, pressed and open for editing.** Its contrast is a floor: black on white, 21:1
against everything it touches (ACCESSIBILITY §2).

- **An outline, not a border.** A border is part of the box, so the content would shift when focus arrives; an outline
  takes no space. The ring is `outline_width` `spacing.stroke.focus`, 4 px, at `outline_pad` `spacing.focus-offset`
  outside the control's outer edge, its outline included, with white between (`ui::RingOutside`). It reaches 8 px past
  the control, chosen or not.
- **The ring's corner is the control's radius plus its pad and width**, so it shares the control's corner centre: 20
  outside and 16 inside round a `rounded.lg` control, 8 round a square one (DESIGN → Shapes → Corners).
- **A segment's ring is round the focused item, inside the track** — the track's `spacing.sm` inset is the ring's
  reach. The ring ends on the track's edge, and the 8 px gap to the next item holds it. The track's `rounded.xl` 16
  is concentric with the item's `rounded.md` 8 and the ring `[D]`.
- **Room in every clipping ancestor.** A container that holds a stop lets the ring out (`ui::LetRingOut`, an
  `ext_draw_size` of the larger reach) or pads it; a list view's band is 8 px wider and taller than its rows all round.
  LVGL clips a child to its parent's area unless the parent has `LV_OBJ_FLAG_OVERFLOW_VISIBLE`, and then to its extra
  draw size.
- **Room at the glass's edge.** The `spacing.edge` margin and the footer's 16 px over and under its tiles keep the ring
  off the glass's edge.
- **Stops sit `spacing.md` apart or more**, side by side and stacked, so no ring touches a neighbour — LVGL paints a ring
  with its object, and a neighbour drawn later covers the part that reaches it.
- **Focus is not chosen** — "the selected state must be visually distinct from the focus indicator" (WAI-ARIA). Chosen
  is an inversion inside the control; focus is the ring outside it, so a focused, chosen control shows both. The one
  exception is Home's menu rows, which fill black while focused, the ring kept (DESIGN → Exceptions → The menu row's
  focus fill).
- **Focus is not pressed.** Pressed is the fill or the edge inside the control, for a finger only; the ring is outside,
  for the keys only (DESIGN → Components → States).
- **Open for editing looks different again**, with the same geometry so nothing moves: the ring at
  `spacing.stroke.edit`, 6 px, on `LV_STATE_FOCUS_KEY | LV_STATE_EDITED` (`ui::RingEditing`) — a heavier black line, not
  a grey, so grey does not carry it. It reaches 10 px, so it stands 14 px inside the glass's edge on a 24 px margin,
  and a name 16 px above a slider leaves 6 px of line box and 9 px of glyph clear of it `[D]`.
- **The ring is the focused control's state and nothing else draws it**, so it can never sit apart from the position.
  A control that draws its ring on a child forwards the state to it — a text view's band.
- **A style's state with the higher value wins** — `FOCUS_KEY` outranks `FOCUSED`, `EDITED` outranks both — so a ring
  restyled on `LV_STATE_FOCUSED` alone loses to the ring on `FOCUS_KEY`.
- **Appearance above AA (WCAG 2.4.13, AAA):** the ring's 4 px black line round the whole control, 21:1 against the white
  beside it, meets it.

## 8. What takes focus

**Only controls are stops — what can be pressed or set — and a page of facts; words that show a value, and headings,
are not; disabled and hidden controls are skipped.** A stop that does nothing is a press wasted, and each one is
another step and another refresh on the way to the one that matters.

- **A reading carries its meaning in words**, read by eye. Never make a label a stop to make it readable.
- **A page of facts is one stop**, so the keys reach every page: UP and DOWN leaving it turn the page, OK on it ticks
  (DESIGN → Focus and input). Its ring is round the page's rows.
- **Every control a finger can tap is a stop.** One a finger can reach and the keys cannot is half-built; the mic
  status glyph is no control and no stop.
- **A list's rows are stops of their own**; a value control — a range slider, a roller, a text view — is one stop,
  opened by OK (§2). A text input is a stop and its button the next.
- **A value never changes because focus passed over it** — editing takes OK, and the heavier ring shows it (§7).
- **Disabled and hidden controls are skipped**, and hidden means out of the group (ACCESSIBILITY §5). A disabled control
  never has a ring.
- **Hand focus on before hiding or deleting the focused control**, to where the next step is — the neighbouring row,
  the control the change leads to. The ring goes along only if the control had it: `SetHiddenHandingFocus` and
  `DeleteHandingFocus` (APP_ARCHITECTURE §7 → Moving focus by hand), as the text input's cross does.
- **A change of state never moves focus or changes screens** — Wi-Fi arriving, a reading updating, a request ending. A
  ring that jumps under a resting hand is a press nobody aimed. Three exceptions stand:
  - the hand-over above;
  - a busy button handing the ring to the half beside it while it waits (DESIGN → Components → States → Busy);
  - a saved pick in the Language list on Welcome's first card, which moves the focus to Next (the person, 2027-01-01;
    FOLLOUP_UI_PORT §18).
- **In LVGL, hiding an object that holds `LV_STATE_FOCUSED` focuses the next one in its group**, wrapping — possibly
  the screen's first control; deleting the focused object refocuses by the group's refocus policy
  (`lv_group_set_refocus_policy`, previous by default). Focus the right neighbour first, then hide or delete.

## 9. Messages and focus

**A message that asks nothing takes no focus; one that needs an answer is a dialog, and takes focus as an overlay
does (§5).**

- **The status line and the toast are in no group and trap nothing.** The person walking a list never finds the keys
  steering a line of news.
- **The toast's outcome goes 5 s after it shows, or sooner at the next press**, by key or touch. A press on the control
  that raised it is the exception (`SetPressObserver`, APP_ARCHITECTURE §7 → Moving focus by hand).
- **A toast standing over the focused control takes its focus and ring while it stands.** Going on its own, the outcome
  gives the ring back to that control, the keys being the input. A key press takes an outcome down, rings the control
  again and presses nothing. A wait stays, and the press rings over it (DESIGN → Exceptions, "The toast covers what is
  under it").
- **Of news, only a toast's outcome leaves on a timer.** The status line stays until the next change of screen or its
  caller retracts it (ACCESSIBILITY §8). Being seen and heard without focus is ACCESSIBILITY §10.
- **News the person must acknowledge is a one-button dialog**, never a toast.
- **A toast is not on the overlay stack** (§11); a tap on its box only takes an outcome away and never reaches what is
  under it, and a wait stays (DESIGN → Components → The kit → Toast).

## 10. Who takes an input

**When more than one thing could take an input, the first owner in a fixed order takes it, and nothing below it sees
it.** Three keys and one touch panel serve every layer, so the order is decided once.

| Order | Owner | Takes |
| --- | --- | --- |
| 1 | The system's presses — holding OK records; OK and UP held together turn FolloUp off; OK wakes the board | Their own presses, on every screen, before anything else; `lvgl_display` takes a hold so its release presses nothing |
| 2 | The router's first-press rule | A press with no ring on the glass, which only rings (§2, §4) |
| 3 | The topmost overlay | Every step and OK, and every touch outside it, which it eats |
| 4 | A control open for editing | UP and DOWN, until OK closes it |
| 5 | A drag something claimed — a list view's band, a slider's horizontal drag | That contact's every move, until the finger lifts (INPUT §11.3) |
| 6 | A screen's own key observer | The presses it registered for, before focus navigation |
| 7 | Focus navigation | Every other step |
| 8 | The screen | A contact no owner above took |

- **A step never reaches what is behind an overlay, and editing never leaks a step to navigation.**
- **A drag is never a tap at its end**, and a vertical drag that starts on a slider is the page's, never the slider's.
- **A press the system owns is never given another job on any screen**: no screen gives a hold of OK another meaning,
  and a hold does nothing while a dialog, a sheet, the keyboard or the Sticky's card is open (DESIGN → Focus and input).
- **A screen's own observer (order 6) gives the keys back while a control edits and while an overlay is up**, and shows
  on the glass what its keys move — otherwise the same press does two things the person cannot tell apart.

## 11. Building it once

**Focus is decided once, in the router and the key read — one key read, one touch hook, one overlay stack, one ring,
one way to hide a focused control — never per screen.** Every per-screen copy is another place to forget a rule.

- **One key read** (`components/lvgl_display/input.cpp`) reads every key, ticks the buzzer, takes the hold of OK, steps
  a held UP or DOWN at the glass's pace, maps the keys while a control edits, and hands LVGL the keypad.
- **One key hook and one touch hook** in the router (`focus.cpp`, `touch.cpp`): the first press that only rings; a
  contact that takes the ring off and keeps the place; slide-off; the pressed look kept to a finger (APP_ARCHITECTURE
  §7).
- **One overlay stack**: opening records the group and whether it wore the ring; closing hands both back (§5). Nesting
  is then correct without any overlay knowing it nests.
- **One group per screen and per overlay**, made by the router, wrapping, bound to the keys and LVGL's default while it
  is on top, so a control made in `OnCreate` joins it.
- **One ring** (`ui::RingOutside`, `ui::RingEditing`), and one way to keep a focused control in view
  (`ui::ShowWhenFocused`).
- **One way to hide or delete a focused control**, which hands focus on first (§8).
- **A departure from the model is recorded, with its reason, in DESIGN → Exceptions** — or it is a bug.

## 12. Traps

- **The first press after arriving acts on a control the person never saw ringed** → the press reached LVGL as a step
  or an OK → the router's key hook rings and reports the key up (§2).
- **A ring given back after an overlay closes never draws** → the give-back is left to `lv_group_focus_obj`, which takes the
  GT911's pointer as the input and adds no `LV_STATE_FOCUS_KEY` → the router sets the state itself (§3).
- **A ring restyled for the keys never appears** → the style is on `LV_STATE_FOCUSED`, and the ring on
  `LV_STATE_FOCUS_KEY` outranks it → style `FOCUS_KEY` (§7).
- **A key press scrolls the page in a run of partials** → a widget kept LVGL's `LV_OBJ_FLAG_SCROLL_ON_FOCUS`, which
  scrolls with `LV_ANIM_ON` → `ui::ShowWhenFocused` (§6).
- **The ring is cut at a list's edge** → the container clips at its own area → `ui::LetRingOut`, or pad it; the screen
  audit reads every stop's ring (§7; `tests/host/screen_audit_lvgl_test.cpp`).
- **Hiding a control sends the ring to the top of the screen** → the hidden control held `LV_STATE_FOCUSED`, and LVGL
  focused the group's next member, wrapping → hand focus on before hiding (§8).
- **The ring vanishes as the keys reach a row on the next page** → a handler clears the ring on
  `LV_EVENT_SCROLL_BEGIN` without asking which input is active. The keys' own page turn sends it too → clear the
  ring on a contact, in the touch hook, never on a scroll (§3, §6).
- **A pressed look shows under OK** → LVGL sets `LV_STATE_PRESSED` for the keypad's `LV_KEY_ENTER` too →
  `router::PressedLookForTouchOnly` (APP_ARCHITECTURE §7 → The pressed look).
- **Closing a dialog lands on the screen's first control** → the opener is not recorded → open it through the
  router's overlay stack (§11).
