# Wake Word

How "Hey Sticky" works on the reTerminal Sticky: a small streaming model listens on the PDM microphone while the Sticky
is awake and idle. Hearing the phrase starts a recording, as holding OK does. It covers the model the listener runs,
the listener and its hand-over of the microphone, and what listening costs. It covers why the Sticky builds no echo
canceller, noise suppression or barge-in, and how the model is chosen, plugged in and stress-tested with macOS's voices.
It also shows how each part is built — the component, the feature front end and the model, the trigger — with short
examples beside the rules they show. People read it before changing the wake word. Coding agents read it through the
[`wake-word`](../SKILL.md) skill before they touch `components/wake_word`, the bench word `wake`, the stress walk or the
trigger on LVGL's task.

**Where it lives.** The `wake-word` skill applies it through [its SKILL.md](../SKILL.md), whose steps and checks cite
it, and [`scripts/checks.sh`](../scripts/checks.sh). It adapts Byte 90's wake-word reference,
written for a board with a speaker and a voice agent, to the Sticky. The Sticky has a buzzer and no speaker, and the
phrase starts a recording, not a conversation.

**Source of truth.** The code is `components/wake_word` (`wake_word.cpp`, the detector; `listener.cpp`, the listener;
`include/wake_word.h`, `include/wake_logic.h`, `wake_model.h`; `pack/` and `no_pack/`), the bench word
`components/folloup/wake_bench.cpp`, the host tests `tests/host/wake_logic_test.cpp`, `wake_model_test.cpp`,
`wake_model_pack_test.cpp`, `wake_listener_test.cpp`, `wake_detector_test.cpp` and `wake_bench_test.cpp`, and the
stress walk `tests/bench/wake_walk.py`. What wins over this reference:
[FOLLOUP_UI_PORT §20](../../../../docs/FOLLOUP_UI_PORT.md) for what hearing the phrase does on FolloUp — Settings'
Voice section, the hands-free recording and when the Sticky listens.
[STICKY_HARDWARE_SPECS §4.2](../../../../docs/STICKY_HARDWARE_SPECS.md#42-devices) wins for the microphone and
`microphone_service`'s one claim.
[APP_ARCHITECTURE §11](../../../../docs/APP_ARCHITECTURE.md#11-memory-placement) wins for where memory goes, and the
[`render-perf`](../../render-perf/SKILL.md) skill for a task's work stopped on exit and on cover (RENDER_PERF §3).

**Stability.** Code comments and the kit cite this doc as `WAKE_WORD §n`. Do not renumber; add new material under the
next free number.

| Tag | Meaning |
| --- | --- |
| `[M]` | Measured on a Sticky — a V1.0 unless named — with its date and conditions |
| `[FW]` | Read from FolloUp's firmware as it is |
| `[EX]` | Byte 90's measurement, on its ESP32-S3 with a speaker and an ICS-43434 microphone — never the Sticky's figure |
| `[D]` | Derived from cited values, not measured |
| `[PLAN]` | Designed in FOLLOUP_UI_PORT §20 and not built yet |
| `[?]` | Unverified: what would settle it is named beside it |

A section closes with **Learned building it** where building it taught something, setting each technique beside its
reason and its failure.

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [How it works](#1-how-it-works) | From the microphone to a recording; the model; the parts and which are built |
| 2 | [The listener and the hand-over](#2-the-listener-and-the-hand-over) | The `wake` task on `microphone_service`'s one claim, the listening loop, LVGL's task as the trigger's owner, the bench's hold |
| 3 | [What listening costs](#3-what-listening-costs) | The inference, core 1, the arena, the stack and the reads, measured on a V1.0; what is still unmeasured |
| 4 | [Echo cancelling and noise suppression](#4-echo-cancelling-and-noise-suppression) | Why neither is built on a Sticky with no speaker; noise suppression measured on Byte 90 |
| 5 | [The buzzer into the open microphone](#5-the-buzzer-into-the-open-microphone) | The one sound the Sticky makes while it listens, and what the walk measured of it |
| 6 | [Barge-in](#6-barge-in) | Why there is nothing to barge into, and how a hands-free recording ends instead |
| 7 | [Choosing or training a model](#7-choosing-or-training-a-model) | What the listener expects of a model, its arena, picking or training one, the seam, the stand-in and the build switch |
| 8 | [The component and its interface](#8-the-component-and-its-interface) | The files, the calls and the task each is for, the stats, the libraries and `-O2` |
| 9 | [The feature front end and the model](#9-the-feature-front-end-and-the-model) | The front end as trained, a feature quantized, loading and checking the model, feeding it |
| 10 | [The trigger and its host test](#10-the-trigger-and-its-host-test) | The mean, warm-up, refractory and reset; the state step; the host test |
| 11 | [The stress walk](#11-the-stress-walk) | `wake_walk.py`'s runs A–D with macOS's voices, how false wakes and hits are counted, reading the table to tune the cutoff, what it measured |

---

## 1. How it works

**The Sticky listens for "Hey Sticky" while it is awake and idle, and hearing it starts a recording exactly as holding
OK does.** A small model runs on the Sticky alone; nothing it hears leaves it.

- **It listens only while nothing else wants the microphone** `[FW]`. The Sticky is awake and nothing else holds the
  microphone. No overlay or lock screen covers the glass, a card is in, and no recording or its sheet stands; a clip
  being written or a transcription running does not stop it, and a phrase heard then gets the error sound, as a hold
  does. Settings' Mic and Wake word are both on. LVGL's task decides it, because it owns the trigger (§2.2;
  FOLLOUP_UI_PORT §20).
- **Hearing it is the hold of OK** `[FW]`: Record's `BeginHandsFree` on LVGL's task, the same start as a hold's — the
  start sound, a fresh capture with no pre-roll. The recording ends after 1.5 s of pause following speech, after 4 s
  with no speech, on any press or touch, or at the 10 s cap (`recording_service::kMaxRecordingMs`). The "Save recording
  as" sheet follows (§6). Walked on a V1.0, 9 of 9 `[M]` (§11; FOLLOUP_UI_PORT §20).
- **Mic off mutes the microphone everywhere** `[FW]`: no listening, a hold of OK refused with a toast, the footer's
  mic slashed. Both settings are kept, Wake word on by default; Settings' rows that flip them are `[PLAN]`
  (FOLLOUP_UI_PORT §20).
- **The model is the pack's** `[FW]`: the person's own "Hey Sticky", trained with microWakeWord. A build without the
  pack compiles a stand-in, so `Available()` is false and nothing listens (§7.4).

| The model the listener runs | Value |
| --- | --- |
| Kind | microWakeWord's streaming model, version 2, int8, run with TensorFlow Lite Micro and ESP-NN's kernels |
| Features | microWakeWord's micro frontend: a 30 ms window every 10 ms, 40 channels from 125 to 7,500 Hz, noise reduction, PCAN gain, a log scale, as its training made them (§9.1) |
| An inference | Every 3 features, 30 ms: 33 a second (the model's input says the stride) |
| Heard | The mean of the last 5 probabilities reaches 0.90; not in the first second after a start, nor within a second of the last time (§10) |
| Working memory | A 30,000 B tensor arena in PSRAM, as the manifest names (§7.2) |
| Libraries | `espressif/esp-tflite-micro` `^1.4.4` and `esphome/esp-micro-speech-features` `^1.2.3`, compiled `-O2` (§8) |

From the microphone to a recording:

1. **LVGL's task asks the listener to start** while nothing else wants the microphone `[FW]`. The `wake` task takes
   the microphone through `microphone_service`, drops the power-up's first 200 ms and reads 20 ms blocks (§2).
2. **Each block goes through the micro frontend**, a feature every 10 ms over a 30 ms window.
3. **Every third feature runs the model**, 33 times a second; the mean of its last 5 probabilities is the score.
4. **A score at or over 0.90 is the phrase heard**, outside the first second after a start and a second after the
   last time.
5. **The listener lets the microphone go, then says so**; LVGL's task takes `TakeHeard()` as a hold of OK and
   `recording_service` finds the microphone free (§2.1, §2.2).

| Part | What it does | Built in | State |
| --- | --- | --- | --- |
| The detector | The front end, the interpreter and its arena; `Start()`, `Feed()`, `Stop()` | §9 | Built `[FW]` |
| The pure logic | A feature quantized, the output dequantized, the trigger; host-tested | §9.1, §10 | Built `[FW]` |
| The listener | The `wake` task, starting and stopping, the hand-over | §2.1 | Built `[FW]` |
| The model's seam and its stand-in | `Model`, `PackModel()`, the stand-in, `WAKE_WORD_PACK` | §7.4 | Built `[FW]` |
| The bench word and the stress walk | `wake listen <s> [measure]`, `tests/bench/wake_walk.py` | §2.3, §11 | Built `[FW]` |
| The trigger on LVGL's task | When to listen, and a phrase heard as a hold of OK | §2.2 | Built `[FW]` |
| Settings' Voice section | Mic and Wake word: kept and obeyed; the rows that flip them | FOLLOUP_UI_PORT §20 | Settings kept `[FW]`; rows `[PLAN]` |
| The hands-free recording's end | 1.5 s of pause, 4 s with no speech, a press or touch, the 10 s cap | §6; FOLLOUP_UI_PORT §20 | Built `[FW]` |

---

## 2. The listener and the hand-over

**The listener runs the microphone through the model on a task of its own, holding `microphone_service`'s one claim,
and lets the claim go before it reports the phrase heard.**

```mermaid
sequenceDiagram
  participant U as LVGL's task
  participant L as the wake listener
  participant M as microphone_service
  participant R as recording_service
  U->>L: StartListening (nothing else wants the mic)
  L->>M: Enable, the claim
  L->>M: DiscardMs 200
  M-->>L: ReadSamples, 320 samples
  L->>L: the phrase heard
  L->>M: Disable, the claim let go
  L-->>U: TakeHeard
  U->>R: Record's Begin, as a hold of OK
  R->>M: Enable for the recording
```

- **The task, `wake`, is made at the first `StartListening()` and lives for the firmware's life** `[FW]`: core 1,
  off core 0's Wi-Fi. Its priority is 4, the recorder's capture's: above the refresh's scan task (3), whose long frames
  would otherwise outlast the microphone's 90 ms DMA ring, and under the input watcher (5) and the buzzer (6). Its
  8,192 B stack (TFLite's kernels run on it) is PSRAM, made with `xTaskCreatePinnedToCoreWithCaps`, as is the arena.
  Neither touches flash (APP_ARCHITECTURE §11). The microphone's DMA buffers are `pdm_mic`'s. Asleep while not asked.
- **`microphone_service` is the microphone's one owner, taken by an atomic claim** (STICKY_HARDWARE_SPECS §4.2):
  `Enable()` takes it and is refused while another holds it. The others are a recording, the bench's `mic record` and
  the console's `sound band`. A failed `Enable()` holds nothing, and the listener tries again each second while asked.
- **The listener drops the first `board_config::kMicLevelSettleMs`, 200 ms, after each `Enable()`**, through
  `microphone_service::DiscardMs`: the power-up and the PDM filter's start swing far louder than a room
  (STICKY_HARDWARE_SPECS §4.2).
- **Hearing the phrase lets the microphone go first, then says so**: `Disable()` powers the microphone off and lets the
  claim go, and only then is `TakeHeard()` true, once. The recording that follows finds the microphone free.
- **A stop is seen within one 20 ms block**: `StopListening()` clears the want and the loop ends at its next read, then
  `Disable()`. How long `Disable()` takes on the Sticky is `[?]`: a log of the time from `StopListening()` to
  `MicHeld()` false would settle it.
- **A phrase heard after the listener is asked to stop is dropped**: the glass covered, Mic or Wake word turned off, a
  hold begun. No recording starts that nobody is there for.
- **A failed start retries each second while asked**: the claim held or memory short. A detector already running is
  the bench trial's, never borrowed and never stopped from the listener.
- **Each detection is logged with what made it**: the mean, the window's scores per mille oldest first, and the
  microphone's loudest 20 ms block of the last 8 (`wake_listen: heard "Hey Sticky", mean …, window …, mic …%`). That
  line tells one loud moment from a phrase held across the window.

### 2.1 The listening loop

**One listening runs from the detector's start to the claim let go, and the phrase is said only after the claim is
gone.** Five flags carry it between tasks, each a `std::atomic<bool>` in `listener.cpp`, as the table gives them.

| Flag | True while | Read by |
| --- | --- | --- |
| `g_want` | `StartListening()` asked and no stop since | The loop, each 20 ms block |
| `g_mic_held` | The listener is taking, holding or letting go of the claim | `MicHeld()`: an owner that wants the microphone waits for it to fall |
| `g_listening` | The detector runs on the open microphone, the settle dropped | `Listening()` |
| `g_heard` | The phrase is heard, and the claim let go, with nobody yet told | `TakeHeard()`, which clears it |
| `g_held` | The bench holds the listener stopped | `StartListening()`, refused while it is set |

```cpp
bool ListenOnce()  // false when it could not start: the task waits a second and tries again
{
    g_mic_held = true;  // raised before anything is taken, so a stop now reads the claim held until it is let go
    if (!g_want.load()) { g_mic_held = false; return true; }
    if (Running() || !Start()) { g_mic_held = false; return false; }  // a running detector is the bench's
    if (microphone_service::Enable() != ESP_OK) { g_mic_held = false; Stop(); return false; }
    bool heard = false;
    if (microphone_service::DiscardMs(board_config::kMicLevelSettleMs) == ESP_OK) {
        g_listening = true;
        int16_t block[320];  // 20 ms at 16 kHz, on the task's PSRAM stack
        while (g_want.load() && !heard) {
            size_t got = 0;
            if (microphone_service::ReadSamples(block, 320, &got, 100) != ESP_OK) break;
            heard = got > 0 && Feed(block, got);
        }
        g_listening = false;
    }
    microphone_service::Disable();  // 1. the claim let go first
    g_mic_held = false;
    Stop();
    if (heard && g_want.exchange(false)) g_heard = true;  // 2. then the phrase, kept only while still asked for
    return true;
}
```

- **The loop reads the microphone itself** `[FW]`: `ReadSamples` blocks up to 100 ms for a 320-sample block, so no
  stream buffer sits between capture and the model. A settle or a read that fails ends the listening with false; the
  task tries again after the retry's wait.
- **The task sleeps on a notification**: `StartListening()` sets `g_want` and notifies; `StopListening()` clears it and
  notifies too, which ends a retry's one-second wait early.

**Learned building it:**

- **Raise `g_mic_held` before anything is taken, then look at the stop again.** An owner that wants the microphone
  waits on `MicHeld()`. Without it, `g_mic_held` rises only after the detector starts, so a hold reads the microphone
  free while the listener is taking it.
- **Make the hold a pause, not a stop: the task looks at `g_held` beside `g_want` in its loop and each block, and
  `Hold(false)` notifies it.** `StartListening()` during a hold says yes and keeps the want. Without it, a bench trial's
  `wake hold` cleared the want LVGL's poll had set, `wake free` started nothing, and the poll — which asks only on a
  change — never asked again: hands-free stayed deaf until the glass slept or an overlay opened.
- **Set `g_heard` right after the exchange that clears `g_want`, before any log line.** Without it, a poll between the
  two sees the listener idle and not heard, and asks it to start again before the phrase is handed over.
- **Make the listener's task from one task only.** Creating it on first use is not thread-safe, so
  `StartListening()` belongs to LVGL's task alone (§2.2). Without it, two tasks can each make a listener.
- **Return false from a listening whose settle or read failed**, so `Run` waits the retry's second before the next
  start. Without it, a channel that keeps failing — the PDM clock stopped by a light sleep — rebuilds the 30 KB arena
  and logs a line about every 300 ms.
- **Tear the detector down before `g_mic_held` falls, and keep `g_task` atomic.** An owner that waited on `MicHeld()`
  may build the one shared detector at once; `g_task` is read by the tasks that notify it.

### 2.2 LVGL's side, the trigger's owner

**LVGL's task owns the trigger: it decides when the listener runs, on a poll of its own, and treats a phrase heard as a
hold of OK** `[FW]` (FOLLOUP_UI_PORT §20). `StartListening()`, `TakeHeard()`, Record's `BeginHandsFree` and the poll all run
on it. `StopListening()`, `Hold()`, `MicHeld()` and `Listening()` are any task's.

| Condition to listen | Why |
| --- | --- |
| The Sticky is awake | Light sleep stops the microphone's clock; auto-sleep stops the listener first and a wake lets the poll start it again |
| Nothing else holds the microphone, or the listener holds it | `microphone_service` has one claim; a recording, `mic record` or `sound band` keeps it |
| No overlay and no lock screen | A covered glass is nobody there; a phrase heard under it is dropped (RENDER_PERF §3) |
| A card is in | A recording needs the card; a phrase with nowhere to save is refused |
| No recording and no "Save recording as" sheet | The microphone is Record's. A clip being written or a transcription running does not stop it: a phrase heard then is refused with `sound.error`, as a hold is, so the person hears it was heard |
| Settings' Mic and Wake word are on | Mic off mutes the microphone everywhere; Wake word on by default |
| `wake_word::Available()` | The stand-in build has no model |

```cpp
void WakeTick()  // on LVGL's task, from an LVGL timer every 50-100 ms
{
    if (wake_word::TakeHeard()) {           // the listener has let the microphone go by now
        if (ShouldListen(Conditions())) {   // still awake, uncovered, Mic and Wake word on
            BeginRecordingAsHold();         // Record's Begin, the start sound, no pre-roll
        }
        return;                             // taken either way: a phrase heard as the glass was covered is dropped
    }
    if (ShouldListen(Conditions())) {
        wake_word::StartListening();
    } else {
        wake_word::StopListening();
    }
}
```

- **Keep `ShouldListen()` pure, taking only values, and host-test it**, so a host test walks each condition.
- **A hold of OK stops the listener and arms the recording once `MicHeld()` falls**, as any owner that wants the
  microphone waits for it (`wake_word.h`). On the Sticky `StartClip` calls `hands_free::ReleaseMic()` before
  `StartRecording()`. The live voice's `release` then polls `MicHeld()` every 5 ms for 400 ms at most
  (`live_voice.cpp`), and logs a warning past it. It waits whatever the poll last asked, since a stop the poll sent
  may still be in flight; the next poll asks the listener again. Only a hold waits: the poll's own stops do not, so an
  overlay opening never blocks LVGL's task. A listener just started cannot leave `Enable`, the detector's start or the
  200 ms settle early, so a hold then waits through them. Without the wait the recorder's `Enable` finds the claim
  taken and the hold says "Couldn't record" on a Home at rest, the default state.
- **Covered, the glass stops the listener**; uncovered, the poll calls `TakeHeard()` once and drops what it returns, a
  phrase heard while covered.
- **No start-asked wait is needed**: Byte 90's conversation started on another task and could take 15 s. On the Sticky
  `Begin` runs on LVGL's task in the same poll, and a recording running keeps the listener off by its own condition.

### 2.3 The bench's trial and the hold

**The bench word `wake` runs the detector on a task of its own with the listener held, so a walk measures what
listening costs and what it hears** `[FW]` (`components/folloup/wake_bench.cpp`, installed on the device with the live model, so in every device build).

| Word | What it does |
| --- | --- |
| `wake listen <s> [measure]` | 1–600 s. Holds the listener, takes the microphone, drops the settle, then prints each second's `peak`, `peak_mean`, `inferences`, `infer_mean_us`, `busy_pct` and `mic`; `wake: heard …` at a detection; `wake: totals …`, `wake: heap …` and `wake: done` at the end. With `measure`, the cutoff is 2.0: nothing is heard and every window is scored, so each second's peak mean weighs any cutoff |
| `wake stop` | Ends a run early |
| `wake hold` | Holds the listener stopped and waits for it to let the microphone go |
| `wake free` | Lets the listener run again |
| `wake` | The model, the listener's state and the last run's figures |

- **Hold the listener before any bench word takes the microphone, until the word frees it.** The detector is one: the
  trial would find it running, and the listener would take the claim back as soon as the trial let it go.
- **Walk the listener by its inferences, not by its hold on the microphone.** A listener can hold the claim and hear
  nothing; a walk that checks the inferences rise catches two owners' takes overlapping, which a claim check passes.
- **The trial's task is the listener's twin**: 8,192 B of PSRAM stack, priority 4, core 1, 320-sample reads. Its
  stack's room never used and its read errors stand for the listener's `[D]`.

---

## 3. What listening costs

**About a fifth of core 1 and 27 KB of PSRAM, with no read dropped** `[M]` 2026-12-26: a V1.0 on USB, the bench trial
of §2.3 with the "Hey Sticky" model and its 30,000 B arena, read from `wake: totals` and each second's `busy_pct`.

| Figure | A first trial | Run A of the stress walk, 100 s of a loud room (§11) | Read from |
| --- | --- | --- | --- |
| An inference, mean | 3.9 ms | 3.97 ms | `infer_mean_us` |
| An inference, worst | 9.9 ms | 9.8 ms | `infer_worst_us` |
| Core 1 busy, the frontend and the model together | about 18 % | 18.5 % mean, 20.6 % worst | `busy_pct`, each second's inference and frontend time over 1 s |
| Arena used, in PSRAM | 26,540 B of 30,000 B | 26,540 B of 30,000 B | `arena_used`, `arena` |
| The task's stack never used | 4,588 B of 8,192 B | 4,588 B of 8,192 B | `stack_free` |
| Read errors | 0 | 0 | `read_errors` |

- **Keep the arena and the stack in PSRAM.** Internal RAM is the Sticky's scarcest, kept for DMA, the Wi-Fi and the
  TLS a Gemini request needs (APP_ARCHITECTURE §11). Byte 90 measured an internal arena faster, 2.8 ms an inference
  against 3.9 ms, for 30 KB more internal RAM `[EX]`; the Sticky's 3.97 ms in PSRAM leaves core 1 four fifths of its
  time.
- **Internal RAM with the listener held and listening is `[?]`**: `wake: heap before` and `after` print the internal
  free and largest block around a trial. A run of each with the figures kept would settle it.
- **A refresh's time while listening is `[?]`**: the listener's priority sits above the scan task's. A walk timing
  refreshes with a trial running and without would settle it (RENDER_PERF §9).
- **Flash** for the two libraries and the model is `[?]`: `idf.py size` with the pack and with `-DWAKE_WORD_PACK=OFF`
  would settle it. Byte 90's took about 231 KB `[EX]`.
- **Read the cost from the detector's own stats** (§8): `infer_us` over `inferences` for the mean, `infer_worst_us`,
  `feature_us` for the front end; the stress walk prints them after runs A and D (§11.3).

---

## 4. Echo cancelling and noise suppression

**Neither is built.** The Sticky has no speaker: nothing it plays reaches the microphone as speech, so there is no
echo to cancel. Its only sound is the buzzer's notes, and the stress walk's runs B and C measured none of them reaching
any cutoff (§5). Noise suppression changed no detection on Byte 90, and moved the wrong way where it moved at all.

- **An echo canceller subtracts what a speaker plays from what the microphone hears.** Espressif's ESP-SR has one in
  its AFE, with WebRTC's noise suppression. On the Sticky it would only subtract buzzer notes, which the model already
  scores at 0.00 (§5).
- **Noise suppression gained Byte 90's model nothing** `[EX]` 2026-12-10, three 60 s recordings replayed raw and
  through WebRTC's `ns_pro_create()` at modes 0, 1 and 2:
  - **Quiet**, the phrase said about 17 times: 17 heard in each pass.
  - **Over a TV or music**, said 14 times: 14 heard in each pass.
  - **The TV or music alone**: none heard; but a second's peak rose from 0.01 raw to 0.36, 0.76 and 0.88 through
    modes 0, 1 and 2, against the 0.90 cutoff.
- **Byte 90's flash for the two parts alone**, `afe_aec_create()` and `ns_pro_create()`, is 66,640 B; the whole AFE
  589,344 B `[EX]`. Build either only after the stress walk on a Sticky shows a false-wake rate it would cut, measured
  with it and without.

---

## 5. The buzzer into the open microphone

**The buzzer is the one sound the Sticky makes while it listens, and the model does not take it for the phrase: run B
played all 8 of its sounds into the open microphone for 100 s with a peak window mean of 0.00** `[M]` 2026-12-26, a
V1.0.

- **The buzzer sounds while the listener runs**: a press's sound on Home, a toast's, a reminder's. Each reaches the
  microphone at the edge of the case, a few centimetres away.
- **Run B plays each of the Sticky's `sound <id>` in turn every 1.5 s, with the Mac silent**: 0 false wakes at every
  cutoff from 0.85 to 0.97, peak mean 0.00.
- **Run C plays them over run A's loud room**: 0 false wakes at every cutoff, peak mean 0.11 — the room's talk, not the
  buzzer, since B alone stays at 0.00.
- **So the listener need not stop while a sound plays**, and no echo canceller is called for (§4). Walk B again when a
  sound is added or retuned in DESIGN.md's sound tokens (DESIGN.md → Motion).

---

## 6. Barge-in

**There is nothing to barge into: the Sticky never speaks.** On Byte 90, barge-in meant cutting the device's spoken
reply by voice, and with the microphone open while it spoke both agents cut replies on its own voice `[EX]`.

- **A hands-free recording ends by itself** `[FW]`: after 1.5 s of pause following speech, after 4 s with no speech, on
  any press or touch, or at the 10 s cap (`recording_service::kMaxRecordingMs`). The "Save recording as" sheet follows, as after a
  hold of OK (FOLLOUP_UI_PORT §20).
- **The recording starts fresh after the start sound, with no pre-roll**: the phrase is not in the clip, and the
  listener has let the microphone go before `recording_service` takes it (§2.1).
- **The listener stays off while a recording or a transcription runs**, so a phrase said into a recording starts
  nothing (§2.2).

---

## 7. Choosing or training a model

**The model is the person's own "Hey Sticky", kept in the component's `pack/` folder, never in the skill.** A stand-in
with no model is built without the folder or with `-DWAKE_WORD_PACK=OFF` (§7.4).

### 7.1 What the listener expects

- **Format**: a microWakeWord streaming model, version 2, int8, as a TFLite flatbuffer. `Start()` refuses a model whose
  input is not int8 with a 3-D shape of 40 features, or whose output is not int8 or uint8 (§9.2).
- **Operators**: the 13 a streaming v2 model uses (call-once, the variable handle, read and assign variable, reshape,
  concatenation, strided slice, conv2d, depthwise conv2d, split-v, fully connected, logistic, quantize), with 20
  resource variables for its state. A model with another operator fails to load; add the operator to the resolver
  (§9.2).
- **Features**: the micro frontend's 40 channels, 125-7,500 Hz, a 30 ms window and a step of the manifest's
  `feature_step_size`, 10 ms. Each value is the frontend's 16-bit output times 0.0390625, then quantized with the input
  tensor's scale and zero point (§9.1). The input tensor's second dimension is the stride, 3 features per inference.
- **The manifest's four settings reach the code through the seam's `Model`** (§7.4); the pack's are
  `components/wake_word/pack/hey_sticky.json`'s `[FW]`:

  | Manifest key | `Model` field | "Hey Sticky" |
  | --- | --- | --- |
  | `probability_cutoff` | `cutoff` | 0.90 |
  | `sliding_window_size` | `window` | 5 inferences, at most 16 |
  | `tensor_arena_size` | `arena_bytes` | 30,000 B |
  | `feature_step_size` | `step_ms` | 10 ms |

  The model's file gives `data` and `size`; `phrase` is `"Hey Sticky"`.
- **The score is the mean of the last `window` probabilities**; it is heard at or over `cutoff`, once the first second
  after a start has passed, and not again for a second after a detection (§10).
- **Microphone**: 16 kHz, mono, 16-bit, in 20 ms blocks from `microphone_service`. A model trained for another rate
  does not fit.

### 7.2 The arena

**The arena the manifest names must hold what the interpreter allocates, and it lives in PSRAM.** The manifest names
30,000 B, and the interpreter uses 26,540 B of it `[M]` 2026-12-26, read after the start from the stats' `arena_used`
against `arena_bytes` (§8). Size a new model's arena from its own `arena_used`: start from the manifest's figure, read
what is used, and leave the margin the manifest gives. The inference time scales with the model, so measure
`infer_us` and `infer_worst_us` against the Sticky's 3.97 ms mean and a fifth of core 1 (§3).

### 7.3 Picking or training

- **The phrase is the person's: "Hey Sticky", trained with microWakeWord's open training.** It generates synthetic
  speech for the phrase, mixes it with background noise and negative speech, trains the streaming model and exports
  the int8 `.tflite` with a manifest holding the four keys of §7.1. Check a new export's input is int8 with 40 features
  before it goes on a Sticky.
- **A phrase of several syllables with uncommon sounds triggers falsely less** than a short or common one `[?]`.
- **Judge a model, or a cutoff, on the stress walk** (§11): the phrase in many voices (run D), and a loud room, the
  Sticky's own sounds and both together with nobody saying it (runs A, B, C).
- **The day's count of false wakes beside a TV is `[?]`**: a Sticky left listening for a day, its detections counted
  from the `wake_listen: heard` lines, would settle it. It is the figure that bounds how far the cutoff can fall
  (§11.4).
- **Confirm with the person saying it at the Sticky.** macOS's voices are synthesis, a stress figure, not the person's
  voice (§11.5).

### 7.4 Plugging it in: the seam, the stand-in and the switch

**The listener reads its model through one struct and one function; the build picks which source fills them, the
pack or a stand-in with none.** No `#if` anywhere: both builds compile the same listener, and a build without the pack
holds none of the model's bytes.

| Folder, in `components/wake_word/` | Holds |
| --- | --- |
| `no_pack/` | `wake_model.cpp`, whose `PackModel()` hands out no model, and `pack.cmake` with an empty embed list |
| `pack/` | `hey_sticky.tflite`, `hey_sticky.json`, `wake_model.cpp` with the manifest's four settings, and `pack.cmake` |

- **The seam is `wake_model.h`, a private header the detector includes**; the four settings are the manifest's (§7.1):

```cpp
struct Model {
    const uint8_t *data;   // the .tflite flatbuffer; nullptr without one
    size_t size;
    const char *phrase;
    float cutoff;          // probability_cutoff
    uint8_t window;        // sliding_window_size, in inferences
    uint32_t arena_bytes;  // tensor_arena_size
    uint32_t step_ms;      // feature_step_size
};
const Model &PackModel();  // one Model for the boot; Available() is PackModel().data != nullptr
```

- **The pack's source reads its model through the linker's symbols for an embedded file**: `EMBED_FILES` of
  `hey_sticky.tflite` gives `_binary_hey_sticky_tflite_start` and `_end`:

```cpp
extern const uint8_t kModelStart[] asm("_binary_hey_sticky_tflite_start");
extern const uint8_t kModelEnd[] asm("_binary_hey_sticky_tflite_end");

const Model &PackModel()
{
    static const Model model{
        kModelStart, static_cast<size_t>(kModelEnd - kModelStart), "Hey Sticky", 0.90f, 5, 30000, 10};
    return model;
}
```

- **`pack.cmake` sets two lists, names relative to its own folder**: `WAKE_PACK_SOURCES`, the source file, and
  `WAKE_PACK_EMBED`, the model file. The stand-in's leaves the embed list empty.
- **The component's `CMakeLists.txt` takes `pack/` when `pack/pack.cmake` exists and the build does not pass
  `-DWAKE_WORD_PACK=OFF`, and `no_pack/` otherwise**:

```cmake
set(wake_root "${CMAKE_CURRENT_LIST_DIR}")
if(EXISTS "${wake_root}/pack/pack.cmake" AND NOT "${WAKE_WORD_PACK}" STREQUAL "OFF")
    set(WAKE_PACK_DIR "${wake_root}/pack")
else()
    set(WAKE_PACK_DIR "${wake_root}/no_pack")
endif()
set(WAKE_PACK_SOURCES)
set(WAKE_PACK_EMBED)
include("${WAKE_PACK_DIR}/pack.cmake")
list(TRANSFORM WAKE_PACK_SOURCES PREPEND "${WAKE_PACK_DIR}/")
list(TRANSFORM WAKE_PACK_EMBED PREPEND "${WAKE_PACK_DIR}/")
```

- **Change the cutoff, or any of the four, in `pack/wake_model.cpp` and `hey_sticky.json` together**:
  `tests/host/wake_model_pack_test.cpp` holds the two equal and the embedded model whole, so a retrained model or a
  tuned cutoff fails there until both follow.
- **The stand-in's test, `tests/host/wake_model_test.cpp`, asserts no model, an empty phrase and one `Model` for the
  boot.** Run both with `bash tests/host/run.sh wake_model`.
- **The model is copied to RAM only when the embedded one is not 16-byte aligned**: TFLite Micro wants the flatbuffer
  aligned, so a model file needs no padding (§9.2).
- **Keep the model out of the skill**: no `.tflite`, manifest or `pack/` in `.agents/skills/wake-word/`; its
  `scripts/checks.sh` fails one.

---

## 8. The component and its interface

**The wake word is one ESP-IDF component, `wake_word`, holding the detector, the listener, the pure logic and the
model's seam; the rest of the firmware sees only `wake_word.h`.** It is a shared component that names no feature: the
`folloup` feature decides when it listens (APP_ARCHITECTURE §2).

| File | Holds | Built in |
| --- | --- | --- |
| `include/wake_word.h` | The interface below, the only header others include | §8 |
| `include/wake_logic.h` | `QuantizeFeature()`, `Dequantize()`, `Trigger`, `FormatWindow()`; no ESP-IDF, so the host compiles it | §9.1, §10 |
| `wake_word.cpp` | The detector: the front end, the model, the interpreter, `Feed()`, the stats | §9 |
| `listener.cpp` | The `wake` task and the listener's calls | §2.1 |
| `wake_model.h` | The seam, `Model` and `PackModel()`; a private include | §7.4 |
| `no_pack/`, `pack/` | The stand-in, and the "Hey Sticky" model | §7.4 |
| `CMakeLists.txt`, `idf_component.yml` | The pack switch; the two libraries | §7.4, §8 |

| Call | What it does | From |
| --- | --- | --- |
| `Available()`, `Phrase()` | A model is built in; the phrase, `""` without one | Any task |
| `Start(cutoff)`, `Feed()`, `Stop()`, `Running()` | The detector's own. `Start()` is false with no model or no memory, keeping nothing; `cutoff` 0 is the model's, over 1 hears nothing and scores every window | One owner on one task: the listener, or the bench trial with the listener held |
| `GetStats()`, `TakePeak()`, `TakePeakMean()`, `HeardWindowText()` | The figures below; the highest probability and the highest full window's mean since the last call, per mille; the last detection's window as text | Any task |
| `StartListening()` | Asks the listener to run; false with no model or no memory for its task; while held, true, and it runs once released. Idempotent | LVGL's task alone (§2.2) |
| `StopListening()` | Asks it to stop: the claim let go within about a 20 ms block and `Disable()`. A phrase heard after it is dropped | Any task |
| `Hold(bool)` | Pauses it for the bench trial; it listens again on release if still asked to | Any task |
| `Listening()` | The detector runs on the open microphone | Any task |
| `MicHeld()` | The listener holds the claim, or is taking or letting it go: an owner that wants the microphone waits | Any task |
| `TakeHeard()` | True once a phrase; the claim is let go by then | LVGL's task alone (§2.2) |

- **The stats are counters since `Start()`**: `inferences`, `heard`, `infer_us` (in total), `infer_worst_us`,
  `feature_us` (the front end's total), `heard_mean_pm` (the last detection's mean, per mille), `arena_used`,
  `arena_bytes` and `stride`. They are atomic, so any task reads them while the listener feeds.
- **`PRIV_REQUIRES` names only what it needs**: `espressif__esp-tflite-micro`, `esphome__esp-micro-speech-features`,
  `esp_timer`, `freertos`, `heap`, `log`, `microphone_service` and `board_config`.
- **The two libraries are pinned in the component's `idf_component.yml`**, each with its reason:

```yaml
dependencies:
  espressif/esp-tflite-micro: "^1.4.4"          # TensorFlow Lite Micro with ESP-NN's kernels: runs the model
  esphome/esp-micro-speech-features: "^1.2.3"   # microWakeWord's micro frontend: the 40 features, no interpreter
```

- **The front end, the model's kernels and the component are compiled `-O2`** over the build's `-Og`: they run every
  10 ms while it listens. The component sets its own; the root `CMakeLists.txt` sets the managed components', after
  `project()`:

```cmake
foreach(wake_component espressif__esp-tflite-micro espressif__esp-nn esphome__esp-micro-speech-features)
    idf_component_get_property(wake_lib ${wake_component} COMPONENT_LIB)
    target_compile_options(${wake_lib} PRIVATE -O2)
endforeach()
```

---

## 9. The feature front end and the model

**The detector turns 16 kHz audio into the features the model expects, quantizes them as its training did, and
runs the model each stride; everything it allocates is PSRAM and is freed by `Stop()`.**

### 9.1 The front end, quantized as trained

**Set the micro frontend up exactly as microWakeWord's training did; a feature made any other way is a sound the model
never heard.** The values are microWakeWord's, as ESPHome runs them (`StartFrontend()` in `wake_word.cpp`), set as
below.

```cpp
FrontendConfig config;
FrontendFillConfigWithDefaults(&config);
config.window.size_ms = 30;
config.window.step_size_ms = step_ms;             // the manifest's feature_step_size, 10 ms
config.filterbank.num_channels = 40;
config.filterbank.lower_band_limit = 125.f;
config.filterbank.upper_band_limit = 7500.f;
config.noise_reduction.smoothing_bits = 10;
config.noise_reduction.even_smoothing = 0.025f;
config.noise_reduction.odd_smoothing = 0.06f;
config.noise_reduction.min_signal_remaining = 0.05f;
config.pcan_gain_control.enable_pcan = 1;
config.pcan_gain_control.strength = 0.95f;
config.pcan_gain_control.offset = 80.f;
config.pcan_gain_control.gain_bits = 21;
config.log_scale.enable_log = 1;
config.log_scale.scale_shift = 6;
FrontendPopulateState(&config, &frontend, 16000);  // false: no memory; FrontendFreeStateContents() on Stop()
```

- **Quantize each value in two steps**: the frontend's 16-bit output times microWakeWord's training scale, 0.0390625,
  then the input tensor's own scale and zero point, rounded and clamped. The output dequantizes with its own:

```cpp
inline int8_t QuantizeFeature(uint16_t raw, float input_scale, int32_t input_zero_point)
{
    constexpr float kTrainingScale = 0.0390625f;
    const long q = std::lround(static_cast<float>(raw) * kTrainingScale / input_scale) + input_zero_point;
    return static_cast<int8_t>(q < -128 ? -128 : (q > 127 ? 127 : q));
}

inline float Dequantize(int32_t q, float scale, int32_t zero_point) { return (q - zero_point) * scale; }
```

- **The host test holds it to ESPHome's integer form** for a v2 model's input, scale 26/256 and zero point -128
  (`tests/host/wake_logic_test.cpp`). Every feature 0–699 lands within 1 of `(raw * 256 + 333) / 666 - 128`. Exact
  cases: 0 is -128, 26 is -118, 173 is -61, and 65,535 clamps at 127. An output of 230 at scale 1/256 is just under
  0.9.

### 9.2 Loading the model

**Load the flatbuffer aligned, check its schema, build the interpreter in an arena in PSRAM, and refuse a model whose
input or output is not microWakeWord's.**

- **Align it**: when `data` is not 16-byte aligned, copy it into `heap_caps_aligned_alloc(16, size, MALLOC_CAP_SPIRAM)`.
  `tflite::GetModel()` then reads it; a `version()` other than `TFLITE_SCHEMA_VERSION` is refused.
- **Register exactly the 13 operators of §7.1** in a `tflite::MicroMutableOpResolver<13>`, once a boot.
- **Give the streaming model its state**: 20 resource variables, ESPHome's figure, made from the arena's allocator.
- **Hold the interpreter in static memory** with placement `new`, and call its destructor in `Stop()`, so a start and a
  stop leave no heap behind.

```cpp
arena = static_cast<uint8_t *>(heap_caps_aligned_alloc(16, model.arena_bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
auto *allocator = tflite::MicroAllocator::Create(arena, model.arena_bytes);
auto *variables = tflite::MicroResourceVariables::Create(allocator, 20);
interpreter = new (interpreter_mem) tflite::MicroInterpreter(tf_model, resolver, allocator, variables);
if (interpreter->AllocateTensors() != kTfLiteOk) return false;  // the arena is too small
input = interpreter->input(0);
output = interpreter->output(0);
const bool ours = input->type == kTfLiteInt8 && input->dims->size == 3 && input->dims->data[2] == 40 &&
                  (output->type == kTfLiteInt8 || output->type == kTfLiteUInt8);
stride = input->dims->data[1];         // features per inference, 3
arena_used = interpreter->arena_used_bytes();
```

- **Log a start's failure once a streak**: the listener retries each second (§2), and a log line a second hides the
  rest of the log. A successful start clears the flag.
- **Free everything in `Stop()`**: the interpreter's destructor, the frontend's contents, the arena and the aligned
  copy. A failed `Start()` calls `Stop()`, so nothing is kept.

### 9.3 Feeding it

**`Feed()` hands the frontend what it will take, writes each finished feature into the input tensor, and runs the
model once a stride is full.**

```cpp
while (count > 0) {
    size_t read = 0;
    const FrontendOutput out = FrontendProcessSamples(&frontend, pcm, count, &read);
    if (read == 0) break;
    pcm += read;
    count -= read;
    if (out.size != 40) continue;                    // no feature finished in these samples
    int8_t *slot = input->data.int8 + frame * 40;
    for (size_t i = 0; i < 40; ++i) slot[i] = QuantizeFeature(out.values[i], input_scale, input_zero_point);
    if (++frame == stride) {
        frame = 0;
        heard = Infer() || heard;                    // Invoke(), Dequantize() the output, Trigger::Push()
    }
}
```

- **Time each step with `esp_timer_get_time()`** into the stats: the front end's total, each inference, the worst.
- **Read the output as uint8 or int8 by its type**, dequantize it with its own scale and zero point, and keep the peak
  for `TakePeak()` and the window's mean for `TakePeakMean()` before the trigger acts (§10).

---

## 10. The trigger and its host test

**The phrase is heard when the mean of the last `window` probabilities reaches the cutoff, outside a warm-up after
each start and a refractory time after each detection; after one, the window starts empty.**

- **The window is the manifest's `sliding_window_size`**, clamped to 1–16; the cutoff its `probability_cutoff` (§7.1).
- **The warm-up is 1,000 ms after each start**, while the streaming model's state fills; **the refractory time is 1,000
  ms after each detection**. Both are counted in inferences: 1,000 ms over `step_ms` times the stride, 33 for "Hey
  Sticky" `[D]`.
- **`Reset()` starts the warm-up and an empty window again**; `Configure()` calls it, and each `Start()` configures the
  trigger from the model.
- **`LastMean()` is the mean the last push completed a full window with**, 0 in the warm-up, the refractory count or
  while the window fills: what the bench's `peak_mean` and the stress walk read (§11).
- **`HeardProbs()` keeps the window behind the last detection, oldest first**, for the log line that tells one loud
  moment from a phrase held across the window (§2).
- **It is pure**, with no ESP-IDF, so the host compiles and tests it.

```cpp
bool Trigger::Push(float p)  // one inference's probability; true when it completes a window at or over the cutoff
{
    last_mean_ = 0.f;        // set again only if this push completes a window
    if (hold_ > 0) {         // the warm-up or the refractory count
        --hold_;
        return false;
    }
    probs_[next_] = p;
    next_ = (next_ + 1) % window_;
    if (count_ < window_) ++count_;
    if (count_ < window_) return false;  // the window is not full yet
    const float mean = Mean();
    last_mean_ = mean;
    if (mean < cutoff_) return false;
    heard_mean_ = mean;      // and the window, oldest first, into heard_probs_
    count_ = 0;              // heard: the next detection needs a whole new window
    next_ = 0;
    hold_ = refractory_;
    return true;
}
```

**The host test walks each rule once** (`tests/host/wake_logic_test.cpp`, `bash tests/host/run.sh wake_logic`):

```cpp
Trigger t;
t.Configure(/*cutoff*/ 0.9f, /*window*/ 5, /*warmup*/ 2, /*refractory*/ 3);
Check(Push(t, 1.f, 2) == 0, "nothing heard in the warm-up");
Check(Push(t, 1.f, 4) == 0, "nothing heard before the window is full");
Check(Push(t, 1.f, 1) == 1 && t.HeardMean() == 1.f, "heard when the window's mean reaches the cutoff");
Check(Push(t, 1.f, 3) == 0, "nothing heard in the refractory count");
Check(Push(t, 1.f, 4) == 0 && Push(t, 1.f, 1) == 1, "after it, a whole new window to be heard again");
```

- **Add the case a fix needs**: the oldest probability leaving the window (five zeros, then four ones not heard and the
  fifth heard) proves the ring's index; a test that passes with the fault put back proves nothing.

---

## 11. The stress walk

**`tests/bench/wake_walk.py` plays macOS's voices at a Sticky running the bench trial and reports, for each cutoff,
the false wakes of a loud room, the Sticky's own sounds and both, and how many phrases in many voices it would hear.**
It is how a model or a cutoff is judged before it ships. It fails only when a run could not be measured; the counts
are for the person to weigh.

### 11.1 Running it

**Run the walk from the repo root with the bench Python, the Sticky on its cable and the Mac's speaker within reach of
its microphone.**

```sh
# The whole walk: A, B and C for 100 s each, then D with 20 phrases — about 9 minutes
$HOME/.espressif/tools/python/v6.1/venv/bin/python tests/bench/wake_walk.py --runs abcd --seconds 100 --phrases 20
# A quick hit check: D alone, one phrase per installed voice
$HOME/.espressif/tools/python/v6.1/venv/bin/python tests/bench/wake_walk.py --runs d --phrases 17
# The parsing and counting, no board
python3 tests/bench/wake_walk.py --selftest
```

- **It needs a Sticky flashed with a build that has the pack**: `wake` must answer `wake: model 1`, or the
  walk stops. It borrows the port from the agent deck's bridge (`boardport.bridge_released`). Flashing and walking are
  logged, not asked (`build-run-test`).
- **It never changes the Mac's volume and prints nothing that does.** Keep the volume the same from one walk to the
  next, so two walks compare.
- **Place the Mac's speaker within a hand's width of the Sticky's microphone, on its bottom edge**
  (STICKY_HARDWARE_SPECS §9).
- **A manual trial is the bench word**: `wake listen 30` to watch the seconds and detections by hand,
  `wake listen 30 measure` to score every window with nothing heard (§2.3).
- **Exit 0 measured, 1 a run not measured, 2 no board.**

### 11.2 What each run plays

**A, B and C count false wakes with nobody saying the phrase; D counts the phrases heard; E walks hands-free on Home.**

| Run | Plays | The trial | Length |
| --- | --- | --- | --- |
| A, a loud room | Two of the Mac's voices talking over each other: everyday lines with nothing near the phrase — no "hey", "sticky", "stick" or "tricky" — each at a rate of 170–230 words a minute, 0–0.6 s apart | `wake listen <s>`, heard at the model's cutoff | `--seconds`, 100 |
| B, the Sticky's sounds | Each of the Sticky's `sound <id>` in turn, one every 1.5 s, through its buzzer; the Mac silent | `wake listen <s>` | `--seconds`, 100 |
| C, both | A's room and B's sounds at once | `wake listen <s>` | `--seconds`, 100 |
| D, the phrase | "Hey Sticky" `--phrases` times, in turn by each installed voice, at a rate of 140–220, 4 s after each ends | `wake listen <s> measure`: nothing heard, every window scored | `--phrases` × 6 + 6 s |
| E, hands-free | "Hey Sticky" by a voice D heard, then a sentence and quiet, quiet alone, or a `key up` 1.5 s in; `route home` closes the sheet unanswered | None: the Sticky's own listener on Home, read from `hands-free starts` and `hands-free ends: <why>` (FOLLOUP_UI_PORT §20) | about 15 s a try |

- **The voices are macOS's natural English ones** — Samantha, Daniel, Karen, Moira, Rishi, Tessa, Aman and the voices
  Reed, Flo, Eddy, Sandy, Shelley, Grandma, Grandpa and Rocko in their US and UK forms — those installed used. The old
  novelty voices (Fred, Ralph, Kathy, Albert and the like) are left out: synthesis no person sounds like.
- **A check that the room reached the microphone**: a median loudest block under 1 % of full scale fails `a_room_heard`
  — the Mac muted, or too far.

### 11.3 How it counts

- **A false wake is a run of consecutive seconds whose peak window mean reached the cutoff** (`episodes()`): one each,
  as the refractory count and the recording it would start would make them.
- **A hit is a phrase with a second's peak mean at or over the cutoff**, logged after the phrase starts and up to 1.5 s
  after it ends (`phrase_hits()`). Each phrase's best window mean is listed by voice.
- **The cutoffs weighed are 0.85, 0.90, 0.92, 0.95 and 0.97** (`CUTOFFS`): the manifest's 0.90, stricter ones, and
  one looser.
- **The cost lines**, after A and D: the inference's mean and worst time, core 1 busy as each second's mean and worst,
  the arena used of its size, the trial stack's room never used and the read errors (§3).
- **E's hand-over line** counts each recording's wait for the listener to let the microphone go (§2.2).
  `hand_over()` reads it from the log's `the wake word let the microphone go in about N ms`. The line gives their mean,
  the worst, and any `kept the microphone past` the cap. `folloup_lvgl_test` matches both of `live_voice.cpp`'s lines with the walk's own `RELEASED` and
  `KEPT`, read from the script, so a line reworded on one side fails on the host before a walk counts none.

```text
A room: 100 s, peak mean 0.02, 0 heard at the model's cutoff
  false wakes per cutoff: 0.85→0, 0.90→0, 0.92→0, 0.95→0, 0.97→0
  A cost: inference mean 3970 µs, worst 9800 µs, core 1 busy 18.5 % mean 20.6 % worst, arena 26540 of 30000 B, stack never used 4588 B, read errors 0
D phrase: 17 said, heard per cutoff: 0.85→…/17, 0.90→6/17, …
  each phrase's best window mean: <voice> <mean> …
```

### 11.4 Reading the table to tune the cutoff

**Pick the lowest cutoff whose A, B and C false wakes are all 0, and read D's hits at it.** A stricter cutoff trades
hits for quiet; a looser one the reverse.

- **The cutoff lives in two places, changed together**: `cutoff` in `components/wake_word/pack/wake_model.cpp` and
  `probability_cutoff` in `hey_sticky.json`. `tests/host/wake_model_pack_test.cpp` fails until both say the same
  (§7.4).
- **Walk again after the change, the volume and the placing the same**, and keep the walk's report with the change.
- **D's best means per voice show the shape**: many voices just under the cutoff is a cutoff a step too strict; a few
  far under is the model not hearing those voices, which no cutoff fixes — a retrained model does (§7.3).
- **A detection in A, B or C has its window in the report**: one high second among low ones is a loud moment, a held
  run of high scores is speech the model takes for the phrase.
- **The walk's 300 s of noise bound the false-wake rate only so far**: a lower cutoff that stays at 0 in A, B and C
  still wants the day beside a TV (§7.3) before it ships.

### 11.5 What it has measured

The first whole walk, `[M]` 2026-12-26 on a V1.0, 100 s for each of A, B and C, the Mac's speaker within reach of the
microphone at the person's volume — the microphone's median loudest block 4 % of full scale in A — gives the table.

| Run | Peak window mean | False wakes, every cutoff 0.85–0.97 | Phrases heard at 0.90 |
| --- | --- | --- | --- |
| A, a loud room | 0.02 | 0 | — |
| B, the Sticky's 8 sounds | 0.00 | 0 | — |
| C, both | 0.11 | 0 | — |
| D, `--runs d --phrases 17` | — | — | 6 of 17 voices |

- **At 0.90 nothing false came in 300 s of noise, and the misses are the open question**: 6 of 17 synthetic voices.
  A lower cutoff is the lever to weigh, against a longer false-wake count than 300 s — the day beside a TV stays `[?]`
  (§7.3).
- **D is a stress figure, not the person's voice.** Synthesis is not a person at the Sticky; confirm a cutoff with the
  person saying "Hey Sticky" in their own voice, and a hands-free recording started by it.
- **A V2.0 is unwalked** `[?]`: the microphone is the same part, but a walk on one would show it.
