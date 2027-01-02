#!/usr/bin/env python3
"""Stores the person's Gemini API key on the Sticky over the bench build's console, and prints only the outcome.

    python3 tests/bench/gemini_key.py [--port PORT] [--key-file FILE] [--forget]

For testing without the setup page (FOLLOUP_APP §19, Gemini's key at the bench). The person runs it once, from their own
terminal: the key comes from the environment variable GEMINI_API_KEY, else from --key-file, else from
~/.folloup/gemini_key — a file outside the repo, its first line the key (SECRETS §9) — and with none of those it asks
for the key without echoing it (getpass), as BYTE-90's set_key.py does. It is sent as the console word
`gemini key <key>`, which only the bench build has (CONFIG_FOLLOUP_BENCH_GEMINI_KEY, sdkconfig.bench). The board
keeps the key in NVS across later flashes, which never erase NVS.

A key is never judged by its shape: Google says whether it is one. The script and the board take any 1 to 128
characters of printable ASCII with no space, so only a paste gone wrong is refused (SECRETS §4).

What it prints: "key saved (N characters)", "key refused" (not 1 to 128 characters of printable ASCII with no space),
"key not saved" (NVS refused it) or "no answer" — then, once Wi-Fi is joined, whether Google accepted the key. It never
prints the key, the line it sent or any line of the board's that holds the key. A shipping build has no `gemini key`
word: it answers "unknown word" without echoing the line, and the script says to flash the bench build. --forget
erases the stored key instead. Google's answer counts only after the board says this key's check started. --selftest
checks that reading, and the rule for a key's text, with no board.
Needs pyserial (ESP-IDF's Python has it).
"""

import argparse
import getpass
import os
import re
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from boardport import add_arguments, bridge_released, find_port, open_port  # noqa: E402

DEFAULT_KEY_FILE = os.path.join(os.path.expanduser("~"), ".folloup", "gemini_key")
# gemini_service's kApiKeyMax: the longest key the board takes.
KEY_MAX = 128
REFUSED = f"key refused: not 1 to {KEY_MAX} characters of printable ASCII with no space"
# The service's line once the key is in NVS: its length only, never the key.
STORED_LENGTH = re.compile(r"gemini: key stored: (\d+) characters")
# The board's answers, in the order the script looks for them, and what the script says for each.
OUTCOMES = [
    ("gemini: key saved", "key saved"),
    ("gemini: key refused", REFUSED),
    ("gemini: key not saved", "key not saved: NVS refused it"),
    ("gemini: key forgotten", "key forgotten"),
    ("gemini: key not forgotten", "key not forgotten: NVS refused it"),
    ("gemini: unknown word", "this build has no gemini key word: flash the bench build (build-bench/) first"),
]
CHECKS = [
    ("gemini: key accepted", "Google accepted the key"),
    ("gemini: key not accepted", "Google did not accept the key"),
]
# The service's line as the stored key's own check starts (before "key saved"): an answer counts only after it, so a
# check of an earlier key that ends late is never taken for this key's.
CHECK_STARTED = "gemini: checking the key with Google"
ACCEPTED = CHECKS[0][1]
SAVED = OUTCOMES[0][1]


class Answers:
    """The board's answers to one send, read a line at a time; never keeps a line, and skips one holding the key."""

    def __init__(self, key):
        self.key = key
        self.outcome = None
        self.check = None
        self.check_started = False
        self.length = None

    def feed(self, line):
        if self.key and self.key in line:
            return  # never look at, keep or print a line that holds the key
        stored = STORED_LENGTH.search(line)
        if stored:
            self.length = int(stored.group(1))
            return
        if CHECK_STARTED in line:
            self.check_started = True
            return
        if self.outcome is None:
            for needle, said in OUTCOMES:
                if needle in line:
                    self.outcome = said
                    return
        if self.check is None and self.check_started:
            for needle, said in CHECKS:
                if needle in line:
                    self.check = said
                    return


def read_key(key_file):
    """The key and where it came from: the environment, the key file, else typed without echo."""
    key = os.environ.get("GEMINI_API_KEY", "").strip()
    if key:
        return key, "GEMINI_API_KEY"
    path = key_file or DEFAULT_KEY_FILE
    try:
        with open(path, encoding="utf-8") as f:
            return f.readline().strip(), path
    except OSError:
        if key_file:
            return "", path
    try:
        return getpass.getpass("Gemini API key (not shown): ").strip(), "what was typed"
    except EOFError:
        return "", "what was typed"


def is_key_text(key):
    """Whether `key` could be a key: 1 to KEY_MAX characters of printable ASCII with no space — the board's own rule,
    gemini_service's IsApiKeyText. Its shape is never judged."""
    return 0 < len(key) <= KEY_MAX and all("!" <= c <= "~" for c in key)


def listen(readline, answers, outcome_s, check_s):
    """Feeds the board's lines to `answers` until the outcome is in and, after a save, Google's answer: the outcome
    within `outcome_s` seconds, the answer within `check_s`. Prints nothing."""
    start = time.time()
    while True:
        elapsed = time.time() - start
        if answers.outcome is None and elapsed > outcome_s:
            return
        if answers.outcome is not None and (answers.outcome != SAVED or answers.check is not None or elapsed > check_s):
            return
        answers.feed(readline().decode(errors="replace"))


def selftest() -> int:
    """The answers' reading with no board: each case's lines, and what the script must make of them."""
    key = "Ab3." + "x" * 48 + "_"  # made up, 53 characters as BYTE-90 measured: no real key is ever in the repo
    cases = [
        ("a save, its check, Google's yes",
         ["I gemini: key stored: 53 characters", "I gemini: checking the key with Google",
          "I live_gemini: gemini: key saved", "I gemini: key accepted: model Gemini 2.5 Flash-Lite, http 200"],
         (SAVED, ACCEPTED)),
        ("an earlier key's late yes before this key's check is not this key's",
         ["I gemini: key accepted: model old, http 200", "I gemini: checking the key with Google",
          "I live_gemini: gemini: key saved",
          "W gemini: key not accepted: http 400 INVALID_ARGUMENT: API key not valid"],
         (SAVED, "Google did not accept the key")),
        ("'key not saved' is not 'key saved'", ["E live_gemini: gemini: key not saved: NVS refused it"],
         ("key not saved: NVS refused it", None)),
        ("a refused key", ["W gemini: " + REFUSED, "W live_gemini: gemini: " + REFUSED], (REFUSED, None)),
        ("a shipped build", ["W live_gemini: gemini: unknown word (try: gemini, gemini check)"],
         (OUTCOMES[-1][1], None)),
        ("a line holding the key is never read", [f"W bench_console: console: unknown command \"{key} gemini: key saved\""],
         (None, None)),
        ("no Wi-Fi: saved, no check", ["I live_gemini: gemini: key saved"], (SAVED, None)),
    ]
    failed = 0
    for name, lines, want in cases:
        answers = Answers(key)
        feed = iter([line.encode() for line in lines])
        listen(lambda: next(feed, b""), answers, 0.05, 0.05)
        got = (answers.outcome, answers.check)
        if got != want:
            failed += 1
            print(f"FAIL  {name}: got {got}, want {want}")
    answers = Answers(key)
    answers.feed("I (812) gemini: key stored: 53 characters")
    checks = [
        ("the stored key's length is read", answers.length == 53),
        ("a 53-character key, not AIza, is a key's text", is_key_text(key)),
        ("a 39-character AIza key is a key's text", is_key_text("AIza" + "x" * 35)),
        ("a key of 128 characters is a key's text", is_key_text("x" * KEY_MAX)),
        ("one of 129 is not", not is_key_text("x" * (KEY_MAX + 1))),
        ("a space inside is not", not is_key_text("two words")),
        ("a non-ASCII character is not", not is_key_text("caf\u00e9")),
        ("nothing is not", not is_key_text("")),
    ]
    for name, ok in checks:
        if not ok:
            failed += 1
            print(f"FAIL  {name}")
    print(f"gemini_key --selftest: {len(cases) + len(checks)} cases, {failed} failed")
    return 1 if failed else 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    add_arguments(ap)
    ap.add_argument("--key-file", help=f"a file whose first line is the key (default {DEFAULT_KEY_FILE})")
    ap.add_argument("--forget", action="store_true", help="erase the stored key instead of storing one")
    ap.add_argument("--wait", type=float, default=30.0, help="seconds to wait for Google's answer after a save")
    ap.add_argument("--selftest", action="store_true", help="check the reading of the board's answers, no board")
    args = ap.parse_args()
    if args.selftest:
        return selftest()

    key = ""
    if not args.forget:
        key, source = read_key(args.key_file)
        if not key and source == "what was typed":
            print("no key typed — nothing sent")
            return 2
        if not key:
            print(f"no key: set GEMINI_API_KEY or put the key on the first line of {source}")
            return 2
        if not is_key_text(key):
            print(f"key refused here: {source} is {len(key)} characters, not 1 to {KEY_MAX} of printable ASCII with "
                  "no space — nothing sent")
            return 2

    port = find_port(args.port)
    with bridge_released(args.wait + 15):
        s = open_port(port, wait_s=3.0, timeout=0.2)
        try:
            time.sleep(0.3)
            s.reset_input_buffer()
            s.write(b"gemini forget\n" if args.forget else ("gemini key " + key + "\n").encode())
            s.flush()
            answers = Answers(key)
            listen(s.readline, answers, 5.0, args.wait)
            outcome = answers.outcome
            if outcome == SAVED and answers.length is not None:
                outcome = f"{SAVED} ({answers.length} characters)"
            print(outcome or "no answer: is the Sticky on and running FolloUp?")
            if answers.outcome != SAVED:
                return 0 if answers.outcome == "key forgotten" else 1
            print(answers.check or f"no answer from Google within {args.wait:.0f} s: is Wi-Fi joined? "
                                   "`gemini` on the console says")
            return 0 if answers.check == ACCEPTED else 1
        finally:
            key = ""
            s.close()


if __name__ == "__main__":
    sys.exit(main())
