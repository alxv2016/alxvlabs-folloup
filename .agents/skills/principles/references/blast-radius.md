# Blast radius

Finds what a change breaks somewhere else, before it ships. Listing the callers is not the job — a search does that in
a second. The job is the breakage a search will not show, and proof of the one fact that makes the change safe. A
written account of why a change is safe reads as convincing whether or not it is true, so the account is not the
deliverable; the proof is.

**With the other skills.** The `teach` skill explains what the code does and why; the `code-reviewer` and the
`app-reviewer` score the diff against FolloUp's rules; this reference hunts what the diff touches outside itself. A
token's or a widget's roles come from [DESIGN.md](../../../../DESIGN.md) and the `design-system` skill; the board's
facts from [STICKY_HARDWARE_SPECS](../../../../docs/STICKY_HARDWARE_SPECS.md) and the `sticky-hardware` skill.

**Where it lives.** A reference of the [`principles`](../SKILL.md) skill. It has no script — each probe is written for
the change in hand, in a scratch folder, or as a host test under `tests/host/` when it is worth keeping.

## When to use

- "What could this break?", "blast radius of X", "is this safe to merge?"
- Before renaming or changing a design token, a widget's `MakeX` signature, a route id, a console word, a Kconfig
  option, an NVS key or the partition table.
- A small diff you do not trust, in code you did not write — a driver, the router, the refresh policy.
- A managed component bumped in `main/idf_component.yml`, an `sdkconfig.defaults` change, a change to state shared
  between tasks or with an ISR.

## Rules

### Do

1. **Read the whole change first** — the diff, the symbols it adds, changes and removes, and what it now does
   differently that the diff does not spell out.
2. **Find the one fact the change is safe because of** — most risky-looking changes are safe because of a single fact
   ("this only drops cache entries that are already dead"); when it holds, most risks clear at once.
3. **Look where a search stops** — the places in Where a search stops, below, for each part of the firmware the
   change touches.
4. **Rate each fact's evidence on the ladder, and say where it stopped** — Evidence, below.
5. **Prove the one fact by running real code** — a probe that compiles the firmware source the board runs (a host
   test with its `// host-sources:` line) and calls the exact function in question, and fails loudly if you are wrong;
   paste what it printed.
6. **Give each risk how it breaks, where, how likely, how bad and how to check** — keep the confirmed risks apart from
   the ones checked and cleared.
7. **Cite a real file and symbol for every claim** — a search that finds nothing is an answer too; say what you
   searched.
8. **End with the cheapest check that would catch the real bug before merge** — the probe itself, a host test, a
   bench walk on a V1.0 and a V2.0.

### Never

- **Hand back a list of callers as the result.**
- **Invent a caller, an API or a behaviour of a library** — read its source at the pinned version.
- **Call a fact proven that you did not run** — write "unproven" and the step it reached.
- **Edit the change or the repo** — probes go in a scratch folder; one worth keeping becomes a test in its own change.
- **Pad the risks with maybes** — each needs a real way to break and a real cost.

## Procedure

### Evidence

Take each fact the change's safety depends on as far down this ladder as is cheap, and say where it stopped.

| Step | Evidence | Worth |
| --- | --- | --- |
| 1 | Said so | Nothing on its own |
| 2 | Pointed at the line — a real file and symbol, or the library's own source | A claim that can be checked |
| 3 | Walked the bad case step by step and showed it cannot be reached | Reasoning, still unrun |
| 4 | Ran it — a probe or a test that calls the real code and fails loudly when wrong | Proof in isolation |
| 5 | Saw it on the board — the glass, the serial log, on a V1.0 and a V2.0 where the change reaches the refresh or a driver | Proof where it ships |

### Where a search stops

**Look beside the diff at what the change reaches, row by row; a search stops when the row's "Look also at" is read.**

| The change reaches | Look also at |
| --- | --- |
| A design token | DESIGN.md's front matter and `design_tokens.h` together, held equal by `tests/host/token_parity.py`; every widget and screen that uses it by role; its contrast pairs on both refreshes; the header's `static_assert`s across tokens; a literal that copied it ([DESIGN_BRIEF §15](../../design-system/references/brief.md#15-tokens-in-code)) |
| A widget | Every screen that builds it, a default argument callers rely on, the host tests that drive it, the agent deck's original, and the press look, sound cue and focus ring it carries |
| A string | Its narrowest place, a label's width in the content column, a toast past three lines, a long network name paged by whole words, a host test that finds a control by its text |
| A route or a console word | A route id (`settings.wifi`) another file's `GoToRoute` or `PushRoute` names; a `key` or `clock` word that `tests/bench/console_word.py`, the `bench-runner` or a doc's walk sends; the `app_hooks::OnConsoleWord` handler that matches it |
| Stored data | A key already in NVS on boards in use, or a file on the microSD card — renamed, it loses the person's data unless migrated; NVS holds the time zone, `timezone`/`tz_name`, the time override, `timezone`/`time_override`, and the Wi-Fi network, `wifi`/`ssid` and `password` ([APP_ARCHITECTURE §8](../../../../docs/APP_ARCHITECTURE.md#8-browser-flashing)) |
| The release | The three parts and their offsets from `build/flasher_args.json`, the merged file Seeed's form takes, `nvs` at `0x9000` in `partitions.csv`, the Sticky Playground entry's version, what esptool-js and `tests/bench/flash.py` write |
| Timing and order | The boot's phases (`kBoardUp`, `kReady`, `kLate`), what `OnEnter` starts and `OnExit` stops, a popped screen's objects alive until LVGL's next timer pass, an `lv_timer` or `lv_async_call` firing after its screen went, the 20 partials before a full, the key repeat ([APP_ARCHITECTURE §3](../../../../docs/APP_ARCHITECTURE.md#3-boot-order), [§7](../../../../docs/APP_ARCHITECTURE.md#7-screens-routes-and-focus)) |
| Tasks and ISRs | State shared with another task or an ISR, a call to LVGL off its lock, the buzzer's note player as the LEDC channel's one owner, GPIO7's two interrupts, stack sizes, internal RAM against PSRAM (the code check caps internal RAM's growth at 1,024 bytes a change) |
| The shared SPI bus | The panel and the microSD on `SPI2_HOST`, each adding and removing only its own device; an SD transaction inside a refresh; the card up before the panel ([STICKY_HARDWARE_SPECS §1.2](../../../../docs/STICKY_HARDWARE_SPECS.md#12-shared-spi-bus-and-display)) |
| The refresh or a driver | Both controllers, which share no command set; a command the SSD2677 is sent on `sticky_check.py otp`'s allow-list ([STICKY_EPAPER_WAVEFORMS §2](../../../../docs/STICKY_EPAPER_WAVEFORMS.md#2-rules)) |
| A `REQUIRES` or an include | The layering rules E1–E5 ([APP_ARCHITECTURE §2](../../../../docs/APP_ARCHITECTURE.md#2-rules)) |
| A library | LVGL, `esp_lvgl_port` and the rest at the version `dependencies.lock` pins; Seeed's `gt911`, `bq27220`, `pcf8563` and `debug_logging` as Seeed ships them; what a "dry run" or "safe" option skips |
| Config | A Kconfig option another component reads, an `sdkconfig.defaults` option an existing `sdkconfig` overrides, `MINIMAL_BUILD` dropping a component only one feature required |

### Running it

1. **Read the change** (Do 1) — the diff, the commits, and any doc or DESIGN.md section it touches.
2. **Find the one fact** (Do 2) and write it as one sentence.
3. **Look where a search stops** for each place the change reaches (Do 3); note each risk with its file and symbol.
4. **Rate and prove** — take the one fact to step 4 with a probe in a scratch folder, run it, and keep its output; take
   it to step 5 when the board is cheap to reach — flashing and walking a Sticky need no yes (Do 4, Do 5).
5. **Write it up** in the shape below.

### What to hand back

- **What it does** — what changed, including the part that is not obvious.
- **The one fact it is safe because of** — stated, the ladder step it reached, and the proof; or "unproven".
- **Risks** — each with how it breaks, the file and symbol, how likely, how bad and how to check; the proof pasted for
  the ones that matter.
- **Cleared** — what the probe checked and why it is fine.
- **Before you merge** — the cheapest check that catches the real bug, including the probe.

## Checks

No script reads a blast radius; these are read.

- [ ] The one fact is stated, with its ladder step and its proof or "unproven" (Do 2, Do 4)
- [ ] The probe ran against the real code, and its output is pasted (Do 5)
- [ ] Every risk names a real file and symbol, how it breaks, its likelihood and cost (Do 6, Do 7)
- [ ] Confirmed risks and cleared ones are listed apart (Do 6)
- [ ] Stored data, routes, console words, the shared bus and both controllers the change reaches checked (Where a
  search stops)
- [ ] Nothing in the repo edited (Never)

## Traps

- **A tidy page of risks, none of them real** → maybes listed instead of the one fact → find the fact and prove it
  (Do 2).
- **"Safe — nothing else calls it"** → a search for the symbol, not for the NVS key, the route id or the console word a
  bench script sends → look where a search stops (Do 3).
- **A deleted component's words still taught** → the sweep searched for the component's name, not for the console
  words, screens and routes it owned → grep each of them across `docs/`, README and `.agents/` before the hand-over.
- **A token changed in the header and not in DESIGN.md** → one side checked → the token parity check and every
  `static_assert` that reads it.
- **Right on the V1.0, wrong on the V2.0** → only one controller checked → both boards, whenever the refresh or a
  driver changes.
- **Saved settings gone after an update** → an NVS key renamed as though internal → migrate it or keep it.
- **A library assumed to behave as its name says** → its source never read → read it at the pinned version (Never).
- **The probe passed and the bug shipped** → the probe called a copy of the logic, not the shipped function → import
  the real one (Do 5).

## Sources

**Each topic here rests on the source in its row; the project's docs win over any outside source.**

| Topic | Where |
| --- | --- |
| The one fact, the evidence ladder, looking where a search stops | pstack's `blast-radius` skill, a Cursor plugin by Lauren Tan (MIT licence), rewritten for this kit |
| Stored data on the Sticky | ESP-IDF Programming Guide: Non-Volatile Storage; [APP_ARCHITECTURE §8](../../../../docs/APP_ARCHITECTURE.md#8-browser-flashing) |
| The firmware's parts, boot order and screen lifecycle | [APP_ARCHITECTURE](../../../../docs/APP_ARCHITECTURE.md) |
| The shared bus, the pins and the traps | [STICKY_HARDWARE_SPECS](../../../../docs/STICKY_HARDWARE_SPECS.md) |
