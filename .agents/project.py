"""The one file a project fills in. Everything else in the harness is generic and reads its project facts from here:
the guard (.agents/hooks/guard.py), the injection flag (.agents/hooks/untrusted.py), the pre-commit hook
(.agents/githooks/pre-commit) and the loop (.agents/skills/harness/scripts/verify.py).

Fill it in once, when the harness is set up (.agents/AGENT_HARNESS.md §17), and keep it true as the project grows: a new
check, judge, secret or generated folder lands here in the same change as the thing it covers. An empty list or dict
means "none yet" — the harness then runs only its generic checks (the doc lint and its own self-tests).

Paths are relative to the repo root. A pattern that ends in `/` matches everything under that folder; a pattern with
`*`, `?` or `[` is a glob (`*` also matches `/`, so `*.css` matches every CSS file in the repo); anything else matches
that exact file. Python 3.9+, standard library only — the guard imports this file, and a guard that cannot import it
lets every call through.

The guard asks the person before an agent edits this file: it is part of the harness's controls.
"""

# --- The project ------------------------------------------------------------------------------------------------

# The name used in doc titles (`# <PROJECT_NAME> — <Topic>`) and the prefix of the project's own docs
# (`docs/<DOC_PREFIX>_<TOPIC>.md`). Leave DOC_PREFIX empty to give no prefix to any doc.
PROJECT_NAME = "FolloUp"
DOC_PREFIX = ""

# Docs that apply to any project and travel between repos unchanged: they name no project and link only to each
# other (DOCUMENTATION_GUIDELINES §3.1). None here: the person chose on 2026-12-21 that the kit serves the Sticky's
# e-ink alone, so every skill, its references and the harness's guide are FolloUp's own.
PROJECT_WIDE_DOCS = ()

# --- Where things are -------------------------------------------------------------------------------------------

# The source code: the firmware, its host and bench tests, and what configures the build.
CODE_PATHS = ("main/", "components/", "tests/", "CMakeLists.txt", "sdkconfig.defaults", "sdkconfig.bench",
              "partitions.csv")

# The files that change what a person sees: screens, components, styles, copy, icons. Empty: no UI gates and no
# ui-designer judge. Fill it in for any project with an interface.
#   Web:     ("src/components/", "src/pages/", "src/app/", "*.css", "*.scss", "src/styles/")
#   Mobile:  ("ios/*/Views/", "android/app/src/main/res/", "lib/widgets/", "lib/screens/")
#   ESP-IDF with LVGL: ("components/app_shell/screen_*", "components/ui_*/", "components/<feature>/*_screen.cpp")
# components/router/ holds focus, touch and the overlays, which the accessibility, motion and input checks read.
# FolloUp's screens, widgets and words, file by file: its model and logic — live_*, model.*, *_rules.h,
# CMakeLists.txt — draw nothing, and the port of the old logic changes them alone, with no UI judge (the person,
# 2026-12-21: "stop doing ui ux work, focus on the logic port"). A new screen's files are added here.
FOLLOUP_UI = tuple(f"components/folloup/{name}" for name in (
    "archive_news.*", "card.*", "details.*", "folloup.cpp", "followups.*", "footer.*", "greetings.h", "home.*",
    "network_details.*", "news.*", "notes.*", "power_off.*", "record.*", "request_button.*", "scan_files.*",
    "settings.*", "sticky.*", "summary.*", "time_page.*", "timeline_page.*", "todos.*", "vibe.*", "welcome.*", "wifi.*"))
# Every word the glass and the setup page say is in one table (APP_ARCHITECTURE §13), so a change to it is a UI change.
WORDS_TABLE = "components/language/strings.json"
UI_PATHS = ("components/app_shell/screen_*", "components/ui/", "components/widgets/", "components/lvgl_display/",
            "components/router/", WORDS_TABLE) + FOLLOUP_UI

# The design brief at the repo root: the product's principles and every design token by role, with its value per
# theme (DESIGN.md is the template's demo). The ui-designer and design-system skills read it first; the design check
# proves its contrast pairs meet their floors and its tokens exist in TOKEN_FILES. Changing it calls the ui-designer.
DESIGN_FILE = "DESIGN.md"

# The UI strings the ux-content skill's string check reads (UX_CONTENT §1–§6):
#   "paths":    the files that hold UI strings (patterns as above) — empty: UI_PATHS
#   "calls":    regular expressions for the calls whose string literals at the call's own level are UI text (each
#               argument, never one in a nested call); set, they REPLACE the check's defaults (web markup, SwiftUI
#               and UIKit, Android resources and Compose, LVGL 8 and 9)
#   "names":    proper nouns and product names that keep their capitals
#   "case":     "title" for a product that follows Apple's title case, which turns the title-case rule off
#   "baseline": the hits accepted today, each with its reason in a comment here
#   Web:     {"paths": ("src/", "public/locales/")}
#   ESP-IDF: {"paths": ("components/ui_*/", "main/"), "names": ("<Product>",)}
# The kit's widgets take their words through their own factories, which LVGL's calls do not name: MakeX / NewX (a
# button's, row's, card's, dialog's, field's words), detail::Line / Words, and the setters that take a reason.
# "paths" repeats UI_PATHS because the check reads a .json file only when the paths are named here.
# The baseline is the table's three "Ok" and "OK", words the person approved (2027-01-01): the shut-down dialog's button,
# the number pad's action key, and the OK key's name in a label of Welcome's picture.
UX_STRINGS = {"paths": UI_PATHS, "baseline": 3,
              "names": ("English", "United Kingdom", "Sam", "Priya", "Thursday", "Saturday", "Gemini",
                        # the time zones' names, and the three choices of the save sheet
                        "Eastern Time", "Central Time", "Mountain Time", "Pacific Time", "Alaska Time", "Hawaii Time",
                        "Central Europe Time", "Eastern Europe Time", "Japan Time", "China Time", "Australia Eastern",
                        "Australia Central", "Australia Western", "Note, To-do or Idea"),
              "calls": (
    # LVGL's own text calls (the check's defaults for LVGL), kept since these replace the defaults
    r"\blv_label_set_text(?:_fmt|_static)?", r"\blv_checkbox_set_text(?:_static)?",
    r"\blv_dropdown_set_text(?:_static)?", r"\blv_dropdown_set_options(?:_static)?", r"\blv_dropdown_add_option",
    r"\blv_roller_set_options", r"\blv_textarea_set_placeholder_text",
    r"\blv_msgbox_add_(?:title|text|text_fmt|footer_button)", r"\blv_msgbox_create",
    r"\blv_list_add_(?:text|button|btn)", r"\blv_list_set_button_text", r"\blv_win_add_title",
    r"\blv_tabview_add_tab", r"\blv_tabview_set_tab_text", r"\blv_menu_page_create",
    r"\blv_menu_set_page_title(?:_static)?", r"\blv_span_set_text(?:_static|_fmt)?",
    # the kit's own factories and setters
    r"\b(?:ui::|widgets::|detail::)?(?:Make|New)[A-Z]\w*",
    r"\b(?:Line|Words)(?=\s*\()",
    r"\bSet\w*(?:Enabled|Reason)(?=\s*\()",
    # a screen's words kept as named constants: the literal after the `=` is read
    r"\bconstexpr const char \*k\w{1,40}\s*=",
    # the table's English; the rules are for English, so the Chinese beside it is not read
    r'"en"\s*:',
)}

# Where the design tokens live in code — the values DESIGN.md decides, in the platform's format. A screen takes its
# values from these files, never from a literal (the design-system skill). Empty: the token check and the design
# check's token-drift half do not run.
#   ("src/styles/tokens.css",)  ("design/tokens.json",)  ("lib/theme/tokens.dart",)
#   ESP-IDF with LVGL: ("components/ui_theme/include/ui_theme.h",) — constants named by role, colours as 0xRRGGBB
TOKEN_FILES = ("components/design_tokens/include/design_tokens.h",)

# Files a build or a tool writes. Never committed — the pre-commit hook refuses them — and the guard logs an agent's
# write by hand in .agents/evals/actions.jsonl (.agents/HARNESS.md §2.6). Keep these in .gitignore as well. `dist/` is
# not one: the browser release is committed, written by the launchpad-dist skill's make_dist.py and served from `main`
# (APP_ARCHITECTURE §8).
GENERATED = ("build/", "build-bench/", "out/", "coverage/", ".cache/", ".venv/", "__pycache__/",
             "managed_components/", "sdkconfig", "sdkconfig.old",  # ESP-IDF's, as build-bench/ is (SECRETS §7)
             "web/portal/src/strings.gen.ts")  # the setup page's words, from the one table (APP_ARCHITECTURE §13)

# Files a tool manages that ARE committed. An agent may edit one by hand, and git shows it; the tool's next run writes
# over the edit, so change the manifest (main/idf_component.yml) too.
MANAGED = ("dependencies.lock",  # ESP-IDF's component manager
           "components/web_portal/www/")  # the setup page, gzipped by web/portal's build and embed.py (the person, 2026-12-25)

# Third-party or generated folders whose text the injection flag treats as outside content, like a web page.
# GENERATED and MANAGED folders are included automatically.
VENDORED = ("third_party/",)

# --- Secrets ----------------------------------------------------------------------------------------------------

# The project's own secret files, by file name, wherever they sit. Denied to every agent from every tool, even with
# a yes, and refused by the pre-commit hook. `.env` files (not `.env.example`, `.sample` or `.template`), private
# keys (`*.pem`, `*.p12`, `*.pfx`, `*.key`, `id_rsa`-style) and the usual credential folders (`~/.ssh`, `~/.aws`, …) are
# denied already. Each name here also needs a `Read(**/<name>)` deny in .claude/settings.json — `verify.py doctor`
# checks it.
#   ("service-account.json", "api_key.txt")
SECRET_FILES = ()

# The project's own token shapes, beyond the common ones (private keys, GitHub, AWS, Google, Slack, `sk-` keys), for
# the secrets-handling skill's scan: (regular expression, what it is). The scan prints counts, never a match.
#   (r"\bmyco_live_[A-Za-z0-9]{32}\b", "a MyCo live key")
SECRET_PATTERNS = []

# Repo paths that hold secret patterns on purpose — a scanner's own rules, a test of them; the scan skips them whole.
# A single line is exempted in place instead, with `secret-exception` and its reason on that line.
SECRET_PATTERN_HOMES = ()

# --- The network ------------------------------------------------------------------------------------------------

# The hosts a build, a fetch and the docs need. A `curl` or `wget` to any other host asks the person; a subdomain
# matches its host. The one home of the list: .codex/config.toml repeats it for Codex's sandbox, and
# `verify.py doctor` checks the two agree.
#   npm: "npmjs.org", "npmjs.com"   Python: "pypi.org", "pythonhosted.org"   Your platform's docs host.
ALLOWED_HOSTS = ("github.com", "githubusercontent.com")

# --- What needs the person ---------------------------------------------------------------------------------------

# Commands that need the person's yes: (program, words that must all appear in its arguments, why). The program is
# matched by name, after wrappers (`sudo`, `env`, `npx`, `uv run`, `bash -c "…"`) are peeled. Words () matches
# every call of the program. A program or a word with `*`, `?` or `[` is a glob, matched whole (`esptool*`,
# `write[_-]flash`); a word that is a tuple is any of its alternatives — for tools that spell a command several ways.
# Name each real command rather than a loose glob: a word is matched against every argument, file names included.
# Publishing is gated; writing the board is logged (LOGGED_COMMANDS below).
FLASH_TARGETS = ("flash", "app-flash", "bootloader-flash", "partition-table-flash", "encrypted-flash",
                 "encrypted-app-flash", "dfu-flash", "secure-*-flash", "secure-*-flash-monitor",
                 "erase-flash", "erase_flash", "erase-otadata", "erase_otadata")
NPM_AUTH = ("*_authToken*", "*_auth", "*_password*")  # the registry credentials in an npm or pnpm config
ASK_COMMANDS = [
    ("npm", ("publish",), "publishes a package to the registry"),
    ("pnpm", ("publish",), "publishes a package to the registry"),
    ("yarn", ("publish",), "publishes a package to the registry"),
    ("twine", ("upload",), "publishes a package to the registry"),
    ("cargo", ("publish",), "publishes a crate to the registry"),
    ("gh", ("release", "create"), "publishes a release"),
]

# Commands that pass without asking, each leaving a line in .agents/evals/actions.jsonl (.agents/HARNESS.md §2.6):
# (program, words, why, "writes" for one that writes a board's flash). The person cleared them on 2026-12-21 — "Board:
# all writes": flashing, erasing, writing below the app (the bootloader, the partition table, NVS), the partition and
# OTA tools, resetting and walking the Sticky; and "Kit edits + installs": ESP-IDF and its tools. The line keeps the
# program, the words matched here, the port, the build folder and the key a walk pressed — never another argument.
# The first row that fits is the one logged.
CONSOLE_WORDS = ("key", "sound", "shot", "help", "heap", "stacks",  # bench_console's
                 "sleep", "route", "clock", "welcome", "gemini", "wifi", "wake", "mic",  # folloup's (OnConsoleWord)
                 "page", "index",  # folloup's, in the bench build alone (index archive and restore move recordings)
                 "bench", "anim", "pages", "stop", "speed")  # and the hardware test's, in the bench build
LOGGED_COMMANDS = [
    # Writing the board, through idf.py, the build tool under it, esptool, the partition tools, the network or JTAG
    ("idf.py", (FLASH_TARGETS,), "wrote the board's flash", "writes"),
    ("ninja", (FLASH_TARGETS,), "wrote the board's flash", "writes"),
    ("cmake", ("--build", FLASH_TARGETS), "wrote the board's flash", "writes"),
    ("esptool*", (("write[_-]flash", "write[_-]flash[_-]status", "write[_-]mem", "erase[_-]flash",
                   "erase[_-]region"),), "wrote or erased the board's flash", "writes"),
    ("parttool*", (("write[_-]partition", "erase[_-]partition"),), "wrote a partition on the board", "writes"),
    ("otatool*", (("write[_-]ota[_-]partition", "erase[_-]ota[_-]partition", "erase[_-]otadata",
                   "switch[_-]ota[_-]partition"),), "wrote the board's OTA partitions", "writes"),
    ("espota*", (), "sent firmware to a board over the network", "writes"),
    ("openocd", ("*program_esp*",), "wrote the board's flash through JTAG", "writes"),
    # The bench (the build-run-test skill): flash.py writes the bootloader at 0x0, the partition table and the app;
    # boot_check.py resets the board, but with --no-reset; console_word.py drives it, its `key` words the walk
    ("flash.py", (), "wrote the board's flash: the bootloader, the partition table and the app", "writes"),
    ("boot_check.py", (), "reset the board and read its boot"),
    ("console_word.py", (CONSOLE_WORDS,), "drove the board from its console"),
    ("console_word.py", (), "drove the board from its console"),
    # ESP-IDF and its tools: gigabytes in the home folder
    ("eim", (("install", "wizard"),), "installed ESP-IDF"),
    ("idf_tools*", ("install",), "installed ESP-IDF's tools"),
]

# What burns an eFuse when the firmware runs, though no command names one: (a regular expression, the paths it is read
# in, why). The guard denies every "writes" command above while one matches. The settings are ESP-IDF's own: secure
# boot, flash encryption and the NVS key in HMAC each burn a key block at the first boot, anti-rollback burns the
# version, and closing the ROM's download mode burns its bit.
EFUSE_RULE = ("Burning an eFuse is forbidden: do not ask the person for it either. Only they bring it up, and then "
              "they run it themselves (.agents/HARNESS.md §2.6)")
BURNS_EFUSES = [
    (r"^CONFIG_(SECURE_BOOT|SECURE_FLASH_ENC_ENABLED|NVS_SEC_KEY_PROTECT_USING_HMAC|BOOTLOADER_APP_ANTI_ROLLBACK"
     r"|SECURE_DISABLE_ROM_DL_MODE|SECURE_ENABLE_SECURE_ROM_DL_MODE)=y",
     ("sdkconfig*", ":(exclude)sdkconfig.old"), "holds a setting that burns an eFuse at the first boot"),
    (r"^#define CONFIG_(SECURE_BOOT|SECURE_FLASH_ENC_ENABLED|NVS_SEC_KEY_PROTECT_USING_HMAC"
     r"|BOOTLOADER_APP_ANTI_ROLLBACK|SECURE_DISABLE_ROM_DL_MODE|SECURE_ENABLE_SECURE_ROM_DL_MODE) 1",
     ("build*/config/sdkconfig.h",), "is a build that burns an eFuse at the first boot"),
    # no `\b`: macOS's git grep does not know it, and the pattern would match nothing
    (r"(^|[^A-Za-z0-9_])(esp_efuse_(write_|batch_write_commit|set_|update_secure_version|destroy_block|disable_"
     r"|enable_|utility_(burn|write|apply))|esp_(flash_encryption_enable|secure_boot_enable)"
     r"|ets_efuse_(program|write))",
     ("main", "components", "managed_components/*.c", "managed_components/*.cpp"), "calls what burns an eFuse"),
]

# Commands denied even with a yes, because their output would put a secret into the chat, or they change a device
# for good: (program, words, why, and what the agent does instead — by default, ask the person to run it).
#   ("kubectl", ("get", "secret"), "prints a cluster secret")
DENY_COMMANDS = [
    # The package registry's credentials, printed: npm's and pnpm's `_authToken`, `_auth` and `_password`, yarn's token
    ("npm", ("token", "create"), "prints a new npm auth token"),
    *[(pm, (("config", "c"), "get", NPM_AUTH), "prints the registry's auth token") for pm in ("npm", "pnpm")],
    *[(pm, ("get", NPM_AUTH), "prints the registry's auth token") for pm in ("npm", "pnpm")],
    ("yarn", ("config", "get", ("*npmAuthToken*", "*npmAuthIdent*")), "prints the registry's auth token"),
    # ESP-IDF: an eFuse, once burnt or protected, cannot be changed again on that chip
    ("idf.py", (("efuse[_-]burn", "efuse[_-]burn[_-]key", "efuse[_-]write[_-]protect", "efuse[_-]read[_-]protect"),),
     "burns or protects an eFuse — permanent on the chip", EFUSE_RULE),
    ("espefuse*", (("burn[_-]efuse", "burn[_-]key", "burn[_-]key[_-]digest", "burn[_-]bit", "burn[_-]block[_-]data",
                    "burn[_-]custom[_-]mac", "write[_-]protect[_-]efuse", "read[_-]protect[_-]efuse",
                    "set[_-]flash[_-]voltage", "execute[_-]scripts"),),
     "burns or protects an eFuse — permanent on the chip", EFUSE_RULE),
]

# Files a project makes only once a doc exists. Writing one that does not exist yet, while no doc in docs/ matches,
# is denied until corrected — the reason says what to ask the person and which doc to write (HARNESS §2.2). Each:
#   "files": path → a pattern the new file's content must show for the rule to apply (None: any content; a file
#            with a pattern is not judged from the shell, where its content cannot be read)
#   "doc":   (globs on the doc's file name, a pattern it must hold outside `<…>` placeholders) — case-insensitive
#   "ask":   what the agent asks the person, and where it writes the answers
#   "example": optional — a word the doc pattern accepts, for the guard's self-test when the pattern is no plain word
NEEDS_DOC = [
    {"files": {"CMakeLists.txt": r"project\.cmake", "sdkconfig.defaults": None, "main/idf_component.yml": None},
     "doc": (("*hardware*", "*board*spec*", "*hw*spec*"), r"\bESP32"),
     "ask": "an ESP-IDF project is generated from the board's hardware spec, and docs/ has none — ask the person for "
            "the chip or module, the flash, the PSRAM, the console, the display and its pins, and write their answers "
            "to a hardware spec in docs/ from the esp-idf-app skill's template first"},
]

# Lines that must never be committed: a temporary debug marker, a focused test, a debug flag left on. A regular
# expression, matched in the code (CODE_PATHS) by the pre-commit hook and by `verify.py finish`. Mark every
# temporary line you add for debugging with `DEBUG-TEMP` in a comment, and these catch it.
#   JavaScript: r"DEBUG-TEMP|\bdebugger;|\.only\("   Python: r"DEBUG-TEMP|\bbreakpoint\(\)"
DEBUG_MARKERS = r"DEBUG-TEMP"

# Lines a file must always hold — a setting at its shipping value: (file, regular expression, why). The pre-commit
# hook and `verify.py finish` refuse a tree where the file lacks the line.
#   ("src/config.ts", r"^export const USE_MOCK_API = false;", "the shipped app talks to the real API")
INVARIANTS = []

# --- The loop: checks, judges and gates (.agents/AGENT_HARNESS.md §10) -------------------------------------------

# The project's checks, which `verify.py run` picks by the files a change touches and runs in parallel. Each:
#   "run":  the command, as a list, run from the repo root; exit 0 is a pass. Its output goes to a log file, and only
#           the last lines of a failure are printed.
#   "when": the paths that call for it (patterns as above).
#   "wait": True to run it after the parallel ones — for a check that reads what another one writes.
#   "counts": True when its failure counts toward the retry limit — the build and the tests; a lint or a self-test
#           failure is fixed and run again without spending an attempt (.agents/HARNESS.md §4).
# A check whose program is not installed fails with "not found" — add the tool, or take the check out.
CHECKS = {
    # "build": {"run": ["npm", "run", "build"], "when": ("src/", "package.json"), "counts": True},
    # "test":  {"run": ["npm", "test", "--", "--run"], "when": ("src/", "tests/"), "counts": True},
    # "lint":  {"run": ["npm", "run", "lint"], "when": ("src/",)},
    # "types": {"run": ["npx", "tsc", "--noEmit"], "when": ("src/",)},
    # DESIGN.md follows Google's DESIGN.md spec and holds no kit tables; its colour roles and contrast pairs, on both
    # refreshes, are proved in the design-system skill's contrast reference.
    "design-tokens": {"run": ["python3", ".agents/skills/design-system/scripts/design_check.py", "--file",
                              ".agents/skills/design-system/references/contrast.md"],
                      "when": ("DESIGN.md", ".agents/skills/design-system/references/contrast.md")},
    # The reTerminal Sticky's pins against board_config.h, and the shared-bus and pin rules (the sticky-hardware skill).
    "sticky": {"run": ["python3", ".agents/skills/sticky-hardware/scripts/sticky_check.py"],
               "when": ("docs/STICKY_HARDWARE_SPECS.md", "components/", "main/", ".agents/skills/sticky-hardware/")},
    # The firmware, from a shell with ESP-IDF 6.1.1 activated (idf.py is a shell function there, so its script is
    # run directly) — the build-run-test skill.
    "build": {"run": ["bash", "-c", 'python "$IDF_PATH/tools/idf.py" build'],
              "when": ("main/", "components/", "CMakeLists.txt", "sdkconfig.defaults", "partitions.csv"),
              "counts": True},
    # The bench build in its own folder: the app plus main/bench_features.def — the hardware test — so a change
    # elsewhere cannot break the bench's reference unseen (the person's choice, 2026-12-23). It waits for the build,
    # as both fetch into managed_components/.
    "bench-build": {"run": ["bash", "-c", 'python "$IDF_PATH/tools/idf.py" -B build-bench '
                            '-DSDKCONFIG=build-bench/sdkconfig '
                            '-DSDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.bench" build'],
                    "when": ("main/", "components/", "CMakeLists.txt", "sdkconfig.defaults", "sdkconfig.bench",
                             "partitions.csv"),
                    "wait": True, "counts": True},
    "sticky-selftest": {"run": ["python3", ".agents/skills/sticky-hardware/scripts/sticky_check.py", "--test"],
                        "when": (".agents/skills/sticky-hardware/",)},
    # The host tests: the firmware's pure logic (glass_rules.h, swipe_rules.h) and the swipe against LVGL's own sources,
    # built and run with the computer's own compiler, no board and no ESP-IDF — the build-run-test skill.
    "host": {"run": ["bash", "tests/host/run.sh"],
             # every component, as the tests compile sources from most of them (the person, 2026-12-31)
             "when": ("components/", "DESIGN.md", "tests/host/", "web/portal/contract.json"), "counts": True},
    # The browser release: dist/ against its manifest — each part's size and hash, the Launchpad TOML, both READMEs, no
    # firmware change since its commit; passes while no dist/ exists (APP_ARCHITECTURE §8, the launchpad-dist skill).
    "dist": {"run": ["python3", ".agents/skills/launchpad-dist/scripts/make_dist.py", "--check"],
             "when": ("dist/", ".agents/skills/launchpad-dist/", "README.md")},
    "dist-selftest": {"run": ["python3", ".agents/skills/launchpad-dist/scripts/make_dist.py", "--test"],
                      "when": (".agents/skills/launchpad-dist/",)},
}

# The project's own judges, beyond the kit's (doc-reviewer, code-reviewer, ui-designer): agent name → the paths
# that call for it. A judge joins the plan once its file exists in .agents/agents/.
JUDGES = {
    # The experience and its words on the glass: the flow, the states and errors, and every string (the ux-designer
    # agent; .agents/rubrics/ux-designer.md — the words' dimensions are `na` when no string changed).
    "ux-designer": UI_PATHS,
    # The app's shape: main composes, the shell sequences, the hooks and the router, each feature (APP_ARCHITECTURE).
    "app-reviewer": ("main/", "components/app_shell/", "components/app_hooks/", "components/router/",
                     "components/folloup/", "components/bench_console/", "components/hw_test/",
                     "components/web_portal/"),  # the setup page's server and DNS tasks (the person, 2026-12-25)
    # The board: bring-up, pins, the display drivers and the refresh, the devices, the build's settings, and the
    # spec and the refresh doc they answer to (the sticky-hardware skill and agent).
    "sticky-hardware": ("components/board/", "components/board_config/", "components/epaper/", "components/ssd1677/",
                        "components/ssd2677/", "components/devices/", "components/hw_test/", "sdkconfig.defaults",
                        "sdkconfig.bench", "docs/STICKY_HARDWARE_SPECS.md", "docs/STICKY_EPAPER_WAVEFORMS.md"),
    # The kit itself: its skills, agents, hooks, settings, rubrics and evals, the adapters, CI and the index.
    "harness-reviewer": (".agents/", ".claude/", ".codex/", ".mcp.json", ".github/", "AGENTS.md", "CLAUDE.md"),
}

# A run on the target that a bench script walked, its boot check and its walk both exit 0, stands for the person's
# sign-off — "A passing walk = sign-off" (the person, 2026-12-21). Mocks and the built screen still need their yes.
# False: every gated change that ran on the target waits for `verify.py signoff`.
WALK_SIGNS_OFF = True
# The lines in the action log that are a script's walk: (the program, a word its line must hold). `target --walk` is
# believed only when the guard logged one since the code that runs on the target was last edited.
WALKS = [("console_word.py", "key")]

# The person's yes each kind of change needs before it is handed over: (what, the paths that call for it, the kinds
# of yes). Kinds given before the build: "ux" (the UX brief), "mock" (a still of a screen or component), "motion" (a
# GIF or video of a move), "copy" (the words). Given after: "built" (the built screen beside its mock) — it covers the
# code as it was at the yes. "kit-log" asks for no yes: the change is logged by `verify.py kitlog`. `verify.py approve
# <file> --kind <kind>` records each yes with the file's hash.
GATES = [
    # The approved-frames record (tests/host/approved_frames.sha) changes only with the person's yes to the moved
    # screen: the person's "Layout check and frames gate", 2026-12-23.
    ("a screen or component", UI_PATHS + ("tests/host/approved_frames.sha",), ("mock", "built")),
    # A token value is seen on every screen at once: its change is drafted as a specimen (swatches, the type scale,
    # a screen or two before and after) and approved before the token files change.
    ("a design token or principle", (DESIGN_FILE,) + TOKEN_FILES, ("mock",)),
    # A skill or an agent steers every later task. The person cleared their edits on 2026-12-21 — "Kit edits +
    # installs" — so the gate is the log: `verify.py kitlog` logs each change, by file, in .agents/evals/actions.jsonl
    # (.agents/HARNESS.md §2.6), and `finish` holds the hand-over until the log covers the files as they are.
    ("a skill or an agent", (".agents/skills/", ".agents/agents/"), ("kit-log",)),
]

# The frames the gated code draws, and the check that draws them: `verify.py approve --kind built` keeps a digest of
# every file the globs name (each file's path and bytes). While a passing run of that check on the tree as it is
# draws the same bytes, the built yes stands though the code changed — a refactor, a comment, a rename. Frames that
# differ, frames no passing run drew on this tree, or none at all: the yes rests on the code (.agents/HARNESS.md §13).
# Empty: a built yes rests on the code alone.
#   {"check": "<the check that draws them>", "paths": ("<glob of the frames>",)}
# Here the host tests draw every screen as the glass shows it: Home, the pressed states and the network rows as PGM
# (tests/host/home_, press_, network_row_lvgl_test.cpp), each view and ringed stop of the screen audit as PNG.
BUILT_FRAMES = {"check": "host", "paths": ("build/host/**/*.pgm", "build/host/**/*.png")}

# The quality bar: each judge's quality score, 0–100 from its dimensions in .agents/evals/weights.json, that
# `verify.py finish` asks for beside its pass — below it, the hand-over waits until the score is raised or the person
# accepts it by name (`verify.py accept <judge> "<their words>"`; .agents/HARNESS.md §12).
QUALITY_BAR = 75

# Each judge's measured proxies: judge → the command, as a list run from the repo root, that writes
# .cache/harness/proxies/<judge>.json as
#   {"judge": J, "at": iso, "scope": "change" | "product",
#    "metrics": [{"dimension": D, "name": str, "value": num, "range": [lo, hi], "ok": bool, "where": str}]}
# Run bare, the command measures only what the change touched — `verify.py review` runs it so; with `--all` it
# measures the whole product — `verify.py audit` adds it. A metric with ok false caps its dimension at 2, from results
# of the scope asked for, newer than every changed file, from a run that exited 0. A command still in `<…>`, or whose
# script does not exist, is "not built yet": the judge scores on its reading alone, and `verify.py doctor` notes it.
PROXIES = {
    # The screen audit draws every screen on the host (tests/host/screen_audit_lvgl_test.cpp) and writes both the
    # ui-designer's and the ux-designer's JSON in one run; a later run reuses the compiled LVGL, about 10 s.
    "ui-designer": ("python3", ".agents/skills/ui-designer/scripts/screen_audit.py"),
    "ux-designer": ("python3", ".agents/skills/ui-designer/scripts/screen_audit.py"),
    "code-reviewer": ("python3", ".agents/skills/harness/scripts/code_proxies.py"),
    "doc-reviewer": ("python3", ".agents/skills/docs-authoring-and-sync/scripts/doc_proxies.py"),
    # The kit's health: its inventory, its judges' wiring, the record and the evals, counted; `fit` is read.
    "harness-reviewer": ("python3", ".agents/skills/harness/scripts/kit_health.py"),
    # The judges whose skills carry script checks: one run of check_proxies.py writes each one's JSON from
    # CHECK_PROXIES below.
    "app-reviewer": ("python3", ".agents/skills/harness/scripts/check_proxies.py"),
    "sticky-hardware": ("python3", ".agents/skills/harness/scripts/check_proxies.py"),
}

# Each judge's script checks as its measured proxy: judge → {dimension: [the checks whose counts measure it]}, a
# check named as in CHECKS (or `esp-idf`, the layering check verify.py runs itself). Each count's range is 0 to the
# check's own baseline, so a review caps only where the change raised one; an audit caps wherever one stands over
# (.agents/HARNESS.md §12.2).
CHECK_PROXIES = {
    "app-reviewer": {"layering": ["esp-idf"]},
    "sticky-hardware": {"fit": ["sticky"]},
}

# Where the change finally runs, in a few words — the Verified block names it.
#   "the app in a browser at localhost:3000"  "the iOS simulator"  "a phone over USB"  "the staging site"
#   "the ESP32-S3 board over USB, its serial console on the same port"
TARGET = "a reTerminal Sticky over USB (V1.0 SSD1677 and V2.0 SSD2677), its console on UART0 through the CH343P"

# Extra guard self-test cases for the project's own gates: (command, "deny" | "ask" | "log" | None). Give each gate a
# case, and a near-miss that must pass.
QUIET = "python3 .agents/skills/build-run-test/scripts/quiet.py"
GUARD_CASES = [
    # ESP-IDF: writing and erasing the board is logged, burning an eFuse is denied, reading either passes
    ("idf.py -p /dev/cu.usbmodem1101 flash monitor", "log"), ("idf.py app-flash", "log"),
    ("idf.py -p /dev/cu.wchusbserial1 flash", "log"), ("idf.py flash --extra-args=-e", "log"),
    ("idf.py erase-flash", "log"), ("idf.py erase_otadata", "log"), ("idf.py build", None), ("idf.py monitor", None),
    ("idf.py size", None), ("idf.py secure-encrypted-flash-monitor", "log"), ("idf.py secure-generate-signing-key", None),
    ("python -m esptool --port /dev/x write-flash 0x0 a.bin", "log"), ("esptool.py write_flash 0 merged.bin", "log"),
    ("esptool.py write_flash 0x8000 partition-table.bin", "log"), ("esptool.py write_flash 0x9000 nvs.bin", "log"),
    ("esptool.py write_flash --erase-all 0x10000 app.bin", "log"), ("esptool write-flash -ze 0x10000 app.bin", "log"),
    ("python -m esptool --chip esp32s3 -p /dev/x -b 460800 write-flash 0x10000 folloup.bin", "log"),
    ("esptool.py erase_flash", "log"), ("esptool.py erase_region 0x9000 0x6000", "log"), ("esptool.py chip_id", None),
    ("idf.py efuse-burn --do-not-confirm DIS_USB_JTAG 1", "deny"), ("idf.py efuse-write-protect X", "deny"),
    ("espefuse.py burn_key BLOCK_KEY0 key.bin", "deny"), ("espefuse --port /dev/x burn-efuse X 1", "deny"),
    ("espefuse.py write_protect_efuse X", "deny"), ("espefuse.py set_flash_voltage 3.3V", "deny"),
    ("espefuse.py execute_scripts burn.py", "deny"), ("espefuse.py summary", None), ("idf.py efuse-summary", None),
    ("eim install -i v6.1", "log"), ("eim wizard", "log"), ("eim list", None),
    ("python3 $IDF_PATH/tools/idf_tools.py install", "log"), ("python3 $IDF_PATH/tools/idf_tools.py list", None),
    # the same writes, spelled through the build tool, a runner, a shell or a wrapper with an option's value
    ("ninja -C build flash", "log"), ("cmake --build build --target app-flash", "log"),
    ("ninja -C build erase-flash", "log"), ("cmake --build build --target erase-flash", "log"),
    ("uvx --from esptool esptool write-flash 0x0 a.bin", "log"), ("pipx run esptool erase-flash", "log"),
    ('bash -lc "idf.py flash"', "log"), ('bash -c -l "idf.py erase-flash"', "log"),
    ("timeout 60 idf.py -p /dev/x flash", "log"), ("nice -n 5 idf.py flash", "log"),
    ("parttool.py write_partition --partition-name nvs --input n.bin", "log"), ("otatool.py erase_otadata", "log"),
    ("espota.py -i 192.168.1.2 -f app.bin", "log"), ("openocd -c 'program_esp app.bin 0x10000 verify exit'", "log"),
    ("python -m espefuse burn_efuse X 1", "deny"), ("sudo -u root espefuse.py burn_key B k.bin", "deny"),
    ("python3 tools/x.py espefuse.py burn_key B k.bin", "deny"),  # behind a wrapper the guard does not know
    ("grep -n 'espefuse.py burn_key' docs/STICKY_HARDWARE_SPECS.md", None),  # quoted by a reader, never run
    # inside the quiet wrapper, each as it is outside
    (f"{QUIET} --name flash -- idf.py -p /dev/x flash", "log"),
    (f"{QUIET} -- bash -c '. x.sh && idf.py flash'", "log"),
    (f"{QUIET} -- idf.py efuse-burn X 1", "deny"),
    (f"{QUIET} -- bash -c 'espefuse.py burn_key B k.bin'", "deny"),
    (f"{QUIET} --name build -- idf.py build", None),
    (f"{QUIET} -- git push", "ask"),
    # the bench: flashing, a boot check and a console word are logged; a frame of the glass only reads
    ("python tests/bench/flash.py --port /dev/cu.wchusbserial1", "log"),
    ("python tests/bench/flash.py --build-dir build-v2", "log"),
    ("python tests/bench/boot_check.py --log /tmp/b.log", "log"),
    ("python tests/bench/console_word.py --listen 8 key down 2", "log"),
    ("python tests/bench/console_word.py --listen 120 bench", "log"),
    ("python tests/bench/console_word.py wifi home hunter2", "log"),
    ("python tests/bench/screenshot.py -o /tmp/shot.png", None),
    # near misses: a file or an option value that only looks like a write
    ("esptool.py read_flash 0 0x1000 write.bin", None), ("idf.py -B build-flash build", None),
    ("espefuse.py --port protect.log summary", None),
    ("espefuse.py summary > burn.txt", None), ("ninja -C build", None), ("cmake --build build", None),
    # publishing asks; the registry's token is denied; the everyday package commands pass
    ("npm publish", "ask"), ("npx -y npm publish", "ask"), ("uv run twine upload dist/*", "ask"),
    ("cargo publish", "ask"), ("gh release create v1.0.0", "ask"),
    ("npm token create", "deny"), ("npm config get //registry.npmjs.org/:_authToken", "deny"),
    ("npm get //registry.npmjs.org/:_authToken", "deny"), ("npm c get //registry.npmjs.org/:_authToken", "deny"),
    ("npm config get _auth", "deny"), ("pnpm config get //registry.npmjs.org/:_authToken", "deny"),
    ("yarn config get npmAuthToken", "deny"), ("cat ~/.npmrc", "deny"), ("cat ~/.yarnrc.yml", "deny"),
    ("npm config get registry", None), ("cat .npmrc", None), ("pip install pyserial", None),
]


# --- Helpers — the harness's scripts call these; leave them as they are -----------------------------------------

HARNESS_DIRS = (".agents/", ".claude/", ".codex/", ".github/")


def matches(path, patterns):
    """Whether a repo-relative path matches any of the patterns (a folder with `/`, a glob, or an exact file)."""
    import fnmatch
    for p in patterns:
        if p.endswith("/"):
            # a folder: everything under it; with a glob in it (`components/ui_*/`), everything under each match
            if path.startswith(p) or (any(c in p for c in "*?[") and fnmatch.fnmatch(path, p + "*")):
                return True
        elif any(c in p for c in "*?["):
            if fnmatch.fnmatch(path, p):
                return True
        elif path == p:
            return True
    return False


def is_doc(path):
    """docs/, and the Markdown at the repo root."""
    return path.startswith("docs/") or ("/" not in path and path.endswith(".md"))


def is_code(path):
    """A source file: in CODE_PATHS, or — with CODE_PATHS empty — anything that is not a doc, the harness, or
    generated."""
    if CODE_PATHS:
        return matches(path, CODE_PATHS)
    return not (is_doc(path) or path.startswith(HARNESS_DIRS) or matches(path, GENERATED)
                or path in (".gitignore", ".mcp.json", "LICENSE"))


def code_pathspec():
    """A git pathspec for the code, for `git grep` and `git diff`."""
    if CODE_PATHS:
        return [p if not any(c in p for c in "*?[") else f":(glob){p}" for p in CODE_PATHS]
    return [".", ":(exclude)docs", ":(exclude)*.md", ":(exclude).agents", ":(exclude).claude", ":(exclude).codex",
            ":(exclude).github"] + [f":(exclude){g.rstrip('/')}" for g in GENERATED]
