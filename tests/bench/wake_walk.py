#!/usr/bin/env python3
"""Stress-walks the wake word on the Sticky with macOS text to speech: how often "Hey Sticky" is heard, and what sets it
off with nobody saying it.

    wake_walk.py [--port PORT] [--runs abcde] [--seconds 100] [--phrases 20] [--selftest]

Ported from Byte 90's `bench.py walk wake-abcd` (FOLLOUP_UI_PORT §20). Each run is one bench trial of the detector,
`wake listen <s> [measure]` (components/folloup/wake_bench.cpp), which holds the Sticky's own listener, logs each
second's peak window mean and each detection, and ends on `wake: done`. Around it this Mac plays:

- A, a loud room: two of this Mac's voices talking over each other, everyday lines with nothing near the phrase;
- B, the Sticky's own sounds, one `sound <id>` every 1.5 s through its buzzer, this Mac silent;
- C, both at once;
- D, the phrase --phrases times, in turn by every voice at varied rates, 4 s apart. D's trial measures — nothing is
  heard — so each phrase's best window mean says which cutoffs would hear it.
- E, hands-free, not a trial: the Sticky's own listener, as LVGL's poll runs it on Home. --phrases times, a voice D
  heard surely says the phrase, and the log must show `hands-free starts`, then `hands-free ends: <why>` for the case —
  a sentence then quiet ends on "pause", quiet alone on "no speech" after 4 s, a `key up` 1.5 s in on "press".
  `route home` then closes the "Save recording as" sheet unanswered, so the clip is thrown away and nothing is written
  to the card. Each recording's start logs how long the listener took to let the microphone go, and E reports the
  mean, the worst and any past the cap. It fails when the listener never ran or no phrase began a recording.

It reports, for each cutoff in CUTOFFS, the false wakes of A, B and C (runs of seconds whose peak mean reached it) and
how many of D's phrases it would hear; each detection's window, and what listening cost: the inference's mean and
worst time, the share of core 1, the arena, the listener's stack and read errors. It fails only when a run could not be
measured — the trial not started or not done, a microphone that heard no room, no phrase heard at the lowest cutoff:
the counts are for the person to weigh.

This Mac's output volume is the person's: the walk never changes it, and prints nothing that does. Keep it the same from
one walk to the next, with the speaker within a hand's width of the Sticky's microphone, on its bottom edge
(STICKY_HARDWARE_SPECS §9). `--selftest` checks the parsing and the counting without a board.

Needs pyserial (ESP-IDF's Python has it) and macOS's say. Exit 0 measured, 1 a run not measured, 2 no board.
"""

import argparse
import os
import random
import re
import subprocess
import sys
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from boardport import add_arguments, bridge_released, find_port, open_port  # noqa: E402

# The cutoffs weighed: the manifest's 0.90 (components/wake_word/model/hey_sticky.json) and stricter ones.
CUTOFFS = (0.85, 0.90, 0.92, 0.95, 0.97)

# A room's talk for A: everyday lines with nothing near the phrase — no "hey", "sticky", "stick" or "tricky".
ROOM_LINES = (
    "Did you see the game last night? I could not believe that last quarter.",
    "Honestly I think we should just order pizza again, nobody wants to cook.",
    "Can you pass me the charger? My phone is almost dead.",
    "The meeting moved to Thursday, so we have a little more time on the slides.",
    "I told him the same thing three times and he still parked in my spot.",
    "Wait, what time does the movie start? I thought it was at seven thirty.",
    "My sister is flying in on Friday, can somebody pick her up from the airport?",
    "That song has been stuck in my head all week and I do not even like it.",
    "Okay okay, but hear me out, what if we went camping instead of the beach?",
    "We need milk, eggs, coffee, and those little crackers the kids like.",
    "Listen to this, the landlord finally fixed the heater.",
    "I am so tired, the baby was up four times last night.",
    "No way, you are kidding me, she actually quit her job?",
    "Turn it up, turn it up, this is the best part of the song!",
    "Can you believe how expensive gas is right now? It is ridiculous.",
    "Who left the back door open? The cat almost got out again.",
    "I think the dentist appointment is next Tuesday at a quarter past two.",
    "How was school today? Did you finish your project?",
    "Let me check my calendar, I might be busy that whole weekend.",
    "Do you remember the name of that restaurant with the really good noodles?",
)
# This Mac's English voices, the ones installed used: two talking at once for A, taking turns for D.
# Natural voices only: the old novelty ones (Fred, Ralph, Kathy, Albert…) are synthesis no person sounds like.
VOICES = ("Samantha", "Daniel (English (UK))", "Karen", "Moira (English (Ireland))", "Rishi", "Tessa",
          "Reed (English (US))", "Flo (English (US))", "Eddy (English (US))", "Sandy (English (US))",
          "Shelley (English (US))", "Grandma (English (US))", "Grandpa (English (US))", "Rocko (English (US))",
          "Eddy (English (UK))", "Flo (English (UK))", "Reed (English (UK))", "Sandy (English (UK))",
          "Shelley (English (UK))", "Aman")
# One line of `say -v ?`: the name, which may hold spaces and brackets, then the locale, then "# Hello…".
VOICE_LINE = re.compile(r"^(.+?)\s+[a-z]{2,3}_[A-Z0-9]{2,3}\s+#")
# The Sticky's own sounds for B, one every 1.5 s, read from its `sound` word; none of them while D speaks.
SOUND_EVERY_S = 1.5
PHRASE = "Hey Sticky"

# E's phrase voices: the ones run D heard at 0.99 or more on a V1.0 (WAKE_WORD §11), so a miss in E is hands-free's,
# not the model's. Each case is (name, what follows the phrase, the end the log must give).
E_VOICES = ("Karen", "Moira (English (Ireland))", "Eddy (English (US))", "Shelley (English (UK))", "Reed (English (UK))")
E_CASES = (("pause", "speech", "pause"), ("no speech", "silence", "no speech"), ("press", "press", "press"))
HANDS_FREE_START = "hands-free starts"
HANDS_FREE_END = re.compile(r"hands-free ends: ([a-z ]+?)(?:, swing floor (\d+) loudest (\d+))?\s*$")
# A recording's start waits for the listener to let the microphone go (live_voice.cpp, FOLLOUP_UI_PORT §20): the wait,
# or the cap it went past.
RELEASED = re.compile(r"the wake word let the microphone go in about (\d+) ms")
KEPT = re.compile(r"the wake word kept the microphone past (\d+) ms")
LISTENING = re.compile(r"wake: phrase .*listening (\d)")

SEC = re.compile(r"wake: sec (\d+) (.*)")
HEARD = re.compile(r"wake: heard (.*)")
TOTALS = re.compile(r"wake: totals (.*)")


def pairs(text):
    """`key value key value …` as a dict, numbers as numbers and a window as a list of probabilities."""
    words = text.split()
    out = {}
    for key, value in zip(words[0::2], words[1::2]):
        if key == "window":
            out[key] = [int(v) / 1000.0 for v in value.split(",")] if value != "-" else []
        else:
            try:
                out[key] = float(value) if "." in value else int(value)
            except ValueError:
                out[key] = value
    return out


def episodes(peak_means, cutoff):
    """How many runs of consecutive seconds reached `cutoff`: one false wake each, as the trigger's refractory count
    and the recording it would start would make them."""
    count, inside = 0, False
    for m in peak_means:
        if m >= cutoff and not inside:
            count += 1
        inside = m >= cutoff
    return count


def phrase_hits(spoken, seconds, cutoff, tail_s=1.5):
    """Of the phrases `spoken` ((start, end) on the reader's clock), how many a cutoff hears: a second's line
    (at, peak_mean) logged after the phrase starts and up to `tail_s` after it ends, at or above the cutoff."""
    return sum(1 for start, end in spoken if any(start < at <= end + tail_s and m >= cutoff for at, m in seconds))


def best_means(spoken, seconds, tail_s=1.5):
    return [max([m for at, m in seconds if start < at <= end + tail_s] or [0.0]) for start, end in spoken]


class Board:
    """The Sticky's console, read on a thread of its own: every line kept with the time it came."""

    def __init__(self, s):
        self.s = s
        self.log = []
        self.lock = threading.Lock()
        self.stop = threading.Event()
        self.t0 = time.time()
        self.thread = threading.Thread(target=self._read, daemon=True)
        self.thread.start()

    def _read(self):
        while not self.stop.is_set():
            line = self.s.readline().decode(errors="replace").rstrip()
            if line:
                with self.lock:
                    self.log.append((time.time() - self.t0, line))

    def now(self):
        return time.time() - self.t0

    def mark(self):
        with self.lock:
            return len(self.log)

    def since(self, mark):
        with self.lock:
            return list(self.log[mark:])

    def send(self, word, wait_s=0.6):
        mark = self.mark()
        self.s.write((word + "\n").encode())
        self.s.flush()
        time.sleep(wait_s)
        return [text for _, text in self.since(mark)]

    def wait_for(self, mark, needle, timeout_s):
        end = time.time() + timeout_s
        while time.time() < end:
            if any(needle in text for _, text in self.since(mark)):
                return True
            time.sleep(0.05)
        return False

    def close(self):
        self.stop.set()
        self.thread.join(timeout=2)


class Voices:
    """This Mac's voices — `say` — on threads of their own, stopped together. The volume is never touched."""

    def __init__(self, voices):
        self.voices = voices
        self.procs, self.threads = [], []
        self.lock = threading.Lock()
        self.stop = threading.Event()

    def say(self, voice, text, rate=None):
        proc = subprocess.Popen(["say", "-v", voice] + (["-r", str(rate)] if rate else []) + [text])
        with self.lock:
            self.procs = [p for p in self.procs if p.poll() is None] + [proc]
        proc.wait()

    def _talk(self, voices, offset):
        rnd = random.Random(offset)
        i = offset
        while not self.stop.is_set():
            self.say(voices[i % len(voices)], ROOM_LINES[i % len(ROOM_LINES)], rate=rnd.randint(170, 230))
            i += 1
            self.stop.wait(rnd.uniform(0.0, 0.6))

    def room(self):
        """Two talkers at once, as a loud room is."""
        self.stop.clear()
        for n, voices in enumerate((self.voices[0::2], self.voices[1::2])):
            t = threading.Thread(target=self._talk, args=(voices, n * 7), daemon=True)
            t.start()
            self.threads.append(t)

    def quiet(self):
        self.stop.set()
        with self.lock:
            procs = list(self.procs)
        for proc in procs:
            if proc.poll() is None:
                proc.terminate()
        for t in self.threads:
            t.join(timeout=5)
        self.procs, self.threads = [], []


def installed_voices():
    out = subprocess.run(["say", "-v", "?"], capture_output=True, text=True, timeout=20).stdout
    names = {m.group(1) for m in (VOICE_LINE.match(line) for line in out.splitlines()) if m}
    found = [v for v in VOICES if v in names]
    if len(found) < 2:
        raise SystemExit("fewer than two of this Mac's English voices are installed: %s" % found)
    return found


def sound_ids(board):
    return [line.split()[1] for line in board.send("sound", 1.0) if line.startswith("sound ") and len(line.split()) > 2]


def trial(board, seconds, measure=False, during=None, sounds=None):
    """One `wake listen`: `during()` once it listens, a Sticky sound every SOUND_EVERY_S if `sounds`. The seconds'
    (at, peak_mean, mic), the detections, the totals, and whether it started and ended."""
    mark = board.mark()
    started = any("wake: started" in l for l in board.send("wake listen %d%s" % (seconds, " measure" if measure else "")))
    started = started and board.wait_for(mark, "wake: listening", 5)
    if started and during:
        during()
    end = time.time() + seconds + 15
    i = 0
    while started and time.time() < end and not board.wait_for(mark, "wake: done", 0.01):
        if sounds:
            board.send("sound %s" % sounds[i % len(sounds)], 0.0)
            i += 1
            time.sleep(SOUND_EVERY_S)
        else:
            time.sleep(0.25)
    seconds_seen, heard, totals = [], [], {}
    for at, text in board.since(mark):
        m = SEC.search(text)
        if m:
            p = pairs(m.group(2))
            seconds_seen.append((at, p.get("peak_mean", 0.0), p.get("mic", 0), p))
        m = HEARD.search(text)
        if m:
            heard.append(pairs(m.group(1)))
        m = TOTALS.search(text)
        if m:
            totals = pairs(m.group(1))
    done = any("wake: done" in text for _, text in board.since(mark))
    return seconds_seen, heard, totals, started, done


def report_run(name, seconds, heard):
    peaks = [s[1] for s in seconds]
    lines = ["%s: %d s, peak mean %.2f, %d heard at the model's cutoff" % (name, len(peaks), max(peaks or [0.0]),
                                                                          len(heard))]
    lines.append("  false wakes per cutoff: " + ", ".join("%.2f→%d" % (c, episodes(peaks, c)) for c in CUTOFFS))
    for h in heard:
        lines.append("  heard mean %.2f at %.1f s window %s mic %s%%" % (
            h.get("mean", 0.0), h.get("at_ms", 0) / 1000.0, ",".join("%.2f" % p for p in h.get("window", [])),
            h.get("mic", "?")))
    return lines


def report_cost(name, seconds, totals):
    busy = [s[3].get("busy_pct", 0.0) for s in seconds]
    return ["  %s cost: inference mean %s µs, worst %s µs, core 1 busy %.1f %% mean %.1f %% worst, arena %s of %s B, "
            "stack never used %s B, read errors %s" % (
                name, totals.get("infer_mean_us", "?"), totals.get("infer_worst_us", "?"),
                sum(busy) / len(busy) if busy else 0.0, max(busy or [0.0]), totals.get("arena_used", "?"),
                totals.get("arena", "?"), totals.get("stack_free", "?"), totals.get("read_errors", "?"))]


def listening(board, timeout_s=6.0):
    """Waits until the Sticky's own listener runs, as LVGL's poll asks it to on Home with nothing open."""
    end = time.time() + timeout_s
    while time.time() < end:
        for line in board.send("wake", 0.5):
            m = LISTENING.search(line)
            if m and m.group(1) == "1":
                return True
        time.sleep(0.5)
    return False


def hands_free(board, mac, voices, tries):
    """E: "Hey Sticky" begins a recording on its own, and the recording ends as each case says. A list of
    (case, voice, listening, started, end reason or None, seconds from start to end, the microphone's hand-over in ms
    or None, or -1 when it went past the cap)."""
    results = []
    phrase_voices = [v for v in E_VOICES if v in voices] or voices
    for n in range(tries):
        case, after, _ = E_CASES[n % len(E_CASES)]
        voice = phrase_voices[n % len(phrase_voices)]
        board.send("key up", 1.2)  # wakes a sleeping glass; on Home it moves the ring and nothing more
        board.send("route home", 1.0)
        ready = listening(board)
        mark = board.mark()
        mac.say(voice, PHRASE, rate=180)
        started = ready and board.wait_for(mark, HANDS_FREE_START, 3.0)
        t0 = board.now()
        began = time.time()
        if started and after == "speech":
            mac.say(voices[(n + 1) % len(voices)], ROOM_LINES[n % len(ROOM_LINES)], rate=190)
        elif started and after == "press":
            time.sleep(1.5)
            board.send("key up", 0.0)
        reason, took, swings = None, None, ""
        # The hands-free sheet saves the clip as a Note 5 s after it opens (FOLLOUP_UI_PORT §20). The cap's sheet opens at 10 s and logs
        # no end, so the wait stops 12 s from the start, and `route home` closes the sheet inside its 5 s.
        end = began + 12
        while started and reason is None and time.time() < end:
            for at, text in board.since(mark):
                m = HANDS_FREE_END.search(text)
                if m:
                    reason, took = m.group(1).strip(), at - t0
                    swings = ", swing floor %s loudest %s" % (m.group(2), m.group(3)) if m.group(2) else ""
                    break
            time.sleep(0.1)
        time.sleep(1.0)
        board.send("route home", 1.5)  # closes the sheet unanswered: the clip is thrown away, nothing is written
        released = hand_over([text for _, text in board.since(mark)])
        results.append((case, voice, ready, started, reason, took, released))
        print("  E %d %s, %s: listening %s, started %s, ended %s%s%s%s" % (
            n + 1, case, voice.split(" ")[0], ready, started, reason,
            " after %.1f s" % took if took is not None else "", swings,
            "" if released is None else ", microphone kept past the cap" if released < 0
            else ", microphone handed over in %d ms" % released), flush=True)
    return results


def hand_over(lines):
    """The microphone's hand-over in these lines: the wait in ms, -1 past the cap, None when none was logged."""
    for text in lines:
        if KEPT.search(text):
            return -1
        m = RELEASED.search(text)
        if m:
            return int(m.group(1))
    return None


def walk(board, runs, seconds, phrases):
    failures, report = [], []

    def check(name, ok, detail):
        print("  %s %s — %s" % ("PASS" if ok else "FAIL", name, detail), flush=True)
        if not ok:
            failures.append(name)

    state = board.send("wake", 1.0)
    if not any(l.startswith("wake: phrase ") for l in state):
        check("wake", False, "the `wake` word did not answer: %s" % state[:2])
        return failures
    voices = installed_voices()
    mac = Voices(voices)
    try:
        if "a" in runs:
            print("A: a loud room's talk, %d s" % seconds, flush=True)
            sec, heard, totals, ok_start, ok_done = trial(board, seconds, during=mac.room)
            mac.quiet()
            check("a_measured", ok_start and ok_done and len(sec) >= seconds - 2,
                  "started %s, done %s, %d seconds logged" % (ok_start, ok_done, len(sec)))
            levels = sorted(s[2] for s in sec)
            median = levels[len(levels) // 2] if levels else 0
            check("a_room_heard", median >= 1, "the microphone's median loudest block %s%% of full scale — under 1 the "
                                               "room never reached it (muted? too far?)" % median)
            report += report_run("A room", sec, heard) + report_cost("A", sec, totals)
        if "b" in runs:
            sounds = sound_ids(board)
            print("B: the Sticky's own sounds (%d), %d s" % (len(sounds), seconds), flush=True)
            sec, heard, totals, ok_start, ok_done = trial(board, seconds, sounds=sounds)
            check("b_measured", ok_start and ok_done and bool(sounds),
                  "started %s, done %s, %d sounds" % (ok_start, ok_done, len(sounds)))
            report += report_run("B sounds", sec, heard)
        if "c" in runs:
            sounds = sound_ids(board)
            print("C: the room and the Sticky's sounds, %d s" % seconds, flush=True)
            sec, heard, totals, ok_start, ok_done = trial(board, seconds, during=mac.room, sounds=sounds)
            mac.quiet()
            check("c_measured", ok_start and ok_done, "started %s, done %s" % (ok_start, ok_done))
            report += report_run("C both", sec, heard)
        if "d" in runs:
            spoken = []

            def say_phrases():
                def go():
                    rnd = random.Random(20261226)
                    time.sleep(2.0)
                    for n in range(phrases):
                        t0 = board.now()
                        mac.say(voices[n % len(voices)], PHRASE, rate=rnd.randint(140, 220))
                        spoken.append((t0, board.now()))
                        time.sleep(4.0)
                threading.Thread(target=go, daemon=True).start()

            print("D: \"%s\" %d times in %d voices" % (PHRASE, phrases, len(voices)), flush=True)
            sec, _, totals, ok_start, ok_done = trial(board, phrases * 6 + 6, measure=True, during=say_phrases)
            check("d_measured", ok_start and ok_done and len(spoken) == phrases,
                  "started %s, done %s, %d phrases" % (ok_start, ok_done, len(spoken)))
            got = [(at, m) for at, m, _, _ in sec]
            hits = {c: phrase_hits(spoken, got, c) for c in CUTOFFS}
            check("d_heard", hits[CUTOFFS[0]] > 0, "%d of %d at %.2f" % (hits[CUTOFFS[0]], phrases, CUTOFFS[0]))
            report.append("D phrase: %d said, heard per cutoff: %s" % (
                phrases, ", ".join("%.2f→%d/%d" % (c, hits[c], phrases) for c in CUTOFFS)))
            best = best_means(spoken, got)
            report.append("  each phrase's best window mean: " + " ".join(
                "%s %.2f" % (voices[n % len(voices)].split(" ")[0], b) for n, b in enumerate(best)))
            report += report_cost("D", sec, totals)
        if "e" in runs:
            board.send("wake free", 1.0)  # a trial above held the listener: hands-free's poll wants it back
            print("E: hands-free, %d tries" % phrases, flush=True)
            results = hands_free(board, mac, voices, phrases)
            ready = sum(1 for r in results if r[2])
            started = sum(1 for r in results if r[3])
            should = {c[0]: c[2] for c in E_CASES}
            right = sum(1 for case, _, _, s, reason, _, _ in results if s and reason == should[case])
            check("e_listening", ready == len(results), "the listener ran before %d of %d tries" % (ready, len(results)))
            check("e_started", started > 0, "%d of %d phrases began a recording" % (started, len(results)))
            report.append("E hands-free: %d tries, %d began a recording, %d ended as their case should" % (
                len(results), started, right))
            for c in E_CASES:
                rows = [r for r in results if r[0] == c[0] and r[3]]
                ends = ", ".join("%s %.1f s" % (r[4], r[5]) if r[4] else "none" for r in rows)
                report.append("  %s (should end on %s): %s" % (c[0], c[2], ends or "none began"))
            waits = [r[6] for r in results if r[6] is not None and r[6] >= 0]
            kept = sum(1 for r in results if r[6] is not None and r[6] < 0)
            report.append("  the microphone's hand-over: %d measured%s, %d kept past the cap" % (
                len(waits), ", mean %d ms, worst %d ms" % (sum(waits) // len(waits), max(waits)) if waits else "",
                kept))
    finally:
        mac.quiet()
        for word in ("wake stop", "wake free"):
            try:
                board.send(word, 1.0)
            except Exception as e:  # the port gone
                print("  note: putting back: %s" % e, flush=True)
    print("\n".join(["", "WAKE WALK"] + report), flush=True)
    return failures


def selftest():
    assert pairs("peak 0.42 peak_mean 0.31 inferences 33 mic 4") == {"peak": 0.42, "peak_mean": 0.31,
                                                                     "inferences": 33, "mic": 4}
    heard = pairs("mean 0.93 at_ms 1200 window 900,950,930 mic 7")
    assert heard["mean"] == 0.93 and heard["at_ms"] == 1200 and heard["window"] == [0.9, 0.95, 0.93]
    assert pairs("window 900,950")["window"] == [0.9, 0.95]
    assert pairs("window -")["window"] == []
    assert episodes([0.1, 0.95, 0.96, 0.2, 0.91], 0.9) == 2
    assert episodes([0.1, 0.95, 0.96, 0.2, 0.91], 0.95) == 1
    assert episodes([], 0.9) == 0
    secs = [(1.0, 0.2), (2.5, 0.93), (6.0, 0.5), (7.2, 0.97)]
    spoken = [(2.0, 2.4), (5.5, 5.9)]
    assert phrase_hits(spoken, secs, 0.90) == 2  # the second's 0.97 at 7.2 is inside 5.9 + 1.5
    assert phrase_hits(spoken, secs, 0.95) == 1
    assert best_means(spoken, secs) == [0.93, 0.97]
    assert VOICE_LINE.match("Eddy (English (US)) en_US    # Hello! My name is Eddy.").group(1) == "Eddy (English (US))"
    assert VOICE_LINE.match("Karen               en_AU    # Hello!").group(1) == "Karen"
    assert SEC.search("I (123) x: wake: sec 4 peak 0.1 peak_mean 0.0").group(1) == "4"
    m = HANDS_FREE_END.search("I (9) folloup_record: hands-free ends: no speech, swing floor 120 loudest 2400")
    assert m.groups() == ("no speech", "120", "2400")
    assert HANDS_FREE_END.search("I (9) folloup_record: hands-free ends: press").group(1) == "press"
    assert LISTENING.search('wake: phrase "Hey Sticky" listening 1 mic 1 trial 0').group(1) == "1"
    assert LISTENING.search('wake: listening "Hey Sticky" for 3 s') is None
    assert {c[2] for c in E_CASES} == {"pause", "no speech", "press"}
    assert hand_over(["I (5) folloup_voice: the wake word let the microphone go in about 35 ms"]) == 35
    assert hand_over(["W (5) folloup_voice: the wake word kept the microphone past 400 ms"]) == -1
    assert hand_over(["I (5) folloup_record: hands-free starts: the wake word was heard"]) is None
    print("wake_walk selftest: ok")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    add_arguments(parser)
    parser.add_argument("--runs", default="abcd", help="one or more of a, b, c, d, e (default abcd)")
    parser.add_argument("--seconds", type=int, default=100, help="A, B and C's length (default 100)")
    parser.add_argument("--phrases", type=int, default=20, help="D's phrases (default 20)")
    parser.add_argument("--selftest", action="store_true")
    args = parser.parse_args()
    if args.selftest:
        return selftest()
    runs = args.runs.lower()
    if not runs or set(runs) - set("abcde"):
        parser.error("--runs takes one or more of a, b, c, d, e: %r" % args.runs)
    port = find_port(args.port)
    budget = (args.seconds + 20) * len(set(runs) & set("abc")) + (args.phrases * 6 + 30 if "d" in runs else 0) + (
        args.phrases * 25 if "e" in runs else 0) + 60
    with bridge_released(budget):
        try:
            s = open_port(port, wait_s=3)
        except Exception as e:
            print("no board: %s" % e)
            return 2
        board = Board(s)
        try:
            failures = walk(board, runs, args.seconds, args.phrases)
        finally:
            board.close()
            s.close()
    print("WAKE WALK %s" % ("PASS — every run measured" if not failures else "FAIL — not measured: " + ", ".join(failures)))
    return 0 if not failures else 1


if __name__ == "__main__":
    sys.exit(main())
