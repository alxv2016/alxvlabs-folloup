# ui-designer — Consistency across screens

What scores of 0, 2 and 4 look like on this dimension, for the `ui-designer` judge. The same thing looks and behaves the same on every screen: rows, insets, glyphs, focus, the words for one action. Its weight is in `.agents/evals/weights.json`; how it is scored is the judge's rubric, Quality (.agents/HARNESS.md §12).

**Measured proxies — built.** The screen audit, `screen_audit.py`: a type size and weight that is no DESIGN.md role, the same pair of roles spaced alike on every view, and Back in one place on every screen. `verify.py proxies --judge ui-designer` runs them; a value out of its range caps this dimension at 2.

**How to use it.** Find the level the work sits nearest, quote the evidence — a file and line, a screenshot, a measured value — and give 1 or 3 when it sits between two. The person's own examples, under From the person, outrank the ones written here.

## 4 — what good looks like

- One row component everywhere a row appears, with one inset and one gap; one glyph for one meaning; the same action named and placed the same on every screen. Atlassian and Carbon both ship a row or list item once and reuse it — a screen never restyles it.

## 2 — acceptable, with a clear gap

- A shared component reused, but one family drifts — FolloUp's toggle, checkbox and radio button rows start their words at x 24 where its other rows start at x 40 ([spacing-overlay](../img/spacing-overlay.png), panel 2 beside panel 1).

## 0 — what fails it

- Each screen its own: a row built by hand per screen, two looks for one state, two words for one action.

## From the person

- **2026-11-23, poor** (T4) — "Don't change my checkmarks, radio, and switch components, I've asked you to fix typography and spacing not make changes to ui components"
- **2026-11-25, poor** (T5) — "You need to follow the original design more closely I don't like how you've layout the design" — [2026-11-25-ui-designer-consistency-agent-session-mock1.png](../img/2026-11-25-ui-designer-consistency-agent-session-mock1.png)
- **2026-11-25, poor** (T6) — "one line not space apart fucking listen"
- **2026-11-25, poor** (T7) — "that means the On and selection as well — 'labels should all be the same size as Sound labels for all controls' covered every word in the controls, not only the names"
- **2026-11-27, poor** (T8) — "there should never be 3 buttons on screen, a third option would always be a link style button or a smaller style chip within the body of the content. Forget should be be a chip under the content description "Saved, not connected""
- **2026-11-29, poor** (T12) — "Skip isn't a button so the focus should be around the word itself like a link" — [2026-11-29-ui-designer-consistency-carousel-foot-mock2-row.png](../img/2026-11-29-ui-designer-consistency-carousel-foot-mock2-row.png)
- **2026-11-29, poor** (T13) — "Your port looks like shit, who told you to change the style of the design? Port it like the original just use our components and tokens, the status bar has a light grey background, the font is small the icons are balanced and it has white outline to make it legible. the smaller button icons at the bottom are there for a reason. The spacing is all wrong" — [2026-11-29-ui-designer-consistency-home-mock1.png](../img/2026-11-29-ui-designer-consistency-home-mock1.png)
- **2026-11-29, poor** (T23) — "Fix the font, this doesn't look like the correct font being rendered here. There's rule in this repo that we do not SHOW accessibility instructions because there is no concept for screen reader description on an embedded device" — [2026-11-29-ui-designer-consistency-13.png](../img/2026-11-29-ui-designer-consistency-13.png)
- **2026-11-29, poor** (T30) — "reduce the border radius for the focus" — [2026-11-29-ui-designer-consistency-20.png](../img/2026-11-29-ui-designer-consistency-20.png)
- **2026-11-30, poor** (T31) — "Why are the disabled chevrons not the same? The left one is thicker both should look like the right one" — [2026-11-30-ui-designer-consistency-21.png](../img/2026-11-30-ui-designer-consistency-21.png)
- **2026-11-30, poor** (T34) — "the vibe card should have more border radius" — [2026-11-30-ui-designer-consistency-vibe-mock4.png](../img/2026-11-30-ui-designer-consistency-vibe-mock4.png)
- **2026-11-30, poor** (T38) — "Details view doesn't need the card drop the card outline, use the date as the title" — [2026-11-30-ui-designer-consistency-details-mock2.png](../img/2026-11-30-ui-designer-consistency-details-mock2.png)
- **2026-11-30, poor** (T42) — "No our time should be using the spinner component we have"
- **2026-11-30, poor** (T45) — "the time zone dropdown should have the standard input outline"
- **2026-11-30, poor** (T49) — "Don't move the button up, leave it where it was"
- **2026-11-30, poor** (T50) — "keep byte 90's layout:" — [2026-11-30-ui-designer-consistency-35.png](../img/2026-11-30-ui-designer-consistency-35.png)
- **2026-11-30, poor** (T51) — "Let's use Del, so the font is the same size as OK"
- **2026-11-30, poor** (T54) — "in the onboarding image use the logo not just the words folloup" — [2026-11-30-ui-designer-consistency-36.png](../img/2026-11-30-ui-designer-consistency-36.png)
- **2026-12-21, poor** (T56) — "the X icon in the close button doesn't match the size and weight for the Prev and Next Chevrons"
- **2026-12-30, poor** (T63) — "Scan files should be full width like the other buttons"
- **2027-01-01, poor** (T67) — "language should be using the select input component like timezone not the segment that's for tabs only"
