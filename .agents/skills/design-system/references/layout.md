# Layout

How a FolloUp screen is laid out on the reTerminal Sticky's e-paper glass. It covers the glass a layout is made for and the
regions every screen is built from. It covers how space is applied and named, how many rows a page holds and how wide
text may run. It covers what happens when an overlay covers a screen, how a screen driven by three buttons and touch
is laid out, and how LVGL builds it. People read it to decide a layout with reasons; coding agents read it, through the `design-system` skill,
before they draft a screen, build one or review one.

**Where it lives.** It sits in the `design-system` skill, next to the layout rules and the layout check that apply it:
[layout-rules.md](layout-rules.md). FolloUp's own values live in [DESIGN → Layout](../../../../DESIGN.md#layout) and
its front matter's `spacing` group, and win over this reference: the glass, the regions, the spacing scale, the gaps by
role, row heights and the ring's reach. Other skills own the rest:

- The `design-system` skill decides the scale itself.
- The `accessibility` skill decides the focus model and the 64 px target.
- The `input-and-feedback` skill decides what each button, a tap and a swipe do.

**The device.** A 480 × 800 portrait glass at 235 ppi, one to one, on a 3.97-inch e-paper panel — an SSD1677
on a V1.0 board, an SSD2677 on a V2.0. LVGL 9 draws it; the UP, DOWN and OK buttons, the GT911 touch panel and the
buzzer drive it. A screen is read at a glance from where the device hangs, on a fridge, a desk or a wall.

**Stability.** Cite this doc as `LAYOUT §n`. Do not renumber; add new material under the next free number. A section
with no use on the Sticky keeps its number and heading, and gains one line that says where its subject is.

| Tag | Meaning |
| --- | --- |
| `[D]` | Derived — calculated from cited values, not measured |
| `[J]` | Judgement — a default chosen here, argued in place; no source sets it |

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [Principles](#1-principles) | The glass decides; one primary item per screen; every value a token; the person's place survives |
| 2 | [Breakpoints](#2-breakpoints) | Does not apply: one glass, one size |
| 3 | [The scaffold](#3-the-scaffold) | The status bar, the status band, the content and the footer, and what turns |
| 4 | [Navigation by width](#4-navigation-by-width) | Does not apply: the footer is the global navigation (§11.6) |
| 5 | [Panes and canonical layouts](#5-panes-and-canonical-layouts) | Does not apply: one pane; a list and its detail are two screens |
| 6 | [Columns and margins](#6-columns-and-margins) | One column of `spacing.content`, the `edge` margins, items side by side |
| 7 | [Spacing](#7-spacing) | The 4 px base, proximity, padding inside and gap between; §7.1 the ladder, §7.2 roles, §7.3 the scale, §7.4 a component and the ring, §7.5 one-offs, §7.6 rhythm, §7.7 one-bit screens, §7.8 sources |
| 8 | [Density](#8-density) | Rows a page, by whole steps; less, never smaller |
| 9 | [Content width](#9-content-width) | The line the content holds, images, tables |
| 10 | [When the screen is covered or returns](#10-when-the-screen-is-covered-or-returns) | Overlays, going back, waking; state that survives |
| 11 | [Round and small screens](#11-round-and-small-screens) | One glance per screen; the portrait glass; pages in LVGL; screens driven by the buttons and touch |
| 12 | [Layout in LVGL](#12-layout-in-lvgl) | Flex and grid, gaps, padding, content sizes, shares of the parent, alignment, scrolling a page |
| 13 | [The layout spec](#13-the-layout-spec) | What a draft records about its layout |
| 14 | [Reviewing layout](#14-reviewing-layout) | What a review of a layout change checks, in order |
| 15 | [The checks](#15-the-checks) | What the layout check and the screen audit find, and what is left to read |
| 16 | [The glass](#16-the-glass) | Resolution, density, physical size, viewing distance; millimetres to pixels |

---

## 1. Principles

**The glass decides the layout; one screen holds one primary item; every value is a token.**

- **Lay out for the one glass** — 480 × 800 portrait at 235 ppi, 52 × 86 mm (§16). Nothing adapts, because the glass
  never changes size, and a screen keeps the same regions in the same places (DESIGN → Layout → The one glass).
- **One primary item per screen** — a screen is read in a glance from where the device hangs: the largest type that
  fits, capture one action away, the rest a step away (DESIGN → Overview → Principles, 4; §11).
- **One column, turned by page** — rows stack; content turns a page at a time, never scrolls by pixel, because each
  pixel step would be a refresh (DESIGN → Layout → Paging; §11.6).
- **Every screen works by the buttons and by touch** — UP, DOWN and OK reach every control, and touch taps and swipes
  what the buttons do; the layout leaves room for the focus ring the buttons need (§7.4, §11.6).
- **Every space, size and margin is one of the brief's tokens** — a spacing step, a gap by role, a row height; a value
  off the scale is an exception registered with its reason (the `design-system` skill).
- **Whole pixels only** — the glass draws one bit a pixel and LVGL lays out on the pixel grid; a fraction blurs a
  dither or moves a stroke (§7.7).
- **What the person is doing survives** — focus, the page and a half-set value stay put when a sheet, a dialog or the
  keyboard covers the screen and when it returns (§10).

## 2. Breakpoints

Does not apply on the Sticky: one glass at one size, no rotation, no window — FolloUp has no breakpoints (§16).

## 3. The scaffold

**A FolloUp screen is built from a few regions, each in a fixed place, and only the content turns.**

| Region | Holds | Rule |
| --- | --- | --- |
| Status bar | The clock at the left; the Gemini star, the Wi-Fi glyph, the battery and its percentage at the right | `spacing.status-bar`, 44 px, along the top, on `chrome`, no title and no rule; every word and glyph keylined. The keyboard and the host's kit page keep a title bar instead |
| Status band | News — a recording saved, Wi-Fi lost | Optional: a screen that can get news reserves `spacing.list-row-height` under the bar and leaves it white until news comes, so nothing moves |
| Content | The screen's title as its `headline`, its one primary item, its own action buttons (two at most) | One column inside `spacing.edge` margins, `spacing.content` wide; the only region that turns |
| Footer | The mic status at the left; five `nav-tile`s at the right — Settings, Wi-Fi, Time, Sticky, Home | `spacing.footer`, 96 px, along the bottom, on every screen but Welcome; a bottom sheet's foot stands in its place |

- **A region keeps its place on every screen it appears on** — the person learns where the clock and the footer are
  once (DESIGN → Layout → Regions).
- **The content's height is what the regions leave** — 800 − 44 − 96 = 660 px with the bar and the footer `[D]`; every
  page of a list, a text or a section view is that tall or less.
- **One thing turns per screen** — a list or a text view turns its pages, a section view moves by its items (DESIGN →
  Layout → Paging). A list inside a turning page would fight the buttons for which one moves.
- **A footer holds no legend of what UP, DOWN and OK do**, ever — not on a roller, not on a sheet (DESIGN → Layout →
  Regions).
- **LVGL: the regions are objects on the screen in a column** — the bar and the footer fixed heights, the content
  `flex_grow` 1, its band the only scrollable object, turned a page at a time (§12).

## 4. Navigation by width

Does not apply on the Sticky: the glass has one width. The global navigation is the footer's five tiles on every screen
but Welcome, and each destination is its own screen (§11.6).

## 5. Panes and canonical layouts

Does not apply on the Sticky: the glass holds one pane. A list and an item's detail are two screens — Notes and a
recording's Details — and Back returns to the list (§10, §11.6).

## 6. Columns and margins

**One column of `spacing.content` inside the `edge` margins; items of one kind side by side only where they fit; nothing
wider than the glass.**

- **One column is the default** — 432 px between two 24 px margins, `spacing.content` and `spacing.edge`
  (480 − 2 × 24 = 432) `[D]`.
- **Items of one kind side by side** — two half buttons `(432 − 16) / 2` = 208 px, three footer thirds, the five footer
  tiles `spacing.sm` apart, a segment's items; each an equal share, the gap a token (DESIGN → Components → The kit).
- **An item spans whole columns** — it never sets its own width in pixels against the column.
- **The margin also holds the ring** — 24 px is more than the ring's 8 px reach, so a control at the margin keeps its
  ring on the glass (§7.4).
- **A section heading's words start at `edge`** over boxes and controls, and `md` in over rows whose words stand 16 px in
  (DESIGN → Layout → Spacing).
- **Nothing is wider than the glass** — a row too long wraps (§9) or becomes two rows; a horizontal pager turns whole
  items, never scrolls sideways by pixel (INPUT §11.2).

## 7. Spacing

**Every gap is a step on one scale built on a 4 px base; space shows what belongs together.**

- **One base, a few steps** — `xs` 4, `sm` 8, `md` 16, `lg` 24, `xl` 32, `2xl` 48 (DESIGN → Layout → Spacing); 2 px is
  the hairline stroke, never a gap. Carbon, Atlassian and Polaris build their scales on 4 or 8 (IBM Carbon, Spacing;
  Atlassian Design System, Spacing; Shopify Polaris, Space; Bryn Jackson, "The 8-Point Grid").
- **Sizes land on the base too** — a row's height, a glyph's box, a line height: 80, 44, 40, so edges and baselines line
  up across components; a size off it (the menu row's 60 on a 72 pitch, the banner's 74) is argued in the brief.
- **Proximity groups** — the space inside a group is smaller than the space between groups, by at least one step, so
  related things read as one (the Gestalt law of proximity). On one bit, space is the grouping cue that costs no ink
  (§7.7).
- **Padding is inside a box, gap is between boxes** — the container sets the gap between its children (`pad_row` and
  `pad_column`); children do not each carry a margin that doubles at one edge and goes missing at the other.
- **The same relationship gets the same space everywhere** — a row's label to its line, a title to its description, a
  row to the next: one token each, named for the relationship (§7.2).
- **An optical adjustment off the scale is an exception** — a count badge's digits centred by their ink, registered with
  its reason; never a habit.

### 7.1 The ladder

**Space steps up by level, and this section is the one home of the ladder: each rung's range is here, and other docs
point to it.** Keys in round brackets are listed with their URLs in §7.8. Values are the glass's pixels; FolloUp's
column is its tokens, and the last column the sources' ranges, for the ratios.

| Rung | Spaces | FolloUp | Sources (Source) |
| --- | --- | --- | --- |
| Pair gap | The two texts of one pair, set between the texts' own boxes — the font's height with no leading, less the cell under the baseline that only "p" and "q" use (the upper text's box ends where "g", "y" and "j" do) | `pair-sm` 8: a row's label over its one line; `pair-md` 16: a title over a wrapped description, a `headline` over `body`, a dialog's title over its message; `pair-lg` 24: `display` or `hero` over `body` | 0–4 between line boxes with their leading (M3-list), (Atl) — the same white as 8 between the font's own boxes; check the ink gap, and keep it under the ink gap of wrapped lines `[D]` |
| Label gap | A label to its own control or value | `xs` 4: a disabled control's reason under a row's name | about 8: "8 px inside a setting" (RUI) |
| Inset | Padding inside a box | A list row `sm` 8 × `md` 16; a button `md` a side; a dialog `lg` | small 4–8, a card 16 (Atl), (Polaris-space), (Carbon-2x) |
| Group gap | Between rows, pairs, buttons or groups | `item` 16: row to row, button to button; `group` 24: a dialog's message to its buttons, a group's name to the heading over it | 16–24: 24 against the label's 8 is 1 : 3 (RUI); at least 2× the pair gap (Carbon-2x) |
| Section gap | Between sections | `section` 48 above a section heading that follows other content | 32–80 (Atl), (Carbon) |

- **Read it as pair gap ≤ label gap ≤ inset ≤ group gap < section gap**, internal never more than external — the
  proximity rule in §7 — each level about 2× the one inside it where the glass has room (RUI), (Carbon-2x). Equal — a
  title over its wrapped description at `pair-md` 16 beside an `item` gap of 16 — is the floor the rule allows, not the
  aim.
- **The pair gap is a function of the larger text's size, not one number** `[J]` — about 0.3 to 0.5 em of the larger
  text, rounded to the scale: `label` 30 over a line takes 8, a `headline` 40 over `body` 16, a `display` 50 over `body`
  24. The person's reason: larger text needs more space below it to its description. It stays under the group gap, so
  the pair still reads as glued.
- **Measure a pair between the texts' own boxes** — LVGL's line box adds leading above and below; the kit takes it back
  with a negative margin (`widgets::detail::Glue`, `components/widgets/src/internal/glue.h`), so the column's `pad_row`
  is the gap.
- **A heading sits nearer its own text than the section above it**, with more space above than below (NNG-prox), (RUI);
  the page's first heading keeps `lg` under the page's top padding.
- **Give the important thing more room** (Carbon), and start with too much white space, then remove it (RUI).
- **TYPOGRAPHY §17 holds only what is type's** — the line height inside the pair; its gaps are the table's.

### 7.2 Naming spacing by role

**A token is named for the relationship it spaces, not for its size.**

| Role | Spaces | FolloUp's token (Source for the role) |
| --- | --- | --- |
| Inset | Padding on all four sides of a box | a dialog `lg`; `card-inset` 20 for a choice card's words (Atl), (Carbon-2x) |
| Squish inset | Vertical halved, for rows and buttons | a list row `sm` × `md` (Curtis), (Primer) |
| Stack | Children in a column | `item` (Primer) |
| Inline | Children in a row | a glyph to its words `md`; the footer's tiles `sm` (Atl) |
| Gap | Repeated items | `item`; the keyboard's keys `key-gap` 12 (Atl), (M3-list) |
| Pair gap | The two texts of one pair | `pair-sm`, `pair-md`, `pair-lg`, by the larger text (§7.1) |
| Label gap | A label to its control or value | `xs` (RUI) |
| Group gap | Between pairs, rows or groups | `item`, `group` (RUI), (Carbon-2x) |
| Section gap | Between sections | `section` (Atl), (Carbon) |
| Layout margin | The glass's side edge | `edge` 24 |

- **Name by role so a reader sees what a value is for**, and a review can test it against the ladder — Atlassian splits
  its semantic tokens into gap and inset (Atl-tok); Primer has stack-gap and control-padding (Primer).
- **Avoid a generic spacer** (an unnamed `pad_top` of 12): reviewers steer it to an inset or a stack (Curtis).
- **In code, the role is the constant's name** — `kSpacingPairMd`, `kSpacingItem`, `kSpacingEdge` in the token header,
  applied through the kit's widgets (the `design-system` skill).

### 7.3 The scale

**A non-linear scale on a 4 px base, its neighbouring steps at least about 25 % apart, every step a whole pixel.**

- **Take every value from the base** — 4 px; 2 is for the hairline stroke and the finest detail (Carbon spacing-01,
  Atlassian space.025) (M3-list).
- **Make it non-linear** — a linear 4, 8, 12, 16 gives "too many choices too close together" (Curtis); "no two values in
  the scale should be closer than about 25% apart" (RUI). FolloUp's 4, 8, 16, 24, 32, 48 keeps every neighbour at
  least 33 % apart `[D]`.
- **The screen audit holds the 25 %** — of two gaps a lone label stands between, the nearer is at most 0.8 of the other
  (`tests/host/screen_audit_lvgl_test.cpp`). What it reads as a block and a gap is FolloUp's (DESIGN → Layout → Regions, Spacing):
  - **The status bar is no neighbour of a title** — it is the device's own, and the title is the first line of the content, so the
    gap between them is never read (M1a).
  - **A paged list's extent is its row boxes** — the 64 px box a person aims at, not the ink of the words on it; any other block's
    extent is its ink (M1b, lists only).
  - **The room over a button anchored `xl` above the footer's tiles is the page's room** — the content ends where it ends, and no
    step between blocks is read there (M2).
  - **A view with a sheet or a dialog open is measured on its top layer** — the screen under it is measured by its own view (M3).
  - **A list's count line stands at `edge`**, with the list's band and ring — its left edge is the column's, the title's and the
    band's, not an edge of its own.

| System | Values | Naming |
| --- | --- | --- |
| FolloUp | 4, 8, 16, 24, 32, 48 | `xs` … `2xl` |
| Carbon | 2, 4, 8, 12, 16, 24, 32, 40, 48, 64, 80, 96, 160 (Carbon), (Carbon-2x) | spacing-01 … 13 |
| Atlassian | 0, 2, 4, 6, 8, 12, 16, 20, 24, 32, 40, 48, 64, 80 (Atl) | space.0 … space.1000 |
| Refactoring UI | 4, 8, 12, 16, 24, 32, 48, 64, 96, 128 (RUI) | hand-picked |

**Where the sources disagree**, and the default here `[J]`:

- **Linear or geometric** — Primer and Polaris ship near-linear 4 steps (Primer), (Polaris-size); Curtis rejects a
  linear run (Curtis). FolloUp takes doubling steps with 24 between 16 and 32, so no pair is nearer than the 25 % floor.
- **A ratio or hand-picked** — Every Layout derives every step from 1.5 (EL); Refactoring UI hand-picks (RUI). Default
  `[J]`: hand-picked on the base, because a ratio gives fractions of a pixel, which the glass cannot draw (§7.7).
- **The jump between levels** — equal (Cieden), 1 : 2 (Carbon-2x), 1 : 3 (RUI). Default `[J]`: at least 1 : 2 where the
  glass has room, because an equal step does not show a group.
- **Odd values** — Atlassian and Primer keep 6, TRMNL 5 and 7 (TRMNL-gap); a 4 grid forbids them (Cieden). FolloUp keeps
  6 only for the offset's distance and the editing stroke, and 3 for the default stroke — strokes, not gaps — because an
  odd gap cannot be centred (§7.6) and the base check (G4) flags it.

### 7.4 The anatomy of a component

**Padding sits inside, the gap sits between, and the focus ring needs room of its own.**

- **A component's padding is its inset; the container's gap spaces its siblings** — the two never stack on one edge
  (§7). A two-line list row is 36 px of `label` over 32 px of `caption`, 68 px of line boxes centred in its 80 px row
  `[D]`.
- **Text sits against the padding** — "Always place type against the padding" (Carbon-2x); a label is as wide as its
  words and centred in a button, clipped by nothing.
- **A button's words have the whole box, because the ring is outside the control** — sized at `label`'s 18 px a
  character `[D]`:

| Button | Width | Inside the 3 px edge | Longest words | Their width |
| --- | --- | --- | --- | --- |
| Half | (432 − 16) / 2 = 208 px | 202 px | 10 characters | 180 px |
| Full width | 432 px | 426 px | 22 characters | 396 px, 15 px clear a side |
| Footer | (432 − 2 × 16) / 3 = 133 px | 127 px | 6 characters | 108 px |

- **A button's words may sit over its padding** — `md` a side leaves 170 px in a half button and 95 px in a footer
  button, less than the words. The label is as wide as its words and centred, so nothing clips it: it stands 11 px from
  a half button's edge and 9 to 10 from a footer's `[D]`. A name too long for the box is shortened, never cut.
- **The focus ring is drawn outside every control** — a `stroke.focus` 4 px ring `focus-offset` 4 px out, so it reaches
  8 px past the control (`kFocusRingReach`); open for editing, the 6 px ring reaches 10 px. Two stops are `item` 16
  apart or more, so two rings never touch, and the header asserts it; a container that holds a stop lets its ring out
  (`ui::LetRingOut`) or pads it (DESIGN → Layout → Spacing; DESIGN_BRIEF §15; FOCUS §7).
- **A touch target may exceed the drawing** — every target is `spacing.target`, 64 px, 6.9 mm; a toggle drawn 32 px high
  takes touches across 64 (DESIGN → Layout → Spacing; the `accessibility` skill).
- **Space like elements alike** — one token per relationship, otherwise designs "appear haphazard" (And-layout).

### 7.5 No one-off values

**A value used once is a token smell: map it onto the scale, or argue it as an exception.**

- **Step down the scale to fit; never invent a value** — Carbon steps down a level at a smaller size and says deviating
  "should be avoided whenever possible" (Carbon).
- **A one-off off the scale** (a 12 px inset beside a scale of 8, 16, 24) has two ways out: move it to the nearest step,
  or add the step to the brief because several places need it, then register it. A value used in one place only, for no
  reason a reader can name, is moved.
- **Audit by check, by compile-time assertion and by review** — the layout check's G4 finds a literal off the base in an
  LVGL padding or margin setter or in the kit's spacing calls, and G7 any number handed to those calls on a screen (§15). The header's `static_assert`s hold the ring's room and the row's target. The
  screen audit reads padding, margins and gaps off DESIGN.md's spacing tokens on every built view. A value on the base
  but off the scale in code the audit does not reach is a magic number only a reader finds.
- **Keep a component spacing spec** — each kit widget's inset, inline and stack by token. It lives in DESIGN →
  Components → The kit, and in the comments in each widget's code under `components/widgets/`. That is its header,
  its source, and the internal headers and sources beside it. A review compares the build against it (§13).

### 7.6 Vertical rhythm and density

**Line height is space, and density moves in whole steps.**

- **Line heights go on the grid too** — every line to 80 px a multiple of 4: 32, 40, 48, 56, 64, 72, 80
  (DS-grid); the header asserts it. Snap the spacing, not every baseline: a soft grid (Soft8). A compiled font has a
  fixed line height, so the rhythm is set by the role's line pitch and LVGL's line space (the typography rules).
- **Even values centre cleanly** — a 15 px row cannot centre a 4 px mark; a count badge's odd ink in an even box stands
  half a pixel off at best (DS-grid; DESIGN → Components → The kit, Count badge).
- **Density moves in whole steps** — §8 holds the rule.

### 7.7 Small, monochrome and pixel-exact screens

**Space is the grouping cue that costs no ink, so the one-bit glass leans on it, in whole pixels.**

- **Use whole, even pixels** — a 1.5× scale "causes split-pixel blurriness" (DS-grid); Playdate wants strokes of at
  least 2 and power-of-two tiles (Playdate); TRMNL's 1-bit gaps are whole pixels and its sizes a 4 grid with half steps
  (TRMNL-gap), (TRMNL-size), (TRMNL-sp). A dither is locked to the glass's pixels, so a box moved by a fraction shifts
  its pattern against its neighbour's.
- **Space groups where grey cannot** — on one bit, proximity replaces colour; keep elements "at the same place whenever
  possible" and paginate (EI2030). FolloUp's regions never move and its content turns by page.
- **No stroke under 2 px** — a one-pixel line breaks up and ghosts on e-paper; `stroke.hairline` is 2 px, `default` 3,
  `focus` and `strong` 4, `edit` 6 (DESIGN → Shapes → Strokes).
- **Fewer things per row** — at most two half buttons, or three footer thirds, side by side (HIG).
- **Convert a physical size by density** — millimetres × 235 ÷ 25.4 gives panel pixels: 6.9 mm is 64 px; a phone's
  48 dp is 48 × 235 ÷ 160 ≈ 70 px (And-a11y), (M-density) `[D]`.

### 7.8 Sources for §7

**Each key in round brackets, with its source.**

- (Carbon) https://www.carbondesignsystem.com/building-blocks/foundations/spacing/overview
- (Carbon-2x) https://carbondesignsystem.com/elements/2x-grid/overview/
- (Atl) https://atlassian.design/foundations/spacing
- (Atl-tok) https://unpkg.com/@atlaskit/tokens@20.12.0/CHANGELOG.md
- (M3-list) https://android.googlesource.com/platform/frameworks/support/+/androidx-main/compose/material3/material3/src/commonMain/kotlin/androidx/compose/material3/tokens/ListTokens.kt
- (M-density) https://material.io/design/layout/applying-density.html
- (And-a11y) https://developer.android.com/guide/topics/ui/accessibility/apps
- (And-layout) https://developer.android.com/design/ui/mobile/guides/layout-and-content/content-structure
- (HIG) https://developer.apple.com/design/human-interface-guidelines/layout
- (Polaris-size) https://github.com/Shopify/polaris/blob/main/polaris-tokens/src/size.ts
- (Polaris-space) https://github.com/Shopify/polaris/blob/main/polaris-tokens/src/themes/base/space.ts
- (Primer) https://primer.style/foundations/primitives/size
- (Curtis) https://nathanacurtis.substack.com/p/space-in-design-systems-188bcbae0d62
- (RUI) https://rjseymour66.github.io/webdev/refactoring-ui/ (a summary of Refactoring UI)
- (EL) https://every-layout.dev/rudiments/modular-scale/
- (NNG-prox) https://www.nngroup.com/articles/gestalt-proximity/
- (Cieden) https://cieden.com/book/sub-atomic/spacing/spacing-best-practices
- (DS-grid) https://www.designsystems.com/space-grids-and-layouts/
- (Soft8) https://medium.com/ios-os-x-development/ios-hard-soft-8-point-grids-6d2d1dc2fcf7
- (TRMNL-gap) https://trmnl.com/framework/docs/3.4/gap.md
- (TRMNL-sp) https://trmnl.com/framework/docs/3.4/spacing.md
- (TRMNL-size) https://trmnl.com/framework/docs/3.4/size.md
- (Playdate) https://help.play.date/developer/designing-for-playdate
- (EI2030) https://hackmd.io/@EI2030/HkvJEvsKu

## 8. Density

**Density is how many rows a page holds; it moves by whole steps of the spacing scale, and the glass holds less rather
than smaller.**

- **Count what fits** — with the bar and the footer, a page holds eight 64 px one-line rows (8 × 80 − 16 = 624), or six
  two-line rows of 80 (6 × 96 − 16 = 560); without the footer, seven (7 × 96 − 16 = 656)
  `[D]`. The draft shows the count.
- **Never shrink text or a target to fit more** — fewer rows a page, then another page; nothing under `caption` 26 px,
  no target under 64 px (the typography rules; the `accessibility` skill).
- **Density follows the input** — with the buttons, each row is a press away, so a long page costs presses and a page
  turn is one more; with touch, the 64 px target sets the row.
- **Density follows the viewing distance** — the glass is read in a glance from where it hangs, so FolloUp holds fewer,
  larger rows than a phone at the same pixels.
- **There is no density setting.**

## 9. Content width

**The content is 432 px wide; text is written to fit it.**

- **The usable width is the glass's less two margins** — 480 − 2 × 24 = 432 px, `spacing.content` `[D]`.
- **The line the content holds** — Bitcount is 0.6 em a character, so 24 characters of `body` (18 px a character) and 27
  of `caption` (16 px) a line across 432 px; a text view's 416 px band holds 26 of `caption-loose` `[D]`. Words people
  read wrap, never truncate (DESIGN → Typography → Reading; the typography rules' measure).
- **A label is given its column's width** — LVGL wraps it there; which long mode fits is the typography rules', and the
  room each string needs the `ux-content` skill's.
- **A button's name is shortened, never cut off** — a half button holds 10 characters of `label`, a full-width one 22,
  a footer third 6.
- **Images and glyphs keep their size** — an illustration or a glyph is drawn at its own pixels, its box reserved before
  it is drawn; a scaled bitmap breaks its dither.
- **A table does not fit** — a label and its value, a detail row, at most; more is a list of screens.

## 10. When the screen is covered or returns

**The glass never changes size; what changes is what stands over the screen, and the person's place survives it.**

- **What covers a screen** — a select sheet or a dialog built on it, the keyboard as a full-glass overlay, a toast over
  its foot. The screen under them keeps its objects and timers and hears `OnCovered`, never `OnExit`
  (APP_ARCHITECTURE §7).
- **Focus, the page and a half-set value stay** — the router notes the focused control and whether it wore the ring,
  and gives both back when the overlay closes; the screen under it keeps its objects, so a list keeps its page and a
  field its text. State lives above the objects that show it, never in an object a rebuild deletes.
- **Going back returns to the list** — Back from a recording's Details pops the router to the list that opened it, and
  the list applies its rows as it returns (FOLLOUP_UI_PORT §13).
- **A covered screen stops updating itself** and reads again at once when uncovered (DESIGN → Motion → Waits and things
  that update on their own).
- **The first frame after waking is a full refresh** (DESIGN → Motion → Nothing animates).
- **Nothing animates in or out** — a sheet or a dialog opens and closes on a partial refresh; closing the keyboard is a
  full one (DESIGN → Motion → Nothing animates).

## 11. Round and small screens

**The Sticky's glass is small and read at a glance: one primary item in one column, margins from the scale, and pages
turned by the buttons and touch alike.**

This section governs every FolloUp screen; §3 and §6 apply inside it.

### 11.1 Every small screen

- **One glance, one primary item per screen** — the one piece of information the person came for and one or two
  actions; people look for seconds, "concise app interactions that can last for less than a minute each" (Apple Human
  Interface Guidelines, Designing for watchOS). The hierarchy is shallow: Home's menu, a screen, its detail.
- **One column, turned by page** — a screen that does not turn is kept for one task, such as Record or Time.
- **Every input moves the same column** — UP and DOWN step focus through it in its visual order, a swipe turns one page
  as the buttons do, a tap acts; each with its tick (the `input-and-feedback` skill); none is the only way.
- **Fewer, larger items, never smaller ones** — the type floor and the 64 px target hold; a screen with too many
  controls splits into two (§8).
- **Text is short and wraps** — the type sizes are the brief's, and the `ux-content` skill holds the room each string
  needs.

### 11.2 Round screens

Does not apply on the Sticky: its glass is a rectangle, every pixel visible to the edge.

### 11.3 Rounded-square screens

Does not apply on the Sticky: the glass's active area is a rectangle with square corners (§16).

### 11.4 Embedded (ESP-IDF, LVGL)

- **A list view and a text view hold whole pages and turn them whole** — the band is a scrollable LVGL object with room
  added under its last page, so every page is as tall as the first. A turn is a jump of the band's scroll to the page's
  first row, drawn in the next refresh (INPUT §11.2).
- **A horizontal pager turns whole items across `spacing.content`** — a band `spacing.content` + 2 × `spacing.sm` wide,
  each page a band's width after the last (INPUT §11.2).
- **The swipe that turns a page is one decision for both axes** — `ClaimSwipe` reads the band's scroll and turns once at
  the lift (INPUT §7, §11.3).

### 11.5 Square and rectangular panels

- **Every edge shows every pixel up to it**, so the margins are measured from the glass's edge.
- **The glass is held in portrait** — 480 wide, 800 tall: one column, a status bar along the top, a footer along the
  bottom; the controller's RAM is landscape and the driver turns it (STICKY_HARDWARE_SPECS §2).
- **The long axis turns pages** — a list turns vertically; a horizontal pager, where a screen has one, turns sideways,
  and the two never share a band.

### 11.6 Screens driven by the buttons and touch

- **Navigation is one destination per screen** — Home's menu leads to each screen, the footer's five tiles reach
  Settings, Wi-Fi, Time, Sticky and Home from anywhere, and Back returns with the page and focus kept. What each press
  does is the `input-and-feedback` skill's; this section places it.
- **The focused item is always on the glass** — focus leaving the glass turns the page, and the ring and its control are
  brought into view as one (`ui::ShowWhenFocused`).
- **Focus wraps across pages** — DOWN on the last row of the last page goes to the first row of the first page, a page
  turn like any other; a page with nothing to focus is still a stop (DESIGN → Layout → Paging).
- **Show where the person is** — a scroll indicator in its lane beside a list, a text or a section view, a page count, the footer
  tile of the screen the person is on.
- **No legend of the buttons** — UP, DOWN and OK are the device's habit, never drawn in the footer (DESIGN → Layout →
  Regions).
- **The layout keeps room for the ring** — gaps and margins hold its reach (§7.4).
- **Every control a finger can work is also reached by the ring and worked by OK** — a slider opens for editing and UP
  and DOWN step it; a swipe's page turn is UP or DOWN off the glass.

## 12. Layout in LVGL

**A layout is built from LVGL's flex and grid layouts and its style properties, through the kit's widgets, with every
number a token.**

| Concept | LVGL |
| --- | --- |
| The glass's size | 480 × 800, the display's resolution; `display.cpp` checks the content and its edges fill the 480 px |
| A row or column | `lv_obj_set_flex_flow(obj, LV_FLEX_FLOW_ROW)` or `LV_FLEX_FLOW_COLUMN` |
| Wrapping | `LV_FLEX_FLOW_ROW_WRAP`; `LV_OBJ_FLAG_FLEX_IN_NEW_TRACK` starts a new line |
| Take the space left | `lv_obj_set_flex_grow(child, 1)` |
| Align along and across | `lv_obj_set_flex_align(obj, main, cross, track)` |
| Gap between children | `pad_row`, `pad_column` style properties, from `kSpacingItem` and its siblings |
| Padding | `pad_left`, `pad_right`, `pad_top`, `pad_bottom`, `pad_all` |
| A grid | `lv_obj_set_grid_dsc_array` with `LV_GRID_FR(1)` tracks and `LV_GRID_TEMPLATE_LAST` |
| Sized by content | `LV_SIZE_CONTENT` |
| A share of the parent | `lv_pct(50)` |
| Placed against an edge | `lv_obj_align(obj, LV_ALIGN_BOTTOM_MID, 0, -kSpacingMd)` |
| One axis, turned by page | `lv_obj_set_scroll_dir(band, LV_DIR_VER)`, the scroll jumped to a page's first row, never animated |
| Bring the focused object into view | `ui::ShowWhenFocused`, which brings the control and its ring in as one |
| Let a ring out of its container | `ui::LetRingOut` |

- **Place with flex and grid, not coordinates** — `lv_obj_set_pos` with numbers pins an object to one place against the
  layout; `lv_obj_align` to a parent edge or a flex or grid cell moves with it.
- **Spacing values are the header's tokens**, applied through the theme's styles and the kit's builders, never
  per-object `lv_obj_set_style_pad_*` calls with numbers (the `design-system` skill).
- **A screen takes its layout from the kit, never writes it** — a side margin, a gap, a rule, a title's place, a card's
  surface and an empty block are `widgets/layout.h`'s (`MakeStack`, `MakePlain`, `MakePlaced`, `MakePageTitle`, `MakeCardSurface`,
  `MakeEmptyBlock`) and `ui::NewRule`'s. A screen that needs one the kit has not got adds it to the kit in the same change, on the kit
  page first, so no screen, test or kit page draws a layout another does not (DESIGN → Components → The kit → Layout pieces). G7 flags the
  hand-written one.
- **Every object scrolls by default** — a container that should not scroll clears `LV_OBJ_FLAG_SCROLLABLE`, so a button
  or a swipe never scrolls a row instead of the page.
- **LVGL clips a child to its parent's whole box, not its padded content** — a ring or a label may stand over the
  padding; a container lets the ring out explicitly (FOCUS §7).
- **How a screen is built, entered and left is the `esp-idf-app` skill's lifecycle rules'** — whichever it does, focus
  and the page are kept on return (§10).

## 13. The layout spec

**A draft records its layout, so the build has nothing left to decide.**

The draft's values file (`<screen>_mock<n>.md` in the `ui-designer` skill) holds:

| Field | Holds |
| --- | --- |
| Glass | 480 × 800 at 235 ppi, drawn at one bit a pixel and as a host greyscale render |
| Regions | Which of §3's regions appear: the status bar or a title bar, the status band, the footer |
| Navigation | Where the screen sits from Home, where Back and each action lead (§11.6) |
| Columns | One, or the items side by side and their gap token (§6) |
| Spacing | The token for each relationship — a pair's gap by its larger text, inside a control, row to row, group to group, a section (§7) |
| Focus | The focus order, the ring round each stop, and the room it takes (§7.4) |
| Pages | The row heights, how many rows a page holds, what the first and last pages show (§8) |
| Content width | 432 px and the longest string it must hold (§9) |
| Under an overlay | What a sheet, a dialog, the keyboard or a toast covers, and what stays when it closes (§10) |

- **Draw at the glass's real size, in its real pixels**, and look at it at its real size; a mock at phone size hides
  what does not fit.
- **Draw the longest string and the longest list** the screen must show, as well as the typical ones, and the last page.
- **Draw the spacing overlays** — margins, padding and gaps marked with their tokens, so the person and the reviewer see
  each one.

## 14. Reviewing layout

**A layout review reads the screen at the glass's size, in a fixed order, accessibility first.**

1. **Legibility and focus** — the type at or above `caption`; the ring always on the glass and never clipped; every
   target 64 px (the `accessibility` skill).
2. **The glass** — 480 × 800, one to one, in its partial-refresh form first (§1, §16).
3. **Regions** — the bar, the band, the content and the footer in their places; the band reserved where news can come
   (§3).
4. **One primary item** — one per screen; a second section with its own purpose is a second screen (§11.1).
5. **Columns and margins** — one column inside `edge`; items side by side only of one kind (§6).
6. **Spacing** — every gap a token, named by role and on the scale; a pair measured between the texts' own boxes;
   internal ≤ external; padding inside and gap between; room for the ring; no one-off value without an argued exception
   (§7).
7. **Content width** — the longest string fits or wraps as the type spec says; a button's name shortened, never cut
   (§9).
8. **Overlays and return** — focus, the page and a half-set value survive a sheet, a dialog, the keyboard and Back (§10).
9. **Pages** — whole rows a page, nothing of the next page showing, focus wrapping (§8, §11.6).
10. **LVGL** — flex and grid, not coordinates; the kit's styles, not per-object numbers (§12).
11. **The draft** — the built layout matches the draft's spec (§13); a difference is a new draft.

## 15. The checks

**The layout check finds what a line of C or C++ shows; the screen audit what a built view shows on the host; the
glass finds the rest.**

| Check | Finds | § |
| --- | --- | --- |
| G4 | A spacing value off the base grid — a literal in an LVGL `pad_*` or `margin_*` style setter, or in the kit's `SpaceAbove`, `SpaceBelow` or a `MakeStack` top, bottom or gap, that is not a multiple of the brief's base, 4 | §7 |
| G6 | An object placed at literal coordinates with `lv_obj_set_pos` | §12 |
| G7 | In `components/folloup/` and `tests/host/kit_page.cpp` (never `components/widgets/` or `components/ui/`): `lv_obj_set_style_pad_*`, `margin_*`, `bg_color`, `border_*`, `radius`, `text_align`, `lv_obj_set_flex_flow`, or an `lv_obj_create` object placed by `lv_obj_set_pos` — a layout or surface the kit makes; and a number handed to `SpaceAbove`, `SpaceBelow` or a `MakeStack` top, bottom or gap, where a spacing token belongs. A line passes with `kit-exception: <reason>` | §12 |
| Screen audit | On every built view on the host: a pair's ink gap against its group's, a lone label's two gaps 25 % apart, padding, margins and gaps off the spacing tokens | §7.1, §7.3, §7.5 |
| Frames gate | In the screen audit: every frame it draws (screens, overlays, the status line, each page of the kit) hashed and held against `tests/host/approved_frames.sha`; a frame that is not the approved one, a view with no line, a line with no view, a missing, empty or malformed record fails the audit | §7.3, §12 |

- **G1, G2, G3 and G5 are reserved numbers**, never reused.
- **The base comes from the brief.** The check reads the `spacing` group in DESIGN.md's front matter and takes the
  greatest common divisor of its scale's steps (`xs` to `2xl`): 4. 0, 1 and 2 px pass as hairlines.
- **What no script reads**: a spacing value on the base but off the brief's scale where the screen audit does not reach,
  or written as a literal where a token belongs (the reviewer reads every number in a changed style). No script reads a
  ring clipped on the glass, a page that shows part of the next, focus or the page lost under an overlay, or a screen
  that holds two primary items. The draft, the review and the glass find those.

## 16. The glass

**DESIGN.md names the glass, and every layout value is chosen for it: its resolution, density, physical size and the
distance it is read from.**

| Fact | Why the layout needs it | The Sticky `[D]` |
| --- | --- | --- |
| Resolution | The pixels every value is counted in | 480 × 800 portrait, one to one; every mock and screen is drawn at 480 × 800 (DESIGN → Layout → The one glass) |
| Density | Converts a physical size to pixels: px = mm × ppi ÷ 25.4 | 235 ppi, so 1 mm is 9.25 px and a pixel 0.108 mm |
| Physical size | What the person sees | 480 ÷ 235 = 2.04 in by 800 ÷ 235 = 3.40 in, about 52 × 86 mm |
| Shape | Where text can sit | A rectangle, every pixel visible |
| Viewing distance | How large text and marks must be to read (the typography rules) | A glance from where the device hangs — a fridge, a desk, a wall |
| Input | What the layout must leave room for | The focus ring for UP, DOWN and OK; a 64 px target for touch (§7.4) |
| Rotation | Which orientations the layout is drawn in | One, portrait |
| Boards | Where each value is judged | A V1.0 (SSD1677, glossy) and a V2.0 (SSD2677, matte) |

- **Physical size decides what fits; pixels decide how it is drawn** — 235 ppi is dense for e-paper, so a size chosen
  on a laptop is the wrong size on the glass (DESIGN → Overview → Principles, 1).
- **A one-pixel step shows** — a stroke under 2 px breaks up, and a box off by a pixel shifts its dither against its
  neighbour's, so every value is whole and counted (§7.7).
- **The glass's own limits are the hardware's** — the levels, the refresh and the bus that feeds it are
  [STICKY_HARDWARE_SPECS](../../../../docs/STICKY_HARDWARE_SPECS.md) and
  [STICKY_EPAPER_WAVEFORMS](../../../../docs/STICKY_EPAPER_WAVEFORMS.md); this section is only the geometry.
