---
name: build-run-test
description: Builds the FolloUp firmware with ESP-IDF 6.1.1, tests it on the host and runs it on a reTerminal Sticky (V1.0 SSD1677, V2.0 SSD2677) over its CH343P, and takes evidence from the glass — a fresh clone (esp_idf.py doctor, set-target esp32s3, reconfigure), the build through the quiet wrapper (quiet.py prints the result and the errors, not the log), the layering and Sticky checks, the host tests in tests/host (pure logic and LVGL's real input, the UI tested as built and never through mocked data), the bench scripts in tests/bench (flash.py, boot_check.py, console_word.py's key, sound and shot words, screenshot.py's one-bit frame, speak_record.py's microphone walk with macOS text to speech, feature_walk.py's walk of the whole app, its frames in docs/feature_walk and its stress of the lists), the bench build in build-bench (sdkconfig.bench; the hardware test in components/hw_test with its bench, anim, pages, stop and speed words, the refresh benchmark among them, and the page word that makes the setup page's time writes with no phone; none of it in the shipped image), the person's standing yes of 2026-12-21 (flashing, erasing, writing below the app, resetting and walking the Sticky pass without asking and leave a line in .agents/evals/actions.jsonl; an eFuse is never burnt nor asked for; a walk by the bench scripts that passes with a clean boot stands for the sign-off), and the traps of a board on a shared cable. Use when building, running the host tests, setting up a fresh clone, flashing or walking a Sticky, reading its boot, taking a frame of the glass, or when the build or the board will not start.
metadata:
  scope: project
---

# Build, run and test

How to build the FolloUp firmware, run it on a reTerminal Sticky, test it and take evidence from it. The tools and
versions are in AGENTS.md → Environment; the checks `verify.py run` runs are `CHECKS` in `.agents/project.py`. The docs
win if this skill and a doc disagree — fix the skill.

## When to use

- A fresh clone: installing ESP-IDF and fetching the managed components.
- Building the firmware, flashing a board, reading its console.
- Taking a picture of the glass, or other evidence from a board.
- The build fails, the board will not boot, or something works on one revision only.

## Rules

### Do

1. **Run long commands through the quiet wrapper** — `python3 .agents/skills/build-run-test/scripts/quiet.py --
   <command>`; it prints the result and the error lines and keeps the log in `.cache/harness/logs/`
   (AGENT_HARNESS §7.2).
2. **Run what may run without asking** — `reconfigure`, `build`, `size`, the layering and Sticky checks, the host
   tests, and reading a board's console with `idf.py -p <port> monitor` when the person has the board on that port.
3. **Flash, erase, write below the app, reset and walk a Sticky without asking; the guard logs each** — the person's
   standing yes, 2026-12-21 (AGENTS.md rule 14; [HARNESS §2.6](../../HARNESS.md#26-logged-with-no-approval)). Each
   leaves a line in `.agents/evals/actions.jsonl`; git holds no trace of a board. Write
   no more than the work needs, say what was flashed, to which port and what you checked, and put the shipping build
   back before the hand-over. An erase or a write over `nvs` at `0x9000` loses what NVS holds — the time
   zone, which goes back to Eastern Time, the saved Wi-Fi network, which the person joins again on the glass, and Settings' Mic and
   Wake word, which turn back on (APP_ARCHITECTURE §8) — so say so after one. "Build only" or "don't flash"
   from the person wins.
4. **Let a walk by the bench scripts that passed stand for the person's sign-off** — `flash.py`, then `boot_check.py`
   exiting 0 with the panel line and every device `ok`, then `console_word.py`'s key presses to the changed screen and
   `screenshot.py`'s frame, recorded with `verify.py target … --health-exit 0 --walk "<what>" --walk-exit 0`. The yes
   on a mock and on the built screen is still the person's, and what only the glass shows — ghosting, the greys'
   dither, a partial left part-way, the buzzer's note — goes on the "Judge on the target" list (HARNESS §9).
5. **A request to look authorises looking only** — read the console first, `boot_check.py --no-reset`; a reset
   restarts the firmware and loses the state being asked about.
6. **Report what was seen apart from what is suspected** — the console's lines, and the person's words about the
   glass.
7. **Mark a temporary debug line with `DEBUG-TEMP`**, and take it out before the hand-over — the pre-commit hook and
   `verify.py finish` refuse it.
8. **On a regression, build the last known-good commit first**, then bisect.
9. **Test on a V1.0 and a V2.0 board** when the change touches the glass, sleep or power — the controllers differ
   (STICKY_HARDWARE_SPECS §4.5).
10. **Test the UI as it is built, never through mocked data** — a host screen test builds the real screens on the live
    model, with stand-ins only for the hardware and the outside services (the card, the archive, Gemini, Wi-Fi, the
    clock), kept in one shared world, `tests/host/stand_ins/world.cpp`; a screen test lists its sources as
    `@tests/host/stand_ins/live.sources`, sets the world, then calls `world::Boot()` before `app_hooks::Seal()`;
    the person's rule, 2026-12-23 (FOLLOUP_UI_PORT §1, §6).

### Never

- **Burn an eFuse or any one-time memory, or ask to** — by a command (`espefuse`, `idf.py efuse-burn`), by a setting
  that burns one at the first boot (secure boot, flash encryption, NVS's HMAC scheme), or by a controller's OTP
  program command. The guard denies it; only the person brings it up (AGENTS.md rule 14; HARNESS §2.2).
- **Paste a full build log into the chat** — the wrapper's summary and the log's path.
- **Stop a process you did not start** — the person's serial monitor may be the one holding the board's port; the
  bench scripts borrow it from the agent deck's bridge.
- **Retry a flash or a read in a loop when the board stops answering** — stop and ask the person for a replug or the
  reset pinhole.
- **Install ESP-IDF yourself** — tell the person the `eim` command (the [`esp-idf-app`](../esp-idf-app/SKILL.md)
  skill).

## Procedure

### A fresh clone

```sh
python3 .agents/skills/esp-idf-app/scripts/esp_idf.py doctor     # ESP-IDF 6.1.1 present? Else: eim install -i v6.1.1
. ~/.espressif/tools/activate_idf_v6.1.1.sh                       # the line doctor prints; idf.py is a shell function
idf.py set-target esp32s3                                          # once; writes sdkconfig from sdkconfig.defaults
idf.py reconfigure                                                 # fetches LVGL and esp_lvgl_port, writes the lock
git config core.hooksPath .agents/githooks                         # the person runs this once per clone
python3 .agents/skills/harness/scripts/verify.py doctor
```

### Build and test

Each shell activates ESP-IDF first, `verify.py run` included: without it the build check exits 127 on `python`, and that
counts toward the three failed builds that stop the run.

```sh
. ~/.espressif/tools/activate_idf_v6.1.1.sh                       # each new shell; else IDF_PATH and python are missing
python3 .agents/skills/build-run-test/scripts/quiet.py -- python "$IDF_PATH/tools/idf.py" build
python3 .agents/skills/esp-idf-app/scripts/esp_idf.py check         # the layering, E1–E5
python3 .agents/skills/sticky-hardware/scripts/sticky_check.py      # pins and the shared bus
bash tests/host/run.sh                                              # the host tests, a few seconds, no board
```

The host tests check the firmware's pure logic with the computer's own compiler: logic that needs no hardware goes in
a header with no ESP-IDF or LVGL include (`components/lvgl_display/include/glass_rules.h`), the firmware calls it,
and a `tests/host/<name>_test.cpp` checks it. Each test file is one program, built into `build/host/`. A
`tests/host/<name>_lvgl_test.cpp` also links LVGL's own sources, to drive LVGL's real input and scroll events (the
swipe, `components/widgets/src/internal/swipe.cpp`; `ui::FitLineBox`, `components/ui/line_box.cpp`): it needs
`managed_components/lvgl__lvgl`, which a firmware build or `idf.py reconfigure` fetches, and the first run compiles LVGL
into `build/host/lvgl` once. The firmware sources such a test exercises are named on its `// host-sources:` line. Each
`.cpp` and `.c` is compiled once into `build/host/obj/` and rebuilt only when it, a header it includes or the flags
change; the tests build and run in parallel and print in name order. `run.sh` also runs `tests/host/token_parity.py` and
its `--test` — DESIGN.md's front matter against the token header, both ways — with no filter or a filter its name holds
(`bash tests/host/run.sh token`).

After a change to `sdkconfig.defaults`: `rm sdkconfig && idf.py reconfigure`, then build.

### Run on the target

The bench scripts in `tests/bench/` run with ESP-IDF's Python (`~/.espressif/tools/python/v6.1/venv/bin/python`, which
has pyserial and esptool). Each finds the Sticky by its CH343P (`1a86:55d3`), or takes `--port`, and borrows the port
from the agent deck's bridge for its run — never stop the bridge. The `bench-runner` agent runs these steps. None asks
the person: the guard logs each flash, erase and reset to `.agents/evals/actions.jsonl` (Do 3).

```sh
python tests/bench/flash.py                         # the build in build/, as idf.py flash writes it; logged, no yes
python tests/bench/boot_check.py --log <SP>/boot.log  # resets, reads 12 s: exit 0 clean, 1 a fault, 2 no boot
python tests/bench/console_word.py help             # bench_console's: key up|down|ok|hold [n], key chord, key double, sound, shot, heap [mark], stacks; then the folloup feature's words — route, sleep, clock, welcome, gemini, wifi, mic and wake; the bench build adds bench, anim, pages, stop, speed, wifi ap on|off, gemini key|forget, page and index forget [told]|count|archive|restore|scan [files|stop]
#   key: a press lasts 80 ms and never repeats; key hold presses nothing (holding OK records, and never closes or goes back:
#   a screen is left by Back, Cancel or Skip, which a press of `ok` reaches);
#   with no ring on the glass (a screen just opened, or after a touch)
#   the first key up|down|ok only shows the ring — count one extra press per fresh screen (APP_ARCHITECTURE §7)
python tests/bench/console_word.py --listen 8 key down 3   # presses a button through the real input path, to reach a screen
python tests/bench/screenshot.py -o <SP>/home.png   # the one-bit frame on the glass, as a portrait PNG
```

The health check is the boot check's exit 0, with the panel line naming the controller — `SSD1677 (V1.0, glossy)` or
`SSD2677 (V2.0, matte)` — every device `ok`, the first full refresh, and the console ready. A person at a terminal can
use `idf.py -p /dev/cu.wchusbserial* monitor` once the bridge has lent the port. On battery alone a reset turns the
board off — the power latch lets go — so check it on USB.

Record every flash with `verify.py target --where "<V1.0 | V2.0> on <port>" --build "<commit> + working tree"
--health-exit <boot_check's exit>` — each one, not only the last: `finish` refuses two flashes of changed firmware with
no finding or decision recorded between ([`harness`](../harness/SKILL.md) Do 13).

### A walk that signs off

A walk is the bench scripts reaching the changed screen and showing it, with nothing typed by the person: `flash.py`,
`boot_check.py` exiting 0, `console_word.py --listen <s> key <up|down|ok> <n>` to the screen (one extra press per
fresh screen for the ring), `screenshot.py` of each state, each frame opened and described. Record it with
`--walk "<the screens and states reached>" --walk-exit 0` on the `verify.py target` line; both exits are the scripts'
own. It stands for the person's sign-off (Do 4); a walk that failed, or a change only the ink shows, goes to the person
with `verify.py signoff` in their words.

### Screenshots

`tests/bench/screenshot.py` takes the frame the firmware sent to the glass, 480 x 800 portrait, black and white — not
the ink: ghosting, contrast and pixels left part-way are seen only on the glass, by the person or a photo. A grey frame
is not sent. Each refresh logs its kind and time, `eink_display: <kind> refresh: <n> ms`, which a walk's `--listen`
catches. The glass shows the live data the card and the services give: no word puts variant data on it
(FOLLOUP_UI_PORT §6). For a photo of the glass in motion, the bench build's `anim` holds the benchmark's bar moving
until `stop`; for ghosting, its `pages 40` walks the hardware test's screens forty times (The bench build, below). The bench scripts need pyserial, which ESP-IDF's Python carries: activate ESP-IDF first, or they
stop on `ModuleNotFoundError: serial` before they open the port.

### The microphone

The microphone is tested with the Mac's own voice, never the person's. `tests/bench/speak_record.py` renders a phrase
with macOS `say` and sends `mic record <ms>`. On the board's `mic: recording` line it plays the phrase at the board
with `afplay`. `mic dump` then brings the clip back, and the script checks its CRC and writes `clip.wav` beside
`phrase.wav` in `build/bench/mic`.

- **It passes** when the speech stands `--min-ratio` (4, 12 dB) over the room before it, and the clip's 20 ms
  envelope follows the phrase's with a correlation of `--min-corr` (0.5).
- **`--play`** plays the clip back on the Mac, for the person's ear.
- **`--selftest`** checks the script with no board: a stale line of an earlier run, a busy board, a failed capture,
  a garbled dump, another run's clip, speech, silence and a faint phrase against the judge, and the hold's flow. Run
  it after any change to the script, to the `mic` words' lines or to the `live: record:` lines.
- **Keep the setup fixed**: the Mac's volume, and its speaker within a hand's width of the board's microphone, on the
  bottom edge (STICKY_HARDWARE_SPECS §9). Change `--phrase` and `--voice` (`say -v '?'` lists them) to vary the test.
- **`--hold` walks Record as a person does** (FOLLOUP_UI_PORT §19, Record's hold and save). It sends `mic hold`, for `--ms`
  and the 1 s that makes a hold, and plays the phrase on the recorder's `Recording started` line. It answers "Save
  recording as" with OK, sending a second when the first only showed the ring, and reads the saved Note back from the
  card with `mic dump <id>`. The session's check must open the sheet; the judge then runs on the card's clip. Walk it
  whenever Record, the capture or the session changed. Without `--hold`, `mic record` checks the microphone alone.

### The feature walk

`tests/bench/feature_walk.py` walks the whole app as a person uses it, with the Mac's voice, and writes the frames that
present it to `docs/feature_walk/` (numbered PNGs, their captions in `walk.json`). Its phases:

- **`cleanup`** deletes every Note, Idea and To-do on the card. It runs only when `--phases` names it, never by
  default, and never with `--resume`.
- **`tour`** records notes, to-dos and ideas, held and by "Hey Sticky", and shoots each screen on the way. A clip
  not transcribed, or a summary not made, fails its step, so no frame's caption claims what the glass never showed.
- **`stress`** records clip after clip, each one transcribed. Every `--every` clips it reads `heap`, `stacks` and each
  list's route time, and it stops at a limit: the clip count, the time, a memory or stack floor, a failed save, a
  route that never refreshes, a transcription that never ends, three clips in a row not kept, a list that never shows
  the clip just saved (its follow-up waits for the listing that holds it), or the task watchdog's report (a task held
  a CPU past 5 s, the glass frozen meanwhile; the board runs on, so it is a limit, not a panic).
  Gemini's rate limit is counted and waited out, not a stop. `--resume` carries it on from the count in `walk.json`. Its readings go to `build/bench/feature_walk/`.

Before every OK on a list, a frame before and after the press that rings it is checked: a ring that is not on a row
stops the step, so no OK reaches Settings. A panic or a reset nobody asked for fails the walk with exit 1; a task watchdog's report
fails any phase but the stress. Its phrases are on the
person's themes — design, development, ESP32 and electronics, 3D printing — with no wake-like word. `--test` checks
the script against a scripted board; run it after any change to the script or to the lines it reads.

### The bench build

The bench build is the app plus the console's `gemini key` word and the features in `main/bench_features.def` — the
hardware test, `components/hw_test`, the reference for exercising each part of the board. The shipped image holds none
of their code (APP_ARCHITECTURE §4). Build it in its own folder, `idf.py -B build-bench
-DSDKCONFIG=build-bench/sdkconfig -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.bench" build`, and flash it with
`flash.py --build-dir build-bench`, which writes the three parts and leaves NVS; `verify.py run`'s `bench-build` check
builds it on every run. The hardware test's list, route `hw`, holds a screen for each part: Display (with Greys and
Type scale), the refresh benchmark, Touch, Buttons, Sensors, Clock, Welcome, Power, Storage, Microphone, Reminders and
About. Its words:

```sh
python tests/bench/console_word.py --listen 120 bench  # the refresh benchmark: one `animation` line a preset, its ms a frame and fps
python tests/bench/console_word.py anim        # the benchmark's bar moving without end on the preset in use; `stop` ends it
python tests/bench/console_word.py pages 40    # opens each of the list's screens in turn, n times (40 by default); `stop` ends it
python tests/bench/console_word.py speed [n]   # lists the partial refresh's tuning presets, or picks one
```

It also carries `wifi ap on|off` and `page`, each behind its own switch in `components/folloup/Kconfig`
(APP_ARCHITECTURE §4). `page` makes the setup page's time writes inside the Sticky, through the route's own work with
the HTTP hop skipped, so the page's time and its cue are walked with no phone and the access point need not be up
(FOLLOUP_UI_PORT §19, The setup page's writes on the bench):

```sh
python tests/bench/console_word.py --listen 3 page zone 3                    # the zone alone, index 0 to 14
python tests/bench/console_word.py --listen 3 page time phone 2026-12-27T09:30:00  # Sync time's; `hand`: by hand
python tests/bench/console_word.py --listen 3 page zone 0 time hand 2026-12-27T09:30:00  # both, one write
python tests/bench/console_word.py --listen 3 page time bad                  # refused bad_value: the error cue
```

It answers `@page <status>` or `@page <status> <code>`, and `@page error <why>` for a line it cannot read. The cue is
the log's `live: page cue: success|error|silent (recording)` line; `clock` reads the clock after. There is no word for
a join, a disconnect, a forget, a scan or the key: those touch the live network or a secret, and stay walked through a
phone.

`index forget`, behind its own switch too, asks for a check of the card as a wake from light sleep does, and answers
`@index forgotten`. On USB auto-sleep never sleeps the chip, so this is how the bench reaches it: the status task runs
the check within its 2 s poll and logs `Card checked: …` (APP_ARCHITECTURE §12). `index forget told` erases which
cards were told of as not seen before (NVS `app_state/scan_told`, and nothing else), so the next boot with one in
tells it again; it answers `@index told forgotten`. The toast is then walked with the three commands below: the word,
an erase of the flash's index with no reset after it, and `boot_check.py`, whose own reset is the first boot. The
erase takes the whole `idxcache` partition, so every card used before shows empty until Scan files lists it again.

`index count` answers `@index archivable <n>`, how many Archive would move (-1 with no index of the card).
`index archive` runs Archive with no Settings button: `@index archive started`, then a line `@index archive <outcome>
<moved> of <total>` before each hold after the first and at its end. `index restore` moves every archived recording
back and answers `@index restored <n>`; when any moved it then starts a Scan files, which lists them. Archive and
restore move a person's recordings on the card: run them only when the task asks.

`index scan` changes nothing: it lists the recordings and
todos folders with FatFS, one hold of the bus each, and answers `@index scan <folder> <files> files in <ms> ms,
<sized> sized, <dated> dated, first <name> <bytes> B <date> <time>; found first in <ms> ms, last in <ms> ms` for each
(the first and the last file found by name, what opening one costs; `-` when not timed), `@index scan <folder> 0 files
in <ms> ms` for an empty one, or `@index scan <folder> error <why>`.

`index scan files` runs Scan files with no Settings button, reading every recording again and changing nothing on the
card. It answers `@index scan files started`, then a line `@index scan files <outcome> <read> of <total>, <found>
found, <unread> unread` before each hold and at its end; beside a scan or an Archive already running it answers
`@index error scan did not start`. `index scan stop` stops it, answering `@index scan files stopping`; with none
running it answers `@index error no scan to stop`.

```sh
python tests/bench/console_word.py --listen 40 index scan files
python tests/bench/console_word.py --listen 3 index forget   # one `Card checked` line follows
python tests/bench/console_word.py --listen 120 index archive
# The toast of a card not seen before: `idxcache` alone goes, never NVS, and the first boot is the boot check's.
python tests/bench/console_word.py index forget told
esptool -p <port> --after no-reset erase-region 0x1800000 0x800000
python tests/bench/boot_check.py
```

Flash the shipping build back from `build/` before the hand-over.

### The Gemini key

The person stores their Gemini key on the board; an agent never sees, reads or sends it (`secrets-handling` skill).
Flash the bench build (above). The person then runs `python3
tests/bench/gemini_key.py` from their own terminal; it asks for the key without echoing it when neither
`GEMINI_API_KEY` nor `~/.folloup/gemini_key` holds one, and prints only "key saved (N characters)", "key refused" and
Google's answer. It never judges the key's shape (`secrets-handling` skill).
An agent may run its `--selftest`, which needs no board and no key, after changing the script.
Flash the shipping build back from `build/` before the hand-over. NVS keeps the key through every later flash that
erases nothing. `console_word.py gemini` reads its state, never the key (FOLLOUP_UI_PORT §19, Gemini).

The clip records the room, so keep it in `build/`, which git ignores, and never commit it.

## Checks

- [ ] (script) The build passes through `quiet.py` with no new warning in the project's own sources
- [ ] (script) `esp_idf.py check` and `sticky_check.py` report 0 hits
- [ ] (script) `bash tests/host/run.sh` exits 0 — every check of every host test passes
- [ ] No `DEBUG-TEMP` line left — `verify.py finish` shows none

## Traps

- **A new bench subword is missing from a list of its word's subwords** → each word's subwords are listed in many
  places: APP_ARCHITECTURE §4's switch table, the Kconfig prompt and help, the word's header, `sdkconfig.bench`, the
  README, this skill's console block and help line, the bench-runner's description, the word's usage string and host
  test, the guard's trace pattern (`INDEX_WORDS` for `index`) and HARNESS §2.6, which lists what the guard keeps →
  `git grep` an existing subword beside the word's name, and add the new one to each hit, the guard and HARNESS §2.6
  together with the person's yes.
- **A host test fails to link, `Undefined symbols` for `ui::` and `widgets::`** → its `// host-sources:` line was
  wrapped onto the next comment lines: `run.sh` reads only that one line → keep `// host-sources:` on one line however
  long, and leave it out of any comment rewrap.
- **A `key ok` presses a toggle the walk never meant to** → the console answers a key once it lands, not where the
  ring is, and a press during a card read or under a toast may not move the ring → before any `key ok` on a screen
  holding a toggle or a button the walk must not press, take a frame and see the ring on the control meant (the
  bench-runner's Boundaries say the same).
- **A run is recorded against the wrong board** → `flash.py` and `boot_check.py` take whichever Sticky is attached, and
  the two boards swap on one cable → take the board and port for `verify.py target` from that run's own output — the
  port `flash.py` printed and `boot_check.py`'s panel line (SSD1677 V1.0, SSD2677 V2.0) — never from the run before.
- **A build fails with `empty filename in #include` in `sdkconfig.h` after LVGL's version changed** → `sdkconfig` keeps
  the other version's Kconfig values → build a version experiment in its own folder with its own settings
  (`idf.py -B <folder> -D SDKCONFIG=<folder>/sdkconfig build`), and flash that folder with `flash.py --build-dir`.
- **A refresh's logged time moves by a few milliseconds with no change to the drivers** → `main/idf_component.yml` takes
  LVGL and the port by major version, and a fresh build picks the newest → compare `dependencies.lock`'s versions
  first (LVGL 9.6.0 against 9.5.0: 1–5 ms a frame, STICKY_EPAPER_WAVEFORMS §4.2).
- **`idf.py: not found` from a script or the wrapper** → `idf.py` is a shell function the activation script defines,
  not a file on `PATH` → run `python "$IDF_PATH/tools/idf.py"` instead.
- **The component manager refuses the build on ESP-IDF 6.1** → `main/idf_component.yml` pins 6.1.1 or later in the
  6.1 series → `eim install -i v6.1.1` and activate it; never loosen the pin to build. With 6.1.1 installed, 6.1's
  own Python checks fail (`esp-idf-monitor`, `esp-coredump`): compare builds within 6.1.1, by the managed components'
  versions.
- **`'CONFIG_…' was not declared`** → a Kconfig bool that is off is undefined, not 0 → test it with `#if`, never use it
  as a value.
- **A bench script cannot open the port, or reads `device reports readiness to read but returned no data`** → the agent
  deck's bridge holds it, and its plugin restarts the bridge if it is stopped → let the scripts borrow the port
  (`boardport.bridge_released`); never kill the bridge.
- **Console commands sent right after a flash do nothing** → the board is still booting → wait for the boot check's
  `console: ready`, or send `help` first and read its answer.
- **A command kept in a shell variable runs as one word under zsh** (`$W key down 3`) → zsh does not split variables → use a
  shell function or write the command out.
- **`verify.py target --walk` says the guard logged no walk, though the bench walked after the last edit** → a walk is
  a `console_word.py` call with `key` among its arguments as the guard logged them (`WALKS` in `.agents/project.py`);
  a port or words kept in a shell variable are logged as empty arguments, and a walk by other words alone (`clock`,
  `sound`) is no walk → write the port and the words out, and press at least one `key` on the build under test.
- **An LVGL host test fails to link after its header comment was edited** → `run.sh` reads the `// host-sources:` line
  only when it is a line of its own, and a re-wrap folded it into the prose → keep `// host-sources:` on its own line,
  outside any wrapped paragraph.
- **A setup-page walk never reaches the page** → `wifi ap on` is the bench build's alone (a shipped image answers
  `wifi: unknown "ap on"`), and macOS refuses `networksetup -setairportnetwork` for the access point with `-3900`
  → for the time's writes and their cue, use the bench build's `page` word, which needs no phone (The bench build);
  for the page itself or Wi-Fi's and the key's writes, flash `build-bench`, have the person join the Mac from the
  Wi-Fi menu (the password is on the glass) while the script waits, then flash the shipping build back; never take a
  frame while the access point is on.
- **The shot is clean but the glass is not** → the shot is the frame sent, not the ink → judge the glass by eye or a
  photo (STICKY_EPAPER_WAVEFORMS §6).
- **`speak_record.py` fails on the ratio with a clip that sounds right** → the Mac's volume or the speaker's place
  changed between walks → set them back before reading a mic change into the number; `summary.json` keeps each walk's
  room and speech levels to compare.
- **`speak_record.py` alone is not a walk** → the guard counts only a `console_word.py` call with `key` → press at
  least one `key` on the build under test as well.
- **Each `--hold` walk leaves a Note on the card** → the sheet's OK saves it → walk on a test card, and name the
  saved ids in the report.
- **A silent `--hold` control exits 1 with "the session's check refused the clip: failed recording_too_quiet"** →
  that is the control passing: the speech check takes each window's peak from its mean, so the capture's offset is no
  speech (FOLLOUP_UI_PORT §19, The recording) → read the refusal, and the glass's "No speech heard" toast, as the pass.
- **"no save after OK 1 of 2" in a `--hold` walk** → the hold-opened sheet came up with no ring → a regression: a hold
  opens "Save recording as" ringed on Note, so the first OK saves (FOLLOUP_UI_PORT §19, Record's hold and save).

## Sources

| Topic | Where |
| --- | --- |
| The loop these steps sit in | [`harness`](../harness/SKILL.md) |
| Quiet output, token use | [AGENT_HARNESS §7.2, §18](../../AGENT_HARNESS.md#72-inside-a-skill) |
| What asks the person, and what is logged | [HARNESS §2](../../HARNESS.md#2-the-guard), [§2.6](../../HARNESS.md#26-logged-with-no-approval) |
| The sign-off and a walk that stands for it | [HARNESS §9](../../HARNESS.md#9-the-person-in-the-loop) |
| What NVS holds, and which flash erases it | [APP_ARCHITECTURE §8](../../../docs/APP_ARCHITECTURE.md#8-browser-flashing) |
| ESP-IDF's install and versions | [`esp-idf-app`](../esp-idf-app/SKILL.md) |
| The board's bring-up and traps | [`sticky-hardware`](../sticky-hardware/SKILL.md) |
