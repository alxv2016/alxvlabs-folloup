#!/usr/bin/env python3
"""Speaks a phrase at the Sticky with macOS text to speech while its microphone records, then fetches the clip.

    speak_record.py [--port PORT] [--phrase "..."] [--ms 5000] [--play] [--out DIR]

The walk of slice 3's microphone (FOLLOUP_UI_PORT §19). The phrase is rendered first with `say` and converted to 16 kHz
mono with `afconvert`. Then the board is sent `mic record <ms>`. On its `mic: recording` line the Mac waits --lead-ms
and plays the phrase through its speaker with `afplay`, so the clip opens on the room and then holds the speech.
`mic dump` brings the clip back as base64 lines between `@mic begin` and `@mic end <crc32>`. The CRC is checked, and
the clip is written as a WAV next to the rendered phrase in --out. Each run's lines carry its id, `#<seq>`, so a line
of an earlier run still in the port's buffer is never read as this run's; a dump of another run's clip is refused,
and a garbled one is asked for again. `--selftest` checks all of that, and the judge, against a scripted board.

The check compares the two. The 20 ms envelopes of the clip and the phrase are lined up by cross-correlation.
- The speech must stand --min-ratio above the room: the clip's RMS while the phrase plays, over its RMS before it.
- The clip's envelope must follow the phrase's: their correlation, at that lag, at least --min-corr.
Prints the numbers and PASS or FAIL, and writes them to summary.json. --play plays the clip back on the Mac.
The Mac's output volume sets the level the board hears: keep it the same from one walk to the next, and the speaker
within a hand's width of the board's microphone, on its bottom edge (STICKY_HARDWARE_SPECS §9).

Needs pyserial (ESP-IDF's Python has it) and macOS's say, afconvert and afplay. Exit 0 PASS, 1 FAIL, 2 no clip.
"""

import argparse
import array
import base64
import json
import math
import os
import random
import subprocess
import sys
import time
import wave
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from boardport import add_arguments, bridge_released, find_port, open_port  # noqa: E402

RATE = 16000
FRAME = RATE // 50  # 20 ms
DEFAULT_PHRASE = "Remember to call the dentist on Thursday at three."


def render_phrase(phrase, voice, out_dir):
    """The phrase as a 16 kHz mono 16-bit WAV, by `say` then `afconvert`."""
    aiff = os.path.join(out_dir, "phrase.aiff")
    wav = os.path.join(out_dir, "phrase.wav")
    say = ["say", "-o", aiff]
    if voice:
        say += ["-v", voice]
    subprocess.run(say + [phrase], check=True)
    subprocess.run(["afconvert", "-f", "WAVE", "-d", "LEI16@%d" % RATE, "-c", "1", aiff, wav], check=True)
    return wav


def read_wav(path):
    with wave.open(path, "rb") as w:
        if w.getsampwidth() != 2 or w.getnchannels() != 1:
            raise SystemExit("%s: not 16-bit mono" % path)
        samples = array.array("h")
        samples.frombytes(w.readframes(w.getnframes()))
    if sys.byteorder != "little":
        samples.byteswap()
    return samples


def write_wav(path, samples):
    data = array.array("h", samples)
    if sys.byteorder != "little":
        data.byteswap()
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(data.tobytes())


def lines(s, deadline):
    """The board's lines, each stripped; None once past the deadline."""
    while time.time() < deadline:
        line = s.readline().decode(errors="replace").rstrip()
        if line:
            yield line
    yield None


def run_id(line):
    """The `#<seq>` a mic line ends on, or carries before its colon: `mic: ready #4`, `mic: failed #4: …`."""
    for word in line.replace(":", " ").split():
        if word.startswith("#") and word[1:].isdigit():
            return int(word[1:])
    return None


def record(s, ms, on_recording):
    """Sends `mic record` and reads this run's lines: its `mic: recording #<seq>` calls `on_recording()`, which
    starts the phrase and returns something to `wait()` on, and only `mic: ready #<seq>` ends it. A ready of an
    earlier run, still in the port's buffer, ends nothing (FOLLOUP_UI_PORT §19, the microphone's bench words).
    Returns the run's id and its lines."""
    s.reset_input_buffer()
    s.write(("mic record %d\n" % ms).encode())
    s.flush()
    seq, player, report = None, None, []
    for line in lines(s, time.time() + ms / 1000 + 15):
        if line is None:
            raise SystemExit("no `mic: ready` from the board: %s" % (report[-3:] or "no answer"))
        if line.startswith("mic: busy"):
            raise SystemExit("the board is busy: %s" % line)
        if not line.startswith("mic:"):
            print(line[:220])
            continue
        if seq is None:
            if line.startswith("mic: failed"):
                raise SystemExit("the capture failed before it began: %s" % line)
            if line.startswith("mic: recording"):
                seq = run_id(line)
                if seq is None:
                    raise SystemExit("`mic: recording` carries no run id: %s" % line)
                report.append(line)
                print(line[:220])
                player = on_recording()
            continue  # an earlier run's line
        if run_id(line) != seq:
            continue
        report.append(line)
        print(line[:220])
        if line.startswith("mic: ready"):
            break
    if player is not None:
        player.wait()
    if any(l.startswith("mic: failed") for l in report):
        raise SystemExit("the capture failed: %s" % [l for l in report if l.startswith("mic: failed")][0])
    return seq, report


class Garbled(Exception):
    """A dump whose CRC or length did not match: another task's log line landed inside one of its lines."""


def dump_checked(s, seq, timeout_s, tries=3):
    """The clip, asked again when a log line garbled the dump."""
    for attempt in range(1, tries + 1):
        try:
            return dump(s, seq, timeout_s)
        except Garbled as e:
            print("dump %d of %d garbled (%s); asking again" % (attempt, tries, e))
    raise SystemExit("every dump was garbled")


def dump(s, seq, timeout_s):
    """The clip `mic dump` sends, its run id and CRC checked: a clip of another run is no answer."""
    s.reset_input_buffer()
    s.write(b"mic dump\n")
    s.flush()
    count, chunks = None, []
    for line in lines(s, time.time() + timeout_s):
        if line is None:
            raise SystemExit("the dump never ended (%d lines read)" % len(chunks))
        if line.startswith("mic: nothing recorded"):
            raise SystemExit("the board holds no clip")
        if line.startswith("@mic begin"):
            if run_id(line) is None:
                raise Garbled("a begin line with no run id: %s" % line)
            if run_id(line) != seq:
                raise SystemExit("the board holds run %s's clip, not run %d's: %s" % (run_id(line), seq, line))
            count = int(line.split()[2])
        elif line.startswith("@mic end"):
            try:
                raw = base64.b64decode("".join(chunks), validate=True)
                want = int(line.split()[2], 16)
            except (ValueError, IndexError) as e:
                raise Garbled(str(e))
            got = zlib.crc32(raw) & 0xFFFFFFFF
            if got != want:
                raise Garbled("CRC %08x, the board's %08x" % (got, want))
            if len(raw) % 2:
                raise Garbled("an odd byte count")
            samples = array.array("h")
            samples.frombytes(raw)
            if sys.byteorder != "little":
                samples.byteswap()
            if count is not None and len(samples) != count:
                raise Garbled("%d samples, the board said %d" % (len(samples), count))
            return samples
        elif line.startswith("@mic ") and count is not None:
            chunks.append(line[5:])
        elif not line.startswith("@mic"):
            print(line[:220])
    raise SystemExit("no clip")


def envelope(samples):
    """The RMS of each 20 ms frame about its own mean: the capture holds an offset near 1900 that drifts by hundreds
    over a clip (FOLLOUP_UI_PORT §19, the microphone), which one mean for the whole clip would count as sound."""
    out = []
    for i in range(0, len(samples) - FRAME + 1, FRAME):
        frame = samples[i:i + FRAME]
        mean = sum(frame) / FRAME
        out.append(math.sqrt(sum((x - mean) ** 2 for x in frame) / FRAME))
    return out


def best_lag(clip_env, phrase_env, lo, hi):
    """The lag, in frames, at which the phrase's envelope best follows the clip's, and that correlation."""
    def corr(lag):
        pairs = [(clip_env[lag + i], p) for i, p in enumerate(phrase_env) if 0 <= lag + i < len(clip_env)]
        if len(pairs) < len(phrase_env) // 2:
            return -1.0
        xs, ys = [a for a, _ in pairs], [b for _, b in pairs]
        mx, my = sum(xs) / len(xs), sum(ys) / len(ys)
        sxy = sum((x - mx) * (y - my) for x, y in pairs)
        sxx = sum((x - mx) ** 2 for x in xs)
        syy = sum((y - my) ** 2 for y in ys)
        return sxy / math.sqrt(sxx * syy) if sxx > 0 and syy > 0 else -1.0
    return max(((lag, corr(lag)) for lag in range(lo, hi + 1)), key=lambda t: t[1])


def judge(clip, phrase, lead_ms, min_ratio, min_corr):
    clip_env, phrase_env = envelope(clip), envelope(phrase)
    # The phrase's own silence at its ends says nothing about the board: trim it to where it speaks.
    floor = max(phrase_env) * 0.05 if phrase_env else 0
    voiced = [i for i, v in enumerate(phrase_env) if v > floor]
    if not voiced:
        raise SystemExit("the rendered phrase is silent")
    phrase_env = phrase_env[voiced[0]:voiced[-1] + 1]
    lead = lead_ms // 20
    lag, corr = best_lag(clip_env, phrase_env, max(0, lead - 10), lead + 50)  # afplay starts 0.2 to 1 s late
    quiet = clip_env[2:max(3, min(lead, lag) - 2)]  # the room, before the phrase, past the first frames
    speech = clip_env[lag:lag + len(phrase_env)]
    rms = lambda env: math.sqrt(sum(v * v for v in env) / len(env)) if env else 0.0  # noqa: E731
    room, voice = rms(quiet), rms(speech)
    ratio = voice / room if room > 0 else float("inf")
    return {
        "lag_ms": lag * 20, "corr": round(corr, 3),
        "room_rms": round(room, 1), "speech_rms": round(voice, 1),
        "ratio": round(ratio, 2), "ratio_db": round(20 * math.log10(ratio), 1) if 0 < ratio < float("inf") else None,
        "peak": max((abs(x) for x in clip), default=0),
        "pass": ratio >= min_ratio and corr >= min_corr,
    }


class FakePort:
    """A board that answers from a script: each write takes the next list of lines to read."""

    def __init__(self, answers):
        self.answers, self.pending, self.sent = list(answers), [], []

    def reset_input_buffer(self):
        pass  # a stale line in `answers` stands for one that arrived after the reset

    def write(self, data):
        self.sent.append(data.decode().strip())
        self.pending += self.answers.pop(0) if self.answers else []

    def flush(self):
        pass

    def readline(self):
        return (self.pending.pop(0) + "\n").encode() if self.pending else b""


class Player:
    def __init__(self):
        self.started = 0

    def __call__(self):
        self.started += 1
        return self

    def wait(self):
        pass


def dump_lines(samples, seq, garble=False):
    raw = array.array("h", samples)
    if sys.byteorder != "little":
        raw.byteswap()
    raw = raw.tobytes()
    text = base64.b64encode(raw).decode()
    out = ["@mic begin %d 16000 #%d" % (len(samples), seq)]
    out += ["@mic " + text[i:i + 76] for i in range(0, len(text), 76)]
    if garble:  # another task's log line lands inside a dump line
        out[2] = out[2][:30] + "I (5) eink: clean-up" + out[2][30:]
    return out + ["@mic end %08x" % (zlib.crc32(raw) & 0xFFFFFFFF)]


def selftest():
    """The protocol and the judge against a scripted board: stale lines, a garbled dump, another run's clip, and
    speech, silence and a faint phrase. Exit 0 when every case holds."""
    checks = []

    def check(name, ok):
        checks.append((name, bool(ok)))
        print("%s  %s" % ("ok  " if ok else "FAIL", name))

    def exits(fn):
        try:
            fn()
        except SystemExit:
            return True
        return False

    play = Player()
    old = ["mic: ready #3", "mic: recorded #3 16000 samples in 1000 ms, level 4%, peak 9", "mic: ready #3"]
    run4 = ["mic: recording #4", "I (1) eink_display: clean-up refresh: 657 ms",
            "mic: recorded #4 80000 samples in 5000 ms, level 5%, peak 6465",
            "mic: stack 1200 bytes never used #4", "mic: ready #4"]
    port = FakePort([old[:1] + run4[:1] + old[1:] + run4[1:]])
    seq, report = record(port, 5000, play)
    check("a stale ready ends nothing; run 4's ends run 4", seq == 4 and report[-1] == "mic: ready #4")
    check("the phrase starts once, on run 4's recording", play.started == 1)
    check("the record word goes out", port.sent == ["mic record 5000"])
    check("a busy board stops the walk", exits(lambda: record(FakePort([["mic: busy: a listener holds it"]]), 500,
                                                              Player())))
    check("a capture refused before it began stops the walk", exits(lambda: record(FakePort([[
        "mic: failed #5: record needs 500 to 10000 ms", "mic: ready #5"]]), 500, Player())))
    check("a failed capture stops the walk", exits(lambda: record(FakePort([["mic: recording #2",
                                                                              "mic: failed #2: ESP_ERR_TIMEOUT",
                                                                              "mic: ready #2"]]), 500, Player())))
    clip = [int(1000 * math.sin(i / 7)) for i in range(4000)]
    got = dump_checked(FakePort([dump_lines(clip, 4, garble=True), dump_lines(clip, 4)]), 4, 5)
    check("a garbled dump is asked again, and the second is whole", list(got) == clip)
    check("another run's clip is refused", exits(lambda: dump(FakePort([dump_lines(clip, 3)]), 4, 5)))

    random.seed(1)
    phrase = [int(8000 * math.sin(i / 3) * (1 if (i // 1600) % 2 == 0 else 0.1)) for i in range(16000 * 2)]
    phrase = [0] * 3200 + phrase + [0] * 3200

    def board_clip(gain):
        n = RATE * 5
        out = [int(random.gauss(0, 50) + 1900 - 500 * i / n) for i in range(n)]
        for i, x in enumerate(phrase):
            if 20800 + i < n:
                out[20800 + i] += int(x * gain)
        return out
    check("speech over a drifting offset passes", judge(board_clip(0.1), phrase, 1000, 4.0, 0.5)["pass"])
    check("silence fails", not judge(board_clip(0.0), phrase, 1000, 4.0, 0.5)["pass"])
    check("a faint phrase fails", not judge(board_clip(0.005), phrase, 1000, 4.0, 0.5)["pass"])
    failed = [n for n, ok in checks if not ok]
    print("selftest: %d of %d hold" % (len(checks) - len(failed), len(checks)))
    return 1 if failed else 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    add_arguments(ap)
    ap.add_argument("--phrase", default=DEFAULT_PHRASE, help="what the Mac says")
    ap.add_argument("--voice", help="a `say -v` voice (default: the system's)")
    ap.add_argument("--ms", type=int, default=5000, help="the clip's length, 500 to 10000 ms")
    ap.add_argument("--lead-ms", type=int, default=1000, help="room before the phrase, after `mic: recording`")
    ap.add_argument("--volume", type=float, default=1.0, help="afplay's volume, 0 to 1 of the Mac's own")
    ap.add_argument("--min-ratio", type=float, default=4.0, help="speech over room, RMS (4 is 12 dB)")
    ap.add_argument("--min-corr", type=float, default=0.5, help="the envelopes' correlation")
    ap.add_argument("--out", default="build/bench/mic", help="where the WAVs and summary.json go")
    ap.add_argument("--play", action="store_true", help="play the clip back on the Mac")
    ap.add_argument("--selftest", action="store_true", help="check the protocol and the judge offline, with no board")
    args = ap.parse_args()
    if args.selftest:
        return selftest()
    if not 500 <= args.ms <= 10000:
        raise SystemExit("--ms: 500 to 10000")
    os.makedirs(args.out, exist_ok=True)
    phrase_wav = render_phrase(args.phrase, args.voice, args.out)
    phrase = read_wav(phrase_wav)
    if args.lead_ms + len(phrase) * 1000 // RATE + 500 > args.ms:
        print("note: the phrase (%d ms) and the lead may not fit in %d ms" % (len(phrase) * 1000 // RATE, args.ms))
    port = find_port(args.port)
    # 32 bytes a millisecond, as base64 in "@mic " lines of 76, 10 bits a byte at 115200 baud: about 4 s a second of
    # clip (16.2 s for 4 s measured on a V1.0), with half again for room.
    dump_s = args.ms * 32 * 4 / 3 * 82 / 76 * 10 / 115200 * 1.5 + 10
    with bridge_released(min(600, args.ms / 1000 + 3 * dump_s + 30)):
        s = open_port(port, wait_s=3.0, timeout=0.2)
        try:
            time.sleep(0.3)
            def speak():
                time.sleep(args.lead_ms / 1000)
                return subprocess.Popen(["afplay", "-v", str(args.volume), phrase_wav])
            seq, report = record(s, args.ms, speak)
            clip = dump_checked(s, seq, dump_s)
        finally:
            s.close()
    if not clip:
        print("FAIL: the clip is empty")
        return 2
    clip_wav = os.path.join(args.out, "clip.wav")
    write_wav(clip_wav, clip)
    result = judge(clip, phrase, args.lead_ms, args.min_ratio, args.min_corr)
    result.update({"phrase": args.phrase, "ms": args.ms, "samples": len(clip), "clip": clip_wav,
                   "phrase_wav": phrase_wav, "board": [l for l in report if l.startswith("mic:")]})
    with open(os.path.join(args.out, "summary.json"), "w") as f:
        json.dump(result, f, indent=2)
    print("clip %s: %d samples; speech %.1f over room %.1f = %.2fx (%s dB), envelope corr %.3f at %d ms, peak %d" % (
        clip_wav, len(clip), result["speech_rms"], result["room_rms"], result["ratio"], result["ratio_db"],
        result["corr"], result["lag_ms"], result["peak"]))
    print("PASS" if result["pass"] else "FAIL (min ratio %.1f, min corr %.2f)" % (args.min_ratio, args.min_corr))
    if args.play:
        subprocess.run(["afplay", clip_wav], check=False)
    return 0 if result["pass"] else 1


if __name__ == "__main__":
    sys.exit(main())
