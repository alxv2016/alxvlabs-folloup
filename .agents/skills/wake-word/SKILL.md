---
name: wake-word
description: FolloUp's wake word on the reTerminal Sticky, "Hey Sticky", carried in the skill (references/wake-word.md, cited as WAKE_WORD §n, adapted from Byte 90's wake-word skill for a board with a buzzer and no speaker) — a microWakeWord streaming model, int8, run with TensorFlow Lite Micro and ESP-NN on the PDM microphone's 16 kHz audio through microWakeWord's micro frontend, quantized as it was trained, its arena in PSRAM; the trigger's window, cutoff, warm-up and refractory count, host-tested; components/wake_word's listener on a task of its own holding microphone_service's one claim (Enable, the 200 ms settle dropped, 320-sample reads, Disable before TakeHeard), so the recording that follows finds the microphone free; LVGL's task as the trigger's owner, listening only while the Sticky is awake, nothing else holds the microphone, no overlay or lock screen, a card is in, no recording or its sheet stands (a save or transcription under way refuses a phrase with the error sound) and Settings' Mic and Wake word are on, and hearing the phrase starting Record exactly as a hold of OK does, ended by 1.5 s of pause after speech, 4 s with no speech, a press or the 10 s cap (FOLLOUP_UI_PORT §20); the open-source model in components/wake_word/model/ (hey_sticky.tflite, hey_sticky.json, wake_model.cpp), built into every image; the bench word `wake listen <s> [measure]`; and the stress walk that tunes and judges every model and cutoff — tests/bench/wake_walk.py with macOS's voices, A a loud room of two voices talking over each other, B the Sticky's own buzzer sounds, C both, D the phrase in every natural voice, false wakes and hits per cutoff from 0.85 to 0.97; what listening costs on a V1.0; why no echo canceller, noise suppression or barge-in is built; with scripts/checks.sh, which keeps any model out of the skill. Use when the person says "wake word", "Hey Sticky", "hands-free", "listen for", "always listening", "hotword", "microWakeWord", "keyword spotting", "cutoff", "false wake", "false trigger", "stress test the wake word", "wake walk", "train a wake word", or when changing components/wake_word, the `wake` bench word, tests/bench/wake_walk.py, the wake word's host tests, the model or its manifest, or the trigger on LVGL's task.
metadata:
  scope: project
---

# wake-word and the listener

How "Hey Sticky" is built, wired and stress-tested on the reTerminal Sticky. The rules and their reasons are kept in
this skill at [references/wake-word.md](references/wake-word.md), cited `WAKE_WORD §n`; this page condenses them in
one-line rules and holds the steps. What hearing the phrase does on FolloUp — Settings' Voice section, the hands-free
recording, when the Sticky listens — is [FOLLOUP_UI_PORT §20](../../../docs/FOLLOUP_UI_PORT.md)'s. The microphone and
`microphone_service`'s one claim are [STICKY_HARDWARE_SPECS §4.2](../../../docs/STICKY_HARDWARE_SPECS.md#42-devices)'s.
Where memory goes is [APP_ARCHITECTURE §11](../../../docs/APP_ARCHITECTURE.md#11-memory-placement)'s. Those win over
the reference, and the reference over this page; the code wins over all of them — fix the skill if they disagree.

**The target.** The reTerminal Sticky: an ESP32-S3R8 with 8 MB of PSRAM, a PDM microphone (MSM261DDB020) on GPIO19 and
GPIO20 behind `PDM_EN`, a buzzer and no speaker. The board's own rules are the
[`sticky-hardware`](../sticky-hardware/SKILL.md) skill's; tasks, claims and LVGL's threading rule
[`esp-idf-app`](../esp-idf-app/SKILL.md)'s; a task's work stopped on exit and cover [`render-perf`](../render-perf/SKILL.md)'s
(RENDER_PERF §3); flashing and the bench scripts [`build-run-test`](../build-run-test/SKILL.md)'s; the recording the
phrase starts, its screens and words, the [`ux-designer`](../ux-designer/SKILL.md) and
[`ui-designer`](../ui-designer/SKILL.md) skills'. Every change runs through [`harness`](../harness/SKILL.md).

## When to use

- Changing the detector — the front end, the model's loading, the trigger — or the listener and its hand-over.
- Wiring the trigger on LVGL's task: when the Sticky listens, and a phrase heard as a hold of OK.
- Plugging in, retraining or resizing the model, or changing its cutoff or any manifest setting.
- Stress-testing or tuning the wake word: running `tests/bench/wake_walk.py` or the bench word `wake`, reading the
  report, choosing a cutoff.
- Asking whether to add an echo canceller, noise suppression or barge-in.
- Reviewing a diff to any of the above.
- Not the recording itself, Record's screens or Settings' rows — `ux-designer`, `ui-designer`, FOLLOUP_UI_PORT §20.
  Not the microphone's driver or pins — `sticky-hardware`.

## Mental model

- **A small streaming model runs on the Sticky alone**; nothing it hears leaves it. It reads 16 kHz audio in 20 ms
  blocks (WAKE_WORD §1).
- **Hearing the phrase is a hold of OK**: Record's `BeginHandsFree` on LVGL's task, a hold's start, fresh, with no
  pre-roll (WAKE_WORD §1, §6).
- **It listens only while nothing else wants the microphone**, decided on LVGL's task, which owns the trigger
  (WAKE_WORD §2.2).
- **The listener lets `microphone_service`'s claim go first, then says so**, so the recording finds the microphone free
  (WAKE_WORD §2.1).
- **The model is open source and built into every image**, from `components/wake_word/model/` (WAKE_WORD §7.4).
- **A model or a cutoff is judged by the stress walk**: false wakes from noise, hits from many voices (WAKE_WORD §11).

```mermaid
sequenceDiagram
  participant U as LVGL's task
  participant L as the wake listener
  participant M as microphone_service
  participant R as Record
  U->>L: StartListening (awake, idle, Mic and Wake word on)
  L->>M: Enable, drop 200 ms, read 20 ms blocks
  L->>L: "Hey Sticky" heard
  L->>M: Disable
  L-->>U: TakeHeard
  U->>R: Begin, as a hold of OK
```

## Which kind is this?

| Change | Example | Read |
| --- | --- | --- |
| Stress-test or tune the model or its cutoff | Too many misses, a false wake, a retrained model, a new cutoff | WAKE_WORD §11, §7.3, §7.4 |
| Plug in or retrain the model | A new `hey_sticky.tflite` and its manifest | WAKE_WORD §7.1, §7.3, §7.4 |
| Size the model's arena | A larger model | WAKE_WORD §7.2, §3 |
| The front end or the model's loading | A model that loads but never hears | WAKE_WORD §9 |
| The trigger | The window, the warm-up, the refractory count | WAKE_WORD §10 |
| The listener and its hand-over | When it stops, the claim, the retry | WAKE_WORD §2, §2.1 |
| The trigger on LVGL's task | When it listens; the phrase as a hold of OK | WAKE_WORD §2.2; FOLLOUP_UI_PORT §20 |
| The bench word | `wake listen`, `wake hold`, a new line a walk reads | WAKE_WORD §2.3, §11 |
| What listening costs | Core 1, PSRAM, internal RAM, a refresh's time | WAKE_WORD §3 |
| An echo canceller, noise suppression or barge-in | The buzzer setting it off | WAKE_WORD §4–§6 |

## Rules

### Do

1. **Keep the model in `components/wake_word/model/`** — the `.tflite`, its manifest and `wake_model.cpp`, whose
   `HeySticky()` hands it out (WAKE_WORD §7.4).
2. **Name the model in the component's CMakeLists directly** — `model/wake_model.cpp` in `SRCS`,
   `model/hey_sticky.tflite` in `EMBED_FILES`; no switch and no `#if` (WAKE_WORD §7.4).
3. **Give the model a streaming microWakeWord version 2, int8**, with a 3-D input of 40 features at 16 kHz mono
   (WAKE_WORD §7.1).
4. **Change the manifest's four settings in `model/wake_model.cpp` and `hey_sticky.json` together** —
   `wake_model_test` holds them equal (WAKE_WORD §7.1, §7.4).
5. **Set the micro frontend up as microWakeWord trained it, and quantize each feature by the training scale, then the
   input's own** (WAKE_WORD §9.1).
6. **Load the model 16-byte aligned, register its 13 operators, and refuse an input or output that is not
   microWakeWord's** (WAKE_WORD §9.2).
7. **Size the arena from the model's own `arena_used`** and keep it in PSRAM (WAKE_WORD §7.2).
8. **Keep the trigger and the quantizing pure, with host tests** (WAKE_WORD §9.1, §10).
9. **Stress-test every model and cutoff change with `tests/bench/wake_walk.py` on the Sticky before it ships** — runs
   A, B and C for false wakes, D for hits; weigh the cutoff from the per-cutoff table (WAKE_WORD §11.4).
10. **Keep the Mac's volume and the speaker's place the same from one walk to the next** — within a hand's width of the
    microphone, on the bottom edge; the walk never changes the volume (WAKE_WORD §11.1).
11. **Confirm a cutoff with the person saying "Hey Sticky" in their own voice** — the walk's voices are a stress figure
    (WAKE_WORD §11.5).
12. **Listen only while nothing else wants the microphone**, decided on LVGL's task: awake, no other claim, no overlay
    or lock screen, a card in, no recording or its sheet, Mic and Wake word on; a save or a transcription under way
    keeps it listening, and a phrase heard then gets the error sound (WAKE_WORD §2.2; FOLLOUP_UI_PORT §20).
13. **Let the claim go before reporting the phrase** — `Disable()`, then `TakeHeard()` (WAKE_WORD §2.1).
14. **Start the recording on `TakeHeard()` exactly as a hold of OK does** — Record's `BeginHandsFree`, the hold's own
    start, on LVGL's task, no pre-roll (WAKE_WORD §2.2, §6).
15. **Drop a phrase heard after the listener is asked to stop or the glass is covered** (WAKE_WORD §2, §2.2).
16. **Make an owner that wants the microphone wait for `MicHeld()` to fall** — a hold of OK (`hands_free::ReleaseMic`
    in `StartClip`), a bench word (WAKE_WORD §2.2, §2.3).
17. **Hold the listener before any bench word takes the microphone, until the word frees it** (WAKE_WORD §2.3).
18. **Put the listener's task stack and the arena in PSRAM, asked for by capability** — neither touches flash
    (WAKE_WORD §2; APP_ARCHITECTURE §11).
19. **Compile the front end, the model's kernels and the component `-O2`** (WAKE_WORD §8).
20. **Write every figure as `[M]` with its date, board and conditions, or `[?]` with what would settle it**
    (WAKE_WORD §3, §11.5).

### Never

- **Ship a model in the skill** — no `.tflite`, `.onnx`, `.bin` or `.pb` in `.agents/skills/wake-word/`; the model
  lives in `components/wake_word/model/` alone, and `checks.sh` fails a copy (WAKE_WORD §7.4).
- **Call `StartListening()` or `TakeHeard()` off LVGL's task** — the listener's task is made on first use, which is not
  thread-safe (WAKE_WORD §2.1, §2.2).
- **Open the microphone beside `microphone_service`, or take it while `MicHeld()` is true** — it has one claim
  (WAKE_WORD §2; STICKY_HARDWARE_SPECS §4.2).
- **Start a second detector while the listener runs** — a running detector is the bench trial's, never borrowed and
  never stopped from the listener (WAKE_WORD §2).
- **Ship a cutoff the stress walk has not weighed** — nor one changed in only one of `wake_model.cpp` and the manifest
  (WAKE_WORD §7.4, §11.4).
- **Change the Mac's volume from a walk, or compare walks at different volumes or placings** (WAKE_WORD §11.1).
- **Take synthetic voices for the person's** — D's hits are a stress figure (WAKE_WORD §11.5).
- **Trust a false-wake rate longer than what was counted** — 300 s of noise is not a day beside a TV (WAKE_WORD §7.3,
  §11.4).
- **Build an echo canceller, noise suppression or barge-in without a walk that shows a false wake it would cut**
  (WAKE_WORD §4–§6).
- **Write an `#if` or a CMake switch for the model** — one model, built into every image (WAKE_WORD §7.4).

## Procedure

### Change the detector, the listener or the trigger

1. Read WAKE_WORD's section for the change — §9 for the front end or the loading, §10 for the trigger, §2 for the
   listener and the hand-over, §2.2 and FOLLOUP_UI_PORT §20 for the trigger on LVGL's task.
2. Write the host test that fails without the change: `tests/host/wake_logic_test.cpp` for the quantizing and the
   trigger, `wake_listener_test.cpp` for the listener's claim, hand-over and retries (its task's loop run inline),
   `wake_detector_test.cpp` for the detector over fakes of TFLM and the frontend, `wake_bench_test.cpp` for the bench
   word's lines, a pure `ShouldListen()` test for LVGL's side (WAKE_WORD §2.2, §10).
3. Change the code until it passes: `bash tests/host/run.sh wake`.
4. Build the shipping image and the bench build (WAKE_WORD §7.4).
5. Flash and walk the hand-over (logged, not asked): the listener's `wake_listen` lines at boot, a hold of OK while it
   listens, the bench's `wake hold` and `wake free`, and a recording started by the phrase (WAKE_WORD §2).
6. Read the cost with `wake listen 60` and write it into WAKE_WORD §3 with its tag (WAKE_WORD §3).

### Stress-test or tune the model or its cutoff

1. Flash a Sticky; `wake` answers `wake: phrase "Hey Sticky"` (WAKE_WORD §11.1).
2. Set the Mac's speaker within a hand's width of the microphone on the Sticky's bottom edge; keep the volume as the
   last walk had it.
3. `python3 tests/bench/wake_walk.py --selftest`, then the whole walk:
   `$HOME/.espressif/tools/python/v6.1/venv/bin/python tests/bench/wake_walk.py --runs abcd --seconds 100 --phrases 20`
   (about 9 minutes). For a quick hit check, `--runs d --phrases 17`. By hand, the bench word
   `wake listen <s> [measure]` (WAKE_WORD §2.3).
4. Read the report: A, B and C's false wakes per cutoff, D's hits per cutoff and each voice's best mean, the cost lines
   (WAKE_WORD §11.3).
5. Pick the lowest cutoff whose A, B and C are all 0 and weigh D's hits at it (WAKE_WORD §11.4).
6. Change `cutoff` in `components/wake_word/model/wake_model.cpp` and `probability_cutoff` in `hey_sticky.json`
   together; `bash tests/host/run.sh wake_model` passes (WAKE_WORD §7.4).
7. Walk again at the same volume and placing; ask the person to say "Hey Sticky" at the Sticky a few times
   (WAKE_WORD §11.5).
8. Write the walk's figures into WAKE_WORD §11.5 and §3 with their tags and conditions.

### Plug in or retrain the model

1. Check the export's input is int8 with 40 features and its manifest holds the four settings (WAKE_WORD §7.1).
2. Replace `model/hey_sticky.tflite` and `hey_sticky.json`, and `wake_model.cpp`'s settings to match;
   `wake_model_test` passes (WAKE_WORD §7.4).
3. Read `arena_used` from `wake listen 10` and size the arena from it (WAKE_WORD §7.2).
4. Run the whole stress walk, then the person's own voice, as above (WAKE_WORD §11).

## Checks

```sh
sh .agents/skills/wake-word/scripts/checks.sh       # no model file in the skill
bash tests/host/run.sh wake                          # wake_logic, wake_model, wake_listener, wake_detector, wake_bench
python3 tests/bench/wake_walk.py --selftest          # the walk's parsing and counting, no board
```

`checks.sh` and the walk's self-test are run by hand: `.agents/project.py` wires no check to them. The host tests run
with every host-test run.

- [ ] (script) **No model in the skill** — `sh .agents/skills/wake-word/scripts/checks.sh` prints
  `checks: no model in the wake-word skill`: no `.tflite`, `.onnx`, `.bin` or `.pb` in the skill's folder.
- [ ] (script) **Host tests** — `bash tests/host/run.sh wake` passes: the quantizing, the trigger, the model against its
  manifest, the listener, the detector and the bench word.
- [ ] (script) **The walk's self-test** — `python3 tests/bench/wake_walk.py --selftest` prints
  `wake_walk selftest: ok`.
- [ ] The shipping image and the bench build both build, each with the model embedded.
- [ ] A model or cutoff change carries a stress walk's report — A, B and C's false wakes and D's hits per cutoff — at
  the same volume and placing as the last, and the person's own voice heard (WAKE_WORD §11).
- [ ] The listener lets the claim go before `TakeHeard()` can be true (WAKE_WORD §2.1).
- [ ] `StartListening()` and `TakeHeard()` are called from LVGL's task alone (WAKE_WORD §2.2).
- [ ] Every figure is `[M]` with its date, board and conditions, or `[?]` with what would settle it.

## Traps

- **The walk stops at once** → `wake` did not answer `wake: phrase …`: the port is another board's, or the firmware
  is not FolloUp's → flash FolloUp and check the port (WAKE_WORD §11.1).
- **`a_room_heard` fails** → the room never reached the microphone: the Mac muted or too far → the speaker within a
  hand's width of the bottom edge (WAKE_WORD §11.2).
- **Two walks disagree** → a different volume or placing → the walk never sets the volume; keep it and the place the
  same (WAKE_WORD §11.1).
- **D hears few voices at 0.90** → many just under is a cutoff a step strict; a few far under is the model, which a
  retrained one fixes → read each voice's best mean (WAKE_WORD §11.4).
- **A cutoff from the walk feels wrong in use** → synthetic voices are not the person's → confirm with the person
  saying it (WAKE_WORD §11.5).
- **The novelty voices (Fred, Ralph, Kathy, Albert) are missing from D** → left out on purpose: synthesis no person
  sounds like (WAKE_WORD §11.2).
- **`wake_model_test` fails after a cutoff change** → changed in one of `wake_model.cpp` and the manifest → change both
  (WAKE_WORD §7.4).
- **The model loads but never hears the phrase** → features made or quantized unlike its training → check the front
  end's settings and `QuantizeFeature()` against ESPHome's integer form (WAKE_WORD §9.1).
- **`Start()` refuses the model, or it fails to load** → its input is not int8 with 40 features, or an operator outside
  the 13 (WAKE_WORD §7.1, §9.2).
- **A hold of OK says "Couldn't record" on a Home at rest** → the recording took the microphone before the listener
  let it go: nothing waits for `MicHeld()` before the recorder's `Enable` → `StartClip` calls
  `hands_free::ReleaseMic()`, which waits for `MicHeld()` to fall; test it with a fake that counts the start cues at
  the release (WAKE_WORD §2.2).
- **The log repeats the listener's start about every 300 ms and the arena churns** → a failed settle or read returned
  true, so `Run` skipped the retry's wait → return false from it (WAKE_WORD §2.1).
- **A hold or the bench's trial crashes building the detector just after `MicHeld()` fell** → the listener lowered
  `g_mic_held` before `Stop()` tore the shared detector down → `Stop()`, then `g_mic_held = false`; keep `g_task`
  atomic (WAKE_WORD §2.1).
- **A bench word's `mic record` or `sound band` is refused** → the listener holds the claim → `wake hold` first, then
  `wake free` (WAKE_WORD §2.3).
- **The first block after a start reads loud** → the power-up's swing → the listener drops `kMicLevelSettleMs`
  (WAKE_WORD §2).

Open items — known gaps, not rules:

- **`[?]` False wakes in a day are not counted** — a Sticky listening for a day beside a TV, its `wake_listen: heard`
  lines counted, would settle it, and bound how low the cutoff can go (WAKE_WORD §7.3, §11.5).
- **`[?]` The stress walk has not run on a V2.0** (WAKE_WORD §11.5).
- **`[?]` Internal RAM while listening, a refresh's time while listening, `Disable()`'s time and the flash the wake
  word takes are unmeasured** (WAKE_WORD §2, §3).
- **`[?]` Settings' Voice rows, which flip Mic and Wake word, are built and tested on the host, not yet walked on the
  glass**; the trigger on LVGL's task, the kept settings and the hands-free recording's end are built and walked
  (FOLLOUP_UI_PORT §15, §20).
- **`[?]` The pause's values wait on a person's voice, and the cutoff on other people's**: run E's 9 of 9 is synthetic
  voices, and the person alone has found the cutoff consistent, on a V2.0 (FOLLOUP_UI_PORT §20, WAKE_WORD §11.5).

## Sources

| Topic | Where |
| --- | --- |
| How it works, the listener and hand-over, costs, AEC, NS, barge-in, the model, building each part, the stress walk | [WAKE_WORD](references/wake-word.md) — §1–§11 |
| What hearing the phrase does on FolloUp; Settings' Voice section; the hands-free recording | [FOLLOUP_UI_PORT §20](../../../docs/FOLLOUP_UI_PORT.md) |
| The microphone, `microphone_service`'s claim, `kMicLevelSettleMs` | [STICKY_HARDWARE_SPECS §4.2](../../../docs/STICKY_HARDWARE_SPECS.md#42-devices) |
| Where a stack or an arena goes | [APP_ARCHITECTURE §11](../../../docs/APP_ARCHITECTURE.md#11-memory-placement) |
| The component | [`components/wake_word`](../../../components/wake_word/) |
| The bench word | [`components/folloup/wake_bench.cpp`](../../../components/folloup/wake_bench.cpp) |
| The stress walk | [`tests/bench/wake_walk.py`](../../../tests/bench/wake_walk.py) |
| The host tests | [`wake_logic_test.cpp`](../../../tests/host/wake_logic_test.cpp), [`wake_model_test.cpp`](../../../tests/host/wake_model_test.cpp), [`wake_listener_test.cpp`](../../../tests/host/wake_listener_test.cpp), [`wake_detector_test.cpp`](../../../tests/host/wake_detector_test.cpp), [`wake_bench_test.cpp`](../../../tests/host/wake_bench_test.cpp) |
| The script check | [`scripts/checks.sh`](scripts/checks.sh) |
| microWakeWord, its training; ESPHome's runner | Their own repositories, named in WAKE_WORD §7.3 and §9 |
