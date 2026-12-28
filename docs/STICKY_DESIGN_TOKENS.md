# FolloUp — Design Tokens

How the firmware implements [DESIGN.md](../DESIGN.md) on the reTerminal Sticky's e-paper glass: the greys at the
panel's two bit depths and the proof that every colour pair holds on both refreshes, the fonts and how they are
compiled, the token header and its names, the refresh policy and feedback in code, and the checks that keep code and
design in step. For anyone building or reviewing a screen or a component on the device, and for the agents that do.

**Source of truth.** The design — every value, rule and reason — is [DESIGN.md](../DESIGN.md), cited by heading path
(DESIGN → Colors → Roles); its front matter holds the values, and this doc's tables restate them for the design check.
The panel, its refresh modes and their costs are [STICKY_HARDWARE_SPECS](STICKY_HARDWARE_SPECS.md), cited `[HW]`; the
widgets' sizes come from the agent deck's UI kit, cited `[DECK]` (§9). The
symbols are the firmware's token header (§6). Where this doc and the code disagree, find which is intended and fix the
other; how a screen looks on the glass beats both.

**Related.** [STICKY_HARDWARE_SPECS](STICKY_HARDWARE_SPECS.md) — the panel (§2, §4.5), sleep (§6), the buzzer (§4.2).
Steps — bring-up, display work, the pin check: the `sticky-hardware` skill
([.agents/skills/sticky-hardware/SKILL.md](../.agents/skills/sticky-hardware/SKILL.md)).

**Stability.** Code cites this doc as `STICKY_DESIGN_TOKENS §n` for how the code does something, and DESIGN.md by
heading path for why. Do not renumber; add new material under the next free number.

| Tag | Meaning |
| --- | --- |
| `[HW]` | From STICKY_HARDWARE_SPECS |
| `[DECK]` | Read from the agent deck's widget source (a separate repository, §9) by the author on 2026-11-20 — an author's measure that a reader of this repo cannot open; a number is the deck's px, ported by its ratio |
| `[D]` | Derived: calculated from the cited values |
| `[SEEN]` | Seen on the glass by the person, on a V1.0 or V2.0 board running this repo's firmware |
| `[HOST]` | Measured on the computer, not the glass: LVGL's software renderer drawing the real widgets in the real Bitcount fonts at 480 × 800, thresholded at half, as ink to ink of sample words (a descender counts), on 2026-11-21 over 463f7f5 with the working tree, one run |
| `[?]` | Unverified — tracked in §8 |

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [Rules](#1-rules) | The code's side of DESIGN.md's rules: which value, which refresh, which check |
| 2 | [Colour](#2-colour) | The levels in the framebuffer; each role's kind and its value on both refreshes; the contrast proof |
| 3 | [Type](#3-type) | Bitcount Single at one bit, the scale's primitives, the roles, line boxes, glyph ranges |
| 4 | [Space, strokes and shapes](#4-space-strokes-and-shapes) | The scales as code values; the dither; the hard offset and its elevation levels; the menu row, the count badge, the keyline and the hard edge |
| 5 | [Refresh and feedback](#5-refresh-and-feedback) | The refresh policy, the partial counter and its typing-only mode, the rate limits, the buzzer tick |
| 6 | [The token header](#6-the-token-header) | Where the header lives, how a token's name becomes a symbol |
| 7 | [Enforcement](#7-enforcement) | The design check on this doc, Google's linter on DESIGN.md, what is checked by hand |
| 8 | [Open items](#8-open-items) | What is still unverified, and what settles it |
| 9 | [The ring outside and the ported widgets](#9-the-ring-outside-and-the-ported-widgets) | What the agent deck is and where its source lives; the one focus ring and the editing ring, a segment's ring in its track, every ported widget's sizes against the deck's |
| 10 | [Paging and the swipe](#10-paging-and-the-swipe) | How a list view, a section view, a text view and a horizontal pager turn a page: the pages, the swipe's thresholds and window, the lift, the ends and who owns a drag |
| 11 | [The keyboard](#11-the-keyboard) | The pages and keys, the key-by-key walk, how a press types, the typing-only partial count, and what the field component will take over |
| 12 | [The select sheet](#12-the-select-sheet) | The bottom sheet a dropdown opens: its height, how many rows a page, and the overlay that takes and gives back focus |
| 13 | [The follow-up glyphs and the timeline](#13-the-follow-up-glyphs-and-the-timeline) | The glyph boxes Follow-ups and the Sticky add, the record line's centring, the timeline's pages and the actions sheet in code |

---

## 1. Rules

### Do

1. **Take every value from the token header, by role** — `kColorTextPrimary`, never `0x00` or a level number (§6).
2. **Draw every frame as if a partial refresh will show it** — the roles' partial-refresh values in §2.1 are how the
   glass looks most of the time.
3. **Compile every glyph a partial refresh draws at one bit a pixel** (§3).
4. **Count partial refreshes and draw the update after twenty as a full one** (§5).
5. **Fire the buzzer tick from the input handler, before the refresh is queued** (§5).
6. **Change DESIGN.md's front matter and this doc's tables in the same change**, then the header (§7).

### Never

- **Paint `scale.primary.1` or `scale.primary.2` solid on a UI element** — fill it with `ui::Fill`, the dither (§4);
  the solid greys are for images drawn with a greyscale refresh (DESIGN → Colors → The four levels).
- **Animate** — no timer drives a redraw faster than §5's limits.
- **Draw a stroke under 2 px, a weight under 600 except `body` at 400, or words under `caption`, 26 px.** A lighter weight breaks up at
  one bit a pixel; `body`'s 3 px strokes keep its gaps open (§3).
- **Use a value the header does not have** — decide it in DESIGN.md first.

## 2. Colour

### 2.1 Roles

The panel stores two bits a pixel for a greyscale full refresh, levels 0 to 3; a partial or mono full refresh keeps
one, and a level under 2 becomes black, 2 or more white `[HW]`. The tables below restate DESIGN.md's colours with
their value on each refresh — the design check reads them (§7).

| Token | Full refresh | Partial refresh | Use |
| --- | --- | --- | --- |
| `colors.scale.primary.0` | `#000000` | `#000000` | Level 0 |
| `colors.scale.primary.1` | `#555555` | `#000000` | Level 1 |
| `colors.scale.primary.2` | `#AAAAAA` | `#FFFFFF` | Level 2 |
| `colors.scale.primary.3` | `#FFFFFF` | `#FFFFFF` | Level 3 |
| `colors.scale.sparse.sixteenth` | `#F8F8F8` | `#F8F8F8` | One black pixel in sixteen, as a dither on every refresh — no panel level; the words on a disabled control's face (§4) |
| `colors.scale.sparse.eighth` | `#F0F0F0` | `#F0F0F0` | One black pixel in eight — a disabled row's name on the white page, and elevation 1's offset (§4) |
| `colors.scale.sparse.eighth-diamond` | `#F0F0F0` | `#F0F0F0` | One black pixel in eight, staggered — every other dot of the light dither's lattice in a checker; the eighth's average with no ruling; the chrome's fill (§4.6) |

| Kind | Means | Paired in §2.2 |
| --- | --- | --- |
| surface | A background words are painted on | As the background for every text and non-text role |
| text | Words, or an icon that carries meaning | On every surface, floor 4.5 |
| non-text | Edges, dividers, the focus ring | On every surface, floor 3 |
| fill | A solid background for a control or a state | As the background for every on-fill role |
| on-fill | Words on a fill | On every fill, floor 4.5 |
| exempt | Decoration, a disabled control's face and its words — never an edge, never the only sign of a state — and a mark that sits on one surface only, paired by hand in §2.2 with that surface: `thumb` on `band`, `thumb-on` and `knob` on `surface-on`, and a checkbox's check or a radio's dot, which are `thumb-on` | Not paired by the kinds |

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
| `colors.surface-pressed` | fill | `#000000` | `#000000` | The face of a control a finger holds, touch only, for the length of the press (§5) |
| `colors.surface-on` | fill | `#000000` | `#000000` | A toggle that is on, a slider's fill, a scroll indicator's thumb |
| `colors.text-on-fill` | on-fill | `#FFFFFF` | `#FFFFFF` | Words on any fill |
| `colors.band` | exempt | `#AAAAAA` | `#FFFFFF` | A light-dither fill on every refresh (§4) — the partial column is its solid value, which a fill never draws: a toggle's, segment's, slider's, checkbox's or radio's track, a chip's, card's or tonal button's fill, a progress bar's track, a scroll indicator's pieces, decoration, a disabled control's face |
| `colors.chrome` | exempt | `#F0F0F0` | `#F0F0F0` | The device's own surfaces, a sparse dither on every refresh (§4.6): the status bar's ground and the footer tiles' faces — the staggered eighth's average in linear light; black words and glyphs on it only, each with the keyline. A greyscale refresh reads the code as white (§4.6); paired with `colors.text-primary` in §2.2 |
| `colors.thumb` | exempt | `#000000` | `#000000` | A toggle's thumb on its off track, the light dither — 16 : 1 against the dither's average; paired with `colors.band` in §2.2 |
| `colors.thumb-on` | exempt | `#FFFFFF` | `#FFFFFF` | A toggle's thumb on its black, on track; paired with `colors.surface-on` |
| `colors.knob` | exempt | `#FFFFFF` | `#FFFFFF` | A range slider's knob bar on its black fill; paired with `colors.surface-on` |
| `colors.shadow-1` | exempt | `#F0F0F0` | `#F0F0F0` | Elevation 1's offset, a raised surface's: one black pixel in eight on every refresh (§4.1) — decoration, with no words or marks on it; no surface uses it yet |
| `colors.shadow-2` | exempt | `#AAAAAA` | `#FFFFFF` | Elevation 2's offset, a bottom sheet's: the light dither on every refresh — the partial column is its solid value, which a fill never draws |
| `colors.shadow-3` | exempt | `#555555` | `#000000` | Elevation 3's offset, a dialog's: the dark dither on every refresh — the partial column is its solid value, which a fill never draws |
| `colors.keyline` | exempt | `#FFFFFF` | `#FFFFFF` | The white line round an offset's outer edge, and round every word and mark on a dither, `spacing.stroke.hairline` wide: invisible over white, an edge over a dither (§4.1) |
| `colors.badge` | fill | `#000000` | `#000000` | A count's box on a menu row: a figure, never a state; `text-on-fill` digits on it, 21 : 1 (DESIGN → Exceptions → The count badge) |
| `colors.text-disabled` | exempt | `#F8F8F8` | `#F8F8F8` | Words, check, dot and glyph on a disabled control's light-dither face: the sparse dither of one black pixel in sixteen on every refresh (§4) — the value is the pattern's average, in linear light |
| `colors.text-disabled-page` | exempt | `#F0F0F0` | `#F0F0F0` | A disabled row's name and state word, a disabled slider's knob and value, a disabled mark's dot — on the white: one black pixel in eight on every refresh |

### 2.2 Contrast pairs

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

- **The ratios are the levels', computed from their hex values** — the glass's own white and black sit closer, so each
  ratio is an upper bound on the device `[?]`.
- **A grey fill draws as a dither, not the partial-refresh column** — the tables give the solid value a text or line
  role draws; a fill of level 1 or 2 is its pattern (§4), averaging `#898989` and `#E0E0E0` in linear light `[D]`.
  Black words on the light dither average 16 : 1; white words on the dark dither 3.5 : 1, under the floor — so words
  sit only on the light dither, in black (DESIGN → Elevation & Depth → Dither) `[D]`.
- **The chrome's pair is on its own surface, `chrome`** — black on the staggered eighth's average, `#F0F0F0`, is 18.43 : 1 against the pattern in linear
  light `[D]` (16.06 : 1 on `band`, so a paler ground only raises it). It holds on both refreshes by the table's convention, the pattern's average.
  A greyscale refresh reads the code as white (§4.6), but the words stand on the glass's own white, 21 : 1. It is the one pair that stands for the status bar's words
  and glyphs and a footer tile's glyph, each of which also carries the keyline (§4.3). No other role is paired with it: nothing else stands on the chrome.
- **A tile's own edge is not a 3 : 1 boundary either** — the chrome averages 1.14 : 1 against the white page, under 1.31 : 1 for `band`'s track.
  What identifies a footer tile is its black glyph (18.43 : 1 on the face), the ring when focused (21 : 1) and five tiles at fixed places in a row. It therefore takes a
  track's exception, with no outline (DESIGN → Exceptions → The global footer's tiles) `[D]`. The bar is no control; its edge needs no ratio.
- **The thumb's pair is on its own surface, `band`** — full refresh 9.04 : 1 against the solid level 2, partial 21 : 1
  against white, and 16 : 1 against the dither's average `[D]`; it never sits on the white glass, so no pair is filed
  there. The same for the white thumb and the knob, which sit on `surface-on` alone.
- **An offset is decoration and exempt** — `shadow-1`, `shadow-2` and `shadow-3` carry no words and no state, so no pair is filed
  for them, as for `band`. Their averages in linear light against the white page are 1.14 : 1, 1.31 : 1 and 3.5 : 1; level 2
  over the light dither is the same pattern as its ground (1.00 : 1) and the eighth over it 1.16 : 1, which is what the keyline
  is for. A raised surface's boundary is its `spacing.stroke.strong` outline, black on white, the table's 21 : 1 pair `[D]`.
- **A track's own edge is not a 3 : 1 boundary** — the light dither averages 0.75 white in linear light, 1.3 : 1
  against the white glass, so what identifies a toggle, a segment or a slider is a part that is: the black thumb
  (16 : 1 on the dither), the black fill and its white knob, the black chosen item, the ring when focused, and the
  state or the value in words `[D]`.
- **`colors.text-secondary` on a fill has no pair** — 2.82 : 1 on black; words on a fill are `colors.text-on-fill`.
- **A disabled control's words have no pair, by exemption** — WCAG 1.4.3 excuses an inactive component, and the person's
  brief is that it should look inert ("disabled elements are exempted from accessibility contrast"). The ratios are the
  patterns' averages in linear light `[D]`: `colors.text-disabled` (fifteen white in sixteen) on the light-dither face
  (three in four) is 1.23 : 1; `colors.text-disabled-page` (seven in eight) on white is 1.14 : 1; the face against white
  1.31 : 1. They are held by nothing but legibility on the glass, which they have on a V1.0 and a V2.0 `[SEEN]`, and by
  the reason in solid `caption`, `text-secondary` — a pair under the floor is never filed in the pairs table, so the design check does not read it.
- **A checkbox's check and a radio's dot are `colors.thumb-on` on `colors.surface-on`** — the table's pair, 21 : 1; an
  off box has no black part, so it keeps a `spacing.stroke.default` `colors.outline` edge, 21 : 1 on the glass, rather
  than rely on the dither alone, 1.3 : 1.

## 3. Type

- **The face is Bitcount Single**, a pixel font, at weights 600 and 700, and 400 at 26 and 30 px alone. The Regular, SemiBold and Bold are
  the upright instances of its variable font, Version 1.001 (`wght` 400, 600 and 700, `ELXP` 0, `ELSH` 0, `slnt` 0, `CRSV` 0).
  They come from petrvanblokland/TYPETR-Bitcount, cut with fontTools' instancer and under the SIL Open Font License
  (`components/ui/fonts/bitcount/OFL.txt`). The Regular is for `scale-30-regular` and `scale-26-regular`.
  The lighter weight's ink is shorter, so it compiles to a shorter line, on the same cells. The table gives each file's.

| File | `wght` | `line_height`, `base_line` at 30 px | at 26 px |
| --- | --- | --- | --- |
| `BitcountSingle-Regular.ttf` | 400 | 27, 6 | 24, 6 |
| `BitcountSingle-SemiBold.ttf` | 600 | 29, 7 | 26, 6 |
| `BitcountSingle-Bold.ttf` | 700 | 29, 7 | 26, 6 |

- **"p" and "q" go one cell deeper than the typeface draws them** (the person, 2026-12-25; DESIGN.md → Typography → Face).
  Bitcount's "p", "q", "g", "y" and "j" all end one cell under the baseline, and on a thin "p" that stub read as a backwards "a". `deepen_descenders.py`
  (`components/ui/fonts/bitcount/`, run by `make_fonts.sh` before `lv_font_conv`, needing fontTools) writes copies of the three TTFs with one more
  `px` cell under the stem of "p", at (0, −200), and of "q", at (400, −200), on the font's 100-unit grid; the three source TTFs are not touched. "p" and "q" then end one
  cell under "g", "y" and "j": 3 px at 26 and 30 px, 4 at 40, 5 at 50 and 6 at 60 `[HOST]`. `lv_font_conv` takes a font's `line_height` and `base_line` from
  its deepest glyph. So every size's grow by how far "p" and "q" now end under the next deepest glyph, and the ascent stays (this section's table). That
  growth is 2 px at 600 and 700 26 px, 3 at 30 and 8 at 80, and 3 for the 400s. At 40 to 80 px
  the 700's `line_height`, `base_line` are 38, 9 · 49, 12 · 58, 14 · 67, 16 · 79, 19 (the 600's 38, 9 · 47, 11 · 56, 13 · 68, 16 · 76, 18). The roles' line pitches are
  unchanged, and none is now under its font's height (`line_floor_lvgl_test.cpp`). The figures' 100 to 160 px fonts hold digits only and have no deeper letters.
  `FitLineBox` centres the font's box in the role's line, so a word stands higher by half of that growth: 1 px in `label`, `caption`, `title` and `body`, 2 in
  `headline` and `display`, 3 in `hero` (`ui::WordLift`, read from the glyph descriptors). A list row's words, the menu rows' and the network rows', are seated back
  by that much (`ui::SeatWord`), so a count badge or a glyph beside them keeps its centre, by ink, with no exception of its own; what is placed by a word's ink
  elsewhere follows the word. A timeline row is 81 px on a 93 pitch, its ink to the descenders 29.

- **Every size is compiled at one bit a pixel** by `lv_font_conv` 1.5.3 (`components/ui/fonts/bitcount/make_fonts.sh`),
  so a stroke is solid black on every refresh; no font engine runs on the device.
- **Bitcount draws on a 100-unit cell, a tenth of the em, so every size is a multiple of 10 px but the smallest, 26** — each cell then
  falls on whole panel pixels, 3 px at 30 px and 6 px at 60 px. A size between draws its cells unevenly. At 26 px a cell is 2.6 px, so
  the cells fall 2 and 3 px wide and a digit or a letter reads a little ragged at one to one. 26 px is agent-jam-sticky's smallest, taken
  here on the person's yes to mock 6 (2026-12-01). 26 px is the floor for a word on a V1.0, and no role is set smaller. Weight widens each cell's
  square by 20 units at 600 and 30 at 700, so the two weights look alike below about 50 px `[D]`. A character is 16 px at 26 px, 18 at 30.
- **The scale is the primitives, `typography.scale-<size>-<semibold|bold>`, and `typography.scale-30-regular` and `scale-26-regular`.**
  The sizes are 26, 30, 40, 50, 60, 70 and 80 px with every character the strings use, and 100, 120 and 160 px with figures only. Each comes at
  both weights, with a line pitch of 1.2 em to 40 px and then tapering — 56 px at 50, 64 at 60, 72 at 70 and 80 at 80. Each
  step is on the 4 px grid and never under the compiled font's own `line_height` (a pitch under it would be clamped to it, since
  `LineSpace` stops at 0). The figures' pitch is the height of their digits, a font box rounded up to 4 px: 68 at 100, 80 at 120 and
  108 at 160 (one line only, so no leading is seen). They are `kTypographyScale30Semibold` and its
  siblings in `design_tokens.h`. The 400s are `kTypographyScale30Regular` and `kTypographyScale26Regular`, with the same glyph range as the
  other sizes (`bitcount_400_30.c`, `bitcount_400_26.c`). The 20 px fonts and tokens are gone: nothing draws under 26.
- **A role is one primitive:**
  - `hero` `scale-60-bold`, `display` `scale-50-bold` and `headline` `scale-40-bold`.
  - `body` `scale-30-regular` on a 40 px line, and `label` `scale-30-bold`.
  - `caption` `scale-26-semibold`, and `caption-strong` `scale-26-bold`, the status bar's clock and percentage (`ui::Type::kCaptionStrong`).
  - `title` `scale-30-semibold` is `ui::Type::kTitle`, which the Sticky sets for a card's words on a 36 px line.
  - `caption-regular` `scale-26-regular` is in the header and the font table but not in `ui::Type`, since no FolloUp screen sets it yet. A screen
    that sets it adds its entry.

  In the header, `kTypographyBody` is
  `kTypographyScale30Regular`'s size and weight on a 40 px line. Google's linter allows no group under `typography`, so DESIGN.md
  writes each role's values out with its primitive named beside it.
  A Wi-Fi network's name and the status band's news are `caption`, and a choice card's name is `label`.
  Every option of a select sheet is `label`. The chosen one is told apart by its inversion and its check.
  `caption-loose` is `caption`'s primitive on a 40 px line (`kTypographyCaptionLoose`), a text view's: 1.5 em of 26 px is 39, which the
  4 px grid rounds to 40.
- **A role's line height is its line pitch** — 64, 56, 48, 40, 36 and 32 px, and 40 for `caption-loose`. Both `ui::NewLabel` and the
  screen's style set LVGL's line space to the pitch less the compiled font's height, so the lines of a block step by the pitch.
  A single line is the compiled font's height, about 1 em. That is 26 px for `caption` at 26 px and 29 for `label` at 30
  (`line_height` 29, `base_line` 7). It is 27 for `body` at 30 (`line_height` 27, `base_line` 6) and 58 at 60. A block of n lines is
  n − 1 pitches and one font height `[D]`. A widget's name over a detail is made whole line boxes instead (§9). A free label stays
  the font's height.
- **The glyph ranges** are ASCII and · ° × – — ’ • … at 26 to 80 px, and the space, the hyphen, the figures and the colon at
  100 px and up. The 100 px range is `make_fonts.sh`'s `FIGURE_RANGE`, `0x20,0x2D,0x30-0x3A`.
  The hyphen is the lock screen's "--" before a time is set, `lock-clock` at 160 px.
  Bitcount has no arrows, so no string uses one. What a character outside them draws on the glass is
  open (§8).
- **Every character is 0.6 em wide** — the face is monospaced — so changing figures keep their width without a
  tabular setting, and `body` fits 24 characters across `spacing.content` `[D]`.
- **No letter spacing** — it would break the cells off the pixel grid.

## 4. Space, strokes and shapes

- **Every spacing, stroke and radius is a whole number of panel pixels**, as DESIGN.md's front matter gives it — no
  scaling at run time.
- **`spacing.target`, 64 px, is a hit area**: a control drawn smaller pads its touch box to it.
- **The gaps are role tokens, each a step of the scale.** The header has `kSpacingPairSm` 8, `kSpacingPairMd` 16, `kSpacingPairLg` 24, `kSpacingPairXl` 32 (unused now: the dialog's title took `kSpacingPairMd`),
  `kSpacingItem` 16, `kSpacingGroup` 24, `kSpacingSection` 48, `kSpacingEdge` 24 and `kSpacingPort` 16, the earlier firmware's side margin, an alias of `kSpacingMd` (DESIGN → Layout → Spacing;
  Exceptions → The port's side margin). A screen takes its side margin, a gap, a rule, a title's place, a card's surface and an empty block from `widgets/layout.h` and `ui::NewRule`, never from its own
  style calls (DESIGN → Components → The kit → Layout pieces).
  A pair's gap is the gap between the two texts' own boxes, the font's height with no leading. The screen audit takes off
  the upper text's cell under the baseline that only "p" and "q" use (`ui::PqCell`, this section's pair-gap bullet below), so a word with neither keeps the gap
  it shows. `detail::Glue` does not take that cell off. The line boxes of `ui::NewLabel`
  and `detail::Words` hide it. The leading a line box adds below the upper text and above the lower is taken back as a negative
  margin (`widgets::detail::Glue`, `internal/glue.h`), so the column's `pad_row` is the gap `[D]`.
  A section heading's `pad_top` is the section less the parent's own `pad_row`, so the two add up to 48 whatever the parent sets.
  The page's first heading, with nothing above it, keeps `spacing.lg`.
### 4.1 The dithers

- **A grey fill is a dither** — `ui::Fill(level)` gives levels 1 and 2 their fill codes (`FillCode`, in
  `glass_rules.h`, with `OneBitWhite`, the pattern each draws; `tests/host` checks both) in LVGL's L8 frame,
  `lvgl_display::kDitherDark` (`0x56`) and `kDitherLight` (`0xAB`), one step above the plain greys, and the one-bit
  packing (`PackMono`) draws them as fixed patterns locked to the panel's pixel grid: level 1 one white pixel in four,
  level 2 three in four. Every refresh keeps them; a greyscale refresh reads the codes as the true greys. Text and
  lines take `ui::Level`, so their greys threshold to solid black or white; an anti-aliased edge pixel thresholds
  too, unless its blend lands exactly on a code, when it draws as the dither — rare, and why words sit only on the
  light dither. Both patterns read as distinct greys, and alike, on both boards `[SEEN]`.
- **Two sparse dithers are the one text drawn as a pattern** — a disabled control's words (DESIGN → Components → States →
  Disabled). `ui::Fill` gives levels 4 and 5 of the token header (`kColorTextDisabled`, `kColorTextDisabledPage`) their codes,
  `kDitherSixteenth` (`0xC1`) and `kDitherEighth` (`0xC2`), and `OneBitWhite` takes the pixel's column and row on the
  panel, not their parity: the sixteenth is black at every fourth column on every fourth row (one pixel in sixteen), the
  eighth at every fourth column on every second row (one in eight), each black pixel one of the light dither's — so
  words on the face are the face with its dots taken out, and the pattern never moves with what is drawn over it.
  The codes sit in the top quarter of the grey range, mid-band, so a greyscale refresh reads both as white (images only,
  where no disabled control stands) and an anti-aliased edge rarely lands on one. The one-bit font draws every stroke
  pixel as the text colour, so a glyph keeps the pattern with no grey edge; `tests/host/disabled_words_lvgl_test.cpp` renders
  `label` and `caption` in the real Bitcount fonts, and the A1 check and speaker-off marks recoloured, on LVGL's L8 frame
  and checks that the only values are the ground's and the code, and the code is on exactly the mark's ink `[HOST]`.
  All of it is legible on both boards `[SEEN]`.
- **A raised surface's offset is its own shape, `spacing.overlay-offset`, 6 px, away — in the dither of its elevation level,
  with a white keyline round it** — drawn by `ui::AddOffset` (`components/ui/ui.cpp`) before the box, which covers all of it
  but the exposed edge: a hard offset, never a blur or solid black. `kLevels[]` there is the one table of the scale
  (`design_tokens.h`'s `kElevation0` to `kElevation3`): level 0 none; 1 the eighth (`kColorShadow1`, `kDitherEighth`); 2 the light
  dither (`kColorShadow2`, `kDitherLight`); 3 the dark dither (`kColorShadow3`, `kDitherDark`). The keyline is a white rectangle one
  `kSpacingStrokeHairline` larger on every side, drawn under the offset with its radius grown by the same, so a white line rings
  its outer side; the reach, offset and keyline together, is 8 px, which the box's parents let out (`ui::LetRingOut` allows 10 px, the 6 px editing ring's
  reach beside the 8 px of the ring and the offset here).
  The side is the surface's: down and to the right for a floating box (the dialog, `OffsetSide::kBottomRight`), up from the top
  for a sheet that hangs off the glass's bottom and sides (`OffsetSide::kTop`). Each level draws its own pattern at the
  panel's pixel grid, which every one-bit refresh keeps; `tests/host/elevation_lvgl_test.cpp` renders each level on LVGL and
  reads the band, the keyline over a black ground and the untouched box `[HOST]`. Each reads on both boards `[SEEN]`.
### 4.2 Rows, buttons and pages

- **A list row's padding is two values** — `spacing.sm` above and below, `spacing.md` either side; DESIGN.md's
  front matter carries the vertical one, since a component takes one padding token. Its title and supporting line
  are one line each on their line boxes (§9), 36 px of `label` and 24 of `caption`, so 8 + 36 + 24 + 8 = 76 px, centred in the 80 px row `[D]`.
  Rows are `spacing.md` apart with no rule between: a ring reaches 8 px, so a rule in a 16 px gap would touch it.
- **The ring is outside every control (§9)**, so a button's label has the whole box: a half button `(432 − 16) / 2` =
  208 px wide, 16 px from its neighbour, keeps 202 px inside its 3 px edge for 10 characters of `label` at 18 px a
  character, 180 px; a full-width button keeps 426 px inside its edge for 22 characters, 396 px, 15 px clear a side; a footer button `(432 − 2 × 16) / 3` = 133 px keeps 127 px for 6 characters, 108 px `[D]` (DESIGN →
  Voice & Content Strategy → Labels and states). **The padding is `spacing.md` a side**, which leaves 170 px in the half
  button (208 − 2 × 3 − 2 × 16) and 95 px in the footer button, less than the words. The label is as wide as its words and
  centred, so it sits over the padding and is clipped by nothing — LVGL clips a child to its parent's whole box, not its
  padded content — and never reaches the edge: 11 px from the half button's 3 px edge, and 9 to 10 px from the footer
  button's (127 − 108 = 19, shared by the two sides in whole pixels) `[D]`. A longer label would reach the edge, which is
  why a button's name is shortened, never cut off (the citation above).
- **A menu row is 60 px on the earlier firmware's 72 px pitch** (`kSpacingListRowCompact`, with `kSpacingStepGap` between rows). Its `headline`
  title's 48 px line box is 4 px taller than the 44 px the row's padding leaves, centred, so the words stand where the old's did. The
  `row-divider` is painted by the list's own draw before its rows, `kSpacingStrokeHairline` high in the middle of each gap, 5 px from each
  row. So it lies in the 4 to 8 px band a focused row's ring covers. The ring's strokes are solid over it and the 4 px inside the ring are white
  `[HOST]`. The first row stands `kSpacingMd` under the tracker or the banner. The list pads `kSpacingXs` a side, so each row is 440 wide, and the row
  pads `kSpacingStepGap`, so its words stay at x 32 and its badge at 447.
- **A count badge's digits are centred by their ink** (`ui::TextInk`, from the font's glyph descriptors, not a measured literal). A digit is
  13 × 18 px of ink in `caption`'s 32 px line. The odd ink in an even box stands half a pixel off the middle at best, the extra pixel on
  the left. So the ink is 10, 9, 7 and 7 px from the box's edges, at rest and focused (§4.4).
- **A page's rows, with a footer: eight 64 px one-line rows (8 × 80 − 16 = 624), six two-line rows of 80 (6 × 96 − 16 =
  560); without one, seven (7 × 96 − 16 = 656)** — the footer is `spacing.footer` 96 `[D]`.

### 4.3 The keyline and the hard edge

- **Every word and mark on the light dither carries the keyline, drawn by `ui::AddKeyline`** (`components/ui/keyline.cpp`). In
  `LV_EVENT_DRAW_MAIN_BEGIN` of the label or the A1 mark, before its own draw, it draws the same text or mask 24 times in `kColorKeyline`
  at every offset from −2 to +2 but the ink's own. It widens the object's ext draw size by `kSpacingStrokeHairline`, so no extra object is
  made. It reads the ground each time it draws. The ground is the nearest object from its `face` argument up with an opaque fill — a background, or
  an A1 shape's recolour. It draws only when that is the `band` fill or the `chrome` fill (`OnBand` takes both: the status bar's and a footer tile's ground) and neither the face nor the object is disabled. So a chosen segment
  item's black pill and a disabled control (its words are the sparse dither's) take none, with no code of the caller's. A label that clips
  (`LV_LABEL_LONG_MODE_CLIP`) draws only the ink inside its box, and each keyline copy is clipped to the box moved with it, so the ring is the
  silhouette of the ink drawn. LVGL 9.6's `text_outline_stroke` is vector-only and anti-aliased, which a one-bit face cannot use. Callers: the
  button's word and glyph, the icon button, the toggle icon button, the chip, the segment's items, the choice card, the radio row, the keyboard's
  character keys, the status bar and the banner. The test `tests/host/keyline_lvgl_test.cpp` renders them on LVGL's L8 frame and finds no ink pixel
  with the dither's code within 2 px of it, the ink equal to the mark's own bits, and no keyline on a black pill, a black or white button or
  a disabled face `[HOST]`. It finds the same on the chrome's code — the status bar's words and glyphs and a footer tile's glyph — which fails if `OnBand` drops the chrome
  ground. The test `tests/host/home_lvgl_test.cpp` finds the same on the status bar, the banner and the five tiles, reading the frame's own codes since the greyscale reading takes the chrome for white.
- **A shape whose edge meets a dither inside it is a one-bit mask, never anti-aliased** — `widgets::detail::MakeHardShape`
  (`internal/hard_shape.cpp`) builds an A1 image of the shape, recoloured, which the object owns and frees on delete: LVGL blends an
  anti-aliased rounded fill's edge pixel with its neighbour, and where that neighbour is a dither the blend can land as white, a 1 to 2 px
  halo round the edge. The banner's shape and its disc are two such masks, tested in whole numbers by doubled coordinates, so no pixel waits on
  a rounding. The test `home_lvgl_test` finds no pixel off the dither between the disc and the words, and nothing outside the shape but white, on both
  refreshes `[HOST]`.

### 4.4 The focused menu row, the badge's digits and the status bar's gaps

- **A count badge's digits are centred by their ink** (`ui::TextInk`, from the font's glyph descriptors, not a measured literal). A digit is
  13 × 18 px of ink in `caption`'s 32 px line (26 px: advance 16, left bearing 0, right bearing 3, ink 17 above the baseline and 1 below it).
  So the label is not clipped to its box. In a box of even width the ink's odd width stands half a pixel off the middle at best, the extra
  pixel on the left. The ink stands 7 px from the box's top and bottom for every count and left and right within a pixel (18 and 17 for "3" and "5" in
  their 48 px box, 10 and 9 for "12", "99" and "128"). Both are held at rest and on a focused row by the test `[HOST]`. The badge is a pill (§4.5). The focused badge has a 2 px border (`stroke.hairline`, the badge's black).
  LVGL lays a child out inside its parent's border, so the digits would stand 2 px right and down. The label's focused state moves them
  back by the border (`translate` −2, −2), which is the fix of mock 6's first pass.
- **A focused menu row is black** (`menu_list.cpp`; DESIGN → Exceptions → The menu row's focus fill): `surface-chosen` and `text-on-fill` on
  `LV_STATE_FOCUS_KEY`, the same state as the ring, so a touch drops both. The row mirrors that state onto its badge and the badge's label
  (`SetCountBadgeFocused`) because LVGL does not carry a state to a child. The host test counts, for rows 0, 2 and 4 of P1 and N, that
  every pixel of the row clear of its words and badge is black focused and white at rest. It also finds that the words are white, that the ring stands 4 px
  out with white between it and the fill, and that a touch's `LV_STATE_FOCUSED` draws nothing `[HOST]`.
- **The status bar's words are `caption-strong`** (`bitcount_700_26`, 26 px bold on a 32 px line), the bold the earlier firmware drew them in.
  The bar measures the percentage's advance and ink in that font, so the bold's wider strokes move no gap.
- **The status bar's right group is 12 px ink to ink in every state**, the six battery levels charging or not, with the star and without
  (`TestBarGaps`). Each battery is cut 1:1 from the earlier firmware's 44 px art on the rows of one shared crop and trimmed to its own
  columns — the charging glyph is 41 px wide where the others are 42, the one pixel that read 13. The bar places every glyph by its
  ink `[HOST]`.
- **The status bar's power mark is one more glyph at the group's left** — `glyph_status_power`, 24 × 26, the earlier firmware's `power.png` cut by
  `make_marks.py` as the star is (the 32 px status art box, ink at 16 of 255, trimmed). `DeviceStatus.powering_off` shows it, ink to ink `step-gap` from
  the leftmost glyph and centred on the bar by its ink; no token, no stop. `TestPowerMark` holds its size, its place, that it is absent when the flag is off, and
  that the mark's box and keyline are the only pixels that change `[HOST]`. Its frame matches the approved mock at 0 px on a partial and a full refresh.
  The sleep mark takes the same place (§4.7).

### 4.5 The count badge's pill

- **The badge is a pill**, `rounded.full` (`kRoundedFull`, which LVGL clamps to half the box's 32 px height, so a
  16 px radius), and a pill at every count. The least width is `spacing.2xl`, 48, so a lone digit's box is 48 by 32 and "3", "5" and "12" stand as wide as each other in a
  column. The digits' advance and `spacing.sm` either side is 32 for one digit, which is the circle the person did not want: 2026-12-01, "keep the badges a pill shape even when
  there's 1 digit, right now it looks like a circle". 48 is the width two digits already take, so no new size. Three digits are 64. The box's four corners are the row's
  colour, so the test finds the ink inside the stadium inset by 3 px at rest and 5 focused (`TestBadges`, `InPill`, whole numbers on doubled
  coordinates). The margins hold: 7 above and below, left and right within a pixel. The digits' ink box corners stand well inside the arc (the strokes
  are rounder than their box). The glass thresholds LVGL's anti-aliased arc to one bit, so the cap has no grey. Its edge, from the top, is at x = 12, 9, 7, 6, 5, 4, 3, 2,
  2, 1, 1, 1, 0, 0, 0, 0 inside a 16 px radius, a 3 px first step. The flat run between the caps is 16 px at 48 wide `[HOST]`. Whether it reads as a pill at
  235 ppi is the glass's to say (DESIGN → Open items).
- **The focused badge's border keeps the white face a pill concentric with the box**, radius 14 against 16, so the face is 28 px high against the resting badge's
  32. The border is the badge's black, invisible on the black row, and the person kept it (2026-12-01).

### 4.6 The chrome's dither

- **A third sparse dither is the chrome's fill, the staggered eighth** — `kColorChrome` is `kColorScaleSparseEighthDiamond`, level 6 of the header,
  `kDitherEighthDiamond` (`0xC3`). In code, `OneBitWhite` draws it black where the column and the row are both even and `column / 2 + row / 2` is even. That is every other
  dot of the light dither's lattice, in a checker, so one pixel in eight with the plain eighth's lightness (`#F0F0F0` in linear light) and none of its horizontal ruling
  (`tests/host/glass_rules_test.cpp`). Each black pixel is one of the light dither's, like the other sparse patterns, so the keyline and the one-bit machinery
  meet no new position. The status bar's ground and the five footer tiles' faces are this fill (`status_bar.cpp`, `ButtonVariant::kChrome` in `button.cpp`);
  every other `band` use is unchanged. **A greyscale refresh reads it as white**, as it reads each sparse code by its top two bits (level 3). The bar and the
  tiles have no fill there and only their ink shows. The bar's 15 702 px and each tile's about 2 800 vanish against today's true level 2 `[HOST]`.
  The test `home_lvgl_test` reads a clear patch of the bar and of each tile as one black pixel in eight on the partial frame and white on the greyscale one.
  No product screen draws a greyscale frame (§5), so nothing visible is lost; DESIGN → Exceptions → The chrome on a greyscale refresh holds the rule.
  A disabled `nav-tile` takes the kit's disabled face (`band`, no keyline) rather than the chrome, whose face the disabled words' sparse codes would barely differ from.

### 4.7 The status bar's sleep mark

**The sleep mark takes the power mark's place in the status bar, cut at an art box of its own.**

- **It is the earlier firmware's leaf** — `glyph_status_sleep`, 24 × 24, its `sleep.png` cut by `make_marks.py` at its own art box `SLEEP`, 34 px (the
  person's B, 2026-12-23; not a token, as `LOCK_SMALL` is not), ink at 16 of 255, trimmed: 4 px walls where the 32 px status box cuts 22 × 22 with 3.
- **`DeviceStatus.asleep` shows it** ink to ink `step-gap` from the leftmost glyph, centred on the bar by its ink. It never shows with the power mark
  (§4.4), which wins when both are set.
- **`TestSleepMark` holds it** `[HOST]`: its size, its place with and without the star, that it is absent when the flag is off, that the mark's box and
  keyline are the only pixels that change, and that the power mark wins. At the build, `frame_diff.py` found the frame it saves 0 px from the
  approved mock on a partial and a full refresh (2026-12-23); the test itself compares no mock.

## 5. Refresh and feedback

| Token | Value | What the code does |
| --- | --- | --- |
| `kRefreshPartialLimit` | 20 | Counts partial refreshes; the next update after 20 is drawn full, and a full one resets the count — proven on the SSD1677, and on the SSD2677 no ghost seen before it `[HW]` `[SEEN]`; while the keyboard is open only the frames a typing press or a page switch caused count, and `kUncountedPartialLimit` (60) caps the rest (below) |
| `kFeedbackTickMs` | 100 ms | The buzzer tick sounds as the input watcher reads a press — one poll, 10 ms (`kWatchMs`), after it — even during a refresh: `devices::Tick` plays `sound.tick` (`kSoundTick`), 30 ms of the full square at 4 kHz, through the buzzer's note player, whose task runs above the watcher and cuts whatever sound is playing, so a tick never waits behind another sound ([STICKY_HARDWARE_SPECS §4.2](STICKY_HARDWARE_SPECS.md#42-devices)) |
| `kSoundTick` | 4 kHz, the full square, 30 ms | `sound.tick`: every press and every repeated step — `devices::Tick`, which `lvgl_display::SetPressFeedback` runs |
| `kSoundAtEnd` | 2637 Hz twice, 25 ms each, 45 ms apart | `sound.at-end`: a step that can go no further — `lvgl_display::PlayCue(Cue::kAtEnd)` from the list view, the section view, the text view, the horizontal pager, the range slider, the carousel, the roller and the timeline (below) |
| `kSoundError` | 4186, 3322, then 2794 sliding to 2093 Hz; 600 ms | `sound.error`: that did not work — `devices::Play(sound::Word::kError)`, the status line's error news (`Cue::kError`), and a setup page write that failed (`PageCue`, [FOLLOUP_UI_PORT §19](FOLLOUP_UI_PORT.md#19-porting-the-logic), The setup page's cue) |
| `kSoundSuccess` | 3136 then 4186 Hz on the 25 % pulse; 260 ms | `sound.success`: only once the action succeeded — `devices::Play(sound::Word::kSuccess)`, the status line's success news (`Cue::kSuccess`), and a setup page write that took (`PageCue`, [FOLLOUP_UI_PORT §19](FOLLOUP_UI_PORT.md#19-porting-the-logic), The setup page's cue) |
| `kSoundRecordingStart` | 3520, then 5274 Hz on the 25 % pulse; 235 ms | `sound.recording-start` — before the recording, never in it |
| `kSoundRecordingStop` | 5274, then 3520 Hz on the 25 % pulse; 235 ms | `sound.recording-stop` |
| `kSoundLock`, `kSoundUnlock` | 4186 then 3136 Hz, and the pair rising, on the full square; 45 ms notes round a 15 ms rest, 105 ms | `sound.lock`, `sound.unlock`: the Sticky locks or unlocks — `lvgl_display::PlayCue(Cue::kLock)` and `Cue::kUnlock` from the lock screen (below) |
| `kSoundBandLowHz`, `kSoundBandHighHz` | 2000, 6000 Hz | `sound.band-low`, `sound.band-high`: every pitch between, round the buzzer's 4 kHz resonance; the header's `static_assert`s hold the eight to it as it compiles (§6), and `tests/host/sound_rules_test.cpp` checks the sounds as played `[HOST]` |
| `kSoundTickMaxMs`, `kSoundMaxMs` | 40, 600 ms | `sound.tick-max`, `sound.max`: a tick's longest and any other sound's, held by the same two |
| `kWaitIndicatorDelayMs` | 1000 ms | Declared for DESIGN.md's rule — a wait's indicator drawn only once the wait has run this long, `motion.wait-indicator`; no screen has a wait indicator yet |
| `kSelfUpdateMinMs` | 5000 ms | Declared for DESIGN.md's floor between two self-driven redraws of an area, `motion.self-update`; no code enforces it. Two repeating timers run at it: the bench build's sensor and power pages refresh at `kSelfUpdateMinMs` (`hw_test.cpp`), and on Wi-Fi a focused network row pages a long name at `kMotionSelfUpdateDelayMs`, the same 5 s (`network_row.cpp`). Three timed changes redraw once each and never repeat: a toast's outcome leaving after `motion.toast-dwell`, a password's last character hiding after `motion.password-reveal`, and a hands-free recording's save sheet closing after `motion.save-dwell` |
| `kClockTickMs` | 60000 ms | Declared for DESIGN.md's clock redraw, `motion.clock-tick`: the live model redraws the bars when the clock's minute turns, read every 2 s, not on a timer of this period, so the tick stays on the minute (docs/FOLLOUP_UI_PORT.md §19) |
| `kMotionKeyRepeatDelayMs` | 600 ms | How long UP or DOWN is held before it steps again, `motion.key-repeat-delay` — `kKeyRepeatDelayUs` in `key_rules.h`, which also lets a step that drew nothing be followed this long after it |
| `kMotionKeyRepeatPeriodMs` | 500 ms | How often a held UP or DOWN steps after that, `motion.key-repeat-period` — `kKeyRepeatPeriodUs` in `key_rules.h` |
| `kMotionToastDwellDelayMs` | 5000 ms | How long a toast's outcome stands before it leaves by itself, `motion.toast-dwell` — `ToastDwellMs` in `toast_rules.h`, 0 for a wait, timed by an LVGL timer in `toast.cpp` ([FOLLOUP_UI_PORT §9](FOLLOUP_UI_PORT.md#9-how-summary-and-the-toast-are-built)) |
| `kMotionSaveDwellDelayMs` | 5000 ms | How long a hands-free recording's save sheet waits, from the end of its frame on the glass or the last press or touch, before it saves the clip as a Note, `motion.save-dwell` — read every 100 ms by an LVGL timer in `record.cpp` ([FOLLOUP_UI_PORT §20](FOLLOUP_UI_PORT.md#20-hands-free-and-the-voice-settings)) |

- **The eight sound words are DESIGN.md's `sound.*` tokens, and `devices` plays them by word** (`sounds.h`: `kSounds`, in
  `sound::Word`'s order, `devices::Play(Word)`); the
  console's `sound <name>` plays one by its token's name (`tick`, `at-end`, `error`, `success`, `recording-start`,
  `recording-stop`, `lock`, `unlock`). The person chose each by ear on a V1.0 from candidates in the agent deck's style.
- **The lock and unlock sounds are the earlier firmware's two, moved into the band** (`buzzer_service.cpp`'s `kLock`, 1047 then 784 Hz in 28 ms notes round a 12 ms rest, and `kUnlock`, the pair
  rising): two octaves up they are 4186 (C8) and 3136 Hz (G7), the pitches `sound.success` uses, with the earlier notes' ratio, a fourth. The person heard three candidates on a V1.0 and chose B, 2026-12-24: the earlier
  firmware's 28 ms notes and 12 ms rest, written out as they were, are `tick`'s length and may click rather than pitch, so B holds the pair at 45 ms with a 15 ms rest, 105 ms each, on the full square (`pulse-50`).
  They are told from `sound.success`, which shares the pitches and rises, by the full square against its 25 % pulse, by 105 ms against 260, and by the rest. They sound `lvgl_display::PlayCue(Cue::kLock)` and `Cue::kUnlock`, which the shell maps to
  `devices::Play(Word::kLock)` and `kUnlock`, as the second OK of the double press is let go of. The second OK's tick is held back at its press and given up only if the press turns out a pair (`OkPairTick`, FOLLOUP_UI_PORT §19), so the lock sound stands where the tick would, as `sound.at-end` stands in a step's. `tests/host/sound_rules_test.cpp` holds
  their notes, lengths, band and that unlock is lock's pair turned round `[HOST]`; the glass's sound is the person's ear `[FW]` (V1.0, 2026-12-24).
- **A widget asks the at-end sound by cue, never the buzzer** — `lvgl_display::PlayCue(Cue::kAtEnd)`, which the shell
  sets to `devices::Play(Word::kAtEnd)` (`SetCuePlayer`). The list view, the section view and the horizontal pager ask it
  when a swipe would turn past the last or the first page. So do the text view, open for reading, when UP or DOWN or a
  swipe would, and the range slider, open for editing, when a step would pass its end — each repeated step of a held key too. A key's tick has
  sounded already, from the input watcher; the at-end sound follows within one read of the keypad and cuts it, so the
  person hears the tick's start and then the double tick. A swipe's tick sounded at the contact; its at-end sounds at the
  lift. UP and DOWN that walk a list's rows leave it at its end for the next control, as the group wraps, and ask nothing.
  `tests/host/slide_off_lvgl_test.cpp` and `swipe_lvgl_test.cpp` count the cue `[HOST]`. On a V1.0 and a V2.0 the at-end
  sound cuts a key's tick, and the outcome sounds read through a refresh in flight `[SEEN]`.
- **Outcomes sound where they happen** — a recording plays `sound.recording-start` at the press,
  lets the microphone settle at least as long as the sound has left, so the recording never holds it, and closes on
  `sound.recording-stop`, or `sound.error` when the read failed; a status line's success sounds `sound.success` and its
  error `sound.error` (the next bullet). The kit page's keyboard and dialog
  are samples with no real outcome — Join with too short a password is a disabled action, which gets the tick alone, and
  a destructive action confirmed gets the press's tick (DESIGN → Motion → Sound) — so they sound none.
- **The status line sounds by cue and refreshes the band alone** — `router::Say` asks `lvgl_display::PlayCue(Cue::kSuccess)`
  or `Cue::kError` just before it sets the band's words, and the shell's cue player (`app_shell`) maps them to
  `devices::Play(Word::kSuccess)` and `kError`; info asks nothing. Held under an overlay, the news sounds when it is drawn,
  as the overlay closes. The band is a fixed 80 px zone (`spacing.list-row-height`, y 44 to 123), so a line shown, replaced
  or retracted is one partial refresh of that zone, 480 × 80, and nothing below it changes — checked on the render, where every
  pixel from y 124 down is identical empty, with one line and with two. Each counts toward `kRefreshPartialLimit`; a line
  that leaves with its screen costs no refresh of its own. The same words again are no refresh, but success and error sound again. The lower
  rule, a 2 px hairline drawn only while news shows, is the thinnest feature on the glass and the one thing a retraction can
  leave a faint trace of; on a V1.0 and a V2.0 a retraction leaves none and the band reads as plain words with no box, so
  the rule stays drawn only while news shows `[SEEN]`.
  `tests/host/status_rules_test.cpp` and `status_line_lvgl_test.cpp` hold the rules and the layout `[HOST]`.
- **A full refresh is drawn for**: the first frame after boot or wake; a full a screen asks for (`RequestFull`, Home's tile pressed on Home); the update after `kRefreshPartialLimit` partials; the one-bit frame after a greyscale
  refresh; on the V1.0, the pause of 2 s after 150 frames by scans; and, as a recovery, a partial that fails — drawn
  again in full at once — and the next frame after a failed refresh, settle or standby, since the glass is then
  unknown. In order, with the code that sets each:
  [STICKY_EPAPER_WAVEFORMS §3.4](STICKY_EPAPER_WAVEFORMS.md#34-which-refresh-a-frame-gets). A greyscale full refresh is
  for a still screen showing an image (DESIGN → Colors → The four levels). No product screen draws one.
- **DESIGN.md also keeps a full refresh for closing a full-glass overlay and for the first frame after waking** (DESIGN →
  Motion → Nothing animates): the router sets one as a full-glass overlay closes — the keyboard is the one —
  (`router::CloseOverlay` calls `lvgl_display::RequestFull`). Going to sleep is no full refresh: the sleep mark (`DeviceStatus.asleep`) is drawn by
  one partial refresh, 335 px in a 27 × 27 box, as the panel sleeps (the person, 2026-12-23: "Quick update"), and the wake's full refresh takes it away. A bottom sheet and a dialog
  are part of the page and open and close on a partial, and the router asks no full refresh for them; the sheet's partial close leaves no
  ghost where its inverted chosen row stood, on a V1.0 and a V2.0 `[SEEN]`.
- **While the keyboard is open only the presses that type, and a page switch, count toward the twenty** (the person's decisions): the keyboard sets
  `lvgl_display::SetPartialCounting(PartialCounting::kTypingOnly)` as it opens and `kEvery` as it closes, and calls
  `lvgl_display::NoteTyping()` in each press that changes the text — a character, Space, Delete on a non-empty text, and the field's clear cross, which changes the text as Delete does — and in each page
  switch (Shift, 123, ABC, #+=), which counts as one partial, since the redraw is on the same screen. `Send` reads
  the flag once per frame (`s_typed.exchange(false)`), so a frame that coalesces a ring move and a typing press counts, and one
  of ring moves counts nothing toward the twenty, on a V2.0 and a V1.0 alike. The arithmetic is `PartialsCounted` and `PartialsOverLimit` in `glass_rules.h`: a frame that counts none is
  never forced full by the twenty, so the 21st typed character is drawn full. The moves that count none are not free: they add
  to a count of their own, `s_uncounted` in `display.cpp`, and the frame that would take it past `kUncountedPartialLimit` in
  `glass_rules.h`, 60 (the person's decision; a start, to be tuned on the glass `[?]`), is drawn full, which resets both counts —
  the same `PartialsOverLimit` arithmetic, so the 61st ring move is the first full. `tests/host/glass_rules_test.cpp` runs
  both rules against a counter `[HOST]`. What the moves leave is the dither and the black rings, which build up between
  those fulls, and leave no ghost on a V1.0 and a V2.0 `[SEEN]`. Opening the keyboard's screen is not a typing
  press; its close is a full refresh.
  **On the V1.0 the ceiling holds only for frames not drawn by scans.** Its default preset, `P6 Clean-up`
  (`kDefaultTuning1677`), scans. `Keep waveform` never scans: every frame is then a partial, and both counts apply as on
  a V2.0. Under a scan preset at 15–35 °C, a frame that changes at most 15 % of the glass (`kScanMaxChanged`) is drawn
  by scans: a ring move, a typed character. `Send` returns from `SendByScans` before either count: it adds to neither
  `s_stats.partials` nor `s_uncounted`, and nor does `P6 Clean-up`'s pass at rest (`CleanUpAtRest`). The bound on a long walk there is the scan rule's own: after
  `kScanFramesBeforeFull` (150) scan frames the next pause of `kFullAfterPauseMs` (2 s) draws a full refresh (the scan
  bullet below).
- **A new screen is an ordinary frame, on the V1.0 as on the V2.0** (the person's choice, 2026-12-23), not a full
  refresh and not two partials through white. A partial by the OTP's waveform counts one toward
  `kRefreshPartialLimit`, so one that would pass it is drawn full. On the V1.0 under a scan preset a change of at most
  15 % of the glass is drawn by scans and counts none, and `P6 Clean-up`'s pass finishes it once the glass rests 2 s; a
  bigger one is one partial by the OTP's waveform (STICKY_EPAPER_WAVEFORMS §3.4). Seen on a V1.0 drawn by scans and
  cleaned up at rest, with no ghosting `[SEEN]`; the OTP's partial over 15 % is not yet looked at `[?]`.
- **Two full refreshes never run back to back** (DESIGN → Do's and Don'ts) — a full or greyscale refresh asked for
  sooner after the last one ended than that one took waits out the rest in `Send` (`WaitAfterFlash`; its arithmetic is
  `FlashWaitMs` in `glass_rules.h`, which `tests/host` checks), then runs with the frame LVGL drew; it is never
  dropped (DESIGN → Motion → Nothing animates). The gap is the last full or grey refresh's own measured time — after a
  full, about 1 s on a V2.0 and 1.6 s on a V1.0; after a grey, the grey's time, 1.25 s on a V2.0 and 1.31 s on a V1.0
  (STICKY_EPAPER_WAVEFORMS §4) — so it follows each controller and the temperature without a constant. Leaving Four
  greys straight after it lands held the full 546–607 ms on a V2.0 and 587–852 ms on a V1.0, and two Full presses held
  the second 1443–1523 ms on a V1.0 `[SEEN]`. A press during the wait still ticks and is replayed after it, in the
  frame after the held one. A failed refresh sets no gap, since it flashed nothing, so a retry never waits on a busy
  timeout; the full that redraws a failed partial runs at once, a recovery, rare, and the one exception.
- **A touch's pressed look is a frame of its own, and it counts** (the person's decisions, 2026-12-01; DESIGN → Motion → Press, Components → States →
  Pressed): LVGL sets `LV_STATE_PRESSED` when a finger lands, and the pressed look is a style on that state, drawn by the next frame — option (a),
  on both boards. The pressed frame is sent, and the press acts once it has landed. That is because LVGL cannot start a frame while one is being sent and
  the lift waits in the input queue (below). The cost, on the host's event order (`tests/host/press_lvgl_test.cpp`) and the measured partials
  (§4 of STICKY_EPAPER_WAVEFORMS): A tap of 100 ms that acts waits for the frame, so it acts 425 ms (V1.0, a partial of 515 ms) or 291 ms (V2.0, 381 ms) later than
  without it. A slower tap pays less, none past the frame's own length `[HOST]` `[?]`. It counts toward `kRefreshPartialLimit`. A tap that acts is the pressed
  frame and the result, two partials on a V2.0 and on a V1.0 alike (a change of screen is one on both), so a full refresh comes after ten such taps on both boards, where it came
  after twenty with no pressed frame (`TestPressedFrameCounts`). A cancelled press is two partials (the frame and the one that undraws it) and acts on nothing `[HOST]` (`TestPressedFrameCounts`). With
  the keyboard open the router's one handler (`router::PressedLookForTouchOnly`) calls `lvgl_display::NoteTyping()` for the pressed look it lets stand, so
  that frame counts there too, as the person asked, though the ring moves round it count none. On a V1.0 with a scan preset chosen a small frame is drawn by scans and counts
  neither count (below), as every small frame does. The look is for a touch only, and the keypad's OK sets `LV_STATE_PRESSED` too (`lv_indev.c`, `LV_KEY_ENTER`). The same handler clears
  it again, in the same event and before any frame, for any press that is not the touch panel's, a disabled control and one marked `router::NoPressedLook`
  `[HOST]`. Keys, list-view and sheet rows and the mic have no pressed style at all; the footer's tile of the screen the person is on (Home's own tile on Home too) and any tile with no screen are marked; the Sticky's has its overlay, so it is pressed-looked like the others. A Home row whose screen is not built is pressed-looked like any row:
  its press ticks, the look lifts to rest and nothing opens (the person's decision, 2026-12-01: menu items show a tap). Ghosting of a pressed block on the glass, and the frame's latency there, are the person's to see (DESIGN → Open items).
- **Input during a refresh is kept** (DESIGN → Motion → Press) — a task of its own, above LVGL's, reads UP, DOWN, OK
  and the touch panel every 10 ms, ticks on each press, and queues each press and release.
  LVGL replays the queue when the refresh ends, so a short press inside a refresh is never lost and moves focus once. An OK pressed before the frame
  the last OK caused has been drawn is ignored, though it ticks (`OkGate` in `key_rules.h`).
  A queued OK acts where the moves queued before it left focus.
  A double tap is replayed as two taps (the person's choice, from the glass).
  A press or a move is queued only with room left for its release, so a release is never lost.
  Holding OK for 1 s is a hold, taken once whether or not LVGL saw it begin (`OkHold` in `key_rules.h`), so its release
  presses nothing.
  What a hold does is [DESIGN → Focus and input](../DESIGN.md#focus-and-input)'s, and how its two edges reach the recording is
  [FOLLOUP_UI_PORT §14](FOLLOUP_UI_PORT.md#14-how-record-is-built)'s. `OkHold::EndsAt` says whether a release ends a hold and whether the hold began only there.
  The tick sounded at once during a full refresh `[SEEN]`.
- **A held UP or DOWN steps again by `KeyRepeat` in `key_rules.h`, at the glass's pace** (DESIGN → Focus and input; the
  person's decisions: 600 ms, then every 500 ms, and every step ticks). LVGL's own repeat is off
  (`lv_indev_set_long_press_time` and `lv_indev_set_long_press_repeat_time` at `UINT16_MAX` on the keypad).
  It steps every 100 ms after 400 ms and turns a control's editing off on each repeat.
  When the queue is empty and the key is still down by the watcher's word too (`s_step_held`), the keypad read asks
  `KeyRepeat::Step`.
  A step is due once the key has been held `kMotionKeyRepeatDelayMs`, `kMotionKeyRepeatPeriodMs` after the last step.
  It also needs the SSD1677's scans no longer driving the last frame (`RefreshBusy`) and the last step's frame landed
  (`LastRefreshEndUs` after it).
  For a step that drew nothing, it is due `kMotionKeyRepeatDelayMs` after that step.
  A frame being drawn needs no test of its own: the flush runs on LVGL's task, the task that reads the keys, so no read
  runs during one.
  The landed-frame test is what holds a step back until its frame is on the glass.
  The read then sends a release and a press, the press through `KeySeen` and the tick, and mapped to the editing keys
  when a control is open for editing.
  The release stops it at once and nothing is queued; OK never repeats (`KeyRepeats`).
  The last step is timed from when LVGL acted on it, not from when the watcher saw the press, so a press replayed after
  a refresh waits for its own frame.
  The test `tests/host/key_rules_test.cpp`
  checks the delay, the period, both gates, the no-frame wait, the release, one taken hold per press and the OK gate `[HOST]`.
- **With no ring on the glass the first press only rings** — the rule is [DESIGN → Focus and input](../DESIGN.md#focus-and-input), the mechanics the router's key read hook
  ([APP_ARCHITECTURE §7](APP_ARCHITECTURE.md#7-screens-routes-and-focus)).
  On the glass, the press ticks at once, as every press does, and its frame is the ring's partial.
  `OkGate` in `key_rules.h` drops an OK pressed before the last OK's frame has landed.
  It treats that frame as the OK's, so an OK pressed once the ring is on the glass acts. A held UP or DOWN whose press only rang steps at `kMotionKeyRepeatDelayMs`.
- **An open overlay holds the screen under it, by DESIGN.md's rule** — what changes underneath is kept in state and
  drawn when the overlay closes, so the overlay's own refresh is never queued behind the page's. The select sheet, the dialog
  and the keyboard are overlays on the router's stack (APP_ARCHITECTURE §7): the screen under one hears `OnCovered(true)` as the
  first opens and `OnCovered(false)` as the last closes, and a list that changed under it
  is drawn as the last closes (Follow-ups, Notes, To-dos).
- **Which refresh a frame gets is the display's policy** — a refresh by the controller's own waveform, or, on the
  SSD1677, scans for a small change; scans never count toward `kRefreshPartialLimit`, and after 150 scan frames the next
  pause of 2 s gets the full refresh ([STICKY_EPAPER_WAVEFORMS §3.4](STICKY_EPAPER_WAVEFORMS.md#34-which-refresh-a-frame-gets)).

## 6. The token header

- **One C++ header carries every token** — `components/design_tokens/include/design_tokens.h`, written by hand, named
  in `TOKEN_FILES` in `.agents/project.py`, and held equal to DESIGN.md's front matter by `tests/host/token_parity.py`
  (§7). The check catches the one-sided change a generator would prevent — a value changed on one side alone fails
  the host tests — and leaves the header's comments, its derived symbols and its `static_assert`s where a person
  writes them.
- **A symbol in the header that is no front-matter token is in the check's `HEADER_ONLY` list, with its reason.** They
  are the elevation struct's `kNoShadow`, the derived `kFocusRingReach` and `detail::kScale`, the touch thresholds
  (§10), and the refresh policy's `kRefreshPartialLimit` and `kFeedbackTickMs`. §5's names for three motion delays (`kWaitIndicatorDelayMs`,
  `kSelfUpdateMinMs`, `kClockTickMs`) are in its `ALIASES` list, each checked equal to the token symbol it names. An
  entry the header no longer declares, or that a front-matter token now names, fails as stale. Any other symbol needs
  its token in DESIGN.md first.
- **The new tokens of the Home port** are `kColorBadge`, `kSpacingListRowCompact` (60), `kSpacingBanner` (74), `kSpacingBannerDisc` (58) and
  `kSpacingStatusGlyph` (`kSpacingXl`, 32), each in DESIGN.md's front matter, which `token_parity.py` holds equal.
- **The arithmetic between tokens is checked as the header compiles** — `static_assert`s at its foot: two rings never
  touch (`kSpacingItem` ≥ twice `kFocusRingReach`, 8), the footer holds its buttons' rings, a list row is at least a target,
  a flick's movement is inside its distance, every type size is a multiple of 10 px and every line to 80 px a multiple of 4 px,
  and every sound is in the buzzer's band, the tick at most 40 ms and the others at most 600 ms; `display.cpp` checks
  that the content and its edges fill the glass's 480 px. A value changed alone that breaks one fails the build. The
  type check reads the header's own list of primitives, `detail::kScale`, so a new primitive joins it.
- **A token's path becomes its symbol**: `colors.text-primary` → `kColorTextPrimary`, `spacing.target` →
  `kSpacingTarget`, `spacing.stroke.focus` → `kSpacingStrokeFocus`, `rounded.sm` → `kRoundedSm`.
- **A colour is stored as its level, 0 to 3**, with the hex in a comment — `kColorTextSecondary = 1;  // #555555`; the
  three sparse dithers are levels 4, 5 and 6 (§2.1). The eighth and the staggered eighth share a hex, `#F0F0F0`, so `token_parity.py` takes a sparse colour's level
  from the token it names, by path, not from its hex. Thus `chrome` follows `colors.scale.sparse.eighth-diamond` to level 6, and the self-test fails a ref moved to the plain eighth.
- **A motion token is one symbol holding its delay, the time the code waits** — `kMotionWaitIndicatorDelayMs`, or
  `kMotionStateChangeMs` where the delay is 0; nothing animates, so every duration is 0 ms and every timing
  `steps(1, start)`, and a token that changes either needs its symbol decided first.
- **A sound's limits carry their unit and its words are arrays of notes** — `sound.band-low` → `kSoundBandLowHz`,
  `sound.tick-max` → `kSoundTickMaxMs`, `sound.tick` → `kSoundTick[]`, each note `{wave, hz, hz_end, ms, volume}`.
- **A type token is a struct of its size, its line box and its weight**, a role being one primitive by name;
  `ui::Font(role)` gives the compiled font LVGL draws it in, and `ui::Bitcount(size, weight)` any primitive's (§3).
- **A component reads the header through two layers, as the agent deck's do (§9)** — `components/ui` is the theme (fonts,
  styles, `Level`, `Fill`, the one focus ring by `RingOutside`, `RingEditing` and `LetRingOut`), and `components/widgets`
  builds DESIGN.md's kit from it; a widget's sizes are its tokens (`kSpacingTarget`, `kSpacingToggleWidth`, `kSpacingMark`),
  never a literal, so a widget sized for 235 ppi keeps the size the kit gives it in millimetres.

## 7. Enforcement

- **The design check runs on this doc** — `python3 .agents/skills/design-system/scripts/design_check.py --file
  docs/STICKY_DESIGN_TOKENS.md` proves every pair in §2.2 meets its floor on both refreshes, every pair the kinds call
  for exists, and every ratio is true; `verify.py run` runs it when DESIGN.md or this doc changes.
- **Google's linter runs on DESIGN.md** — `npx @google/design.md lint DESIGN.md` checks its token references, its
  sections and their order, and each component's contrast; it fetches the package from npm, so the guard asks first.
- **DESIGN.md's front matter and the token header agree, both ways** — `bash tests/host/run.sh` runs
  `python3 tests/host/token_parity.py` and its `--test`. Every token in the front matter's colours, type, radius,
  spacing, elevation, motion and sound, its refs resolved, has the symbol §6's naming rule gives it, with the same
  value. A colour is compared by its level and its comment's hex, a type token by its size, line and weight, an
  elevation by each field and a sound by each note; a field the header's struct has no place for fails. Every symbol
  in the header is a token, an alias equal to its token, or in its `HEADER_ONLY` list. A mismatch names the token's
  path, both values and the header's line. It does not read the components, which are refs to the tokens it compares,
  a type token's family, or this doc's tables.
- **DESIGN.md's front matter and §2's tables agree by hand** — a script to compare them is open (§8).

## 8. Open items

| Item | Status | Unblocked by |
| --- | --- | --- |
| A script that compares DESIGN.md's front matter with §2's tables | Open | A change to a colour role, which §2's tables would have to follow by hand |
| The glyph ranges beyond ASCII and · ° × – — ’ • … — a name with an accent, a currency — and what a character outside them draws: LVGL's placeholder box is on (`CONFIG_LV_USE_FONT_PLACEHOLDER`) | Open | An out-of-range character drawn on the glass; the first strings that need more |
| The glass's real white and black, against the levels' nominal 21 : 1 | Open | A reading with a light meter on a V1.0 and a V2.0 board |

## 9. The ring outside and the ported widgets

- **The agent deck** is the author's other firmware — a 480 × 320 landscape status panel for coding agents on a 166 ppi
  glass — whose UI kit FolloUp ports; this doc owns the ported sizes, and the rest link here. Its source is the
  separate `claude-agent-deck-3` repository, which this repo does not hold and a reader of it cannot open:
  `components/widgets/` (each widget's code), `components/theme/` (its tokens) and `components/icons/source/` (the
  artwork), read by the author on 2026-11-20, with the author's own reference pictures of every widget from the deck's
  simulator, kept on the author's machine. A widget is ported by its shapes, proportions and
  layout, never redrawn: the deck's px × 1.416 (235 / 166), rounded to a token, its tones mapped to black, white and the
  light dither in the order of their strength, its motion left out. Every number in the table below is `[DECK]` in its
  second column and `[D]` in the third and fourth.
- **The one focus ring is outside every control**, `spacing.focus-offset` clear of its outer edge — its outline
  included — with white between, the outline's radius the control's plus its pad and width (LVGL's `outline_pad`),
  so its outer corner is 20 round a `rounded.lg` control, its inner edge 16, and 8 round a square one `[HOST]`:
  a button, an icon button, a chip, a row, a card, a text view, a toggle, a checkbox, a radio and a range slider, black on the white glass, whether the
  control is chosen or not. It reaches 8 px, so stops sit `spacing.md` apart and each container above one lets it out
  (`ui::LetRingOut`, an `ext_draw_size` of the larger reach) or pads it: the list view's band is 8 px wider and taller
  than its rows all round, which is the ring's reach, and the footer's 16 px over and under its buttons keep it 8 px
  from the glass's edge `[D]`. A control open for editing — a range slider, a roller, a text view being read — draws it at
  `spacing.stroke.edit`, 6 px, so it reaches 10 px, 14 px from the glass's edge on a 24 px margin, and a name 16 px
  above a slider leaves 6 px of line box and 9 of glyph clear of it `[D]`. A segment's ring is round the focused item
  inside its track: the track's `spacing.sm` inset is the ring's reach (4 + 4), so the ring ends on the track's edge and
  a neighbour's gap, 8 px, holds it, the track's `rounded.xl` 16 concentric with the item's `rounded.md` 8 and the
  ring `[D]`. A chosen control keeps the black ring, with 4 px of white between.
- **The screen audit holds every ring whole and alone** — `tests/host/screen_audit_lvgl_test.cpp` focuses each stop of
  every screen and overlay as a key does and measures two things, BYTE-90's `ui_probe` `RingClip` and `RingCount`.
  - **The focus ring cut off, range 0.** The ring's box is the control's, grown by its outline's width and pad in its
    focused state, and in its editing state where `ui::RingEditing` styles one. The audit counts the px the box loses
    on each side to the glass and to each ancestor. An ancestor lets its children draw in its own box. With
    `LV_OBJ_FLAG_OVERFLOW_VISIBLE` it lets them draw in its box grown by its `ext_draw_size`, as LVGL clips them, so a
    container set overflow visible without `ui::LetRingOut`'s reach still cuts. Two things are not measured. One is a
    sibling or an overlay drawn over the ring: the status bar or the footer over scrolled content, an overlay over a
    lower screen. The other is an ancestor's `clip_corner`, which rounds the cut.
  - **The rings drawn at once, range 1** — the objects in a focused state whose outline is drawn.
  - **A fixture runs first, and the audit stops if it misreads.** Each case is read by the measure and drawn so on the
    glass. A button in a clipping box reads its ring cut 8 px at the bottom, 5 on the left, 8 at the top and 8 on the
    right. The same button in a box `ui::LetRingOut` lets out reads none. In a box set overflow visible with no
    `ext_draw_size` it still reads 8. A button open for editing, its ring 10 px out, reads 7 on the right. Two buttons
    ringed read two rings, and one alone reads one.
  - **Each ringed frame is kept in `build/host/audit/rings/`**, named by screen and stop, so a refactor can be proven
    pixel for pixel with `cmp`. No stop on any screen reads a ring cut or a second ring `[HOST]`.
- **The screen audit reads every screen for an instruction, range 0** — each view's text, but Welcome's, is searched for a
  sentence that opens with Press, Hold, Tap, Swipe, Click or Scroll, and for the lines that name what a key does ("hold
  OK", "UP or DOWN", "to wake").
  The kit page and the sleep and power-off screens are searched like the rest
  (DESIGN → Accessibility).
  A lone word is a name, and a fact such as "No tap yet" or "3 presses" is no instruction.
  A fixture of the strings once drawn runs first and stops the audit if it misses one or flags a fact `[HOST]`.
- **The deck's one base radius, 10, is `rounded.lg` 12 everywhere it appears** — buttons, chips, rows, cards, a text
  view's ring, a range slider's track; its small radius 5, a checkbox's mark, is `rounded.md` 8; its pills — the
  toggle, the progress and step pieces, the scroll indicator's, the page dots, the radio mark — are `rounded.full`.
- **Every ported widget, the deck's number → scaled ×1.416 → FolloUp:**

| Widget | Deck px `[DECK]` | Scaled `[D]` | FolloUp px | Token |
| --- | --- | --- | --- | --- |
| Toggle | track 66 × 30, thumb 36 × 24 inset 3 | 93 × 42, 51 × 34, 4 | 72 × 32, 40 × 24 inset 4 — the person's pick, 2026-12-26, smaller than the scaled 96 × 44 | `toggle-width`, `toggle-height`, `toggle-thumb-width`, `xs` |
| Segment | track 252 × 48 → 357 × 68, items inset and apart 6 | 8.5 | 64 high, items 48, 8 round and between | `target`, `sm`, `rounded.md` / `xl` |
| Range slider | 36 high, fill 30, knob 6 × 24 | 51, 42, 8.5 × 34 | 52, 44, 8 × 36 | `slider-height`, `xs`, `sm` |
| Standard button | 150 × 44, edge 2 reserved on every variant, words 12 in | 212 × 62, 2.8, 17 | 212 × 64, edge 3, padding 16 | `button-width`, `target`, `stroke.default`, `md` |
| Chip, compact button | 48 high, pad 18, edge 3 (chosen) | 68, 25, 4.2 | 64 high, pad 24 (a compact button 24 and its 3 px edge), edge 4 on a chip | `target`, `lg`, `stroke.strong` |
| Progress bar | stroke 9 (5-hour 12), gap 6 | 13, 17, 8.5 | 12 (16), gap 8 | `progress`, `progress-lead`, `sm` |
| Step bar | stroke 9, gap 8 | 13, 11 | 12, gap 12 | `progress`, `step-gap` |
| Page dots | dot 6, current 20 × 6, gap 6 | 8.5, 28 | 8, 28 × 8, gap 8 | `page-dot`, `page-pill`, `sm` |
| Value row | 36 (48 in a list), words 12 in | 51 / 68, 17 | 64, words 16 in | `target`, `md` |
| Detail row | name 16 over value 18, 6 pad, 55 | 78 | 76 (8 + 24 + 36 + 8) | `sm`, `caption`, `label` |
| Radio row | 60 high, words 14 in, mark 30 (edge 3, dot 18) | 85, 20, 42.5 | 80 at least (4 + 36 n + 4: 80, 80, 116, 152 for one to four lines), 20, 42 (edge 4, dot 26) | `list-row-height`, `card-inset`, `mark`, `mark-dot` |
| Choice card | min mark + 24, words 14 in, gap 12 | 76, 20, 17 | 74 (`mark` + 2 × `md`; 92 with a `label` name over a one-line detail, 36 + 24 + 2 × `md`), 20, gap 16 | `mark`, `card-inset`, `md` |
| Roller | — (the person's words: a stepped picker, FolloUp's own) | — | three rows of 32, 48 and 32 (112), its row's share wide, its name centred 12 above, outline 2, open band 6 in and 48 high; a tap reaches 4 beyond | `xl`, `2xl`, `step-gap`, `stroke.hairline`, `xs` |
| Carousel | — (BYTE-90's carousel slid its cards; FolloUp turns them in place) | — | a card 432 wide filling the height, Skip a link on a 32 px row, the footer's Back and Next 133 wide and 16 apart at its right end | `content`, `card-inset`, `stroke.default`, `md`, `xl` |
| Icon button | tile 54, glyph 30 (56 %) | 76, 42 | 64 (the hit-area floor, drawn and hit alike), glyph art 44 (69 %) | `target`, `icon` |
| Glyph beside words | icon 24, gap 9 | 34, 13 | art 44 (ink 24 to 38 on its longer side, from marks.c), 16 of white from its ink to the first letter | `icon`, `md` |
| Checkbox, radio | — (the person's words: like the switch) | — | 44, `rounded.md` or full, edge 3 off, dot 16 | `check-size`, `check-dot`, `stroke.default` |
| Scroll indicator | lane 6 × 176, gap 6, 7 from the glass | 8.5 × 249 | 8 × 248, gap 8, x 467 | `scroll-thumb`, `scroll-length`, `scroll-x`, `sm` |
| Status block | mark 60, column gap 16, heading 22 over 16 | 85, 23 | mark drawn 85 tall, compiled at most 73 wide, flush left in a slot of 73, 24 from the slot to its words, so every block's words stand at x 121 (`edge` + 73 + `lg`); a block with no mark leaves the slot empty; heading `label` 30 over its description in `body` 30 on 40, `pair-md` apart | `status-mark`, `status-mark-slot`, `lg`, `pair-md` |

  The deck's type sizes — 16, 18, 22 — times 1.416 are 22.7, 25.5 and 31.2 px. They take the scale's nearest: `caption` 26, `caption` 26 and `label` 30
  (the smallest size on the scale is 26, and it has no 20 or 25). Its names are
  `label_xs` and `label_sm`; its medium and bold are weights 600 and 700.
- **A name over a detail stands on line boxes.** That covers a toggle row's name over its reason, a status block's heading over
  its line, a home row's title, a detail row and a choice card. `ui::FitLineBox` pads a label above and below by its role's pitch
  less the compiled font's height, half each with the odd pixel above. A one-line `label` is then 36 px, a `caption` 24, and a
  block of n lines n pitches. A dotted label is one line box tall.
  A detail row's name and value and a radio row's words wrap on the same boxes. `widgets::detail::WrapWords`, shared with the
  choice card, takes no colour of its own, so a disabled row's `text-disabled` reaches it.
  A radio row is 4 + 36 n + 4 high, at least 80: 80, 80, 116 and 152 for one to four lines. A detail row is 8 + 24 a + 36 b + 8.
  The host render drew every wrapped frame pixel for pixel as the draft did `[HOST]`.
  `widgets::detail::Line` and `Words` and `widgets::MakeListRow` use it. `tests/host/fit_line_box_lvgl_test.cpp` checks it on LVGL's real
  label code for `label`, `caption` and `caption-loose`, with odd and even spare pixels, dotted and wrapped `[D]`.
- **A pair's gap is the gap between the two texts' own boxes.** The line boxes above add leading to each text, so a pair is glued
  with `widgets::detail::Glue` (`internal/glue.h`). It takes the leading back as a negative margin, and the column's `pad_row` is
  then the gap between the font boxes. A font's box holds a cell under the baseline that only "p" and "q" use (`ui::PqCell`: 3 px at 30,
  2 at 26 for the 600 and 700 weights, 3 at 26 for the 400). A pair's gap leaves that cell out of the upper text's box (LAYOUT
  §7.1). The status block takes it back from its title's bottom margin after `Glue`, so its description stands 16 px under its
  title by that measure. The dialog's title stands `pair-md` over
  its message, its cell left in, as a modal's range of up to `spacing.xl` allows, and a status block's title stands `pair-md` over its
  description. `tests/host/section_gaps_lvgl_test.cpp` measures both, the heading's gaps, and the status block's
  words at one x and its marks within `status-mark-slot` `[D]`.
- **The white between two texts, measured on the host render** `[HOST]`, counts the spare room under the upper text and over the
  lower, plus any gap. A home row's title and detail stand 8 px apart, a choice card's name and detail 9, and a status block's
  heading and its line 22. A disabled toggle row's name and reason stand 14 apart and a detail row's name and value 13.
  A toggle row takes `spacing.xs` between its name and its reason only while the reason shows, so the row is 64 px with it, and
  there is no gap when it hides.
- **Heights on the host render** `[HOST]`: a row is 80 and a toggle row 64, its name, state word and toggle centred in it, the
  toggle 16 px above and below. A choice card is 116 with a name over two detail lines (16 + 36 + 2 × 24 + 16) and 140 with a
  name of three lines. A detail row is 76 (8 + 24 + 36 + 8). A status block's text is 119, a heading over two `body` lines
  (36 − 5 + 16 + 80 − 8), at 432 px wide with or without a mark. A free label on a screen, `ui::NewLabel` alone, stays the font's
  height.
- **The scroll indicator is the deck's lane**, a `spacing.scroll-thumb` wide stroke of separate round-capped pieces — a
  short track piece in the light dither, `spacing.sm` of white, the black thumb, `spacing.sm` of white, the rest of the
  track — `spacing.scroll-length` long at most, its left edge `spacing.scroll-x` on the glass: 1 px clear of the 6 px
  editing ring round a full-width view (24 + 432 = 456, + 4 + 6 = 466), 5 px from the glass's edge. The thumb
  (`surface-on`) is the view's share of the length, never under a dot. Where it stands is DESIGN → Components → The kit's rule;
  the hold at the ends is the deck's `draw()` `[DECK]`, 16 px here (a gap and a dot), and the even spread starts past 15
  pages at 248 px. `widgets::detail::ThumbAt` (`src/internal/scroll_rules.h`) is the rule, and
  `tests/host/scroll_test.cpp` checks it for 1 to 60 pages `[D]`; everything fitting hides the indicator. **Where it is centred:** on the glass's height
  (400), the same on every page, for a list that fills the content column — Home's — and on
  the view itself for a view in a page that holds more, the kit page's, where the glass's middle is not the view's;
  `widgets::IndicatorCentre` says which. The lane stands 19 px past its host's right edge, more than a ring reaches, so
  the host's `ext_draw_size` is widened to it: LVGL clips a child to its parent's area plus that size, and the lane would
  not draw at all `[D]`.
- **The three status marks and the choice card's check are the deck's artwork at one bit** — `components/widgets/marks/make_marks.py` box-averages
  the 128 × 128 art, thresholds it at half and packs it as LVGL's A1, so a mark draws solid in the ring or the box that
  holds it: a check 26 × 18 in a checkbox's mark, the status block's check, clock and link-off 57 × 41, 73 × 73 and
  73 × 68. FolloUp has no icon set; the person's decision was the status block's three marks, the choice card's check is a fourth, and these four are the widgets component's alone, each beside its word (DESIGN →
  Components → Icons).
- **The art is the earlier firmware's one-bit pictures, not glyphs** (`widgets::MakeLogo`, `MakeIllustration`,
  `widgets/art.h`), the kit's second marks pipeline: `marks/make_art.py <the earlier firmware's folder>` writes
  `marks/art.c`.
  - **The wordmark**: the array `logo_followup` is 260 × 93, ink where a bit is set, drawn by `widgets::Logo::kFollowUp`.
    `logo_followup_half` is 130 × 47, drawn by `Logo::kFollowUpHalf`; each of its pixels is ink when at least two of its
    four source pixels are. The source is the earlier firmware's `kFollowupLogo`, in its
    `components/project_assets/generated_epaper_logos.cpp`.
  - **The six Welcome illustrations** come from the earlier firmware's `assets/images/slide1.png` to `slide6.png`
    (431 × 362). Their baked-in words are erased. Each is scaled by box average (0.909, 0.80, 0.909, 0.866, 0.886 and
    0.851) to 392 × 329 at most and thresholded at half.
  - **Strips**: each illustration is cut into four strips that stand flush in one object, because the host renderer drops
    one large A1 image.
  - **Storage**: each picture is LVGL's LZ4 image (`LV_IMAGE_FLAGS_COMPRESSED`), 6,425 bytes for 93,157 bytes of rows.
    LVGL's decoder unpacks it to the same rows as it opens the picture to draw it.
  - **Settings**: `LV_USE_LZ4` and `LV_BIN_DECODER_RAM_LOAD` are set in `sdkconfig.defaults` and in `tests/host/run.sh`'s
    `LVGL_CONF`; without them `art.c` does not build.
  - **Drawing**: each is drawn solid in `text-primary`. Welcome re-letters the erased words in `caption` from the compiled
    fonts; the places are `welcome.cpp`'s label tables, listed in FOLLOUP_UI_PORT §18. `make_art.py`'s `CARDS` table holds
    the old slide coordinates they started from, and its places are not emitted.
  - **Layering**: the art compiles into the widgets component alone, which already holds `marks`, so the layering rules
    stand as they are (APP_ARCHITECTURE §2).
  - **The approved art**: the assets equal the approved Welcome mock 6's, byte for byte. The kit page shows them, each a
    focus stop there so the page scrolls to it `[HOST]`.
- **A clone cannot regenerate `art.c`.** `make_art.py` reads the wordmark and the six PNGs from the earlier firmware's folder (`folloup-sticky`),
  which is outside this repo; `marks/art.c` is committed, and a change to the art needs that folder.
- **The toast's three marks are the person's own PNGs, kept in the repo.** `marks/source/` holds `info.png`, `task_alt.png` and `warning.png`,
  the person's Material Symbols art at 32 × 32 (weight 600). `make_marks.py` cuts them by name at the 32 px art box (`spacing.xl`, the toast's mark slot).
  Ink is where the area-averaged alpha is at least 16 of 255 (`TOAST_COVER`, the person's "Heavier cut", 2026-12-25), then trimmed.
  The marks are `glyph_toast_info` 28 × 28, `glyph_toast_done` 28 × 28 and `glyph_toast_warning` 28 × 25.
  Swapping the art is replacing the three files and running the script again; nothing else changes.
  `ToastKind::kWait` and `kInfo` draw the info mark, `kDone` the task mark and `kError` the warning (`MarkOf` in `toast.cpp`).
  The gap from the slot to the words is `kToastGap`, `spacing.step-gap`, 12 px. `kDone` and `kInfo` sound `sound.success` (`ToastSoundOf`). DESIGN → Exceptions → The toast's marks.
- **BYTE-90's glyphs are its art at one bit** — the ten in `make_marks.py`'s `BYTE90_GLYPHS` on the 44 px art box, and the rest
  (`BYTE90_ALONE`, `BYTE90_EYES` and the signal) each on a box of its own from the same PNGs. The signal in three strengths is 42 × 32 each, cut on
  their shared ink box so they register over one another. The padlock is 32 × 40, cut at the 44 px box like the rest. A 40 px glyph on a network row's
  32 px facts line would clip 4 px a side. So the row draws a 23 × 28 variant, the same art through the same rule at a 31 px art box
  (`glyph_lock_small`, the approved `network_row_lock_mock1.png`). It stands whole in the line with 2 px above and below, its ink centre
  "Locked"'s and `spacing.sm` to the word's box, 10 px ink to ink (held by `network_row_lvgl_test.cpp` on the frame).
  A check is 30 × 22 for a row's facts line, and the dropdown's chevron 18 × 34.
  The two eyes are 34 × 30 on one shared box, cut at the 36 px art box `EYE`. They stand whole in a field's 34 px
  button, touching its sides, with 2 px clear above and below. A larger box clips them; a smaller one is too small to
  read. 36 and 34 are the eye's own sizes, the person's D (2026-12-22), not tokens. `text_input_lvgl_test.cpp` holds
  the fit.
  The Wi-Fi screen's network line has its own three, last in `marks.c`, at a 28 px art box: the signal 28 × 21 on one shared box, the padlock 20 × 26 and the check 28 × 20
  (`glyph_row_signal_*`, `glyph_row_lock`, `glyph_row_check`; `wifi_marks_mock1`, option A). The check is scaled to the signal's width at half coverage; none of the three has a pixel outside a 2 × 2 block.
  They are cut by one rule (`make_marks.py`'s docstring and DESIGN → Components → Icons). An ink pixel is where the area-averaged alpha is 16
  of 255 or more, the earlier firmware's threshold. Close and Refresh are cut at 112, about half, to bring their 6 px strokes to 4.
  The Wi-Fi glyphs are cut by the same rule as the rest, from the earlier firmware's 44 px art at the 32 px box for the status bar's four. Every stroke
  is about 4 px, the cut ones 3 to 6 at the joins and the Wi-Fi arcs up to 6, none under `spacing.stroke.hairline`; a fill is exempt. The ten:
- **The ten glyphs are BYTE-90's art at one bit on the 44 px art box** (`spacing.icon`), made by the same script from
  `byte90-series3/assets/icons` (a second repository this repo does not hold). They are: an arrow 31 × 30 ink, a cross
  30 × 30, play 21 × 26, pause 26 × 30, stop 24 × 24. The rest are the speaker 36 × 32 and with a slash 38 × 38, a check 30 × 22, the
  microphone 28 × 37 and a refresh 32 × 30. The types `Glyph` and `IconAction` are in `include/widgets/glyph.h`. A glyph outside the
  closed set of DESIGN → Exceptions → The icon button does not compile as an `IconAction`. Every ink pixel but a few diagonal
  join pixels is in a 2 × 2 block, so no stroke is under `spacing.stroke.hairline` `[D]`. A button's glyph is a child
  image recoloured to its words' colour (`detail::NewMark`), and from the disabled state it takes `text-disabled`, which
  the button passes down (`LV_OBJ_FLAG_STATE_TRICKLE`). The ink to the first letter is 15 px of white on the host render, the
  font's glyph offset taking one of the 16 `[HOST]`. A half button holds 7 characters beside a glyph (28 + 16 + 7 × 18 = 170)
  and `Refresh`, the widest, fits.
- **A disabled control is one rule built in one place** — `detail::DitherWhenDisabled` (`src/internal/base.cpp`): the face
  the light dither, the reserved edge transparent (its width kept, so nothing moves) and the words `text-disabled`, which a
  child label inherits; no rim object draws the edge.
  - **The black parts are white parts knocked out of the face**: a toggle's thumb on either end, a chosen segment item, a
    slider's fill.
  - **What stands on a white part is `text-disabled-page`**: a chosen segment item's word, and a slider's knob and its value
    while it fits in the fill (on the track it is `text-disabled`).
  - **A radio row's or choice card's dot or check** on its white mark, which has no edge, is `text-disabled-page` too, a
    build decision the draft left open.
  - **A row's own name and state word** are `text-disabled-page`. A setting row sets each word's colour itself, since a
    label's own colour outranks its parent's disabled style. The reason stays solid `caption`.
- **A focused control comes into view at once, by the theme (`ui::ShowWhenFocused`)** — LVGL's own scroll on focus
  animates, which the glass would draw frame by frame. So a tappable `widgets::MakeListRow` and every widget's `JoinGroup` take
  `LV_OBJ_FLAG_SCROLL_ON_FOCUS` off and scroll the pages round the control without animation. The nearest page that
  scrolls then moves a little further, so the ring (4 + 6 px, open for editing) is in view too. A list view's rows
  name their list, so the page behind brings the whole list into view and the list turns its own pages: a row never
  scrolls the band `[D]`.
- **BYTE-90's network row, dialog, dropdown and pager are built from the approved drafts.** Each is built from the repo's own rows
  and buttons, in tokens.
  The **network row** (`widgets::MakeNetworkRow`) is the home row's shell: 80 px, `rounded.lg`, 16 either side and 8 above and
  below. Its name is `caption`, 342 px wide: the row's 400 inside its padding, less the 42 px signal glyph and a 16 px gap. That
  holds 21 characters, then three stops. The facts line is `caption`, 32 px high, with `spacing.sm` between a glyph and its word
  and `spacing.lg` before the second fact. The signal glyph is a 42 × 32 canvas, alone and with no word (DESIGN → Exceptions → The
  signal glyph without a word), centred on the row's height and floating at the right end. The unlit bars are the strongest glyph
  recoloured `ui::Fill(band)`, the dark dither on the inverted row, under the lit glyph on the same canvas.
  On a V1.0 and a V2.0 the unlit bars read as faint grey strokes, so the 2 px outline is not needed `[SEEN]`.
  The **dialog** (`MakeDialog`) has outline 4, `rounded.md` and `spacing.lg` inside. Its title is `label` and its message `body`.
  The title stands `pair-md` (16) over the message between their own boxes, and `group` (24) over the buttons. The two half buttons
  are 180 px wide and `spacing.item` apart, Cancel at the left and the action at the right: Cancel is made first, so it is the first stop
  and a destructive dialog, which opens on Cancel, reaches the action in one step `[HOST]`.
  The **dropdown** (`MakeDropdown`) is a value row with the chevron `spacing.md` after the value, in the text input's frame.
  The 3 px edge the row reserves is drawn (`stroke.default`, `rounded.xl`) at rest and focused, and not while it is disabled.
  `DropdownName::kAbove` puts its name above it in the frame, as Time's zone does.
  That name is `caption`, `pair-sm` 8 over the field, with the row's own name hidden and its value left in `text-primary`.
  While it is disabled, its reason stands under it a page gap.
  The host render of the built dropdown, at rest and focused, is pixel for pixel the approved Time draft but for one pixel
  of the label's T, which the draft's clipped label cut `[HOST]`.
  The **horizontal pager** (`MakeHorizontalPager`) is a band 448 × 80 round a strip of 64 px items. A page holds whole items to
  432 px, and the next page starts a full view (448 px) on, so no item peeks at the edge. "1 of 2" stands alone in `caption`,
  `text-secondary`, 26 px, left-aligned at the strip's left edge and 16 px under the chips, with no page dots. Its host test checks
  the words, their place and that nothing else stands there `[HOST]`. The host renders beside each draft are in the task's
  scratchpad, not the repo.
- **The roller is built from the pure rules in `roller_rules.h`** (`widgets::MakeRoller`, `MakeNumberRoller`; its behaviour is
  DESIGN → Roller).
  - **The face** is white, `rounded.lg` and 112 tall: rows of 32 (`xl`), 48 (`2xl`) and 32. The neighbours' `caption` and the
    value's `label` are each centred in their row.
  - **The width** is the frame's, which is its row's share: `flex-grow` 1 in a flex row, `spacing.sm` apart. Three share the
    content's 432 as 139, 139 and 138, as LVGL rounds. The width follows the frame through `LV_EVENT_SIZE_CHANGED`.
  - **The name** is `caption`, centred over it, `step-gap` 12 above.
  - **The outline and the band**: the hairline outline is a floating child over the face, so the rows are placed from its top.
    The open band (`surface-chosen`, `rounded.md`, 48 high, in from the outline by `xs`) stands behind the middle row while
    the group edits.
  - **A step** changes three labels' words and nothing else `[HOST]`.
  - **The reach**: a tap reaches 4 px beyond the face on all sides (`lv_obj_set_ext_click_area`, so 36 px on a 32 px row). It
    falls in the 12 px under the name and the 8 px between two rollers, each taking half.
  - **Mechanics that a change must keep**:
    - **A press does not focus it**: `LV_OBJ_FLAG_CLICK_FOCUSABLE` is off. LVGL's click focus ends an edit even on the
      control already focused, which would close it under a tap on a row.
    - **Its arrow scroll is off**: `LV_OBJ_FLAG_SCROLL_WITH_ARROW` would scroll the rows a quarter of their height on every
      step.
    - **The swipe has room**: a transparent part wider than the roller gives the swipe's claim somewhere to scroll.
    - **One truth opens it**: the group's `LV_STATE_EDITED` opens it and shows the band. Closing it reports one change when
      the value is not the one it opened on.

  There is no cancel and no footer bar.
  The footer is the screen's own while a roller is open.
  `tests/host/roller_rules_test.cpp` and `roller_lvgl_test.cpp` hold the rules and the widget on LVGL's real input — the rows' sizes,
  the name's place, the reach, the touch on each row and beyond `[HOST]`.
  The host render of Time's rollers, in the six states of Time mock 7, is pixel for pixel the approved draft with the draft's own column widths
  (139, 138, 139), and one pixel apart in two columns with LVGL's `flex-grow`.
- **The carousel is one card turned in place** (`widgets::MakeCarousel`; its behaviour is DESIGN → Carousel). The card is 432 × 580 on the
  Welcome screen: the content column's width and the rest of its height once the indicator row, which holds Skip, and the footer stand under it. Its words stand 20 px
  in from the card's edge (17 inside the outline). Under it a row `spacing.xl` (32) high holds "2 of 4" in `caption` and the page dots
  `spacing.md` after. Skip, the ghost link (`widgets::MakeLink`), stands at the row's right end. Its box is as big as the word, 64 × 32, flush
  with the card's edge at x 392–455, with no padding or edge. It takes `rounded.md`, so its ring is a rounded rectangle and no pill.
  Its hit area is padded by an `lv_obj_set_ext_click_area` of `LinkReach()`, 20, to 88 × 64, `spacing.target` high. That spans the 32 px
  row plus the content column's `spacing.md` above it (the card's gap) and below it (the column's padding), from the card's lower edge
  to the column's bottom edge. The row's ring reach is widened to `LinkReach()` so the ring is not clipped.
  The footer's Back and Next are 133 wide at x 173 and 322, `spacing.md` apart, placed in the second and third of three slots. So Next
  never moves, and hiding Back on the first card leaves its place empty. The stops join the group Skip, Back, Next.
  A turn sets the card's title and words, the counter,
  the dots, the card's illustration (the previous card's is hidden and this card's shown), Next's label and Back's visibility in one LVGL frame, so a V2.0 draws one partial; hiding Back hands the ring to Next
  (`router::SetHiddenHandingFocus`). The swipe is the pages' horizontal claim on the card, which has an invisible part wider than itself for
  the drag to go to. Skip leaves at any depth, the root included; holding OK does not leave (it records, DESIGN → Focus and input). The host render of the built screen is pixel for pixel the approved draft `[HOST]`.
  That holds for cards 1, 2 and 4, with the ring on each stop, on a partial and on a full refresh.
  The test in `tests/host/carousel_lvgl_test.cpp` drives it with a scripted finger and the buttons, and pins Skip's box, its tap rectangle to the pixel and the
  focus order `[HOST]`. FolloUp's Welcome screen is built on it.
  `CarouselOptions` lets a screen set the title's and the words' roles, the gap between them and the card it opens on (`first`). The dots and the card are made on that
  card. LVGL lays a dot's width out from its state only once the first frame is drawn, so a turn before it would leave the dots stale. A card may carry
  a `CarouselIllustration`. Its picture stands in a holder 392 wide and as tall as the picture, on the card's inner foot, at the left or centred.
  `caption` labels stand over it, and `CarouselPicture` reads the holder. The carousel test pins the options and the holder `[HOST]`. Welcome is the one screen that uses them (FOLLOUP_UI_PORT §18).
- **A row's content is centred on its height** — one line or more (DESIGN → Components → The kit). LVGL sizes a flex
  track to its tallest child, so a row's `min_height` alone pads below its content. The pattern that holds is a content
  column that takes the row's height and centres its lines (`setting_row.cpp`, `select_sheet.cpp`). A row with a fixed
  height centres its track (`value_row.cpp`, `widgets::MakeListRow`). `tests/host/row_centring_lvgl_test.cpp` builds
  every row kind on LVGL's real layout and fonts, with one line of content and with more. It asserts the content
  block's centre is within 1 px of the row's for toggle, toggle icon, checkbox and radio button rows (one line, two,
  disabled with a reason), value rows, the dropdown, home rows and radio rows. It does the same for choice cards, radio
  rows of one to four lines, detail rows of one to three, a list view's band cut to its page's rows, network rows (in a
  list view too) and the select sheet's options (one line, two, three) `[HOST]`. Every row measured an offset of 0 px on
  2026-11-21, and an option row whose column lost its minimum height measured −12 px — the test sees it.
- **A page with no row in the focus group has a stop of its own** (`list_view.cpp`'s `BuildStops`, called by `UpdateListView`; DESIGN →
  Components → The kit). The stop is a `detail::Bare` child of the list's frame — not of the band, so a row's index is still its place in
  the pages — with `rounded.lg` corners and `ui::RingOutside`, joined to the group by `detail::JoinGroup(stop, frame)`, so the page
  brings the view and the ring into view as a row's does; it draws nothing at rest. It is never hidden, since LVGL's focus step skips a
  hidden object: while its page shows it has the box of the page's rows (`ShowStops`, from the first row's top to the last row's bottom,
  in the frame's own coordinates, 432 × 480 for five facts of the About screen's and 432 × 352 for four) and every other stop is 0 × 0, so
  none of it is ever on the glass and the router's "first control in view" never lands on it. Its `LV_EVENT_FOCUSED` turns to its page
  (`OnStopFocused`), as a row's does. It takes no touch (`Bare` clears `LV_OBJ_FLAG_CLICKABLE`: a swipe goes to the band as before), OK sends
  it a click nothing hears, and `LV_OBJ_FLAG_SCROLL_WITH_ARROW` is off on it and on the band. LVGL has a swap and no insert, so
  `PlaceStop` adds it at the end of the group and swaps it down to its page's place — before the first row of a later page that takes
  focus, else after the last row or stop before it. A second `UpdateListView` makes the stops anew — the old ones leave `State::stops`
  before they are deleted, since deleting a focused one refocuses another whose handler reads it — and a list of facts only puts them back
  where its first old stop stood; the first call of such a list has nothing to stand by and adds them at the end, so it is made before the
  footer's Back. A swipe moves the focus from a row or stop of the list to the new page's first row that takes focus, or its stop
  (`FocusOnPage`). `PageWords::kUnder` adds a `caption` `text-secondary` label to the frame at `spacing.md` under the view's whole height and
  makes the frame that line taller, only while there is more than one page; `ListView::words` is nullptr when not asked. The About
  screen's host render beside the draft is pixel for pixel the same on all fifteen frames `[HOST]`; the real About, twelve facts, is two pages of six, 536 px each. `tests/host/facts_page_lvgl_test.cpp`
  walks a facts screen of two pages and a mixed list of three by UP and DOWN, round the wrap, and checks the box, the ring's width, reach and
  colour against a button's, OK doing nothing, the words, that LVGL's arrow scroll stays off (the same key does scroll the band with the flag put back),
  and a second `UpdateListView` after the footer and with a stop focused.
- **A radio row's and choice card's group is the siblings that share a parent** (`choice_card.cpp`'s `detail::MakeChoice`, shared by
  `radio_row.cpp`).
  - **One `LV_EVENT_CLICKED` listener, added first**, so a caller's own listener sees the group settled.
  - **Its user data is a tag**, one-of-a-set or any-number. A sibling is told by finding that listener, so the object's own user
    data stays the caller's.
  - **A click on a disabled one is ignored**, and a click on the chosen one sends nothing.
  - **A click on another one** clears the group's other tagged children and then sends `LV_EVENT_VALUE_CHANGED` on itself.
  - **A card of any number** flips and sends each time.
  - **`SetRadioChosen` and `SetChoiceChosen`** set the state, clearing the group when they choose, and send nothing.
  - **`tests/host/choice_group_lvgl_test.cpp`** drives OK and a tap through the real input.
- **The kit page shows every widget on the glass** (`tests/host/kit_page.cpp`, route `kit`, host-only), each with a disabled sample where it can be disabled.
  - **Buttons and rows:** buttons, buttons with a glyph, icon buttons, toggle rows, toggle icon rows, checkbox rows, radio button rows, rows, chips and segments.
  - **Progress and choice:** progress, step and page dots, radio rows, choice cards and sliders.
  - **Lists and text:** a paged list view and text view, and Wi-Fi network rows.
  - **Overlays:** the failed-join dialog, the keyboard opened from two buttons, and dropdowns that open the select sheet (three options, eight with a long one, and a disabled one).
  - **Pickers and pagers:** rollers (Count stops, Hour and Minute go round, the footer unchanged while one is open) and a horizontal pager of chips; the carousel has its own Welcome screen, and the section view (§10.4) its Settings.
  - **Status blocks.**
  - **Checks:** `tests/` has no check of the widgets, only of the dither's words (§4) `[D]`; the host render of each beside the draft is the gate-2 picture.

## 10. Paging and the swipe

### 10.1 Pages

- **A list's pages are whole rows that fit its view** (`list_view.cpp`'s `Repage`): the band's view is `rows_per_page` rows of the
  nominal height and the gaps between them, and each page takes the rows that fit it, the next page starting with the next row.
  Rows of the nominal height make `rows_per_page` of them a page, as always; a row that grew with its words (a select sheet's
  third line) takes the room of more than one and a page holds fewer. The room under the last page's last row is what its first
  row's top and the view leave, so every page is as tall as the first.
- **A horizontal pager's pages are whole items that fit `spacing.content`** (`horizontal_pager.cpp`): the band is
  `spacing.content` + 2 × `spacing.sm` wide, each page starts a band's width after the last one's start (a margin on its first
  item) so no item of the next page shows at the edge, and a turn scrolls the band to `page` × 448 px at once.

- **A list view and a text view hold whole pages and turn them whole** (DESIGN → Layout → Paging): the band is a
  scrollable LVGL object with room added under its last page, so every page is as tall as the first and nothing ever
  scrolls back to fill the glass; a page turn is a jump of the band's scroll to the page's first row or line, drawn in
  the next refresh. A list's page is `rows_per_page` rows, `spacing.md` apart; a text view's is its `lines` of
  `caption-loose` less one, the last line of a page the first of the next.
- **A text view's words stand `spacing.sm` inside its view on every side.** The view is `lines` × 30 + 2 × 8 px tall and
  the full 432 px wide. The band that holds and clips the words is the inside of that, 416 px wide and `lines` lines
  tall, at an 8 px inset. A band that is the view itself would show a part of the next line in the inset. The band is
  the focus stop and draws the ring `spacing.focus-offset` + 8 px out from its own edge (`ui::RingOutside`'s `inset`), its
  corners `rounded.lg` less 8. So the ring stands where it would round the view, the focus ring's radius and weight
  unchanged: 4 px, or 6 px open for reading. The first glyph is 8 px inside the view, 12 px from the ring's inner edge and
  16 px from its outer edge when focused (18 open) `[D]`. At 416 px of 16 px characters a line holds 26 characters.
  The content's 660 px hold 16 lines of 40 px with the two insets, 15 new lines to a page. The view's box and the ring
  beside it are brought into view as one (`ui::ShowWhenFocused`'s `show`), and the scroll indicator stands 1 px clear of
  the 6 px ring `[D]`.

- **A horizontal swipe is the same decision with the axis swapped** — `ClaimSwipe(band, turn, SwipeAxis::kHorizontal)` reads the
  band's `scroll_x`: a finger moving left is positive, so it turns forward, and the pure rule in `swipe_rules.h` is unchanged and
  tested by the same `swipe_test.cpp`. Only the band's own axis is taken (`LV_OBJ_FLAG_SCROLL_CHAIN_HOR` off): a vertical drag that
  starts on the strip chains to the page behind, which is the page's.

### 10.2 The swipe's decision

- **A swipe is read on lift, by `widgets::detail::ClaimSwipe`** — the band is made the object a vertical drag claims, so
  the page behind never scrolls by a pixel (no scroll chaining, no momentum, no gesture bubbling; the touch check's
  `touch-exception` marks that line). LVGL reads a drag after its own `LV_INDEV_DEF_SCROLL_LIMIT`, 10 px. Each move is
  logged with its time and the net travel so far, finger up positive, and the band is put back where the page keeps it at
  once, so nothing moves under the finger and the page lands in one refresh after the lift. LVGL's `LV_EVENT_GESTURE`
  is not used: it does not fire while another object scrolls, and the kit page scrolls by pixel beneath its views.
- **The decision is `PageTurn` in `components/widgets/src/internal/swipe_rules.h`**, a pure function tested on the computer
  by `tests/host/swipe_test.cpp` (`bash tests/host/run.sh`). The thresholds are in the token header and hold
  under a finger on a V1.0 and a V2.0 `[SEEN]`:

  | Rule | Value | Token |
  | --- | --- | --- |
  | A swipe commits by distance | the net travel is at least 64 px, one target, however slowly | `kTouchSwipeDistance`, from `spacing.target` |
  | or by a flick | the net travel is at least 24 px **and** the finger moved at least 12 px the same way in the last 100 ms before the lift | `kTouchFlickDistance`, `kTouchFlickMovement`, `kTouchFlickWindowMs` |
  | The window slides | it is the movement between the position 100 ms before the lift and the position at it, from a ring of the latest 32 moves (time, net travel); a move exactly 100 ms old is inside | `Drag`, `MovedWithin` |
  | A finger that rested places | nothing moved in the window, so there is no flick, however fast the drag was before it | |
  | A pull-back places | the net travel counts moves back, so a drag pulled back under 64 px turns nothing, and a flick the other way is not this swipe's | |
  | One swipe, one page | however far or fast; up is +1, the next page, and down is -1 | |

### 10.3 The lift, the ends and who owns a drag

- **The lift is `LV_EVENT_SCROLL_THROW_BEGIN`, not the end of the scroll** — LVGL sends it to the scrolled band as the
  finger leaves, inside the touch read, so the window ends at the lift. `LV_EVENT_SCROLL_END` comes later, from the throw's
  animation callback, after whatever the task was doing — a refresh of a second or more — and would read a flick as a finger
  that rested. The drag's moves are read only while `lv_indev_active()` holds this band as its scroll object, so a key's or
  a focus's scroll, and the scroll LVGL makes from that animation callback, where there is no active input device, are
  never a drag `[D]`.
- **The swipe's own scrolls are left alone** — the put-back under the finger and the page turn are made with
  `lv_obj_scroll_to_y`, which sends the band `LV_EVENT_SCROLL_BEGIN`, `LV_EVENT_SCROLL` and `LV_EVENT_SCROLL_END`, the
  same events a finger's drag makes, while the finger still holds the band. A `settling` flag, set around each of them,
  has the three handlers return at once; without it the put-back began a drag, which put the band back, and so on until the
  stack ran out. `tests/host/swipe_lvgl_test.cpp` drives LVGL's real input and scroll code with a scripted finger and
  checks it: scroll events never more than two deep, a 64 px drag (a finger's 73: LVGL's scroll limit keeps 9 of its first
  px) turns exactly one page and 63 does not, the page stays turned, the next swipe starts from it, a flick turns, a scroll
  with no finger is left where it went (`bash tests/host/run.sh` builds LVGL from `managed_components` once, into
  `build/host/lvgl`) `[D]`.
- **A drag that began on a disabled child is read at the end of the scroll** — LVGL sends no release and no
  `LV_EVENT_SCROLL_THROW_BEGIN` for a disabled object, only the `LV_EVENT_SCROLL_END` its throw ends with, which carries the
  input device (LVGL's own scrolls carry none). The drag is decided there, once: its distance is exact, and a flick at its
  end may read as a finger that rested if the task was busy since the lift. The test drives it too `[D]`.
- **The ends and the refresh** — at an end nothing turns, nothing wraps and nothing resists (the buttons wrap), and the tick
  sounded at the press is the answer. A swipe made while a refresh holds LVGL's task is read when the task runs again;
  what the glass then does is for the device walk `[?]`.
- **Who owns a drag** — the band owns a vertical drag that starts on it, on a row or between rows: the tap is cancelled
  and the page turns on lift. A slider has no drag of its own: a vertical drag that starts on one is the page's, and the
  slider's release after it sets nothing (below); a horizontal drag on a slider is its value, landing on lift — on the track,
  its hit area or within `spacing.md` of them. A lift farther off is slide-off: the router cancels the press
  (`router::CancelOnSlideOff`, [APP_ARCHITECTURE §7](APP_ARCHITECTURE.md#7-screens-routes-and-focus)), the slider hears `LV_EVENT_PRESS_LOST` and keeps the value it had when the finger went
  down (saved on `LV_EVENT_PRESSED`). `tests/host/slide_off_lvgl_test.cpp` checks both `[HOST]`. The page
  behind a view — the kit page, which scrolls by pixel beneath them — never takes a drag that starts on a view, and takes
  any other.
- **A slider's release is not a tap after a drag** — a touch that scrolled anything leaves the track's value alone
  (`lv_indev_get_scroll_obj`), so a vertical drag that began on a slider never sets it.

### 10.4 A section view's positions

**A section view moves by rows, never by pixel** (`section_view.cpp`, DESIGN → Layout → Paging).

- The sections are the band's children, stacked, and a section's own children are its items, their heights set by the
  screen. A position is an offset that is an item's top: 0, then each item's top in turn, up to the first that shows the
  end whole. A label straight in a section and a rule are no step: they belong to the item above. The band is padded to
  let the last position stand (`SectionViewSpare`, which the screen audit leaves out of a padding).
- A stop's focus moves the view in the ring's refresh (`OnStopFocused`), only as far as keeps it and the stop on each side
  of it whole; the first stop goes to 0, the last to the last position, and a disabled or hidden stop is passed over. The
  view never moves for a finger's focus. `ui::ShowWhenFocused` only keeps LVGL from scrolling to a stop on its own.
- A swipe moves the view to the furthest item's top within a screenful less one toggle row (`spacing.target`, 64 px;
  532 px on Settings, which reaches its end or its top), clamped, and
  sounds `sound.at-end` at an end. With focus in the view, it stays if its control is still whole, else goes to the first
  enabled control whole in view, with no ring; with focus on a footer tile, it stays there.
- An item whose top has gone off the view is not drawn (opacity 0), so nothing of it shows in the ring's reach under the
  title. A control the view cuts at its foot takes no tap until whole (`LV_EVENT_HIT_TEST`).
- Unlike a list view's, the band is never cut short: what comes next shows cut at the foot, and a swipe starts anywhere in
  it `[HOST]`: `settings_lvgl_test.cpp`.

## 11. The keyboard

### 11.1 Pages and keys

- **Pages and keys are data** (`components/widgets/src/internal/keyboard_pages.h`): six rows of six slots on four pages — letters in the
  order of the alphabet, capitals, digits with common punctuation (123) and the rest of the punctuation (#+=) — each key one slot
  or two joined; a row with no keys (the symbols page's fourth) draws nothing and holds no stop.
  A slot is `spacing.target`, 64 px, and the gap `spacing.key-gap`, 12 px: six slots are 444 px across, 18 px from each side of the
  glass, and six rows 444 px down, from y 128 under the status bar's 44 (the field's slot 16 down, the count line 88). The bottom
  row is three keys of two slots each, 140 px — Shift (the word alone, no glyph), 123 (ABC beside the letters; #+= and 123 on the
  symbol pages' first slot) and Space — so each label, at `label`'s 18 px a character, stands centred with 25 px either side
  (Shift, Space) or 43 px (123, ABC, #+=); the three stand in slots 0, 2 and 4 on every page, so a page switch keeps the place.
  `tests/host/keyboard_pages_test.cpp` checks the geometry, the equal bottom row, that every letter and every printable ASCII
  character is on a page, and that no page types one character twice `[HOST]`.
- **The number pad is a fifth page** (`KeyPage::kPad`, `KeyboardKind::kNumberPad`): BYTE-90's four rows of four, `1 2 3 −`, `4 5 6 +`,
  `7 8 9 Del`, `. 0 , OK` (`ui_keyboard.cpp`'s `kNumberMap`), the `slot` a column.
  Each key is (432 − 3 × 12) / 4 = 99 wide and (444 − 3 × 12) / 4 = 102 high (`kPadKeyWidth`, `kPadKeyHeight`, from the
  tokens).
  The keys are `key-gap` 12 apart both ways, from x 24 across the content.
  The rows fill the letter pages' 444 px grid, which starts at y 140 under the status bar's 44.
  The count line's 32 px, gone, are the grid's, `md` 16 under the field's 64. A digit is white inside the 3 px edge; − + Del . , OK are `band`, no edge, all in `label`
  (Del measures 54 px of ink in 99, where "Delete" would not fit). Black on `band` is the pair `thumb` on `band` already in §2.2 (9.04 : 1
  on a full refresh, 21 : 1 against the dither's white pixels on a partial). Del's accessible name, "Delete", is `KeyDef::name`; it is never drawn.
  OK (`KeyKind::kDone`) answers true; the footer holds Cancel alone, centred, and there is no action. A digits-only pad (`digits_only`)
  keeps − + . , in place, on the one disabled look, out of the walk and deaf to a touch (`KeyEnabled`).
  The test `keyboard_pages_test.cpp` checks the map, the 99 × 102, the full widths and heights, no page key and the disabled four.
  The test `text_input_lvgl_test.cpp` checks the walk (sixteen keys and Cancel, twelve and Cancel when digits only), typing, Del,
  OK and Cancel on LVGL.
  The host render of the built pad is pixel for pixel
  number pad mock 4 in all eight states, on both refreshes `[HOST]`.
### 11.2 The walk

- **A key is the focus stop, a row is not** (the person's decision: no row level): `widgets::OpenKeyboard` makes each key a
  plain object with `ui::RingOutside`'s one ring, `spacing.stroke.focus` 4 px and `spacing.focus-offset` out, so a key's ring reaches
  8 px and leaves 4 px of the 12 px `spacing.key-gap` clear; no key is ever `LV_STATE_EDITED`, and the group is never put to editing, so
  `input.cpp` sends UP and DOWN as focus moves. `BuildWalk` puts the stops in the group in the order of the glass: the field, its
  button, every key row by row from the left, Cancel, the action. A page switch makes the keys again, so it makes the walk again
  and puts the focus back on the key of the same row at the nearest slot — the place is kept; the old keys first leave the
  keyboard's own group (`lv_group_remove_all_objs` on its overlay's group), so none is deleted while focused.
- **Hold OK records** ([DESIGN → Focus and input](../DESIGN.md#focus-and-input); the hold is `OkHold`'s, [§5](#5-refresh-and-feedback)) and never types
  and never cancels: the keyboard's way out is its Cancel on the glass, which answers false, from any stop, with no row to leave.
### 11.3 Typing and the field

- **A press types once however long it is held**: the keypad read sends a key on release and a hold is taken as a hold (§5), so a
  hold never types a character.
  A touch on any key types it on `LV_EVENT_CLICKED`, the release on the key.
  A finger that slides off, past the key's hit area and `spacing.md`, gets the router's slide-off and sends
  `LV_EVENT_PRESS_LOST`, which cancels it (WCAG 2.5.2).
  The tick still sounds on contact, in the input task.
  Shift, 123, ABC and #+= act the same way. Delete removes one character; a press past `max_length` ticks and types
  nothing.
- **The text is the field component's** (the person's decision): the keyboard keeps none, and calls `KeyboardTarget` — `append`,
  `erase` and `text` — for a character, Delete and what has been typed; a slot `spacing.content` × `spacing.target` stands at
  the field's place for it, `SetKeyboardTarget` sets the target once the field is made in the slot, and `KeyboardTextChanged`
  tells the keyboard the text changed another way (§11.4). The count line under the slot reads the text
  ("3 of 8 characters needed", then "9 characters"), the action is disabled (the one disabled look) until
  `min_length`. It names the count line as its reason with `widgets::LinkDisabledReason`, which draws nothing, and the
  screen audit's disabled-reason check (`tests/host/screen_audit_lvgl_test.cpp`) reads that line as its reason. The
  88 px between the last key row and the footer is white (DESIGN → Components → The kit: no hint line), which keeps
  the keys' rings clear of the footer's.
- **The typing-only partial count is §5's**; the keyboard is a full-glass overlay (APP_ARCHITECTURE §7): `OpenKeyboard` makes its
  screen, opens it on the router's overlay stack — which loads it, a new screen, one partial on both boards —
  and builds the keys into the overlay's group. Closing it — the action, Cancel — sets the counting back to every
  partial, closes the overlay, which brings back the page it opened over as one full refresh and focus on what opened it,
  ringed when it carried the ring, deletes its screen after the event, and then answers `done`. The page under it is kept, not built again.

### 11.4 The field

- **`widgets::MakeTextInput` and `MakePasswordInput`** (`components/widgets/src/text_input.cpp`; the person's decisions on `input_mock2`):
  a `lv_button` frame `spacing.content` × `spacing.target`, white, a `spacing.stroke.default` outline, `rounded.xl` (16; the base 12
  would leave the button's corner and its ring off the frame's corner centre), the words in `label` 16 px in from the edge
  (`spacing.md`), a placeholder in `caption` 8 px (`spacing.sm`) after a still caret 3 × 36. The typed area runs from 16 px in to
  the button's hit square, 352 px: `(352 − 3) / 18` is **19 characters**, and a longer value shows its last 19, the caret in view.
  Disabled is `DitherWhenDisabled` and the words' own `text-disabled`; the trickle flag passes the state to the row and the labels,
  since a colour a child sets for itself beats its parent's disabled style.
- **The button is the kit's icon button at another size**: `detail::MakeIconButtonSized(parent, action, variant, size, radius, words)`
  in `icon_button.cpp`, which `MakeIconButton` calls with `spacing.target` and `rounded.lg`. The field calls it with ghost, 34 px
  (`spacing.xl` + `spacing.stroke.hairline`; the person's D, 2026-12-22, the eye's own size, not a token) and
  `rounded.xl` − `kSpacingMd` = 0, a square. Its face, disabled look and group join are the icon button's own. So is its
  ring: RingOutside, 4 px, `spacing.focus-offset` out, so 8 px of reach, its outer radius 8 on the frame's corner centre.
- **The button stands 15 px from the frame's right, top and bottom edges**: `kButtonInset`, 12 px inside the 3 px
  outline. Its right edge and its 15 px click ext meet the frame's edge.
- **Its hit is the 64 × 64 square at the frame's right end**: `lv_obj_set_ext_click_area(button, (spacing.target − size) / 2)`,
  the frame's edges its own `[HOST]`. `tests/host/text_input_lvgl_test.cpp` checks the three distances and the square's
  corner points on LVGL's real layout.
- **The glyphs**: `IconAction` gains `kClear` (the cross, `glyph_close`), `kEyeOpen` and `kEyeSlashed`. The eye
  pair, `glyph_eye_on` and `glyph_eye_off`, is cut by `make_marks.py` from BYTE-90's `visible-on` and `visible-off`.
  Both share one box, 34 × 30: the 36 px art box `EYE`, the union of the two faces' ink. So the pair registers and
  stands whole in the 34 px button, touching its sides with 2 px clear above and below. The eye shows the action.
  On a V1.0 and a V2.0 the eye and the clear button read inside the `rounded.xl` corner, and the ring's white gap to the
  outline shows `[SEEN]`.
- **The password mask and the reveal**: the field keeps the real text and draws `•` (U+2022, in the font) for each character but the last,
  which is in the clear until `lv_timer` fires after `kMotionPasswordRevealDelayMs` (`motion.password-reveal`, 1500 ms, LVGL's own
  password show time). The next typing press (`InputAppend`) masks it as part of its own redraw and starts the time again; Delete, the
  eye, `SetInputText` and the field going away end it; the timer is a one-shot LVGL frees itself, stopped in the frame's delete event
  `[HOST]`. The hide is no press and never calls `NoteTyping`, so it counts none toward `kRefreshPartialLimit` (§5; it adds one to the
  uncounted ceiling), and the V2.0 draws two partials over the text per character that count one `[?]`: a gate 3 look at the field's
  ghost after a long password.
### 11.5 Wiping a typed password

- **A typed password is wiped from every working copy the field keeps** (SECRETS §5): the text is a fixed buffer of
  `kInputMaxText` (64) bytes in the field's state, never a `std::string`, which reallocates as it grows and leaves its old buffer, the
  password in it, unwiped; a buffer that never moves is wiped where it stands. `detail::SecureZero` (`internal/secure_zero.h`) is
  `mbedtls_platform_zeroize`, which writes through a volatile pointer so the compiler cannot drop it as a dead store — a plain `memset`
  before a free can be removed — and mbedTLS is a private requirement of the widgets component. It wipes the whole buffer on the cross,
  `SetInputText` and the field going away (before `delete`), and the one byte Delete frees; the visible text the field builds for the
  label (bullets, or the clear characters while shown) is a stack buffer wiped as soon as the label has copied it. **LVGL's label keeps its
  own copy of the visible text**, and frees the old copy when the text changes, leaving its bytes in the freed block; the field wipes
  that copy in place, through the pointer LVGL gives, before it sets new text and before the label goes. While the text is masked
  that copy is bullets, so only the revealed state — the eye pressed, or the last typed character in the clear — leaves the password in
  LVGL's buffer, until the next redraw, the reveal time's end or the eye. As far as LVGL allows: the copy `lv_label_set_text` makes
  itself is wiped only on the next change, and a block the allocator has moved is out of reach. `tests/host/text_input_lvgl_test.cpp`
  checks that each of those paths zeroes the buffer, and that the wipe began over the password, through a spy on the stand-in for
  `mbedtls_platform_zeroize` (`tests/host/stubs/mbedtls/platform_util.h`) `[HOST]`.

### 11.6 The field in the walk

- **The walk**: the frame is a stop (`Focusable`) on a page and in the keyboard alike, and its button the next.
  - **In the keyboard:** `KeyboardJoinField(keyboard, field.frame, field.button)` rebuilds the group so the walk is the field,
    the button, every key, Cancel, the action, and round again (it opens on the first key: DESIGN → Focus and input).
  - **OK on the frame:** the frame has no handler in the keyboard, so OK on it and a tap on it do the tick and nothing else.
  - **The cross:** the group skips a hidden button, so the cross going leaves the walk, and its handler moves focus to the
    next stop at once (`lv_group_focus_next`).
  - **Group order:** LVGL puts every button-class object in the default group as it is made, so a frame and a button join it
    by themselves and the walk is built after.
  - **Never both rings:** the frame sets no `LV_OBJ_FLAG_STATE_TRICKLE`, which would pass every state a parent takes to its
    children, `LV_STATE_FOCUSED` and `LV_STATE_FOCUS_KEY` included, and a focused field would draw the button's ring too.
    Disabled is passed by hand to the words and the button (`SetInputEnabled`).
  - **Test:** `tests/host/text_input_lvgl_test.cpp` checks, on a page and in the keyboard and for both inputs:
    - the field focused rings the field alone and the next move rings the button alone;
    - the walk's order, the wrap both ways and the place kept by a page switch;
    - joining the field leaves the group's editing off, and Cancel closes it `[HOST]`;
    - no label on the keyboard's screen is a hint at any stop.
  - **Action words:** the field keeps them for `IconButtonWords`, which a screen with a footer hint reads; the keyboard reads none.
  - **Change event:** the field sends `LV_EVENT_VALUE_CHANGED` after the eye or the cross, and the caller tells the
    keyboard (`KeyboardTextChanged`).

## 12. The select sheet

- **The sheet is the dropdown's open hook**: `widgets::MakeDropdown` installs `OpenSelectSheet` as the field's opener, so OK or a tap
  on the field opens the sheet; `SetDropdownOpener` swaps in another. A choice is `ChooseDropdown` (The choice's events,
  below).
- **Its height is a token sum** (`components/widgets/src/internal/sheet_rules.h`): 4 outline, 16, the title's 36 line box, 16, the
  rows' band (64 n + 16 (n − 1)), 16 and the foot's 96 — 488 px for four rows (top at y 312), 408 for three, 328 for two. A list of
  fewer options than a page draws only its rows. It is `spacing.content` + 2 × `spacing.edge` wide plus 4 px each side
  and a corner radius taller than the glass below it, so only its top outline and its `rounded.2xl` corners show, and the offset
  (elevation 2, §4.1) rises from the top.
- **Four rows a page, or three when four would cover the field**: the field's bottom plus the ring's 8, 8 of white and the
  offset's 6 must clear the sheet's top, so a field ending at y 290 or higher takes four, one ending between 291 and 370 three, and
  a lower one three too (never fewer: two would turn the page too often) — the title names the field. `RowsPerPage` is the rule,
  `tests/host/sheet_rules_test.cpp` checks it at both edges `[HOST]`.
- **A row is `body` in 364 px, the chosen one `label`.** That is the row's 400 inside its padding, less the check's 28 and 8, so a line
  holds 20 characters. The words wrap onto a second line and a third, each on the role's line box: 40 for `body`, 36 for `label`.
  The words column takes the row's 64 px minimum and centres its lines. A row is 64 px for one line, 96 for two `body` lines and
  136 for three (§9's centring rule and test).
  The chosen row is inverted with the check at its right end, white, 28 × 20, and no word (DESIGN → Exceptions).
  A page holds the whole rows that fit, so a three-line option can cost a page a row (§10.1). With two among seven, every page
  of the host test shows whole rows above the foot `[HOST]`.
- **It is an overlay on the router's stack** (APP_ARCHITECTURE §7): opening calls `router::OpenOverlay` before a row is made, so
  the rows and Cancel are its own group's only stops, and focuses the chosen row; the field under it keeps the page's focus with
  its ring off. Closing calls `router::CloseOverlay` — the page's group bound again, the field's ring back if it showed — then
  deletes the sheet's objects and reports a choice. Its Cancel, alone in the foot's centre, is the way out; `dismiss` is for a screen change ([APP_ARCHITECTURE §7](APP_ARCHITECTURE.md#7-screens-routes-and-focus)). A screen deleted while the sheet is open
  takes the sheet's objects with it, and their delete event closes the overlay first. A full-screen transparent catcher under the
  sheet is clickable and does nothing, so a touch above the sheet is eaten and a drag does not reach the page behind.
- **A dialog opens over it the same way** (`widgets::OpenDialog`): its two buttons are the only stops, and closing it gives the
  buttons back to the sheet's chosen row, ringed if it was.
- **The kit page** shows a dropdown of three options, one of eight whose last option is two lines, and a disabled one; opening
  the sheet and walking it is a gate 3 look for the scrolled page behind and the partial refreshes.

### The choice's events

`ChooseDropdown` sends `LV_EVENT_VALUE_CHANGED` once and only for a change, then `LV_EVENT_READY` for any row chosen,
the checked one too, so a page can tell the person picked it (Time's zone, FOLLOUP_UI_PORT §17). Cancel sends neither.

### The save sheet

The actions sheet with `no_foot` (DESIGN → Exceptions → The save sheet has no Cancel): `Height(rows, false)` swaps the foot for `spacing.edge`. DESIGN → Components → The kit → Select sheet → The save sheet gives its size and rows, which `sheet_rules_test.cpp` and `record_lvgl_test.cpp` hold.

---

## 13. The follow-up glyphs and the timeline

- **The glyphs are the earlier firmware's art through the one rule** (`make_marks.py`: area-averaged, ink at 16 of 255, trimmed).
  - The record line's transcript is 28 × 27, audio 26 × 18 and pin 21 × 28, at a 32 px art box (`spacing.status-glyph`, as the padlock's 31), so they stand whole on
    the 32 px line.
  - The Sticky's Previous and Next chevrons are 19 × 32 (The Sticky foot's glyphs, below).
  - The empty pages' pin is 42 × 56 at a **64 px art box** (`PIN_EMPTY`, DESIGN → Exceptions → The empty-state pin). Its strokes run about 6 px, 8 along the axes.
- The 24 px checkbox mark's check, `glyph_check_s16`, is 16 × 12 from BYTE-90's check by box average at half (`one_bit_cut`), 4 px clear left and
  right and 6 above and below in the box. The mocks' own cuts are byte for byte the compiled ones.
- **The record line centres its glyph and pin by their body on the digits' ink**: the rows whose ink spans half the glyph's width, put on `RecordLineDigitsCentre2()`, the
  doubled centre of the digits' ink in the 32 px line (the checkbox mark and the dot stand on it too). On a row the pin is placed by its ink `xs` before the tag, since the
  widest line, "10:42 AM · 10 s" with "To-do", leaves 5 px; on the card it has a 32 px box. The tag's words are centred by their ink with the odd pixel above, and left on
  a row and right on the card, as the two approved drafts have it (`TagRound`).
- **The timeline's pages are a sheet of one 530 px page each** (`kTimelineBand`), the window scrolled to a page and the lane's thumb on it (`UpdateScrollIndicator`),
  so no page shows a part of the next. A page is the whole rows and headers that fit, 81 px rows on a 93 pitch, a header and its gap 44, a header never alone at a
  page's foot (four rows a page for twelve recordings over four days; five under one header for 999). The rows join the focus group at the place the timeline held, whenever
  the data changes (`PlaceRows`, a swap at a time as the list view's stops); the focus handed from an old row to its new one keeps its ring (`router::DeleteHandingFocus`).
  The 999 of 999 counter fits its band (held by `followups_lvgl_test.cpp`).
- **The actions sheet is the select sheet with no field**. `OpenActionsSheet` shares `OpenSelectSheet`'s sheet: its height for the options it has
  (three: 408, top 392), its overlay and its Cancel. No option is chosen. Its answer is the option's index, reported after the sheet has closed
  and focus is back on the row.
- **The text view takes a role and a width** (`TextViewSpec`). The default is `caption-loose` across the content.
  - The Sticky's is `title` on a 36 px line, 408 wide and 13 lines high, with `FitLineBox` on each line.
  - Its words run in 392, or 380 while the view has pages, so the lane stands inside it.
  - Its thumb is the view's share of the text's own lines (`lane_by_lines`).
- **Two measures are the theme's** (`components/ui`): `ui::TextWidth(font or role, text)` is a text's advance on one line, the width every box placed by its words takes, and
  `ui::NewLine(parent, role, text)` is one line in `text-primary`, clipped, as wide as its words, on the role's line box.

### The Sticky foot's glyphs

The foot's one weight and its sizes are DESIGN's (Components → Icons); here is how the code cuts and maps them.

- **The chevrons** are `make_marks.py`'s art box `CHEVRON`, 38 px, at half coverage (112 of 255).
- **Close**, `glyph_close`, is BYTE-90's cross scaled from its ink box to `CLOSE`, 30 px, at half coverage. A cut at an art box leaves a one-pixel tick at each arm end. The cut from the ink box is square on all four ends.
- **The map:** one cross. `IconAction::kClose` and `kClear` both draw `Glyph::kClose`; the toast's error mark is the warning, not the cross (§9). A text field's 32 px clear button holds it with 1 px each side.
