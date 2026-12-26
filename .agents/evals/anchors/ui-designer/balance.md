# ui-designer — Balance, alignment, white space

What scores of 0, 2 and 4 look like on this dimension, for the `ui-designer` judge. Alignment, white space and visual weight across the screen: shared edges, nothing crowded, nothing floating. Its weight is in `.agents/evals/weights.json`; how it is scored is the judge's rubric, Quality (.agents/HARNESS.md §12).

**Measured proxies — built.** The screen audit, `screen_audit.py`: the distinct left edges of start-aligned words on each view (at most 3), and words cut off by their box (none). A word its view clips — its box not whole inside what an ancestor shows, as a scrolled page's window cuts a heading at its top or foot — is no left edge: what shows of it starts wherever the cut falls (`tests/host/screen_audit_lvgl_test.cpp`, `ClippedByView`, held by its left-edge fixture). So a clipped word is skipped, and a skipped edge is no evidence that it fits: a page that stops scrolling shows its edges again, so judge that word where the page rests with it whole. `verify.py proxies --judge ui-designer` runs them; a value out of its range caps this dimension at 2.

**How to use it.** Find the level the work sits nearest, quote the evidence — a file and line, a screenshot, a measured value — and give 1 or 3 when it sits between two. The person's own examples, under From the person, outrank the ones written here.

## 4 — what good looks like

- [ref-4-payments](../img/ref-4-payments.jpg) — titles share one left edge; each icon sits on its title's first line, not centred on the block; the chevrons share one right column.
- [ref-2-balance-card](../img/ref-2-balance-card.jpg) — labels left, values right on one edge, a rule setting the total apart; room around the hero.

## 2 — acceptable, with a clear gap

- One stray left edge or a block crowding the margin; the screen still reads in one pass.
- [current-pairings](../img/current-pairings.png) panel 14 — a disabled dropdown's name at x 40 and its reason at x 24: two left edges for one setting.

## 0 — what fails it

- Centred and left-aligned text mixed in one column, content against the bezel, a screen heavy on one side with nothing to balance it.

## From the person

- **2026-11-29, poor** (T10) — "We have a no 3 button rule for the carousel, the skip should be a link to the right of the the pagination dots with space between the pagination and "Skip" in same size font so skip flush right" — [2026-11-29-ui-designer-balance-carousel-foot-mock1.png](../img/2026-11-29-ui-designer-balance-carousel-foot-mock1.png)
- **2026-11-29, poor** (T14) — "Are you using our button icon components? Because these icons do not look vertically and horizontally centered in the buttons" — [2026-11-29-ui-designer-balance-person-footer-crop.png](../img/2026-11-29-ui-designer-balance-person-footer-crop.png)
- **2026-11-29, poor** (T15) — "The icons in the status bar are still a bit too bit, make them a bit smaller" — [2026-11-29-ui-designer-balance-home-mock2.png](../img/2026-11-29-ui-designer-balance-home-mock2.png)
- **2026-11-29, poor** (T18) — "The star icon should be vertically centered with the title" — [2026-11-29-ui-designer-balance-3.png](../img/2026-11-29-ui-designer-balance-3.png)
- **2026-11-29, poor** (T22) — "fix this white outline it shouldn't show, numbers should vertical and horizontally center in the badge" — [2026-11-29-ui-designer-balance-11.png](../img/2026-11-29-ui-designer-balance-11.png)
- **2026-11-29, poor** (T24) — "the checkbox is too big, the time and icon needs to be vertically centered." — [2026-11-29-ui-designer-balance-14.png](../img/2026-11-29-ui-designer-balance-14.png)
- **2026-11-30, poor** (T37) — "check box is enough, but the check mark icon needs to shrink it looks clipped as it's too large" — [2026-11-30-ui-designer-balance-todos-mock1.png](../img/2026-11-30-ui-designer-balance-todos-mock1.png)
- **2026-11-30, poor** (T40) — "You need to reduce the wifi icon sizes" — [2026-11-30-ui-designer-balance-wifi-mock2.png](../img/2026-11-30-ui-designer-balance-wifi-mock2.png)
- **2026-11-30, poor** (T44) — "Make the ruller a bit shorter it's too tall right now"
- **2026-11-30, poor** (T47) — "I want you to fit both the time and date rollers on one page"
- **2026-11-30, poor** (T48) — "reduce the height of the rollers" — [2026-11-30-ui-designer-balance-33.png](../img/2026-11-30-ui-designer-balance-33.png)
- **2026-12-26, good** (T61) — "Yes — the person, asked how Settings' smaller toggles and the new Voice section (Mic, Wake word) look and feel on the glass"
