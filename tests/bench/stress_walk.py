#!/usr/bin/env python3
"""Stress-walks the Sticky: opens every screen and comes back, loop after loop, and reads its RAM, stacks and refreshes.

    stress_walk.py [--port PORT] [--loops 10] [--ap 2] [--keys 2] [--csv out.csv]
                   [--min-least 20000] [--min-stack 512] [--leak 2048] [--max-partial-ms 1200] [--max-full-ms 2500]
    stress_walk.py --test

The walk is the measuring tool of RENDER_PERF §9 (.agents/skills/render-perf/references/render_perf.md) and of
APP_ARCHITECTURE §11's memory placement. It drives the board only through console words, never a key that acts:

- `heap mark` opens a window, so `heap` reads the low its own loops reach;
- each loop opens every route in --routes with `route <id>`, presses `key down` --keys times on it (focus moves only,
  never OK), and goes back with `route home`, waiting for each refresh's log line;
- every --ap loops, `wifi ap on` and `wifi ap off` cycle the access point and its setup page (its password is the
  glass's, and no frame is taken) — the bench build's word alone (CONFIG_FOLLOUP_BENCH_AP_WORD, on in
  sdkconfig.bench), so --ap walks build-bench's image; a shipped image refuses it;
- `heap` after each loop; `stacks` at the start and the end.

It passes when no panic or reset is seen, every route answered ok, every `heap` and `stacks` answered, every running
task's stack is where APP_ARCHITECTURE §11 puts it, internal RAM's free after the last loop is within
--leak bytes of after the first, and each floor given holds: the low since the mark (--min-least), every task's stack
never used (--min-stack), the longest partial and full refresh (--max-partial-ms, --max-full-ms). A floor left out is
reported and not judged. Exit 0 on a pass, 1 on a fail. The port is lent by the agent bridge (tests/bench/boardport.py);
opening it does not reset the board. Needs pyserial (ESP-IDF's Python has it).
"""

import argparse
import csv
import os
import re
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

ROUTES = "followups,summary,vibe-check,notes,todos,settings,settings.wifi,settings.time"
PANIC = re.compile(r"Guru Meditation|abort\(\) was called|Backtrace:|rst:0x|ESP-ROM:|Stack canary|assert failed")
HEAP = re.compile(r"@heap internal_free=(\d+) internal_largest=(\d+) internal_least=(\d+) since=(\w+) "
                  r"psram_free=(\d+) psram_largest=(\d+)")
STACK = re.compile(r"@stack (.+?) free=(\d+) where=(\w+) priority=(\d+)")
REFRESH = re.compile(r"(partial|full|gray4|clean-up) refresh: (\d+) ms")  # lvgl_display's LogRefresh and clean-up
# Where APP_ARCHITECTURE §11's Task stacks table puts each stack; a task not running at `stacks` is not judged.
PLACEMENT = {
    "internal": ("taskLVGL", "bench_console", "wifi_transition", "wifi_callbacks", "time_sync", "auto_sleep", "main",
                 "arc_cache", "arc_load"),
    "psram": ("live_status", "gemini_auth", "transcription", "summary", "storage", "record_capture", "mic_record",
              "arc_move", "arc_scan", "epaper_scan", "eink_input", "buzzer", "httpd", "portal_dns", "hw_test_pages"),
}


# The bench build's `wifi ap on|off` answer, or a shipped image's refusal of the word (live_wifi.cpp's Console).
AP_REPLY = re.compile(r"@wifi ap (on|off) (\S+)|wifi: unknown \"ap (on|off)\"")


def ap_answer(lines, state):
    """What the board said to `wifi ap <state>`: "asked", "refused", "unknown" (a shipped image) or "no reply"."""
    for line in lines:
        m = AP_REPLY.search(line)
        if m and m.group(1) == state:
            return m.group(2)
        if m and m.group(3) == state:
            return "unknown"
    return "no reply"


def route_reply(route):
    """This route's own answer — `@route <id> ok|<err> depth=N`, or `busy` — never an earlier word's late line."""
    return re.compile(r"@route %s (\S+)" % re.escape(route))


def misplaced(stacks):
    """The running tasks whose stack is not where APP_ARCHITECTURE §11 puts it, as (task, where it is)."""
    want = {task: where for where, tasks in PLACEMENT.items() for task in tasks}
    return [(name, where) for name, (_, where) in sorted(stacks.items()) if name in want and want[name] != where]


class Board:
    """One open port: a word out, its lines back until a pattern or a timeout; every line kept for the panic scan."""

    def __init__(self, s, log):
        self.s, self.log, self.lines = s, log, []

    def word(self, text, until=None, timeout=3.0):
        self.s.write((text + "\n").encode())
        self.s.flush()
        return self.read(until, timeout)

    def read(self, until=None, timeout=3.0):
        got, end = [], time.time() + timeout
        while time.time() < end:
            line = self.s.readline().decode(errors="replace").rstrip()
            if not line:
                continue
            got.append(line)
            self.lines.append(line)
            if self.log:
                self.log.write(line + "\n")
            if until is not None and until.search(line):
                break
        return got


def heap_of(lines):
    for line in lines:
        m = HEAP.search(line)
        if m:
            free, largest, least, since, pfree, plargest = m.groups()
            return {"free": int(free), "largest": int(largest), "least": int(least), "since": since,
                    "psram_free": int(pfree), "psram_largest": int(plargest)}
    return None


def stacks_of(lines):
    return {m.group(1): (int(m.group(2)), m.group(3)) for m in (STACK.search(x) for x in lines) if m}


def refreshes_of(lines):
    out = {}
    for m in (REFRESH.search(x) for x in lines):
        if m:
            out.setdefault(m.group(1), []).append(int(m.group(2)))
    return out


def judge(args, start, loops, stacks_end, refreshes, routes_bad, panics, ap_bad=(), stacks_ap=None):
    """The verdict: a list of (ok, what) lines; a floor left out is reported with ok None. Silence fails: a walk that
    read nothing measured nothing, and an access point word the board refused cycled nothing."""
    v = [(not panics, "no panic or reset (%d seen)" % len(panics)),
         (not routes_bad, "every route answered ok (%d did not)" % len(routes_bad)),
         (start is not None, "the first `heap` answered"),
         (len(loops) == args.loops, "`heap` answered after every loop (%d of %d)" % (len(loops), args.loops)),
         (bool(stacks_end), "`stacks` answered at the end (%d tasks)" % len(stacks_end))]
    if getattr(args, "ap", 0):
        v.append((not ap_bad, "every `wifi ap` word answered asked (%d did not%s)"
                  % (len(ap_bad), "" if not ap_bad else ": " + ", ".join("%s %s" % b for b in ap_bad[:3]))))
        v.append((bool(stacks_ap), "`stacks` answered with the access point on (%d tasks)" % len(stacks_ap or {})))
        v.append(("httpd" in (stacks_ap or {}), "the setup page's httpd ran while the access point was on"))
    wrong = misplaced(stacks_end) + misplaced(stacks_ap or {})
    v.append((not wrong, "every stack where APP_ARCHITECTURE §11 puts it%s"
              % ("" if not wrong else ": " + ", ".join("%s in %s" % w for w in wrong))))
    if len(loops) >= 2:
        drift = loops[0]["free"] - loops[-1]["free"]
        v.append((drift <= args.leak, "internal free after loop 1 %d, after loop %d %d: drift %d B (tolerance %d)"
                  % (loops[0]["free"], len(loops), loops[-1]["free"], drift, args.leak)))
    if loops:
        least = min(x["least"] for x in loops)
        v.append((None if args.min_least is None else least >= args.min_least,
                  "internal low since the mark %d B (floor %s)" % (least, args.min_least)))
        largest = min(x["largest"] for x in loops)
        v.append((None, "internal largest block at its smallest %d B" % largest))
    if stacks_end:
        name, (free, where) = min(stacks_end.items(), key=lambda kv: kv[1][0])
        v.append((None if args.min_stack is None else free >= args.min_stack,
                  "the tightest stack: %s, %d B never used, %s (floor %s)" % (name, free, where, args.min_stack)))
    for kind, cap in (("partial", args.max_partial_ms), ("full", args.max_full_ms)):
        times = refreshes.get(kind, [])
        if times:
            v.append((None if cap is None else max(times) <= cap,
                      "%s refreshes: %d, median %d ms, longest %d ms (cap %s)"
                      % (kind, len(times), sorted(times)[len(times) // 2], max(times), cap)))
    return v


def walk(args, board):
    board.read(timeout=0.5)
    start = heap_of(board.word("heap", HEAP))
    stacks_start = stacks_of(board.word("stacks", re.compile(r"@stacks (end|off|none)"), 5.0))
    board.word("heap mark", re.compile(r"@heap mark"))
    loops, routes_bad, ap_bad, stacks_ap = [], [], [], {}
    routes = [r for r in args.routes.split(",") if r]
    def go(n, route):
        reply = route_reply(route)
        m = next((reply.search(x) for x in board.word("route " + route, reply, 5.0) if reply.search(x)), None)
        if m is None or m.group(1) != "ok":
            routes_bad.append((n, route, m.group(1) if m else "no reply"))

    for n in range(1, args.loops + 1):
        for route in routes:
            go(n, route)
            board.read(REFRESH, args.settle)
            for _ in range(args.keys):
                board.word("key down", REFRESH, args.settle)
            go(n, "home")
            board.read(REFRESH, args.settle)
        if args.ap and n % args.ap == 0:
            for state in ("on", "off"):
                said = ap_answer(board.word("wifi ap " + state, AP_REPLY, 5.0), state)
                if said != "asked":
                    ap_bad.append((state, said))
                board.read(timeout=args.ap_hold)
                if state == "on" and not stacks_ap:  # once, so httpd's and portal_dns's stacks are judged too
                    stacks_ap.update(stacks_of(board.word("stacks", re.compile(r"@stacks (end|off|none)"), 5.0)))
        board.read(timeout=0.3)  # a late line from the loop is read here, never taken for the `heap` answer
        h = heap_of(board.word("heap", HEAP))
        if h:
            h["loop"] = n
            loops.append(h)
            print("loop %d: internal free %d, largest %d, low since mark %d; PSRAM free %d"
                  % (n, h["free"], h["largest"], h["least"], h["psram_free"]), flush=True)
    stacks_end = stacks_of(board.word("stacks", re.compile(r"@stacks (end|off|none)"), 5.0))
    panics = [x for x in board.lines if PANIC.search(x)]
    return start, stacks_start, stacks_end, loops, routes_bad, panics, ap_bad, stacks_ap


def report(args, start, stacks_end, loops, routes_bad, panics, lines, ap_bad=(), stacks_ap=None):
    if start:
        print("at the start: internal free %d, largest %d, low since boot %d; PSRAM free %d"
              % (start["free"], start["largest"], start["least"], start["psram_free"]))
    for name, (free, where) in sorted(stacks_end.items(), key=lambda kv: kv[1][0]):
        print("stack %-16s %6d B never used  %s" % (name, free, where))
    for name, (free, where) in sorted((stacks_ap or {}).items(), key=lambda kv: kv[1][0]):
        if name in ("httpd", "portal_dns"):
            print("stack %-16s %6d B never used  %s (access point on)" % (name, free, where))
    verdict = judge(args, start, loops, stacks_end, refreshes_of(lines), routes_bad, panics, ap_bad, stacks_ap)
    for ok, what in verdict:
        print("%s  %s" % ({True: "PASS", False: "FAIL", None: "INFO"}[ok], what))
    for p in panics[:5]:
        print("panic line: " + p[:200])
    if args.csv:
        with open(args.csv, "w", newline="") as f:
            w = csv.DictWriter(f, fieldnames=["loop", "free", "largest", "least", "since", "psram_free",
                                              "psram_largest"])
            w.writeheader()
            w.writerows(loops)
    failed = [what for ok, what in verdict if ok is False]
    print("RESULT: %s" % ("PASS" if not failed else "FAIL — " + "; ".join(failed)))
    return 0 if not failed else 1


def self_test():
    """The parsers and the verdict on canned lines, with no board."""
    lines = ["@heap internal_free=70000 internal_largest=40000 internal_least=50000 since=mark psram_free=8000000 "
             "psram_largest=7000000",
             "@stack gemini_auth free=4400 where=psram priority=2", "@stack IDLE0 free=600 where=internal priority=0",
             "@stack Tmr Svc free=1200 where=internal priority=1",
             "I (100) eink_display: partial refresh: 640 ms — render 1, pack 2", "I (900) eink_display: full refresh: 1500 ms",
             "@route settings ok depth=2"]
    h = heap_of(lines)
    assert h == {"free": 70000, "largest": 40000, "least": 50000, "since": "mark", "psram_free": 8000000,
                 "psram_largest": 7000000}, h
    stacks = stacks_of(lines)
    assert stacks == {"gemini_auth": (4400, "psram"), "IDLE0": (600, "internal"), "Tmr Svc": (1200, "internal")}
    assert refreshes_of(lines) == {"partial": [640], "full": [1500]}
    assert not any(PANIC.search(x) for x in lines)
    assert PANIC.search("Guru Meditation Error: Core  0 panic'ed")
    # A route's wait takes its own answer: an earlier word's late line does not end it.
    assert route_reply("notes").search("@route notes ok depth=2")
    assert not route_reply("notes").search("@route settings ok depth=2")
    assert route_reply("settings").search("@route settings busy").group(1) == "busy"
    # APP_ARCHITECTURE §11's placement: a task in the wrong memory fails, and one the table does not name is not judged.
    assert misplaced(stacks) == []
    assert misplaced({"bench_console": (900, "psram"), "epaper_scan": (800, "internal")}) == [
        ("bench_console", "psram"), ("epaper_scan", "internal")]
    ns = argparse.Namespace(loops=2, leak=2048, min_least=40000, min_stack=512, max_partial_ms=1000, max_full_ms=2000)
    loops = [dict(h, loop=1), dict(h, loop=2, free=69000)]
    v = judge(ns, h, loops, stacks, refreshes_of(lines), [], [])
    assert all(ok is not False for ok, _ in v), v
    loops[-1]["free"] = 60000
    v = judge(ns, h, loops, stacks, refreshes_of(lines), [(1, "x", "ESP_FAIL")], ["Guru Meditation"])
    assert [ok for ok, _ in v][:2] == [False, False], v
    assert any(ok is False and "drift" in what for ok, what in v), v
    # Silence fails: no first heap, a loop with no heap, no stacks.
    v = judge(ns, None, loops[:1], {}, {}, [], [])
    assert sum(1 for ok, _ in v if ok is False) == 3, v
    ns.min_stack = 1000
    assert any(ok is False and "tightest" in what for ok, what in judge(ns, h, loops, stacks, {}, [], []))
    # The access point words: asked passes; refused, a shipped image's unknown word or silence fails, and so does no
    # `stacks` read while it was on; a server task in internal RAM is misplaced.
    assert ap_answer(["@wifi ap on asked"], "on") == "asked"
    assert ap_answer(["@wifi ap off asked", "@wifi ap on refused"], "on") == "refused"
    assert ap_answer(['W (5) live_wifi: wifi: unknown "ap on" (try: wifi)'], "on") == "unknown"
    assert ap_answer(["@wifi ap off asked"], "on") == "no reply"
    ns.min_stack, ns.ap = 512, 3
    ap_stacks = {"httpd": (2000, "psram"), "portal_dns": (700, "psram")}
    assert all(ok is not False for ok, _ in judge(ns, h, loops[:1] * 2, stacks, {}, [], [], [], ap_stacks))
    v = judge(ns, h, loops[:1] * 2, stacks, {}, [], [], [("on", "unknown")], {})
    assert sum(1 for ok, what in v if ok is False and ("wifi ap" in what or "access point on" in what)) == 2, v
    v = judge(ns, h, loops[:1] * 2, stacks, {}, [], [], [], {"httpd": (2000, "internal")})
    assert any(ok is False and "httpd in internal" in what for ok, what in v), v
    print("stress_walk self-test: PASS")
    return 0


def main():
    if "--test" in sys.argv:
        return self_test()
    from boardport import add_arguments, bridge_released, find_port, open_port

    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    add_arguments(ap)
    ap.add_argument("--loops", type=int, default=10, help="times through every route (default 10)")
    ap.add_argument("--routes", default=ROUTES, help="the routes to open, comma-separated (default: %(default)s)")
    ap.add_argument("--keys", type=int, default=2, help="`key down` presses on each screen, focus only (default 2)")
    ap.add_argument("--ap", type=int, default=0, help="cycle the access point every N loops (default 0: never)")
    ap.add_argument("--ap-hold", type=float, default=6.0, help="seconds the access point stays on, then off")
    ap.add_argument("--settle", type=float, default=4.0, help="seconds to wait for a refresh after each word")
    ap.add_argument("--leak", type=int, default=2048, help="bytes internal free may drift across the loops")
    ap.add_argument("--min-least", type=int, help="the floor for internal RAM's low since the mark")
    ap.add_argument("--min-stack", type=int, help="the floor for any task's stack never used")
    ap.add_argument("--max-partial-ms", type=int, help="the cap for the longest partial refresh")
    ap.add_argument("--max-full-ms", type=int, help="the cap for the longest full refresh")
    ap.add_argument("--csv", help="write each loop's heap figures here")
    ap.add_argument("--log", help="write every line the board printed here")
    args = ap.parse_args()
    routes = [r for r in args.routes.split(",") if r]
    budget = args.loops * len(routes) * (2 + args.keys) * args.settle + 120 + (
        (args.loops // args.ap) * 2 * args.ap_hold if args.ap else 0)
    port = find_port(args.port)
    log = open(args.log, "w") if args.log else None
    try:
        with bridge_released(budget):
            s = open_port(port, wait_s=3.0, timeout=0.2)
            try:
                board = Board(s, log)
                start, _, stacks_end, loops, routes_bad, panics, ap_bad, stacks_ap = walk(args, board)
            finally:
                s.close()
        return report(args, start, stacks_end, loops, routes_bad, panics, board.lines, ap_bad, stacks_ap)
    finally:
        if log:
            log.close()


if __name__ == "__main__":
    sys.exit(main())
