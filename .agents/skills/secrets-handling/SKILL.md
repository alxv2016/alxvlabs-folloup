---
name: secrets-handling
description: How FolloUp's firmware on the reTerminal Sticky handles the person's secrets — the Wi-Fi password and the Gemini API key — and the access point's own password, carried in the skill (references/secrets.md) — every secret from the person at run time (the kit's keyboard and password field, the access point's setup page) and none in the source, a Kconfig default, sdkconfig, a header, an NVS image or the release in dist/; NVS holding the Wi-Fi password, the Gemini key and the access point's password beside the time zone, each in plain NVS by the person's recorded decision in APP_ARCHITECTURE §8, and the next secret stored there only by another such decision; state only on the e-paper glass, which keeps its last image with no power, and the mask back before a screen leaves; the password field's fixed buffer wiped with mbedtls_platform_zeroize, a wifi_config_t on the stack, the frames the drivers keep in PSRAM; a flash write from a task with an internal-RAM stack; the bench console on UART0 that takes no secret in a shipped build, and the one word that does — gemini key — behind its own default-n switch in a bench build; the serial log through the CH343P and frames of the glass; bench Wi-Fi and a test key in ignored files or the environment, sent at run time; flash encryption, secure boot and every eFuse never burnt by an agent, never flashed in a build that burns, and never asked of the person — the guard denies it; what to do after a leak (stop and tell, rotate first, re-enter, then clean up); plus secret_scan.py, which counts key-shaped strings in a change — a Google key's AIza prefix and a key assigned to a key's name, PEM keys, Wi-Fi passwords in sdkconfig, a wifi_config_t or a define — without printing them. Use when touching how the Wi-Fi password or the Gemini key is entered, stored, shown, logged or sent; the password field, the Wi-Fi screen, Settings' Access point or the setup page; NVS, the console, a bench script that takes a secret, .gitignore, .env or sdkconfig files; before committing anything near credentials; or after a secret appears where it should not.
metadata:
  scope: project
---

# Secrets handling

How FolloUp's secrets enter, live in and leave the Sticky, and what never happens to them. The rules and their reasons
are kept in this skill at [references/secrets.md](references/secrets.md) (cited `SECRETS §n`); this page indexes them
in one-line rules and holds the steps: the review of a change near a secret, the scan, and the procedure after a leak.
**FolloUp's inventory** — what NVS keeps ([APP_ARCHITECTURE §8](../../../docs/APP_ARCHITECTURE.md#8-browser-flashing)),
the password field and its wipe (`components/widgets/src/text_input.cpp` and `internal/text_input_state.h`), the
Wi-Fi screen ([FOLLOUP_UI_PORT §16](../../../docs/FOLLOUP_UI_PORT.md#16-how-wi-fi-is-built)) — lives in its docs; a
doc wins over the reference, and the reference over this page.

**The secrets.** The Wi-Fi password, typed on the kit's keyboard or the setup page; the Gemini API key, typed on the
setup page the Sticky's access point serves; the access point's WPA2 password, made by the board and shown on Settings
while the access point is on. FolloUp holds no key of its own for a service, and signs nothing.

**Builds on.** The agent's own safety — never reading a credential file or a `.env`, never committing a key-shaped
string or a secret file, never burning an eFuse — is the harness's guard and pre-commit hook; this skill does not
restate them. It covers what the firmware does with the person's secrets and what an agent writes into it.
`verify.py run` runs the scan.

## When to use

- Changing how the Wi-Fi password or the Gemini key is entered, stored, shown, logged or sent — the password field,
  the keyboard step, the Wi-Fi screen, Settings' Access point toggle, the setup page, the service that joins or calls
  Gemini.
- The first feature that writes anything to NVS, or a change to `partitions.csv` or `nvs_flash_init()`.
- Adding a console word, a bench script or a log line that comes near a secret.
- Any option that would turn on NVS encryption, flash encryption or secure boot.
- Editing `.gitignore`, a `.env.example`, `sdkconfig.defaults` or a bench defaults file.
- Before committing anything that ran against a real network or a real Gemini key.
- After a secret appears where it should not — a commit, the serial log, a frame of the glass, a prompt, a bug report,
  a release in `dist/`.

## Rules

### Do

1. **Take every secret from the person at run time** — the keyboard step or the setup page; never a build
   (SECRETS §1, §13).
2. **Keep FolloUp free of service keys of its own** — the Gemini key is the person's (SECRETS §1).
3. **Store a secret in NVS only with the person's recorded decision on the store, written in APP_ARCHITECTURE §8 in
   the same change** — plain NVS is readable over the CH343P, and both ways to encrypt it burn an eFuse (SECRETS §2).
4. **Show a saved secret on the glass by its state only** — the Wi-Fi glyph, the Gemini star, "key saved"
   (SECRETS §3).
5. **Mask the password field again before its screen leaves** — the glass keeps the last image through sleep and
   power-off (SECRETS §3, §4).
6. **Open a secret's field empty; never put a saved value back into a widget** (SECRETS §4).
7. **Never judge the Gemini key by its shape** — trim it, take 1 to 128 characters of printable ASCII with no space,
   and let Google's check say whether it is a key; a working key measured 53 characters (SECRETS §4).
8. **Keep a typed secret in a fixed buffer and wipe every working copy with `mbedtls_platform_zeroize()`** —
   `detail::SecureZero` in the widgets, a `wifi_config_t` on the stack after `esp_wifi_set_config()` (SECRETS §5).
9. **Write a secret to flash from a task with an internal-RAM stack, commit, and check every return** (SECRETS §6).
10. **Put a console word that takes or reveals a secret behind its own Kconfig switch, `default n`, on only in a bench
    overlay built in its own folder** (SECRETS §7).
11. **Keep bench Wi-Fi and a test key in files ignored by exact name, the home folder or the environment, and send them
    at run time** (SECRETS §9).
12. **Scan a change for key-shaped strings with a tool that prints counts, never the match** (SECRETS §11).

### Never

- **Burn an eFuse, set an option that burns one on the first boot — `CONFIG_SECURE_FLASH_ENC_ENABLED`,
  `CONFIG_SECURE_BOOT`, the NVS HMAC scheme — flash a build that has one, or ask the person to.** The guard denies the
  commands; the 2026-12-21 standing yes for flashing and erasing does not reach them (SECRETS §2, §14).
- **Send a display controller's OTP-programming command** — the same permanent act on the panel (SECRETS §14).
- **Put a secret, or any part of it, in a log, a frame of the glass, a core dump that leaves the bench, a crash report
  or a bug report** (SECRETS §5, §8) — a prompt and a commit are the guard's and the pre-commit hook's to refuse.
- **Put a real secret in a Kconfig default, `sdkconfig`, `sdkconfig.defaults`, a header, an NVS image, a host test's
  fixture or `dist/`** (SECRETS §1, §9).
- **Store a secret in NVS without the person's recorded decision, on the microSD card, or in a file** (SECRETS §2).
- **Leave a revealed password on the glass, or take a bench frame while one shows** (SECRETS §3, §8).
- **Type a secret at the bench console, but to the one word that takes it in a bench build** — `gemini key`, sent by
  `tests/bench/gemini_key.py`; other words, `wifi` among them, echo what follows them into the serial log (SECRETS §7).
- **Rename an ignored bench file** — only the exact names are ignored (SECRETS §9).
- **Search for a leaked key with a command that prints the matching line** — `grep -n` and `git grep` show the key;
  use `grep -l`, `grep -c` or the scan (SECRETS §11).
- **Rewrite git history for the person** — it is theirs to decide, and it does not un-leak a pushed secret
  (SECRETS §12).

## Procedure

### Reviewing a change near a secret

1. **Read FolloUp's inventory first** — APP_ARCHITECTURE §8 for what NVS keeps, `text_input.cpp` and
   `internal/text_input_state.h` for the field's reveal and wipe — and follow it; a secret the inventory does not list is added to it in the same change.
2. **Trace the secret from entry to store to use** against SECRETS §1–§8 and §13: the keyboard step or the setup page,
   the field's buffer, NVS, the join or the Gemini request; what draws it on the glass, what logs it, how long each copy
   lives.
3. **Check the configuration** — no secret in `sdkconfig.defaults`; no option that burns an eFuse; a console word
   that takes a secret off by default.
4. **Run the scan** (Checks) and read each hit by file and pattern — never by printing the line.
5. **Look at the glass** when the change draws the field: the mask back before the screen leaves, no ghost of a clear
   character after a full refresh, on a V1.0 and a V2.0.

### After a leak

The steps are a recommendation; the person confirms each account step (SECRETS §12).

1. **Stop and tell the person** which secret, where it appeared (a commit, the serial log, a frame, a prompt, a
   release) and when.
2. **Rotate first** — the router's password; the Gemini key revoked in Google AI Studio and a new one made.
3. **Re-enter the new value** — the Wi-Fi screen's keyboard step, the setup page.
4. **Then clean up** — remove the secret from the file, log or frame; for a release, publish one without it. Rewriting
   git history is the person's call and does not un-leak a pushed secret.

## Checks

```sh
python3 .agents/skills/secrets-handling/scripts/secret_scan.py            # the change: git diff HEAD and new untracked files
python3 .agents/skills/secrets-handling/scripts/secret_scan.py <file> …   # whole files
python3 .agents/skills/secrets-handling/scripts/secret_scan.py --test     # the self-test
```

- [ ] (script) No key-shaped string in the change — 0 hits; it prints the file, the pattern and the line numbers,
  never the text
- [ ] Every new log line near a secret prints a length or a state — never the value (Do 4)
- [ ] No secret in `sdkconfig.defaults`, a bench defaults file, a Kconfig default or a header (Do 1, 11)
- [ ] No option that burns an eFuse in any configuration (Never)
- [ ] A new store is named in APP_ARCHITECTURE §8 with the person's decision (Do 3)
- [ ] A console word that takes a secret is `default n` (Do 10)
- [ ] The password field masks again before its screen leaves, on a V1.0 and a V2.0 (Do 5)

The scan reads the lines a change adds — `git diff HEAD` with `--text --no-textconv`, and every untracked file git does
not ignore — or the whole of each file named. Its patterns: a private key header; GitHub, AWS access key, Google API
(the Gemini key), Slack, `sk-`, Stripe live, Hugging Face and npm tokens; a JSON Web Token; a URL carrying a password;
a name ending in a credential word — `password`, `secret`, `api_key`, `token`, and the embedded `psk`, `wifi_pass` and
`pop` — assigned a value, quoted in C, code, `sdkconfig`, JSON or YAML (`CONFIG_ESP_WIFI_PASSWORD="…"`, a
`wifi_config_t`'s `.password = "…"`) or unquoted in `.env` style, or given to a C macro (`#define WIFI_PASSWORD "…"`);
plus FolloUp's own from `SECRET_PATTERNS` in `.agents/project.py`, a list of `(regex, what)` pairs. It does not count
placeholders (`changeme`, `example`, `<…>`, `${…}`, a letters-only word under 16 characters such as a translated label)
or a key ending in `EXAMPLE`; it skips a line carrying `secret-exception` with its reason, and the files that hold
patterns on purpose — itself and `SECRET_PATTERN_HOMES` or `PATTERN_HOMES` in `.agents/project.py`. It prints only
paths, pattern ids, counts and line numbers, never a file's text. It does not see a secret with no fixed shape, a
Kconfig `default` on a line apart from its option's name, one split across lines or encoded, a letters-only password
under 16 characters, binary files (an NVS image, a frame of the glass), or files over 5 MB (named as not read). Any hit
exits 1; a file named that cannot be read, a `.agents/project.py` that fails to load, or a project pattern that does
not compile exits 2.

## Traps

- **"Gemini not ready" long after the key was saved** → a mistyped or truncated key, or one with a trailing newline →
  trim whitespace on entry, refuse only text no key could be, and let Google's check judge the rest (Do 7).
- **A password is still on the Sticky after it slept or was switched off** → the screen left with the field revealed,
  and e-paper keeps its last image with no power → mask before the screen leaves (Do 5).
- **A faint trace of a character after the password is masked** → the partial refresh's ghost → judge it on the
  glass on both boards; a full refresh clears it (SECRETS §3).
- **A password appears in the serial log** → it was typed at the console, which echoes an unknown line (Never).
- **A shipped build still takes a secret on its console** → the bench option stayed in an existing `sdkconfig`, which
  the defaults files do not override → build each overlay in its own folder with its own `sdkconfig`, and the release
  from `build/` (Do 10).
- **The Wi-Fi password is in git** → it was set through ESP-IDF's example Kconfig option → take it at run time; change
  the router's password (Do 1).
- **The board crashes when saving a secret** → the write ran on a task whose stack is in PSRAM → write from a task with
  an internal-RAM stack (Do 9).
- **NVS still reads as encrypted after `idf.py erase-flash`** → an HMAC key lives in eFuse and derives the same keys →
  a build with the HMAC scheme was flashed, which no agent does (Never).
- **A search for a leaked key prints the key** → `grep -n` shows the matching line → `grep -l`, `grep -c` or the scan
  (Do 12).
- **A bench file is committed** → it was renamed, and only its exact name is ignored → keep the name, or move it to the
  home folder (Do 11).

## Sources

| Topic | Where |
| --- | --- |
| The rules, their reasons and the ESP-IDF guidance | [references/secrets.md](references/secrets.md) |
| What NVS keeps, the release's three parts, what a release refuses | [APP_ARCHITECTURE §8](../../../docs/APP_ARCHITECTURE.md#8-browser-flashing) |
| The password field, its mask, reveal and wipe | [SECRETS §5](references/secrets.md#5-working-copies); `components/widgets/src/text_input.cpp` |
| The Wi-Fi screen and its keyboard step | [FOLLOUP_UI_PORT §16](../../../docs/FOLLOUP_UI_PORT.md#16-how-wi-fi-is-built) |
| The CH343P's download path | [STICKY_HARDWARE_SPECS §1.1](../../../docs/STICKY_HARDWARE_SPECS.md#11-pins-and-boot) |
| NVS, NVS encryption, the NVS partition generator | ESP-IDF Programming Guide, "Non-Volatile Storage Library", "NVS Encryption", "NVS Partition Generator Utility" |
| Flash encryption, secure boot, eFuses | ESP-IDF Programming Guide, "Flash Encryption", "Secure Boot v2", "eFuse Manager", "Security Features Enablement Workflows" |
| Wi-Fi storage and provisioning | ESP-IDF Programming Guide, "Wi-Fi Driver"; migration guide 6.0, "Provisioning" |
| External RAM stacks, `sdkconfig` defaults | ESP-IDF Programming Guide, "Support for External RAM", "Project Configuration" |
| Removing a pushed secret | GitHub Docs, "Removing sensitive data from a repository" |
