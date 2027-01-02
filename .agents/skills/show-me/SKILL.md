---
name: show-me
description: >-
  Makes every picture FolloUp's work needs, at the lowest fidelity that answers the question — a diagram (a Mermaid flow, sequence or state diagram drawn in one small HTML page and opened, or a text view for code: pseudocode, a call tree, a file tree, a short diff), a sketch (a screen as labelled grey boxes beside the real frames already on disk — the host frames in build/host/** and the glass's frames from tests/bench/screenshot.py), or a mock (a screen at the reTerminal Sticky's 480 × 800, one to one, at one bit a pixel, as every product refresh paints it, and as a host greyscale render in four levels, rendered on LVGL's real widgets from a scratch copy of the code in DESIGN.md's tokens and Bitcount compiled at one bit a pixel, with a spacing-overlay copy and a values file, and an approved mock kept in .cache/mocks/<screen>/). The one place the ux-designer and the ui-designer draw from, and the person can ask it for a diagram or a mock at any time. A picture approves nothing by itself; whether a mock needs the person's yes is the ui-designer's gates' to say. Use when the person says /show-me, "show me", "draw it", "mock it up" or "what does that look like", when the ux-designer maps a flow or a new feature, when the ui-designer drafts a screen for gate 1, or when a flow, a structure or a change would be judged quicker as a picture than as prose.
metadata:
  scope: project
---

# Show me

The one skill that makes pictures: a diagram to see how something works, a sketch to see where something new goes,
a mock to see how a screen will look on the Sticky's glass. Pick the lowest fidelity that answers the question; each
step up costs more.

The page that draws diagrams and lays out frames is [references/template.html](references/template.html). A mock's
greys, type, sizes and screens come from [DESIGN.md](../../../DESIGN.md), the token header and the frames the firmware
already renders, never from this skill. When a mock needs the person's yes is the `ui-designer` skill's gates' to say;
when a flow needs it, the `ux-designer`'s brief.

**The glass.** 480 × 800 portrait, one to one, at 235 ppi — the 800 × 480 panel turned on its side (DESIGN → Layout →
The one glass). Every product refresh, partial or full, paints one bit a pixel, greys as their dithers; only the bench
build's greyscale refresh paints four levels (STICKY_EPAPER_WAVEFORMS §3.7).

## When to use

- **The person asks** — `/show-me`, "show me", "draw it", "mock it up": make the view they asked for, at the fidelity
  they named, or the lowest one that answers them.
- **The `ux-designer`** maps a flow, a path or a new feature: a diagram, or a sketch beside the screens that exist.
- **The `ui-designer`** drafts a screen or a component for gate 1: a mock.
- **Any agent** whose point would be judged quicker as a picture offers one — in the main session, "Want me to show
  this?"; in a subagent's report, a last line `Offer show-me: <the view and what it shows>` — and makes it only on the
  person's yes.

## Rules

### Do

1. **Choose the fidelity by the question, the lowest that answers it:**

   | Fidelity | Answers | Made as | Cost |
   | --- | --- | --- | --- |
   | Diagram | How it works, in what order, who calls whom, which file holds what | Text views in the reply for code; a Mermaid diagram drawn in the page for flows | Seconds |
   | Sketch | Where something new goes, beside what exists | The page: real frames from disk, the new part as a labelled grey box | A minute |
   | Mock | How a screen will look on the glass | The screen at 480 × 800, one bit a pixel and a host greyscale render, on LVGL's real widgets, in DESIGN.md's tokens and Bitcount, a spacing-overlay copy, a values file | Minutes |

2. **Pick the view inside a diagram by the question** — pseudocode for logic, a call tree for who calls what, a
   shallow file tree with notes for where things live, a short `diff` for what a code change moves, a Mermaid
   flowchart for steps and paths, a sequence diagram for who talks to whom, a state diagram for modes.
3. **Show every picture as a picture** — Mermaid's source reads as code in a chat, so draw it in the page
   ([references/template.html](references/template.html)), open it (`open`), and hand it over as a link with its
   absolute path. Text views for code stay in the reply.
4. **A complex flow is an overview, then detail** — 5 to 8 boxes for the whole, then one small diagram per busy step,
   each under a heading and one line of context; one idea per diagram, about 15 boxes at most, split past that; error
   paths and alternatives in a diagram of their own; related steps grouped in a labelled subgraph.
5. **Draw anything new as new** — in a diagram, a dashed box labelled "New"; in a sketch, a grey box with its parts as
   plain words. A diagram or sketch never draws a screen that does not exist yet as a design; that is a mock.
6. **Use only frames already on disk** in a diagram or a sketch — the host frames in `build/host/**`, the glass's
   frames from `tests/bench/screenshot.py`, a mock in `.cache/mocks/` — each named in its caption.
7. **Make a mock as the glass shows it** (Making a mock, below) — at 480 × 800, one bit a pixel and a host greyscale
   render, on LVGL's real widgets, in DESIGN.md's tokens and Bitcount compiled, every state that changes the layout, a
   values file beside it, and the spacing overlays on a copy.
8. **Keep every picture outside the tracked tree** — the session's scratchpad, or `build/` where it is ignored. A
   diagram's or sketch's footer says "Explains; approves nothing." **A mock the person approves is copied, with its
   values file and sources, to `.cache/mocks/<screen>/`, which is ignored and outlives the session** — the system
   empties a temp scratchpad within days, and the build reads the approved draft later.
9. **Place each picture next to the short text it supports**, keeping only the steps, calls, files, states and
   elements the question needs.

### Never

- **Make a picture nobody asked for** — offer it, and wait for the person's yes; a mock for gate 1 is part of the
  `ui-designer`'s work, which the person asked for.
- **Treat a diagram or a sketch as a design to approve**, or a mock as approved because it exists — a yes is the
  person's, recorded by the gates that need it.
- **Answer a question about the look with a diagram, or a question about how it works with a mock.**
- **Flash the Sticky to make a diagram or a sketch** — they use what is on disk. A mock renders on the host, never on
  the board.
- **Draw a mock in a font, size or grey the glass cannot show** — a browser font, a smooth grey on a partial, a size
  Bitcount is not compiled at; the mock lies about the glass.
- **Draw a key legend or an instruction in a mock of any screen but Welcome** (DESIGN → Accessibility).
- **Commit a picture, or put it in the repo** — a doc that needs a diagram writes its own Mermaid.

## Making a diagram

1. Name the point in one sentence; pick the view (Do 2).
2. Code: write the text view in the reply, next to its sentence.
3. A flow: write the Mermaid, split it past about 15 boxes (Do 4), copy the template to
   `<scratchpad>/show-me/show-me-<topic>.html`, fill in the title, one line of context and the diagrams, open it, and
   hand over its path as a link.

## Making a sketch

1. List the real screens around the new part, and find their frames on disk — the `host` check's frames in
   `build/host/**` (`*_partial.pgm`, `*_full.pgm`, the screen audit's PNGs in `build/host/audit/`), a frame of the glass
   the `bench-runner` took, or a kept mock.
2. Copy the template; put the frames in its frame row, in the order a person meets them, each captioned; put the new
   part between them as a grey box labelled "New — sketch", its contents as plain words.
3. Open it and hand over its path. A sketch that grows into a design question becomes a mock.

## Making a mock

1. **Read first** — DESIGN.md (its principles, tokens, components and the screens nearby), the brief the mock follows
   (a UX brief for a new flow), and the skills its parts call for: `design-system` with its layout and typography
   rules, `accessibility`, `ux-content`; what a change redraws goes to the `motion` skill, how a key or touch behaves to
   `input-and-feedback` (INPUT §8, the input spec). For one of FolloUp's screens, its section in
   FOLLOUP_APP; for a port, the old screen's code and its items.
2. **Render it on the host, where it costs nothing** — from a scratch copy of the repo in the scratchpad, never as a
   change to the product: a host program on LVGL that builds the screen from the kit's real widgets and DESIGN.md's
   tokens in Bitcount compiled at one bit a pixel, and writes the frame at 480 × 800, one to one, as the glass would
   receive it — the way the `host` tests in `tests/host/` draw theirs. Write each state as the partial form (one bit a
   pixel; greys as their dithers, a grey text or line solid) and a host greyscale render (four levels, which no product
   refresh draws). Reach each state by the keys or the widget's own call, never by a value forced on a widget, and name
   any value the render had to set (DESIGN_GATES §4). For viewing, a copy scaled up by a whole factor, nearest
   neighbour; judge it also at the glass's physical size, from where the Sticky hangs.
3. **Draw every state that changes the layout** — empty, waiting, error, success, the longest string, the large-text
   room, a list on its first and a later page, the ring on a stop at each edge.
4. **Write the values file beside it** — `<screen>_mock<n>.md`: each element's widget, its tokens (grey role, type role,
   spacing, stroke, radius), its states, the focus order and the input map, each text's contrast against what the
   glass paints under it on each refresh, the accessibility decisions, the layout spec (regions, pages, spacing by role,
   the ring's room), and each text's role, emphasis, wrap, numbers and glyph ranges.
5. **Draw the spacing overlays on a copy beside the clean frame, never over it** — margins (the space between
   elements) in yellow or orange hatching, padding (the space inside an element) in green, each band labelled with its
   px and, where there is room, its role or token. A built sheet gets the same, on a copy of the host frame.
6. **Look at it yourself, then show it** — fix every contrast failure on both refreshes first; save
   `<screen>_mock<n>.png` (partial and full) with its values file; a change is a new mock, `n + 1`.
7. **Ask open questions with concrete outcomes** — "a sheet or a full screen?", with a mock of each when it matters.
8. **Keep an approved mock** — copy it, its values file and its sources to `.cache/mocks/<screen>/` (Do 8).

## Checks

- [ ] The fidelity is the lowest that answers the question, and the person asked for the picture or said yes to it
- [ ] A diagram: one idea, about 15 boxes at most, an overview before detail; drawn in the page and opened
- [ ] Anything new is drawn as new; every frame shown is on disk and named
- [ ] A mock: 480 × 800, one bit a pixel and a host greyscale render, rendered on LVGL's real widgets in DESIGN.md's
      tokens and Bitcount compiled, every layout state, a values file, an overlay copy beside the clean frame,
      contrast fixed on both refreshes before it was shown
- [ ] An approved mock copied with its values and sources to `.cache/mocks/<screen>/`
- [ ] Every picture is outside the tracked tree, handed over as a link with its absolute path

## Traps

- **The diagram shows as code in the chat** → Mermaid was pasted as text → draw it in the page and open it.
- **The page is blank** → the browser could not load Mermaid from its CDN, offline → hand over the Mermaid as text
  with a line saying why, or open the page once online.
- **A sketch is read as a design** → a new part was drawn as pixels, or the footer was dropped → a grey box labelled
  "New — sketch", and keep the footer.
- **A mock looks right on the monitor and small at the Sticky** → it was judged scaled up → judge it at the glass's
  physical size too.
- **A mock reads in grey and the glass shows it broken** → only the greyscale render was drawn → draw the one-bit
  form beside it, as every product refresh paints; a screen that reads only in greyscale fails.
- **The mock's words fit and the glass's wrap** → the mock was drawn in another font or size → render on LVGL with
  Bitcount compiled at its size.
- **The approved mock is gone when the build starts** → it stayed in a temp scratchpad the system emptied → copy it to
  `.cache/mocks/<screen>/` on the yes (Do 8).
- **The overlays hide the design** → they were drawn on the only frame → draw them on a copy beside it.

## Sources

| Topic | Where |
| --- | --- |
| The glass, the greys, the type, the components | [DESIGN.md](../../../DESIGN.md) |
| Each role on both refreshes, the token header | [CONTRAST](../design-system/references/contrast.md); [DESIGN_BRIEF §15](../design-system/references/brief.md#15-tokens-in-code) |
| The gates a mock passes | The `ui-designer` skill, `references/gates.md` |
| The technique of the smallest visual that makes the point | Inspired by [HumanLayer's show-me](https://github.com/humanlayer/skills/tree/main/plugins/show-me) |
| Mermaid's diagram types and syntax | [Mermaid](https://mermaid.js.org/intro/) |
