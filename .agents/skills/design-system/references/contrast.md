# Contrast

Each colour role's value on a full and a partial refresh of the reTerminal Sticky's e-paper, and the contrast ratio of
every pair on both. People read it to see whether a pair holds; coding agents read it, through the `design-system` and
`accessibility` skills, before they add a role or pair two.

**Where it lives.** In the `design-system` skill, beside [the design brief](brief.md). The roles and their values are
DESIGN.md's, in its front matter, and [DESIGN → Colors](../../../../DESIGN.md#colors) wins over these tables. The design
check reads §1 and §2 ([DESIGN_BRIEF §16](brief.md#16-the-checks)). The dithers' pixel patterns are in
`components/lvgl_display/include/glass_rules.h`.

**Stability.** Cite this doc as `CONTRAST §n`. Do not renumber; add new material under the next free number.

| Tag | Meaning |
| --- | --- |
| `[D]` | Derived — calculated from cited values, not measured |
| `[SEEN]` | Seen on the glass by the person, on a V1.0 or V2.0 board running this repo's firmware |
| `[?]` | Unverified — tracked in §3 |

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [Roles on both refreshes](#1-roles-on-both-refreshes) | Each level and role: its kind and its value on a full and a partial refresh |
| 2 | [Contrast pairs](#2-contrast-pairs) | Each pair's floor and ratio; what has no pair, and why |
| 3 | [Open items](#3-open-items) | What is unverified or unchecked, and what settles it |

---

## 1. Roles on both refreshes

**A greyscale full refresh paints the value in the first column, and a partial or mono refresh the second** — there a
level under 2 is black, and 2 or more is white
([DESIGN → Colors → The four levels](../../../../DESIGN.md#the-four-levels)).

| Token | Full refresh | Partial refresh | Use |
| --- | --- | --- | --- |
| `colors.scale.primary.0` | `#000000` | `#000000` | Level 0 |
| `colors.scale.primary.1` | `#555555` | `#000000` | Level 1 |
| `colors.scale.primary.2` | `#AAAAAA` | `#FFFFFF` | Level 2 |
| `colors.scale.primary.3` | `#FFFFFF` | `#FFFFFF` | Level 3 |
| `colors.scale.sparse.sixteenth` | `#F8F8F8` | `#F8F8F8` | One black pixel in sixteen, as a dither on every refresh — no panel level; the words on a disabled control's face |
| `colors.scale.sparse.eighth` | `#F0F0F0` | `#F0F0F0` | One black pixel in eight — a disabled row's name on the white page, and elevation 1's offset |
| `colors.scale.sparse.eighth-diamond` | `#F0F0F0` | `#F0F0F0` | One black pixel in eight, staggered — every other dot of the light dither's lattice in a checker; the eighth's average with no ruling; the chrome's fill |

| Kind | Means | Paired in §2 |
| --- | --- | --- |
| surface | A background words are painted on | As the background for every text and non-text role |
| text | Words, or an icon that carries meaning | On every surface, floor 4.5 |
| non-text | Edges, dividers, the focus ring | On every surface, floor 3 |
| fill | A solid background for a control or a state | As the background for every on-fill role |
| on-fill | Words on a fill | On every fill, floor 4.5 |
| exempt | Decoration, a disabled control's face and its words — never an edge, never the only sign of a state — and a mark that sits on one surface only, paired by hand in §2 with that surface: `thumb` on `band`, `thumb-on` and `knob` on `surface-on`, and a checkbox's check or a radio's dot, which are `thumb-on` | Not paired by the kinds |

| Token | Kind | Full refresh | Partial refresh | Use |
| --- | --- | --- | --- | --- |
| `colors.background` | surface | `#FFFFFF` | `#FFFFFF` | The glass |
| `colors.text-primary` | text | `#000000` | `#000000` | Every word that must read |
| `colors.text-secondary` | text | `#555555` | `#000000` | Supporting words, timestamps |
| `colors.outline` | non-text | `#000000` | `#000000` | Control and card edges |
| `colors.divider` | non-text | `#555555` | `#000000` | The rule between rows |
| `colors.focus-ring` | non-text | `#000000` | `#000000` | The buttons' focus |
| `colors.surface-action` | fill | `#000000` | `#000000` | The action button |
| `colors.surface-chosen` | fill | `#000000` | `#000000` | A chosen row, chip or option — never focus |
| `colors.surface-pressed` | fill | `#000000` | `#000000` | The face of a control a finger holds, touch only, for the length of the press ([DESIGN → Motion → Press](../../../../DESIGN.md#press)) |
| `colors.surface-on` | fill | `#000000` | `#000000` | A toggle that is on, a slider's fill, a scroll indicator's thumb |
| `colors.text-on-fill` | on-fill | `#FFFFFF` | `#FFFFFF` | Words on any fill |
| `colors.band` | exempt | `#AAAAAA` | `#FFFFFF` | A light-dither fill on every refresh — the partial column is its solid value, which a fill never draws: a toggle's, segment's, slider's, checkbox's or radio's track, a chip's, card's or tonal button's fill, a progress bar's track, a scroll indicator's pieces, decoration, a disabled control's face |
| `colors.chrome` | exempt | `#F0F0F0` | `#F0F0F0` | The device's own surfaces, a sparse dither on every refresh: the status bar's ground and the footer tiles' faces — the staggered eighth's average in linear light; black words and glyphs on it only, each with the keyline. A greyscale refresh reads the code as white; paired with `colors.text-primary` in §2 |
| `colors.thumb` | exempt | `#000000` | `#000000` | A toggle's thumb on its off track, the light dither — 16 : 1 against the dither's average; paired with `colors.band` in §2 |
| `colors.thumb-on` | exempt | `#FFFFFF` | `#FFFFFF` | A toggle's thumb on its black, on track; paired with `colors.surface-on` |
| `colors.knob` | exempt | `#FFFFFF` | `#FFFFFF` | A range slider's knob bar on its black fill; paired with `colors.surface-on` |
| `colors.shadow-1` | exempt | `#F0F0F0` | `#F0F0F0` | Elevation 1's offset, the toast's: one black pixel in eight on every refresh — decoration, with no words or marks on it |
| `colors.shadow-2` | exempt | `#AAAAAA` | `#FFFFFF` | Elevation 2's offset, a bottom sheet's: the light dither on every refresh — the partial column is its solid value, which a fill never draws |
| `colors.shadow-3` | exempt | `#555555` | `#000000` | Elevation 3's offset, a dialog's: the dark dither on every refresh — the partial column is its solid value, which a fill never draws |
| `colors.keyline` | exempt | `#FFFFFF` | `#FFFFFF` | The white line round an offset's outer edge, and round every word and mark on a dither, `spacing.stroke.hairline` wide: invisible over white, an edge over a dither |
| `colors.badge` | fill | `#000000` | `#000000` | A count's box on a menu row: a figure, never a state; `text-on-fill` digits on it, 21 : 1 ([DESIGN → Exceptions → The count badge](../../../../DESIGN.md#the-count-badge)) |
| `colors.text-disabled` | exempt | `#F8F8F8` | `#F8F8F8` | Words, check, dot and glyph on a disabled control's light-dither face: the sparse dither of one black pixel in sixteen on every refresh — the value is the pattern's average, in linear light |
| `colors.text-disabled-page` | exempt | `#F0F0F0` | `#F0F0F0` | A disabled row's name and state word, a disabled slider's knob and value, a disabled mark's dot — on the white: one black pixel in eight on every refresh |

## 2. Contrast pairs

**Every pair holds its floor on both refreshes: 4.5 : 1 for words, 3 : 1 for a non-text part.**

| Foreground | Background | Floor | Full refresh | Partial refresh |
| --- | --- | --- | --- | --- |
| `colors.text-primary` | `colors.background` | 4.5 | 21.00 | 21.00 |
| `colors.text-secondary` | `colors.background` | 4.5 | 7.46 | 21.00 |
| `colors.outline` | `colors.background` | 3 | 21.00 | 21.00 |
| `colors.divider` | `colors.background` | 3 | 7.46 | 21.00 |
| `colors.focus-ring` | `colors.background` | 3 | 21.00 | 21.00 |
| `colors.thumb` | `colors.band` | 3 | 9.04 | 21.00 |
| `colors.text-primary` | `colors.chrome` | 4.5 | 18.43 | 18.43 |
| `colors.text-on-fill` | `colors.surface-action` | 4.5 | 21.00 | 21.00 |
| `colors.text-on-fill` | `colors.surface-chosen` | 4.5 | 21.00 | 21.00 |
| `colors.text-on-fill` | `colors.surface-pressed` | 4.5 | 21.00 | 21.00 |
| `colors.text-on-fill` | `colors.surface-on` | 4.5 | 21.00 | 21.00 |
| `colors.text-on-fill` | `colors.badge` | 4.5 | 21.00 | 21.00 |
| `colors.thumb-on` | `colors.surface-on` | 4.5 | 21.00 | 21.00 |
| `colors.knob` | `colors.surface-on` | 4.5 | 21.00 | 21.00 |

- **The ratios come from the levels' hex values** — each is an upper bound on the glass `[?]` (§3).
- **A grey fill draws as a dither, not as its value in the partial column** — level 1's pattern averages `#898989` and level
  2's `#E0E0E0` in linear light `[D]`. Black words on the light dither average 16 : 1; white words on the dark dither
  3.5 : 1, under the floor, so words sit only on the light dither, in black `[D]`.
- **`chrome`'s one pair is black words and glyphs on it** — 18.43 : 1 against the pattern's average, `#F0F0F0` `[D]`.
  On `band`, a darker ground, black is 16.06 : 1. A greyscale refresh reads `chrome` as white, so the words then stand
  at 21 : 1. The pair covers the status bar's words and glyphs and a footer tile's glyph, each with the keyline; no other
  role stands on `chrome`.
- **A footer tile's edge is not a 3 : 1 boundary** — `chrome` averages 1.14 : 1 against the white page, under `band`'s
  1.31 : 1. The black glyph (18.43 : 1), the ring when focused (21 : 1) and five tiles at fixed places identify it, so
  it takes no outline ([DESIGN → Exceptions → The global footer's tiles](../../../../DESIGN.md#the-global-footers-tiles))
  `[D]`. The status bar is no control, so its edge needs no ratio.
- **`thumb` pairs with `band` alone** — 9.04 : 1 against the solid level 2 and 16 : 1 against the dither's average `[D]`.
  A thumb never sits on the white glass, and the white `thumb-on` and `knob` sit on `surface-on` alone. Black words on a
  `band` face, such as a number pad's keys, are this pair.
- **An offset has no pair** — `shadow-1` to `shadow-3` carry no words and no state. Against white they average 1.14, 1.31
  and 3.5 : 1; over the light dither level 2 is its ground's own pattern (1.00 : 1) and the eighth 1.16 : 1, which the
  keyline answers. A raised surface's boundary is its `spacing.stroke.strong` outline, black on white, 21 : 1 `[D]`.
- **A dithered track's edge is not a 3 : 1 boundary** — the light dither is 1.3 : 1 against the white glass. The black
  thumb, the black fill with its white knob, the black chosen item, the ring when focused, and the state or value in
  words identify a toggle, a segment or a slider `[D]`.
- **`text-secondary` on a fill has no pair** — it is 2.82 : 1 on black; words on a fill are `text-on-fill`.
- **A disabled control's words are never filed as a pair**, so the design check does not read them — WCAG 1.4.3 excuses
  an inactive component, and the person's brief is that it looks inert ("disabled elements are exempted from
  accessibility contrast").
  - `text-disabled` on the light-dither face is 1.23 : 1, `text-disabled-page` on white 1.14 : 1, and the face against
    white 1.31 : 1 `[D]`.
  - Legibility on the glass holds them, seen on a V1.0 and a V2.0 `[SEEN]`, with the reason in solid `caption`,
    `text-secondary`.
- **A checkbox's check and a radio's dot are `thumb-on` on `surface-on`**, 21 : 1. An off box has no black part, so it
  keeps a `spacing.stroke.default` `outline` edge, 21 : 1, and does not rest on the dither's 1.3 : 1.

## 3. Open items

**Each item below is unchecked or unmeasured, with what unblocks it.**

| Item | Status | Unblocked by |
| --- | --- | --- |
| No script compares DESIGN.md's front matter with §1's and §2's tables, so they are kept in step by hand | Open | A change to a colour role |
| The glass's real white and black, against the levels' 21 : 1 ([DESIGN → Open items](../../../../DESIGN.md#open-items)) `[?]` | Open | A reading with a light meter on a V1.0 and a V2.0 board |
