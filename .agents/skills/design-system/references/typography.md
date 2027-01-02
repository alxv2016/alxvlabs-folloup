# Typography

How FolloUp's type is applied on the reTerminal Sticky's e-paper glass. It covers which text role goes where, how roles
build a hierarchy, the one face and its weights, line pitch on a pixel grid, and line length and alignment in
`spacing.content`. It also covers emphasis, figures, the Bitcount fonts compiled at one bit a pixel and the glyphs they
hold, and how one-bit type reads on e-paper. People read it to set type with reasons; coding agents read it, through the
`design-system` skill, before they draft a screen, build one or review one.

**Where it lives.** It belongs to the `design-system` skill, with the typography rules and the typography check that
apply it: [typography-rules.md](typography-rules.md). FolloUp's type scale lives in
[DESIGN → Typography](../../../../DESIGN.md#typography) and its front matter, and how the firmware compiles and draws it
in §18; DESIGN.md and the code win over this reference. Other skills own the rest:

- The `design-system` skill owns how those tokens are written into the token header and the fonts compiled.
- The `accessibility` skill owns the contrast floors and the focus model.
- The `ux-content` skill owns the words themselves, their case and their length.

**The device.** A 3.97-inch e-paper glass at 235 ppi, held as a 480 × 800 portrait, read at a glance from where the
device hangs. Its type is Bitcount Single, a monospaced pixel font, compiled into the firmware at fixed sizes and one bit
a pixel, so a stroke is solid black on every refresh.

**Stability.** Cite this doc as `TYPOGRAPHY §n`. Do not renumber; add new material under the next free number. A
section that does not apply on the Sticky keeps its number and heading, with a line that says so.

| Tag | Meaning |
| --- | --- |
| `[D]` | Derived — calculated from cited values, not measured |
| `[J]` | Judgement — a default chosen here, argued in place; no source sets it |
| `[HOST]` | Run on the computer, not the glass: the fonts and LVGL's renderer on the host |
| `[?]` | Unverified — the bullet says what settles it |

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [Principles](#1-principles) | Type is read at a glance; roles, not sizes; the compiled Bitcount scale |
| 2 | [Roles](#2-roles) | FolloUp's roles — what each is for and never for |
| 3 | [The scale](#3-the-scale) | The primitives on Bitcount's 10 px cell; what each role token holds |
| 4 | [Hierarchy](#4-hierarchy) | Size, weight, inversion and space; one top level per screen |
| 5 | [Families and fonts](#5-families-and-fonts) | One face, its weights, coverage, licence, glyphs |
| 6 | [Line height and spacing](#6-line-height-and-spacing) | Line pitch by role on the 4 px grid; no letter spacing; paragraphs |
| 7 | [Line length and alignment](#7-line-length-and-alignment) | 24 characters of `body`, start alignment, no justification, wrap before truncating |
| 8 | [Emphasis and case](#8-emphasis-and-case) | The next weight first; sentence case; no italic |
| 9 | [Numbers](#9-numbers) | Figures that keep their width, units, the clock |
| 10 | [Editorial treatments](#10-editorial-treatments) | A hero figure; one per screen |
| 11 | [Minimum sizes and a text-size setting](#11-minimum-sizes-and-a-text-size-setting) | The 26 px floor; no text-size setting |
| 12 | [Small screens and panels](#12-small-screens-and-panels) | Fewer roles, short text, the glass's own limits |
| 13 | [Type in LVGL](#13-type-in-lvgl) | Each idea in LVGL's words: `ui::Font`, line space, long modes |
| 14 | [The type spec](#14-the-type-spec) | What a draft records about its type |
| 15 | [Reviewing type](#15-reviewing-type) | What a review of type checks, in order |
| 16 | [The checks](#16-the-checks) | What the typography check and the host tests find, and what is left to read |
| 17 | [Pairing type in a component](#17-pairing-type-in-a-component) | A label and its line, a title and its description; the pairing table; hierarchy without grey or fine sizes |
| 18 | [Compiled fonts and glyph ranges](#18-compiled-fonts-and-glyph-ranges) | A font per size and weight, the ranges it holds, the placeholder, flash cost |
| 19 | [Bitmap and pixel fonts](#19-bitmap-and-pixel-fonts) | Bitcount's cell, sizes it is crisp at, whole-pixel steps |
| 20 | [One bit on e-paper](#20-one-bit-on-e-paper) | Why every glyph is one bit, strokes and weights on the glass, the two boards |

---

## 1. Principles

**Type on the Sticky is read at a glance from where the device hangs; a screen uses a few roles from the brief's scale,
each a compiled Bitcount size, and never a size of its own.**

- **Legibility at a glance decides** — the smallest text FolloUp shows, `caption` at 26 px, is large enough to read on
  the glass (§11). A size, weight or treatment that slows reading costs more than it adds.
- **Choose by role, never by size** — a screen's title is `headline`, not "40 px bold"; the role carries its font, line
  pitch and weight together, and changes everywhere at once when the brief changes.
- **The scale is the brief's compiled fonts** — every role is one Bitcount primitive built into the firmware at one
  size, weight and one bit a pixel (§18). This reference says which role to use where and how to set it, never what its
  numbers are.
- **Few roles per screen** — three sizes at most make a clear hierarchy; every extra size weakens the others.
- **Whole pixels** — a size between Bitcount's cells, a fractional line or a letter space cannot be drawn cleanly; a
  pixel font is crisp only on its cell (§19).
- **Consistency is meaning** — the same kind of text takes the same role on every screen, so a role tells the person
  what kind of text they are reading.

## 2. Roles

**FolloUp's roles each have a job; a screen uses three or four of them.**

| Role | Use for | Never for |
| --- | --- | --- |
| `hero` | A figure or a word taken in at a glance | The clock, which has a size of its own; a sentence; more than one per screen |
| `display` | One per screen at most: a sticky's words | Controls |
| `headline` | A screen's title, the first line of its content | Running text |
| `body` | Everything people read: a transcript, a summary, a note; a row's state and value words | Labels inside controls |
| `label` | A title bar's title, buttons, a row's title, a choice card's name, every option of a select sheet, a field's typed text | Sentences |
| `title` | A heading or a small chip's words; a card's words read at length | The screen's title |
| `caption` | Timestamps, the date line, a count badge's digits, a field's placeholder, a network's facts, the status band's news | Anything the person must read to act |
| `caption-strong` | The status bar's clock and percentage; a name one size under `label` over a line in `caption` | Running text |
| `caption-loose` | A text view's lines, `caption` on a 40 px line | A single line |

- **The roles are DESIGN → Typography → Scale and roles'**; `caption-regular` is in the brief and the header, and no
  screen sets it yet.
- **`body` is the reading role** — 30 px at 400 on a 40 px line, chosen for a comfortable read; every other role is
  measured against it.
- **A label is short and one line** — when a label needs a sentence, the sentence belongs in `body` (the `ux-content`
  skill).
- **`hero` and `display` are large text** for contrast — WCAG's 14 pt bold — and set one or two lines; a third line is
  `body` (DESIGN → Typography → Reading).

## 3. The scale

**A scale on Bitcount's 10 px cell; each role token holds every value it needs.**

- **The primitives are 26 px, then 30 to 80 px in steps of 10, and 100, 120 and 160 px for figures**, each at 600 and
  700, and 30 and 26 px at 400 too (`typography.scale-30-semibold` and its siblings). A role is one primitive
  (DESIGN → Typography → Scale and roles).
- **Each role token holds its size, line pitch and weight** — set together, so no screen mixes a role's size with
  another role's line (DESIGN → Typography → Scale and roles).
- **Steps between roles are wide enough to see on the glass** — 26, 30, 40, 50, 60: 1.15, 1.33, 1.25, 1.2 `[D]`. A ratio
  of 1.2 to 1.333 keeps steps in proportion (Tim Brown, "More Meaningful Typography", A List Apart); Bitcount's cell sets
  the steps here.
- **Sizes and lines land on the grid** — every size on the 10 px cell, every line to 80 px on the 4 px grid; the header
  asserts both (the layout rules).
- **Every size is a font in flash** — the scale is the list of fonts in the firmware (§18).

## 4. Hierarchy

**One thing on the screen reads first, and the order of the rest is clear from size, weight, inversion and space.**

- **One top level per screen** — one text in the screen's highest role; two equal top levels make the person choose
  where to start.
- **Change one property at a time to rank** — in a pair of texts, weight and ink first (§17); across levels, size, then
  weight. A heading that is larger, bolder and inverted has spent three signals on one step.
- **Grey is never a signal** — `text-secondary` turns black after a partial refresh, so supporting words differ by size
  or weight too (DESIGN → Colors → Roles).
- **Below 50 px, size carries the hierarchy** — Bitcount's 600 and 700 look alike there; `body`'s 400 against `label`'s
  700 is the one 30 px pair that differs by weight, and `caption-strong` over `caption` the one at 26 px (DESIGN →
  Typography → Face).
- **Space belongs to its heading** — more space above a heading than below it, so the heading groups with what it
  introduces (the layout rules' proximity).
- **The same level looks the same on every screen** — a screen's title is `headline` in the same place everywhere, so
  the person learns the levels once.

## 5. Families and fonts

**One face, Bitcount Single, in the weights the glass holds, with Noto Sans SC as its fallback for Chinese; between
them they hold every character FolloUp shows.**

- **Bitcount Single is a pixel font** — each letter built from square cells, so at one bit a pixel its strokes are the
  glass's own pixels (§19).
- **One family** — weight and size give the contrast a screen needs, and each weight is its own compiled font (§8).
- **Weights 600 and 700, and 400 at 26 and 30 px** — the Regular, SemiBold and Bold upright instances of Bitcount's
  variable font, cut with fontTools' instancer from one source (§18).
- **Every string draws in the font** — a compiled font holds only the glyphs listed for it, so a string keeps to the
  ranges (§18).
- **The licence allows embedding** — Bitcount is under the SIL Open Font License, its notice kept beside the fonts.
- **Glyphs are images, drawn at their own pixels** — the icons and illustrations of DESIGN → Components → Icons; their
  meaning is also said in words or by their place, never by the glyph alone where it matters.
- **LVGL's built-in fonts are for nothing but a debug print** — a screen's text is Bitcount.

## 6. Line height and spacing

**Reading text gets room between lines; large text gets less; every line pitch is a whole number of pixels on the 4 px
grid.**

| Text | Line pitch | Letter spacing |
| --- | --- | --- |
| `body`, several lines | 40 on 30 px, 1.33 `[D]` | None |
| `caption-loose`, a text view | 40 on 26 px, 1.5 rounded to the grid `[D]` | None |
| `label`, `title`, `caption` | 1.2 em: 36 on 30, 32 on 26 | None |
| `headline` | 48 on 40, 1.2 | None |
| `display`, `hero` | 56 on 50, 64 on 60 — tapering | None |
| Figures, 100 px and up | The height of the digits: 68, 80, 108 | None |

The ranges follow Butterick's 120 % to 145 % for running text (Butterick, *Practical Typography*), tightened for large
text, and are rounded to the 4 px grid (DESIGN → Typography → Scale and roles).

- **Large text gets less** — the line over the size never grows as the size grows: 1.2 em to 40 px, then 56 at 50, 64 at
  60, 72 at 70, 80 at 80, each never under the font's own height (`tests/host/line_floor_lvgl_test.cpp`).
- **A line pitch is the font's height plus LVGL's line space** — the line space is the pitch less the compiled font's
  `line_height`, so a block of n lines is n − 1 pitches and one font height. A single line is the font's height, about
  0.9 em: 26 px for `caption`, 29 for `label`, 27 for `body` and 58 at 60 px `[D]`.
- **A name over a detail stands on whole line boxes** (`ui::FitLineBox`): a one-line `label` is 36 px tall and a
  `caption` 32, and a block of n lines is n line pitches. A free label, `ui::NewLabel` alone, keeps the font's height.
- **No letter spacing** — it would break Bitcount's cells off the pixel grid; every character is already 0.6 em wide.
- **Line height by role and paragraph spacing in numbers** are in §17.1.
- **Paragraphs are separated by space, not an indent** — half to a full line between them.

## 7. Line length and alignment

**Running text is held to the content's width, aligned to its start edge, and wraps rather than truncates.**

- **The measure is the content** — `spacing.content` is 432 px, 24 characters of `body` at 18 px a character, 27 of
  `caption` at 16 `[D]`. The reading measure of 45 to 75 characters (Robert Bringhurst, *The Elements of Typographic
  Style*) is out of reach at a glanceable size, so running text wraps across pages of a text view (DESIGN → Typography
  → Reading).
- **Text aligns to its start edge** — left, as FolloUp's strings are left to right.
- **Centre only short text** — a button's name, a word on a card, an empty state's line; centred running text loses the
  edge the eye returns to (Butterick, *Practical Typography*).
- **Never justify** — LVGL does not hyphenate, and a 24-character line opens holes.
- **Wrap before truncating; truncate only a label whose full words are one press away** — a button, an error or a
  title never truncates; its name is shortened to fit (DESIGN → Voice & Content Strategy → Labels and states).
- **Nothing scrolls its text on its own** — a marquee is motion the glass cannot show (DESIGN → Motion → Nothing
  animates).

## 8. Emphasis and case

**Emphasise with the next weight or a size up, sparingly; FolloUp writes in sentence case.**

- **Weight first** — 700 within the role's size, from a compiled bold; below 50 px the step is faint, so a size up is
  often the clearer emphasis (§4).
- **No italic and no synthesised bold** — Bitcount is compiled upright, and LVGL synthesises neither.
- **No weight under 600 but `body` and `caption-regular` at 400** — a lighter stroke breaks up at one bit a pixel; 30 px
  is the smallest the 400's 3 px strokes keep their gaps open at (§20; DESIGN → Typography → Face).
- **Underline is rare** — the link's pressed box is its own exception; an underline is never decoration.
- **Sentence case, no capitals for emphasis** — tracking cannot open capitals on Bitcount's cells (§6); the case
  convention is the `ux-content` skill's.
- **A role's weight holds in every state** — focus, a press or a choice never makes text heavier, which would widen it
  and move the layout (the `design-system` skill).

## 9. Numbers

**Figures that change or stack keep one width; figures in sentences read like words.**

- **Every character is 0.6 em wide** — Bitcount is monospaced, so the clock, the battery, a recording's timer and "3 of 5"
  redraw the same area as they change, with no tabular setting (DESIGN → Typography → Reading).
- **Columns of numbers align on the right edge**, with the same number of decimals.
- **A unit is smaller or lighter than its number in a hero figure**, on the same baseline; formatting — times, dates,
  units — is the `ux-content` skill's (DESIGN → Voice & Content Strategy → Dates, times and numbers).
- **A font for figures holds only figures** — 100 px and up hold the space, the hyphen, the digits and the colon
  (`FIGURE_RANGE`), a fraction of a full set (§18).

## 10. Editorial treatments

**An editorial treatment is one deliberate break from the scale for one piece of content, used once on a screen; on the
Sticky it is a hero figure.**

- **A hero figure** — a large figure in `hero` with its label in a smaller role; the lock screen's clock at 160 px has
  its own size.
- **A sticky's words in `display`** — the one `display` text on its screen.
- **A treatment is a role in the brief, never a size on one screen** — a hero's font is a compiled primitive like any
  other.

## 11. Minimum sizes and a text-size setting

**The smallest text is `caption`, 26 px; FolloUp has no text-size setting.**

- **The size floor comes from the viewing distance** — a character height of at least 16 arcminutes for reading and 20
  to 22 preferred (ANSI/HFES 100-2007; ISO 9241-303), where character height is a capital's. At distance *d* mm, a
  capital of *a* arcminutes is *d* × *a* × 0.000291 mm, and × 235 ÷ 25.4 in pixels `[D]`.
- **26 px is the floor for a word on a V1.0** — 20 px read too small on the glass (agent-jam-sticky, after both on a
  V1.0), and no role is set smaller (DESIGN → Typography → Face).
- **No screen goes below it to fit more** — fewer rows, or another page (the layout rules).
- **There is no system text size and no product setting** — the scale is sized for 235 ppi at a glance; a setting would
  be a second compiled set of every role.
- **The floor is judged on the glass** — on both boards, at the distance the device is read from, by the person (the
  `accessibility` skill).

## 12. Small screens and panels

**On the Sticky, type is few roles, large and short; every role is a font compiled into the firmware.**

- **Fewer roles** — a `headline`, `body` and `caption`, with `label` in controls; a `hero` or `display` where the screen is
  a glance (§2).
- **Short text** — a glance reads a word or a figure; a transcript or a summary reads across pages of a text view (§7;
  the layout rules' pages).
- **Every role is a compiled font** — size, weight and one bit fixed when the firmware is built, held in the token
  header and drawn through `ui::Font`. A screen never names a font of its own (§13, §18).
- **The glass's limits are the type's** — one bit a pixel on a partial refresh, ghosts, a matte and a glossy glass;
  judge every role on both boards (§20).

## 13. Type in LVGL

**Type is decided once, by role, and set through the ui theme.**

| Concept | LVGL in FolloUp |
| --- | --- |
| A role | `ui::Type` — `kHeadline`, `kBody`, `kLabel`, `kTitle`, `kCaption`, `kCaptionStrong` and their siblings |
| A font | `ui::Font(role)`, the compiled `lv_font_t` for the role's primitive; `ui::Bitcount(size, weight)` for a primitive, the theme's alone |
| A label | `ui::NewLabel(parent, role, text)`, or a kit widget's words |
| Line pitch | `text_line_space` set to the pitch less the font's `line_height`, by `ui::NewLabel` and the screen's style |
| Letter spacing | None |
| Start alignment | `LV_TEXT_ALIGN_LEFT`, or centred for short text |
| Hyphenation, justification | None — start-aligned, never justified |
| Measure | The label's width, from its column |
| Wrap or shorten | The label's long mode — `LV_LABEL_LONG_MODE_WRAP` for words people read; a label's words shortened by the screen |
| A missing glyph | LVGL's placeholder box is on (`CONFIG_LV_USE_FONT_PLACEHOLDER`); what it draws on the glass is open (§18) |
| A role changed on a label | `ui::SetLabelRole` |
| A text pair's gap | `widgets::detail::Glue`, which takes back the line boxes' leading |

- **Set a role through the theme** — `ui::NewLabel(parent, ui::Type::kBody, text)`; a per-object
  `lv_obj_set_style_text_font` with a built-in font names a font of its own (Y8).
- **A label sized by content wraps only when it is given a width** — `LV_SIZE_CONTENT` grows it to one line; set its
  width from its column, then the long mode applies.
- **No scrolling long mode** — `LV_LABEL_LONG_MODE_SCROLL` and `_SCROLL_CIRCULAR` animate, which the glass cannot show.

## 14. The type spec

**A draft records each text's role, so the build has no type left to decide.**

The draft's values file (`<screen>_mock<n>.md` in the `ui-designer` skill) holds, for each piece of text:

| Field | Holds |
| --- | --- |
| Role | The brief's role — `headline`, `body`, `label`, `caption` and the rest |
| Emphasis | Any weight change within the size, and why |
| Pairings | Each text pair: the two roles, size ratio, weights, gap glued or spaced (§17) |
| Width and alignment | The label's width; start, or centred and why |
| Wrap or shorten | What happens to the longest string (§7) |
| Figures | Whether they change in place |
| Glyphs | Any character outside the fonts' ranges, and the range added for it (§18) |
| Editorial | Any treatment from §10, and that it is the screen's one |

- **The draft is drawn at 480 × 800 with the longest string**, in its partial-refresh form.
- **A size or weight that is not a role is a finding at the draft** — the `ui-designer` skill's gate 1; add a role to
  the brief, or use an existing one.

## 15. Reviewing type

**A type review reads the screen on the glass, in a fixed order, accessibility first.**

1. **Size floor and contrast** — nothing under `caption`; words black on white or white on black, or black on the light
   dither or `chrome` with the keyline (§11, §20; the `accessibility` skill).
2. **Roles** — every text a role from the brief, set through `ui::Font`, used for its job (§2, §13); no size or weight of
   its own, no primitive on a screen.
3. **Hierarchy** — one top level; three sizes at most; ranks clear by one property at a time (§4); every text pairing
   checked against §17 — size step, weights, the secondary never heavier, the glued gap against the spaced one, no rank
   by grey.
4. **The font and its glyphs** — Bitcount, with its Chinese fallback and no other face; every glyph the screen's strings
   use in the fonts (§5, §18).
5. **Line pitch** — the role's pitch; whole pixels; no letter spacing (§6).
6. **Length and alignment** — the longest string fits or wraps as the spec says; start-aligned; nothing justified; a
   button's name shortened, never cut (§7).
7. **Emphasis** — a compiled weight; no italic; no weight under 600 but the two 400s (§8).
8. **Figures** — changing figures redraw in place (§9).
9. **Pixels and the glass** — every size on Bitcount's cell; one bit a pixel; read on a V1.0 and a V2.0 (§19, §20).
10. **The draft** — the built type matches the draft's spec (§14).

## 16. The checks

**The typography check finds what a line of C or C++ shows; the header and the host tests hold the scale; reading the
glass finds the rest.**

| Check | Finds | § |
| --- | --- | --- |
| Y8 | One of LVGL's built-in fonts set on one object with `lv_obj_set_style_text_font`, not through the role's font | §13 |
| The header's `static_assert` | A type size off Bitcount's cell, or a line to 80 px off the 4 px grid | §3, §6 |
| The screen audit | More than three sizes on a view, a pair's size ratio out of range, the secondary heavier | §17 |
| The line-floor test | A line pitch under its font's own height, or one that grows faster than its size | §6 |

- **Y1 to Y7 are reserved numbers**, never reused.
- **What no script reads**: a role used for the wrong job, a hierarchy with two top levels, a primitive named on a
  screen, a missing glyph, text that truncates where it should wrap. The draft, the review and the glass find those.

## 17. Pairing type in a component

**A pair of texts — a label and its description, a title and its subtitle, a key and its value — is separated by weight
and ink first and by a small size step; the gap inside the pair is glued and the gap between pairs is spaced.**

Sources are cited by key in round brackets; their URLs are in §17.5. Ratios are derived `[D]`: the larger size over the
smaller, or the line height over the size. The figures come from phone and desktop type systems and are kept as
evidence for the ratios. On the Sticky, whose sizes step on Bitcount's 10 px cell and whose greys turn black on a
partial refresh, §17.3 governs; a pair's sizes are rounded to the fonts the brief compiles.

### 17.1 Rules

#### Size and weight

- **Separate a pair by weight and ink before size** — colour and weight "don't disrupt layout" (RUI-notes). Apple says
  to "adjust font weight, size, and color" (HIG); "a bold weight will always have more emphasis than a lighter weight
  font of the same size" (Carbon-ov).
- **Keep a pair's size step to 1.0–1.17 `[D]`** — M3 list label 16 over supporting 14 is 1.14 (M3-list). Apple Headline
  17 over Subhead 15 is 1.13 (HIG). Geist 14 over 13 and Polaris 14 over 13 are 1.08 (Geist), (Polaris). Carbon
  heading-01 and body-01 are both 14 px, at 600 and 400, so 1.0 (Carbon). FolloUp's smallest step, `label` 30 over
  `caption` 26, is 1.15.
- **Use at most three sizes on a screen, two of them large at most** (NNG-vh); at most three heading levels, two is
  better, each "the smallest change that's visibly different" (PT-head).
- **Step the scale tight for UI, 1.125–1.25, and wider (1.333+) for editorial** (Figma-scale); the small steps of Apple
  (11, 12, 13, 15, 16, 17) and M3 (11, 12, 14, 16) run 1.06–1.17 (HIG), (M3).
- **Use two weights** — 400–500 for normal, 600–700 for emphasis, never under 400 at UI sizes (RUI-tips); Apple advises
  against Ultralight, Thin and Light (HIG). FolloUp's are 400 for `body` and 600 and 700, as §8 holds.
- **De-emphasise the key, never the value** — make the label smaller or lighter, since "the data itself is what matters"
  (RUI-labels). Emphasise the key instead where people scan for it, as on a spec sheet (RUI-labels).
- **Never set the secondary text heavier than the primary** — the secondary gives way by size, ink or weight
  (Carbon-ov), (RUI-labels).
- **Make big type big by size** — Apple Large Title 34 Regular against Headline 17 Semibold (HIG). M3 display and
  headline at 400 (M3); Carbon's 42 and 54 px headings at 300 (Carbon). On Bitcount, big type is bold and untracked
  (§8, §20).

#### Space, lines and the special texts

- **Take the pair's gap from LAYOUT §7.1** — the ladder from a pair's glued texts to the group gap lives there. The gap
  grows with the larger text's size: a `display` over `body` takes more than a `label` over its line. Type owns the line
  height below.
- **Set line height by role, as §6** `[D]` — pairing numbers: one-line label 1.29–1.5 over body 1.43–1.5, small text
  1.33–1.45, display 1.12–1.2, headline 1.25–1.29 (M3), (Carbon), (HIG), (PT-keys).
- **Space paragraphs by half to a full line, as §6** — Atlassian 12 px on 14/20 and 16 px on 16/24 (Atl); 4–10 pt
  (PT-para).
- **Keep a pair's value one width, as §9** — tabular figures elsewhere (PT-fig), (Geist); Bitcount is monospaced.
- **Give a hero number a style of its own** and keep it short — M3 headline is "reserved for short, important text or
  numerals" (M3-roles); Atlassian's metric tokens are 28/32, 24/28 and 16/20, all bold (Atl).
- **Write an empty state as a short title, a line on what to do and one action**, and never show it while loading
  (NNG-empty); Carbon left-aligns it as a block and centres only the image in small tiles (Carbon-empty).
- **Match an icon to its text's weight and set it on the text's first line** `[D]` — the icon's stroke equals the text's
  stem at that weight, and it centres on the first line however many lines follow. It is derived from alignment
  practice, no source found.

### 17.2 The pairing table

| Pair | Size ratio `[D]` | Weight contrast | Ink contrast | Gap (the rungs: LAYOUT §7.1) | Line height |
| --- | --- | --- | --- | --- | --- |
| Label + description (row) | 1.08–1.14 (M3 16/14, Apple 17/15, Geist 14/13) | M3 none (400/400); Apple 600/400 | on-surface over on-surface-variant (M3-list) | lines touch inside a two-line row (72 dp in M3) (M3-list) | 1.5 over 1.43 (M3) |
| Title + subtitle (card) | 1.08–1.14 (Polaris 14/13, M3 16/14) | 600/400 (Polaris); 500/400 (M3) | subdued tone on the subtitle (Polaris) | tight, less than the gap between items (NNG-prox) | one line-height token for both (Polaris) |
| Heading + body | 1.0 (Carbon heading-01, 600) to 1.43 (Carbon heading-03 20/14); Atlassian 16/14 | weight or size, rarely both (Carbon) | primary ink for both | more above than below (RUI-notes); paragraphs ½–1 line apart (PT-para) | heading 1.25–1.4, body 1.43–1.5 |
| Eyebrow / group header + items | 0.69 (M3 overline 11 over item 16), 0.86 (Carbon 12/14) | 500 (M3) or 400 (Carbon) | variant or secondary ink (M3-list) | closer to its items than to the group before (NNG-prox) | 1.33–1.45 |
| Key + value | 1.0 common; the key may be smaller (RUI-labels) | value heavier, or key lighter (RUI-labels) | key lower in contrast; "a slightly lighter color" can be enough (RUI-labels) | key beside its value; rows spaced wider than one row's line height (RUI-notes) | one-line label, 1.29–1.43 |
| Hero number + label | 2.0 (Atlassian 28/14) to 4.0 (48/12, Stripe (RUI-notes)); TRMNL value base 38 px | Atlassian bold; M3 and Apple regular | label grey (RUI-notes) | not sourced | 1.12–1.25 |
| Empty state | not sourced | title stronger than body | not sourced | title, body, then action (Carbon-empty) | body 1.43–1.5 |

FolloUp's pairs on the scale `[D]`:

- **A row's `label` over its `caption` line** — 30/26, 1.15, 700 over 600, `pair-sm` 8.
- **`label` over `body`** — 30/30, 1.0, 700 over 400: the one 30 px pair that differs by weight.
- **`caption-strong` over `caption`** — 26/26, 1.0, 700 over 600.
- **A `headline` over `body`** — 40/30, 1.33, a heading over body, inside the table's 1.43, at `pair-md` 16.
- **A `display` over `body`** — 50/30, 1.67, a hero's step, at `pair-lg` 24.

### 17.3 Hierarchy without colour or fine sizes

**On a monochrome, e-ink, 1-bit or pixel-font display — the Sticky is all four — rank a pair by the first cue in this
list that the display can draw, and add a second only where the first is not enough.**

1. **Space and position** — needs no ink and works on any panel: proximity, enclosure and white space build the groups
   (NNG-vh), (NNG-prox); on e-ink keep elements "at the same place whenever possible" (EI2030).
2. **Weight, in whole-pixel steps** — at equal size, bold leads (Carbon-ov); Pebble gives every Gothic size (14, 18, 24,
   28) a bold, and the 1-bit Mac had a bold system font, Chicago. Pixel strokes need at least 2 px or look "wispy"
   (Playdate), so a weight step is a whole number of pixels. Bitcount's 600 and 700 differ by 10 of its 100 units, which
   shows only from about 50 px (§19).
3. **Inversion and fill** — TRMNL picks its label style by bit depth: filled on 1-bit, outline on 2-bit, underline on
   4-bit. It is the strongest cue, so keep it for one thing at a time; FolloUp keeps it for what is chosen, on, pressed
   or the one action.
4. **Size, in coarse steps** — a pixel font renders only at its design size or a whole multiple of it, so the fine
   1.08–1.14 step is out of reach. Playdate's system UI sets 20 Medium with headings at 24 Medium (1.2); Pebble uses 28
   for glance data and 18 as the minimum (1.56). Where the step is coarse, hold the weight equal and keep the big jumps
   for heroes. Bitcount steps on its 10 px cell, 26 being the one size off it.
5. **Case and tracking** — capitals for short labels only, letterspaced; on a pixel font the tracking is a whole number
   of pixels. FolloUp writes sentence case and tracks nothing (§8).
6. **Rules, outlines and underlines** — one of NN/g's enclosures (NNG-vh); TRMNL keeps outline and underline as label
   styles.
7. **Dithered grey, the weakest** — it worked on the 1-bit Mac, which dimmed items with a checkerboard; but grey flashes
   during e-ink updates (EI2030). FolloUp draws no word in a dither but a disabled control's, whose reason is in words
   beside it, and never ranks by grey (DESIGN → Components → States → Disabled).

Sources for §17.3: (TRMNL-label), (TRMNL-value), (Playdate), (Pebble), (Pebble-fonts), (Chicago), (Papyrus), (EI2030)
and (Pixel-int), in §17.5.

### 17.4 Where the sources disagree

- **How heavy a hero number is** — Atlassian sets metrics bold (Atl); M3, Apple and Carbon set large type regular or
  light (M3), (HIG), (Carbon). The default is regular or lighter, big by size; a display with no light weight takes
  weight, as Bitcount's `hero` does at 700.
- **How many sizes** — NN/g allows three (NNG-vh); Refactoring UI's scale has eleven (RUI-notes). The default is three
  on a screen; a scale may hold more, since a screen does not show them all.
- **How big a step** — Butterick wants about 1.04–1.08 (PT-head); NN/g's body-to-subheader step is about 1.3 (NNG-vh).
  The default is 1.0–1.17 inside a pair and the scale's step between levels.
- **Modular or hand-picked scale** — Refactoring UI prefers a hand-picked scale (12, 14, 16, 18, 20, 24, 30, 36, 48, 60,
  72) (RUI-notes); Figma's generator gives ratios (Figma-scale). FolloUp's scale is Bitcount's cell, with pair steps
  held to 1.0–1.17 where the cell allows.
- **Light weight for de-emphasis** — Refactoring UI says colour or size, never under 400 (RUI-tips); a UX Movement
  piece argues light weight beats light grey (UXM). The default follows §8: no light weight for reading.
- **Body line height** — 1.20–1.45 (PT-keys), 1.5 (M3), (Atl), 1.29 (HIG). FolloUp's `body` is 1.33, §6.
- **Caps** — Butterick bars capitals from headings and allows them on labels (PT-head), (PT-keys); M3's role notes call
  button text "typically… all caps" (M3-roles). FolloUp's is §8's: sentence case.
- **Empty-state alignment** — Carbon left-aligns (Carbon-empty); a design may centre it. The default is start-aligned
  (§7); centre a short block only when the brief does.
- **Key or value first** — the default emphasises the value; a spec sheet emphasises the key (RUI-labels).

### 17.5 Sources for §17

**Each key in round brackets, with its source.**

- (M3) https://android.googlesource.com/platform/frameworks/support/+/androidx-main/compose/material3/material3/src/commonMain/kotlin/androidx/compose/material3/tokens/TypeScaleTokens.kt
- (M3-list) the same folder's ListTokens.kt
- (M3-roles) https://developer.android.com/reference/kotlin/androidx/compose/material3/Typography
- (HIG) https://developer.apple.com/design/human-interface-guidelines/typography
- (Geist) https://vercel.com/geist/typography
- (Carbon) https://carbondesignsystem.com/elements/typography/type-sets/
- (Carbon-ov) https://carbondesignsystem.com/elements/typography/overview/
- (Carbon-empty) https://carbondesignsystem.com/patterns/empty-states-pattern/
- (Atl) https://atlassian.design/foundations/typography
- (Polaris) https://polaris.shopify.com/components/text
- (RUI-labels) https://www.refactoringui.com/previews/labels-are-a-last-resort
- (RUI-tips) https://medium.com/refactoring-ui/7-practical-tips-for-cheating-at-design-40c736799886
- (RUI-notes) https://rjseymour66.github.io/webdev/refactoring-ui/ (a summary of the book)
- (PT-keys) https://practicaltypography.com/summary-of-key-rules.html
- (PT-head) https://practicaltypography.com/headings.html
- (PT-para) https://practicaltypography.com/space-between-paragraphs.html
- (PT-fig) https://practicaltypography.com/alternate-figures.html
- (NNG-vh) https://www.nngroup.com/articles/visual-hierarchy-ux-definition/
- (NNG-prox) https://www.nngroup.com/articles/gestalt-proximity/
- (NNG-empty) https://www.nngroup.com/articles/empty-state-interface-design/
- (Figma-scale) https://www.figma.com/type-scale-generator/
- (Playdate) https://help.play.date/developer/designing-for-playdate
- (Pebble) https://developer.rebble.io/guides/design-and-interaction/recommended
- (Pebble-fonts) https://developer.rebble.io/guides/app-resources/system-fonts/
- (TRMNL-label) https://trmnl.com/framework/docs/3.4/label.md
- (TRMNL-value) https://trmnl.com/framework/docs/3.4/value.md
- (Chicago) https://en.wikipedia.org/wiki/Chicago_(typeface)
- (Papyrus) https://papyrusreader.github.io/docs/user-interface
- (EI2030) https://hackmd.io/@EI2030/HkvJEvsKu
- (Pixel-int) https://forum.godotengine.org/t/why-pixel-font-blurry-godot-4/735
- (UXM) https://uxmovement.substack.com/p/the-font-weight-system-for-better

## 18. Compiled fonts and glyph ranges

**Each primitive is a font converted ahead of time into the firmware, holding only the glyphs listed for it.**

- **`lv_font_conv` 1.5.3 converts each Bitcount size and weight to C arrays at one bit a pixel** —
  `components/ui/fonts/bitcount/make_fonts.sh` holds the recipe; the token header names each primitive and `ui::Font`
  gives a role its `lv_font_t` (§13).
- **Bitcount's ranges are the English strings' characters** — ASCII and · ° × – — ’ • … at 26 to 80 px; the space, the
  hyphen, the digits and the colon at 100 px and up (`FIGURE_RANGE`, `0x20,0x2D,0x30-0x3A`). Bitcount has no arrows, so
  no string uses one. A name with an accent or a currency needs a range added first. Chinese comes from the fallback
  below.
- **A string added to FolloUp is checked against the fonts** — `components/language/generate.py --check` fails a Chinese
  character they lack. LVGL's placeholder box is on (`CONFIG_LV_USE_FONT_PLACEHOLDER`).
- **A glyph can change the font's metrics** — an accented capital or a tall symbol raises the font's `line_height` and
  `base_line`, which moves every layout set in it. Compare both with the previous file whenever the ranges change `[J]`.
  The tables below record them, `line_height` then `base_line`.

| File | `wght` | at 30 px | at 26 px |
| --- | --- | --- | --- |
| `BitcountSingle-Regular.ttf` | 400 | 27, 6 | 24, 6 |
| `BitcountSingle-SemiBold.ttf` | 600 | 29, 7 | 26, 6 |
| `BitcountSingle-Bold.ttf` | 700 | 29, 7 | 26, 6 |

| Weight | 40 px | 50 px | 60 px | 70 px | 80 px |
| --- | --- | --- | --- | --- | --- |
| 600 | 38, 9 | 47, 11 | 56, 13 | 68, 16 | 76, 18 |
| 700 | 38, 9 | 49, 12 | 58, 14 | 67, 16 | 79, 19 |

- **"p" and "q" are one cell deeper than "g", "y" and "j" allow** (DESIGN → Typography → Face) —
  `deepen_descenders.py`, which `make_fonts.sh` runs, adds the cell to copies of the three TTFs. "p" and "q" end 3 px
  under the other descenders at 26 and 30 px, 4 at 40, 5 at 50 and 6 at 60 `[HOST]`.
- **The deeper cell grows the font's box below the baseline, and the ascent stays** — by 2 px at 26 px for 600 and 700,
  3 at 30 and 8 at 80, and 3 for the 400s `[HOST]`. The roles' line pitches are unchanged and none is under its font's
  height (`tests/host/line_floor_lvgl_test.cpp`). The 100 to 160 px fonts hold figures, so they have no deeper letters.
- **What a character outside the ranges draws on the glass is unchecked** `[?]` — LVGL's placeholder box is on; one
  drawn on a board settles it, and the first string that needs an accent or a currency asks for it.
- **Every size and weight costs flash** — a glyph's bitmap is about its width × height ÷ 8 bytes at one bit, so a font
  grows with the square of its size and its glyph count `[D]`. The figures from 100 px hold only the characters they
  show.
- **Cut every weight from one source with one recipe** — the Regular, SemiBold and Bold are instances of Bitcount's
  variable font, Version 1.001 (petrvanblokland/TYPETR-Bitcount, SIL Open Font License,
  `components/ui/fonts/bitcount/OFL.txt`), at `wght` 400, 600 and 700 with `ELXP`, `ELSH`, `slnt` and `CRSV` at 0, cut
  with fontTools' instancer. A weight from another release draws differently from its siblings.
- **No font engine runs on the device** — no `tiny_ttf`, no FreeType; every size is compiled.

### The Chinese fallback

**Each Bitcount font that words are set in names a Noto Sans SC font as its `fallback`, so a line mixes the two.** The
Latin letters and figures stay Bitcount's, and so do the line box and baseline. The person chose the face (`[P]`
2027-01-01, "I think C looks the best and most legible") and the list (`[P]` 2027-01-01, "About 8,100").

| Noto Sans SC cut | Falls back for | Lowered | Holds |
| --- | --- | --- | --- |
| `noto_600_26` (600 at 26 px) | Bitcount 400, 600 and 700 at 26 px | 1 px | `characters.txt` |
| `noto_500_30` (500 at 30 px) | Bitcount 400 at 30 px | 2 px | `characters.txt` |
| `noto_600_30` (600 at 30 px) | Bitcount 600 at 30 px | 2 px | `characters.txt` |
| `noto_700_30` (700 at 30 px) | Bitcount 700 at 30 px | 2 px | `characters.txt` |
| `noto_700_40` (700 at 40 px) | Bitcount 600 and 700 at 40 px | 2 px | `characters_40.txt` |

- **`characters.txt` holds 8,223 characters** — China's standard list of 8,105 (通用规范汉字表, 2013), with the
  full-width punctuation, letters and figures. It covers what a person says.
- **`characters_40.txt` holds the 307 that FolloUp's own words use** — no one else's words are set at 40 px. From 50 px
  up there is no fallback, as only figures are set there.
- **The five take 3.33 MB of flash** (3,332,296 bytes of `.bin`, `[D]`). Each is a small `.c` that takes its bitmaps,
  glyph table and code points in with `#embed`, since LVGL's C text would be about 5 MB.
- **Lowered glyphs stand centred on Bitcount's figures** — the shift is in `make_fonts.py`'s `FONTS`.
- **To add a character**, add the word to `components/language/strings.json`, then run
  `components/ui/fonts/noto/make_fonts.py <NotoSansSC.ttf>`. It adds the character to both lists and cuts all five. The
  source font is not in the repo, and the script refuses another file than the one it names by SHA-256.
- **To change which Bitcount font takes which cut**, edit `chinese()` in `components/ui/fonts/bitcount/make_fonts.sh`.
- **The Chinese ellipsis on the glass is `⋯` (U+22EF)**, centred on the line, since Bitcount's `…` stands on the
  baseline.
- **A character outside `characters.txt` draws LVGL's placeholder box** `[D]`.

## 19. Bitmap and pixel fonts

**Bitcount is drawn on a cell a tenth of the em, and is crisp only where each cell is whole pixels.**

Sources are cited by key in round brackets; their URLs are in §17.5.

- **Compile on the cell** — at a multiple of 10 px each cell is whole pixels: 3 px at 30, 6 px at 60. At 26 px a cell is
  2.6 px, so cells fall 2 and 3 px wide and a letter reads a little ragged at one to one; 26 is the one size accepted off
  the cell (DESIGN → Typography → Face). A size between, such as 35, blurs or doubles unevenly (Pixel-int).
- **One bit a pixel** — a pixel font's edges are already on the grid, so anti-aliasing adds grey without smoothness, and
  a partial refresh would threshold it into a ragged edge (§20).
- **Steps are coarse** — the next size is 10 px up, so the hierarchy leans on space, weight and inversion before size
  (§17.3).
- **Weight widens each cell's square** — by 20 units at 600 and 30 at 700, so the two look alike below about 50 px `[D]`
  (DESIGN → Typography → Face).
- **Strokes of at least 2 px read at a distance** — a 1 px stem looks "wispy" (Playdate); `body`'s 400 at 30 px has 3 px
  strokes.
- **No letter spacing and no line space that breaks the grid** — the line pitch is on the 4 px grid, and a character is
  0.6 em wide.

## 20. One bit on e-paper

**Every glyph is drawn at one bit a pixel, so a stroke is solid black on every refresh; the glass decides how it
reads.**

| Choice | Draws | On the Sticky |
| --- | --- | --- |
| 1 bpp | Each pixel on or off | Every FolloUp font |
| 2, 4 or 8 bpp | Grey edge pixels | Never: a partial refresh thresholds each grey edge pixel to black or white, a ragged edge |

- **A partial refresh keeps one bit** — text and lines take `ui::Level`, so their greys threshold to solid black or
  white and a grey edge would break up; one-bit glyphs draw the same on both refreshes
  (`components/lvgl_display/include/glass_rules.h`; STICKY_HARDWARE_SPECS §2).
- **Words are black on white or white on black** — the levels' 21 : 1 is an upper bound on the glass, whose white is
  paper grey; on the light dither or `chrome`, black words with the keyline (DESIGN → Elevation & Depth → Dither).
- **A disabled control's words are the one text in a pattern** — the sparse dither, every stroke pixel the pattern,
  still one bit, with no grey edge (`glass_rules.h`).
- **Thin marks ghost** — a one-pixel line breaks up and ghosts on e-paper (DESIGN → Shapes → Strokes), so small type is
  judged on the glass after partial refreshes, not only on a clean frame `[J]`.
- **The two boards draw differently** — the V1.0's glossy glass and the V2.0's matte; every role is read on both.
