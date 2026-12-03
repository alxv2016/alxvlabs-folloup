# FolloUp — UI Port

> **STATUS: IN PROGRESS.** Home is built on the kit with mocked data, from the approved mock 6 (the 26 px type scale, a black focused row, the
> icons re-cut, the larger battery), approved as built and signed off on a V1.0 board at run 128. Follow-ups and the Sticky overlay are built over the
> mocked model from the approved mocks 8 and 10 and drawn on the host 0 px against every frame of both (§8); their built yes and the glass wait for the
> person. The screens after them are mocked and approved and not built, and four of their mocks the 26 px scale breaks (§7).

The plan and the rules for putting FolloUp's own screens onto the kit: the earlier firmware's UI, with its logic left as it is, drawn
in DESIGN.md's tokens and the kit's components, over a mocked model until the logic is ported. For anyone building the next screen
of the port, and for the agents that do.

**Source of truth.** The earlier firmware's code, outside this repo (`folloup-sticky`), for what each screen does: its logic is
the port's, read from it before a screen is built. [DESIGN.md](../DESIGN.md) wins for every look, token and rule; the code is
`components/folloup/` and the kit in `components/widgets/` and `components/ui/`. This doc holds the order, the status and the decisions of
the port, and where the temporary pieces are.

**Related.** [DESIGN.md](../DESIGN.md) (the rules and the Exceptions the port adds),
[STICKY_DESIGN_TOKENS](STICKY_DESIGN_TOKENS.md) (the keyline, the badge and the banner's code, §4),
[APP_ARCHITECTURE](APP_ARCHITECTURE.md) (the `folloup` feature, the footer's moves, §7),
[STICKY_UI_KIT_PORT](STICKY_UI_KIT_PORT.md) (the kit the screens are built on).

**Stability.** Code comments cite this doc's `§n`; never renumber a section.

**Legend.**

| Tag | Source |
| --- | --- |
| `[P]` | The person's decision, recorded with `verify.py decision` |
| `[R]` | The plan's recommendation, taken because the person has not decided it |
| `[HOST]` | Measured on the computer, on LVGL's real renderer and the real fonts, not on the glass |

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [Rules](#1-rules) | What the port keeps and never does |
| 2 | [The screens and their order](#2-the-screens-and-their-order) | The port order, each screen's status, the route ids |
| 3 | [How Home is built](#3-how-home-is-built) | The parts, the files, the footer's moves |
| 4 | [The mock model](#4-the-mock-model) | What Home shows, the variants, how the logic replaces them |
| 5 | [Decisions](#5-decisions) | What the person decided and what the plan recommends |
| 6 | [Marked for removal](#6-marked-for-removal) | The hardware test, the footer's stand-in routes, the mock word |
| 7 | [Open items](#7-open-items) | What only the glass or the logic can settle |
| 8 | [How Follow-ups and the Sticky are built](#8-how-follow-ups-and-the-sticky-are-built) | The parts and files, the timeline, the actions, the Sticky card, the model's data and its variants |

---

## 1. Rules

### Do

1. **Keep the earlier firmware's logic and change only the UI** — read the old code before a screen is built, and build its behaviour.
   A follow-up is a flag on any recording, never a prioritised to-do, because that is the old's model, and the person ruled that the logic
   is not changed (`[P]`, 2026-11-30). A change to logic is the person's own, recorded as such.
2. **Mock every screen and overlay and get the person's yes before building it** — in the port order, one at a time, in DESIGN.md's tokens
   (`[P]`, 2026-11-29). The built screen then goes beside its mock for a second yes.
3. **Keep the old's structure** — its blocks, their order and places, its geometry, drawn with the kit's components and tokens, and
   the old's own art cut by `make_marks.py` (`[P]`, 2026-11-29: "port it like the original").
4. **Build a screen over the mock model** (§4), so the logic can replace the data without a screen changing.
5. **Open a route only when the screen exists** — a row or tile whose screen is not built is a stop that ticks and opens nothing; no
   stand-in screen and no "coming soon" (`[P]`, 2026-11-29).
6. **Draw the footer from the one table** — `MakeFooter` in `components/folloup/footer.cpp`, on every screen but Welcome.

### Never

- **Draw a key legend or instruction on any screen but Welcome** — onboarding is the one screen that teaches the keys (`[P]`,
  2026-11-30; DESIGN → Accessibility).
- **Change what a mock settled at the built gate** — a different layout is a new mock and a new yes.
- **Put a FolloUp screen in `app_shell`** — screens are the `folloup` feature's, registered with `app_hooks` (APP_ARCHITECTURE §2).

---

## 2. The screens and their order

**The order is the old menu's** (`[P]`, 2026-11-29): Home, then Follow-ups and Sticky, Summary, Vibe check, Notes, To-dos, then Details,
Record, Settings, Wi-Fi, Time and Welcome. The lock screen is out for now.

| Screen | Route | Reached from | Status |
| --- | --- | --- | --- |
| Home | root | boot; the footer's Home | Built from mock 6, approved as built, signed off on V1.0 at run 128; V2.0 not run |
| Follow-ups | `followups` | Home's first row | Built from mock 8 on the host, 0 px against its 12 frames on both refreshes; the built yes and the glass wait (§8) |
| Sticky | overlay, no route | the footer's Sticky | Built from mock 10 on the host, 0 px against its 42 frames on both refreshes; the built yes and the glass wait (§8) |
| Summary | `summary` | Home's second row | Mock approved |
| Vibe check | `vibe-check` | Home's third row | Mock approved |
| Notes | `notes` | Home's fourth row | Mock approved |
| To-dos | `todos` | Home's fifth row | Mock approved |
| Details | `details`, item id | an item in a list | Mock approved |
| Record | overlay, no route | holding OK | Mock approved |
| Settings, Wi-Fi, Time | `settings`, `settings.wifi`, `settings.time` | the footer | Mock approved |
| Welcome | `welcome` | first run | Mock approved |

```mermaid
flowchart TD
  home["Home: the root"]
  home -->|a row, once its route exists| list["Follow-ups, Summary, Vibe check, Notes, To-dos"]
  list --> details["Details"]
  home -->|Settings, Wi-Fi, Time: GoTo| hw["hw: the hardware test, until step 3"]
  home -->|Sticky| sticky["the Sticky overlay, over any screen"]
  list -->|Home: PopToRoot| home
  home -->|Home on Home: a full refresh| home
```

---

## 3. How Home is built

**Home is the status bar, a content column and the global footer, filled by the `folloup` feature into the root `app_shell` styles.**

- **The blocks, from the top**, on the earlier firmware's distances: the status bar is 44 px, `chrome`. The date line stands `spacing.xl` under it,
  the greeting in `headline` 4 px under the date; the tracker or the banner 48 px under the greeting. Five menu rows stand `spacing.md`, 16 px, under it,
  on the old's 72 px pitch, each 440 wide in from the column's sides by `spacing.xs` (DESIGN → Components → Menu list). The footer is 96 px. The date line and the tracker's
  line are `caption` on a 32 px line at the 26 px scale, so the rows stand 18 px lower than mock 5 put them. The first is at y 272, and the last
  ends at 619, 100 px above the tiles (52 px with a two-line greeting, 26 with the banner and a two-line greeting) `[HOST]`. A greeting of two lines moves the
  tracker and rows down 48 px, and the status bar, date and footer stay. Content is `spacing.md` in from the glass's sides, an exception for Home
  (DESIGN → Exceptions → The port's side margin).
- **The greeting** is one of the list in `components/folloup/greetings.h`, picked at random each time Home is built or entered, never on a
  timer, skipping any that measure over two lines at the width beside the star (`greeting_rules.h`, held by `tests/host/greeting_wrap_lvgl_test.cpp`
  `[HOST]`). The star stands `spacing.sm` after the last line, centred on the line's cap height by `ui::TextInk`.
- **The date** is the old's form, "Sunday — Nov 29, 2026": the weekday, a 24 px hairline rule for the dash, the date (`[P]`, 2026-11-29); "Date not set"
  while the clock is unset.
- **The tracker** is the kit's progress bar over two `caption` lines, "To-dos" and "2 of 5 done" or "No to-dos yet". With no recordings, or
  no card, the banner takes its place — "A fresh page, waiting for your ideas", "No SD card"
- **The rows** are `widgets::MakeMenuList`: Follow-ups, Summaries, Vibe check, Notes, To-dos, a count badge on three of them. A focused row is
  black with white words and a white badge face, the ring kept (DESIGN → Exceptions → The menu row's focus fill). The digits' ink stands
  7 px from the badge's top and bottom and left and right within a pixel (10 and 9 for two and three digits, 18 and 17 for one), at rest and focused `[HOST]`.
- **The footer** is `widgets::MakeNavFooter`: the mic status at the left, five `nav-tile`s at the right (icon buttons on `chrome`: Settings, Wi-Fi, Time, Sticky, Home).
  The mic is plain when ready, a black tile while recording, slashed when there is no card (`[P]`, 2026-11-30); it is never a stop.
- **The focus walk** is the five rows, then the five tiles, wrapping; the status bar, the date, the greeting, the tracker, the banner and the
  mic are no stops.
- **The footer's moves**: Settings, Wi-Fi and Time `GoToRoute` and replace what is above Home; Home `PopToRoot`s, or on Home asks a full refresh
  (`[P]`, 2026-11-29); Sticky opens its overlay over the screen it is pressed on (§8); the tile of the screen the footer is on only ticks (APP_ARCHITECTURE §7).

| File in `components/folloup/` | Holds |
| --- | --- |
| `folloup.cpp` | `Install()`: registers Home's builder and entry step, the `followups` route and the `mock` console word with `app_hooks` |
| `home.cpp`, `home.h` | Home's blocks, `Build`, `Enter` and `Apply` — a variant switch updates everything in place, one partial refresh |
| `footer.cpp`, `footer.h` | The one footer table and its moves |
| `mock_model.cpp`, `mock_model.h` | The mock model (§4, §8) |
| `followups.cpp`, `followups.h` | The Follow-ups screen and its actions (§8) |
| `sticky.cpp`, `sticky.h` | The Sticky overlay (§8) |
| `greetings.h`, `greeting_rules.h` | The list of greetings and the line count that skips a long one |

The new kit parts are `widgets::MakeStatusBar`, `MakeCountBadge`, `MakeMenuList`, `MakeBanner` and `MakeNavFooter`; the keyline across the kit is
`ui::AddKeyline`, and the earlier firmware's art is cut by `components/widgets/marks/make_marks.py` from its third source folder.

---

## 4. The mock model

**Home reads `folloup::Home()` and `folloup::Status()` and nothing else, so the ported logic replaces the data and no screen changes.**

| Variant | Home shows | Status bar |
| --- | --- | --- |
| P1 populated | tracker 2 of 5; badges 3, 12, 5 | B1: 10:42 AM, Wi-Fi connected, Gemini, 82 % |
| P2 partial | "No to-dos yet" and an empty bar; a badge on Notes only (3) | B2: 9:05 AM, Wi-Fi off, 15 % |
| P3 extremes | date not set; 12 of 128; badges 99, 128, 128; a two-line greeting | B4: clock unset, not connected, "--%" |
| E empty | the first-capture banner, no badges | B3: 12:00 PM, phone setup, 100 % charging |
| N no card | the no-card banner, no badges, the slashed mic | B1 |

- **The clock is static** until the logic's RTC read lands; the minute tick DESIGN names (`motion.clock-tick`) arrives with it, and its refresh
  cost is measured then (`[R]`).
- **The bench word `mock p1|p2|p3|e|n`** shows a variant on the glass through `app_hooks::OnConsoleWord`, under the LVGL lock; B5, the widest bar, is drawn by
  `tests/host/home_lvgl_test.cpp` only. Follow-ups' and the Sticky's variants are the same word, `mock f1|f2|f3|f4` and `mock s1|s2|s3|s4|s5|s6` (§8).
- **A battery whose level is unknown** is the empty glyph and "--%", and Wi-Fi connecting is "not connected": the old's art has neither (`[R]`).
- **The glyphs** are the earlier firmware's 44 px art 1:1 (the footer's five, the mic, the banner's icon, the battery 42 × 22), its own 36 px
  star by the greeting, the status star and the Wi-Fi at the 32 px box. The Wi-Fi is cut like the rest, as mock 6 drew it. The script `make_marks.py` documents the rule.

---

## 5. Decisions

**Each row is a decision the person made (`[P]`) or a recommendation the build took because they have not decided it (`[R]`).**

| Decision | Source | Why |
| --- | --- | --- |
| The date line keeps the old form "Sunday — Nov 29, 2026" | `[P]` 2026-11-29 | The old's, over DESIGN's "Sun 29 Nov" |
| The footer's mic is plain when ready, a black tile recording, slashed with no card; never a stop | `[P]` 2026-11-29, 2026-11-30 | A status, not a button |
| The status bar's glyphs are 32 px, but the battery, 42 × 22 from the 44 px art | `[P]` 2026-11-29, 2026-12-01 | `spacing.status-glyph`; the battery as tall as the Wi-Fi beside it |
| The type scale is agent-jam-sticky's: `caption` 26 on 32, `caption-loose` 26 on 40, and the roles `title`, `caption-strong`, `caption-regular` (`caption-strong` now sets the status bar's words) | `[P]` 2026-12-01 | 20 px read too small there; 25 % fewer characters a line is the cost |
| A focused menu row fills black, the ring kept; the menu list only; radius 12 | `[P]` 2026-12-01 | The old's selected row; elsewhere inversion means chosen |
| Every glyph is cut at one 4 px stroke from the 44 px art; the footer's glyphs are 44 px native; the Wi-Fi glyphs are cut as mock 6 drew them | `[P]` 2026-12-01 | One weight across three sets of art |
| The status bar's clock and percentage are `caption-strong`, 26 px bold, as the old drew them | `[P]` 2026-12-01 | The old's bold, at the new scale's 26 px |
| The count badge's digits are `caption` 26, centred by ink, the extra pixel on the left, focused or not | `[P]` 2026-12-01 | The person found them off-centre; the focused border had shifted them 2 px |
| The banner's words are two lines of 22 characters at most; E "A fresh page, waiting for your ideas", N "No SD card" | `[P]` 2026-12-01 | At 26 px the old words ran to three lines |
| The padlock on a network row is the 23 × 28 variant, mock 6's art at the 31 px art box, centred by ink on "Locked", 2 px clear above and below | `[P]` 2026-12-02 | At 44 it is 40 px high and clips 4 px a side on the 32 px facts line; 23 × 28 stands whole (`network_row_lock_mock1.png`) |
| The status bar's right group is 12 px ink to ink in every state, the charging one included | `[P]` 2026-12-02 | The person kept 12 over home_mock6's 13 in E, so the gap never changes with the battery's state |
| The status line's copy cap is 54 characters, two lines of 27 | `[R]` | The scale's 16 px a character |
| Words and glyphs on a dither carry the 2 px keyline across the kit; a disabled control's words take none | `[P]` 2026-11-29 | The dots keep off the strokes (DESIGN → Dither) |
| The greeting is a list, at most two lines, picked at random | `[P]` 2026-11-29 | The person kept `headline` |
| Holding OK records and never goes back | `[P]` 2026-11-30 | Going back is a button on the glass |
| Home pressed on Home is a full refresh | `[P]` 2026-11-29 | A manual clear of the glass |
| Badges are black pills with white digits at every count, never a circle: `rounded.full`, `spacing.2xl` (48) at least wide, `spacing.sm` either side of the digits, widths 48, 48, 48, 48, 64; the focused badge keeps its 2 px black border | `[P]` 2026-11-29, 2026-12-01 | The old's black badge, a figure not a state; the person asked for a pill, then "keep the badges a pill shape even when there's 1 digit, right now it looks like a circle" — that supersedes the first build's `spacing.xl` least width, which made a lone digit a 32 px circle |
| The status bar and the footer's five tiles are `chrome`, a new sparse step, one black pixel in eight staggered (`scale.sparse.eighth-diamond`), lighter than `band`; the kit's other `band` fills stay | `[P]` 2026-12-01 | The person asked for a lighter grey; `band` is already the quarter pattern, so lighter is a sparser one, and the staggered eighth has the eighth's lightness with none of its ruling |
| The tile's 1.14 : 1 edge on white is accepted under the track-edge exception, with no outline; the chrome reads white on a greyscale refresh | `[P]` 2026-12-01 | The glyph, the ring and the five at fixed places identify a tile; no product screen draws a greyscale frame (DESIGN → Exceptions) |
| A row opens its route once that route is registered | `[P]` 2026-11-29 | No stand-in screens |
| A touch is answered twice: the control's pressed look, drawn as a frame of its own, then the result once it has landed, on both boards — P-fill (black) for menu rows, footer tiles, tonal, outline and ghost buttons, the link and chips; P-edge (white in a 3 px edge) for the action button, toggle icon button, segment, radio row and choice card; a touch only, never OK or a hold; none for keys, list-view and sheet rows, the mic, the screen's own tile, or a disabled or locked control (a Home row with no screen yet is pressed-looked like any row: the tick, the look, then rest); a slid-off press is undrawn at the lift; the frame counts toward the twenty partials | `[P]` 2026-12-01 | "give the menu items and buttons press states" — the tick alone left a tap on the glass unanswered for 0.5 to 1.2 s; the cost, +425 ms (V1.0) and +291 ms (V2.0) on a tap that acts, is the person's (DESIGN → Motion → Press) |
| Settings, Wi-Fi and Time open the hardware test's list until their screens are built | task order, step 2 | The only screen there is; marked for removal (§6) |
| The hardware test keeps its title bar and Back, with no global footer | `[R]` | Zero layout change to bench screens marked for removal |
| The keyboard keeps its `title-bar` | `[R]` | It covers the whole glass |
| Home's side margin is 16 px, an exception; the next screen decides | `[R]` | The old's geometry; Settings keeps 24 (`[P]`, 2026-11-30) |
| The clock is a static mock until the logic lands | `[R]` | The tick's refresh cost is measured with the logic |
| An unknown battery is the empty glyph; connecting is "not connected" | `[R]` | The old's art has neither |
| A completed follow-up stays in the list, in its place, its box ticked: the list holds every recording with `follow_up` or `follow_up_completed`, the box is `follow_up_completed`, and Mark complete and Mark incomplete toggle it | `[P]` 2026-12-02 | The person's ruling, a change to the earlier firmware's logic (`follow_up_page_runtime.cpp`, its complete handler). A completed follow-up is drawn as a completed to-do is (`todos_page_coordinator.cpp`, `accessory.checked = metadata.completed`). Home's Follow-ups badge counts every row, completed ones included |
| The actions sheet's second option reads "Mark complete", and on a completed follow-up "Mark incomplete" | `[P]` 2026-12-02 | The person's words, over "Complete follow-up" and over "Reopen", which reads like Open; the To-dos' pattern (`todos_page_runtime.cpp`, the to-do's own sheet) |
| The actions sheet's title is the row's day and time on one line, cut with dots when it runs past the sheet: "Wed 26 Nov 2025, 11:3…" for another year's two-digit hour | `[P]` 2026-12-02 | The person keeps the cut over dropping the weekday or the year; only another year's 10, 11 and 12 o'clock run past the 24 characters that fit |
| The empty Follow-ups and Sticky pages' pin is a 64 px art box (42 × 56 of ink, strokes about 6 px) | `[P]` 2026-11-29, again 2026-12-02 | The person's size; an exception to the 44 px box and the 4 px weight (DESIGN → Exceptions → The empty-state pin) |
| An empty page names what is empty and nothing else: "No follow-ups yet", "No SD card" | `[R]` | The repo's rule leaves no instruction on any screen but Welcome; the approved strings' second lines ("Choose Follow up on a note or to-do…", "Insert one…") say how to fill the page, so they are left out |
| A recording is 1 to 10 s, and a duration reads "1 s" to "10 s" | `[R]` | The earlier firmware caps a recording at 10 s (`recording_service.cpp`, `kMaxRecordingMs` = 10000) |
| The Sticky's words are `title`, thirteen lines, over the existing `title` role; Previous and Next are chevrons, 12 px apart | `[P]` the answers to Sticky mock 9 | No `reading` role; the pair is DESIGN → Exceptions → The Sticky's card |
| The mock variants are shown on the board with the `mock` console word | `[R]` | Through `app_hooks`, so the shell names nothing |
| `lvgl_display::SetBackHandler` keeps its name | `[R]` | Record reshapes it into a start and a release |

---

## 6. Marked for removal

**The hardware test is a bench tool until every screen in §2 is Done, and the person signs off; then it goes.**

- **Delete** the `FEATURE(hw_test)` line in `main/app_features.def` and the route `hw`'s way in: the footer's Settings, Wi-Fi and Time
  stand-in in `components/folloup/footer.cpp` (`OpenSettingsStandIn`), which becomes `GoToRoute("settings" | "settings.wifi" | "settings.time")` as each
  of those screens lands.
- **Move the serial console out of `hw_test` first** — the bench words (`bench`, `pages`, `key`, `shot`, `sound`) and `mock` ride on it
  (`app_hooks::OnConsoleWord`), and the bench scripts in `tests/bench/` read it.
- **`hw_test`'s `Install()` carries a comment citing this section**, a marker the pre-commit hook leaves alone (`DEBUG-TEMP` it is not).
- **The `mock` word and `mock_model` go with the logic** — the model's two writes, `SetFollowupCompleted` and `DeleteFollowup`, with them: the ported logic
  sets `follow_up_completed` and deletes the recording itself, and `followups.cpp` calls whatever replaces them.

---

## 7. Open items

**Each row needs the glass, a walk with people or the ported logic to settle; none blocks the built gate.**

| Item | Status | Unblocked by |
| --- | --- | --- |
| The keyline and the banner's edge with no halo, on both refreshes | Open | A look at the glass on a V1.0 and a V2.0 |
| The footer's tiles by touch: 64 px tiles whose rings touch | Open | The person's walk on the glass |
| The chrome (the staggered eighth) on the status bar and the five tiles: a lighter grey that is still a bar and a tile at arm's length, no moiré, and the tile's extent at 1.14 : 1; the count badge's pill reading as a pill at 235 ppi | Open | A look at the glass on a V1.0 and a V2.0 |
| How the words read on the panel, and the curly apostrophe `’` in two greetings against the fonts' ranges | Open | A look at the glass |
| Whether a five-person walk finds the Sticky and Home in the footer, and the hold rather than a Record button | Open | Research on the built Home (UX_METHODS §7) |
| The clock's tick: a full refresh about every twenty minutes on a still screen | Open | The RTC read and an hour of ticks on both boards |
| The internal RAM of Home kept under four screens | Open | Reading each push's logged heap at depth four on the board |
| Welcome card 4's label, "Off: hold OK + UP" beside its art: 272 px at 26 px in the 210 the approved mock gave it | Open, mock approved | Settle when Welcome is built: wrap to two lines, or move the art 62 px |
| Details' header line (glyph, time, duration, pin, a 64 px tag): about 440 px of words at 26 px in 432 once the time reads "Today, 8:12 AM" with a duration | Open, mock approved | Settle when Details is built: drop the duration or move the tag |
| The toast's 60-character rule: about 22 characters a line at 26 px, 44 in two lines | Open, mock approved | Settle when the toast is built: the copy cap becomes the status line's 54, or less for a toast |
| Summary's text view at 26 px: about 9 lines a page, and its mock asked for `caption-loose` or `body` | Open, mock approved | Settle when Summary is built: `body` (24 characters a line) is the nearer |
| The hardware test's status line "No card. Insert one to read it." is an instruction and, at 26 px, wraps to two lines | Open | The `ux-content-writer`, or the hardware test going (§6) |
| Whether the 26 px digits read as ragged on the glass (cells of 2 and 3 px), against `label` 30 px with even cells | Open | A look at the glass on a V1.0 and a V2.0 |
| The empty pin at a 64 px art box: its strokes run 8 px along the axes against the kit's 4 px weight (mock 3's cut, 6) | Open, the person judges | A look at the glass (Follow-ups and the Sticky's empty pages) |
| The record line's times have no leading zero, so the dot and the length move 16 px between "9:15 AM" and "10:42 AM"; the 26 px digits' ragged cells | Open | A look at the glass |
| Follow-ups builds a row for every recording: 12 objects, about 5.2 KB of LVGL's heap a row on the host (64-bit pointers, so about half on the board, not measured there); 999 rows cost 5.2 MB | Open | The mock holds 16 rows at most (`kMaxItems`, 16 × 36 B of data). The ported logic sets the bound: past about 100 rows the timeline must build only the pages near the one shown |
| Open on a recording does nothing until the `details` route exists, as a Home row with no screen | Open | Details being built |
| The toast and error words tied to the option's old name — "Follow-up completed" and "Couldn't complete the follow-up", and the failure for Mark incomplete — are the `ux-content-writer`'s to bring in line with "Mark complete" and "Mark incomplete" | Pending, the `ux-content-writer` | Its pass over the toasts' copy; the toasts are the toasts' own mock, not drawn here |
| The Sticky's pressed footer tile and its two 12 px-apart buttons by touch, the card's light-dither edge over a day on the glass, and the status bar redrawing on the minute while the card is up | Open | The person's walk on the glass |
| Whether a black focused row costs too many pixels a step: the share of the glass a step changes is 0.1479 (56,787 px) with the rows 440 wide, under the audit's 0.15 | Open | The person's walk on the glass; the ring alone is option B |

---

## 8. How Follow-ups and the Sticky are built

**Follow-ups is a routed screen and the Sticky an overlay, built from Follow-ups mock 8 and Sticky mock 10 over the mock model.** Every frame the mocks draw is drawn again on the host from the real code, partial and full. Each is 0 px against the mock's own (`tests/host/followups_lvgl_test.cpp` and `sticky_lvgl_test.cpp` write `build/host/followups/` and `build/host/sticky/`; `frame_diff.py` compares them).

### Follow-ups

- **The screen** (`followups.cpp`) is the status bar, the title "Follow-ups" in `headline`, the timeline's window, the counter, the lane and the global footer. The footer is `MakeFooter(root, Here::kNone)`, with the mic slashed when there is no card.
- **Its data** is `folloup::Followups()` and `Status()` and nothing else.
- **Its route** is `followups`, registered in a `kBoardUp` step. Home's first row opens it.
- **The window** stands `lg` 24 under the title, 530 tall, from y 132.
- **The timeline** is `widgets::Timeline` (DESIGN → Components → Timeline).
  - Days are laid out into pages of whole rows, built once into a sheet one page tall each, and shown by scrolling the window to a page, never by pixel.
  - The rows join the focus group where the timeline stood in it. The walk is every recording across every day, then the five tiles.
  - Focus on a row of another page turns the page; a swipe turns one.
- **Its parts** are `MakeTag`, `MakeRecordLine`, `MakeCheckMark`, `MakeListRowShell` and `MakeScrollIndicator`.
- **The actions** are `OpenActionsSheet`: the select sheet with no field and no option chosen.
  - OK or a tap on a row opens it, titled "Today, 9:15 AM".
  - Open pushes the `details` route once it exists.
  - Mark complete and Mark incomplete flip the recording's `checked` in the mock model, and the row's box follows in place. Nothing is rebuilt and nothing moves.
  - Delete opens the dialog on Cancel. Accepted, it takes the recording, and its day if no other recording is left in it, and the focus lands on the recording that took its place.
  - A completed follow-up is never removed or greyed.
  - If the model refuses a change, the screen keeps its state. The spot for a toast is marked `TOAST` in `followups.cpp`; the words are pending (§7).
- **The empty pages** are `widgets::MakeEmptyState`: the pin at a 64 px art box and one line, `step-gap` 12 apart.

### The Sticky

- **The tile** calls `sticky::Open()`, which opens the overlay on the router's stack over the screen on top. It builds a floating card with a catcher under it. `Close` gives the buttons back to the tile.
- **The card** (`sticky.cpp`) reads `folloup::Sticky()`.
  - The day stands over the counter.
  - The record line has its pin in a 32 px box and the tag's half pixel on the right, as the approved Sticky has it.
  - The words are a text view of 13 whole lines of `title`, with its lane inside the ring.
  - The foot is Close, Previous and Next.
- **A screen change closes the card.** The status bar stays and redraws as it does anywhere.
- **Its parts** are `MakeTextView`'s role and width, and `MakeScrollIndicator`'s lane inside the host. `lane_by_lines` gives the thumb the mock drew.

### Glyphs and type

- **The glyphs** `kTranscript`, `kAudio`, `kPin` (32 px art box), `kPinEmpty` (64), `kCheckS16` (16 × 12) and the chevrons `kChevronLeft` and `kChevronRight` (44) are cut by `make_marks.py`.
- **The art** is the earlier firmware's; the check is BYTE-90's.
- **`ui::Type::kTitle`** is the Sticky's words.
- **The words** both screens share are `components/folloup/words.h`.

### The data the mock model adds

`mock_model.h` holds it. The screens read nothing else, so the ported logic replaces it.

| Data | Holds | Variants |
| --- | --- | --- |
| `FollowupsData` → `FollowupDay` → `FollowupItem` | `card`; days newest first, each with its label and recordings newest first; an item has `recording_id`, `audio_only`, `time`, `duration`, `tag`, `body` (transcript, transcribing or none), `words` and `checked` | F1 twelve over four days, three pages, two completed; F2 empty; F3 no card; F4 the extremes: the widest header line (an 8-character time, "10 s", "To-do": 5 px to the pin), a completed row, "Transcribing…", a day of another year ("Wed 26 Nov 2025") |
| `StickyData` → `StickyItem` | `items`, `count`, `no_card`, `repeat`; an item has `date`, `time`, `duration`, a `tag` enum, `transcript_glyph`, `words_state` (transcript, pending or none) and `words` | S1 five; S2 one; S3 none; S4 no card; S5 a long transcript on the second (three pages); S6 the extremes, 99 of one widest item (`repeat`) |

- **`Followups()`** is a working copy of the variant. `SetFollowupCompleted(id, bool)` and `DeleteFollowup(id)`, the two writes the screen makes, show in it. Both return false for an unknown id. `mock f1` again puts it back.
- **The counter, the pages and the lane** are the timeline's own arithmetic from the days, never the model's.
- **The logic must give later:** recordings with `follow_up` or `follow_up_completed`, newest first by `created_unix_seconds`.
  - The transcript state: the earlier firmware knows only whether there is a transcript, so "Transcribing…" against "No transcript" needs the transcription service's pending or failed flag.
  - The card's presence.
  - Home's badge and both lists come from the same recordings.

### Differences from the mocks' notes

None in the glass.

- The rows' accessible names are not built: the device has no screen reader.
- The Sticky opens on its first follow-up. The draft's "2 of 5" is reached by Next.
- `mock s*` opens the overlay on the screen on top and does not pop to Home.
- The model's types are `StickyWords` and `StickyTag`, not the notes' `Words` and `Tag`, which Home's own `Words` would hide.
- Mark complete, Mark incomplete and Delete change the mock model, a behaviour no frame draws.
