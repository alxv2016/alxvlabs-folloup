# app-reviewer — Shared hardware: claims, the board's rules and the spec's facts

What scores of 0, 2 and 4 look like on this dimension, for the `app-reviewer` judge. A part of the reTerminal Sticky more than one owner drives is claimed and driven by the board's rules: `SPI2_HOST` initialised once and never freed, its lock held for a whole transaction, the card before the panel; the sensor I2C bus after boot; one owner of GPIO7's two interrupts; the buzzer's LEDC channel driven only by `devices`' note player; the panel only through `lvgl_display` and `epaper`; the latch only `board`'s (R8, R12; STICKY_HARDWARE_SPECS §1.1, §1.2, §1.3; APP_ARCHITECTURE §1; LIFECYCLE §2). Its weight is in `.agents/evals/weights.json`; how it is scored is the judge's rubric, Quality (.agents/HARNESS.md §12).

**Measured proxies — none.** The judge scores this dimension on its reading alone; `esp_idf.py check` (E1–E5) and `sticky_check.py` are a floor its R13 reads, not a score.

**How to use it.** Find the level the work sits nearest, quote the evidence — a file and line, a boot log line, a measured value — and give 1 or 3 when it sits between two. The person's own examples, under From the person, outrank the ones written here.

## 4 — what good looks like

- The buzzer has one owner: `devices`' note player, a task of its own, plays the six sounds on the LEDC buzzer; a widget sounds its end through `PlayCue(Cue::kAtEnd)`, which `app_shell` wires to `devices::Play`, so no widget reaches the buzzer; leaving silences the buzzer at its start and again before sleep or power-off (ad26284; APP_ARCHITECTURE §1).
- The status line's success and error sounds cross `lvgl_display`, since the router cannot reach `devices`: the router asks `PlayCue`, and `app_shell`'s cue player maps `kSuccess` and `kError` to `devices::Play` (154907d; APP_ARCHITECTURE §7 → The status line).

## 2 — acceptable, with a clear gap

- One owner on every path but the way out: a sound up to 600 ms long can still be playing when the board leaves, and the buzzer pad held by deep sleep under an LEDC output may latch high (judgements.jsonl 2026-11-22, doc).

## 0 — what fails it

- The shared bus left held: `epaper`'s `Bus::Stream` set queued after a failed `spi_device_queue_trans`, so its last wait blocked forever with the shared bus and the engine held (judgements.jsonl 2026-11-19, none).
- An SD code path that frees the whole SPI bus the panel shares, after which the panel stops answering (STICKY_HARDWARE_SPECS §8.1); or a feature attaching its own ISR to GPIO7 beside the IMU's owner, so one of the two interrupts is lost (STICKY_HARDWARE_SPECS §1.3; written — no case yet).
