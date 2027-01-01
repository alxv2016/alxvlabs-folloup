# Design Brief

How FolloUp's design brief is written and kept for the reTerminal Sticky's e-paper glass. The brief is one file,
`DESIGN.md` at the repo root, that decides the principles and every design token by role. Its rules for colour, the two
refreshes, type, space, radius, depth, layers, decoration, motion, sound, components and exceptions keep screens
consistent. The same values reach the firmware through a C++ token header, the ui theme's shared LVGL styles and the
compiled Bitcount fonts. People read it to know how to decide a value; coding agents read it, through the
`design-system` skill, before they change a token or build a screen.

**Where it lives.** In the `design-system` skill, beside the steps and checks that apply it — [its SKILL.md](../SKILL.md).
FolloUp's own values and choices live in [DESIGN.md](../../../../DESIGN.md), cited by heading path
(`DESIGN → Colors → Roles`), and win over this reference. How the firmware carries them is §15 here, with each colour on
both refreshes and the contrast proof in [CONTRAST](contrast.md). How a screen looks on the glass beats both.

**The device.** A 480 × 800 portrait glass at 235 ppi, one to one, on a 3.97-inch e-paper panel — SSD1677 on a V1.0 board,
SSD2677 on a V2.0 — with four grey levels on a greyscale full refresh and one bit a pixel on every other refresh. LVGL 9
draws it on an ESP32-S3; the UP, DOWN and OK buttons, the GT911 touch panel and a buzzer drive it, with no screen reader
and no haptics.

**Stability.** Cite this doc as `DESIGN_BRIEF §n`. Do not renumber; add new material under the next free number.

| Tag | Meaning |
| --- | --- |
| `[D]` | Derived — calculated from cited values, not measured |
| `[SEEN]` | Seen on the glass by the person, on a V1.0 or V2.0 board running this repo's firmware |

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [The brief](#1-the-brief) | What DESIGN.md holds: Google's format, its front matter, its sections; where the checked tables live |
| 2 | [Principles](#2-principles) | How the product's tie-breakers are written |
| 3 | [Tokens and roles](#3-tokens-and-roles) | Naming by role, primitives, one owner per value |
| 4 | [Colour](#4-colour) | Four levels, dithers, kinds and pairs, states, words on a dither; the glass |
| 5 | [The two refreshes](#5-the-two-refreshes) | The full and the partial refresh as the brief's two value sets; designing for the partial first |
| 6 | [Type](#6-type) | A scale of roles, each a Bitcount size compiled at one bit; weights; figures; glyphs |
| 7 | [Space, size and stability](#7-space-size-and-stability) | The 4 px scale, the panel's pixels, the ring's room, the target, reserved boxes, states that keep size |
| 8 | [Radius](#8-radius) | A small scale by component size, concentric corners and rings |
| 9 | [Surfaces and elevation](#9-surfaces-and-elevation) | Depth by outline and a hard dithered offset; the keyline |
| 10 | [Layers](#10-layers) | Overlays by the router; the order a sheet, a dialog, the keyboard and a toast stand in |
| 11 | [Gradients and decoration](#11-gradients-and-decoration) | No gradient, no blur; a dither is the only grey |
| 12 | [Motion tokens](#12-motion-tokens) | Steps, delays, the refresh as the motion, the feedback ladder, sound |
| 13 | [Components and states](#13-components-and-states) | Reuse, states, the four states of a data view; choosing a control by what it does; actions that cannot be undone |
| 14 | [Exceptions](#14-exceptions) | A value off the scale, registered with its reason |
| 15 | [Tokens in code](#15-tokens-in-code) | The C++ token header, levels, the ui theme, compiled fonts, `token_parity.py` |
| 16 | [The checks](#16-the-checks) | What the scripts prove, and what is left to read |
| 17 | [Layout tokens](#17-layout-tokens) | The glass, the regions, margins, row heights, the focus ring, the line, pages |

---

## 1. The brief

**One file decides how FolloUp looks: `DESIGN.md` at the repo root, in Google's DESIGN.md format** — the open
specification Google Labs publishes for a design system in plain text
([google-labs-code/design.md](https://github.com/google-labs-code/design.md), `version: alpha`). It sits beside
`AGENTS.md` — that file is how to work in the repo, this one is what the product should look and feel like.

**The YAML front matter holds every token value; the Markdown sections below it say how to apply them.** Google's spec
calls the tokens normative and the prose their context.

| Front matter key | Holds in FolloUp | Token names it gives |
| --- | --- | --- |
| `version`, `name`, `description` | `alpha`; ALXV Labs FolloUp; a line on what it is | — |
| `colors` | The four levels (`scale.primary`), the three sparse dithers (`scale.sparse`), and every role as a reference to one of them | `colors.<role>` |
| `typography` | The Bitcount primitives (`scale-30-bold`) and each role written out with its primitive named beside it | `typography.<role>` |
| `rounded`, `spacing` | The radius scale; the spacing scale, the gaps by role, the strokes and every fixed size | `rounded.<step>`, `spacing.<name>` |
| `elevation` | Each level's outline, offset dither, distance and keyline | `elevation.<n>` |
| `motion`, `sound` | Each timing as a step with its delay; the buzzer's sounds as notes | `motion.<name>`, `sound.<name>` |
| `components` | Each component's tokens, as references | `components.<name>` |

| Section, in Google's order | Holds in FolloUp |
| --- | --- |
| Overview | Brand and character; the principles, numbered (§2) |
| Colors | The four levels, the roles, the contrast floors |
| Typography, Layout, Elevation & Depth, Shapes, Motion | Face, scale and roles, reading; the one glass, regions, spacing, paging; flat on white, elevation, dither; strokes, corners; nothing animates, press, waits, sound |
| Voice & Content Strategy | Voice, the word list, labels and states, dates and numbers — the `ux-content` skill reads it |
| Components | The kit, and every state (§13) |
| Do's and Don'ts | Each principle in practice |
| Focus and input, Accessibility, Exceptions, Open items | FolloUp's own sections after Google's: the buttons and touch, hit areas; the floors above WCAG 2.2 AA and conformance; each value allowed off the scale, with its reason (§14); what is not settled |

- **Write every value once, in the front matter.** A section names a token and says what it is for; a value a section
  repeats must match it.
- **Keep Google's section names and order, unnumbered** — Google's tools find a section by its name. Skills and code
  comments cite a section by heading path: `DESIGN → Motion → Press`.
- **DESIGN.md holds no kit tables; CONTRAST §1 and §2 restate the colours for the design check.** The role table is
  `| Token | Kind | Full refresh | Partial refresh | Use |` and the pairs table
  `| Foreground | Background | Floor | Full refresh | Partial refresh |` — the two refreshes are the value sets the
  check reads (§5, §16). The front matter, those tables and `design_tokens.h` change in the same change.
- **Write each colour as quoted hex** — `"#555555"`, quoted so YAML does not read the `#` as a comment; a role is a
  reference to its level (`"{colors.scale.primary.1}"`).
- **Write the front matter as block mappings** — one `key: value` a line, nested by two spaces, a comment after `#`.
  `tests/host/token_parity.py` reads it with Python's standard library.
- **Google's linter runs on DESIGN.md** — `npx @google/design.md lint DESIGN.md` checks references, sections, their
  order and each component's contrast (§16); it fetches from npm, so the guard asks first.
- **The linter allows no group under `typography`**, so each role's values are written out, its primitive named beside
  it.

## 2. Principles

**A few, numbered; when two options both pass the rules, the lower-numbered principle decides.**

- **Write each as a rule and why, with what it means on a screen** — "Black and white first" with "every screen reads
  in pure black and white, and grey only adds to it" beside it, not a value word like "delightful".
- **FolloUp's are in DESIGN → Overview → Principles** — accessible by default, black and white first, still and changed
  sparingly, glanceable and calm, one system, corners concentric.
- **The person owns the principles.** An agent proposes a change with its reason and never edits one alone.
- **A principle broken on purpose is a recorded decision**, never a silent exception.

## 3. Tokens and roles

**A screen names a role — what the value is for — and the brief gives the role its value.**

- **Name by role, not by value** — `colors.text-secondary`, `spacing.item`, `rounded.lg`; never `grey`, `sixteen` or
  `black` at a call site. The name outlives the value.
- **The primitives live in the front matter and the header only** — `colors.scale.primary.*`, `colors.scale.sparse.*`,
  `typography.scale-*`, the bare spacing steps; the roles refer to them, and a screen names a role. No screen shows
  a primitive.
- **One owner per value.** DESIGN.md decides it; the header carries it; a design file or the agent deck is a source for
  intent, never a second owner.
- **A new token answers a need the scale cannot meet on more than one screen.** One screen's odd value is an exception
  (§14), not a token.

## 4. Colour

**The glass has four grey levels and no colour; every colour role has a kind, and every pair its kind calls for is
written with its floor and checked on both refreshes.**

| Kind | Painted | Floor | Paired |
| --- | --- | --- | --- |
| surface | As a background for words: `background` | — | Under every text and non-text role |
| text | As words, or a glyph that carries meaning | 4.5 | On every surface |
| non-text | As outlines, dividers, the focus ring | 3 | On every surface |
| fill | As a control's solid black face: `surface-action`, `surface-chosen`, `surface-pressed`, `surface-on`, `badge` | — | Under every on-fill role |
| on-fill | As words and glyphs on a fill: `text-on-fill` | 4.5 | On every fill |
| exempt | A dither fill, an offset, the keyline, a disabled control's words, a mark paired by hand with its one surface | none | Not paired by the kinds; a mark's pair is filed by hand |

- **Floors are WCAG 2.2's**: 4.5 : 1 for text, 3 : 1 for non-text (1.4.3, 1.4.11); the brief may raise one, never
  lower it.
- **A level is a value, a dither is a pattern.** `scale.primary` 0 to 3 are the panel's levels; `scale.sparse` are one
  black pixel in sixteen, in eight and in eight staggered, which no level holds. Every grey on a UI element is a dither
  locked to the glass's pixels, which every refresh keeps; the true greys are for images on a still screen, drawn with a
  greyscale full refresh (DESIGN → Colors → The four levels).
- **Text and lines are never dithered** — a grey text or line role draws solid, level 1 black and level 2 white — but a
  disabled control's words, which are their sparse dither, still one bit a pixel.
- **Words on a dither are black, on the light dither or `chrome` only, each with the keyline** — white words on the dark
  dither average 3.5 : 1, under the floor, and their edges break up (DESIGN → Elevation & Depth → Dither). A dither's
  ratio is taken against its average in linear light `[D]`.
- **Every interactive state has its own look, never an opacity trick** — focus is the ring, outside; chosen is
  inversion; a press is P-fill or P-edge, inside, for a touch only; disabled is a sparse dither, exempt, with the
  reason in words (DESIGN → Components → States). Inversion never means focus, except the menu row's recorded
  exception.
- **A chosen or on state carries a shape** — a black face, a check, a dot, a thumb's side — never a grey alone
  (WCAG 1.4.1).
- **The focus ring is drawn outside its control with white between**, so it is measured against `background`, 21 : 1,
  whatever the control's face.
- **A surface or fill is opaque.** A translucent fill blends to other greys and draws solid; only an exempt role is
  ever a pattern over another.
- **No colour carries meaning; words do.** There is no status hue: an outcome is said in words, with a glyph and a
  sound (DESIGN → Motion → Sound).
- **Glyphs take the text role they sit with**, drawn at one bit; a glyph on a dither takes the keyline.
- **The ratios are the levels', an upper bound on the glass** — e-paper's white is paper grey and its black is not ink
  black, which is why words are only ever black on white or white on black (DESIGN → Colors → Contrast floors).

| The glass | What the brief decides |
| --- | --- |
| Levels | Two bits a pixel in the controller's RAM for a greyscale full refresh; one bit for a partial or mono refresh, where a level under 2 is black and 2 or more white (STICKY_HARDWARE_SPECS §2) |
| Dithers | Each fill code `ui::Fill` gives (`kDitherDark` `0x56`, `kDitherLight` `0xAB`, `kDitherSixteenth`, `kDitherEighth`) and the pattern the one-bit packing draws (`components/lvgl_display/include/glass_rules.h`) |
| Ghosting | Partial refreshes leave traces that build up, so the brief names when a full refresh clears the glass (§12) |
| Two boards | The V1.0's glossy glass and the V2.0's matte draw the same frame differently; a value is judged on both |

## 5. The two refreshes

**FolloUp has one theme and two value sets: each role's value on a greyscale full refresh and on a partial refresh.**
CONTRAST §1 gives both columns, and the design check reads them as it would two themes.

- **Design every frame in its partial-refresh form first** — most frames are partial, so a screen must read in pure
  black and white (DESIGN → Overview → Principles, 2).
- **Every role has a value on both refreshes** (D5), and every pair is checked on both: `text-secondary` is 7.46 : 1 on a
  greyscale frame and 21 : 1 after a partial one, which turns it black (CONTRAST §2).
- **The dithers hold on the glass** — the light and dark dithers read as distinct greys, and alike, on a V1.0 and a
  V2.0, and the sparse dithers of a disabled control's words are legible on both `[SEEN]`.
- **A greyscale full refresh reads every sparse code as white** — the chrome's fill and a disabled control's words
  vanish there, so neither is the only sign of anything (DESIGN → Exceptions → The chrome on a greyscale refresh).
- **There is no dark theme, no high-contrast theme and no theme setting** — black on white is the product, and the
  glass is read in sunlight and on a dim desk alike.
- **The frame left on the glass before sleep is designed** — it stays with no power, so it reads as a finished screen:
  the screen it shows, with the bar's sleep mark drawn by one partial refresh. On a V1.0 under its default preset at
  15–35 °C, quick scans draw it and their clean-up follows (DESIGN → Overview → Principles, 4; DESIGN → Motion).

## 6. Type

**A small scale of text roles, each one a Bitcount Single size compiled into the firmware at one bit a pixel.** How each
role is applied on a screen — which role goes where, hierarchy, the line, emphasis, the 26 px floor — is the typography
rules' ([typography-rules.md](typography-rules.md)).

- **Name text by role** — `hero`, `display`, `headline`, `body`, `label`, `title`, `caption`, `caption-strong`,
  `caption-regular`, `caption-loose` — each one primitive with its size, line and weight (DESIGN → Typography → Scale and
  roles).
- **The type scale is the list of fonts compiled into the firmware.** `lv_font_conv` 1.5.3 converts each size and
  weight to C arrays at one bit a pixel, kept in flash, so a stroke is solid black on every refresh and no font engine
  runs on the device (TYPOGRAPHY §18).
- **Every size is a multiple of 10 px but the smallest, 26** — Bitcount's cell is a tenth of the em, so its cells fall on
  whole pixels; a size between draws them unevenly. The header's `static_assert` holds it.
- **Weights 600 and 700, and 400 at 26 and 30 px only** — a lighter weight breaks up at one bit a pixel; below 50 px the
  600 and 700 look alike, so size carries the hierarchy there.
- **A compiled font holds only the glyphs it is given** — ASCII and · ° × – — ’ • … at 26 to 80 px, figures and the
  colon from 100 px; Bitcount has no arrows. A character outside the ranges draws LVGL's placeholder box. Every string
  FolloUp shows is drawn from these ranges (TYPOGRAPHY §18).
- **A role's weight is the same in every state**: focus, a press and a choice never change it, since a heavier weight
  is a wider word and the layout moves.
- **Every character is 0.6 em wide** — Bitcount is monospaced, so a changing number keeps its width with no tabular
  setting.
- **There is no text-size setting** — the scale is sized for 235 ppi read at a glance from where the device hangs, above
  the 26 px floor.
- **Record each font's source and recipe** — the Bitcount instances, their `wght` and axes, the instancer, the
  converter and its options (`make_fonts.sh`), so a later size is cut the same way.

## 7. Space, size and stability

**A spacing scale on a 4 px base, counted in the glass's own pixels, and boxes that never move once the person is
reading.**

- **One base, a few steps** — `xs` 4, `sm` 8, `md` 16, `lg` 24, `xl` 32, `2xl` 48. How the steps are applied —
  proximity, margins, gaps, density — is the layout rules' ([layout-rules.md](layout-rules.md)).
- **Name spacing tokens by role** — `pair-sm`, `pair-md`, `pair-lg`, `item`, `group`, `section`, `edge` — each a step of
  the scale, with pair gap < item ≤ group < section (LAYOUT §7.1, §7.2).
- **No one-off values.** Map a value used once onto the scale, or register it as an exception with its reason (§14;
  LAYOUT §7.5).
- **A pixel is the glass's own pixel**, at 235 ppi — 0.108 mm, so 1 mm is 9.25 px `[D]`. There is no CSS pixel, point or
  dp in between, and nothing is scaled at run time; a widget ported from the agent deck keeps its size in millimetres
  (`components/widgets/include/widgets/widgets.h`).
- **The focus ring has a reach** — a 4 px stroke 4 px out, 8 px past the control (`kFocusRingReach`), 10 px for the
  6 px editing ring — and the gaps and margins that hold it are at least that (LAYOUT §7.4).
- **Every touch target is `spacing.target`, 64 px — 6.9 mm** — a control drawn smaller pads its hit area to it, and two
  hit areas never overlap (DESIGN → Layout → Spacing).
- **Everything that arrives late has its box reserved** — the status band's row before any news, a reading from the
  battery or the clock, a toast laid over content rather than pushed into it.
- **A state change never changes a size** — a button's 3 px edge is reserved on every variant; "Summarizing…" keeps the
  button's width; a chosen row keeps its height.

## 8. Radius

**A small radius scale assigned by component size, and corners that nest.**

- **Radius by size of thing.** Small things take `rounded.sm` 4 (stickies, tags) or `md` 8 (an inset item, a checkbox).
  Buttons, chips, rows and cards take `lg` 12. A segment's track and a text input take `xl` 16. A bottom sheet's top
  corners take `2xl` 32, and a pill takes `full` (DESIGN → Shapes → Corners).
- **A nested corner is concentric: inner = outer − the gap between the edges**, never the same radius twice; a child
  inset by the parent's radius or more is square.
- **A ring's corner is the control's radius plus its reach** — 20 outside and 16 inside round a `rounded.lg` control,
  8 outside round a square one — so the ring shares the control's corner centre (DESIGN → Overview → Principles, 6).
- **A rounded fill's edge is one bit** — its edge pixels draw black or white, never a blend.

## 9. Surfaces and elevation

**Depth on the glass is a line and a hard offset, never a blur or a gradient; a line that carries meaning stays an
outline.**

| Cue | For | Contrast |
| --- | --- | --- |
| An outline | A control's edge, a raised surface's boundary | 3 : 1 (WCAG 1.4.11) — black on white, 21 : 1 |
| A hard offset in an elevation level's dither | A toast (level 1), a bottom sheet (2), a dialog (3) | None — decoration, exempt; never the only sign of anything |
| The keyline | A white `stroke.hairline` round an offset's outer edge, and round every word and mark on a dither | None — invisible on white, an edge on a dither |
| A divider | The rule between rows, where the screen has one | 3 : 1 |

- **Denser is higher** — level 1 the eighth, level 2 the light dither, level 3 the dark dither; a dialog can stand over a
  sheet, so it takes the heavier offset (DESIGN → Elevation & Depth → Elevation).
- **One distance and one keyline for every level** — `spacing.overlay-offset` 6 px and a 2 px keyline, 8 px from the box,
  inside what a ring's container lets out.
- **Direction belongs to the surface** — a floating box's offset falls down and to the right; a sheet's rises from its
  one exposed edge.
- **A raised surface's boundary is its outline**, `stroke.strong`, black on white; where its offset cannot be told from
  the ground, the outline and the keyline carry the edge.
- **A full-glass overlay draws neither** — the keyboard has no edge to lift off.
- **`ui::AddOffset` draws every level from one table**, `kElevation0` to `kElevation3` (`kLevels` in
  `components/ui/ui.cpp`). Each level reads on a V1.0 and a V2.0 `[SEEN]`.

## 10. Layers

**Stacking order is decided once, in the brief and the router; in LVGL it is the object tree, a screen and its
overlays.**

- **An overlay is not a screen** — the router keeps the open ones in the order they opened, up to four, and the screen
  under them keeps its objects and timers and hears `OnCovered` (APP_ARCHITECTURE §7).
- **The select sheet and the dialog are built on the screen they cover, behind a full-glass catcher** that eats a touch
  outside them; the keyboard is a full-glass overlay with its own screen; a toast stands over what it covers, its foot
  where the screen's foot is.
- **The order holds**: a dialog over a sheet over a page closes back to the sheet, then the page.
- **A child draws over its parent and the siblings created before it**; `lv_obj_move_to_index` reorders siblings.
- **A stress walk proves the order**: a sheet, a dialog from inside it and a toast, all open at once; nothing covers what
  it should not, and the ring is never hidden (WCAG 2.4.11).

## 11. Gradients and decoration

**Decoration is rare, has a job, is built from the levels and the dithers, and is judged on the glass.**

- **No gradient** — a gradient bands into the panel's four levels, and a partial refresh throws away its greys.
- **No blur, no translucency, no fade** — each is greys the next partial refresh collapses to black or white.
- **A dither is the only grey a UI element shows** — a band, a track, a chip's or card's fill, the chrome, an offset, a
  disabled face (DESIGN → Elevation & Depth → Dither).
- **A shape whose edge meets a dither inside it is a hard edge** — a one-bit mask, never anti-aliased, so no edge pixel
  blends the dither to white (a halo).
- **An image or illustration with true greys is drawn by a greyscale full refresh on a still screen** — never under a
  control that the next partial refresh would collapse.
- **Decorative objects never take focus** — they are left out of the screen's group, so the buttons never stop on them.

## 12. Motion tokens

**Nothing animates: every motion token is a step and a delay, and the refresh is the motion.**

- **Every motion token is `steps(1, start)` with no duration** — a change is the next frame; a token holds only the time
  the code waits (`kMotionWaitIndicatorDelayMs`) (§15).
- **The refresh policy is part of the brief** — a partial refresh for a change, a full one for the first frame after
  waking, after twenty partial refreshes, on closing the keyboard, on locking and unlocking, and on Home pressed on
  Home. The V1.0's scans and their clean-up are part of it too (DESIGN → Motion → Nothing animates;
  STICKY_EPAPER_WAVEFORMS §3.4, §3.7).
- **The feedback ladder is tokens too** — the buzzer's tick within 100 ms of every press, a wait silent for its first
  second (`motion.wait-indicator`), nothing updating on its own faster than every 5 s (`motion.self-update`), the clock
  once a minute (`motion.clock-tick`), a held key's repeat (`motion.key-repeat-delay`, `motion.key-repeat-period`).
- **Sound is the brief's motion on this device.** Each set sound is a token of notes (`sound.tick` and its siblings). It
  stays in the buzzer's band and under its limit (DESIGN → Motion → Sound).
- **Nothing flashes but a full refresh.** Only three things leave on a timer: a toast's outcome (`motion.toast-dwell`, or
  sooner at a press), a masked field's last character (`motion.password-reveal`), and a hands-free recording's save
  sheet, which saves as Note (`motion.save-dwell`, from its frame or the last press or touch). Every other message
  stays until the next change.

## 13. Components and states

**Reuse a component before making one, and choose it by what it does; every component lists its states, and every data
view its four.**

- **A component's entry says what it is for, its states, and what it is not for** — DESIGN → Components → The kit; the
  last part stops the wrong reuse.
- **A one-off moves into the kit on its second caller**, both callers in the same change.
- **Every state is drawn and has its look** — rest, focused, open for editing, chosen, pressed (touch only), disabled,
  busy, done (DESIGN → Components → States).
- **A view that shows data is designed in four states — loading, empty, error, full — each the size of full.** Empty
  comes in two kinds: first use, which teaches and offers the first action (Home's first-capture banner); no results,
  which says what is missing. An error says what happened and the way forward (Nielsen Norman Group, empty states and
  error messages).
- **Loading keeps the shape of what is coming** — a wait is silent for its first second, then still words in the
  control or the toast; a refresh keeps the old content.
- **Choose the control for a setting or an action by what it does, before laying out the rows.** A control promises
  what happens when it is used; one that breaks its promise misleads before it is ever pressed.

| What the person does | Control in the kit |
| --- | --- |
| Turns one thing on or off, applied at once | A toggle row, the whole row its target |
| Picks one of two or three short options | A segment |
| Picks one of more options than fit a row | A dropdown that opens the select sheet |
| Picks a value in a sequence | A roller — the hour and the minute on Time |
| Sets a number in a range | A range slider, opened for editing, stepped by UP and DOWN |
| Types text — a Wi-Fi password, a name | A field that opens the keyboard |
| Reads a value it cannot set | A detail row: a label and its value, never drawn as a control or put in the group |
| Starts an action | A button, named for the action; the AI button to record |

- **Which press does what — OK, UP, DOWN, a hold, a tap, a swipe — is the `input-and-feedback` skill's**; the
  components carry the states that mapping needs.
- **When an entered value is checked and where the problem is said is `ACCESSIBILITY §9`'s**; the field carries the
  error state that rule needs.
- **An action that cannot be undone is the action button in a dialog that asks first** — one verb under a title that
  names what it destroys ("Delete", under "Delete this note?"), the dialog opening on Cancel. Its words carry the danger,
  never a colour. Where its first focus lands is `FOCUS §5`'s, and the words are `UX_CONTENT §5`'s.
- **The components are a closed set.** One that seems to need a new kind of control is decided in DESIGN.md before any
  code: the component it would replace, why that one fails, then its entry.
- **A component is a set of shared styles and one function that builds the widget.** `components/ui` is the theme —
  the fonts, the styles, `ui::Level`, `ui::Fill`, the one focus ring (`ui::RingOutside`, `ui::RingEditing`,
  `ui::LetRingOut`). `components/widgets` builds the kit from it, one builder per widget. Every state comes from the
  same styles (`LV_STATE_FOCUSED`, `LV_STATE_PRESSED`, `LV_STATE_CHECKED`, `LV_STATE_DISABLED`). A screen restyles none of
  them with its own `lv_obj_set_style_*` calls (§15; FOCUS §7).
- **The kit is the one source of the design, and no UI layer drifts from it** (the person, 2026-12-23: "We don't want any ui layer
  to drift in the repo"). What the screens are laid out from — a side margin, a gap, a rule, a title's place, a card's surface,
  an empty block — is built once, in `components/widgets/include/widgets/layout.h` and `ui::NewRule`, from the screens the person approved on
  the device, and every screen, overlay, test screen and the kit page takes it from there (DESIGN → Components → The kit → Layout
  pieces). The kit follows the approved glass, never the reverse. Two guards hold it: the layout check's G7 flags a layout or surface a
  FolloUp file or the kit page writes by hand, and the screen audit's frames gate fails any audit frame — a screen, an overlay, the
  status line, a page of the kit — that is other than the approved one (`tests/host/approved_frames.sha`). A line the kit cannot make says `kit-exception: <reason>`; a frame that
  must move is drafted and built through the gates first, then the run's proposed record replaces the committed one.

## 14. Exceptions

**A value off the scale is allowed only with its subsection under DESIGN → Exceptions: the value, where, and why.**

- **The code line carries `token-exception`** in a comment (`// token-exception: …`), so the token check skips it and a
  reader finds the subsection.
- **A computed value is not an exception** — a nested radius from §8, a ring's corner, a line box from a font's height.
- **An exception that spreads to a second screen becomes a token.**
- **FolloUp's exceptions are each named for what they allow** — The icon button, The count badge, The menu row's focus
  fill, The chrome on a greyscale refresh — and a new one follows their shape.

## 15. Tokens in code

**One C++ header carries every token to the firmware, named after its path, written by hand and held equal to the
front matter by a host test.**

- **`components/design_tokens/include/design_tokens.h`** — `inline constexpr` values in `namespace design_tokens`,
  named in `TOKEN_FILES` in `.agents/project.py`. It is written by hand: `token_parity.py` catches the one-sided
  change a generator would prevent, and leaves the comments, derived symbols and `static_assert`s where a person writes
  them.
- **A token's path is its symbol** — `colors.text-primary` → `kColorTextPrimary`, `spacing.stroke.focus` →
  `kSpacingStrokeFocus`, `rounded.sm` → `kRoundedSm`, `sound.tick` → `kSoundTick[]`.
- **A colour is stored as its level, with the hex in a comment** — `kColorTextSecondary = 1;  // #555555`; the sparse
  dithers are levels 4 to 6. `ui::Level` paints a level solid and `ui::Fill` gives a grey its dither code.
- **A sparse colour's level follows the token it names, by path** — the eighth and the staggered eighth share a hex,
  `#F0F0F0`, so `token_parity.py` cannot take it from the value; its self-test fails `chrome` moved to the plain eighth.
- **A type token is a struct of its size, line box and weight**; `ui::Font(role)` gives the compiled font LVGL draws it
  in.
- **A motion token holds its delay; a sound its notes** — `{wave, hz, hz_end, ms, volume}` each. A motion symbol ends
  `DelayMs`, or `Ms` where the delay is 0; nothing animates, so a token that changes a duration or a timing needs its
  symbol decided first. A sound's limits carry their unit, `kSoundBandLowHz`, `kSoundTickMaxMs`.
- **`tests/host/token_parity.py` holds the front matter and the header equal both ways** — a value changed on one side
  alone fails the host tests. A header-only symbol is in its `HEADER_ONLY` list with its reason: `kNoShadow`, the
  derived `kFocusRingReach` and `detail::kScale`, the touch thresholds (INPUT §7) and the refresh policy's two counts.
  A second name for a motion delay is in `ALIASES`, held equal to its token. An entry the header no longer declares, or
  a token now names, fails as stale. Any other symbol needs its token in DESIGN.md first.
- **Prove the arithmetic at compile time** — `static_assert`s at the header's foot: two rings never touch, the footer
  holds its buttons' rings, a row is at least a target, every type size on the 10 px cell, every sound in the buzzer's
  band. A broken token fails the build, not a review.
- **The other asserts**: a flick's movement is inside its distance, every line to 80 px is a multiple of 4, the tick is
  at most 40 ms and every other sound 600 ms, and `display.cpp` checks that the content and its edges fill the glass's
  480 px. The type check walks `detail::kScale`, so a new primitive joins that list.
- **A component reads the header through two layers** — `components/ui`, the theme, and `components/widgets`, the kit.
  A widget's sizes are tokens, so a widget sized for 235 ppi keeps its size in millimetres.
- **A screen reads tokens and shared styles, never a primitive or a literal.**

## 16. The checks

**The scripts prove the brief is consistent and present in code; reading and the glass prove the rest.**

| Check | Finds |
| --- | --- |
| D1 | A contrast pair under its floor, on either refresh, written with a floor under its kind's, or on a translucent background |
| D2 | A ratio written wrong, or a pair naming an unknown role |
| D3 | A token or colour missing from the token files — matched by a kit spelling (`kColorTextPrimary` for `color.text.primary`); FolloUp's `colors.` paths and level values do not fit it, so `token_parity.py` does this job |
| D4 | A pair the kinds call for with no row |
| D5 | A colour with a value on one refresh and none on the other |
| D6 | A translucent surface or fill |
| T1 | A colour literal in a C or C++ UI file — LVGL's colour constructors and palette, a colour-named call, a label recolour — outside comments, and never an address or a register value |

- **The design check proves CONTRAST §1 and §2** — `design_check.py --file
  .agents/skills/design-system/references/contrast.md`, the `design-tokens` check in `.agents/project.py`. Run with no
  `--file`, it reads DESIGN.md, finds no kit table there and says so.
- **`token_parity.py` compares the front matter with the header** — `bash tests/host/run.sh` runs it and its `--test`.
  It reads the colours, type, radius, spacing, elevation, motion and sound tokens with their refs resolved: a colour by
  level and comment hex, a type token by size, line and weight, an elevation by each field, a sound by each note. A
  field the header's struct has no place for fails. A mismatch names the token's path, both values and the header's
  line. It does not read the components, a type token's family, or CONTRAST's tables, which agree with the front matter
  by hand (CONTRAST §3).
- **Both scripts say how many files they read**, and a run that read none says so, so a pass is never an empty one.
- **What no script reads** is this list:
  - a spacing value on the base but off the scale (the layout check finds one off the base);
  - a size, stroke, radius or timing literal in a screen;
  - a grey painted solid with `ui::Level` on a fill;
  - a word on a dither without its keyline;
  - a state that changes a size;
  - a glyph outside the compiled ranges;
  - how a dither or a stroke reads on a V1.0's and a V2.0's glass.

  A reviewer reads every number in a changed style, and the glass shows the rest.

## 17. Layout tokens

**DESIGN → Layout names the glass and every space and size a layout uses, so no screen decides one for itself.**

| Token | Holds |
| --- | --- |
| The glass | 480 × 800 portrait at 235 ppi, one to one — no breakpoint, no rotation |
| `spacing.status-bar`, `spacing.footer` | The status bar along the top, 44 px; the footer along the bottom, 96 px, so a 64 px button has 16 over and under it |
| `spacing.edge`, `spacing.port`, `spacing.content` | The side margins, 24 px, and the earlier firmware's 16 px (an alias of `spacing.md`); the content's width, 432 px |
| `spacing.list-row-height`, `spacing.list-row-compact` | A list row, 80 px; a menu row, 60 px on a 72 px pitch |
| `spacing.focus-offset`, `spacing.stroke.focus`, `spacing.stroke.edit` | The ring's reach: 4 px out, 4 px wide; 6 px open for editing |
| `spacing.target` | The touch target, 64 px |
| The line | 24 characters of `body` across `spacing.content` |
| Pages | How many rows a page holds, with and without the footer (LAYOUT §8) |

- **Every value lands on the 4 px base**, except a stroke, which is its own whole-pixel step, and a size the brief
  argues (the menu row's 60, the banner's 74).
- **The layout check reads the front matter's `spacing` group** for the base it checks against; how each token is used
  is the layout rules'.
