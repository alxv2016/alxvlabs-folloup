# Rubric — sticky-hardware

How the [sticky-hardware](../agents/sticky-hardware.md) agent scores a change in review mode — the reTerminal Sticky's
bring-up (`components/board`), its pins (`components/board_config`), the display drivers (`components/epaper`,
`ssd1677`, `ssd2677`), the devices (`components/devices`), the spec or `sdkconfig.defaults`: the verdict, the evidence
each result needs, and the items. R-items are its review steps (R1 = step 1), each resting on the
[`sticky-hardware`](../skills/sticky-hardware/SKILL.md) skill, [STICKY_HARDWARE_SPECS](../../docs/STICKY_HARDWARE_SPECS.md)
or [STICKY_EPAPER_WAVEFORMS](../../docs/STICKY_EPAPER_WAVEFORMS.md) § it cites. L-items were learned from what the
person or a Sticky showed, recorded with `verify.py finding --route rubric --judge sticky-hardware`
([harness](../skills/harness/SKILL.md#recording-what-was-learned) → Recording what was learned). A new item goes here,
not in the agent; a check `sticky_check.py` can make goes into the script with a self-test case.

## Verdict

- **blocking** — any breach of the skill's Never list or STICKY_EPAPER_WAVEFORMS §2, whatever else passes; or an item
  fails against the spec, the controller's datasheet, Seeed's sequence or a skill rule it cites.
- **pass** — every item passes, is n/a or unsure; should-fix findings and notes do not block.

A decision in `verify.py status` is the person's word for this task: the judge notes it and never blocks on it.

## Evidence

- **fail** — the file and line, the line quoted, and the rule: the skill's Never or Do n, the spec's §, the waveform
  doc's §, or the datasheet's command and revision.
- **pass** — what was read or run: the spec sections, the commands and registers checked, `sticky_check.py`'s counts.
- **unsure** — what could not be settled, and what would: a walk on a V1.0 or a V2.0, the glass seen by the person, the
  schematic, Seeed.
- **n/a** — why the item does not touch this change.

A result without evidence counts as unsure.

## Items

| Item | Looks for | Review step |
| --- | --- | --- |
| R1 | The board's script checks at their baseline of 0: `sticky_check.py` (pins, code, otp) and its `--test`; a hit fails until it is read and found sanctioned (the skill's Checks) | 1 |
| R2 | Nothing on the Never list: a GPIO number outside `board_config.h`; a build per revision or the controller chosen at compile time; `spi_bus_free()` or a second `spi_bus_initialize()`; a windowed image refresh on the SSD1677; an OTP-programming command, a gate, source or VCOM voltage, or an SSD2677 command off its allow-list (`0x92` only in a bench build); the BQ27220's data memory written; a pull on, or a drive of, GPIO0, GPIO3, GPIO45 or GPIO46 before boot completes; native USB or external JTAG planned; power-off, an RTC wake or a V2.0 behaviour claimed from reading code; an eFuse or one-time memory burnt, by a command or a setting (the skill's Never; STICKY_HARDWARE_SPECS §1; STICKY_EPAPER_WAVEFORMS §2) | 2 |
| R3 | Every board fact from the spec: each pin, address, level, delay and timing the diff writes found in STICKY_HARDWARE_SPECS and taken through `board_config.h`; a new fact written into the spec first, in the same change (the skill's Do 1; STICKY_HARDWARE_SPECS §3, §4) | 3 |
| R4 | Each controller and part as its sources say: the SSD2677 sent only what its datasheet documents, Seeed's driver sends or the person's exception names (`0x20`, `0x92`); Seeed's sequences kept command for command; BUSY's polarity, the reset pulse and the busy timeout from the detected controller; the panel read at 2 MHz and written at 20 MHz; the BQ27220's current and capacity divided by 10 when `DesignCapacity` reads 7500; the GT911's reset with the INT sync pulse (the skill's Do 2, 3, 11, 12; STICKY_HARDWARE_SPECS §1.2, §4.5; STICKY_EPAPER_WAVEFORMS §2) | 4 |
| R5 | Bring-up and sharing: the order of STICKY_HARDWARE_SPECS §7, the latch first; `SPI2_HOST` once with every unused data pin `-1`, the shared bus lock held for a whole transaction, the card mounted before the panel; the sensor I2C bus after boot; one owner of GPIO7; the PCF8563's alarm and timer cleared before the latch is let go; the latch driven high through light sleep, outputs held through deep sleep; the GT911 reset again after light sleep; the touch pins low while `TP_3V3` is off; the SSD1677's whole frame on every image refresh and a full refresh after 20 partials (the skill's Do 4–15; STICKY_HARDWARE_SPECS §1, §5.2, §5.3, §6, §7) | 5 |
| R6 | Failure paths: a device absent, a read that fails — the controller's ID read an error, never a fallback — a bus or a BUSY wait that hangs; each answered without a spin, without stalling LVGL's task, never retried in a loop and never reported as landed; the traps of STICKY_HARDWARE_SPECS §8 and STICKY_EPAPER_WAVEFORMS §6 read for each part the diff touches (the skill's Traps) | 6 |
| R7 | Every figure tagged by how it is known — `[SCH]`, `[DOC]`, `[SRC]`, `[TEAM]`, `[DS]`, `[FW]`, `[MEAS]`, `[SEEN]`, `[D]`, `[?]`, and the waveform doc's `[INK]` and `[OSS]` — and no tag stretched past what was seen: a frame from `screenshot.py` is not the ink, a boot that ran is `[FW]` and not `[SEEN]`, one board is not both (the docs' tag legends; STICKY_EPAPER_WAVEFORMS §6.2) | 7 |
| R8 | The spec and the config kept true: a suspected fault an open item in STICKY_HARDWARE_SPECS §10 or STICKY_EPAPER_WAVEFORMS §7, never a fact; a closed item's outcome written into its owning section and the row deleted; a `sdkconfig.defaults` change with its line and reason in the doc that owns the setting and its component in the build; a display, sleep or power change named for a V1.0 and a V2.0 under "For the unit" (the skill's Do 16, 17; STICKY_HARDWARE_SPECS §2, §10; GUIDELINES §4.3) | 8 |

## Learned

| Item | Since | From the person | Looks for |
| --- | --- | --- | --- |
| L1 | 2026-12-21 | The code and UX reviewers, before the glass: card detect's poll passed this review, but a card put back after a pull was never mounted again | A detect line (card, USB, a key) polled for its edges: the last level stored on every reading, never inside a short-circuit that skips it, and the out-then-in sequence traced to a mount |

## Quality

The sticky-hardware agent scores its dimensions as [HARNESS §12](../HARNESS.md#12-quality-taste-and-weights) says; its
anchors are in `.agents/evals/anchors/sticky-hardware/`. Its measured proxy is `check_proxies.py`: `sticky_check.py`'s
count, against its baseline of 0, caps `fit` wherever it stands over — an audit's reach, since `verify.py run` gates the
change on the same check. Its other dimensions are scored on its reading. What a Sticky does outranks a reading, and
what the person saw on the glass outranks a frame. The bar is `QUALITY_BAR` (75) in `.agents/project.py`, which
`verify.py finish` holds every judge to.

| Dimension | What it scores | Anchors: a 0, 2 and 4 |
| --- | --- | --- |
| `safety` | Nothing that can damage a Sticky, its panel's OTP or its boot: the Never list and the waveform doc's rules (R2) | [safety.md](../evals/anchors/sticky-hardware/safety.md) |
| `spec` | Every board fact from the spec, every command from the datasheet, Seeed's sequence or the person's exception (R3, R4) | [spec.md](../evals/anchors/sticky-hardware/spec.md) |
| `bring-up` | Order, the shared bus, the latch, sleep and wake, and every failure path answered (R5, R6) | [bring-up.md](../evals/anchors/sticky-hardware/bring-up.md) |
| `evidence` | Every figure tagged by how it is known, and no tag stretched (R7) | [evidence.md](../evals/anchors/sticky-hardware/evidence.md) |
| `fit` | The script checks at their baseline; the spec, the waveform doc and the open items in step (R1, R8) | [fit.md](../evals/anchors/sticky-hardware/fit.md) |

The report adds this block after its findings; `verify.py review sticky-hardware <verdict> --score dim=n,… --note
"dim: why; …"` records it and computes the score.

```text
## Score — quality <n>/100 (bar <bar>)
| Dimension | Weight | Score | Evidence |
| --- | --- | --- | --- |
| safety … fit | <weight> | 0–4 / na (capped: <metric>) | <the line quoted, a count; the anchor held against> |

To raise: <dimension> — <what would lift it>   (below the bar only)
```

## Taste

The sticky-hardware agent reads every row below before it scores;
[HARNESS §12.3](../HARNESS.md#123-the-persons-taste) says how a row is recorded and promoted.

| Item | Since | From the person | Dimension | Anchor |
| --- | --- | --- | --- | --- |
