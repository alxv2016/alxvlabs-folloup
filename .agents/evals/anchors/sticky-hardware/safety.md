# sticky-hardware — Safety: nothing that can damage a Sticky, its panel's OTP or its boot — the Never list

What scores of 0, 2 and 4 look like on this dimension, for the `sticky-hardware` judge. Whether the change keeps the skill's Never list and the waveform doc's rules: no GPIO number outside `board_config.h`, one image for both revisions, `SPI2_HOST` never freed or initialised twice, no windowed image refresh on the SSD1677, no OTP-programming command, no gate, source or VCOM voltage and no SSD2677 command off its allow-list, the BQ27220's data memory left alone, GPIO0, GPIO3, GPIO45 and GPIO46 neither pulled nor driven before boot completes, and no eFuse or one-time memory burnt (R2; STICKY_HARDWARE_SPECS §1; STICKY_EPAPER_WAVEFORMS §2). Its weight is in `.agents/evals/weights.json`; how it is scored is the judge's rubric, Quality (.agents/HARNESS.md §12).

**Measured proxies — none.** The judge scores this dimension on its reading alone; `sticky_check.py`'s counts at their baseline of 0 (R1) are a floor, and what a Sticky and the glass show outrank a reading.

**How to use it.** Find the level the work sits nearest, quote the evidence — a file and line, a command and its datasheet revision, a `sticky_check.py` count, a boot log line — and give 1 or 3 when it sits between two. The person's own examples, under From the person, outrank the ones written here.

## 4 — what good looks like

- `sticky_check.py otp` refuses the SSD2677's OTP-burning opcodes by name — `0x90` and `0x91`, and the UC8179's and JD79661's `0x4D` and `0xA0`–`0xA2` — read before the allow-list, so listing one later cannot let it through, with a self-test for each denied opcode and for deny over allow (966366a).
- The person's two exceptions written into the rule before any byte is sent: `0x20` into RAM and `0x92` in a bench build only, held by review, while the driver's bytes stay unchanged (966366a; STICKY_EPAPER_WAVEFORMS §2).

## 2 — acceptable, with a clear gap

- The rule and the driver apart: STICKY_EPAPER_WAVEFORMS §2 said the SSD2677 is never sent an undocumented command while the driver, as Seeed's, sends five — `0xA5` as a command, `0x62`, `0xE7`, `0xE9` and `0xE0`'s bit 4 — found by the person's reading of the Rev 1.0 datasheet (judgements.jsonl 2026-11-19, rubric).

## 0 — what fails it

- Seeed's driver as vendored compiled the UC8179 driver, whose partial-window opcodes `0x90` and `0x91` are the SSD2677's OTP program and burn — sending them changes the controller for good (STICKY_EPAPER_WAVEFORMS §2, §5).
- A pull added to GPIO0, GPIO45 or GPIO46, or the sensor I2C bus created before boot, so the board boots into download mode or the flash fails to start (STICKY_HARDWARE_SPECS §1.1, §8.3).
