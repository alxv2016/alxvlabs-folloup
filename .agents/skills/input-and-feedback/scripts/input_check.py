#!/usr/bin/env python3
"""The input-and-feedback skill's check: patterns in FolloUp's C and C++ UI files that break a press, a key, a swipe or
the buzzer on the reTerminal Sticky, from references/input.md and references/feedback.md (cited `INPUT §n`,
`FEEDBACK §n`). It finds what a pattern shows; the walk on the board finds the rest.

    python3 .agents/skills/input-and-feedback/scripts/input_check.py            # every UI file, against the baseline
    python3 .agents/skills/input-and-feedback/scripts/input_check.py FILE …     # some files, no baseline
    python3 .agents/skills/input-and-feedback/scripts/input_check.py --test     # the self-test

Which files: UI_PATHS from `.agents/project.py` (empty there means none yet); in a repo without it, every tracked C or
C++ file outside vendored and generated folders (`managed_components/` among them). A line that carries
`input-exception` — or `touch-exception`, the marker the firmware's lines carry — is skipped: write the reason beside
it (a press that only plays feedback while LVGL's own widget acts; a band that claims its one axis for a swipe).

C and C++ on LVGL 9 (LVGL 8's names too) — .c .cc .cpp .cxx .h .hh .hpp .hxx:
  I1  an object whose only press handler in the file is `LV_EVENT_PRESSED` — none for `RELEASED`, `PRESS_LOST`,
      `CLICKED`, `SHORT_CLICKED`, `SINGLE_CLICKED`, `VALUE_CHANGED` or `ALL` — so it acts on the press   INPUT §3
  I2  `LV_EVENT_CLICKED` on an object that also handles `LV_EVENT_LONG_PRESSED` or `_REPEAT` — LVGL sends CLICKED on
      release even after a long press, so the press does both; use `LV_EVENT_SHORT_CLICKED`   INPUT §3
  I3  `lv_obj_remove_style_all` on a button the file creates (`lv_button_create`, `lv_btn_create`) in a file that gives
      no pressed look — no style call naming `LV_STATE_PRESSED`, a `…Pressed()` selector or a `&…pressed` style, and no
      `StylePressed(…)` — so a touch draws nothing   FEEDBACK §2, MOTION §4
  I4  an input device of type `LV_INDEV_TYPE_BUTTON` — it presses a fixed point on the screen, so the keys skip the
      focus group, its ring and its order; the keys are a keypad   INPUT §4
  I5  scroll chaining off on both axes of one object (`LV_OBJ_FLAG_SCROLL_CHAIN`, both `_HOR` and `_VER`, or
      `lv_obj_set_scroll_chain(…, false)`) — a drag on the other axis never reaches the page behind   INPUT §7
  I6  scroll momentum or elastic turned on (`LV_OBJ_FLAG_SCROLL_MOMENTUM`, `LV_OBJ_FLAG_SCROLL_ELASTIC` added, or
      their setters with true) — a throw or a bounce is a run of partial refreshes on the glass   INPUT §7, MOTION §7.1
  I7  `LV_EVENT_GESTURE` or `lv_indev_get_gesture_dir` — LVGL's gesture fires during the press and cannot be refused on
      lift; a swipe is the kit's `ClaimSwipe`, decided on lift   INPUT §7
  I8  an LEDC call (`ledc_…(`) in a UI file — the buzzer driven from a screen or a widget, around its one owner;
      play by word (`devices::Play`) or by cue (`lvgl_display::PlayCue`)   FEEDBACK §8
  I9  a style on `LV_STATE_PRESSED` in a file that never hands it to `router::PressedLookForTouchOnly` (or the kit's
      `StylePressed`, which does) — LVGL sets that state for the keypad's OK too, so OK would draw a touch's look
      INPUT §3, MOTION §4

A flag is read from `lv_obj_add_flag`, `lv_obj_remove_flag`, LVGL 8's `lv_obj_clear_flag`, and `lv_obj_set_flag` or
LVGL 9.0–9.1's `lv_obj_update_flag` with their value. An event code is read as every `LV_EVENT_…` token in the
argument, so a cast or `| LV_EVENT_PREPROCESS` does not hide it.

What it cannot see: whether a press ticks, whether a key's first press only rings, whether a swipe decides by the
right distance, whether a sound plays for the right event, how a press feels on the glass — the host tests and the
walk on the board (INPUT §9) find those. I1, I2, I3 and I9 look across one file, so a handler or a style in another
file is not seen, and they match an object by the text of its expression (`btn`, `ui->row[i]`); what a handler for
`LV_EVENT_ALL` does is not read, so I1 lets it stand as a release handler. I3 reads buttons only — a plain `lv_obj`
made tappable never had the theme's pressed style to lose. I4 skips a comparison (`== LV_INDEV_TYPE_BUTTON`). Comments
are skipped, and string and character literals too where a token is read (I4, I7, I8); a comment opener inside a
string is not one. A named file that cannot be read exits 2. A pass is a floor, never a review.

Prints one line per hit — `file:line: I<n> what — fix` — then a count with how many C and C++ files it read; a run
that read none says so plainly. A whole-tree run over BASELINE exits 1; a run on named files exits 1 on any hit.
Python 3.9+, standard library only.
"""

from __future__ import annotations

import fnmatch
import re
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(subprocess.run(["git", "rev-parse", "--show-toplevel"], capture_output=True, text=True).stdout.strip()
            or ".")

# Hits sanctioned today, each with its reason. A new hit on a line you touched is yours to fix.
BASELINE = 0
C_EXT = {".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx"}
UI_EXT = C_EXT
SKIP_DIRS = ("vendor/", "third_party/", "build/", "out/", ".cache/", ".venv/", "managed_components/", ".agents/",
             ".claude/", ".codex/", ".github/")
MARKERS = ("input-exception", "touch-exception")  # the second is the name the firmware's markers carry

# A string or character literal is matched before a comment can start inside it, so `"/*"` (an ESP-IDF HTTP wildcard
# URI) blanks nothing; an unterminated block comment runs to the end of the file.
C_COMMENT = re.compile(r"\"(?:\\.|[^\"\\\n])*\"|'(?:\\.|[^'\\\n]){1,8}'|/\*.*?(?:\*/|\Z)|//[^\n]*", re.S)

# LVGL. A call is found by name and its arguments split at top-level commas, so a lambda or a nested call in an
# argument stays whole.
LV_CALL = re.compile(r"\b(lv_obj_add_event_cb|lv_obj_add_flag|lv_obj_remove_flag|lv_obj_clear_flag|lv_obj_set_flag"
                     r"|lv_obj_update_flag|lv_obj_set_scroll_chain(?:_hor|_ver)?|lv_obj_set_scroll_momentum"
                     r"|lv_obj_set_scroll_elastic|lv_obj_remove_style_all)\s*\(")
FLAG_OFF = {"lv_obj_remove_flag", "lv_obj_clear_flag"}  # lv_obj_clear_flag is LVGL 8's name
FLAG_SET = {"lv_obj_set_flag", "lv_obj_update_flag"}    # (obj, flag, bool); lv_obj_update_flag is LVGL 9.0–9.1's name
FALSE = re.compile(r"^(?:false|0)$")
CHAIN_BOTH = re.compile(r"\bLV_OBJ_FLAG_SCROLL_CHAIN\b(?!_)")
THROW = re.compile(r"\bLV_OBJ_FLAG_SCROLL_(?:MOMENTUM|ELASTIC)\b")
EVENT_CODE = re.compile(r"\bLV_EVENT_\w+")  # every code in the argument, so a cast or `| LV_EVENT_PREPROCESS` is read
# A handler that ends a press, or acts on release: beside one of these, LV_EVENT_PRESSED is feedback or a drag's start.
# LV_EVENT_ALL counts: its handler may switch on any code, and the check cannot see which.
RELEASE_EVENTS = {"LV_EVENT_RELEASED", "LV_EVENT_PRESS_LOST", "LV_EVENT_CLICKED", "LV_EVENT_SHORT_CLICKED",
                  "LV_EVENT_SINGLE_CLICKED", "LV_EVENT_VALUE_CHANGED", "LV_EVENT_ALL"}
LONG_EVENTS = {"LV_EVENT_LONG_PRESSED", "LV_EVENT_LONG_PRESSED_REPEAT"}
BUTTON_CREATE = re.compile(r"\blv_(?:button|btn)_create\s*\(")  # lv_btn_create is LVGL 8's name
LHS_CHAR = re.compile(r"[\w.\[\]>-]")
# A pressed style is LV_STATE_PRESSED, a project's selector helper (`Pressed()`) or a style named for it
# (`&st_pressed`), inside a call that adds or sets a style; the kit's StylePressed gives one too.
STYLE_CALL = re.compile(r"\b(?:lv_obj_add_style|lv_obj_replace_style|lv_obj_set_style_\w+|lv_style_\w+)\s*\(")
PRESSED_STYLE = re.compile(r"\bLV_STATE_PRESSED\b|[Pp]ressed\w*\s*\(\s*\)|&\s*\w*[Pp]ressed\w*")
KIT_PRESSED = re.compile(r"\bStylePressed\s*\(")
TOUCH_ONLY = re.compile(r"\b(?:PressedLookForTouchOnly|StylePressed)\s*\(")
BUTTON_INDEV = re.compile(r"\bLV_INDEV_TYPE_BUTTON\b")
COMPARED = re.compile(r"[=!]=\s*$")
GESTURE = re.compile(r"\bLV_EVENT_GESTURE\b|\blv_indev_get_gesture_dir\s*\(")
LEDC = re.compile(r"\bledc_\w+\s*\(")


def ui_patterns() -> tuple | None:
    """UI_PATHS from the kit's settings, or None when the repo has no kit."""
    settings = ROOT / ".agents/project.py"
    if not settings.is_file():
        return None
    sys.path.insert(0, str(settings.parent))
    import project  # noqa: E402 — the kit's settings
    return tuple(getattr(project, "UI_PATHS", ()))


def matches(path: str, patterns) -> bool:
    """A pattern ending in `/` is a folder and takes every file beneath it, globbed or not; a glob; or a file."""
    def one(p: str) -> bool:
        glob = any(c in p for c in "*?[")
        if p.endswith("/"):
            return fnmatch.fnmatch(path, p + "*") if glob else path.startswith(p)
        return fnmatch.fnmatch(path, p) if glob else path == p
    return any(one(p) for p in patterns)


def tracked_files() -> list[str]:
    return subprocess.run(["git", "ls-files", "--cached", "--others", "--exclude-standard"], cwd=ROOT,
                          capture_output=True, text=True).stdout.splitlines()


def in_scope(tracked: list[str], patterns) -> list[str]:
    """The tracked files UI_PATHS names, or with no kit every file outside vendored and generated folders."""
    if patterns is not None:
        return [f for f in tracked if matches(f, patterns)]
    return [f for f in tracked if not f.startswith(SKIP_DIRS) and "/managed_components/" not in f]


def ui_files() -> list[str]:
    return [f for f in in_scope(tracked_files(), ui_patterns()) if Path(f).suffix in UI_EXT and (ROOT / f).is_file()]


def none_read_reason(tracked: list[str], patterns) -> str:
    """Why a whole-tree run read no UI file."""
    if patterns == ():
        return "UI_PATHS in .agents/project.py is empty"
    if patterns and not in_scope(tracked, patterns):
        return "UI_PATHS matches no tracked file"
    if patterns:
        return "UI_PATHS matches tracked files, but none is C or C++"
    return "no tracked file is C or C++"


def line_of(text: str, pos: int) -> int:
    return text.count("\n", 0, pos) + 1


def call_args(text: str, open_paren: int) -> list[str]:
    """The arguments of the call whose `(` is at `open_paren`, split at its top-level commas; brackets, braces, string
    and character literals are kept whole."""
    args: list[str] = []
    depth, i, start = 0, open_paren + 1, open_paren + 1
    while i < len(text):
        c = text[i]
        if c in "\"'":
            j = i + 1
            while j < len(text) and text[j] != c:
                j += 2 if text[j] == "\\" else 1
            i = j
        elif c in "([{":
            depth += 1
        elif c in ")]}":
            if depth == 0:
                args.append(text[start:i])
                break
            depth -= 1
        elif c == "," and depth == 0:
            args.append(text[start:i])
            start = i + 1
        i += 1
    return [re.sub(r"\s+", "", a) for a in args]


def scan_text(name: str, text: str) -> list[tuple[int, str]]:
    """Every hit in one file's text: (line, message). Comments are read as blanks, so a note naming a pattern never
    counts; a marker in a comment still does. Only C and C++ files are read."""
    if Path(name).suffix not in C_EXT:
        return []
    lines = text.split("\n")  # the same breaks line_of counts; splitlines() also breaks on \f and \r and shifts them
    blank = lambda m: re.sub(r"[^\n]", " ", m.group())  # noqa: E731
    code = C_COMMENT.sub(lambda m: blank(m) if m.group().startswith("/") else m.group(), text)
    bare = C_COMMENT.sub(blank, text)  # strings blanked too, for the checks that read a token
    hits: list[tuple[int, str]] = []

    def add(pos: int, msg: str) -> None:
        n = line_of(text, pos)
        if not (0 < n <= len(lines) and any(m in lines[n - 1] for m in MARKERS)):
            hits.append((n, msg))

    scan_lvgl(code, bare, add)
    return sorted(hits)


def scan_lvgl(code: str, bare: str, add) -> None:
    """I1–I9 in one C or C++ file, comments already blanked (`bare` has its strings blanked too)."""
    events: dict[str, list[tuple[int, set]]] = {}   # object expression → (position, event codes) per handler
    chain_off: dict[str, list[tuple[int, str]]] = {}  # object expression → (position, axis) per chain turned off
    unstyled: list[tuple[int, str]] = []             # (position, object) per lv_obj_remove_style_all
    buttons = {b for b in (assigned_to(code, m.start()) for m in BUTTON_CREATE.finditer(code)) if b}
    for m in LV_CALL.finditer(code):
        fn, pos = m.group(1), m.start()
        args = call_args(code, m.end() - 1)
        if not args:
            continue
        obj = args[0]
        flags = args[1] if len(args) > 1 else ""
        off = fn in FLAG_OFF or (fn in FLAG_SET and len(args) > 2 and FALSE.match(args[2]))
        on = fn == "lv_obj_add_flag" or (fn in FLAG_SET and len(args) > 2 and not FALSE.match(args[2]))
        if fn == "lv_obj_add_event_cb" and len(args) > 2:
            events.setdefault(obj, []).append((pos, set(EVENT_CODE.findall(args[2]))))
        elif fn == "lv_obj_remove_style_all":
            unstyled.append((pos, obj))
        elif fn.startswith("lv_obj_set_scroll_chain") and len(args) > 1 and FALSE.match(args[1]):
            axis = {"lv_obj_set_scroll_chain": "both", "lv_obj_set_scroll_chain_hor": "hor"}.get(fn, "ver")
            chain_off.setdefault(obj, []).append((pos, axis))
        elif fn in ("lv_obj_set_scroll_momentum", "lv_obj_set_scroll_elastic") and len(args) > 1 \
                and not FALSE.match(args[1]):
            add(pos, I6)
        if off:
            if CHAIN_BOTH.search(flags) or ("LV_OBJ_FLAG_SCROLL_CHAIN_HOR" in flags
                                            and "LV_OBJ_FLAG_SCROLL_CHAIN_VER" in flags):
                chain_off.setdefault(obj, []).append((pos, "both"))
            elif "LV_OBJ_FLAG_SCROLL_CHAIN_HOR" in flags:
                chain_off.setdefault(obj, []).append((pos, "hor"))
            elif "LV_OBJ_FLAG_SCROLL_CHAIN_VER" in flags:
                chain_off.setdefault(obj, []).append((pos, "ver"))
        if on and THROW.search(flags):
            add(pos, I6)
    for obj, regs in events.items():
        codes = set().union(*(c for _, c in regs))
        for pos, c in regs:
            if "LV_EVENT_PRESSED" in c and not codes & RELEASE_EVENTS:
                add(pos, I1)
            if "LV_EVENT_CLICKED" in c and codes & LONG_EVENTS:
                add(pos, I2)
    for obj, offs in chain_off.items():
        axes = {a for _, a in offs}
        if "both" in axes or {"hor", "ver"} <= axes:
            add(max(p for p, _ in offs), I5)
    pressed_calls = [m for m in STYLE_CALL.finditer(code)
                     if PRESSED_STYLE.search(",".join(call_args(code, m.end() - 1)))]
    if unstyled and not pressed_calls and not KIT_PRESSED.search(code):
        for pos, obj in unstyled:
            if obj in buttons:
                add(pos, I3)
    if not TOUCH_ONLY.search(code):
        for m in pressed_calls:
            if "LV_STATE_PRESSED" in ",".join(call_args(code, m.end() - 1)):
                add(m.start(), I9)
    for m in BUTTON_INDEV.finditer(bare):
        if not COMPARED.search(bare[max(0, m.start() - 4):m.start()]) and \
                not re.match(r"\s*[=!]=", bare[m.end():m.end() + 4]):
            add(m.start(), I4)
    for m in GESTURE.finditer(bare):
        add(m.start(), I7)
    for m in LEDC.finditer(bare):
        add(m.start(), I8)


def assigned_to(code: str, pos: int) -> str:
    """The expression a call at `pos` is assigned to (`btn` in `lv_obj_t *btn = lv_button_create(…)`), read back from
    the call so the scan is linear; empty when the call is not assigned."""
    i = pos - 1
    while i >= 0 and code[i] in " \t\r\n":
        i -= 1
    if i < 0 or code[i] != "=" or (i > 0 and code[i - 1] in "=!<>+-*/%&|^"):
        return ""
    i -= 1
    while i >= 0 and code[i] in " \t\r\n":
        i -= 1
    end = i + 1
    while i >= 0 and LHS_CHAR.match(code[i]):
        i -= 1
    return re.sub(r"\s+", "", code[i + 1:end])


I1 = ("I1 the object's only press handler is LV_EVENT_PRESSED, so it acts on the press — act on LV_EVENT_CLICKED "
      "(SHORT_CLICKED beside a long press); a press that starts a drag also handles RELEASED and PRESS_LOST (INPUT §3)")
I2 = ("I2 LV_EVENT_CLICKED beside a long press fires on release after the long press too — act on "
      "LV_EVENT_SHORT_CLICKED (INPUT §3)")
I3 = ("I3 a button stripped of the theme's styles, and this file gives no pressed look — call the kit's StylePressed, "
      "a style on LV_STATE_PRESSED from DESIGN tokens kept to a touch (FEEDBACK §2, MOTION §4)")
I4 = ("I4 an LV_INDEV_TYPE_BUTTON device presses a screen point and skips the focus group — the keys are a keypad "
      "(LV_INDEV_TYPE_KEYPAD) bound to the screen's group (INPUT §4)")
I5 = ("I5 scroll chaining off on both axes: a drag on the other axis never reaches the page behind — turn off only the "
      "axis the band takes (_HOR or _VER) (INPUT §7)")
I6 = ("I6 scroll momentum or elastic turned on: a throw or a bounce is a run of partial refreshes on the glass — leave "
      "them off on a band a finger drags; a swipe turns one page on lift (INPUT §7, MOTION §7.1)")
I7 = ("I7 LVGL's gesture fires during the press and cannot be refused on lift — take the swipe with the kit's "
      "ClaimSwipe, decided on lift by PageTurn (INPUT §7)")
I8 = ("I8 the buzzer driven from a UI file — play by word (devices::Play) from a screen, or by cue "
      "(lvgl_display::PlayCue) from a widget; one task owns LEDC (FEEDBACK §8)")
I9 = ("I9 a style on LV_STATE_PRESSED that OK would draw too — hand the control to router::PressedLookForTouchOnly, or "
      "give the look through the kit's StylePressed (INPUT §3, MOTION §4)")


def self_test() -> int:
    cases = [
        # I1
        ("p.c", "lv_obj_add_event_cb(btn, on_go, LV_EVENT_PRESSED, NULL);", ["I1"]),
        ("p2.c", "lv_obj_add_event_cb(btn, on_go, LV_EVENT_CLICKED, NULL);", []),
        ("p3.cpp", "lv_obj_add_event_cb(knob, DragCb, LV_EVENT_PRESSED, this);\n"
                   "lv_obj_add_event_cb(knob, DragCb, LV_EVENT_PRESS_LOST, this);", []),
        ("p4.cpp", "lv_obj_add_event_cb(row,\n    [](lv_event_t *e) { go(e, 1); },\n    LV_EVENT_PRESSED, nullptr);", ["I1"]),
        ("p5.c", "lv_obj_add_event_cb(a, on_go, LV_EVENT_PRESSED, NULL);\nlv_obj_add_event_cb(b, up, LV_EVENT_RELEASED, NULL);",
         ["I1"]),
        ("p6.c", "lv_obj_add_event_cb(pad, OnTouch, LV_EVENT_PRESSED, nullptr);  // touch-exception: the test shows "
                 "touch-down itself", []),
        ("p7.cpp", "lv_obj_add_event_cb(btn_, SaveCb, LV_EVENT_PRESSED, this);\n"
                   "lv_obj_add_event_cb(btn_, OpenCb, LV_EVENT_CLICKED, this);", []),
        ("p8.c", "lv_obj_add_event_cb(scrim, close_menu, LV_EVENT_PRESSED, NULL);\n"
                 "lv_obj_add_event_cb(menu, pick, LV_EVENT_CLICKED, NULL);", ["I1"]),
        ("p9.c", "lv_obj_add_event_cb(b, go, LV_EVENT_PRESSED, NULL); // input-exception: a hold's start", []),
        # I2
        ("q.c", "lv_obj_add_event_cb(row, open, LV_EVENT_CLICKED, NULL);\nlv_obj_add_event_cb(row, menu, LV_EVENT_LONG_PRESSED, NULL);",
         ["I2"]),
        ("q2.c", "lv_obj_add_event_cb(row, open, LV_EVENT_SHORT_CLICKED, NULL);\n"
                 "lv_obj_add_event_cb(row, menu, LV_EVENT_LONG_PRESSED, NULL);", []),
        ("q3.c", "lv_obj_add_event_cb(row, open, LV_EVENT_CLICKED, NULL);\nlv_obj_add_event_cb(list, menu, LV_EVENT_LONG_PRESSED, NULL);",
         []),
        # I3
        ("t.c", "lv_obj_t *btn = lv_button_create(scr);\nlv_obj_remove_style_all(btn);", ["I3"]),
        ("t2.cpp", "lv_obj_t *btn = lv_button_create(scr);\nlv_obj_remove_style_all(btn);\n"
                   "lv_obj_set_style_bg_color(btn, lv_color_hex(0x202020), LV_STATE_PRESSED);\n"
                   "router::PressedLookForTouchOnly(btn);", []),
        ("t3.c", "lv_obj_t *card = lv_obj_create(scr);\nlv_obj_remove_style_all(card);", []),
        ("t4.c", "ui->go = lv_btn_create(scr);\nlv_obj_remove_style_all(ui->go);", ["I3"]),
        ("t5.cpp", "lv_obj_t *button = lv_button_create(parent);\nlv_obj_remove_style_all(button);\n"
                   "detail::StylePressed(button, PressLook::kFill, true);", []),
        ("t6.cpp", "lv_obj_t *button = lv_button_create(parent);\nlv_obj_remove_style_all(button);  // touch-exception: "
                   "the pressed look is detail::StylePressed below", []),
        ("t7.c", "/* lv_obj_add_event_cb(btn, go, LV_EVENT_PRESSED, NULL); */\nint x;", []),
        ("w.c", "lv_obj_t *btn = lv_button_create(scr);\nlv_obj_remove_style_all(btn);\n"
                "lv_obj_add_event_cb(btn, &PressedCb, LV_EVENT_CLICKED, NULL);", ["I3"]),
        ("w2.c", "lv_obj_t *btn = lv_button_create(scr);\nlv_obj_remove_style_all(btn);\n"
                 "if (lv_obj_has_state(btn, LV_STATE_PRESSED)) go();", ["I3"]),
        ("w5.c", "bool same = a == lv_button_create(scr);\nlv_obj_remove_style_all(same);", []),
        # I4
        ("u.c", "lv_indev_set_type(keys, LV_INDEV_TYPE_BUTTON);", ["I4"]),
        ("u2.c", "indev_drv.type = LV_INDEV_TYPE_BUTTON;", ["I4"]),
        ("u3.cpp", "lv_indev_set_type(s_keys, LV_INDEV_TYPE_KEYPAD);", []),
        ("u4.c", "lv_indev_set_type(keys, LV_INDEV_TYPE_KEYPAD); /* not LV_INDEV_TYPE_BUTTON */", []),
        ("u5.cpp", "const bool b = lv_indev_get_type(indev) == LV_INDEV_TYPE_BUTTON;", []),
        ("u6.c", "lv_indev_set_type(k, LV_INDEV_TYPE_BUTTON); // input-exception: a bench jig", []),
        # I5
        ("r.c", "lv_obj_remove_flag(card, LV_OBJ_FLAG_SCROLL_CHAIN);", ["I5"]),
        ("r2.cpp", "lv_obj_set_scroll_chain_hor(strip_, false);\nlv_obj_set_scroll_chain_ver(strip_, false);", ["I5"]),
        ("r3.cpp", "lv_obj_remove_flag(band, axis == SwipeAxis::kHorizontal ? LV_OBJ_FLAG_SCROLL_CHAIN_HOR : "
                   "LV_OBJ_FLAG_SCROLL_CHAIN_VER);  // touch-exception: only the band's own axis", []),
        ("r4.c", "lv_obj_remove_flag(carousel, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);", []),
        ("r5.c", "lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLL_CHAIN_HOR | LV_OBJ_FLAG_SCROLL_CHAIN_VER);", ["I5"]),
        ("r6.c", "lv_obj_add_flag(card, LV_OBJ_FLAG_SCROLL_CHAIN);", []),
        ("r7.c", "lv_obj_update_flag(card, LV_OBJ_FLAG_SCROLL_CHAIN, false);", ["I5"]),
        # I6: a throw or a bounce turned on; turning them off is FolloUp's rule and passes
        ("s.c", "lv_obj_remove_flag(band, LV_OBJ_FLAG_SCROLL_MOMENTUM);", []),
        ("s2.cpp", "lv_obj_set_scroll_elastic(content, false);", []),
        ("s3.c", "lv_obj_add_flag(list, LV_OBJ_FLAG_SCROLL_MOMENTUM | LV_OBJ_FLAG_SCROLL_ELASTIC);", ["I6"]),
        ("s4.c", "lv_obj_set_flag(list, LV_OBJ_FLAG_SCROLL_ELASTIC, true);", ["I6"]),
        ("s5.cpp", "lv_obj_set_scroll_momentum(content, true);", ["I6"]),
        ("s6.c", "lv_obj_update_flag(list, LV_OBJ_FLAG_SCROLL_MOMENTUM, false);", []),
        ("s7.c", "lv_obj_remove_flag(list, LV_OBJ_FLAG_SCROLLABLE);", []),
        # I7
        ("g.c", "lv_obj_add_event_cb(scr, swipe_cb, LV_EVENT_GESTURE, NULL);", ["I7"]),
        ("g2.cpp", "lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_active());", ["I7"]),
        ("g3.cpp", "// LV_EVENT_GESTURE is not used: it does not fire while another object scrolls\nint x;", []),
        ("g4.c", "ESP_LOGI(kTag, \"LV_EVENT_GESTURE\");", []),
        # I8
        ("l.cpp", "ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty);", ["I8"]),
        ("l2.cpp", "devices::Play(sound::Word::kSuccess);\nlvgl_display::PlayCue(Cue::kAtEnd);", []),
        ("l3.cpp", "// ESP-IDF's ledc_set_duty is not thread-safe\nint y;", []),
        # I9
        ("v.cpp", "lv_obj_add_style(row, &s_look, LV_STATE_PRESSED);", ["I9"]),
        ("v2.cpp", "lv_obj_add_style(row, &s_look, LV_STATE_PRESSED);\nrouter::PressedLookForTouchOnly(row);", []),
        ("v3.cpp", "lv_obj_add_style(control, &s.fill, LV_STATE_PRESSED);\nrouter::PressedLookForTouchOnly(control);",
         []),
        ("v4.cpp", "SetBadge(lv_obj_has_state(row, LV_STATE_FOCUS_KEY) || lv_obj_has_state(row, LV_STATE_PRESSED));", []),
        ("v5.c", "lv_obj_set_style_bg_color(b, c, LV_PART_MAIN | LV_STATE_PRESSED);", ["I9"]),
        # event codes read as tokens: casts, `| LV_EVENT_PREPROCESS`, LV_EVENT_ALL
        ("x.cpp", "lv_obj_add_event_cb(kb_, KeyCb, LV_EVENT_PRESSED, this);\nlv_obj_add_event_cb(kb_, ValCb,\n"
                  "    static_cast<lv_event_code_t>(LV_EVENT_VALUE_CHANGED | LV_EVENT_PREPROCESS), this);", []),
        ("x2.c", "lv_obj_add_event_cb(b, go, (lv_event_code_t)(LV_EVENT_PRESSED | LV_EVENT_PREPROCESS), NULL);", ["I1"]),
        ("x3.c", "lv_obj_add_event_cb(r, open, (lv_event_code_t)LV_EVENT_CLICKED, NULL);\n"
                 "lv_obj_add_event_cb(r, menu, LV_EVENT_LONG_PRESSED, NULL);", ["I2"]),
        ("x4.c", "lv_obj_add_event_cb(b, tick, LV_EVENT_PRESSED, NULL);\nlv_obj_add_event_cb(b, all_cb, LV_EVENT_ALL, NULL);",
         []),
        # line numbers across a form feed; strings that hold a comment opener; C extensions; only C and C++ read
        ("y.c", "int a;\f\nlv_obj_add_flag(l, LV_OBJ_FLAG_SCROLL_MOMENTUM); // input-exception: a bench test", []),
        ("y2.c", "httpd_uri_t u = { .uri = \"/*\" };\nlv_obj_add_flag(l, LV_OBJ_FLAG_SCROLL_MOMENTUM);\n"
                 "const char *e = \"*/\";", ["I6"]),
        ("y3.c", "char c = '\"'; /* lv_obj_add_flag(l, LV_OBJ_FLAG_SCROLL_MOMENTUM); */ int n = 1'000;", []),
        ("z.hxx", "lv_obj_add_flag(l, LV_OBJ_FLAG_SCROLL_ELASTIC);", ["I6"]),
        ("z2.css", ".a { touch-action: none; }", []),
        ("z3.ino", "lv_obj_set_scroll_momentum(list, true);", []),
    ]
    bad = 0
    for name, text, want in cases:
        got = sorted(msg.split()[0] for _, msg in scan_text(name, text))
        if got != sorted(want):
            bad += 1
            print(f"FAIL {name}: want {want}, got {got}")
    checks = [
        # a long line before a button call stays linear (a backtracking match took 37 s on 50,000 characters)
        ("timing", lambda: timed(lambda: scan_text("big.c", 'const char *img = "' + "a" * 20000
                                                    + '";\nlv_obj_t *b = lv_button_create(s);')) < 1.0),
        ("matches glob", lambda: matches("components/app_shell/screen_home.cpp", ("components/app_shell/screen_*",))),
        ("matches glob miss", lambda: not matches("components/app_shell/app_shell.cpp",
                                                  ("components/app_shell/screen_*",))),
        ("matches plain folder", lambda: matches("components/widgets/src/swipe.cpp", ("components/widgets/",))),
        ("reason: empty", lambda: none_read_reason(["a.c"], ()) == "UI_PATHS in .agents/project.py is empty"),
        ("reason: no match", lambda: none_read_reason(["a.c"], ("ui/",)) == "UI_PATHS matches no tracked file"),
        ("reason: not C", lambda: "none is C or C++" in none_read_reason(["ui/a.md"], ("ui/",))),
        ("reason: no kit", lambda: none_read_reason([], None) == "no tracked file is C or C++"),
    ]
    for label, ok in checks:
        if not ok():
            bad += 1
            print(f"FAIL {label}")
    total = len(cases) + len(checks)
    print(f"input_check self-test: {total - bad}/{total} passed")
    return 1 if bad else 0


def timed(fn) -> float:
    start = time.perf_counter()
    fn()
    return time.perf_counter() - start


def main(argv: list[str]) -> int:
    if argv[:1] == ["--test"]:
        return self_test()
    named = bool(argv)
    files = argv if named else ui_files()
    hits, read = [], []
    for f in files:
        if named and Path(f).suffix not in UI_EXT:
            print(f"{f}: skipped — not a C or C++ file")
            continue
        try:
            text = (ROOT / f).read_text(errors="replace")
        except OSError as e:
            if named:
                print(f"input check — cannot read {f}: {e.strerror}")
                return 2
            continue
        read.append(f)
        hits += [f"{f}:{n}: {msg}" for n, msg in scan_text(f, text)]
    for h in hits:
        print(h)
    limit = 0 if named else BASELINE
    if not read:
        why = "none of the named files is a C or C++ file that can be read" if named else \
            none_read_reason(tracked_files(), ui_patterns())
        print(f"I1–I9 input patterns — read no UI files ({why}); nothing was checked")
        return 0
    print(f"I1–I9 input patterns — {len(hits)} hits in {len(read)} C/C++ UI files read"
          + ("" if named else f" (baseline {BASELINE})"))
    if len(hits) > limit:
        print("FAIL — fix each hit, or mark a sanctioned one `input-exception` with its reason")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
