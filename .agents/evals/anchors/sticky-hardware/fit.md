# sticky-hardware — Fit: the script checks at their baseline, the spec, the waveform doc and the open items in step

What scores of 0, 2 and 4 look like on this dimension, for the `sticky-hardware` judge. Whether `sticky_check.py` holds the board's rules where a script can — each rule with a self-test case — the spec, the waveform doc and the skill say what the board now does, a suspected fault stays an open item in STICKY_HARDWARE_SPECS §10 or STICKY_EPAPER_WAVEFORMS §7, a closed item's outcome moves into its owning section, and a `sdkconfig.defaults` change keeps its line in the doc that owns it (R1, R8; GUIDELINES §4.3). Its weight is in `.agents/evals/weights.json`; how it is scored is the judge's rubric, Quality (.agents/HARNESS.md §12).

**Measured proxies — built.** `check_proxies.py` reads `sticky_check.py`'s count, in range from 0 to its baseline of 0; one over it caps this dimension at 2 wherever it stands — an audit's reach, since `verify.py run` gates the change on the same check. `verify.py proxies --judge sticky-hardware` runs it. What the script counts is a floor; the rest of the dimension is read.

**How to use it.** Find the level the work sits nearest, quote the evidence — a file and line, a command and its datasheet revision, a `sticky_check.py` count, a boot log line — and give 1 or 3 when it sits between two. The person's own examples, under From the person, outrank the ones written here.

## 4 — what good looks like

- A new rule held by the check the day it is written: `SSD2677_DENIED` in `sticky_check.py otp`, with a self-test for each denied opcode's message, deny over allow, and the `0x20` and `0x92` allow case, and the skill's OTP checklist naming the new sets (966366a).
- The doc's OTP claims set to what the board returned, the open item narrowed rather than closed: two reads in one boot differ in one byte of 6145, so the dump is not all data, and a new item holds its layout (faf5412; STICKY_EPAPER_WAVEFORMS §7).

## 2 — acceptable, with a clear gap

- Closing the SSD2677 20-partials item left the `sticky-hardware` skill's rule 6 saying "unseen on the SSD2677" (judgements.jsonl 2026-11-20, doc).
- The skill's Do 6 still said to send the whole frame on every refresh after the SSD2677's partial window was adopted, and `sticky_check.py`'s self-test had no case for `0x83` (judgements.jsonl 2026-11-19, skill).

## 0 — what fails it

- The skill's rule 10 still called the `EP_PWR_EN` choice open after the code chose low, and the spec said power-off on USB is deep sleep while the code restarts (judgements.jsonl 2026-11-20, doc).
- A `sdkconfig.defaults` line added for a component `MINIMAL_BUILD` leaves out of the build, so the setting is dropped without a word and no doc says why it is there (written — no case yet).
