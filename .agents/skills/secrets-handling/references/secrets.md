# Secrets

How FolloUp's firmware on the reTerminal Sticky handles the secrets it holds for the person: the Wi-Fi password, the
Gemini API key, and the keys a shipped image would carry if the person ever chose flash encryption or secure boot. For
each it says where it comes from, where it lives on the ESP32-S3R8, how much of it the e-paper glass or the serial log
may show, and how long a working copy lives. It also says how the bench console and bench credentials stay out of what
ships, why no agent burns an eFuse, how the repo is searched for a secret, and what to do after a leak. People read it
to decide how a feature treats a secret; coding agents read it, through the `secrets-handling` skill, before they touch
one.

**Where it lives.** In the `secrets-handling` skill, beside the steps and the check that apply it —
[its SKILL.md](../SKILL.md). **FolloUp's inventory** — which secrets it holds, where each is stored and how much of each
may be shown — is kept in its docs. What NVS keeps is APP_ARCHITECTURE §8, and the Wi-Fi screen is
FOLLOUP_UI_PORT §16. The password field's mask, reveal and wipe are in `components/widgets/src/text_input.cpp`. A doc
wins over this reference, and this reference over the skill's page.

**What it does not cover.** The agent's own safety — never reading a credential file or a `.env`, never committing a
key-shaped string — belongs to the harness's guard and pre-commit hook. This doc covers what the firmware does with
the person's secrets; where it names the agent, it is only for what an agent writes into the firmware or does to a
board.

**Stability.** Cite this doc as `SECRETS §n`. Do not renumber; add new material under the next free number.

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [Where a secret comes from](#1-where-a-secret-comes-from) | From the person at run time; never in the source, Kconfig, `sdkconfig`, a header or the image |
| 2 | [Where a secret lives](#2-where-a-secret-lives) | NVS, plain or encrypted, as the person's recorded decision; what encryption costs on the Sticky |
| 3 | [Showing a secret](#3-showing-a-secret) | State only on the glass; the glass keeps its last image with no power |
| 4 | [Entering a secret](#4-entering-a-secret) | The kit's keyboard and password field, the mask and the reveal, the setup page, taking the Gemini key as printable text |
| 5 | [Working copies](#5-working-copies) | The field's fixed buffer and `mbedtls_platform_zeroize`, `wifi_config_t` on the stack, the frames the drivers keep |
| 6 | [Writing a secret to storage](#6-writing-a-secret-to-storage) | Flash writes from a task with an internal-RAM stack |
| 7 | [Development consoles and debug builds](#7-development-consoles-and-debug-builds) | The bench console on UART0, which takes no secret; a word that would, behind its own switch |
| 8 | [Logs, crash reports and support data](#8-logs-crash-reports-and-support-data) | Never past the state; the serial log through the CH343P; frames of the glass |
| 9 | [Bench and CI credentials](#9-bench-and-ci-credentials) | Ignored files by exact name, the home folder, the environment; bench Wi-Fi sent at run time |
| 10 | [Signing keys](#10-signing-keys) | A vendor's sample key is public; FolloUp signs nothing today |
| 11 | [Finding a secret in the repo](#11-finding-a-secret-in-the-repo) | Key-shaped strings, counting without printing, what a scan cannot see |
| 12 | [After a leak](#12-after-a-leak) | Stop and tell, rotate first, re-enter, then clean up |
| 13 | [Wi-Fi and the Gemini key](#13-wi-fi-and-the-gemini-key) | The keyboard step, the access point's setup page, where the Wi-Fi driver keeps them, forgetting a network |
| 14 | [Flash encryption, secure boot and eFuses](#14-flash-encryption-secure-boot-and-efuses) | What each protects, why no agent burns an eFuse or asks to, what a release refuses |
| 15 | [Open items](#15-open-items) | What is still unsettled, with what settles it |

---

## 1. Where a secret comes from

**Every secret comes from the person at run time** — typed on the Sticky's keyboard, entered on the setup page the
Sticky's access point serves, or read from the environment by a bench tool. None is in the source, a Kconfig default,
`sdkconfig` or `sdkconfig.defaults`, a header, a host test's fixture or the firmware image.

- **A secret built into the image is public** — everyone who has the image, the three parts in `dist/` that the
  `launchpad-dist` skill publishes, or a Sticky and a flash reader, has it, and it cannot be rotated without a new
  release flashed to every board.
- **A Kconfig string option holding a secret puts it in `sdkconfig`, the generated `sdkconfig.h` and the image** —
  ESP-IDF's examples take a Wi-Fi password that way to stay short; FolloUp never does (§13). `make_dist.py` refuses a
  release whose configuration holds a Wi-Fi name or password (APP_ARCHITECTURE §8).
- **An NVS image flashed with the firmware ships its contents** to every board flashed with it; a release holds no NVS
  image, and the three parts are written around NVS so the person's saved secrets survive an update (APP_ARCHITECTURE
  §8). The merged file for Seeed's form holds `0xFF` where NVS lies, so an install from there forgets them (§9 there).
- **The Gemini key is the person's own**, typed on the setup page; FolloUp never ships a key of its own for a service.

Sources: ESP-IDF Programming Guide, "Project Configuration", "NVS Partition Generator Utility".

---

## 2. Where a secret lives

**Treat every place a secret is stored on the Sticky as readable by anyone holding the board and a USB cable, unless
the chip itself encrypts it.** Say in FolloUp's docs which it is. Encrypt only with the chip's own encryption; a
scheme the firmware invents keeps its key next to the data.

- **NVS holds three secrets of FolloUp's, the Wi-Fi password, the access point's password and the Gemini key, each in
  plain NVS by the person's decision** (APP_ARCHITECTURE §8), beside the time zone. A fourth secret records the
  person's decision on its store in that section, in the same change.
- **Plain NVS is the person's decision, recorded, never a default an agent picks.** Without NVS encryption, anyone with
  the board, the CH343P and `esptool read-flash` can read, change, erase or add entries. No button is needed, since
  the CH343P's DTR and RTS put the chip in download mode (STICKY_HARDWARE_SPECS §1.1). When the person chooses plain
  NVS, APP_ARCHITECTURE §8 names it readable and says why.
- **Both ways to encrypt NVS burn an eFuse, which no agent does or asks for (§14)** — so on this repo an agent stores a
  secret only in plain NVS, by the person's recorded decision. The person turns encryption on outside the agent's
  work if they ever choose to:

| Scheme | Setting | Where its keys come from | What it burns |
| --- | --- | --- | --- |
| HMAC | `CONFIG_NVS_SEC_KEY_PROTECT_USING_HMAC`, with `CONFIG_NVS_SEC_HMAC_EFUSE_KEY_ID` | Derived at run time from an eFuse key with purpose `HMAC_UP` | `nvs_flash_init()` generates and burns the key on the first boot when the block is empty |
| Flash encryption | `CONFIG_NVS_SEC_KEY_PROTECT_USING_FLASH_ENC` | An `nvs_keys` partition, protected by flash encryption | Flash encryption's own key and its eFuses (§14) |

- **`idf.py erase-flash` does not undo either** — an HMAC key lives in eFuse, not flash, and derives the same keys
  after an erase.
- **Encryption at rest does not stop erasure** — a feature that must notice a wiped secret checks for it.
- **The microSD card is readable by anyone who takes it out.** It shares SPI2_HOST with the panel
  (STICKY_HARDWARE_SPECS §1.2) and holds recordings; no secret is written to it, and no file on it names one.

Sources: ESP-IDF Programming Guide, "Non-Volatile Storage Library" (Security, Tampering, and Robustness), "NVS
Encryption", "Flash Encryption".

---

## 3. Showing a secret

**The glass shows a saved secret by its state only — joined or not, a key saved or none — never a character of it;
the access point's own password is the one written exception, below.** A typed secret shows only what the password
field's mask allows while it is typed (§4).

- **Why:** the Wi-Fi password and the Gemini key are told apart by the network's name and by whether Gemini answers,
  never by sight; every character shown lands in every photo of the glass and every frame `screenshot.py` takes.
- **FolloUp's state marks are the status bar's**: the Wi-Fi glyph, which says connected, not connected or phone setup,
  and the Gemini star, shown while Gemini is ready (FOLLOUP_UI_PORT §5, §15). The network's name is not a secret and is
  shown.
- **The glass keeps its last image with no power.** A revealed password left on screen stays on the Sticky through
  sleep and power-off until the next refresh covers it. A screen that reveals a secret masks it again before it
  leaves, and the next screen's refresh covers the field.
- **A partial refresh can leave a faint ghost of what it replaced** (STICKY_EPAPER_WAVEFORMS §6); the field's mask
  redraws over the clear character as a partial, so a ghost after a long password is a gate-3 look on both boards
  (STICKY_EPAPER_WAVEFORMS §7).
- **The setup page follows the same rule**: a saved key's field shows its state, never its value or a prefix.
- **One written exception: the access point's own password is shown in clear under Settings' Access point row while
  the access point is on** — the person's decision (`[P]` 2026-12-24, "Show while on"). Turning it on is the person's
  act, and the phone needs the password typed from the glass. It is the board's secret, not one the person brought:
  the door to the setup page, made per board (§13). The lines go when the toggle goes off, when Settings is left and
  at power-off. Each is a refresh that covers them, and the label's copy is wiped (§5). A ghost after the toggle's
  partial is a gate-3 look on both boards. A bench frame is never taken with the access point on, unless the lines are
  masked first.

---

## 4. Entering a secret

**A secret is typed on the kit's keyboard into the password input, or on the access point's setup page. Its field
opens empty, and the saved value is never put back into a widget.** Leaving it empty keeps the saved secret; typing
replaces it.

- **Why:** a field filled with the value puts it on the glass, in LVGL's object tree, in the drivers' frames (§5) and in
  every frame the bench takes.
- **The Wi-Fi password is typed on the keyboard step** — a secured network chosen opens the kit's keyboard with
  `widgets::MakePasswordInput` in its slot, titled with the network's name; Connect joins at once and Cancel discards
  the typed text (FOLLOUP_UI_PORT §16).
- **The mask**: the field draws `•` for every character but the last, which stays in the clear for
  `motion.password-reveal` (1500 ms) or until the next press; the eye reveals the whole while it is pressed
  (`components/widgets/src/text_input.cpp`). That is the only clear text a secret ever has on the glass.
- **The Gemini key is long and typed on the setup page**, from a phone or a computer joined to the Sticky's access
  point. The page uses the browser's password field and is served only while the person has the access point on
  (§13).
- **Never judge the Gemini key by its shape; Google judges it.** Take any 1 to 128 characters of printable ASCII with
  no space, trimmed of the whitespace round it, since a paste often carries a newline, and refuse only text no key could
  be. A working AI Studio key measured 53 characters on BYTE-90 (`[M]` 2026-12-14), so a check for `AIza` and 35 more
  would refuse a good key, and did here on 2026-12-22. A wrong key comes back from Google's check as "key not
  accepted" (400, 401 or 403). Log a stored key's length, never its characters.
- **A Wi-Fi password has no shape to check** beyond WPA's 8 to 63 characters; whether the keyboard's Connect takes an
  empty or short password is an open item for the ported Wi-Fi service (FOLLOUP_UI_PORT §7).

---

## 5. Working copies

**Wipe a working copy as soon as its use ends** — a buffer a secret is copied into for one use is cleared after it,
and no copy lives longer than its use.

- **Why:** memory is read back by a core dump, a debugger or the next use of a reused buffer.
- **Clear with `mbedtls_platform_zeroize()`** (mbedTLS, bundled with ESP-IDF); a plain `memset` before `free` can be
  removed by the compiler. The widgets component wraps it as `detail::SecureZero` (`internal/secure_zero.h`).
- **The password field keeps its text in a fixed buffer, never a `std::string`** — a string that grows reallocates and
  leaves its old buffer, the password in it, unwiped; a buffer that never moves is wiped where it stands
  (`components/widgets/src/internal/text_input_state.h`). The host test
  `tests/host/text_input_lvgl_test.cpp` checks each path that ends the field wipes it.
- **LVGL's label keeps its own copy of what it draws** — bullets while masked, so only the revealed state leaves the
  password in LVGL's heap. That copy is wiped where it stands, as far as LVGL allows, before the text changes and
  before the label goes (`WipeLabel`, `components/widgets/src/text_input.cpp`).
- **The display drivers keep the last frame they sent** (`previous_` in `ssd1677.cpp` and `ssd2677.cpp`, in PSRAM); a
  revealed character lives there as pixels until a frame covering it is sent, which is one more reason the mask comes
  back before a screen leaves (§3).
- **A `wifi_config_t` or a credential buffer on the stack is wiped before the function returns** — after
  `esp_wifi_set_config()` has copied it.
- **A core dump, when enabled, saves task stacks and registers** to flash or the serial port; a secret on a stack goes
  with it. Keep secrets off long-lived stacks, and read a core dump before it leaves the bench.

---

## 6. Writing a secret to storage

**Write a secret to flash from a task with an internal-RAM stack, commit, and check every return value.**

- **A flash write — NVS included — disables the cache, and PSRAM is unreachable while it is off.** The Sticky's 8 MB of
  octal PSRAM holds the drivers' frames and LVGL's buffers (`CONFIG_SPIRAM_USE_MALLOC`); a task whose stack is in
  PSRAM must not write to flash. Write from a task with an internal-RAM stack, or route flash operations through the
  `espressif/esp_flash_dispatcher` component.
- **`xTaskCreate` puts a stack in internal RAM**; the rule bites once a stack is placed in PSRAM
  (`xTaskCreateWithCaps()` with `MALLOC_CAP_SPIRAM`, a static stack in PSRAM, or
  `CONFIG_FREERTOS_PLACE_TASK_STACKS_IN_EXT_RAM`). Most of FolloUp's tasks do, by APP_ARCHITECTURE §11; every task that
  writes a secret — `wifi_transition`, LVGL's, `bench_console` — keeps an internal stack (§11, Task stacks).
- **Commit after the write** (`nvs_commit()`), and check every return value: a write that failed leaves the old secret,
  or none, and the screen that took it says the save failed, never that it worked.
- **Never write a secret from LVGL's task while it holds the lock for long** — a flash write stalls the refresh; hand
  the write to the service that owns the store. One bounded erase on the person's confirm may run there, through the
  owning service's call, when the screen must say whether it failed: Forget on the network details page erases the
  saved network with `wifi_service::ForgetSavedNetwork`, which takes the store's lock so a join's save cannot cross it.
- **A caller on a PSRAM stack hands the erase to the owning service's task.** The setup page's server forgets a
  network with `wifi_service::ForgetNetwork`, which queues the erase to `wifi_transition`. The server waits half a
  second at most to answer the state (APP_ARCHITECTURE §10). A password the page sends is only read there and handed
  on; the service saves it from its worker once the join lands.
- **A service with no worker of its own is called from a short task with an internal stack.** The page's Gemini key
  is saved and deleted on `portal_save`, made for the one save by `web_portal`'s `RunOnInternalStack` and waited for,
  so the answer says whether NVS took it. The page's time, no secret, is saved on it the same way.
  `gemini_service::SetApiKey` copies the key onto that stack, trimmed, before the write, and wipes it after.

Sources: ESP-IDF Programming Guide, "Support for External RAM" (task stack placement).

---

## 7. Development consoles and debug builds

**The bench console takes no secret and reveals none. A word that would — set a password, save a key, join a network
— is off in source and in every shipped build, turned on by a Kconfig switch with `default n`, never by an edit to the
switch.**

- **FolloUp's console is the `bench_console` feature's**, on UART0 through the CH343P (`sdkconfig.defaults`:
  `CONFIG_ESP_CONSOLE_UART_DEFAULT`), and it runs in every build: its own `key`, `sound`, `shot` and `help`, and the
  words a feature adds through `app_hooks::OnConsoleWord` (the `folloup` feature's `clock`,
  `welcome`, `gemini`, `wifi`, `mic` and `sleep`; in the bench build, the hardware test's `bench`, `anim`, `pages`,
  `stop` and `speed`). None takes a secret but `gemini key`, below, and a new word that would goes behind its own
  switch.
- **One word takes a secret, behind its switch**: `gemini key <key>` stores the Gemini key, and `gemini forget`
  erases it, only with `CONFIG_FOLLOUP_BENCH_GEMINI_KEY` (`default n`, on in `sdkconfig.bench`). Its answers name the
  outcome, never the key, and `tests/bench/gemini_key.py` sends it from the person's own file, the environment or a
  prompt that does not echo (§9; FOLLOUP_UI_PORT §19, Gemini). The console's line takes 159 characters, room for the
  word and a 128-character key; a longer line is dropped whole, never cut, so a cut key is never stored.
- **Why:** a shipped image that takes a secret over its serial line hands it to anyone with a USB-C cable.
- **The console names only an unknown line's first word in its warning** (`console: unknown command "…"`), and
  `gemini`'s answer to a word it lacks echoes nothing after `gemini`, so a key sent to a shipped build stays out of
  the serial log. Other words, `wifi` among them, still echo what follows them: type secrets only where a field or
  their own word takes them. The console's line is wiped after each command.
- **A switch's bench value lives in a bench defaults file** layered in with
  `SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.bench"`. The defaults apply only when `sdkconfig` is created or for
  an option it does not yet hold, so an existing `sdkconfig` keeps the bench value until it is regenerated. Build each
  overlay in its own folder with its own `sdkconfig` (`idf.py -B build-bench -DSDKCONFIG=build-bench/sdkconfig
  -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.bench" build`), and build a release from `build/` and the
  untracked `sdkconfig`, which `make_dist.py` checks against `sdkconfig.defaults` (APP_ARCHITECTURE §8).

---

## 8. Logs, crash reports and support data

**Never log a secret, or any part of it; log its length or state instead** — "joined", "key saved", "key refused".

- **Why:** the serial log goes to whoever holds the cable, to every `boot_check.py` and monitor capture, and into bug
  reports kept far longer than the secret's use.
- **ESP-IDF's Wi-Fi and HTTP libraries can print what they send at debug level** — a request's headers, a key in a
  URL. Keep library log levels at warning or above outside a bench build, and read a library's debug output before it
  is shared.
- **A Gemini request carries the key** in a header or the URL; never log the request line or its headers whole.
- **A frame of the glass follows the same rule** — `screenshot.py`'s one-bit PNG, a photo of the Sticky, a bug report:
  a screen that shows a secret shows only what §3 and §4 allow. Mask the field before a bench frame is taken.

---

## 9. Bench and CI credentials

**A bench credential — the bench network's password, a test Gemini key — lives in a file the repo ignores by its exact
name, in the person's home folder outside the tree, or in an environment variable.** A CI credential lives in the CI's
secret store. A bench tool takes it by a flag or the environment and echoes none of it.

- **Why:** a file inside the tree is one `git add` from a commit.
- **Bench Wi-Fi reaches a Sticky at run time**, never through a build: a bench tool reads it from the environment or an
  ignored file and sends it over a console word behind its switch (§7) or the setup page, so no image carries it.
- **Never in `sdkconfig.defaults`, a bench defaults file or `sdkconfig`** — each ends up in the image.
- **Ignore by exact name and commit the template beside it** — `.env` ignored, `.env.example` committed with
  placeholder values, so a new clone knows which variables to set. `.gitignore` already ignores `.env`, `.env.*` and
  key files, and keeps `.env.example`.
- **Never rename an ignored file** — only the names `.gitignore` lists are ignored; a renamed copy is committed with
  the next `git add`.
- **A CI that builds the firmware or runs the host tests needs no credential.**
- **Use a bench network and a test key with the least access the bench needs**, so a leaked bench credential reaches
  little.

---

## 10. Signing keys

**FolloUp signs nothing today: secure boot is off, and a release is three unsigned parts.** Should the person ever
choose secure boot (§14), these rules hold.

- **Never sign anything shipped with a vendor's sample or development key** — it is public and shared by everyone who
  has the vendor's SDK.
- **The person generates the signing key with a standard tool** (OpenSSL, or `idf.py secure-generate-signing-key`,
  which takes its randomness from the host OS). The person keeps it outside the repo — a hardware token, a signing
  service or a secret store — and backs it up; a lost signing key stops every update to boards that trust it.
- **Its path in `sdkconfig` (`CONFIG_SECURE_BOOT_SIGNING_KEY`) points outside the tree or to an ignored file.**

Sources: ESP-IDF Programming Guide, "Secure Boot v2" (generating the signing key).

---

## 11. Finding a secret in the repo

**Search a change for key-shaped strings with a tool that prints counts and places, never the matching text.**

- **Why:** a search that prints the line puts the secret in the terminal, the agent's context and every log of the
  session — the leak repeats.
- **`grep -n` and `git grep` print the matching line**; `grep -l` and `grep -c` print only names and counts.
- **Nothing a file contains reaches the scan's output** — only paths, pattern ids, counts and line numbers; the place
  is opened in an editor.
- **A key-shaped pattern finds keys with a known shape** — a private key header, a Google API key (`AIza` and 35 or
  more; a Gemini key in another form has no prefix to find), another service's token by its fixed prefix, a JSON Web
  Token, a URL carrying a password. It also finds a name ending in a credential word assigned a value:
  `CONFIG_ESP_WIFI_PASSWORD` in `sdkconfig`, a `wifi_config_t`'s `.password`, a `#define` of a Wi-Fi password or a
  PSK, `GEMINI_API_KEY`.
- **What a pattern scan does not see:** a secret with no fixed shape, a Kconfig `default` on a line apart from its
  option's name, and a value split across lines or encoded. It also misses a letters-only password short enough to
  pass for a word, a binary file (an NVS image, a frame of the glass) and a file too large to read. A pass is a floor,
  never a review.
- **Placeholders are not secrets** — `changeme`, `example`, `<…>`, `${…}`, a translated label, and a vendor's
  documented example key ending in `EXAMPLE` are not counted, so a hit stays worth reading.
- **A sanctioned hit carries `secret-exception` on its line with the reason**; the files that hold the scan's patterns
  on purpose are skipped whole.
- **FolloUp adds the shapes of its own secrets** in `SECRET_PATTERNS` in `.agents/project.py`, beside the common ones.

Steps: the `secrets-handling` skill's Checks ([its SKILL.md](../SKILL.md)).

---

## 12. After a leak

**Stop and tell the person, rotate the secret first, re-enter the new one, then clean up.** A secret that reached a
commit, a log, a frame of the glass, a prompt, a bug report or a release is compromised from that moment.

| Step | What | Why |
| --- | --- | --- |
| 1. Stop and tell | Which secret, where it appeared, and when | The person owns the network and the Gemini account, and decides what follows |
| 2. Rotate first | Change the router's password; revoke the Gemini key in Google AI Studio and make a new one | Once revoked, the leaked copy opens nothing, wherever it is |
| 3. Re-enter | Type the new password on the Wi-Fi screen's keyboard step, and the new key on the setup page | The Sticky keeps the old value until it is replaced |
| 4. Clean up | Remove the secret from the file, log or frame; for a release, publish one without it | Cleaning without rotating leaves the leaked copy valid |

- **A secret in a release is on every board flashed with it and in every copy of `dist/`** — rotate it first, then
  publish a release that no longer carries it.
- **Rewriting git history is the person's decision and does not un-leak a pushed secret** — clones and forks keep it,
  cached views and pull requests can still reach the commits, and anyone with an old clone can push it back.
  Rewriting also changes every later commit's hash and drops signatures.
- **The steps are a recommendation; the person confirms each account step** with whoever issued the secret.

Sources: GitHub Docs, "Removing sensitive data from a repository".

---

## 13. Wi-Fi and the Gemini key

**The Wi-Fi password and the Gemini key come from the person at run time — the keyboard step, or the access point's
setup page — are kept by the Wi-Fi driver and the service that owns them in NVS, are never shown or logged, and can be
forgotten.** The access point's own password is the board's, not the person's: made once on the board, and shown
only as §3's exception.

- **The access point opens on the person's action** — Settings' Access point toggle (FOLLOUP_UI_PORT §15) — and the
  status bar says phone setup while it is on, so a Sticky in use never takes new credentials from a stranger unseen.
  It is WPA2 with a password per board, never one constant compiled into every image (`[P]` 2026-12-24, "yes password
  like byte 90"): twelve characters from the chip's random numbers, made with the radio running so they are true
  random, and kept in NVS (APP_ARCHITECTURE §8). An open access point would carry the Wi-Fi password and the Gemini
  key in clear to anyone in range while the setup page is used.
- **The Wi-Fi driver keeps the station's configuration in NVS by default** (`esp_wifi_set_config()` with
  `WIFI_STORAGE_FLASH`, `esp_wifi_set_storage()`'s default); that store is plain NVS unless the person chose
  encryption (§2). With `WIFI_STORAGE_RAM` the driver keeps nothing, and the service stores its own copy.
- **Never in Kconfig, `sdkconfig`, a header or the image** — ESP-IDF's examples' `CONFIG_EXAMPLE_WIFI_PASSWORD` is for
  examples (§1).
- **The network name is shown; the password and the key only by their state** (§3), and neither is logged (§8).
- **Provisioning over BLE or a SoftAP with ESP-IDF's `network_provisioning` and protocomm security 2** is the
  alternative to a setup page; security 0 and 1 are off by default from ESP-IDF 6.0, and turning either on is a
  decision with a reason.
- **Forgetting a network erases its credentials** — `esp_wifi_restore()` for the driver's stored configuration — and a
  factory reset erases every secret FolloUp stored. On the Sticky, Forget on the network details page erases the
  service's keys `wifi/ssid` and `wifi/password` first (`ForgetSavedNetwork`, FOLLOUP_UI_PORT §16). An erase that
  fails says "Couldn’t forget", never "Forgot". The setup page's forget erases the same keys on the service's worker
  (`ForgetNetwork`, §6), and its answer's state still lists a network whose erase failed. The driver keeps no copy
  (`WIFI_STORAGE_RAM`). The page shows the network's name and never the password, not even by its state.

Sources: ESP-IDF Programming Guide, "Wi-Fi Driver" (Wi-Fi NVS flash), migration guide 6.0 "Provisioning".

---

## 14. Flash encryption, secure boot and eFuses

**Flash encryption keeps the flash unreadable off the chip; secure boot lets only signed code run on it. Both burn
eFuses, which cannot be undone on that ESP32-S3. No agent burns an eFuse, flashes a build that would, or asks the
person to — the guard denies it outright.**

| Concern | Flash encryption | Secure boot v2 |
| --- | --- | --- |
| Protects | The flash's contents — code and every partition marked `encrypted` — from being read off the chip | The chip from running a bootloader or app not signed by a trusted key |
| Key | Generated on the chip on its first encrypted boot and kept in a read-protected eFuse, by default | The person's signing key, off the board; the chip holds its public key's digest in eFuse |
| Development mode | New firmware can still be flashed over serial | — |
| Release mode | Flashing over the ROM's serial path is closed; updates come only by OTA, which FolloUp has none of | Every image must be signed |

- **Why no agent goes near it:** a burned key block, a closed download path or a release-mode Sticky is permanent, and
  a Sticky that cannot be flashed over its CH343P is lost to the bench. The person decided, 2026-12-21, that
  flashing, erasing and writing below the app pass without asking. An eFuse stays denied, and asking for it is no way
  round the denial.
- **Enabling from firmware burns on the first boot** — a bootloader built with `CONFIG_SECURE_FLASH_ENC_ENABLED`,
  `CONFIG_SECURE_BOOT` or the NVS HMAC scheme (§2) encrypts and burns as soon as it runs on a board. Flashing such a
  build is the same act as burning by hand, and an agent never sets those options.
- **Reading is fine** — `idf.py efuse-summary` and `espefuse summary` only read, and the guard allows them.
- **A release refuses both** — `make_dist.py` stops on flash encryption or secure boot in the configuration
  (APP_ARCHITECTURE §8), so a browser flash never turns them on for the person by surprise.
- **The display controllers' one-time memory is the same kind of act** — the SSD1677's and SSD2677's OTP-programming
  commands are refused by the `sticky-hardware` skill's command check, as an eFuse is by the guard.

Sources: ESP-IDF Programming Guide, "Flash Encryption", "Secure Boot v2", "Security Features Enablement Workflows",
"eFuse Manager".

---

## 15. Open items

**Each item below is unsettled, with what settles it.**

| Item | Status | Unblocked by |
| --- | --- | --- |
| `secret_scan.py --test`'s speed case, 20,000-character lines under 1.0 s, measures the machine's load as well as the regex (§11): inside `verify.py run`, beside two builds and the host tests, it took 1.19 to 2.39 s with a load average of 24 to 53, and 87 to 149 ms alone on the same files, so a busy machine fails the secrets check with no key in the change | Open | The person's say on changing a security check: the case timed in CPU time (`time.process_time`), or retried once before it fails |
