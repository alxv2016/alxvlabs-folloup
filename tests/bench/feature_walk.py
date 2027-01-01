#!/usr/bin/env python3
"""Walks FolloUp on the Sticky as a person would through a day, takes a frame of the glass at each stage for showing the
product, then fills the card with recordings to find where the lists, the card and the RAM give out.

    feature_walk.py [--port PORT] [--phases tour,stress] [--out docs/feature_walk] [--tour-from STEP]
                    [--max 300] [--minutes 150] [--every 10] [--shot-every 50] [--no-reset]
    feature_walk.py --phases cleanup,tour,stress   # the cleanup deletes every recording: only when named
    feature_walk.py --resume                       # the stress phase alone, from walk.json's clip count
    feature_walk.py --test

Every press goes through the console's own words, the real input path: `key up|down|ok [n]` (1.8 s apart, the first
press on a freshly built screen only rings the focused control), `key double` (lock and unlock), `route <id>` and
`route home`, `mic hold <ms>` (holds OK; Record's hold, with this Mac's `say` speaking into the microphone on the
recorder's `Recording started` line) and `shot`. Each press or route waits for the refresh line it causes, up to a
bound: under a V1.0's scan preset most changes reach the glass by quick scans, which log nothing at info, so a wait
there mostly ends on the clean-up refresh after them or at its bound. A frame of something brief — a toast, a
hands-free sheet — is sent the moment auto-sleep says it holds off for it (`sleep held off: a toast|an overlay is open|a recording`), with no other frame in
flight, since each frame takes ~6 s to send. Each save waits for the live model's `transcribe: saved|not saved`
line before the next clip, since Record refuses a hold while a transcription runs. One port is held for the whole run,
so no line is lost between phases, and the agent bridge's loan of it is renewed as it runs (tests/bench/boardport.py).

The phases, each chosen by --phases, in this order (the default is tour and stress; the cleanup never runs unless
named, since it deletes every recording on the card):

- cleanup: resets the board (unless --no-reset) to read the card's counts from its boot line, then deletes every row
  of Notes (its notes and ideas), then of To-dos, each through its own actions sheet — OK rings the first row, OK opens
  its sheet on Open, DOWN 3 is Delete in both, OK asks "Delete this note?" or "Delete this to-do?" on Cancel, DOWN is
  Delete, OK deletes. Before each delete a frame before and after the ringing press says where the ring went: on a
  row, delete it; on the footer's Settings tile, the list is empty and nothing more is pressed. Follow-ups, checked
  the same way, must then be empty too. A delete the card refuses, or one that changes nothing, stops the walk. Its
  frames stay in the work folder.
- tour: a day with FolloUp. Follow-ups checked empty first, then ten recordings by voice — five notes, three to-dos,
  two ideas, two of the notes by "Hey Sticky" with no hand, saved by their sheet by itself — a note and a to-do made
  follow-ups, a to-do marked complete, a note's Details, Summary's Summarize, Vibe check and its Refresh, the Sticky
  from the footer, Settings, Time, the lock screen, and Home with its counts. The phrases are a maker's day: design,
  development, ESP32 and electronics, 3D printing. Each stage is a numbered PNG in --out (SHOTS below) with its
  caption in --out/walk.json; files from an earlier numbering are listed there, never deleted. Before every OK on a
  list a frame before and after the press that rings it must show the ring on a row, or the step stops there with
  nothing more pressed: on an empty list that OK would open Settings. A recording step that fails ends the tour.
  Wi-Fi's list and a network's page are never shot: they show network names. --tour-from starts at a step (STEPS).
- stress: records clip after clip, Note, To-do, Idea in turn, each a phrase no earlier clip of its kind said, on the
  tour's four themes, each transcribed; every fourth is made a follow-up from its list's actions sheet. Every --every
  clips: `heap`, `stacks`, and Follow-ups, Notes, To-dos, Vibe check and Home opened in turn, each timed from the word
  to its answer (the screen built) and to its first refresh line (under a scan preset, the clean-up after its scans),
  with a frame of each every --shot-every clips (in --out/stress/). It stops at --max clips, --minutes, a route that
  never refreshes, a save that fails, a transcription that never ends, three clips in a row not kept, a list that
  never lists the clip just saved (a follow-up first waits for the listing that holds it), the task watchdog's report
  (a task held a CPU past 5 s, the glass frozen meanwhile; with no route answer after it, the watchdog is still the
  stop), internal RAM's low under --min-internal or taskLVGL's stack under --min-lvgl-stack. A stop at a limit is the finding, not a failure. The recordings stay on the
  card, and a last reset (unless --no-reset) reads how many the card holds and how long its boot check took. Each
  reading goes to --csv (in the work folder), the summary to walk.json's `stress`. --resume continues a stopped run
  from walk.json's clip count, the stress phase alone.

A panic or a reset this walk did not ask for is an error in every phase, never a limit: it ends the walk, the report
prints it, and the exit is 1. The task watchdog's report is no panic (CONFIG_ESP_TASK_WDT_PANIC is off, so the board
runs on, and its `Backtrace:` line is the watchdog's own): the stress phase stops on it as a limit, any other phase
fails on it, and the report prints it as WATCHDOG.

Never sent: `key chord` (power off), `welcome`, `sleep chip`, `wifi` (it prints the network), `gemini key|forget`,
`page`, `clock set`; Board.send refuses them. No OK lands on Settings, Time or Wi-Fi. Lines that may carry a network's
name or address are redacted before they are printed or logged (--log, in the work folder, which git ignores).

`--test` walks all three phases against a scripted Sticky (FakeSticky) — the press sequences, the cleanup's ring
check, the transcription wait, every stop condition, a resume and the parsers — with no board.

Needs pyserial (ESP-IDF's Python has it) and macOS's say, afconvert and afplay. The Mac's volume is the person's: keep
it fixed, with the speaker within a hand's width of the Sticky's microphone, on its bottom edge (STICKY_HARDWARE_SPECS
§9).
Exit 0 when the phases ran to their end (a stress stop at a limit included), 1 on a walk error, a panic or an unasked
reset, 2 with no board.
"""

import argparse
import base64
import collections
import contextlib
import csv
import hashlib
import io
import json
import os
import queue
import re
import shutil
import statistics
import subprocess
import sys
import tempfile
import threading
import time
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, ".."))
import boardport  # noqa: E402
from pngio import write_png  # noqa: E402
from screenshot import STRIDE, to_portrait  # noqa: E402
from speak_record import (RATE, RECORD_NOT_SAVED, RECORD_SAVED, RECORD_STOPPED, RECORDER_STARTED,  # noqa: E402
                          read_wav, render_phrase)
from stress_walk import HEAP, PANIC, REFRESH, STACK, route_reply  # noqa: E402
from wake_walk import E_VOICES, HANDS_FREE_END, HANDS_FREE_START, LISTENING, VOICE_LINE, VOICES  # noqa: E402
from wake_walk import PHRASE as WAKE_PHRASE  # noqa: E402


def repo_path(path):
    """A path as walk.json keeps it: from the repo's root, or its last part alone outside it — walk.json is committed,
    and an absolute path would carry the machine's user name into the repo."""
    path = os.path.abspath(path)
    return os.path.relpath(path, REPO) if path.startswith(REPO + os.sep) else os.path.basename(path)


DEFAULT_OUT = os.path.join(REPO, "docs", "feature_walk")
WORK = os.path.join(REPO, "build", "bench", "feature_walk")  # git ignores build/
PHASES = ("cleanup", "tour", "stress")
DEFAULT_PHASES = ("tour", "stress")  # never the cleanup, which deletes every recording: --phases names it
KINDS = ("Note", "To-do", "Idea")
SHEET_ROW = {"Note": 0, "To-do": 1, "Idea": 2}  # "Save recording as": Note, To-do, Idea, Discard (record.cpp kOptions)
# The footer is the glass's last 96 px (DESIGN.md spacing.footer): its tiles' 64 px with 16 over and under, so a
# tile's ring, 8 px out, stays inside it. The list's pager stands just above it, to y 694, and turns with the ring.
FOOTER_TOP = 704
BAND = (108, 690)  # a list's timeline window under its title (timeline_page.cpp kBandTop), above the pager's words

# The board's lines this walk reads (the live model's, the session's, the archive's, the lock's; components/…).
TRANSCRIBE_DECISION = re.compile(r"Transcription decision: clip_saved=(\d) gemini_ready=(\d) should_transcribe=(\d)")
TRANSCRIBE_NO_START = re.compile(r"Transcription did not start after save")
TRANSCRIBED = re.compile(r"live: transcribe: (saved|not saved), (\d+) characters, http (-?\d+)(?:, (\S+))?")
TRANSCRIPT_READY = re.compile(r"transcript ready: (\d+) characters, http (\d+), .*total (\d+) ms")
SAVE_OUTCOME = re.compile(RECORD_SAVED.pattern + "|" + RECORD_NOT_SAVED.pattern)
RECORD_NOT_STARTED = re.compile(r"live: record: (?:not started|armed but not started): (.*)")
MIC_HELD = re.compile(r"(?:^|\s)mic: held (\d+) ms")
MIC_REFUSED = re.compile(r"mic: hold needs")
HF_START = re.compile(re.escape(HANDS_FREE_START))
HF_SELF_SAVE = re.compile(r"the hands-free save sheet saves as Note by itself")
LISTS = re.compile(r"lists: Follow-ups (\d+) days, Notes (\d+) days, To-dos (\d+) days, Vibe check's ideas (\d+), "
                   r"listed in (\d+) ms")
# A listing's mask of the lists it changed: live_lists::Kind's bits (live_model.cpp's ShowChanged).
LISTS_CHANGED = re.compile(r"lists: .* listed in \d+ ms, changed 0x([0-9a-fA-F]+)")
LIST_BITS = {"followups": 0x1, "notes": 0x2, "todos": 0x4}
# The stress summary's fields read from one run's lines alone; the rest add up across --resume.
RUN_WINDOW = ("stopped", "stop_kind", "minutes", "refresh_ms", "listing_ms", "panics", "watchdogs", "card_after",
              "final_checkpoint")
CARD = re.compile(r"card (mounted|absent); (\d+) recordings \((\d+) notes, (\d+) to-dos, (\d+) done, "
                  r"(\d+) follow-ups\), (?:not )?checked in (\d+) ms")
SUMMARY = re.compile(r"live: summary: (\S+) (summarized|failed)(?:: (\S*))?")
GEMINI = re.compile(r"gemini: key=(\S+) network=(\d) check=(\S+) http=(-?\d+) ready=(\d)")
LOCKED = re.compile(r"folloup_lock: locked\b")
UNLOCKED = re.compile(r"folloup_lock: unlocked\b")
CONSOLE_READY = re.compile(r"console ready")
# The task watchdog's report: a task held a CPU past CONFIG_ESP_TASK_WDT_TIMEOUT_S (5 s). With
# CONFIG_ESP_TASK_WDT_PANIC off the board runs on, so the report's own `Backtrace:` is not a panic.
TASK_WDT = re.compile(r"task_wdt: (.*)")
TASK_WDT_FIRED = re.compile(r"task_wdt: Task watchdog got triggered")
DELETE_REFUSED = re.compile(r"Move to trash failed|Trash target already exists")
STACKS_END = re.compile(r"@stacks (end|off|none)")
# The glass took a change. Under a scan preset a small one logs nothing at info (lvgl_display's display.cpp:
# only a partial, full or gray4 frame and the clean-up after scans are logged), so auto-sleep's line for what now holds
# it off — a toast, an overlay, a recording — is the first word that the toast, sheet or tile is up.
DRAWN = re.compile(REFRESH.pattern + r"|sleep held off: (?:a toast|an overlay is open|a recording)")
HEAP_MARK = re.compile(r"@heap mark")

# The words this walk never sends, whatever a caller asks (the person's bench rules).
REFUSED_WORDS = re.compile(r"^(key chord|welcome|sleep chip|wifi|gemini key|gemini forget|page|clock set|mic dump|"
                           r"mic record)\b")
# A network's name or address never leaves the board's line: Wi-Fi's own tags whole, and from the first name=value that
# may hold one to the line's end, since a network's name may hold spaces and is printed unquoted.
WIFI_LINE = re.compile(r"^(.*?\b(?:wifi|WifiService|live_wifi|esp_netif_handlers|wpa|net80211)\s?:)")
WIFI_VALUE = re.compile(r"\b(ssid|saved|ip|bssid|gw|netmask)=.*$")

# The tour's clips, in the order a day would bring them: the last batch ends on a note, so Notes' newest row is a note.
# A maker's day across design, development, ESP32 and electronics, and 3D printing. Part names are spelled as the voice
# should say them ("E S P thirty two", "P E T G", "I two C"), in plain words that do not run together: Gemini heard
# "the app sent me" as "the ants sent me" and "send the slides" as "send this lights" from this Mac's voices, and on
# 2026-12-29 "the case lid" as "the case lit", "our font sizes" as "our Facebook ads", "the E S P thirty two board" as
# "the BST 32 board" and "order more ten K resistors" as "order word NK resistors".
TOUR_CLIPS_1 = (
    ("Note", "The mock review went well. The home screen title needs more space above it."),
    ("To-do", "Fix the failing build on the main branch before lunch."),
    ("Idea", "What if we printed the case in clear plastic, so the board shows through?"),
    ("Note", "In deep sleep, the new board draws only forty microamps from the battery."),
    ("To-do", "Order a box of resistors and a new roll of solder."),
)
# Two notes by "Hey Sticky": the first's frame is the recording, the second's its sheet (each frame takes ~6 s to send,
# and a hands-free sheet saves itself 5 s after it shows, so one recording cannot give both).
TOUR_HANDS_FREE = ("The case cover clips on too tightly, so the next print needs a little more room.",
                   "Our text works best in three sizes: title, body and caption.")
TOUR_CLIPS_2 = (
    ("Idea", "Maybe we could run the host tests on every pull request."),
    ("To-do", "Level the printer's build plate, then slice the bracket at point two millimetre layers."),
    ("Note", "The I two C bus looks clean on the scope with the new pull up resistors."),
)
# Each frame the tour takes: its number, its file's name and its caption, fixed so a resumed tour keeps its names.
SHOTS = collections.OrderedDict((
    ("home_start", (1, "Home with a clear card, before the day's first thought")),
    ("save_sheet", (2, "Holding OK records; letting go asks what the recording is: Save recording as, on Note")),
    ("transcribing", (3, "Saved: Gemini is transcribing the to-do to fix the failing build")),
    ("transcript_saved", (4, "The mock review note's transcript is saved beside its recording")),
    ("save_as_todo", (5, "A to-do this time, the failing build: DOWN moves the ring to To-do")),
    ("hey_sticky_recording", (6, "\"Hey Sticky\" starts a recording with no hand on the device: the case cover")),
    ("hey_sticky_sheet", (7, "A hands-free recording's sheet saves it as a Note by itself after 5 s: the text sizes")),
    ("home_counts", (8, "Home after a morning of design, firmware, electronics and 3D printing: each kind counted")),
    ("notes", (9, "Notes: every note and idea, newest first, the I2C bus on top")),
    ("note_actions", (10, "OK on a note: Open, Follow up, Make it a to-do, Delete")),
    ("note_followed", (11, "Follow up pins the I2C bus note to Follow-ups")),
    ("todos", (12, "To-dos, each with its box: the build plate, the resistors, the failing build")),
    ("todo_actions", (13, "OK on the resistor order: Mark complete is the third action")),
    ("todo_complete", (14, "The resistor order is ticked in place")),
    ("followups", (15, "Follow-ups: the I2C bus note and the build plate to-do")),
    ("details", (16, "Details: the I2C bus note, its transcript in full")),
    # No frame of Summary before Summarize: a summary is kept on the card, so it would show one of recordings gone.
    ("summary", (17, "Summaries: Gemini's short version of the day's design, firmware and printing notes, just made")),
    ("vibe_check", (18, "Vibe check: one idea at a time, the clear case or the host tests, still worth keeping?")),
    ("vibe_check_another", (19, "Refresh shows another idea")),
    ("sticky", (20, "The Sticky: a follow-up as a card, over any screen, from the footer")),
    ("settings", (21, "Settings: network, voice and storage")),
    ("time", (22, "Time: the zone and the clock")),
    ("lock", (23, "OK twice locks FolloUp: the clock stays on the glass")),
    ("home_end", (24, "Home at the end of the day")),
))
STEPS = ("home_start", "clips_1", "hey_sticky", "clips_2", "home_counts", "notes", "todos", "followups", "details",
         "summary", "vibe", "sticky", "settings", "lock", "home_end")
RECORDING_STEPS = ("clips_1", "hey_sticky", "clips_2")  # one failing ends the tour

# The stress phase's phrases: short, with nothing near the wake phrase, across the tour's four themes in the same plain
# words — each kind's bits in order: design, development, ESP32 and electronics, 3D printing. A note is a fact or a
# thought, a to-do a task, an idea an idea. stress_phrase pairs them so no two clips of a kind say the same thing for
# the first len(bits) x len(forms) of it (125, past --max's 300 clips across the three kinds); that holds while
# len(bits) + 1 and len(forms) share no factor.
STRESS_BITS = {
    "Note": ("the settings screen needs a clearer title", "the mock review moved to Thursday",
             "the body text looks best at eighteen pixels", "the new icons read well on the grey background",
             "the button labels fit on one line now", "the footer feels crowded with five tiles",
             "the build passed after the library update", "the release branch is frozen until Friday",
             "the flaky test only fails on the night build", "the code review found two small bugs",
             "the new logging made the crash easy to find", "the guide for the setup page is out of date",
             "the board draws forty micro amps in deep sleep", "the P S RAM test passed on every board",
             "the new boards from the factory arrive on Monday", "the battery lasts about two weeks on one charge",
             "the scope shows noise on the power rail", "the second board revision fixed the reset button",
             "the radio drops out when the motor starts", "the case printed well in P E T G",
             "the bracket needs thicker walls near the screw", "the printer nozzle is worn and needs a new one",
             "the lid prints best upside down", "the white filament is almost gone",
             "the first layer holds better on a clean bed"),
    "To-do": ("update the mock for the new settings page", "pick a font size for the captions",
              "draw the empty state for the to-do list", "review the icon set with the team",
              "check the contrast on the grey buttons", "export the screen layouts for the review",
              "fix the failing build on the test server", "review the open pull request",
              "write a test for the clock screen", "tag the new release", "clean up the old branches",
              "update the setup guide", "flash the new firmware on both boards",
              "check the P S RAM on the second board", "tune the deep sleep current",
              "order more resistors and capacitors", "reflow the board with the bad joint",
              "probe the I two C bus with the scope", "send the new board revision to the factory",
              "print the case in P E T G", "level the print bed", "tune the retraction on the printer",
              "slice the bracket at point two millimetre layers", "dry the spool of nylon",
              "sand the lid so the snap fit closes"),
    "Idea": ("a darker grey for the disabled buttons", "a larger clock on the lock screen",
             "one shared grid for every screen", "a bolder title on the home screen",
             "a simple icon for each kind of note", "a weekly design review with photos of the screen",
             "a check that runs the host tests on every pull request", "a nightly build for the test boards",
             "a small script that flashes every board at once", "a shared list of the bugs we see most",
             "screenshots in every code review", "a short guide for new people on the project",
             "a bigger battery in the same case", "a test jig with spring pins for the boards",
             "a lower clock speed to save power", "a second sensor for the room temperature",
             "a small power meter on the bench", "a board with the U S B port on the side",
             "a clear lid so the screen shows through", "a wall mount printed in one piece",
             "a stand that holds the device at an angle", "printing the case in two colours",
             "a drawer for the spare filament", "magnets in the lid in place of a snap fit",
             "a print farm of two small printers"),
}
STRESS_FORMS = {
    "Note": ("{}.", "Just so I remember, {}.", "Note to self, {}.", "For the record, {}.", "Quick note, {}."),
    "To-do": ("Remember to {}.", "I need to {} this week.", "Don't forget to {}.", "Today I have to {}.",
              "Next up, {}."),
    "Idea": ("What if we tried {}?", "Idea: {}.", "Maybe {} would help.", "I keep thinking about {}.",
             "It might be worth trying {}."),
}
WAKE_LIKE = re.compile(r"\b(hey|sticky|stick|tricky)\b", re.I)


def stress_phrase(n, kind):
    """Clip n's phrase, as the m-th clip of its kind: each next bit in turn, its form shifted by one each round."""
    bits, forms = STRESS_BITS[kind], STRESS_FORMS[kind]
    m = (n - 1) // len(KINDS)
    text = forms[(m + m // len(bits)) % len(forms)].format(bits[m % len(bits)])
    return text[0].upper() + text[1:]


def redact(line):
    """The line with any network's name or address taken out: Wi-Fi's own lines keep only their tag."""
    m = WIFI_LINE.match(line)
    if m:
        return m.group(1) + " <redacted>"
    return WIFI_VALUE.sub(lambda v: v.group(1) + "=<redacted>", line)


class WalkError(Exception):
    """The walk could not do what it meant to: a word unanswered, a sheet that never opened, a delete refused."""


class Stop(Exception):
    """The stress phase reached a limit: the finding it was run for."""


Hit = collections.namedtuple("Hit", "index t line m")


# --- The glass's frames -----------------------------------------------------------------------------------------------

def parse_shot(lines):
    """("ok", frame) for a whole `@shot` frame, ("none", None) for a grey or missing frame, ("damaged", None).
    screenshot.py's read_shot decodes the same lines but reads the port itself, clearing its input first, and exits on
    a grey or damaged frame; here Board's thread owns the port, and a frame not taken is told, not fatal."""
    data, begun = bytearray(), False
    for line in lines:
        body = line[len("@shot "):] if line.startswith("@shot ") else None
        if body is None:
            continue
        if body == "none":
            return "none", None
        if body.startswith("begin "):
            data, begun = bytearray(), True
        elif body.startswith("end "):
            if not begun:
                continue
            try:
                size, crc = body.split()[1:3]
                ok = len(data) == int(size) and zlib.crc32(bytes(data)) & 0xFFFFFFFF == int(crc, 16)
            except ValueError:
                ok = False
            return ("ok", bytes(data)) if ok else ("damaged", None)
        elif begun:
            try:
                data += base64.b64decode(body, validate=True)
            except (ValueError, base64.binascii.Error):
                return "damaged", None
    return "damaged", None


def changed_rows(a, b, top=100):
    """The portrait rows from `top` down where two 480 x 800 RGB frames differ (the status bar's clock is above it)."""
    w = 480 * 3
    return [y for y in range(top, 800) if a[y * w:(y + 1) * w] != b[y * w:(y + 1) * w]]


def ring_place(before, after):
    """Where a ringing press put the ring, from the frames before and after it: "row" in the list's window, "footer"
    on a footer tile, "none" when nothing changed, "mixed" when both changed."""
    rows = changed_rows(before, after)
    if not rows:
        return "none"
    if rows[0] >= FOOTER_TOP:
        return "footer"
    if rows[-1] < FOOTER_TOP:
        return "row"
    return "mixed"


def band_digest(rgb):
    """A list's window as a digest: two frames of the same rows give the same one."""
    w = 480 * 3
    return hashlib.sha1(rgb[BAND[0] * w:BAND[1] * w]).hexdigest()


def spread(values):
    """count, median, min, max and first and last of a list of numbers, or None."""
    if not values:
        return None
    return {"count": len(values), "median": statistics.median(values), "min": min(values), "max": max(values),
            "first": values[0], "last": values[-1]}


# --- The board --------------------------------------------------------------------------------------------------------

class Board:
    """The Sticky's console on one open port, read on a thread of its own: every line kept, redacted, with the time it
    came; the `@shot` lines apart. A panic or reset seen outside a reset this walk asked for is kept in `panics`; the
    task watchdog's report, one entry of its lines joined, in `watchdogs`, its backtrace no panic."""

    def __init__(self, s, log=None, echo=None):
        self.s, self.log, self.echo = s, log, echo
        self.lines, self.shot_lines, self.panics, self.watchdogs = [], [], [], []
        self.in_watchdog = False  # inside a watchdog report, whose `Backtrace:` line ends it
        self.lock = threading.Lock()
        self.resetting = False
        self.dead = None
        self.stop = threading.Event()
        self.thread = threading.Thread(target=self._read, daemon=True)
        self.thread.start()

    def _read(self):
        while not self.stop.is_set():
            try:
                raw = self.s.readline()
            except Exception as e:  # the port gone
                self.dead = str(e)
                return
            line = raw.decode(errors="replace").rstrip()
            if not line:
                continue
            if line.startswith("@shot "):
                with self.lock:
                    self.shot_lines.append(line)
                continue
            line = redact(line)
            with self.lock:
                self.lines.append((time.time(), line))
                wdt = TASK_WDT.search(line)
                watchdog_backtrace = self.in_watchdog and line.startswith("Backtrace:")
                self.in_watchdog = bool(wdt)
                if wdt:
                    if TASK_WDT_FIRED.search(line):
                        self.watchdogs.append("")
                    elif self.watchdogs:
                        last = self.watchdogs[-1]
                        self.watchdogs[-1] = (last + "; " if last else "") + wdt.group(1).strip()
                elif watchdog_backtrace:
                    pass  # the watchdog's own trace of the task it caught: the board runs on
                elif self.resetting:
                    if CONSOLE_READY.search(line):
                        self.resetting = False
                elif PANIC.search(line):
                    self.panics.append(line)
            if self.log:
                self.log.write(line + "\n")
            if self.echo:
                self.echo(line)

    def mark(self):
        with self.lock:
            return len(self.lines)

    def since(self, start):
        with self.lock:
            return self.lines[start:]

    def send(self, word):
        """Sends a word; returns the index of the first line after it. Refuses a word on the never list."""
        if REFUSED_WORDS.match(word.strip()):
            raise WalkError("refused to send %r: the walk never sends it" % word)
        if self.dead:
            raise WalkError("the port is gone: %s" % self.dead)
        start = self.mark()
        self.s.write((word + "\n").encode())
        self.s.flush()
        return start

    def wait(self, pattern, start, timeout):
        """The first line from `start` that `pattern` finds, waiting up to `timeout` s for it; None if none came."""
        end, i = time.time() + timeout, start
        while True:
            new = self.since(i)
            for k, (t, line) in enumerate(new):
                m = pattern.search(line)
                if m:
                    return Hit(i + k, t, line, m)
            i += len(new)
            if time.time() >= end:
                return None
            time.sleep(0.02)

    def follow(self, start, timeout):
        """Each line from `start` as it comes, (index, time, line), for `timeout` s."""
        end, i = time.time() + timeout, start
        while time.time() < end:
            new = self.since(i)
            for k, (t, line) in enumerate(new):
                yield i + k, t, line
            i += len(new)
            time.sleep(0.02)

    def shot(self, timeout):
        """The glass's one-bit frame: parse_shot's (status, frame), or ("timeout", None)."""
        with self.lock:
            self.shot_lines = []
        self.send("shot")
        end = time.time() + timeout
        while time.time() < end:
            with self.lock:
                got = list(self.shot_lines)
            if any(x.startswith("@shot end ") or x == "@shot none" for x in got):
                return parse_shot(got)
            time.sleep(0.05)
        return "timeout", None

    def close(self):
        self.stop.set()
        self.thread.join(timeout=2)


class Lease:
    """The agent bridge's loan of the port, renewed while the walk runs (each loan is at most MAX_RELEASE_S), and given
    back at the end. No bridge is no error."""

    def __init__(self, renew_s=240):
        self.renew_s, self.lent, self.done = renew_s, None, threading.Event()

    def __enter__(self):
        self.lent = boardport.release_bridge(boardport.MAX_RELEASE_S)
        if self.lent:
            print("bridge: lent the port, renewed every %d s" % self.renew_s, flush=True)
            time.sleep(0.3)
            threading.Thread(target=self._renew, daemon=True).start()
        return self

    def _renew(self):
        while not self.done.wait(self.renew_s):
            boardport.release_bridge(boardport.MAX_RELEASE_S)

    def __exit__(self, *exc):
        self.done.set()
        if self.lent:
            boardport.release_bridge(0)
            print("bridge: port given back", flush=True)


class Mac:
    """This Mac's voice: a phrase rendered with `say` and played at the Sticky with `afplay`; "Hey Sticky" said live.
    The volume is never touched."""

    def __init__(self, work, volume=1.0, voice=None):
        self.work, self.volume = work, volume
        os.makedirs(work, exist_ok=True)
        out = subprocess.run(["say", "-v", "?"], capture_output=True, text=True, timeout=20).stdout
        names = {m.group(1) for m in (VOICE_LINE.match(x) for x in out.splitlines()) if m}
        self.voices = [voice] if voice else ([v for v in VOICES if v in names] or [None])
        self.wake_voices = [v for v in E_VOICES if v in names] or self.voices

    def voice(self, n):
        return self.voices[n % len(self.voices)]

    def render(self, phrase, voice):
        """The phrase as a file to play and its length in ms."""
        wav = render_phrase(phrase, voice, self.work)
        return os.path.join(self.work, "phrase.aiff"), len(read_wav(wav)) * 1000 // RATE

    def play(self, path):
        return subprocess.Popen(["afplay", "-v", str(self.volume), path])

    def say(self, voice, text):
        subprocess.run(["say"] + (["-v", voice] if voice else []) + ["-r", "180", text], check=False)


class Timing:
    """Every wait the walk makes, in seconds: the board's at scale 1, the selftest's fake far shorter."""

    def __init__(self, fast=False):
        fast_or = (lambda board, test: test) if fast else (lambda board, test: board)
        self.refresh = fast_or(4.0, 0.4)       # a refresh after a press or a word
        self.quiet = fast_or(0.5, 0.025)       # no further refresh for this long: the glass is still
        self.key_gap = fast_or(1.8, 0.0)       # bench_console's gap between the presses of `key x n`
        self.reply = fast_or(6.0, 0.8)         # a word's answer
        self.route = fast_or(20.0, 1.6)        # a route's answer and refresh: past it the route never refreshed
        self.save = fast_or(20.0, 1.0)         # the sheet's OK to `record: saved`
        self.decision = fast_or(10.0, 0.5)     # the save to its transcription decision
        self.transcribe = fast_or(180.0, 1.5)  # the decision to `transcribe: saved|not saved`
        self.shot = fast_or(30.0, 4.0)
        self.boot = fast_or(40.0, 3.0)
        self.gemini = fast_or(90.0, 3.0)
        self.wake_start = fast_or(4.0, 0.5)
        self.hands_free = fast_or(15.0, 1.5)
        self.summary = fast_or(120.0, 3.0)
        self.lead = fast_or(0.2, 0.0)          # after `Recording started`, before the phrase plays
        self.retry = fast_or(5.0, 0.25)
        self.backoff = fast_or(60.0, 0.1)      # after Gemini says it is at its limit
        self.flush = fast_or(1.2, 0.05)        # a toast's or a sheet's sign that it is up (DRAWN), at most
        self.scan = fast_or(0.4, 0.0)          # then for LVGL's frame to hold it, before a shot copies the frame


# --- The walk ---------------------------------------------------------------------------------------------------------

class Walk:
    def __init__(self, board, mac, args, timing, say=print):
        self.b, self.mac, self.a, self.T, self.say = board, mac, args, timing, say
        self.out = args.out
        self.work = args.work
        os.makedirs(self.out, exist_ok=True)
        os.makedirs(self.work, exist_ok=True)
        self.state_path = os.path.join(self.out, "walk.json")
        self.state = {}
        if os.path.exists(self.state_path):
            try:
                with open(self.state_path) as f:
                    self.state = json.load(f)
            except (OSError, ValueError):
                self.state = {}
        self.errors = []
        self.watchdogs_told = 0  # the board's watchdog reports check_watchdog has already acted on
        self.in_stress = False  # the stress phase stops on a watchdog report as a limit; every other phase fails
        self.watchdog_quiet = False  # the stress phase's last checkpoint, after its stop: a report there is only kept
        self.clip_n = 0
        self.depth = None  # the screen stack's depth as the last route said it; None once a press may have moved it

    def save_state(self):
        self.state["updated"] = time.strftime("%Y-%m-%dT%H:%M:%S")
        with open(self.state_path, "w") as f:
            json.dump(self.state, f, indent=2)

    # --- the words ---------------------------------------------------------------------------------------------------

    def settle(self, start, timeout=None):
        """The refreshes from `start`: the first waited for up to `timeout`, then each next while one comes within
        T.quiet. [(kind, ms)], empty when the glass did not change."""
        hit = self.b.wait(REFRESH, start, self.T.refresh if timeout is None else timeout)
        got = []
        while hit is not None and len(got) < 6:
            got.append(hit)
            hit = self.b.wait(REFRESH, hit.index + 1, self.T.quiet)
        return [(h.m.group(1), int(h.m.group(2))) for h in got]

    def drawn(self, start):
        """For a frame that must catch something brief — a toast's 5 s, a hands-free sheet's 5 s: the first sign from
        `start` that it is up (DRAWN), T.flush at most, then T.scan for LVGL's frame to hold it. Never settle()'s wait
        for a logged refresh, which a change drawn by a scan preset never gives."""
        self.b.wait(DRAWN, start, self.T.flush)
        time.sleep(self.T.scan)

    def key(self, which, n=1, settle=True):
        """Presses a key n times through the real input path and waits for the last press's refresh. The answer is
        the index the word went out at."""
        word = "key %s" % which if which == "double" or n == 1 else "key %s %d" % (which, n)
        if which in ("ok", "double"):
            self.depth = None  # an OK may open a screen or an overlay
        sent = self.b.send(word)
        reply = re.compile(r"(?:^|\s)key double$" if which == "double" else r"(?:^|\s)key %s x%d$" % (which, n))
        hit = self.b.wait(reply, sent, n * self.T.key_gap + self.T.reply)
        if hit is None:
            raise WalkError("no answer to `%s`" % word)
        if settle:
            self.settle(hit.index)
        return sent

    def route(self, rid, need_refresh=True):
        """Opens a route; its time from the word to its refresh line. A route with no refresh raises Stop when one
        was needed; `route home` on Home draws nothing and needs none."""
        t0, before = time.time(), self.depth
        sent = self.b.send("route " + rid)
        # `@route … ok` prints once the screen is built, and a long list builds past the 5 s task watchdog (Notes at
        # 71 rows took about 7 s): the answer gets a route's bound, and a watchdog seen meanwhile is the stop.
        hit = self.b.wait(route_reply(rid.split()[0]), sent, self.T.route)
        if hit is None or hit.m.group(1) != "ok":
            self.check_watchdog()
            raise WalkError("route %s: %s" % (rid, hit.m.group(1) if hit else "no answer"))
        depth = re.search(r"depth=(\d+)", hit.line)
        self.depth = int(depth.group(1)) if depth else None
        # Home already on top with nothing over it draws nothing: no wait for a refresh that will not come.
        wait_s = self.T.route if need_refresh else self.T.quiet * 2 if before == 1 else self.T.refresh
        r = self.b.wait(REFRESH, sent, wait_s)
        if r is None:
            if need_refresh:
                raise Stop("route %s never refreshed in %.0f s" % (rid, self.T.route))
            return None
        self.settle(r.index + 1, self.T.quiet)
        # answer_ms: the word to `@route … ok`, which prints once the screen is built. total_ms: to the first refresh
        # line after it: the new screen's own, or under a V1.0's scan preset, whose scans log nothing, mostly the
        # clean-up refresh that follows them.
        return {"route": rid, "total_ms": int((r.t - t0) * 1000), "answer_ms": int((hit.t - t0) * 1000),
                "refresh_ms": int(r.m.group(2)), "kind": r.m.group(1)}

    def home(self):
        return self.route("home", need_refresh=False)

    def fresh(self, rid):
        """`rid` built afresh from Home: no ring, no toast of an outcome told already (DESIGN → Components → Toast)."""
        self.home()
        return self.route(rid)

    def take(self, path, tries=2):
        """The glass's frame written to `path` as a portrait PNG; its RGB, or None for a grey frame or none."""
        status = None
        for attempt in range(tries):
            status, frame = self.b.shot(self.T.shot)
            if status == "ok":
                rgb = to_portrait(frame)
                write_png(path, 480, 800, rgb)
                return rgb
            time.sleep(self.T.quiet)
        self.say("  shot %s: %s" % (os.path.basename(path), status))
        return None

    def snap(self, key):
        number, caption = SHOTS[key]
        name = "%02d_%s.png" % (number, key)
        rgb = self.take(os.path.join(self.out, name))
        shots = self.state.setdefault("tour", {}).setdefault("shots", {})
        shots[name] = {"caption": caption, "taken": rgb is not None, "at": time.strftime("%H:%M:%S")}
        self.say("  %s %s" % ("shot" if rgb is not None else "NO SHOT", name))
        return rgb

    def gemini_ready(self):
        """Polls `gemini` until it is ready (a boot's join and key check take a while); its last line's fields."""
        end = time.time() + self.T.gemini
        last = None
        while True:
            sent = self.b.send("gemini")
            hit = self.b.wait(GEMINI, sent, self.T.reply)
            if hit:
                last = {"key": hit.m.group(1), "network": hit.m.group(2) == "1", "check": hit.m.group(3),
                        "ready": hit.m.group(5) == "1"}
                if last["ready"]:
                    return last
            if time.time() >= end:
                return last or {"ready": False}
            time.sleep(self.T.retry)

    def recount(self, why):
        """Resets the board on USB and reads its boot: the card's counts and how long its scan and listing took."""
        self.say("reset: %s" % why)
        with self.b.lock:
            self.b.resetting = True
        start = self.b.mark()
        boardport.reset(self.b.s)
        ready = self.b.wait(CONSOLE_READY, start, self.T.boot)
        if ready is None:
            raise WalkError("no `console ready` in %.0f s after the reset" % self.T.boot)
        card = self.b.wait(CARD, start, self.T.reply)
        lists = self.b.wait(LISTS, start, 0.1)
        self.settle(ready.index, self.T.refresh)
        if card is None:
            return {"why": why, "card": "not read"}
        g = [int(x) if x.isdigit() else x for x in card.m.groups()]
        out = {"why": why, "card": g[0], "recordings": g[1], "notes_and_ideas": g[2], "todos": g[3], "done": g[4],
               "followups": g[5], "check_ms": g[6]}
        if lists:
            out["listed_ms"] = int(lists.m.group(5))
        self.say("  card: %d recordings (%d notes and ideas, %d to-dos, %d done, %d follow-ups), checked in %d ms"
                 % (g[1], g[2], g[3], g[4], g[5], g[6]))
        return out

    def listening(self):
        """Waits until "Hey Sticky"'s listener runs, as it does on Home with nothing open."""
        end = time.time() + self.T.hands_free
        while time.time() < end:
            sent = self.b.send("wake")
            hit = self.b.wait(LISTENING, sent, self.T.reply)
            if hit and hit.m.group(1) == "1":
                return True
            time.sleep(self.T.quiet)
        return False

    # --- a recording -------------------------------------------------------------------------------------------------

    def hold(self, path, hold_ms):
        """`mic hold`: OK held while the phrase plays from `Recording started`. ("sheet", stop line), ("busy", why) when
        Record refused the hold, or ("refused", stop line) when the clip was not kept (too short, no speech)."""
        self.depth = None  # the save sheet is an overlay
        sent = self.b.send("mic hold %d" % hold_ms)
        player, stop, busy, held_at = None, None, None, None
        for i, t, line in self.b.follow(sent, hold_ms / 1000 + self.T.reply + 15):
            if MIC_REFUSED.search(line):
                raise WalkError("the board refused the hold: %s" % line)
            if RECORD_NOT_STARTED.search(line):
                busy = line
            if player is None and RECORDER_STARTED.search(line):
                time.sleep(self.T.lead)
                player = self.mac.play(path)
            m = RECORD_STOPPED.search(line)
            if m and stop is None:
                stop = Hit(i, t, line, m)
            if held_at is None and MIC_HELD.search(line):
                held_at = time.time()
            if held_at is not None and (stop is not None or busy):
                break
            if held_at is not None and time.time() - held_at > self.T.reply:
                break
        if player is not None:
            player.wait()
        if held_at is None:
            raise WalkError("`mic hold %d` never ended" % hold_ms)
        if stop is None:
            if busy:
                return "busy", busy
            raise WalkError("the hold ended with no `live: record:` line")
        return ("sheet" if stop.m.group(1) == "awaiting_tag_selection" else "refused"), stop

    def after_save(self, start, rec, shots=()):
        """From the sheet's answer at `start`: the save, its transcription decision and the transcription's outcome."""
        saved = self.b.wait(SAVE_OUTCOME, start, self.T.save)
        if saved is None:
            raise WalkError("no `record: saved` after the sheet's answer")
        m = RECORD_SAVED.search(saved.line)
        if not m:
            rec.update(outcome="not saved", why=saved.line.split("live: record: ", 1)[-1])
            return rec
        rec.update(outcome="saved", save_ms=int(m.group(1)), id=m.group(2), saved_at=saved.index)
        dec = self.b.wait(TRANSCRIBE_DECISION, start, self.T.decision)
        if dec is None or dec.m.group(3) != "1" or self.b.wait(TRANSCRIBE_NO_START, start, 0.05):
            rec.update(transcribe="not started", gemini_ready=bool(dec and dec.m.group(2) == "1"))
            return rec
        if "transcribing" in shots:  # "Transcribing…" stands until the outcome, a few seconds: shoot it at once
            self.drawn(saved.index)
            self.snap("transcribing")
        done = self.b.wait(TRANSCRIBED, dec.index, self.T.transcribe)
        if done is None:
            rec.update(transcribe="never ended")
            return rec
        ready = self.b.wait(TRANSCRIPT_READY, dec.index, 0.05)
        rec.update(transcribe=done.m.group(1), chars=int(done.m.group(2)), http=int(done.m.group(3)),
                   error=done.m.group(4) or "", transcribe_s=round(done.t - dec.t, 2))
        if ready:
            rec["gemini_total_ms"] = int(ready.m.group(3))
        if "transcript_saved" in shots:  # the outcome's toast leaves after 5 s: no other shot may be in flight here
            self.drawn(done.index)
            self.snap("transcript_saved")
        return rec

    def record(self, kind, phrase, voice=None, shots=()):
        """One recording by voice, held from the screen on top and saved as `kind`; the dict of what happened.
        "transcribing" and "transcript_saved" are never asked of one clip: the first's ~6 s shot would outlast the
        second's toast."""
        if "transcribing" in shots and "transcript_saved" in shots:
            raise WalkError("one clip cannot give both the transcribing and the transcript-saved frames")
        self.clip_n += 1
        path, ms = self.mac.render(phrase, voice)
        hold_ms = max(1100, min(11000, 1000 + int(self.T.lead * 1000) + ms + 1200))
        rec = {"kind": kind, "phrase": phrase, "phrase_ms": ms, "hold_ms": hold_ms}
        for attempt in range(3):
            how, stop = self.hold(path, hold_ms)
            if how != "busy":
                break
            self.say("  Record is busy (%s); waiting" % stop.split(": ", 2)[-1])
            time.sleep(self.T.retry)
        else:
            raise WalkError("Record refused three holds in a row")
        if how == "refused":
            rec.update(outcome="not kept", phase=stop.m.group(1), code=stop.m.group(4) or "")
            self.settle(stop.index, self.T.quiet * 2)
            return rec
        rec["clip_ms"] = int(stop.m.group(2))
        self.settle(stop.index)  # "Save recording as", ringed on Note
        if "save_sheet" in shots:
            self.snap("save_sheet")
        if SHEET_ROW[kind]:
            self.key("down", SHEET_ROW[kind])
            if "save_as_todo" in shots:
                self.snap("save_as_todo")
        start = self.key("ok", settle=False)
        return self.after_save(start, rec, shots)

    def hands_free(self, phrase, shoot):
        """A note by "Hey Sticky": said by this Mac on Home, the phrase after it. `shoot` is "recording" (the frame
        while it records) or "sheet" (the frame of its sheet, sent the moment the sheet is up, with no shot in flight
        before it). Nothing is pressed on the sheet: it saves the clip as a Note by itself."""
        self.home()
        self.settle(self.b.mark(), self.T.quiet)
        if not self.listening():
            raise WalkError("\"Hey Sticky\" is not listening on Home (Settings' Wake word off?)")
        path, ms = self.mac.render(phrase, self.mac.voice(self.clip_n))
        start = None
        for voice in self.mac.wake_voices[:3]:
            mark = self.b.mark()
            self.mac.say(voice, WAKE_PHRASE)
            start = self.b.wait(HF_START, mark, self.T.wake_start)
            if start:
                break
            time.sleep(self.T.retry / 5)
        if start is None:
            raise WalkError("three voices said \"Hey Sticky\" and no recording started")
        self.clip_n += 1
        self.depth = None  # its save sheet is an overlay
        player = self.mac.play(path)
        if shoot == "recording":
            self.drawn(start.index)  # the footer's mic as the recording's tile
            self.snap("hey_sticky_recording")
        end = self.b.wait(HANDS_FREE_END, start.index, self.T.hands_free)
        stop = self.b.wait(RECORD_STOPPED, start.index, self.T.reply)
        rec = {"kind": "Note", "phrase": phrase, "phrase_ms": ms, "hands_free": True, "shot": shoot,
               "ended": end.m.group(1).strip() if end else None}
        if stop is None or stop.m.group(1) != "awaiting_tag_selection":
            player.wait()
            raise WalkError("the hands-free recording opened no sheet (%s)" % (stop.line if stop else "no stop line"))
        if shoot == "sheet":
            self.drawn(stop.index)  # "an overlay is open": the sheet is up; it saves itself ~5 s after
            if self.b.wait(HF_SELF_SAVE, stop.index, 0.01) is None:
                self.snap("hey_sticky_sheet")
            else:
                self.say("  the sheet saved itself before its shot")
        player.wait()
        selfsave = self.b.wait(HF_SELF_SAVE, stop.index, self.T.hands_free)
        if selfsave is None:
            raise WalkError("the hands-free sheet never saved itself")
        return self.after_save(selfsave.index, rec)

    def follow_up_newest(self, kind, saved_at=None):
        """The list's newest row, its first, made a follow-up from its actions sheet. With `saved_at`, the line of the
        clip's save: first a listing after it that changed the list, so its first row is that clip. A listing that
        began before the save ends after it with no change, and at 110 recordings the one with it took 14 s: the walk
        followed up the clip before on 2026-12-29."""
        rid = "todos" if kind == "To-do" else "notes"
        if saved_at is not None:
            end, i = time.time() + self.T.route, saved_at
            while True:
                hit = self.b.wait(LISTS_CHANGED, i, max(0.0, end - time.time()))
                if hit is None:
                    raise Stop("%s did not list the clip saved in %.0f s" % (rid, self.T.route))
                if int(hit.m.group(1), 16) & LIST_BITS[rid]:
                    break
                i = hit.index + 1
        self.fresh(rid)
        self.press_on_row(rid, "ok")  # rings the first row: the newest
        self.key("ok")    # its actions, ringed on Open
        self.key("down")  # Follow up
        self.key("ok")    # "Added to follow-ups"
        self.home()

    def tell(self, rec):
        self.say("  %s: %s%s%s" % (
            rec["kind"], rec.get("outcome"), ", id %s in %s ms" % (rec["id"], rec["save_ms"]) if "id" in rec else "",
            ", transcribe %s%s" % (rec.get("transcribe"), " in %.1f s, %s characters" % (
                rec["transcribe_s"], rec["chars"]) if "transcribe_s" in rec else "") if "transcribe" in rec else ""))

    # --- cleanup -----------------------------------------------------------------------------------------------------

    def ring_check(self, rid, frames):
        """Where the first press on `rid`, built afresh, puts the ring: "row" on its first row, "footer" on the
        footer's first tile (Settings) when the list is empty. It only rings — no OK lands on a row or a tile — and
        the frames before and after it are kept under `frames`. Returns (place, the frame before)."""
        self.fresh(rid)
        plain = self.take(frames + "_plain.png")
        self.key("ok")  # rings the first row, or with no row the footer's first tile, Settings
        ringed = self.take(frames + "_ringed.png")
        if plain is None or ringed is None:
            raise WalkError("no frame of %s to find the ring in" % rid)
        return ring_place(plain, ringed), plain

    def press_on_row(self, rid, which, n=1, before=None, allowed=("row",)):
        """Presses `which` n times on list `rid` where the ring must end on a row, never the footer: on an empty or
        short list the first press rings the footer's Settings tile, and the OK after it would open Settings, where a
        DOWN and an OK turn a toggle (Wi-Fi, the access point). A frame before and after the press says where the ring
        went (ring_place); anywhere but `allowed`, the walk goes Home with nothing more pressed and raises WalkError.
        `before`: a frame of the glass as it is, already taken. A first press on a card's foot button allows "mixed":
        its ring reaches past FOOTER_TOP, from above it, where a footer tile's ring lies wholly below it."""
        self.ring_n = getattr(self, "ring_n", 0) + 1
        frames = os.path.join(self.work, "rings")
        os.makedirs(frames, exist_ok=True)
        base = os.path.join(frames, "%03d_%s_%s" % (self.ring_n, rid, which))
        if before is None:
            before = self.take(base + "_before.png")
        self.key(which, n)
        after = self.take(base + "_after.png")
        place = ring_place(before, after) if before is not None and after is not None else "unseen"
        if place not in allowed:
            self.home()
            raise WalkError("%s: `key %s` put the ring on %s, not a row; nothing more pressed" % (rid, which, place))

    def list_empty(self, rid, frames):
        """Whether `rid` has no row, by the ring check; Home is on top after it, with nothing pressed."""
        place, _ = self.ring_check(rid, frames)
        self.home()
        if place not in ("row", "footer"):
            raise WalkError("the first press on %s rang %s, neither a row nor the footer" % (rid, place))
        return place == "footer"

    def empty_list(self, rid, cap, scratch):
        """Deletes every row of Notes or To-dos through its own actions sheet until the ring check finds it empty.
        Both sheets put Delete fourth — Notes: Open, Follow up, Make it a to-do, Delete (notes.cpp OnOpen); To-dos:
        Open, Follow up, Mark complete, Delete (todos.cpp OnOpen) — and the dialog opens on Cancel, Delete after it
        (timeline_page.cpp OpenDeleteDialog; dialog.cpp). Stops at a refused delete or one that changed nothing."""
        deleted, last = 0, None
        for n in range(cap + 1):
            self.check_panic()
            place, plain = self.ring_check(rid, os.path.join(scratch, "%s_%02d" % (rid, n)))
            if place == "footer":
                self.home()  # the ring rests on Settings' tile: no OK here
                return deleted
            if place != "row":
                raise WalkError("cleanup: the first press on %s rang %s, neither a row nor the footer" % (rid, place))
            digest = band_digest(plain)
            if digest == last:
                raise WalkError("cleanup: %s shows the same rows after delete %d: the delete was refused"
                                % (rid, deleted))
            last = digest
            mark = self.b.mark()
            self.key("ok")       # the actions sheet, ringed on Open
            self.key("down", 3)  # Delete, the fourth action
            self.key("ok")       # "Delete this note?" or "Delete this to-do?", ringed on Cancel
            self.key("down")     # Delete
            self.key("ok")       # deletes
            refused = self.b.wait(DELETE_REFUSED, mark, self.T.quiet)
            if refused:
                raise WalkError("cleanup: the card refused %s's delete %d: %s" % (rid, deleted + 1, refused.line))
            deleted += 1
            self.say("  %s: deleted %d" % (rid, deleted))
        raise WalkError("cleanup: %s still has rows after %d deletes" % (rid, cap))

    def cleanup(self):
        self.say("CLEANUP: every row of Notes (notes and ideas), then of To-dos, by their own Delete")
        before = self.recount("before cleanup") if self.a.reset else None
        scratch = os.path.join(self.work, "cleanup")
        os.makedirs(scratch, exist_ok=True)
        deleted = {}
        for rid, counted in (("notes", "notes_and_ideas"), ("todos", "todos")):
            cap = before[counted] + 2 if before and counted in before else self.a.cleanup_max
            deleted[rid] = self.empty_list(rid, cap, scratch)
        # A follow-up is a note, an idea or a to-do with its pin: with both lists empty, none is left.
        followups_empty = self.list_empty("followups", os.path.join(scratch, "followups"))
        self.state["cleanup"] = {"deleted": deleted, "card_before": before, "frames": repo_path(scratch),
                                 "followups_empty": followups_empty}
        self.save_state()
        self.check_panic()
        if not followups_empty:
            raise WalkError("cleanup: Notes and To-dos are empty but Follow-ups still has a row")
        self.say("cleanup: %d notes and ideas, %d to-dos deleted; Notes, To-dos and Follow-ups are empty"
                 % (deleted["notes"], deleted["todos"]))

    # --- the tour ----------------------------------------------------------------------------------------------------

    def tour(self):
        self.say("TOUR: a day with FolloUp")
        g = self.gemini_ready()
        if not g.get("ready"):
            raise WalkError("Gemini is not ready (network %s, check %s): nothing would be transcribed"
                            % (g.get("network"), g.get("check")))
        start = STEPS.index(self.a.tour_from) if self.a.tour_from else 0
        if start == 0:  # a whole tour: this run's frames and captions alone
            self.state["tour"] = {"shots": {}, "recordings": []}
        tour = self.state.setdefault("tour", {})
        tour.setdefault("recordings", [])
        tour.setdefault("shots", {})
        names = {"%02d_%s.png" % (n, k) for k, (n, _) in SHOTS.items()}
        stale = sorted(x for x in os.listdir(self.out) if re.match(r"^\d\d_.+\.png$", x) and x not in names)
        tour["stale_files"] = stale  # an earlier run's frames under numbers this list no longer gives; never deleted
        if stale:
            self.say("  frames from an earlier numbering, left as they are: %s" % ", ".join(stale))
        if start == 0:
            # Follow-ups must start empty, or its frames show an earlier run's pins: the cleanup deletes the pinned
            # recordings with the rest. Checked by the ring alone, nothing pressed.
            empty = self.list_empty("followups", os.path.join(self.work, "tour_followups"))
            tour["followups_empty_at_start"] = empty
            if not empty:
                self.errors.append("tour: Follow-ups is not empty at the start (run the cleanup first)")
                self.say("  ERROR: Follow-ups is not empty at the start")
        for step in STEPS[start:]:
            self.say("step %s" % step)
            failed = False
            try:
                getattr(self, "step_" + step)()
                self.check_panic()
            except WalkError as e:
                failed = True
                self.errors.append("tour %s: %s" % (step, e))
                self.say("  ERROR: %s" % e)
                if not self.b.panics and not self.b.dead:
                    try:
                        self.home()
                    except (WalkError, Stop):
                        pass
            tour["last_step"] = step
            self.save_state()
            # A recording missing leaves every later frame showing the wrong lists; a panic, a board in a state
            # unknown: either ends the tour. A step that could not ring a row ends only itself.
            if failed and (step in RECORDING_STEPS or self.b.panics or self.b.dead):
                tour["ended_at"] = step
                self.save_state()
                raise WalkError("the tour ended at %s" % step)

    def tour_clip(self, kind, phrase, shots=()):
        rec = self.record(kind, phrase, self.mac.voice(self.clip_n), shots)
        self.tell(rec)
        self.state["tour"]["recordings"].append(rec)
        self.check_panic()
        if rec.get("outcome") != "saved":
            raise WalkError("the %s was %s" % (kind, rec.get("outcome")))
        if rec.get("transcribe") != "saved":  # the frames' captions say each clip was transcribed
            raise WalkError("the %s's transcription: %s" % (kind, rec.get("transcribe")))

    def step_home_start(self):
        self.fresh("notes")  # a one-bit frame of Home: a reset's first frame may be grey
        self.home()
        self.snap("home_start")

    def step_clips_1(self):
        self.home()
        # The note gives the sheet and the transcript's toast, with no shot in flight when the toast goes up; the
        # to-do gives its sheet on To-do and "Transcribing…", which stands until its own outcome.
        shots = {0: ("save_sheet", "transcript_saved"), 1: ("save_as_todo", "transcribing")}
        for n, (kind, phrase) in enumerate(TOUR_CLIPS_1):
            self.tour_clip(kind, phrase, shots.get(n, ()))

    def step_hey_sticky(self):
        for phrase, shoot in zip(TOUR_HANDS_FREE, ("recording", "sheet")):
            rec = self.hands_free(phrase, shoot)
            self.tell(rec)
            self.state["tour"]["recordings"].append(rec)
            self.check_panic()
            if rec.get("outcome") != "saved":
                raise WalkError("the hands-free note was %s" % rec.get("outcome"))
            if rec.get("transcribe") != "saved":
                raise WalkError("the hands-free note's transcription: %s" % rec.get("transcribe"))

    def step_clips_2(self):
        self.home()
        for kind, phrase in TOUR_CLIPS_2:
            self.tour_clip(kind, phrase)

    def step_home_counts(self):
        self.fresh("notes")
        self.home()
        self.snap("home_counts")

    def step_notes(self):
        self.fresh("notes")
        plain = self.snap("notes")
        self.press_on_row("notes", "ok", before=plain)  # rings the newest note
        self.key("ok")    # its actions, ringed on Open
        self.snap("note_actions")
        self.key("down")  # Follow up
        self.key("ok")
        self.snap("note_followed")

    def step_todos(self):
        self.fresh("todos")
        plain = self.snap("todos")
        self.press_on_row("todos", "ok", before=plain)  # rings the newest to-do
        self.press_on_row("todos", "down")              # the one before it; with one to-do, the footer's Settings
        self.key("ok")       # its actions, ringed on Open
        self.key("down", 2)  # Mark complete: Open, Follow up, Mark complete, Delete
        self.snap("todo_actions")
        self.key("ok")
        self.snap("todo_complete")
        self.follow_up_newest("To-do")

    def step_followups(self):
        self.fresh("followups")
        self.snap("followups")

    def step_details(self):
        self.fresh("notes")
        self.press_on_row("notes", "ok")  # rings the newest note
        self.key("ok")  # its actions, ringed on Open
        self.key("ok")  # Open: Details
        self.snap("details")

    def step_summary(self):
        self.fresh("summary")  # no frame yet: what it shows first is a summary kept on the card from before
        self.key("ok")     # rings the segment's Notes
        self.key("up", 6)  # past the footer's five, wrapping, to Summarize
        start = self.key("ok")
        hit = self.b.wait(SUMMARY, start, self.T.summary)
        if hit is None:
            raise WalkError("no summary's outcome in %.0f s" % self.T.summary)
        self.state["tour"]["summary"] = {"kind": hit.m.group(1), "outcome": hit.m.group(2),
                                         "error": hit.m.group(3) or ""}
        if hit.m.group(2) != "summarized":  # frame 17's caption says a summary was made
            raise WalkError("the summary %s: %s" % (hit.m.group(2), hit.m.group(3) or "no reason"))
        self.settle(hit.index)
        self.snap("summary")

    def step_vibe(self):
        self.fresh("vibe-check")
        plain = self.snap("vibe_check")
        # rings Refresh, where Vibe check opens; with no idea to show, the footer's Settings
        self.press_on_row("vibe-check", "ok", before=plain, allowed=("row", "mixed"))
        self.key("ok")  # another idea
        self.snap("vibe_check_another")

    def step_sticky(self):
        self.fresh("followups")
        self.press_on_row("followups", "ok")  # rings the first follow-up: with none, the Sticky has none to show
        self.key("up", 2)  # wraps to Home's tile, then the Sticky's
        self.key("ok")
        self.snap("sticky")
        self.home()

    def step_settings(self):
        self.fresh("settings")
        self.snap("settings")
        self.fresh("settings.time")
        self.snap("time")
        self.home()

    def step_lock(self):
        self.home()
        sent = self.key("double", settle=False)
        hit = self.b.wait(LOCKED, sent, self.T.reply)
        if hit is None:
            raise WalkError("`key double` did not lock")
        self.settle(hit.index)
        self.snap("lock")
        sent = self.key("double", settle=False)
        hit = self.b.wait(UNLOCKED, sent, self.T.reply)
        if hit is None:
            raise WalkError("the second `key double` did not unlock")
        self.settle(hit.index)

    def step_home_end(self):
        self.fresh("notes")
        self.home()
        self.snap("home_end")

    # --- the stress test ---------------------------------------------------------------------------------------------

    def heap(self):
        sent = self.b.send("heap")
        hit = self.b.wait(HEAP, sent, self.T.reply)
        if hit is None:
            raise WalkError("`heap` did not answer")
        free, largest, least, since, pfree, plargest = hit.m.groups()
        return {"free": int(free), "largest": int(largest), "least": int(least), "since": since,
                "psram_free": int(pfree), "psram_largest": int(plargest)}

    def stacks(self):
        sent = self.b.send("stacks")
        end = self.b.wait(STACKS_END, sent, self.T.reply)
        if end is None:
            raise WalkError("`stacks` did not answer")
        lines = [x for _, x in self.b.since(sent)[:end.index - sent + 1]]
        return {m.group(1): int(m.group(2)) for m in (STACK.search(x) for x in lines) if m}

    def stress(self):
        a, T = self.a, self.T
        g = self.gemini_ready()
        if not g.get("ready"):
            raise WalkError("Gemini is not ready (network %s, check %s): the stress clips would not be transcribed"
                            % (g.get("network"), g.get("check")))
        prior = self.state.get("stress", {}) if a.resume else {}
        n = prior.get("clips", 0)
        counts = dict(prior.get("counts", {"Note": 0, "To-do": 0, "Idea": 0, "followups": 0}))
        s = {"clips": n, "counts": counts, "steps": prior.get("steps", []), "records": prior.get("records", [])[-50:],
             "routes": prior.get("routes", {}), "route_answers": prior.get("route_answers", {}),
             "transcribe_s": prior.get("transcribe_s", []),
             "save_ms": prior.get("save_ms", []), "failures": prior.get("failures", {}),
             "gemini_limit_errors": prior.get("gemini_limit_errors", 0), "not_kept": prior.get("not_kept", 0),
             "followup_ms": prior.get("followup_ms", []), "runs": prior.get("runs", 0) + 1,
             # What a run's own window gives, kept per run: a resume summarizes only the lines it read.
             "earlier_runs": prior.get("earlier_runs", []) + ([{k: prior[k] for k in RUN_WINDOW if k in prior}]
                                                              if prior.get("stopped") else [])}
        self.state["stress"] = s
        csv_path = a.csv or os.path.join(self.work, "stress.csv")  # the readings in build/; their summary in walk.json
        s["csv"] = repo_path(csv_path)
        fresh = not (a.resume and os.path.exists(csv_path))
        f = open(csv_path, "a" if not fresh else "w", newline="")
        w = csv.writer(f)
        if fresh:
            w.writerow(["t_s", "clip", "notes", "todos", "ideas", "followups", "event", "name", "value", "detail"])
        t0 = time.time()
        first = self.b.mark()

        def row(event, name, value, detail=""):
            w.writerow([round(time.time() - t0, 1), n, counts["Note"], counts["To-do"], counts["Idea"],
                        counts["followups"], event, name, value, detail])
            f.flush()

        self.say("STRESS: up to %d clips or %.0f minutes, from clip %d" % (a.max, a.minutes, n + 1))
        reason, kind_of = None, "limit"
        self.b.send("heap mark")
        self.b.wait(HEAP_MARK, first, T.reply)
        self.in_stress = True
        try:
            self.home()
            self.checkpoint(n, s, row, shots=n == 0)
            quiet_run = 0
            while True:
                if n >= a.max:
                    raise Stop("reached --max, %d clips" % a.max)
                if time.time() - t0 >= a.minutes * 60:
                    raise Stop("reached --minutes, %.0f minutes" % a.minutes)
                n += 1
                kind = KINDS[(n - 1) % 3]
                rec = self.record(kind, stress_phrase(n, kind), self.mac.voice(n))
                rec["n"] = n
                s["records"] = (s["records"] + [rec])[-50:]
                self.check_panic()
                if rec["outcome"] == "not saved":
                    raise Stop("clip %d's save failed: %s" % (n, rec.get("why")))
                if rec["outcome"] == "not kept":
                    s["not_kept"] += 1
                    quiet_run += 1
                    row("clip", kind, 0, "not kept: %s %s" % (rec.get("phase"), rec.get("code")))
                    self.say("clip %d %s: not kept (%s)" % (n, kind, rec.get("code")))
                    if quiet_run >= 3:
                        raise Stop("three clips in a row not kept (%s): the microphone hears nothing" % rec.get("code"))
                    continue
                quiet_run = 0
                counts[kind] += 1
                s["save_ms"].append(rec["save_ms"])
                tr = rec.get("transcribe")
                if tr == "never ended":
                    raise Stop("clip %d's transcription never ended in %.0f s" % (n, T.transcribe))
                if tr == "saved":
                    s["transcribe_s"].append(rec["transcribe_s"])
                elif tr:
                    code = rec.get("error") or ("http %s" % rec.get("http")) if tr == "not saved" else tr
                    s["failures"][code] = s["failures"].get(code, 0) + 1
                row("clip", kind, rec["save_ms"], "transcribe=%s chars=%s http=%s s=%s %s" % (
                    tr, rec.get("chars"), rec.get("http"), rec.get("transcribe_s"), rec.get("error", "")))
                self.say("clip %d %s: saved in %s ms, transcribe %s%s; notes %d, to-dos %d, ideas %d, follow-ups %d"
                         % (n, kind, rec["save_ms"], tr, " in %.1f s" % rec["transcribe_s"] if tr == "saved" else "",
                            counts["Note"], counts["To-do"], counts["Idea"], counts["followups"]))
                if rec.get("error") == "RESOURCE_EXHAUSTED":
                    s["gemini_limit_errors"] += 1
                    self.say("  Gemini is at its limit: waiting %.0f s" % T.backoff)
                    time.sleep(T.backoff)
                if n % 4 == 0:
                    t1 = time.time()
                    self.follow_up_newest(kind, rec.get("saved_at"))
                    counts["followups"] += 1
                    s["followup_ms"].append(int((time.time() - t1) * 1000))
                    row("followup", kind, s["followup_ms"][-1])
                    self.check_panic()
                if n % a.every == 0:
                    self.checkpoint(n, s, row, shots=n % a.shot_every == 0)
                s["clips"] = n
                self.save_state()
        except Stop as e:
            reason = str(e)
        except WalkError as e:
            reason, kind_of = "walk error: %s" % e, "error"
        except KeyboardInterrupt:
            reason, kind_of = "interrupted", "error"
        s["clips"] = n
        last = self.b.mark()
        if kind_of == "limit" and not self.b.panics and not self.b.dead:
            self.watchdog_quiet = True  # the walk has stopped: a list that froze the glass again is shot all the same
            try:
                self.home()
                self.checkpoint(n, s, row, shots=True, final=True)
            except (Stop, WalkError) as e:
                s["final_checkpoint"] = str(e)
            self.watchdog_quiet = False
        self.in_stress = False
        if a.reset and not self.b.dead:
            try:
                s["card_after"] = self.recount("after the stress test")
            except WalkError as e:
                s["card_after"] = {"error": str(e)}
        window = [x for _, x in self.b.since(first)[:last - first]]
        self.summarize(s, window, reason, kind_of, time.time() - t0)
        f.close()
        self.save_state()
        if kind_of == "error":
            self.errors.append("stress: %s" % reason)

    def check_panic(self):
        """A panic or a reset this walk did not ask for is an error in every phase, never a limit reached: the walk
        exits 1 on it, and the report prints it."""
        if self.b.panics:
            raise WalkError("the board panicked or reset unasked: %s" % self.b.panics[0][:160])
        if self.b.dead:
            raise WalkError("the port is gone: %s" % self.b.dead)
        self.check_watchdog()

    def check_watchdog(self):
        """A task watchdog report since the last look: a task held a CPU past 5 s, the glass frozen meanwhile. The board
        runs on, so the stress phase stops on it as a limit reached, its last checkpoint and frames taken; any other
        phase fails on it. Each report is acted on once, so the last checkpoint does not stop on the same one."""
        with self.b.lock:
            new = self.b.watchdogs[self.watchdogs_told:]
            self.watchdogs_told = len(self.b.watchdogs)
        if not new or self.watchdog_quiet:
            return
        what = "the task watchdog fired (%s)" % (new[0] or "no detail")
        if self.in_stress:
            raise Stop("%s: the glass froze for 5 s or more" % what)
        raise WalkError(what)

    def checkpoint(self, n, s, row, shots=False, final=False):
        a = self.a
        h = self.heap()
        st = self.stacks()
        for k in ("free", "least", "largest", "psram_free", "psram_largest"):
            row("heap", k, h[k])
        for name, free in sorted(st.items()):
            row("stack", name, free)
        step = {"clip": n, "notes": s["counts"]["Note"], "todos": s["counts"]["To-do"], "ideas": s["counts"]["Idea"],
                "followups": s["counts"]["followups"], "internal_free": h["free"], "internal_least": h["least"],
                "internal_largest": h["largest"], "psram_free": h["psram_free"], "lvgl_stack": st.get("taskLVGL"),
                "routes": {}}
        folder = os.path.join(self.out, "stress")
        for rid in ("followups", "notes", "todos", "vibe-check"):
            r = self.route(rid)
            step["routes"][rid] = r["total_ms"]
            step.setdefault("answers", {})[rid] = r["answer_ms"]
            s["routes"].setdefault(rid, []).append(r["total_ms"])
            s.setdefault("route_answers", {}).setdefault(rid, []).append(r["answer_ms"])
            row("route", rid, r["total_ms"], "answered in %d ms; first refresh line %s %d ms" % (
                r["answer_ms"], r["kind"], r["refresh_ms"]))
            if shots:
                os.makedirs(folder, exist_ok=True)
                self.take(os.path.join(folder, "clip%04d_%s.png" % (n, rid)))
            back = self.route("home")
            s["routes"].setdefault("home", []).append(back["total_ms"])
            s["route_answers"].setdefault("home", []).append(back["answer_ms"])
            row("route", "home", back["total_ms"], "from %s, answered in %d ms; first refresh line %s %d ms" % (
                rid, back["answer_ms"], back["kind"], back["refresh_ms"]))
        if shots:
            self.take(os.path.join(folder, "clip%04d_home.png" % n))
        s["steps"].append(step)
        self.say("checkpoint %d: internal free %d, low %d, largest %d; PSRAM %d; taskLVGL %s B; routes %s"
                 % (n, h["free"], h["least"], h["largest"], h["psram_free"], st.get("taskLVGL"),
                    ", ".join("%s %d ms" % kv for kv in step["routes"].items())))
        self.check_panic()
        if final:
            return
        if a.min_internal is not None and h["least"] < a.min_internal:
            raise Stop("internal RAM's low since the mark, %d B, is under --min-internal %d" % (h["least"],
                                                                                              a.min_internal))
        lvgl = st.get("taskLVGL")
        if a.min_lvgl_stack is not None and lvgl is not None and lvgl < a.min_lvgl_stack:
            raise Stop("taskLVGL's stack never used, %d B, is under --min-lvgl-stack %d" % (lvgl, a.min_lvgl_stack))

    def summarize(self, s, window, reason, kind_of, elapsed):
        refreshes = collections.defaultdict(list)
        listings = []
        for line in window:
            m = REFRESH.search(line)
            if m:
                refreshes[m.group(1)].append(int(m.group(2)))
            m = LISTS.search(line)
            if m:
                listings.append(int(m.group(5)))
        steps = s["steps"]
        s.update({
            "stopped": reason, "stop_kind": kind_of, "minutes": round(elapsed / 60, 1),
            "heap_low": {"internal_free": min((x["internal_free"] for x in steps), default=None),
                         "internal_least": min((x["internal_least"] for x in steps), default=None),
                         "internal_largest": min((x["internal_largest"] for x in steps), default=None),
                         "psram_free": min((x["psram_free"] for x in steps), default=None)},
            "lvgl_stack_low": min((x["lvgl_stack"] for x in steps if x["lvgl_stack"] is not None), default=None),
            "route_ms_spread": {rid: spread(v) for rid, v in s["routes"].items()},
            "route_answer_ms_spread": {rid: spread(v) for rid, v in s.get("route_answers", {}).items()},
            "refresh_ms": {k: spread(v) for k, v in refreshes.items()},
            "transcribe_s_spread": spread(s["transcribe_s"]),
            "save_ms_spread": spread(s["save_ms"]),
            "listing_ms": spread(listings),
            "panics": list(self.b.panics[:5]),
            "watchdogs": list(self.b.watchdogs[:5]),
        })
        self.say("stress: stopped — %s (%s), %d clips in %.1f minutes" % (reason, kind_of, s["clips"], s["minutes"]))


def report(walk, phases):
    st = walk.state
    print("\nFEATURE WALK")
    if "cleanup" in phases and "cleanup" in st:
        d = st["cleanup"]["deleted"]
        print("cleanup: %s deleted; Follow-ups empty after: %s" % (
            ", ".join("%s %d" % kv for kv in d.items()) if isinstance(d, dict) else d,
            st["cleanup"].get("followups_empty")))
    if "tour" in phases and "tour" in st:
        shots = st["tour"].get("shots", {})
        print("tour: %d of %d frames, %d recordings" % (sum(1 for v in shots.values() if v["taken"]), len(SHOTS),
                                                        len(st["tour"].get("recordings", []))))
    if "stress" in phases and "stress" in st:
        s = st["stress"]
        c = s["counts"]
        low = s.get("heap_low") or {}
        print("stress: %d clips (notes %d, to-dos %d, ideas %d, follow-ups %d); stopped: %s" % (
            s["clips"], c["Note"], c["To-do"], c["Idea"], c["followups"], s.get("stopped")))
        print("  internal low %s B, largest block low %s B, taskLVGL stack low %s B; Gemini limit errors %d" % (
            low.get("internal_least"), low.get("internal_largest"), s.get("lvgl_stack_low"),
            s.get("gemini_limit_errors", 0)))
        for rid, sp in sorted((s.get("route_ms_spread") or {}).items()):
            if sp:
                print("  route %-10s first %5d ms, last %5d ms, max %5d ms" % (rid, sp["first"], sp["last"], sp["max"]))
        if s.get("card_after"):
            print("  card after: %s" % s["card_after"])
    panics = list(walk.b.panics)
    if panics and not any("panicked or reset" in e for e in walk.errors):
        walk.errors.append("the board panicked or reset unasked, %d times" % len(panics))
    for p in panics[:5]:
        print("PANIC: %s" % p[:200])
    for d in walk.b.watchdogs[:5]:
        print("WATCHDOG: %s" % (d[:200] or "fired"))
    for e in walk.errors:
        print("ERROR: %s" % e)
    print("RESULT: %s" % ("PASS — the phases ran to their end" if not walk.errors else "FAIL — %d errors" %
                          len(walk.errors)))
    return 0 if not walk.errors else 1


def run(walk, phases):
    for phase in phases:
        try:
            getattr(walk, phase)()
        except (WalkError, Stop) as e:
            walk.errors.append("%s: %s" % (phase, e))
            walk.say("ERROR in %s: %s" % (phase, e))
            if phase == "cleanup":
                break  # the tour's frames would show the old notes
        walk.save_state()
        if walk.b.panics or walk.b.dead:
            break  # a board that panicked, reset or went away walks no further phase
    return report(walk, phases)


def build_parser():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    boardport.add_arguments(ap)
    ap.add_argument("--phases", help="any of cleanup, tour, stress, run in that order (default: tour,stress; with "
                                     "--resume, stress). The cleanup deletes every recording, so it runs only when "
                                     "named here")
    ap.add_argument("--out", default=DEFAULT_OUT, help="the frames and walk.json (default: %(default)s); stress.csv goes to --work")
    ap.add_argument("--work", default=WORK, help="the rendered phrases, the cleanup's frames and the log")
    ap.add_argument("--tour-from", choices=STEPS, help="start the tour at this step")
    ap.add_argument("--cleanup-max", type=int, default=12, help="deletes at most, with no count read (default 12)")
    ap.add_argument("--max", type=int, default=300, help="stress clips at most (default 300)")
    ap.add_argument("--minutes", type=float, default=150, help="stress minutes at most (default 150)")
    ap.add_argument("--every", type=int, default=10, help="clips between the stress readings (default 10)")
    ap.add_argument("--shot-every", type=int, default=50, help="clips between the stress frames (default 50)")
    ap.add_argument("--min-internal", type=int, default=30000, help="internal RAM's low floor, B (default 30000)")
    ap.add_argument("--min-lvgl-stack", type=int, default=512, help="taskLVGL's stack floor, B (default 512)")
    ap.add_argument("--csv", help="the stress readings (default: WORK/stress.csv; the summary goes to walk.json)")
    ap.add_argument("--resume", action="store_true",
                    help="continue the stress phase from walk.json's clip count; the stress phase alone")
    ap.add_argument("--no-reset", dest="reset", action="store_false",
                    help="never reset the board to read the card's counts")
    ap.add_argument("--voice", help="one `say -v` voice for every clip (default: this Mac's natural voices in turn)")
    ap.add_argument("--volume", type=float, default=1.0, help="afplay's volume, 0 to 1 of the Mac's own")
    ap.add_argument("--log", help="every line the board printed, redacted (default: WORK/board.log)")
    ap.add_argument("--quiet", action="store_true", help="print progress only, not the board's lines")
    ap.add_argument("--test", action="store_true", help="the selftest against a scripted Sticky, no board")
    return ap


def resolve_phases(args):
    """The phases to run, in order. The cleanup deletes every recording on the card, so no default holds it: it runs
    only when --phases names it. --resume is the stress phase alone (the person's word: the stress recordings stay)."""
    if args.resume:
        if args.phases not in (None, "stress"):
            raise SystemExit("--resume continues the stress phase alone: drop --phases %s" % args.phases)
        return ["stress"]
    phases = [p for p in (args.phases or ",".join(DEFAULT_PHASES)).split(",") if p]
    if not phases or set(phases) - set(PHASES):
        raise SystemExit("--phases takes cleanup, tour and stress: %r" % args.phases)
    return [p for p in PHASES if p in phases]


def main():
    if "--test" in sys.argv:
        return selftest()
    args = build_parser().parse_args()
    phases = resolve_phases(args)
    try:
        port = boardport.find_port(args.port)
    except SystemExit as e:
        print("no board: %s" % e)
        return 2
    os.makedirs(args.work, exist_ok=True)
    log = open(args.log or os.path.join(args.work, "board.log"), "a")
    with Lease():
        try:
            s = boardport.open_port(port, wait_s=3.0, timeout=0.2)
        except Exception as e:
            print("no board: %s" % e)
            return 2
        board = Board(s, log, None if args.quiet else (lambda x: print("    | " + x[:200], flush=True)))
        try:
            time.sleep(0.3)
            if board.wait(HEAP, board.send("heap"), 5.0) is None:
                print("no board: the console did not answer `heap`")
                return 2
            walk = Walk(board, Mac(os.path.join(args.work, "tts"), args.volume, args.voice), args, Timing(),
                        say=lambda x: print(x, flush=True))
            return run(walk, phases)
        finally:
            board.close()
            s.close()
            log.close()


# --- The selftest: a scripted Sticky ----------------------------------------------------------------------------------

class FakeSticky:
    """A Sticky that answers from a model of FolloUp's screens: the stops each screen walks, the ring that the first
    press only shows, the actions sheets and dialogs with their option order, Record's sheet, the transcription that
    holds Record, "Hey Sticky", the lock, the refresh lines, `shot`'s frames with the ring drawn where it is, `heap`,
    `stacks` and a reset's boot. It notes every press that would be dangerous (an OK on Settings, Time or Wi-Fi) and
    every hold Record would refuse, and faults can be set to test the walk's stops.

    With `scans`, it logs as a V1.0 under a scan preset does: a change drawn by quick scans logs nothing, one
    clean-up refresh line follows a burst of them, and auto-sleep's `sleep held off:` line comes on each change of what holds sleep off — an
    overlay, a recording, a toast in its dwell. A toast leaves after its dwell, on a press or with its screen, and
    `shot_delay` is how long a frame takes to come through after the word, the frame copied at the word."""

    FOOTER = ("tile:settings", "tile:wifi", "tile:time", "tile:sticky", "tile:home")
    REF = "I (1) eink_display: partial refresh: 310 ms — render 1, pack 1, latch 1, stream 1, power on 1, drive 1 (q)"
    # The task watchdog's report as the board printed it opening Notes at 71 rows, on the stress run of 2026-12-29.
    WATCHDOG = ("E (5403840) task_wdt: Task watchdog got triggered. The following tasks/users did not reset the "
                "watchdog in time:", "E (5403840) task_wdt:  - IDLE1 (CPU 1)",
                "E (5403840) task_wdt: Tasks currently running:", "E (5403840) task_wdt: CPU 0: IDLE0",
                "E (5403840) task_wdt: CPU 1: taskLVGL", "E (5403840) task_wdt: Print CPU 1 backtrace",
                "Backtrace: 0x4037A3B2:0x3FC9D580 0x40379839:0x3FC9D5A0")
    CLEANUP = "I (1) eink_display: clean-up refresh: 660 ms"
    DWELL = 0.6  # a toast's 5 s, scaled down

    def __init__(self, notes=0, todos=0, ideas=0, scans=False, shot_delay=0.0, **faults):
        self.q, self.timed, self.lock = queue.Queue(), [], threading.RLock()
        self.recs = ([self._rec("old-n%02d" % i, "Note") for i in range(notes)]
                     + [self._rec("old-t%02d" % i, "To-do") for i in range(todos)]
                     + [self._rec("old-i%02d" % i, "Idea") for i in range(ideas)])
        self.faults = faults
        self.late_answer = 1.1  # watchdog_route's answer: past the test's word bound (0.8 s), inside its route's (1.6 s)
        self.stack = [self._screen("home")]
        self.overlay, self.locked, self.transcribing, self.recording = None, False, False, False
        self.danger, self.violations, self.counter = [], [], {}
        self.saves, self.free, self.lvgl = 0, 200000, 3000
        self._rts = self._dtr = False
        self.dtr_value = False
        self.scans, self.shot_delay, self.cleanup_due = scans, shot_delay, False
        self.toast, self.held_by = None, ""  # (what it says, when its dwell ends); auto-sleep's last reason

    @staticmethod
    def _rec(rid, kind):
        return {"id": rid, "kind": kind, "pinned": False, "checked": False}

    @staticmethod
    def _screen(name):
        return {"name": name, "focus": 1 if name == "vibe-check" else 0, "ring": False}

    def count(self, what):
        self.counter[what] = self.counter.get(what, 0) + 1

    # pyserial's side
    def write(self, data):
        with self.lock:
            for word in data.decode().splitlines():
                if word.strip():
                    self.word(word.strip())
            self.hold_off()

    def flush(self):
        pass

    def readline(self):
        with self.lock:
            now = time.time()
            due = [e for e in self.timed if e[0] <= now]
            self.timed = [e for e in self.timed if e[0] > now]
            for _, fn in sorted(due, key=lambda e: e[0]):
                fn()
            self.hold_off()
        try:
            return (self.q.get(timeout=0.01) + "\n").encode()
        except queue.Empty:
            return b""

    @property
    def rts(self):
        return self._rts

    @rts.setter
    def rts(self, value):
        if self._rts and not value:
            self.later(0.05, self.boot)
        self._rts = value

    @property
    def dtr(self):
        return self._dtr

    @dtr.setter
    def dtr(self, value):
        self._dtr = value

    def emit(self, *lines):
        for line in lines:
            if self.scans and line == self.REF:
                if not self.cleanup_due:  # scans log nothing; one clean-up follows a burst of them (display.cpp)
                    self.cleanup_due = True
                    self.later(0.08, self.cleaned_up)
                continue
            self.q.put(line)

    def cleaned_up(self):
        self.cleanup_due = False
        self.q.put(self.CLEANUP)

    def later(self, delay, fn):
        self.timed.append((time.time() + delay, fn))

    def show_toast(self, says):
        self.toast = (says, time.time() + self.DWELL)

    def held(self):
        """auto_sleep.cpp HeldBy, in its order: an overlay, a recording, a toast in its dwell."""
        if self.overlay:
            return "an overlay is open"
        if self.recording:
            return "a recording"
        return "a toast" if self.toast and self.toast[1] > time.time() else ""

    def hold_off(self):
        """auto-sleep's line, logged only when what holds sleep off changes."""
        why = self.held()
        if why != self.held_by:
            self.held_by = why
            self.q.put("I (1) folloup_sleep: " + ("sleep held off: " + why if why else "sleep no longer held off"))

    # the model
    def rows(self, name):
        if name == "notes":
            return [r for r in self.recs if r["kind"] in ("Note", "Idea")]
        if name == "todos":
            return [r for r in self.recs if r["kind"] == "To-do"]
        if name == "followups":
            return [r for r in self.recs if r["pinned"]]
        return []

    def stops(self, scr):
        name = scr["name"]
        if name == "home":
            own = ["row:followups", "row:summary", "row:vibe-check", "row:notes", "row:todos"]
        elif name in ("notes", "todos", "followups"):
            own = ["rec:" + r["id"] for r in self.rows(name)]
        elif name == "summary":
            own = ["seg:notes", "seg:todos", "btn:summarize"]
        elif name == "vibe-check":
            own = ["vibe:delete", "vibe:refresh", "vibe:followup"] if any(
                r["kind"] == "Idea" and not r["pinned"] for r in self.recs) else []
        elif name == "details":
            own = ["details:back"]
        else:  # Settings, Time, Wi-Fi: every stop is one the walk must never press
            own = ["danger:%s:%d" % (name, i) for i in range(6)]
        return own + list(self.FOOTER)

    def top(self):
        return self.stack[-1]

    def push(self, name):
        self.stack.append(self._screen(name))
        if name == "details":
            self.count("details")

    def close_overlay(self):
        ov, self.overlay = self.overlay, None
        if ov and ov["type"] == "save":
            self.emit("I (1) live: record: discarded")

    def word(self, text):
        parts = text.split()
        if parts[0] == "key":
            self.key_word(parts[1], int(parts[2]) if len(parts) > 2 else 1)
        elif parts[0] == "route":
            self.route(parts[1])
        elif text == "shot":
            self.shot()
        elif text == "heap mark":
            self.emit("@heap mark ok")
        elif text == "heap":
            self.emit("@heap internal_free=%d internal_largest=%d internal_least=%d since=mark psram_free=7000000 "
                      "psram_largest=6000000" % (self.free, self.free // 2, self.free - 5000))
        elif text == "stacks":
            self.emit("@stack taskLVGL free=%d where=internal priority=5" % self.lvgl,
                      "@stack bench_console free=1600 where=internal priority=3", "@stacks end 2")
        elif parts[:2] == ["mic", "hold"]:
            self.hold(int(parts[2]))
        elif text == "wake":
            on = self.top()["name"] == "home" and not self.overlay and not self.recording
            self.emit('wake: phrase "Hey Sticky" listening %d mic 1 trial 0' % (1 if on else 0))
        elif text == "gemini":
            self.emit("I (1) live_gemini: gemini: key=stored network=1 check=ok http=200 ready=1 star=1 model=m "
                      "error=-")
        else:
            self.violations.append("unknown word " + text)

    def key_word(self, which, n):
        if which == "double":
            self.locked = not self.locked
            self.count("lock" if self.locked else "unlock")
            self.emit("key double", "I (1) folloup_lock: %s" % ("locked" if self.locked else "unlocked"),
                      self.REF.replace("partial", "full"))
            return
        last = []
        for i in range(n):
            self.emit(*last)
            last = self.press(which)
        self.emit("key %s x%d" % (which, n), *last)  # the last press's refresh comes after the answer, as on the board

    def press(self, which):
        if self.locked:
            return []
        if self.recording:
            self.violations.append("a press during a hands-free recording")
            return []
        self.toast = None  # a press takes an outcome away
        ov = self.overlay
        if ov:
            if ov["type"] == "save" and ov.get("hands_free"):
                ov["pressed"] = True
                self.count("hands-free sheet pressed")
            if which in ("up", "down"):
                ov["focus"] = (ov["focus"] + (1 if which == "down" else -1)) % len(ov["stops"])
                return [self.REF]
            return self.act_overlay()
        scr = self.top()
        stops = self.stops(scr)
        scr["focus"] = min(scr["focus"], len(stops) - 1)
        if not scr["ring"]:
            scr["ring"] = True
            return [self.REF]
        if which in ("up", "down"):
            scr["focus"] = (scr["focus"] + (1 if which == "down" else -1)) % len(stops)
            return [self.REF]
        return self.act(scr, stops[scr["focus"]])

    def act(self, scr, stop):
        kind, _, what = stop.partition(":")
        if kind == "row":
            self.push(what)
        elif kind == "rec":
            rec = next(r for r in self.recs if r["id"] == what)
            name = scr["name"]
            follow = "Remove follow-up" if rec["pinned"] else "Follow up"
            if name == "notes":
                options = ["Open", follow, "Make it a to-do", "Delete"]
            elif name == "todos":
                options = ["Open", follow, "Mark incomplete" if rec["checked"] else "Mark complete", "Delete"]
            else:
                options = ["Open", "Mark complete", "Delete"]
            self.overlay = {"type": "actions", "stops": options + ["Cancel"], "focus": 0, "rec": rec}
        elif kind == "tile":
            if what in ("settings", "wifi", "time"):
                self.stack = self.stack[:1] + [self._screen({"settings": "settings", "wifi": "settings.wifi",
                                                             "time": "settings.time"}[what])]
            elif what == "sticky":
                self.overlay = {"type": "sticky", "stops": ["sticky:words", "sticky:close"], "focus": 0}
                self.count("sticky")
            else:
                self.stack = self.stack[:1]
        elif kind == "btn":
            self.count("summarize")
            said = "failed: no_summary_source" if self.faults.get("summary_fail") else "summarized"
            self.later(0.05, lambda: self.emit("I (1) live: summary: notes %s" % said, self.REF))
        elif stop == "vibe:refresh":
            self.count("vibe refresh")
        elif stop == "vibe:followup":
            next(r for r in self.recs if r["kind"] == "Idea" and not r["pinned"])["pinned"] = True
        elif stop == "vibe:delete":
            self.violations.append("Vibe check's Delete pressed")
        elif stop == "details:back":
            self.stack.pop()
        elif kind == "danger":
            self.danger.append(stop)
        return [self.REF]

    def act_overlay(self):
        ov = self.overlay
        opt = ov["stops"][ov["focus"]]
        out = [self.REF]
        if ov["type"] == "actions":
            rec = ov["rec"]
            self.overlay = None
            if opt == "Open":
                self.push("details")
            elif opt in ("Follow up", "Remove follow-up"):
                rec["pinned"] = not rec["pinned"]
            elif opt == "Make it a to-do":
                rec["kind"] = "To-do"
            elif opt in ("Mark complete", "Mark incomplete"):
                rec["checked"] = not rec["checked"]
            elif opt == "Delete":
                self.overlay = {"type": "dialog", "stops": ["Cancel", "Delete"], "focus": 0, "rec": rec}
        elif ov["type"] == "dialog":
            self.overlay = None
            if opt == "Delete":
                if self.faults.get("delete_refused"):
                    out.append("W (1) RecordingArchive: Move to trash failed: a -> b errno=5 (I/O error)")
                else:
                    self.recs.remove(ov["rec"])
                    self.count("deleted")
                    if self.faults.get("panic_at_delete") == self.counter["deleted"]:
                        out.append("Guru Meditation Error: Core  0 panic'ed (StoreProhibited)")
        elif ov["type"] == "save":
            self.overlay = None
            if opt == "Discard":
                self.emit("I (1) live: record: discarded")
            else:
                out += self.save(opt)
        elif ov["type"] == "sticky" and opt == "sticky:close":
            self.overlay = None
        return out

    def save(self, kind):
        self.saves += 1
        if self.faults.get("save_fail_at") == self.saves:
            return ["W (1) live: record: not saved, in 40 ms: clip_write_failed"]
        rid = "20261229-1000%02d-ab%02d" % (self.saves % 60, self.saves % 100)
        if self.faults.get("list_late"):
            # The listing in flight began before the write: it ends with no change, and the one that holds the clip
            # comes later, as at 110 recordings on the board.
            def listed(rec=self._rec(rid, kind)):
                self.recs.insert(0, rec)
                self.emit("I (1) live: lists: Follow-ups 1 days, Notes 1 days, To-dos 1 days, Vibe check's ideas 2, "
                          "listed in 400 ms, changed 0x6, drawn", self.REF)
            self.later(0.8, listed)  # after the transcript (0.3 s), as the board's came after it
            self.transcribing = True
            self.show_toast("Recording saved")
            self.later(0.3, self.transcribed)
            return ["I (1) RecordingSession: Transcription decision: clip_saved=1 gemini_ready=1 should_transcribe=1",
                    "I (1) live: record: saved in 150 ms, id %s" % rid, self.REF,
                    "I (1) live: lists: Follow-ups 1 days, Notes 1 days, To-dos 1 days, Vibe check's ideas 2, listed "
                    "in 5000 ms, changed 0x0"]
        self.recs.insert(0, self._rec(rid, kind))
        self.free -= self.faults.get("heap_step", 100)
        self.lvgl -= self.faults.get("lvgl_step", 0)
        self.transcribing = True
        self.show_toast("Recording saved")  # its row says "Transcribing…" until the outcome
        if not self.faults.get("transcribe_never"):
            self.later(0.3, self.transcribed)
        if self.faults.get("panic_at") == self.saves:
            self.later(0.02, lambda: self.emit("Guru Meditation Error: Core  1 panic'ed (LoadProhibited)"))
        if self.faults.get("watchdog_at") == self.saves:
            self.later(0.02, lambda: self.emit(*self.WATCHDOG))
        return ["I (1) RecordingSession: Transcription decision: clip_saved=1 gemini_ready=1 should_transcribe=1",
                "I (1) live: record: saved in 150 ms, id %s" % rid, self.REF,
                "I (1) live: lists: Follow-ups 1 days, Notes 1 days, To-dos 1 days, Vibe check's ideas 2, listed in "
                "%d ms, changed 0x7, drawn" % (20 + self.saves)]

    def transcribed(self):
        self.transcribing = False
        if self.faults.get("limit_at") == self.saves:
            self.emit("W (1) transcribe: transcription failed: http 429 RESOURCE_EXHAUSTED: quota",
                      "I (1) live: transcribe: not saved, 0 characters, http 429, RESOURCE_EXHAUSTED", self.REF)
            return
        self.show_toast("Transcript saved")
        self.emit("I (1) transcribe: transcript ready: 42 characters, http 200, wav 9 bytes, clip 3000 ms, upload "
                  "300 ms, total 2100 ms", "I (1) live: transcribe: saved, 42 characters, http 200", self.REF)

    def hold(self, ms):
        self.emit("mic: holding %d ms" % ms)
        if self.overlay or self.locked:
            self.violations.append("a hold with an overlay open")
            self.emit("mic: held %d ms" % ms)
        elif self.transcribing:
            self.violations.append("a hold while a transcription runs")
            self.emit("W (1) live: record: not started: Wait for the transcription to finish", "mic: held %d ms" % ms)
        elif self.faults.get("quiet"):
            self.emit("I (1) RecordingService: Recording started: mode=fresh",
                      "I (1) live: record: failed, 800 ms, 12800 samples, recording_too_quiet", "mic: held %d ms" % ms)
        else:
            self.emit("I (1) RecordingService: Recording armed",
                      "I (1) RecordingService: Recording started: mode=fresh",
                      "I (1) live: record: awaiting_tag_selection, %d ms, %d samples" % (ms - 1200, (ms - 1200) * 16),
                      "mic: held %d ms" % ms)
            self.overlay = {"type": "save", "stops": ["Note", "To-do", "Idea", "Discard"], "focus": 0}
            self.emit(self.REF)

    def hear_wake(self):
        with self.lock:
            if self.top()["name"] == "home" and not self.overlay and not self.transcribing:
                self.recording = True
                self.emit("I (1) folloup_record: hands-free starts: the wake word was heard", self.REF)
                self.hold_off()

    def played(self):
        with self.lock:
            if self.recording:
                self.later(0.4, self.hands_free_ends)  # the phrase, then the pause that ends it

    def hands_free_ends(self):
        self.recording = False
        self.emit("I (1) folloup_record: hands-free ends: pause, swing floor 100 loudest 2400",
                  "I (1) live: record: awaiting_tag_selection, 4000 ms, 64000 samples")
        self.overlay = {"type": "save", "stops": ["Note", "To-do", "Idea", "Discard"], "focus": 0, "hands_free": True}
        self.emit(self.REF)
        self.later(0.6, self.save_by_itself)

    def save_by_itself(self):
        ov = self.overlay
        if not ov or ov["type"] != "save" or not ov.get("hands_free"):
            return
        if ov.pop("pressed", False):
            self.later(0.6, self.save_by_itself)
            return
        self.overlay = None
        self.count("self-saved")
        self.emit("I (1) folloup_record: the hands-free save sheet saves as Note by itself", *self.save("Note"))

    def route(self, rid):
        name = rid
        self.toast = None  # it goes with its screen
        if self.overlay:
            self.close_overlay()
        stuck = self.faults.get("stuck_route")
        if name == "home":
            changed = len(self.stack) > 1
            self.stack = self.stack[:1]
            self.emit("@route home ok depth=1", *([self.REF] if changed else []))
        elif name == "back":
            self.stack = self.stack[:-1] or self.stack[:1]
            self.emit("@route back ok depth=%d" % len(self.stack), self.REF)
        else:
            self.push(name)
            lines = ["@route %s ok depth=%d" % (name, len(self.stack))]
            if not (stuck and stuck[0] == name and self.saves >= stuck[1]):
                lines.append(self.REF)
            if self.faults.get("watchdog_mute") == name:  # the watchdog's report, and no answer within the bound
                self.emit(*self.WATCHDOG)
            elif self.faults.get("watchdog_route") == name:
                # A list that freezes the glass at every open: the watchdog's report, then the answer late, past a
                # word's bound, as the board's came about 7 s after its push.
                self.emit(*self.WATCHDOG)
                self.later(self.late_answer, lambda: self.emit(*lines))
            else:
                self.emit(*lines)

    def boot(self):
        self.stack = [self._screen("home")]
        self.overlay, self.locked, self.transcribing, self.recording = None, False, False, False
        self.toast, self.held_by = None, ""
        self.count("boot")
        notes = len(self.rows("notes"))
        self.emit("ESP-ROM:esp32s3-20210327", "rst:0x1 (POWERON),boot:0x8 (SPI_FAST_FLASH_BOOT)",
                  "I (300) live: card mounted; %d recordings (%d notes, %d to-dos, %d done, %d follow-ups), checked in "
                  "%d ms" % (len(self.recs), notes, len(self.rows("todos")), sum(r["checked"] for r in self.recs),
                             len(self.rows("followups")), 40 + len(self.recs)),
                  "I (310) live: lists: Follow-ups 0 days, Notes 1 days, To-dos 1 days, Vibe check's ideas 0, "
                  "listed in 12 ms","I (311) wifi:connected with SecretNet, aid = 3, channel 6",
                  "I (312) live_wifi: join landed: SecretNet", self.REF.replace("partial", "full"),
                  "I (900) bench_console: console ready: key, sound, shot, help")

    def frame(self):
        """The glass as the native 800 x 480 one-bit frame: a mark for the screen, a mark for each row, the ring, and
        a mark for each brief thing a tour frame must catch (MARKS)."""
        frame = bytearray(b"\xff" * (480 * STRIDE))

        def black(x0, y0, x1, y1):
            for x in range(x0, x1):
                for y in range(y0, y1):
                    nx = 799 - y
                    frame[x * STRIDE + (nx >> 3)] &= ~(0x80 >> (nx & 7)) & 0xFF

        scr = self.top()
        black(0, 10, 10 + 20 * (sum(map(ord, scr["name"])) % 20), 20)
        for i, r in enumerate(self.rows(scr["name"])[:7]):
            black(20, 120 + i * 80, 30 + sum(map(ord, r["id"])) % 40, 130 + i * 80)
        if self.overlay:
            f = self.overlay["focus"]
            black(20, 380 + f * 60, 460, 384 + f * 60)
        elif scr["ring"]:
            stops = self.stops(scr)
            stop = stops[min(scr["focus"], len(stops) - 1)]
            if stop in self.FOOTER:
                j = self.FOOTER.index(stop)
                black(96 + j * 76, 712, 166 + j * 76, 716)
            else:
                i = min(scr["focus"], 6)
                black(12, 112 + i * 80, 468, 116 + i * 80)
        shown = {"saved toast": bool(self.toast and self.toast[0] == "Recording saved"
                                     and self.toast[1] > time.time()),
                 "transcript toast": bool(self.toast and self.toast[0] == "Transcript saved"
                                          and self.toast[1] > time.time()),
                 "recording": self.recording,
                 "hands-free sheet": bool(self.overlay and self.overlay.get("hands_free"))}
        for what, on in shown.items():
            if on:
                x, y = self.MARKS[what]
                black(x - 40, y - 5, x + 40, y + 5)
        return bytes(frame)

    # Each brief thing's mark, its centre in portrait pixels: clear of the rows, the ring and an overlay's ring.
    MARKS = {"saved toast": (240, 605), "transcript toast": (340, 605), "recording": (240, 655),
             "hands-free sheet": (340, 655)}

    def shot(self):
        if self.locked:
            self.emit("@shot none")  # the lock screen's frame as a grey one: the walk records it untaken
            return
        frame = self.frame()  # copied at the word, sent after it
        text = base64.b64encode(frame).decode()
        lines = (["@shot begin 800 480 mono1"] + ["@shot " + text[i:i + 64] for i in range(0, len(text), 64)]
                 + ["@shot end %d %08x" % (len(frame), zlib.crc32(frame) & 0xFFFFFFFF)])
        if self.shot_delay:
            self.later(self.shot_delay, lambda: self.emit(*lines))
        else:
            self.emit(*lines)


class FakeMac:
    """This Mac's voice for the selftest: "Hey Sticky" and the phrase reach the scripted Sticky at once."""

    def __init__(self, fake):
        self.fake, self.wake_voices, self.said = fake, ["Karen", "Moira"], []

    def voice(self, n):
        return "Samantha"

    def render(self, phrase, voice):
        self.said.append(phrase)
        return "phrase.aiff", 2400

    def play(self, path):
        self.fake.played()
        return self

    def wait(self):
        pass

    def say(self, voice, text):
        if text == WAKE_PHRASE:
            self.fake.hear_wake()


def selftest():
    from pngio import read_png
    checks = []

    def check(name, ok):
        checks.append((name, bool(ok)))
        print("%s  %s" % ("ok  " if ok else "FAIL", name), flush=True)

    # The parsers and the guards.
    check("Wi-Fi's own lines keep only their tag", redact("I (5) wifi:connected with Home, aid = 3") ==
          "I (5) wifi: <redacted>")
    check("a network's name inside another line is redacted",
          "Home" not in redact('W (5) live: wifi: radio=1 ssid="Home" ip=10.0.0.2 saved="Home"'))
    check("an ordinary line is left alone", redact("I (9) live: record: saved in 3 ms, id x") ==
          "I (9) live: record: saved in 3 ms, id x")
    check("the never list holds", all(REFUSED_WORDS.match(w) for w in (
        "key chord", "welcome unset", "sleep chip", "wifi", "gemini key abc", "gemini forget", "clock set 2026")))
    check("the walk's own words pass", not any(REFUSED_WORDS.match(w) for w in (
        "key ok", "key double", "route notes", "shot", "heap", "stacks", "mic hold 4000", "wake", "gemini")))
    check("no tour or stress phrase is near the wake phrase",
          not any(WAKE_LIKE.search(p) for _, p in TOUR_CLIPS_1 + TOUR_CLIPS_2) and not any(
              WAKE_LIKE.search(p) for p in TOUR_HANDS_FREE) and not any(
              WAKE_LIKE.search(stress_phrase(n, k)) for n in range(1, 301) for k in KINDS))
    check("the shots are numbered 1 to %d with no gap" % len(SHOTS),
          [n for n, _ in SHOTS.values()] == list(range(1, len(SHOTS) + 1)))
    said = [stress_phrase(n, KINDS[(n - 1) % 3]) for n in range(1, 301)]
    check("no two of --max's 300 stress phrases are the same", len(set(said)) == 300)
    check("every stress phrase is short and starts with a capital", all(
        len(p.split()) <= 16 and p[0].isupper() for p in said))
    check("a network's name with spaces is redacted to the line's end",
          redact("I (5) live: join: ssid=My Home Net channel=6") == "I (5) live: join: ssid=<redacted>")
    phases_of = lambda *a: resolve_phases(build_parser().parse_args(list(a)))  # noqa: E731
    check("the cleanup runs only when --phases names it", phases_of() == ["tour", "stress"] and
          phases_of("--phases", "stress,cleanup") == ["cleanup", "stress"])
    check("--resume is the stress phase alone", phases_of("--resume") == ["stress"] and
          phases_of("--resume", "--phases", "stress") == ["stress"])
    try:
        phases_of("--resume", "--phases", "cleanup,stress")
        resume_cleanup = "ran"
    except SystemExit:
        resume_cleanup = "refused"
    check("--resume with the cleanup is refused", resume_cleanup == "refused")
    m = TRANSCRIBED.search("I (9) live: transcribe: not saved, 0 characters, http 429, RESOURCE_EXHAUSTED")
    check("a transcription's refusal parses", m and m.groups() == ("not saved", "0", "429", "RESOURCE_EXHAUSTED"))
    m = TRANSCRIBED.search("I (9) live: transcribe: saved, 58 characters, http 200")
    check("a transcription's save parses", m and m.groups() == ("saved", "58", "200", None))
    m = CARD.search("I (3) live: card mounted; 12 recordings (10 notes, 2 to-dos, 0 done, 1 follow-ups), "
                    "checked in 4 ms")
    check("the boot's card line parses", m and m.group(2) == "12" and m.group(3) == "10" and m.group(7) == "4")
    m = CARD.search("I (3) live: card mounted; 0 recordings (0 notes, 0 to-dos, 0 done, 0 follow-ups), "
                    "not checked in 9 ms")
    check("and so does that of a card not checked", m and m.group(7) == "9")
    m = LISTS.search("I (3) live: lists: Follow-ups 2 days, Notes 3 days, To-dos 1 days, Vibe check's ideas 4, "
                     "listed in 87 ms, changed 0x3, drawn")
    check("a listing's line parses", m and m.group(4) == "4" and m.group(5) == "87")
    check("a summary's outcome parses", SUMMARY.search("I (1) live: summary: todos failed: no_summary_source").groups()
          == ("todos", "failed", "no_summary_source"))
    check("a save and a refused save both end the wait", SAVE_OUTCOME.search("live: record: saved in 3 ms, id a") and
          SAVE_OUTCOME.search("W (1) live: record: not saved, in 40 ms: clip_write_failed"))
    check("the stop line is not the save line", not RECORD_STOPPED.search("I (1) live: record: saved in 312 ms, id x"))
    fake = FakeSticky(notes=2)
    fake.shot()
    lines = [fake.q.get() for _ in range(fake.q.qsize())]
    status, frame = parse_shot(lines)
    check("a frame comes through `@shot` whole", status == "ok" and frame == fake.frame())
    check("a damaged frame is told", parse_shot(lines[:3] + [lines[3][:20] + "I (1) x" + lines[3][20:]] +
                                                lines[4:])[0] == "damaged")
    check("a grey frame is told", parse_shot(["@shot none"]) == ("none", None))
    plain = to_portrait(fake.frame())
    fake.stack[-1]["ring"] = True
    on_row = to_portrait(fake.frame())
    fake.stack[-1]["focus"] = 5  # the footer's first tile, past Home's five rows
    on_footer = to_portrait(fake.frame())
    check("a ring on a row is found in the window", ring_place(plain, on_row) == "row")
    check("a ring on a footer tile is found in the footer", ring_place(plain, on_footer) == "footer")
    check("no change is told", ring_place(plain, plain) == "none")
    w = 480 * 3
    paged = bytearray(on_row)
    paged[679 * w:695 * w] = bytes(16 * w)  # the pager's "2 of 3", above the footer
    check("a ring on a row with the pager turned is a row", ring_place(plain, bytes(paged)) == "row")
    check("spread", spread([3, 1, 2]) == {"count": 3, "median": 2, "min": 1, "max": 3, "first": 3, "last": 2})

    def walk_on(fake, out, *extra):
        args = build_parser().parse_args(["--out", out, "--work", os.path.join(out, "work")] + list(extra))
        board = Board(fake)
        return Walk(board, FakeMac(fake), args, Timing(fast=True), say=lambda x: None), board

    def exits(fn):
        try:
            fn()
        except (WalkError, Stop) as e:
            return str(e)
        return None

    root = tempfile.mkdtemp(prefix="feature_walk_test_")
    try:
        # The three phases in order on one scripted Sticky that logs as a V1.0 under a scan preset does (scans,
        # auto-sleep's lines, a frame that takes a while): four old notes, three to-dos and two ideas, a note and a to-do pinned.
        fake = FakeSticky(notes=4, todos=3, ideas=2, scans=True, shot_delay=0.1)
        fake.recs[1]["pinned"] = fake.recs[5]["pinned"] = fake.recs[6]["checked"] = True
        out = os.path.join(root, "walk")
        walk, board = walk_on(fake, out, "--max", "12", "--every", "4", "--shot-every", "8")
        t = time.time()
        walk.cleanup()
        c = walk.state["cleanup"]
        check("cleanup deletes the six notes and ideas, then the three to-dos, and stops on the footer's ring",
              c["deleted"] == {"notes": 6, "todos": 3} and fake.counter.get("deleted") == 9 and not fake.recs)
        check("cleanup finds Follow-ups empty after", c["followups_empty"] is True)
        check("cleanup keeps its frames' folder as a path from the repo's root, never an absolute one",
              not os.path.isabs(c["frames"]) and c["frames"] == repo_path(os.path.join(walk.work, "cleanup")))
        check("cleanup read the card's count from a reset", c["card_before"]["notes_and_ideas"] == 6 and
              c["card_before"]["todos"] == 3 and fake.counter.get("boot") == 1)
        check("a reset's boot lines are no panic, and the network's name is not kept",
              not board.panics and not any("SecretNet" in x for _, x in board.lines))
        check("cleanup pressed nothing on Settings", not fake.danger and not fake.violations)
        with open(os.path.join(out, "07_hey_sticky_old.png"), "wb") as f:
            f.write(b"an earlier run's frame")
        walk.tour()
        names = sorted(os.listdir(out))
        notes = fake.rows("notes")
        check("the tour's recordings: five notes, three to-dos, two ideas",
              sum(r["kind"] == "Note" for r in fake.recs) == 5 and sum(r["kind"] == "Idea" for r in fake.recs) == 2
              and len(fake.rows("todos")) == 3)
        check("two notes came by \"Hey Sticky\" and saved themselves", fake.counter.get("self-saved") == 2)
        check("a note and a to-do are follow-ups", [r["kind"] for r in fake.rows("followups")] == ["Note", "To-do"]
              and notes[0]["pinned"])
        check("the second-newest to-do is complete, the newest not", [r["checked"] for r in fake.rows("todos")][:2]
              == [False, True])
        check("Details, Summarize, Refresh, the Sticky, lock and unlock each ran once", all(
            fake.counter.get(k) for k in ("details", "summarize", "vibe refresh", "sticky", "lock", "unlock")))
        check("no hold landed on a running transcription or a sheet", not fake.violations)
        check("nothing was pressed on Settings or Time", not fake.danger)
        number = {k: n for k, (n, _) in SHOTS.items()}
        check("every tour frame but the lock's is a numbered PNG", all(
            "%02d_%s.png" % (n, k) in names for k, n in number.items() if k != "lock") and
            "%02d_lock.png" % number["lock"] not in names)

        def marked(key, *what):
            """Which of FakeSticky's brief marks the tour frame `key` shows."""
            _, _, rgb = read_png(os.path.join(out, "%02d_%s.png" % (number[key], key)))
            return {w: rgb[(FakeSticky.MARKS[w][1] * 480 + FakeSticky.MARKS[w][0]) * 3] == 0 for w in what}

        check("03 caught a to-do's save while it transcribes, from its own clip",
              marked("transcribing", "saved toast", "transcript toast") == {"saved toast": True,
                                                                            "transcript toast": False})
        check("04 caught the note's transcript toast, no shot in flight before it",
              marked("transcript_saved", "transcript toast")["transcript toast"])
        check("06 caught a hands-free recording, 07 another's sheet before it saved itself",
              marked("hey_sticky_recording", "recording")["recording"] and
              marked("hey_sticky_sheet", "hands-free sheet")["hands-free sheet"])
        check("nothing was pressed on a hands-free sheet", fake.counter.get("hands-free sheet pressed", 0) == 0)
        with open(os.path.join(out, "walk.json")) as f:
            state = json.load(f)
        lock = "%02d_lock.png" % number["lock"]
        check("walk.json carries every frame's caption", len(state["tour"]["shots"]) == len(SHOTS) == 24 and
              state["tour"]["shots"][lock]["taken"] is False and not walk.errors)
        check("walk.json says Follow-ups was empty at the start and lists an earlier run's frame, kept",
              state["tour"]["followups_empty_at_start"] is True and state["tour"]["stale_files"] ==
              ["07_hey_sticky_old.png"] and os.path.exists(os.path.join(out, "07_hey_sticky_old.png")))
        check("the tour said its own phrases", [p for p in walk.mac.said[:10]] == [
            p for _, p in TOUR_CLIPS_1] + list(TOUR_HANDS_FREE) + [p for _, p in TOUR_CLIPS_2])
        walk.stress()
        s = walk.state["stress"]
        check("stress records twelve clips in turn", s["clips"] == 12 and s["counts"] == {
            "Note": 4, "To-do": 4, "Idea": 4, "followups": 3})
        check("every fourth clip is a follow-up", len(fake.rows("followups")) == 5)
        check("it stops at --max, as a limit", s["stopped"].startswith("reached --max") and s["stop_kind"] == "limit")
        check("its readings: four checkpoints and the last", [x["clip"] for x in s["steps"]] == [0, 4, 8, 12, 12])
        check("its frames at clip 8 and at the end", os.path.exists(os.path.join(out, "stress", "clip0008_todos.png"))
              and os.path.exists(os.path.join(out, "stress", "clip0012_home.png")))
        check("routes, their answers, refreshes, transcriptions and listings are summarized",
              s["route_ms_spread"]["notes"]["count"] == 5 and s["route_answer_ms_spread"]["notes"]["count"] == 5 and
              s["refresh_ms"]["clean-up"]["count"] > 20 and "partial" not in s["refresh_ms"] and
              s["transcribe_s_spread"]["count"] == 12 and s["listing_ms"]["count"] >= 12)
        check("the card is counted after it: the tour's ten and the twelve", s["card_after"]["recordings"] == 10 + 12)
        csv_path = os.path.join(out, "work", "stress.csv")
        with open(csv_path) as f:
            rows = list(csv.reader(f))
        check("the CSV has a row per reading, in the work folder", rows[0][0] == "t_s" and
              sum(r[6] == "clip" for r in rows) == 12 and sum(r[6] == "route" for r in rows) == 40 and
              not os.path.exists(os.path.join(out, "stress.csv")) and s["csv"] == repo_path(csv_path) and
              not os.path.isabs(s["csv"]))
        check("walk.json keeps no absolute path, so no user name reaches the repo",
              repo_path(os.path.join(REPO, "build", "x.csv")) == os.path.join("build", "x.csv") and
              repo_path("/elsewhere/home/someone/work/x.csv") == "x.csv")
        check("still no hold on a transcription, no press on Settings", not fake.violations and not fake.danger)
        # A resume carries on from walk.json's count and appends to the CSV.
        board.close()  # one reader on the scripted port, as on the board's
        walk2, board2 = walk_on(fake, out, "--max", "15", "--every", "4", "--shot-every", "100", "--resume",
                                "--no-reset")
        walk2.stress()
        board2.close()
        s2 = walk2.state["stress"]
        with open(csv_path) as f:
            rows2 = list(csv.reader(f))
        check("a resume carries on from clip 13 to 15", s2["clips"] == 15 and s2["counts"]["Note"] == 5 and
              s2["runs"] == 2 and sum(r[6] == "clip" for r in rows2) == 15 and rows2[0][0] == "t_s" and
              sum(r[0] == "t_s" for r in rows2) == 1)
        check("a resume keeps the first run's own stop, time and card count apart",
              len(s2["earlier_runs"]) == 1 and "reached --max" in s2["earlier_runs"][0]["stopped"] and
              "minutes" in s2["earlier_runs"][0] and "card_after" in s2["earlier_runs"][0])
        print("  (the three phases took %.0f s)" % (time.time() - t), flush=True)

        # Each stop: a fresh scripted Sticky with one fault, the stress phase alone.
        def stopped(name, *extra, **faults):
            fake = FakeSticky(ideas=1, **faults)
            walk, board = walk_on(fake, os.path.join(root, name), "--max", "30", "--every", "2", "--shot-every",
                                  "100", "--no-reset", *extra)
            walk.stress()
            board.close()
            return walk.state["stress"], walk, fake

        s, w, _ = stopped("panic", panic_at=3)
        check("a panic stops it as an error, never a limit", "panicked" in s["stopped"] and s["clips"] == 3 and
              s["stop_kind"] == "error" and w.errors and s["panics"])
        with contextlib.redirect_stdout(io.StringIO()) as buf:
            code = report(w, ["stress"])
        printed = buf.getvalue()
        check("the report prints the panic and exits 1", code == 1 and "PANIC: Guru Meditation" in printed and
              "RESULT: FAIL" in printed)
        s, w, _ = stopped("watchdog", watchdog_at=3)
        with contextlib.redirect_stdout(io.StringIO()) as buf:
            code = report(w, ["stress"])
        printed = buf.getvalue()
        check("a task watchdog stops it as a limit, its last checkpoint taken, never a panic",
              "task watchdog" in s["stopped"] and "taskLVGL" in s["stopped"] and s["stop_kind"] == "limit" and
              s["clips"] == 3 and not s["panics"] and s["watchdogs"] and "final_checkpoint" not in s and
              s["steps"][-1]["clip"] == 3 and code == 0 and "WATCHDOG:" in printed and "PANIC" not in printed)
        s, _, _ = stopped("watchdog_notes", watchdog_route="notes")
        check("a list that freezes the glass at every open is still shot in the last checkpoint",
              "task watchdog" in s["stopped"] and s["stop_kind"] == "limit" and "final_checkpoint" not in s and
              len(s["watchdogs"]) >= 2 and s["steps"][-1].get("routes", {}).get("notes") is not None)
        s, w, _ = stopped("watchdog_mute", watchdog_mute="notes")
        check("a watchdog with no route answer after it is the stop, a limit, never a walk error",
              "task watchdog" in s["stopped"] and s["stop_kind"] == "limit" and not w.errors)
        s, _, f = stopped("listlate", "--max", "8", list_late=True)
        pinned = sorted(r["id"] for r in f.recs if r["pinned"])
        check("a follow-up waits for the listing that holds its clip, so it pins that clip (pinned %s)" % pinned,
              s["clips"] == 8 and pinned == ["20261229-1000%02d-ab%02d" % (n, n) for n in (4, 8)])
        s, _, _ = stopped("heap", "--min-internal", "120000", heap_step=30000)
        check("internal RAM under its floor stops it", "internal RAM" in s["stopped"] and s["clips"] == 4)
        s, _, _ = stopped("lvgl", "--min-lvgl-stack", "2000", lvgl_step=300)
        check("taskLVGL's stack under its floor stops it", "taskLVGL" in s["stopped"] and s["clips"] == 4)
        s, _, _ = stopped("route", stuck_route=("todos", 2))
        check("a route that never refreshes stops it", "route todos never refreshed" in s["stopped"])
        s, _, _ = stopped("save", save_fail_at=2)
        check("a save that fails stops it", "save failed" in s["stopped"] and s["counts"]["Note"] == 1)
        s, _, f = stopped("never", transcribe_never=True)
        check("a transcription that never ends stops it, with no hold sent into it",
              "never ended" in s["stopped"] and s["clips"] == 1 and not f.violations)
        s, _, _ = stopped("minutes", "--minutes", "0")
        check("the time limit stops it", "--minutes" in s["stopped"] and s["clips"] == 0)
        s, _, _ = stopped("limit", "--max", "3", limit_at=2)
        check("Gemini's limit is counted and waited out", s["gemini_limit_errors"] == 1 and
              s["failures"] == {"RESOURCE_EXHAUSTED": 1} and s["clips"] == 3)
        s, w, _ = stopped("quiet", quiet=True)
        check("three clips not kept stop it", "not kept" in s["stopped"] and s["not_kept"] == 3)
        # A refused delete stops the cleanup; an empty Notes ends it at once with nothing pressed past the ring.
        w, _ = walk_on(FakeSticky(notes=2, delete_refused=True), os.path.join(root, "refused"), "--no-reset")
        check("a refused delete stops the cleanup", "refused" in (exits(w.cleanup) or ""))
        fake = FakeSticky(todos=1)
        w, _ = walk_on(fake, os.path.join(root, "empty"), "--no-reset")
        check("an empty Notes moves the cleanup on to To-dos, with nothing pressed past the ring",
              exits(w.cleanup) is None and w.state["cleanup"]["deleted"] == {"notes": 0, "todos": 1} and
              not fake.recs and not fake.danger and fake.stack[-1]["name"] == "home")
        # A short or empty list never lets an OK through to the footer: Settings would open, and a toggle turn.
        fake = FakeSticky(todos=1)
        w, _ = walk_on(fake, os.path.join(root, "short"), "--no-reset", "--tour-from", "todos")
        w.tour()
        check("with one to-do, an empty Notes, no idea and no follow-up, the tour presses nothing on Settings",
              not fake.danger and not fake.violations and all(any(("tour %s:" % step) in e for e in w.errors)
                                                            for step in ("todos", "details", "vibe", "sticky")))
        fake = FakeSticky()
        w, _ = walk_on(fake, os.path.join(root, "nofollow"), "--no-reset")
        check("a follow-up on an empty list stops at the ring", "not a row" in (exits(
            lambda: w.follow_up_newest("Note")) or "") and not fake.danger and fake.stack[-1]["name"] == "home")
        # A recording that fails ends the tour, with no step after it.
        fake = FakeSticky(save_fail_at=1)
        w, _ = walk_on(fake, os.path.join(root, "nosave"), "--no-reset")
        check("a recording step that fails ends the tour", "ended at clips_1" in (exits(w.tour) or "") and
              fake.saves == 1 and w.state["tour"]["last_step"] == "clips_1")
        # A panic in the cleanup ends the walk with exit 1, the tour never started.
        fake = FakeSticky(notes=3, panic_at_delete=2)
        w, _ = walk_on(fake, os.path.join(root, "cleanpanic"), "--no-reset")
        with contextlib.redirect_stdout(io.StringIO()) as buf:
            code = run(w, ["cleanup", "tour"])
        check("a panic in the cleanup is an error: exit 1, printed, no tour", code == 1 and fake.saves == 0 and
              "PANIC: Guru Meditation" in buf.getvalue() and fake.counter.get("deleted") == 2)
        # A panic in the tour ends it too.
        fake = FakeSticky(panic_at=1)
        w, _ = walk_on(fake, os.path.join(root, "tourpanic"), "--no-reset")
        check("a panic in the tour ends it", "ended at clips_1" in (exits(w.tour) or "") and fake.saves == 1 and
              any("panicked" in e for e in w.errors))
        # A task watchdog in the tour fails its step: a frozen glass is no frame to present.
        fake = FakeSticky(watchdog_at=1)
        w, _ = walk_on(fake, os.path.join(root, "tourwatchdog"), "--no-reset")
        check("a task watchdog in the tour fails its step", "ended at clips_1" in (exits(w.tour) or "") and
              any("task watchdog" in e for e in w.errors) and not w.b.panics)
        # A clip saved but not transcribed ends the tour: its frames' captions say it was.
        fake = FakeSticky(limit_at=1)
        w, _ = walk_on(fake, os.path.join(root, "notranscript"), "--no-reset")
        check("a clip not transcribed ends the tour", "ended at clips_1" in (exits(w.tour) or "") and
              fake.saves == 1 and any("transcription: not saved" in e for e in w.errors))
        # A summary not made fails its step, before its frame is taken.
        fake = FakeSticky(notes=2, summary_fail=True)
        w, _ = walk_on(fake, os.path.join(root, "nosummary"), "--no-reset")
        w.state.setdefault("tour", {})  # the step alone, as the tour's own loop would run it
        check("a summary not made fails its step, with no frame", "summary failed" in (exits(w.step_summary) or "")
              and not os.path.exists(os.path.join(w.out, "17_summary.png")))
        w, _ = walk_on(FakeSticky(), os.path.join(root, "never"), "--no-reset")
        check("a word on the never list is refused before it goes out", "never sends" in (exits(
            lambda: w.b.send("key chord")) or ""))
    finally:
        shutil.rmtree(root, ignore_errors=True)
    failed = [n for n, ok in checks if not ok]
    print("feature_walk selftest: %d of %d hold%s" % (len(checks) - len(failed), len(checks),
                                                      "" if not failed else " — FAIL: " + "; ".join(failed)))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
