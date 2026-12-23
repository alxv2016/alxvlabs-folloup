# app-reviewer — Layering: main composes, the shell sequences, features meet only through app_hooks

What scores of 0, 2 and 4 look like on this dimension, for the `app-reviewer` judge. The app's shape kept: `main` composes, `app_shell` sequences and styles Home's root, a feature — `folloup`, `bench_console`, and the bench build's `hw_test` — registers with `app_hooks` from an `Install()` that only registers, and every dependency points at the hooks or down at the board (R1–R5; APP_ARCHITECTURE §1, §2, §3, §4, §5; E1–E5). Its weight is in `.agents/evals/weights.json`; how it is scored is the judge's rubric, Quality (.agents/HARNESS.md §12).

**Measured proxies — built.** `check_proxies.py` reads `esp_idf.py check`'s layering count, in range from 0 to its baseline of 0; one over it caps this dimension at 2 wherever it stands — an audit's reach, since `verify.py run` gates the change on the same check. `verify.py proxies --judge app-reviewer` runs it. What the script counts is a floor; the rest of the dimension is read.

**How to use it.** Find the level the work sits nearest, quote the evidence — a file and line, a boot log line, a measured value — and give 1 or 3 when it sits between two. The person's own examples, under From the person, outrank the ones written here.

## 4 — what good looks like

- FolloUp's Home lands as a feature: `components/folloup` builds the status bar, the rows and the footer into the root through `app_hooks` (`OnHomeBuilt`, and the new `OnHomeEntered` and `OnConsoleWord`), its whole wiring `FEATURE(folloup)` in `main/app_features.def`, and the shell's Home draws no status bar of its own — every region on it is a feature's (468fcf2; APP_ARCHITECTURE §1, §7 → The global footer's moves).
- A first-run screen over Home without the shell naming it: `app_hooks.h` says a Home-entered step may push a screen over Home before the first refresh, and `folloup` pushes Welcome from that step; `widgets` requires `ui` publicly because `carousel.h` includes `ui.h` — `REQUIRES` only where a public header needs it (9b02df8; APP_ARCHITECTURE §3, §4).

## 2 — acceptable, with a clear gap

- E1–E5 at 0, with one requirement in the wrong list: a feature naming `widgets` under `REQUIRES` though none of its public headers includes it, so every component requiring that feature inherits the kit (written — no case yet).

## 0 — what fails it

- `app_shell` requiring `folloup` so `screen_home.cpp` can call the feature's Home builder itself (E1), or `main.cpp` including a `folloup` header to open Welcome at boot (E3, E4) (written — no case yet).
- `folloup::Install()` building Home's rows or pushing Welcome itself, instead of registering `OnHomeBuilt` and `OnHomeEntered`, so it draws before `lvgl_display::Start()` and outside the LVGL lock (APP_ARCHITECTURE §2 → Do 1, §3; written — no case yet).
