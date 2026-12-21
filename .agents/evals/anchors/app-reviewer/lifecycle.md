# app-reviewer — Lifecycle: every task, timer and claim started where it belongs and stopped

What scores of 0, 2 and 4 look like on this dimension, for the `app-reviewer` judge. What starts work — a task, a timer, an observer, an overlay, a claim, an open handle — starts at its phase, on a user action or in `OnEnter`, and has a stop that ends it and releases what it took, safe to run twice; the router's lifecycle kept: `OnCreate` starts nothing, `OnExit` stops what `OnEnter` started, a covered screen pauses in `OnCovered`, a screen change closes the overlays first (R6, R7, R11; APP_ARCHITECTURE §7; LIFECYCLE §1, §2, §3). Its weight is in `.agents/evals/weights.json`; how it is scored is the judge's rubric, Quality (.agents/HARNESS.md §12).

**Measured proxies — none.** The judge scores this dimension on its reading alone; `esp_idf.py check` (E1–E5) and `sticky_check.py` are a floor its R13 reads, not a score.

**How to use it.** Find the level the work sits nearest, quote the evidence — a file and line, a boot log line, a measured value — and give 1 or 3 when it sits between two. The person's own examples, under From the person, outrank the ones written here.

## 4 — what good looks like

- A screen's outcome told on the screen it belongs to when a screen covers it, with Enter and Exit in the order `router.cpp` runs them, and a test of each edge (`TestOutcomeUnderCover`) (26642e4; scores.jsonl 2026-12-07, code-reviewer).
- Hardware test's Sensors and Battery and power screens pause their timer in `OnCovered(true)`, and uncovered resume it and read at once with `lv_timer_ready` (APP_ARCHITECTURE §7 → Overlays).

## 2 — acceptable, with a clear gap

- The router's own stops right on the main path, with an ending missed: `PopToRoot` returned at the root before `DismissOverlays`, so an overlay open at Home survived it; closing a full-glass overlay from under another left its screen loaded, then deleted it (judgements.jsonl 2026-12-02, test; judgements.jsonl 2026-11-22, test).
- Started and stopped right, with one release unproven or left behind: a covered list's toast-gone callback left armed when Details opened over it; Wi-Fi's long-name pass timer torn down with its row but no test that fails if it leaks (scores.jsonl 2026-12-06, code-reviewer; judgements.jsonl 2026-12-07, test).

## 0 — what fails it

- A screen starting its clock's `lv_timer` in `OnCreate`, or a key observer set in `OnEnter` with no `SetPressObserver(nullptr)` in `OnExit`, so the screen keeps reading keys under the screen pushed over it (APP_ARCHITECTURE §7 → The lifecycle; written — no case yet).
- An overlay that deletes its objects before `CloseOverlay`, or holds no `router::Overlay` in its own state, so a screen deleted under it leaves it on the stack (APP_ARCHITECTURE §7 → Overlays; written — no case yet).
