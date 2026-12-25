# Principles

The working principles behind every change to FolloUp's firmware for the reTerminal Sticky: what counts as proof, how
code and data are shaped, how a change is sequenced, what the person's experience on the e-paper asks of the work, and
when to stop for the person. Each is a named rule with when it applies, a test to run in your head, and what applying
it leaves behind. People read it to steer an agent in a few words ("apply prove it works"); coding agents read it,
through the `principles` skill, before they shape, debug, test, measure or hand over a change.

**Where it lives.** In the `principles` skill, beside [its SKILL.md](../SKILL.md).

**The target.** ESP-IDF 6.1.1 firmware with LVGL 9 on an ESP32-S3R8: a 480 × 800 portrait e-paper glass in four grey levels,
refreshed by waveforms (SSD1677 on a V1.0 board, SSD2677 on a V2.0), GT911 touch, the UP, DOWN and OK keys, and a
buzzer. The examples come from FolloUp's own code and docs; FolloUp's docs win over a principle here.

**Stability.** Cite this doc as `PRINCIPLES §n`. Do not renumber; add a new principle under the next free number. A
principle's name is part of its address too: people steer with it, so a name changes only with every place that uses
it.

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [Using the principles](#1-using-the-principles) | Naming the decision a principle changed, steering by name, what wins over a principle |
| 2 | [Prove it on the real thing](#2-prove-it-on-the-real-thing) | The glass, the serial log and the board, never a proxy; suspecting the observation first |
| 3 | [Fix the root cause](#3-fix-the-root-cause) | Tracing a symptom to the first wrong decision; the ways a bug gets hidden |
| 4 | [Test the behaviour, not the implementation](#4-test-the-behaviour-not-the-implementation) | The two imagined edits; host tests through LVGL's real input; a test before a bug fix |
| 5 | [Explain the number](#5-explain-the-number) | What limits a refresh time or a heap figure, and what else it could be measuring |
| 6 | [Small steps, each checked](#6-small-steps-each-checked) | Units that end in a check; delivery in the order that proves itself; what a deferred step leaves missing |
| 7 | [Question the premise](#7-question-the-premise) | Two failed fixes on one assumption; testing the assumption first |
| 8 | [Get the data shape first](#8-get-the-data-shape-first) | The model before the screen; groundwork before features |
| 9 | [Model the domain](#9-model-the-domain) | One structure for a repeated rule; a screen's states as one value |
| 10 | [Check at the boundary, trust inside](#10-check-at-the-boundary-trust-inside) | Parse input once where it enters — the driver, the console, NVS |
| 11 | [Separate before sharing](#11-separate-before-sharing) | Tasks, ISRs, the LVGL lock, the shared SPI bus, the buzzer; a lock as the last resort |
| 12 | [Make it safe to run twice](#12-make-it-safe-to-run-twice) | Steps that converge after a reset or a retry; NVS, the boot, a flash |
| 13 | [Keep it easy to read](#13-keep-it-easy-to-read) | Layers to trace and state to hold; collapsing one-caller wrappers |
| 14 | [Subtract before you add](#14-subtract-before-you-add) | Deleting first; the smallest change; deciding a thing once |
| 15 | [Redesign as if it were always there](#15-redesign-as-if-it-were-always-there) | Fitting a new requirement into the design instead of bolting it on |
| 16 | [Move every caller, then delete the old way](#16-move-every-caller-then-delete-the-old-way) | Renaming a token or replacing a widget in one change; when not to |
| 17 | [Build the lever](#17-build-the-lever) | A script, a bench word or a check that does or proves the work |
| 18 | [Experience first](#18-experience-first) | The person's experience at the glass over the builder's convenience; fewer things, finished |
| 19 | [Try more than one before committing](#19-try-more-than-one-before-committing) | Two or three options for a decision with no precedent |
| 20 | [Ask only what only the person can answer](#20-ask-only-what-only-the-person-can-answer) | Proceeding on what is reversible; stopping for cost, taste and direction |
| 21 | [Keep the lesson in the structure](#21-keep-the-lesson-in-the-structure) | A repeated mistake turned into a failing check, before words |
| 22 | [Guard the context window](#22-guard-the-context-window) | Keeping bulk out of the conversation |
| 23 | [Sources](#23-sources) | Where each principle comes from |

---

## 1. Using the principles

**A principle is a named rule that changes a decision; name each one that did, with the decision.**

- **Read the section before applying it** — the name is a pointer; the section is the rule.
- **Name each principle that changed a decision, and the decision** — "Subtract before you add (PRINCIPLES §14):
  deleted the bench screen's unused second list before adding the Wi-Fi row." A name with no decision behind it means
  the rule is named, not applied.
- **People steer with the names** — "apply prove it works" points at §2; answer by doing what the section says, and
  say which decision it changed.
- **FolloUp's own rules win** — `docs/`, DESIGN.md and the person's recorded decisions rank above a principle here. A
  principle that conflicts with one is raised with the person, never applied over it.
- **Proof is never traded away** — a smaller or cleaner change that cannot be shown to work loses to one that can
  (§2–§7).
- **Experience sets the target; the shape and change principles decide how to reach it** (§18 with §8–§17).
- **Apply a principle only where its "When" holds** — plain code that is clear, local and unlikely to grow stays
  plain.

---

## 2. Prove it on the real thing

**Check the result itself — the screen on the glass, the board's serial log, the stored value, the diff — never a
proxy for it.**

- **When:** before saying a task is done, and before reporting any result.
- **Proxies do not count** — a passing build, a compile, a host test alone for what only ink shows, a helper agent's
  summary, a log line that says "done". Each shows that something ran, not that it did the right thing.
- **The glass is the real thing for the look** — ghosting, contrast, a dither's texture and pixels left part-way show
  only on the ink, to the person or in a photo. `tests/bench/screenshot.py` takes the one-bit frame the firmware sent,
  which proves the layout and not the ink.
- **The board is the real thing for behaviour** — the app flashed with `tests/bench/flash.py`, the boot checked by
  `tests/bench/boot_check.py`, the screen reached by `console_word.py` (`key up|down|ok`) through
  the real input path, on the live data the card and the services give.
- **Both boards when the refresh or the drivers change** — a V1.0 (SSD1677) and a V2.0 (SSD2677) share one image and no
  command set ([STICKY_HARDWARE_SPECS §1.2](../../../../docs/STICKY_HARDWARE_SPECS.md#12-shared-spi-bus-and-display)).
- **Suspect the observation before the system** — when a check fails, or passes too easily, first confirm it looked at
  the right build, board and moment: a stale `build/`, the V1.0 on the port where the V2.0 is meant (both appear as
  `/dev/cu.wchusbserial*`), a frame taken before the refresh returned.
- **Script the check when you can** — a command that reruns the comparison beats one look; show its output to the
  person.
- **Say what is not checked** — an unchecked part is named as unchecked, never folded into "done"; "not seen on a
  V2.0" is a finding.
- **The test:** could this "done" be true while the screen on the glass is wrong? If so, look at the glass.
- **In the kit:** `verify.py target` and `signoff`; `finish` refuses a hand-over without them where the change needs
  the board. A bench walk that passes with a clean boot stands for the person's sign-off (the person's 2026-12-21
  decision; the `build-run-test` skill).

---

## 3. Fix the root cause

**Fix the first place the system did something it should not, not the place the symptom surfaced.**

- **When:** debugging any failure — a crash, a wrong value, a screen that looks wrong, a ghost, a board that resets.
- **Reproduce first**, then ask "why" until the answer is a decision in the code.
- **Ask whether the triggering state is legitimate** — if it is, handle it where the code broke; if it should never
  exist, a check at the symptom hides the bug, so find what produced the state.
- **Know the ways a bug gets hidden** — a guard, a retry, a swallowed `esp_err_t`, a clamped value, a default that
  covers missing data, a longer `EP_BUSY` timeout, an extra full refresh to wipe a ghost a partial left.
- **Fix the pattern, not the instance** — search for every place with the same fault: every screen built from the same
  widget, both controllers' drivers.
- **When stuck, read the actual state** — a temporary log line marked `DEBUG-TEMP`, the serial log through
  `boot_check.py`, the heap figure each push logs — instead of reasoning about it.
- **Leave a cheap signal** — when the cause took a long dig, propose the always-on log line, `static_assert` or check
  that would have shown it at first look; the boot's `bench_console: started by: <cause>` line is one
  ([STICKY_HARDWARE_SPECS §1.1](../../../../docs/STICKY_HARDWARE_SPECS.md#11-pins-and-boot)).
- **The test:** name the line where the system first went wrong. Until you can, the cause is not found.

---

## 4. Test the behaviour, not the implementation

**A test claims what users of the code can observe: it fails when that breaks, and keeps passing when only the
internals change.**

- **When:** writing, changing, reviewing or keeping a test.
- **Observable** — what the glass shows and where the ring stands, the sound cue asked, the `esp_err_t` a caller
  branches on, the bytes a driver sends, what a screen writes to the model. **Implementation** — private helpers,
  internal call order, a widget's private struct, an LVGL object's index among its siblings.
- **The two imagined edits:**
  - **Break the behaviour** — a wrong value, a skipped or doubled effect. A test that still passes proves nothing. The
    usual causes: a loose assertion, an expected value computed by the code under test, an assertion on data the test
    built itself.
  - **Change the internals and keep every observable result.** A test that now fails is pinned to the implementation.
- **Keep a test that catches the first edit and survives the second**; rewrite or delete the rest.
- **Derive the expected value from the requirement** — DESIGN.md's token, the doc's rule, the datasheet — never from
  running the code.
- **Pair "this never happens" with a case where it would.**
- **Assert the `esp_err_t` callers branch on**, not the log text.
- **Before a bug fix, a test that fails for the right reason** — then the fix, then the same test passing. Where no
  cheap test path exists, use the closest repeatable check (a bench word, a frame from `screenshot.py`) and say why.
- **Drive LVGL's real input on the host** — a `tests/host/<name>_lvgl_test.cpp` presses keys and drags through LVGL's
  own input and scroll events, and finds a control by its text or its role on the screen, as `router_lvgl_test.cpp`
  and `press_lvgl_test.cpp` do; pure rules (`key_rules.h`, `glass_rules.h`) are tested as functions.
- **Assert what the device emits on the bench** — the frame, the serial log, the command bytes; a test that reads a
  module's private struct is pinned, unless the struct is the behaviour, as the password field's wipe is
  ([STICKY_DESIGN_TOKENS §11.5](../../../../docs/STICKY_DESIGN_TOKENS.md#115-wiping-a-typed-password)).
- **The test:** run both imagined edits in your head; mutation testing runs the first one for real.

---

## 5. Explain the number

**Before trusting or reporting a measured number, name what limits it and rule out that it measured something else.**

- **When:** a refresh time, the internal heap, the binary size, battery, an eval
  score.
- **Write the decision before the run** — the result that would change it, and the run-to-run noise. Stop when the
  noise is larger than the effect.
- **Ask "why not twice as fast?"** — name the resource that bounds the result: the waveform's frame count and rate,
  the controller's drive time against the SPI write, `EP_BUSY`'s wait, the SHT40's temperature that picks the
  waveform.
- **List what else the number could be measuring** — the wrong controller, a full refresh counted as a partial (the
  21st after 20), the OTP's waveform outside 15–35 °C, Seeed's driver instead of ours, the logging itself — and rule
  each out with evidence.
- **Keep the run count, the spread and the limiter with the number** — as
  [STICKY_EPAPER_WAVEFORMS §4](../../../../docs/STICKY_EPAPER_WAVEFORMS.md#4-measurements) gives each refresh as a range,
  with its drive time, the board, the commit and ESP-IDF's version.
- **A heap figure names its moment** — each push logs the internal heap's free bytes and largest block, and a popped
  screen's objects live until LVGL's next timer pass
  ([APP_ARCHITECTURE §7](../../../../docs/APP_ARCHITECTURE.md#7-screens-routes-and-focus)).

---

## 6. Small steps, each checked

**Order work as small units that each end in a state you can check, and do not start the next until this one
passes.**

- **When:** multi-step work — a screen's logic ported onto the live model, a driver change, a sweep of similar edits — and how
  commits are stacked.
- **Each unit is a bracket** — a known-good state, one change, the check, then on.
- **Run the check per unit even when a script made the edit.**
- **Deliver in the order that proves itself** — the failing host test before the fix, the removal before the rebuild,
  the refresh log's baseline times before a waveform change.
- **Say what a deferred step leaves missing** — beside each step a plan puts off, write what the person will notice
  is absent until it lands ("the access point row names a network no hotspot serves until the setup page is ported"). The
  gap then reads as planned and not as a fault. They can ask for it sooner. This is §18's impact from their side,
  applied to a plan.
- **The test:** if this unit is wrong, will you know before starting the next? And for each step not yet built, could
  the person say what they will not see until that step lands?
- **In the kit:** `verify.py run` after each unit; the board once the checks pass and the person said yes.

---

## 7. Question the premise

**When two fixes built on the same assumption have failed the same check, test the assumption before writing a
third.**

- **When:** a second fix fails for the same reason as the first; the retry limit is near or reached.
- **Write the premise down** — the one sentence every failed fix assumed ("the ghost is the partial's waveform being too
  short").
- **Find an observation that would come out differently if the premise is false**, and make it — the same frame on
  the other controller, at another temperature, after a full refresh.
- **Look at how the failures are distributed**, not only how large they are — always the same screen, only the V2.0,
  the first frame after boot, only with a card in the slot.
- **If the evidence contradicts the premise**, look for what the failures share that it did not predict.
- **Write no further fix until the premise is written down and tested.**
- **In the kit:** the retry limit (`verify.py run` exits 3) is where this happens; the premise and the observation
  that tests it go to the person with the report, and into `verify.py finding`.

---

## 8. Get the data shape first

**Settle the core types and data structures before writing the logic; the right shape makes the code that follows
obvious.**

- **When:** before writing logic — a new screen, a screen's state, a driver's frame, a stored format.
- **Define the core types early and trace every access** — who reads, who writes, how often, from which task — and
  pick the structure that fits the main path.
- **The model before the screen** — Home reads `folloup::Home()` and `folloup::Status()` and nothing else, so the
  ported logic replaces the data and no screen changes
  ([FOLLOUP_UI_PORT §4](../../../../docs/FOLLOUP_UI_PORT.md#4-the-model)).
- **Remove repetition in the structure**, not every repeated line.
- **Ask what concurrent actors share** before sharing anything (§11).
- **Groundwork first** — what helps every later step (shared types, the host test, the check) goes in before the
  features, after dead code is removed (§14).
- **Design:** the same order holds for DESIGN.md — roles before values — and for a screen — its content model before
  its layout.

---

## 9. Model the domain

**Encode a repeated rule in one structure — a state machine, a typed model, a table — instead of conditionals
scattered across files.**

- **When:** stateful logic, code that branches a lot, or one shape assumption repeated across files.
- **A screen's states are one value** — `SummaryPhase { kIdle, kStarted, kSucceeded, kFailed }` in
  `components/folloup/model.h`, with one case each, not booleans that must agree. Each state a UX brief designs is
  one case, reached in a host test through the live model and its stand-in services.
- **Reach for** a state machine instead of flags, a typed model instead of loose parameters, a table instead of a branch
  in every file — the footer's one table (`footer.cpp`), the routes by id, the sound words by `sound::Word`.
- **Make illegal states unrepresentable** — "transcribing and failed" cannot be written when the phase is one value.
- **Keep plain code** when the shape is clear, local and unlikely to grow; distrust an abstraction that adds a layer
  without removing a branch or an invalid state.
- **The sign it is skipped:** a feature that adds one more branch to an if-else chain, or a second boolean that must
  stay in step with the first.
- **The model owns the state; LVGL's objects show it** and hold none of it, so a screen rebuilt after a pop reads the
  same model.

---

## 10. Check at the boundary, trust inside

**Validate and parse data where it enters — a driver, the console, NVS, a sensor, a key press — and trust the types
inside.**

- **When:** validation, error handling, a driver, a new input.
- **Parse, don't validate** — turn raw input into a typed value once, at the edge; the code behind it takes the typed
  value and checks nothing again.
- **External data is untyped until parsed** — a register read, the controller's ID byte, a console word, a stored NVS
  value an older firmware wrote, what a person types on the keyboard, the SHT40's reading.
- **A check deep inside means the boundary missed something** — fix the boundary, then remove the inner check.
- **A failed read is an error, never a fallback** — the controller's ID read decides the driver, and a failed one stops
  the boot ([STICKY_HARDWARE_SPECS §1.2](../../../../docs/STICKY_HARDWARE_SPECS.md#12-shared-spi-bus-and-display)).
- **Keep the logic in pure functions** — `key_rules.h`, `glass_rules.h` and `sound_rules.h` are tested on the host;
  the shell that calls the hardware stays thin.
- **Give values that share a primitive but differ in meaning their own types** — a grey level and a pixel count,
  milliseconds and microseconds (`kKeyRepeatDelayUs` beside `kMotionKeyRepeatDelayMs`).
- **Derive from the source that owns the shape** — every pin and size from `board_config.h`, every token from
  `design_tokens.h`, held equal to DESIGN.md by `tests/host/token_parity.py`.
- **The test:** is this data crossing a boundary here? If not, the check is redundant. Can this be a pure function the
  shell calls? If so, extract it.

---

## 11. Separate before sharing

**When two actors might write the same thing, give each its own before adding a lock.**

- **When:** concurrent writers — tasks, an ISR and a task, two devices on one bus, agents.
- **Ask whether they need one shared object or each publishes its own fact** — default to each its own (a buffer, a
  queue, a deck), and merge where it is read.
- **Two writers of their own field in one shared struct is still shared mutation.**
- **Serialize by structure, only where one shared target is a real invariant** — one owner, a queue, a lock,
  sequential phases. An instruction not to write at the same time is not concurrency control.
- **LVGL is called under its lock or from its own task's callbacks**, never from an ISR —
  `lvgl_display::Lock()` and `Unlock()` on another task, as the bench console's page walk does
  ([APP_ARCHITECTURE §7](../../../../docs/APP_ARCHITECTURE.md#7-screens-routes-and-focus)).
- **One owner per device** — the buzzer's note player is a task of its own that alone drives the LEDC channel, and
  every sound reaches it by word. The panel and the microSD each add and remove only their own device on `SPI2_HOST`,
  which holds one bus lock for a whole transaction
  ([STICKY_HARDWARE_SPECS §1.2](../../../../docs/STICKY_HARDWARE_SPECS.md#12-shared-spi-bus-and-display)). GPIO7's two
  interrupts have one owner that asks both devices which fired (§1.3 there).
- **An ISR hands its work to a task.**
- **Agents:** each parallel agent works on its own files, or its own worktree.

---

## 12. Make it safe to run twice

**A step that changes state reaches the same end state however many times it runs, and wherever the last run
stopped.**

- **When:** a boot step, a setting written to NVS, a flash, a bench script, a retry.
- **Read the current state, compare it with the goal, and apply only the difference.**
- **Make whatever a run leaves behind recognisable as stale** — a half-written file on the card, a recording cut by a
  power-off.
- **Write to a temporary file and rename it into place**, so a crash leaves the old file or the new one, never half
  of each.
- **A setting commits as one unit** (`nvs_commit()`) and the reader tolerates a missing key; `app_main` erases and sets
  NVS up again only when it has no free pages or holds a newer format
  ([APP_ARCHITECTURE §8](../../../../docs/APP_ARCHITECTURE.md#8-browser-flashing)).
- **A reset mid-boot boots again cleanly**, and the latch, the bus and the panel come up in the spec's order each time
  ([STICKY_HARDWARE_SPECS §7](../../../../docs/STICKY_HARDWARE_SPECS.md#7-bring-up-order)).
- **The test:** what happens if it runs twice? If the board loses power at every point it could?

---

## 13. Keep it easy to read

**Count what a reader must trace and hold in mind to answer a question about the code, and cut both.**

- **When:** reviewing or shaping code that is hard to follow.
- **Two measures** — the layers between the question and the answer, and the hidden or changeable state the reader
  must keep in mind.
- **Collapse layers that only forward** — a wrapper with one caller, an adapter with one implementation, a function
  that passes its arguments through.
- **Shrink the reach of state** — a return value over a mutation, a local over a member, a member over a file-scope
  static, a static over a global; derive a value instead of keeping two copies in step.
- **State an invariant once, where it is enforced** — a `static_assert` at the token header's foot, not a comment in
  every widget ([STICKY_DESIGN_TOKENS §6](../../../../docs/STICKY_DESIGN_TOKENS.md#6-the-token-header)).
- **The test:** can a new reader answer "where does X come from?" and "what can change X?" in half a minute?

---

## 14. Subtract before you add

**Remove what is dead or redundant first, then build on the simpler base, with the smallest change that does the
job.**

- **When:** sequencing an addition, a refactor or a rewrite; sizing a diff; tempted to add a layer, an option or a
  flag.
- **Delete first** — dead code, unused Kconfig options, duplicate widgets, what FOLLOUP_UI_PORT §6 marks for removal,
  stale docs a reader would copy.
- **Make the smallest change that solves the problem** — fewer lines beat elegant scaffolding.
- **Decide a thing once** — one source of truth, passed on as a plain value, never the same choice repeated in several
  places: the footer's moves in one table, a size in one token.
- **Design for observed use** — no option, validator or setting for a case nobody has.
- **Leave the system a little simpler than you found it.**
- **Design:** a new widget only when the kit's cannot do the job; a new token only when no role in DESIGN.md fits.

---

## 15. Redesign as if it were always there

**Fit a new requirement into the design as if it had been known from the start, instead of bolting it on.**

- **When:** a new requirement meets an existing design.
- **Read every affected file**, then ask: writing this today with this requirement, what would we build?
- **Carry the change through every reference** — types, DESIGN.md, the docs, the host tests, the reasons in a doc's
  Decisions.
- **Think through the whole redesign, then deliver it in small checked steps** (§6).
- **Docs follow the same rule** — they state the current design, not the history of how it got there.

---

## 16. Move every caller, then delete the old way

**When a new internal function, token or widget replaces an old one, migrate every caller and delete the old one in the
same change.**

- **When:** renaming a token, replacing a widget, changing an internal function's contract — where nobody outside the
  firmware depends on the old one.
- **Leave no compatibility layer behind** — with two ways to do one thing, the next agent copies the wrong one.
- **A token rename is one change across DESIGN.md's front matter, `design_tokens.h` and every user** — the token
  parity check fails a one-sided rename ([STICKY_DESIGN_TOKENS §7](../../../../docs/STICKY_DESIGN_TOKENS.md#7-enforcement)).
- **Rewrite the tests to assert the new contract**; delete the tests that guarded only the old implementation.
- **Breakage inside a planned migration is fine** when it is scoped and the whole is checked at the end.
- **It does not apply to what lives outside the code** — a key already written to NVS on boards in use, a console word a
  bench script sends, the Sticky Playground entry's version, the release's three parts at their offsets. Those need a
  migration path (§12), and removing them is the person's decision.
- **An NVS key renamed without a migration loses every board's saved setting on update.** NVS holds the time
  zone, `timezone`/`tz_name`, and the Wi-Fi network, `wifi`/`ssid` and `password`, the earlier firmware's keys. It
  holds FolloUp's time override, `timezone`/`time_override`, too. A
  feature that stores something more there updates `KEPT` in `make_dist.py` ([APP_ARCHITECTURE §8](../../../../docs/APP_ARCHITECTURE.md#8-browser-flashing)).

---

## 17. Build the lever

**For work that is not trivial, build the small tool that does it or proves it — a script, a bench word, a check —
instead of working by hand.**

- **When:** any edit, migration, analysis or check beyond a couple of obvious edits — the bar is triviality, not
  repetition.
- **Do the first unit by hand**, then build the tool and prove it by running it on that unit; make it safe to rerun
  (§12).
- **A deterministic script beats several agents working by judgment** — save agents for the judgment calls.
- **Build the smallest script that does the job**, never a framework — as `make_marks.py` documents how the glyphs are
  cut, and `console_word.py` presses the keys through the real input path.
- **Have it print its result, not its work.**
- **Applying this leaves a file** — a script, a check or a bench word in the diff; commit it when the work outlives the
  session.

---

## 18. Experience first

**When the builder's convenience and the person's experience conflict, choose the experience.**

- **When:** product, UX or scope trade-offs.
- **Every feature, control and option earns its place** — fewer things, finished, beat more things, rough.
- **Get the details right** — states, the press look, the sound, the ring, the refresh a person waits for, error
  messages.
- **Serve the core task** — capture a thought and find it again; what does not serve it gets out of the way.
- **On e-paper the refresh is the motion** — nothing animates (DESIGN → Motion), so a wait the person sees is a refresh
  count, a full refresh's flash or a ghost; spend refreshes as carefully as words.
- **The person is whoever uses the work** — the person holding the Sticky, the developer who imports a widget, the
  engineer who maintains it next.
- **Explain impact from their side** — what they see on the glass, wait for or lose.
- **This sets the work's target; getting the data shape first (§8) sets its order.**
- **In the kit:** the `ux-designer` and `ui-designer` skills hold how; this principle breaks ties.

---

## 19. Try more than one before committing

**For a decision with no precedent, build two or three small options and compare them before choosing.**

- **When:** a new interaction, a visual direction, a waveform or an architecture the firmware has no example of; a
  decision that depends on feel.
- **Make the options differ in kind**, not in one value.
- **Compare them side by side, on the glass where feel matters** — a mock at 480 × 800 in DESIGN.md's tokens, then the
  built screen on the Sticky — show the person and recommend one with the evidence.
- **Settle by prototype what a prototype can settle**; leave to the person what only taste or product direction can.
- **Keep prototypes cheap** — a mock in the scratchpad, a host fixture such as
  `tests/host/kit_page.cpp`.
- **Follow the precedent where one exists** — the kit's widgets, the agent deck's ported look; consistency beats
  novelty.
- **In the kit:** the `ui-designer` skill's first gate offers two or three options before the full draft, and the
  person's pick becomes the draft that takes the yes.

---

## 20. Ask only what only the person can answer

**Proceed on what is reversible and yours to decide; stop for what costs the person if it is wrong.**

- **When:** tempted to ask "should I do X?".
- **Ask before** a commit or a push, a message sent off the machine, a publish; before building what the person must
  like — draft it, then ask; at a fork where the options cost differently and only their priorities decide.
- **Do not ask** what you can find out by reading, running or prototyping, or about a reversible step inside the task
  they gave you — do it, and say what you did and why. Flashing, erasing, resetting and walking a Sticky, deleting a
  repo file git can give back, editing the kit and installing ESP-IDF's tools pass without a yes and leave a line in
  `.agents/evals/actions.jsonl` (the person's 2026-12-21 decision).
- **Never ask for what is denied** — burning an eFuse, an OTP-programming command to a display controller, reading a
  credential; the person runs those themselves if ever.
- **Ask once, with the options, what each costs and your pick.**
- **"No" is an answer** — asked whether something is worth doing, give your judgment, not agreement by default.
- **In the kit:** the guard's asks and the design gates are where the person decides; between them, keep working.

---

## 21. Keep the lesson in the structure

**Turn a mistake that happened twice into something that fails when it happens again, before writing it down as
advice.**

- **When:** correcting the same mistake a second time; the person corrects you; a judge keeps missing the same thing.
- **Fix it at the highest level that works:**
  1. **Architecture** — make it impossible: one owner per device, one supported way, the wrong `REQUIRES` fails the
     layering check (E1–E5, [APP_ARCHITECTURE §2](../../../../docs/APP_ARCHITECTURE.md#2-rules)).
  2. **Types** — the bad state cannot be written.
  3. **A check whose error names the fix** — a `static_assert`, `sticky_check.py`, a script in `verify.py run`; on a
     pattern already common, fail only on new hits.
  4. **A test of the behaviour** (§4).
  5. **Words, last** — a doc rule, a skill line, a rubric item — for what needs judgment; nothing fails when an agent
     skips them.
- **Prove a new check fails on the real past mistake**, then passes on the fix, before trusting it.
- **When a lesson can only be words, make it prominent** and give an example of the failure.
- **When the fix is structural, remove the words it replaces** — the instruction is the symptom.
- **In the kit:** `verify.py finding --route test|rubric|guard|skill|doc`, highest route first.

---

## 22. Guard the context window

**Keep bulk out of the conversation: send large reading to a helper and keep the findings, not the raw output.**

- **When:** long files (the docs run to a thousand lines), big boot logs, wide searches, repeated reads, planning a
  fan-out.
- **Read the part you need** — search, then read the range; a doc's contents table gives the section.
- **Run long commands through a wrapper** that prints the result and the errors, not the log —
  `python3 .agents/skills/build-run-test/scripts/quiet.py -- <command>`.
- **Hand broad reading to a read-only helper agent** and keep its conclusion.
- **Cap each phase** — the files it reads, the turns it takes.
- **Write what must survive compaction into a file** — the task's state — not only the chat.

---

## 23. Sources

**Each principle rests on the source in its row, rewritten for this kit; FolloUp's own rules win over any of them.**

| Principle | Source |
| --- | --- |
| The idea of principles as short named rules an agent cites with the decision each changed; most of the rules here, rewritten for this kit | pstack, a Cursor plugin by Lauren Tan (MIT licence): its `principle-*` skills |
| §3 asking "why" until the cause | The five whys, Toyota Production System (Taiichi Ohno) |
| §4 tests that resemble use | Testing Library's guiding principles (Kent C. Dodds) |
| §4 the first imagined edit, run by a tool | Mutation testing |
| §5 finding the limiter during a run | Brendan Gregg, "Active Benchmarking" |
| §8 data structures before logic | Fred Brooks, *The Mythical Man-Month*, ch. 9: show the tables and the flowchart becomes obvious |
| §9 illegal states unrepresentable | Yaron Minsky, "Effective ML" |
| §10 parse, don't validate | Alexis King, "Parse, don't validate" |
| §12 write, then rename into place | POSIX `rename()`, atomic within one file system |
| §12, §16 settings on a device | ESP-IDF Programming Guide: Non-Volatile Storage |
| §11 LVGL from one task | LVGL documentation: using LVGL with an operating system and interrupts |
| FolloUp's examples | [APP_ARCHITECTURE](../../../../docs/APP_ARCHITECTURE.md), [STICKY_HARDWARE_SPECS](../../../../docs/STICKY_HARDWARE_SPECS.md), [STICKY_EPAPER_WAVEFORMS](../../../../docs/STICKY_EPAPER_WAVEFORMS.md), [STICKY_DESIGN_TOKENS](../../../../docs/STICKY_DESIGN_TOKENS.md), [FOLLOUP_UI_PORT](../../../../docs/FOLLOUP_UI_PORT.md) |
