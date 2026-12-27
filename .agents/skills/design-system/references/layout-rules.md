# Layout

How a FolloUp screen is laid out on the reTerminal Sticky's glass. The principles and their reasons are kept beside this
page at [layout.md](layout.md) (cited `LAYOUT §n`); this page indexes them in one-line rules and holds the steps:
deciding a layout, building it, and the review. Every value — the glass, the regions, the spacing scale, the gaps by
role, row heights, the focus ring's reach — is FolloUp's own, in [DESIGN → Layout](../../../../DESIGN.md#layout) and
its front matter's `spacing` group; that file wins over the reference, and the reference over this page.

**The glass.** 480 × 800 portrait at 235 ppi, one to one, on a 3.97-inch e-paper panel, the same on a V1.0 and a
V2.0; every mock and screen is 480 × 800. Nothing adapts, because the glass never changes size. The UP, DOWN and OK buttons move
the focus ring, touch taps and swipes, and content turns by page, never by pixel.

**Where it sits.** The layout rules of the [`design-system`](../SKILL.md) skill: this page, [layout.md](layout.md)
and the layout check ([scripts/layout_check.py](../scripts/layout_check.py)), which reads `UI_PATHS` from
`.agents/project.py` and the spacing base from DESIGN.md's front matter. The skill's own steps own the spacing scale
and the token header; the `accessibility` skill owns the focus model; the `input-and-feedback` skill owns what each
button, a tap and a swipe do. `verify.py run` runs the check.

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [When to use](#1-when-to-use) | The tasks this reference is for |
| 2 | [Rules](#2-rules) | What to do and never do |
| 3 | [Procedure](#3-procedure) | The steps, in order |
| 4 | [Checks](#4-checks) | What is checked, by script and by reading |
| 5 | [Traps](#5-traps) | Symptom, cause and fix |
| 6 | [Sources](#6-sources) | Where each rule comes from |

## 1. When to use

- Laying out a screen or a component on the glass, before drawing its draft.
- Choosing spacing, the gap between two texts, rows or groups, or how many rows a page holds.
- A ring is clipped at an edge or touches a neighbour, a screen crowds, a page shows part of the next page's row, or
  something moves when news arrives.
- Reviewing a change to a layout.

## 2. Rules

### Do

1. **Lay out for the one glass** — 480 × 800 portrait at 235 ppi, one to one. Draw a mock at that size. Draw it at one
   bit a pixel and as a host greyscale render (LAYOUT §1, §16).
2. **Show one primary item per screen, in one column inside `spacing.edge` margins** — `spacing.content`, 432 px wide
   (LAYOUT §1, §6, §11.1).
3. **Build every screen from the same regions in the same places** — the status bar, the optional status band, the
   content, the footer — and keep only those the screen has (LAYOUT §3).
4. **Take every gap from the spacing scale on its 4 px base**; smaller inside a group than between groups; the
   container sets the gap, children carry no margins (LAYOUT §7).
   - **Name each space by role** — `pair-sm`, `pair-md`, `pair-lg`, `item`, `group`, `section`, `edge` — and keep the
     ladder: pair gap < item ≤ group < section, internal ≤ external (LAYOUT §7.1, §7.2).
   - **Measure a pair's gap between the two texts' own boxes**, the font's height with no leading less the cell only
     "p" and "q" use, and scale it with
     the larger text (LAYOUT §7.1).
   - **Keep the scale non-linear, neighbouring steps at least about 25 % apart**, every step a whole pixel
     (LAYOUT §7.3, §7.7).
   - **A value used once is a token smell** — map it onto the scale or argue it as an exception (LAYOUT §7.5).
5. **Leave room for the focus ring** — every stop `spacing.md` from the next, and every container that holds one lets
   its 8 px reach out, 10 px for the editing ring (LAYOUT §7.4).
6. **Use whole pixels everywhere** — no fractional size, no scaled bitmap (LAYOUT §7.7).
7. **Turn content by page, never scroll it by pixel** — a page shows only its own whole rows; UP and DOWN leaving the
   glass turn the page; focus wraps (LAYOUT §8, §11.6).
8. **Hold less, never smaller** — fewer rows a page, then another page; never a target under 64 px or text under
   `caption` (LAYOUT §8).
9. **Keep running text to `body`'s 24 characters a line** — wrap it, never truncate words people read (LAYOUT §9).
10. **Keep focus, the page and a half-set value through a covering overlay and back** (LAYOUT §10).
11. **Give each destination its own screen, keep the ring on the glass, and say where the person is** — a page count,
    a scroll indicator, the footer's tile of the screen (LAYOUT §11.6).
12. **Lay out with LVGL's flex and grid, gaps as `pad_row` and `pad_column`, sizes as `LV_SIZE_CONTENT` and `lv_pct`**,
    every number a token through the theme's styles and the kit's widgets (LAYOUT §12).
13. **Write the layout spec into the draft** before the build (LAYOUT §13).

### Never

- **Assume touch, or assume the buttons alone** — every screen works by UP, DOWN and OK, and by touch (LAYOUT §1,
  §11.6).
- **Use a spacing or margin value off the brief's scale** — propose a step there first, or register an exception with
  its reason (LAYOUT §7).
- **Shrink text or a target to fit more in** — fewer rows and another page (LAYOUT §8).
- **Scroll by pixel, or show part of the next page's row** — a page is whole rows (LAYOUT §8, §11.6).
- **Move what is on the glass when something arrives** — the status band's row is reserved before news comes
  (LAYOUT §3).
- **Put a legend of what UP, DOWN and OK do in the footer** — not on a roller, not on a sheet (LAYOUT §11.6).
- **Place objects at literal coordinates** — `lv_obj_set_pos` with numbers (LAYOUT §12).
- **Claim a layout works from reading code** — it is seen on the glass, at its real size.

## 3. Procedure

### Deciding a screen's layout

1. **Read what exists** — DESIGN → Layout, the spacing tokens, and the screens beside this one
   ([FOLLOUP_UI_PORT](../../../../docs/FOLLOUP_UI_PORT.md) for FolloUp's own).
2. **Name the screen's one primary item** — what the person came for and its one or two actions, which stand in the
   content above the footer, two at most (LAYOUT §11.1).
3. **Choose the regions** — the status bar on every screen but the keyboard and the host's kit page, which keep a
   title bar; the footer on every screen but Welcome; the status band only on a screen that can get news (LAYOUT §3).
4. **Set the spacing by relationship** — a pair's gap by its larger text, row to row, group to group, a section — each
   a token, with room for the ring (LAYOUT §7); and count the rows a page holds (LAYOUT §8).
5. **Fit the content** — the longest string, the longest list, inside `spacing.content` (LAYOUT §9).
6. **Decide what survives an overlay** — where focus and the page land when a sheet, a dialog or the keyboard closes
   (LAYOUT §10).
7. **Write the layout spec** into the draft's values file (LAYOUT §13); the draft is drawn at 480 × 800 and passes the
   `ui-designer` skill's gate 1.

### Building

1. **Build from the approved draft's spec, unchanged** — every value a token; a layout that must differ is a new draft.
2. **Build with flex and grid from the kit's widgets** (LAYOUT §12).
3. **Run the layout check** (below) and the project's own checks, among them the host screen audit.
4. **See it on the glass** — every page, the longest strings, the ring walked to the first and last stop on both
   boards; hand the walk to the person for gate 3.

### Reviewing a layout change

1. **Run the layout check** on the changed C and C++ files; a hit is a finding only on an added or changed line.
2. **Walk LAYOUT §14's order** — legibility and focus first, then the glass, regions, one primary item, columns and
   margins, spacing, content width, overlays, pages, LVGL, the draft.
3. **Read every number in a changed style** — a gap on the base but off the scale, or a literal where a token belongs,
   is a finding the check cannot see.
4. **Hand the walk on the glass to the person** — never claim it passed from reading code.

## 4. Checks

**The layout check runs on the UI files; the screen audit on the host; the rest is read.**

```sh
python3 .agents/skills/design-system/scripts/layout_check.py            # every UI file, against the baseline
python3 .agents/skills/design-system/scripts/layout_check.py <file> …   # the files a change touched
```

- [ ] (script) **G4** a spacing value off the brief's 4 px base in a padding, margin or kit spacing call — 0 hits
- [ ] (script) **G6** an object placed at literal coordinates — 0 hits
- [ ] (script) **G7** a layout, surface or spacing number written outside the kit, in `components/folloup/` or
  `tests/host/kit_page.cpp` — 0 hits
- [ ] The run read the UI files you expected — its last line counts the C and C++ files it read and names where the
  base came from; "read no UI files" means the run checked nothing
- [ ] (host) The screen audit, `tests/host/screen_audit_lvgl_test.cpp` — each pair's ink gap against its group's, the
  ladder's 25 % steps, padding and gaps on the spacing tokens (LAYOUT §7.1, §7.3, §7.5)
- [ ] The draft's layout spec covers every region and every page (Do 13)
- [ ] One primary item, one column, the regions in their places (Do 2, Do 3)
- [ ] Every gap a token, named by role and on the scale, internal ≤ external; a one-off argued (Do 4)
- [ ] Room for the ring at every edge and gap; the ring always on the glass (Do 5, Do 11)
- [ ] Pages of whole rows; nothing scrolls by pixel (Do 7)
- [ ] The longest string fits or wraps as the type spec says (Do 9)
- [ ] Focus and the page kept through an overlay — handed to the person (Do 10)

G4 reads LVGL's `lv_obj_set_style_pad_*`, `lv_obj_set_style_margin_*`, `lv_style_set_pad_*` and `lv_style_set_margin_*`
setters (`all`, `top`, `bottom`, `left`, `right`, `row`, `column`, `hor`, `ver`, `gap`) whose value is a literal
number, a cast allowed; a value that names something — a token, an expression — passes, and 0, 1 and 2 px pass as
hairlines. It reads the kit's spacing calls too: `SpaceAbove`, `SpaceBelow`, a `MakeStack` top, bottom or gap. The base
is the greatest common divisor of the spacing scale's steps in DESIGN.md's front matter —
`xs` to `2xl`, 4 px. G6 reads `lv_obj_set_pos` with two numbers that are not both 0. Both read C and C++ files and skip
their comments, never a `/*` inside a string. A sanctioned hit carries `layout-exception` on its line with the reason.
G7 reads FolloUp's screens and the kit page only — never `components/widgets/` or `components/ui/`, where the kit's pieces
are made — for `lv_obj_set_style_` and `lv_style_set_` of `pad_*`, `margin_*`, `bg_color`, `border_*`, `radius` and
`text_align`, for `lv_obj_set_flex_flow`, and for an `lv_obj_create` object that `lv_obj_set_pos` places in the same function:
what the kit's `widgets/layout.h` and `ui::NewRule` already build; and for a number, not a token, in a kit spacing call. A
sanctioned hit carries `kit-exception: <reason>`. The
screen audit's frames gate holds the rest: an audit frame — a screen, an overlay, the status line, a page of the kit — that is any other than the approved one fails it.
G1, G2, G3 and G5 are reserved numbers, never reused. The check cannot see a gap on the base but off the scale, a ring
clipped at the margin, a page that shows part of the next, or a screen with two primary items — the draft, the screen
audit, the review and the glass find those.

## 5. Traps

- **Rows look uneven although each uses a token** → each child carries a margin, doubled between two and missing at
  the ends → the container's `pad_row` (Do 4).
- **A pair's gap measures 8 but looks like 16** → it is set between line boxes, whose leading adds white → measure
  between the texts' own boxes; `widgets::detail::Glue` takes the leading back (LAYOUT §7.1; STICKY_DESIGN_TOKENS §4).
- **The ring is cut off at the glass's edge or a container's** → the margin or the container's padding is under the
  ring's reach → `ui::LetRingOut` on the container, or a margin of at least the reach (Do 5).
- **Two rings touch** → stops closer than `spacing.md` → the item gap, which the header asserts holds both reaches
  (Do 5).
- **The next page's first row shows at the foot** → the band is cut by pixels, not by whole rows → the list's pages
  are whole rows, with room added under the last page (Do 7; STICKY_DESIGN_TOKENS §10.1).
- **The screen jumps when news arrives** → the status band is added on arrival, not reserved → reserve its row and leave it
  white until news comes (LAYOUT §3).
- **UP scrolls a container instead of moving the ring** → every LVGL object is scrollable by default → clear
  `LV_OBJ_FLAG_SCROLLABLE` on containers that should not scroll (LAYOUT §12).
- **A mock looks spacious and the glass looks crowded** → the mock drawn at phone size → draw at 480 × 800 and view it
  at the glass's size (LAYOUT §13).

## 6. Sources

**Where each rule comes from.**

| Topic | Where |
| --- | --- |
| The principles, the spec, the review | [layout.md](layout.md) |
| FolloUp's glass, regions, spacing and paging | [DESIGN → Layout](../../../../DESIGN.md#layout); [STICKY_DESIGN_TOKENS §4](../../../../docs/STICKY_DESIGN_TOKENS.md#4-space-strokes-and-shapes), [§10](../../../../docs/STICKY_DESIGN_TOKENS.md#10-paging-and-the-swipe) |
| Spacing scales on a 4 or 8 base | IBM Carbon, Spacing; Atlassian Design System, Spacing; Shopify Polaris, Space; Bryn Jackson, "The 8-Point Grid" |
| Spacing by role, the ladder, one-offs, one-bit screens | The keys and URLs are in LAYOUT §7.8 (Carbon, Atlassian, Polaris, Primer, Material, Curtis, Refactoring UI, Every Layout, NNG, TRMNL, Playdate, EI2030) |
| LVGL: flex, grid, styles, scrolling | LVGL 9 docs — Flex, Grid, Style properties, Scroll |
