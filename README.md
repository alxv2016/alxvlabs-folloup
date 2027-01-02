# FolloUp

FolloUp is a place to catch your thoughts: an idea, a to-do, or just a note. Record what's on your mind at the
light-bulb moment, before it slips away, and FolloUp helps you organize it afterward. Gemini transcribes and summarizes
your recordings, and everything is stored on your SD card.

It runs on the reTerminal Sticky, a magnetic e-paper terminal, so your thoughts live on a quiet, always-on screen you
can put anywhere: a steady, low-interruption reminder instead of one more notification buried in your phone.

**FolloUp is a voice-first companion on always-on e-paper: record ideas, to-dos and notes in the moment, let Gemini
transcribe and summarize them, and keep the ones that matter in front of you as stickies.**

**Hands full? Say "Hey Sticky" and record hands-free.** [How it works](#hey-sticky-hands-free-recording)

<table>
  <tr>
    <td align="center"><img src="docs/feature_walk/after_fixes/stress/clip0074_home.png" width="240" alt="Home greets you with Pick up where you left off, over the to-dos' progress bar and a menu: Follow-ups 42, Summaries, Vibe check, Notes 120 and To-dos 57"></td>
    <td align="center"><img src="docs/feature_walk/stress/clip0050_followups.png" width="240" alt="The Follow-ups list for today: five pinned recordings, each with a tick box, its time, its length, the start of its transcript and its kind, Idea, To-do or Note"></td>
    <td align="center"><img src="docs/feature_walk/17_summary.png" width="240" alt="Summaries, on its Notes tab: Gemini's summary of the day's notes, with a Notes summarized message and a Summarize button below"></td>
  </tr>
  <tr>
    <td align="center"><b>Home</b><br>Everything you caught, at a glance</td>
    <td align="center"><b>Follow-ups</b><br>The ones that matter, pinned</td>
    <td align="center"><b>Summaries</b><br>Your day, condensed by Gemini</td>
  </tr>
</table>

Screenshots from a reTerminal Sticky.

## What it's for

- Catching a sudden idea by voice, before it's forgotten
- Recording a quick note hands-free, in the middle of something else
- Keeping a small, always-visible set of follow-ups on a desk, a fridge or a wall
- Coming back to past ideas to decide which are still worth pursuing
- Getting your thoughts organized without living in another app on your phone

## Features

### Capture at the light-bulb moment

Hold the AI button and speak. Every capture starts as a voice recording, saved as an **Idea**, a **To-do** or a
**Note**, so the thought is down the instant it arrives, with nothing to type.

### "Hey Sticky": hands-free recording

Say **"Hey Sticky"**, wait for the sound, and speak for up to 10 seconds. FolloUp stops when you pause and
saves your words as a Note five seconds later, so you never have to touch it. Want a To-do or an Idea instead? Tap it
before the five seconds are up.

The Sticky recognizes the phrase by itself: it needs no internet to listen, and nothing it hears leaves the Sticky
unless it is saved as a recording. It listens while it is awake and unlocked with an SD card in. Plugged in, it stays
awake; on battery it sleeps, and stops listening, after three minutes untouched. You can switch off Wake word, or the
Mic altogether, in Settings.

### Transcripts and summaries by Gemini

Once a recording is saved, Gemini transcribes it and sums up your day: a rambling voice memo becomes readable text,
and a day of recordings becomes a summary you can scan at a glance. FolloUp needs a Gemini API key from
[Google AI Studio](https://aistudio.google.com/). The free tier is enough to start, within Gemini's free-tier limits;
a paid account lifts them.

### Everything on your SD card

Recordings, transcripts and summaries are stored on the Sticky's microSD card. Your thoughts stay with you, on your
own storage. Home opens in seconds, even with hundreds of recordings, because the Sticky keeps your lists in its own
flash and opens a recording only when you do. Moving to a card that already holds recordings? Scan files in Settings
brings them in. When the lists grow long, Archive recordings moves the older ones to an archive folder on the card,
keeping the newest 100 and every open to-do and follow-up in view.

### Vibe-check your ideas

Not every idea ages well. Go through them one at a time and decide which are still a vibe worth keeping, and trash the
rest so you can move on with a clear head.

### Follow up on to-dos and notes

Mark a to-do or a note as a follow-up to keep it on your radar. Your Follow-ups list keeps you on track and focused
on what needs doing next.

### Your follow-ups as stickies

Pin your follow-ups to the e-paper screen as sticky notes. The screen stays on at almost no power, so they stay in
front of you as a constant, gentle reminder.

### Set up from your phone

The Sticky opens its own Wi-Fi network with the FolloUp setup page: join your Wi-Fi, add your Gemini key and set the
time from any phone or computer. The first time you turn it on, Welcome walks you through the buttons and the basics.

## Typical uses

FolloUp fits the moments you want to capture, plan or revisit without a screen asking for more.

| Use | What FolloUp does |
| --- | --- |
| Idea | Capture a spark by voice and revisit it later with a vibe check |
| To-do | Record a task by voice and follow up until it's done |
| Note | Keep a quick thought or reminder, transcribed and summarized |
| Follow-up | Flag what matters so it stays top of mind |
| Stickies | Keep your active follow-ups on the e-paper as always-on reminders |
| Summaries | Let Gemini condense your recordings into a glanceable summary |

## The reTerminal Sticky

FolloUp runs on [Seeed Studio's reTerminal Sticky](https://www.seeedstudio.com/sticky/), V1.0 or V2.0, from one firmware image. The board is an ESP32-S3R8
with 8 MB of PSRAM and 32 MB of flash, a 3.97-inch 800 × 480 e-paper panel held in portrait, touch, three buttons (up,
down and OK), a buzzer, a microphone, a microSD slot, motion and environment sensors, a fuel gauge and a 750 mAh
battery. The firmware is ESP-IDF 6.1.1 in C++ with LVGL 9.

| Board | Panel | USB-C |
| --- | --- | --- |
| V1.0 | SSD1677, glossy panel | A WCH CH343P USB-serial chip, `/dev/cu.wchusbserial*` on a Mac |
| V2.0 | SSD2677, matte panel | The same |

The firmware reads which panel it has at boot. The glossy or matte screen is the quickest way to tell the two boards
apart by eye.

<p align="center">
  <img src="docs/images/sticky_appearance.png" width="420" alt="Seeed Studio's diagram of the reTerminal Sticky: the AI Voice, Page Up and Page Down buttons on the right side, the SD card slot on the left, and on the bottom edge from left to right the reset pinhole (1), the microphone (2), the lanyard hole (3), the charging LED (4) and the USB-C port (5); on the back, four magnets and a metal ring">
</p>

The reset pinhole is (1) on the bottom edge, at the far left beside the microphone; press it with a pin to restart the
reTerminal Sticky. On the right side, Seeed's AI Voice button is FolloUp's OK, and the two below it are its up and down.
UP and DOWN move the ring, OK presses what it is on, and holding the AI button records. Diagram: Seeed Studio.

## Flash from the browser

The easiest way: open FolloUp in Seeed Studio's
[Sticky Playground](https://www.seeedstudio.com/sticky/playground/firmware/), plug your reTerminal Sticky into your
computer with a USB-C cable, and flash it from the page in Chrome or Edge. Nothing to install or build. Each install from
there asks for your Wi-Fi, Gemini key and language again; your recordings stay on the microSD card. To update and keep
those settings, use the files below.

Or flash it yourself, with no tools to install either: Espressif's [esptool-js](https://espressif.github.io/esptool-js/) flashes FolloUp to the
reTerminal Sticky from the browser with the files in `dist/` — each release's shipping build. The reset pinhole that starts the device after a flash
is on its bottom edge ([where it is](docs/images/sticky_appearance.png)). How it works:
[APP_ARCHITECTURE §8](docs/APP_ARCHITECTURE.md#8-browser-flashing).

[//]: # (launchpad-dist: written by make_dist.py from dist/manifest.json, not edited by hand, to the end mark)

Version 1.0.0 (8a5513a), in Chrome or Edge on a desktop computer. Checksums:
[dist/manifest.json](dist/manifest.json).

Open [esptool-js](https://espressif.github.io/esptool-js/), click **Connect** and pick "USB Single Serial". Add these three files at
their addresses, the first row changed from `0x1000` to `0x0`. Leave Flash Mode, Frequency and Size at
**keep** and **Erase all** unticked, and click
**Program**. Nothing is erased, so the reTerminal Sticky keeps what it holds in NVS. The app goes
at **`0x10000`**, never `0x1000`. When the log stops at "Hard resetting via RTS pin...", click
**Disconnect** and unplug and replug the reTerminal Sticky to start it —
[the steps](dist/README.md#flash-with-esptool-js).

| Flash Address | File | Download | Size |
| --- | --- | --- | --- |
| `0x0` | [dist/sticky/bootloader.bin](dist/sticky/bootloader.bin) | [raw](https://raw.githubusercontent.com/alxv2016/alxvlabs-folloup/main/dist/sticky/bootloader.bin) | 22,096 B |
| `0x8000` | [dist/sticky/partition-table.bin](dist/sticky/partition-table.bin) | [raw](https://raw.githubusercontent.com/alxv2016/alxvlabs-folloup/main/dist/sticky/partition-table.bin) | 3,072 B |
| `0x10000` | [dist/sticky/folloup.bin](dist/sticky/folloup.bin) | [raw](https://raw.githubusercontent.com/alxv2016/alxvlabs-folloup/main/dist/sticky/folloup.bin) | 5,781,088 B |

[//]: # (launchpad-dist: end)

## Build

Build the firmware with ESP-IDF 6.1.1, installed with Espressif's
[EIM](https://docs.espressif.com/projects/idf-im-ui/en/latest/), and flash it with the bench scripts.

From the repo root:

```sh
. ~/.espressif/tools/activate_idf_v6.1.1.sh   # once per terminal
idf.py build
python3 tests/bench/flash.py                   # writes the build in build/, as idf.py flash does
python3 tests/bench/boot_check.py              # resets and reads the boot log: exit 0 is a clean boot, naming the panel
```

The bench scripts find the reTerminal Sticky by its USB ID and borrow the port from the agent deck's bridge for their
run, if it is running. Never stop the bridge.

## Try the screens without a reTerminal Sticky

The host tests check the firmware's rules on your computer, some of them with LVGL's real renderer and input.

```sh
bash tests/host/run.sh                # every test
bash tests/host/run.sh swipe          # the tests whose name holds the word
```

## Test on the reTerminal Sticky

The firmware keeps a small serial console for the bench. Type a word into a monitor, or send one with
`python3 tests/bench/console_word.py <word>`.

| Word | Does |
| --- | --- |
| `shot` | Sends a screenshot of the reTerminal Sticky's screen (read it with the script below) |
| `key up\|down\|ok\|hold [n]` | Presses a button `n` times through the real input path |
| `sound [name\|band]` | Lists or plays the buzzer's sounds |
| `sleep [now\|chip]` | Says where the auto-sleep countdown is; `now` puts the panel to sleep, `chip` the chip too |
| `clock` | Says whether the clock is set, where its time came from and the zone |
| `welcome [unset]` | Prints the first-run flag; `unset` makes the next boot a first run |
| `wifi`, `gemini [check]` | Say how Wi-Fi and Gemini stand; `check` asks Google about the stored key |
| `mic` | Prints the microphone's status |
| `route <screen>\|back\|home` | Opens a screen, or goes back or home, with no key presses |
| `heap [mark]`, `stacks` | Print free memory and each task's stack room, for the stress test |
| `help` | Lists them |

A bench build adds the hardware test, with its own screens and the words `bench`, `anim`, `pages`, `stop` and `speed`. It adds
`gemini key <key>`, `gemini forget` and `wifi ap on|off` too, `page`, which makes the setup page's time writes with
no phone, and `index`, whose words are:

- `index forget` sets the archive's index aside, as a wake does.
- `index count` says what Archive would move.
- `index scan` times one listing of the card's folders, and finding the first and last file in each.
- `index scan files` reads every recording on the card again, and `index scan stop` stops it.
- `index archive` and `index restore` move your recordings to the card's archive folder and back.

The shipped firmware holds none of it. Build it with
`idf.py -B build-bench -DSDKCONFIG=build-bench/sdkconfig -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.bench" build` and flash it with `python3 tests/bench/flash.py --build-dir build-bench`.

```sh
python3 tests/bench/screenshot.py -o shot.png   # the reTerminal Sticky's screen as a 480 × 800 portrait PNG
```

## Layout

The firmware is in `main/` and `components/`, and the knowledge in `docs/`.

| Path | Contents |
| --- | --- |
| [main/](main/) | The entry point, `app_features.def`, the features built in (`folloup`, `bench_console`), and `bench_features.def`, the bench build's (`hw_test`) |
| [components/](components/) | The firmware: `app_shell`, `app_hooks` and `router` (the app's structure), `board`, `board_config` and the display drivers (`epaper`, `ssd1677`, `ssd2677`), `devices`, `lvgl_display`, `ui` and `widgets` (the design system's kit), `design_tokens`, `folloup` (FolloUp's own screens), `bench_console` (the serial console), `hw_test` (the hardware test, in the bench build only), and Seeed's `gt911`, `bq27220`, `pcf8563` and `debug_logging` |
| [tests/host/](tests/host/) | The host tests: the kit's rules and screens on your computer |
| [tests/bench/](tests/bench/) | The reTerminal Sticky scripts: `flash.py`, `boot_check.py`, `console_word.py`, `screenshot.py`, `boardport.py` (the port) |
| [docs/](docs/) | The hardware, the e-paper refresh, the design tokens, the app's architecture, the UI kit's plan |
| [DESIGN.md](DESIGN.md) | The design system |
| [STICKY_assets/](STICKY_assets/) | Seeed's files for the reTerminal Sticky: the schematic and the block diagram |

## Documentation

Each doc below owns one topic of how FolloUp is built; read the one that matches your question.

| Doc | What it holds |
| --- | --- |
| [DESIGN](DESIGN.md) | FolloUp's design system for e-paper: brand, principles and every token — colour, type, layout, motion, voice, components, focus and input |
| [APP_ARCHITECTURE](docs/APP_ARCHITECTURE.md) | How the firmware is put together: the parts, the layering rules, boot order, the features, versions, browser flashing |
| [STICKY_HARDWARE_SPECS](docs/STICKY_HARDWARE_SPECS.md) | The reTerminal Sticky as the firmware sees it: the ESP32-S3R8, the e-paper panel, every pin, the buses and devices, power, sleep and wake, traps |
| [STICKY_EPAPER_WAVEFORMS](docs/STICKY_EPAPER_WAVEFORMS.md) | How the e-paper is refreshed on V1.0 (SSD1677) and V2.0 (SSD2677): the waveforms, the speed presets, the refresh policy (what counts, what draws full, what waits), their measured times, the panel's safety rules |
| [FOLLOUP_UI_PORT](docs/FOLLOUP_UI_PORT.md) | FolloUp's own screens on the kit: the port order, each screen's status, how Home is built, the model the screens read, what is temporary |

## License

GPL-3.0 — see [LICENSE](LICENSE).
