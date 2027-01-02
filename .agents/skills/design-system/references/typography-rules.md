# Typography

How FolloUp's type is applied on the reTerminal Sticky's glass. The principles and their reasons are kept beside this
page at [typography.md](typography.md) (cited `TYPOGRAPHY §n`); this page indexes them in one-line rules and holds the
steps: choosing type for a screen, building it, and the review. The type scale — every role's Bitcount size, line and
weight, and the glyph ranges — is FolloUp's own, in [DESIGN → Typography](../../../../DESIGN.md#typography), with what
is compiled in [TYPOGRAPHY §18](typography.md#18-compiled-fonts-and-glyph-ranges). DESIGN.md wins over the reference,
and the reference over this page.

**The type.** Bitcount Single, a monospaced pixel font, compiled into the firmware at one bit a pixel. Its sizes are 26 px
and then multiples of 10 px. Weights are 600 and 700, and 400 at 26 and 30 px only. It is read at a glance
on a 235 ppi e-paper glass from where the device hangs.

**Where it sits.** The typography rules of the [`design-system`](../SKILL.md) skill: this page,
[typography.md](typography.md) and the typography check ([scripts/typography_check.py](../scripts/typography_check.py)),
which reads `UI_PATHS` from `.agents/project.py`. The skill's own steps own how type tokens and compiled fonts are
written and loaded. The `accessibility` skill owns the contrast floors and the focus model; the `ux-content` skill owns
the words and their length; the layout rules own the space around text. `verify.py run` runs the check.

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [When to use](#1-when-to-use) | The tasks this reference is for |
| 2 | [Rules](#2-rules) | What to do and never do |
| 3 | [Procedure](#3-procedure) | The steps, in order |
| 4 | [Checks](#4-checks) | What is checked, by script and by reading |
| 5 | [Traps](#5-traps) | Symptom, cause and fix |
| 6 | [Sources](#6-sources) | Where each rule comes from |

## 1. When to use

- Choosing the role for a piece of text — a screen's title, body text, a label, a caption, a figure.
- Building a screen's hierarchy, or a screen that reads as flat or noisy.
- Compiling a Bitcount size or weight, adding a glyph range, or adding a role to the brief.
- Setting a role's line pitch; fitting text into `spacing.content`.
- Emphasising text, setting figures, or a hero figure.
- Reviewing a screen's type.

## 2. Rules

### Do

1. **Choose every text by role, from the brief's scale** — `hero`, `display`, `headline`, `body`, `label`, `title`,
   `caption`, `caption-strong`, `caption-loose`; never a size, weight or primitive of its own (TYPOGRAPHY §1, §2).
2. **Use each role for its job** — `headline` for a screen's title, `body` for what people read, `label` inside
   controls and for a row's title, `caption` for timestamps and facts, never for what the person must read to act
   (TYPOGRAPHY §2).
3. **Keep a screen to three sizes and one top level** (TYPOGRAPHY §1, §4).
4. **Rank with one property at a time** — size, then weight, then inversion and space; never grey alone
   (TYPOGRAPHY §4, §17.3).
5. **Use Bitcount Single, with Noto Sans SC only as its Chinese fallback, and cover every glyph FolloUp shows**
   (TYPOGRAPHY §5, §18).
6. **Take each role's line pitch from the brief, in whole pixels on the 4 px grid** — 1.2 em to 40 px, tapering above
   (TYPOGRAPHY §6).
7. **Keep running text to `body`'s 24 characters a line** — wrap words people read (TYPOGRAPHY §7).
8. **Align text to its start edge; centre only short text; never justify** (TYPOGRAPHY §7).
9. **Wrap before truncating; truncate only a label whose full words are one press away** (TYPOGRAPHY §7).
10. **Emphasise with the next weight, 700, first, or a size up; no italic, no letter spacing** (TYPOGRAPHY §8).
11. **Let changing figures keep their width** — Bitcount is monospaced (TYPOGRAPHY §9).
12. **Use at most one editorial treatment on a screen, from the brief** — a hero figure (TYPOGRAPHY §10).
13. **Keep every role at or above `caption`, 26 px** (TYPOGRAPHY §11).
14. **Take each role's compiled font through `ui::Font(role)` and the kit's labels** (TYPOGRAPHY §13, §18).
15. **Compile Bitcount only at multiples of 10 px, and 26, at one bit a pixel** (TYPOGRAPHY §19).
16. **Judge every role on the glass of a V1.0 and a V2.0, on a partial refresh** (TYPOGRAPHY §20).
17. **Write the type spec into the draft** — each text's role, emphasis, width, wrap, figures, glyphs (TYPOGRAPHY §14).
18. **Separate a pair of texts by weight and ink before size, with a size step of 1.0 to 1.17 where the scale allows**
    (TYPOGRAPHY §17.1).
19. **Never set the secondary text heavier than the primary** (TYPOGRAPHY §17.1).
20. **De-emphasise the key, not the value; glue a pair and space the groups, about 1 : 3** (TYPOGRAPHY §17.1).
21. **Rank by space, whole-pixel weight, inversion, then coarse size; dithered grey never on words** (TYPOGRAPHY §17.3).

### Never

- **Set a font, size, line or weight that is not a role in the brief** — add the role there first.
- **Set one of LVGL's built-in fonts on one object** — the role's font comes from `ui::Font` (TYPOGRAPHY §13).
- **Go below `caption`, 26 px, to fit more in** — fewer rows, or another page (TYPOGRAPHY §11).
- **Use a weight under 600, but `body` and `caption-regular` at 400** — a lighter stroke breaks up at one bit
  (TYPOGRAPHY §8, §20).
- **Add letter spacing** — it breaks Bitcount's cells off the pixel grid (TYPOGRAPHY §6, §8).
- **Justify text, or centre running text** (TYPOGRAPHY §7).
- **Truncate a button, an error or a title** — shorten it (TYPOGRAPHY §7).
- **Compile Bitcount at a size between its cells** (TYPOGRAPHY §19).
- **Set words in grey** — `text-secondary` turns black after a partial refresh; a disabled control's words are the one
  text drawn as a pattern (TYPOGRAPHY §17.3, §20).
- **Claim type reads well from code** — it is read on the glass.

## 3. Procedure

### Choosing type for a screen

1. **Read DESIGN → Typography and the screens beside this one**; note which roles they use for what.
2. **Give each text its role** by its job (TYPOGRAPHY §2); the top level first, then the rest in order.
3. **Check the hierarchy** — one top level, three sizes at most, each step one property (TYPOGRAPHY §4, §17).
4. **Fit the text** — the longest string, its wrap or its shortened form, its figures (TYPOGRAPHY §7, §9).
5. **Check the glyphs** — every character the strings use is in the fonts' ranges (TYPOGRAPHY §18).
6. **Write the type spec** into the draft's values file (TYPOGRAPHY §14); draw the draft at 480 × 800 with the longest
   strings, and pass the `ui-designer` skill's gate 1.

### Building

1. **Build from the draft's spec, unchanged** — each text its role through `ui::NewLabel` or a kit widget; a new size
   is a new role and font in the brief.
2. **Compile any new size from `make_fonts.sh`'s recipe** and compare its `line_height` and `base_line` with its
   siblings (TYPOGRAPHY §18).
3. **Run the typography check** (below), the host tests and the project's own checks.
4. **Read the screen on the glass**, on a partial refresh, on a V1.0 and a V2.0; hand that walk to the person for
   gate 3.

### Reviewing type

1. **Run the typography check** on the changed C and C++ files; a hit is a finding only on an added or changed line.
2. **Walk TYPOGRAPHY §15's order** — the floor and contrast first, then roles, hierarchy, the font and its glyphs, the
   line, length and alignment, emphasis, figures, pixels and the glass, the draft.
3. **Hand the reading to the person** — the screen on the glass; never claim it from code.

## 4. Checks

**The typography check runs on the UI files; the host tests and the header hold the scale; the rest is read.**

```sh
python3 .agents/skills/design-system/scripts/typography_check.py            # every UI file, against the baseline
python3 .agents/skills/design-system/scripts/typography_check.py <file> …   # the files a change touched
```

- [ ] (script) **Y8** one of LVGL's built-in fonts set on one object — 0 hits
- [ ] The run read the UI files you expected — its last line counts the C and C++ files it read; "read no UI files"
  means the run checked nothing
- [ ] (build) The header's `static_assert`: every type size a multiple of 10 px but 26, every line to 80 px a multiple
  of 4 (DESIGN_BRIEF §15)
- [ ] (host) The screen audit — at most three sizes on a view, each pair's size ratio and weight order
  (TYPOGRAPHY §17.1–§17.3); the line-floor test — no line under its font's own height (TYPOGRAPHY §6)
- [ ] Every text a role from the brief, through `ui::Font`, used for its job (Do 1, Do 2, Do 14)
- [ ] One top level; three sizes at most (Do 3)
- [ ] Every role at or above `caption` (Do 13)
- [ ] The longest string fits or wraps; every glyph in the fonts' ranges (Do 5, Do 7, Do 9)
- [ ] Every text pairing: size step, weight contrast, the secondary not heavier, the glued gap against the spaced one,
  hierarchy without grey (Do 18–21; TYPOGRAPHY §17)
- [ ] The screen read on the glass of a V1.0 and a V2.0 — handed to the person (Do 16)

Y8 reads C and C++ files and skips their comments, never a `/*` inside a string: `lv_obj_set_style_text_font` on one
object given `&lv_font_montserrat_…`, `_unscii_`, `_dejavu_`, `_simsun_` or `_source_han_sans_`. A shared style built
with `lv_style_set_text_font` passes, and so does the theme's `ui::Font`. A sanctioned hit carries
`typography-exception` on its line with the reason. Y1 to Y7 are reserved numbers, never reused. The check cannot see a
role used for the wrong job, two top levels, a primitive named on a screen, a missing glyph, or text that truncates
where it should wrap — the draft, the review and the glass find those.

## 5. Traps

- **A label shows a box on the glass** → its characters are outside the fonts' ranges → add them to `make_fonts.sh`'s
  ranges and name them in TYPOGRAPHY §18 (Do 5).
- **Every layout in one size moved by a pixel or two** → a glyph added to the ranges raised the font's `line_height` or
  `base_line` → compare the metrics when the ranges change (TYPOGRAPHY §18).
- **A heading and its body look equally heavy** → below 50 px Bitcount's 600 and 700 look alike → rank by size, as
  `headline` 40 over `body` 30 does (Do 4; TYPOGRAPHY §17.3).
- **A size looks ragged** → it is not a multiple of 10 px, so its cells fall unevenly (26 is the one accepted) →
  compile on the cell (Do 15).
- **Supporting words read heavier on the glass than in the mock** → `text-secondary` is dark grey on a greyscale frame
  and black after a partial refresh → rank by size or weight, never by grey (Do 21).
- **A two-line block is taller than its line pitch says** → a single line is the font's own height, and a block of n
  lines is n − 1 pitches and one font height → count it so (TYPOGRAPHY §6).
- **Every heading looks equally important** → each step changed size, weight and inversion at once → one property per
  step (Do 4).

## 6. Sources

**Where each rule comes from.**

| Topic | Where |
| --- | --- |
| The principles, the spec, the review | [typography.md](typography.md) |
| FolloUp's face, scale, roles and reading | [DESIGN → Typography](../../../../DESIGN.md#typography); [TYPOGRAPHY §18](typography.md#18-compiled-fonts-and-glyph-ranges) |
| Line spacing, emphasis, capitals, justification, paragraph spacing | Matthew Butterick, *Practical Typography*; Robert Bringhurst, *The Elements of Typographic Style* |
| A modular scale | Tim Brown, "More Meaningful Typography", A List Apart |
| Character height at a viewing distance | ANSI/HFES 100-2007, *Human Factors Engineering of Computer Workstations*; ISO 9241-303 |
| Pairing, and hierarchy without colour or fine sizes | The sources, by key, with their URLs: [TYPOGRAPHY §17.5](typography.md#175-sources-for-17) |
| LVGL: fonts, the converter, styles, labels | LVGL 9 docs — Fonts (`lv_font_conv`, fallback, placeholder), Style properties (`text_font`, `text_line_space`, `text_align`), Label (long modes) |
| Bitcount Single | petrvanblokland/TYPETR-Bitcount, SIL Open Font License (`components/ui/fonts/bitcount/OFL.txt`) |
