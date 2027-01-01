# Feedback

What FolloUp makes heard on the reTerminal Sticky beyond its glass, and how a press, a wait and an outcome are
answered. It covers the buzzer's nine sounds as one vocabulary, when each fires, the sounds never to make, the press
look as a press's visual answer, the board's one light, how sound and the glass pair, the buzzer's one owner, and how
the buzzer plays notes. People read it to choose the feedback for an event; coding agents read it, through the
`input-and-feedback` skill, before they add a sound, answer a press that starts work, or show a wait or an outcome.

**Where it lives.** In the `input-and-feedback` skill, beside the input reference (`references/input.md`, cited
`INPUT §n`) and [its SKILL.md](../SKILL.md). FolloUp's decisions are DESIGN → Motion → Press and DESIGN → Motion →
Sound, with the sound tokens in DESIGN.md's front matter; the firmware's side is §10 here (the nine sounds, the tick,
the cues, the status line) and the buzzer's is STICKY_HARDWARE_SPECS §4.2. DESIGN.md, that doc and the code win over
this reference.

**What it builds on.** The floors are the `accessibility` skill's: colour never the only signal (`ACCESSIBILITY §2`),
flashing (`ACCESSIBILITY §8`), status messages in words (`ACCESSIBILITY §10`) and closed functionality
(`ACCESSIBILITY §14`). What a press, a click and a hold are, and when each is decided, is `INPUT`'s; how the glass
shows a change is `MOTION`'s. This doc does not restate them.

**The board.** A FUET-5018 magnetic buzzer on GPIO48, driven by LEDC through a low-side MOSFET, loudest near its 4 kHz
resonance; a charge LED the hardware drives; no haptic actuator, no speaker, no light the firmware drives, and no
screen reader (STICKY_HARDWARE_SPECS §4.2, §9).

**Stability.** Cite this doc as `FEEDBACK §n`. Do not renumber; add new material under the next free number.

| Tag | Meaning |
| --- | --- |
| `[SEEN]` | Heard or seen by the person on a V1.0 or V2.0 board running this repo's firmware |
| `[HOST]` | Run on the computer, not the board: a host test |
| `[P]` | The person's decision, its date in the line |
| `[?]` | Unverified — the bullet says what settles it |

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [Principles](#1-principles) | Sound confirms the glass; one event, one sound; strength by frequency; no setting yet |
| 2 | [The vocabulary](#2-the-vocabulary) | The nine sound words, their events, and the press look |
| 3 | [When feedback fires](#3-when-feedback-fires) | The tick within 100 ms of every press, before the glass; at-end after it; an outcome as its words are set |
| 4 | [Sounds to avoid](#4-sounds-to-avoid) | A sound per feature, while waiting, for a request, outside the band, in a recording |
| 5 | [Pending, done and failed](#5-pending-done-and-failed) | Answering a press, showing a wait, saying the outcome, giving the controls back |
| 6 | [Status lights](#6-status-lights) | The charge LED is the hardware's; no cue is a light |
| 7 | [Pairing sound and the glass](#7-pairing-sound-and-the-glass) | One accepted event, both channels; the sound leads the refresh |
| 8 | [The buzzer's one owner](#8-the-buzzers-one-owner) | The player task, sounds by word and by cue, a new sound cutting the last, silence before sleep |
| 9 | [How the buzzer plays notes](#9-how-the-buzzer-plays-notes) | The note format, voices as duty, slides and noise, the band, why there is no sample path |
| 10 | [The firmware's sounds](#10-the-firmwares-sounds) | Each word's notes and who plays it, the status line's cue, the second OK's tick, the recording's sounds, lock and unlock |

---

## 1. Principles

**A sound confirms what the glass shows or is about to show; it never carries information of its own.**

- **The glass says everything in words or a visible state** — an error, a success or news is never told by a sound
  alone. The person may not hear the buzzer, may be in a loud room, or may look away; the words stay on the glass.
  One exception: a setup page write sounds on the Sticky with its words on the page, where the person is looking
  (DESIGN → Exceptions → A setup page write sounds on the Sticky).
- **One event type, one sound, everywhere in FolloUp** — a sound belongs to the kind of event, not to the screen or
  the feature, so a person learns it once. A new event takes one of the nine words before it gets a sound of its own
  (DESIGN → Motion → Sound).
- **Strength follows frequency** — the most frequent sound, the tick, is the shortest, 30 ms; an outcome is longer and
  rarer, at most `sound.max`, 600 ms.
- **The buzzer stands in for a screen reader only where the glass lags** — a press is heard within 100 ms, a second or
  more before a full refresh lands; the words remain the record.
- **There is no mute or volume yet** — how a muted device, or a person who cannot hear the tick, knows a press landed,
  and the news sound with nobody pressing, are open (DESIGN → Open items).

## 2. The vocabulary

**Nine sound words, in the 8-bit style of a game's pulse voices, and nothing else sounds; an event with no word stays
silent (DESIGN → Motion → Sound; §10).**

| Event | Word | What it is |
| --- | --- | --- |
| Every press, and every repeated step of a held key | `sound.tick` | 30 ms of the full square at 4 kHz, at most `sound.tick-max`, 40 ms |
| A step that can go no further — a page turned past the last or first, a slider stepped past its end | `sound.at-end` | Two ticks at 2637 Hz, 25 ms each, 45 ms apart, lower than the press's |
| That did not work | `sound.error` | 4186, 3322, then 2794 sliding to 2093 Hz; 600 ms |
| Only once the action succeeded | `sound.success` | 3136 then 4186 Hz on the 25 % pulse; 260 ms |
| A Mark complete took, in Follow-ups or To-dos | `sound.complete` | 3136, 3136, then a long 4186 Hz on the 25 % pulse, 30 ms rests; 480 ms — in place of `sound.success` |
| A recording opens | `sound.recording-start` | 3520, then 5274 Hz on the 25 % pulse; 235 ms |
| A recording closes | `sound.recording-stop` | 5274, then 3520 Hz on the 25 % pulse; 235 ms |
| OK pressed twice locks the Sticky | `sound.lock` | 4186, then 3136 Hz on the 50 % pulse; 105 ms — in place of the second OK's tick |
| OK pressed twice unlocks it | `sound.unlock` | 3136, then 4186 Hz on the 50 % pulse; 105 ms — in place of the second OK's tick |

- **The press look is a touch's visual answer** — P-fill or P-edge in a frame of its own, for a touch only; its rules
  and its cost are `MOTION §4`.
- **A destructive action confirmed has the press's tick alone**, never a success sound.
- **News the status line says with no press sounds `sound.success` or `sound.error` by its kind**, as its words are
  drawn; the status line's info is silent (the toast's info kind sounds `sound.success`, DESIGN → Components → The kit
  → Toast). It adds no new sound.
- **Mark complete's celebration is `sound.complete`** — with To-dos' "Marked complete" toast in place of
  `sound.success`, and on Follow-ups, which tells no toast, with the tick and the struck line. Mark incomplete has no
  celebration (DESIGN → Motion → Sound).
- **A recording that fails closes on `sound.error`.**
- **A change to a word is a change to DESIGN.md first.**

## 3. When feedback fires

**The tick answers every press within 100 ms, before the glass can change; an outcome sounds only once it has
happened, as its words are set (DESIGN → Motion → Press, Sound).**

- **The tick sounds as the input watcher reads the press** — one poll, 10 ms, after it — even during a refresh
  (`kFeedbackTickMs`, 100 ms). The player task runs above the watcher and cuts whatever is playing, so a tick never
  waits behind another sound.
- **Every press ticks, even one the product then ignores** — a disabled control, a locked screen, the footer's own
  tile, a touch eaten outside a sheet, the first press that only rings. On e-paper a press with no tick reads as
  missed, since the glass answers a second or more later.
- **`sound.at-end` follows the tick** — a key's within one read of the keypad, cutting it, so the person hears the
  tick's start and then the double tick; a swipe's at the lift, since its tick sounded at the contact.
- **An outcome sounds as its words are set**, so on the glass it leads them by the refresh that draws them; success
  never sounds for a request merely sent. The one exception waits for the stop sound (§10, News told with the stop
  cue waits to sound).
- **The same accepted event drives the sound and the glass**, so neither tells something the other does not (§7).

## 4. Sounds to avoid

**A sound that fires too often, too long or without meaning teaches the person to stop listening.**

- **A sound per feature** — a tenth word is a decision in DESIGN.md, never a call in a screen.
- **A sound while waiting** — a wait shows still words; the buzzer never repeats while something waits, which is why
  the note format has no loop (`sound_rules.h`).
- **A success sound for a request**, sent or queued, or for something rejected.
- **A sound outside the buzzer's band** — every pitch from `sound.band-low`, 2 kHz, to `sound.band-high`, 6 kHz; the
  buzzer is 22 dB quieter at 2 kHz than at 4 kHz.
- **A sound longer than its ceiling** — a tick past 40 ms, any other past 600 ms.
- **A start sound asked before the recorder starts** — it would announce a recording that may still fail to start. The
  start sound waits for the recorder, and the capture drops the clip's first 200 ms (§10; DESIGN → Motion → Sound).
- **A sample streamed through the pin** — it hisses on this buzzer (§9).

## 5. Pending, done and failed

**A press is answered at once, a wait says it is waiting, and the outcome says what happened in words — the person
never wonders whether FolloUp heard them.**

| Moment | Rule | Why |
| --- | --- | --- |
| The press | The tick within 100 ms; on a touch, the press look in the next frame (§2, §3) | The glass answers a second or more later; the tick is the first answer |
| A wait | Nothing for its first second (`motion.wait-indicator`), then still words of what is happening — no spinner, no dots | A wait mark that flickers on a short wait reads as a glitch, and a moving one is a refresh each step |
| A label that changes while waiting | Keeps its width, laid out for its longest form — "Formatting…" in the disabled face | A control that grows moves the ring and its neighbours |
| Every way out of a wait | The control that started it is usable again — done, failed, cancelled or the screen left | A trigger left disabled after a failure is a dead control |
| An action that cannot be undone | Shows pending, and waits for the answer before showing the outcome | A success shown before it happened cannot be taken back |
| The outcome | A toast or the status line in words, with `sound.success` or `sound.error` as the words are set | The words are the record; the sound says it landed |
| A view of data | Each of its states drawn — empty, loading, error | A blank view says nothing |

- **A toast's outcome leaves 5 s after it shows** (`motion.toast-dwell`), or sooner at the next press or touch, except
  a press on the control that raised it, which starts the 5 s again. A wait stays until its outcome, and leaving on
  its own sounds nothing (DESIGN → Motion → Waits and things that update on their own; DESIGN → Components → The kit →
  Toast).
- **The status line's news is one partial of its 80 px band**, and the same words again draw nothing but sound again,
  so a press always hears its outcome (§10).
- **News under an overlay waits** — it is drawn and sounded as the overlay closes.
- **A wait never blocks the ways out** — Back, Cancel and the footer still work while it waits.

## 6. Status lights

**The Sticky's one light is the charge LED, and it is the hardware's: yellow-green while USB powers the board, red
while charging (`STAT`, `VIN_5V`; STICKY_HARDWARE_SPECS §4.2, §9). No firmware cue is a light.**

- **Nothing in FolloUp's vocabulary is lit** — every cue is on the glass in words and in the buzzer's nine sounds.
- **The LED's meaning is never contradicted** — no screen says charging while the LED says otherwise.
- **Colour is never the only signal** (`ACCESSIBILITY §2`) — whatever FolloUp says about power, it says on the glass,
  in the status bar's battery glyph and its percentage, never by the LED's colour.

## 7. Pairing sound and the glass

**The sound and the glass reinforce one event: the sound leads, the glass follows by its refresh, and neither competes.**

- **Trigger both from the same event** — `router::Say` asks the cue just before it sets the band's words, so the sound
  and the words belong to one outcome.
- **Most changes have only the tick** — a ring move, a page turn, a screen opened; only an outcome or an end adds a
  second sound.
- **A destructive action confirmed, a disabled press and an ignored press have the tick and nothing else.**
- **A sound under an overlay waits with its words** — it sounds when they are drawn.
- **Each channel stands alone** (§1): without sound the glass says it; while the glass refreshes, the sound already
  has. A setup page write is §1's one exception: its words are on the page.

## 8. The buzzer's one owner

**One task in `devices` owns the buzzer's LEDC channel and plays one sound at a time; screens ask by word, widgets ask
by cue, and nothing else touches the channel (STICKY_HARDWARE_SPECS §4.2).**

- **One task, above the input watcher**, owns the channel, since ESP-IDF's `ledc_set_duty` and `ledc_update_duty` are
  not thread-safe.
- **A new sound cuts the one playing** — so a press's tick never waits, and `sound.at-end` cuts the tick before it.
- **A screen asks by word** — `devices::Play(sound::Word::kSuccess)`; the tick is `devices::Tick`, which
  `lvgl_display::SetPressFeedback` runs from the watcher.
- **A widget asks by cue, never the buzzer** — `lvgl_display::PlayCue(Cue::kAtEnd)`, which the shell maps to
  `devices::Play` (`SetCuePlayer`); the widgets never depend on `devices`.
- **Never drive LEDC from a screen, a widget, a draw callback or an interrupt handler** (the input check's I8).
- **Silence the buzzer before sleep or power-off, and let its task step once** — LEDC drives the pin through the GPIO
  matrix, so setting the pin low does not stop a sound in flight; `devices::Silence()`, then 10 ms
  (STICKY_HARDWARE_SPECS §6.2).

## 9. How the buzzer plays notes

**`devices::Play` takes a sound in the note format of `sound_rules.h`, the agent deck's chiptune format adapted to a
coil that LEDC switches on and off (STICKY_HARDWARE_SPECS §4.2).**

- **A note is a wave, a start and an end pitch, a length, and on or off** — a pitch of 0 is a rest; an end pitch of 0
  is no slide.
- **A voice is a duty** — 50, 25 and 12.5 % of the 10-bit range for the three pulse voices; the triangle plays as the
  full square, its nearest, since a switched coil cannot shape it. The coil has no level but its duty, so volume is
  kept only as on or off.
- **A pitch is the LEDC timer's frequency** — 100 Hz to 10 kHz; a slide steps it every 4 ms; noise hops the pitch at
  random within 40 % of the note's every 1 ms.
- **Every sound stays in the band and under its ceiling as it compiles** — the token header's `static_assert`s hold
  the nine to 2–6 kHz and their lengths, and `tests/host/sound_rules_test.cpp` checks them as played.
- **The buzzer is a note player, never a sample path** — a synth streamed through the pin by the sigma-delta modulator
  hissed on a V2.0 at both carrier rates tried.
- **The console lists, plays and measures** — `sound` lists every sound by its token's name, `sound <name>` plays one,
  and `sound band` measures the buzzer's band with the board's own microphone.

---

## 10. The firmware's sounds

**Each word is one array of notes in the token header, played by `devices` in `sound::Word`'s order (`kSounds` in
`sounds.h`); a screen or a widget reaches it through the paths below.**

| Word | Notes | Who plays it |
| --- | --- | --- |
| `sound.tick` | `kSoundTick` | `devices::Tick` (`lvgl_display::SetPressFeedback`): from the input watcher on every press, and from LVGL's keypad read (`SendStepPress`, `components/lvgl_display/input.cpp`) on every repeated step |
| `sound.at-end` | `kSoundAtEnd` | `Cue::kAtEnd` from the list view, section view, text view, horizontal pager, range slider, carousel, roller and timeline |
| `sound.error` | `kSoundError` | `Cue::kError`: a toast's error, a hold refused while a clip is written or transcribed, a setup page write that failed (`PageCue`); in the bench build, the status line's error |
| `sound.success` | `kSoundSuccess` | `Cue::kSuccess`: a toast's done and info, a setup page write that took (`PageCue`); in the bench build, the status line's success |
| `sound.complete` | `kSoundComplete` | `Cue::kComplete`: To-dos' "Marked complete" toast, which names it (`ToastSound::kComplete`), and Follow-ups' Mark complete |
| `sound.recording-start` | `kSoundRecordingStart` | `Cue::kRecordingStart`, from Record |
| `sound.recording-stop` | `kSoundRecordingStop` | `Cue::kRecordingStop`, from Record |
| `sound.lock`, `sound.unlock` | `kSoundLock`, `kSoundUnlock` | `Cue::kLock` and `Cue::kUnlock`, from the lock screen |

- **The person chose each word by ear**, from candidates in the agent deck's 8-bit style, on a V1.0 but for
  `sound.complete`.
- **`sound.complete` is the person's B of three renders they heard** (`[P]` 2026-12-31: "Go with B"). They heard
  it on a V2.0: "Sound is good I heard it" `[SEEN]` 2027-01-01. How it sounds on a V1.0 is unchecked `[?]`; a listen
  there settles it (`sound complete` on the console).
- **The status line asks its cue just before it sets the band's words** (`router/status.cpp`); news held under an
  overlay sounds as the overlay closes, and info asks nothing. What the band costs the glass is
  STICKY_EPAPER_WAVEFORMS §3.7.
- **UP and DOWN that walk a list's rows ask no at-end** — they leave the list at its end for the next control, as the
  group wraps.
- **At-end cuts a key's tick, and an outcome's sound reads through a refresh in flight**, on a V1.0 and a V2.0 `[SEEN]`.
  `tests/host/slide_off_lvgl_test.cpp` and `swipe_lvgl_test.cpp` count the cue `[HOST]`.
- **The second OK of a double press holds its tick back** and gives it only if the press turns out no pair
  (`OkPairTick` in `key_rules.h`), so the lock or unlock sound stands where the tick would.
- **The recording-start cue is asked once the recorder has started** (`record.cpp`), and the capture drops its first
  `kMicLevelSettleMs`, 200 ms (`recording_service/capture.cpp`). The 200 ms count from the recorder's start. The sound
  is 235 ms and starts a little later, so its last 35 ms or so, and a little more, can be in the clip (DESIGN → Motion
  → Sound). Whether that tail is heard is unchecked `[?]`. Playing back a clip saved on a board with words said
  settles it, since a silent clip is discarded.
- **News told with the stop cue waits to sound.** The player lets a new sound cut the one playing. So where
  `record.cpp`'s `End` throws a clip away in the same step as `Cue::kRecordingStop` (a hands-free clip too short, or a
  save sheet with no place), it gives the toast a `sound_delay_ms` of the stop sound's length and a 15 ms margin,
  250 ms (`AfterSoundMs` and `kSoundMarginMs`, `news.h`). The wait is an `lv_timer` on LVGL's task, so a refresh
  that holds the task makes it longer, and LVGL's tick can end it up to one tick early, which the margin covers. A
  newer toast, a press, `ClearToast` or the screen's deletion drops it. `tests/host/record_lvgl_test.cpp` and
  `toast_lvgl_test.cpp` hold it `[HOST]`; how it sounds on a board is unchecked `[?]`, settled by a listen on a V1.0
  and a V2.0.
- **Lock and unlock are the earlier firmware's `kLock` and `kUnlock`, two octaves up into the band** — 4186 and 3136 Hz,
  `sound.success`'s pitches, a fourth apart as in that firmware.
- **The lock and unlock notes are 45 ms round a 15 ms rest**, chosen by ear by the person on a V1.0 on 2026-12-24
  `[P]`. A 28 ms note is a tick's length and may click rather than pitch.
- **Lock and unlock are told from success** by the full square against its 25 % pulse, by 105 ms against 260 ms, and by
  the rest.
- **`tests/host/sound_rules_test.cpp` holds the notes, lengths and band**, and that unlock is lock's pair turned round
  `[HOST]`.
