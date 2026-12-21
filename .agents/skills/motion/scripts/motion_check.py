#!/usr/bin/env python3
"""The motion skill's check: patterns in FolloUp's C and C++ UI files that put motion on the reTerminal Sticky's
e-paper glass, where nothing animates and every step of a move is a refresh — from references/motion.md (cited
`MOTION §n`) and DESIGN → Motion. It finds what a pattern shows; the glass finds the rest.

    python3 .agents/skills/motion/scripts/motion_check.py            # every UI file, against the baseline
    python3 .agents/skills/motion/scripts/motion_check.py FILE …     # some files, no baseline
    python3 .agents/skills/motion/scripts/motion_check.py --test     # the self-test

Which files: UI_PATHS from `.agents/project.py` (empty there means none yet); in a repo without it, every tracked C or
C++ file outside vendored and generated folders. A line that carries `motion-exception` is skipped — write the reason
beside it (the hardware test's benchmark, which moves a bar to measure the refresh, is the kind of exception meant).

  M1–M6  reserved numbers, never reused
  M7  a duration given as a literal number (`lv_anim_set_duration(&a, 300)`, `lv_obj_fade_in(obj, 300, 0)`,
      `lv_screen_load_anim(scr, type, 300, 0, false)`, a style transition's time) — take it from design_tokens.h
                                                                                             MOTION §3
  M8  something that travels on the linear path — an `lv_anim_t` moving x, y or translate with no path set (it
      defaults to `lv_anim_path_linear`) or set to linear, or an `lv_screen_load_anim` slide   MOTION §2
  M9  a full-screen opacity fade — `lv_screen_load_anim` with a FADE type, `lv_obj_fade_in/out` on the active screen
      or the top layer: many partials, or a full refresh, for one change of screen            MOTION §7.1
  M10 a scale, rotation or size animated — an `lv_anim_t` whose exec callback is LVGL's own width, height, image
      scale or image rotation setter, or a `lv_style_prop_t` array (a style transition's) listing a width, height,
      transform scale, zoom, rotation or angle                                                 MOTION §7.1
  M11 an animated scroll or value — `LV_ANIM_ON` passed anywhere (a scroll, a page turn, a value set), or
      `LV_OBJ_FLAG_SCROLL_ON_FOCUS` turned back on, which scrolls with `LV_ANIM_ON`: a partial for every step
                                                                                             MOTION §2, §7.1
  M12 something set to animate — `lv_anim_start`, `lv_anim_timeline_start`, `lv_spinner_create`, `lv_obj_fade_in/out`,
      a style transition (`lv_obj_set_style_transition`, `lv_style_set_transition`), an `lv_screen_load_anim` of any
      type but NONE, or an `anim_duration` (`anim_time`) style that is not 0: DESIGN → Motion → Nothing animates
                                                                                             MOTION §1, §2

What it cannot see: a redraw of more than changed, a self-update faster than `motion.self-update` written as an
`lv_timer` period, a pressed frame or a refresh the change did not need, a ghost or a print — the glass and a review
find those. Its limits: comments are skipped (never a `/*` or `//` inside a string). M7 passes a duration of 0 (no
motion) and any argument that names something (`kMotionKeyRepeatDelayMs`, `lv_anim_speed_clamped(…)`); M8 reads one
`lv_anim_t` from its `lv_anim_init` to its `lv_anim_start` in the same file, sees a path set by `lv_anim_set_path_cb`
(a name, `ns::Name` or `&name`) or by `a.path_cb =`, and knows only LVGL's own setters (`lv_obj_set_x`, `lv_obj_set_y`,
`lv_obj_set_style_translate_x`/`_y`, bare, `&`-taken or cast) — a project-defined exec callback such as `anim_x_cb`
is not followed; it skips a loop (`LV_ANIM_REPEAT_INFINITE`). M9 cannot see an opacity animation written by hand on a
full-screen object. M10 knows only LVGL's own setters passed straight to `lv_anim_set_exec_cb` and props listed in one
`lv_style_prop_t` array initialiser; a static style that sets a scale is not motion and passes. M11 reads the
`LV_ANIM_ON` token wherever it stands in code, and the scroll-on-focus flag set by `lv_obj_add_flag`, or by
`lv_obj_set_flag` or `lv_obj_update_flag` with anything but false or 0. M12 passes an `anim_duration` of a literal 0
only — a named constant is read as a duration, so a sanctioned one is marked. A pass is a floor, never a review.

Prints one line per hit — `file:line: M<n> what — fix` — then a count and how many C and C++ UI files it read; a named
file that cannot be read or is not a C or C++ file is said and not counted, and reading none is said plainly, since a
pass that read nothing checked nothing. A whole-tree run over BASELINE exits 1; a run on named files exits 1 on any
hit. Python 3.9+, standard library only.
"""

from __future__ import annotations

import fnmatch
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(subprocess.run(["git", "rev-parse", "--show-toplevel"], capture_output=True, text=True).stdout.strip()
            or ".")

# Hits sanctioned today, each with its reason. A new hit on a line you touched is yours to fix.
BASELINE = 0
C_EXT = {".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx"}  # the files M7–M12 read
UI_EXT = C_EXT
SKIP_DIRS = ("vendor/", "third_party/", "build/", "out/", ".cache/", ".venv/", "managed_components/", ".agents/",
             ".claude/", ".codex/", ".github/")

# Each call whose duration argument M7 reads, with that argument's index; the older names are the ones LVGL's api_map
# headers still map (`lv_anim_set_time` → `lv_anim_set_duration`, `_anim_time` → `_anim_duration`).
DURATION_ARG = {"lv_anim_set_duration": 1, "lv_anim_set_time": 1, "lv_anim_set_reverse_duration": 1,
                "lv_anim_set_reverse_time": 1, "lv_anim_set_playback_time": 1, "lv_anim_set_playback_duration": 1,
                "lv_obj_fade_in": 1, "lv_obj_fade_out": 1, "lv_screen_load_anim": 2, "lv_scr_load_anim": 2,
                "lv_style_transition_dsc_init": 3, "lv_obj_set_style_anim_duration": 1,
                "lv_obj_set_style_anim_time": 1, "lv_style_set_anim_duration": 1, "lv_style_set_anim_time": 1}
LV_CALL = re.compile(r"\b(" + "|".join(sorted(DURATION_ARG, key=len, reverse=True)) + r")\s*\(")
NUMBER = re.compile(r"\b(?:0[xX][0-9a-fA-F]+|\d+(?:\.\d*)?(?:[eE][-+]?\d+)?)[uUlLfF]*\b")
CAST = re.compile(r"\(\s*(?:const\s+)?(?:unsigned|signed|int|long|short|u?int(?:8|16|32|64)_t|size_t|float|double)"
                  r"(?:\s+(?:int|long))?\s*\)")
ANIM_INIT = re.compile(r"\blv_anim_init\s*\(\s*&?\s*([\w.\[\]]+(?:->[\w.\[\]]+)*)\s*\)")
# An exec callback passed as LVGL's own setter: bare, `&`-taken, C-cast or reinterpret_cast.
CB_PREFIX = r"(?:\(\s*\w+\s*\)\s*|reinterpret_cast\s*<\s*\w+\s*>\s*\(\s*)?&?\s*"
TRAVEL_CB = CB_PREFIX + r"(?:lv_obj_set_[xy]|lv_obj_set_style_translate_[xy])\b"
PATH_NAME = r"(&?\s*\w+(?:::\w+)*)"  # a path callback: `name`, `ns::Name`, `&name`
SCREEN_SLIDE = re.compile(r"\blv_scr(?:een)?_load_anim\s*\([^;]*?\bLV_SCR(?:EEN)?_LOAD_ANIM_(?:MOVE|OVER|OUT)_\w+")
SCREEN_FADE = re.compile(r"\blv_scr(?:een)?_load_anim\s*\([^;]*?\bLV_SCR(?:EEN)?_LOAD_ANIM_FADE_\w+"
                         r"|\blv_obj_fade_(?:in|out)\s*\(\s*(?:lv_screen_active|lv_scr_act|lv_layer_top)\s*\(\s*\)")
# M10: LVGL's own setters that resize, scale or rotate, taken straight as an exec callback (two-argument ones; a
# style setter takes a selector too, so it needs a project wrapper this check does not follow).
SIZE_CB = re.compile(r"\blv_anim_set_exec_cb\s*\([^,;]*,\s*" + CB_PREFIX +
                     r"(?:lv_obj_set_width|lv_obj_set_height|lv_image_set_scale(?:_[xy])?|lv_image_set_rotation"
                     r"|lv_img_set_zoom|lv_img_set_angle)\b")
PROP_ARRAY = re.compile(r"\blv_style_prop_t\s+\w+\s*\[\s*\w*\s*\]\s*=\s*\{([^}]*)\}")
SIZE_PROP = re.compile(r"\bLV_STYLE_(?:WIDTH|HEIGHT|TRANSFORM_(?:SCALE(?:_[XY])?|ZOOM|ROTATION|ANGLE|WIDTH|HEIGHT))\b")
# M11: an animated scroll or value, and LVGL's scroll on focus (which scrolls with LV_ANIM_ON) turned back on.
ANIM_ON = re.compile(r"\bLV_ANIM_ON\b")
FLAG_ADD = re.compile(r"\blv_obj_(add|set|update)_flag\s*\(")
SCROLL_ON_FOCUS = re.compile(r"\bLV_OBJ_FLAG_SCROLL_ON_FOCUS\b")
# M12: a call that sets something animating on the glass, and an anim_duration style (a switch's knob, a bar's value).
ANIMATES = re.compile(r"\b(?:lv_anim_start|lv_anim_timeline_start|lv_spinner_create|lv_obj_fade_in|lv_obj_fade_out"
                      r"|lv_obj_set_style_transition|lv_style_set_transition)\s*\(")
SCREEN_LOAD_ANIM = re.compile(r"\blv_scr(?:een)?_load_anim\s*\(")
LOAD_NONE = re.compile(r"\bLV_SCR(?:EEN)?_LOAD_ANIM_NONE\b")
ANIM_DURATION_STYLE = {"lv_obj_set_style_anim_duration", "lv_obj_set_style_anim_time", "lv_style_set_anim_duration",
                       "lv_style_set_anim_time"}
ZERO = re.compile(r"^\s*(?:\(\s*\w+\s*\)\s*)?0[uUlL]*\s*$")


C_TOKENS = re.compile(r"\"(?:\\.|[^\"\\\n])*\"|'(?:\\.|[^'\\\n])*'|/\*.*?(?:\*/|\Z)|//[^\n]*", re.S)


def blank_c_comments(text: str) -> str:
    """The text with C and C++ comments turned to spaces, newlines kept, so positions and line numbers still hold.
    Strings and character literals are read first and kept, so a `/*` or `//` inside one opens no comment."""
    def blank(m: re.Match) -> str:
        token = m.group(0)
        return token if token[0] in "\"'" else re.sub(r"[^\n]", " ", token)
    return C_TOKENS.sub(blank, text)


def call_args(text: str, open_paren: int) -> list:
    """The top-level arguments of the call whose `(` is at open_paren, as (start, text) pairs."""
    args, depth, start = [], 0, open_paren + 1
    for i in range(open_paren, len(text)):
        c = text[i]
        if c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
            if depth == 0:
                args.append((start, text[start:i]))
                return args
        elif c == "," and depth == 1:
            args.append((start, text[start:i]))
            start = i + 1
        elif c == ";":
            break
    return args


def number_value(literal: str) -> float:
    if literal.lower().startswith("0x"):
        return int(literal.rstrip("uUlL"), 16)
    return float(literal.rstrip("uUlLfF"))


def literal_duration(arg: str) -> bool:
    """Whether an argument is a number written in place: it names nothing (a token, a call) and is not 0, which
    means no motion."""
    numbers = NUMBER.findall(arg)
    rest = NUMBER.sub("", CAST.sub("", arg))
    return bool(numbers) and not re.search(r"\w", rest) and any(number_value(n) for n in numbers)


def linear_travel(text: str):
    """M8 for each lv_anim_t: from its lv_anim_init to its lv_anim_start, an x, y or translate setter on a linear
    path."""
    for m in ANIM_INIT.finditer(text):
        var = re.escape(m.group(1))
        start = re.compile(r"\blv_anim_start\s*\(\s*&?\s*" + var + r"\s*\)").search(text, m.end())
        if not start:
            continue
        block = text[m.end():start.start()]
        if re.search(r"\blv_anim_init\s*\(\s*&?\s*" + var + r"\s*\)", block):
            continue  # a later init of the same variable owns this start
        travel = re.search(r"\blv_anim_set_exec_cb\s*\(\s*&?\s*" + var + r"\s*,\s*" + TRAVEL_CB, block)
        if not travel or re.search(r"\blv_anim_set_repeat_count\s*\([^;]*LV_ANIM_REPEAT_INFINITE", block):
            continue
        paths = list(re.finditer(r"\blv_anim_set_path_cb\s*\(\s*&?\s*" + var + r"\s*,\s*" + PATH_NAME + r"\s*\)"
                                 r"|(?<![\w.>])" + var + r"\s*(?:\.|->)\s*path_cb\s*=\s*" + PATH_NAME, block))
        path = paths[-1] if paths else None  # the last one set wins
        name = re.sub(r"^&\s*|^.*::", "", (path.group(1) or path.group(2))) if path else None
        if path is None or name == "lv_anim_path_linear":
            yield m.end() + (path.start() if path else travel.start())


M11 = ("M11 an animated scroll or value — LV_ANIM_ON draws a partial for every step on the glass; pass LV_ANIM_OFF, "
       "so the change lands in one refresh (MOTION §2, §7.1)")
M11_FOCUS = ("M11 scroll on focus turned on — LVGL scrolls to the focused object with LV_ANIM_ON; leave the flag off "
             "and bring it into view with ui::ShowWhenFocused, which scrolls at once (MOTION §2)")
M12 = ("M12 something set to animate — nothing animates on the glass (DESIGN → Motion): a cut, still words for a wait, "
       "or mark a sanctioned bench animation motion-exception with its reason (MOTION §1, §2)")


def lvgl_hits(text: str):
    """M7–M12 in one C or C++ file's text: (position, message)."""
    code = blank_c_comments(text)
    for m in LV_CALL.finditer(code):
        args = call_args(code, m.end() - 1)
        index = DURATION_ARG[m.group(1)]
        if len(args) > index and literal_duration(args[index][1]):
            yield (args[index][0], "M7 a duration written as a number — take it from a motion token in "
                                   "design_tokens.h (MOTION §3)")
        if m.group(1) in ANIM_DURATION_STYLE and len(args) > index and not ZERO.match(args[index][1]):
            yield (m.start(), "M12 an anim_duration style that is not 0 — the widget would slide or glide on the "
                              "glass; set 0, as the toggle does (MOTION §2)")
    for pos in linear_travel(code):
        yield (pos, "M8 something that travels on the linear path — lv_anim_init leaves lv_anim_path_linear; an "
                    "exception sets its path (MOTION §2)")
    for m in SCREEN_SLIDE.finditer(code):
        yield (m.start(), "M8 an lv_screen_load_anim slide — a run of partials across the glass, on the linear "
                          "path; load the screen with no transition, a cut (MOTION §2, §7.1)")
    for m in SCREEN_FADE.finditer(code):
        yield (m.start(), "M9 a full-screen opacity fade — the glass has two levels on a partial, so a fade is many "
                          "partials or a full refresh for one change; a cut (MOTION §7.1)")
    for m in SIZE_CB.finditer(code):
        yield (m.start(), "M10 a size, scale or rotation animated — a refresh for every step, and a re-layout or a "
                          "resampled layer each time; a cut to the end state (MOTION §7.1)")
    for m in PROP_ARRAY.finditer(code):
        prop = SIZE_PROP.search(m.group(1))
        if prop:  # one hit per array
            yield (m.start(1) + prop.start(), "M10 a style transition on a size, scale or rotation — a refresh for "
                                              "every step; a cut to the end state (MOTION §7.1)")
    bare = C_TOKENS.sub(lambda t: re.sub(r"[^\n]", " ", t.group(0)), code)  # strings blanked too: a log line names it
    for m in ANIM_ON.finditer(bare):
        yield (m.start(), M11)
    for m in FLAG_ADD.finditer(code):
        args = call_args(code, m.end() - 1)
        if len(args) < 2 or not SCROLL_ON_FOCUS.search(args[1][1]):
            continue
        if m.group(1) == "add" or (len(args) > 2 and not re.match(r"^\s*(?:false|0)\s*$", args[2][1])):
            yield (m.start(), M11_FOCUS)
    for m in ANIMATES.finditer(code):
        yield (m.start(), M12)
    for m in SCREEN_LOAD_ANIM.finditer(code):
        args = call_args(code, m.end() - 1)
        if len(args) > 1 and not LOAD_NONE.search(args[1][1]):
            yield (m.start(), M12)


def ui_patterns() -> tuple | None:
    """UI_PATHS from the kit's settings, or None when the repo has no kit."""
    settings = ROOT / ".agents/project.py"
    if not settings.is_file():
        return None
    sys.path.insert(0, str(settings.parent))
    import project  # noqa: E402 — the kit's settings
    return tuple(getattr(project, "UI_PATHS", ()))


def matches(path: str, patterns) -> bool:
    """A folder ends in `/` and holds everything beneath it, a glob in it too (`components/app_shell/screen_*`); a
    glob; or a file."""
    def one(p: str) -> bool:
        glob = any(c in p for c in "*?[")
        if p.endswith("/"):
            return fnmatch.fnmatch(path, p + "*") if glob else path.startswith(p)
        return fnmatch.fnmatch(path, p) if glob else path == p
    return any(one(p) for p in patterns)


def ui_files() -> list[str]:
    tracked = subprocess.run(["git", "ls-files", "--cached", "--others", "--exclude-standard"], cwd=ROOT,
                             capture_output=True, text=True).stdout.splitlines()
    patterns = ui_patterns()
    keep = (lambda f: matches(f, patterns)) if patterns is not None else (lambda f: not f.startswith(SKIP_DIRS)
                                                                         and "/managed_components/" not in f)
    return [f for f in tracked if Path(f).suffix in UI_EXT and keep(f) and (ROOT / f).is_file()]


def line_of(text: str, pos: int) -> int:
    return text.count("\n", 0, pos) + 1


def scan_text(name: str, text: str) -> list[tuple[int, str]]:
    """Every hit in one file's text: (line, message). Only C and C++ files are read."""
    if Path(name).suffix not in C_EXT:
        return []
    lines = text.split("\n")  # as line_of counts: splitlines would also break at a form feed and shift every line
    hits: list[tuple[int, str]] = []
    for pos, msg in lvgl_hits(text):
        n = line_of(text, pos)
        if not (0 < n <= len(lines) and "motion-exception" in lines[n - 1]):
            hits.append((n, msg))
    return sorted(hits)


def self_test() -> int:
    cases = [
        # M7
        ("ba.c", "lv_anim_set_duration(&a, 300);", ["M7"]),
        ("bb.c", "lv_anim_set_duration(&a, kMotionKeyRepeatDelayMs);", []),
        ("bc.cpp", "lv_anim_set_time(&a, 250U);", ["M7"]),
        ("bd.c", "lv_anim_set_duration(&a, 0);  /* the change lands at once */", []),
        ("be.c", "lv_anim_set_duration(&a, lv_anim_speed_clamped(400, 120, 300));", []),
        ("bf.c", "lv_style_transition_dsc_init(&tr, props, lv_anim_path_ease_out, 200, 0, NULL);", ["M7"]),
        ("bg.c", "lv_style_transition_dsc_init(&tr, props, lv_anim_path_ease_out, MOTION_SHORT_MS, 0, NULL);", []),
        ("bh.c", "// lv_anim_set_duration(&a, 300);\nlv_anim_set_duration(&a, kExitMs);", []),
        ("bi.c", "lv_anim_set_duration(&a, 120);  // motion-exception: the benchmark's bar", []),
        # M8, with the M12 its lv_anim_start makes
        ("bj.c", "lv_anim_t a;\nlv_anim_init(&a);\nlv_anim_set_var(&a, card);\n"
                 "lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_y);\n"
                 "lv_anim_set_values(&a, 40, 0);\nlv_anim_set_duration(&a, ENTER_MS);\nlv_anim_start(&a);",
         ["M8", "M12"]),
        ("bk.c", "lv_anim_init(&a);\nlv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_y);\n"
                 "lv_anim_set_path_cb(&a, lv_anim_path_ease_out);\nlv_anim_start(&a);", ["M12"]),
        ("bl.cpp", "lv_anim_init(&anim_);\nlv_anim_set_exec_cb(&anim_, lv_obj_set_x);\n"
                   "lv_anim_set_path_cb(&anim_, lv_anim_path_linear);\nlv_anim_start(&anim_);", ["M8", "M12"]),
        ("bm.c", "lv_anim_init(&a);\nlv_anim_set_exec_cb(&a, lv_obj_set_x);\n"
                 "lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);\nlv_anim_start(&a);", ["M12"]),
        ("bn.c", "lv_anim_init(&a);\nlv_anim_set_exec_cb(&a, spinner_angle_cb);\n"
                 "lv_anim_start(&a);  // motion-exception: the bench's moving bar", []),
        ("bo.c", "lv_screen_load_anim(next, LV_SCREEN_LOAD_ANIM_MOVE_LEFT, SCREEN_MS, 0, false);", ["M8", "M12"]),
        ("bp.c", "lv_screen_load_anim(next, LV_SCREEN_LOAD_ANIM_NONE, 0, 0, false);", []),
        # M9
        ("bq.c", "lv_screen_load_anim(next, LV_SCREEN_LOAD_ANIM_FADE_IN, SCREEN_MS, 0, false);", ["M9", "M12"]),
        ("br.c", "lv_scr_load_anim(next, LV_SCR_LOAD_ANIM_FADE_ON, 500, 0, false);", ["M7", "M9", "M12"]),
        ("bs.c", "lv_obj_fade_in(lv_screen_active(), FADE_MS, 0);", ["M9", "M12"]),
        ("bt.c", "lv_obj_fade_in(badge, FADE_MS, 0);", ["M12"]),
        ("bv.h", "static const char *k = \"LV_ANIM_ON\"; /* lv_anim_start(&a); */", []),
        # M8 sees a path in the spellings code uses, and the casts an exec callback takes
        ("bw.cpp", "lv_anim_init(&a);\nlv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_y);\n"
                   "lv_anim_set_path_cb(&a, ui_theme::PathDecelerate);\n"
                   "lv_anim_start(&a);  // motion-exception: a test", []),
        ("bx.c", "lv_anim_init(&a);\nlv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_y);\n"
                 "lv_anim_set_path_cb(&a, &path);\nlv_anim_start(&a);", ["M12"]),
        ("by.c", "lv_anim_init(&a);\nlv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_y);\n"
                 "a.path_cb = lv_anim_path_ease_out;\nlv_anim_start(&a);", ["M12"]),
        ("bz.c", "lv_anim_init(&a);\nlv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_y);\n"
                 "a.path_cb = lv_anim_path_linear;\nlv_anim_start(&a);", ["M8", "M12"]),
        ("ca.cpp", "lv_anim_init(&a);\nlv_anim_set_exec_cb(&a, reinterpret_cast<lv_anim_exec_xcb_t>(lv_obj_set_y));\n"
                   "lv_anim_start(&a);", ["M8", "M12"]),
        ("cb.c", "lv_anim_init(&a);\nlv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)&lv_obj_set_y);\nlv_anim_start(&a);",
         ["M8", "M12"]),
        ("cc.c", "lv_anim_init(&a);\nlv_anim_set_exec_cb(&a, anim_x_cb);\nlv_anim_start(&a);", ["M12"]),
        ("cd.c", "lv_anim_init(&a);\nlv_anim_set_exec_cb(&a, lv_obj_set_x_ofs);\n", []),
        # a form feed does not shift lines, so an exception on the hit's line still holds
        ("ce.c", "\f\nlv_anim_set_duration(&a, 300);  // motion-exception: a test", []),
        ("cf.c", "\f\nlv_anim_set_duration(&a, 300);", ["M7"]),
        # a comment opener inside a string opens no comment
        ("cg.c", "const char *u = \"/*\";\nlv_anim_set_duration(&a, 300);\nconst char *v = \"*/\";", ["M7"]),
        ("ch.c", "char c = '\"'; /* lv_anim_set_duration(&a, 300); */", []),
        ("ci.hxx", "lv_anim_set_duration(&a, 300);", ["M7"]),
        # M10
        ("da.c", "lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_width);", ["M10"]),
        ("db.cpp", "lv_anim_set_exec_cb(&a, reinterpret_cast<lv_anim_exec_xcb_t>(lv_image_set_scale));", ["M10"]),
        ("dc.c", "lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_image_set_rotation);  "
                 "// motion-exception: a bench test of rotation", []),
        ("dd.c", "lv_anim_set_exec_cb(&a, set_width_cb);", []),
        ("de.c", "/* lv_anim_set_exec_cb(&a, lv_obj_set_height); */", []),
        ("df.c", "static const lv_style_prop_t props[] = {LV_STYLE_TRANSFORM_SCALE_X, LV_STYLE_TRANSFORM_SCALE_Y, 0};",
         ["M10"]),
        ("dg.c", "static const lv_style_prop_t props[] = {LV_STYLE_BG_COLOR, LV_STYLE_OPA, LV_STYLE_TRANSLATE_Y, 0};",
         []),
        ("dh.c", "lv_style_set_transform_scale(&style_big, 280);", []),
        ("di.cpp", "constexpr lv_style_prop_t kPressProps[] = {\n  LV_STYLE_WIDTH,\n  LV_STYLE_PROP_INV,\n};",
         ["M10"]),
        ("dj.c", "lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_width_px);", []),
        # M11: an animated scroll or value, scroll on focus turned on
        ("fa.cpp", "lv_obj_scroll_to_y(band, page * kView, LV_ANIM_ON);", ["M11"]),
        ("fb.cpp", "lv_obj_scroll_to_y(band, page * kView, LV_ANIM_OFF);", []),
        ("fc.c", "lv_obj_scroll_to_view_recursive(show, LV_ANIM_ON);", ["M11"]),
        ("fd.c", "lv_bar_set_value(bar, level, LV_ANIM_ON);", ["M11"]),
        ("fe.c", "lv_obj_add_flag(row, LV_OBJ_FLAG_SCROLL_ON_FOCUS);", ["M11"]),
        ("ff.cpp", "lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLL_ON_FOCUS);", []),
        ("fg.c", "lv_obj_set_flag(row, LV_OBJ_FLAG_SCROLL_ON_FOCUS, true);", ["M11"]),
        ("fh.c", "lv_obj_update_flag(row, LV_OBJ_FLAG_SCROLL_ON_FOCUS, false);", []),
        ("fi.c", "lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLL_ON_FOCUS);", ["M11"]),
        ("fj.cpp", "// LVGL's own scroll animates with LV_ANIM_ON, which the glass would draw frame by frame\n"
                   "lv_obj_scroll_to_view_recursive(show, LV_ANIM_OFF);", []),
        ("fk.c", "lv_obj_scroll_by(page, 0, dy, LV_ANIM_ON);  // motion-exception: a bench test", []),
        # M12: something set to animate
        ("ga.c", "lv_obj_t *s = lv_spinner_create(scr);", ["M12"]),
        ("gb.cpp", "lv_obj_set_style_transition(row, &tr, LV_STATE_PRESSED);", ["M12"]),
        ("gc.c", "lv_style_set_transition(&st, &tr);", ["M12"]),
        ("gd.cpp", "lv_obj_set_style_anim_duration(toggle, 0, 0);  // nothing slides (DESIGN → Motion)", []),
        ("ge.cpp", "lv_obj_set_style_anim_duration(toggle, kKnobMs, 0);", ["M12"]),
        ("gf.c", "lv_obj_set_style_anim_duration(sw, 200, 0);", ["M7", "M12"]),
        ("gg.c", "lv_anim_timeline_start(tl);", ["M12"]),
        ("gh.c", "lv_screen_load_anim(next, kLoad, 0, 0, false);", ["M12"]),
        ("gi.c", "lv_screen_load(next);", []),
        ("gj.c", "lv_style_set_anim_time(&st, (uint32_t)0);", []),
        ("gk.c", "lv_timer_create(OnStep, dt::kMotionSelfUpdateDelayMs, row);", []),
        # only C and C++ files are read
        ("ea.css", ".m { transition: all 200ms; }", []),
        ("eb.tsx", "lv_anim_set_duration(&a, 300);", []),
    ]
    bad = 0
    for name, text, want in cases:
        got = sorted(msg.split()[0] for _, msg in scan_text(name, text))
        if got != sorted(want):
            bad += 1
            print(f"FAIL {name}: want {want}, got {got}")
    # UI_PATHS matching: a glob, and a folder with or without one, hold the files beneath them.
    globs = [("components/app_shell/screen_home.cpp", ("components/app_shell/screen_*",), True),
             ("components/app_shell/app_shell.cpp", ("components/app_shell/screen_*",), False),
             ("components/widgets/src/list_view.cpp", ("components/widgets/",), True),
             ("components/devices/devices.cpp", ("components/widgets/", "components/folloup/"), False),
             ("components/ui_toast/src/a.cpp", ("components/ui_*/",), True)]
    for path, patterns, want in globs:
        if matches(path, patterns) != want:
            bad += 1
            print(f"FAIL matches({path!r}, {patterns}): want {want}")
    # The count is of UI files read: a missing or non-UI named file is said, never counted.
    with tempfile.TemporaryDirectory() as tmp:
        good = Path(tmp, "ok.c")
        good.write_text("lv_obj_scroll_to_y(band, y, LV_ANIM_OFF);\n")
        runs = [([str(Path(tmp, "missing.cpp"))], ["cannot be read", "in 0 C/C++ UI files", "read no UI files"]),
                ([str(Path(tmp, "README.md"))], ["not a UI file", "in 0 C/C++ UI files", "read no UI files"]),
                ([str(Path(tmp, "style.css"))], ["not a UI file", "in 0 C/C++ UI files", "read no UI files"]),
                ([str(good)], ["in 1 C/C++ UI files"])]
        for files, wants in runs:
            out = "\n".join(run(files, named=True)[0])
            for want in wants:
                if want not in out:
                    bad += 1
                    print(f"FAIL run({Path(files[0]).name}): no {want!r} in\n{out}")
            if len(wants) == 1 and "read no UI files" in out:
                bad += 1
                print(f"FAIL run({Path(files[0]).name}): said it read nothing")
    total = len(cases) + len(globs) + 4
    print(f"motion_check self-test: {total - bad}/{total} passed")
    return 1 if bad else 0


def main(argv: list[str]) -> int:
    if argv[:1] == ["--test"]:
        return self_test()
    named = bool(argv)
    lines, code = run(argv if named else ui_files(), named)
    for line in lines:
        print(line)
    return code


def run(files: list, named: bool) -> tuple:
    """Scan the files; the lines to print and the exit code. Counts only the UI files actually read."""
    out: list[str] = []
    hits: list[str] = []
    read: list[str] = []
    for f in files:
        if Path(f).suffix not in UI_EXT:
            out.append(f"{f}: not a UI file (C or C++) — skipped")
            continue
        try:
            text = (ROOT / f).read_text(errors="replace")
        except OSError:
            out.append(f"{f}: cannot be read — not checked")
            continue
        read.append(f)
        hits += [f"{f}:{n}: {msg}" for n, msg in scan_text(f, text)]
    out += hits
    limit = 0 if named else BASELINE
    out.append(f"M7–M12 motion patterns — {len(hits)} hits in {len(read)} C/C++ UI files"
               + ("" if named else f" (baseline {BASELINE})"))
    if not read:
        why = ("no named file is a readable C or C++ file" if named
               else "UI_PATHS in .agents/project.py is empty or matches no file" if ui_patterns() is not None
               else "no tracked file is C or C++")
        out.append(f"read no UI files — nothing was checked: {why}")
    if len(hits) > limit:
        out.append("FAIL — fix each hit, or mark a sanctioned one `motion-exception` with its reason")
        return out, 1
    return out, 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
