# FolloUp — UI Port

> **STATUS: IN PROGRESS.** Every screen of the port is built from its approved mock, on the kit's tokens, and drawn over the live model with the earlier firmware's logic ported slice by slice (§19). Each is approved as built except Follow-ups and the Sticky, whose built yes and glass wait for the person.
> §2 holds each screen's mock, approval and board status.

The plan and the rules for putting FolloUp's own screens onto the kit: the earlier firmware's UI, with its logic left as it is, drawn
in DESIGN.md's tokens and the kit's components, over the live model, the earlier firmware's logic ported slice by slice. For anyone building the next screen
of the port, and for the agents that do.

**Source of truth.** The earlier firmware's code, outside this repo (`folloup-sticky`), for what each screen does: its logic is
the port's, read from it before a screen is built. [DESIGN.md](../DESIGN.md) wins for every look, token and rule; the code is
`components/folloup/` and the kit in `components/widgets/` and `components/ui/`. This doc holds the order, the status and the decisions of
the port, and where the temporary pieces are.

**Related.** [DESIGN.md](../DESIGN.md) (the rules and the Exceptions the port adds),
[keyline.cpp](../components/ui/keyline.cpp), [count_badge.cpp](../components/widgets/src/count_badge.cpp) and
[banner.cpp](../components/widgets/src/banner.cpp) (the keyline, the badge and the banner's code),
[APP_ARCHITECTURE](APP_ARCHITECTURE.md) (the `folloup` feature, the footer's moves, §7).

**Stability.** Code comments cite this doc's `§n`; never renumber a section.

**Legend.**

| Tag | Source |
| --- | --- |
| `[P]` | The person's decision, recorded with `verify.py decision`, cited with its date; a brief that restates it is not its source |
| `[R]` | The plan's recommendation, taken because the person has not decided it |
| `[HOST]` | Measured on the computer, on LVGL's real renderer and the real fonts, not on the glass |
| `[FW]` | Read from the firmware's own log on a board |
| `[MEAS]` | A value measured on the build or a board, with its date and conditions |
| `[D]` | Derived from a build's output, with the file and date |

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [Rules](#1-rules) | What the port keeps and never does |
| 2 | [The screens and their order](#2-the-screens-and-their-order) | The port order, each screen's status, the route ids |
| 3 | [How Home is built](#3-how-home-is-built) | The parts, the files, the footer's moves |
| 4 | [The model](#4-the-model) | What the screens read, the one hand-off from the live model, what the model keeps, Home's data |
| 5 | [Decisions](#5-decisions) | What the person decided and what the plan recommends |
| 6 | [Marked for removal](#6-marked-for-removal) | What is kept on purpose, the image's size, and the V1.0 walk |
| 7 | [Open items](#7-open-items) | What only the glass or the logic can settle |
| 8 | [How Follow-ups and the Sticky are built](#8-how-follow-ups-and-the-sticky-are-built) | The parts and files, the timeline, the actions, the Sticky card and the model's data |
| 9 | [How Summary and the Toast are built](#9-how-summary-and-the-toast-are-built) | Summary's parts and walk, the Toast's box and life, and what the 26 px scale forced against the approved previews |
| 10 | [How Vibe check is built](#10-how-vibe-check-is-built) | The shared card, the panel's geometry, the foot and its walk, the requests and toasts, and what the 26 px scale forced |
| 11 | [How Notes is built](#11-how-notes-is-built) | The shared timeline page, the rows with no box, the four actions and their toasts, the transcription's news, and what the 26 px scale forced |
| 12 | [How To-dos is built](#12-how-to-dos-is-built) | The shared timeline page with the box, the four actions and their toasts, the done state, the transcription's news, and what the 26 px scale forced |
| 13 | [How Details is built](#13-how-details-is-built) | The title, the header line and its tag, the words, the foot, the one request and its news, and what differs from the approved draw |
| 14 | [How Record is built](#14-how-record-is-built) | The hold and its handlers, the mic's three states, the sheet with no foot, what each row does, the news, the saved recording in its list, and what differs from the approved draw |
| 15 | [How Settings is built](#15-how-settings-is-built) | The page that moves by rows, Voice, the description under the access point, the storage status, Archive recordings and the news that asks for it, Format SD and its dialog, wait and outcomes, and what differs from the approved draw |
| 16 | [How Wi-Fi is built](#16-how-wi-fi-is-built) | The old page's items and where each stands, the list of five and its one-line rows, the keyboard step, the foot, the news, the empty states, the shared radio, and what differs from the approved draw |
| 17 | [How Time is built](#17-how-time-is-built) | The old page's items and where each stands, the column and its rollers, what each control does, the Day roller's length, the network's time, the news, and what differs from the approved draw |
| 18 | [How Welcome is built](#18-how-welcome-is-built) | The old carousel's items and where each stands, the card and its illustration, the labels, what each control does, the first run and Setup guide, and what differs from the approved draw |
| 19 | [Porting the logic](#19-porting-the-logic) | The slices and their order, where each service lands, the live model behind the model, threading on the card, the card's layout, NVS, and the walk each slice ends with |
| 20 | [Hands-free and the Voice settings](#20-hands-free-and-the-voice-settings) | "Hey Sticky" as a hold of OK, when it listens, how a hands-free recording ends, the save sheet that saves as Note by itself, Mic and Wake word and what Mic off does, the model, the tests and the stress walk, and what Settings' rows still lack |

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
4. **Build a screen over the model** (§4) and read nothing else: the screens reach a service only through the model's `SetLive...` hand-off, so the ported logic changes no screen.
5. **Open a route only when the screen exists** — a row or tile whose screen is not built is a stop that ticks and opens nothing; no
   stand-in screen and no "coming soon" (`[P]`, 2026-11-29).
6. **Draw the footer from the one table** — `MakeFooter` in `components/folloup/footer.cpp`, on every screen but Welcome.
7. **A ported screen holds the old firmware's screen's items and nothing more** — an addition from another brief is shown to the person as an addition, never folded in (§5, Settings, 2026-12-07).
8. **Test the real screens on the live model** — a host test builds the screens the firmware ships, with stand-ins only for the hardware and the outside services (card, archive, Gemini, Wi-Fi, clock), never variant data (`[P]`, 2026-12-23: "Any test should be testing the actual build UI not through mocked data").
9. **Draw every screen from the kit's layout pieces, and keep its approved frame** — a margin, a gap, a rule, a title's place, a card's surface and an empty block come from `widgets/layout.h` and `ui::NewRule`, so no UI layer drifts; the kit follows the screens the person approved on the device, never the reverse. The layout check's G7 flags a hand-written one, and the screen audit's frames gate (`tests/host/approved_frames.sha`) fails any audit frame — a screen, an overlay, a page of the kit — whose pixels change; a frame meant to move is a new draft and a new yes, and then the run's `build/host/audit/approved_frames.proposed` replaces the record (`[P]`, 2026-12-23: "We don't want any ui layer to drift in the repo").

### Never

- **Draw a key legend or instruction on any screen but Welcome** — onboarding is the one screen that teaches the keys (`[P]`,
  2026-11-30; DESIGN → Accessibility).
- **Change what a mock settled at the built gate** — a different layout is a new mock and a new yes.
- **Put a FolloUp screen in `app_shell`** — screens are the `folloup` feature's, registered with `app_hooks` (APP_ARCHITECTURE §2).

---

## 2. The screens and their order

**The order is the old menu's** (`[P]`, 2026-11-29): Home, then Follow-ups and Sticky, Summary, Vibe check, Notes, To-dos, then Details,
Record, Settings, Wi-Fi, Time and Welcome. The lock screen, drafted and approved (`lock_mock1.png`, 2026-12-01, kept outside the repo in
`.cache/mocks/recovered/mocks/lock/`), is built in slice 8 of the logic port (§19).

| Screen | Route | Reached from | Status |
| --- | --- | --- | --- |
| Home | root | boot; the footer's Home | Built from mock 6, approved as built, signed off on V1.0 at run 128; seen on a V1.0 and a V2.0 |
| Follow-ups | `followups` | Home's first row | Built from mock 8 on the host, 0 px against its 12 frames on both refreshes; the built yes and the glass wait (§8) |
| Sticky | overlay, no route | the footer's Sticky | Built from mock 10 on the host, 0 px against its 42 frames on both refreshes; the built yes and the glass wait (§8) |
| Summary | `summary` | Home's second row | Built from summary mock 3 (mock 2 with the lane inside the ring) on the host at the 26 px scale, with the person's rulings (§5, §9); approved as built 2026-12-06; seen on a V1.0 and a V2.0 |
| Toast | kit component, no route | any screen that gets news; Summary's first | Built from toast mock 1 on the host at the 26 px scale, with the person's rulings (§5, §9); approved as built 2026-12-06; seen on a V2.0 |
| Vibe check | `vibe-check` | Home's third row | Built from mock 8 on the host at the 26 px scale, with the person's answers (§5, §10); approved as built 2026-12-06; seen on a V2.0 |
| Notes | `notes` | Home's fourth row | Built from mock 1 on the host at the 26 px scale, with the approved words (§5, §11); approved as built 2026-12-06; seen on a V2.0 |
| To-dos | `todos` | Home's fifth row | Built from mock 2 (mock 1 with the 16 × 12 done check) on the host at the 26 px scale, with the approved words and the person's rulings (§5, §12); approved as built 2026-12-06; seen on a V2.0 |
| Details | `details`, item id | Open on a recording in Follow-ups, Notes or To-dos | Built from mock 3 (mock 2 without the card, the date as the title) on the host at the 26 px scale, with the person's rulings (§5, §13); approved as built 2026-12-06; seen on a V1.0, one To-do page, and a V2.0 |
| Record | overlay, no route | holding OK | Built from mock 3 (mock 2 with the mic's three states) on the host at the 26 px scale, with the approved words (§5, §14); approved as built 2026-12-07; seen on a V2.0 |
| Settings | `settings` | the footer's Settings | Built as the earlier firmware's one page, from mock 2's first page (the access point's description under its row), on the host at the 26 px scale, with the approved words and the person's rulings (§5, §15); approved as built 2026-12-07; seen on a V2.0. The Voice section, the 72 × 32 toggle and the turning page (§15, §20) are built on the host from `settings_mock2`, drawn on a V2.0, not yet seen as built or on the glass. The Language section first in the page (§15) is seen on a V1.0, not on a V2.0 |
| Wi-Fi | `settings.wifi` | the footer's Wi-Fi | Built from mock 4 on the host at the 26 px scale, with the approved words and the person's rulings (§5, §16); approved as built 2026-12-07; seen on a V2.0 |
| Network details | `settings.wifi.network` | OK or a tap on Wi-Fi's network in use | An addition the person asked for (§5): built from network details mock 2 on the host, 0 px against its 24 frames on both refreshes (§16) |
| Time | `settings.time` | the footer's Time | Built from mock 7 on the host at the 26 px scale, with the approved words and the person's rulings (§5, §17); approved as built 2026-12-07; seen on a V1.0 and a V2.0 |
| Welcome | `welcome` | first run, until it is finished; Settings' Setup guide | Built from mock 5 over mock 6 on the host at the 26 px scale, with the approved words and the person's rulings (§5, §18); approved as built 2026-12-07; seen on a V1.0 and a V2.0. Card 1's Language field and its lower picture (§18) are seen on a V1.0, not on a V2.0 |
| Lock screen | overlay, no route | OK pressed twice | Built from `lock_mock1.png` (the 160 px clock) on the host, 0 px against the mock's frame in the body, the status row at the build's 26 px scale (§19, The lock screen); approved as built 2026-12-24; walked on a V1.0 and a V2.0 |

**The board pass of 2026-12-07 is the person's sign-off, "Both look right" (`[P]`)**. It covers the screens seen on both boards and those seen only on a V2.0: the Toast, Vibe check, Notes, To-dos, Record, Settings and Wi-Fi, and Details on a V1.0's one To-do page. Follow-ups and the Sticky are not in it.

**A bench walk by keys drew Follow-ups, the Sticky and the other screens it opened on a V2.0** (`[FW]` 2026-12-31;
[APP_ARCHITECTURE §12](APP_ARCHITECTURE.md#what-the-stress-walk-measured-on-a-v20)). Its frames are the screen's
buffer, not the glass.

**The person looked at the glass of a V2.0 and used it**: "V2.0 is fine on the device no ghosting touch works" (`[P]`
2027-01-01). They named no screen, so the built yes on Follow-ups and the Sticky still waits.

```mermaid
flowchart TD
  home["Home: the root"]
  home -->|a row, once its route exists| list["Follow-ups, Summary, Vibe check, Notes, To-dos"]
  list -->|Open| details["Details"]
  home -->|Settings: GoTo| settings["Settings"]
  home -->|Wi-Fi: GoTo| wifi["Wi-Fi"]
  home -->|Time: GoTo| time["Time"]
  home -->|first run, until finished| welcome["Welcome"]
  settings -->|Setup guide| welcome
  welcome -->|Skip or Done: Pop| home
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
  The mic is plain when ready, a black tile while recording, slashed when there is no card (`[P]`, 2026-11-30) or Settings' Mic is off (§20); it is never a stop.
- **The focus walk** is the five rows, then the five tiles, wrapping; the status bar, the date, the greeting, the tracker, the banner and the
  mic are no stops.
- **The footer's moves**: Settings, Wi-Fi and Time `GoToRoute` and replace what is above Home; Home `PopToRoot`s, or on Home asks a full refresh
  (`[P]`, 2026-11-29); Sticky opens its overlay over the screen it is pressed on (§8); the tile of the screen the footer is on only ticks (APP_ARCHITECTURE §7).
- **On the glass** Home reads right on a V1.0 and a V2.0:
  - the chrome (the staggered eighth) is a lighter grey that is still a bar and a tile at arm's length, with the tile's extent at 1.14 : 1 clear and no moiré;
  - the count badge's pill reads as a pill at 235 ppi;
  - the keyline on the status bar's words shows no halo;
  - the words read at the 26 px scale, the 26 px digits in the badges, the tracker and the clock among them, and the curly apostrophe `’` of two greetings draws.

| File in `components/folloup/` | Holds |
| --- | --- |
| `folloup.cpp` | `Install()`: registers Home's builder and entry step, the `followups`, `summary`, `vibe-check`, `notes`, `todos`, `details`, `settings`, `settings.wifi`, `settings.wifi.network`, `settings.time` and `welcome` routes, the Home-entered step that opens Welcome at the first run, the record, power-off and auto-sleep features (the `sleep` word); on the device, the live model's `Install()` (§19), the live sleep and the `mic` word |
| `live_wifi.cpp`, `live_wifi.h` | The live Wi-Fi (§19, Wi-Fi): `wifi_service` behind the Wi-Fi screen's `WifiData`, Settings' Wi-Fi toggle and the status bar's Wi-Fi glyph, through `LiveWifi`; the `wifi` bench word |
| `live_summary.cpp`, `live_summary.h` | The live summaries (§19, Summarize): `summary_service` behind Summary's `SummaryData` through `LiveSummary`, its news landed on LVGL's task, the sources each listing counts, and Summary drawn again on top |
| `live_model.cpp`, `live_model.h`, `live_rules.h` | The live model, slice by slice (§19): the card's start at boot, the archive's counts and the battery behind `Home()` and `Status()`, the clock, Follow-ups', Notes' and To-dos' lists and their writes, the Sticky's follow-ups, Vibe check's deck and its writes, Settings' SD card status and Format SD, the bar's bolt while USB is plugged in, Welcome's first-run flag in NVS, the `clock`, `welcome`, `gemini` and `wifi` bench words; and, in `live_rules.h`, the pure mapping of the card and the counts onto Home's banner, badges and tracker, the `Banner` enum, the timeline's day headers and lengths, and the card's free-space words |
| `live_lists.cpp`, `live_lists.h` | The lists the archive's listing becomes (§19, the lists): Follow-ups', Notes' and To-dos' recordings by day as the `FollowupsData` the screens read, owning their strings, with a box ticked, a pin set and a row removed in place; and `StickyList`, the Sticky's follow-ups copied from Follow-ups' list (§19, the Sticky's follow-ups); and `IdeaDeck`, Vibe check's session over the ideas list (§19, Vibe check's deck) |
| `home.cpp`, `home.h` | Home's blocks, `Build`, `Enter` and `Apply` — a changed model is drawn in place, one partial refresh |
| `footer.cpp`, `footer.h` | The one footer table and its moves, and the title and the foot's spacer the three routed screens share; the mic's state on every footer that stands (§14) |
| `request_button.cpp`, `request_button.h` | `SetButtonOff`: a button a request or a cause disables, and where the focus waits for it — Summarize's and Transcribe's (§9, §10) |
| `model.cpp`, `model.h` | The model the screens read: each part's data and writes through the `SetLive...` tables the live model installs, and what the model keeps itself — each request's phase, generation and told flag, Details' ownership and copy, Record's step, how Welcome was opened (§4) |
| `followups.cpp`, `followups.h` | The Follow-ups screen and its actions (§8) |
| `sticky.cpp`, `sticky.h` | The Sticky overlay (§8) |
| `card.cpp`, `card.h` | The card the Sticky and Vibe check share: the surface, the date and counter, the record line, the words (§10); and `kLaneRoom` and `kLaneBeyond`, the text view's lane, which Summary and Details use too |
| `components/widgets/src/layout.cpp` (kit, not a file here) | `widgets::MakeEmptyBlock` and `SetEmptyBlockWords`: a glyph over a centred line, the pair centred in a box, which Summary's empty page, Details' "No transcript yet" and Wi-Fi's empty list share (§9, §13); with the stack, the page title's spot, the card's surface and `ui::NewRule`, which every screen takes from the kit (DESIGN → Components → The kit → Layout pieces) |
| `summary.cpp`, `summary.h` | The Summary screen (§9) |
| `details.cpp`, `details.h` | The Details screen (§13) |
| `record.cpp`, `record.h`, `record_rules.h` | Record: the hold's two handlers, the clip's cap, the sheet and the news over the screen on top, and the rule for a clip's length (§14) |
| `power_off.cpp`, `power_off.h` | Power-off: the chord's handler, "Shut down device?" over the screen on top, and Ok's power mark before the device's leaving, which the live model hands it (§19, Power-off) |
| `auto_sleep.cpp`, `auto_sleep.h`, `sleep_rules.h` | Auto-sleep: the press gate, the poll's task, what holds sleep off, the panel's sleep with the bar's sleep mark and its wake, the chip's sleep, and the `sleep` bench word; the stillness and the two stages as pure rules (§19, Auto-sleep) |
| `live_sleep.cpp`, `live_sleep.h` | Auto-sleep's board side: the accelerometer, USB, the card's write and the clock's sync, and the chip's light sleep until OK (§19, Auto-sleep) |
| `vibe.cpp`, `vibe.h` | The Vibe check screen (§10) |
| `notes.cpp`, `notes.h` | The Notes screen and its actions (§11) |
| `todos.cpp`, `todos.h` | The To-dos screen and its actions (§12) |
| `settings.cpp`, `settings.h` | The Settings screen: the page that moves by rows, the toggles, Voice, the storage status, Archive recordings and Format SD with their dialogs and news (§15), and the live card drawn when it changes (§19) |
| `archive_news.cpp`, `archive_news.h`, `archive_rules.h` | The card's two pieces of news, "Archive older recordings in Settings." and "Recordings on the card.": when each is told, and the mark each telling raises (§15) |
| `unseen_card.cpp`, `unseen_card.h` | Which cards the person has been told of as not seen before, kept in NVS (APP_ARCHITECTURE §12) |
| `wifi.cpp`, `wifi.h` | The Wi-Fi screen: the list of five and its rows, Scan and Connect or Disconnect, the keyboard step, the empty states and the news (§16) |
| `network_details.cpp`, `network_details.h` | The network details page over Wi-Fi: the network in use's five facts, Back, and Forget with its dialog and error news (§16) |
| `time_page.cpp`, `time_page.h`, `time_rules.h` | The Time screen: the zone field, the six rollers, Save, the news, and the rules for days in a month, leap years and the 12-hour clock (§17) |
| `welcome.cpp`, `welcome.h` | The Welcome screen: the six cards' words, each illustration's labels, the carousel's options, the first-run step, and the accessible names (§18) |
| `lock_screen.cpp`, `lock_screen.h` | The lock screen: the double press's two functions, the full-glass overlay with the hour over the minute, the weekday and the date, the minute's redraw, and the news held until it is gone (§19, The lock screen) |
| `timeline_page.cpp`, `timeline_page.h` | What Follow-ups, Notes and To-dos share: the window and empty page, the days into the timeline, where a recording stands, the Delete dialog; where the focus stays when a list is shown again and whether a screen is on top (§19); and Notes' and To-dos' one screen skeleton, `RecordingsPage`: the page, the acting recording, its sheet and every write's answer (§11, §12) |
| `news.cpp`, `news.h` | `ShowNews`: the Toast, held while the lock screen covers its screen, shared by the screens; and Notes' and To-dos' transcription news and toast foot, `TellTranscription`, `TellWaitAgain`, `kFooterToastLowest` (§10, §11, §12) |
| `language_change.cpp`, `language_change.h` | The Language drop-down of Settings and Welcome, and the redraw a change of language asks for (APP_ARCHITECTURE §13) |
| `greetings.h`, `greeting_rules.h` | The list of greetings and the line count that skips a long one |

The new kit parts are `widgets::MakeStatusBar`, `MakeCountBadge`, `MakeMenuList`, `MakeBanner` and `MakeNavFooter`; the keyline across the kit is
`ui::AddKeyline`, and the earlier firmware's art is cut by `components/widgets/marks/make_marks.py` from its third source folder.

---

## 4. The model

**Every screen reads `folloup::Home()`, `Status()`, `Followups()` and the other readers in `model.h` and nothing else, so the logic behind them changes no screen.** The model holds the data the screens share, and no variant data: every screen draws the live model's, on the device and in the host tests alike (`[P]` 2026-12-23, "the mock data was suppose to be temporary for the UI work only. I would like to drop it completely"; §1 rule 8).

- **The `SetLive...` tables are the model's one hand-off from the live model.** `model.h` includes no service's header, so a screen reaches a service only through a table. The tables are `SetLive` (Home and the bar), `SetLiveFollowups`, `SetLiveNotes`, `SetLiveTodos`, `SetLiveIdeas`, `SetLiveSticky`, `SetLiveWords` (a recording's whole words, §19), `SetLiveSummary`, `SetLiveTranscribe`, `SetLiveRecord`, `SetLiveSettings`, `SetLiveWifi`, `SetLiveClock`, `SetLiveWelcome` and `SetLiveVoice`. With no table installed a read is empty (`kNoHome`, `kNoList`, `kNoSticky`, no card, no network, the clock unset) and a write fails or changes nothing.
- **The install order** is the boot's (APP_ARCHITECTURE §3), and it leaves a window:
  - At `kBoardUp` the live model installs the clock, the card, the lists, Settings' storage and Welcome's flag, before `StartUi` builds Home.
  - At `kReady` it installs the recorder and transcription, the summaries, Gemini and Wi-Fi, each under the display's lock.
  - **A screen opened in between reads the empty model.** When Wi-Fi's table lands, Settings redraws (`settings::StorageChanged`, called from `live_wifi::Start`), and Wi-Fi redraws and starts the scan its opening owed. Summary, Details and Vibe check redraw through Gemini's and Wi-Fi's bar calls (`ShowGemini` calls `live_summary::LinkChanged`).
  - **A hold of OK before the recorder is installed is refused with no cue**, because Record's table, which carries the card flag, installs at `kReady` (§14).
  - `TestBootWindow` in `settings_lvgl_test`, `wifi_lvgl_test` and `summary_lvgl_test` pins it (`world::board_up_only`), and `TestNoTables` in `live_model_test` pins the empty reads.
- **The model keeps its own** what the screens share across their rebuilds, none of it a service's:
  - each request's phase, generation and told flag: Summary, Ideas, Notes, To-dos, Details' own, Record, and Time's save and sync;
  - which list Details opened from (`DetailsFrom`, `OwnerOf`) and Details' copy of the recording (`CopyLive`, `FindInLists`, `KeepLiveId`), held in PSRAM (below);
  - the power-off and sleep marks (`MarkPoweringOff`, `MarkAsleep`), the network's time landing (`LandNetworkTime`)
    and the setup page's (`LandPageTime`);
  - `TimeZoneNames`, and how Welcome opened (`OpenWelcome`, `MarkWelcomeSeen`).

Home's states, as `tests/host/home_lvgl_test.cpp` draws them: the test sets the world stand-ins' data (`world::mounted`, `world::listing` in `tests/host/stand_ins/world.h`) and the live model boots over it:

| State | Home shows | Status bar |
| --- | --- | --- |
| P1 populated | tracker 2 of 5; badges 3, 12, 5 | B1: 10:42 AM, Wi-Fi connected, Gemini, 82 % |
| P2 partial | "No to-dos yet" and an empty bar; a badge on Notes only (3) | B2: 9:05 AM, Wi-Fi off, 15 % |
| P3 extremes | date not set; 12 of 128; badges 99, 128, 128; a two-line greeting | B4: clock unset, not connected, "--%" |
| E empty | the first-capture banner, no badges | B3: 12:00 PM, phone setup, 100 % charging |
| N no card | the no-card banner, no badges, the slashed mic | B1 |

- **The clock is the RTC's** and ticks on the minute (`motion.clock-tick`, §19); the tick's refresh cost is measured on the glass (§7). B5, the widest bar, is drawn by `tests/host/home_lvgl_test.cpp` only.
- **Details' working copy and its own request stand in PSRAM**, beside the radio's libraries' variables that are the reason the setting is on (STICKY_HARDWARE_SPECS §2). `model.cpp` marks `s_details` and `s_details_own` `EXT_RAM_BSS_ATTR`, with `CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY` in `sdkconfig.defaults`; both are zero until an Open fills them. They are 76 bytes `[D build/folloup.map, 2026-12-24]`, kept out of the internal RAM the radio needs. No interrupt or flash write reads them. The host build, with no `esp_attr.h`, defines the attribute empty.
- **A battery whose level is unknown** is the empty glyph and "--%", and Wi-Fi connecting is "not connected": the old's art has neither (`[R]`).
- **The glyphs** are the earlier firmware's 44 px art 1:1 (the footer's five, the mic, the banner's icon, the battery 42 × 22), its own 36 px
  star by the greeting, the status star and the Wi-Fi at the 32 px box. The Wi-Fi is cut like the rest, as mock 6 drew it. The script `make_marks.py` documents the rule.

---

## 5. Decisions

**Each row is a decision the person made (`[P]`) or a recommendation the build took because they have not decided it (`[R]`).**

The earlier firmware's files named in the rows are kept outside the repo.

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
| The footer's Time tile opens Time's own route, `settings.time`; no tile opens a bench screen | `[R]` | §6: the shipped app builds no bench screen; the bench build's hardware test opens by the console word `bench`, never a tile (§17) |
| The kit page, host-only, keeps its title bar and Back, with no global footer | `[R]` | Zero layout change to the fixture (DESIGN → Exceptions → The kit page) |
| The keyboard keeps its `title-bar` | `[R]` | It covers the whole glass |
| Home's side margin is 16 px, an exception; the next screen decides | `[R]` | The old's geometry; Settings keeps 24 (`[P]`, 2026-11-30) |
| The clock is the RTC's and ticks on the minute (§19) | `[R]` | DESIGN's `motion.clock-tick`; the tick's refresh cost is measured on the glass (§7) |
| An unknown battery is the empty glyph; connecting is "not connected" | `[R]` | The old's art has neither |
| A completed follow-up stays in the list, in its place, its box ticked: the list holds every recording with `follow_up` or `follow_up_completed`, the box is whether it is done (the 2026-12-31 row below), and Mark complete and Mark incomplete toggle it | `[P]` 2026-12-02 | The person's ruling, a change to the earlier firmware's logic (`follow_up_page_runtime.cpp`, its complete handler). A completed follow-up is drawn as a completed to-do is (`todos_page_coordinator.cpp`, `accessory.checked = metadata.completed`). Home's Follow-ups badge counts every row, completed ones included |
| The actions sheet's second option reads "Mark complete", and on a completed follow-up "Mark incomplete" | `[P]` 2026-12-02 | The person's words, over "Complete follow-up" and over "Reopen", which reads like Open; the To-dos' pattern (`todos_page_runtime.cpp`, the to-do's own sheet) |
| The actions sheet's title is the row's day and time on one line, cut with dots when it runs past the sheet: "Wed 26 Nov 2025, 11:3…" for another year's two-digit hour | `[P]` 2026-12-02 | The person keeps the cut over dropping the weekday or the year; only another year's 10, 11 and 12 o'clock run past the 24 characters that fit |
| The empty Follow-ups and Sticky pages' pin is a 64 px art box (42 × 56 of ink, strokes about 6 px) | `[P]` 2026-11-29, again 2026-12-02 | The person's size; an exception to the 44 px box and the 4 px weight (DESIGN → Exceptions → The empty-state pin) |
| An empty page names what is empty and nothing else: "No follow-ups yet", "No SD card" | `[R]` | The repo's rule leaves no instruction on any screen but Welcome; the approved strings' second lines ("Choose Follow up on a note or to-do…", "Insert one…") say how to fill the page, so they are left out |
| A recording is 1 to 10 s, and a duration reads "1 s" to "10 s" | `[R]` | The earlier firmware caps a recording at 10 s (`recording_service.cpp`, `kMaxRecordingMs` = 10000) |
| The Sticky's words are `title`, thirteen lines, over the existing `title` role; Previous and Next are chevrons, 12 px apart | `[P]` the answers to Sticky mock 9 | No `reading` role; the pair is DESIGN → Exceptions → The Sticky's card |
| Summarize is disabled while a summary is being made, reading "Summarizing…"; the wait toast is its reason and the ring returns to it when the request ends | `[P]` 2026-12-06 | The person's answer, over the draft's ring on a busy button (§9) |
| With a summary showing and Wi-Fi or Gemini gone, Summarize stays enabled and a press shows the cause as an error toast, in the view's own line for it | `[P]` 2026-12-06 | The view has no room for a line while it shows the summary, so a press shows the cause (§9) |
| Summary's spare 28 px goes inside the text view, which ends `md` 16 over Summarize; an outcome toast is told once, and a screen built again shows it quietly; the "nothing to summarize" cause stays a toast with a summary showing | `[P]` 2026-12-06 | The person's rulings on the build (§9) |
| The toast covers what is under it: a wait until its outcome, an outcome until the next press or its 5 s (the 2026-12-27 row below); the layout does not move | `[P]` 2026-12-06 | DESIGN → Exceptions → The toast covers what is under it (§9) |
| The toast is three lines, 128 px, rather than the approved strings shortened to 46 characters; nothing is cut with dots | `[P]` 2026-12-06 | Closes the 60-character rule; the longest approved strings take three lines, none four (§9) |
| Vibe check follows the Sticky's template: the panel, the date and counter row, the header line, the words in a box that pages, the actions in the foot; the foot is Delete in a group of its own at the left, then Refresh, Follow up and Transcribe (black, last) with an audio-only idea | `[P]` 2026-11-30 | The person's answers to Vibe check's draft (§10) |
| Vibe check's panel date is Bitcount 20 bold (a DESIGN role); the panel is flat, with the light-dither edge, 2 px, and no offset; the card's corner is concentric with the foot's buttons; the gap above the foot's buttons equals the card's side and bottom padding; its words are `title` | `[P]` 2026-11-30 | The person's answers; the date's size is the 26 px scale's `caption-strong` at the 2026-12-01 ruling (§10) |
| Vibe check's empty state keeps the whole panel, with the toast at its foot | `[P]` 2026-11-30 | The person's answer (§10) |
| Vibe check's Follow up flags the idea with a pin and keeps its kind; only "Make it a to-do" changes a kind | `[P]` 2026-11-30 | The person: "old app's model we should not be changing the logic"; a flagged idea leaves the deck, as the earlier firmware's (`vibe_check_page_coordinator.cpp` shows only ideas with no follow-up); "Make it a to-do" is not on this draft |
| Vibe check's empty panel reads "No ideas to check" alone; the instruction line "Hold AI to record one, then choose Idea." stays out, as on Follow-ups | `[P]` 2026-12-06 | The repo's rule leaves no instruction on any screen but Welcome |
| While a toast covers Vibe check's focused control, its ring is off it and the focus stays; the next press, or the outcome's 5 s, takes the toast away and shows the ring again | `[P]` 2026-12-06 | No ring peeks above an outcome's toast. A wait stays through a press, so the ring shows over it, kept as built (`[P]` 2026-12-06: "Keep as built"; DESIGN → Exceptions → The toast covers what is under it, §10) |
| Vibe check's Refresh with one idea left does nothing and stays enabled | `[P]` 2026-12-06 | The earlier firmware's logic |
| Vibe check's entry focus (Refresh, Transcribe on an audio-only idea) and walk (the words, Delete, Refresh, Follow up, Transcribe) and its date in `caption-strong` are settled | `[R]` 2026-12-06 | They follow the draft's rings and the 2026-12-01 scale; the `ui-designer` judge confirms each |
| Vibe check's counter is the number of ideas left, alone: "28", then "27". Delete and Follow up take one off, a new idea adds one, Refresh leaves it. The last idea shows "1"; the empty panel has no counter | `[P]` 2026-12-31 | The person: "it should just say 28 and count down as a user deletes or adds an idea to follow up". It departs from the earlier firmware, which counts the ideas left of the session's total (`initial_idea_count_`) |
| Vibe check's Transcribe is disabled in the kit's disabled face while its own transcription runs (the wait toast its linked reason, the focus waiting on Follow up and going back when it ends) and with no Wi-Fi or Gemini (the cause under "No transcript", "To transcribe it, connect to Wi-Fi." or "To transcribe it, add Gemini’s key on the FolloUp setup page.", its linked reason). Another owner's request: the 2026-12-29 row | `[R]` | The approved words' build notes: "keep it in place, disabled" and "prefer it busy or disabled while the box says Transcribing…"; Summarize's rule (§9) |
| With no Wi-Fi or Gemini, a half-line gap, about 20 px, stands between "No transcript" and its cause line, in the same type; only the V12 and V13 frames change | `[P]` 2026-12-06 | The person's answer, "Half-line gap (Recommended)": the two lines read as two thoughts. The gap is half of `body`'s 40 px line, so it follows the type (§10) |
| When an outcome toast of Delete or Follow up replaced the wait and goes at the next press or after its 5 s, and the transcription still runs, "Transcribing…" shows again | `[P]` 2026-12-06 | The person's answer, "Show the wait again (Recommended)": a busy Transcribe always has its reason on screen. The ring over a wait stays as built (§10) |
| Vibe check's "No transcript" and "Transcribing…" are the lighter `body`, 30 px regular, under the transcript's `title` | `[R]` | The approved draw sets "Audio only note" lighter than the transcript; `body` is the role a weight under `title` at the 26 px scale (DESIGN → Components → Vibe check) |
| Vibe check's Delete deletes the idea its dialog asked about, by id | `[R]` | The earlier firmware removes by id, not by "the current idea" |
| Notes follows the earlier firmware's logic. A follow-up is a pin on any recording, which keeps its kind: Follow up and Remove follow-up set and clear it. Make it a to-do alone changes a kind, and the note leaves Notes for To-dos | `[P]` 2026-11-30 | The person's ruling, over the older idea that Follow up turns a note into a to-do. Follow-ups' Mark complete and Mark incomplete (2026-12-02) do not apply: Notes has no done state (§11) |
| Notes is built from mock 1 as approved, its words `notes_todos_strings1.md`'s Notes column. The recovered `notes_mock1.png` stands for the approved mock, and `notes_mock2` is withdrawn | `[P]` 2026-11-30, 2026-12-06 | The person: "let's not make it bold and semibold instead but otherwise I approve the mocks", "yes in all words table", "let's building these approved screens as how they were approved" |
| A note's row has no checkbox; the record line and the words stand at the row's 8 px inset | `[R]` | The approved draw (§11), which the person approved as a whole |
| Notes' empty state reads "No notes yet" alone, and with no card "No SD card". The approved second lines ("Hold AI to record one, then choose Note.", "Insert one to see your notes.") stay out | `[R]` | The repo's rule leaves no instruction on any screen but Welcome, as on Follow-ups and Vibe check (`[P]` 2026-12-06). The person's yes on the words came before that rule was applied |
| Notes lists the recordings of the kinds Note and Idea, a follow-up among them with its pin | `[R]` | The approved draw's tags show Note and Idea rows; a to-do is not drawn there |
| Notes tells a transcription as the kit's Toast: a wait, "Transcript saved" or an error. An outcome that replaced the wait goes at the next press or after its 5 s, and the wait shows again | `[R]` | The draw shows the wait toast on an audio-only note, and the words give the outcomes. Notes has no Transcribe action, so the request is the logic's. The return of the wait is Vibe check's rule (`[P]` 2026-12-06) |
| While a toast covers Notes' focused note its ring is off and the focus stays; the next press, or the outcome's 5 s, takes an outcome away and shows the ring again | `[R]` | Vibe check's rule (`[P]` 2026-12-06), which the shared Toast keeps |
| Notes offers no Transcribe and no retry: its sheet keeps the four approved options, and a failed transcription's retry stays with the ported logic | `[P]` 2026-12-06 | The person's answer, "No, as approved (Recommended)" (§11) |
| To-dos is built from mock 2 (mock 1 with the 16 × 12 done check) over the approved words, `notes_todos_strings1.md`'s To-dos column. The recovered `todos_mock2.jpg` and `todos_mock1.png` stand for the approved mocks | `[P]` 2026-11-30, 2026-12-06 | The person: "Looks good approve" on mock 1, "new checkmark looks good I approve mock" on mock 2, "yes in all words table", and "let's building these approved screens as how they were approved" |
| To-dos' actions sheet reads "Mark complete" and "Mark incomplete", and its toasts "Marked complete" and "Marked incomplete" and the errors "Couldn’t mark complete. Try again." and "Couldn’t mark incomplete. Try again." | `[P]` 2026-12-06 | The person's "Match Follow-ups (Recommended)", over the table's "Mark done" and "Mark not done". The errors follow the table's own pattern "Couldn’t <action>. Try again.", and the person approved them with the built screen: "Yes, approve To-dos" |
| Follow-ups tells a refused write as Notes and To-dos do: an error toast over the footer's tiles, the page as it was and the focus back on the recording, with `sound.error`. Delete refused: "Couldn’t delete the follow-up. Try again."; Mark complete or Mark incomplete refused: To-dos' "Couldn’t mark complete. Try again." and "Couldn’t mark incomplete. Try again.", one text in `strings.json` for both screens; the card gone: `tr::kDeleteNoCard` for Delete and `tr::kCommonNoCardUnchanged` for the marks | `[P]` 2026-12-21 | The person's "Yes, approve both" on the error-recovery brief and its words, recorded by `verify.py approve` as `ux brief.md` and `copy words.md` (the commit's Verified line names them); they then said "drop those fixes" for the other five items and "yes build 2" for this one |
| With the card gone, Mark complete and Mark incomplete tell "No SD card, so nothing changed. Insert one and try again." | `[R]` | The table's rule: "Couldn’t <action>: no SD card. Insert one and try again." where it fits 60 characters; "mark complete" makes it 61 and "mark incomplete" 63, so the 57-character fallback stands |
| A to-do has one done state. Mark complete or Mark incomplete, in Follow-ups or To-dos, changes its box in both and Home's tracker counts it; done, it leaves the Sticky. A to-do the card holds done by either flag is done. A Note or an Idea in Follow-ups has its own box and no part in the tracker | `[P]` 2026-12-31 | The person: "Follow up ticks should tick in both follow ups and to dos, they count towards the same progress, follow ups are is pinned priority". It departs from the earlier firmware, which keeps two flags apart (`todos_page_runtime.cpp`, `follow_up_page_runtime.cpp`) |
| To-dos lists the recordings of the kind To-do, newest first by day, each with its pin where it is a follow-up and its box ticked where it is done; Follow up and Remove follow-up set and clear the pin, keep the kind and the place, and leave it as done as it is | `[R]` | The earlier firmware's logic (`todos_page_coordinator.cpp`, `IsTodoTag`; `todos_page_runtime.cpp`, `HandleItemActionSelection`) |
| A done to-do keeps its place in the list and is never greyed; the box ticks in place at Mark complete, as Follow-ups' does | `[R]` | The approved draw, and Follow-ups' ruling of 2026-12-02 |
| A completed row's transcript is struck through in Follow-ups and To-dos: a 3 px black line over its words, their full stops included. The tick stays and nothing is greyed. "Transcribing…" and "No transcript" are not struck. The kit draws the line: LVGL's `text_decor` takes its thickness from the font, 1 px in these fonts, under the 2 px floor. Walked on a V2.0 (§19, The lists' writes) | `[P]` 2026-12-31 | The person: "For completed to-dos and follow ups can we actually do strike through on the text to show it's completed", then "Go with 3px line", then, of a V2.0, "it looks good on device" |
| Mark complete plays `sound.complete`, a celebration, once when the model takes it, in Follow-ups or To-dos, on a row of any kind. On To-dos the "Marked complete" toast sounds it in place of `sound.success`; Follow-ups tells no toast and plays it with the tick. Mark incomplete keeps what it had, `sound.success` with To-dos' toast and silence on Follow-ups; a refusal keeps `sound.error`. DESIGN has nine sound words | `[P]` 2026-12-31 | The person: "Also when a user checks a to do or follow up as in marking completed, we should play a celebration cue", then, choosing from three sounds they heard, "Go with B" |
| To-dos' empty state reads "No to-dos yet" alone, and with no card "No SD card". The approved second lines ("Hold AI to record one, then choose To-do.", "Insert one to see your to-dos.") stay out | `[R]` | The repo's rule leaves no instruction on any screen but Welcome, as on Notes and Follow-ups, whose rows stand above |
| To-dos' empty mark is the task mark at a 64 px art box, 59 × 50 of ink, a new cut from the earlier firmware's art | `[R]` | The approved draw's empty page shows it at that size; DESIGN → Exceptions → The empty-state pin names it ahead of its cut |
| To-dos tells a transcription as Notes does: the kit's Toast with a wait, "Transcript saved" or an error; an outcome that replaced the wait goes at the next press or after its 5 s and the wait returns; the ring is off a to-do a toast covers | `[R]` | The draw shows the wait toast on an audio-only to-do. To-dos has no Transcribe action, so the request is the logic's, as on Notes (`[P]` 2026-12-06) |
| Details is built from mock 3 (mock 2 without the card, the date as the title) over the approved words, `settings_record_details_strings1.md` §3 with `settings_record_details_strings2.md` over it. The recovered `details_mock3.jpg` stands for the approved mock | `[P]` 2026-12-06 | The person: "let's building these approved screens as how they were approved" |
| Details' title is the day-header form, "Details" with no date, and Details has no Complete follow-up | `[R]` | `settings_record_details_strings2.md`, table 2's two rules |
| Details' black tag stands at the right end of the header line for every recording, as approved mock 3 draws it | `[P]` 2026-12-06 | The person: "Back on the header line (Recommended)" (§13) |
| The no-Gemini reason line is the same on both screens: Details reads "Transcribing needs Gemini. Check its key on the FolloUp setup page." and Summary "Summaries need Gemini. Check its key on the FolloUp setup page." Summary's layout does not change | `[P]` 2026-12-06 | The person's ruling; the line is table 2's one general line (§9, §13) |
| Open on a recording in Follow-ups, Notes or To-dos pushes `details` with the recording's id; Back pops to that list | `[R]` | The earlier firmware's Details, opened from a list's item and returning to its page; the router's stack is the way back (APP_ARCHITECTURE §7) |
| Details tells its one transcription as the kit's Toast, and Transcribe is disabled while it runs and while Gemini is not ready, each with its reason. The request is the recording's: Notes' and To-dos' own where the list has one, so it survives Back and a new Open | `[R]` | Vibe check's Transcribe (§10); the earlier firmware's guard refuses a second request and a request with no Gemini, and keeps one request for the archive (§13) |
| One transcription runs at a time across Notes, To-dos, Vibe check and Details' own request, and Details tells a wait or an outcome only for the recording on show | `[R]` | The earlier firmware keeps one request in flight for the archive. Another recording's news is none of the recording on show (§13) |
| Transcribe, while another recording is being transcribed, is disabled and the empty block reads "Another recording is being transcribed. Try again when it’s done.", its linked reason and never a toast | `[P]` 2026-12-06 | The person: "A (Recommended)", the `ux-content-writer`'s option A over the table, which has no line for it (§13) |
| When Details pops, Follow-ups, Notes and To-dos apply their rows again and arm their toast callback again, so a transcript made on Details shows in its row at once and a running wait comes back | `[P]` 2026-12-06 | The person: "Refresh on return (Recommended)" (§8, §11, §12, §13) |
| When a transcript arrives on Details, the focus moves to the words with the ring on them, only if it is on the words, Back or Transcribe; a footer tile keeps its focus | `[P]` 2026-12-06 | The person: "Ring on the words (Recommended)", then "Only from Details' own (Recommended)"; approved mock 3 draws the ring there (§13) |
| The mock data was temporary, for the UI work only, and is dropped completely; no variant moves into a host fixture | `[P]` 2026-12-23 | The person: "the mock data was suppose to be temporary for the UI work only. I would like to drop it completely". No variant becomes a `tests/host` fixture (§6) |
| Every host test builds the real screens on the live model, with stand-ins only for the hardware and the outside services, never variant data | `[P]` 2026-12-23 | The person: "Any test should be testing the actual build UI not through mocked data" (§1, §6) |
| A screen test's state the live logic cannot draw takes the live frame: lists in newest-first order, Home's bar with no clock reads "Date not set", the day before reads "Yesterday", and a network name stops at 32 bytes | `[P]` 2026-12-23 | The person: "Accept" and "Accept all three"; only those frames' text differs from the drafts. The frames: the audio-only and extremes frames of Notes (`n4_audio`, `n8_extremes`) and To-dos (`d4_audio`, `d8_extremes`) and Follow-ups' first frame (`f4`), whose times sort into the drafts' rows; Home's bar with no clock (B4, `home_lvgl_test.cpp`); Record's notes frames on a day before (`r12_*`); Wi-Fi's long-name frames (`w7_long_*`). Each is in its test's `build/host/<screen>/` |
| A transcription Details starts on a recording opened from Notes or To-dos is that list's request, as the drafts have it: Back shows the list's wait, and the list tells the outcome in its own words | `[P]` 2026-12-23 | The person: "Port it to the drafts". Notes' wait, saved, failed and limit frames (`n5_*`), To-dos' (`d5_*`) and Details' wait after Back match the drafts byte for byte (§13) |
| `lvgl_display::SetOkHoldHandlers` takes two handlers: a start when the hold is taken and an end at its release | `[R]` | Record needs both edges of the hold (§14) |
| Record is built from mock 3 over the approved words `settings_record_details_strings2.md` §3, with the sheet's "Save recording as" on Note and no foot | `[R]` | The approved draw (§14), which the person approved as a whole; the recovered `record_mock3.jpg` stands for the approved `record_mock3.png` |
| The save sheet has no Cancel: Discard is its way out, and only a row closes it — or, for a hands-free recording, its clock (the row dated 2026-12-28 below) | `[R]` | The earlier firmware's modal has no Cancel; DESIGN → Exceptions → The save sheet has no Cancel |
| A recording starts when the hold is taken, at 1 s, and the tile is not drawn before it | `[P]` 2026-12-06 | The person: "Tile from 1 s only". The earlier firmware's brief pre-record preview would blink the tile at every short OK, since OK's down edge is not acted on (§14) |
| The clip stops at 10 s as a release stops it; the release after it is ignored | `[R]` | The earlier firmware's cap, `kMaxRecordingMs`, which the row "A recording is 1 to 10 s" follows |
| A hold refused because a clip is being written or a transcription runs plays the error cue and draws nothing; the other refused holds make no sound | `[P]` 2026-12-06 | The person: "Play the error sound". The cases are DESIGN → Focus and input's, from the earlier firmware's `EvaluateBlockedReason` and its single `request_in_flight` |
| A recording's news over Summary covers Summarize; over any screen but Summary, Details, Vibe check, Time and Wi-Fi it stands at the footer's tiles | `[P]` 2026-12-06 | The person: "Cover it, as an exception". DESIGN → Exceptions → A recording's news covers a screen's foot buttons; the tiles' place is `kFooterToastLowest` |
| A recording's news over Details covers Back, alone or beside Transcribe, as it covers Summarize | `[P]` 2026-12-06 | The person: "Cover Back too". Back stands where Summarize does, so the same place leaves no sliver of it (DESIGN → Exceptions → A recording's news covers a screen's foot buttons) |
| A recording's news over Vibe check covers its foot buttons whole, at any height of toast | `[P]` 2026-12-07 | The person: "Cover them too". At the footer's tiles a one-line toast leaves the buttons' top showing; the place is DESIGN → Exceptions → A recording's news covers a screen's foot buttons |
| A hold that starts a recording clears an outcome toast that stands, and leaves a wait; a refusal that tells nothing leaves the outcome standing and starts its 5 s again, and one that tells an error, Mic off or a recorder that won't start, replaces the outcome with it | `[R]` | The hold is a press the router does not see; a press takes an outcome away and leaves a wait (DESIGN → Components → The kit → Toast). A wait is a disabled control's reason. `record.cpp` clears the toast only after the recording starts; `StartClip` tells "Mic is off. Turn it on in Settings." or "Couldn’t record. Try again." as a new toast |
| A recording's outcome can replace the wait on Summary or Settings. When it goes, at the next press or after its 5 s, and the request still runs, the wait shows again as the busy button's linked reason | `[R]` | Extends the `[P]` 2026-12-06 row "When an outcome toast of Delete or Follow up replaced the wait…", "Show the wait again". Vibe check's own case is §10. Here it covers every busy button whose reason is a wait, under this fix's scope (§9, §15) |
| A save sheet that closes with no row chosen, and one that cannot open, discard their clip and tell "Recording discarded", for any close (DESIGN → Exceptions → The save sheet has no Cancel). The next hold's discard of a clip left behind stays as a backstop | `[P]` 2026-12-06 | The person: "Say Recording discarded". The earlier firmware keeps one clip, which a closed sheet cannot answer (§14) |
| A saved Note or Idea goes into Notes' list, tagged Note or Idea; a To-do into To-dos' list, stored as the kind `kTask` and drawn "To-do" | `[R]` | Notes lists both kinds (§11); the earlier firmware's `RecordingTag::kTask` (§12) |
| With Gemini ready and no transcription running, a saved recording is transcribed at once, as the model's own request; a failure is told "Saved, no transcript" | `[R]` | The earlier firmware transcribes after a save; the model's request is the one the one-at-a-time guard sees (§14) |
| The hold sounds `sound.recording-start` and the sheet's opening `sound.recording-stop`; a clip that fails sounds only `sound.error`, through its toast | `[R]` | DESIGN → Motion → Sound: a recording opens and closes on those words, and one that fails closes on `sound.error` |
| Settings keeps `edge`, 24 px, side margins, not Home's 16 | `[P]` 2026-11-30 | The person's ruling (DESIGN → Exceptions → The port's side margin) |
| Settings' storage row says "SD card", not "Ext storage", and under the heading it reads "Storage / SD card" | `[P]` 2026-11-30 | The person's answer to the string table: "Settings call it SD card, Setup guide" |
| "Manual" is renamed "Setup guide" until it is removed; it opens the walkthrough | `[P]` 2026-11-30 | The same answer. The walkthrough is Welcome, and the button opens its `welcome` route (§15, §18) |
| Settings' page is built from mock 2's first page (mock 1 with the access point's description under its row, not inside it) over the approved words, `settings_record_details_strings1.md` §1 with `settings_record_details_strings2.md` over it. The recovered `settings_mock2.jpg` stands for the approved mock | `[R]` | The approved draw (§15) |
| The Access point and Wi-Fi toggles keep the earlier firmware's coupling, and the status bar follows both; what each toggle does is stated in [§15](#15-how-settings-is-built) | `[R]` | The earlier firmware's `wifi_service.cpp`: an access point needs the radio, and stopping Wi-Fi stops it |
| Settings' access point row keeps its approved look and is fed by logic: its name and address are the earlier firmware's, read from the station MAC and a constant, not typed into a screen; its toggle starts the real access point and its password shows under it (§19, The access point) | `[R]` | The name and the address are stated once, in [§15](#15-how-settings-is-built), with their sources |
| Format SD stays enabled with no card and says "No SD card. Insert one to format it." as an error toast; with a card it asks "Format SD card?" first, on Cancel | `[R]` | The earlier firmware's logic (`page_input_runtime.cpp`), and `settings_record_details_strings2.md`'s keep-the-old-logic rule |
| The format's wait and outcomes are the kit's Toast, over the footer's tiles: the wait, "SD card formatted", and the two errors, with the sounds a toast makes | `[R]` | `settings_record_details_strings1.md` §1, "Format SD, the outcomes, as toasts" |
| The wait says how long and that nothing responds: "Formatting SD card… About N seconds. Nothing responds.", N estimated from the card's size (§19); every press is dropped until the outcome | `[P]` 2026-12-22 | The person: "The message should indicate formating and the duration … Keys should be ignored during this time frame", and of the words: "Use the UX Content writer for this". The writer's pick: "About" for an estimate, "Nothing responds." for keys and touch alike |
| Format SD is disabled while a format runs, in the kit's disabled face, reading "Formatting…", with the wait toast as its linked reason; the ring waits on Setup guide beside it | `[R]` | Summarize's busy button (§9), and the approved words' "Formatting…" for a busy label |
| Setup guide pushes `welcome` and Welcome opens on its first card | `[R]` | The earlier firmware's Settings button raised the onboarding page again (`app_shell.cpp`); Welcome is built (§18) |
| Settings ports the old Settings and nothing more: one page, Network, Storage and Setup guide. The person added Voice on 2026-12-26 (§20) | `[P]` 2026-12-07 | The person: "The settings page should be a port from the folloup-sticky repo's settings, not our hardware test that's just a demo", then "Yes, strip it back". The source is the old repo's `settings_page.cpp` |
| Wi-Fi ports the old Wi-Fi page and nothing more: the title, the list, the count, Scan and Connect (Disconnect for the network in use) and the keyboard; the rows below are the changes | `[R]` | §1 Do 7. The source is the old repo's `wifi_page.cpp`, `network_list.cpp`, `network_item.cpp` and `main/wifi_page_*.cpp` |
| Five networks a page, each one line; the password field leaves the screen: a secured network chosen opens the kit's keyboard with the password input, and the foot keeps Scan and Connect | `[P]` 2026-11-30 | The person's answer to mock 2, quoted in the next row |
| The icons smaller, five rows a page, no password input on the page, the keyboard for the password, and the two foot buttons kept | `[P]` 2026-11-30 | The person, in `wifi_mock3.md`'s opening line: "reduce the wifi icon sizes, fit 5 rows per page, remove the password input, click on a network would bring up the keyboard with the password input… keep the two buttons scan and disconnect or connect" |
| The keyboard is one step: Cancel discards what was typed and Connect, its action, joins at once; the old's Done closed the keyboard and kept the text for a second press | `[P]` 2026-11-30 | A departure from the old's logic (`wifi_page_runtime.cpp`), the person's choice of the one-step option |
| An open network is chosen with no keyboard, and Connect joins it; so is the network in use, whose Connect reads Disconnect | `[P]` 2026-11-30 | The person's answer to mock 3's question 2 |
| A join and a Disconnect are told as the kit's Toast, a departure from the old's silence; a name that takes the toast past three lines is "the network" | `[P]` 2026-11-30 | The sentences are `wifi_strings1.md` and `wifi_strings2.md`, the person's yes; §16 lists them and the build measures the name |
| A failed scan and Wi-Fi off are empty states of their own: "Couldn’t scan for networks. Try again." and "Wi-Fi is off. Turn it on in Settings." | `[P]` 2026-11-30 | The person's answer to table 1: add them. The old's page says "No networks found" for the first and "Scanning…" for ever for the second |
| Connect is disabled while no network is listed, in the kit's disabled face, the empty line its linked reason; Scan stays live and takes the focus | `[P]` 2026-11-30 | Mock 4's option (b). The old's button is never disabled, and a press with nothing chosen does nothing |
| The check and the padlock of a network line stand without words (DESIGN → Exceptions → The check and the lock without words) | `[P]` 2026-11-30 | The person's ruling for one-line rows |
| A name too long for its line is a plain cut at rest and pages by whole words while its row is focused (DESIGN → Exceptions → A long network name's pages; the mechanics are §16's) | `[P]` 2026-11-30 | The person's ruling, then "Looks good" on the motion study `wifi_motion1` |
| Every glyph is built as mock 6 and `icons_specimen1` cut it. The network line's signal, padlock and check are cut at their own 28 px art box (the 2026-12-21 row below) | `[P]` 2026-12-01 | The person: "I approved the mock not the build diffs" |
| The network line's signal (24 × 18), padlock (14 × 18) and check (24 × 17) keep mock 3's small cut, not mock 6's, their thin ends under the 2 px floor. Replaced by the 2026-12-21 row below | `[P]` 2026-12-07 | The person: "Mock 3's small cut", after "reduce the wifi icon sizes" |
| The network line's marks are cut larger, at a 28 px art box: signal 28 × 21, padlock 20 × 26, check 28 × 20. Strokes keep the kit's weight and none is under the 2 px floor. The name's room becomes 356, 328, 320 and 292 px. This replaces the 2026-12-07 small-cut row's effect, and its DESIGN exception is removed | `[P]` 2026-12-21 | The person: "make the wifi signal icons and lock icons bigger it's too small currently", then, on wifi_marks_mock1, "A is good". Three points the person left open take the draft's recommendation: the check is scaled with the signal, the padlock stays taller than the signal as mock 6 drew it, and the name room lost is accepted by the choice |
| The Sticky foot's Close is cut 30 × 30 and Previous and Next are re-cut 19 × 32, at one weight of about 4.9 px across. It is the one cross in the product: a text field's clear draws it too, and the toast's error mark is the warning (`[P]` 2026-12-25) | `[P]` 2026-12-21 | The person: "the X icon in the close button doesn't match the size and weight for the Prev and Next Chevrons", then, on sticky_close_mock1, "for the X go with C", then "Use new X everywhere". Mock 10 drew the chevrons 24 × 38. The cross is `glyph_close`, cut from its ink box, with no ticks. The clear's button holds it with 1 px each side |
| Each network line is a stop of its own, the ring moving row by row as on Notes and To-dos; the old and mock 3's notes have the list as one stop | `[P]` 2026-12-07 | The person: "Each row a stop". The cost is more steps before Scan with many networks (§16) |
| The count line hides while a toast shows, as it does for the empty states, so a three-line toast slices no letters | `[P]` 2026-12-07 | The person: "Hide the count" |
| The count is blank while a scan runs | `[R]` | The old page left its status line blank while scanning; a list kept for the network in use would otherwise say "1 network found" with no sign of the scan |
| The network chosen is the one kept by name, else the join's network, else the one in use, else the first | `[R]` | The old coordinator's rule (`wifi_page_coordinator.cpp`) with the join's network, so a screen built while a join runs or has landed opens on it, as mock 3's toast frames draw |
| Wi-Fi's radio is Settings' toggle: one state. Off lists nothing and keeps the connection, and on again lists the networks and the one joined | `[R]` | The earlier firmware's `wifi_service.cpp`: the radio is the service's, the page only reads it. The bar says connected only while Wi-Fi is on and a network is joined |
| The keyboard's title is the network's name, or "Wi-Fi password" when the name is wider than the content column; the action is "Connect" and takes an empty password | `[R]` | `wifi_strings2.md`'s keyboard table; the old sets no minimum |
| A join landing while a screen covers Wi-Fi is told once, when Wi-Fi is on top again, and a screen built after it tells nothing; a wait is told whenever the screen is built while it lasts | `[R]` | The rule of every request's news (§9, §15) |
| OK or a tap on the network in use opens a network details page with Back and Forget: an addition to the old page, which had none | `[P]` 2026-12-22 | The person: "On a connected network item with a check clicking on it opens a network details page in that page provide the network it's details status and the option to forget or back to go back to the network list", then "Approve" on the UX brief `network_details_ux1.md` |
| The page is titled "Network details" and shows Network, Status, Signal, IP address and Subnet mask, in that order; no Security, Saved, Router, DNS or Wi-Fi address | `[P]` 2026-12-22 | The person, after iOS's Wi-Fi details: "security, saved is not useful information", "I don't think we need to show Router and DNS", "Remove Wi-Fi address as well", "Should be Status, signal, ip, subnet in that order", "Title should just be "Network details" add a new row for Network, &lt;network name&gt;", then "yes" on `network_details_mock2.png`, Forget black |
| Forget asks first, in the kit's Dialog on Cancel; a return from the page does not scan again; a saved network not joined keeps its row as it was | `[P]` 2026-12-22 | The brief's recommended answers, under the person's "Approve" on `network_details_ux1.md` |
| A refused Forget's error falls back to "the network" when its sentence passes two lines, not three as Wi-Fi's toasts do | `[P]` 2026-12-22 | Mock 2's frame 5b draws "the network" for a 32-character name, whose sentence takes three lines; the build follows the approved frame |
| Time ports the old Time page and nothing more: the zone, the date and time, and Save; anything else is shown to the person as an addition | `[R]` | §1 Do 7. The source is the old repo's `time_page.cpp`, `time_page_coordinator.cpp`, `time_page_interactions.cpp`, `time_page_runtime.cpp` and `timezone_service.cpp` |
| Time is built from mock 7, with the words of `time_strings2.md` over the mock's placeholders. The recovered `time_mock7.png` stands for the approved mock | `[P]` 2026-11-30 | The person approved mock 7 and the strings on 2026-11-30, and those approvals were carried into the Time build's record on 2026-12-07 (§17) |
| Time takes its values from six rollers and no keyboard: Hour 01 to 12 and Minute 00 to 59 and Month 01 to 12 circular, AM/PM, Day, and Year 2020 to 2079 | `[P]` 2026-11-30 | The person's answer: rollers only, no number fields and no keyboard. The old page's fields with a keypad become the kit's rollers (§17) |
| An open roller leaves the footer as it is: no Cancel; OK keeps, and holding OK records | `[P]` 2026-11-30 | The person's two answers on the roller's open state and on holding OK (DESIGN → Components → Roller) |
| The rollers stand `sm`, 8 px, apart; a tap on a neighbour row reaches 4 px past the roller's edge | `[P]` 2026-11-30 | The person's answers to Time mock 6's questions 1 and 2 (DESIGN → Exceptions → The rollers side by side, The roller's neighbour rows) |
| A clock that was never set starts the rollers on 12:00 AM, 01/01/2020, and the status bar reads "--:--" with the name "Time not set" until Save | `[P]` 2026-11-30 | The person's answer to Time mock 6's question 3: the old's floor, 2020. The old page leaves its fields empty; the roller needs a value |
| A sync asked by a press keeps the zone and asks the network: a wait stands until its outcome, and "synced" is told only when the network answered. A zone kept with a failed sync tells the failure alone | `[P]` 2026-11-30 | The person's answers, two changes from the old: its sync told nothing, and its clock past 2020 counted as synced (`timezone_service.cpp`, `SyncNow`). The press is Sync's (the row below). The words: §17 |
| A time set by hand overrides the network through restarts, sleep and later joins, until Sync. Save keeps the zone and the rollers' time on Wi-Fi too and asks nothing; Sync, beside it, keeps the zone and asks the network, and with no network joined it is disabled, in the kit's disabled face (it replaces the error toast "Couldn’t sync the time. Connect to Wi-Fi first.") | `[P]` 2026-12-25 | The person: "manual time should override the sync…", then "Until a re-sync", "Add a Sync button", "A: beside Save" (`time_sync_mock1.png`), "Yes, keep the zone", and, replacing "Error toast": "sync with no wifi saves nothing, should be diabled button" (`time_sync_offline_mock1.png`). A change to the old's logic, the person's own (§1 Do 1; §17; §19, The time set by hand) |
| A sync that a reconnect starts with no press shows no toast | `[R]` | `time_strings2.md`, approved 2026-11-30: only a press is answered |
| Time tells its news as every request does: once, only while on top, an outcome that landed under a cover told on return | `[R]` | The rule of every request's news (§9, §15); how Time meets it: §17 |
| Save is disabled while the sync runs, in the kit's disabled face, the wait its linked reason; the old page's button stays live. Sync is disabled the same way (`time_sync_mock1.png`) | `[P]` 2026-12-07 | The person: "Keep it disabled". An addition to the old page, which the person kept (§1 Do 7; §17) |
| A one-line toast over Time or Wi-Fi sits on the foot of the screen's foot button and covers it whole, at one line or three; Time's Save and Wi-Fi's Scan and Connect stand `xl` over the tiles, so the toast's foot is y 688 | `[P]` 2026-12-07 | The person: "Cover the button, both". At the tiles' foot (y 696) a one-line toast left Save's top 8 px showing. DESIGN → Exceptions → A recording's news covers a screen's foot buttons (§16, §17) |
| The 20 px between Time's date row and Save stays, off the scale, under the rows' `lg` 24 and over `md` 16 | `[P]` 2026-12-07 | The person: "Accept 20 px". DESIGN → Exceptions → Time's gap above Save (§17) |
| Time's rollers are set from the clock on entering the page and follow the network's time only when the person's Sync brings it, never a roller that is open for editing. A join's sync sets the clock and the bar, not the open page's rollers, and the minute's tick never moves them | `[P]` 2026-12-27 | The person: "Time rollers, should only sync once on page enter or when users clicks on sync it doesn't need to follow minutes or hour while on page", over 2026-11-30's "Rollers sync to the wifi's time and date" |
| Time keeps the earlier firmware's fifteen zones | `[P]` 2026-12-27 | The person: "Time zones keep it as is" |
| A page the person edited and did not save is not moved by the network's time; Save clears the mark | `[R]` | The old page's `user_edited_` (`time_page_coordinator.cpp`, `RefreshFromService`) |
| The Day roller stops at the month's last day, leap years counted; a month or a year that shortens it brings the day in to the last; the kit's `SetRollerCount` does it | `[P]` 2026-11-30 | The person's ruling over the old's 1 to 31, which `mktime` rolled over (DESIGN → Components → Roller) |
| A zone chosen on the sheet marks the page edited, as the old page's does, so the network's time does not move the rollers under it | `[R]` | The old's one `user_edited_` flag covers the zone too; the ruling's words speak of the rollers (§17) |
| Save with no Wi-Fi writes the clock only when a date or time roller kept a change since the last Save, or the clock was never set; a Save of the zone alone keeps the zone and leaves the clock running. No new words | `[P]` 2026-12-21 | The person: "Write only if edited", after the walk on a V1.0 showed a Save step the clock back a minute: the rollers stood a minute behind it. The old wrote the fields every time (§17; §19, The clock) |
| Save and Sync write only a zone picked in Time's field, the checked row tapped again included, so a zone the setup page set while Time stood open is never written back. No new words, nothing drawn | `[P]` 2026-12-27 | The person: "Write only a picked zone", over the field following the page's zone and over writing the field's zone back as built. The old wrote the field's zone every time (§17; §19, The setup page's server: the time's writes) |
| The zone is kept in NVS, as the old's was, and applied, so the clock reads real local time and a zone change keeps the wall clock | `[P]` 2026-12-21 | The person: "NVS, apply it". Not a secret (APP_ARCHITECTURE §8; §19, The clock) |
| The status bar's clock, while it is unset, carries the accessible name "Time not set" in the kit, `widgets::StatusBarClockName` | `[R]` | The bar shows "--:--", which names nothing; the device has no reader, so the name is kept for a tool and never drawn |
| Welcome ports the old onboarding carousel and nothing more: six cards of a title, words and an illustration, the counter, Back, Next and Done, shown at the first run until finished and from Settings' Setup guide | `[R]` | §1 Do 7. The source is the old repo's `onboarding_page_coordinator.cpp`, `onboarding_page_runtime.cpp`, `onboarding_page_interactions.cpp` and `app_shell.cpp` (`OnboardingViewed`) |
| Welcome is the one screen that teaches the keys, like an instruction manual | `[P]` 2026-11-30 | The person: "Onboarding is an exception this is the one area where you teach like an instructions manual" |
| Welcome's illustrations are the old firmware's slide images, with their baked-in words erased and set again as text for this board's buttons | `[P]` 2026-11-30 | The person: "use my original images you had in Mock 1, just rewrite the text". The art is the kit's, cut at mock 5's scales (§18) |
| Skip stands on every card, and card 2 keeps the old double press of OK to lock the screen | `[R]` | The harness's decision record of 2026-11-30, which holds the person's answers to the carousel's questions without their words |
| The word on screen is "focus", never "ring" or "black frame"; card 2 adds "Recordings are kept on the SD card."; card 5 is the shorter line | `[P]` 2026-11-30 | The person: "call it Focus not ring or black frame", and the answers beside it |
| Card 4's words end "To turn it off, hold OK and UP together." and drop "or use Settings", since Settings has no Turn off | `[P]` 2026-12-07 | The person: "Drop \"or use Settings\"" |
| Card 4's label "Off: hold OK + UP" wraps to two lines, "Off: hold" over "OK + UP", beside its arrow, and the art stays | `[P]` 2026-12-07 | The person: "Wrap to two lines". It closes the open item of §7 |
| The first-run flag is the stored one alone: `Welcome().seen` is false until `LiveWelcome` is set | `[R]` | The old `OnboardingViewed` is a stored flag, which the live model reads on the device (§19, §18) |
| At the first run Welcome is the first frame, instead of Home, and Home is never drawn before it | `[R]` | The old showed onboarding instead of Home (`app_shell.cpp`, `OnboardingViewed`). The build pushes it from Home's first entry, inside `router::SetRoot`, before the first refresh (§18) |
| Skip and Done on the first run mark Welcome seen and return to Home; from Setup guide they return to Settings and leave the flag alone | `[R]` | The old `HandleOnboardingDismissIfRequested` marks the flag only for the first run |
| Holding OK records over Welcome and never leaves it; Skip is the way out | `[R]` | DESIGN → Focus and input: holding OK records on every screen |
| Welcome's words are set in `caption`, 26 on a 32 px line, not mock 5's `caption-loose` | `[P]` 2026-12-07 | The person: "Tighter lines, 32 px", over smaller art. The reasoning and numbers are DESIGN → Exceptions → Welcome's words in `caption` |
| Welcome's labels beside the art wrap where the 26 px scale forces them, the approved words and the art unchanged | `[P]` 2026-12-07 | The person: "Accept the wrapping", over shorter labels or smaller art (§18) |
| Card 3's labels stand `spacing.md`, 16 px, apart and card 4's `spacing.sm`, 8 px, each beside its button | `[P]` 2026-12-07 | The person: "Space each label", then "Widen card 3 to 16 px". The rule is written once in §18 |
| While the toast covers a focused Skip, Skip's ring is off and the focus stays; the next press, or the outcome's 5 s, takes an outcome away and shows the ring again | `[P]` 2026-12-07 | The person: "Match Summary". The Toast does it, as it does on Summary and Vibe check (DESIGN → Exceptions → The toast covers what is under it) |
| On card 5 the labels keep their move off the slide places: the first above, the second below | `[P]` 2026-12-07 | The person: "Keep the move", on the built card 5; its places are in §18 |
| Card 4's two arrows are in the art, so "On" is centred on its arrow and "Off" stands 8 px under it with its arrow at its first line | `[R]` | The arrows are 53 px apart and two two-line blocks with `spacing.sm` between them need 72, so both cannot stand at their block's centre. The art stays (§18) |
| Card 3's "OK: press" stands just above OK's button, not beside it | `[R]` | The two-line "Hold OK: record" takes OK's rows, and 16 px must stand between the labels (§18) |
| Settings moves by rows, not by whole sections. The ring keeps the next stop whole ahead of it in both directions and the first stop shows the page from its top; the access point's words move with their row, 140 px of white at the end with it on; a button cut at the foot takes no tap until whole | `[P]` 2026-12-27 | The person: "I would prefer step by roles and I understand it's not going smooth like a standard display but it's still better than stepping by page for UX", then on `settings_mock3`, "Ok go with the recommendations, yes approved", over 2026-12-26's page turn (§15; DESIGN → Layout → Paging) |
| A finger landing on the control that raised a toast leaves it standing, as OK on it does where the toast does not cover the control; a finger anywhere else still takes it down. A press that now does a different job takes the toast down: Format SD's, once a card is in, asks to format. It is the kit's toast, so Settings' refused flips and Format SD's "no card" and Summarize's cause behave alike | `[P]` 2026-12-27 | The person chose "Toast stays on tap", after "Keep the toast standing unless it changed" (§9, §15, §20) |
| A focused control a toast stands over is not focused while it stands: no ring, and the same control has its ring back when the toast goes. A button's press takes an outcome down, rings the control and presses nothing, on the control that raised it too; a finger on what shows of that control still leaves the toast up. It is the kit's toast, so every screen has it | `[P]` 2026-12-27 | The person, of Format SD under its "No SD card" toast: "It should be C, while the toast is up no ring is shown because button is no longer focused until the toast hides the button gets refocused" (§9, §15) |
| A finger landing on a toast's box only takes the toast away, as a button's press does: nothing under it is pressed or swiped. A wait's card stays, and nothing under it is reached either. It is the kit's toast, so every screen has it | `[P]` 2026-12-27 | The person chose "A", a tap on a toast only takes the toast away. Without the rule, a tap on the card presses what is under it: after a refused Mic flip at Settings' top, it would open "Format SD card?" (§9, §15) |
| Every setup page write but a scan sounds on the Sticky once its outcome has happened: `sound.success` when it took, `sound.error` when it failed, with no new toast on the glass. A join sounds once when it lands or fails; a join replaced or ended by Disconnect or Wi-Fi off, the boot's rejoin and later drops sound nothing. With Settings on top its key toast's sound is the only one | `[P]` 2026-12-27 | The person: "There should be a sound cue on device with any change in the web portal", then "Success + error", over 2026-12-24's silent writes (§19, The setup page's cue; DESIGN → Exceptions → A setup page write sounds on the Sticky) |
| A zone or a clock the setup page sets moves an open Time at once: the zone field unless the person picked a zone, the six rollers unless a roller kept a change, each part on its own; an open roller and the open sheet are left alone, no ring moves and no toast shows | `[P]` 2026-12-27 | The person: "When I change the time zone on the web portal the device's time zone should also change in the time page in real time", then "Follow, keep my edits", and "Each on its own" over one edit for both (§17, What follows the setup page) |
| Nothing sounds while a recording is open, from its start sound to its stop sound: no page cue. A key saved or deleted from the page shows no toast on Settings from that start sound until the save is done, the save sheet and "Saving recording…" too, as when Settings is covered. The lock screen lets the cue play | `[P]` 2026-12-27 | The person chose "A", no sound during a recording; the page shows the outcome (§19, The setup page's cue) |
| The setup page shows the time on a 12-hour clock. Its Sync time shows a spinner until the Sticky replies and for at least 1 s, then the toast "Time synced"; its clock updates as soon as the Sticky replies | `[P]` 2026-12-27 | The person approved the page's mock (`setup_time_mock1.png`), with AM/PM "Yes, same size", and "Update right away". The page is built in `web/portal` (APP_ARCHITECTURE §10) |
| The setup page's Sync time sets the phone's time and leaves network time on, and ends a time set by hand that held. Only Set by hand overrides network time, until Sync on the Sticky | `[P]` 2026-12-27 | The person: "Leave network on", over a Sync time that turned network time off while the page said "Time synced" (§19, The time set by hand) |
| A forget from the setup page that leaves the network saved sounds `sound.error`, and the page says "Could not forget", words it has | `[P]` 2026-12-27 | The person: "Error when still saved", over a success sound for a failed erase (§19, The setup page's server: writes) |
| The bench walks the setup page's time writes on the Sticky with a console word in the bench build alone, `page`, through the route's own work with the HTTP hop skipped; it makes no join, disconnect, forget, scan or key write. A shipped image holds none of it | `[P]` 2026-12-27 | The person chose "Bench-only console word": a walk of the page through a phone needs the Mac to leave the person's Wi-Fi for the access point, and an agent reads no access point password (§19, The setup page's writes on the bench) |
| Every outcome toast (done, info, error) leaves by itself 5 s after it shows, on every screen; a tap or a key press still takes it away sooner. A wait stays until its outcome replaces it, and that outcome has its own 5 s. Leaving is as at a press: one refresh, the ring back, no countdown. A press on the control that raised it starts the 5 s again, as the same news told again does `[R]`; the Sticky does not sleep while the 5 s run `[R]`. This supersedes the 2026-11-30 rule that nothing on the glass leaves on a timer. The rows above that say an outcome goes at the next press say so with its 5 s beside it | `[P]` 2026-12-27 | The person: "The toast should ALWAYS dismiss on it's own after a few seconds. during the time when it's still shown the user can tap the screen or click to dimiss it as now to dismiss it quicker", then "5 seconds" and "Waits stay" (§9; DESIGN → Exceptions → The toast's outcome leaves by itself) |
| A toast that lands while the panel sleeps keeps its whole 5 s from the wake's frame on the glass, whatever wakes it: a pickup, USB plugged in, or a press. While it waits unseen, the waking press, UP, DOWN, OK or a touch, only wakes and takes nothing away; the next press acts as any press. With no toast waiting, a waking UP, DOWN or touch acts as before | `[P]` 2026-12-27 | The person chose "Keep it for 5 s", asked whether a waking UP, DOWN or tap should still take down a toast that landed while the screen slept, before it was read (§19, Sleep and a toast's 5 s; DESIGN → Components → The kit → Toast) |
| A refusal of the Gemini key held through a recording waits through the save sheet and "Saving recording…", and is told once, with its sound, when the save's outcome toast goes | `[P]` 2026-12-27 | The person chose "Fix it", asked whether a refusal held through a recording should wait until the save is done rather than be told as the sheet closed and covered at once by "Saving recording…". The question named a Mic or Wake word toggle failing; the refusal that can be held is the Gemini key's, since Mic's and Wake word's are told at once from their toggles. The fix holds it through "Saving recording…" too, until the save's outcome goes (§19, The Gemini key's news) |
| A "Gemini key saved" or "Gemini key deleted" that lands while another toast stands on Settings waits and is told once, with its sound, when that toast goes, as a held refusal is; only the latest news waits. The page's cue still sounds as the write lands, and the star still changes. Settings covered by another screen, an overlay or a recording still drops it | `[P]` 2026-12-28 | The person chose "Show it after" over dropping it, which kept their 2026-12-26 ruling that both are told on the page and on the glass (§19, What holds the key's news) |
| A held refusal of the Gemini key is never lost to a toast that comes with the overlay closing: Format on "Format SD card?" holds it through the format's wait and outcome, and an unlock holds it behind the lock screen's own news | `[P]` 2026-12-28 | The person chose "Fix both now", asked about two cases where the error sounds but never stays on the glass: "Formatting SD card…" covers it at once, or the lock's news replaces it after the unlock sound. A host test shows each (§19, When the key's held news is told) |
| A "Gemini key saved" or "Gemini key deleted" still held behind a toast as Settings is left is told the next time Settings is on top, minutes or hours later; newer key news replaces it, so it is never false | `[P]` 2026-12-28 | The person chose "Show it on return": their "Show it after" was about waiting for the toast, and leaving Settings before it goes keeps the news for the return (§19, What holds the key's news) |
| Unlocked onto Settings with the Gemini key's news held, the news waits for the unlock sound to play, as the lock screen's own news does, so the unlock is heard; it costs one more partial refresh | `[P]` 2026-12-28 | The person chose "Wait like lock news": told in the unlock's pass, the news's error cue replaced the unlock sound, since the buzzer keeps only the latest request (§19, When the key's held news is told) |
| While an SD format runs, from the yes to its outcome, nothing leaves Settings, covers it or locks the Sticky: every press is dropped, the wake word does not listen and starts no recording, and the bench's `route` answers busy. "Nothing responds." on the wait is true of every way in. A format whose card was asked lasts until the card's outcome, however long (the row after next); only one whose card was never asked is given up at the bound (the next row) | `[P]` 2026-12-28 | The person, asked about a format's success sound cut short by the unlock sound: "This should not be possible during a SD format the user should not be able to navigate away from the page or be able to lock the screen until formatting is done" (§19, Nothing leaves Settings while a format runs) |
| A format whose card was never asked by its bound, three times its estimate and at least 2 minutes, is given up as failed: "Couldn’t format the SD card. Try again." with its sound, Format SD enabled and every press acting again, so the person can try again or move on. Nothing was erased, so the failure is true. A format whose card was asked is never given up (the next row) | `[P]` 2026-12-28 | The person, asked what should follow the bound: "It should fail and give up, show a toast and allow the user to ether try again or move on". Its reach, the format never asked, is the person's "Wait for the card" (the next row). No new words: the failure's toast is the one a refused format already shows (§19, A format waits for its card) |
| Once the card is asked to format, the Sticky waits for the card's own outcome, however long, and tells it with its toast and sound: "SD card formatted" or the matching failure. A failure is never followed by a success. Every hold of the format lasts until that outcome: presses, the wake word, Record, `route` and sleep. A worker that never answers leaves the wait up until a restart. No given-up format holds the card, so the Mic tile never shows a card held by one | `[P]` 2026-12-28 | The person, asked how the bound should work: "How do we tell if it’s a real failure or a slow card, it doesn’t make sense to show error toast then later a success"; asked again, they chose "Wait for the card" (§19, A format waits for its card; Known gaps of slice 1) |
| After a format never asked is given up, the wake word listens again and Record and `route` act, as after any outcome | `[R]` | The person's words name the toast and the choice to try again or move on; the wake word, Record and `route` following them is the plan's (§19, A format waits for its card) |
| The format's wait keeps its words, "About N seconds", when a slow card outlives N. No raised number is drawn: the card's FAT step holds the shared bus while it runs, 19622 to 19845 ms of a 21889 to 22558 ms request on a V1.0 with a 32 GB card (`[MEAS]`, 2026-12-22, Known gaps of slice 1), and a card outlives its estimate only inside that step, so a redraw would reach the glass only as the outcome replaces it | `[P]` 2026-12-28 | The person, shown that a raised number cannot reach the glass during that step, chose "Leave it" (Known gaps of slice 1) |
| Auto-sleep and the bench's `sleep now` wait while a format runs, from the yes on, before the card is asked as after | `[P]` 2026-12-28 | The person chose "Close it", asked about a sleep request in the second between Format and the card's start: it took the format's place in the one slot that waits for the glass, so the card was never asked (§19, Nothing leaves Settings while a format runs) |
| A transcription's outcome or an access point failure can still replace the format's wait for a moment; the wait comes back after it | `[P]` 2026-12-28 | The person chose "Leave as is": neither leaves Settings nor covers it with a dialog (§15, What each control does) |
| A hands-free recording's "Save recording as" sheet, in a held recording's look and words, saves the clip as a Note when 5 s pass with no press or touch, whatever row has the ring, and the Note is transcribed like any other; each press or touch restarts the full 5 s. A held recording's sheet waits. The sheet does not meet WCAG 2.2.1, declared as an exception. How it is built: §20, The hands-free save sheet | `[P]` 2026-12-28 | The person: "after a user says hey sticky and records their message. There should be a grace period for them to tag what type of recording it is always the hands free recording should default to Note so the user doesn't have to reach for the device", then "5 s", "Keep "Save recording as"", "Restarts the wait", "Yes, like any Note", "Always Note" and "Declare the exception" (§20, The hands-free save sheet; DESIGN → Exceptions → The hands-free save sheet saves as Note) |
| A list's transcription outcome nobody has seen is kept when a newer request starts on that list, from Details or a save. The list tells it first when it is next shown, then the newer request's wait once that toast goes, each once, with no new words or states (§11) | `[P]` 2026-12-29 | The person, shown that a newer request wiped the untold outcome so its toast never showed: "Keep it until shown" |
| Vibe check's Transcribe is disabled while another owner's transcription runs, as Details' is: Details' busy line under "No transcript", broken before "it’s done.", is its linked reason, after Wi-Fi's and Gemini's causes; when the idea on show is the one being transcribed, "Transcribing…" in its box is the reason, with no line. No new word, token, widget, sound or toast (§10) | `[P]` 2026-12-29 | The person, shown that it looked enabled and a press did nothing: "Disable like Details", then "Mock 2" for the draft |
| Archive keeps the newest 100 recordings and every older open follow-up and open To-do; the Sticky never archives by itself; the control is in Settings, the button "Archive recordings" | `[P]` 2026-12-30 | The person's answers to the UX brief: "Newest 100 + open", "Archive older in Settings" (APP_ARCHITECTURE §12) |
| "Archive older recordings in Settings." is told once 25 recordings can be archived, then once at each 25 more | `[P]` 2026-12-30 | The person: "25+ can move" |
| While recordings archive, nothing responds, as during a format | `[P]` 2026-12-30 | The person: "Blocking, like Format SD" |
| Archive recordings is an outline button the column wide between the SD card's status and Format SD, a boxed button beyond Settings' two (DESIGN → Exceptions) | `[P]` 2026-12-30 | The person, over a chip: "B: full-width button" |
| "Archive older recordings in Settings." also waits while the Sticky's card or the keyboard is open | `[P]` 2026-12-30 | The person: "Yes, wait for them too" |
| Archive's words are the draft's 18 strings | `[P]` 2026-12-30 | The person, shown the dialog's five lines: "Keep them as drawn" |
| "Archive older recordings in Settings."'s last mark comes down only after a full 25 drop: told at 50, it is told at 50 again only once the count has fallen to 25 or below | `[P]` 2026-12-30 | The person, over the mark falling to the next 25 below: "After a full 25 drop" |
| A recording Archive refuses, a file of its name being in the archive, stays listed with no message, and the outcome counts what moved: "Archived 104 recordings", or "Nothing to archive. The newest 100 stay." when every pick was refused | `[P]` 2026-12-30 | The person: "Report what moved". "Try again for the rest." would send them to a retry with nothing to move (APP_ARCHITECTURE §12) |
| Scan files is a button the column wide, first under the SD card status and above Archive recordings, so Settings has four boxed buttons (DESIGN → Exceptions) | `[P]` 2026-12-30 | The person, shown a link under the status beside it: "Scan files should be full width like the other buttons" |
| Format SD's focus ring goes while its own two-line message stands at the page's end | `[P]` 2026-12-31 | The person, shown the built screen: "Leave it (Recommended)" |
| A scan can be stopped part way: the button reads "Stop", and it alone responds | `[P]` 2026-12-30 | The person: "Yes, with Stop (Recommended)" |
| A scan makes the lists match the card; a stopped or failed one leaves them as they were | `[P]` 2026-12-30 | The person: "Match the card (Recommended)", and "Yes to both" on the brief |
| Scan files asks no confirmation, is never disabled, and nothing else responds while it runs | `[P]` 2026-12-30 | The person's "Yes to both" on the brief, which proposed all three |
| Scan files' words are the string table's (§15, Scan files) | `[P]` 2026-12-30 | The person's "Yes, approve" on `scan_files_strings1`, kept outside the repo |
| A card the Sticky has never seen is treated as an empty card, with one toast a card that says to scan it | `[P]` 2026-12-30 | The person: "A card the sticky has never seen should be treated like an empty card", then "One toast per card (Recommended)" |

---

## 6. Marked for removal

**Nothing of the port is marked for removal. Setup guide, its `welcome` route and Welcome are kept, and so is the hardware test, in the bench build only.**

- **`main/app_features.def` lists `FEATURE(folloup)` and `FEATURE(bench_console)`.** `bench_console` owns UART0 and `key`, `sound`, `shot`, `help`, `heap [mark]` and `stacks`;
  features add their words through `app_hooks::OnConsoleWord`, FolloUp's `route` among them (APP_ARCHITECTURE §11, Measuring). In the shipped app no route `hw` exists and no tile opens a bench screen.
- **`components/hw_test` is the bench build's feature, in the bench build only** (`[P]` 2026-12-23, "Bench build only"): the shipped image holds none of its code ([APP_ARCHITECTURE §4](APP_ARCHITECTURE.md#4-adding-a-feature)).
- **The UI kit page is a host-only fixture**, `tests/host/kit_page.cpp`: routes `kit` and `kit.status`, built by no firmware (`[P]` 2026-12-23, "Keep it, host-only"). The screen audit draws FolloUp's own screens (`[P]` 2026-12-23, "FolloUp's own screens").
- **The model holds no variant data, and no bench word seeds one** (`[P]` 2026-12-23, §5). The host screen tests and the audit build the shipped screens on the live model over one world of stand-ins, `tests/host/stand_ins/world.cpp`, sourced as `@tests/host/stand_ins/live.sources` (§1, rule 8); every screen test boots before `app_hooks::Seal()`, and Settings, Wi-Fi and Summary boot `kBoardUp` only in their first test (§4, the boot window). The audit's 45 frames match `approved_frames.sha`.
- **The shipping image is 1,963,216 bytes** `[MEAS 2026-12-24, build/folloup.bin after idf.py build, bench features off]`.
- **The V1.0 walk** `[FW 2026-12-24, V1.0, the shipping build]`:
  - The boot is clean.
  - Settings' access point row showed its name and address with the access point on (§15).
  - Wi-Fi stayed joined, and the row went with the access point off.
  - Notes, then Details, then Back showed no toast.
  - On a V2.0, neither the access point's row nor Wi-Fi with it on is walked.
- **Setup guide, its `welcome` route and Welcome are kept.** No ruling removes them: `welcome::OpenAtFirstEntry` still opens Welcome at the first run, and Settings' Setup guide still pushes `welcome` (§15, §18).
- **A card an earlier bench's seeding filled** is wiped by Format SD or by hand.

---

## 7. Open items

**Each row needs the glass, a walk with people or the ported logic to settle; none blocks the built gate.**

| Item | Status | Unblocked by |
| --- | --- | --- |
| The banner's edge with no halo, on both refreshes: Home's banner, with no recordings or no card, has not been on the glass | Open | A look at the banner on a V1.0 and a V2.0 |
| The footer's tiles by touch: 64 px tiles whose rings touch | Open | The person's walk on the glass |
| Whether a five-person walk finds the Sticky and Home in the footer, and the hold rather than a Record button | Open | Research on the built Home (UX_METHODS §7) |
| The clock's tick on a V1.0: one partial a minute and a full refresh every twenty, about every twenty minutes on a still screen | Open | An hour of ticks on a V1.0 (the tick is live, §19) |
| The clock's tick on a V2.0: a full refresh every twenty partials, about every twenty minutes on a still screen | Open | An hour of ticks on a V2.0 (the tick is live, §19) |
| Whether "Stop" and the wait show for a moment on a V1.0 before the outcome, when a scan ends 1 to 2 s after its press, as one of 214 recordings does. Read from the code: their frame is asked for at 1 s, and the outcome's replaces it (§15, Scan files) | Open | A look at the glass during Scan files |
| The internal RAM of Home kept under four screens | Open | Reading each push's logged heap at depth four on the board |
| Home's first drawing after the first run is a partial refresh over Welcome's last frame, since Home was never on the glass. Welcome's turns show no ghosting on either panel; the first-run boot ran on a V1.0 (§19, Welcome's first-run flag and the charger), and on a V2.0 (`[FW]` 2026-12-31), whose glass was not looked at | Open | A look at a V2.0's glass on a first-run boot |
| Whether a person reads the first press showing the focus and Next turning only at the second, on the first card | Open | The person's walk on the glass |
| Whether a failed USB read drops the bolt: `board::PowerInputMillivolts` gives -1 on a failed read, which `board::UsbPresent` counts as unplugged, so the bolt would go for one 2 s poll. Whether the same ADC ever makes a read fail is not seen (§19, Welcome's first-run flag and the charger) | Open | A walk on USB watching the bolt over many polls; or `board::UsbPresent` telling a failed read from no USB, judged by the `sticky-hardware` agent |
| The empty line at 26 px, in `caption-loose`, wraps to two lines ("No summary of your notes yet" is 28 characters in 416 px, 26 a line) and leaves "yet" alone on the second; the approved draw has it on one | Open, a forced difference (§9) | The person's look at the built sheet |
| The empty pin at a 64 px art box: its strokes run 8 px along the axes against the kit's 4 px weight (mock 3's cut, 6); Follow-ups' and the Sticky's empty pages were not on the 2026-12-07 walk | Open, the person judges | A look at the glass (Follow-ups and the Sticky's empty pages) |
| The Sticky's pressed footer tile and its two 12 px-apart buttons by touch, the card's light-dither edge over a day on the glass, and the status bar redrawing on the minute while the card is up | Open | The person's walk on the glass |
| Vibe check's disabled Transcribe (a transcription running, no Wi-Fi, no Gemini) and the cause under "No transcript", in the lighter `body` with a half-line gap, are built from the approved words' build notes and not drawn by the approved draft | Open, the person looks | The person's look at the built sheets (`vibe_side2_*`) and on the glass |
| Vibe check's ring off the focused foot button while a toast covers it, and back when an outcome goes: by itself after its 5 s, or at the next press, which only shows it and presses nothing; a wait toast outlives presses, so a press while one stands shows the ring over it (kept, §5) | Open, the person looks | A look on the glass: whether the press that shows the ring costs a tap when the person meant to act |
| Vibe check's pressed looks on the glass: the kit's pressed looks apply to its four foot buttons, and the host draws no finger-held frame of them | Open | A look at the glass on a V1.0 and a V2.0 |
| Notes' ring off a note under a toast, the wait coming back, and the transcription as a background request are not drawn. They are built from Vibe check's rules and the approved words | Open, the person looks | The person's look at the built sheets and on the glass |
| To-dos' ring off a to-do under a toast, the wait coming back and the transcription as a background request are not drawn. They are built from Notes' rules and mock 2 | Open, the person looks | The person's look at the built sheets and on the glass |
| Details' ring off Back under a toast is built from Vibe check's rule and not drawn by the approved draft | Open, the person looks | The person's look at the built sheets and on the glass |
| Vibe check's busy line for another recording (§10) on the glass: the four lines and the disabled Transcribe, and what the erased lines leave after the other request ends in a partial refresh. Drawn and held on the host, not seen on a board | Open | A look at the glass on a V1.0 and a V2.0 |
| The error "Recording too short to keep. Hold AI longer." says AI, where DESIGN calls OK the AI button (Focus and input) | Open, the person looks | The `ux-designer`'s pass over the string table |
| A recording thrown away as it stops — a hands-free clip too short, or any clip whose sheet has no place — keeps its stop sound: its "Recording discarded" toast's `sound.success` waits 250 ms, the stop sound's 235 ms and a 15 ms margin (DESIGN → Motion → Sound; the person, 2026-12-29: "For the stop sound let's delay the toast sound"). Held by the host tests, not yet heard on a board | Open, the person listens | A listen on a V1.0 and a V2.0 |
| The lag between OK's down edge and the tile at 1 s (§5) | Open | A look at the glass: whether the lag reads as a missed press |
| Record's tile stays black while a hold runs and the glass refreshes only at its edges; the refresh the tile's partial takes, and the clip's cap at 10 s on the glass | Open | A look at the glass on a V1.0 and a V2.0 |
| Whether a black focused row costs too many pixels a step: the share of the glass a step changes is 0.1479 (56,787 px) with the rows 440 wide, under the audit's 0.15 | Open | The person's walk on the glass; the ring alone is option B |
| Settings' toast of three lines over Setup guide with its ring off is not drawn by the approved draft's own frames | Open, the person looks | The person's look at the built sheets and on the glass |
| Time's rollers: the time a partial refresh of a step on a roller `139 × 112` takes on the board; the page itself looks right on both panels | Open | A timed roller step on a V1.0 and a V2.0 |
| The Day roller's shorter list when the month or the year changes, and the day brought in to the last, by touch and key on the glass | Open | A look at the glass |
| The ring parked on Year while Save is disabled for the sync, and shown again when a toast that covers it goes, at a press or after an outcome's 5 s | Open, the person looks | A look on the glass: whether Year is the neighbour a person expects |
| The sync's wait and outcomes on the glass: "Syncing time…" and the failed sync's two lines, over Save with its foot on Save's; and Wi-Fi's toasts over Scan and Connect the same way | Open, the person looks | A look at the built sheets and on the glass |
| The bar's "--:--" with the name "Time not set" is kept for a tool and never drawn; the device has no reader | Open | A reader on a later device |
| A long name's pass: a partial refresh of one row every 5 s while the row has the ring, and whether the pass is read before it ends | Open | A look at the glass on a V1.0 and a V2.0 |
| The keyboard's Connect with an empty password, and a password under the 8 characters WPA needs: the old sets no minimum, and the service decides | Open | The ported `wifi_service` |
| Whether the setup page's cue is heard, and `sound.success` told apart from `sound.error`: on a V1.0 the time's writes log their cue, and nobody has listened (§19, How the Sticky lands and sounds it: tests) | Open, the person listens | A person at the Sticky while the page or the bench's `page` word writes |

---

## 8. How Follow-ups and the Sticky are built

**Follow-ups is a routed screen and the Sticky an overlay, built from Follow-ups mock 8 and Sticky mock 10 over the live model.** Every frame the mocks draw is drawn again on the host from the real code, partial and full. Each is 0 px against the mock's own (`tests/host/followups_lvgl_test.cpp` and `sticky_lvgl_test.cpp` write `build/host/followups/` and `build/host/sticky/`; `frame_diff.py` compares them).

### Follow-ups

- **The timeline page is shared with Notes** (`timeline_page.cpp`, §11): the window, its pages, the empty pages and the Delete dialog below are one copy.
- **The screen** (`followups.cpp`) is the status bar, the title "Follow-ups" in `headline`, the timeline's window, the counter, the lane and the global footer. The footer is `MakeFooter(root, Here::kNone)`, with the mic slashed when there is no card.
- **Its data** is `folloup::Followups()` and `Status()` and nothing else.
- **Its route** is `followups`, registered in a `kBoardUp` step. Home's first row opens it.
- **On return from Details** Follow-ups applies its rows again, the focus staying on the recording it was on (§5, §11).
- **The window** stands `lg` 24 under the title, 530 tall, from y 132.
- **The timeline** is `widgets::Timeline` (DESIGN → Components → Timeline).
  - Days are laid out into pages of whole rows on a sheet one page tall each, shown by scrolling the window to a page, never by pixel. Only the page shown, its two neighbours and the first and last pages are built (APP_ARCHITECTURE §12).
  - The rows join the focus group where the timeline stood in it. The walk is every recording across every day, then the five tiles.
  - Focus on a row of another page turns the page; a swipe turns one.
  - A list read again while the focus is on a footer tile stays on the page it shows, in Follow-ups, Notes and To-dos.
- **Its parts** are `MakeTag`, `MakeRecordLine`, `MakeCheckMark`, `MakeListRowShell` and `MakeScrollIndicator`.
- **The actions** are `OpenActionsSheet`: the select sheet with no field and no option chosen.
  - OK or a tap on a row opens it, titled "Today, 9:15 AM".
  - Open pushes the `details` route with the recording's id (§13).
  - Mark complete and Mark incomplete flip the recording's `checked` in the model, and the row's box and the line through its transcript follow in place. Nothing is rebuilt and nothing moves.
  - Delete opens the dialog on Cancel. Accepted, it takes the recording, and its day if no other recording is left in it, and the focus lands on the recording that took its place.
  - A completed follow-up is never removed or greyed. Its transcript is struck through (§5).
  - If the model refuses a change, the screen keeps its state and an error toast says why, through `AnswerWrite` as Notes and To-dos do: Delete refused, `words::kDeleteFollowupFailed`; Mark complete or Mark incomplete refused, `words::kCompleteFailed` or `words::kIncompleteFailed`; the card gone, `kDeleteNoCard` or `kNothingChanged`. It sounds `sound.error`, stands over the footer's tiles until the next press or its 5 s, and the focus is back on the recording. A change the model takes shows no toast: the row's box or the row's going is the answer. A Mark complete it takes sounds `sound.complete` (§5). A recording gone from the model while its sheet is open is refused in the picked option's words, as To-dos' is (§12).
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

- **The glyphs** `kTranscript`, `kAudio`, `kPin` (32 px art box), `kPinEmpty` (64), `kCheckS16` (16 × 12) are cut by `make_marks.py`. So are the chevrons `kChevronLeft` and `kChevronRight` (a 38 px art box at half coverage, 19 × 32). The one cross, `kClose`, 30 × 30, is cut by it too. `IconAction::kClose` and `IconAction::kClear` draw it; the toast's error mark is the warning, not the cross.
- **The art** is the earlier firmware's; the check is BYTE-90's.
- **`ui::Type::kTitle`** is the Sticky's words.
- **The words** are `components/language/strings.json`'s, in both languages (APP_ARCHITECTURE §13).

### The data the model holds

`model.h` holds it. The screens read nothing else, so the logic behind it changes no screen.

| Data | Holds |
| --- | --- |
| `FollowupsData` → `FollowupDay` → `FollowupItem` | `card`; days newest first, each with its label and recordings newest first; an item has `recording_id`, `audio_only`, `time`, `duration`, `tag`, `body` (transcript, transcribing or none), `words` and `checked` |
| `StickyData` → `StickyItem` | `items`, `count` and `no_card`; an item has `date`, `time`, `duration`, a `tag` enum, `transcript_glyph`, `words_state` (transcript, pending or none) and `words` |

- **`Followups()`** is the live list, from the card, on the device and in every host test. `SetFollowupCompleted(id, bool)` and `DeleteFollowup(id)`, the two writes the screen makes, go through `LiveFollowups` and show in it. Both answer `kDone`, `kFailed` (an unknown id) or `kNoCard`, as Notes' and To-dos' writes do, and a refusal changes nothing.
- **The counter, the pages and the lane** are the timeline's own arithmetic from the days, never the model's.
- **The live model gives** the recordings with `follow_up` or `follow_up_completed`, newest first, in the order §19's "The lists" gives.
  - The transcript state: the earlier firmware knows only whether there is a transcript, so "Transcribing…" against "No transcript" comes from the transcription service's pending or failed flag.
  - The card's presence.
  - Home's badge and both lists come from the same recordings.
  - The Sticky's follow-up shown, its words whole from the card (`StickyTranscript`, §19, Whole words); the item's
    `words` stay the list's, which it shows when the card cannot give them.

### Differences from the mocks' notes

None in the glass.

- The rows' accessible names are not built: the device has no screen reader.
- The Sticky opens on its first follow-up. The draft's "2 of 5" is reached by Next.
- The Sticky opens the overlay on the screen on top and does not pop to Home.
- The model's types are `StickyWords` and `StickyTag`, not the notes' `Words` and `Tag`, which Home's own `Words` would hide.
- Mark complete, Mark incomplete and Delete change the model's recordings, a behaviour no draft frame draws.

---

## 9. How Summary and the Toast are built

**Summary is a routed screen and the Toast a kit component, built from Summary mock 3 (mock 2, `summary_mock2.jpg`, with the text view's lane inside the ring) and Toast mock 1 (`toast_mock1.jpg`) over the live model, at the 26 px type scale (§5).** Every state is drawn on the host from the real code, partial and full (`tests/host/summary_lvgl_test.cpp`, `toast_lvgl_test.cpp`; frames in `build/host/summary/` and `build/host/toast/`). The words are `toast_and_summary_strings1.md`, approved. Only the previews of the approved drafts survive (157 px and 342 px panels), so the built sheets are beside those and the diff is the previews' blur and the type scale, never a claim of 0 px.

### Summary

- **The screen** (`summary.cpp`): the status bar, the title "Summaries" in `headline` (Home's row word), the segment, the view, Summarize and the global footer. The column is the glass less `md` either side, 448.
  - **y:** title 60; segment 132 (`lg` under the title), 64 high; view 220 (`lg` under it), 404 high: nine whole lines of `caption-loose` (40 px), `sm` round them and 28 px spare, blank, under the last line. Its ring reaches the foot, `md` 16 over Summarize, as the approved draft has it (`[P]` 2026-12-06). Summarize 640, 64 high, standing on the footer's room (800 − 96 − 64).
  - **Its route** is `summary`, registered with `followups`; Home's second row opens it. Its data is `folloup::Summary()` and `Status()`.
- **The walk:** Notes, To-dos, the view (only while it holds a summary), Summarize (only while it is enabled), then the footer's five.
- **On the glass** Summary reads right on a V1.0 and a V2.0: the title, the segment and the view with its lane; the wait toast over the view's last lines and the disabled Summarize read right on a V2.0.
- **The segment** switches the kind in place: the other kind's summary stands in the view, back on its first page. The toast and the button speak of the request, whichever kind is showing.
- **The view** is `MakeTextView` at `caption-loose`, 448 wide, no box, its lane 4 px inside the ring and 12 px off the words (the Sticky's spec). OK opens it for reading and UP and DOWN turn whole pages, the last line of one the first of the next.
- **With no summary** the view gives way to the empty block: the star at a 64 px art box (`kStarEmpty`, DESIGN → Exceptions → Summary's empty star), `step-gap` 12, and one `caption-loose` line, wrapped and centred as a stack in the view. The role is the word table's for the view's empty states. The line is the cause, in this order: no Wi-Fi, no Gemini, nothing to summarize (a source count of 0), no card, none yet.
#### Summarize and the request

- **Summarize** is `MakeButton`, the action, 448 wide. It is disabled for the first three causes while no summary shows, with the view's line linked as its reason (`LinkDisabledReason`); it is enabled for "No SD card" and "none yet".
  - **While a summary is being made** it is disabled too, and reads "Summarizing…", greyed and unreachable (`[P]` 2026-12-06; the drawn ring on a busy button is not built). The wait toast's words are its linked reason. A recording's outcome can replace the wait, and when that outcome goes, at the next press or after its 5 s, the wait comes back while the summary still runs (`OnToastGone`, as Vibe check's, §10). The ring leaves it for the segment's chosen half, as a disabled control's does, and when the request ends in success or failure it is enabled again. The ring returns to it only if the ring is on Summarize at the press and still rests on the segment's half, shown, at the outcome.
  - **With a summary showing and Wi-Fi or Gemini gone** (or no notes or to-dos to feed it) it stays enabled, and a press shows the cause as an error toast in the view's own line for it, word for word: "Summaries need Wi-Fi. Connect to a network to get one." and "Summaries need Gemini. Check its key on the FolloUp setup page." (`[P]` 2026-12-06, the table 2 line, §5). The press asks the model nothing. These two lines are the view's reason lines; the `ux-designer`'s read of them as toasts is open (§7).
- **The request:** a press calls `RequestSummary(kind)` and applies the model: the wait toast and the busy label. The outcome (`FinishSummary`, or the service's news on the device) replaces the wait with its done or error toast, the busy label goes, and on success the kind's new summary stands in the view. A failure leaves the old summary in the view. News is told once for each `request.generation`, and an outcome once in all (`[P]` 2026-12-06). The model's `told` (`MarkSummaryTold`) outlives the screen, so reopening Summary after Home shows the outcome quietly, with no toast and no sound. A wait shows whenever the screen is built while it lasts. An outcome that lands while the screen is away is told once, when it is next built. `told` is the model's own state, kept with the phase and the generation (§4).
- **The earlier firmware's logic kept:** Notes and To-dos, the empty line's two causes, `RequestSummary` refusing with no change in flight or uninitialized, a failed queue as its own failure, toasts once per generation, summaries saved to the SD card (the logic's, not drawn). Changed by the person: the press without Gemini is no longer a no-op with a summary showing (it shows the cause), and Summarize is disabled while a request is in flight.
### The Toast

**The Toast is a kit widget that tells a screen's news, a wait or an outcome, over what is under it.**

- **The widget** (`widgets/toast.h`, `toast_rules.h`):
  - `ShowToast(screen, kind, words, lowest_top)` draws one; `ClearToast()` takes it away, with no callback; `ToastShowing()` and `ToastWaiting()` say what stands.
  - `SetToastGone(gone)` tells a screen that an outcome went at a press, when the focus left the control that raised it, or after its 5 s (§10).
  - `ToastTimed()` says an outcome's 5 s are running, or wait for the wake's frame or OK's key-up. `HoldToastDwell(held)` stops them while the panel sleeps with the glass held. Released, the toast listens for that one frame's refresh-ready and then stops listening, so a later frame starts no 5 s again (§19, Auto-sleep; `TestDwellScreenAndHold` `[HOST]`).
  - `ToastUnseen()` says an outcome landed on that held glass and has not been drawn. Auto-sleep's press gate reads it from the input task, and from the console's task for a bench press: an atomic (§19, Sleep and a toast's 5 s).
  - `ClearToastGone(gone)` clears that callback only while it is still `gone`. The router deletes a retired screen late, and its delete must not take the next screen's callback.
  - Its rules have no LVGL, and the computer tests them alone (`toast_rules_test.cpp`).
- **The box** is a child of the screen, floating out of its flow, so a screen change takes it. It is 448 wide at x 16, 64 high on one line, 96 on two and 128 on three (2 × 16 + 3 × 32). Its foot stands `lg` 24 above the screen's lowest controls (Summary's button top, the footer's tile top on Home), so the box and its offset clear those controls' rings and it grows upward. White, `stroke.strong` outline, `rounded.md`, `elevation.1`'s offset down and right. Its 32 px mark is centred by ink on the first line's capitals, `step-gap` 12 before its words (`[P]` 2026-12-25, from 8); its words are 372 wide in `caption`, wrapped to three lines, never ended by dots (`[P]` 2026-12-06). A fourth line would get its room and a log line; no approved string takes one (the host test sets 33 of them, below).
- **What it covers** (`[P]` 2026-12-06): whatever is under it. A wait covers what is under it until its outcome, and an outcome covers it until it leaves, after 5 s or at the next press. On Summary it stands over the view's last lines and, with three lines, up to y 488; the layout is unchanged. It is registered as DESIGN → Exceptions → The toast covers what is under it, against the rule that a ring is never covered (WCAG 2.4.11).
- **The ring under it** (`[P]` 2026-12-27, §5): the toast itself (`TakeRing` in `toast.cpp`) takes the ring off the focused control of its screen when the box meets the ring's reach, `focus-offset` and the 6 px ring, and the focus stays. It gives the ring back to that control as the box goes, replaced or cleared, while the buttons are the input; the focus leaving the control that raised the toast takes it away, and that control gets no ring back. A press takes an outcome away first and leaves the ring to the router, which rings the control and presses nothing, so the card going and the ring coming back are one refresh. A control open for editing keeps its ring. On Summary this is the view; Summarize, which the toast's foot stands clear of, keeps its ring (`TestViewUnderToast`). A busy button the focus goes back to as its request ends (Vibe check's and Details' Transcribe, `SetButtonOff` with `park_unringed`) is no exception. LVGL marks a control the group focuses with the keys' state, since the keypad is the group's input, so the outcome toast told next takes that ring and owes it. Transcribe has its ring back when the toast goes, by its 5 s or a press, after the buttons, and none after a finger (`TestTranscribeRingBack` in both screens' tests `[HOST]`).
- **Its life:**
  - A wait stays until its outcome replaces it, in place, and runs no timer.
  - An outcome leaves by itself 5 s after it shows (`motion.toast-dwell`; `[P]` 2026-12-27, §5).
  - It leaves sooner at the next press or touch, which does its own job as well (a touch on the card itself does none, below), or when the screen changes.
  - The timer is an LVGL one-shot in `toast.cpp` (`StartDwell`, `OnDwellOver`). It stops as the box goes, by any path.
  - A new toast starts it again, as do the same news told again and a press the toast stands through.
  - No 5 s run while OK's key is down, since OK's press reaches LVGL, and the press observer, only at the release (`OnOkKey`, below). The key-up starts a whole 5 s, and the release's press then takes the outcome down or, on the raiser, keeps it and starts them again. So an OK down when the 5 s end loses nothing: on the raiser the toast is drawn once, and over a covered control the release takes it down and presses nothing. A hold presses nothing, and the toast keeps the 5 s its key-up started (`TestDwellOkHeld` `[HOST]`). The key's state is the router's from boot (`router::OkKeyIsDown`), so the first toast told under a held OK waits too, as "Mic is off" does when a hold on Home begins with Mic off (`TestFirstToastUnderOk` `[HOST]`). A finger is told as it lands: one held past 5 s still lets the outcome leave.
  - At its end the outcome leaves as at a press, through the same removal: one refresh, the ring given back while the buttons are the input, and `SetToastGone` told, so a busy button's wait returns.
  - The same kind and words again redraw nothing and still sound.
  - A toast raised by a control's press (`raised_by`: Summarize's cause toast) stands through that control's next key-down and a finger landing on it (`[P]` 2026-12-27, "Toast stays on tap", §5).
  - So the second press, whose job says the same news again, draws nothing: one draw in all. Leaving as the press begins and returning at the release would be two refreshes and a blink.
  - The router's `LastInputWasKeys` tells a button from a finger.
  - A button is on the raiser by the group's focus, unless the toast stands over the raiser and leaves it no focus to press (`[P]` 2026-12-27, §5).
  - A finger is on the raiser by what it landed on (`router::PressedObject`): the raiser or its `tap_target`, a toggle's whole row.
  - The focus moving off the raiser, or a finger anywhere else, takes the outcome away at once; a button on any other control takes it away, UP and DOWN at the key-down, OK at its release.
  - A screen whose raiser's press now does a different job clears the toast itself (Format SD, §15).
  - `ToastDraws()` counts boxes for the test.
- **A finger on the card** (`[P]` 2026-12-27, §5) only takes an outcome away: nothing under it is pressed, swiped or focused, and a wait's card stays with nothing under it reached. The box is clickable so that `router::PressedObject` finds it; it is no stop and has no action. `OnPress` then calls `lv_indev_wait_release`, so LVGL forgets the contact until the finger lifts, the card gone or not (`TestTapOnCard`, `TestTapOnToast` `[HOST]`).
- **The press** is seen through `router::SetPressObserver`, a hook on the router's two read hooks that runs at a button's down edge (the first press with no ring, which only shows it, included) and a finger's landing, before LVGL acts. The router decides nothing by it; the Toast removes an outcome in the same pass, then tells the screen through `SetToastGone`. OK presses at its release, so the observer hears OK then; its key-down and key-up come through `router::SetOkKeyObserver`, which the shell feeds from `lvgl_display::SetOkKeyHook` as the keypad's read takes each from the queue (`app_shell.cpp`).
- **Kinds, marks and sound:** each mark is cut by `make_marks.py` from the person's PNGs in `marks/source/` (DESIGN → Exceptions → The toast's marks; `[P]` 2026-12-25). The sound plays as the words are drawn (`lvgl_display::PlayCue`), but for a caller's `sound_delay_ms`: Record's discard at a stop (DESIGN → Motion → Sound). A caller may name the sound in place of the kind's (`ToastSound` on `ShowToast`).

| `ToastKind` | Mark | Sound | Told by |
| --- | --- | --- | --- |
| `kWait` | info | none | every wait |
| `kDone` | task | `sound.success` | every success; "Marked complete" names `sound.complete` in its place (`todos.cpp`, §5) |
| `kError` | warning | `sound.error` | every failure |
| `kInfo` | info | `sound.success` | "Disconnected from …", "Forgot …" (`wifi.cpp`), "Recording discarded" (`record.cpp`), "Gemini key deleted" (`settings.cpp`) |

- **Against the status line:** `MakeStatusLine` is unchanged; the screens that use the band keep it, and a screen uses one or the other (DESIGN → Components → The kit → Toast).
- **Words** are the string table's; the table's header records the life rules, US spelling and curly apostrophes.

### Differences from the approved previews

**The 26 px scale (§5) changes sizes, never roles or tokens:** each difference below keeps its role and token.

- **The toast is 64, 96 and 128 high, not 64 and 80,** at `caption`'s 32 px line (the draft's 20 px had 24); it takes about 23 characters a line, not 31, and its words are 372 wide as drawn. "Summarizing your to-dos…" and the three-failure sentences take two lines; "Couldn’t summarize: Gemini’s at its limit. Try later." takes three, 128 px, and nothing is cut. The 60-character rule is closed (`[P]` 2026-12-06): the person allows three lines rather than shortening the approved strings. Measured on the host (`summary_lvgl_test.cpp`, 33 approved toast strings), the longest take three lines: the three Gemini-limit sentences, the four no-SD-card lines, "No speech heard, so it wasn’t kept. Speak closer.", "Couldn’t save the recording. Check the SD card." and the two cause lines Summary shows as toasts. None takes four.
- **The view holds nine lines a page, not twelve,** and stands 16 px over Summarize as approved. The view starts at y 220 and the button at 640, so the approved 16 px over the button leaves 404. That holds nine whole 40 px lines with the view's 16 px inside (376), not ten (416). The 28 px left over sit inside the view under the last line, blank, and its ring reaches them (`[P]` 2026-12-06; `TextViewSpec::spare_below`, a strip of the page's background keeps the next line out of them). A page is 26 characters a line, not 34.
- **The empty line takes two lines** where the draw has one, and the star's 56 px ink stands in a 64 px art box.
- **The segment says "To-dos"** and the title "Summaries", as the approved word table gives them, where the approved draw reads "Todos" and "Summarize".

### Not drawn by the approved draft

- **The press observer** in the router (`SetPressObserver`) and the `kStarEmpty` glyph are new to the kit; the toast needs the first, the empty view the second. The router's lift observer (`SetLiftObserver`) is new too: Settings tells the Gemini key's held news at a finger's lift with it (§19, When the key's held news is told).
- **Open items** the build raised are in §7: the no-card request and the empty line's wrap. A summary showing with no Wi-Fi or Gemini, and the Gemini-limit sentence, are the person's rulings of 2026-12-06 (above).

---

## 10. How Vibe check is built

**Vibe check is a routed screen on the Sticky's template, built from Vibe check mock 8 over the live model, at the 26 px type scale (§5).** Mock 8 is approved as `vibe_mock8.png` and kept as the recovered preview `vibe_mock8.jpg`; mock 6 draws the toast, the empty panel and the rings on Delete and Follow up. Its words are `vibe_strings1.md`, approved. Every state is drawn on the host from the real code, partial and full (`tests/host/vibe_lvgl_test.cpp`; frames in `build/host/vibe/`). Only the previews survive, so the built frames are judged beside those previews. The diff is the previews' blur, the scale and the placeholder words, never a claim of 0 px.

### The screen

- **`vibe.cpp`** is the status bar, the title "Vibe check" in `headline` (y 60), the panel and the global footer. Its route is `vibe-check`, registered with `followups` and `summary`; Home's third row opens it. Its data is `folloup::Ideas()` and `Status()` and nothing else.
- **The panel** is `card::MakeSurface` (`card.cpp`), the surface the Sticky is built on, shared so the two cannot drift: white, `rounded.2xl`, the light-dither edge 2 px, `OVERFLOW_VISIBLE` with an inner container. The Sticky adds its elevation 3 offset and its touch catcher; Vibe check adds neither, so it is flat (`[P]` 2026-11-30). It stands at (16, 132), 448 by 572, ending at the footer's top, y 704. The Sticky is built on the same card, and `sticky_lvgl_test` (89 checks) holds its frames.
- **Inside**, from the top: the date `caption-strong` at (36, 152) and the counter `caption`, right-aligned at the 20 px inset: the number of ideas left (§5). The record line stands at y 196 (`step-gap` 12 under the date's line): the transcript or audio glyph, time, a dot, duration and the tag "Idea" at the right. The words' box is at y 240, 408 by 360, then 20 px of `card-inset`. The foot is at y 620, 64 high, with 20 px to the card's foot.
- **The words** are `MakeTextView` at `title`, 408 wide: nine whole lines of 36 px, `sm` 8 inside (340) and 20 spare under the last line, so the view ends `card-inset` over the foot and its ring reaches the foot's gap. A page is nine lines and the last line of one is the first of the next, the lane 4 px inside the right edge. The long idea (V3) runs two pages, and the last page begins on a whole line (`TestPages`).
- **The record line's times** have no leading zero, so the dot and the length move 16 px between "9:15 AM" and "10:42 AM".
  - The line and its 26 px digits read right on a V2.0, as the lists' record lines do.
- **The date** is the draft's role at 26 px bold, `caption-strong`.
- **The words that say there is no transcript** — "No transcript" and "Transcribing…" — are the lighter `body`, 30 px regular, where the transcript is `title`, 30 px semibold (`SetTextViewRole`, `ui::SetLabelRole`). The approved draw sets its "Audio only note" lighter than the transcript at the same size, and `body` is the role a weight under `title`. It stands on `body`'s 40 px line, not `title`'s 36, so the few lines it takes (at most five) keep to the one page.

### The foot

- **Delete** stands alone at the left (x 36), tonal, in a group of its own; **Refresh**, **Follow up** and **Transcribe** stand at the right, `step-gap` 12 apart (rings 4 px clear). With a transcript: Refresh (x 304, tonal) and Follow up (x 380, the black action). With an audio-only idea: Refresh (x 228), Follow up (x 304, tonal) and Transcribe (x 380, the black action, last). The gap above the foot's buttons is the card's side and bottom padding, 20.
- **The buttons** are `widgets::MakeIconButton` with four new `IconAction`s (`kDelete`, `kRefresh`, `kFollowUp`, `kTranscribe`): the bin is new (`glyph_delete`, 30 × 34) and the rest are the kit's refresh, check and star (DESIGN → Exceptions → The icon button). Their names are the glyphs alone; the toasts and the dialog say what happened.
- **The walk** is the words, Delete, Refresh, Follow up, Transcribe (audio-only only, and only while it is enabled), then the footer's five, wrapping. The hidden button and the disabled one are out of the group, and the ring moves as the foot changes. It opens on Refresh, on Transcribe for an audio-only idea, on Follow up beside it while Transcribe is disabled, and on the footer's first tile when nothing is left (`[R]` 2026-12-06, §5).

### When Transcribe cannot run

- **Transcribe is disabled** in the kit's disabled face while a transcription runs, this screen's or another owner's, and with no Wi-Fi or no Gemini (`CauseOf`: Wi-Fi first, as Summary's causes run). While this screen's own request runs, its linked reason (`LinkDisabledReason`) is the toast showing: the wait's, or a Delete or Follow up outcome that replaces it. Otherwise it is the cause, "To transcribe it, connect to Wi-Fi." or "To transcribe it, add Gemini’s key on the FolloUp setup page." (`vibe_strings1.md` §2), or, for another owner's request, Details' busy line in the next bullet.
- **Another owner's request** — Notes', To-dos' or Details' own, a save's among them — holds Transcribe back, since one transcription runs at a time (`[P]` 2026-12-29, §5). With no cause above it, the line under "No transcript" is Details' own, "Another recording is being transcribed. Try again when it’s done." (§13), broken before "it’s done." so it stands on four lines of `body` (`LineOf`).
- **The idea on show being transcribed elsewhere** makes the box say "Transcribing…", which is the linked reason, with no line under it.
- **Vibe check adds no toast and no sound** for another owner's request. It knows of it from the request that runs (`IdeasData.other_busy`), never from a row's "Transcribing…" mark.
- **It is drawn again when such a request starts or ends.** A save's start draws it in the save's own frame, before the save's toast is told, so that toast takes the ring that leaves Transcribe (`record.cpp`, `RefreshLists`; `live_model.cpp`, `LandOnScreens`). A redraw leaves a long idea on the page being read.
- **The approved draft** is `vibe_busy_mock2.png`, kept outside the repo. The side-by-side sheet showed the host frames at 0 px against it; the frames are drawn by `tests/host/vibe_lvgl_test.cpp`, `TestOtherBusy` to `TestOtherEndKeepsPage` `[HOST]`.
- **The cause** is a label of its own (`s.reason`), not a second line of the words: the same `body` type and width, standing half of `body`'s 40 px line, 20 px, under the "No transcript" line (`[P]` 2026-12-06, §5). It shows when Transcribe is disabled for Wi-Fi, Gemini or another recording's request. The words box holds "No transcript" alone.
- **The wait comes back.** An outcome that replaced the wait goes at the next press or after its 5 s. If the transcription still runs, `OnToastGone` shows "Transcribing…" again; the toast calls it when an outcome goes (`widgets::SetToastGone`). A busy Transcribe has a toast on screen as its reason throughout: the outcome until it goes, then the wait (`[P]` 2026-12-06, §5). A request that ended meanwhile leaves no wait to show.
- **The focus never rests on Transcribe.** A press that starts a request moves it to Follow up beside it; when the request ends, if the person has not moved it nor opened it for editing, it goes back to Transcribe. A Transcribe disabled for a cause, another owner's request among them, gets no focus when the cause clears (`ShowTranscribe`, which is `SetButtonOff` in `request_button.cpp`, shared with Summary's Summarize; §9). The model refuses to start with no Wi-Fi or Gemini and while one runs (`StartTranscribe`).

### The actions

- **Delete** opens the dialog "Delete this idea?" / "The recording goes for good." on Cancel, carrying the id of the idea it asks about. Delete takes that idea by id, whichever is on show when the answer comes, as the earlier firmware removes by id. The next one stands in its place and the toast says "Idea deleted". With none left the empty panel stands, the toast at its foot. A refusal says "Couldn’t delete the idea. Try again." (the idea stays) or, with no card, the no-SD-card sentence.
- **Refresh** puts another idea in the panel, one of the rest and never the one showing; with one idea it does nothing and stays enabled, as the earlier firmware's did (§7).
- **Follow up** flags the idea with the pin and keeps its kind (`[P]` 2026-11-30: only "Make it a to-do" changes a kind, and it is not on this draft). The toast says "Added to follow-ups", and the idea leaves the deck; another stands in its place. A refusal is "Couldn’t add it to follow-ups. Try again." or the no-SD-card sentence.
- **Transcribe** (an audio-only idea) starts a request, and the model's `told` count keeps news told once, as Summary's does (§9). The wait toast "Transcribing…" shows while it runs, then "Transcript saved" (the idea shows its words and the foot becomes the transcript's), "Couldn’t transcribe. Try again." or the Gemini-limit sentence, which takes three lines. An outcome that lands while the screen is away is told once, when it is next built; a screen built again shows it quietly.
- **The toasts** are the kit's (§9): 448 wide, 64, 96 or 128 high, the foot on the card's inner foot at y 684, `lg` over a line 4 px under the card, covering the foot's buttons. While a toast covers the focused control, the toast takes its ring off it (§9) and the focus stays. The next press takes an outcome away and shows the ring again; that press moves nothing and presses nothing (`[P]` 2026-12-06, §5). An outcome left alone leaves after its 5 s with the ring back by itself, and the next press then acts. A Transcribe the focus came back to under a failure's toast is ringed the same way, after the buttons (§9, The ring under it). A wait stays through the press, the ring showing on the focused control again over it. The ten approved strings take at most three lines and none is cut `[HOST]`.
- **The empty panel** keeps the whole panel (`[P]` 2026-11-30). It holds the bulb at a 64 px art box (`kIdeaEmpty`, 38 × 56, DESIGN → Exceptions → Vibe check's empty bulb), then `step-gap` 12 and one `caption-loose` line, centred in the panel. The line is "No ideas to check", or "No SD card" with no card (`words::kNoCard`).

### The data the model holds

**Vibe check reads `Ideas()` and `Status()` and nothing else.**

- **Its data** is `IdeasData` → `IdeaItem` (`recording_id`, `date`, `time`, `duration`, `words_state` — transcript, pending or none — and `words`) in `model.h`, with `card`, `count`, `shown`, `wifi`, `gemini`, the `transcribe` request and `other_busy`, another owner's request running. Durations are 1 to 10 s (§5). The deck, Wi-Fi and Gemini are the live ones through `LiveIdeas` and `LiveTranscribe`; the request's phase, generation and told flag are the model's own (§4).
- **The writes** `DeleteIdea`, `FollowUpIdea`, `ShowAnotherIdea`, `StartTranscribe` and `FinishTranscribe` return what the model decided (`kDone`, `kFailed`, `kNoCard`) and show in the live list. Follow up flags the recording in the live lists as well (§19, Vibe check's deck).
- **The live model gives** the recordings of the Idea kind, the next idea's pick with its words whole from the card (§19, Whole words), and the transcription service's pending, failed and limit states; Home's badge for Vibe check counts the same recordings.

### Differences from the approved draw

**The 26 px scale changes sizes, never roles or tokens:** each difference below keeps its role and token, measured on the host.

- **Nine whole lines a page, not ten.** The date and counter stand on a 32 px line, not 24, so the words' box starts at y 240. A 36 px `title` line leaves nine whole lines in 360 with `sm` round them and 20 spare, ending `card-inset` over the foot.
- **The toast is the kit's**, 448 wide at x 16 and covering the card's edge, not the draw's 408-wide bar inside the card; the longest strings take three lines, 128 px.
- **The date, counter and record line are 26 px.** The record line's duration reads "4 s" where the draw has "4m" and "12s" (a recording is 1 to 10 s, §5). The draw's placeholders "Mon Jan 3", "04:20 PM" and "Audio only note" read "Today", "4:20 PM" and "No transcript", as the approved words give them.
- **The empty panel has one line,** not two (§5).
- **The no-transcript words are `body`, 30 px regular on a 40 px line,** where the draw's lighter "Audio only note" shares the transcript's size and line; the weight is the draw's, the line 4 px taller than `title`'s 36.

### Not drawn by the approved draft

- A disabled Transcribe with its reason (a transcription running, no Wi-Fi, no Gemini), the cause under "No transcript" and "No transcript" in the lighter `body`, the ring off under a toast, and a finger-held frame of each foot button (§7). The first four are built from the approved words' build notes and the person's rulings (§5).
- **New to the kit:** the four `IconAction`s, the glyphs `kDelete` and `kIdeaEmpty`, and `card.cpp`, shared with the Sticky; each is registered in DESIGN (Components → Vibe check, Exceptions → Vibe check's empty bulb).

---

## 11. How Notes is built

**Notes is a routed screen on Follow-ups' timeline, built from Notes mock 1 as approved over the live model, at the 26 px type scale (§5).** Its words are `notes_todos_strings1.md`'s Notes column, approved. Both files are kept outside the repo, with the person's approvals in the harness's record, and §5 holds every rule the build takes from them. Only the mock's preview survives (`notes_mock1.png`, about 220 px a panel), so the built frames are judged beside panels cut from it and scaled. The diff is the preview's blur, the scale and the words. Every state is drawn on the host from the real code, partial and full (`tests/host/notes_lvgl_test.cpp`; frames in `build/host/notes/`).

### The screen

- **`notes.cpp`** is the status bar, the title "Notes" in `headline`, the timeline's window, the counter and the global footer. Its route is `notes`, registered with the others; Home's fourth row opens it. Its data is `folloup::Notes()` and `Status()` and nothing else.
- **`timeline_page.cpp`** holds what Follow-ups, Notes and To-dos share (§12): the window `lg` under the title with the empty page in its place, the model's days into the timeline, where a recording stands across every day, and the Delete dialog. Follow-ups calls it too, and its 12 frames are unchanged.
- **The rows** are `widgets::Timeline` with `TimelineConfig::no_checkbox`. The record line and the words stand at the row's `sm` 8 inset where the box stood, so the line is 32 px wider: the box's 24 and the `sm` 8 beside it. The transcript glyph's ink stands on the words' edge, 8 px in, as the draw has it; a row with no box sets the glyph at the line's left, not centred in its 32 px box. A row that is a follow-up shows the pin before its tag (`FollowupItem::pinned`, which Follow-ups ignores).
- **The counter** reads "1 of 11" as the screen opens, from the timeline. **The walk** is every note across every day, then the footer's five tiles; the screen opens on its first note with no ring.
- **The empty page** is the bulb at a 64 px art box (`kIdeaEmpty`) and "No notes yet", or "No SD card" with the mic slashed (§5).
- **On return from Details** `OnEnter` calls `ReturnedTo`, which arms the screen's toast callback again and lets the page tell its request once more; the screen then applies its rows, so a transcript made on Details shows in its row and a running wait shows again (`[P]`, §5). An outcome Details told is told, and the list says nothing more.

### The actions

- **OK or a tap** opens the actions sheet, titled "Today, 9:15 AM": Open, Follow up (Remove follow-up on a follow-up), Make it a to-do, Delete, and Cancel.
  - Open pushes `details` with the recording's id (§13).
  - Follow up and Remove follow-up set and clear the pin in place. The note keeps its kind, its place and its count.
  - Make it a to-do takes the note out of Notes, and the focus lands on the recording that took its place.
  - Delete opens the dialog "Delete this note?" on Cancel. Accepted, the note goes, and its day too when it held only that note.
- **The toasts** are the kit's (§9), shown through `ShowNews`: a done in the words of `notes_todos_strings1.md` §6, a refusal as the error for "no reason the logic knows" or, with the card gone, as the no-SD-card sentence. A refusal changes nothing.
  - The foot stands `lg` 24 over the footer's tiles, y 696, so a one-line toast stands at y 632.
  - A toast of three lines reaches page 1's last note. Its ring is then off and the focus stays. After an outcome's 5 s the ring returns by itself and the next press acts; a press before then shows the ring and presses nothing (`[R]`, §5).
- **The transcription** of an audio-only note is the logic's request, not an action here. A failed one has no retry on Notes: the sheet has no Transcribe action, as the approved draw shows, so a retry belongs to the ported logic (§5). The wait toast "Transcribing…" shows while it runs, the note's line says the same, and an outcome replaces it once ("Transcript saved", an error, Gemini's limit). A screen built again shows it quietly, and an outcome that replaced the wait goes at the next press or after its 5 s, and the wait returns (`[R]`).

### The data the model holds

**Notes reads `Notes()` and `Status()` and nothing else.**

| Data | Holds |
| --- | --- |
| `NotesData` → `FollowupsData` → `FollowupDay` → `FollowupItem` | the list as Follow-ups' (days newest first; `pinned` is Notes' own), and a `TranscribeRequest` |

- **The list is `LiveNotes`' and the request is the model's own** (§4); a transcription lands its outcome as a success, a failure or Gemini's limit.
- **An outcome nobody has seen is held, never replaced** (§5, 2026-12-29). When Details or a save starts a newer request on the list, `StartListRequest` holds the untold outcome, with its own copy of the id. `Notes()` gives the oldest held outcome as the request until `MarkNotesTold` takes it, and then the list's own. The held outcomes are a `std::list`, which allocates nothing while empty. Four at most are held, and past that the oldest goes. To-dos holds its own the same way.
- **The list's news waits for a toast to go.** The newer request keeps the generation the list will have seen, so its wait shows when the outcome's toast goes (`TellAfterToast`). While a toast that leaves by itself stands on a list on top (an outcome's, a write's or a save's: `ToastStands`), a newer outcome stays untold at a redraw and is told when that toast goes. It stays untold under a save's wait too, while the save runs: as it lands, "Recording saved" or the save's failure comes first and the outcome once that toast goes, and a save that starts a transcription tells the outcome over its wait, then its own "Transcribing…". A redraw and the tell timer wait for the same toasts (`ToastToWaitFor`). Under an overlay it stays untold too, and the overlay's close tells it (`TellAfterOverlay`), so a save landing under a row's sheet never covers it with its own wait. Record's news of a save waits only for an outcome's toast (`OutcomeStands`; `TellRequest`, `notes::OutcomeStanding`). Record's own news marks only its own request told (`MarkRecordTold`).
- **An outcome told after a press waits for the press to end.** A press that takes a toast away is seen before the screen acts on it, so the next outcome is told once LVGL reads no key or finger down. The page's one `lv_timer` (`TellOutcomeLater`) waits at LVGL's read period, so the input is read between its runs. It also waits while the unlock sound plays (`lock_screen::UnlockSounding`), because the outcome's cue would cut that sound off. A list the press left or covered keeps the outcome untold, and tells it when next shown.
- **An overlay's pick, a write and a save tell their news first.** A sheet closes before its pick acts, and a write draws the rows before its toast. A save that starts no transcription does the same before "Recording saved". So each draws the rows with the news held (`hold_news`). A closed overlay then waits on the same timer (`TellAfterOverlay`), and a write's toast tells it when it goes. The outcome is told after the pick's toast goes, once a cancelled sheet has closed, or when the list is shown again after a screen the pick opened. It waits for a toast that leaves by itself and for a save's wait. It replaces any other wait, its own request's among them, because no press takes a wait away and no gone call follows one.
- **The host tests** are in `tests/host/details_lvgl_test.cpp`, one for each case:

  | Case | Test |
  | --- | --- |
  | Details' start | `TestHeldOutcomeToldFirst` |
  | A save's | `TestSaveHoldsOutcome`, `TestSaveLandsUnderHeldToast` |
  | A save with no transcription, and a listing's redraw under its wait | `TestSavedOverHeldOutcome` |
  | A write's toast | `TestOutcomeWaitsForWriteToast` |
  | An ended wait under a sheet | `TestEndedWaitGivesWay` |
  | A save landing under a sheet | `TestSaveUnderSheetKeepsOutcome` |
  | The unlock sound | `TestUnlockBeforeHeldOutcome` |
  | A redraw | `TestNewerWaitsForHeldToast` |
  | To-dos | `TestTodosHeldOutcome` |
  | The press | `TestPressLeavesNews` |
  | A finger held down | `TestFingerDownDefersNews` |
  | A sheet's pick | `TestSheetPickBeforeNews` |
  | A cancelled sheet, on Notes and To-dos | `TestCancelledSheetTells` |
- **The writes** `SetNoteFollowUp`, `DeleteNote` and `MakeNoteATodo` answer `kDone`, `kFailed` or `kNoCard` and go to the card through `LiveNotes`; the live lists change in place, so a pinned or moved note shows in the others (§19, the lists).
- **Follow-ups, Notes and To-dos share one `FollowupsData` shape**, so they cannot drift (§12).
- **The live model gives** the recordings of the kinds Note and Idea, newest first, each with its follow-up flag, the transcript state and the transcription's states, and the card's presence; Home's Notes badge counts the same recordings.

### Differences from the approved draw

**The 26 px scale changes sizes, never roles or tokens:** each difference below keeps its role and token, measured on the host.

- **Four rows a page, not five.** A row is 81 px at 26 px type, so page 1 holds three of Today's and one of Sat 28 Nov, and the days break differently from the draw. Three pages, as the draw has.
- **The counter reads "1 of 11",** not "1/11 Notes", as the approved words give it.
- **The record line reads "9:30 AM · 2 s",** with no leading zero and a length of 1 to 10 s (§5), where the draw has "09:30 AM · 2m" and "45s". Words are cut to one line of 22 characters or so, not 32.
- **The words are the approved table's,** where the draw's placeholders differ:
  - Open for "View details", and Make it a to-do for "Turn into a to-do";
  - "The recording goes for good." for "Its recording and words go too.";
  - "Transcribing…" for "Transcribing note", and "No transcript" for "Audio only note";
  - "No notes yet" for "No notes available".
- **The mic is plain,** not slashed, while the card is in (§5).
- **The toast is the kit's,** 448 wide at x 16, its foot over the footer's tiles, not a bar the width of the rows in the counter's place; it covers the counter.
- **The draw's "Close" row and its old sheet** are not built; the sheet's foot is Cancel alone.

### Not drawn by the approved draft

- No SD card, one note left, long words, audio-only notes first, the widest header line, another year's day.
- The Follow up, Remove follow-up and Make it a to-do toasts; each refusal's toast, the three-line ones included.
- The transcription's outcomes, and the wait coming back.
- A toast covering the focused note, its ring off.
- **New to the kit:** `TimelineConfig::no_checkbox`; Notes reuses `kIdeaEmpty` and the Toast. Each is registered in DESIGN (Components → Notes, Timeline).

---

## 12. How To-dos is built

**To-dos is a routed screen on Follow-ups' timeline, built from To-dos mock 2 over the live model, at the 26 px type scale (§5).** Mock 2 is mock 1 with the done check cut to 16 × 12 inside the 24 px box; the person approved both. The words are `notes_todos_strings1.md`'s To-dos column with the person's ruling of 2026-12-06 (§5). Both files are kept outside the repo, with the approvals in the harness's record. Only the previews survive, so the built frames are judged beside panels cut from them and scaled. Every state is drawn on the host from the real code, partial and full (`tests/host/todos_lvgl_test.cpp`; frames in `build/host/todos/`).

### The screen

- **`todos.cpp`** is the status bar, the title "To-dos" in `headline`, the timeline's window, the counter and the global footer. Its route is `todos`, registered with the others; Home's fifth row opens it. Its data is `folloup::Todos()` and `Status()` and nothing else.
- **`timeline_page.cpp`** is the one Follow-ups and Notes use. To-dos calls it with the box, as Follow-ups does, and with the pin where a to-do is a follow-up. The box needs no kit change: `MakeCheckMark` draws the 16 × 12 check, 4 px clear left and right and 6 above and below.
- **The rows** are `widgets::Timeline`: the box, the record line, one line of words. A done to-do is ticked, keeps its place, is never greyed and has its transcript struck through (§5). The tag reads "To-do" on every row. The 16 × 12 done check reads right on a V2.0.
- **The counter** reads the focused to-do's place among all of them, "1 of 9" as the screen opens; it does not count done to-dos. **The walk** is every to-do across every day, then the footer's five tiles; the screen opens on its first to-do with no ring.
- **The empty page** is the task mark at a 64 px art box (`kTaskEmpty`, 59 × 50) and "No to-dos yet", or "No SD card" with the mic slashed (§5).
- **On return from Details** To-dos does as Notes does (§11): `OnEnter` calls `ReturnedTo` and applies its rows.

### The actions

- **OK or a tap** opens the actions sheet, titled "Today, 9:15 AM": Open, Follow up (Remove follow-up on a follow-up), Mark complete (Mark incomplete on a done to-do), Delete, and Cancel.
  - Open pushes `details` with the recording's id (§13).
  - Follow up and Remove follow-up set and clear the pin. The to-do keeps its kind, its place and its done state.
  - Mark complete and Mark incomplete mark the to-do done or open. The box ticks and the words' line shows in place, the same row object, with nothing else moving. Follow-ups shows the same state (§5).
  - "Marked complete" sounds `sound.complete`, and "Marked incomplete" `sound.success` (§5).
  - A write on a to-do gone from the model while its sheet is open is refused in the picked option's own error words, as on Notes; the card is in, so the no-card sentence would be untrue (`[R]`).
  - Delete opens the dialog "Delete this to-do?" on Cancel. Accepted, the to-do goes, its day too when it held only that to-do, and the focus lands on the to-do that took its place.
- **The toasts and the transcription** are Notes' (§11): the kit's Toast through `ShowNews`, where it stands, the ring off a covered to-do, and an audio-only to-do's transcription as the logic's request. A done is told in the words below. A refusal is the error for "no reason the logic knows", or with the card gone the no-SD-card sentence, and changes nothing.

| Source | Words |
| --- | --- |
| The table | "To-dos"; "No to-dos yet" (second line left out, §5); "Open"; "Follow up"; "Remove follow-up"; "Delete"; "Delete this to-do?"; "The recording goes for good."; "To-do deleted"; "Couldn’t delete the to-do. Try again."; "Added to follow-ups"; "Removed from follow-ups"; "Couldn’t add it to follow-ups. Try again."; "Couldn’t remove it from follow-ups. Try again."; "Couldn’t delete: no SD card. Insert one and try again."; "Couldn’t add it: no SD card. Insert one and try again."; "No SD card, so nothing changed. Insert one and try again." for Remove follow-up; the transcription's words |
| The ruling of 2026-12-06 | "Mark complete"; "Mark incomplete"; "Marked complete"; "Marked incomplete" |
| Derived, by the table's pattern | "Couldn’t mark complete. Try again."; "Couldn’t mark incomplete. Try again."; "No SD card, so nothing changed. Insert one and try again." for both, since the pattern's own sentence runs 61 and 63 characters |

### The data the model holds

**To-dos reads `Todos()` and `Status()` and nothing else.**

| Data | Holds |
| --- | --- |
| `TodosData` → `FollowupsData` → `FollowupDay` → `FollowupItem` | the list as Follow-ups' (days newest first; `pinned` is the follow-up flag and `checked` whether the to-do is done), and a `TranscribeRequest` |

- **The list is `LiveTodos`' and the request is the model's own** (§4); a transcription lands its outcome as a success, a failure or Gemini's limit.
- **The writes** `SetTodoFollowUp`, `SetTodoCompleted` and `DeleteTodo` answer `kDone`, `kFailed` or `kNoCard` and go to the card through `LiveTodos`; the live lists change in place (§19, the lists).
- **Follow-ups, Notes and To-dos share one `FollowupsData` shape**, so the three cannot drift.
- **The live model gives** the recordings of the kind To-do, newest first, each with `follow_up` and whether it is done, the transcript state and the transcription's states, and the card's presence. Home's To-dos badge and tracker count the same recordings.

### Differences from the approved draw

**The 26 px scale changes sizes, never roles or tokens:** each difference below keeps its role and token, measured on the host.

- **Four rows a page, not five.** A row is 81 px at 26 px type, so page 1 holds Today's three and the first of Sat 28 Nov, page 2 the rest of that day headed again with "continued" and the first of Thu 26 Nov, and page 3 the last. Three pages, where the draw has two.
- **The counter reads "1 of 9",** not "1/9 To-dos", as the approved words give it.
- **The record line reads "9:15 AM · 8 s",** with no leading zero and a length of 1 to 10 s (§5), where the draw has "09:15 AM · 3m". Words are cut to one line of 22 characters or so, and the box takes 32 px of the line, so some are cut sooner than the draw's.
- **The words are the table's** where the draw's placeholders differ, as on Notes (§11):
  - Open for "View details";
  - "Mark complete" and "Mark incomplete" for "Complete" and "Mark incomplete" (the ruling);
  - "The recording goes for good." for "Its recording and words go too.";
  - "Marked complete" for "To-do done";
  - "Transcribing…" for "Transcribing to-do", and "No transcript" for "Audio only to-do";
  - "No to-dos yet" for "No to-dos available";
  - the sheet's title "Today, 9:15 AM" for "To-do".
- **The mic and the toast are as on Notes** (§11): the mic plain while the card is in, and the kit's toast covering the counter.
- **The shared controls match the other lists to 0 px:** the status bar, the footer and the sheet's foot lie on Follow-ups' and Notes' frames with no pixel apart (the UI review, 2026-12-06).
- **The draw's "Close" row and its old sheet** are not built; the sheet's foot is Cancel alone. The empty page's second line is left out (§5).

### Not drawn by the approved draft

- No SD card, one to-do left, long words, audio-only to-dos first, the widest header line, a done follow-up, another year's day, the last page.
- The Follow up, Remove follow-up and Mark incomplete toasts; each refusal's toast, the three-line ones included.
- The transcription's outcomes, and the wait coming back.
- A toast covering the focused to-do, its ring off.
- **New to the kit:** the glyph `kTaskEmpty` and its cut `glyph_task_empty` in `make_marks.py`; the done check, `TimelineConfig` and the Toast are the kit's already. Registered in DESIGN (Components → To-dos, Exceptions → To-dos' empty task mark).

---

## 13. How Details is built

**Details is a routed screen with no card, built from Details mock 3 (mock 2 without the card, the date as the title) over the live model, at the 26 px type scale (§5).** Its words are `settings_record_details_strings1.md` §3 with `settings_record_details_strings2.md` over it, and the person's rulings of 2026-12-06 stand in it (§5). Those files are kept outside the repo, with the approvals in the harness's record. Every state is drawn on the host from the real code, partial and full (`tests/host/details_lvgl_test.cpp`; frames in `build/host/details/`).

### The screen

- **`details.cpp`** is the status bar, the title, the header line, the words or the empty block, the foot and the global footer. Its route is `details`, registered with the others, and it takes a recording's id. Open on Follow-ups, Notes and To-dos pushes it; the route builds nothing for an id the model does not hold. Its data is `folloup::Details()` and `Status()` and nothing else.
- **The column** is Home's `md` 16 side margin, 448 wide. From the top, the title stands `md` under the status bar (y 60, `headline`, 48 px) and the header line `md` under it (y 124, 32 px).
  The words stand `step-gap` 12 under the line (y 168), 448 tall. Back stands `lg` 24 under the words (y 640), on the footer's room.
- **The title** is the recording's day in the day-header form, "Today", "Yesterday", "Sat 28 Nov", "Wed 26 Nov 2025", and "Details" with no date.
- **The header line** is the kit's record line: the glyph (transcript or audio only), the time, a dot, the length, the pin for a follow-up, and the recording's kind, Note, To-do or Idea, as the black tag at the right end, flush with the column. The pin stands `xs` before the tag. With no time the line reads "Time not set".
- **The words** are the kit's text view in reading mode, in the `title` role: no outline and no card, twelve whole lines a page, `sm` 8 inside, the lane inside the ring. Reading mode is the kit's and the Sticky's. The ring is the only line round the words.
- **Audio only** puts the empty block in the words' place: the star at 56 px over "No transcript yet" in `caption`, the pair centred in the box, `step-gap` between them. Back and Transcribe stand beside each other, 216 wide each, `md` 16 apart; Back is the outline and Transcribe the black action, last.
- **The walk** is the words, Back, Back beside Transcribe, Transcribe, and the five tiles. Two of the three foot controls are always hidden, and the walk skips them. A transcript opens on the words with no ring; audio only opens on Transcribe, or on Back while Transcribe is disabled.

### The request and its news

- **The request is the recording's, not the screen's.** A recording opened from Notes or To-dos shares that list's request, so a transcription that runs survives Back and a new Open, an outcome is told once whichever screen is built first, and the list shows the recording transcribing and then transcribed. Follow-ups has no request, so its recordings have Details' own, which an Open keeps. Live, the list says it is the source: Notes and To-dos call `OpenDetailsFrom` before they push `details`, and the next Open takes it once, so any other push has Details' own. An Open on a recording whose transcription already runs under another owner — a save's, Vibe check's, a list's — follows that request: the wait shows and Transcribe is disabled. An Open of another recording shows no told outcome. Gemini's readiness changing redraws Details and Vibe check, since Transcribe and its reason follow it.
- **Transcribe** starts that request, through `StartDetailsTranscription`, one at a time. The wait is the kit's Toast, "Transcribing…", over the foot, its own foot on Back's, shown through `TellTranscription`; the outcome replaces it, "Transcript saved" or an error, told once for each request. A saved transcript fills the page in place: the words, the glyph and Back alone. The focus moves to the words, ringed, when it was on the words, Back or Transcribe, and stays on a footer tile the person had moved to (`[P]`, §5). A failure leaves Transcribe enabled again with the focus on it.
- **Details tells the recording on show.** A wait or an outcome shows only when the request is for that recording. One request runs at a time across Notes, To-dos, Vibe check and Details' own, so while another recording's runs, under any owner, Transcribe is disabled and the empty block reads "Another recording is being transcribed. Try again when it’s done.", its linked reason, with no toast; when that request ends Transcribe is enabled and Details says nothing. The line takes three lines of `caption` (`details_lvgl_test.cpp`, `TestOneRequestAcrossOwners`).
- **While the request runs**, Transcribe is disabled in the kit's disabled face, the toast its linked reason; the focus waits on Back, and the ring is off it while the toast covers it. A press that takes an outcome away shows the ring again and presses nothing, as on Vibe check (§10); an outcome that leaves after its 5 s gives the ring back too, while the buttons are the input. Details owns the toast's gone callback while it is on top and clears it when it goes, so the list under it never tells its news on Details' screen. The callback shows the wait again if an outcome replaced it while the request still runs, which nothing in Details does today.
- **With Gemini not ready**, Transcribe is disabled and the empty block says why in table 2's line, linked as its reason, never a toast. The line stands where "No transcript yet" does, and the focus gets no way back to Transcribe when the cause clears.
- **Back** pops the router to the list that opened Details. The saved transcript is in the list the recording came from, and the list applies its rows when Details pops, so its row shows it at once. A request still running shows its wait on the list again, and an outcome Details told is not told twice (§8, §11, §12).
- **A list row that says "Transcribing…" while its request is over** starts a new request when Details opens it, and its wait is news. An outcome already told never shows the wait again. A list's outcome not yet told is held when the new request starts, and the list tells it first (§11).

| Source | Words |
| --- | --- |
| The table | "Details" for no date; "Time not set"; "No transcript yet"; "Back"; "Transcribe"; "Transcribing…"; "Transcript saved"; "Couldn’t transcribe. Try again."; "Couldn’t transcribe: Gemini’s at its limit. Try later." |
| Table 2 | "Transcribing needs Gemini. Check its key on the FolloUp setup page." |
| The ruling of 2026-12-06 | "Another recording is being transcribed. Try again when it’s done." (§5) |
| Derived | The time and the length in the record line's form, "4:20 PM · 4 s" (§5), where the table gives "4 min" |

### The data the model holds

**Details reads `Details()` and `Status()` and nothing else.**

| Data | Holds |
| --- | --- |
| `DetailsData`: `DetailsItem`, `gemini`, a `TranscribeRequest` and `other_busy` | the recording's id, day label, time, length, tag, words, whether it has a transcript and whether it is a follow-up; whether Gemini is ready; the request; whether a request for another recording runs |

- **Open** finds the recording by id in the live lists (`FindInLists`), so Details shows the row the person chose. A recording Details finds in a list gets its day label as the title, and a follow-up's pin where it came from Follow-ups. A recording still being transcribed that no list request holds starts Details' own. `OpenDetailsFrom` names the list the next Open is from (`DetailsFrom`), and `OwnerOf` says whose request the recording follows (§4).
- **The model's one `DetailsData` stands in PSRAM**, zero until an Open fills it, with `CopyLive` copying the live recording so a list read again under it changes nothing (§4).
- **The live model gives** the recording by its id, with its day, time, length, kind, follow-up flag, transcript — whole from the card, the list's when the card cannot give it (§19, Whole words) — and the transcription's states, and whether Gemini is ready. A list reads the recording again when it is shown, and when Details pops.

### Differences from the approved draw

**The 26 px scale changes sizes, never roles or tokens:** each difference below keeps its role and token, measured on the host.

- **The title is the day-header form,** "Today", where the draw has "Mon Jan 3"; table 2 asks for the form.
- **The header line reads "4:20 PM · 4 s",** with no leading zero and a length of 1 to 10 s (§5), where the draw has "04:20 PM·4m".
- **The empty line is the table's "No transcript yet",** with no full stop, and in `caption` at 26 px; the draw has "No transcript yet." in a smaller size. The star is 56 px of ink in its 64 px art box (DESIGN → Exceptions → Summary's empty star).
- **The no-Gemini line is table 2's,** three lines of `caption` in the empty block, where the draw has "Connect to Gemini to transcribe." on one.
- **The reading ring and the words lie on the draw to the pixel:** page 1 and the pinned idea's words are 0 px against the approved frames.
- **The mic is plain,** where the draw's frames slash it: the model's card is in (§5).
- **The ring on Back's panel** draws a thin outline round the words that the build does not: the ring is the only line round them, and it is on Back there.
- **The toast is the kit's,** 448 wide at x 16, its foot on Back's, covering the foot, 8 px lower than the lists' toasts, as the draw has it.

### Not drawn by the approved draft

- Another year's date with the widest tag and a pin; no date and no time; a transcription already running when Details opens, and Back and Open again while it runs.
- The last reading page; Gemini at its limit; Open from To-dos on an audio-only to-do.
- The ring off Back under a toast.
- Transcribe disabled while another recording is being transcribed, with its three-line reason (`details_side2_g_other_busy`).
- **New to the kit:** `MakeEmptyBlock` and `SetEmptyBlockWords` (`widgets/layout.h`), and `card::kLaneRoom` and `card::kLaneBeyond`, shared with Summary (§9). Registered in DESIGN (Components → Details).

---

## 14. How Record is built

**Record is an overlay with no route, built from Record mock 3 (mock 2 with the footer's mic in three states) over the live model, at the 26 px type scale (§5).** Its words are `settings_record_details_strings2.md` §3, approved. That file is kept outside the repo, with the approvals in the harness's record. Every state is drawn on the host from the real code, partial and full (`tests/host/record_lvgl_test.cpp`; frames in `build/host/record/`).

### The hold

- **A hold of OK is taken at 1 s** by the key watcher (`input.cpp`, `OkHold` in `key_rules.h`). `lvgl_display::SetOkHoldHandlers` carries two handlers to it, registered by `record::Install()` at `app_hooks::Phase::kReady`: the hold's start and its end. A release that LVGL first sees as a hold begins and ends the clip there, once.
- **Both handlers defer to LVGL's next pass** with `lv_async_call`, since they build and delete objects. `record::Begin()` and `record::End()` are what a pass runs, and what the tests and the bench call.
- **`Begin()` starts the clip** when the hold is taken: the mic becomes the tile, the start cue sounds and a standing outcome toast goes; a wait stays (`widgets::ToastWaiting`). A one-shot LVGL timer ends the clip 10 s after the hold began, as a release does; the release after it is ignored.
- **`Begin()` refuses a hold** by the rules of DESIGN → Focus and input and §5. It checks the router's overlay stack first, then `StartRecording()`; a refusal with a card in the slot plays `Cue::kError`, and one with no card is silent. With Settings' Mic off a hold that would start is told "Mic is off. Turn it on in Settings." (`RecordStart::kMicOff`, §20). The transcription it checks is any one: Notes', To-dos', Details' or Vibe check's, or the service's own (`TranscriptionRunning`).
- **`End()` opens the sheet, or discards the clip** when `OpenActionsSheet` returns false. For a hands-free recording it starts the sheet's clock too, which saves the clip as a Note after 5 s with no press (§20, The hands-free save sheet); a held recording's sheet has none. Any other close with no row runs the sheet's `cancelled` callback (`ActionsSheet::cancelled`), which discards the clip at once. It tells the news on the next LVGL pass, so the news stands on the screen that took the sheet's place. `Begin()` keeps a check for a clip left behind, and discards it before a new hold starts.
- **A clip's length** is the hold's, rounded up to a whole second and kept from 1 to 10 s (`record_rules.h`, `ClipSeconds`). The recorder's check says whether the clip is good, too short or with no speech, and a recorder that will not start is its own answer (`RecordStart::kFailed`).

### The mic, the sheet and the news

- **The mic has three looks and four names**, held by `footer.cpp` for every footer that stands, so the tile shows under any screen at once.
  - Ready: the plain mic, "Ready to record".
  - Recording: the black tile, "Recording".
  - No card: the slashed mic, "Can’t record: no SD card".
  - Mic off: the same slashed mic, "Can’t record: mic is off" (§20); with no card too, the no-card name stands.
  - The tile's values are DESIGN → Layout → Regions → Footer's. The names stand in the mic object and are never drawn.
- **On release the clip stops** and the stop cue sounds. The kit's select sheet "Save recording as" opens on Note over the screen on top, with Note, To-do, Idea and Discard. It has no foot (`ActionsSheet::no_foot`), and its size and rows are DESIGN → Components → The kit → Select sheet → The save sheet's, which `sheet_rules.h` `Height(rows, false)` gives.
- **A row writes the clip**, and so does a hands-free sheet's clock, as Note (§20). Note, To-do and Idea tell the wait "Saving recording…" and the write lands. Discard asks nothing, throws the clip away and tells "Recording discarded". A clip too short, or with no speech, never reaches the sheet: its toast says so. A recorder that will not start tells "Couldn’t record. Try again." and the next hold starts.
- **The write lands** as "Recording saved", or "Couldn’t save the recording. Check the SD card." and nothing kept. With Gemini ready and no transcription running, a saved recording is transcribed at once: "Transcribing…", then "Transcript saved", or "Saved, no transcript." with "Open it to try again." or "Gemini’s at its limit; try later." (`TellTranscription`, `after_save`).
- **Every toast** is the kit's, told over the screen on top through `ShowNews`. `LowestTop()` in `record.cpp` gives its place: `kFooterToastLowest`, the footer's tiles. Over Summary or Details it is the button's foot plus `spacing.lg`, over Vibe check `vibe::kToastLowest`, and over Time or Wi-Fi `kFootButtonToastLowest`; each puts the toast's foot on the buttons' foot (DESIGN → Exceptions → A recording's news covers a screen's foot buttons). Done and info ("Recording discarded") sound `sound.success`, an error `sound.error`, a wait nothing. A discard as the recording stops waits 250 ms for the stop sound first (DESIGN → Motion → Sound).

| Source | Words |
| --- | --- |
| The table | "Save recording as"; "Note"; "To-do"; "Idea"; "Discard"; "Saving recording…"; "Recording saved"; "Recording discarded"; "Couldn’t save the recording. Check the SD card."; "Couldn’t record. Try again."; "Recording too short to keep. Hold AI longer."; "No speech heard, so it wasn’t kept. Speak closer."; "Saved, no transcript. Gemini’s at its limit; try later."; "Saved, no transcript. Open it to try again."; "Transcribing…"; "Transcript saved" |
| The mic's names | "Ready to record"; "Recording"; "Can’t record: no SD card"; "Can’t record: mic is off" (§20) |

### The saved recording in its list

- **A saved Note or Idea** goes into Notes' list, a **To-do** into To-dos', stored as the kind `kTask` and drawn "To-do" (§5). The row stands in its day at the card's own clock, with the clip's length and no words, at the lists' next listing; a list with no "Today" gets one.
- **The list on top applies it** when the write lands. The focus stays on its recording, which stands one place lower. A save's row joins every live list, the Sticky and Vibe check's deck (§19, the lists).
- **The transcription is the list's own request**, so the one-at-a-time guard of Notes, To-dos, Vibe check and Details sees it, and the row says "Transcribing…" until it lands.
- **A saved recording's id** is the card's own (`LiveRecord::saved_id`, `LastSavedRecording`), so no two rows share one.

### The data the model holds

**Record reads `Record()` and `Status()` and nothing else.**

| Data | Holds |
| --- | --- |
| `RecordData`: `phase`, `card`, `gemini`, `tag`, `seconds` | where the recording is (idle, recording, choosing, saving); the card, from `LiveRecord`; Gemini, from `LiveTranscribe`; the kind chosen; the clip's length |

- **The model's functions** are `Record()`, `StartRecording`, `StopRecording`, `DiscardRecording`, `SaveRecording`, `FinishRecordSave`, `FinishRecordTranscription`, `TranscriptionRunning`, `RecordTranscription`, `MarkRecordTold`, `LastSavedRecording` and `LastSavedTag`. The step (phase, tag, seconds) is the model's own, and a save's transcription lands as a success, a failure or Gemini's limit (§4).
- **The live model gives** the recorder's start and stop with its checks for a clip too short or with no speech, the write of the clip with its kind, the transcription after it, and the card's presence and Gemini's readiness.

### Differences from the approved draw

**The 26 px scale changes sizes, never roles or tokens:** each difference below keeps its role and token, measured on the host.

- **Home and Summary stand at the port's scale,** where the draw's are the older one: "Summaries", "To-dos", the greeting and the tracker. The footer and the sheet are the draw's own, to the pixel in their values (`record_mock3.md`, `record_mock2.md`).
- **The hold's brief pre-record preview is not drawn** (§5); the draw shows the tile while recording only.
- **The draw's toasts are the kit's** (DESIGN → Components → The kit → Toast); "Recording too short to keep. Hold AI longer." takes two lines as drawn, and the three-failure sentences take three, 128 px.

### Not drawn by the approved draft

- The sheet on Discard, the wait "Saving recording…", "Recording saved", the two "Saved, no transcript" toasts, "Couldn’t save the recording", "No speech heard" and the sheet over Summary and over a list: `record_side2_*`.
- A saved row over Notes and over To-dos, its focus one place lower and its "Transcribing…" line.
- A toast over Summary, covering Summarize (`record_side2_i_summary_failed`), over Details, covering Back (`record_side2_m_details_failed`), and over Vibe check, covering its foot buttons (`record_side2_n_vibe_toast`), and the sheet closed by a screen change, told "Recording discarded" (`record_side2_l_closed_discarded`).
- The clip's cap at 10 s, and a hold that does nothing under a sheet, a dialog, the Sticky, with no card, while a clip is written or a transcription runs.
- **New to the kit:** `ActionsSheet::no_foot`, `ActionsSheet::cancelled` (the callback of a close with no row) and `OpenActionsSheet`'s bool (false when nothing opened); `MicName` and `NavFooterMicName`; and `SetOkHoldHandlers` with `Cue::kRecordingStart` and `Cue::kRecordingStop`. Registered in DESIGN (Components → The kit → Select sheet → The save sheet; Exceptions → The save sheet has no Cancel, A recording's news covers a screen's foot buttons).

---

## 15. How Settings is built

**Settings is a routed screen, `settings`, the earlier firmware's page over the live model with a Voice and a Language section added, at the 26 px type scale (§5).** Language, Network, Voice and Storage stand in a column that moves by rows. Its Network and Storage follow mock 2's first page, which is mock 1 with the access point's description under its row; its Voice section, the 72 × 32 toggle and the turning page follow `settings_mock2` of the voice work (`[P]` 2026-12-26). The footer's Settings tile `GoToRoute`s to it. Its words are `settings_record_details_strings1.md` §1 with `settings_record_details_strings2.md` over it, and `voice_strings1.md` for Voice; its values are mock 1's values file and `settings_mock2.md`. Those files are kept outside the repo, with the approvals in the harness's record. Every state is drawn on the host from the real code, partial and full (`tests/host/settings_lvgl_test.cpp`; frames in `build/host/settings/`).

### The screen

- **The column is `edge`, 24 px, in from the glass's sides, 432 wide** (§5): the title "Settings" in `headline` at x 24, `md` under the status bar at y 60, and under it the page, from y 108 to the footer's top, 596 px.
- **Language first.** Its heading stands under the title and the drop-down field alone `xs` under the heading, 432 by 64
  at y 168, with no name of its own (`[P]` 2027-01-01, APP_ARCHITECTURE §13). It reads the language shown, and a pick
  changes it (`language_change::Picked`).
- **Network, Voice, then Storage.** The Network heading's words stand `lg` 24 under the field, and the two toggle rows, Wi-Fi and Access point, straight under it, each the kit's toggle row, 64 tall, with the earlier firmware's hairline between them, `xs` in from either side.
  - **While the access point is on, its network, password and address stand as their own block under the row**: `caption` on three 32 px lines at the name's x, `pair-md` under the name's line box: "Join" and the name, "Password" and the password, "Then open" and the address. The words are option A of the access point's description strings, and the host frame `g3_ap_on` is 0 px against mock `ap_password_mock1`. The longest line is 21 characters of the 27 the column holds. The password shows in clear while the access point is on, and the lines go with it off. The logic's side is in The access point, below.
  - **Voice stands lower by the block's height.** The block is no stop and is not part of the row's hit area or ring.
- **Storage** is its heading `lg` under what is above it, then the status `step-gap` under the heading. The status is the SD card glyph in a `spacing.icon` 44 px box, then `xs` to the kit's progress bar, which runs to the column's right edge. Under the bar stand "SD card" at its left and the free space at its right edge ("28.4 GB free" in G1), or "No card" with an empty bar.
- **Four buttons the column wide stand under the status**, in this order: Scan files, Archive recordings and Format SD, each `md` under what is above it, then Setup guide, `step-gap` under Format SD. Format SD is the primary one, the others secondary (`scan_files_mock1`, form A, and `archive_mock1`, form B, kept outside the repo; DESIGN → Exceptions → Settings' third boxed button).
- **The walk** is Language, Wi-Fi, Access point, Mic, Wake word, Scan files, Archive recordings, Format SD, Setup guide, then the footer's five tiles, wrapping; with Mic off, Wake word is skipped. It opens on the Wi-Fi toggle with no ring. The title, the headings, the description, the status and the scroll indicator are no stops. `settings_lvgl_test.cpp` checks that the stops are these and no others.

### Voice and the page's turn

**Settings moves by rows, and Voice stands between Network and Storage** (`[P]` 2026-12-27, `settings_mock3`, §5).

- **Voice** is its heading `lg` under Network, then Mic and Wake word, two toggle rows with the same hairline between them (§20), at y 472 and 536 with the access point off.
- **While Mic is off**, Wake word is disabled and shows its remembered On or Off in the disabled face with "Mic is off" under its name.
- **The page moves by rows** (the kit's section view, `widgets::SectionView`; DESIGN → Layout → Paging): it has seven places to stand, from the top to 364 px with the access point off and to 462 px with it on. At the top with the access point off, Language, Network and Voice show whole, the foot cuts the Storage status, and Scan files is past it. The last position leaves 36 px of white under Setup guide, with the access point on or off. The kit's scroll indicator stands in the right margin, x 467 to 474, 248 px long from y 282.
- **Keys and swipes move it as any section view moves** (DESIGN → Layout → Paging; [INPUT §11.2](../.agents/skills/input-and-feedback/references/input.md#112-pages)). The keys keep the stop on each side of the ring whole; a swipe goes to the furthest position within 532 px, which on Settings is the page's end or its top. Settings opens at the top; a pop back keeps the position it left.
- **A toast stands over the page's lowest rows and buttons** (DESIGN → Exceptions → The toast covers what is under it), and the focused control it covers has no ring while it does (§9).
  - **A refusal of Scan files or of Archive recordings covers the button** where the keys ring it with the access point off: Scan files at y 552 to 615 under a card of two or three lines, Archive recordings at 504 to 567 under one of three. With it on, Scan files is ringed at 424 to 487, clear of the card (`[D]`). Where covered, OK draws the toast and takes the ring off in one refresh (`[P]` 2026-12-27, §5). The next OK, UP or DOWN takes the toast down, rings the button again and does nothing else: no second try, no error sound, no step. A tap on the card only takes it away, so a tap on the card over a button presses nothing (`TestScanRefusals`, `TestArchiveRefusals`, `TestTapOnToast` `[HOST]`).
  - **Format SD's two-line toasts reach its ring at the page's end.** There it stands at y 528 to 591 and a two-line card from y 600, inside the 10 px the toast keeps for a ring. So "No SD card. Insert one to format it." and "Couldn’t format the SD card. Try again." take the ring off until they go, and the next OK, UP or DOWN only takes the card down and rings it (`[P]` 2026-12-31, "Leave it (Recommended)"); "SD card formatted", one line, leaves it ringed (`TestFormatNoCard`, `TestFormatDone` `[HOST]`). With the page at 308, where the keys ring Archive recordings, Format SD is whole at y 584 to 647 and takes a tap, and a two-line toast covers its foot (`[D]`, from `settings.cpp`'s positions).
  - **A card put in leaves either "no card" toast standing** until a press or its 5 s. A press that then reaches its button asks, so it takes the toast down as it opens the dialog, and Cancel leaves none (`TestFormatStaleNoCard`, `TestArchiveRefusals` `[HOST]`).

### What each control does

- **The toggles** write the model, which keeps the earlier firmware's coupling (§5). The status bar follows the two: the Wi-Fi glyph says phone setup while the access point is on, and the Gemini star shows while Wi-Fi is on. The bar is the live one on every screen, so a toggle's result stays on Home. The Access point toggle on turns Wi-Fi on first, and Wi-Fi off turns the access point off, in the model (`SetAccessPoint`, `SetWifi`). **If the service refuses the radio, the access point stays off, with no description** (`set_access_point(on && Radio())`; the toggle is `live_wifi`'s, §19, The access point), pinned by `TestAccessPointNeedsRadio` in `settings_lvgl_test`.
- **Archive recordings** is the next section's.
- **Format SD** is the rows of §5: no card is an error toast raised by the button, and a card opens the kit's dialog "Format SD card?" ("Everything on the card goes for good.") on Cancel, with Cancel and the destructive Format. A second OK or tap on the button says it again and draws nothing, and the focus moving off takes it away; where the toast covers the button, a second OK only takes the toast down. Format starts the request: the button is disabled and reads "Formatting…", and the wait toast "Formatting SD card… About N seconds. Nothing responds." is its linked reason, three lines (§5, §19). A transcription's outcome or an access point failure can replace the wait, and when that toast goes, at the next press or after its 5 s, the wait comes back while the format still runs (`OnToastGone`, as Vibe check's, §10; "Leave as is", §5).
- **The ring waits on Setup guide** while Format SD is disabled, as Summarize's does (§9), and goes back to Format SD when the format ends. The wait's card stands over Setup guide, so it holds that ring while it stands; `SetButtonOff` counts a ring the toast holds as still there (`widgets::ToastHoldsRing`). A success's one-line card stands clear of Format SD and its ring, so it is ringed at once; a failure's two lines hold the ring until the card goes (`TestFormatDone` `[HOST]`). "Formatting…" in the kit's disabled face reads right on a V2.0.
- **The outcome** is told once as a toast, with the sound a toast makes (§5): "SD card formatted", "Couldn’t format the SD card. Try again." or "Couldn’t format: no SD card. Insert one and try again." The card is empty again after a success, unchanged after a failure and gone after the second; the footer's mic follows the card.
- **Telling is in `Enter` and `Exit`** (`router::MakeScreen`). A screen built again while the wait lasts tells the wait again, and one built after the outcome tells nothing (`MarkFormatTold`, as the transcription's news is, §11). An outcome that lands while another screen covers Settings stays untold and is told when Settings is on top again, with its sound once. A format's outcome never lands so: nothing covers Settings while a format runs, and once the card is asked a format ends only with its outcome (§19, A format waits for its card). `TestOutcomeUnderCover` pins the rule by pushing a screen as no press can.
- **Setup guide** opens Welcome over Settings, on its first card (§18); Skip and Done return to Settings.

### Scan files

**Scan files reads every recording on the card again, and while it runs the same button reads "Stop", the one control that responds** (APP_ARCHITECTURE §12, Scan files; `scan_files.cpp`; `[P]` 2026-12-30, §5).

- **It is never disabled.** With no card it answers "No SD card. Insert one to scan it.", and while a recording transcribes "A recording is transcribing. Try again when it’s done.", each an error toast the button raised, and starts nothing. With a recording waiting to be saved it answers "Couldn’t scan the SD card. Try again.", as Archive fails there. While a format or an Archive runs a press does nothing and says nothing.
- **For the first second nothing is drawn** and every press is dropped. A scan that ends inside it shows only its outcome.
- **Then, in one refresh**, the button reads "Stop", the wait toast reads "Scanning… 40 of 206" ("Scanning…" until the total is known), and the page moves only as far as Stop and its ring need to stand above the wait. The wait is one line, so a start by keys moves nothing, and a tap from the page's top moves it to 56. The count steps at most every 5 s. A wait another toast stood in for comes back as that toast goes.
- **Stop takes a press once "Stop" is on the glass.** A tap on it, or OK with the ring on it, stops the scan; with no ring the first UP, DOWN or OK only rings it. A press anywhere else is dropped. OK ticks and draws no frame of its own; a tap ticks and draws the pressed look. OK held ticks, then does nothing. A press begun on "Stop" never starts a new scan, even when the scan ends under it.
- **The outcome, the button's "Scan files" and the presses' return are one refresh**, the focus still on the button. A card of two or three lines covers the button's foot where the page did not move, and takes its ring off until it goes (`scan_files_strings1`, kept outside the repo).

| Outcome | Toast | Kind, sound |
| --- | --- | --- |
| Done | "Found 206 recordings" or "Found 1 recording" | done, success |
| Some unreadable | "Found 205 recordings.", then "1 couldn’t be read." | done, success |
| The card holds none | "No recordings found" | info, success |
| Stopped | "Scan stopped.", then "Nothing changed." | info, success |
| The card gone | "Couldn’t scan: no SD card. Insert one and try again." | error |
| Failed, or not one recording read | "Couldn’t scan the SD card. Try again." | error |

`settings_lvgl_test`'s `TestScan…` functions pin these `[HOST]`. A V1.0 has shown Done and Stopped, by keys, on the bench and the shipping build, and OK held on "Stop" across a scan's end doing nothing (`[MEAS]` 2026-12-31). A V2.0 has shown Done, by keys on the shipping build (`[FW]` 2026-12-31). The other endings, a finger on "Stop" and Stopped on a V2.0 are not yet seen.

### Archive recordings

- **Archive recordings** moves the older recordings off the lists, still on the card (APP_ARCHITECTURE §12). The button stays enabled and answers a press that can do nothing, with a toast it raised: "No SD card. Insert one to archive.", "Couldn’t archive. Try again." for a card whose recordings are not known, which the press has checked again, "A recording is transcribing. Try again when it’s done.", looked at in that order, or, as an info, "Nothing to archive. The newest 100 stay." With something to move it opens the kit's dialog "Archive recordings?" ("105 older recordings leave your lists but stay on the card. Open to-dos and follow-ups stay.", or "1 older recording leaves…") on Cancel, with Cancel and the destructive Archive.
- **The wait is a format's** (§19, Nothing leaves Settings while a format runs): the yes drops every press, the move starts once the wait's frame is whole, and the button is disabled and reads "Archiving…" with the wait, "Archiving… 40 of 105. Nothing responds.", as its linked reason. The count steps on the glass at most every 5 s (`motion.self-update`), one partial a step. The ring waits on Setup guide and goes back. A move not started 2 minutes after the yes, its wait's frame never whole, is given up as failed, so presses act again.
- **The outcome** is told once, with the sound a toast makes, as the format's is (`TestArchiveWait`, `TestArchiveOutcomes` `[HOST]`). An access point's failed start never replaces the wait or the outcome.
  - Done: "Archived 105 recordings" or "Archived 1 recording", counting what moved.
  - A recording refused because a file of its name is in the archive stays listed with no message of its own. When every pick is refused the outcome is "Nothing to archive. The newest 100 stay." (`[P]` 2026-12-30, "Report what moved", §5).
  - Some moved and then one failed: "Archived 40 of 105. Try again for the rest."
  - None moved, the first failing: "Couldn’t archive. Try again."
  - The card gone: "Couldn’t archive: no SD card. Insert one and try again."
- **"Archive older recordings in Settings."** is an info toast on any screen but Settings and Welcome, told once 25 recordings can be archived and then once at each 25 more (`archive_rules.h`). The last mark told is kept through restarts, in NVS (`app_state/arch_told`), and comes down only when an archive or a delete brings the count a full 25 under it, so one recording deleted and one saved never tells it again. It waits while a recording or a transcription runs, another toast stands, a dialog, a sheet, the keyboard, the Sticky's card or the lock screen is up, the unlock sound plays, nothing responds, or a finger or a key is down (`archive_news.cpp`; `TestArchiveNews` and `archive_rules_test` `[HOST]`).
- **"Recordings on the card.", then "Scan files in Settings."**, is an info toast told once for a card that holds recordings the Sticky has no index of (APP_ARCHITECTURE §12, A card not seen before; string 13 of `scan_files_strings1`). It waits for the same things, on the same screens, and comes before the news above when both are due. A scan stopped or failed does not tell it again. The empty states stay as they are (`TestUnseenCardNews` and `unseen_card_test` `[HOST]`). A V1.0 showed it 0.8 s after Home's first frame, and not again at the next boot (`[MEAS]` 2026-12-31).

### The data the model holds

**Settings reads `Settings()`, `Status()` and `Voice()` and nothing else.** Its Voice toggles write `SetMic` and `SetWakeWord`, which keep at once (§20).

- **The data is `SettingsData`:** the two toggles, the access point's name and address, and the card with its free words and used share. It holds three requests, each with a phase, a generation and whether it is told. `FormatRequest` adds the failure, `ArchiveRequest` the count moved of total, and `FileScanRequest` the count read of total, found and unreadable.
- **The functions** are `Settings()`, `SetWifi` and `SetAccessPoint`; `StartFormat` and `MarkFormatTold`; `CheckArchive`, `StartArchive` and `MarkArchiveTold`; and `CheckFileScan`, `StartFileScan`, `StopFileScan`, `ShowFileScan` and `MarkFileScanTold`. A format lands as a success, a failure or no card. The news reads `ArchivableCount`, `ArchiveToldMark` and `UnseenCard`.
- **The card and the format are live** (`LiveSettings`, §19, Settings' storage); the request's phase, generation and told flag are the model's own (§4), and the access point is live (§19, The access point).
- **The access point row's name and address are fed by logic:** the name is "Followup-" and the last three bytes of the station MAC in upper-case hex (`live_rules::AccessPointName`, from `wifi_service::ReadStationMac`; "Followup" if the read fails), the address `live_rules::kAccessPointAddress`, "192.168.4.1", the earlier firmware's `kApUrl`. They reach the model through `LiveWifi::access_point`, with the password while the access point is on. On the host the world stand-in's MAC 24:0A:C4:A1:B2:C3 gives "Followup-A1B2C3", byte for byte the approved frames. On a V1.0 the row showed "Followup-" and six upper-case hex digits and "192.168.4.1" with the access point on, and went with it off `[FW 2026-12-24, V1.0, the shipping build]` (§6); a V2.0 is not walked.
- **The live model gives** Wi-Fi and the access point's start and stop with the network's name and the address, the card's presence and free space, the format and its outcome, Archive's count, move and told mark, and Scan files' counts, Stop and outcome (APP_ARCHITECTURE §12).

### Differences from the approved draw

**The 26 px scale changes sizes, never roles or tokens**, measured on the host:

- **Each caption line is 32 px, shorter in the draw.** The description block's three lines are 96 px, so with the access point on, Voice stands 98 px lower than at rest, and its Wake word row ends at y 697, inside the page.
- **The SD card glyph stands in the token's 44 px box**, against the draw's 40 (its ink is DESIGN's, Components → Icons).
- **The dialog's message wraps by the new scale**, and the dialog is the kit's, as the toasts are (DESIGN → Components → The kit).
- **The page 2 of the draw is not built**: the earlier firmware's Settings has one page (§5). The one page moves by rows, Storage's buttons past its first view because Voice stands above them.
- **Voice is the person's addition**, not the earlier firmware's (`[P]` 2026-12-26), and the toggle is 72 × 32, smaller than the draw's (DESIGN → Components → Toggle). The helper line under Wake word in `settings_mock2` is not built, by the person's later word (§20).
- **The words differ from mock 2's**: the build says "Wi-Fi" and "Access point" where the draw has "WiFi" and "Access Point", and "SD card" and "Setup guide" where it has "Ext storage" and "Manual" (§5).
- **The footer and the status bar are Home's.** The status bar here reads "10:42 AM", 82 %, with the Wi-Fi glyph the toggles set.

### Not drawn by the approved draft

**These are built from the approved words and rules and judged on the built sheets, not counted against a frame.**

- The wait, the three outcomes and the no-card press, over Setup guide and the footer's tiles; Format SD in its disabled face; and the card after a format (`settings_built_states`).
- Archive recordings, its dialog, wait, outcomes, refusals and the news on Home are drawn (`archive_mock1`, form B). Scan files now stands Settings' buttons lower than that draft has them, so Settings' frames are not counted against it.
- Scan files' button, wait, endings and refusals are drawn (`scan_files_mock1`, form A) with placeholder words; the words built are `scan_files_strings1`'s.
- **New to the kit:** the `glyph_sd_card` mark (`Glyph::kSdCard`, cut by `make_marks.py`). Registered in DESIGN (Components → Icons).

---

## 16. How Wi-Fi is built

**Wi-Fi is a routed screen, `settings.wifi`, the earlier firmware's page over the live model, at the 26 px type scale (§5).** It follows mock 4, which is mock 3 with the empty state said once, over mock 3's rows, keyboard and toasts. The footer's Wi-Fi tile `GoToRoute`s to it. Its words are `wifi_strings1.md` with `wifi_strings2.md` over it, and its motion is `wifi_motion1`. Those files are kept outside the repo, with the approvals in the harness's record. Every state is drawn on the host from the real code, partial and full (`tests/host/wifi_lvgl_test.cpp`; frames in `build/host/wifi/`).

### The old page's items

**The old page holds seven items, and the build keeps each one that the person's rulings did not change.** The source is the old repo's `wifi_page.cpp`, `network_list.cpp`, `network_item.cpp` and `main/wifi_page_*.cpp`.

| The old page | The build |
| --- | --- |
| The status bar | The kit's, from the model's `Status()` |
| The title "WiFi Setup" | "Wi-Fi", `headline`, as Settings' and the footer's tile say it (`wifi_strings1.md`) |
| The network list: a framed list of six rows, two levels of focus (enter the list, then step its rows), a name over its facts and a signal | Five one-line rows a page in the kit's list view, each a stop of its own (§5); the facts are the check and the padlock without words |
| The status line reads "N network(s) found" or "No networks found", and is blank while idle or scanning; the empty list draws "Scanning for networks..." or "No WiFi networks found" in the list's place (`network_list.cpp`, `StatusText`, `EmptyStateText`) | The count under the list while it has rows, blank while a scan runs and while a toast shows; the empty block in the list's place says "Scanning for networks…" or "No networks found", once |
| The password label, input and eye on the page, and the keyboard's Done | Off the page: choosing a secured network opens the keyboard with the password input, and its Connect joins (§5) |
| Scan | Scan, enabled in every state |
| Connect, or Disconnect for the network in use | The same, disabled while nothing is listed; a press on an enabled one joins or leaves |

- **The old keeps the chosen network by its name,** else the one in use, else the first. The build does the same, and keeps the network of a join first when a screen is built while it runs (§5).
- **No item is added.** The toasts, the two empty states and the disabled Connect are the person's rulings, listed in §5.

### The screen

- **The column is `edge`, 24 px, in from the glass's sides, 432 wide** (§5): the title at x 24, `lg` under the status bar at y 68, 48 px of `headline`. The list stands `lg` under it, so its rows begin at y 148, `sm` below the band's top, which is the ring's reach.
- **Five rows a page**, each 432 by 64, `md` apart, so a page is 384 tall, y 148 to 531. A sixth network is a second page; the kit's list view turns it as the focus leaves the first, and its lane stands at the glass's right.
- **A row is its name and its marks,** drawn as DESIGN → Components → Network line has them, marks' sizes included. `NetworkLineRoom` gives the name four rooms. An open network has 356 px (19 characters), a secured one 328 (18), the one in use and open 320 (17), and the one in use and secured 292 (16). The host test checks all four. The marks are cut at a 28 px art box (`ROW_ART` in `make_marks.py`, option A of `wifi_marks_mock1`). The signal is 28 × 21, the padlock 20 × 26 and the check 28 × 20. The check is scaled to the signal's width at about half coverage. No pixel of the three is under the 2 px floor.
- **The count** reads "6 networks found" or "1 network found" in `caption`, at x 24, `step-gap` 12 under the band's foot, y 552. It is hidden while no network is listed, while a scan runs and while a toast shows. A toast of three lines reaches up into its band, and the count shows again when the toast's box goes, by a press, a hold of OK or a new screen (`OnToastBoxDelete`; the kit calls no callback for `ClearToast`).
- **Scan and Connect** stand 210 wide and 64 tall, `step-gap` 12 apart, `xl` 32 over the footer's tiles, at y 624. Scan is the outline button, Connect the action button. The foot is the footer's, as Settings' is. Their foot is y 688, where a toast's foot stands (below).
- **The walk** is the rows, Scan, Connect, then the five tiles, wrapping. It opens on the chosen network with no ring, or on Scan when none is listed. A list built again keeps the focus's ring as it stood, none as the screen opens; a focus on a row lands on the network now chosen, and on Scan only when no network is listed. A join's network stays chosen, by name until a scan lists it, for the rest of the visit that told its outcome; a later visit chooses the network in use. A disabled Connect is no stop. The title, the count and the empty block are no stops. Each row is a stop (§5), so a list of ten takes up to nine more steps before Scan than one stop for the list would.
- **A page of rows is rebuilt only when the list changes** (`WifiData::revision`), and a focus on a row goes to the chosen one with the ring it had. Rows made then stand before Scan in the walk (`PlaceRows`).

### What each control does

- **A secured network** chosen by OK or a tap is the chosen one, and the kit's keyboard opens over the page with the password input in its slot, titled with the network's name, or "Wi-Fi password" when the name is wider than the column. The field is off the screen. Cancel closes it and joins nothing, and Connect joins at once with the typed text. The password is wiped after it is handed on.
- **An open network** is chosen with no keyboard; **the network in use** is too. Choosing starts a long name's pass again from its first page.
- **Connect** joins the chosen network with no password, an open one, or reads Disconnect when the chosen network is the one in use and leaves it. With no network listed it is disabled, in the kit's disabled face, the empty block's line its linked reason, and the ring waits on Scan (`SetButtonOff`, §9, §10).
- **Scan** starts the scan: the list empties but for the network in use, the count goes blank and the empty line reads "Scanning for networks…". A press does nothing with Wi-Fi off or while a scan runs, though Scan stays enabled.
- **A long name's pass** is the rule DESIGN draws (Exceptions → A long network name's pages) and §5 records. Its mechanics are `widgets/network_rules.h`, which `tests/host/network_rules_test.cpp` tests alone, and a timer for each ringed long row. Deleting the row deletes its timer, and a ring that comes back after the keyboard closes starts the pass again from the first page.

### The news

- **A join and a Disconnect are the kit's Toast.** Its foot stands on Scan and Connect's foot, y 688 (`kFootButtonToastLowest`, `xl` over the tiles), so it covers both buttons whole at one line or three (§5, `[P]` 2026-12-07 "Cover the button, both"). The words are "Connecting to Office-5G…" (a wait), "Connected to Office-5G" (done), "Couldn’t connect to Office-5G. Check the password.", "Couldn’t find Office-5G. Scan again." and "Couldn’t connect to Office-5G. Try again." (errors), and "Disconnected from Home Studio" (info: the info mark with `sound.success`, `[P]` 2026-12-25). The sounds are the toast's own (§5), and the count hides while a toast shows. A failed scan is an empty state, not a toast.
- **A name too long for three lines is "the network".** `Say` asks the kit how many lines the sentence takes (`ToastLinesFor`) and uses "the network" when it is more than three.
- **Telling is in `Enter` and `Exit`**, as Settings' is (§15). A wait shows whenever the screen is built while it lasts, an outcome once in all (`MarkConnectTold`), and a Disconnect once for each generation (`MarkDisconnectTold`). An outcome that lands while another screen covers Wi-Fi is told when Wi-Fi is on top again.

### The empty states

**Each of the four empty states is the glyph over one wrapped line, in the list's place** (`MakeEmptyBlock`, `caption`): "Scanning for networks…", "No networks found", "Couldn’t scan for networks. Try again." and "Wi-Fi is off. Turn it on in Settings." The count goes, Connect is disabled with the line as its reason, and Scan is live.

### The shared radio

- **Settings' Wi-Fi toggle is the radio.** The Wi-Fi screen's list and the bar read the same state: Wi-Fi off lists nothing and keeps the connection, and on again lists the networks and the one joined (§5).

### The network details page

**The network in use opens a page of its own, `settings.wifi.network` (`network_details.cpp`), an addition the person asked for (§5).** OK or a tap on the in-use row chooses it, as before, then pushes the page; no other row opens it, and the route is refused when no network is in use. The stack is Home, Wi-Fi, the page, with the Forget dialog over it. It is built from network details mock 2, and its 24 frames match the mock's at 0 px (`tests/host/wifi_lvgl_test.cpp`; frames `build/host/wifi/net_*`).

- **The title is "Network details"**, `headline` at x 24, y 68. Under it stand five facts in the kit's detail rows, a name over its value: Network, Status, Signal, IP address and Subnet mask. A 32-character name wraps to two lines in its row, and the facts then end at y 595, 20 px above Back's ring.
- **The words:** Status reads "Connected", "Not connected" or "Wi-Fi is off". Signal reads "Strong", "Fair", "Weak" or "Very weak" for 3, 2, 1 and 0 bars. IP address and Subnet mask are the service's, dotted (`WifiData::ip_address`, `netmask`).
- **A drop updates the page in place, silently.** The page keeps the name it opened with, so Network and Status stay; Signal, IP address and Subnet mask go. Every `wifi::Apply` reaches the page.
- **Back and Forget** stand where Wi-Fi's Scan and Connect do, 210 by 64 at y 624: Back the outline button, Forget the action button. The walk is Back, Forget, then the five tiles, and the page opens ringless.
- **Forget asks first,** in the kit's Dialog on Cancel: "Forget this network?" and "You’ll need its password to join again.", with Cancel and Forget. The dialog's Forget calls `Forget(ssid)` with the page's network:
  - accepted, the page pops and the list tells "Forgot Home Studio" once, with `sound.success`, in place of "Disconnected from…";
  - refused, the page stays with "Couldn’t forget Home Studio. Try again." and `sound.error`, falling back to "the network" when the sentence passes two lines (§5). The ring is off while the toast stands.
- **A return from the page does not scan again** (`from_page` in `wifi.cpp`); only a new opening of Wi-Fi scans. Rows Wi-Fi builds while the page covers it join Wi-Fi's own focus group, and the focus comes back to the chosen row.
- **The page is about the network it opened on.** Signal, IP address and Subnet mask show only while that network is in use; another network joined under the page shows none of its facts.
- **The model:** `Forget(ssid)` forgets the page's network: it erases its saved password and then leaves it when it is in use (on the device, `ForgetSavedNetwork` then `DisconnectFromNetwork(false)`, §19); an erase that fails is a refused Forget. A network that dropped is still forgotten, with the radio off too, and one neither in use nor saved has nothing kept and is told as forgotten. Its news is the `DisconnectNews` with `forgot` set.
- **A drop of the page's network shows no toast**, on the device and in the host test, whose world stand-in stands for the radio.

### The data the model holds

**Wi-Fi reads `Wifi()` and `Status()` and nothing else.**

- **The model's functions** are `Wifi()`, `StartScan`, `StartConnect`, `Disconnect`, `Forget`, `WifiSaved`, `WifiOpened`, `MarkConnectTold` and `MarkDisconnectTold`. The data is `WifiData`: the radio, the scan's phase, the networks (name, secured, signal), the one in use with its address and subnet mask, a revision, and the `ConnectRequest` and `DisconnectNews` with their generations and whether each is told; a `DisconnectNews` from a Forget is marked `forgot`. The scan and the join land through `LiveWifi`, as a success, a wrong password, a network gone or a failure; the requests' generations and told flags are the model's own (§4).
- **The live model gives** the scan's networks and its outcome, the join with its failure reasons, and the one in use.

### Differences from the approved draw

**The 26 px scale changes sizes, never roles or tokens**, measured on the host:

- **The title says "Wi-Fi",** where the draw's placeholder says "WiFi Setup" (`wifi_strings1.md`).
- **The toast "Connecting to Office-5G…" takes two lines,** the wrap breaking after the hyphen, where the draw's placeholder font showed one. It reads right on a V2.0, so the hyphen stays a plain one and the kit gains no no-break hyphen.
- **Each row is a stop of its own,** where the draw rings the list as one (§5).
- **The recovered images are stand-ins for the approved frames;** the sheets are drawn against them.

### Not drawn by the approved draft

**These are built from the approved words and rules and judged on the built sheets, not counted against a frame.**

- A long name at rest and each page of its pass (`wifi_motion1` draws the pass, not the row's states); the keyboard's Cancel and a refused password; Disconnect's toast; and the name of a toast too long for three lines.
- **New to the kit:** the network line (`widgets::MakeNetworkLine`), the glyphs `glyph_row_signal_*`, `glyph_row_lock` and `glyph_row_check`, and two Exceptions. Registered in DESIGN (Components → Network line and Icons; Exceptions → The check and the lock without words, A long network name's pages).

---

## 17. How Time is built

**Time is a routed screen, `settings.time`, the earlier firmware's page over the live model, at the 26 px type scale (§5).** It follows mock 7, whose rings, rollers and toasts the person approved, over the words in `time_strings2.md`. The footer's Time tile `GoToRoute`s to it. Those files are kept outside the repo, with the approvals in the harness's record. Every state is drawn on the host from the real code, partial and full (`tests/host/time_lvgl_test.cpp`; frames in `build/host/time/`).

### The old page's items

**The old page holds the status bar, a title, a zone dropdown, a "Set manual time" heading, six fields for the time and the date, and one button.** The source is the old repo's `time_page.cpp`, `time_page_coordinator.cpp`, `time_page_interactions.cpp`, `time_page_runtime.cpp` and `timezone_service.cpp`.

| The old page | The build |
| --- | --- |
| The status bar | The kit's, from the model's `Status()`; its clock reads "--:--" while it was never set |
| The title "Time setting" | "Time", `headline` (`time_strings2.md`) |
| The zone dropdown, its sheet "Select timezone" | The kit's dropdown, its label and its sheet's title "Time zone", the old's fifteen zones; the three Australian ones without "Time" |
| The heading "Set manual time" | Dropped, as the approved strings say |
| Hour, minute, AM/PM, month, day and year fields with a keypad | Six rollers in two rows of three, no keyboard (§5) |
| "Sync & Save": with Wi-Fi it stores the zone and asks the network; without it, it stores the zone and the manual time | Two buttons (`[P]` 2026-12-25, "A: beside Save"): "Save" stores a picked zone and the rollers' time, on Wi-Fi too; "Sync" stores a picked zone and asks the network |

- **The old marks the page edited** when a field or the zone changes (`user_edited_`), and does not overwrite what the person has typed with the network's time. The build does the same (§5).
- **One item is added: Sync, the person's own** (`[P]` 2026-12-25, `time_sync_mock1.png`, kept with its notes in `.cache/mocks/drafts/time_sync/`). A time set by hand overrides the network until Sync, so Save never asks the network, and Sync is the way back to it (§19, The clock from the network). The rollers, the sync's toasts and the Day roller's length are the person's rulings (§5); the bar's "Time not set" name is in the approved strings.

### The screen

- **The column is `edge`, 24 px, in from the glass's sides, 432 wide.** The title stands at x 24, `lg` under the status bar at y 68, 48 px of `headline`. "Time zone" in `caption` stands `lg` under it at y 140 on a 32 px line, and the field stands `pair-sm` under its name at y 180, 432 by 64.
- **The time row and the date row** each hold three rollers `sm` apart, 139, 138 and 139 wide and 112 tall. A roller's name stands in `caption`, centred over it, `step-gap` above it: the time row's names at y 268 and its rollers at 312, the date row's at 448 and 492. The three widths are set by the page, since the kit's flex share would give the odd pixel to the second and move the third roller's left edge by one.
- **Sync and Save stand side by side at y 624, each 210 by 64, `step-gap` apart,** as Wi-Fi's Scan and Connect (§16): Sync the outline button at x 24, Save the black action button at x 246 (`time_sync_mock1.png`). They stand `xl` over the footer's tiles. What is left between the date row and the buttons is 20 px, over `md`, the person's ruling (§5; DESIGN → Exceptions → Time's gap above Save). The page reads as one column with Save that close under the date row, on a V1.0 and a V2.0. The six rollers, the open roller's ring and the zone sheet read right on both too.
- **The walk** is the zone, Hour, Minute, AM/PM, Month, Day, Year, Sync, Save, then the five tiles, wrapping; with no network joined Sync is disabled and the walk steps over it. It opens on the zone with no ring. The title and the names are no stops. Sync's accessible name is "Sync time", beside Save's "Save time".
- **Nothing scrolls:** the column ends at y 688, above the footer.

### What each control does

- **The zone:** OK or a tap opens the select sheet titled "Time zone", the chosen zone checked; a row chooses it, the field shows it, Cancel changes nothing. The rollers and the model keep their values until Save. A zone the setup page sets moves the field unless the person picked a zone (What follows the setup page).
- **A roller:** OK or a tap opens it, UP and DOWN step it, OK keeps it, and holding OK records. The footer is the same while it is open. Hour, Minute and Month go round with the tick alone; AM/PM and Day and Year stop at their ends with `sound.at-end`. AM/PM shows a blank row beside its one neighbour.
- **Save, with Wi-Fi or without,** keeps a picked zone and the six rollers' time at once and tells "Time saved", or, when the write fails, "Couldn’t save the time. Try again."
  - **Only a picked zone is written.** Save and Sync write a zone the person picked in the field since either last took one. A zone the setup page set while Time stood open is never written back (`[P]` 2026-12-27, "Write only a picked zone"). The checked row tapped again is a pick too (`ChooseDropdown`'s `LV_EVENT_READY`), and a failed save keeps the pick.
  - **On the device the zone is kept first:** a zone NVS refuses keeps nothing, and a time the RTC refuses fails the save with the zone already kept (§19, The clock).
  - **The rollers' time is written only when a roller kept a change** since the last Save, or while the clock is unset. A Save of the zone alone keeps the zone and leaves the clock running (`[P]` 2026-12-21, "Write only if edited"). The page knows a roller's change apart from the zone's, and a failed save leaves the rollers' change pending, so Save again writes it.
  - **The press clears the page's edited mark before the write,** so a failed save leaves the rollers open to the network's time again. The old page's `MarkSaved` does the same before it applies the patch (`[R]`, `time_page_runtime.cpp`, Save).
  - **A time written overrides the network until Sync** (§19, The time set by hand); a Save of the zone alone overrides nothing.

### Sync

**Sync asks the network while one is joined, and is disabled while none is.**

- **Sync with Wi-Fi connected** keeps a picked zone (the Save bullet above), starts the sync and shows the wait "Syncing time…" with no sound. Sync and Save are disabled in the kit's disabled face, still reading their words, the wait their linked reason, and the ring waits on Year before them (`SetButtonOff`). The outcome is "Time synced" with the network's time in the rollers and the bar, or "Couldn’t sync the time. Try again." alone, the zone kept either way. Rollers edited and not saved take the network's time: the edit is not kept (`[P]` 2026-12-25, "Yes, keep the zone"). A sync that fails gives back the rollers' edit, so the rollers still show it and Save still keeps it; a zone pick alone is no edit then, as Sync kept it.
- **Sync with no network joined is disabled** (`[P]` 2026-12-25, "sync with no wifi saves nothing, should be diabled button"; `time_sync_offline_mock1.png`), in the kit's disabled face with its size, place and words kept, while Save stays enabled, since Save keeps the rollers' time and asks no network. It follows `TimeData.connected`: Wi-Fi off in Settings and Wi-Fi on with none joined both disable it, and a join or a loss while Time is open changes it in the one partial that draws the bar's Wi-Fi mark (`ShowWifi` and `live_wifi`'s drawing call `Apply`; no sound). The keys step over it, as over any disabled control; a ring on Sync when the network goes moves to Year, showing, and is not given back when it returns (`SetButtonOff`, DESIGN → Busy); a touch on it gets the tick alone. Time has no free line for a reason in words (the gap over the buttons is 20 px, a `caption` line 32), so the status bar's Wi-Fi mark is the cause the screen shows, with no toast on a tap (`[P]` 2026-12-25, "yes no tap on disabled elements"; DESIGN → Exceptions → Time's Sync off with no reason in words). The model keeps its guard: a Sync asked with no network lands at once as `kOffline`, which the page tells nothing of; the earlier toast, `kSyncOffline`, is gone.

### The Day roller's length

**`SetRollerCount` gives a roller a new length** (DESIGN → Components → Roller): a value past the new end comes in to the new last one, a longer list keeps the value, the least count is 2, and no change is reported. The page calls it (`ClampDay`) when the month or the year is kept, when it follows the network, and when it follows the setup page's clock, with `DaysInMonth` from `time_rules.h`. February has 28 days, or 29 in a year divisible by 4, but not a century that is not divisible by 400.

### The network's time

- **The rollers are set from the clock when Time is entered, and follow the network's time only when the person's Sync brings it** (`[P]` 2026-12-27, §5). Sync's answer lands through `LandNetworkTime`, which moves the rollers only for a sync Sync asked (§19, The clock from the network).
- **A join's sync sets the clock and the bar, and leaves the open page's rollers where they stand**, with no toast and no sound. With no roller edited and the clock set, Save writes no time, so the opening time never goes over the network's. With a roller edited, or the clock never set, Save writes all six rollers as they show, the ones not edited at the time they opened with (`RollersClock`), as the rollers stand still for the minute too. A join asks nothing while a time set by hand overrides the network.
- **The minute's tick never moves the rollers**, so Time costs no refresh a minute while it is open.
- **A roller that is open is left as it is.** The page keeps Sync's answer pending and shows it when the roller closes, unless the page is edited.
- **A roller opened while the ring waits on it stays open when the sync ends.** The ring goes back to Sync only from a Year roller that is not open for editing (`SetButtonOff`).
- **A page the person edited and did not save** is not overwritten; Save clears the mark, and a Sync pressed after it brings the network's time (§5).

### What follows the setup page

**A zone or a clock the setup page sets moves an open Time at once: the zone field unless the person picked a zone, and the six rollers unless they hold the person's time, each on its own** (`[P]` 2026-12-27, "Follow, keep my edits"; §5).

- **The field follows the page's zone** unless the person picked a zone in it since Save or Sync last took one (`zone_picked`). A Sync's landing keeps a pick too, the checked row tapped again during the Sync included.
- **The rollers follow the page's clock as one moment** unless a roller kept a change that no Save, and no Sync that succeeded, has taken since (`time_edited`). A zone picked leaves the rollers following, and a roller edited leaves the field following, so Save writes nothing the screen does not show.
- **While a Sync pressed on Time runs, the rollers it took an edit from count as edited** (`RollersHeld`): the page's clock leaves them, and a failed Sync gives the edit back.
- **An open roller is left as it is,** and the page's time shows when it closes unchanged, unless the rollers hold an edit then. The open sheet is left alone and the field under it follows: Cancel shows the page's zone, and a row is a pick.
- **No ring moves and no toast shows.** The page's write sounds its outcome (§19, The setup page's cue). The network's own sync still moves nothing (The network's time).
- **The landing:** the live model's `LandPageWrite` bumps `TimeData.page_revision` (`LandPageTime`) and calls `time_page::Apply`, which follows a new revision (`FollowPage`).
- **Host tests:** `time_lvgl_test`'s `FollowPage`, `FollowPagePicked`, `FollowPageEdits`, `FollowPageOpen` and `FollowPageSync`, which checks a pick kept through the Sync's landing too.

### The news

- **A save's and a sync's outcome are the kit's Toast with its foot on the buttons' foot, y 688** (`kFootButtonToastLowest`, `xl` over the tiles). A one-line toast is 64 px, as tall as the buttons, and covers both whole; two lines and three grow upward from the same foot (§5, `[P]` 2026-12-07 "Cover the button, both"). The sounds a toast makes (§5): "Time saved" and "Time synced" (done), "Syncing time…" (a wait), and "Couldn’t save the time. Try again." and "Couldn’t sync the time. Try again." (errors, two lines).
- **Telling is in `Enter` and `Exit`**, as Settings' and Wi-Fi's are (§15, §16). A wait shows whenever the screen is built while it lasts, an outcome once in all (`MarkTimeSaveTold`, `MarkTimeSyncTold`). An outcome that lands while another screen covers Time is told when Time is on top again.
- **A recording's outcome can replace the wait:** it goes at the next press or after its 5 s, and the wait comes back as the buttons' reason while the sync runs (`SetToastGone`, as Settings' `OnToastGone`).

### The data the model holds

**Time reads `Time()` and `Status()` and nothing else.**

- **The model's functions** are `Time()`, `SaveTime`, `SyncTime`, `LandNetworkTime`, `LandPageTime`, `MarkTimeSaveTold`, `MarkTimeSyncTold` and `TimeZoneNames`, the fifteen zones' names. The data is `TimeData`: the zone, whether the clock is set, the clock, a revision, the setup page's revision (`page_revision`), whether Wi-Fi is connected, and the save's and the sync's request with their generations and whether each is told. A sync pressed with no network lands at once as `kOffline`. The clock, the zone and the save come through `LiveClock`; the requests' generations and told flags are the model's own (§4).
- **The live model gives** the clock the clock and the zone, the save and the sync with their failures, and the network's time (§19, The clock and The clock from the network).

### Differences from the approved draw

**The 26 px scale changes sizes, never roles or tokens**, measured on the host:

- **The title says "Time" and the buttons "Sync" and "Save",** where mock 7 draws "Time setting" and one "Sync & Save" (Sync's place and words are `time_sync_mock1.png`'s); the toasts are the approved strings, not the draw's "Time saved" and "Couldn't save the time" placeholders (`time_strings2.md`).
- **"Time zone" and the roller names are `caption` on a 32 px line,** where the draw has 24. The field stands 8 px lower than the draw's, the time row's rollers 16 and the date row's 24. Save keeps the draw's place, so the gap above it is 20 px, where the draw's is 44 (§5).
- **The recovered preview is about 0.24 of the glass's size,** so the sheets are drawn against panels cut from it and scaled.

### Not drawn by the approved draft

**These are built from the approved words and the person's rulings and judged on the built sheets, not counted against a frame.**

- The Day roller at 28, 29, 30 and 31, the month and the year that change it, and the day brought in to the last.
- The rollers following the network's time on a Sync pressed and never on a join's, an open roller left as it is, and the pending time shown when it closes.
- The zone field and the rollers following the setup page's writes, each part's edit kept, under an open roller and under the sheet.
- The wait's disabled Sync and Save with the ring parked on Year, the wait coming back after a recording's outcome, and an outcome told on return from a covering screen.
- **New to the kit:** `widgets::SetRollerCount` and `RollerCount`, and `widgets::StatusBarClockName`. Registered in DESIGN (Components → Roller; Components → Status bar). Two Exceptions are registered with them: Time's gap above Save, and the rollers side by side's three-roller widths.

---

## 18. How Welcome is built

**Welcome is a routed screen, `welcome`: the earlier firmware's onboarding carousel over the live model, at the 26 px type scale (§5).** It follows mock 5, whose cards, labels and focus frames the person approved. Mock 6 is the same cards drawn in both refreshes from the approved words, with the Skip, Back and Done frames (`welcome_mock6.png`). The words are `welcome_strings2.md` with the person's two answers of 2026-12-07 over them. Those files are kept outside the repo, with the approvals in the harness's record. Every card and focus state is drawn on the host from the real code, partial and full (`tests/host/welcome_lvgl_test.cpp`; frames in `build/host/welcome/`).

### The old carousel's items

**The old onboarding is a carousel of six cards, each a title, words and an illustration, with a counter and a way to turn and to close.** The source is the old repo's `onboarding_page_coordinator.cpp`, `onboarding_page_runtime.cpp`, `onboarding_page_interactions.cpp` and `app_shell.cpp`.

| The old carousel | The build |
| --- | --- |
| Six cards, each a title, words and an illustration | The kit's carousel, six cards; the illustrations are the kit's art (`widgets/art.h`), cut at mock 5's scales |
| The counter | "1 of 6", with the page dots, an indicator and never a control |
| Prev | "Back", on cards 2 to 6 |
| Next | "Next", on cards 1 to 5 |
| Close, on the last card | "Done", on card 6 |
| Shown at the first run until it is finished, and again from Settings | Home's first entry opens it while the first-run flag is unset; Setup guide (§15) |
| Skip | On every card, the person's ruling (§5) |

- **One item is added: the Language drop-down on card 1** (`[P]` 2027-01-01, "On Welcome's first card (Recommended)").
  Skip, the words and the illustrations' re-lettering are the person's rulings (§5).
- **The screen has no global footer:** Back and Next stand where the kit's carousel puts them.

### The screen

- **The card is the kit's carousel card,** 432 by 580 at (24, 60), `md` under the status bar, white on a `stroke.default` outline. Its words stand `card-inset`, 20 px, in from its edge, so the title is at x 44, y 80.
- **The title is `label`, 30 on a 36 px line,** bold; a one-line title takes y 80 to 105 and "Notes, to-dos and follow-ups" two lines. **The words stand `pair-md`, 16 px, under it in `caption`,** 26 on a 32 px line, at y 122 (158 under a two-line title). A character advances 16 px, so a line of the 392 px between the card's insets holds 24.
- **The words take 4, 6, 6, 4, 4 and 5 lines** on cards 1 to 6 and end at y 246, 310, 310, 246, 246 and 314.
- **The illustration stands on the card's inner foot, y 619,** in a holder 392 wide and as tall as its picture: 329, 290, 329, 313, 321 and 308 px. Cards 1 and 6 centre it; the others stand it at the holder's left. Card 3's picture stands 5 px lower, its holder ending at y 624 (`CarouselIllustration::drop`; the person, 2026-12-25, "Lower picture 5 px"). The picture's first ink is at least `pair-lg`, 24 px, under the words: 24 on card 3, 33 on card 6 and 53 on card 2. Each is measured from the row under the words' last line; `welcome_lvgl_test.cpp` checks it from the drawn frame, with the labels hidden.
- **Card 1 carries the Language drop-down** under its words, 392 by 64 at y 303, its name "Language" over it at y 263.
  Its picture's holder ends 52 px lower to keep the field's room, with 15 px of white under the field. The field shows on card 1
  alone, and a swipe from it hands the ring to Next. A pick changes the language (APP_ARCHITECTURE §13), and a refused
  one says so over Back and Next (`welcome_lvgl_test.cpp` `[HOST]`).
- **A saved pick puts the focus on Next** (`[P]` 2027-01-01, "Yes do that"), so OK goes on to card 2 and DOWN does not
  meet Skip first: the other language, and the one already shown. The ring shows on Next after a pick by keys, none
  after a pick by touch. A list closed with Cancel and a refused pick leave the focus on the field
  (`welcome_lvgl_test.cpp` `[HOST]`).
- **The labels** are `caption` over the picture, each at a place from the picture's top left, near where the old words stood; the table below gives them. Card 1 and card 6 have none.
- **The indicator and the footer are the kit's:** "1 of 6" and the dots under the card, Skip flush right on the same row, and Back and Next at the foot's right end, 64 high at y 720. There is no global footer.
- **The walk** is Language (card 1), Skip, Back (cards 2 to 6), then Next or Done, wrapping. It opens on Next with no ring: the first press shows the focus and presses nothing. The card, the title, the words, the illustration and the counter are no stops.
- **On the glass** the English cards read right on a V1.0 and a V2.0. A V1.0 drew the Chinese cards whole
  (`[MEAS]` 2027-01-01); a V2.0 has not.
  - The words are `caption` on a 32 px line, and the labels wrap and stand apart, card 3's 16 px.
  - The illustrations are 392 px wide in 1-bit, with the cut art's thin outlines and the logo's small letters.

### The words and the labels

**These are the English strings and the places.** The words of both languages are `strings.json`'s, and the places are
`welcome.cpp`'s. A slash is a line break the words carry. A label's x is its left edge and y the middle of its block of lines, in px from the picture's top left. Mock 5's place is the slide coordinate in `make_art.py`'s `CARDS` at the card's scale (0.8, 0.909, 0.866, 0.886), where y is the middle of the old one-line word.

| Card | Title and words | Label: build (x, y) | Mock 5 (x, y) |
| --- | --- | --- | --- |
| 1 | "Welcome to FolloUp". "Your pocket voice notebook. Say what’s on your mind, and FolloUp keeps it organized." | none | none |
| 2 | "Record by holding OK". "Hold OK and speak. Let go, then choose Note, To-do or Idea. Press OK twice to lock the screen. Recordings are kept on the SD card." | "Hold OK: / record" (210, 106); "Press OK / twice to / lock" (210, 196) | "Hold OK: record" (210, 114); "Press OK twice / to lock" (210, 163) |
| 3 | "Three buttons". "UP and DOWN move the focus. OK presses what has focus. The first press only shows the focus. Hold OK to record." | "OK: press" (195, 48); "Hold OK: / record" (195, 112); "UP: move up" (195, 176); "DOWN: / move down" (195, 240) | (195, 113); (195, 136); (195, 182); (195, 241), each on one line |
| 4 | "Sleep and power". "FolloUp sleeps when you leave it. To turn it on, hold OK. To turn it off, hold OK and UP together." | "On: hold / OK" (224, 116); "Off: hold / OK + UP" (224, 188) | "On: hold OK" (234, 121); "Off: hold OK + UP" (234, 177) |
| 5 | "Summaries with Gemini". "Connect Gemini, and FolloUp transcribes your recordings and sums up your day." | "Transcribe" (210, 198); "Sum up / your day" (210, 262) | (210, 210); (210, 233), each on one line |
| 6 | "Notes, to-dos and follow-ups". "Recordings are grouped by day. Find them in Notes and To-dos. Choose Follow up on one to keep it in view." | none | none |

- **A label is never wrapped by LVGL.** The screen writes each break. A label's room is 392 minus its x: 182 px on cards 2 and 5, 197 on card 3 and 168 on card 4, which is 11, 12 and 10 characters at 16 px. `TestLabels` fails a label whose ink runs past the card's inset.
- **Labels stand at least `spacing.sm`, 8 px, apart, box to box, and each stands beside its own button or arrow.** The rule is written here once; `TestLabels` fails a gap under `kSpacingSm` on every card. Card 3's gaps are the person's ruling, `spacing.md`, 16 px, and the test asserts exactly that. The built gaps are 10 px on card 2, 16, 16 and 16 on card 3, 8 on card 4 and 16 on card 5. Card 2's gap and card 5's ruled move (§5) already meet the rule.
- **Where a label stands on its card:**
  - Card 2's arrow is at y 106 and "Hold OK: record" is centred on it, within 2 px.
  - Card 3's "Hold OK: record" stands beside OK's button, "UP: move up" is centred on UP's, "DOWN: move down" overlaps DOWN's rows, and "OK: press" is the top label, ends above OK's button and stands `spacing.md`, 16 px, above "Hold OK: record". `TestLabelPlaces` measures each from the drawn frame.
  - Card 4's arrows are part of the art, at y 116 and 169. "On" is centred on its arrow within 2 px. "Off" stands 8 px under it with its arrow at its first line, about 20 px above the block's centre, since 53 px cannot hold two blocks and the gap (§5).
- **The labels move off the slide places** (the table's last column), in y: card 2 by -8 and +33; card 3 by -65, -24, -6 and -1. Card 4 moves by -5 and +11, and 10 px left in x. Card 5 moves by -12 and +29, the move the person ruled to keep (§5).

### What each control does

- **Next** turns to the next card; on card 6 it reads Done and leaves. **Back** turns to the card before. A swipe left or right turns one card, and past either end the at-end sound sounds and nothing is drawn.
- **Skip and Done leave:** at the first run they set the flag and return to Home; opened from Setup guide they return to Settings and leave the flag alone (§5). Both are one `Pop`.
- **Holding OK records** over Welcome, as on every screen, and never leaves it, whichever of Skip, Back and Next has the focus. The sheet and the toast cover the cards, and Welcome stands under them on the same card. The toast takes `kFooterToastLowest` (`record.cpp`, `LowestTop`), the one every screen with no foot buttons uses; it stands above Back and Next, which it never covers, and over the indicator row. `welcome_lvgl_test.cpp` drives Record's two hold handlers, as the key watcher hands them; the watcher's own timing is the glass's.
- **The accessible names** are never drawn: the counter is "Card 1 of 6" and so on, the three buttons their words, and each illustration its description (`welcome.cpp`, `AccessibleName`). The descriptions for cards 1 to 3 are "FolloUp, by ALXV Labs", "The OK button on the Sticky’s right edge, with a microphone" and "The Sticky’s three buttons, from the top: OK, UP, DOWN". Cards 4 to 6 have "The power button", "A recording becomes a transcript, then a summary" and "FolloUp, by ALXV Labs, with a check".

### The first run and Setup guide

- **At the first run Welcome is the first frame, instead of Home.** `Install()` registers `welcome::OpenAtFirstEntry` as a Home-entered step. The shell makes Home's first entry inside `router::SetRoot`, before the glass's first refresh. While `Welcome().seen` is false the step pushes Welcome over Home on card 1, so the first full refresh draws Welcome and Home is never drawn first. A later entry of Home does nothing. With the flag set, the first shows nothing. `Welcome().seen` is false until `LiveWelcome` is set, which the live model does at `kBoardUp`, before Home is built (§4); the flag it reads is the stored one on the device and the world stand-in's on the host (§19).
- **The push is safe there** because the router puts Home on its stack and loads it before it calls `OnEnter`, Home has no exit step, and `Install()` adds the routes at `kBoardUp`. The step takes no lock: `FirstScreen` runs under the display's. `welcome_lvgl_test.cpp` starts the root the shell's way and checks that no flush came before the first refresh and that its frame is card 1's.
- **Setup guide calls `OpenWelcome(true)` and pushes `welcome`.** Welcome then stands over Settings, and leaving pops to Settings.
- **On the device the flag is stored:** NVS's `app_state/onboarded` is read at boot and written when Welcome is finished at the first run (§19, Welcome's first-run flag and the charger).

### The data the model holds

**Welcome reads `Welcome()` and nothing else.**

- **The model's functions** are `Welcome()`, `OpenWelcome` and `MarkWelcomeSeen`. The data is `WelcomeData`: the flag, whether Settings opened it, and the card it starts on. The flag is `LiveWelcome`'s; how Welcome opened is the model's own (§4). Setup guide and its `welcome` route are kept (§6).
- **The live model gives** the stored first-run flag on the device; the `welcome` word prints it and `welcome unset` erases it.

### Differences from the approved draw

**The 26 px scale changes sizes, never roles or tokens**, measured on the host:

- **The words are `caption`, 26 on a 32 px line, where mock 5 sets `caption-loose`, 40 a line.** The person chose it (§5); the numbers are in DESIGN → Exceptions → Welcome's words in `caption`.
- **The labels break into lines at 26 px,** which the person accepted (§5); the words and labels table gives each break. Card 4's "Off: hold OK + UP" is the person's two lines. The art is not moved.
- **Card 4's labels stand 10 px left of mock 5's, and labels move in y** (the words and labels table), so each stands clear of the next by the rule above.
- **Next opens with no ring, where mock 6's rest frames draw one.** DESIGN's first-press rule holds: the first press shows the focus and presses nothing, so a frame at rest draws no ring.

### Not drawn by the approved draft

**These are built from the approved words and the old code and judged on the built sheets, not counted against a frame.**

- The first run's Home under Welcome, and Welcome over Settings, with their leaving.
- Welcome under the recording's sheet and toast.
- A swipe's at-end sound on card 1 and card 6.
- **New to the kit:** `CarouselOptions` (the roles of the title and the words, the gap between them, the card it opens on), `CarouselIllustration` and `CarouselLabel`, and `CarouselPicture`, an accessor. Registered in DESIGN (Components → The kit → Carousel).

---

## 19. Porting the logic

**The earlier firmware's services come over in slices, each ending in a walk of real data on the Sticky; the screens do not change.**

### The slices

**Each slice is ported, checked and walked on the glass before the next begins** (`[R]`, the order in which the services depend on each other).
Slice 2 comes before slice 1's lists (`[P]` 2026-12-21, "Time first"): a recording saved with no clock has no date,
so every list would put it under "Date not set", its time "--:--", until the clock is set.

| Slice | The earlier firmware's services | What turns real | Status |
| --- | --- | --- | --- |
| 1. The card and the archive | `storage_service`, `recording_archive_service`, the clip type of `recording_service` | Home's counts, tracker and banners, the battery. Then the lists: Follow-ups, Notes, To-dos, the Sticky, Vibe check's deck and Details, with their writes. Then Settings' storage and Format SD | Done: Home, the lists with their writes, Details, the Sticky, Vibe check's deck, Settings' storage and Format SD live, each walked on a V1.0 `[FW]`, and by keys on a V2.0, where the lists' writes walked are Follow up and Mark complete (`[FW]` 2026-12-31); its known gaps below |
| 2. Time | `timezone_service`, the RTC's read at boot, the zone in NVS | The status bar's clock and its minute tick, Home's date line, the timeline's day labels, Time's zone and Save | Done: the clock, the tick, Home's date line, the zone and Save walked on a V1.0 `[FW]`, the day labels with slice 1's lists. A V2.0 drew the clock, Home's date line and the day labels, not the zone or Save (`[FW]` 2026-12-31); the network's time ported with slice 4 (§19, The clock from the network) |
| 3. Recording | `microphone_service`, `pdm_mic`, `recording_service`, `recording_session_service` | Holding OK records; Record's sheet saves to the archive | Done: `microphone_service` and `pdm_mic` ported, the microphone's one owner, with the bench words `mic record`, `mic dump` and `mic`, walked on a V1.0 `[FW]`, the `mic record` and `mic dump` words not on a V2.0. `recording_service`'s capture and `recording_session_service` ported behind Record: holding OK records and the sheet saves to the card, walked on a V1.0 `[FW]` and, by the bench's `mic hold` word, on a V2.0 (`[FW]` 2026-12-31) |
| 4. Wi-Fi | `wifi_service` | Wi-Fi's scan and join, Settings' toggles, the access point's setup page, the network's time for slice 2 | Done on a V1.0 `[FW]`; its main gaps are below, and each walk section keeps its smaller ones. Ported and walked: the station side behind Wi-Fi, Settings' Wi-Fi toggle and the status bar; the network's time; the access point, Byte 90's, behind Settings' toggle (The access point: tests and walk); and its setup page's writes, which §19's walks list one by one (The setup page's server: the walk, Wi-Fi's writes walked, the key's writes walked, the time's writes). Not yet walked: a forget that succeeds and a join to a new network, each of which would lose the home network; the page's cue heard by a person, seen in the log only for the time's writes; the Gemini key's news on the page and the glass; and a V2.0 |
| 5. Gemini | `gemini_service`, `transcription_service`, `summary_service` | Transcribe, Summarize, the status bar's Gemini mark | Done, in three parts walked in turn (`[P]` 2026-12-22, "Three parts"). Part 1: `gemini_service` ported behind the status bar's star, its key stored by the bench build's `gemini key` word until the setup page (§19, Gemini); walked on a V1.0. Part 2: Transcribe through `transcription_service` and the session (§19, Transcribe); walked on a V1.0. Part 3: Summarize through `summary_service` (§19, Summarize); walked on a V1.0. A V2.0 walked the transcription after a save and Summarize on Notes, not the Transcribe button (`[FW]` 2026-12-31) |
| 6. Power | `power_service`, `device_sleep_service` | Charging in the status bar, auto-sleep, power-off, Welcome's first-run flag | Done, in three parts walked in turn (`[P]` 2026-12-23, "Three parts"). Part 1: the bar's bolt while USB is plugged in, and Welcome's first-run flag in NVS (§19, Welcome's first-run flag and the charger); walked on a V1.0, the bolt on USB but not yet a plug pulled. Part 2: power-off by OK pressed while UP is held, the earlier firmware's "Shut down device?" with its action "Ok", and the bar's power mark (§19, Power-off); walked on a V1.0. Part 3: auto-sleep in the earlier firmware's two stages, the panel at 3 min still and untouched with the bar's sleep mark, the chip at 30 min until OK, never on USB (§19, Auto-sleep); walked on a V1.0. A V2.0 showed the bolt on USB and Welcome's first run, left by Skip, and nothing else of this slice (`[FW]` 2026-12-31). None yet on battery alone |
| 7. Removal | — | §6: the model holds no variant data and the bench has no `mock`, `archive` or `card` word; the hardware test is in the bench build only | Done (`[P]` 2026-12-23). The serial console is the `bench_console` feature's; the UI kit page is a host fixture; the screen audit draws FolloUp's own screens; the host draws every screen from the live model (§4, §6) |
| 8. The lock screen | The earlier firmware's `lock_screen_runtime.cpp`, `epaper_ui/lock_screen.cpp` and `app_shell.cpp`'s double press | OK pressed twice locks and unlocks; locked, the hour over the minute, the weekday and the date, the minute redrawn, every other input ignored and a hold refused; unlocking returns to the screen it covered (DESIGN → Focus and input) | Built, approved as built 2026-12-24 (`[P]`, "Approve as built") and walked on a V1.0 (`[P]` 2026-12-23, "Bring it into slice 8"; §19, The lock screen). Its UI and UX were done: `lock_mock1.png` and its strings approved 2026-12-01, the `lock-clock` token at 160 px, the figure fonts' hyphen for "--"; its two sounds approved 2026-12-24 (draft B); the 180 ms wait and the news shown after unlock kept (`[P]` 2026-12-24). Built on the live model, 0 px against the mock's frame in the body. A V2.0 locked and unlocked by keys (`[FW]` 2026-12-31). Neither board has walked it asleep or on battery alone |

### Rules

1. **Port a service close to the old code, under its old name**, so a line here can be traced to its line there. Each is a shared
   component in `components/` that the `folloup` feature requires. Its pins come from `board_config.h` and its bus lock from
   `board::LockSharedBus()`, never the old's own.
2. **Draw every screen from the live data, on the device and on the host.** Each accessor (`Home()`, `Followups()` and the rest) returns the live data once its
   slice lands; the host tests boot the live model over stand-ins of the services (§4, §6).
3. **Never check or scan the card on LVGL's task.** Another task does, and the result reaches a screen under `lvgl_display::Lock()`.
   A write a screen asks for (Delete, Mark complete) runs on LVGL's task and answers at once, as the screens expect. The refresh runs on
   that same task and the bus lock is recursive, so a write waits only for another task's hold. A rescan after a write would hold LVGL's task:
   101 to 186 ms on a V1.0 with Follow-ups' writes at 25 recordings (`[MEAS]` 2026-12-21), growing with the card. So a
   write brings the archive's index in step instead, and a check of the card a write still needs runs on the status task, or on the summary's or Archive's (APP_ARCHITECTURE §12;
   `recording_archive_service.h`). The lists are changed in place, and listed again only as The lists' writes, below, says.
   A recording shown whole reads its one `.txt` there, in one hold, as a write does (Whole words, below).
4. **Keep the earlier firmware's card layout** — `recordings/`, `todos/`, `summaries/`, `files/`, `trash/`, and each recording's `<id>.wav`,
   `<id>.json` and `<id>.txt` — so a card written by it reads as it is. One folder is new: `archive/<YYYY-MM>/`, where
   Archive in Settings moves the recordings older than the newest 100, the open ones apart (APP_ARCHITECTURE §12,
   Archive). Format SD names the card `FOLLOUP`, as the old did, so the build
   turns FatFs's volume labels on (`CONFIG_FATFS_USE_LABEL` in `sdkconfig.defaults`).
5. **Store nothing in NVS until the person decides it** (`[R]`): NVS holds the zone (`[P]` 2026-12-21, "NVS, apply it") and the time override beside it (`[P]` 2026-12-25, "Until a re-sync"). It holds the Wi-Fi
   network joined, its password in plain NVS (`[P]` 2026-12-22, "Plain NVS"), and the Gemini key in plain NVS (`[P]` 2026-12-22,
   "Plain NVS, old's names"), and Welcome's first-run flag (`[P]` 2026-12-23, "Plain NVS, old's names"), each by the person's
   decision (APP_ARCHITECTURE §8). It also holds the Archive news's last mark, `app_state/arch_told` (§15): the approved brief archive_ux1.md (kept outside the repo) says "The last mark told is kept through restarts" (`[P]` 2026-12-30, "25+ can move"). And it holds the cards told of as not seen before, `app_state/scan_told` (§15): "One toast per card" (`[P]` 2026-12-30). The old archive cached its counts there; the index's copy in the flash (APP_ARCHITECTURE §12) replaces the cache. The secrets also follow the
   `secrets-handling` skill.
6. **Give `/sdcard` one owner.** `storage_service` mounts the card at boot and keeps it; every other reader goes
   through it (`RunWithMountedFilesystem`, or `CachedReads` for Scan files). `devices::ProbeCard`, which mounts and unmounts `/sdcard` itself, has
   no caller in the firmware.

### The walk

**A slice is done when a bench walk on real data passes**: the walk writes and reads the card through the ported code, and
reaches each screen the slice turned real by `key` words.

- **The bench has no `archive` (with `scan`, `seed` and `list`) or `card` word** (§6). A walk fills the card by recording through Record, and reads the lists on the glass; the boot log prints the card's mount and its check's time.
- **The walk checks** the counts on Home against the lists, and the banner with no card and with an empty one. It also reads how long a
  read of the card holds the bus: the log prints it, and it must not stall a refresh.
- **Measured on a V1.0 with a 32 GB card** `[MEAS]`: the card mounts at 1342 ms, before the panel at 1594 ms.

### Known gaps of slice 1

**Slice 1 makes Home and the lists live and leaves five gaps open: the first closes with slices 3 to 5, and each
other waits on what it names — a draft and the person's yes, a V2.0 walk, a fix, a reading on the board.**

- **Home, Follow-ups, Notes, To-dos, the Sticky, Vibe check's deck and Settings' storage are live; so is Settings'
  Access point toggle** (The access point), its name, password and address fed by logic (§15). Details opened from a
  live list shows
  the card's recording, found in whichever live list holds it (`FindInLists` in `model.cpp`): a row's day, time,
  kind, words and pin are the same in each. Its pin is the card's `follow_up`, as the old's Details drew it
  (`details_page_coordinator.cpp`), so a follow-up the old completed, `follow_up` cleared, opens with no pin. Vibe
  check's and Details' Transcribe are live (Transcribe).
- **A card the glass cannot use reads wrong.** A mounted card whose check failed, with no index of it in the flash, shows no counts and no banner, even
  in place of a card whose counts Home showed. The glass cannot tell that from an empty archive. A card that is
  in but will not mount reads "No SD card". The log says so. A state for each waits on a draft and the person's yes.
- **Format SD holds the glass on its wait for the whole format**: the FAT format took 19622 to 19845 ms of a
  21889 to 22558 ms request on a V1.0 with a 32 GB card (`[MEAS]`, 2026-12-22). The glass cannot refresh while the
  format holds the bus, so the wait is painted first, and every press is dropped until the outcome (below). On a
  V1.0 the card was asked 1186 and 1193 ms after the yes (`[MEAS]`, 2026-12-22). The wait's frame read "About 25
  seconds. Nothing responds." in three lines, and two downs and an OK sent during the format moved and opened
  nothing (`[FW]`, 2026-12-22). A V2.0 drew the same wait
  (`[FW]` 2026-12-31). Not yet seen: its outcome, touch, and a silent buzzer. Under `P6 Clean-up`, the SSD1677's
  pass, due after the wait's scans, waits for the bus behind the format and logs that wait as its refresh time
  (18760 ms, `[MEAS]`, 2026-12-22).
- **A format worker that never answers leaves the wait up until a restart.** Once the card is asked, nothing gives
  the format up (below, A format waits for its card). Each of the worker's steps (mount, FAT format, label, folders)
  holds the shared bus and the card's mutex with no timeout above SDSPI's own per command, and nothing cancels it.
  A worker stuck holding the bus freezes the glass: LVGL's next frame waits on the bus with LVGL's lock held. A
  worker stuck without the bus leaves the wait standing, and every press is dropped, the power chord's with them, so
  only the reset button or a loss of power ends it; the glass does not say so. A slow card also outlives the
  wait's "About N seconds", which stays on the glass until the outcome.
- **The status task's 8192 bytes of stack are measured only after it drew Follow-ups, Notes and Settings:**
  5064 bytes never used after Follow-ups and after Notes on a V1.0 (the walks of 2026-12-21, `[MEAS]`), and 6176
  to 6184 after Settings with a format's outcome (the walks of 2026-12-22, `[MEAS]`). The marks it logs after a
  card comes or goes and after a listing it draws To-dos for are still to read on the board; To-dos lays out the
  same timeline as Notes, with its box.

### What the port adds to the old

**Two behaviours the earlier firmware did not have, each by the person's yes (`[P]`).**

- **A card put in or taken out after boot is noticed**: the live model reads card detect every 2 s.
  `storage_service::ReconcileCard` tries once to mount a card that came, which is then checked, or unmounts one that
  went. Home is redrawn either way, once, with the card's counts (APP_ARCHITECTURE §12, The check of the card). A card whose mount failed is tried again only once it is taken out and put back
  (`card_detect.h`, which `tests/host/card_detect_test.cpp` checks). A card swapped within one poll keeps its mount
  until the next read fails and remounts. It plays no sound: Home's redraw is the whole answer. The old noticed a
  card only at boot (2026-12-21).
- **The bar's bolt shows while USB is plugged in**, within one 2 s poll of a plug in or out (2026-12-23; §19,
  Welcome's first-run flag and the charger). The old's bolt read the charger's STAT, which a full battery on USB
  holds high.

### The clock

**The zone NVS keeps is applied and the RTC sets the clock at boot; the status bar, Home's date line and Time follow
it.**

- **The zone is kept in NVS and applied** (`[P]` 2026-12-21, "NVS, apply it"). `timezone_service` keeps its name under
  the earlier firmware's namespace `timezone` and key `tz_name`, so a board the old set up keeps its zone, and applies
  its POSIX rule (`TZ`, `tzset`) before it reads the RTC. The catalogue is the old's fifteen, in the order Time's
  dropdown lists them. With none kept, or a name not in the catalogue, it is North_America_Eastern, the old's
  default, which Time calls "Eastern Time". The bench word `clock` names it.
- **The RTC holds local wall time**, as the earlier firmware's did, and the system clock is that wall time in the
  zone. `timezone_service::Init` sets the system clock from it at kBoardUp, before the card, so a recording saved from
  then on has its date. An RTC never set (its oscillator-stop flag), or one before 2020, leaves the clock unset: the
  bar says "--:--" and Home's date line "Date not set". The floor is the local date 2020-01-01, where the rollers
  start on a clock never set (§5), so that start saves in every zone; the old's was the epoch 2020-09-13, which
  refused it.
- **A zone change keeps the wall clock**: the RTC is not written, and the system clock moves by the zones' offset, so
  the bar and Home's date line read as before. NVS refusing the write changes nothing.
- **The minute tick** (`motion.clock-tick`): the status task reads the clock every 2 s and, when the minute turns,
  sets every status bar (`widgets::SetStatusBars`) in one partial refresh of the screen on top; Home's date line is
  redrawn when the day changes. The battery is read as the minute turns, so the two share that refresh (`[P]`
  2026-12-21, "Yes, share the tick"); with the clock unset it is read every 60 s. The tick lands within 2 s of the
  minute.
- **Time's Save** writes the clock itself, with a network joined or not; Sync asks the network (The clock from the
  network, below). A picked zone is kept first (`timezone_service::SetZone`; §17), keeping the wall clock; a zone
  NVS refuses fails the save and keeps nothing. Then the rollers' time, a wall time in the zone in force, goes to the
  RTC and then to the system clock (`timezone_service::SetManualDateTime`), when a roller kept a
  change or the clock is unset. Every bar follows at once. A time the RTC refuses fails the save with the zone kept,
  and Save again writes the same rollers. The old writes the system clock first. A Save of the zone
  alone writes no clock (`[P]` 2026-12-21, "Write only if edited"). On a V1.0 a zone-only Save kept the wall clock,
  the source `rtc` and the zone across a reset, and an edited minute made it `manual` and stayed in the RTC across one
  (`[FW]`, 2026-12-22).
- **One lock** (`s_write_mutex`) covers a manual time's two writes, a zone's change and every read of the local time,
  so the status task never reads the old instant in the new zone.
- **The bench word `clock`** prints whether the clock is set and where its time came from (`rtc`, `manual`, `ntp`).
  It prints whether a time set by hand overrides the network (`override=1`), the local date and time, the zone and
  the bar's words. **`clock set YYYY-MM-DD HH:MM`** sets it through Save's own write, override included, so a walk needs no
  rollers.

### The clock from the network

**Each join asks the network for the time once, unless a time set by hand overrides it, and Time's Sync asks it too;
an answer sets the system clock and the RTC, and the bar follows it. Time's rollers follow only an answer to Sync.**

- **`timezone_service` asks by SNTP** (`esp_netif_sntp_init`, `esp_netif_sntp_sync_wait`), as the earlier firmware's
  `SyncNow` did. The server is the old's: `pool.ntp.org`, or `cn.pool.ntp.org` with the China zone. SNTP is stopped
  after each sync, answered or not, so no later answer moves the clock unasked.
- **A sync waits up to 15 s** (`kSyncTimeoutMs`). The old waited 2 s, but lwIP sends the first request after a random
  delay of up to 5 s (`CONFIG_LWIP_SNTP_MAXIMUM_STARTUP_DELAY`), so most of the old's syncs ended unanswered while the
  answer still set the clock later. The 15 s is chosen, not measured.
- **An answer is written to the RTC as local wall time**, and the source becomes `ntp`. An RTC that refuses the write
  is only logged: the system clock is set, and the next boot reads the RTC's older time. An answer before 2020 is
  refused.
- **A join starts a sync** (`SetNetworkConnected`, told by `live_wifi` at each of the service's events, before the
  display's lock, as the old's `app_shell` told it). Only a change from no network to joined starts one, so a rejoin
  at boot or after a drop sets the clock with no press, no toast and no sound, while no override holds.
- **One sync asks the network at a time**, on its own task, `time_sync`. A Sync pressed once the last sync has closed
  starts a task of its own, which can run beside the first's last steps. Each task holds 6 KB of internal RAM for
  the sync's length, at priority 2. The 6 KB is the old sync worker's size: its comment says SNTP's path overflows
  a 4 KB task. The task logs how much of its stack it never used.
- **4,400 of the 6,144 bytes are never used** after a Sync whose answer ended the override, NVS commit included, and
  4,756 after a join's sync, on a V1.0 (`[MEAS]` 2026-12-25).
- **Sync pressed while a join's sync runs joins it**, and that sync's outcome is told as Sync's. A drop and a
  rejoin while a sync runs join it too, so a sync that then ends unanswered leaves the clock for the next join or Sync.
- **Sync with a network joined** keeps a picked zone (§17), then asks (`RequestSync`); the rollers are not written, as the old's
  `ApplySettingsPatch` skipped them. A zone NVS refuses, or a sync whose task cannot start, is told as "Couldn’t sync
  the time. Try again." at once. A sync with no answer in 15 s is told the same. Sync with no network keeps nothing
  and lands as `TimePhase::kOffline`, a guard the page never reaches: its Sync is disabled then and tells nothing (§17).
- **The outcome lands on LVGL's next pass** (`lv_async_call`, then `LandNetworkTime`), so the sync's task draws
  nothing. Sync's wait ends in "Time synced" or the failure, and an answer moves every bar's clock and, unless the
  page is edited, Time's rollers (§17, The network's time).
- **No switch turns it off.** The old's setup page sets its `enabled` flag; FolloUp's setup page keeps the old's
  logic with no switch (`[P]` 2026-12-25, "remove the toggle"), and the override (below) is the way to hold a time.

### The time set by hand

**A time set by hand overrides the network until Sync** (`[P]` 2026-12-25, "Until a re-sync"; §5). The old had no
override: its every reconnect moved the clock.

- **Save's time, the setup page's Set by hand, or the bench's `clock set`, turns the override on**
  (`timezone_service::SetManualDateTime`). The page sends its `local` (`PUT /api/time`) with `source` `hand`, or with
  none. NVS keeps it beside the zone, under namespace `timezone`, key `time_override`, so it holds through a restart,
  sleep and later joins. NVS refusing the write keeps the override in memory until the next boot.
- **While it holds, a join asks nothing.** Sync asks all the same, and its answer ends the override; Sync with no
  answer keeps it.
- **The setup page's Sync time sets the phone's time and leaves network time on** (`[P]` 2026-12-27, "Leave network
  on"; `SetPhoneDateTime`). It sends `source` `phone`. The clock is written as a time set by hand is, from source
  `manual`, its seconds kept. But the override ends, in NVS too, so the next join asks the network again.
- **A phone's time while a sync waits lets the sync land.** It leaves the count of hand-set times alone, so a Sync
  pressed on Time still takes the network's answer as its outcome: "Time synced", and never a failure caused by the
  page. A join's sync lands the same way.
- **A time set by hand while a join's sync waits wins.** SNTP sets the system clock as its answer lands, so the
  service puts back the clock it last set, run on by `esp_timer`, reads and writes no RTC, and tells the sync as
  failed. The count of hand-set times is taken when the sync is asked; Sync pressed after a hand-set time takes it
  again, so Sync's answer stands. A join's answer that finds the override on is dropped the same way.
- **Set by hand on the page while Time's Sync waits wins too:** Sync then says "Couldn’t sync the time. Try again.",
  and the page's time stands. A phone's time after that Set by hand ends the override but leaves the count moved, so
  the answer is still dropped and the phone's time, run on, stands.
- **Whether Sync asked, and the count, are decided in one step** as the sync closes to joiners (`CloseSync`), once
  its SNTP has stopped. The outcome told and the override's end always agree; a press after that starts a sync of
  its own.
- **NVS is written only when it holds otherwise**, so a second hand-set time writes nothing. A refused write is tried
  again at the next change. A refused clear is logged as an error: after a restart the time set by hand holds again
  until Sync.
- **A restart whose RTC lost the time ends the override**, in NVS too, so the next join sets the clock.

### The clock from the network: tests and walk

**Host tests run the sync, Sync's ask, the override and the landing on stand-ins; a V1.0 set its clock from the
network at each boot and at a press.**

- **`timezone_service_test`** runs the sync on stand-ins for SNTP and its task. A join starts one and Sync joins it;
  no network refuses Sync; an answer writes the RTC from `ntp`. SNTP is stopped after each sync, China has its own
  server, and a task that cannot start leaves nothing running. An RTC that refuses the answer's write leaves the
  clock set from `ntp`.
- **It runs the override too**: a time set by hand turns it on in NVS and a restart reads it back. A join asks
  nothing while it holds, Sync's answer ends it and a failed one keeps it. A time set by hand while a join's sync
  waits beats its answer, with no RTC read, and Sync pressed after that time is the later word. NVS is written once
  for two hand-set times, a refused clear is kept at the next end, a restart with the RTC's time lost ends the
  override, and a join's answer that finds the override on is dropped.
- **`TestPhoneTime`** checks the phone's time: its seconds kept, the override ended in NVS, and the next join asking.
  Sync pressed before it still succeeds, an override included, and a refused one leaves the override on.
- **`live_model_test`** checks Save on Wi-Fi keeping the rollers' time and asking nothing, Sync asking the network, a
  second Sync and a Save waiting, and Sync with no network landing offline. It checks that nothing is drawn on the
  sync's task, and each outcome reaching Time and the bars on LVGL's pass. `live_wifi_test` checks that each event
  tells the service.
- **The checks catch their faults**: 7 faults put into the three sources one at a time, such as a later join dropping
  the press's ask or SNTP left running after no answer, each failed a check (2026-12-22).
- **On a V1.0** (`[FW]` 2026-12-22): after a reset the clock is set from the network 3 to 5 s after the address
  comes, and `clock` says `source=ntp`. On Time, the press that asks the network (Save, before Sync) says "Time
  synced" and the rollers move to the network's minute. No panic. Not yet seen: a sync with no answer, a China zone,
  and a V2.0.
- **The override walked on a V1.0** (`[FW]` 2026-12-25): `clock set` an hour ahead gave `override=1`. After a reset
  and a join, the clock stayed an hour ahead from the RTC. The log said "network time not asked: a time set by hand
  holds until Sync", with no network set. Time's Sync then said "Time synced" with the network's time and
  `override=0`. Not yet seen: Sync disabled with no network (the face, the keys stepping over it, a drop and a join while Time is open), and a V2.0.
- **Not checked by a host test**: an answer before 2020, refused (the host's `time()` is the real clock), and the
  network's seconds reaching the RTC, since `devices::SetClock` has no host build.

### The lists

**Follow-ups, Notes and To-dos read the card: one listing of the archive becomes each list's days and rows, and
their writes go to the card and show at once.**

- **The rows** are the old's (`follow_up_page_coordinator.cpp`, `notes_page_coordinator.cpp`,
  `todos_page_coordinator.cpp`, `BuildGroups`), in `live_lists.cpp`, which `tests/host/live_lists_test.cpp` checks.
  Follow-ups holds every recording with `follow_up` or `follow_up_completed` (§5); Notes the kinds Note and Idea, with
  no box; To-dos the kind To-do. Follow-ups' and To-dos' boxes are the archive's `Done`: a To-do by `completed` or
  `follow_up_completed`, a Note or an Idea by the second alone. A Notes or To-dos row's pin is `follow_up`
  (`live_lists::Kind`).
- **The order:** the days newest first by the local date each recording is dated; in a day, the newest first by
  the save's instant. Recordings with no clock stand after the timed ones, newest first by the number their id
  carries, `rec_<seconds since boot>_<microseconds>` (`[R]`): the old sorted them by the file's time, which a write
  moves, so a ticked row would jump. The count restarts at each boot, so two such recordings from different
  boots can stand out of the order of their making.
- **The day headers** (`live_rules::DayLabel`): "Today", "Yesterday", "Sat 28 Nov" in today's year,
  "Wed 26 Nov 2025" in another. With the clock not set, every day has its year and none is "Today". A day after
  today, a clock set back, has its date, never "Tomorrow".
- **A recording saved with no clock** stands in a last day headed **"Date not set"**, Home's words for the same
  fact, and its row's time reads **"--:--"**, the status bar's and the old's (`[R]`: no new words, the port being
  logic alone, `[P]` 2026-12-21, "focus on the logic port"). The old headed it "Today". It most likely comes before
  any dated one, so it stands last. Details opened on it is titled "Details" and says "Time not set" (§13).
- **The time** is the save's instant in the zone applied now (`timezone_service::LocalTimeOf`, under the time
  service's lock), "9:15 AM". **The length** is whole seconds, rounded, "1 s" at least (`live_rules::DurationWords`).
  **The kind** is `KindWords`' (`model.h`): a Task is "To-do". A transcript, trimmed, is the row's words; none, the audio
  glyph.

### The lists' writes

**A write changes the lists in place and answers at once. While the archive's index stands, the lists are listed again
only for a row a write adds to a list, from the index with no read of the card**. A write the index cannot follow
makes a check of the card due. The status task lists the card for it at its next poll, and a check that fails leaves
the lists as the write changed them (APP_ARCHITECTURE §12, The check of the card).

- **Mark complete and Mark incomplete**, from Follow-ups or To-dos, are one write (`SetDoneFrom` in `live_model.cpp`,
  `MarkRecordingCompleted`). The box changes in place in both lists, and the other screen shows it when next on top.
  The archive sets a To-do's `completed` and a follow-up's `follow_up_completed` together (`SetDone`). Walked on a
  V2.0 `[FW]` 2026-12-31: a to-do marked in Follow-ups is ticked and struck in both lists, and Home's tracker goes
  from 7 to 8 of 38. Mark incomplete in To-dos clears the box and the line in both, and the tracker is back at 7.
- **A completed follow-up keeps `follow_up`**, so its row keeps its place and Home's badge still counts it (§5). The
  old cleared `follow_up`. The archive counts a recording with either flag, so a card the old wrote counts its
  completed follow-ups too. A mark on one of those sets `follow_up` again, and the lists are listed
  again for its pin.
- **Follow up and Remove follow-up**, from Notes or To-dos, set or clear the pin (`MarkRecordingFollowUp(id, pinned)`),
  the kind kept. A to-do keeps its done state, and a Note or an Idea starts open, as the old's did (`SetFollowUp`).
  The pin changes in place; a follow-up removed leaves Follow-ups' list in place, and one added joins it at the next
  listing. An idea followed up leaves Vibe check's deck in place; an idea's follow-up removed joins the deck at the
  next listing.
- **Make it a to-do** makes the kind To-do (`UpdateRecordingTag`), as the old did. The row leaves Notes' list and
  Vibe check's deck in place and joins To-dos' at the next listing, which also gives Follow-ups' row its new kind.
- **Delete** moves the recording's files to the card's `trash/`, as the old did, and its row leaves every list in
  place.
- **A write** runs on LVGL's task (rule 3), changes the lists the screens read in place and answers at once: no card,
  `kNoCard`; a recording not in the asking screen's list or a write the card refused, `kFailed`, nothing changed. A
  list changed under a screen other than the one that asked is drawn when that screen is next on top.

### The lists' listings

**The status task lists the card once for all three lists, off LVGL's task, and a screen draws a new list only when
it is on top.**

- **Listing the card** happens off LVGL's task, once for all three lists. At boot it runs on the main task from the
  index the boot's check brought in step, so the lists open on the card's rows. After that, the status task lists the card
  at its next 2 s poll once the lists are due. What makes them due is an archive event the screens did not cause, a
  check of the card asked for, a card coming or going, the day turning, the zone saved, or a write that adds a row. Any other write's own event leaves them not due while the
  index stands (The lists' writes). A listing reads the archive's index, after a check of the card when one is due
  (APP_ARCHITECTURE §12). The task builds the new lists aside, with no lock held, then swaps in each that differs under
  the display's lock. A listing begun before a write
  landed is dropped and listed again at the next poll. A listing that fails keeps the last good lists and is tried at
  the next two polls, then not until the next change.
- **A listing's time** is in the log. At boot, the three lists took 373 ms on a V1.0 for a card of 21 notes and 11 to-dos;
  Follow-ups' list alone took 260 ms for 24 and 272 ms in an earlier walk, all 2026-12-21 `[MEAS]`. A later listing
  on the status task took 312 to 1082 ms, slower while the card is written or the day changes; 437 ms for the three
  lists after a Follow up, and 1082 ms just after a batch of seeded recordings reached the card. The log line gives each list's days and Vibe check's ideas.
- **A list's screen is redrawn** only when its new list differs and the screen is on top with no overlay over it;
  covered by Details or under a sheet it is marked stale and drawn at its return or once the overlay closes, the
  focus kept on its recording. A list a write already changed in place draws the same after the listing, so costs no
  refresh. The listing is read before the clock's tick and both land under one hold of the display's lock, so at
  midnight the new day headers and the clock share one refresh.

### The Sticky's follow-ups

**The Sticky opens on the card's open follow-ups, built as it opens from Follow-ups' list in memory, never from a
listing on LVGL's task.**

- **Which follow-ups:** the rows of Follow-ups' list with `follow_up` set and the box not ticked, in that
  list's order (`live_lists::StickyList`, which `tests/host/live_lists_test.cpp` checks). The old's
  `BuildFollowUpStickyItems` (`app_shell.cpp`) kept `follow_up` alone, and its Mark complete cleared `follow_up`, so a
  completed follow-up left its Sticky. Here Mark complete keeps `follow_up` (§19, the lists' writes), so the completed are left out by
  their box (`[R]`); a to-do marked done in To-dos is one of them.
- **The order** is Follow-ups' (§19, the lists): the days newest first, the newest first in each. The old sorted by the
  save's instant alone, or the file's time with none; the two differ only for a day dated in another zone and for a
  recording saved with no clock, which stands last here.
- **Each follow-up** is its row's: the day's header as its date, "Today" or "Sat 28 Nov", the time, the length, the
  kind, and the transcript, trimmed, or the audio glyph. With no transcript the card says the approved "No transcript";
  the old said "Audio only follow-up item." (`[R]`: the approved words, `[P]` 2026-12-21, "focus on the logic port").
  A row being transcribed says "Transcribing…" (Transcribe).
- **None open** shows the approved empty page, "No SD card" with no card; the old showed a toast in place of the card.
- **Built as it opens**, on LVGL's task, from the list the screens read (`Sticky()` through `LiveSticky`): no card is
  listed there (rule 3), every write already shows, and the old's listing at each opening is not needed. A follow-up
  shown reads its whole words from the card (Whole words, below). The Sticky's
  list copies its strings, so a listing that swaps Follow-ups' list while the card is up changes nothing on it. The
  card points at that copy, and `sticky::Open()` reads `Sticky()` only when no card is up, so the copy is never
  rebuilt under it (`sticky_lvgl_test`, `TestLiveReadOnce`). It shows what it opened on until it closes, as the
  old's did. A follow-up just added from Notes or To-dos joins it at the next listing, as it joins
  Follow-ups' list.

### Vibe check's deck

**Vibe check deals the card's ideas still to check, one at random, from a fourth list the same listing builds; its
writes go to the card as the other lists' do.**

- **Which ideas:** the recordings of the kind Idea with neither `follow_up` nor `follow_up_completed`, the old's
  `IsIdeaCandidate` (`vibe_check_page_coordinator.cpp`), in Follow-ups' order (§19, the lists). They are
  `live_lists::Kind::kIdeas`, listed with the other three lists in the same pass, so the deck costs no listing of its
  own. Each idea is its row's: the day's header as its date, the time, the length, and the transcript, trimmed, or
  "No transcript". The idea on show has its words whole from the card (Whole words, below).
- **The counter** is the number of ideas in the deck (§5). One deleted or followed up counts it down, one saved
  counts it up. `live_lists::IdeaDeck` holds the deck, and `tests/host/live_lists_test.cpp` checks it. A session
  begins as the screen is built (`BeginIdeas`), as the old's `PrepareForShow` did: the idea on show reads its words
  from the card again. On a V2.0 a Refresh left the counter at 26 and a Follow up took it to 25 (`[FW]` 2026-12-31).
- **The idea on show** is picked at random as a session begins, and kept while it stays in the deck. When it leaves,
  another is picked at random. **Refresh** picks at random and never the same: a pick that lands on the one on show
  takes the next one round, as the old's `SelectRandomIdea` did. With one idea it changes nothing (§5). The random source is the chip's
  (`esp_random`).
- **Delete** deletes the recording (`DeleteRecording`), its files to `trash/`, and it leaves every list in place.
  **Follow up** makes it an open follow-up (`MarkRecordingFollowUp(id, true)`), the old's `PinCurrentIdea`, the kind
  kept. The idea leaves the deck, Notes' row gets its pin, both in place, and it
  joins Follow-ups' list at the next listing. Each answers as the lists' writes do (§19, the lists' writes), and the
  screen tells the approved toasts: the old's "Couldn't delete -- try again" and "Couldn't follow up -- try again"
  are not used (`[R]`: the approved words, `[P]` 2026-12-21, "focus on the logic port").
- **A write names its idea by a copy:** Vibe check keeps its own copy of the id that Delete's dialog asks about
  and that Follow up acts on (`vibe.cpp`'s `acting`, as Notes' and To-dos' do). A listing that rebuilds the deck
  while the dialog is up cannot change which recording goes (`vibe_lvgl_test`, `TestLiveDeck`). The model's writes
  copy the id too before they remove a row, as a row's own string dies with it (`live_model_test`, `TestVibe`).
- **A deck changed by a listing** is drawn at once when Vibe check is on top. Under the Delete dialog or a sheet it is
  marked stale and drawn when the overlay closes (`vibe::DeckChanged`, `vibe::ShowIfStale`), as the lists' screens
  are (§19, the lists' listings).
- **Transcribe is enabled** on an idea with no transcript while Wi-Fi is joined, Gemini is ready and no transcription
  runs; otherwise the approved line under "No transcript" names what holds it back (§10). It goes through the session (§19, Transcribe). An
  idea with its transcript has no Transcribe.

### Whole words

**A recording shown whole — Details, the Sticky's follow-up, Vibe check's idea on show, and Summarize's sources —
takes its words from its `.txt` on the card as it is shown, one file in one hold of the bus.** The index holds only a
snippet: the transcript's first 64 characters, and "…" when that cut it (`archive::SnippetOf`). A list's row shows at
most 27, so a row reads as it would from the whole words. A screen whose read fails shows the snippet, whose "…" says
there is more (`[P]` 2026-12-31, "Snippet with … (Recommended)").

- **The read** is `recording_archive_service::ReadTranscript`: the index's folder for the recording first, then the
  other, up to `kMaxTranscriptBytes`, 64 KB, twice the 32 KB Gemini may answer with (Transcribe). It refuses at once
  with no card or while Format SD runs. A file missing, empty, over the cap or unreadable is a failure, never retried
  after a remount, so a bad file never costs a check of the card (APP_ARCHITECTURE §12). Its log names no words.
- **Details** reads at each Open of a recording with a transcript, and again when a transcript lands in it, the words
  just written (`model.cpp`'s `ReadWhole`). The list's row takes their snippet, as the next listing gives it, so that
  listing draws nothing again.
- **The Sticky** reads a follow-up the first time it is shown after the Sticky is built (`StickyTranscript`,
  `live_lists::StickyList::Whole`), and keeps the answer, a failure too, until the next opening.
- **Vibe check** reads the idea on show once while it stays on show in a session (`live_lists::IdeaDeck::SetReader`).
  Refresh to another idea reads that one; coming back to it, a new session, or the card out and in reads it again. A listing that takes
  the idea on show away has the next one read on the status task, under the display's lock, as it redraws the deck.
- **Summarize** reads each transcribed recording in its window on the `summary` task (`CollectSourceEntries`). One
  whose file does not read is left out and counted as missing in the summary's metadata, beside the audio-only ones:
  a snippet is never sent. With none read, the summary fails as `storage_read_failed`, which the screen tells in its
  generic sentence. `CountSources` reads no card and counts by the index, so it still counts such a recording.
- **An audio-only recording reads nothing**, and no read under the display's lock takes more than one file (rule 3).
- **A read is a card operation** (`RunWithMountedFilesystem`), so for its one hold the card reads busy, as during
  any write or listing: a hold of OK landing in it is refused (`kStorageBusy`). Summarize's reads take one hold a
  source, with the card free between them. Summarize keeps reading the card, though it costs a busy card's refusals
  for as long as the reads run (`[P]` 2026-12-31, "Keep the reads (Recommended)"): a summary of the index's words
  would summarize snippets.

#### Whole words: walk and host tests

**A screen's read takes 3 to 72 ms on a V1.0, longer when it waits for the bus** (`[MEAS]` 2026-12-30, 208 recordings,
the bench build). A V2.0 drew Details, the Sticky, Vibe check and a summary, with its reads not timed (`[FW]`
2026-12-31).

| Read | Bytes | Time |
| --- | --- | --- |
| Details, two Opens | 42 and 90 | 3 and 61 ms |
| The Sticky, opened and two of its Nexts | 57 to 73 | 28 to 72 ms |
| The Sticky, a third Next, just after a `P6 Clean-up` pass | 38 | 255 ms; the time counts the wait for the bus, likely the refresh's `[?]` |
| The Sticky, Previous to a follow-up already shown | none | No read |
| Vibe check, opened, Refreshes and opened again, in two walks (the second 2026-12-31) | 40 to 73 | 8 to 72 ms; an idea come back to is read again |
| Summarize on Notes, 143 sources | 8 to 90 | 4 to 732 ms, the median 51 ms; 8.1 s together |

After the walk LVGL's task had 860 B of its 8,192 never used, against 776 to 840 B before the reads; `live_status` had
6,256 B, and `summary` 3,636 B.

| Host test | What it holds of the reads |
| --- | --- |
| `archive_test` | Both folders, the cap and its edge, an unreadable file, no card, a format running; the snippet's cut |
| `live_lists_test` | The Sticky's and the deck's reads, each kept; the deck's read again after an audio-only idea or the card out |
| `live_model_test` | Details, a transcript landing in it and its snippet in the row, the Sticky and Vibe check through the live model |
| `summary_service_test` | The prompt's words from the card; one that does not read left out and counted as missing, and the failure with none read |
| `sticky_lvgl_test` | The card's words on the glass, on three pages, and the snippet with its "…" when a read fails |

The world stand-ins answer from `world::card_words`, else the listing's transcript, and list each recording by its
snippet, so every approved frame is unchanged.

### Settings' storage and Format SD

**Settings shows the card's free space as the old's Settings read it, and Format SD formats the card on the storage
service's worker; its outcome empties the archive, as the old's app_shell did.**

- **The status** is the card's free space and fill (`GetStorageStats`), read on the status task, never on LVGL's:
  at boot, then after each change that makes the lists due, a card come or gone or an archive event.
  The free space is the old's `FormatStorageBytes` (`live_rules::FreeWords`): one decimal of the largest unit it
  fills, in 1024s, "28.4 GB free", down to whole bytes. The card shows only when it is in, mounted and its space
  read, the old's `has_sd_card`; otherwise "No card". The space is not read while a write or a format holds the
  card, as the old's Settings did not: the reading stays due and the last one shows until it is read.
- **A new reading** is drawn at once when Settings is on top. Under the dialog it is marked stale and drawn when
  the dialog closes, and a screen over Settings shows it at Enter (`settings::StorageChanged`,
  `settings::ShowIfStale`), as Vibe check's deck is. The same reading draws nothing. `live_wifi::Start` calls
  `StorageChanged` too (§4, boot window).
- **Format** starts at the yes: the wait toast with its seconds, Format SD disabled (§15), and every key and touch
  dropped (`lvgl_display::HoldInput`). The seconds are `live_rules::FormatWaitSeconds` of the card's size, set once:
  760 ms a GiB, from the slowest request (22558 ms, 30421 MiB), rounded up to the next 5 s. The format holds the
  SPI bus the glass shares, so the card's worker is asked (`RequestFormatSdCard`) only once the wait is whole on the
  glass (`lvgl_display::AfterNextFrame`, which draws the screen again if no frame came in 3 s). A card out or not ready at
  the yes fails at once, as no card when it is out (the old's app_shell mapping); one that refuses later fails the
  same way on the status task. The status task ends the worker's outcome once the worker lets the card go, reading
  the space again, so Settings draws both in one refresh, in §15's toasts. Presses act again with the outcome,
  however long the card takes; only a format that never asked the card is given up at the bound (below). Nothing
  leaves Settings meanwhile (below).
- **After a format** the archive is empty, counted with no read (`ResetForFormat`; APP_ARCHITECTURE §12). Its event lists the card again
  and redraws Home, which invites the first capture. The summaries go with it, as the old's reset of
  `summary_service` did (Summarize, below).
- **After a failed format** the card is checked, as the failure may have wiped the card all the same; the
  old kept its counts.
- **An outcome ends only a format the live model started**, once; an outcome with no format running is dropped.
- **The default folders are made below the mount point**, each after its parent. The old made each path from "/",
  the mount point too, and ESP-IDF 6.1's FAT driver answers a `mkdir` of its volume's root with EINVAL: the first
  V1.0 walk's format wiped the card and then failed there (2026-12-22, `[FW]`). `storage_service_test` runs the
  worker inline with a `mkdir` that answers so.
- **While the card formats** nothing starts a listing or a read of it, and a write a screen asks for fails at once, as one the
  card refused: the format holds the card for seconds, which the write would otherwise wait out on LVGL's task.
- **Access point** is live (The access point, below). `live_model_test`, `TestSettingsStorage`.

#### Only the format's own outcome ends it

**A card operation that ends while a format runs leaves the card reading as formatting, and tells no event**
(`storage_service`). It may hold the card as the format is asked for, or get in between two of the format's steps. The
card also reads as busy from the moment the worker begins the format. If the operation's end counted as the format's,
the Sticky could power off, sleep or take a second format midway. `FormatOutlastsOtherOperations` in
`storage_service_test` runs both cases `[HOST]`. Neither is walked on a board.

#### Nothing leaves Settings while a format runs

**From the yes to the outcome nothing leaves Settings, covers it or locks the Sticky** (`folloup::Formatting`;
`[P]` 2026-12-28, "This should not be possible during a SD format", §5). The wait says so: "Nothing responds."
**The same holds while recordings archive** (`[P]` 2026-12-30, "Blocking, like Format SD", §5): every hold below,
`folloup::NothingResponds()`, covers both (`TestArchiveWait` `[HOST]`).

- **Every press** is dropped at the watcher with no tick (`HoldInput`, `PressDrop`): the double press that locks,
  Back and the footer's tiles, a swipe, a hold of OK, and the power chord, whose dialog also refuses while the card
  formats (`CardBusy`). The bench's `key` words are dropped the same way. A dropped press does nothing and sounds
  nothing (`TestFormatWait` `[HOST]`; `key_rules_test`'s `TestPressDrop` `[HOST]`; the walk of 2026-12-22 `[FW]`).
- **The wake word** stops listening, and a phrase heard as the format began is dropped (`hands_free_rules::Listen`).
  A recording never starts, whatever asks: `record`'s `StartClip` refuses, silent, as for an OK down before the yes
  and held past it. The card's own rule is not enough: the card reads in before it is asked to format and again
  once its worker lets it go, before the outcome lands (`TestFormatHoldsVoice` in `settings_lvgl_test`,
  `hands_free_rules_test` `[HOST]`).
- **The bench's `route`** answers `@route <id> busy` and moves nothing (`TestRouteWhileFormatting` in `folloup_lvgl_test` `[HOST]`).
- **Sleep** never comes: auto-sleep and the bench's `sleep now` are held off from the yes (`NothingResponds()` in
  `auto_sleep`'s `HeldBy`; `[P]` 2026-12-28, "Close it", §5), and while the card formats by `live_sleep`'s `Busy`
  too. Before the card is asked, the panel's sleep would take `AfterNextFrame`'s one slot from the ask, and the
  format would never start; `sleep now` goes through the same hold-off, which drops it (`TestFormatHoldsSleep` in
  `auto_sleep_lvgl_test` `[HOST]`). Auto-sleep never locks.
- **Nothing else** raises an overlay or moves the stack on its own: a toast or the status line's news draws over the
  screen and leaves it on top. A transcription's outcome or an access point failure can replace the wait for a
  moment, and the wait comes back after it (`[P]` 2026-12-28, "Leave as is", §5).
- **Not closed:** the hardware's own ways off, the reset button (K4) and the power pulled
  (STICKY_HARDWARE_SPECS §4.4), and a worker that never answers (above, Known gaps of slice 1).

#### A format waits for its card

**Once the card is asked to format, nothing gives the format up: the Sticky waits for the card's own outcome,
however long it takes** (`[P]` 2026-12-28, "Wait for the card", §5). While the worker runs, a slow card and a stuck
one look the same, and a failure told before a later success would be false.

- **The outcome** is told as ever: "SD card formatted" or the matching failure, with its sound. Every hold of the
  format lasts until it lands: presses, the wake word, `StartClip`, `route` and sleep (above). `AskCardToFormat`
  clears the ask under the display's lock, and `GiveUpFormat` acts only on an ask still due under the same lock. So
  a worker that lets the bus go just before it tells, at the bound, is never told as failed
  (`TestFormatSdWaitsForCard` in `live_model_test`, `TestFormatWaitsForCard` in `settings_lvgl_test` `[HOST]`).
- **A format that has not asked the card by its bound** is given up as failed (`GiveUpFormat` on the status task;
  `[P]` 2026-12-28, "It should fail and give up, show a toast and allow the user to ether try again or move on",
  §5). The bound is three times its estimate after the yes, at least 2 min. The wait's frame never became whole, so
  the card is untouched. It shows "Couldn’t format the SD card. Try again." with its sound and 5 s, and Format SD is enabled.
  Every press, the wake word, Record and `route` act again (`Formatting()` false; `[R]`, §5). The card is never
  asked after, and Format SD runs again at once (`TestFormatSdNeverAsked` in `live_model_test`,
  `TestFormatGivesUp` in `settings_lvgl_test` `[HOST]`).
- **The give-up's lock** waits only behind a frame already waiting on the bus: no format worker holds it then.

### Scan files' live side

**The press holds input, the engine reads on its own task, and a timer on LVGL's task lands what it tells** (APP_ARCHITECTURE §12, Scan files; the screen is §15, Scan files).

| What | How it is built |
| --- | --- |
| The start | `StartFileScan` holds input and calls `archive::StartScan` once the press's frame is whole (`AfterNextFrame`), so the scan's first hold of the shared bus does not delay that frame. |
| The numbers | The scan's handler runs on `arc_scan` with no LVGL lock and only notes them. `PollFileScan`, an LVGL timer of 100 ms that lives from the press to the outcome, steps the count on the glass at most every 5 s and lands the outcome. The status task has no part in it: its poll is 2 s, and it waits on the card. |
| The panel's turn | A V1.0 scan preset draws a small change in about 12 scans (STICKY_EPAPER_WAVEFORMS §4.2), each taking the shared bus. Under the default preset `RefreshBusy` is false, and the handler waits for nothing. With the engine's 50 ms rests alone the panel gets about one scan a hold, so a frame takes 10 s or more to be whole (`[D]`). So before each hold the handler waits for them (`RefreshBusy`), 1.5 s at most, never after a Stop nor at the end. |
| Stop opens | Once the frame that shows it is whole (`AfterNextFrame`), logged as "Scan files: Stop takes presses". |
| A press begun on "Stop" as the scan ends | It reaches nothing (`DropStalePresses`): OK and a finger are judged by when they went down, until the frame that turns the button back is whole, or 100 ms with no frame. This holds on every control. UP and DOWN pass. |
| The one control let through | `HoldInput` takes a `HeldControl`: Stop's place and whether it is ringed. The watcher passes a finger inside it, and a key only as the router would use it, one first press to ring it, then OK; OK with UP down is the power chord and never passes (`InputHold`, `key_rules.h`). The group's focus is frozen and the view held (`HoldSectionView`). |
| What else is refused | `NothingResponds()` covers a scan as it does a format: Record, the wake word, `route` and sleep. The card reads as busy only inside a hold of the bus, so in the scan's rests this keeps a recording out, and the hold on input keeps the chord out. |
| A scan that cannot start | A task that fails to start is told as failed. One never asked to start within 2 minutes, the press's frame never whole, is given up as failed. Either way input is let go. |
| Not closed | The reset button and the power pulled, as for a format (above). |

`TestScan…` in `settings_lvgl_test`, `TestInputHold` in `key_rules_test`, `TestRouteWhileScanning` in `folloup_lvgl_test`, `TestScanHoldsSleep` in `auto_sleep_lvgl_test` and `input_lvgl_test`, on the real `input.cpp`, pin it `[HOST]`. These times are a V1.0's under `P6 Clean-up` (`[MEAS]` 2026-12-31). With no sectors kept, "Stop" took presses 2.0 to 2.9 s after the scan's press. The outcome's toast came 0.25 to 0.35 s after the scan ended, or 0.8 s beside a clean-up refresh. With the sectors kept, a scan of 214 recordings ends 1.9 s after its press, so "Stop" is for a fuller card.

### The microphone

**`microphone_service` and `pdm_mic` come over with the old's names, and `microphone_service` is the one owner of the
microphone: the console's listener goes through it too.**

- **The owner is `microphone_service`** (`[P]` 2026-12-22, "Yes I approve"). How it holds
  the microphone, one user at a time, is STICKY_HARDWARE_SPECS §4.2's. `devices` keeps its listener's functions and
  signatures, which the console's `sound band` uses, and each goes through the
  service. Two owners would each allocate a channel on GPIO19 and GPIO20 and race `PDM_EN`. The arrow is `devices` →
  `microphone_service` → `pdm_mic` → `board_config`; the service names no `devices`, so there is no cycle
  (`esp_idf.py check`, 0 hits). The reverse, the service on `devices`, is refused: the old's recording service would
  reach the board through a feature's component, and `pdm_mic` would stay a second driver.
- **The one-user claim is atomic** (`microphone_service::Enable`; its mechanics are STICKY_HARDWARE_SPECS §4.2's).
  Three callers can ask for the microphone. The console's `sound band` runs on the console's task. The bench's capture runs on the task
  `mic record` starts. Record's hold arms `recording_service` on LVGL's task (The recording, below).
  A refused caller never waits on LVGL's task and never shares the channel. Each caller disables only after its own
  `Enable` answered OK. `microphone_service_test` fails on the old's shared `Enable`, which answers OK to both.
- **What is kept of the old:** `Init`, `Enable`, `Disable`, `ReadSamples`, `CalculateLevelPercent`,
  `LastInputLevelPercent`, `LogDebugStatus`, 16 kHz, `PdmMic`'s channel (six descriptors of 240 frames, mono, the PCM
  slot format) and the level as the mean of the absolute values against 32768. **What changes:** the pins come from
  `board_config.h` (`kPdmClk`, `kPdmData`, `kPdmEn`), not the old's `sticky_board_config.h`. `PDM_EN` is set and never
  configured, with no `gpio_config` (STICKY_HARDWARE_SPECS §4.2). Its lead over the clock is `kMicPowerSettleMs`,
  20 ms, not the old's 10. `Enable` is the atomic claim above, not the old's shared one, and `Disable` releases it.
  **What the port adds:** `IsEnabled`, the claim as a status line reads it, and `DiscardMs`, which reads and
  drops a start's milliseconds and leaves the level alone, so a level and a capture both start after
  `kMicLevelSettleMs` (200 ms).

### The microphone's bench words

**Four words let another machine play speech at the board, record it, hold OK as a person does, and read a clip back
over the console.**

- **The bench words**, registered with `app_hooks::OnConsoleWord` from `folloup::Install`, beside the live model (`mic_bench.cpp`), for a
  walk in which another machine plays speech at the board:
  - **`mic record <ms>`**, 500 to 10000: take the microphone, drop 200 ms, capture `<ms>` of 16 kHz mono into one PSRAM
    buffer, let it go. Each accepted record takes the next number, 1 after boot, and its lines carry it, so a script
    never takes an earlier run's line for this run's. It prints `mic: recording #<n>` the moment the capture starts, so
    the speech starts on that line; then `mic: recorded #<n> <samples> samples in <ms> ms, level <percent>%, peak <abs
    peak>`, then `mic: stack <bytes> bytes never used #<n>`, then `mic: ready #<n>`. `ms` is the length asked,
    `samples` the length held, 16 a millisecond. A failure prints `mic: failed #<n>: …` in the recorded line's place,
    and the stack and ready lines follow; a microphone held by a listener prints `mic: busy: …` there. A refusal
    while a capture runs prints `mic: busy: a capture is running` and no ready line, which the capture's own prints.
    The capture runs on a task of its own (`mic_record`, 4096 bytes, priority 4, above the refresh's scan task and under
    the input watcher), blocked on the DMA, never on LVGL's task and never under the display's lock.
  - **`mic dump`**: `@mic begin <samples> 16000 #<n>`, n the run that filled the buffer, then the buffer as little-endian int16 in base64 lines, each
    `@mic`, a space and 76 characters (57 bytes) except the last, then `@mic end <crc32 of the raw bytes, 8 lowercase hex>`. The CRC
    is `esp_rom_crc32_le(0, …)`, chained across the lines, which equals zlib's `crc32` of the bytes (checked in the walk
    below). The buffer stays until the next record; `mic dump` with none prints `mic: nothing recorded`.
  - **`mic dump <id>`**: the same frame of the recording the card holds under `<id>`, read back through the archive
    (`LoadClip`), as run 0: `@mic begin <samples> <rate> #0`. With none it prints `mic: no recording <id>`.
  - **`mic hold <ms>`**, 1100 to 12000: holds OK for `<ms>` through the keys' own queue
    (`lvgl_display::PressButton`'s `hold_ms`), as `key hold` does for 1.1 s. Past 1 s Record has its hold, so the
    recorder runs for the rest, to the 10 s cap at most. It prints `mic: holding <ms> ms`, then `mic: held <ms> ms`
    once OK is up.
  - **`mic`** prints the service's status (`LogDebugStatus`), the recorder's with its capture task's stack never used,
    the buffer's samples, whether a capture runs and how many runs there have been.
- **The dump is slow**: the console is 115200 baud, about 11.5 KB/s, so the dump of a capture takes four times its
  length: 16.2 s for 4 s (`[MEAS]`, 2026-12-22), about 40 s for the 10 s most. A line is printed whole, but a log line
  from another task can land between two; a walk checks the CRC and asks again. The dump yields one tick every eight
  lines: the console's UART writes poll, so a long run of lines starved the idle task on its core and the task watchdog
  fired 6 s in, writing into the middle of a line (`[MEAS]`, 2026-12-22, the first dump).

### The microphone's walk

**A V1.0 heard the Mac's speech and the buzzer through the one owner, and read each dump back with its CRC; a V2.0 is
still to walk.**

- **Speech from the Mac** (`[MEAS]`, 2026-12-22, `tests/bench/speak_record.py`, the Mac's volume at 94 and its
  speaker beside the board's bottom edge). The phrase is played at the board while `mic record` runs. The default
  voice's 5 s clip stood 27.9 dB over the room, its envelope following the phrase's at 0.79; Samantha's 6 s clip,
  22.7 dB at 0.77. Both passed, and the Mac played the first back. A control with the phrase at volume 0 read
  1.6 dB at 0.21 and failed, as it should. The bar is 12 dB and 0.5 (build-run-test → The microphone).

- **Walked on a V1.0** (`[FW]`, 2026-12-22): `mic record 4000` printed the three lines, 64000 samples; `mic dump`
  gave 2248 lines whose CRC-32 matched zlib's of the decoded bytes, twice, on two different captures. The buzzer's
  error, success and recording-start sounds played at 0.5, 1.5 and 2.5 s into a capture. The samples held each as a
  burst at 0.6, 1.7 and 2.7 s, peak 5249 (`[MEAS]`). `sound band` read through the same owner, the room at 47.7 and 57.0 RMS and
  4 kHz the loudest of its twelve pitches (STICKY_HARDWARE_SPECS §4.2 holds the figures). Not yet seen: a V2.0.
- **The claim, raced on a V1.0** (`[FW]`, 2026-12-22): `mic record 5000` and, about two seconds later, `sound band`.
  The capture ran whole, `mic: recorded #1 80000 samples in 5000 ms, level 4%, peak 2139`; `sound band` got a refusal at
  once, `devices: StartListening: the microphone is not free, or PDM open`, and printed "the microphone did not
  answer". Neither failed mid-run.
- **The capture task's stack** (`[MEAS]`, 2026-12-22): 2028 bytes of the 4096 never used on the first record after boot,
  which also ran `microphone_service::Init` on that stack, and the same after a 10 s capture. The size stays at 4096.
  `mic dump` after the 10 s capture began `@mic begin 160000 16000 #2` and its CRC matched zlib's.
- **A capture holds a slow offset, which the level meter counts as sound** (`[MEAS]`, 2026-12-22). A quiet room's
  samples have a mean near 1900 falling to 1400 over 4 s, with a spread of about 50. So the old's level, the mean of
  the absolute values, reads 4 to 5% in a room with no speech. The port keeps the old's level, which the walk's `level`
  prints. The recording's speech check takes each window's peak from its mean, so the offset is no speech there (The
  recording). Its cause is not known: STICKY_HARDWARE_SPECS §10 holds it open.

### The microphone's host tests

**Three host tests hold the microphone's service and its bench words on the computer, with no board.**

- **The service.** `microphone_service_test` runs the service against a stand-in for `pdm_mic`. It checks the pins
  and the 20 ms it builds the driver from, the level, and `DiscardMs`' 3200 samples for 200 ms and its ends. It checks
  the claim too: a second `Enable` is refused, even one that arrives during the first's lead, and a failed `Enable` or
  a `Disable` lets it go. Six of its checks fail with the claim off.
- **The bench words.** `mic_dump_test` checks the base64 against RFC 4648, and the dump's framing and run
  number. It decodes the dump back to the samples and checks its CRC. It checks the recorded line and the
  bounds of `mic record`'s and `mic hold`'s arguments. `mic_bench_test` runs the `mic` word itself against stand-ins:
  the claim taken and let go, a held microphone refused, both dumps, the hold's length and its refusals, the status.

### The recording

**The old's `recording_service` capture and `recording_session_service` come over with their names and logic kept;
Record drives them (Record's hold and save, below).**

- **The capture** (`components/recording_service/capture.cpp`) keeps the old's logic:
  - a task, `record_capture` (4096 bytes, priority 4), reads 480 samples at a time while the recorder is armed or
    recording;
  - a one-second pre-roll, and the clip in chunks of 4096 samples in PSRAM;
  - the cap at 160000 samples, 10 s, which ends the clip on the capture task;
  - `Arm`, `Start` (fresh or with the pre-roll), `Finish`, `Cancel`, `DiscardClip` and `GetRecordedClip`, each with
    its event.

  **What changes:** `Arm` skips `Enable` when the recorder holds the microphone already, since the claim refuses a
  second `Enable`. `Finish`, `Cancel` and the cap call `Disable` only while the recorder holds it, so a `Cancel` never
  cuts a listener. The first `kMicLevelSettleMs`, 200 ms, after `Arm` are dropped, as a level's are. **What is left
  out:** the preview timer that lit the old's mic indicator before its long press. `SaveLastClipWav` and
  `RecordDebugClipToWav` are left out too: the archive saves a clip, and `mic record` and `mic dump` read one.
- **The session** keeps the old's logic:
  - the phases, and `TagOptions`: Note, Task, Idea, Discard;
  - the blocked reasons;
  - `ValidateClip`: an empty clip, or one under 500 ms, is too short. Fewer than three windows of 240 samples
    peaking 700 or more from their mean is no speech;
  - `SubmitTagSelection`, which saves through `recording_archive_service::SaveClip`.

  **What changes:** a hold is refused while the caller's `Context` says a transcription runs (the model's
  `TranscriptionRunning()`) as well as while `transcription_service` has one in flight, since the model's request
  outlives the service's by the hop to LVGL's task. The release reads the phase and moves Recording to Saving in one
  step under the session's lock. Slice 5's part 2 adds the old's transcription after a save,
  `BeginArchivedTranscription` and `HandleTranscriptionEvent` (§19, Transcribe).
- **The check takes a window's peak from its own mean** (the person's decision, 2026-12-22). The old took it from
  zero, and a capture's offset, 1400 to 1900 (The microphone's walk), passes 700 in every window, so silence opened
  the sheet. A 15 ms window's mean is the offset, and speech is what swings about it; the threshold and the three
  windows stay the old's. On the walk's 5 s clip of speech, 136 of 333 windows pass 700 from their mean, and the
  room before the phrase reaches 234 at most (`[MEAS]`). Silence now ends in No speech, the approved toast.
- **The host test.** `recording_session_test` runs the real capture and session against a stand-in microphone, the
  capture task inline, a read at a time. It covers the claim, the settle, the fresh start and the pre-roll, the cap,
  and each case of the check, silence and speech on the offset among them. It covers the save, Discard, a refused
  save, the blocked reasons, a release after the cap's clip, a release inside the cap's window, and a release while
  only armed.

### Record's hold and save

**Holding OK records through the session, and "Save recording as" saves the clip to the card; the screens are the
approved ones.**

- **The hold is the old's press and long press at once.** Record has the hold only once OK has been down 1 s
  (§14), so the live model calls `HandlePowerPressDown` and then `HandlePowerLongPressStart`. The old armed on the
  press and started on the long press, 300 ms later (`kLongPressMs` in its `button_service.cpp`, `[SRC]`). The
  outcomes:
  - a press the session blocks does nothing (Record's `kNotNow`);
  - a recorder that cannot arm, or a start that fails after the arm, is a failed recording, and the arm is undone;
  - the release, or Record's own 10 s timer, calls `HandlePowerPressUp`, and the session's phase picks the outcome.
    A clip awaiting its tag opens the sheet, and `recording_too_quiet` is No speech. Any other failure, or an empty
    clip the session leaves Saving, is Too short.
  - the sheet a hold opens is ringed on Note: a hold is the buttons, though no key reached LVGL, so the first DOWN
    moves and the first OK saves (the person's decision, 2026-12-22). A sheet opened again by `Apply` keeps the
    first-press rule.

  The clip's length is its own, rounded up to the second, not the hold's. Record's 10 s timer is the common end of a
  long hold, since the clip begins after the 200 ms settle; the capture's own cap ends it only after LVGL's task ran
  late.
- **The cap and the release can cross.** The capture task takes the clip at its cap and lets the microphone go before
  its event reaches the session. A release in that window finds Finish refused and the session Saving with a clip
  held, so the model waits up to 250 ms for the event, and the sheet opens. A clip still awaiting its tag when Record
  is idle, from a wait that ran out, is discarded at the next hold, so the session never
  refuses every hold.
- **The save waits until "Saving…" is on the glass** (`lvgl_display::AfterNextFrame`, as Format SD's request
  does), then runs on LVGL's task. `SubmitTagSelection` writes the WAV and its metadata and adds it to the archive's
  index (rule 3), and the outcome
  lands at once through `record::LandSave`. A to-do is the session's Task. With Gemini not ready the save says
  "Recording saved"; with it ready the clip's transcription starts (§19, Transcribe). On a V1.0 the write took 260 to
  278 ms for a 4 to 5 s clip and 465 ms for 10 s (`[MEAS]`, Record's walk), holding LVGL's task that long. The wait
  for the frame is one slot, which Format SD's request uses too, so a format confirmed while a save waits is refused
  as failed.
- **The new row comes with the next listing.** A saved recording is a row only a listing builds, so the lists are
  listed again at the status task's next poll, within 2 s, and the list on top draws it then. Record's own redraw
  moves the focus down only past a row its deck already holds.
- **A card the save can reach** is mounted and not formatting, read from `storage_service::GetSnapshot` with no
  wait. No card does nothing.

### Record's host tests

**Two host tests hold Record's live steps on the computer, with no board.**

- **The model and the screen.** `live_model_test` checks the model's steps through a stand-in session: the hold, the release's
  outcomes, the save after the frame, the listing again and the refusals. It also checks the wait for a cap's event
  and its bound, the stale clip discarded, and Format SD refused beside a save. `record_lvgl_test` checks that a live
  save over Notes leaves the focus on its row, and that a hold opens the sheet ringed on Note.

### Record's walk

**A V1.0 recorded the Mac's speech by a held OK, saved it to the card, discarded, capped, refused and raced as the
old did; a V2.0 has walked the save alone (`[FW]` 2026-12-31).** Each step below is `[FW]` on a V1.0 on 2026-12-22, through `speak_record.py --hold` and
the `mic hold` word (build-run-test → The microphone).

- **Save.** A 6 s hold over a 5 s phrase kept 4750 ms, 76000 samples. The clip stood 18.8 dB over the room, with its
  envelope following the phrase's at 0.76 (`[MEAS]`). OK on the sheet's Note saved it in 278 ms as `rec_31_401725`, and
  Notes' list put it on top: "Today | 10:41 AM | 5 s | Note | open". A rerun's 4 s clip, 13.5 dB, saved in
  260 ms, and the build with the cap's wait, 18.7 dB, in 266 ms. On the build that rings the sheet, a hold just after
  a boot, with no key pressed, kept 4780 ms at 17.5 dB, and the first `key ok` saved it in 330 ms as `rec_24_700569`
  (`[FW]`).
- **Discard.** Just after a boot, with no key pressed, a 3 s hold opened "Save recording as" ringed on Note. Three
  DOWNs reached Discard and OK chose it, the "Recording discarded" toast showed, and the card kept no row (`[FW]`).
- **The 10 s end.** An 11 s hold stopped at 9760 ms, 156160 samples, before the release: Record's 10 s timer, with
  the 200 ms settle dropped. It stood 15.0 dB over the room and saved in 465 ms. `record_capture`'s stack kept 2260 of
  its 4096 bytes unused (`[MEAS]`) before that run and after it. On the build with the cap's wait, a 12 s hold ended at
  9790 ms, the next hold is taken, and 2120 bytes stay unused. Not yet seen: the capture's own cap, and a release
  crossing it.
- **Too short.** A 1.3 s hold logged `recording_too_short`, 0 samples, and "Recording too short to keep. Hold AI
  longer." showed.
- **Silence.** The same hold with the phrase at volume 0 logged `recording_too_quiet`, opened no sheet and showed
  "No speech heard, so it wasn't kept. Speak closer." (`[FW]`): the check takes a window's peak from its mean (The
  recording).
- **The claim.** `mic record 5000` and, a second later, a 3 s hold: the hold logged "Recorder unavailable" and the
  capture ran whole, 80000 samples.
- **The boot** after the walk is clean, on Home, with the three saved Notes in its badge. A V2.0 saved 112
  recordings the same way and 2 hands-free, and its next boot listed them all (`[FW]` 2026-12-31). Not yet seen: a held OK on the
  physical key rather than the `mic hold` word.

### Wi-Fi

**`wifi_service` is the old's station side, and `live_wifi.cpp` puts it behind the Wi-Fi screen, Settings' Wi-Fi
toggle and the status bar; the access point is Byte 90's (The access point, below).** The person joins on the glass, typing the password on the kit's keyboard.

- **The service keeps the old's names and its shape**: public calls set what they ask for under a lock and queue it,
  one worker task (`wifi_transition`, 8192 bytes) does the radio's work in order, and a second (`wifi_callbacks`,
  6144 bytes) hands each change to the one handler. Both stacks are internal RAM, so the worker may write NVS
  (`secrets-handling` skill). The old's 60 s join timer and 12 s scan watchdog are kept, with `WIFI_PS_NONE` and
  PMF capable. A radio call that fails is logged and returned, where the old aborted.
- **The list is the scan's, then the network joined when the scan missed it**. A hidden name is left out, and a name
  heard from two access points is listed once, at its strongest. Ten are listed at most, each with 0 to 3 bars at the
  old setup page's -50, -60 and -70 dBm (`live_rules::ListScan`, `SignalBars`). The saved network, heard beyond the
  ten, takes the tenth place (`[P]` 2026-12-22, "Always list the saved one"). The screen scans as it opens, as the
  old's page did, and not while a join runs, which a scan would end. If it opened before Wi-Fi's table landed, the
  scan starts when the table lands (`live_wifi::Start`; §4, the boot window).
- **A service event is the join's outcome only if it is the join's own** — the service counts the joins the person
  starts, and an event from an older count, or one while the service still joins, tells nothing
  (`live_rules::JoinNewsOf`). The handler takes the display's lock, and hands the drawing to LVGL's next pass
  (`lv_async_call`), on LVGL's own stack.
- **The bar's Wi-Fi glyph** is phone setup while the access point is on, off with the radio off, connected
  once joined and given an address, and not connected otherwise.
- **`wifi`**, the bench word, logs the radio, the access point's toggle (`ap`, never its password), the network
  joined, its address and signal, the saved network's name,
  the join and the scan as the screen has them, and internal RAM's free bytes, largest block and least since boot.
  It logs the event loop task's least stack left (`event_stack_left`), as the service's drop and scan handlers run
  there at ESP-IDF's default 2304 bytes: 1364 left through a boot rejoin, a scan, Disconnect, a join and the toggle
  on a V1.0 (`[MEAS]` 2026-12-22).
  It takes no password, and none is logged (`secrets-handling` skill).

### Wi-Fi's saved network

**The network joined is saved after the join succeeds, joined again at boot, and forgotten only by Forget or an
erase.**

- **Where it is kept:** namespace `wifi`, keys `ssid` and `password`, the old's, in plain NVS (APP_ARCHITECTURE §8).
  The radio is on at every boot, as in the old. With no saved network the station waits; the old started its access
  point there.
- **Connect with no password typed** joins the saved network with its saved password, and asks for the password of
  any other secured network (`[P]` 2026-12-22, "Saved password, else keyboard"); an open network joins with none.
  Once the saved password is refused, Connect asks for it again, until a join lands (`[P]` 2026-12-22, "Keyboard
  after refusal").
- **Disconnect leaves the network and keeps it saved. Forget**, from the network details page (§16), first erases the
  network's password on LVGL's task (`ForgetSavedNetwork`, one bounded erase on an internal-RAM stack, SECRETS §6),
  then leaves it (`DisconnectFromNetwork(false)`); `live_wifi.cpp` drops the saved name at once, so Connect asks for
  the password before the service's event arrives. A saved network that dropped is forgotten the same way, and its
  retrying stands down.
- **A failed erase is told on the page** (`[P]` 2026-12-22, "A failed should show a toast indicating it failed"):
  Forget returns false, and the page shows its refused toast, "Couldn’t forget Home Studio. Try again.", with the
  network still joined and saved. An erase that lands under a leave the worker refuses is told the same way, and the
  next Forget only leaves. Not seen on a board: no bench word fails the erase.
- **Every join saves its network once it lands**, on the service's worker. A network is joined but not saved only
  when that save failed (logged), and Forget on it leaves it and keeps the saved one. A Forget before the save runs
  drops it: the save and `ForgetSavedNetwork` take one lock, so neither crosses the other.
- **The address and subnet mask** are the service's, taken from the IP event (`UiState::ip_address`, `netmask`) and
  cleared whenever the network is left or lost; the network details page shows them.

### Wi-Fi's failures

**A join the person starts stops at its first failure, only the saved network is retried when it drops, and a request
the service cannot take is undone.**

- **A failed join's reason is the toast** (`[P]` 2026-12-22, "Stop at first failure"): a refused password or a
  handshake that timed out is "Check the password", a network not found "Scan again", anything else "Try again"
  (`live_rules::FailureOf`). A disconnect the station posts as it leaves one network for another
  (`WIFI_REASON_ASSOC_LEAVE`) is not a join's failure.
- **The old's 10 tries are kept only for a saved network that drops**, and `wifi_service::rules::OnDrop`
  (`wifi_rules.h`) holds the whole decision. A Disconnect, a scan or a join's end stands the retrying down as it is
  asked for, so no drop queues a rejoin behind it. The scan as the Wi-Fi screen opens stands it down too, and the
  person joins from the list (`[P]` 2026-12-22, "That is fine in the wifi page users can connect again").
- **A request the worker never hears is undone** — a join whose queue is full ends with its password wiped, and a
  toggle is taken back, so the switch and the radio never disagree. A service that does not start leaves the radio
  off on every screen.
- **A password is copied and the copy wiped, never moved** (SECRETS §5): a short string moved leaves its bytes behind.

### Wi-Fi's memory

**Wi-Fi needs internal RAM after the screens are built, so LVGL and the Wi-Fi driver's buffers take PSRAM first.**
A join wakes the radio, and the PHY makes a timer in internal RAM then; with no room, `ESP_ERR_NO_MEM` in
`phy_track_pll_init` aborts (`[FW]` on a V1.0, 2026-12-22). With the C library's malloc and
`CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL` at ESP-IDF's 16,384, LVGL takes internal RAM first, and the Wi-Fi screen with its
keyboard leaves 167 bytes of it (APP_ARCHITECTURE §7). The firmware sets the threshold to 512 (APP_ARCHITECTURE §11).

- **LVGL allocates in PSRAM first** — `lvgl_display`'s own allocator, `lv_mem_psram.cpp`, under
  `CONFIG_LV_USE_CUSTOM_MALLOC`; internal RAM only when PSRAM is out. The boot's full refresh rendered in 189 ms
  before and after (`[MEAS]`).
- **The Wi-Fi driver's and lwip's buffers take PSRAM first** (`CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP`). What must be
  DMA memory is taken once as the radio starts.
- **Wi-Fi takes the "Minimum" rank of Espressif's performance guide for octal PSRAM** (`[P]` 2026-12-22, "Both:
  about 31 KB"): the driver's fast paths run from flash (`CONFIG_ESP_WIFI_IRAM_OPT` and `RX_IRAM_OPT` off), with 4
  static RX and 4 static TX buffers and no RX aggregation (`sdkconfig.defaults`). The guide measures about 35 Mbit/s
  there, far above a join, the clock and a short upload. Moving the fast paths gives back 18,300 bytes of static
  internal RAM (`idf.py size`, `[MEAS]`). A slow setup page on the access point turns RX aggregation back on first,
  for about 3 KB.
- **Internal RAM free on a V1.0** (`wifi` word, `[MEAS]` 2026-12-22): 79,251 bytes joined, after the boot's rejoin,
  and 39,720 the least since boot. Before the Minimum rank the same reads gave 47,115 joined and 35,620 the least,
  with 48,295 free at rest. The least is set before the radio starts, so the rank barely moves it. With the C
  library's malloc the three read 20,631, 127 and 16. Wi-Fi adds about 22.6 KB of static internal RAM (`idf.py
  size`, DIRAM 108,324 of 341,760) and 0.59 MB of flash, the app near 1.77 MB. The person accepted the 22.6 KB
  (`[P]` 2026-12-22, "Accept the 22.6 KB").

### Wi-Fi's host tests and walk

- **`live_rules_test`** checks the bars at each step's edge, each reason's toast, the list's rules with the saved
  network kept, and which event is a join's outcome.
- **`wifi_rules_test`** checks the drop rule. A join's first failure ends it, and its leave is no failure. The saved
  network is retried ten times, and a scan, a Disconnect or the radio off stands that down.
- **`wifi_lvgl_test`** checks Connect with no password typed. A network that is not the saved one opens the keyboard.
  The saved one, after Disconnect, joins with no keyboard, and once its password is refused it opens the keyboard.
  It also drives the network details page through LVGL's input: its opening, facts, drop, dialog, Forget, refused
  Forget and Back with no scan (§16).
- **`live_model_test`** checks that kReady starts Wi-Fi once, that its glyph reaches every bar, and that `wifi` is a
  word.
- **`wifi_service_test`** runs the service on stand-ins for the driver, NVS, the timers and its two tasks. It checks
  the boot's rejoin, the ten retries, a refused join and a saved one, the save before the news, Disconnect and
  Forget, a full queue, the scan and both timers. A password the service is done with is wiped.
- **`live_wifi_test`** runs `live_wifi.cpp` on a stand-in service. It checks the list with the saved network kept,
  the bar's glyph, each join's own outcome, the refused saved password, Disconnect, Forget with its one news and a
  refused one, the address and mask, the radio's toggle and the drawing, and that the time service hears each
  event's connection.
- **`lv_mem_psram_test`** checks that LVGL's blocks prefer PSRAM, then internal RAM.
- **Each new Wi-Fi test catches its faults**: 17 faults put into the three Wi-Fi sources one at a time, such as a
  refused toggle taken as done or the saved network left out of the list, each failed a check (2026-12-22).
- **On a V1.0** (`[FW]` 2026-12-22): the boot is clean, the service starts with no network saved and ESP-IDF saves
  its PHY calibration to NVS; the screen's scan listed ten networks with their bars and padlocks. The person joined
  their network with its password typed on the glass: "Connected to …" and the check. After a reset the station
  joined the saved network 2.8 s after the service started, and had its address 6 s later. Disconnect said "Disconnected from …",
  took the check away and kept the network saved; Connect on it then joined with no keyboard. Settings' Wi-Fi
  toggle turned the radio and the bar's glyph off, and on again rejoined. A wrong password typed for the saved
  network said "Couldn't connect to 2cats. Check the password." (a handshake timeout) and stopped. Connect with
  nothing typed then opened the keyboard, and after the toggle's rejoin it joined with none. No panic in any of it.
  Not yet seen on a V2.0.

### The access point

**The access point is Byte 90's, beside the station in AP+STA, and only Settings' Access point toggle turns it on: WPA2
under the board's own name with a password made per board, switched on and off live so the station stays joined**
(`[P]` 2026-12-24, "yes password like byte 90"; the toggle switches it live, the person's "yes" to the plan). It is
the first part of the setup page's slice; the page served on it is the next subsection's.

- **The name is "Followup-" and the station MAC's last three bytes** (`live_rules::AccessPointName`), handed to the
  service before it starts (`SetAccessPointName`), at `192.168.4.1`, the driver's default address.
- **The password is twelve characters of Byte 90's alphabet**: lower case and digits less `l`, `o`, `0` and `1`, which
  a phone's keyboard makes ambiguous (`wifi_service::rules::ApPasswordOf`, 60 bits). It is made from the chip's random
  numbers at the radio's first start, so the first turn-on shows it at once, and kept in
  NVS (`wifi/ap_password`, APP_ARCHITECTURE §8), so a phone that joined once joins again. A value in NVS not of that
  shape is not taken (`ApPasswordValid`).
- **Settings shows it in clear while the access point is on** (`[P]` 2026-12-24, "Show while on"; a written
  exception to SECRETS §3): `live_wifi` reads it from the service as the toggle turns on and wipes its copy as it
  turns off, Settings' label included. A toggle faster than the radio's first start shows it at the service's
  next event. The toggle as pressed holds until the
  service agrees or says the start failed, so an event sent before the press does not flick it back.
- **The config is in the driver before the access point ever starts** (Byte 90's `PreloadApConfig`): with the radio
  still down, the stack's setup puts the mode to AP+STA, loads the config and puts it back to STA, so the driver never
  broadcasts its own open default. With no password made yet the config carries a stand-in nobody is told, WPA2
  still.
- **On, the driver's mode goes to AP+STA live**: no stop, so the station stays joined; the config is set only when it
  differs from the driver's, so the access point starts once. A join while it is up keeps it up (The access point: a
  join beside it, below). **Off** puts the mode back to STA live.
  **The radio off ends it**, and the next start of the radio is the station's alone, unless the access point is asked
  again before it starts. A config the driver refuses ends the toggle and is told (`ACCESS_POINT_FAILED`).
- **A failed start is told on Settings, and only there** (`[P]` 2026-12-24, option B of the failure words and
  `ap_fail_mock2`). On LVGL's next pass `live_wifi` calls `settings::AccessPointFailed` in place of `StorageChanged`.
  With Settings on top and no overlay, that one call draws the toggle Off and tells the error Toast, `Access point
  didn’t start. Try again.`, with `sound.error`, in one partial. Any press takes it away, and it leaves by itself
  after its 5 s. It is not told under another screen or an overlay, nor over the outcome of a format, an Archive or a
  scan, nor over an Archive's or a scan's wait.
- **The board stays awake while it is on**: auto-sleep's busy holds the chip out of light sleep (the old's
  `kWifiAccessPoint`), as a light sleep would take it off the air under a phone (`live_sleep.cpp`).
- **A device on it is logged by its association id**, never its MAC (SECRETS §8). Four phones at once, channel 1
  until the station joins, then the station's channel (one radio).

### The access point: a join beside it

**While the access point is up, a join or a rejoin moves the station alone, with the radio running, so the devices on
the access point stay joined.** The station leaves its network and takes the new config; nothing stops the radio. A
stop dropped every device: the Mac on the setup page fell back to home Wi-Fi at the first join (`[FW]` 2026-12-25).

- **A network the last scan heard is looked for on its channel first** (`WIFI_FAST_SCAN` from the scan's channel), so
  the radio leaves the access point's channel least. One on another channel still moves the access point there, as
  one radio must. One the scan did not hear is looked for on every channel, as with the access point down.
- **The radio's full restart, in AP+STA, is the fallback** in three cases:
  - a scan still running, since only the restart ends it with no scan-done to come; a scan asked in a page join's
    300 ms wait is one;
  - a radio not in AP+STA;
  - the station's config refused three times, 100 ms apart, while it is still leaving. Each retry tells the station
    to leave again first.
- **A rejoin after a drop sends the idle station no disconnect**: only a station joined or mid-attempt leaves first,
  since a disconnect on an idle one could post a drop the retry loop would count. A drop ends the attempt and stops
  its timer, so the next rejoin also reads the station as idle.

### The access point: tests and walk

- **`wifi_rules_test`** checks the password's alphabet, each random byte's place in it, and the shape NVS's value
  must have.
- **`wifi_service_test`** checks, at boot:
  - the config is loaded before the radio ever starts, WPA2 under its name;
  - a preload that fails is retried with each handler registered once;
  - the radio's first start makes the password and saves it in NVS.

  Then, toggling:
  - the radio off refuses the toggle;
  - on switches to AP+STA with no stop of the station, and wipes the configs that carried the password;
  - a join keeps AP+STA, off goes back to STA, and on again reuses the password with no restart;
  - the radio off ends it, and a refused config ends the toggle, told;
  - an off asked while it rose takes it down, and a full queue undoes the request;
  - an ask queued behind a radio off and on is not lost.
- **`live_wifi_test`** checks:
  - the service is given the name, and the toggle reaches it only as a change;
  - the password is on Settings' row only while it is on;
  - an event older than the press does not flick the toggle back;
  - the service's event brings a password made since, and a failed start back;
  - the radio off ends it, its press drawing Settings once;
  - a failed start is handed to Settings once, in the one pass that draws the toggle Off, with no `StorageChanged`
    beside it, however many failure events came before the pass;
  - an event older than the press, a failure with the toggle already Off, a press before the pass and the radio's off,
    even with a failure still to be drawn, tell nothing (`TestAccessPointFailure`).
- **`settings_lvgl_test`** checks that the toggle off leaves no copy of the password in the hidden label, and
  (`TestAccessPointFailed`) the failed start's toast on the real screen:
  - with Settings on top, by keys or by touch, the failure is one refresh of the display. The toggle is Off with its
    lines gone, and the toast `Access point didn’t start. Try again.` is told once, with one error sound, the card at
    y 600-695 in two lines. The ring stays on the toggle, and a press takes the toast away;
  - under another screen or a dialog it tells nothing and sounds nothing, and the screen come back to shows the toggle
    Off with no toast, then or later;
  - an event older than the press tells nothing, and the failure after it is told once;
  - a format's wait toast is replaced by it and shows again, Format SD its reason, at the press; a format's outcome
    keeps the toast, even one drawn in the failure's own refresh.

  It saves the frames `build/host/settings/ap_fail_key_*` and `ap_fail_touch_*` for the gate-2 sheet, which measured
  them 0 px against the approved `ap_fail_mock2` on 2026-12-24 (`frame_diff.py`).
- **`live_sleep_test`** checks that the access point on holds the chip awake.
- **The walk** turns it on and off on a V1.0 by the keys, with the Mac's scan seeing the network and the station
  staying joined; it takes no frame while it is on (SECRETS §3). A ghost of the password after the toggle's partial
  is the person's look at the glass, since a frame is the buffer, not the glass.

### The setup page's server

**While the access point is up, the Sticky serves the approved setup page, its state and its writes on the access
point alone: Byte 90's server and captive DNS, ported as the shared component `web_portal`** (`[P]` 2026-12-25, the
setup page's draft approved in light and dark). How the page is built and embedded is APP_ARCHITECTURE §10.

- **`live_wifi` starts and stops it from the service's events**, with no lock held (`FollowSetupPage`). Each event
  with the radio on and the access point up in the driver (`UiState::access_point_up`) calls `web_portal::Start`; any
  other calls `web_portal::Stop`. The toggle off, the radio off and a failed start therefore take it down.
- **A half that fails to start is retried every 2 seconds** by one `esp_timer`, since an idle access point tells no
  event. The timer runs only while the page is wanted and the server or the DNS is down, and Stop disarms it. One
  mutex holds Start, Stop and the retry apart; a retry that finds it held skips its tick rather than block the
  timer task. A failure is logged once until its error changes.
- **The access point's DHCP server offers its own address as the DNS**, set once per netif as the access point first
  rises (`OfferApDns`). ESP-IDF's server offers no DNS unless told to, and a phone given none never asks the captive
  DNS, so its check never lands on the page.
- **The server listens on port 80 of the access point's interface only** (`httpd_config_t::if_name`), so the home network
  never reaches it. It keeps Byte 90's 8,192-byte stack, four open sockets with the oldest purged for a fifth, and
  5-second timeouts.
- **The captive DNS answers every name with the access point's address**, on UDP 53 bound to that address and its
  interface (`SO_BINDTODEVICE`). AAAA and other types get no address, so a phone does not wait on IPv6. A name asked is
  never logged.
- **The server's task and the DNS's run at priority 3**, under LVGL's (4) and the keys' (5), as the Wi-Fi service's
  worker does.
- **What is served:**
  - the page's gzipped files from flash, the index `no-store` and the hashed files cached for a year;
  - `GET /api/state`, answered only to a `Host` of the access point's address, else `not_found`;
  - Wi-Fi's four writes, `POST /api/wifi/scan`, `POST /api/wifi/join`, `POST /api/wifi/disconnect` and
    `DELETE /api/wifi/saved?ssid=` (§19, The setup page's server: writes);
  - the Gemini key's two, `PUT /api/key` and `DELETE /api/key?agent=gemini` (§19, The setup page's server: the key's
    writes);
  - the time's one, `PUT /api/time` (§19, The setup page's server: the time's writes);
  - the language's one, `PUT /api/language` (APP_ARCHITECTURE §10);
  - a 302 to the page for the phones' probes and every other unknown path, and a JSON `not_found` under `/api/`.
- **The state holds the language, Wi-Fi, the Gemini key and the time**, from `language`, `wifi_service`,
  `gemini_service` and `timezone_service`:
  - Wi-Fi's state, the one saved network, and the scan's networks each named once, with the glass's -50, -60 and
    -70 dBm bars and the network joined always listed;
  - whether a key is saved, and nothing of it;
  - the clock, the zone, and the 15 zones by name, which the page words itself, in the years of Time's Year roller.
- **The log names no address, no password and no key.** At each start it gives the internal RAM left. After a request
  it gives the server task's least free stack whenever that is a new low (`httpd: … bytes of its stack never used`).
  The DNS task gives its own as it stops.

### The setup page's server: writes

**Each of Wi-Fi's four writes is checked in Byte 90's order, then calls `wifi_service`'s own function and answers the
whole new state, or the contract's error.** The key's writes and the time's share `portal_api.cpp`'s `Write` (The
setup page's server: the key's writes; The setup page's server: the time's writes).

- **The checks, in order:** the `Host`, the body's size and type (`WriteRefusal`), a bounded read, the nesting, the
  parse. The body's text is wiped as soon as it is parsed, and the parsed tree after (`portal_wipe.h`).
- **Each write's outcome sounds on the Sticky** (`[P]` 2026-12-27; The setup page's cue); the glass follows the
  service's events.
- **A scan** answers 202 and the page polls. It is `busy` while a join is in flight, since a scan would end it, and
  `unavailable` with the radio off. The page's own scan as it opens (`?auto=1`) is also `busy` while the saved
  network is being rejoined: a scan stands that retrying down, and nobody asked for this one.
- **A join** answers 202, and the state tells how it ends. A password sent joins with it (`ConnectToNetwork`, saved
  once it lands); none joins the saved network (`ConnectToSavedNetwork`) or an open one.
  - Its radio work starts 300 ms after the call (`JoinStart::kAfterReply`), so the 202 reaches the phone before the
    station can take the radio off the access point's channel (the person's "ok make the change then", 2026-12-25).
    The wait is the service's own timer, so its worker stays free. It reads as joining from the call. A join started
    after it in those 300 ms takes its place, and a disconnect stands it down at the call, not when the worker gets
    to it. A second page join re-arms the one timer, and the join starts once.
  - It is `bad_value` for a network neither saved nor scanned, a password for an open network, a password under its
    security's floor (8, 5 for WEP), or none for a protected network not saved.
  - It is `busy` during another join, and `unavailable` with the radio off.

#### Disconnect, forget and the service's failures

- **A disconnect** leaves the network and keeps it saved, as the glass's Disconnect does. It waits half a second at
  most, so the state it answers shows the network left. It is `not_found` with nothing joined, being joined or
  retried, and `unavailable` with the radio off. A station still joined or joining when the wait ends is `busy`: the
  disconnect is done only once the station has left. The page says "Could not disconnect", words it has.
- **A forget** of the saved network erases its password, and leaves the network when it is joined, being joined or
  retried, as the glass's Forget does. The server's stack is in PSRAM, so the erase runs on the service's worker
  (`ForgetNetwork`, SECRETS §6), and the answer waits half a second at most for it. Any other name is `not_found`,
  and none is `bad_value`.
  - **Still saved when the wait ends is `save_failed`** (`[P]` 2026-12-27, "Error when still saved"). The service
    clears the saved name only once NVS erased it (`ClearCredentialsFromNvs`). The page says "Could not forget".
  - A worker slower than the half second, a scan's or a join's radio work ahead of it, reads as a failure too. The
    page's next poll shows the network gone once the erase lands.
- **A full queue in the Wi-Fi service** refuses a scan, a join or a disconnect as `unavailable`, and a forget as
  `busy`. A slow disconnect is busy as well (above).
- **The state's join failure is the service's** (`UiState::failure`, `failure_ssid`): how the last join failed,
  whoever started it, or the saved network lost once its ten retries ran out. A join that begins or lands clears it,
  and so does a forget of the network it names.
  - It reads as the glass reads it: `wrong_password` for a refused password or a handshake that timed out,
    `not_found`, `lost`, else `other`.
  - The saved network is `rejected` when the failure is a refusal of its own password.
- **A join turns the radio on**, as the glass's does. The page refuses one with the radio off, so only a switch turned
  off in the instant between the two is undone.

### The setup page's server: the key's writes

**`PUT /api/key` stores the Gemini key through `gemini_service::SetApiKey`, and `DELETE /api/key?agent=gemini` erases
it through `ClearStoredApiKey`; the state says whether one is saved and Google's answer to it, never any of it.** The
page's key drawer sends both.

- **The state's `agents.checks.gemini` is Google's answer** (`KeyCheck`, `portal_logic.h`, from one
  `gemini_service::GetSnapshot`): `none` with no key; `checking` while a request is in flight; `accepted`; `refused`
  once Google answered 400, 401 or 403 (`RuntimeSnapshot::key_refused`); else `unchecked` — Wi-Fi not joined, a check
  about to start, or no answer about the key, which the service asks again. The page's Gemini row and its toasts
  follow it (`[P]` 2026-12-26, "Add it").

- **The key is judged by Google, never by its shape** (SECRETS §4). A wrong key is stored, and its check with Google,
  started once Wi-Fi is joined, refuses it. The route refuses only what no key could be (`KeyRefusal`): another
  agent, or no key, is `bad_value`; text no key could be is `too_long` when it runs past 128 characters as sent, and
  `bad_shape` otherwise (a space inside, or a character outside printable ASCII). Spaces round a key are trimmed.
- **Each runs on `portal_save`, a task with an internal stack made for the one save** (`RunOnInternalStack`,
  `portal_flash.cpp`; SECRETS §6), since the server's stack is in PSRAM. The route waits for it, so the answer says
  whether NVS took it: `save_failed` when NVS refused or no task could be made. Its 4,096 B stack logs what it never
  used.
- **A delete with no key saved is no refusal**: the state shows none either way.

### The setup page's server: the time's writes

**`PUT /api/time` sets the zone, the clock, or both, as Time's Save does (§17), and answers the whole new state; the
glass follows it with no toast, an open Time included, and the Sticky sounds its outcome.** The page's zone select
sends `zone`. Its Sync time sends `local` with `source` `phone`, and Set by hand sends `local` with `source` `hand`.

- **`bad_value` refuses what Time could not save, before anything changes** (`DecideTime`, `portal_logic.h`): neither
  `zone` nor `local` sent; a zone not among the state's 15, or not text; a `local` not `YYYY-MM-DDTHH:MM:SS`, not a
  day, or outside `earliest_year` to `latest_year`, Time's Year roller. A `source` that is not `phone` or `hand`, or
  one sent with no `local`, is refused too. A bad member refuses both.
- **A `source` left out is `hand`,** so a page built before it keeps its meaning.
- **The zone goes first, then the moment read in it, on `portal_save`** (`RunOnInternalStack`; SECRETS §6), since
  both write NVS. The zone's write, `timezone_service::SetZone`, keeps the wall clock, so a zone alone leaves a set
  clock running.
- **The moment's write follows its source** (§19, The time set by hand). The phone's, `SetPhoneDateTime`, leaves
  network time on and ends an override. A time set by hand, `SetManualDateTime`, is written as Time's Save writes it
  and turns the override on. Both keep the seconds the page sends (`[P]` 2026-12-27, "b let's keep the seconds");
  Time's Save and `clock set` send none, so they land on the minute.
- **A failed save answers `save_failed` and leaves both unchanged**: NVS refusing the zone, the RTC refusing the
  moment, or no task for the save. A refused moment puts back the zone it moved. Time's Save keeps it, but the page
  never sends both. A zone stays moved only when NVS refuses to put it back, and that is logged.
- **The glass hears of it through `web_portal::SetWriteHandler`**, told on the server's task whether the zone moved
  and whether the clock took the moment, since `timezone_service` tells no change of its own (The setup page's cue).
  - The live model's `LandPageWrite` lands it on LVGL's next pass: every bar and Home's date line follow, and an open
    Time's zone field and rollers, each unless the person edited it (§17, What follows the setup page). Then its
    sound plays.
  - A Time left open never writes the old zone back: Save and Sync write only a zone picked in the field (`[P]`
    2026-12-27, "Write only a picked zone"; §17).
  - No outcome of Save's or Sync's lands and no toast shows; a pressed Sync still waits.
  - A zone moved marks the lists due, as Time's Save does (`WriteTimeZone`), so the rows' times follow.
- **The log names a refusal's code and nothing of the request;** `portal_save` logs a new low of its stack.

#### The time's writes: tests and walks

- **Host tests of the route:**
  - `portal_logic_test`'s `TestTimeDecision` checks each refusal, and its `TestTimeSource` each source.
  - `portal_api_test`'s `TestTime` checks every write on `portal_save`, zone first, each source handed on, and the
    handler told once on the server's task.
  - Its `TestTimeRefused` checks each bad body and the 256-byte limit, and `TestTimeFailed` each failed save and what
    becomes of the zone.
  - `timezone_service_test`'s `TestPhoneTime` checks the phone's time (§19, The clock from the network: tests and
    walk).
- **Host tests of the landing:**
  - `live_model_test`'s `TestPageTime` and `time_lvgl_test`'s `FollowPage` check that the bar, the rollers and the
    zone field follow. Each write sounds once, no toast shows, a pressed Sync still waits, and Save and Sync with no
    zone picked leave the page's zone.
  - `time_lvgl_test`'s `FollowPagePicked` checks a pick's life: Save or Sync spends it, the checked row tapped again
    makes a new one, and a failed save keeps it. Each part's edit kept is §17's (What follows the setup page).
  - On the page, `web/portal/tests/time.spec.ts` checks the 12-hour clock, Sync's 1 s hold on success and on
    failure, the toast and the failure line. It checks that Sync time sends `phone`, Set by hand `hand` and the zone
    no source, and that the mock refuses any other source.
- **Walked on a V1.0** (`[FW]` 2026-12-27, the person at the page): the zone from the page moved the Sticky's zone to
  Central, then China. Sync time set the clock: the `clock` word read `set=1 source=manual`.
- **Walked on a V1.0 by the bench's `page` word** (`[FW]` 2026-12-28; The setup page's writes on the bench), with
  Time open. Each `time` write carried a moment, left out below:
  - `page zone 1` moved Time's zone field to Central Time and kept the wall clock.
  - `page time hand` moved the rollers and the bar, and the `clock` word then read `override=1`. `page time phone`
    moved them again, and `clock` read `override=0`: Sync time ends a time set by hand and leaves network time on.
  - `page zone 11 time phone` moved both at once, to China Time.
  - No toast showed for any of them. Each kept write answered `@page 200` and logged `page cue: success` once.
    `page time bad` answered `@page 400 bad_value`, logged `page cue: error` once and changed nothing.
  - `portal_save` left 2,352 of its 4,096 bytes unused at its deepest, a time write; a zone alone left 2,468
    (`[MEAS]`).
- **Not yet walked:** a V2.0, and Set by hand sent from the page.

### The setup page's cue

**Every write the setup page makes but a scan sounds on the Sticky once its outcome has happened: `sound.success`
when it took, `sound.error` when it failed.** Its words are on the page, and no new toast is on the glass (`[P]`
2026-12-27, "Success + error"; DESIGN → Exceptions → A setup page write sounds on the Sticky).

- **`web_portal` tells the outcome and names no feature.** `SetWriteHandler` takes a `WriteHandler`, called on the
  server's task after the route's work. It gets a `WriteOutcome`: the write, and `kDone`, `kStarted` (a join's 202)
  or `kFailed` (the route's refusal), with the join's `join_generation`, `zone_moved` and `clock_set`.
- **Every outcome is told before its answer, but a join started,** which is told once its 202 has gone. The handler
  waits for the display's lock, which a refresh holds, and the radio moves 300 ms after the call. An outcome that
  landed before the note is read at it (below).
- **Some refusals are no write the page made, and are not told:** the `Host`, the size, the type and a timeout,
  before the body is read; then a body that does not parse, or is not a JSON object, answered `bad_value` once read
  (`Write`, `portal_api.cpp`). A scan is never told. The live model registers the handler at the clock's start
  (APP_ARCHITECTURE §10).

#### How the Sticky lands and sounds it

- **The live model lands it.** `OnPageWrite`, on the server's task under the display's lock, notes a join started
  with `live_wifi::NotePageJoin`, and hands every other outcome to LVGL's next pass (`lv_async_call`,
  `LandPageWrite`), packed into the call's argument.
- **A join sounds once, when it lands or fails, however long it takes.** `live_wifi` keeps the page's join by
  `wifi_service::UiState::join_generation`, and on each of Wi-Fi's events, on the event's task under the lock,
  `live_rules::PageJoinNewsOf` decides:
  - a later join, the glass's or the page's, or the radio turned off, ends it silent;
  - still joining waits;
  - connected is a success, and a drop with a failure (`UiState::failure`) an error;
  - a drop with no failure (Disconnect, Forget) ends it silent;
  - a scan from the glass, which ends a join in flight with no failure and no event of its end, ends it silent
    (`live_wifi::Scan`), unless it already landed or failed.
- **The join's sound plays in `live_wifi`'s next drawing on LVGL's task.** An outcome that came before the note is read
  from the state at the note. The boot's rejoin, a later drop and the network's time after the join sound nothing. A
  join the route refuses sounds its error at once.
- **Disconnect, forget, the key's save and delete, and the time** sound when the route answers: a success for its
  200, an error for a refusal. A disconnect is a success only once the station has left, and a forget only once the
  network's name is erased (The setup page's server: writes). The time's write lands first, then its sound (§17,
  What follows the setup page).
- **The language's write sounds the same way.** A kept one then asks for the redraw (APP_ARCHITECTURE §13).
- **Settings on top makes one sound.** A key saved or deleted raises Settings' toast, which sounds as its kind does,
  as The Gemini key's news says. First, `LandPageWrite` runs `live_gemini`'s pass (`live_gemini::CatchUp`). So the
  news the write raised is decided before the cue. No cue plays when Settings told that news as its toast.
  `KeyNewsRaised` keeps whether it did, and each toast is spent by one write. With Settings covered the toast is dropped, and the page's cue plays alone.
  With another toast standing on Settings the news waits (What holds the key's news): the cue plays as the write
  lands, and the key's toast sounds as its kind does when it is told after that toast goes (`[P]` 2026-12-28, "Show it
  after").
- **Nothing sounds while a recording is open,** from its start sound to its stop sound (`Record().phase`): a sound
  would land in the clip, and the page shows the outcome (`[P]` 2026-12-27, "A"). No cue plays, and a recording
  counts as Settings covered: a key saved or deleted shows no toast, and a refusal waits (`settings.cpp`,
  `Recording`). The lock screen lets the cue play.
- **Each cue is logged as it plays or is held,** `page cue: success`, `error`, `silent (recording)` or `silent (toast
  sounded)`, in every build (The setup page's writes on the bench).

#### How the Sticky lands and sounds it: tests

**The server's outcomes, the join's rule and the landing are host-tested; on a V1.0 the time's cue is logged, and
no cue has been heard.**

- **Host tests of the server and the rules:** `portal_api_test`'s `TestOutcomes` runs `TestOutcomesUntold`,
  `TestOutcomesWifi` and `TestOutcomesKeyAndTime`. They check each route's outcome, a scan and a refusal before the
  parse never told, and the join's generation, told after its 202. `live_rules_test`'s `TestPageJoinNews` checks the
  join's rule. `TestLanguage` checks the language's route.
- **Host tests of the landing:** `live_model_test`'s `TestPageCue`, `TestPageTime` and `TestPageLanguage`, and
  `settings_lvgl_test`'s:
  - `TestPageKeyCue`: one sound with Settings on top, the cue alone under a dialog;
  - `TestKeyNewsAfterToast`: the cue as the write lands behind another toast, and the key's toast after it;
  - `TestPageJoinCue`: a join replaced, ended by Disconnect, by Wi-Fi off or by the glass's scan, the boot's rejoin,
    and a join that landed before its note;
  - `TestPageCueSilences`: a recording open over Settings, a key's toast dropped with it.
- **Logged on a V1.0, not yet heard:** the bench's `page` word logged `page cue: success` for each kept time write
  and `page cue: error` for a refused one, once each (`[FW]` 2026-12-28; The setup page's server: the time's writes).
  Whether the two sounds are heard and told apart needs a person at the Sticky.

### The setup page's server: tests

- **`portal_logic_test`** checks each error's status against `web/portal/contract.json`, the `Host` check, a write's
  refusals in order, a body's nesting and the query's escapes. It checks a moment in the page's form, the bars
  against `live_rules::SignalBars` at every reading, the DNS's answers and refusals, and the probes.
  - Its `TestWifiFailure`, `TestWifiRefusals` and `TestJoinStep` check a failure's name against
    `live_rules::FailureOf`, each Wi-Fi write's refusals in order with the query's `auto` key, and a join's step and
    password floor.
  - Its `TestStart` drives Start's decision (`StartHalves`, `KeepRetrying`) on stand-in halves. A second Start with
    both up does nothing, and a retry starts only the half that failed. A failure is told once until it changes, and
    the timer disarms once both run or after Stop.
- **`portal_wipe_test`** checks that every string of a parsed body is zeroed before cJSON frees it.
- **`portal_api_test`** calls the real routes through `RegisterApi` with a fake request, over stand-ins of
  `wifi_service` and of the server's answers. Each route is one of the contract's endpoints. A refusal before the body
  is read closes the connection; one after keeps it. It covers each write's answers and refusals, and the page's own
  scan while rejoining. It covers a join's three steps, with the password handed on and never logged, each started
  after the reply. It covers the disconnect's and the forget's bounded wait, each refused when it ends undone, and the
  forget's name decoded from the query.
  - Its `TestKey` and `TestKeyDelete` run the real `portal_flash.cpp` over a stand-in of `gemini_service`. Every save
    and delete runs on `portal_save`, never the server's task, and the key is handed on unchanged and never logged.
    They also check each refusal, NVS's refusal, and no task made.
  - The time's route's tests are listed with it (The setup page's server: the time's writes).
- **`portal_state_test`** builds the state from stand-ins of the three services and holds it to the contract's
  shape, with no key the contract does not name. It covers joined, joining, idle and the radio off, the network
  joined missed by the scan, thirty networks heard, and each failure with the saved network rejected only for its own
  password. Each zone name is checked against `timezone_service.cpp` and
  the word the page gives it against Time's. Memory refused at any one of cJSON's allocations gives no state, so the page gets
  `save_failed`, and nothing is left allocated.
- **`wifi_service_test`** checks that the access point reads up only once the worker raises it. Its DHCP server is
  stopped, set to offer `192.168.4.1` as the DNS, and started again, once for the netif. Its `TestForgetNetwork`
  checks that the page's forget erases nothing on its caller's task, and on the worker erases and leaves; its
  `TestFailure`, that each failure is kept with its network until a join begins or lands.
  - With the access point up, `TestJoinBesideAccessPoint` checks that a join never stops the radio and looks on the
    scanned channel. A joined or mid-attempt station is told to leave first.
  - `TestJoinBesideAccessPointFallbacks` checks the retried config with its second leave and the restarts. Two
    rejoins in a row are sent no disconnect.
  - `TestJoinAfterReply` checks the page's join on its timer. Two joins, or a fire that straddles the re-arm, give one
    start. A later join stands it down, and so does a disconnect, even when the timer fires before the worker reaches
    it. A full queue or an unarmed timer is told.
- **`live_wifi_test`** (`TestSetupPage`) checks that the page waits for the access point to be up, the start and stop
  with it, and that the display's lock is never held.

### The setup page's server: the walk

**The page, the probes and the captive DNS work on a V1.0, and turning the access point off stops them. The access
point and the page held about 19 KB of internal RAM on the internal-first baseline build, and take about 3.5 KB off
the stress walk's least with APP_ARCHITECTURE §11's placement.**

- **Walked on a V1.0 with the Mac joined to the access point** (`[FW]` 2026-12-25, the access point turned on by
  Settings' toggle while joined to the home network):
  - the page loads at `http://192.168.4.1/`, and `/api/state` has the contract's shape with no secret. Ten reads 2 s
    apart all answered 200 in shape, with no panic or reset;
  - the Mac's DHCP lease names `192.168.4.1` alone as its DNS, and macOS's captive sheet opened the page (`[P]`
    2026-12-25, "I saw the web portal");
  - `/generate_204` and `/hotspot-detect.html` answer 302 to `http://192.168.4.1/`;
  - a DNS query for any name answers `192.168.4.1`, and an AAAA query answers NOERROR with no address;
  - the station's address refuses port 80 and gets no DNS answer, and a foreign `Host` gets `not_found`. The
    server closes that connection on purpose, and logs `httpd_uri: uri handler execution failed` as a warning,
    which is expected;
  - the toggle off stops both halves: `setup page stopped`, and `portal_dns` logged 760 bytes of its 3,072-byte stack
    never used (`[MEAS]`).
- **Internal RAM on that walk, the internal-first baseline build** (`[MEAS]` 2026-12-25): 48,047 bytes free as the page came up, by its start line,
  and 46,483 with the Mac joined, by the `wifi` word. The toggle off gave back 65,867, so the access point and the
  page hold about 19 KB. The largest block stayed at 19,456 bytes throughout.
- **The least free since boot is set in the boot's first 29 s, with the access point never on** (`[MEAS]`
  2026-12-25). A fresh boot read 7,212 bytes at 29 s and again at 111 s, with no key pressed; the access point walk
  read 7,228. So the page does not set it. Those 29 s hold the card's mount, Wi-Fi's start and join, Gemini's key
  check over TLS and the clock's sync. The figure is far below the 39,720 of 2026-12-22 (above), read by the same
  `wifi` word. These figures are the internal-first image's: with APP_ARCHITECTURE §11's placement the least since
  boot is 192,808 bytes and the largest block 151,552 (`[MEAS]` 2026-12-25; APP_ARCHITECTURE §11, What the placement
  gives back).
- **Not yet seen:** a phone's captive sheet, a V2.0, the `httpd` stack line (the log shows no new low), and the
  `esp_timer` task's stack after a retry, since no half failed to start.

### The setup page's server: Wi-Fi's writes walked

**Wi-Fi's writes work on a V1.0 with the Mac on the access point, and the Mac stays on it through every join**
(`[FW]` 2026-12-26, the bench build's `wifi ap on`).

- **Every refusal answered its code:** a foreign `Host`, a body not JSON, a body over its limit, one that does not
  parse, a network neither saved nor heard, a forget with no name or of a network not saved.
- **Each write landed and the glass followed:** a scan, a disconnect in 36 ms, the saved join with a scan refused
  `busy` during it, a refused join, and the saved join again.
- **A body over its limit is refused once it begins:** `esp_http_server` calls the handler only when the first body
  bytes arrive, so headers alone wait out the server's 5 s and get 408.
- **No panic or reset;** the internal least since boot was 180,612 bytes (`[MEAS]`).
- **Not yet seen:** a forget and a join to a new network, which would lose the home network; a join on another channel
  than the access point's; a V2.0.

### The setup page's server: the key's writes walked

**The key's routes work on a V1.0 with the Mac on the access point: the page deleted the person's key and saved it
again, and Google accepted it** (`[FW]` 2026-12-26, the bench build's `wifi ap on`).

- **Every refusal answered its code, and the saved key stayed:** another agent, an empty key and one that is not a
  string `bad_value`; a space inside `bad_shape`; 129 characters `413 too_long`; a delete for another agent or for
  none `bad_value`. The state and the `gemini` word still showed the key saved and accepted after them.
- **The person's delete and save on the page landed:** the state showed no key, then a key, and the service checked the
  new one with Google over TLS at once: accepted, the star on.
- **`portal_save` left 2,312 of its 4,096 bytes unused** at its deepest, the save; the delete left 2,552 (`[MEAS]`).
- **No panic or reset;** after the check the internal least since boot was 183,772 bytes and the largest block 151,552
  (`[MEAS]`).
- **Not yet seen:** a save while the glass refreshes; a V2.0.

### The setup page's writes on the bench

**The bench walks the page's time writes and their cue with the console word `page`, in the bench build alone: the
route's own work runs inside the Sticky, with only the HTTP hop skipped** (`[P]` 2026-12-27, "Bench-only console
word"). A walk through a phone needs the Mac on the access point, off the person's Wi-Fi, and an agent reads no access
point password.

| Word | The body it sends | What the Sticky does |
| --- | --- | --- |
| `page zone <index>` | `{"zone": <name>}`, the name of `timezone_service`'s zone at 0 to 14 | Moves the zone and keeps the wall clock |
| `page time phone <YYYY-MM-DDTHH:MM:SS>` | `local` with `source` `phone`, as Sync time sends it | Sets the phone's time; network time stays on |
| `page time hand <YYYY-MM-DDTHH:MM:SS>` | `local` with `source` `hand`, as Set by hand sends it | Sets a time by hand, which holds against network time |
| `page zone <index> time phone\|hand <moment>` | Both, as one write | The zone first, then the moment read in it |
| `page time bad` | `{"local":"bad","source":"phone"}` | Refuses it, `bad_value`, so the error cue plays |

- **The answer is one line:** `@page <status>` for a write kept, `@page <status> <code>` for a refusal, such as
  `@page 400 bad_value`. A line the word cannot read writes nothing and prints `@page error <why> (try: …)`. A moment
  goes to the route as typed, and only digits, `-`, `:` and `T` are taken, so it cannot break the JSON. The route
  judges its form and the calendar, as it does the page's.
- **The cue is logged in every build:** `page cue: success`, `page cue: error`, `page cue: silent (recording)`, and
  `page cue: silent (toast sounded)` when Settings' key toast sounded instead (`live_model.cpp`, `PageCue`). A
  person's own log tells which sound played too, and the line names no secret.
- **No join, disconnect, forget, scan or key write:** each touches the live network or a secret, and the bench makes
  none of them. Wi-Fi's and the key's writes stay walked through a phone.
- **It needs no access point.** The route's work reads none of it, so the word runs with the access point down.
- **The path, step by step:**
  - The word runs on `bench_console`'s task, whose stack is internal. It builds the page's body and calls
    `web_portal::BenchTimeWrite`.
  - `BenchTimeWrite` applies the route's limit, its parse and `ApplyTime`'s `DecideTime`, as `Write` does after the
    read. The save runs on `portal_save` (`RunOnInternalStack`), and the outcome is told to the live model's
    `OnPageWrite` on the console's task. That hands it to LVGL's task, which lands the time and plays the cue.
  - The `Host`, the type and the socket are the HTTP hop's, and are not checked.
- **One save at a time still:** in a bench build `RunOnInternalStack` takes a lock, since the console and the server
  may both save. A shipped image has one caller and no lock.
- **Two switches, so `web_portal` names no feature:** `CONFIG_FOLLOUP_BENCH_PAGE_WORD` (`components/folloup/Kconfig`)
  defaults to n and is on in `sdkconfig.bench`. It selects `CONFIG_WEB_PORTAL_BENCH_WRITE`
  (`components/web_portal/Kconfig`), which has no prompt and compiles `BenchTimeWrite` and the lock. The word lives in
  `folloup` (`page_bench.cpp`), beside the cue it walks and the other bench words, so `web_portal` needs no console.
- **A shipped image holds none of it:** `nm` finds no `BenchTimeWrite` or `page_bench` symbol in `build/folloup.elf`,
  and `strings` finds no `@page` in `build/folloup.bin` (`[D]` 2026-12-27, `idf.py build`). The bench build has both.
- **Host tests:** `portal_api_bench_test` runs every check of `portal_api_test` against the bench build's
  `portal_api.cpp`. Then it holds `BenchTimeWrite` to the route: 17 bodies, each answered, saved and told as
  `PUT /api/time` does it from the same clock. It runs the word through app_hooks' console words: each write with its
  exact line, `page time bad` and a moment out of the calendar told as failed, and 29 lines refused with nothing
  written or told. No Wi-Fi or key write is made. `live_model_test` checks that each cue played is logged once, and
  logged silent under a recording.
- **Walked on a V1.0** (`[FW]` 2026-12-28): each of the word's five forms answered and cued once, the clock
  and zone put back after (The setup page's server: the time's writes). Not yet on a V2.0.

### The Gemini key's news

**A key saved, deleted or refused by Google is told on the page and on the glass, each as a toast; the glass's
carries its sound** (`[P]` 2026-12-26: the briefs `key_toast_ux2.md`, the words `key_toast_strings2.md`, the drafts
`key_toast_page_sheet1.png` and `key_toast_glass_sheet1.png`).

- **On the glass, on Settings:** the done toast "Gemini key saved", the info toast "Gemini key deleted", and the error
  toast "Gemini didn’t accept the key. Check it on the setup page." for a 400, 401 or 403 only. A no-answer, a 429 or
  a 5xx says nothing, and Google accepting the key lights only the star. Each sounds as its kind does
  (`ToastSoundOf`). Nothing sounds without a toast but the page write's own cue (The setup page's cue).
- **Raised on LVGL's task** by `live_gemini.cpp`'s pass, from the service's snapshot against what the last pass saw:
  `configured` changing, or `SettingsSnapshot::stores` moving for a key stored over a key stored, or `key_refused`
  turning on. A key stored or refused at the boot is no news. The record (`KeyNews`: kind, generation, told) is the
  model's, the latest replacing any older news still untold. News raised while Settings is covered waits or is
  dropped, and on Settings on top it waits while something holds it (below, What holds the key's news). The hook in
  `live_gemini` asks Settings (`KeyNewsRaised`, `settings::KeyNewsChanged`), and its answer says whether Settings
  holds the news untold; a saved or a deleted neither told nor held is marked told as the hook returns.
- **On the page:** its own small toast under the header (`ui.ts`; no ui-sdk toast, the person's choice: +928 B
  gzipped against the SDK's +10,595 B, `[MEAS]` 2026-12-26, `embed.py`). It stays 5 s, an update restarting the
  timer; an error is announced as an alert, the rest as a status; it takes no touch or focus. It is updated in place: "Gemini key saved", with "FolloUp checks it with Gemini once it
  joins Wi-Fi." while `checks.gemini` is `unchecked` and Wi-Fi is not joined; then "Gemini accepted the key", or
  "Gemini didn't accept the key" with "Delete it, then add it again."; "Gemini key deleted". A verdict is told only
  when a poll sees it change, never on the first read. The Gemini row's word follows `checks.gemini`: No key, Saved,
  not checked, Checking…, Accepted, Not accepted. Refusals stay inline.
- **Tests:** `live_gemini_test` (each change once, an offline store over an unchecked one, a no-answer silent, a
  saved Settings holds kept untold in `TestKeyNewsHeld`), `settings_lvgl_test` (each toast's kind, mark, sound and
  lines, the held news, the drops), `portal_state_test`
  (`TestKeyCheck`), and the page's `key_toast.spec.ts`.
- **Not yet seen:** any of it on a Sticky or a phone.

#### What holds the key's news

**The key's news never takes the place of a toast that is not its own. Of news raised while Settings is covered, a
refusal waits, untold, and a saved or a deleted is dropped; news already held survives an overlay or a recording. On
Settings on top, any of the three waits while something holds it, and is told once, with its sound, when nothing
does.**

- **Covered** means another screen or an overlay over Settings, or a recording open or being saved, so no toast
  sounds into the clip (The setup page's cue). A held refusal is dropped if it clears first.
- **What holds it on top:** a format, an Archive or a scan running, a scan's silent first second included, and any
  toast on Settings but the key's own news (`OtherToastShowing`). That is a format's wait and outcome, and the error a press raised, such as Format SD's "No SD
  card" or a refused Mic or Wake word flip. It is any news a recording or its transcription ends with too: "Recording
  saved" and every other, a recording too short or with no speech, and "Mic is off" from a hold refused. The rule is
  read from the toast standing, so a new outcome needs no list. The unlock sound and a press still at work hold it
  too, while `TellKeyAfterPress` waits; the lock screen's own news, told as that sound ends, then holds it as any
  toast does (below, When the key's held news is told).
- **A redraw tells nothing while something holds it:** the card's free space read again or a Wi-Fi change
  (`TestKeyRefusedRedrawDuringSaveOutcome`, `TestKeyRefusedRedrawDuringRecordingOutcome`,
  `TestKeyRefusedRedrawUnderFinger` `[HOST]`).
- **A saved or a deleted is held as a refusal is** (`[P]` 2026-12-28, "Show it after", §5); raised while Settings is
  covered, it is still dropped. Only the latest is told, since the latest replaces older news still untold (above),
  and the page's cue and the toast's sound follow The setup page's cue's "Settings on top makes one sound"
  (`TestKeyNewsAfterToast`, `TestKeyNewsAfterFormat` in `settings_lvgl_test`, `TestKeyNewsHeld` in `live_gemini_test`
  `[HOST]`).
- **News still held as Settings is left is told the next time Settings is on top** (`[P]` 2026-12-28, "Show it on
  return", §5), which may be minutes or hours later. It is never false: newer key news replaces it
  (`TestKeyNewsHeldAsSettingsLeft`, `TestKeyRefusedPressLeaves` `[HOST]`).

#### When the key's held news is told

**Held news is told once, after whatever covered Settings or stood over it has gone, the press that took it away has
done its own work, and any unlock sound has played. A toast that comes with that press or that uncovering goes
first.**

- **Held news is told only on Settings on top, once what held it has gone, after the press that took it away has done
  its own work** (`TellKeyAfterPress`); while that wait runs a redraw tells nothing. A button's work is done in the
  same read, so the toast going and the news coming are one frame, as after the 5 s (`TestKeyRefusedOneFrame`
  `[HOST]`). A finger's is done at its lift, and the router's lift observer starts the tell ahead of the lift's frame
  (`router::SetLiftObserver`). A tap costs two frames, the toast going at the landing and the news at the lift. A
  swipe costs no more, its page turn and the news in one (`TestKeyRefusedFingerFrames` `[HOST]`). While the finger is down
  a redraw tells nothing, since its lift may open a dialog whose answer covers the news
  (`TestKeyRefusedRedrawUnderFinger` `[HOST]`).
- **An overlay closing hands the news to the press that closed it** (`[P]` 2026-12-28, "Fix both now", §5).
  `OnCovered` starts `TellKeyAfterPress` and then draws what changed under the overlay, so that redraw tells nothing. A
  dialog closes before it answers (`widgets::OpenDialog`'s `done` runs after `router::CloseOverlay`). So "Format SD
  card?"'s Format raises the format's wait after Settings is uncovered: news told there would sound and be covered at
  once, never seen. It waits through the wait and the outcome instead, and is told when the outcome goes
  (`TestKeyRefusedFormatChosen`, by a finger and by OK `[HOST]`).
- **The unlock sound plays first, then the lock screen's own news, then the key's** (`[P]` 2026-12-28, "Wait like
  lock news", §5). Unlocked with a sound, the lock screen's wait of the unlock sound's 105 ms and 15 ms more runs
  whether or not it holds news (`lock_screen::UnlockSounding`). The key's news waits for it, as the lock's own news
  does, since the buzzer keeps only the latest request: `TellKeyAfterPress` asks every 20 ms until it ends. The news
  then costs one partial refresh after the unlock's full one (`TestKeyRefusedUnlockAlone` counts the two frames
  `[HOST]`). News the lock screen held is told as that wait ends, before the key's next ask, so it stands first and
  holds the key's news as any toast does; the key's news is told when it goes (`TestKeyRefusedUnlock` `[HOST]`).
- **A press that leaves Settings, covers it or raises its own toast keeps the news held.** The press's own toast
  stands its 5 s, and the news is told when it goes; a refused Mic or Wake word flip raises its error in the press's
  own work, so the news finds it standing (`TestKeyRefusedPressRaisesToast` `[HOST]`). Left or covered, it is told the
  next time Settings is on top (above, What holds the key's news; `TestKeyRefusedPressLeaves`, by OK and by a finger,
  `TestKeyRefusedOutcomeGoneUnderOverlay` `[HOST]`).
- **For the key's news a recording lasts until its save is done** (`[P]` 2026-12-27, "Fix it", §5): through the save
  sheet and "Saving recording…" too (`Record().phase` not idle, `Recording` in `settings.cpp`). The sheet closing
  uncovers Settings in the pass that shows "Saving recording…", so a refusal told there would sound and be covered at
  once, unseen. It is told once, with its sound, when the save's outcome toast goes (`OnToastGone`), or when Settings is
  next on top with nothing recording. The same holds for a recording too short to keep and for Discard on the sheet
  (`TestKeyRefusedInRecording`, `TestKeyRefusedAfterSaveSheet` in `settings_lvgl_test` `[HOST]`).

### Gemini

**`gemini_service` is the earlier firmware's key store and its check with Google, and `live_gemini.cpp` puts it
behind the status bar's Gemini star; Transcribe is part 2's and Summarize part 3's (below)**
(`[P]` 2026-12-22, "Three parts").
The key comes from the bench build's console until the setup page takes it (`[P]` 2026-12-22, "Bench build only").

- **The key is the earlier firmware's NVS entry**, namespace `gemini`, key `api_key`, in plain NVS
  (APP_ARCHITECTURE §8), so a board the old firmware set up keeps its key. It is loaded at kReady, before Wi-Fi
  starts. A stored value that is no key's text counts as no key.
- **A key is never judged by its shape; Google judges it** (SECRETS §4). Any 1 to 128 characters of printable ASCII
  with no space, trimmed, is taken, as BYTE-90's `ai_keys` takes; a working AI Studio key measured 53 characters there.
  A stored key's length is logged, never its characters.
- **The check is the earlier firmware's request**: a GET of `models/gemini-2.5-flash-lite` with the key in the
  `x-goog-api-key` header and the certificate bundle, on a `gemini_auth` task of 8192 bytes that ends with the check.
  Each check logs its stack's room never used: 4420 to 4500 bytes on a V1.0, at boot and on `gemini check`
  (`[MEAS]` 2026-12-22). Gemini is ready while a key is stored and Google answered 2xx. An answer for a key since
  changed is dropped, by the earlier firmware's generation count.
- **The key is written to NVS outside the state's lock**, under a lock of its own, so a status read never waits on
  flash; the state changes only once the write or erase has returned.
- **The star shows while Gemini is ready and Wi-Fi joined**, the earlier firmware's status bar rule. The service's
  events arrive on its own tasks, and `live_gemini` asks LVGL for one pass (`lv_async_call`), as `live_wifi` does. The
  pass reads the
  service's state then, so many events make one pass and an older event's state never wins.
- **What the port changes from the earlier firmware's service**, by the secrets rules (`secrets-handling` skill):
  - The key lives in one fixed buffer, wiped where it stands, never a `std::string`. The check's copy is wiped as its
    task ends.
  - Text no key could be is refused before it is stored, and writes nothing.
  - The old's Kconfig key, its last four characters and the setup page's routes are gone. The setup page saves
    and deletes the key through its own routes (§19, The setup page's server: the key's writes).
  - A key Google refused (400, 401 or 403) is not sent again at every Wi-Fi event, where the earlier firmware sent it.
    Any other answer — 408, 429, a 5xx — or none is tried at the first Wi-Fi event a minute or more later, so the scans
    and other events while joined do not repeat a check Google turned away for its quota or its own fault. A rejoin, a
    new key or `gemini check` sends the key again at once, after either.
  - The HTTP client and TLS log at warning, so no build prints the header.

### Gemini's key at the bench

**Only a bench build takes the key, by a console word the person's own script sends, and the console keeps none of
it** (`[P]` 2026-12-22, "You run the script once"). The setup page replaces this when the portal is ported.

- **The bench words**: `gemini` logs whether a key is stored (never the key), the network, the check, Google's last
  status, the model's name, the error and the star; `gemini check` checks the key again. With
  `CONFIG_FOLLOUP_BENCH_GEMINI_KEY` on, `gemini key <key>` stores a key and `gemini forget` erases it. Each answers
  only "key saved", "key refused", "key not saved" or the like. The switch is `default n`
  (`components/folloup/Kconfig`), on only in `sdkconfig.bench`, built in `build-bench/`; a shipped build answers
  `gemini key …` as an unknown word, without echoing it. `make_dist.py` refuses a release built with any
  `CONFIG_FOLLOUP_BENCH_` switch on. After `gemini key` the console logs its own stack's room never used, since the
  word runs on the console's task.
- **The console's line is 160 bytes and wiped after each command**, so a key a bench word took does not stay on its
  stack. By `console_line.h`'s rules, a longer line is dropped whole with "a line past 159 characters dropped", never
  cut, as BYTE-90's console does, so a cut key is never stored as another. An unknown command's warning names its
  first word only.
- **Known gaps**: the HTTP client keeps its own copy of the header until it is freed, unwiped; and the UART driver's
  receive buffer holds the bench word's bytes until they are read over. Both are in internal RAM, read back only by a
  core dump or a debugger.

### Gemini's host tests and walk

- **`gemini_service_test`** runs the service on stand-ins for NVS, the HTTP client and the check's task — 105
  checks:
  - **Boot**: a key of 39, one of 53 not starting `AIza`, none, a space inside, too long, NVS closed.
  - **Store**: any key's text, trimmed; text no key could be refused; the length logged and the characters not; NVS
    refusing a write or an erase.
  - **Check**: the request and the wipe of its key; Google's yes and no.
  - **Retry**: none for a refused key (400, 401, 403) until a rejoin; 408, 429, 500, 503 and no answer a minute on,
    never sooner.
  - **Races**: a rejoin, a new key and `gemini check` at once; a dropped answer for a changed key; a task that cannot
    start.
  - **Forget and logs**: forgetting erases the key, and no line logged holds a key.
- **`live_gemini_test`** checks the star's rule, one LVGL pass for many events, a pass reading the state then and not
  an older event's, a bar told only of a change, and that a shipped build's console stores and erases nothing — 16
  checks.
- **`live_gemini_bench_test`** compiles `live_gemini.cpp` as the bench build does, through
  `tests/host/stubs/bench/live_gemini.cpp`, and checks that `gemini key <key>` hands the service exactly the key and
  answers only the outcome, that `gemini forget` says whether it erased, that a word only starting with "key" is
  unknown, and that no line holds the key — 12 checks.
- **`gemini_key.py --selftest`** checks the script's reading of the console with no board: a line holding the key
  is never kept, Google's answer counts only after this key's check started, the stored length is read, and its rule
  for a key's text matches the board's — 15 cases.
- **`console_line_test`** checks the console's line (`components/bench_console/console_line.h`): 159 characters are run as
  sent, 160 or more are dropped whole, a key cut by the room is never run, and the line after a drop starts clean —
  13 checks.
- **`live_wifi_test`** checks that the Gemini service hears each Wi-Fi event's connection, and **`live_model_test`**
  that kReady starts Gemini once, before Wi-Fi, and its star reaches every bar.
- **The walk**: flash the bench build, run `python3 tests/bench/gemini_key.py` from the person's terminal (the key from
  `GEMINI_API_KEY`, `~/.folloup/gemini_key` or a prompt that does not echo, never seen by an agent), then flash the
  shipping build back. The star should show once Wi-Fi joins and Google accepts the key.
- **On a V1.0 with the person's AI Studio key** `[MEAS]` 2026-12-22: Google answers 200 for Gemini 2.5 Flash-Lite,
  `gemini` reads `ready=1 star=1`, and the star stands beside the Wi-Fi mark on Home's bar. After a reset the key
  loads and Google accepts it 0.9 s after the check begins, on the bench build and on the shipping build. On a
  V2.0 the star stands on the bar and Google answers its requests; the load is not timed there (`[FW]` 2026-12-31).

### Transcribe

**A recording is transcribed by the earlier firmware's three requests to Gemini, on its one-at-a-time
`transcription_service`, and the recording session writes the transcript beside it on the card; the screens tell it
through the approved requests, unchanged** (`[P]` 2026-12-21, "focus on the logic port").

- **Three things start one**: Vibe check's Transcribe and Details' Transcribe, through the session's
  `BeginArchivedTranscription`, which reads the recording's WAV back from the card; and a save while Gemini is ready,
  which hands the clip just recorded straight over (`SubmitTagSelection`). Gemini is ready by the star's rule: the key
  accepted and Wi-Fi joined. Vibe check's box says which of the two is missing.
- **`gemini_service::Transcribe` is the earlier firmware's**: a resumable upload's start, whose answer's
  `x-goog-upload-url` header names the upload; the upload, the 44-byte WAV header and the clip's chunks streamed with
  `upload, finalize`; then `generateContent` of `gemini-2.5-flash-lite` on the file's URI with the old's verbatim
  prompt at temperature 0. The upload waits 30 s and the generation 60 s. The start and the generation carry the
  key, copied for the call and wiped at its end; the upload carries none, and its address is its session, never
  logged.
- **One runs at a time** on a `transcription` task of 8192 bytes at priority 2, as the old's. A second start, a start
  with Gemini not ready and an empty clip are refused with the old's codes and messages. A hold is refused while one
  runs (`kTranscriptionInFlight`), whether the session or the model knows it first.
- **The outcome lands on LVGL's task.** The service tells its end on its own task, with no lock held; `live_model`
  hands it to LVGL's next pass, where the session writes the transcript (`SaveTranscript`), every live list takes the
  words in place, and the model's request lands on its owner — Vibe check's, Notes' or To-dos' after a save (told by
  Record on whatever screen is on top), or Details' own. Details shows the words as the card now holds them (Whole
  words). A transcript saved lists the card again at the next poll, so
  the summaries' sources count it (Summarize, below).
- **"Transcribing…" is a mark on the live lists**, never on the card: the row of the recording being transcribed says
  it in every list, the Sticky and Vibe check's deck, and each listing while it runs marks it again. A save's row joins
  at the next listing already marked.
- **Google's limit** (`RESOURCE_EXHAUSTED`, 429) at the generation lands as `TranscribeFailure::kLimit`, the screens'
  Gemini-limit sentence. Only the generation's answer is read for Google's status, as in the old: a limit at the
  upload's start or finalize is `upload_start_failed` or `upload_finalize_failed`. Those, any other failure, and a
  transcript the card refused land as the generic sentence. The recording stays, audio only.
- **What the port changes from the old**: the handler is told with no lock held; the log names a transcript's
  length, never its words; and the generation's answer is capped at 32 KB. An end the session is not waiting on is
  dropped on LVGL's task: a refused start's, which the start already answered, and one that lands after another
  request has begun.

### Transcribe's host tests and walk

- **`gemini_transcribe_test`** runs `Transcribe` on scripted stand-ins for the HTTP client, in 59 checks in all, 17
  of them part 3's text requests (Summarize's host tests, below). It checks
  the three requests, their headers and order, the WAV header and the samples across chunks, the prompt and the file's
  URI, and a transcript joined and trimmed. It checks the key: one wipe a run, none on the upload, and neither it nor
  the upload address in the log. It checks each failure: no key, an empty clip, 403 at the start, no upload address, a
  write cut short, 500 at the upload, no file URI, 429 `RESOURCE_EXHAUSTED`, a blank transcript, no candidate, and an
  answer over 32 KB.
- **`transcription_service_test`** runs the worker on a stand-in Gemini, in 41 checks. It checks the refusals and their
  codes, the task's name, and one request at a time. It checks that the clip is let go before the handler hears the
  end, and that the handler reads the in-flight flag with no lock held. It checks Google's code kept on a failure, a
  task that cannot start, and no words in the log.
- **`recording_session_test`** adds the session's three paths — a save that transcribes or not, an archived start,
  its refusals and a clip that does not load, the transcript written or kept out — 106 checks in all.
- **`live_model_test`** adds the glue: Vibe check's Transcribe through a listing, Details' through Google's limit and
  then its words, a save's transcription landing through Record, and stale ends dropped.
- **The walk on a V1.0** (`[MEAS]`, 2026-12-22): a 5.8 s note held and saved with Gemini ready landed its transcript
  6.3 s after the save, with Gemini's three requests at 6.0 s (the upload 2.0 s). The transcript and metadata write held
  the card 150 ms, and the WAV's 379 ms. Its row and Details showed the words, and both kept them after a reset.
  Transcribe on an older audio-only note loaded its 4.8 s clip in 111 ms and landed in 8.6 s. The worker kept 3868 of
  its 8192 bytes unused. Not seen: "Transcribing…" on the glass, which the walk's port held through the wait, and a
  fresh save of clear speech: the room drowned the Mac's voice, so Gemini answered timestamps. A V2.0 transcribed each
  of its 114 recordings after its save, and did not walk the Transcribe button (`[FW]` 2026-12-31).

### Summarize

**Summary's two summaries are the earlier firmware's `summary_service`: Gemini's words about the last three days'
transcripts, one request at a time, each kept on the card in `summaries/`; `live_summary.cpp` puts them behind the
approved Summary, unchanged** (`[P]` 2026-12-21, "focus on the logic port").

- **The sources are the earlier firmware's**: the archive's recordings of the kind — a To-do for the to-dos', a Note or an Idea
  for the notes' — saved in the last three days, oldest first, each with its transcript, read whole from the card
  (Whole words). An audio-only recording is counted and left out: summarizing never transcribes. While the clock reads under a week past 1970, every recording is
  in the window.
- **The requests are the earlier firmware's** (`gemini_service::GenerateText` and `CountTokens`): `countTokens`
  measures the prompt, where a refused count falls back to four characters a token; `generateContent` of
  `gemini-2.5-flash-lite` at temperature 0 writes the summary. Each carries the key as Transcribe's do. The prompts and
  the budgets are its own, word for word.
- **Over 120 000 tokens the oldest entries go first**, and the summary is marked `truncated`. When one entry alone is
  still over, it takes the earlier firmware's chunked path. The entry is cut into parts of 60 000 tokens at most, at
  the first break near the middle in this order: paragraph, line, sentence, semicolon, comma, else the middle itself.
  Each chunk is summarized. The rollup then merges the chunks' summaries into one, a level at a time, four levels at
  most.
- **The summary and its metadata are saved as the earlier firmware's files**, `summaries/notes_latest.txt` and
  `.json` and the to-dos' `todos_latest`, so a card it wrote reads as it is. They are read at kReady and again when a
  card is put in or taken out. From a card not seen before none are shown until Scan files lists it, as its lists are
  empty (APP_ARCHITECTURE §12, A card not seen before). A format drops them, as its `app_shell` did. A summary the card will not take is
  a failure, and the one before it stays.

### Summarize's request and outcome

**A summary is asked on a task of its own and lands on LVGL's task, where the screens tell it in the approved
sentences.**

- **One runs at a time** on a `summary` task of 8192 bytes at priority 2, which ends with it. A second request, or one
  before Init, is refused with nothing changed. A task that cannot start is the earlier firmware's queue failure, which the screen
  tells as the request never started.
- **The outcome lands on LVGL's task.** The service tells each change with no lock held, numbered by its `sequence`.
  `live_summary` hands it to LVGL's next pass, which drops an event older than one landed. It keeps the summaries'
  words and lands an outcome once, by its generation, through `FinishSummary`. Summary on top is drawn again only for
  new words or an outcome, so a reader keeps their page, and when Wi-Fi or Gemini changes or the sources do.
- **The failures are the screens' approved sentences.** Google's limit (`RESOURCE_EXHAUSTED`) is the Gemini-limit
  sentence, and a task that cannot start is "Couldn’t start the summary". Every other code is the generic one:
  `gemini_not_ready`, `storage_read_failed` with no card, a card that does not list or no source's transcript reading,
  `no_summary_source`, a blank or failed answer, a chunk that cannot be cut, a rollup still too large, and a save the card refused.
- **The sources are counted at each listing of the card** (`summary_service::CountSources`, the worker's own window).
  Summary's "nothing to summarize" cause shows at a count of 0, and with no card the count is unknown. A transcript
  saved, a card change and a `no_summary_source` failure each list the card again.
- **What the port changes from the earlier firmware**: a task per request in place of a worker always running, and
  the handler told with no lock held. The loop that cuts text to fit and the loop that groups items to fit are each
  written once, where it had two of each. The source count for Summary's cause is new. The log names lengths and counts, never
  a transcript's or a summary's words.

### Summarize's host tests and walk

- **`summary_service_test`** runs the service on a temporary card folder with stand-ins for the archive and Gemini,
  in 79 checks. Gemini counts 50 tokens for each `j`, which the earlier firmware's words never hold, so a case reaches
  each budget on purpose. It checks the refusals, the card's summaries at Init, and the window, kinds and order. It
  checks the prompts word for word, the metadata, and the files on the card. It checks every failure a request can
  reach, with the summary before it kept. The chunk and rollup splits that fail and `summary_empty` are guards kept
  from the earlier firmware, which no input reaches. It checks the oldest dropped first, and the chunked path's four
  parts, chunks and rollup. It checks a rollup that never fits, a refused count, a refresh and a format,
  `CountSources`, each source's words from the card, one that does not read left out, and no words in the log.
- **`gemini_transcribe_test`** adds `GenerateText` and `CountTokens`: one request each of the earlier firmware's
  model, the prompt as its one part, temperature 0 for the generation alone, and Google's errors kept. An empty prompt and no key ask
  nothing, and no line logged holds a prompt's or an answer's words.
- **`live_model_test`** compiles `live_summary.cpp` with a stand-in service: the card's summaries at kReady, the
  sources at a listing, and Summarize refused with no Wi-Fi or Gemini. It checks an outcome landed once and drawn, an
  outcome told again that does not end the next request, and an older event dropped. It checks that the same words
  draw nothing, Google's limit, a recount after none to summarize, and a request never started, either way. It checks
  a link change, a card change, a card not seen before and a format.
- **The walk on a V1.0 passed** (`[MEAS]`, 2026-12-23). Gemini read ready 25 s after boot. Summarize on Notes counted 9
  recordings in the window, 2 transcribed and 7 audio only, and sent one request of 172 tokens. The summary of 397
  characters landed 2.4 s after the press, and the `summary` task kept 3556 of its 8192 bytes unused. It ran to two
  pages, and the second stayed in view after a `gemini` word. The To-dos' Summarize stayed disabled at 0 sources.
  After a reset, the notes' summary came back from the card. No glyph showed as a box.
- **Not seen on the board:** the wait's frame, not caught; Summary on page 2 when Wi-Fi changes;
  a chunked summary.
- **A V2.0 summarized Notes** from Summaries (`[FW]` 2026-12-31).

### Welcome's first-run flag and the charger

**Slice 6's part 1 stores Welcome's first-run flag in NVS and draws the bar's bolt while USB is plugged in; no
screen changes.** It ports the earlier firmware's `OnboardingViewed` and `MarkOnboardingViewed`. The bolt follows USB
by the person's call, in place of the charge state the old's `power_service` read. The rest of `power_service` is the
board's already: the latch, the charger's pins and the
power-input ADC are `board::Init`'s, and the gauge and the RTC are `devices`'.

- **The flag is NVS's `app_state/onboarded`**, a `u8` of 1, by the earlier firmware's names (`[P]` 2026-12-23, "Plain
  NVS, old's names"; APP_ARCHITECTURE §8). A board that ran the earlier firmware and finished its onboarding skips
  Welcome.
- **It is read at `kBoardUp`, before the shell builds Home**, so Home's first entry opens Welcome only at a first
  run (§18). A namespace or key not found, or a read that fails, is a first run, as the old's.
- **Leaving Welcome at the first run sets it** on LVGL's task, as the zone's Save writes NVS. Leaving from Setup
  guide leaves it alone. A write that fails is logged, and the boot still counts Welcome seen, so it shows again
  only at the next boot.
- **The model reads it through `LiveWelcome`.** On the host it reads the stand-in NVS's flag, as the device does (§6).
- **`welcome`** prints the flag this boot holds and the one stored; **`welcome unset`** erases the key, so the next
  boot is a first run again, for a walk of it.
- **The bolt shows while USB is plugged in** (`[P]` 2026-12-23, "the battery icon should have a bolt version when
  usb is plugged in indicating charging"). `board::UsbPresent` reads it on GPIO9's VIN sense (STICKY_HARDWARE_SPECS
  §5.4). The status task reads it at each 2 s poll, and a plug in or out reads the battery and sets every bar
  once. With no level read there is no bolt, as the old's.
- **A USB read that fails counts as unplugged**: `board::PowerInputMillivolts` gives -1, and `board::UsbPresent`
  reads that as no USB, so the bolt would go for one poll. Whether a read fails on the board is open (§7).
- **The charger's STAT goes high once the battery is full**: on a V1.0 at 100 % on USB it read low only in the first
  minute after each boot (`[FW]`, 2026-12-23). The old's bar, which read STAT, would show no bolt on USB then.

### Welcome's first-run flag and the charger: tests and walk

**The host test covers the flag, its words and the bolt; a V1.0 walked the first run and the bolt on USB, and a V2.0
the first run's Skip.**

- **`live_model_test`** checks the bolt on USB whatever the gauge's current, and with no level. It checks a plug in
  and out drawn at the next poll, once each. It checks the flag read at boot, set and committed at a first run's
  leaving, and untouched from Setup guide. It checks a stored 0, a read or a
  write that fails, and the `welcome` words, in 651 checks `[HOST]` 2026-12-23.
- **The walk on a V1.0 passed** (`[FW]`, 2026-12-23). The first boot after the flash logged the flag not seen,
  and Welcome's card 1 was the first frame. Skip returned to Home and stored the flag, and after a reset Home was
  the first frame. Setup guide opened Welcome over Settings, and Skip left the flag stored.
- **The bolt on USB walked on a V1.0** (`[FW]`, 2026-12-23): at 100 % on USB it showed at boot, at about 70 s and
  130 s, past two battery reads, and on Settings.
- **Not seen on the board:** the bolt going and coming back as USB is pulled and plugged in, a `welcome unset`
  walk, and Setup guide on a V2.0.
- **A V2.0's first run showed Welcome, and Skip returned to Home** (`[FW]` 2026-12-31). After a reset Home came
  up first.

### Power-off

**Slice 6's part 2: OK pressed while UP is held asks "Shut down device?", and its Ok turns the Sticky off with the
bar's power mark left on the glass.** It ports the earlier firmware's chord (`app_shell.cpp`), `ShowShutdownModal`,
`ShutdownTask` and `power_service::RequestShutdown`. The dialog is the kit's, drawn for the person's yes
(`poweroff_dialog_mock1.png`, `poweroff_bar_optB.png`, `[P]` 2026-12-23).

- **The chord is UP already down when OK goes down**, in the order the input watcher saw them
  (`key_rules.h`'s `UpOkChord`). Its OK presses nothing and records nothing, its release does nothing, and the held
  UP steps no more. UP's own press has already reached the screen. UP alone, OK alone, or OK first with UP after,
  do what they always do. There is no touch way to it, as in the earlier firmware.
- **It opens the kit's dialog over the screen on top**, with the earlier firmware's title and message:
  "Shut down device?" and "Your device will power off. Do you want to continue?" (`[P]` 2026-12-23, "Keep the old's
  words"). The action reads "Ok" (`[P]` 2026-12-23, "Change the shutdown button's label to just "Ok""; DESIGN →
  Labels and states). The ring starts on Cancel, as the earlier firmware's did. Cancel closes it, and the dialog leaves
  nothing behind. What the chord's UP press did on the screen beneath, before the dialog opened, stays.
- **The chord does nothing while the card is being written or formatted**, as the earlier firmware's did. It also does nothing
  while a dialog or the keyboard is open (`[P]` 2026-12-23, "Nothing"; `widgets::KeyboardOpen`); over its own dialog
  it only puts the ring back on Cancel, where the chord's UP press moved it off. It opens over any
  other overlay: over an actions sheet `[HOST]`, over the Sticky `[FW]` 2026-12-23. The earlier firmware replaced its
  own modal.
- **Ok sounds the press's tick and nothing more** (`[P]` 2026-12-23, "The tick only"). The earlier firmware played a
  shutdown melody of its own.
- **Ok puts the power mark in the bar** in the partial refresh that closes the dialog (`[P]` 2026-12-23, "Show the
  power glyph"). `MarkPoweringOff` keeps it in `Status()` whatever the bar is drawn from next. Every press is
  dropped from Ok on (`HoldInput`), and the chord opens nothing again.
- **The board leaves once that frame is on the glass** (`AfterNextFrame`). A card write still running is waited
  for, at most 10 s, polled every 50 ms. A change to the archive's index not yet in the flash is then written there
  (`archive::FlushCache`; APP_ARCHITECTURE §12), so the next boot has it; one that does not write is logged and holds
  nothing up. The RTC's interrupts are then cleared, the panel sleeps, and on battery the latch is released (STICKY_HARDWARE_SPECS §5.3). A rail that does not fall, and USB, which feeds the rail whatever
  the latch says, end in soft-off: deep sleep until a key. A rail that did not fall has the RTC cleared again first.
- **A leaving that falls through gives the keys back** (`power_off::Failed`): a board still running after deep sleep
  clears the power mark and drops presses no more, as the earlier firmware's `ShutdownTask` did on a failed
  shutdown. It is not yet seen on the board.
- **Two departures from the earlier firmware's leaving.** It cut the power at once, mid-write or not; the port waits
  out a write. Its soft-off woke on the power button only; the board's deep sleep wakes on OK, UP or DOWN.
- **`key chord`** presses OK while UP is held, once, for a bench walk (`lvgl_display::PressChord`).

### Power-off: tests and walk

**The host tests cover the chord, the dialog and the leaving; the walk on a V1.0 is below.**

- **`key_rules_test`** checks the chord: OK while UP is held, its OK spent to its release, a second chord while UP
  stays down, and no chord for OK alone or OK before UP.
- **`power_off_lvgl_test`** checks, on LVGL's real dialog and router:
  - the deferred open, the words, the two stops and the ring on Cancel;
  - Cancel leaving nothing;
  - the chord ignored while the card is busy, another dialog or the keyboard is open, and opened over an actions
    sheet;
  - the chord again over its own dialog, which puts the ring back on Cancel, and a later dialog never taken for it
    once it was deleted unanswered;
  - Ok's held presses and power mark, kept in `Status()`, the chord refused after Ok, and one leaving after the
    frame;
  - a leaving that fell through, which gives the keys back and clears the mark. It has 28 checks.
- **`live_model_test`** checks the leaving's steps in order, on battery and on USB. The index's copy is
  written before the RTC is cleared, and one that fails holds nothing up. The RTC is cleared again when the rail
  stays, and `Failed` follows when the board still runs. A write is waited for, up to the 10 s bound.
- **The walks on a V1.0 passed** (`[FW]`, 2026-12-23):
  - the chord opened the dialog over Home, over Notes and over the Sticky, the ring on Cancel, and Cancel left the
    screen as it was;
  - a second chord over the open dialog put the ring back on Cancel, from Cancel and from Ok;
  - Ok logged the leaving and soft-off on USB, and a reset booted clean with NVS kept.
- **The chord's UP press reaches the screen first:** with no ring showing, it shows one, which stays on the screen
  under the dialog after Cancel (`[FW]`).
- **Not seen on the board:** the power mark on the sleeping glass (no frame can be read from a sleeping board), the
  chord over the keyboard (`[HOST]` only; no bench word holds a keyboard open), and a leaving that falls through. Nor
  are the index's copy written as the board leaves, the latch released on battery, a key waking the board from
  soft-off, and a V2.0.

### Auto-sleep

**Slice 6's part 3: after 3 min still and untouched the bar takes the sleep mark and the panel sleeps; after 30 min the
chip light-sleeps until OK.** It ports the earlier firmware's `device_sleep_service` and `device_sleep_runtime`, in the
person's stages (`[P]` 2026-12-23, "Old's two stages"). The mark is the earlier firmware's leaf, drawn for their yes
(`sleep_mock1_optB.png`, "B"; `sleep_motion1.md`, "Quick update").

- **The countdown runs only while the board lies still and nobody touches it** (`[P]` 2026-12-23, "Still and
  untouched"). The accelerometer is read every 200 ms. A change of 60 mg summed over the axes, or 25 mg on one, is
  motion; under 20 mg and 8 mg for 2 s is settled (`sleep_rules.h`, the earlier firmware's values `[FW]`). The count
  starts from the later of the last press, the last motion and the moment the board settled. A board whose
  accelerometer does not answer counts as settled, so it still sleeps.
- **A press on a board lying still starts the count again.** In the earlier firmware a press stopped the count, and only
  moving the board and setting it down started it again, so a Sticky left on a desk after a press never slept.
- **At 3 min the bar takes the sleep mark** (STICKY_EPAPER_WAVEFORMS §3.7), and once that frame is whole on the glass
  (`AfterNextFrame`) the panel sleeps and the glass is held (`lvgl_display::HoldGlass`): LVGL draws on, and nothing
  reaches the glass, so the minute's clock and a toast wait.
- **A key, a touch or motion wakes the panel.** The mark goes and the screen as it is now is drawn in one full
  refresh. OK's waking press does nothing else, and still ticks; UP, DOWN and a touch act as they would awake, as in
  the earlier firmware (`lvgl_display::SetPressGate`), unless an outcome toast waits unseen (below).
- **At 30 min from the same start the chip light-sleeps, and only OK wakes it** (`board::LightSleepUntilOk`). Every
  press is swallowed until that wake is told; touch is brought up again (`lvgl_display::RestartTouch`), and the screen
  is drawn in one full refresh. A light sleep the board refuses wakes the glass the same way, and so does a panel that
  did not sleep, which keeps the chip awake (STICKY_HARDWARE_SPECS §6.5); the next try is a full count later.
- **Nothing sleeps under an overlay, during a recording, a card write or format, or a time sync** (`[P]` 2026-12-23,
  "DESIGN's and the old's"): an overlay is a sheet, a dialog, the Sticky's card or the keyboard (`router::OverlayOpen`).
  The count starts when the last of them ends. With the panel asleep, one keeps the chip awake. The access point
  on keeps it awake too, as the earlier firmware's setup hotspot did (§19, The access point).
- **Nothing sleeps while USB is plugged in** (`[P]` 2026-12-23, "Stay awake on USB"), and plugging it in wakes a
  sleeping panel. The earlier firmware slept on USB too.
- **`sleep`** says where the count is; `sleep now` puts the panel to sleep at the next poll and `sleep chip` the chip
  after it, with USB let be until the wake, since the bench is on USB. Nothing that holds sleep off is let be: a
  forced sleep held off is dropped, and USB keeps the Sticky awake again.
- **Not built yet:** the low battery's sleep and its words (DESIGN → Accessibility, Sleep never loses work), so an
  overlay left open keeps the Sticky awake whatever the battery. A Gemini request in flight does not hold sleep off: its
  toast and sound reach LVGL, and the glass shows them at the wake.

#### Sleep and a toast's 5 s

**A toast's outcome leaves by itself after 5 s (§5, `[P]` 2026-12-27), so sleep waits for it, and no 5 s run on a held
glass.**

- **Sleep waits for it to leave:** while an outcome's dwell runs (`widgets::ToastTimed`), sleep is held off as by the
  others, "a toast" in the log, so the glass is never held with a toast due to leave, and the 3 min count again from
  when it left. A wait holds nothing off.
- **A toast that lands on the held glass keeps its whole 5 s from the wake's frame on the glass, whatever wakes it**
  (`[P]` 2026-12-27, "Keep it for 5 s", §5; `widgets::HoldToastDwell`). It is not on the glass until the wake's full
  refresh draws it, about 1 s on a V2.0 and 1.6 s on a V1.0 `[MEAS]` (STICKY_EPAPER_WAVEFORMS §4). The 5 s start at
  that frame's end, LVGL's refresh-ready after the panel's call returns, not `lvgl_display::AfterNextFrame`, whose one
  slot the sleep, the save, the format and Shut down share. The toast stops listening at that frame, so a later frame
  in the 5 s starts none again (`TestWakeFrameStartsDwell`, and `TestDwellScreenAndHold` in `toast_lvgl_test`
  `[HOST]`). Motion and USB plugged in are no press. While such an outcome waits (`widgets::ToastUnseen`), the press gate
  (`OnPress` in `auto_sleep.cpp`) swallows the waking press, UP, DOWN, OK or a touch, as it swallows OK's: it ticks and
  wakes, and never reaches LVGL or the toast's press observer, so whether the wake or LVGL's read runs first changes
  nothing. The gate reads it before it stores the press or wakes the poll, so a poll that takes the press and wakes
  cannot answer first (`TestGateBeforeWake` `[HOST]` for the wake it asks for; the poll's own tick, on another task,
  is not driven on the host). The next press acts and takes the outcome down, as any press does. With no outcome
  waiting, a waking UP, DOWN or touch acts as before, and a wait changes nothing. From the chip's sleep every waking
  press is swallowed.

### Auto-sleep: tests and walk

**The host tests cover the stillness, the stages and the module; the walk on a V1.0 is below.**

- **`sleep_rules_test`** checks the classifier — the base sample, motion by sum and by axis, settled after 2 s and
  kept through a sample between still and motion — and the clock: both stages from one start, a press restarting it,
  a hold and USB keeping it from counting, USB waking a sleeping panel. It has 37 checks.
- **`auto_sleep_lvgl_test`** checks, on LVGL's real router and dialog:
  - the mark in `Status()` at 3 min, the panel asleep and the glass held only once that frame is whole;
  - OK's waking press swallowed, UP's and a touch's not, motion and USB waking it, a wake before the frame leaving the
    panel awake;
  - a dialog, a recording, a card write and USB holding it off;
  - a toast's outcome holding it off until it left, one that landed on the held glass keeping its 5 s for the wake, and
    a wait holding nothing off;
  - with such a toast waiting, a waking UP, DOWN, touch or OK swallowed and the toast leaving 5 s after the wake, the
    next press taking it down, and with none, or a wait, a waking UP acting as before (`TestWakingPressKeepsToast`);
  - the held toast's 5 s starting only once the wake's 1.6 s frame is on the glass (`TestWakeFrameStartsDwell`), and
    the gate's read made before the poll it wakes can release the hold (`TestGateBeforeWake`);
  - the chip at 30 min, every press swallowed until its wake, a refused sleep waking the glass, a panel that did not
    sleep keeping the chip awake;
  - the board counted as settled without an accelerometer, `sleep now` and `sleep chip` on USB, and `sleep now` under a
    dialog dropped. It has 130 checks.
- **`live_sleep_test`** checks the board side against stand-ins: the accelerometer in mg and unread without one, busy
  as a card write, a format or a time sync, and the chip's sleep in order — the buzzer silenced, LVGL's tick stopped,
  the touch bus held across the light sleep, then let go, the tick started and touch restarted — with a refused sleep
  or a tick that would not stop returning false and leaving nothing held. It has 19 checks.
- **The panel's stage walked on a V1.0 passed** (`[FW]`, 2026-12-23, the working tree after `5938485`), by the bench
  scripts on USB with `sleep now`. The bar took the leaf, and the panel slept after `P6 Clean-up`'s pass that finishes it
  (STICKY_EPAPER_WAVEFORMS §3.3 has its time); the clock stayed undrawn for 10 s. OK woke the panel with a full
  refresh, with no leaf and nothing pressed. DOWN woke it and moved the ring. Under the "Shut down device?" dialog,
  sleep held off, and `sleep now` sent there is dropped.
- **The chip's stage walked on a V1.0 passed** (`[FW]`, 2026-12-23, the same tree), on USB with `sleep chip`. It ran
  twice; the second run's log holds the wake. The leaf went on and the chip slept. UP, DOWN and a tap while it slept
  woke nothing. OK woke it after 12 s, and touch restarted. The screen came back in a full refresh with no leaf. A tap
  on a Home tab answered 4 s later. Wi-Fi rejoined on its first retry and the clock synced; the sync held sleep off
  for 0.2 s. The count started again after 2 s still.
- **Not yet walked:** either stage on a V2.0; a board on battery; the card after a wake (STICKY_HARDWARE_SPECS §10).

### The lock screen

**Slice 8: OK pressed twice locks the Sticky, and OK pressed twice unlocks it.** It ports the earlier firmware's
`lock_screen_runtime.cpp`, `epaper_ui/lock_screen.cpp` and the double click of POWER_OK in `app_shell.cpp`, with the
screen drawn on the kit from `lock_mock1.png` (approved 2026-12-01) and its two sounds from the sound draft B
(approved 2026-12-24).

#### The double press

- **The double press is a pure rule** (`key_rules.h`, `OkDoublePress`, 180 ms, the earlier firmware's `iot_button`
  short-press window). `lvgl_display::SetOkDoublePressHandlers(live, pressed)` is its seam: `live` is asked at each OK
  press, on the input task, and at each release, on LVGL's task, so it reads only atomics (`router::OverlayCount()` is
  one); `pressed` runs, on LVGL's task, when the second OK comes up inside the window. Every press ticks at its
  press, except the second OK of a pair: the watcher, which knows a short OK came up less than 180 ms ago while a double
  press is live (`OkSecondOfPair`), gives that tick up to the lock or unlock sound that follows it.
- **Where a double press is live, every OK waits out the window, as the earlier firmware's did** (its pages acted on
  `SINGLE_CLICK`, which fires after 180 ms with no second press). The first OK of a pair presses nothing. `live` is true
  only with no overlay open but the lock screen itself (`router::OverlayCount()`): over a dialog, a sheet, the keyboard
  or the Sticky OK acts at its release, at once, since there it answers the dialog or types a key. UP or DOWN pressed
  while an OK waits flushes that OK first, so no press is reordered. The held OK (1 s) and the chord with UP are not
  delayed: a hold is not a press, and the chord is made of two presses held together.
- **A second OK that is not a pair still ticks.** Its tick is held back at its press (`OkPairTick` in `key_rules.h`);
  held 180 ms or more, it is not a pair, and it ticks then, at the watcher's poll or at its release: no press is
  silent. A pair spends its window, so a third quick OK ticks and starts a new one.
- **The tick's window opens where the keypad's opens, and nowhere else.** `OkPairTick::Up(since, now, live)` starts the
  180 ms window only for a short OK, released while a double press is live (`live` asked at that release), that began
  with no UP held (not the chord's OK) and was not itself the second of a pair. An OK that answered a dialog, a sheet or
  the keyboard (no double press live at its release), the chord's OK, a held OK and the second of a pair open none; the
  keypad's side takes the next OK as a first press that acts alone, so it ticks at its press.
  - A window opened after a dialog's answer would hold the next quick OK's tick back, and that OK, no pair, would act
    180 ms late with no tick.
  - One case is left: an OK the OK gate drops (pressed before the last OK's frame landed) opens a window on the
    watcher's side and none on the keypad's.

#### The screen

- **The lock screen is a full-glass overlay,** as the keyboard is: its own screen object on the router's stack, an empty
  focus group, a full refresh on the way in and on the way out (`router::CloseOverlay`), and the screen it covered back
  with its ring where it was. Nothing in the group means UP, DOWN and OK reach no control; nothing clickable means a touch
  reaches no control; `Record::Begin` refuses a hold over any overlay, so a hold records nothing and sounds nothing,
  and `RecordContext` also tells the session `lock_screen_active`, which names the refusal ("Unlock to record", never
  drawn).
- **What it draws** (every figure from the approved frame, measured on the glass, not drawn by eye):
  - the hour over the minute in `lock-clock`, `scale-160-bold`, `xs` 4 apart from font box to font box (106 px each),
    then `2xl` 48 under the minute's font box the weekday in `label`, and the date one line box (36 px) under it in
    `text-secondary`;
  - the block, the hour's box to the date's line box, is 336 px and centred on the glass: it starts at row 232;
  - each line is centred by its ink, not its advance: a glass-wide label with the words centred, moved by the
    difference, so a glyph reaching past its advance (the "1", the "4", the "M") is drawn whole;
  - with the clock not set, "--" over "--" and no weekday or date; the figure fonts carry the hyphen;
  - the status row is Home's right group (the Gemini star, Wi-Fi, battery and percentage) on white, no band and no
    clock, with the sleep mark at its left while asleep: `widgets::MakeStatusRow`, set by `SetStatusBars` with every
    bar and redrawn only when a glyph or the percentage changed.
- **The clock is 12-hour with two digits** ("09" over "05", midnight "12"), as the earlier firmware's `%02d`, read from
  the model's clock (the RTC's, `Time()`), and the weekday and the date are Home's (`Home()`); no AM or PM is drawn
  (DESIGN's open item).
- **The minute redraws within 2 s** on the live model's status tick (`motion.clock-tick`), which already sets every bar
  once a minute: `lock_screen::Apply` follows the bars in the same locked pass, so one partial refresh draws the
  figures that changed (the minute alone most minutes; the hour too on the hour; the weekday and the date at midnight).
  The earlier firmware had its own 1 s timer; this port keeps one task.

#### Sleep, news, sounds and the bench

- **A locked Sticky sleeps on the same 3 min:** the lock screen stands and the sleep mark joins its row.
- **A touch on the lock screen while awake is no activity** (the earlier firmware's touch was inert whole); a touch, OK
  or UP while it sleeps wakes it, as on any screen.
- **The shutdown chord works while locked,** as the earlier firmware's did (it was handled before the lock check):
  "Shut down device?" opens over the lock screen, and over it the double press is not live.
- **News told while locked is held,** the newest, and told once the covered screen is back (`record::TellHeld`); a
  screen's own news waits for the screen to be on top, as it does under any overlay.
- **Held news is told after the unlock sound.** A one-shot timer waits the unlock sound's 105 ms and 15 ms more
  (`AfterUnlockSound` in `lock_screen.cpp`), so the unlock is heard and then the news; locked again by then, the news
  stays held for the next unlock. A dismissal unlocks silently and tells it at once. The wait runs at every unlock with
  a sound, news held or not. Settings' Gemini key news and the lists' held transcription outcome wait for it too
  (`UnlockSounding`; §19, When the key's held news is told; §11).
- **The sounds** are `sound.lock` (4186 Hz, 3136 Hz, 105 ms) and `sound.unlock` (the pair reversed), pulse-50, the
  two of DESIGN's nine sound words (DESIGN → Motion → Sound), played when the lock or unlock runs, after
  the second OK is let go. They answer the second OK in place of its tick.
- **A touch on the locked glass ticks** and does nothing else (DESIGN → Accessibility, an ignored press), where the
  earlier firmware was silent.
- **Bench:** `key double` presses OK twice (80 ms down, 80 ms between), through the same key path, and ticks as the pins
  do.
- **What differs from the mock:** its status row was drawn before the 26 px type scale, so the built row, Home's own
  right group at that scale, differs in the mock's row region (1,859 px) and in nothing below it (0 px in rows 60 to 799).
  The mock's recovered cache holds no `raw/` geometry, so the build was measured against the 480 × 800 frame inside
  `lock_mock1_spacing.png`, and its ink boxes are the host test's numbers.

### The lock screen: tests and walk

**The host tests cover the rule, the frame and the inert input; the walk on a V1.0 is below.**

#### The host tests

- **`key_rules_test`** checks `OkDoublePress`: the 180 ms window and its edges (180 and 181 ms), a single press that waits
  and expires, a double, a long second, a read blocked by the OK gate, a hold dropped, a rule not live acting at once, the
  state reset between pairs, and `OkSecondOfPair`; and `OkPairTick`: a first OK ticks, a second inside the window holds
  its tick back, one held 180 ms is due once and one read only at its release owes it, a pair spends the window, and
  the window opens only after a short, live, chord-free first: an OK that answered a dialog, one released with no double
  press live and the chord's OK each leave the next quick OK ticking at its press.
- **`bench_console_test`** compiles `bench_console.cpp` against stand-ins for `lvgl_display`'s `Press*`, `Lock` and
  `GlassFrame`, the buzzer and microphone, and the real `app_hooks.cpp`, and runs the words through
  `bench_console::RunLine`, the console task's one line: `key up|down|ok|hold` with a count (held to 1 to 20, a wait
  between presses), `key chord`, `key double`, the usage line for a bad key word, `shot`'s framing and checksum, `sound`,
  `sound <name>` and `sound band`, `help` with a feature's word, an unknown word named by its first word alone, and the
  boot's two steps.
- **`sound_rules_test`** checks the two sounds: notes, 105 ms, in the buzzer's band, unlock the pair turned round.
- **`lock_screen_lvgl_test`** checks, on LVGL's real objects and Home:
  - the double press's two functions registered at `kReady`, built on LVGL's next pass, one full refresh and one sound each
    way;
  - the ink of the hour, the minute, the weekday and the date at the rows and columns of the approved mock's frame, the
    block centred, the row on white with no clock, and the sleep mark in the row;
  - the minute's tick redrawing the minute's box alone, the hour's with it on the hour, nothing in the same minute,
    the 12-hour reading and midnight's date; "--" over "--" and the clock set while locked;
  - UP, DOWN, OK and a touch reaching no control, with a control for the touch; a hold of OK starting no recording;
  - unlocking returning to Home and to a pushed screen with its focus, a dismissal unlocking silently, a dialog over the
    lock screen taking the double press's place and the chord opening it, and news held until unlock.
- **`auto_sleep_lvgl_test`** has the locked cases: a locked Sticky sleeps on the same 3 min, a touch awake is no
  activity, a touch asleep wakes it.
- **`screen_audit_lvgl_test`** draws the lock screen twice, `lock.png` and `lock_not_set.png`, whose lines in
  `approved_frames.sha` the person approved as built on 2026-12-24; the other 45 frames are byte for byte as they were.

#### The walk

- **The walk on a V1.0** (`[FW]`, 2026-12-24, the working tree): `key double` locked, with a full refresh in 1.6 s; the frame
  is the host's (hour 232 to 337, minute 342 to 447, weekday 499 to 521, date 535 to 557); UP, DOWN and OK changed nothing,
  and the minute turned from 29 to 30 on the glass as the only change; `key double` unlocked in a full refresh and Home came
  back, 0 px under the bar; over Follow-ups the lock and unlock gave back the same frame at 0 px; a single OK opened Follow-ups
  after its 180 ms. The person approved the built screen (`lock_side1.png`, the glass frame `02_locked.png`), kept the
  180 ms wait and heard sound B (`[P]` 2026-12-24).
- **Covered on the host, not on the glass:** a touch and a hold of OK on the locked glass (`TestInert` and `TestHold` in
  `lock_screen_lvgl_test`).
- **A V2.0 locked and unlocked by keys** (`[FW]` 2026-12-31).
- **Not yet walked:** the lock asleep; a locked sleep and wake on battery alone.

---

## 20. Hands-free and the Voice settings

**"Hey Sticky" begins a recording exactly as a hold of OK does; Mic and Wake word are two kept settings, switched on Settings.** The phrase is heard by `components/wake_word`; FolloUp decides when it listens and what hearing it does. The wake word's own model, listener and trial are [WAKE_WORD](../.agents/skills/wake-word/references/wake-word.md)'s.

### Hands-free

- **A phrase heard starts Record's clip** (`record::BeginHandsFree`, `record.cpp`): the same `StartClip` as a hold's, so the start cue, the black mic tile, the 10 s cap (`kMaxRecordingMs`) and the "Save recording as" sheet, ringed on Note, are a hold's (§14, §19 Record's hold and save). Nothing is drawn while it listens: no mark, no word.
- **The clip starts fresh as the cue plays, with no pre-roll.** A pre-roll would put "Hey Sticky" at the head of the clip, and Gemini would transcribe it into the note. The listener lets the microphone go before it reports the phrase, so the recorder finds it free (STICKY_HARDWARE_SPECS §4.2).
- **It listens only while all of these hold** (`hands_free_rules::Listen`): Mic on, Wake word on, awake (`Asleep()` false), no overlay (`router::OverlayOpen()`), not locked, no recording and no "Save recording as" sheet, a card in, no format or archive running (`NothingResponds()`). Each but sleep is a condition under which a hold records nothing and says nothing, and a lock a voice could pass is no lock (§19, Settings' storage and Format SD).
- **A clip being written or a transcription running does not stop it.** A phrase heard then is refused as a hold is, with `sound.error` and nothing drawn (`StartClip`'s `RecordStart::kNotNow`), so the person hears that the Sticky heard and is busy (B4 of the hands-free UX brief, under the person's "Brief's plan").
- **A hold of OK stops the listener before it records** (`hands_free::ReleaseMic`, from `StartClip`, through the live voice's `release`). The listener holds `microphone_service`'s one claim while Home is at rest, so without the stop the recorder's `Enable` is refused.
  - The hold waits on LVGL's task until `wake_word::MicHeld()` falls, 400 ms at most (`kReleaseWaitMs`, `live_voice.cpp`), whatever the poll last asked, so a stop the poll sent that is still in flight is waited for too. The poll's own stops do not wait. The log says `the wake word let the microphone go in about N ms`; run E reports it.
  - A listening listener lets go within one 20 ms block and `Disable`. One just started first finishes `Enable`, the detector's start and the 200 ms settle; that wait, which only a hold during the start shows, is not yet measured `[?]`.
  - A hands-free start does not wait, since the listener lets go before it tells the phrase (run E, below).
  - Past the cap the recorder is refused, the hold says "Couldn’t record. Try again.", and the log says `the wake word kept the microphone past 400 ms`.
  - A hold that a save or a transcription refuses also stops the listener first; the next look, within 200 ms, asks it to listen again.
- **LVGL's task owns the trigger.** A 200 ms `lv_timer` (`hands_free::Poll`) reads the conditions and asks the listener to listen or stop only on a change, so a refresh never waits for it. A phrase heard after it stops being wanted — the glass covered, the setting turned off — is dropped, by the listener and again by the poll, so no recording starts that nobody is there for. A phrase waits at most 200 ms for its recording.
- **The listener** (`components/wake_word/listener.cpp`) is one task, made at the first ask: core 1, priority 4, an 8,192 B stack in PSRAM. It takes `microphone_service`'s one claim, drops the 200 ms settle (`kMicLevelSettleMs`), reads 320-sample (20 ms) blocks, and lets the microphone go before it reports the phrase.
- **A hold that begins during a hands-free recording starts nothing:** its press already ended it (`Begin` returns while `s_hands_free`).

### How a hands-free recording ends

**It ends on a 1.5 s pause after speech, after 4 s of silence, on any press or touch, or at the 10 s cap.**

- **Four ends** (the log says `folloup_record: hands-free ends: pause`, `no speech` or `press`, then `swing floor F loudest L`, the quietest and loudest swings counted, for tuning; the cap has no line of its own and is a hold's):
  - **a pause of 1.5 s after speech** (`kPauseMs`);
  - **4 s with no speech** (`kLeadInMs`): the clip's own check then tells "No speech heard, so it wasn’t kept. Speak closer." with `sound.error`;
  - **any press or touch**, which ends it at Record's next 100 ms reading (`kPauseStepMs`);
  - **the 10 s cap**, counted from the cue.
- **The log's first line is `folloup_record: hands-free starts: the wake word was heard`** (its exact text). The walk reads both lines.
- **The pause is read from the microphone's swing about each block's mean** (`record_rules::Pause` over `microphone_service::LastInputSwing`, in raw samples), every 100 ms on LVGL's task. The first 400 ms (`kIgnoreMs`) are passed over, since the swing still holds the listener's last block, the phrase itself, until the recorder's first read after its settle. Speech is a swing of `kSpeechSwing` (250) and `kSpeechOverFloor` (4) times the quietest block's since; a pause counts only after the first speech. The bar tells speaking from not speaking; whether the clip is worth keeping is still the session's own check, at 700 a 15 ms window (§19, The recording). On a V1.0 the room swung 36 to 61 and a Mac's voice at the board's edge 90 to 1119 (`[MEAS]` 2026-12-26, run E), so the session's 700 as the pause's bar misses most sentences.
- **Trap: never the level in percent.** `LastInputLevelPercent` is a block's mean |sample|, and the capture rides an offset of 1400 to 1900, so a quiet room and a voice at a hand's width both read about 4 % (run A's median). Read so, a sentence is no speech, and every recording ends on "no speech" at 4 s. The swing leaves the offset out, as the session's check does (§19, The recording).
- **A press or touch is swallowed whole** (`auto_sleep.cpp`, `OnPress` through `record::StopOnPress`), a touch's move excepted: the stop sound plays in place of the tick, and its release can never act on the sheet that has just opened. A tap meant for a control ends the recording instead; 10 s is its longest cost.
- **A press-ended clip too short to keep is told "Recording discarded"** (the info toast, with the stop cue), not "Recording too short to keep. Hold AI longer.", whose last sentence is wrong for a clip nobody held. A held clip keeps its own words.
- **A held OK has no pause limit,** so it stays the path for a slow speaker.
- **Auto-sleep is unchanged:** the phrase is not a press and does not restart the sleep clock; a recording and an open sheet keep the Sticky awake as before (§19, Auto-sleep). Asleep it does not listen, so on battery the phrase works only until the Sticky sleeps (3 min still); on USB it never sleeps (`[P]` 2026-12-23). The sheet saves itself 5 s after it shows, or after the last press or touch (below), and the 3 minutes count again after the outcome.
- **The pause, the lead-in and the speech swing are walked on synthetic voices only** (run E, below), and wait on a person's voice (Open items).

### The hands-free save sheet

**A hands-free recording's "Save recording as" sheet saves the clip as a Note by itself when 5 s pass with no press or touch** (`[P]` 2026-12-28, §5; DESIGN → Exceptions → The hands-free save sheet saves as Note). The sheet is a held recording's, ringed on Note, in the same look and words; nothing on the glass counts down.

- **The clock** is `motion.save-dwell`, 5000 ms (`design_tokens::kMotionSaveDwellDelayMs`). `End()` starts it when the sheet opens for a hands-free clip, one a press or touch ended included (`StartSaveDwell`, `record.cpp`); a held recording's sheet has none and waits for a row.
- **It counts from the end of a frame on the glass.** A 100 ms LVGL timer reads it (`OnSaveStep`), and the 5 s count from the end of the sheet's own frame, and of the frame a press draws. A frame ends once LVGL's refresh-ready (`LV_EVENT_REFR_READY`) has come and `lvgl_display::RefreshBusy()` is false.
- **A frame ends at its refresh-ready on both boards**: the default presets return from the panel's call with the drive done.
- **Under a V1.0 scan preset a small frame ends later.** A frame that changes at most 15 % of the pixels is drawn by scans, and the call returns after the first. The refresh-ready comes while the rest still drive the glass, and the 5 s start again at each reading until they are done. The sheet's opening frame changed 7.4–8.5 % over Home, 9.6 % over Notes and 14.1 % over Summary in the host frames (`[HOST]` 2026-12-28), so it is scanned there.
- **Under `P6 Clean-up` a V1.0 saved about 5 s after the sheet reached its glass** (`[MEAS]` 2026-12-28, a one-off driver over the bench modules reading the console's log, one hands-free recording over Home). The self-save line came 4.97 s after the sheet's frame ended. Scans log nothing, so the end is the clean-up refresh line's time less its 659 ms and the 2 s rest. On a second recording, a `key down` 3 s after the sheet showed kept it standing at 6.5 s, past the 5 s; the press's time is the host clock's, ±0.1 s.
- **A press owes the first frame to start after it, and a press that draws nothing owes none.** The gate notes the refresh starts heard as the press begins (`SheetPress`). A frame the glass is still drawing as the press begins is not the press's, though its refresh-ready comes after the press. With no later frame ended by two readings with no key or finger down, the 5 s stand from the press, and a later frame nobody's press drew starts nothing.
- **Every press or touch starts the full 5 s again**: UP and DOWN, which move the ring as ever, a hold of OK, which records nothing over a sheet, and a touch above the sheet, which it eats. The press gate tells Record of each as it begins (`auto_sleep.cpp`'s `OnPress` through `record::SheetPress`, on the input task, or the console's for a bench `key` word). A press on a row saves or discards at once (§14).
- **It never saves under a key, a finger or a dialog.** While `lvgl_display::InputDown()` says a key or a finger is down (the watcher's pins and panel, a press the gate swallowed included), or `router::OverlayCount()` is over one, the 5 s start again at each reading, so they count from the release, the lift or the dialog's close.
- **When the 5 s run out it saves Note, whatever row has the ring, and never discards** (`SaveByItself`): the sheet closes as a press on Note closes it, its close skipping the discard of a close with no row, and `OnPicked` tells "Saving recording…". The outcome is a picked Note's (§14): "Recording saved" with `sound.success`, or with Gemini ready "Transcribing…" and the transcription's outcome. No tick and no other sound mark the close. A failed save is a picked Note's too.
- **A press made while the sheet closes itself is swallowed.** From the end of the 5 s until the closed sheet's frame has ended, its refresh-ready come and its scans done, `SheetPress` answers true, and the gate swallows the press and its release: it ticks and reaches nothing under the sheet. The gate notes a press before it reads the closing, and the clock sets the closing before it reads the press, so a press that began first keeps the sheet and starts the 5 s again.
- **A second "Hey Sticky" while the sheet stands is not heard** (`hands_free_rules::Listen`), and the sheet keeps the Sticky awake and unlocked, as any sheet does. The log says `folloup_record: the hands-free save sheet saves as Note by itself`.
- **What it costs:** a false "Hey Sticky" that hears talk or a TV is kept as a Note and, with Gemini ready, sent to be transcribed with nobody pressing. A false wake with no speech still keeps nothing (How a hands-free recording ends).

`record_lvgl_test` drives the clock through the press gate and LVGL's own key and touch reads `[HOST]`. `world::refresh_busy` stands for `RefreshBusy()`, and a check can make a frame slow or leave its scans running:

| Check | What it shows |
| --- | --- |
| `TestSaveDwellSavesNote` | The save as Note at 5 s, its wait, outcome and transcription, with Gemini ready and not |
| `TestSaveDwellRestarts` | A press at 4 s, UP, a touch above the sheet and a hold of OK each start the 5 s again |
| `TestSaveDwellRingElsewhere` | The ring on To-do or Discard still saves Note |
| `TestHeldSheetWaits` | A held recording's sheet waits 30 s |
| `TestSaveDwellNotUnderKeyOrFinger`, `TestSaveDwellUnderDialog` | No save under a finger or OK held 8 s, nor under a dialog |
| `TestSaveDwellLatePress` | A touch made while the closed sheet's frame is drawn is swallowed, and Home stays on the glass |
| `TestSaveDwellSlowFrame` | A sheet's frame that holds LVGL's task 1.5 s: the 5 s count from its end |
| `TestSaveDwellScans` | Scans still running after the sheet's refresh-ready: 6 s later the 5 s have not started. Scans after the closed sheet's: a touch, and UP 1 s later, are swallowed until they are done |
| `TestSaveDwellPressEnded` | A clip a touch ended saves as Note 5 s after its sheet's frame |
| `TestSaveDwellOwedFrame` | A touch that draws nothing, then a frame nobody's press drew 3 s later: the sheet saves 5 s after the touch |
| `TestSaveDwellPressFrame` | DOWN's ring move leaves a scan preset's scans running: 6 s later the 5 s have not started, and they count from the scans' end |
| `TestSaveDwellPressInFrame` | UP made while DOWN's frame is drawn, at three places between readings: the 5 s count from the end of UP's own 1.5 s frame |

The touch panel is LVGL's only for these checks: a pointer device LVGL holds changes how a later check draws the ring.

### Mic and Wake word

- **Both are kept** in NVS (`live_voice.cpp`): namespace `voice`, keys `mic` and `wake`, one byte each, 1 on and 0 off, written at each change and read once at a `kBoardUp` step, before anything is drawn. A key never written keeps a new Sticky's. Both default **on** (`[P]` 2026-12-26, "Same, Wake word on by default"): a Sticky that records nothing on its first boot is broken, and the person turns the wake word off in Settings. The model's `VoiceData` is `{mic, wake_word}`; `SetMic` and `SetWakeWord` keep at once, each writing only its own key, and the setting acts only once it is kept: a refused write leaves it unchanged, kept and in use, and they answer false.
- **Mic off mutes everything that records.** It stops the listener and refuses a hold (`RecordStart::kMicOff`) with the toast "Mic is off. Turn it on in Settings." (`words::kMicOff`, an error toast, so `sound.error` is its only sound). Only a hold that would otherwise start is told it; a hold that no card or a busy recorder refuses keeps its own answer (§14). No other control turns Mic back on: a mute that another toggle can undo is not one.
- **The footer's mic is slashed on every screen while Mic is off** (`footer.cpp`, `Shown`; `RefreshFooterMics` redraws every footer that stands, with no screen rebuilt). Its name, never drawn, is "Can’t record: mic is off" (`widgets::MicState::kMuted`, the same slashed glyph). With no card in, the slash says "Can’t record: no SD card": that reason comes first. A recording under way keeps its black tile until it ends, even if Mic is turned off meanwhile.
- **Wake word off stops the listener alone.** Its setting is kept while Mic is off, and acts only with Mic on.
- **Settings' Voice section switches both** (§15; `settings_mock2`, `[P]` 2026-12-26: the toggle "B, 72 × 32"). No helper line stands under Wake word (`[P]` 2026-12-26: "Just remove helper line no need for that"). A flip redraws the row and, for Mic, the footer's mic and Wake word's face in one partial. Focus on a Wake word that Mic off disables goes to Mic. No toast follows a kept flip: the row's word and the footer's mic say it.
- **A listener that cannot start says nothing**: the draft's toast, "Wake word didn’t start. Try again." (`voice_strings1.md` #7), is not built, since it needs the listener to report the failure.
- `settings_lvgl_test.cpp`'s `TestVoice` and `TestTurn` check the rows, the walk and the page's row steps `[HOST]`.

### A flip that is refused

**A Mic or Wake word flip whose write is refused flips back and says so** (`[P]` 2026-12-27, "if a toggle couldn't
switch due to an error it should flip back to it's original state and show the error toast not do it after restarts").

- **The switch returns to its old position**, and nothing else on the page changes.
- **An error toast tells it** in the approved words (`voice_toast_strings3.md`, "A", kept outside the repo): "Mic didn’t turn off. Try again.",
  "Mic didn’t turn on. Try again.", "Wake word didn’t turn off. Try again." or "Wake word didn’t turn on. Try again.".
  The access point's switch says "Access point didn’t start. Try again." in the same form, with no raiser.
- **The switch raises the toast** (`raised_by`; `[P]` 2026-12-27, "Keep the toast standing unless it changed"). OK on
  it again, or a tap on its row, leaves the toast standing, and a second refusal in the same words draws nothing and
  sounds again (`[P]` 2026-12-27, "Toast stays on tap"; the row is the toast's `tap_target`).
- **The toast goes** after its 5 s, which OK on the switch or a tap on its row starts again, when the focus leaves the
  switch, when a finger lands anywhere but its row, when a flip is kept, or when other words replace it. A finger on the card only takes it away (§9): at the page's top the card stands over
  Format SD, which that tap does not press.
- **The Gemini key's held news waits behind it:** the error is raised before Settings redraws, so the redraw keeps the
  news held, and it is told once the error goes (§19, When the key's held news is told).
- `settings_lvgl_test.cpp`'s `TestVoiceRefused` checks the four refused flips, by key and by touch, and
  `TestKeyRefusedPressRaisesToast` a refusal held behind Mic's and behind Wake word's `[HOST]`.

### The model and the bench word

- **The model** (`components/wake_word/model/`): `hey_sticky.tflite` (62,304 B) and `hey_sticky.json`, a microWakeWord v2 int8 model, open source under the repo's GPL-3.0. It is built into every image: cutoff 0.90, sliding window 5, tensor arena 30,000 B, feature step 10 ms. It runs on `espressif/esp-tflite-micro` and `esphome/esp-micro-speech-features`, built at `-O2` over the build's `-Og` (APP_ARCHITECTURE §1, §5).
- **The bench word `wake`** (`wake_bench.cpp`) runs the detector as a trial on a task of its own, for a walk in which another machine speaks.
  - `wake listen <s>` pauses the listener (`wake_word::Hold`); the trial's end leaves it paused, and so does a trial refused after it pauses the listener (`error listener`, `error start`, `error task`).
  - `wake free` lets it listen again if the poll still wants it.
  - `Hold` keeps the poll's want. The poll asks only on a change, so a hold that cleared the want would leave hands-free deaf after a trial.

### Hands-free: host tests

**The host tests cover the rules, the flow, the listener, the detector and the bench word; what only the board shows is the walk's (below).**

- **`hands_free_rules_test`** has 30 checks: `Listen` for each condition, and the `Pause` verdicts in swings. **`microphone_service_test`** (54 checks) checks `SwingAboutMean`: a still offset of 1600 swings 0 though its level reads 4 %.
- **`record_lvgl_test`** has 306 checks in all:
  - `TestHandsFree`, `TestHandsFreeNoSpeech`, `TestHandsFreePress` and `TestHandsFreeCap`: a phrase heard begins a recording, each end, a press-ended clip discarded, a hold during one doing nothing;
  - the `TestSaveDwell` checks and `TestHeldSheetWaits`: the save sheet's clock (The hands-free save sheet);
  - `TestMicOff`: the toast, the slash on every screen, a recording's tile kept while Mic turns off;
  - `TestListener`, `TestListenerHold` and `TestListenerHeard`: the poll's asks, a phrase dropped when no longer wanted, a hold that releases the microphone before its recording starts, a phrase heard during a transcription refused with `sound.error`.
  - The fake listener holds no claim; the listener's own claim is `wake_listener_test`'s, and the claim on the board is the walk's.
- **`wake_listener_test`** has 53 checks. It compiles `listener.cpp` as it is and runs its task's loop inline, with the microphone and the detector faked:
  - the claim is taken before the detector is built, so a refused claim builds no arena;
  - `MicHeld()` is up from before the claim until the detector is down, and the phrase is told only after;
  - every failure (a refused claim, a failed start, settle or read, the bench's trial holding the detector) waits a retry's second before the next try;
  - a hold or a stop during the settle feeds nothing and lets the microphone go;
  - a hold keeps the want and lets the microphone go; a phrase heard once nobody asks, or as a hold begins, is dropped.
  - A copy with the old retry or the old order of `Stop()` and `MicHeld()` fails it.
- **`wake_detector_test`** has 106 checks. It compiles `wake_word.cpp` against fakes of TensorFlow Lite Micro and the micro frontend (`tests/host/stubs/services/`):
  - the frontend set up as microWakeWord trains it, the arena in PSRAM, an unaligned model read from an aligned copy, and refused when the copy finds no memory;
  - every failed start keeps nothing and is logged once a streak;
  - an inference every stride, warm-up and refractory each 33 inferences at a stride of 3, a cutoff over 1 hearing nothing;
  - `Stop()` frees each part once.
- **`wake_bench_test`** has 50 checks. It compiles `wake_bench.cpp` through app_hooks' console words: the usage line, each refusal, `measure`, `wake stop`, `wake hold` and `wake free`, and every line the walk reads, matched with the walk's own patterns as its `key value` pairs.
- **`auto_sleep_lvgl_test`** has 130 checks; `TestHandsFreePress` checks that a press and a touch are swallowed during a hands-free recording, a touch's move is not, and the recording ends at the next reading.
- **`wake_logic_test`** has 26 checks and **`wake_model_test`** 13: the embedded model whole, its settings the manifest's. **`folloup_lvgl_test`** (128 checks) links `live_voice.cpp` with `wake_word` faked (`hands_free.cpp` is in `tests/host/stand_ins/live.sources`, since `StartClip` calls it): the fake never listens. It checks that `Install()` reads no setting and the boot's `kBoardUp` step reads both once, a new Sticky's on. It also matches the hold's two hand-over lines with run E's own patterns, read from `wake_walk.py`, so a reworded line fails on the host.

### Hands-free: the walk on a V1.0

**The stress walk measured what listening costs, what the cutoff hears and how hands-free recordings start and end.**

- **Listening costs, on a V1.0** (`[MEAS]`, 2026-12-26): inference about 4.0 ms on average (3,970 µs) and 9.9 ms at worst; core 1 about 18 % busy; arena 26,540 of 30,000 B; the listener's stack 4,588 B never used; 0 read errors. The app image is 2,350,528 B, about 237 KB larger, which left 93 % of a 0x1FF0000 app partition free, the measured build's slot (today's: APP_ARCHITECTURE §5).
- **What the cutoff hears** (`[MEAS]`, 2026-12-26, V1.0, `tests/bench/wake_walk.py`, macOS voices at the board's bottom edge):
  - **Run D, 17 voices, at 0.90:** 6 of 17 heard — Karen, Moira, Eddy (US), Shelley (UK), Reed (UK) and Aman, at 0.99 to 1.00. Flo (0.87), Sandy (UK, 0.78), Rocko (0.69) and Flo (UK, 0.70) fall under it; Daniel, Reed (US), Sandy (US), Grandma, Grandpa and Eddy (UK) are near 0.
  - **Runs A, B and C, 100 s each:** peak means 0.02, 0.00 and 0.11; 0 false wakes at every cutoff; the microphone's median level 4 %.
  - Synthetic voices say the phrase as no person does, so this bounds the false wakes and says little of the hit rate.
  - **The person, on a V2.0 at 0.90:** "Hey sticky works and is consistent" (`[P]` 2027-01-01). No count of tries or distance is recorded.
- **Run E, hands-free through Home's poll** (`[MEAS]`, 2026-12-26, V1.0, `wake_walk.py --runs e --phrases 9`, the five voices run D heard surely):
  - 9 of 9 phrases began a recording, and 9 of 9 ended as their case should.
  - A sentence then quiet ended on `pause` after 6.4 to 7.0 s; quiet alone on `no speech` after 4.1 to 4.2 s; a `key up` 1.5 s in on `press`.
  - The room's floor swung 33 to 48, the sentences' loudest 1214 to 1994, and quiet's loudest 75 to 100.
- **Run E at 20 tries, three walks** (`[MEAS]` 2026-12-26, V1.0, `wake_walk.py --runs e`):
  - Two walks with the room's floor at 35 to 63: 19 of 20 began a recording in each, and 18 of 20 ended as their case should in the second.
  - One with the floor at 50 to 324: 11 of 20 began one, and 8 of the 11 ended as their case should. Eddy, Shelley and Reed missed most; Karen and Moira began every time.
  - Every recording found the microphone free: 0 ms, 0 past the cap.
  - `wake` answered `listening 1` after it.
  - At the session's 700, sentences that peak at 90 and 596 read as no speech, so the pause's bar is 250 and 4 times the floor.

#### Open items

- **The pause's values wait on a person's voice** `[?]`: 250, 4 times the floor, 1.5 s and 4 s ended every synthetic try as it should, and a person speaking from across a room may swing less.
- **The cutoff with other people's voices** `[?]`: 0.90 hears the person consistently, and 6 of 17 synthetic voices. No one else's voice is recorded as tried.
- **The toast for a listener that cannot start** `[?]`: "Wake word didn’t start. Try again." waits on the listener telling its failure to FolloUp.
- **Settings' Voice section on the glass** `[?]`: the built frames are the host's and a V2.0's screen buffer; whether the scroll indicator's 8 px thumb and track read at one bit, the disabled Wake word row and the row step's pace wait on a walk on both boards.
- **The false-trigger rate** `[?]`: it is measured on synthetic voices only, none of them on a V2.0.
- **The save sheet's clock waits on a walk** `[?]`: a press being ignored while the closed sheet's frame is drawn is checked by the host tests only. So are a touch or a held key or finger starting the 5 s again, and a dialog holding them. Neither board has walked them. `lvgl_display::InputDown()` and `lvgl_display::RefreshBusy()` are the board's: no host test compiles `input.cpp` or `display.cpp` (The hands-free save sheet).
