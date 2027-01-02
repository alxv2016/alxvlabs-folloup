---
name: design-system
description: FolloUp's design system on the reTerminal Sticky's 480 × 800 e-paper glass, decided in DESIGN.md at the repo root in Google's DESIGN.md format — its principles, and every token by role in its YAML front matter (the four grey levels and the three sparse dithers, Bitcount type, spacing on a 4 px base, strokes, radius, elevation as a hard dithered offset, motion as steps, the buzzer's sounds, components) — restated with each role's value on a full and a partial refresh in references/contrast.md and carried into the firmware by components/design_tokens/include/design_tokens.h, read through the ui theme (ui::Level, ui::Fill, ui::Font, the one focus ring) and the widgets kit; applied with its layout rules (references/layout-rules.md and layout.md — the one glass and its regions, the status bar, the content and the footer, spacing by role, room for the focus ring's 8 px reach, pages in place of scroll, LVGL flex and grid) and typography rules (references/typography-rules.md and typography.md — roles from the Bitcount scale compiled at one bit a pixel, the 26 px floor, 24 characters of body a line, hierarchy by size, weight, inversion and space, never grey alone), with the layout and typography checks. Carries how the brief is written and kept (references/brief.md — the front matter and Google's sections, roles and kinds, both refreshes as the two value sets, dithers in place of greys, type as compiled Bitcount sizes and glyph ranges, the panel's pixels and the focus ring's room, concentric corners, depth by outline and offset, overlays by the router, the refresh as the motion, components as shared styles and one builder, exceptions, the token header and token_parity.py). Screens take values from tokens by role, never as literals; a grey on a UI element is a dither; components are reused before new ones are made; exceptions are registered with their reason. Owns the design check (each contrast pair on both refreshes against its floor, its ratios, every pair its kinds call for, run on CONTRAST §1 and §2) and the token check (a colour literal in a C or C++ UI file). Use when reading or changing DESIGN.md, adding or changing a token, a grey, a dither, an elevation level, a component or a style, when a screen needs a value the scale does not have, compiling a Bitcount size or a glyph range, laying out a screen on the glass (regions, spacing, the ring's reach, pages, the footer), choosing a text's role, its emphasis or its digits, or when the design, token, layout or typography check fails.
metadata:
  scope: project
---

# Design system

How a FolloUp screen on the reTerminal Sticky takes its values: from tokens, by role, decided in one place. That place
is **[DESIGN.md](../../../DESIGN.md)** at the repo root, in Google's DESIGN.md format — every value in its YAML front
matter, the sections in Google's order (Overview, Colors, Typography, Layout, Elevation & Depth, Shapes, Motion, Voice &
Content Strategy, Components, Do's and Don'ts), then Focus and input, Accessibility, Exceptions and Open items; this page
cites a section by its heading path (`DESIGN → Colors → Roles`). How the firmware implements it: each role on a full
and a partial refresh and the contrast proof are [references/contrast.md](references/contrast.md) (cited `CONTRAST §n`);
the fonts TYPOGRAPHY §18; the token header DESIGN_BRIEF §15; the refresh policy STICKY_EPAPER_WAVEFORMS §3.7. How a
brief is written and kept, and why, is [references/brief.md](references/brief.md) (cited `DESIGN_BRIEF §n`); this page
indexes it in one-line rules and holds the steps and the checks. DESIGN.md wins over the reference, and the reference
over this page — fix this page.

**The glass.** 480 × 800 portrait at 235 ppi, one to one, on a 3.97-inch e-paper panel — an SSD1677 on a V1.0
board, an SSD2677 on a V2.0 — that shows four grey levels on a greyscale full refresh and one bit a pixel on every
other ([STICKY_HARDWARE_SPECS §2](../../../docs/STICKY_HARDWARE_SPECS.md#2-firmware-facts)). It is driven by the UP,
DOWN and OK buttons, the GT911 touch panel and the buzzer; no screen reader runs and nothing vibrates. Nothing animates:
the refresh is the motion ([STICKY_EPAPER_WAVEFORMS](../../../docs/STICKY_EPAPER_WAVEFORMS.md)).

**Its layout and type rules.** Laying out a screen on the glass is
[references/layout-rules.md](references/layout-rules.md), with its reasons in [references/layout.md](references/layout.md)
(`LAYOUT §n`). Setting type from the Bitcount scale is [references/typography-rules.md](references/typography-rules.md),
with its reasons in [references/typography.md](references/typography.md) (`TYPOGRAPHY §n`). The scripts read
`DESIGN_FILE`, `TOKEN_FILES` and `UI_PATHS` from `.agents/project.py` ([scripts/_config.py](scripts/_config.py)); the
contrast formula is the `accessibility` skill's. `verify.py run` runs the checks, and the `ui-designer` skill and agent
apply these rules at their gates.

## When to use

- Before any UI work — read DESIGN.md's principles and the tokens the change touches.
- Adding or changing a grey, a dither, a type role, a spacing step, a stroke, a radius, an elevation level, a motion
  timing or a sound.
- Adding a component or a component's state (focused, open for editing, chosen, pressed, disabled, busy).
- A screen needs a value the scale does not have.
- Carrying a token into the firmware: DESIGN.md's front matter, CONTRAST's tables, the token header, the ui
  theme's styles, a compiled Bitcount size.
- The design check (`D1`–`D6`), the token check (`T1`) or `tests/host/token_parity.py` fails.
- Laying out a screen — its regions, spacing by role, the focus ring's room, how many rows a page holds, the footer;
  the layout check fails: [references/layout-rules.md](references/layout-rules.md).
- Choosing type for a screen — a text's role, hierarchy, pairing, emphasis, digits, glyph ranges, the 26 px floor;
  the typography check fails: [references/typography-rules.md](references/typography-rules.md).

## Rules

### Do

1. **Read DESIGN.md first** — its principles, in order, decide between two good options (DESIGN → Overview →
   Principles; DESIGN_BRIEF §2).
2. **Take every grey, size, space, stroke, radius and timing from a token** — a screen never holds a literal
   (DESIGN_BRIEF §3, §15).
3. **Use roles at the call site** — `kColorTextSecondary`, `kSpacingItem`, `ui::Type::kLabel`; never
   `kColorScalePrimary1`, `16` or a Bitcount primitive. No screen shows the primitives (DESIGN_BRIEF §3, §6).
4. **Decide a token in DESIGN.md's front matter, then CONTRAST's tables, then the header, in one change**
   (DESIGN_BRIEF §1, §3, §15).
5. **Design every frame in its partial-refresh form first** — a partial refresh draws two levels, so it is how the
   glass looks most of the time; the full refresh is the second value set (DESIGN_BRIEF §5).
6. **Give a new colour role its kind, then every pair its kind calls for in CONTRAST §2, with its floor
   and its ratio on both refreshes**, before any screen uses it (DESIGN_BRIEF §4).
7. **Paint a grey on a UI element as its dither, with `ui::Fill`** — never level 1 or 2 solid; text and lines take
   `ui::Level` and draw solid black or white (DESIGN_BRIEF §4, §11).
8. **Set words on a dither only in black, only on the light dither or `chrome`, each with the keyline** — never on the
   dark dither (DESIGN_BRIEF §4, §9).
9. **Give every interactive state its look from the brief** — the ring for focus, the 6 px ring open for editing,
   inversion for chosen, P-fill or P-edge for a touch's press, the sparse dither for disabled; none changes a size
   (DESIGN → Components → States; DESIGN_BRIEF §4, §7).
10. **Register every exception** — `token-exception` on its code line and a subsection under DESIGN → Exceptions with
    its reason (DESIGN_BRIEF §14).
11. **Keep every corner concentric** — a nested radius is the outer less the gap, a ring's corner the control's radius
    plus its reach (DESIGN → Shapes → Corners; DESIGN_BRIEF §8).
12. **Reuse a widget from `components/widgets` before making one; move a one-off into the kit on its second caller**,
    with its entry in DESIGN → Components → The kit (DESIGN_BRIEF §13).
13. **Draft a token change as a specimen and take the person's yes before DESIGN.md or the header changes** — the old
    and new values side by side, at 480 × 800, in both refresh forms, on the screens that use them.
14. **Show depth with an outline and a hard offset in its elevation level's dither (`ui::AddOffset`)**, never a blur, a
    gradient or solid black (DESIGN → Elevation & Depth; DESIGN_BRIEF §9).
15. **Open a sheet, a dialog or the keyboard as a router overlay**, in the brief's order, and draw a toast over what it
    covers (APP_ARCHITECTURE §7; DESIGN_BRIEF §10).
16. **Reserve the box for anything that arrives late, and design every data view in its four states** — loading,
    empty, error, full, each the size of full (DESIGN_BRIEF §7, §13).
17. **Judge every value on the glass of a V1.0 and a V2.0** — a dither, a stroke, a disabled word, a 26 px caption;
    a computer screen shows neither the panel's white nor its ghosts (DESIGN_BRIEF §4, §17).
18. **Make every type role a Bitcount size compiled at one bit a pixel**, falling back to a Noto Sans SC cut for
    Chinese, the two holding every glyph its strings use (DESIGN_BRIEF §6; TYPOGRAPHY §18, which names their scripts).
19. **Choose each control by what it does, from the kit** — a toggle for on and off, a dropdown and its select sheet for
    a setting's choice, a segment for tabs only, a roller for a sequence, a field and the keyboard for typed text, a
    button for an action; a destructive action is the action button in a dialog that opens on Cancel (DESIGN_BRIEF §13;
    `FOCUS §5`; `UX_CONTENT §5`).

### Never

- **A literal grey, size, space, stroke or timing in a screen** — the token check finds colours; read for the rest
  (DESIGN_BRIEF §16).
- **A token named for its value** (`kBlack`, `kSixteen`) at a call site — the name outlives the value
  (DESIGN_BRIEF §3).
- **A new token for one screen** — use the scale, or register an exception (DESIGN_BRIEF §3, §14).
- **A solid grey on a UI element, or grey as the only difference between two things** — the next partial refresh turns
  it black or white (DESIGN_BRIEF §4).
- **A translucent fill, an anti-aliased fill edge on a dither, a blur or a gradient** — the glass draws one bit, and a
  blend becomes a halo or a band (DESIGN_BRIEF §9, §11).
- **A per-object `lv_obj_set_style_*` call that restyles a kit widget** — its states come from its shared styles
  (DESIGN_BRIEF §13).
- **A value in the header that DESIGN.md does not have**, or a ratio in CONTRAST §2 written by hand
  without running the design check (DESIGN_BRIEF §15).
- **Change a principle without the person** — the principles are theirs; propose the change and its reason.

## Procedure

`V` is `python3 .agents/skills/harness/scripts/verify.py`.

### Adding or changing a token

1. Read the scale it belongs to in DESIGN.md's front matter; a step that exists wins over a new one.
2. Draft a specimen in the scratchpad — the old and new values side by side on the screens that use the token, at
   480 × 800, in its full- and partial-refresh forms — and take the person's yes (`V approve <file> --kind mock`)
   (Do 13).
3. Change the token in DESIGN.md's front matter and the section that says what it is for.
4. For a colour, change its row in CONTRAST §1 and every pair that names it in §2 — run the design check on that file
   and write the ratios it computes (DESIGN_BRIEF §16).
5. Carry the value to `design_tokens.h`, named by its path (DESIGN_BRIEF §15): a colour as its level with the
   hex in a comment; a type role as a compiled Bitcount size, cut from the recipe in `make_fonts.sh`.
6. Run the checks — `V run`, which runs the design check, the token check, the build and `bash tests/host/run.sh`
   (`token_parity.py`) — and see the change on the glass.

### Adding a component

1. Look in DESIGN → Components → The kit and `components/widgets` for one that does the job (Do 12, Do 19).
2. A component the kit lacks is decided in DESIGN.md first — what it is for, its states, what it is not for — and
   drawn as a mock through the `ui-designer` skill's gate 1.
3. Build it in `components/widgets` from the ui theme's shared styles and the header's tokens, one builder function,
   every state from the same styles (DESIGN_BRIEF §13).

### Moving styles from a design file or the agent deck

1. List the source's values and match each to a DESIGN.md token by role; a widget ported from the agent deck keeps
   its size in millimetres, at 235 ppi (DESIGN_BRIEF §7).
2. A value with no token is a question for the person: a new token, an existing one, or an exception.
3. Never paste a source's raw values into a screen; a shadow becomes an elevation level's offset, a colour a level or
   a dither (DESIGN_BRIEF §9).

## Checks

Run from the repo root:

```sh
python3 .agents/skills/design-system/scripts/design_check.py --file .agents/skills/design-system/references/contrast.md  # D1, D2, D4–D6: the pairs
python3 .agents/skills/design-system/scripts/token_check.py               # T1: colour literals in UI files
python3 .agents/skills/design-system/scripts/layout_check.py              # G4, G6, G7: the UI files (layout-rules.md §4)
python3 .agents/skills/design-system/scripts/typography_check.py          # Y8: the UI files (typography-rules.md §4)
python3 .agents/skills/design-system/scripts/design_check.py --test       # each check's own cases
python3 .agents/skills/design-system/scripts/token_check.py --test
python3 .agents/skills/design-system/scripts/layout_check.py --test
python3 .agents/skills/design-system/scripts/typography_check.py --test
bash tests/host/run.sh                                                    # token_parity.py: the front matter against the header
```

Each run prints how many files it read; a run that read none says so and proves nothing. Run with no `--file`, the
design check reads DESIGN.md itself, which holds no kit tables, and says so: the tables it proves are
CONTRAST §1's and §2's, the `design-tokens` check in `.agents/project.py` (DESIGN_BRIEF §1, §16).

- [ ] (script) **D1 contrast pair under its floor** — every pair in CONTRAST §2, on both refreshes; no
  floor under its kind's — 0 hits
- [ ] (script) **D2 ratio written wrong** — each ratio within 0.05 of the computed one — 0 hits
- [ ] (script) **D4 contrast pair missing** — every pair the kinds call for has a row — 0 hits
- [ ] (script) **D5 refresh value missing** — every colour has a value on both refreshes — 0 hits
- [ ] (script) **D6 translucent surface or fill** — 0 hits
- [ ] (script) **D3 token missing from the token files** — in FolloUp, `token_parity.py` holds the front matter and
  the header equal both ways instead (DESIGN_BRIEF §16) — 0 failures
- [ ] (script) **T1 colour literal outside the tokens** — a number in a colour's place (`lv_color_hex(0x…)`,
  `lv_color_make(…)`, `lv_palette_*`, a colour-named call, a label recolour) — 0 hits (`BASELINE` in the script)
- [ ] Roles, not primitives, at every call site (Do 3); every number in a changed style is a token (Do 2)
- [ ] Every grey on a UI element a dither; words on a dither black, on the light dither or `chrome`, keylined (Do 7,
  Do 8)
- [ ] Every state has its look and keeps its size (Do 9); every exception under DESIGN → Exceptions (Do 10)
- [ ] Depth an outline and an offset; no blur, gradient or translucent fill (Do 14)
- [ ] The change follows DESIGN.md's principles (Do 1); a token change has the person's yes on its specimen (Do 13)
- [ ] The change seen on the glass of a V1.0 and a V2.0, in its partial-refresh form (Do 5, Do 17); every type role
  a compiled Bitcount size with the glyphs its strings use (Do 18)

## Traps

- **The harness says the specimen's yes came after the build** → DESIGN.md and the header were written first and the
  specimen drawn from them → draft new tokens in a scratch copy of the header, draw the specimen from it, and write
  DESIGN.md and the real header only after the person's yes.
- **The token check passes and a screen still has a literal** → it finds colours only; spacing, sizes, strokes and
  timings are read for → look at every number in a changed style.
- **`token_parity.py` fails on a token that is in both files** → the header's symbol is not the path's
  (`colors.text-primary` → `kColorTextPrimary`), or a sparse colour's level was taken from its hex → name it by the
  path; a sparse colour's level follows the token it names (DESIGN_BRIEF §15).
- **A grey row turns black after the next tap** → it was painted level 1 solid, which a partial refresh thresholds →
  `ui::Fill`, the dither (Do 7).
- **A word on a dither is ragged or vanishes in places** → no keyline, so the dots touch its strokes → the keyline
  under its ink (`ui::AddKeyline`) (Do 8).
- **A white halo rings a dithered shape** → its edge was anti-aliased, and the glass reads the blend as white → a
  one-bit mask, a hard edge (DESIGN → Elevation & Depth → Dither).
- **A disabled control reads as enabled on a greyscale refresh** → a sparse code is read as white there, as the chrome
  is → the reason in `caption` beside it carries the state (DESIGN → Components → States → Disabled).
- **A label shows a box on the glass** → its characters are outside the Bitcount fonts' glyph ranges → add them to
  `make_fonts.sh`'s ranges and name them in TYPOGRAPHY §18 (Do 18). A Chinese character: run `fonts/noto/make_fonts.py`
  (§18).
- **A new Bitcount weight draws differently from its siblings** → it came from another release or was not cut from the
  variable font with the same instancer → cut every weight from one source with one recipe (TYPOGRAPHY §18).
- **A dialog's offset cannot be seen over a card** → level 3's dither over a dithered ground → the keyline and the
  outline carry the edge there; check it on the glass (DESIGN → Elevation & Depth → Elevation).

## Sources

| Topic | Where |
| --- | --- |
| How the brief is written, and why | [references/brief.md](references/brief.md) |
| FolloUp's brief | [DESIGN.md](../../../DESIGN.md) |
| Each role on both refreshes, the contrast proof | [references/contrast.md](references/contrast.md) (`CONTRAST`) |
| The fonts and their glyph ranges; the token header | [TYPOGRAPHY §18](references/typography.md#18-compiled-fonts-and-glyph-ranges); [DESIGN_BRIEF §15](references/brief.md#15-tokens-in-code) |
| The glass, its refreshes and their costs | [STICKY_HARDWARE_SPECS §2](../../../docs/STICKY_HARDWARE_SPECS.md#2-firmware-facts), [STICKY_EPAPER_WAVEFORMS](../../../docs/STICKY_EPAPER_WAVEFORMS.md) |
| The settings the scripts read | [scripts/_config.py](scripts/_config.py) |
| The brief's format | Google Labs, DESIGN.md specification (`version: alpha`) |
| Colour roles, shape scale | Material Design 3 (Color, Shape) |
| Contrast floors | WCAG 2.2 (1.4.3, 1.4.11) |
| Laying out a screen: the rules, the steps, the layout check | [references/layout-rules.md](references/layout-rules.md), [references/layout.md](references/layout.md) (`LAYOUT`) |
| Type on a screen: the rules, the steps, the typography check | [references/typography-rules.md](references/typography-rules.md), [references/typography.md](references/typography.md) (`TYPOGRAPHY`) |
| Styles, fonts, colour formats and layers on the device | LVGL 9 documentation (Styles, Fonts, Colors, Display layers) and `lv_font_conv` |
