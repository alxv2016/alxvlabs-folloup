# App Architecture

How the firmware is put together: `main` composes the app, `app_shell` sequences it, features plug in through
`app_hooks`, and `board` brings the hardware up from the hardware spec ([STICKY_HARDWARE_SPECS](STICKY_HARDWARE_SPECS.md)). People read it to know where
new code goes; coding agents read it before they add a feature, a driver or a dependency. Source of truth: the code
in `main/` and `components/`; this doc says why it is shaped so.

**Stability.** Code comments cite this doc's `§n`. Do not renumber; add new material under the next free number.

| Tag | Meaning |
| --- | --- |
| `[P]` | The person's decision, with its date and their words |
| `[MEAS]` | Measured on a Sticky or by `idf.py size`, with the date, the board and the build given beside it |
| `[HOST]` | Read from the host build's frames or tests |
| `[D]` | Worked out from another figure or a file here, not measured |
| `[?]` | Not yet measured or seen; an open item says what would settle it |

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [The shape](#1-the-shape) | The parts, and which may depend on which |
| 2 | [Rules](#2-rules) | Where code goes, and what never goes where |
| 3 | [Boot order](#3-boot-order) | What `app_shell::Run()` does, phase by phase |
| 4 | [Adding a feature](#4-adding-a-feature) | The steps, and what the line in `app_features.def` does |
| 5 | [Dependencies and versions](#5-dependencies-and-versions) | ESP-IDF, the managed components, the lock file |
| 6 | [Decisions](#6-decisions) | Why the shell is a component, why a feature is one line |
| 7 | [Screens, routes and focus](#7-screens-routes-and-focus) | The screen stack, a screen's lifecycle, routes, who may call the router |
| 8 | [Browser flashing](#8-browser-flashing) | `dist/`, esptool-js and ESP Launchpad, the three parts at their offsets, the one merged file and who it is for, what NVS keeps, which way erases, the public repo |
| 9 | [The Sticky Playground](#9-the-sticky-playground) | ALXV Labs' FolloUp entry in Seeed's Sticky Playground, what the website's form is given, one version once, the device test before each submission |
| 10 | [The setup page](#10-the-setup-page) | `web/portal`, its build and size budget, `embed.py` into `components/web_portal/www`, Byte 90's web look outside DESIGN.md, the server's shape, the page's language |
| 11 | [Memory placement](#11-memory-placement) | PSRAM wherever it works, the three things kept internal, each task's stack and why, the settings, how internal RAM is measured |
| 12 | [Recordings at scale](#12-recordings-at-scale) | What a full card costs — the index kept in the flash, one quick check of the card, a card not seen before, a list's rows built near the page shown, Archive and Scan files by hand — and the stress walks' measurements on a V1.0 and a V2.0 |
| 13 | [Language](#13-language) | English and Simplified Chinese from one table, how to add a word, what the build makes, LVGL's translation module, the setting and a change, what stays English |

---

## 1. The shape

**`main` composes, `app_shell` sequences, features register with `app_hooks`, and every arrow points at the hooks or
down at the board — never at a feature.**

| Part | Holds | May depend on |
| --- | --- | --- |
| `main/` | `app_main`: the event loop, NVS, then `app_shell::Install()`, each feature's `Install()`, `app_shell::Run()` | `app_shell`, the features listed in `app_features.def` and `bench_features.def` |
| `main/app_features.def` | One `FEATURE(<component>)` line per feature — its whole wiring | — |
| `main/bench_features.def` | The same lines for the bench build's features: `FEATURE(hw_test)`. Every build compiles them; `main.cpp` installs them only while `CONFIG_FOLLOUP_BENCH_FEATURES` is on (§4) | — |
| `components/hw_test` | The hardware test, a bench feature kept as the reference the `sticky-hardware` skill and the bench reach for: the route `hw` and a screen for each part of the board (display, grays, type scale, benchmark, touch, buttons, sensors, clock, welcome, power, storage, microphone, about, reminders), the console words `bench`, `anim`, `pages`, `stop` and `speed`, and `clock_rules.h`. In the bench build only | `app_hooks`, `board`, `devices`, `design_tokens`, `lvgl_display`, `router`, `ui`, `widgets`, `storage_service`, LVGL, ESP-IDF's `esp_app_format`, `esp_hw_support`, `esp_timer`, `esp_psram`, `spi_flash`, `freertos`, `log` |
| `components/app_shell` | Startup order, what stops the boot, the devices and the glass, the home screen as the router's root — a styled glass the features build into: it builds no status bar or footer of its own | `app_hooks`, `board`, `devices`, `language`, `lvgl_display`, `router`, `ui` |
| `components/app_hooks` | The registry: boot steps by phase, what features add to home (`OnHomeBuilt`) and what they do each time home is entered (`OnHomeEntered`), and the bench words a feature adds to the serial console (`OnConsoleWord`); sealed before the first read | Nothing of the app's |
| `components/board_config` | Every pin and size, from STICKY_HARDWARE_SPECS | Nothing of the app's |
| `components/board` | The bring-up: the power latch, the buses, the panel on either controller, charging, sleep and power-off, in the spec's order | `board_config`, `epaper`, `ssd1677`, `ssd2677` |
| `components/epaper` | The glass as both controllers present it: the `Panel` interface and the SPI bus they share | ESP-IDF's drivers |
| `components/ssd1677`, `components/ssd2677` | Each display controller's driver, in Seeed's command sequences — the refreshes are [STICKY_EPAPER_WAVEFORMS](STICKY_EPAPER_WAVEFORMS.md) | `epaper` |
| `components/devices` | The SHT40, IMU, fuel gauge, RTC (read with `ReadClock`, set with `SetClock`), buzzer, microphone and card, read as Seeed's demos do; the buzzer's note player, a task of its own that alone drives the LEDC channel, playing DESIGN.md's nine sound words by `sound::Word` (`sounds.h`) or a table in `sound_rules.h`'s format; the microphone's listener (`StartListening`, `ReadLevel`, `StopListening`) reads levels through `microphone_service`, which owns the channel and `PDM_EN` (STICKY_HARDWARE_SPECS §4.2) | `board`, `board_config`, `bq27220`, `pcf8563`, `microphone_service`, `design_tokens` — the sounds' note type is the tokens' |
| `components/lvgl_display` | LVGL on the glass: the display, its refresh policy and the SSD1677's scans, touch and the buttons; the press's tick and a widget's sound cue (`PlayCue`), each through a function the shell sets, so no widget reaches the buzzer; a hold on input that drops every press but those on the one control a screen may name, Scan files' Stop (`HoldInput`), and work run once the next frame is whole on the glass (`AfterNextFrame`), for a long hold of the shared bus; LVGL's allocator, PSRAM first (`lv_mem_psram.cpp`, §7) | `board`, `board_config`, `design_tokens`, `epaper`, `gt911`, LVGL |
| `components/ui` | DESIGN.md's look in LVGL — the theme: the fonts, the styles, the focus ring, and the regions and text: the title bar, labels and dividers | `lvgl_display`, `design_tokens`, LVGL |
| `components/widgets` | DESIGN.md's kit as LVGL objects, one header and source per widget under `include/widgets/` and `src/`, built from `ui`'s theme as the agent deck's widgets are from its theme (`widgets/include/widgets/widgets.h` says what the deck is), with the deck's three status marks, the choice card's check and the earlier firmware's FolloUp wordmark and Welcome illustrations (`widgets/art.h`), at one bit under `marks/` — no new component and no new arrow, since the art is compiled into `widgets` like the marks: `MakeX(parent, …)` for a styled widget, `X MakeX(…)` with `SetX` / `UpdateX` for a composite; the select sheet, the dialog and the keyboard open as overlays on the router's stack (§7) | `ui`, `design_tokens`, `language`, `lvgl_display`, `router`, LVGL, ESP-IDF's `mbedtls` |
| `components/language` | Every word FolloUp shows, in each language, and the one setting that says which (§13). A shared component that names no feature | LVGL, ESP-IDF's `nvs_flash` and `log` |
| `components/router` | The screen stack, the overlay stack and the routes: each screen's root and each screen's and overlay's focus group, a screen's lifecycle, Push, Pop and GoTo by object or by id, with no transitions (§7) | `lvgl_display`, `design_tokens`, LVGL, ESP-IDF's `esp_common`, `heap` and `log` |
| `components/design_tokens` | DESIGN.md's tokens as one header ([DESIGN_BRIEF §15](../.agents/skills/design-system/references/brief.md#15-tokens-in-code)) | — |
| `components/gt911`, `bq27220`, `pcf8563`, `debug_logging` | Seeed's drivers for the touch controller, the fuel gauge and the clock, as Seeed ships them under their MIT licence (`LICENSE` beside each) | ESP-IDF's drivers |
| `components/storage_service` | The earlier firmware's storage service, ported with its logic kept (FOLLOUP_UI_PORT §19): the card mounted before the panel and kept mounted, every operation with the shared bus held, Format SD on a worker of its own. A shared component that names no feature | `board`, `board_config`, ESP-IDF's `esp_driver_gpio`, `esp_driver_sdspi`, `sdmmc`, `fatfs`, `esp_timer` and `log` |
| `components/recording_archive_service` | The earlier firmware's archive of recordings on the card, ported with its logic kept (FOLLOUP_UI_PORT §19), with a copy of its index for each of eight cards in the flash's `idxcache` partition (§12). A shared component that names no feature | `storage_service`, `recording_service` (public: its clip type is in the archive's header), `espressif/cjson`, ESP-IDF's `esp_timer`, `esp_partition`, `esp_rom`, `heap`, `log` and `freertos` |
| `components/recording_service` | The earlier firmware's recording service, ported with its names kept (FOLLOUP_UI_PORT §19): the recorded clip (slice 1) and the microphone's capture (slice 3), a task that fills a clip through `microphone_service` until Finish or the 10 s cap. A shared component that names no feature | ESP-IDF's `heap` (public: the clip's allocator); `microphone_service`, `board_config`, ESP-IDF's `log` and `freertos` |
| `components/recording_session_service` | The earlier firmware's recording session, ported with its names kept (FOLLOUP_UI_PORT §19, slices 3 and 5): the press, long press and release over the capture, the clip's check, the tag that saves it to the archive, the transcription that follows when Gemini is ready, a recording on the card transcribed again, and the transcript written beside it. A shared component that names no feature | `recording_service`, `recording_archive_service` and `transcription_service` (public: their types are in the session's header); `storage_service`, `gemini_service`, ESP-IDF's `log` |
| `components/microphone_service` | The earlier firmware's microphone service, ported with its names kept (FOLLOUP_UI_PORT §19, slice 3): Init, Enable, Disable and ReadSamples over `pdm_mic`, the level of a read and its swing about its mean (`SwingAboutMean`, `LastInputSwing`), and the microphone's one owner — `devices`' listener, the capture and the wake word's listener all go through it, one claim at a time (STICKY_HARDWARE_SPECS §4.2; FOLLOUP_UI_PORT §20). A shared component that names no feature | `pdm_mic`, `board_config`, ESP-IDF's `log` |
| `components/pdm_mic` | The earlier firmware's PDM microphone driver, ported with its names kept (FOLLOUP_UI_PORT §19, slice 3): the I2S PDM RX channel and `PDM_EN`'s level, set and never configured. Reached through `microphone_service` alone. A shared component that names no feature | ESP-IDF's `esp_driver_gpio` and `esp_driver_i2s` |
| `components/wake_word` | "Hey Sticky": a microWakeWord model run with TensorFlow Lite Micro on the micro frontend's features, and its listener, a task on core 1 that takes `microphone_service`'s one claim and lets it go before it reports the phrase; the model, open source under the repo's GPL-3.0 (`LICENSE`), is `model/`'s and built into every image. A shared component that names no feature: `folloup` decides when it listens (FOLLOUP_UI_PORT §20); a feature may require it | `microphone_service`, `board_config`, `espressif/esp-tflite-micro`, `esphome/esp-micro-speech-features`, ESP-IDF's `esp_timer`, `freertos`, `heap` and `log` |
| `components/timezone_service` | The earlier firmware's time service, ported with its names kept (FOLLOUP_UI_PORT §19, slice 2): the zone NVS keeps is applied, the RTC read at boot sets the system clock, and a date and time saved on Time or the setup page is written to both. Each Wi-Fi join, unless a time set by hand overrides the network, and Time's Sync ask the network by SNTP on a `time_sync` task that ends with the sync (slice 4). A shared component that names no feature | `devices`, ESP-IDF's `esp_netif`, `esp_timer`, `log` and `nvs_flash` |
| `components/wifi_service` | The earlier firmware's Wi-Fi service, its station side ported with its names kept (FOLLOUP_UI_PORT §19, slice 4): the scan, a join the person starts, the saved network in NVS and its rejoin at boot, Disconnect, the radio's toggle, and the reconnect loop for a saved network that drops; and Byte 90's access point beside the station, WPA2 with a password made per board and kept in NVS, switched on and off live from Settings' toggle (FOLLOUP_UI_PORT §19, The access point). One worker task does the radio's work in order and a second hands each change to one handler. `ReadStationMac` gives the station MAC from the eFuse (`esp_read_mac`), and answers before `Init`. A shared component that names no feature | ESP-IDF's `esp_wifi` (public: the scan's auth mode); `esp_event`, `esp_hw_support` (the MAC), `esp_netif`, `esp_timer`, `nvs_flash`, `mbedtls`, `log` |
| `components/gemini_service` | The earlier firmware's Gemini service, ported with its names kept (FOLLOUP_UI_PORT §19, slice 5): the person's API key in NVS, taken as any 1 to 128 printable characters and judged by Google alone, and its check with Google — a GET of the model with the key in its header, on a `gemini_auth` task — at each Wi-Fi join. Gemini is ready while Google accepts the key. `Transcribe` is the earlier firmware's three requests for one recording: a resumable upload's start, the WAV streamed, and `generateContent` on the file. `GenerateText` and `CountTokens` are its text requests, the summaries'. A shared component that names no feature | `recording_service` (the clip it streams); ESP-IDF's `esp_http_client`, `esp_timer`, `mbedtls` (the certificate bundle), `nvs_flash`, `log`, `freertos`; cJSON from the registry |
| `components/transcription_service` | The earlier firmware's transcription service, ported with its names kept (FOLLOUP_UI_PORT §19, slice 5): one request at a time on a `transcription` task, `gemini_service::Transcribe` for the clip, and the outcome told with no lock held. A shared component that names no feature | `recording_service` (public: the clip is in its header); `gemini_service`, ESP-IDF's `log`, `freertos` |
| `components/summary_service` | The earlier firmware's summary service, ported with its names kept (FOLLOUP_UI_PORT §19, slice 5): the notes' and the to-dos' summaries of the last three days' transcripts, one request at a time on a `summary` task through `gemini_service`, each kept on the card in `summaries/`, and the outcome told with no lock held. A shared component that names no feature | `recording_archive_service` (public: `CountSources` takes its entries); `gemini_service`, `language` (the summary's language, §13), `storage_service`, ESP-IDF's `log`, `freertos`; cJSON from the registry |
| `components/web_portal` | The setup page's server, Byte 90's trimmed to Wi-Fi, the Gemini key and the time, with the language added (§10): while the access point is up, an HTTP server on port 80 bound to its interface, serving the page embedded in `www/`, `GET /api/state`, Wi-Fi's four writes, the key's save and delete, the time's zone and clock and the language's write, and a captive DNS on its address. Its tasks are the server's `httpd`, the DNS's `portal_dns` and a save's `portal_save`, and no watcher: `folloup`'s live Wi-Fi calls `Start` and `Stop` from the Wi-Fi service's events, and a 2 s `esp_timer` retries a half that failed to start (FOLLOUP_UI_PORT §19, The setup page's server). A bench build adds `BenchTimeWrite`, the time's write past the HTTP hop (§10). A shared component that names no feature | `wifi_service`, `gemini_service` (whether a key is saved), `timezone_service` (the clock and the zone, read and set), `language` (read for the state, kept by the page's write); ESP-IDF's `esp_http_server`, `esp_netif`, `lwip`, `freertos`, `heap`, `log`, `esp_timer`; cJSON from the registry |
| `components/folloup` | The feature that holds FolloUp's own screens: Home and, as each is ported, the screens its rows and footer open, over the ported logic's live data, on the device and in the host tests alike, through the model's `SetLive...` tables (FOLLOUP_UI_PORT §4), slice by slice ([FOLLOUP_UI_PORT](FOLLOUP_UI_PORT.md) §19). One component, so the footer's table and the model are shared inside it, never across features | `app_hooks`, `router`, `widgets`, `ui`, `design_tokens`, `language`, `lvgl_display`, `devices`, `storage_service`, `recording_archive_service`, `recording_service`, `recording_session_service`, `microphone_service`, `timezone_service`, `wifi_service`, `gemini_service`, `transcription_service`, `summary_service`, `web_portal` (started and stopped with the access point, and told of each page write but a scan), `board` (USB plugged in, for the bar's bolt), `mbedtls`, `nvs_flash` (Welcome's first-run flag, Mic and Wake word), `wake_word` ("Hey Sticky", FOLLOUP_UI_PORT §20) |
| `components/bench_console` | The feature that owns the serial console on UART0 and its own words, `key`, `sound`, `shot`, `help`, `heap [mark]` and `stacks` (§11, Measuring); every other word is one a feature adds through `OnConsoleWord`. No screen and no route | `app_hooks`, `board`, `devices`, `lvgl_display`, ESP-IDF's `esp_driver_uart`, `esp_system`, `esp_hw_support`, `heap`, `mbedtls`, `freertos`, `log` |
| `components/<feature>` | One feature: its `Install()` and what it registers — `folloup`, FolloUp's screens, each a route on the router's stack | `app_hooks`, `board`, `board_config`, shared components — `router` among them |

`MINIMAL_BUILD` is on: a component is built only when something requires it, so a feature that is not listed is not
built.

## 2. Rules

**Each part keeps to its job; `verify.py run` (or the `esp-idf-app` skill's check) fails the layering rules
E1–E5.**

### Do

1. **Register, never act, in `Install()`** — boot steps and home builders with `app_hooks`; no hardware, no tasks,
   nothing drawn.
2. **Bring hardware up in `board`**, in the spec's order, and return the first error so the shell stops the boot. The
   board brings the shared bus and the card's rail up; a shared service may then mount the card in a feature's
   `kBoardUp` step, before the panel, as STICKY_HARDWARE_SPECS §7 orders (FOLLOUP_UI_PORT §19).
3. **Take every pin and size from `board_config.h`**, and change the spec before the header.
4. **Start a feature's tasks and services in a `kReady` boot step**, when the board and the shell are up.

### Never

- **Name a feature in `app_shell` or `app_hooks`** — not in their sources, not in their `CMakeLists.txt` (E1, E2).
- **Require a component from `main` other than `app_shell`, ESP-IDF's own and the listed features** (E3).
- **Include a feature's header from outside the feature** — features meet only through `app_hooks` (E4).
- **List a feature that is not a component** (E5).
- **Put driver logic, protocol handling or a feature's loop in the shell.**

## 3. Boot order

**`app_shell::Run()` seals the hooks, then runs each phase's steps in registration order — the core's first.**

1. `app_hooks::Seal()` — a registration after this is logged and ignored.
2. `board::Init()` — the power latch, a test of the free PSRAM, the shared SPI bus, both I2C buses, the charger and the
   buttons. A failed test lets the latch go and aborts; ESP-IDF's own test is off (STICKY_HARDWARE_SPECS §7.1). Then
   come the `kBoardUp` steps, the core's `devices::Init()` first. FolloUp's step mounts the card
   here, before the panel, as STICKY_HARDWARE_SPECS §7 orders (FOLLOUP_UI_PORT §19). It then takes the
   archive's index from the flash and checks the card against it, one listing of its folders (§12, The check of the
   card).
3. `board::InitDisplay()` with the SHT40's temperature for the SSD2677's waveform — `lvgl_display` reads it again
   about once a minute while the glass is idle, through the source the shell gives it; the board reads the controller's
   ID and creates the `ssd1677` or `ssd2677` driver. Then `lvgl_display::Start()` — LVGL's task, the display, touch
   and the buttons — then, under the same LVGL lock, `language::Init()` first (§13), then `ui::Start()`,
   `router::Init()` and home as the router's root: the shell styles the glass
   and each feature's `OnHomeBuilt` builder fills it — FolloUp's status bar, content and footer — then the root is entered,
   which runs each feature's `OnHomeEntered` steps (a new greeting, or a screen pushed over Home, so a first run's first frame is not Home), drawn as a full refresh (§7). A display that does not come up
   stops the boot.
4. The `kReady` steps — features start their services and tasks.
5. The `kLate` steps — the core logs the firmware's name, version and ESP-IDF version.

After steps 2, 3, 4 and 5 the shell logs internal RAM's free, largest block and least, and PSRAM's free, then the
main task's stack never used (§11, Measuring).

## 4. Adding a feature

**A feature is a component with an `Install()` in its own namespace, and one line in `main/app_features.def`; the
`esp-idf-app` skill holds the steps.**

- **`components/folloup` is the shape to copy for a feature with screens, and `components/bench_console` for one with none**. Each has a `CMakeLists.txt` that
  requires only what the feature uses, and a `<name>.cpp` whose `<name>::Install()` registers with `app_hooks`. The `folloup` feature registers its routes, home's
  content through `OnHomeBuilt` and `OnHomeEntered` and bench words through `OnConsoleWord`; the `bench_console` feature starts the console that runs every word
  and logs `bench_console: started by: <cause>` at boot. The `folloup` feature holds one `.cpp` a screen (`home.cpp`, `followups.cpp`, `notes.cpp`, `todos.cpp`, `details.cpp`, `summary.cpp`, `vibe.cpp`, `settings.cpp`, `wifi.cpp`, `time_page.cpp`, `welcome.cpp`), the Sticky
  overlay (`sticky.cpp`), the footer's one table (`footer.cpp`) and the model (`model.cpp`). The parts two screens share are one copy each:
  - the card, the Sticky's and Vibe check's (`card.cpp`), and the text view's lane room that Summary and Details share with them (`card.h`);
  - the empty block, page stack, title spot and card surface: the kit's `widgets/layout.h`;
  - the request button, Summary's and Vibe check's (`request_button.cpp`);
  - the timeline page, Follow-ups', Notes' and To-dos', with Notes' and To-dos' one screen skeleton (`timeline_page.cpp`), and what each list does when `enter` runs again after Details pops (`ReturnedTo`, `FocusedRow`): it applies its rows to the model, so a pop needs no router hook of its own (§7);
  - the toast helper, Vibe check's, Notes', To-dos' and Details', with their transcription news (`news.cpp`).
- **A screen is a route on the router's stack** (§7), built into the root the router makes, styled by `ui::StyleScreen`. The root takes `ui`'s `NewTitleBar` (the keyboard's, white over a hairline) or the kit's `MakeStatusBar` (FolloUp's, the device's state on
  `chrome`). It holds the kit's `widgets` controls, the list row `widgets::MakeListRow` among them. Its
  values come from `design_tokens.h`, never a literal
  (DESIGN_BRIEF §15). Its routes are registered in a `kBoardUp` boot step (§3, §7).
- **No header unless another component needs one** — and never another feature, which would break E4.
- **A bench feature is a line in `main/bench_features.def`, not `app_features.def`; the shipped image holds none of its code.**
  - **The option**: `CONFIG_FOLLOUP_BENCH_FEATURES` (`main/Kconfig.projbuild`) defaults to n and is on in `sdkconfig.bench`, built in `build-bench/`
    (the command is in that file's header). `main.cpp` includes `bench_features.def` and calls each `Install()` only while it is on, after the app's features.
  - **The requirement is unconditional**: `main/CMakeLists.txt` makes every line of both files a requirement of `main` in every build, because ESP-IDF's
    early pass that reads the component requirements reads no configuration, so `CONFIG_` cannot gate it. The bench features therefore always compile, and
    a break in one fails every build.
  - **The linker drops it from the shipped image**: with the option off nothing references the feature, so none of its symbols is linked. The shipping
    image is 480 bytes larger than without the requirement, from link-order layout alone `[MEAS]` (2026-12-23:
    `build/folloup.bin` 1990960 bytes against 1990480 from the same tree built with `app_features.def` alone, the
    difference spread a few bytes each way over about 50 archives by `esp_idf_size --archives`); `nm` finds no
    `hw_test` symbol in it. It is now 1,980,320 bytes `[MEAS]` (2026-12-23).
  - **`verify.py run` builds the bench build every run** (the `bench-build` check), so a change elsewhere cannot silently break it.
  - **Flash it** with `tests/bench/flash.py --build-dir build-bench`; the refresh benchmark runs on `python3 tests/bench/console_word.py --listen 120 bench`.
- **The line is the whole wiring**: `FEATURE(<name>)` makes the component a requirement of `main` and calls its
  `Install()`; deleting the line removes the feature and, under `MINIMAL_BUILD`, everything only it required (§1).

### Bench words in a shipped feature

**A bench word a shipped image must not hold sits behind a switch of its own in `components/folloup/Kconfig`, which
defaults to n and is on in `sdkconfig.bench`; its code is compiled only under it.** Such a word takes a secret, drives
the access point past the person's switch, makes the setup page's time writes, through its route's own work, with
no phone, or asks for a check of the card with no sleep. The `folloup` feature's other console words (`route`, `wake`, `mic`, `clock`, `welcome`, `gemini`, `wifi`, `sleep`)
are in every image with no switch: `clock set` among them, which sets the clock through Time's own write, as the person's
Save does. Under the four switches below, `gemini key` and `gemini forget` are subwords of
`gemini`, `wifi ap` a subword of `wifi`, and `page` and `index` words of their own.

| Switch | Words | For |
| --- | --- | --- |
| `CONFIG_FOLLOUP_BENCH_GEMINI_KEY` | `gemini key <key>`, `gemini forget` | The Gemini key at the bench (SECRETS §7) |
| `CONFIG_FOLLOUP_BENCH_AP_WORD` | `wifi ap on\|off` | The stress walk's access point cycles |
| `CONFIG_FOLLOUP_BENCH_PAGE_WORD` | `page …` | The setup page's time writes, run on the Sticky with no phone (FOLLOUP_UI_PORT §19, The setup page's writes on the bench) |
| `CONFIG_FOLLOUP_BENCH_INDEX_WORD` | `index count\|archive\|restore\|forget\|scan` | `forget` asks for a check of the card as a wake does, with USB attached, where auto-sleep never sleeps the chip and a forced sleep needs a hand on OK; `forget told` erases from NVS which cards were told of as not seen before. `count`, `archive` and `restore` count, run and undo Archive with no Settings button; `archive` and `restore` move the person's files on the card. `scan` times one FatFS listing of the card's folders and finding each folder's first and last file by name, and changes nothing (§12) |

- **`page` reaches past `web_portal`'s HTTP hop without `web_portal` naming a feature:** its switch selects
  `CONFIG_WEB_PORTAL_BENCH_WRITE`, which has no prompt and compiles `web_portal::BenchTimeWrite` (§10).
- **The console words fit `app_hooks::kMaxConsoleWords`, 16:** a shipped image registers 8 (`route`, `wake`, `mic`,
  `clock`, `welcome`, `gemini`, `wifi`, `sleep`), and the bench build 15, with `hw_test`'s five, `page` and `index`. A word
  past the table is logged and dropped. A word is matched whole, so `page` and `hw_test`'s `pages` never meet.

## 5. Dependencies and versions

**ESP-IDF is pinned to the v6.1.1 series; managed components are resolved once and locked.**

- **ESP-IDF** — `idf: '>=6.1.1,<6.2'` in `main/idf_component.yml`. A newer release is adopted on purpose, with
  its migration notes read, never by drifting.
- **Managed components** — declared in `main/idf_component.yml`, or in a component's own `idf_component.yml` when only it
  needs one, resolved into `dependencies.lock` (committed) and downloaded into `managed_components/` (not committed).
  Change a version with `idf.py update-dependencies`. `espressif/cjson` is private to each of the four components that declare it:
  `recording_archive_service`, `gemini_service`, `summary_service` and `web_portal`. ESP-IDF 6 no longer has its own
  `json` component.
- **`espressif/esp-tflite-micro` and `esphome/esp-micro-speech-features` are `wake_word`'s** (its `idf_component.yml`), with ESP-NN
  under the first. They run every 10 ms while the wake word listens, so they build at `-O2` over the build's `-Og`; both are managed
  components, so the root `CMakeLists.txt` sets their flag (`espressif__esp-tflite-micro`, `espressif__esp-nn`,
  `esphome__esp-micro-speech-features`) and `wake_word`'s own sets its.
- **`sdkconfig.defaults`** is the source; `sdkconfig` is generated from it and not committed.
- **LVGL 9 and `espressif/esp_lvgl_port` 2** are the managed components, by major version: LVGL 9.6.0 costs the
  SSD1677's scans 1–5 ms a frame against 9.5.0, and the person keeps the newer LVGL
  ([STICKY_EPAPER_WAVEFORMS §4.2](STICKY_EPAPER_WAVEFORMS.md#42-the-v10-board-ssd1677)). The port runs LVGL's task, tick and lock
  only; the display, touch and the buttons are `lvgl_display`'s, since the port has no e-paper path.
- **Seeed's touch, gauge and clock drivers are kept as Seeed ships them** — `components/gt911`, `bq27220`, `pcf8563`
  and `debug_logging`, from Seeed's `sticky-esp-idf-peripherals` at `4b7f9a1`, with Seeed's MIT `LICENSE` beside each;
  each `CMakeLists.txt` is ours, naming ESP-IDF 6's requirements, since 6's `driver` component no longer brings
  `esp_driver_gpio` and `esp_driver_spi` with it. The display drivers are the firmware's own (`epaper`, `ssd1677`,
  `ssd2677`), written from Seeed's sequences.
- **The app image is 5,781,088 bytes in a 16,711,680-byte (0xFF0000) factory partition** `[MEAS]` (2027-01-01,
  `idf.py build`), so 65 % of it is free `[D]`.
  - The Chinese fonts' data is 3.33 MB of it
    ([TYPOGRAPHY §18](../.agents/skills/design-system/references/typography.md#18-compiled-fonts-and-glyph-ranges)).
  - The wake word and its model add about 237 KB `[MEAS]` (2026-12-26, `build/folloup.bin`).
  - The base build measured 996,400 bytes (0xF3430) `[MEAS]` (`idf.py size` and `build`, 2026-12-02): flash code 541,306 bytes and read-only data 359,276.
  - FolloUp's 26 px fonts and its art add about 35 KB (34,656 bytes against the base at `8cc0232`).
  - Internal RAM (DIRAM) is 111,504 of 341,760 bytes used, and IRAM is full at 16,384 of 16,384 `[MEAS]` (`idf.py size`, 2026-12-26): a new function that must run from IRAM does not fit without moving another out.
  - `partitions.csv` holds one factory app at `0x10000`, `0xFF0000` long so it ends at 16 MB. It holds no OTA, and
    `idxcache`, the archive's index kept in the flash, in the last 8 MB at `0x1800000` (§12, The index in the flash) —
    the person's choice of 2026-12-30, the cache given more room than an even split. Nothing that runs may sit above
    16 MB, which the quad flash does not map (STICKY_HARDWARE_SPECS §2), so the 8 MB between them is free for data
    alone. An update over the air splits the factory slot into `otadata` and two app slots of about 7.9 MB inside
    the first 16 MB (`ota_0` at `0x20000`, `ota_1` at `0x810000`, each `0x7F0000`), each with room for the app.

## 6. Decisions

- **`app_shell` is a component, not a file in `main/`.** `main/` exports no headers and can include anything in the
  build, so a shell there has no declared dependency surface. As a component, every new dependency is written into
  its `CMakeLists.txt`, and growth shows in review.
- **A feature is one line.** The same `FEATURE(<name>)` lines are read by the preprocessor (to declare and call each
  `Install()`) and by CMake (to require the component), so wiring a feature cannot drift from building it.
- **`app_hooks` tables are fixed-size.** No allocation at registration; an overflow is logged by name, and the fix
  is to raise the size beside the table.

## 7. Screens, routes and focus

**A screen is a `router::Screen` on one stack: the router makes its root and its focus group, drives its lifecycle, and loads
it with no transition — on e-paper the refresh is the motion (DESIGN → Motion).** Home is the root; a feature pushes its
screens by route id, and Back pops. Over the top screen stand its overlays — a select sheet, a dialog, the
keyboard — each with its own focus group. A screen that can get news reserves a band under its title, which the router draws
the status line into. `components/router` holds it: `router.h`, `screen.h`, `route.h` and `status_rules.h`.

### The lifecycle

A screen is entered when it becomes the top one and exited when it stops being the top one, and each call below drives that.

| Call | What the router does |
| --- | --- |
| `Init()` | Once, after `lvgl_display::Start` has the display and the buttons up: the router's read hooks see every key and touch read (`SetKeyReadHook`, `SetTouchReadHook`). Holding OK is not the router's: it never goes back |
| `SetRoot(screen)` | Once: home, built, loaded and entered — the stack's bottom, never popped |
| `Push(screen)` | Builds the new screen (`OnCreate`), then the top one gets `OnExit`, then the new one is loaded and gets `OnEnter`; the screen under it keeps its objects and its focus |
| `Pop()` | The top gets `OnExit`, the one under it is loaded, its group bound, and gets `OnEnter`; the popped root, group and `Screen` are deleted from an `lv_async_call`, after the event that popped them |
| `PopToRoot()` | Home, in one step; only the top screen gets `OnExit` — the rest had theirs when they were covered |
| `GoTo(screen)` | Replaces every screen above home — the footer's tiles, through `GoToRoute`; with nothing above home it is a `Push` |
| `Rebuild()` | Builds every screen on the stack again in place, for a change that reaches all of them, the language (§13). Each keeps its `Screen` and depth, and focus stays on the control at the same place in the walk, ringed only if it was. The overlays are dismissed, and the top screen gets `OnExit` before and `OnEnter` after. `ESP_ERR_INVALID_STATE` before `SetRoot`; `ESP_ERR_NO_MEM`, with nothing changed, when LVGL cannot make the new roots or groups |

- **Never call `Rebuild` from an event of an object on a screen or an overlay** — the old objects are deleted inside the
  call, before the new ones are made. Call it from a timer, an async call or a task. The language change calls it from a
  timer (§13).
- **A screen change closes the overlays first**: `Push`, `GoTo`, `Pop` and `PopToRoot` begin with `DismissOverlays`, since an
  overlay belongs to the screen it stands on.
- **What `OnEnter` starts, `OnExit` stops** — a timer, a key observer, a benchmark's preset. A screen is exited whenever it
  stops being the top one, covered or popped, and entered again when it comes back; only the top screen runs.
- **`OnCreate` builds and starts nothing.** A factory may build a screen that a full stack then refuses. It runs again
  after a `Rebuild` deleted what it made.
- **The stack stops at `router::kMaxDepth`, four** — home, a screen, a sub-screen and one over it.
  LVGL allocates in PSRAM first, by `lvgl_display`'s own allocator (`lv_mem_psram.cpp`, `CONFIG_LV_USE_CUSTOM_MALLOC`):
  the C library's `malloc` gives its blocks under `CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL` internal RAM first, and at
  ESP-IDF's 16,384 screens filled it and left the Wi-Fi driver none (FOLLOUP_UI_PORT §19, Wi-Fi's memory; §11). Each push logs the internal
  heap's free bytes and its largest block, and a push past four is refused. A popped or replaced screen's objects outlive it
  until LVGL's next timer pass, so a `GoTo`, or a `PopToRoot` and a `Push` in one call, holds the old
  screens and the new one together for that moment.
- **A large static goes to PSRAM, not internal RAM** — `EXT_RAM_BSS_ATTR`, zero initialized, never read from an interrupt
  ([STICKY_HARDWARE_SPECS §2](STICKY_HARDWARE_SPECS.md#2-firmware-facts)); the code check caps internal RAM's growth at 1,024 bytes
  a change. Details' working copy in the model is one, though at 76 bytes it is kept in PSRAM to leave internal RAM for the radio, not for the cap (FOLLOUP_UI_PORT §4).
- **Every root is press-locked** (`lv_obj_set_press_lock`): LVGL sets the flag on every object with a parent, and a screen has
  none, so a press that began on the background would otherwise be handed to whatever the finger slides over.

### Focus

- **Each screen has its own group**, bound to the buttons and made LVGL's default group by `lvgl_display::SetGroup` while the
  screen is built and while it is on top — so `lvgl_display::Group()` is that group, and a control made in `OnCreate` joins it.
  Each group wraps.
- **A screen opens with no ring**: after `OnCreate` the router takes `LV_STATE_FOCUS_KEY` off the control the group names, which
  a key press opening the screen would ring (DESIGN → Focus and input).
- **Focus comes back to the opener on every pop**: the covered screen's group stays untouched, so its focused control is the
  one that opened the screen above, ringed only when it carried the ring at the push.
- **The ring is the buttons'** (DESIGN → Focus and input). The key read hook (`focus.cpp`) sees each read after `ReadKeys` has
  filled it.
  It acts on a press of UP, DOWN or OK when the bound group is not editing and its focused control wears no
  `LV_STATE_FOCUS_KEY` on the glass (`lv_obj_is_visible`, read after `lv_obj_update_layout` so a screen just pushed counts as
  laid out).
  It rings the focused control, or the first in view when that one is off the glass.
  It reports the key up until it comes up, so nothing moves or is pressed.
  The tick and the key observer have run already, in `ReadKeys`.
  A held UP or DOWN steps on, since each step is a release and a fresh press.
  The touch read hook (`touch.cpp`): a contact that begins takes the ring off and leaves the place.
  Each records which input came last — a button press or a touch — which
  `Focus` reads when no input is being read. `tests/host/focus_rules_lvgl_test.cpp` drives both through LVGL's keypad and
  pointer.

### Slide-off

- **Slide-off** (`touch.cpp`): the control a contact pressed is found as LVGL finds it when the contact begins. At the lift,
  if no scroll took the contact and the finger is past the control's hit area (`lv_obj_get_click_area`) and `spacing.md`,
  the control hears `LV_EVENT_PRESS_LOST` and `lv_indev_reset` makes LVGL forget the contact, so no `LV_EVENT_RELEASED` and
  no `LV_EVENT_CLICKED` reach it (WCAG 2.5.2). It holds for every `lv_button` and every focus stop — the rows, the keys —
  and for what `CancelOnSlideOff` opts in (the range slider), marked with LVGL's first user flag (`lv_obj_set_user_flag`, bit 0). Decided at the lift, not
  as the finger moves, so a drag a list view's swipe or the page has not yet claimed stays theirs. The root's press lock
  stays: a press keeps its control however far the finger slides.

### The pressed look

- **A control's pressed look is a style on `LV_STATE_PRESSED`, for a touch only** (`touch.cpp`; `widgets/src/internal/pressed.cpp`; DESIGN → Components → States →
  Pressed). LVGL's class handler sets that state on `LV_EVENT_PRESSED` for a finger and for the keypad's OK alike (`lv_indev.c` sends it for `LV_KEY_ENTER`), so the
  look must be conditioned on the input. A widget with a pressed look calls `router::PressedLookForTouchOnly(control)` once, which adds the router's one handler
  for `LV_EVENT_PRESSED`. It runs after the class's own, in the same event and before any frame. It takes `LV_STATE_PRESSED` off again unless the event came from the
  pointer (`lv_event_get_indev`), the control is not disabled and `router::NoPressedLook` has not marked it. The mark is LVGL's second user flag, bit 1; it is on the footer's tile of the screen the person is on, Home's own
  Home tile on Home, and on a footer tile with no callback. For a press it lets stand it calls
  `lvgl_display::NoteTyping()`, so the pressed frame counts toward the twenty partials even with the keyboard open
  ([STICKY_EPAPER_WAVEFORMS §3.7](STICKY_EPAPER_WAVEFORMS.md#37-the-refresh-policy-what-counts-what-draws-full-what-waits)).
  The frame is LVGL's own next refresh; the lift waits in the input queue until it lands, so the press acts after it.
  `tests/host/press_lvgl_test.cpp` drives the pointer, the keypad and a hold through the router's hooks `[HOST]`.
- **The Sticky tile is pressed-looked like the other footer tiles** — it opens an overlay, not a screen, so it is never the
  screen the person is on. A Home row whose screen is not built is pressed-looked like any row: its press ticks, the look
  lifts to rest and nothing opens (the person's decision, 2026-12-01: menu items show a tap).

### Moving focus by hand

A widget that moves focus by hand uses the helpers in `router.h`, so the ring follows one rule:

| Helper | What it does |
| --- | --- |
| `Focus(obj)` | Moves the place to `obj`; ringed when the buttons are the input being read, or with none being read were the last given — the sheet's chosen row, the dialog's first button, the keyboard's first key |
| `Ring(obj)` | Moves the place and rings it whatever the input, in the bound group only |
| `ClearRing()` | Takes the ring off the bound group's focused control and keeps the place; not while editing |
| `SetPressObserver(seen)` | Runs `seen` when a button goes down and when a finger lands, before LVGL acts on the read, whether or not the press does anything; one observer, `nullptr` stops it — how the toast's outcome leaves on the next press, before its own 5 s are up ([FOLLOUP_UI_PORT §9](FOLLOUP_UI_PORT.md#9-how-summary-and-the-toast-are-built)). OK presses at its release, so `seen` hears OK only then |
| `SetLiftObserver(lifted)` | Runs `lifted` at the touch read that sees a finger lift, before LVGL acts on it, so a timer it starts runs after the lift's own work and ahead of its frame; one observer, `nullptr` stops it — Settings', which tells the Gemini key's held news at a finger's lift ([FOLLOUP_UI_PORT §19](FOLLOUP_UI_PORT.md#19-porting-the-logic), The Gemini key's news) |
| `SetOkKeyObserver(held)`, `OkKeyChanged(down)`, `OkKeyIsDown()` | `held` hears OK's key go down and come up, before whatever the release does; the shell passes `lvgl_display::SetOkKeyHook`'s word to `OkKeyChanged` (`app_shell.cpp`). One observer — the toast's, which runs no 5 s while OK is down ([FOLLOUP_UI_PORT §9](FOLLOUP_UI_PORT.md#9-how-summary-and-the-toast-are-built)). `OkKeyIsDown()` is the key's state as `OkKeyChanged` last told it, kept from boot, so the first toast told under a held OK waits too |
| `LastInputWasKeys()` | Whether the press an observer is told of came from the buttons or a finger — which of the two tests the toast uses for a press on the control that raised it: the group's focus for a button (a control the toast stands over has none to press), the object under the finger for a touch |
| `PressedObject()` | What the finger that is down landed on, `nullptr` with none or on nothing that takes a press; noted before the press observer runs, since LVGL moves the focus only after. The observer can still drop the contact with LVGL's `lv_indev_wait_release`, as the toast does for a finger on its card |
| `SetHiddenHandingFocus(obj, hidden, next)` | Hiding the focused control, or one inside `obj`, hands the place to `next` first, ringed only if it was — the text input's cross |
| `DeleteHandingFocus(obj, next)` | The same, then deletes `obj` |
| `Hold(&slot, obj)` | Keeps `obj` in `slot` until LVGL deletes it, when the slot becomes nullptr; the slot outlives the object, or lets go of it first |
| `CancelOnSlideOff(obj)` | Opts a control that is neither a button nor a focus stop into slide-off (Slide-off, above) |
| `PressedLookForTouchOnly(obj)` | The one handler that keeps a control's pressed look to a finger (The pressed look, above) |
| `NoPressedLook(obj)` | Marks a control that is left out of the pressed look — the footer's own tile, and any tile whose screen is not built — so it draws none |

### The global footer's moves

- **A footer tile is a move across, not down**: Settings, Wi-Fi and Time call `GoToRoute`, which replaces every screen above home, so they
  never stack; Home calls `PopToRoot`, or, with nothing above home, asks `lvgl_display::RequestFull` — a manual clear of the glass; Sticky
  opens an overlay over any screen, which closes back to it. Pressing the tile of the screen you are on only ticks. The stack is home, a
  screen the footer or a row opened, and a detail under it — three deep, the limit four.
- **A row opens its route only once that route is registered** (`router::FindRoute`): until the screen is built a Home row is a stop that
  ticks and opens nothing. Sticky's tile opens its overlay. Settings opens its own route, `settings`, Wi-Fi its own, `settings.wifi`, with the network details page over it at `settings.wifi.network`, and Time its own, `settings.time`. Settings' Setup guide opens `welcome`, which the `folloup` feature's Home-entered step also opens over Home at the first run: Home's first entry is inside `SetRoot`, before the first refresh, so Welcome is the first frame. In the shipped app no route `hw` exists; the bench build's `hw_test` registers it and its screens ([FOLLOUP_UI_PORT](FOLLOUP_UI_PORT.md) → Marked for removal).
- **Home's content is a feature's, never the shell's** — `app_shell::screen_home` styles the root and calls `app_hooks::BuildHome`, and
  its `Enter` calls `app_hooks::EnterHome`, so `folloup` fills and refreshes it, or pushes a screen over it before the first full refresh, without the shell naming it (E1–E5).

### Going back

- **Going back is on the glass, never a hold** — a screen's Back calls `Pop`, an overlay's Cancel closes it, the carousel's Skip
  calls its `leave`; a control open for editing closes with OK, keeping its value. Holding OK is reserved for recording
  ([DESIGN → Focus and input](../DESIGN.md#focus-and-input)): `lvgl_display` takes a hold, so its release presses nothing
  (`OkHold`, `key_rules.h`). The hold's start and its end go to the two handlers `lvgl_display::SetOkHoldHandlers` carries,
  which the `folloup` feature registers at `app_hooks::Phase::kReady`; they begin and end a recording and never change a screen
  ([FOLLOUP_UI_PORT §14](FOLLOUP_UI_PORT.md#14-how-record-is-built)). OK pressed while UP is held is the power chord: `lvgl_display`
  spends that OK, so it neither presses nor holds (`UpOkChord`, `key_rules.h`), and hands it to the one handler
  `lvgl_display::SetUpOkChordHandler` carries, which `folloup` registers at `kReady` to ask "Shut down device?"
  ([FOLLOUP_UI_PORT §19](FOLLOUP_UI_PORT.md#19-porting-the-logic)). Every press, touch and touch move also reaches the one gate
  `lvgl_display::SetPressGate` carries, before its tick. `folloup`'s auto-sleep counts it as activity. While the panel
  sleeps, the gate swallows OK's waking press, which still ticks, and UP, DOWN and a touch too while an outcome toast
  waits unseen (`widgets::ToastUnseen`; [FOLLOUP_UI_PORT §19](FOLLOUP_UI_PORT.md#19-porting-the-logic)).
  Awake, the gate swallows a press or touch that ends a hands-free recording, and one made while that recording's save
  sheet closes itself; any other on that sheet starts its 5 s again. The sheet's clock reads `lvgl_display::InputDown()`,
  a key or a finger down, swallowed or not, and `lvgl_display::RefreshBusy()`, a V1.0 scan preset's scans still driving the glass
  ([FOLLOUP_UI_PORT §20](FOLLOUP_UI_PORT.md#20-hands-free-and-the-voice-settings)).
  `lvgl_display::HoldGlass` keeps every frame off the
  sleeping panel's glass, and its release draws the screen in one full refresh. An overlay's `dismiss` is only what a screen change calls. OK pressed twice is
  the lock screen's: `lvgl_display::SetOkDoublePressHandlers` carries its two functions (`OkDoublePress`, `key_rules.h`) — whether a double press means
  something now (no overlay but the lock screen itself stands: `router::OverlayCount`), which `folloup` registers at `kReady`, and the double press, which opens or closes the lock
  screen, a full-glass overlay, on LVGL's next pass ([FOLLOUP_UI_PORT §19](FOLLOUP_UI_PORT.md#19-porting-the-logic), The lock screen). A hold on it does nothing, as everywhere.

### Overlays

**An overlay stands over the top screen and takes the buttons while it is open; it is not a screen, so the screen under it
keeps its objects and timers and hears `OnCovered`, never `OnExit`.** The router keeps the open ones in the order they
opened, up to `router::kMaxOverlays` (four); it builds and draws nothing of them.

| Call | What the router does |
| --- | --- |
| `OpenOverlay(&overlay)` | Notes the group bound now and whether its focused control wore the ring, takes the ring off it (the group still names it), makes the overlay's group — wrapping, bound to the buttons and LVGL's default — and loads `overlay.screen` when it has one; the first overlay that covers tells the screen `OnCovered(true)`. Called before the overlay builds, so its controls join its group as they are made |
| `CloseOverlay(&overlay)` | Off the stack wherever it is; the group it opened over is bound again, the ring put back on its focused control only if it showed when the overlay opened, and the overlay's group deleted. A full-glass overlay (`overlay.screen`) loads the screen it opened over and calls `lvgl_display::RequestFull` — closing the keyboard is a full refresh (DESIGN → Motion). The last covering overlay to close tells the screen `OnCovered(false)`. Called before the overlay deletes its objects |
| `DismissOverlays()` | Each open overlay's `dismiss`, topmost first, answering nothing; one whose `dismiss` leaves it open is closed by the router |
| `OverlayOpen()` | Whether any is open |
| `OverlayCount()` | The overlays open, counted: the lock screen is one that holds nothing off, so the lock screen and auto-sleep use the count to tell it from the others. Safe to read from another task |

- **One closed from under another** hands what it stood on to the one above it, so a dialog over a sheet over a page always
  closes back to the sheet, and the sheet to the page.
- **The widgets on it** are the select sheet and the dialog, built on the screen they cover behind a full-glass catcher that
  eats a touch outside them, and the keyboard, a full-glass overlay with its own screen; each holds its `router::Overlay` in
  its own state and closes it from that state's delete event too, so a screen deleted under it never leaves it on the stack.
- **A covered screen stops what it does on its own**: Follow-ups, Notes and To-dos redraw a list that changed under a sheet
  or dialog when `OnCovered(false)` runs (`ShowIfStale`), so the rows on the glass are the ones the next press acts on.

### The status line

**News that asks nothing — "Card read.", "No card." — is said with `router::Say(kind, words)`, which draws it in the band the
top screen reserved and sounds it by its kind; the router keeps the state and the screen only opts in** (DESIGN → Components →
The kit; DESIGN → Layout → Regions).

| Call | What the router does |
| --- | --- |
| `widgets::MakeStatusLine(parent)` | A screen's opt-in, called in `OnCreate` after its title bar: the band's zone (`spacing.list-row-height`, no stop, no press, no fill), its words label and its lower rule, which it hands to `router::AttachStatusLine`; the router keeps them with the screen's entry. A screen with none has no band |
| `Say(kind, words) -> StatusId` | Replaces the line showing — the newest wins, no queue — with the words copied (cut at `kStatusBytes`) and sets the band: the label's text, the rule shown, one partial refresh. `kSuccess` and `kError` play `lvgl_display::Cue::kSuccess` and `kError` first, as the words are set; `kInfo` is silent. The same words and kind again draw nothing and return the same id, but still sound their kind: a press always hears its outcome. Returns 0, logged, when the top screen has no band or the words are empty |
| `Clear(id)` | Retracts the line that id names, if it is still the one wanted: a stale id, a replaced line or another screen's does nothing. The band goes white, silently |
| `Push`, `Pop`, `GoTo`, `PopToRoot` | Clear the line first — the band of the screen on top is left white, and held news is dropped — then enter the new top's band, so a screen comes back white. No refresh of its own: the screen change is one |

- **An overlay holds the band still.** While any overlay is open `Say` and `Clear` only change the wanted line; when the last one
  closes (`CloseOverlay`) the band is brought to it — drawn and sounded then, not when raised. A line said and retracted under
  an overlay is never drawn nor heard; one said under an overlay that a screen change dismisses is dropped, since the change
  clears before it dismisses.
- **A screen with no band ignores news**, and says so in the log: nothing is drawn and no sound is made for a line never seen.
  The band is a screen's own, not a global one, since DESIGN → Layout → Regions reserves its 80 px only on the screens that can
  get news. `Say` from a screen's `OnCreate`, or from the one leaving in its `OnExit`, returns 0 and logs that no screen is entered: the
  change clears the line before either runs, and the new screen is not on top yet. Say from `OnEnter` or later. The log prints
  the length and kind of a line, never its words.
- **The sound crosses `lvgl_display`**, as the at-end sound does: the router cannot reach `devices` (E1–E5), so it asks
  `PlayCue`, and `app_shell`'s cue player maps `kSuccess` and `kError` to `devices::Play(Word::kSuccess)` and `kError`.
- **The rules need no LVGL**: `status_rules.h` (`StatusState`) holds the wanted and the drawn line, the ids and the copy cap
  (`kStatusMaxChars`, 54, counted in characters) and answers each step as draw, blank or nothing, with the sound. The file `status.cpp`
  applies it to the band's objects. The test `tests/host/status_rules_test.cpp` checks the rules and
  `tests/host/status_line_lvgl_test.cpp` the band's layout and the router's behaviour on LVGL's real objects.

### Routes

- **A route is an id and a factory** (`route.h`): `{"settings.wifi", router::NoParam<wifi::Make>}`. Ids are lowercase, unique
  and dotted under the screen they belong to (`settings.wifi.network`); a factory returns nullptr to refuse a param, and
  `NoParam` refuses any.
- **A feature registers its table in a `kBoardUp` boot step** (§3), so its routes exist before home is drawn; a table with
  a taken or empty id is refused whole. `PushRoute` and `GoToRoute` answer `ESP_ERR_NOT_FOUND` for an unknown id and
  `ESP_ERR_INVALID_ARG` for a refused param, and the glass does not change.

### Who calls it

- **app_shell** calls `Init` and `SetRoot` for home, and hands `OkKeyChanged` to `lvgl_display::SetOkKeyHook`; **features** push and pop their screens, register their routes and say
  their news (`Say`, `Clear`); **widgets** open and close their overlays and make the status line's band. The router reaches `lvgl_display` to bind a group, set its read hooks, ask a full
  refresh and sound the status line's news, and never `ui` or `widgets`: a screen styles its own root, an overlay builds its own objects.
- **Never `lvgl_display`, `ui`, `board`, `devices` or `app_hooks`** — `lvgl_display` reaches the router only through the
  hooks it is given: the read hooks (`SetKeyReadHook`, `SetTouchReadHook`) and the OK-key hook (`SetOkKeyHook`, which
  app_shell wires to `OkKeyChanged`). `app_hooks` carries no router type (E2).
- **Every call holds the LVGL lock** — from an LVGL event or timer, which hold it, or between `lvgl_display::Lock()` and
  `Unlock()` on another task, as the bench console's `key` word does. The router takes no lock of its own.

## 8. Browser flashing

**A release is three files in `dist/`, written by the `launchpad-dist` skill's `make_dist.py` from a clean commit.
Espressif's [esptool-js](https://espressif.github.io/esptool-js/) writes them to the device from Chrome or Edge over Web
Serial.** Written at their offsets with **Erase all** unticked, they erase nothing. The device keeps what it holds in
NVS. The script writes the repo README's Flash from the browser section from the release's manifest; with no release
packaged, `dist/` does not exist and the section holds only its marks.

| Path | Holds |
| --- | --- |
| `dist/sticky.toml` | ESP Launchpad's minimal-flasher config: `chip = "esp32s3"`, the three parts as `raw.githubusercontent.com` URLs and their offsets — kept for the day Launchpad lists the CH343P |
| `dist/sticky/bootloader.bin`, `partition-table.bin`, `folloup.bin` | The parts, copied from `build/` under stable names; the app is `build/folloup.bin`, named by `project(folloup)` in `CMakeLists.txt` |
| `dist/sticky/launchpad.md` | The text Launchpad shows beside the flash (`readme.text`) |
| `dist/manifest.json` | The version (`app_version`, which is `PROJECT_VER`), the commit, ESP-IDF's version, each part's offset, size and SHA-256, the merged file's name, size and SHA-256 (§9), the Launchpad link |
| `dist/README.md` | The steps with esptool-js, the files with their addresses, and why Launchpad cannot see the device |

- **The parts and their offsets are the build's own, read from `build/flasher_args.json`** — the bootloader at
  `0x0`, the partition table at `0x8000`, the app at `0x10000` today; the script never hard-codes them.
- **Three parts for esptool-js, one merged file for Seeed's form alone** — `partitions.csv` puts `nvs` at `0x9000`,
  between the partition table and the app. A merged file fills that gap with `0xFF`, so writing it wipes NVS, and the
  three parts go round it. `make_dist.py` refuses a part that would land on the `nvs` range it reads from
  `partitions.csv`.
- **`make_dist.py --merged` joins `dist/`'s three parts into the one file, byte for byte** — once `--check` passes,
  into `build/` or the path given, as `folloup-<PROJECT_VER>-reterminal-sticky.bin`. `dist/manifest.json` holds its
  size and SHA-256 and `--check` compares them with the parts joined, so git does not hold the file. The script
  refuses one over 16 MB, the form's limit.
- **NVS holds eleven settings of FolloUp's, each below** — five are for the clock, the network and Gemini: the time
  zone, the time override, the Wi-Fi network, the access point's password and the Gemini key. Six are the app's own:
  the language, Welcome's first-run flag, Settings' Mic and Wake word, the Archive news's last mark, and the cards told
  of as not seen before.
  `app_main` in `main/main.cpp` sets NVS up at boot. It erases and sets it up again only when it has no free pages or holds a newer format.
  `timezone_service` keeps the zone's name under namespace `timezone`, key `tz_name`, the earlier firmware's, so a
  board it set up keeps its zone (FOLLOUP_UI_PORT §19, The clock). It is not a secret, and plain NVS holds it by the
  person's decision (`[P]` 2026-12-21, "NVS, apply it"). An erase sets the zone back to Eastern Time, the old's
  default; the RTC keeps the wall clock. The three parts keep NVS, and a feature that stores something more there
  updates `KEPT` in `make_dist.py` and this rule.
- **The time override is in NVS beside the zone** — `timezone_service` keeps it under namespace `timezone`, key
  `time_override`, 1 while a time set by hand holds against the network, until Time's Sync or the setup page's Sync
  time (FOLLOUP_UI_PORT §19, The time set by hand). It is FolloUp's own, not a secret, and stored by the person's decision (`[P]` 2026-12-25, "Until
  a re-sync"). An erase ends the override, so the next join sets the clock from the network.
- **The Wi-Fi password is in plain NVS, readable by anyone with the board and a USB cable** — `wifi_service` keeps
  the network joined under namespace `wifi`, keys `ssid` and `password`, the earlier firmware's, written only after a
  join succeeds (FOLLOUP_UI_PORT §19, Wi-Fi's saved network). Plain NVS is the person's decision (`[P]` 2026-12-22, "Plain NVS"):
  NVS encryption burns an eFuse, which no agent does (the `secrets-handling` skill). The driver's own copy is off
  (`WIFI_STORAGE_RAM`), so the network is in one place. ESP-IDF's PHY calibration is in NVS too, under its own
  namespace. An erase forgets the network, and so does Forget on the network details page (FOLLOUP_UI_PORT §16); the
  next join on the glass saves it again.
- **The access point's password is in plain NVS, readable by anyone with the board and a USB cable** —
  `wifi_service` keeps it under namespace `wifi`, key `ap_password`, Byte 90's, beside the saved network. It is twelve
  characters made from the chip's random numbers the first time the radio starts. A phone that joined once joins again
  (FOLLOUP_UI_PORT §19, The access point). It is per board, never compiled in (SECRETS §13). Plain NVS and a
  password like Byte 90's are the person's decision (`[P]` 2026-12-24, "yes password like byte 90").
  Forget erases only `ssid` and `password`, so it keeps this one. An erase makes a new one at the radio's next start,
  which Settings then shows.
- **The Gemini API key is in plain NVS, readable by anyone with the board and a USB cable** — `gemini_service` keeps
  it under namespace `gemini`, key `api_key`, the earlier firmware's, so a board it set up keeps its key
  (FOLLOUP_UI_PORT §19, Gemini). Plain NVS is the person's decision (`[P]` 2026-12-22, "Plain NVS, old's names"), for
  the Wi-Fi password's reason. Any 1 to 128 characters of printable ASCII with no space is stored, and Google's check
  judges it. The setup page takes it (§10), and so does the bench build's `gemini key` word
  (`CONFIG_FOLLOUP_BENCH_GEMINI_KEY`, never in a release). An erase forgets it, and so does the bench's
  `gemini forget`.
- **The language is in plain NVS** — the `language` component keeps it under namespace `language`, key `code` (§13),
  written from the glass's drop-down or the setup page. It is no secret. An erase sets it back to English.
- **Welcome's first-run flag is in plain NVS** — the `folloup` feature's live model keeps it under namespace
  `app_state`, key `onboarded`, a `u8` of 1, the earlier firmware's, so a board it set up skips Welcome
  (FOLLOUP_UI_PORT §19, Welcome's first-run flag). Plain NVS is the person's decision (`[P]` 2026-12-23, "Plain NVS,
  old's names"); it is no secret. It is set when Welcome is finished or skipped at the first run. An erase, or the
  bench's `welcome unset`, shows Welcome at the next boot.
- **Settings' Mic and Wake word are in plain NVS** — the `folloup` feature's `live_voice` keeps them under namespace
  `voice`, keys `mic` and `wake`, a `u8` each, 1 on and 0 off, written when a Voice row is flipped (FOLLOUP_UI_PORT §20).
  They are no secret. A key never written reads on, so an erase turns both back on.
- **The Archive news's last mark is in plain NVS** — the `folloup` feature's live model keeps it under namespace
  `app_state`, key `arch_told`, a `u8` of the last mark told over 25 (`KeepArchiveMark` in `live_model.cpp`; §12). It
  is no secret. An erase forgets it, so "Archive older recordings in Settings." is told again once 25 can move.
- **The cards told of as not seen before are in plain NVS** — the `folloup` feature's `unseen_card` keeps them under
  namespace `app_state`, key `scan_told`: a blob of eight 64-bit card identities, the newest first (§12, A card not
  seen before). They are hashes, and no secret. An erase forgets them, so such a card is told of once more.
- **esptool-js, never ESP Launchpad** — Launchpad's port picker asks the browser only for the USB chips it lists
  (`src/lib/serial.ts` in espressif/esp-launchpad). The device's CH343P, `1a86:55d3`, is not one of them. Launchpad
  shows "No compatible devices found" on its one-click page and its DIY page alike. esptool-js asks for any serial
  port.
- **esptool-js erases nothing unless asked** — set the three files at their offsets. Set each row's address over its
  default `0x1000` (the ESP32's bootloader address, not the ESP32-S3's). Leave Flash Mode, Frequency and Size at
  **keep**, because the files carry the build's own. Leave **Erase all** unticked. Its **Erase Flash** button, or
  **Erase all** ticked, wipes the whole flash, NVS with it and `idxcache` too, so each card needs Scan files (§12). A clone writes the same three parts with `tests/bench/flash.py`.
- **After Program the device does not start until Disconnect and a replug or the reset pinhole** — the log ends at
  "Hard resetting via RTS pin..." and the glass stays unchanged. Seen by the person on a V1.0, 2026-11-29, flashing
  three parts this script packaged. The likely cause, derived and not measured, is the CH343P's
  DTR and RTS lines held in reset while the browser keeps the port open. They reach `CHIP_PU` and GPIO0 through Q3 and
  Q4 (`tests/bench/boardport.py`). Whether esptool-js leaves RTS asserted until Disconnect is unverified.
- **The app goes at `0x10000`** — the build's own offset. At `0x1000`, esptool-js's default for a new row, the app
  lands over the bootloader, the partition table and NVS. The device then does not start until it is erased and
  flashed again (seen by the person on a V1.0, 2026-11-29).
- **The download links work only once the repo is public and `dist/` is on `main`** — they point at
  `raw.githubusercontent.com/alxv2016/alxvlabs-folloup/main/dist/`, from the git remote `origin`.
  `raw.githubusercontent.com` serves a private repo's files to nobody without a sign-in. Until then, use a local
  `dist/`.
- **A release matches a commit** — the script refuses uncommitted changes to `components/`, `main/`,
  `CMakeLists.txt`, `sdkconfig.defaults`, `partitions.csv` and `dependencies.lock`. `--allow-dirty` is for a local try
  and marks the version `-dirty`. The image is built from the untracked `sdkconfig`. The script also refuses one
  where any option `sdkconfig.defaults` sets reads otherwise, and names the first. `make_dist.py --check`,
  `verify.py run`'s `dist` check, fails a `dist/` whose files differ from the manifest or whose firmware changed since
  its commit. It passes while no `dist/` exists. That check runs when `dist/`, the skill or `README.md` changes, not
  on a firmware change. A firmware commit therefore leaves `dist/` stale until the next release run.
- **`dist/` is committed** — it is the release the links serve, so neither `GENERATED` in `.agents/project.py` nor
  `.gitignore` lists it. `web/portal/dist/` is another folder: the setup page's build, ignored, and inside the app
  already, embedded from `components/web_portal/www` (§10).
- **No secret ships** — `dist/` holds no NVS image, no `sdkconfig` and no log. The script refuses flash encryption or
  secure boot in the config, a Wi-Fi name or password in a Kconfig value, and a PEM private key in a part.
- **The device's USB-C is a WCH CH343P** ([STICKY_HARDWARE_SPECS §4.2](STICKY_HARDWARE_SPECS.md#42-devices)), seen on a
  Mac as `/dev/cu.wchusbserial*`. If no port appears, install WCH's CH34x driver. Download mode needs no button. The
  CH343P's DTR and RTS reset the chip into it ([STICKY_HARDWARE_SPECS §1.1](STICKY_HARDWARE_SPECS.md#11-pins-and-boot)).

## 9. The Sticky Playground

**ALXV Labs' FolloUp entry in Seeed's Sticky Playground is the community firmware `followup`. Each release goes there
as a new version: the person uploads one merged file, made by `make_dist.py --merged`, with the form on
[Seeed's Firmware page](https://www.seeedstudio.com/sticky/playground/firmware/).** The Playground's card installs it
from the browser once Seeed publishes it. The website's form is the only way in. Seeed's
[registry on GitHub](https://github.com/Seeed-Projects/reterminal-sticky-playground-registry) is archived (read
2027-01-01, its last push 2026-12-23), and an archived repo takes no pull request. Its README sends every firmware to
"the submission form on the Sticky website".

The registry's last state holds version `0.1.0` of the earlier FolloUp firmware, `alxv2016/folloup-sticky`: one merged
image at `0x0`, built with ESP-IDF 5.5. Its text, links and photo describe that firmware, and none of this repo's
releases is in it. This firmware is a rewrite of that one, so its first release there is a new version of the same
entry, not a second entry (the person's decision, 2026-11-29). The steps for a new version are the
[launchpad-dist](../.agents/skills/launchpad-dist/SKILL.md) skill's.

| The form is given | Value | From |
| --- | --- | --- |
| The entry | **Existing firmware**, then the FolloUp card, listed as "Followup" | The person |
| The version | `PROJECT_VER` | `app_version` in `dist/manifest.json` |
| The complete image | `folloup-<PROJECT_VER>-reterminal-sticky.bin`, written at `0x0` | `make_dist.py --merged` (§8) |
| The release and device test notes | What changed, and what was seen on a V1.0 and a V2.0, in 1,000 characters | The test below |
| The channel | Stable, Beta or Experimental | The person |
| The confirmation | A tick that this exact package was flashed onto a physical reTerminal Sticky and runs normally | The person, once the test below passes |
| The card | A summary of 140 characters, a category, the project page, the author, the licence, and a real photo of the device up to 5 MB | The person's words and photo |

- **The form takes one file: "One merged .bin written at 0x0, up to 16 MB"** — read on
  [the page](https://www.seeedstudio.com/sticky/playground/firmware/) on 2027-01-01. Seeed's earlier
  [guide](https://github.com/Seeed-Projects/reterminal-sticky-playground-registry/blob/main/docs/contributing-firmware.md)
  also allowed separate files at their offsets, and the page has no field for them.
- **Whether the form lists Followup to update is not known** `[?]` — the page read on 2027-01-01 said "No published
  projects are available for updates yet", with other lists still loading. If it is not under **Existing firmware**,
  the person asks Seeed first: a new firmware would be a second entry.
- **An install from the Playground resets what NVS holds** — the merged file covers NVS (§8), so each install and each
  update asks for Wi-Fi, the Gemini key and the language again. The recordings on the card stay. NVS keeps its place
  by the person's decision (`[P]` 2027-01-01, "No it's fine leave it as is right now"). Moving it past the app would
  let an update keep it, and would reset every board once. The install notes say what is reset.
- **What the card says of this firmware is the person's call** — an agent drafts the summary, the links and the tags,
  and the person submits them. Before this repo's first version, the links go from `alxv2016/folloup-sticky` to
  `alxv2016/alxvlabs-folloup`.
- **The submitter's name is "ALXV Labs"** — the entry's author. Seeed's guide marks any other name for the author's
  review.
- **The package is the bytes tested, never a source contribution** — they are `dist/`'s, joined, at the commit
  `dist/manifest.json` names. An image built by Seeed would differ from the one tested.
- **A version is published once** — a release raises `PROJECT_VER` in `CMakeLists.txt` past every version the
  Playground holds before it is packaged. The boot log reports it, and `dist/manifest.json` gives it as `app_version`.
  The entry holds `0.1.0`, so `1.0.0` is this repo's first version there. `dist/` may be packaged again under the same
  version until that version is submitted (`[P]` 2027-01-01, "leave it at 1.0 since it's hasn't been released").
- **Each version is tested on both boards from the merged file itself before it is submitted** — first boot, the main
  workflow, the buttons and touch, a reboot that keeps what is saved, a USB reconnection and a second install. Writing
  it resets the board's Wi-Fi network and Gemini key, which only the person can enter again, so they say when.
- **An update from `0.1.0` resets the Wi-Fi network, the Gemini key and the time zone**, as every install of the
  merged file does `[D]`. The earlier firmware's package is one merged image too.
- **An install may be asked to erase** — Seeed's manifests can carry `new_install_prompt_erase`. Accepting it also
  clears `idxcache`, which the merged file does not reach. Each card is then one not seen before, and its recordings
  are listed again once Scan files is pressed (§12, A card not seen before). Skip it on an update.
- **The flash size is `32MB`** — the reTerminal Sticky's flash
  ([STICKY_HARDWARE_SPECS §2](STICKY_HARDWARE_SPECS.md#2-firmware-facts)) and `build/flasher_args.json`'s. Seeed's
  field reference names `16MB`, which is wrong for this board.
- **The flash mode is `dio`, though the board runs QIO** — when QIO is chosen, ESP-IDF writes `dio` into the image's
  header. The bootloader then switches the flash to QIO (`ESPTOOLPY_FLASHMODE` in its `esptool_py` Kconfig: "dio
  mode for QIO/QOUT, bootloader then upgrades"). `build/flasher_args.json` gives `dio`.
- **The photo carries no EXIF** — a phone's photo records where and when it is taken and on which phone, and the card
  is public. The photo keeps only the image and its colour profile.
- **The merged file installs and starts on both boards** — written at `0x0` with esptool over USB,
  twice on a V1.0 and a V2.0, it opened Welcome each time and kept its settings over a restart (`[MEAS]`
  2027-01-01). A recording, touch and a USB reconnection on that file are not yet seen `[?]`.
- **Seeed's flasher on the CH343P is not yet seen** `[?]` — ESP Launchpad's picker cannot see the chip (§8). No install
  through Seeed's flasher has been tried with this firmware.

## 10. The setup page

**The setup page is a web page a phone opens on the Sticky's access point: its source is `web/portal`, its build is
gzipped into `components/web_portal/www` by `embed.py`, and the `web_portal` component serves it from flash.** It
covers Wi-Fi, the Gemini key and the time (`[P]` 2026-12-25, "just take what we need and add in the logic and replace
the logo"), and the language (§13). The server's behaviour on the device is FOLLOUP_UI_PORT §19, The setup page's
server.

| Path | Holds |
| --- | --- |
| `web/portal/src/`, `index.html` | The page: TypeScript on `@ui-sdk/web`, Byte 90's `styles.css` and `tokens.css`, FolloUp's logo |
| `web/portal/contract.json` | Every route, the state's shape and each error's status, shared by the page, the mock and the firmware |
| `web/portal/mock/` | A Vite dev-server middleware answering the contract from `mock/fixtures/`, never in the build |
| `web/portal/tests/` | Playwright on the mock: the stills at a phone's width, light and dark, the language walk (`language.spec.ts`) and the long network names' (`long_names.spec.ts`) |
| `web/portal/budget.json` | The gzipped size budget, 120,000 bytes |
| `web/portal/scripts/embed.py` | Gzips the build into `components/web_portal/www` and writes its table |
| `components/web_portal/www/` | The gzipped files, `www_table.cpp` and `www_files.cmake`, written by `embed.py` and committed |
| `components/web_portal/www_files.h` | The table's declaration, which the server reads the files through |

### The page's language

**The page speaks the Sticky's language, and can change it.**

- **The state carries `language`**, `en` or `zh_CN`: the chosen one, which the glass may not show yet (§13).
- **`PUT /api/language`** takes `{"language": "zh_CN"}`, 64 bytes at most. Any other value is `bad_value`, and a write
  NVS does not keep is `save_failed`. It is saved on `portal_save`, and its outcome sounds as another write's does.
- **The words come from the one table**, through `strings.gen.ts` (§13). `words.ts` names keys and writes no word of its
  own; `index.html` names a key in `data-t` or `data-t-label`.
- **The page redraws itself when a state names another language.** The phone keeps the last one in `localStorage`, for
  what it shows before the Sticky answers; with none it is English.
- **A refused change reads "Could not save", and the field goes back** to the Sticky's language.
- **The state carries no zone labels** — the page names a zone from its name, in its own language. The contract is
  version 2, so a page left open across a firmware update reloads once.
- **The language walk** (`language.spec.ts`) checks on the mock that a change goes both ways and a refused one goes
  back. In Chinese it checks that no English is left but names, and that nothing runs past a 320 px phone.

### The page's look

- **The page keeps Byte 90's web look, outside DESIGN.md's rules for the glass** (`[P]` 2026-12-25, "No design
  changes to the web portal itself"). DESIGN.md's tokens, four levels, Bitcount
  type and refresh rules are the e-paper's. The page runs in a phone's browser, in colour, in light and dark, and the
  person approved its look as drafted. Its tokens are its own `tokens.css`, and FolloUp's logo follows the theme
  (`fill="currentColor"`).
- **A change to how it looks is the person's call on a new draft**, at a phone's width in both themes, like the first
  draft. The UI skills' gates for the glass do not judge it.
- **A long network name wraps, and never pushes a control off a 320 px phone** (`[P]` 2027-01-01, "Ok wrap long wifi
  names"). It takes as many lines as it needs, in the lists, the details drawer's title and the lines that say a name,
  and is never cut. Thirty-two `W`s take four lines of a row at 320 px (`[MEAS]` 2027-01-01, the mock in a browser).
- **A button waiting on its request shows a spinner** (`[P]` 2026-12-26, the person's yes on the draft's stills
  `spinner_1_scan_again` to `spinner_6_sync_time`, light and dark): Lucide's `loader-circle` at `--size-portal-icon`,
  resting at 45°, leading the unchanged label by the button's own gap, `aria-hidden`. The button reads `aria-busy` and
  `aria-disabled`, keeps full strength and takes `cursor: progress`. The buttons beside it in the row are disabled and
  dim as any disabled one does. It turns once a second (`--duration-portal-spin`, linear) only under
  `prefers-reduced-motion: no-preference`, and holds still otherwise.
- **The buttons that wait** are Scan again, Join and Disconnect (while the unit joins or lets go), Forget, the key's
  Save and Delete, Sync time, and Save in the Set by hand drawer. `ui.ts` sets the spinner (`setBusy`, `whileBusy`), and
  a second press while it waits sends no second write. Escape still closes a drawer whose write waits.
- **The Time card reads a 12-hour clock, and Sync time holds its spinner a second at least** (`[P]` 2026-12-27, the
  person's yes on `setup_time_mock1.png`: "Yes, same size", "Update right away"). The clock is `h:mm AM` or
  `h:mm PM`, AM/PM in the digits' own type, unset `--:--`. Sync's spinner stays until the Sticky has replied and
  1000 ms have passed. The clock updates on the reply. Then "Time synced" shows as the page's success toast, or the
  card's line "Could not sync the time" (`strings.json`).

### Building and embedding

- **Build:** `npm ci`, then `npm run build` in `web/portal` (`tsc --noEmit`, then Vite into `web/portal/dist/`, which
  is ignored). It builds with Node 22 (`[MEAS]` 2026-12-25, Node 22.14.0). `@ui-sdk/web` is a beta package, pinned by `package-lock.json`.
- **Embed:** `python3 web/portal/scripts/embed.py` from the repo root. Each file is gzipped once at level 9 with no
  timestamp, so the same build gives the same bytes. A hashed name is cached for a year, and the index is `no-store`.
  Stale files of an earlier build are removed.
- **Check:** `embed.py --check` writes nothing and exits 1 when `www/` differs from the current build. Both forms
  print the gzipped total against `budget.json` and exit 1 over it. `embed.py --test` is its self-test.
- **`www/` is managed, never edited by hand** — `MANAGED` in `.agents/project.py` lists it, by the person's decision
  (`[P]` 2026-12-25, "Commit built page"). A change to the page is built, embedded and committed with its source.
- **Its size:** 94,223 bytes gzipped of the 120,000 budget, 78 % (`[MEAS]` 2027-01-01, `embed.py`). Chinese adds 4,302
  of them: both languages' words and the Language card. The app image with the page in it is in §5.
- **The mock and the stills:** `npm run dev` serves the page on the mock. `npx playwright test` takes the stills into
  `web/portal/shots/`, ignored, with the Mac's own Chrome.

### The server's shape

- **`web_portal` is a shared component, not a feature**: it names no feature, and the `folloup` feature calls its
  `Start` and `Stop` (§1). It calls only the three services' public functions, so it never includes a feature's header
  (E4). The glass hears of every write but a scan through a handler the feature sets (`SetWriteHandler`), as a
  service's event handler is set: it is told each write's outcome on the server's task, before the answer, but a
  join started after its 202 (FOLLOUP_UI_PORT §19, The setup page's cue). Where it restates a feature's rule, the
  glass's signal bars, years and zone words, a host test holds the two together.
- **No watcher task**: the Wi-Fi service tells each change by an event, and the start and stop run on that event's
  task. Only a half that failed to start is retried, by a timer armed while it is down (FOLLOUP_UI_PORT §19, The
  setup page's server).
- **Its sockets are its internal RAM cost**, while the access point is up; the server's and the DNS task's stacks are
  in PSRAM (§11; their sizes: FOLLOUP_UI_PORT §19, The setup page's server). The sockets' slots cost no internal RAM at rest:
  lwIP keeps them in PSRAM, and a connection's buffers are taken when it opens. `sdkconfig.defaults` raises
  `LWIP_MAX_SOCKETS` to 16, as Byte 90's: the server's four open sockets and three of its own, the DNS's one and
  Gemini's up to two. A request's headers keep ESP-IDF's 1,024-byte limit, and a longer one gets a 431.
- **Secrets are write-only**: the state says whether a key is saved and Google's answer to it, and never holds a
  password or any of the key. Every write route
  wipes its body before it is freed (`portal_wipe.h`; SECRETS §5).
- **A write never touches flash on the server's task**, whose stack is in PSRAM (§11): it calls the owning service,
  which saves from its own internal-stack task. Wi-Fi's forget is queued to the service's worker (`ForgetNetwork`,
  SECRETS §6). The Gemini key's save and delete, the time's zone and clock, and the language run on `portal_save`, a
  task with an internal stack made for the one save (`portal_flash.cpp`), which the route waits for.
- **A bench build has one public way in past the HTTP hop, for the time alone**: `BenchTimeWrite`, under
  `CONFIG_WEB_PORTAL_BENCH_WRITE`, which `folloup`'s bench word `page` selects (§4). It runs `PUT /api/time`'s
  limit, parse, decision, save and outcome on its caller's task, with no access point needed, and `RunOnInternalStack`
  takes a lock there, as the console and the server may both save (FOLLOUP_UI_PORT §19, The setup page's writes on
  the bench). A shipped image compiles neither.

### Open items of the setup page

**The language write and the Chinese page are untried on real hardware.**

| Item | Status | Unblocked by |
| --- | --- | --- |
| The language's write on a real Sticky: NVS kept from `portal_save`, and its sound | Open `[?]` | A change from a phone on the access point, by a person at the Sticky, then a restart |
| The page in Chinese on a real phone: its fonts and the native picker | Open `[?]` | The page opened in Chinese on a phone |

## 11. Memory placement

**Everything goes in PSRAM unless it is a buffer DMA reads, data an interrupt handler reads, or a stack that must be
internal.** Internal RAM is the ESP32-S3's scarce memory, about 300 KB that the radio, TLS, lwIP, every interrupt and
every internal stack share, while PSRAM holds 8 MB. The glass draws a still frame and animates nothing, so speed alone
is not a reason to stay internal. The rule is Byte 90's, a firmware on the same ESP32-S3, and it is the person's
decision for this repo (`[P]` 2026-12-25,
"it does not make sense on an e ink screen not even running animations to have less free internal memory").

### Where an allocation goes

**Each kind of allocation has one place, asked for by one capability, as the table gives.**

| What | Where | How |
| --- | --- | --- |
| A buffer DMA reads — the panel bus's two 4,096-byte chunks | Internal | `MALLOC_CAP_DMA \| MALLOC_CAP_INTERNAL`, with a comment saying why |
| The card's sectors a Scan files keeps, 524,288 bytes, and the 4,096-byte bounce the card's DMA writes | PSRAM; the bounce internal | `sector_cache.cpp` asks for both as a scan starts and frees them as it ends; with either refused the scan reads the card each time (§12, Scan files) |
| Data an interrupt handler reads, and code in IRAM | Internal | `IRAM_ATTR`, `DRAM_ATTR` |
| A buffer a flash write reads — the index copy's 4,096-byte bounce, since the write turns off the cache PSRAM sits behind | Internal | `MALLOC_CAP_INTERNAL \| MALLOC_CAP_8BIT` in `index_cache_flash.cpp`, freed after the write |
| A stack that must be internal (next table) | Internal | `xTaskCreate`, with a comment saying why |
| The frame buffers: the render, the one-bit frame, the scan's masks and counts | PSRAM | `display.cpp`'s `Allocate`; the bus copies a chunk at a time into its DMA chunks |
| Every other task stack | PSRAM | `xTaskCreateWithCaps(..., MALLOC_CAP_SPIRAM \| MALLOC_CAP_8BIT)`; a task that ends itself calls `vTaskDeleteWithCaps(nullptr)` |
| LVGL's objects, styles, text and decoded images | PSRAM first | `lv_mem_psram.cpp` (§7) |
| TLS: mbedTLS's buffers and its certificates | PSRAM | `CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC`; `DYNAMIC_BUFFER`, `DYNAMIC_FREE_CONFIG_DATA` and `DYNAMIC_FREE_CA_CERT` free them once a handshake ends |
| A large static | PSRAM | `EXT_RAM_BSS_ATTR` (§7) |
| Any other `malloc` or `new` of 512 bytes or more | PSRAM first | `CONFIG_SPIRAM_USE_MALLOC`, `CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL=512` |

- **Ask for internal RAM by its capability, never by "internal if there is room"** — a fallback hides the cost until
  the day internal RAM runs short.
- **Every explicit internal allocation says why in a comment** that cites this section.
- **A static container that may stay empty is one that allocates nothing until used.** An empty `std::deque`
  allocates at static init, before any element: its small map of block pointers goes to internal RAM. A `std::list`
  or `std::vector` allocates nothing until its first element (the model's held outcomes, `model.cpp`).

### Task stacks

**A stack goes in PSRAM unless its task writes or reads flash or enters light or deep sleep.** A flash operation, an
NVS read or write among them, suspends the cache that PSRAM is read through, and so does a sleep; ESP-IDF checks the
caller's stack before each (`esp_task_stack_is_sane_cache_disabled`), so a task that makes one needs an internal
stack. A flash read counts as a write here. Reading the app's own rodata, such as the setup page's files and the
fonts, is an ordinary cache read and is safe.

| Task | Stack | Where | Why |
| --- | --- | --- | --- |
| LVGL's (`esp_lvgl_port`) | 8,192 | Internal | The screens' actions save to NVS on it; power-off writes the index's copy to the flash on it (§12), and its deep sleep starts there |
| `bench_console` | 4,096 | Internal | `clock set`, `welcome unset`, `index forget told` and `gemini key` write NVS |
| `wifi_transition` | 8,192 | Internal | Saves and forgets networks in NVS |
| `portal_save` | 4,096 | Internal | The setup page's key save and delete, its time's zone and clock, and its language write NVS; made for one save and gone after it |
| `wifi_callbacks` | 6,144 | Internal | Runs the listeners' code; none writes NVS today, and internal keeps a listener free to save |
| `time_sync` | 6,144 | Internal | Commits the clock's source to NVS |
| `auto_sleep` | 8,192 | Internal | Enters light sleep, which suspends the cache |
| `main` | 8,192 | Internal | ESP-IDF's; the boot reads NVS on it |
| `live_status` | 8,192 | PSRAM | The card and its check, the battery and the screens under LVGL's lock; Vibe check redrawn after a listing reads a new idea on show's words from the card (§12) |
| `gemini_auth` | 8,192 | PSRAM | The key is a RAM copy |
| `transcription`, `summary` | 8,192 each | PSRAM | The key is a RAM copy; the clip is in PSRAM, the summaries and each source's words on the card. `summary` runs the check of the card when one is due as it lists its sources, and Home is then filled on it (§12) |
| `storage` | 6,144 | PSRAM | The SD card, never the flash |
| `arc_load` | 4,096 | Internal | Reads a card's index from the flash for a check, which waits for it (§12, The index in the flash); a flash read turns off the cache PSRAM sits behind; priority 2. It kept 2,344 B never used at the least, reading an index of 209 recordings (`[MEAS]` 2026-12-31, a V1.0) |
| `arc_cache` | 4,096 | Internal | Writes the index's copy to the flash, and a flash write turns off the cache PSRAM sits behind; priority 1. It kept 2,064 B never used (`[MEAS]` 2026-12-31, a V1.0) |
| `arc_move` | 6,144 (`kCardTaskStack`) | PSRAM | Archive's moves: the SD card only, never the flash; priority 2 |
| `arc_scan` | 6,144 (`kCardTaskStack`) | PSRAM | Scan files' reads: the SD card only, never the flash; it also fills Home under the LVGL lock when the event handler is told (§12, Scan files); priority 2. It kept 2,436 B never used at the least, over scans of 214 recordings (`[MEAS]` 2026-12-31, a V1.0) |
| `record_capture`, `mic_record` | 4,096 each | PSRAM | I2S into PSRAM |
| `epaper_scan` | 4,096 | PSRAM | The panel bus, through its DMA chunks |
| `eink_input` | 3,072 | PSRAM | GPIO and the GT911 over I2C |
| `buzzer` | 2,560 | PSRAM | LEDC and `esp_timer` |
| `httpd`, `portal_dns` | 8,192, 3,072 | PSRAM | RAM state and the page's rodata; a route that saves must hand its write to an internal task |
| `hw_test_pages` | 4,096 | PSRAM | The bench build only: pushes and pops screens under LVGL's lock |

- **A task in PSRAM that ends itself costs a little internal RAM at its end** — `vTaskDeleteWithCaps(nullptr)` makes a
  short-lived cleanup task in internal RAM to free the stack, and aborts if it cannot (ESP-IDF 6.1.1's
  `idf_additions.c`). The stress walk's low shows whether that moment ever comes near the floor.

- **A driver's interrupt must not be IRAM-flagged while a PSRAM-stack task keeps that driver's transactions on its
  stack.** The shared SPI bus is the case: `epaper_scan`, `storage`, `live_status`, `summary`, `arc_move` and `arc_scan` hold
  `spi_transaction_t`s on PSRAM stacks, and the SPI master's interrupt reads them. With no `ESP_INTR_FLAG_IRAM` it is
  masked during a flash write, so `InitSharedSpi` never sets the flag.

ESP-IDF's own tasks keep ESP-IDF's placement: `esp_timer`, the Wi-Fi driver, lwIP's `tcpip`, the IPC tasks and the
default event loop.

### Measuring

**The boot log, two bench console words and the stress walk read internal RAM and every stack.**

- **The boot logs internal RAM after each phase**: `heap after the board|the glass|the services|the boot: internal N
  B free, largest block N B, least N B; PSRAM N B free`, then the main task's stack never used.
- **The bench console reads it at any time**: `heap` prints internal RAM's free, its largest block and its least,
  since boot or since `heap mark`, with PSRAM's free. `stacks` prints every task's stack never used and where it lives
  (`CONFIG_FREERTOS_USE_TRACE_FACILITY`).
- **The least since boot is the sum of each region's own low** (`heap_caps_get_minimum_free_size`), so it reads lower
  than any one moment. `heap mark` opens a window
  (`heap_caps_monitor_local_minimum_free_size_start`) for the least of one walk.
- **`tests/bench/stress_walk.py` walks it on the device**: every screen by `route`, keys on each, the access point
  on and off, `heap` after each loop and `stacks` at the end. It fails on a panic, a leak or a floor crossed
  (the render-perf skill's RENDER_PERF §9).

### What the placement gives back

**On a V1.0 joined to Wi-Fi, internal RAM keeps about 170 KB more free than a baseline build that put buffers and
stacks internal first, and its largest block is seven times larger** (`[MEAS]` 2026-12-25, the same `stress_walk.py`
walk on both builds, shipping configuration, 10 loops).

| Internal RAM | Baseline build, internal first | This placement |
| --- | --- | --- |
| Free after the glass starts | 133,563 B | 290,335 B |
| Free after the boot, least since boot | 58,179 B, 39,720 B | 227,199 B, 195,168 B |
| Free after the join, least since boot | 65,707 B, 6,160 B | 235,619 B, 192,808 B |
| Largest block, through the walk | 20,480 B | 151,552 B |
| Least over the walk's 10 loops | 62,343 B | 232,635 B |
| Free after loop 10 against loop 1 | 696 B lower | 396 B lower |

- **Refresh times are unchanged within 7 ms** — partial median 517 ms against 515, longest 673 against 666, full
  1,583 against 1,581: the frame buffers in PSRAM cost the glass nothing a person sees.
- **The access point and its setup page take about 3.5 KB more off the walk's least** — 229,159 B on the bench build's
  walk with the access point cycled every 3 loops, the largest block still 151,552 B.
- **The tightest stacks are ESP-IDF's and LVGL's** — `ipc0` 388 B never used, the idle tasks 752 B, LVGL's task 840 B
  after the walk (864 B on the baseline build), each where this section puts it.

---

## 12. Recordings at scale

**The Sticky lists the recordings from an index it keeps, checks the card against it with one listing of the folders,
and reads a recording's own files only when they are asked for.** Nothing reads the whole card but Scan files, which
the person starts. Notes, To-dos and Follow-ups are each built in under 0.9 s at every count measured, and a save
takes at most 1.5 s. The Sticky never moves a recording by itself: Archive in Settings moves those older than the
newest 100, the open ones apart, to a folder on the card that nothing on the Sticky reads (Archive, below). Each cost
comes from the code's shape.

- **A list builds only the rows near the page shown.** `widgets::SetTimeline` keeps a copy of every recording, its
  words in LVGL's heap (§11), with no bound on their number. 999 rows cost 145 KB of that heap, against 5.2 MB with
  a row built for every recording (`[HOST]` 2026-12-29). It builds rows for five pages at most, at any count: the page shown, its two
  neighbours, and the first and last pages, where the walk wraps (`components/widgets/include/widgets/timeline.h`).
  A page turn builds what comes into that window and deletes what leaves it. A row costs about 30 to 60 ms to
  build: with a row for every recording, Notes at 67 rows took 3.7 s, and at 71 held LVGL's task past the 5 s task
  watchdog (the first walk, below).
- **The boot takes the index from the flash and checks the card against it before any screen** (`StartCard` in
  `live_model.cpp`; The check of the card, below). Nothing is read behind Home.
- **A recording shown whole reads its own words from the card as it is shown**, one file in one hold of the bus,
  never a listing (`archive::ReadTranscript`; FOLLOUP_UI_PORT §19, Whole words, has who reads, when, and the
  measured times). The read is never retried after a remount, so a bad file never costs a check of the card. The index
  holds a snippet of each transcript, more than a row shows and never the whole (`archive::SnippetOf`).

A list keeps up with the card: the listing that holds a new clip comes a median of 0.97 s after its save, over 75
saves at 127 to 203 recordings (`[MEAS]`, the run's board log), against 14 s at 110 with a rescan after each write.

Free memory falls with every clip kept. At each boot's last checkpoint, internal RAM falls about 175 B a clip and
PSRAM about 1.2 KB, both measured with whole transcripts in the index. Each boot's first listing after a write also takes about 104 B of internal RAM a recording on the
card (What is open). Nothing on the glass overlaps or is cut:
every list pages its rows, and only its counter grows ("1 of 40").

### The check of the card

**One listing of the card's folders, with no file opened, tells whether the card is as the index says**
(`archive::CheckCard`; `[P]` 2026-12-30, "A quick check at boot is ok if it's quick").

The index holds, in PSRAM, each recording's metadata, its transcript's snippet, and the size and date of its `.json`
and `.txt`. Every write brings it in step and takes the counts from it, so a listing after a write reads the index and
not the card (`recording_archive_service.h`; FOLLOUP_UI_PORT §19, Rules, rule 3).

| On the card | What the check does |
| --- | --- |
| A recording as the index has it | Nothing: its files are not opened |
| A recording whose files changed | Reads it again, in a second hold of the bus. It reads eight at most (`kMostChanged`), beside those a write left to it; the rest keep their old stamps, so the next check finds them |
| A recording the index lists, gone from the card | Leaves the index |
| A recording the index never had | Is left out, and only counted in the log: Scan files alone brings it in |
| A file that is there and cannot be read | Keeps what the index has of it, or nothing, and is left to the next check (`kUnreadStamp`). Those the index has take only the places of the eight that other changes leave, first by name |
| A `.json` that reads and holds no metadata | Its recording leaves the index, as in Scan files |

- **It runs at the boot, as a card is put in, and after a failed format.** The boot's runs on the main task before any
  screen; the others on the status task. One that is due can also run on `summary` or `arc_move`, as a summary lists
  its sources or Archive starts.
- **It is due after a wake and after a write the index could not follow.** `InvalidateIndex()`, from `live_sleep.cpp`,
  asks for it after a light sleep: a card swapped while the chip sleeps reads in at both ends and is never remounted.
  A write that fails, or lands with no index of the card, asks too, and its recording is then read whatever its stamps
  say. The status task hears of it at its next 2 s poll (`TakeCheckAsked`) and lists the card, which runs the check.
- **One check runs at a time**, never on LVGL's task, since it can wait for another. A recording written meanwhile
  keeps what the write gave it.
- **A check that fails leaves the index it has in use, still to be checked.** With no index of the card, Home shows no
  counts and Archive answers "Couldn’t archive. Try again." and asks for the check.
- **The index stands for one mount of one card.** `storage_service::MountGeneration()` counts every mount and unmount.
  After another mount the check takes up the index in RAM when it is that card's, else the card's copy in the flash,
  else an empty one. A card swapped between two of the status task's card polls, with no mount between, is the one
  case it cannot see: the old card's rows stay until the next check. Read from the code.

What it costs, on a V1.0 at 209 recordings, with the bench build (`[MEAS]` 2026-12-31):

| What | Time | Runs |
| --- | --- | --- |
| The index read from the flash | 11 ms | 7 boots |
| The boot's check, nothing changed on the card | 137 ms | 7 boots |
| A check while the Sticky is in use, after `index forget` | 179 and 181 ms | 2 |
| The boot's check of a card not seen before | 133 ms | 2 boots |
| From the reset to Home's first frame whole on the glass, 1.58 s of it the refresh | 4.75 s; 4.72 s with a card not seen before | 7 and 2 boots |

### A card not seen before

**A card the Sticky has no index of is treated as empty until the person scans it** (`[P]` 2026-12-30: "A card the
sticky has never seen should be treated like an empty card"). Its recordings stay on it untouched, and new ones are
saved beside them and listed. A restart after such a save is the exception (What is open).

- **One toast says so, once a card:** "Recordings on the card." then "Scan files in Settings." (`[P]` 2026-12-30, "One
  toast per card"; FOLLOUP_UI_PORT §15, Archive recordings, has when it waits). An empty card says nothing.
- **The cards told are kept through restarts** in NVS `app_state/scan_told`: the identities of the last eight, the
  newest first (`unseen_card.h`). A card whose serial does not read is told once a boot and not kept.
- **A card is unseen** when it holds recordings and neither RAM nor the flash has its index: one filled elsewhere, one
  whose copy lost its slot to eight others, or one formatted elsewhere since. A copy in the flash that is damaged
  counts as none. When the task that reads the flash cannot start, the check fails instead, and says nothing of the
  card.
- **Its old summaries are not shown either** (`summary_service::RefreshCachedSummaries`), as they are of recordings the
  lists do not hold. The status task reads them within 2 s of a Scan files that lists the card. One summarized
  meanwhile takes the place of that kind's old one on the card, and shows until the card is taken out; put back, it
  shows again once scanned.
- **Recordings copied onto a known card** on a computer are not listed and not told, only counted in the log. Scan
  files brings them in.

### The index in the flash

**The flash's `idxcache` partition keeps a copy of the index for each of the eight cards used last, so a boot has its
card's index with no file read** (`index_cache.h`; `partitions.csv`, 8 MB at `0x1800000`). The person's direction of
2026-12-30: "treating the 32mb flash as a fast load drive while SD for storage" (`[P]`). The card stays the record.

| What | The rule |
| --- | --- |
| How it is read | By the check, when RAM holds no index of the card mounted, on a task made for the read, `arc_load`: a flash read turns off the cache PSRAM sits behind, and checks run on tasks whose stacks are there. |
| What it holds | The index as it stands — each recording's folder, id, metadata, snippet and its two files' sizes and dates, encoded by `recording_archive_service.cpp` with no counts, which a load derives from the index (`CountIndex`), and checked by a CRC over the whole: 27,798 B at 208 recordings, about 134 B a recording (`[MEAS]` 2026-12-31). A half holds 508 KB: with every snippet full, about 3,000 recordings in one-byte characters and 1,500 in four-byte ones `[D]`. |
| Whose it is | One card's: `storage_service::CardIdentity()`, a hash of the card's CID, its capacity and its volume's serial number, read at mount. A format makes a new serial from the date and time, so a card formatted elsewhere is a card not seen. With the clock not set, two formats can make the same one. A serial that does not read gives identity 0, for which no copy is loaded or kept. A copy for another card is never loaded. |
| Which cards | Eight, 1 MB each (`kCards`; `[P]` 2026-12-30, "8 cards (Recommended)"). A card with no copy takes an empty slot, else that of the card used longest ago, told by one sequence over all the slots. A card put back in and loaded is saved again when another was used since, so it is not the next to lose its slot. |
| How it is written | Into the half of the card's slot not holding its newest copy: erased a sector at a time, then the copy written, then its header last, with the sequence, length, card and both CRCs. A power cut part way leaves the other half whole, and the next boot loads it. When the slot was just taken from another card, that half is the other card's, so the card is one not seen before. |
| When it is written | Each change to the index marks the copy due; the `arc_cache` task writes it once no change has come for 3 s (`kCacheQuietUs`), so a run of marks writes once. A new recording waits for no quiet: its copy is written as soon as the index has it (`s_cache_now`; `[P]` 2026-12-31), from the save or, with no index of this mount, from the check after it. After a restart no check brings in a recording the copy lacks. A write the flash refuses stays due for the next change. Power-off writes a change still due before the chip can lose its rail (`archive::FlushCache`, on LVGL's task). Both stacks are in internal RAM, and the copy goes to the flash through a 4 KB internal buffer: a flash write turns off the cache PSRAM sits behind. Format SD clears the formatted card's copies and no other card's: under the identity it had before, when the index was that card's, and under its new one. |

**A recording is safe from a power cut about 0.2 s after its save is told**, with a reset of the board standing for
the cut (`[MEAS]` 2026-12-31, a V1.0, five saves at 209 to 213 recordings):

| What | Measured |
| --- | --- |
| The write, which starts before the `record: saved` line | 387 to 410 ms, whole 85 to 205 ms after that line; 379 to 399 ms at 208 recordings, with no save beside it |
| A reset once the copy was whole | Three saves, each listed at the next boot |
| A reset inside the write | One save: the copy before it loaded whole, and the recording was left out until Scan files |
| A save, with the write running beside its end | 1,057 to 1,412 ms; 505 to 972 ms on the build of 2026-12-29, at 197 to 203 recordings |

### Archive

**Archive moves the recordings older than the newest 100, the open ones apart, to `archive/<YYYY-MM>/` on the card,
only when the person asks** (`archive::StartArchive`; `kKeptRecordings` in `recording_archive_service.h`). The person's
rules of 2026-12-30 (`[P]`): "Don't automatically archive the recordings let the user do it", and of the brief
archive_ux1.md (kept outside the repo), "Newest 100 + open" and "Card folder, not shown". Nothing on the Sticky reads the archive folder; a
person reads it on a computer.

| What | The rule |
| --- | --- |
| Why it helps | Each file is opened by name, and FAT searches a folder from its start. One folder holds every recording's three files, so reading n recordings costs about n². A count that opened every `.json` took 66 ms at 10 recordings, 1.7 s at 106 and 5.5 s at 203 (`[MEAS]` 2026-12-29, the walks' `card_after`). Archive bounds n for each write, which finds its files by name, and for Scan files, which finds them in the sectors it keeps (Scan files). |
| What stays | The newest 100 in the lists' own order (`recording_archive_service::Newer`), and every older open to-do and open follow-up (`Archivable`). One marked done may go, in whichever list it was marked (`Done`). So what goes is what the lists show last: recordings saved with no clock, then the oldest with one. |
| How | On its own task, `arc_move`, five recordings a hold of the bus (`kArchivePerHold`), oldest first, telling its handler before each hold after the first, then how it ended. 55 recordings moved in 42.1 s, in 11 holds that grew from 3.0 to 4.6 s as the target folder filled; holds of ten had grown from 3.3 s to 12.2 s (`[MEAS]` 2026-12-30, the V1.0's bench words, at 206 recordings and in the restore of 106). |
| Where | `archive/<YYYY-MM>/` from the recording's local date, or `archive/undated/`, so no folder holds more than a month. |
| A power cut part way | Each hold writes its moves to `archive/moving` first and removes it once every move moved or was refused; a failed move keeps it. The next check of the card finishes the moves it names (`FinishMoves`), refusing one whose file is already in the archive, and removes the journal only when none failed. |
| A move refused | A file of that name is already in the archive, as one copied back on a computer can be. The recording stays in the lists with no message, the rest still move, and it is not picked again this boot (`s_refused`). Archive ends as done with what moved, "Archived N recordings", or as nothing to archive when every pick was refused (`[P]` 2026-12-30, "Report what moved"): after "Try again for the rest." the retry would find nothing to move. |
| A move that fails | The files moved are put back, Archive stops, and a check of the card is due. It ends as stopped part way when some had moved, else as failed. |
| No card | A card pulled after the press ends the Archive as no card, never as failed. The handler is called with `s_mutex` let go. |
| The check before it | Archive checks the card first when a check is due, and ends as failed when that fails. A file that does not read never holds it. |
| The bench | `index count`, `index archive` and `index restore` in the bench build count, run and undo Archive with no Settings button (`index_bench.h`); restore, the bench's alone, moves every archived recording back and, when any moved, starts a Scan files, which lists them. `index forget` asks for a check as a wake does, and `index forget told` erases `app_state/scan_told`, so the next boot tells again of a card not seen before. `index scan` lists the recordings and todos folders with FatFS's own `f_readdir` (`storage_service::ListFolder`), one hold of the bus each and no file opened, and says how long each took and how many entries gave a size and a modified date. In the same hold it finds the folder's first and last file again by name with `f_stat` (`storage_service::StampOnMounted`), as opening a file would, and says how long each find took; it changes nothing on the card. FatFS searches a folder from its start, so a file found by name costs more the later it sits. At 208 recordings, the `recordings` folder listed 429 files in 86.3 to 88.0 ms, its first file found in 1.7 to 2.2 ms and its last in 67.3 to 72.4 ms. Todos listed 195 in 38.9 to 42.7 ms, its first found in 1.6 to 2.0 ms and its last in 31.4 to 31.6 ms. Every entry gave a size and a modified date; the first file's date read 2026-12-30 in recordings and 2026-12-29 in todos. The recordings folder's hold of the bus logged 156 to 162 ms; the todos hold stayed under the 100 ms the card logs from (`[MEAS]` 2026-12-30, the V1.0, the bench build of df11276 with this change, three runs). |

**The reads and tasks behind Settings' Archive recordings** (`live_model.cpp`; what the screen shows and says, and
when the news is told: [FOLLOUP_UI_PORT §15](FOLLOUP_UI_PORT.md#15-how-settings-is-built)):

- **Opening Settings reads no card.**
- **The count comes from the index**, a check due or not, so a press after a wake or a boot has it at once. It is
  unknown only with no index of the card: a card whose first check failed or still runs. The press then says
  "Couldn’t archive. Try again." and asks for a check (`ArchivableNow`), which the status task runs within its 2 s
  poll.
- **The yes holds input** (`lvgl_display::HoldInput`) and calls `archive::StartArchive` once the wait's frame is
  whole. A recording waiting to be saved fails it at once.
- **The status task lands each count and the outcome** under the display's lock.
- **`folloup::NothingResponds()` covers a format, an archive and a scan from Settings** for Record, the wake word, `route` and sleep.
- **The news' last mark is NVS `app_state/arch_told`**, a u8 of the mark over 25, read at `kBoardUp`
  (`archive_rules.h`).

### Scan files

**Scan files reads every recording on the card again and makes the lists match the card, all or nothing: they change
only once the whole card is read** (`archive::StartScan`, `StopScan`). Settings' Scan files starts and stops it
(FOLLOUP_UI_PORT §15, §19), and on the bench build so does `index scan files`. The person's choices of 2026-12-30
(`[P]`): "Yes, with Stop" and "Match the card".

| What | The rule |
| --- | --- |
| How | On its own task, `arc_scan`: the names in one hold of the bus, so the total is known before the first report, then the recordings in holds of about 0.9 s (`kScanHoldUs`), resting 50 ms after each. The handler may hold the next one back: Settings' waits for a V1.0 scan preset's scans, 1.5 s at most (FOLLOUP_UI_PORT §19, Scan files' live side). A hold is timed, not counted, as a recording takes longer to read the further into a folder it sits. The scan's own handler hears `read` of `total` before each hold, then once how the scan ended. |
| How a file is found | FatFs reads a folder from its start for each name, one 512-byte sector at a time. So the scan keeps the sectors it reads in PSRAM (`storage_service::CachedReads`), and a folder is read once. It holds 512 KB, the entries of more than 1,000 recordings, and reads up to eight sectors at once while a folder is read in a row. |
| When what it keeps is dropped | When any other operation took the card between two of its holds, at a remount, and at any read that fails, so a card that stopped answering is never taken for one whose files are there. A write drops only the 4 KB it lands in. Outside the scan's holds ESP-IDF's own disk is under FatFs, so every other operation reads the card as ever. |
| What it reads | `recordings/` and `todos/`, never `archive/`. It writes, moves and deletes nothing on the card, so a move that `archive/moving` names stays for the next check to finish. |
| Why in holds | One hold for a whole read keeps the glass still until it ends: 15.2 to 15.7 s at 206 recordings with no sectors kept (`[MEAS]` 2026-12-30, the V1.0). With them a fuller card would still hold the glass for many seconds (below). In holds the glass and keys work between them (`[P]` 2026-12-30, "Read in holds (Recommended)"). |
| What becomes the index | What it read, built aside and swapped in at the end. A recording written meanwhile keeps what the write gave it (`s_touched`). The flash's copy is written, and the archive's event handler, which redraws Home and the lists, is told, only when something changed, no index stood or the card was one not seen before. |
| What leaves the lists as they were | Stop, a card that fails, a card pulled or remounted, and a scan overtaken: a check asked for while it read, as by a write the index could not follow (`s_scan_stands`). |
| Stop | Read between two recordings, inside a hold too, so it waits for one recording at most. |
| A file that does not read | A `.json` on the card that will not read, or holds no metadata, is counted and skipped. When not one recording reads, the scan failed, and is never told as an empty card. A transcript that will not read costs the recording its words alone: it takes the snippet the index held for it on this card, or none. |
| With other work | It waits for a check that is running to end first. A scan and an Archive each refuse to start beside the other. The card reads as busy in every hold and not in the 50 ms rests. From Settings, input is held from the press to the outcome, so no recording, chord or sleep starts in a rest either (FOLLOUP_UI_PORT §19, Scan files' live side). From the bench's `index scan files` a hold of OK to record or the chord is refused in a hold and goes through in a rest, and auto-sleep waits for the scan to end. |
| A card pulled | Told as gone (`kPulled`, or `kNoCard` as it starts), never as failed: card detect is read as the scan ends, since a pulled card stays mounted until the status task's next poll, up to 2 s later (`CardGone`). Archive asks the same. |

**From Settings, a scan of 214 recordings takes 1.7 s on a V1.0** (`[MEAS]` 2026-12-31, six scans, bench and shipping
builds): three holds, the longest 0.91 s. The V1.0's times here are under `P6 Clean-up`, which drew by scans.

- **The sectors it keeps are what make it short.** By the bench's `index scan files`, the same V1.0 and card took
  17.5 and 17.7 s with none kept, and 1.87 to 1.89 s over six scans with them (`[MEAS]` 2026-12-31).
- **At 1,000 recordings it takes about 25 s** (`[D]`). Each name is still looked for from its folder's start, in
  the sectors kept, so that part grows with the square of the count. It is taken as 0.95 s of the scan of 214, half of
  the bench's 1.9 s, so 22 times that at 1,000: 21 s. The rest grows with the count, to about 4 s.
- **Under a scan preset, the wait for the panel matters on a long scan.** The bench's word does not wait. On a scan of 17 s, with no
  sectors kept, its clean-up refresh came 11 to 13 s after a press, against 3.4 to 5.3 s with no scan running (two presses each). "Stop" never
  took a press there (`[MEAS]` 2026-12-31, four presses in three scans).
- **Stop ended a scan 10 to 135 ms after its press** (`[MEAS]` 2026-12-31, eight presses, with no sectors kept).

### What the stress walk measured

**With a row built for every recording and a rescan after each write, Notes took 4.5 s to build at 76 notes and
ideas, and twice held LVGL's task past its watchdog**. The walk ran on a V1.0, on the shipping build
of 8ee7f29 with that day's working tree (`[MEAS]` 2026-12-29). `tests/bench/feature_walk.py`'s stress phase recorded 104 clips by voice, on a card
that held the tour's 10 already. Its clips
are a third each Note, To-do and Idea, every one transcribed and every fourth made a follow-up. The phase recorded 96
clips in 69.5 minutes, then 4 and 4 more by `--resume` on that tree as it stood for the hand-over.

- [feature_walk/walk.json](feature_walk/walk.json) holds the checkpoints, saves, transcriptions and each run's own
  stop, the earlier runs' under `earlier_runs`.
- [feature_walk/stress/](feature_walk/stress/) holds the frames.
- The bus holds, refusals and every stack are in the board's log and `stress.csv` under `build/bench/feature_walk/`,
  which git does not keep.

| On the card | 10 recordings | 50 | 100 |
| --- | --- | --- | --- |
| Rows in Notes, To-dos | 7, 3 | 34, 16 (clip 40) | 67, 33 (clip 90) |
| Notes built, from the route word to its answer | 215 ms | 1,223 ms | 3,661 ms |
| To-dos built | 137 ms | 533 ms | 1,343 ms |
| Vibe check built | 96 ms | 97 ms | 113 ms |
| A save, median of 16 clips: 1–16, 33–48, 81–96 | 515 ms | 1,044 ms | 2,420 ms |
| A transcription, median of the same 16 | 5.8 s | 6.8 s | 8.6 s |
| Internal RAM free, largest block | 226,559 B, 147,456 B | 216,355 B, 129,024 B | 206,463 B, 108,544 B |
| PSRAM free | 6,989,024 B | 6,963,748 B | 6,926,960 B |

- **Two runs stopped on the task watchdog, opening Notes.** At 71 notes and ideas, and at 74, LVGL's task held CPU 1
  past 5 s, building the rows and moving focus into them (`widgets::SetTimeline`), while the card held the
  bus for 5.3 and 5.5 s. The route answered 5 to 7 s after its push. With `CONFIG_ESP_TASK_WDT_PANIC` off, the
  board ran on, with no panic and no reset.
- **The third run reached its 104 clips.** Notes at 76 answered in 4.5 s and the watchdog stayed quiet. So the
  build alone runs near 5 s, and a long hold of the card over it takes it past.
- **A save took 2.6 to 3.1 s at 106 to 114 recordings**, against 380 ms at 10.
- **Record refused 54 holds with "Wait for SD activity to finish".** A person hears it as the error sound alone
  (`RecordStart::kNotNow`). The walk holds OK as soon as the last clip's transcript is saved, so a person spacing
  their thoughts meets it less often.
- **The card held the bus 621 times in the first run**, median 592 ms and longest 5,314 ms. The listing took a
  median of 1.9 s and at most 12.0 s there. In the two resumed runs, at 106 to 114 recordings, it took 4.7 to 14.1 s.
- **The stacks did not move.** LVGL's task kept 776 B never used at its lowest, the idle tasks 752 and 756 B, and
  `ipc0` 388 B. No refresh failed. In the first run, under `P6 Clean-up`, clean-ups took a median of 658 ms, and 40 of 509 took a second
  or more.
- **Gemini never refused**: 104 of 104 transcripts saved, from 5.2 to 15.8 s, with no rate limit.

### What the stress walk measured after lazy rows and the index

**With lazy rows and the index, a list's build held flat from 114 recordings to 203, and a save's median halved to
699 ms** (`[MEAS]` 2026-12-29, the V1.0). The same stress phase recorded 100 clips more, on the card the first walk
left at 114 recordings. It kept 85, 31 Notes, 27 To-dos and 27 Ideas, with 21 follow-ups; 14 too quiet to be
speech, and clip 27 the one interrupted. With 4 Notes the bench's microphone checks saved, the card held 203.

- **The builds:** clips 1–21 ran on image a84f5d3cd455, and clips 22–100 on b5552f567f4f. Both already followed
  each write in the index; they kept whole transcripts in it and no copy in the flash.
- **The runs:** eleven, by `--resume`, each ended by a reset of the board that reads its boot. Two stopped on three
  quiet clips in a row, one on an interruption, and none on a refused hold. At the Mac's volume of 44, only the Samantha
  voice reached the board loud enough, so clips 25–100 used it alone.
- [feature_walk/after_fixes/walk.json](feature_walk/after_fixes/walk.json) holds the checkpoints and each run's
  stop, under `earlier_runs`.
- [feature_walk/after_fixes/stress/](feature_walk/after_fixes/stress/) holds the frames at most runs' start, at clip
  50 and at clip 100.
- The save-to-listing times, the page turns and the refused hold are from the board's log and the bench run's own
  timing, which git does not keep.

| Built, from the route word to its answer | At clip 0 | Median of 30 checkpoints | Most | First walk, at 114 recordings |
| --- | --- | --- | --- | --- |
| Notes | 312 ms | 368 ms | 460 ms | 4,470 ms |
| To-dos | 411 ms | 445 ms | 487 ms | 1,655 ms |
| Follow-ups | 409 ms | 477 ms | 877 ms | 1,089 ms |
| Vibe check | 111 ms | 107 ms | 118 ms | 117 ms |

- **A list's build holds flat as the card fills.** Notes held 312 to 460 ms from 114 recordings to 203.
- **A save took a median of 699 ms, from 376 to 1,154 ms**, over 85 clips, against a median of 1,335 ms and at most
  3,086 ms in the first walk.
- **The listing after a write took a median of 153 ms and at most 342 ms** in the last run, at 197 to 203
  recordings; each run's median lay between 90 and 168 ms. The listing that held a new clip came a median of
  0.97 s after its save, and at most 1.70 s, over 75 saves.
- **A page turn took about 4 s at 203 recordings** under `P6 Clean-up`, from the key's answer to the end of its clean-up refresh, the
  same as at 114 (3.97 s). About 2 s of it is the rest before the clean-up and about 0.66 s the clean-up; the
  rest is not broken down. One turn
  at Notes' row 70 took 6.0 s; no turn on the last page is measured.
- **Record refused one hold**, while a transcription ran.
- **No watchdog and no panic in any run.** LVGL's task kept 776 B never used at its lowest, as in the first walk.
  In the last run, under `P6 Clean-up`, clean-ups took a median of 662 ms, and partial refreshes 520 ms.
- **Gemini never refused**: it transcribed every clip kept, in a median of 6.4 s and from 5.4 to 9.6 s.
- **Memory steps once a boot, then falls slowly.** Each boot started with 215,619 to 222,867 B of internal RAM
  free. Its first listing after a write took 13.9 KB at 133 recordings and 21.1 KB at 197. After that step, free
  internal RAM fell 190 to 350 B a clip within a run, against about 225 B in the first walk. At the last checkpoint
  of each boot, from clip 21 to clip 100, it fell from 208,263 to 194,431 B and the largest free block from
  106,496 to 77,824 B.

### What the stress walk measured on a V2.0

**A V2.0 kept and transcribed 104 of 104 clips in one run of 43.1 minutes, with no panic and no watchdog report**
(`[MEAS]` 2026-12-31, shipping image 7ebacf0f3bdb, commit 880fdec). That stress phase followed a format of the card
from Settings and a tour of 10 clips. After it the card held 114 recordings, all listed at the next boot. The
console's words pressed every key and took every frame; nobody touched the glass.

- [feature_walk/v2/walk.json](feature_walk/v2/walk.json) holds the checkpoints, saves and transcriptions.
- [feature_walk/v2/](feature_walk/v2/) holds the tour's frames, and
  [feature_walk/v2/stress/](feature_walk/v2/stress/) the stress phase's. A frame is the screen's buffer, not the ink.
- The board's log and `stress.csv` are under `build/bench/feature_walk_v2/`, which git does not keep. Scan files' times
  and the voice are from the bench run's own report, and in neither file.

**The table compares the two boards only loosely.** The runs differ in the card's fill and in the Mac's voice.

| Measure, `[MEAS]` | V1.0 after its fixes (2026-12-29) | V2.0 (2026-12-31) |
| --- | --- | --- |
| Recordings on the card | 114 to 203 | 10 to 114 |
| Clips kept | 85 of 100 | 104 of 104 |
| A save, median (range) | 699 ms (376 to 1,154) | 543 ms (348 to 870) |
| A transcription, median (range) | 6.4 s (5.4 to 9.6) | 5.76 s (5.11 to 7.58) |
| Listing after a write, median and most | 153 and 342 ms (last run) | 72 and 1,580 ms |
| Notes built, median and most | 368 and 460 ms | 421 and 1,446 ms |
| To-dos built | 445 and 487 ms | 472 and 693 ms |
| Follow-ups built | 477 and 877 ms | 544 and 1,598 ms |
| Vibe check built | 107 and 118 ms | 118 and 412 ms |
| Partial refresh, median | 520 ms (last run) | 394 ms |
| LVGL task's stack never used, lowest | 776 B | 760 B |

- **The long answers are not broken down** `[?]`. Some lists took 0.6 to 1.6 s to answer their route word, and five
  listings took 970 to 1,580 ms. A timing of each part of those answers would settle it.
- **A full refresh took a median of 1,166 ms** in the stress phase.
- **The card held the bus for at most 652 ms**, over the tour and the stress phase.
- **Memory:** free internal RAM fell from 224,323 to 200,487 B, and the largest free block from 147,456 to
  100,352 B. The lowest stack margin is `ipc0`'s, 372 B; LVGL's task fell to 760 B.
- **Nothing refused a hold, and the log holds no `E` line and no unasked reset.** Gemini transcribed every clip.
- **"Hey Sticky" started a recording on the first try, 2 of 2**, said by one Mac voice, Samantha, at volume 44.
- **Scan files found the card's 216 recordings in 2.09 s**, 2.23 s from the press, with none unread. "Stop"
  took no press; it could from 1.63 s after the press on Scan files. This board held no index of that card, and
  the scan ran before the format.
- **Scan files read the 114 recordings in 0.80 s**, in two holds, 2.14 s from the press.
- **Not seen:** the toast for a card not seen before, the format's outcome toast and its time. Nobody looked at the
  glass.

### What is open

**These items are open.**

| Item | Status | Unblocked by |
| --- | --- | --- |
| Scan files at 1,000 recordings, timed: only 214 have been scanned with the folder's sectors kept (Scan files) | Open | A scan of a card that holds 1,000 |
| Recordings on a known card that the index lacks, with no toast to say so: copied there on a computer, or saved as the power was cut, before the flash's copy with them was whole (The index in the flash). The log alone counts them (The check of the card). A card not seen before counts as known after a restart once anything is saved on it, so one restarted before its toast showed is never told of, and its old summaries show again | Open | The person's word on telling of them |
| How much of a save's time is the flash's write that runs beside its end (The index in the flash) | Open | Saves timed on one build with the write at once and after its quiet |
| A recording Archive moves while a list built before it is still on the stack: that list's next write to it fails, as for a recording gone, until the lists rebuild from the index Archive leaves. Read from the code | Open | A walk that archives with a list open beneath Settings |
| The internal RAM a boot's first listing after a write takes, about 104 B a recording: read from the code, likely each list's second buffer (`s_lists[].buffers` in `live_model.cpp`), whose words are snippets under 512 B, which land in internal RAM. Measured with whole transcripts in the lists | Open | A heap trace across a boot's first and second listing after a write, on the bench build |
| A card pulled and put back, another card put in, and a card swapped while the chip sleeps: each check is seen in the host tests or read from the code, none on a board | Open | A walk with a hand on the card |
| Scan files with a card pulled part way or as its last hold ends, a file that will not read, and a hold of OK or the power-off chord during it: each seen in the host tests or read from the code, none on a board | Open | A walk with a hand on the card and the keys during `index scan files` |
| Scan files' time and "Stop" on a V1.0 under `Keep waveform`: its times in Scan files are under `P6 Clean-up` | Open | A scan on a V1.0 by Settings, timed, with "Stop" pressed |
| What a refused hold says: the error sound alone, while the card is busy | Open | The `ux-designer`'s pass, if the person wants words for it |

## 13. Language

**FolloUp speaks English and Simplified Chinese. Every word it shows is in one table,
`components/language/strings.json`, and the chosen language is one setting for the glass, the setup page and the
summaries.** `components/language` is a shared component: the table, its generator, the setting in NVS and the reads
through LVGL's translation module.

### Adding or changing a word

**A word lives in `strings.json` and nowhere in the code; the code names it by its key.**

- **A text is a key, its words in both languages, and `on`** — `on` lists where it shows, `glass`, `page` or both. A
  `note` is optional, for whoever translates.
- **A key is lowercase words joined by dots** — `settings.scan_files` reads in C++ as `tr::kSettingsScanFiles`, from
  `language/strings.h`.
- **A value is a `{name}`**, filled by `language::Format`. Both languages hold the same names, each in its own order. A
  `%` is refused.
- **`generate.py` writes nothing and exits 1 on a bad table** — a language missing or empty, a space at an end, values
  that differ, a key given twice.
- **`python3 components/language/generate.py --check`** also fails words typed into a screen's source, a key no code or
  page uses, and a Chinese character the compiled fonts lack. The host tests run it, with `--test`, as `language_table`
  (`bash tests/host/run.sh language_table`); the firmware's build does not.
- **`NAMES` in `generate.py` lists the words a source may keep in English** — names of pictured controls and marks,
  which the glass never draws, such as Welcome's picture descriptions and the footer's tile names. A word that is drawn
  never goes there.
- **A new Chinese character needs the fonts cut again**
  ([TYPOGRAPHY §18](../.agents/skills/design-system/references/typography.md#18-compiled-fonts-and-glyph-ranges)).
- **How the words are written** is the `ux-content` skill's
  ([§6.6](../.agents/skills/ux-content/references/ux-content.md#66-ready-for-translation)).

### What the build makes

**`generate.py` turns the table into the firmware's constants and the setup page's dictionaries, so neither is edited by
hand.**

| Output | Holds | Made by |
| --- | --- | --- |
| `language/strings.h` | A `language::Text` constant for each `glass` key | The component's build and `tests/host/run.sh` (`--cpp`) |
| `strings.cpp` | The languages, the keys and a row of words a key, as `lv_translation_add_static` takes them | The same |
| `web/portal/src/strings.gen.ts` | A dictionary a language of the `page` texts, and the `Key` type; never committed | `npm run dev` and `npm run build`, before they start (`--ts`) |

- **On the glass, a Chinese ellipsis is `⋯` (U+22EF)**, centred on the line. The table and the page keep `…`.

### Why LVGL's translation module

**FolloUp reads its words through LVGL's `lv_translation`, because ESP-IDF 6.1.1 has no internationalization
component.** `CONFIG_LV_USE_TRANSLATION` turns the module on. The table has the shape of the one Espressif's ESP-Brookesia gives its own:
`default`, `languages` and `texts`. Two choices are FolloUp's:

- **Keyed by name, not by the English words** — a change of wording breaks no key, and a mistyped key does not compile.
  LVGL answers an unknown key with the key, which would show on the glass.
- **Fonts compiled at one bit a pixel, not drawn by FreeType** — no font engine runs on the device, and a stroke stays
  solid black on a partial refresh
  ([TYPOGRAPHY §18](../.agents/skills/design-system/references/typography.md#18-compiled-fonts-and-glyph-ranges)).

### The setting and a change

**The chosen language is the one NVS keeps, namespace `language`, key `code`, `en` or `zh_CN`, and English when it keeps
none. The shown one is the one the glass's words are read in.** `language::Init` reads and shows it at boot, before the
first screen. The two differ only between a choice and the redraw after it.

### A change, and when it waits

**A choice is kept first and drawn second, and `folloup/language_change.{h,cpp}` does the drawing for every way in.**
Settings' and Welcome's Language drop-down and the setup page's write (`web_portal::PageWrite::kLanguage`) all go
through it.

1. `language::Choose` keeps the choice in NVS, from a task whose stack is in internal RAM (§11): LVGL's for the
   drop-down, `portal_save` for the page (§10). It answers false and changes nothing when NVS refuses the write.
2. `language_change::Apply` starts a 100 ms timer, which exists only while a redraw is due, and runs it on LVGL's next
   pass.
3. The timer calls `language::Show`, then `router::Rebuild`, which builds every open screen again in place (§7).

- **Where the focus stands after a pick is the page's** — Settings leaves it on the drop-down. Welcome moves it to Next
  before the rebuild, which keeps it there (`[P]` 2027-01-01,
  [FOLLOUP_UI_PORT §18](FOLLOUP_UI_PORT.md#18-how-welcome-is-built)).

- **A refused save keeps the old language.** The drop-down goes back to it and an error toast says
  `tr::kLanguageChangeFailed`; the setup page is answered `save_failed`.
- **The redraw is held** while an overlay is open, a recording or its save stands, a Format SD, an Archive or a Scan
  files runs, or a toast's outcome stands. A wait toast alone does not hold it. The outcome is told once, so a rebuild
  under it would lose it. No hook says when a hold ends, so the timer asks again.
- **The redraw is one refresh**: on a V1.0 a 741 ms partial, done 1.34 s after the pick from Settings. It is a full
  one when the refresh policy is due one: 1,581 ms, done after 2.23 s, for one of two picks made on Welcome (`[MEAS]` 2027-01-01).
- **Locked, the lock screen changes at once** and the screens under it as it is unlocked.
- **A rebuild the router refuses** for want of memory is tried again by the timer.

| Known limit of a change from the setup page | Why |
| --- | --- |
| Time's rollers and its time zone, changed and not saved, go back to the clock's | `Rebuild` builds the page again from the model |
| Welcome goes back to card 1, and the words of a summary, a transcript or a Vibe check card to their first page | The same |

- **What a screen keeps over a rebuild, its `Make` begins and its `Create` leaves alone**: a list's page, Summaries'
  choice, Wi-Fi's chosen network, and that the screen has been entered. A list is built on the page it showed, where
  the walk is the same, so the router puts the ring back on the same row.
- **A screen that another covers is built again with no entry**, and its news waits for the way back.

### Words kept, and logic

- **A list keeps what its rows are made from and words them in `View()`** (`live_lists.h`), again after a change: the
  days' headers, times and lengths.
- **`SetLive`'s word hook** writes Home's and the status bar's words in the shown language before either is read
  (`model.h`).
- **News from the table held while the screen is locked is kept as a `language::Text`** and worded when it is told
  (`news.h`). News made from a value, as a network's name, keeps its first wording.
- **Logic decides on a recording's tag, never on its word** — `recording_archive_service::RecordingTag` on the card and
  `folloup::RecordTag` in the model (`model.h`); `KindWords` gives the word. The person's ruling (`[P]` 2027-01-01):
  "There should be meta data when a user tags a recording, this meta data doesn't need to be translated it's just used
  for the application's logic".
- **Time's rollers stand in Chinese order**: AM/PM, hour, minute, then year, month, day.

### Where a Chinese line ends

**`widgets::SetWrappedWords` (`widgets/wrap.h`) sets wrapped words, with the break moved back where LVGL would start a
line with closing punctuation, end one with an opening mark (“ ‘ （ 《 「 『 【) or part a figure from its Chinese unit.**
LVGL breaks between any two Chinese characters. Words with no Chinese are set as they are, and LVGL's break stands
where moving it would take the whole line.

- **It sets** the words of dialogs, toasts, banners, carousel cards' titles and words, text views, empty blocks
  (`SetEmptyBlockWords`) and Vibe check's reason. A label set another way breaks as LVGL does.
- **The label's text may hold the added breaks.** Compare the words given to the widget (`ToastSays`,
  `TextViewWords`), never the label's.
- **Call it again when the width or the font changes**, with the words, not the label's text.
- **The setup page breaks its Chinese lines with one CSS rule**, `html:lang(zh-Hans) { word-break: keep-all;
  overflow-wrap: break-word; }` (`web/portal/src/styles.css`). A line breaks at punctuation and spaces, never inside a
  word, but a run too long for a line of text still breaks.

### What follows the language, and what stays English

- **The prompt asks Gemini to transcribe in the language spoken, any Chinese in Simplified characters** — the glass's
  fonts hold no Traditional list (`kTranscriptPrompt`).
- **The prompt asks Gemini to write a summary in the chosen language**, whatever the recordings are spoken in
  (`BuildSummaryInstructionText`). One already on the card stays as it is until it is summarized again.
- **These stay English:** logs, the console's and the bench's words, the card's file names, the access point's name, the
  prompts to Gemini, and product names. The bench build's `hw_test` screens are outside the table too.

### Traps

**Three traps: words left in the old language, a `Text` read off LVGL's lock, and a buffer sized for English.**

| Symptom | Cause | Fix |
| --- | --- | --- |
| Words stay in the old language after a change | A `const char *` taken from a `Text` points at that language's words | Keep the `Text`, and read it again where the words are drawn |
| A crash or a torn word from another task | A `Text` read is an LVGL call | Read it only under LVGL's lock |
| Chinese cut short, or a buffer that holds half the words | A byte buffer sized for English: a Chinese character is 3 bytes | Size it for the Chinese; `language::Format` cuts at a character's edge |

### Open items of the language

**Both boards have shown the Chinese, a V2.0 with a card's lists; most sheets, a Summary and what Gemini returns are
not yet seen.**

| Item | Status | Unblocked by |
| --- | --- | --- |
| The Chinese on the glass. A V1.0 with no card drew Home, the lists' empty pages, Settings, Wi-Fi, Time, the lock screen and Welcome's six cards whole, took changes from Settings and Welcome, and came up in Chinese after a restart (`[MEAS]` 2027-01-01). A V2.0 with a card of 113 recordings drew Home, Notes and its actions sheet, To-dos, Details, Settings and its Language list, and Welcome's six cards in Chinese, with no character missing (`[MEAS]` 2027-01-01) | Open `[?]` | On both, the other sheets and a Summary with a card in, and a change from the setup page; on a V1.0, the lists, their actions sheet and Details with a card's recordings |
| What Gemini returns for the two prompts: a transcript of Chinese speech in Simplified, and a summary in the chosen language | Open `[?]` | A recording transcribed and summarized against Gemini in each language |
