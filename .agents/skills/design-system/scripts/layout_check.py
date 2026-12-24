#!/usr/bin/env python3
"""The design-system skill's layout check: patterns in FolloUp's C and C++ UI files that break a layout on the
reTerminal Sticky's 480 × 800 glass, drawn by LVGL, from references/layout.md (cited `LAYOUT §n`). It finds what a
line of code shows; the host screen audit and the glass find the rest.

    python3 .agents/skills/design-system/scripts/layout_check.py            # every UI file, against the baseline
    python3 .agents/skills/design-system/scripts/layout_check.py FILE …     # some files, no baseline
    python3 .agents/skills/design-system/scripts/layout_check.py --test     # the self-test

Which files: the C and C++ files UI_PATHS in `.agents/project.py` matches (empty there means none yet), and every file of
G7's scope; in a repo without the kit, every tracked C and C++ file outside vendored and generated folders. A line that
carries `layout-exception` is skipped — write the reason beside it — and a G7 line is skipped by `kit-exception`.

  G4  a spacing value off the base grid — a literal in LVGL's `pad_*` and `margin_*` style setters
      (`lv_obj_set_style_pad_all(obj, 10, 0)`, `lv_style_set_margin_top(&s, 6)`) that is not a multiple of the
      brief's base, and the same in the kit's spacing calls (`widgets::SpaceAbove(x, 6)`, a `MakeStack` top,
      bottom or gap)                                                                            LAYOUT §7
  G6  an object placed at literal coordinates — `lv_obj_set_pos(obj, 12, 40)`                  LAYOUT §12
  G7  a layout or a surface written outside the kit — in FolloUp's screens (`components/folloup/`) and the kit page
      (`tests/host/kit_page.cpp`), never in `components/widgets/` and `components/ui/`, where the kit's pieces are made:
      `lv_obj_set_style_pad_*`, `margin_*`, `bg_color`, `border_*`, `radius` or `text_align` (and `lv_style_set_` of
      them), `lv_obj_set_flex_flow`, and an `lv_obj_create` object placed by `lv_obj_set_pos`. The kit is the one
      source of the design (DESIGN → Components → The kit): a screen takes a margin, a gap, a rule, a surface or a
      title from `widgets/layout.h` or a widget, or a line says why not with `kit-exception: <reason>`; a number
      handed to `SpaceAbove`, `SpaceBelow` or a `MakeStack` top, bottom or gap, where a spacing token belongs, is G7
      there too                                                                                 LAYOUT §12

  G1, G2, G3 and G5 are reserved numbers, never reused.

The base: the greatest common divisor of the spacing scale's steps in DESIGN.md's front matter — the `spacing` group's
t-shirt keys (`xs`, `sm`, `md`, `lg`, `xl`, `2xl` and their kin), or every whole-pixel value in the group when it has
none — when that gives 2 or more; 4 otherwise. FolloUp's `xs` to `2xl` give 4. 0, 1 and 2 px pass as hairlines.

What it cannot see: a gap on the base but off the brief's scale, or a literal where a token belongs; a focus ring
clipped at the glass's edge; a page that holds a part row; a screen with two purposes; a layout written in another way
than the calls G7 names. Its limits: G4 passes any value that names something (a token, `lv_dpx(…)`, an expression); G7
reads a call by its name and an object by the name it is assigned to in one function; every check reads C and C++ files
(`.c`, `.cc`, `.cpp`, `.cxx`, `.h`, `.hh`, `.hpp`, `.hxx`) and skips their comments, never a `/*` inside a string. A pass
is a floor, never a review. The screen audit's frames gate (tests/host/approved_frames.sha) holds what G7 cannot: a
frame of the audit — a screen, an overlay, the status line, a page of the kit — that draws a pixel other than the approved one fails the audit.

Prints one line per hit — `file:line: G<n> what — fix` — then a count, how many UI files it read, and where the base
came from; a named file that cannot be read or is not C or C++ is said and not counted, and reading none is said
plainly. A whole-tree run over BASELINE exits 1; a run on named files exits 1 on any hit. Python 3.9+, standard
library only.
"""

from __future__ import annotations

import fnmatch
import math
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(subprocess.run(["git", "rev-parse", "--show-toplevel"], capture_output=True, text=True).stdout.strip()
            or ".")

# Hits sanctioned today, each with its reason. A new hit on a line you touched is yours to fix.
BASELINE = 0
C_EXT = {".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx"}  # LVGL screens and the token header
UI_EXT = C_EXT
SKIP_DIRS = ("node_modules/", "vendor/", "third_party/", "build/", "dist/", "out/", "coverage/", ".cache/", ".venv/",
             "managed_components/", ".agents/", ".claude/", ".codex/", ".github/")

DEFAULT_BASE = 4  # the base grid every spacing value lands on when the brief names no scale; an 8 base lands on it too
HAIRLINES = {0.0, 1.0, 2.0}

# DESIGN.md in Google's format: a `spacing:` group in the YAML front matter, `  md: 16px` a line (DESIGN_BRIEF §1)
FRONT = re.compile(r"\A---[ \t]*\n(.*?)\n---[ \t]*$", re.S | re.M)
SPACE_GROUP = re.compile(r"^spacing:[ \t]*(?:#.*)?\n((?:[ \t]+.*\n?|[ \t]*\n)+)", re.M)
SPACE_LINE = re.compile(r"^([ \t]+)([\w-]+):[ \t]*[\"']?(\d+(?:\.\d+)?)[ \t]*(?:px)?[\"']?[ \t]*(?:#.*)?$", re.M)
SCALE_KEY = re.compile(r"^(?:\d?x*s|sm|md|lg|\d?x*l)$")  # xs, 2xs, xxs, sm, md, lg, xl, 2xl, xxl …

# G4
LV_SPACE = re.compile(r"\blv_(?:obj_set_style|style_set)_(?:pad|margin)_(?:all|top|bottom|left|right|row|column|hor|ver"
                      r"|gap)\s*\(")
# G4 and G7 in the kit's own spacing calls: SpaceAbove/SpaceBelow's distance, MakeStack's top, bottom and gap
KIT_SPACE = re.compile(r"\b(?:widgets::)?Space(?:Above|Below)\s*\(")
KIT_STACK = re.compile(r"\b(?:widgets::)?MakeStack\s*\(")
STACK_FIELD = re.compile(r"\.(?:top|bottom|gap)\s*=\s*([^,}]+)")
# G6
SET_POS = re.compile(r"\blv_obj_set_pos\s*\(")
# G7: the files it reads — FolloUp's screens and the kit page — and the folders where the kit's pieces are made, which it never reads
G7_PATHS = ("components/folloup/", "tests/host/kit_page.cpp")
G7_KIT = ("components/widgets/", "components/ui/")
G7_STYLE = re.compile(r"\blv_(?:obj_set_style|style_set)_(?:pad_\w+|margin_\w+|bg_color|border_\w+|radius|text_align)\s*\(")
G7_FLEX = re.compile(r"\blv_obj_set_flex_flow\s*\(")
G7_CREATE = re.compile(r"([\w.\[\]>-]+)\s*=\s*lv_obj_create\s*\(")
C_STRINGS = re.compile(r"\"(?:\\.|[^\"\\\n])*\"|'(?:\\.|[^'\\\n])*'")
NUMBER = re.compile(r"\b(?:0[xX][0-9a-fA-F]+|\d+(?:\.\d*)?(?:[eE][-+]?\d+)?)[uUlLfF]*\b")
CAST = re.compile(r"\(\s*(?:const\s+)?(?:unsigned|signed|int|long|short|u?int(?:8|16|32|64)_t|size_t|float|double"
                  r"|lv_coord_t|int32_t)(?:\s+(?:int|long))?\s*\)")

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


def literal(arg: str) -> float | None:
    """The number an argument is, when it is only a number (a cast allowed); None when it names something."""
    rest = NUMBER.sub("", CAST.sub("", arg)).replace("-", "")
    numbers = NUMBER.findall(arg)
    if len(numbers) != 1 or re.search(r"\w", rest):
        return None
    n = numbers[0].rstrip("uUlLfF")
    value = float(int(n, 16)) if n.lower().startswith("0x") else float(n)
    return -value if arg.strip().startswith("-") else value


def off_grid(value: float, base: int) -> bool:
    v = abs(value)
    return v not in HAIRLINES and abs(v / base - round(v / base)) > 1e-6


def parse_base(design: str) -> int | None:
    """The brief's spacing base: the greatest common divisor of its front matter's spacing scale — the `spacing`
    group's t-shirt keys at its first level, or every whole-pixel value in the group when it has none — above the
    hairlines; None when that gives no base of 2 or more."""
    front = FRONT.match(design)
    group = SPACE_GROUP.search(front.group(1) + "\n") if front else None
    if not group:
        return None
    lines = SPACE_LINE.findall(group.group(1))
    if not lines:
        return None
    top = min(len(indent) for indent, _, _ in lines)
    scale = [v for indent, key, v in lines if len(indent) == top and SCALE_KEY.match(key)]
    values = scale or [v for _, _, v in lines]
    steps = {int(float(v)) for v in values if float(v).is_integer() and float(v) not in HAIRLINES}
    base = 0
    for step in steps:
        base = math.gcd(base, step)
    return base if base >= 2 else None


def project_base() -> tuple:
    """(base, where it came from): the repo's DESIGN.md when its spacing scale gives one, 4 otherwise."""
    design = ROOT / "DESIGN.md"
    if design.is_file():
        base = parse_base(design.read_text(errors="replace"))
        if base:
            return base, "DESIGN.md"
    return DEFAULT_BASE, "the default"


def in_g7_scope(name: str) -> bool:
    """Whether G7 reads this file: FolloUp's screens and the kit page, never the kit's own folders."""
    return matches(name, G7_PATHS) and not matches(name, G7_KIT)


def g7_hits(code: str):
    """G7 in one file's text, comments blanked: (position, message)."""
    code = C_STRINGS.sub(lambda m: re.sub(r"[^\n]", " ", m.group(0)), code)  # a call named in a string is no call
    mark = "mark the line `kit-exception: <reason>`"
    for m in G7_STYLE.finditer(code):
        yield (m.start(), f"G7 `{m.group(0).rstrip('( ')}` written outside the kit — take it from widgets/layout.h or a "
                          f"widget, or {mark} (DESIGN → Components → The kit)")
    for m in G7_FLEX.finditer(code):
        yield (m.start(), f"G7 `lv_obj_set_flex_flow` written outside the kit — a widgets::MakeStack, or {mark}")
    for m in G7_CREATE.finditer(code):
        var = re.escape(m.group(1))
        end = code.find("\n}", m.end())  # the function's close: an object is placed in the function that made it
        region = code[m.end(): end if end >= 0 else len(code)]
        for p in re.finditer(r"\blv_obj_set_pos\s*\(\s*" + var + r"\s*,", region):
            yield (m.end() + p.start(), f"G7 an `lv_obj_create` object `{m.group(1)}` placed by `lv_obj_set_pos` — a "
                                        f"widgets::MakePlaced, MakePageTitle or MakeCardSurface, or {mark}")


def kit_spacing(code: str):
    """The literal distances handed to the kit's spacing calls: (position, px) for each SpaceAbove/SpaceBelow distance
    and each MakeStack top, bottom or gap that is only a number; a token or an expression of tokens is not one."""
    for m in KIT_SPACE.finditer(code):
        args = call_args(code, m.end() - 1)
        if len(args) > 1:
            value = literal(args[1][1])
            if value is not None:
                yield (args[1][0], value)
    for m in KIT_STACK.finditer(code):
        args = call_args(code, m.end() - 1)
        if len(args) > 1:
            for f in STACK_FIELD.finditer(args[1][1]):
                value = literal(f.group(1))
                if value is not None:
                    yield (args[1][0] + f.start(1), value)


def lvgl_hits(text: str, base: int = DEFAULT_BASE, g7: bool = False):
    """G4 and G6 in one C or C++ file's text, and G7 when `g7`: (position, message)."""
    code = blank_c_comments(text)
    if g7:
        yield from g7_hits(code)
    for pos, value in kit_spacing(code):
        if off_grid(value, base):
            yield (pos, f"G4 a spacing of {value:g} px is off the base grid of {base} — the brief's spacing token "
                        f"(LAYOUT §7)")
        elif g7 and value:
            yield (pos, f"G7 a kit spacing of {value:g} px written as a number — a spacing token, or the difference "
                        f"of two (DESIGN → Components → The kit), or mark the line `kit-exception: <reason>`")
    for m in LV_SPACE.finditer(code):
        args = call_args(code, m.end() - 1)
        if len(args) > 1:
            value = literal(args[1][1])
            if value is not None and off_grid(value, base):
                yield (args[1][0], f"G4 a spacing of {value:g} px is off the base grid of {base} — the brief's "
                                   f"spacing token (LAYOUT §7)")
    for m in SET_POS.finditer(code):
        args = call_args(code, m.end() - 1)
        if len(args) > 2:
            x, y = literal(args[1][1]), literal(args[2][1])
            if x is not None and y is not None and (x or y):
                yield (m.start(), "G6 an object placed at literal coordinates — a flex or grid container, or "
                                  "lv_obj_align to its parent (LAYOUT §12)")


def ui_patterns() -> tuple | None:
    """UI_PATHS from the kit's settings, or None when the repo has no kit."""
    settings = ROOT / ".agents/project.py"
    if not settings.is_file():
        return None
    sys.path.insert(0, str(settings.parent))
    import project  # noqa: E402 — the kit's settings
    return tuple(getattr(project, "UI_PATHS", ()))


def matches(path: str, patterns) -> bool:
    """A folder ends in `/` and holds everything beneath it, a glob in it too (`components/ui_*/`); a glob; or a
    file."""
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
    keep = ((lambda f: matches(f, patterns) or in_g7_scope(f)) if patterns is not None
            else (lambda f: not f.startswith(SKIP_DIRS) and "/managed_components/" not in f))
    return [f for f in tracked if Path(f).suffix in UI_EXT and keep(f) and (ROOT / f).is_file()]


def line_of(text: str, pos: int) -> int:
    return text.count("\n", 0, pos) + 1


def scan_text(name: str, text: str, base: int = DEFAULT_BASE) -> list[tuple[int, str]]:
    """Every hit in one file's text: (line, message). A file that is not C or C++ has none."""
    if Path(name).suffix not in C_EXT:
        return []
    lines = text.split("\n")  # as line_of counts: splitlines would also break at a form feed and shift every line
    hits: list[tuple[int, str]] = []
    for pos, msg in lvgl_hits(text, base, in_g7_scope(name)):
        n = line_of(text, pos)
        marker = "kit-exception" if msg.startswith("G7") else "layout-exception"
        if not (0 < n <= len(lines) and marker in lines[n - 1]):
            hits.append((n, msg))
    return sorted(set(hits))


def self_test() -> int:
    cases = [
        ("ba.c", "lv_obj_set_style_pad_all(card, 10, 0);", ["G4"]),
        ("bb.c", "lv_obj_set_style_pad_row(list, design_tokens::kSpacingItem, 0);", []),
        ("bc.c", "lv_style_set_pad_column(&style, 12);", []),
        ("bd.cpp", "lv_obj_set_style_margin_left(obj, lv_dpx(10), 0);", []),
        ("be.c", "lv_obj_set_pos(btn, 12, 40);", ["G6"]),
        ("bf.c", "lv_obj_set_pos(btn, 0, 0);", []),
        ("bg.c", "lv_obj_set_pos(btn, x, y);", []),
        ("bh.c", "// lv_obj_set_pos(btn, 12, 40);\nlv_obj_align(btn, LV_ALIGN_BOTTOM_MID, 0, -kSpacingLg);", []),
        ("bi.c", "lv_obj_set_pos(cursor, 3, 5);  // layout-exception: the keyboard's caret follows the text", []),
        ("bj.h", "static const char *k = \"pad 13 px at 12, 40\";", []),
        ("bk.c", "lv_obj_set_style_pad_top(obj, (int32_t)6, 0);", ["G4"]),
        ("bn.c", "lv_obj_set_style_pad_all(row, 2, 0);  lv_style_set_margin_top(&s, 1);", []),
        ("bo.cpp", "lv_style_set_pad_hor(&kRow, kSpacingEdge + 1);", []),
        # a form feed does not shift lines, so an exception on the hit's line still holds
        ("bl.c", "\f\nlv_obj_set_pos(a, 3, 5);  // layout-exception: a test", []),
        # a comment opener inside a string opens no comment
        ("bm.c", "const char *u = \"/*\";\nlv_obj_set_pos(a, 3, 5);\nconst char *v = \"*/\";", ["G6"]),
        # files that are not C or C++ are not read
        ("u.css", ".a { padding: 13px; }", []),
        ("aa.py", "lv_obj_set_pos(a, 3, 5)", []),
        # G7: a layout or surface written in FolloUp's screens or the kit page, not in the kit's own folders
        ("components/folloup/a.cpp", "lv_obj_set_style_pad_hor(content, dt::kSpacingMd, 0);", ["G7"]),
        ("components/folloup/a.cpp", "lv_obj_set_style_margin_top(list, dt::kSpacingMd, 0);", ["G7"]),
        ("components/folloup/a.cpp", "lv_obj_set_style_bg_color(card, ui::Fill(dt::kColorBand), 0);", ["G7"]),
        ("components/folloup/a.cpp", "lv_obj_set_style_border_width(card, 2, 0);", ["G7"]),
        ("components/folloup/a.cpp", "lv_obj_set_style_radius(card, dt::kRounded2xl, 0);", ["G7"]),
        ("components/folloup/a.cpp", "lv_obj_set_style_text_align(words, LV_TEXT_ALIGN_CENTER, 0);", ["G7"]),
        ("components/folloup/a.cpp", "lv_style_set_pad_row(&s, dt::kSpacingMd);", ["G7"]),
        ("components/folloup/a.cpp", "lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);", ["G7"]),
        ("tests/host/kit_page.cpp", "lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);", ["G7"]),
        ("components/folloup/a.cpp", "lv_obj_t *card = lv_obj_create(root);\nlv_obj_set_pos(card, x, y);\n}", ["G7"]),
        ("components/folloup/a.cpp", "s.p.card = lv_obj_create(root);\nlv_obj_set_pos(s.p.card, kX, kY);\n}", ["G7"]),
        # one hit for a line that breaks two rules (G4's off-grid 10 and G7's pad)
        ("components/folloup/a.cpp", "lv_obj_set_style_pad_all(card, 10, 0);", ["G4", "G7"]),
        # an exception on the line, with its reason
        ("components/folloup/a.cpp", "lv_obj_set_style_margin_top(list, dt::kSpacingMd, 0);  // kit-exception: the earlier firmware's own distance", []),
        ("components/folloup/a.cpp", "lv_obj_set_style_pad_all(card, 10, 0);  // kit-exception: a test", ["G4"]),
        ("components/folloup/a.cpp", "lv_obj_set_style_pad_all(card, 10, 0);  // layout-exception: a test", ["G7"]),
        # never in the kit's own folders, nor in a file G7 does not read
        ("components/widgets/src/a.cpp", "lv_obj_set_style_pad_hor(content, dt::kSpacingMd, 0);\nlv_obj_set_flex_flow(c, LV_FLEX_FLOW_ROW);", []),
        ("components/ui/ui.cpp", "lv_obj_set_style_radius(card, dt::kRounded2xl, 0);", []),
        ("tests/host/other_test.cpp", "lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);", []),
        # what is not a layout or a surface: opacity, size, the flags, a call that places a kit piece, a plain create and a place of another object
        ("components/folloup/a.cpp", "lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);\nlv_obj_set_size(card, 10, 20);\nlv_obj_add_flag(card, LV_OBJ_FLAG_IGNORE_LAYOUT);", []),
        ("components/folloup/a.cpp", "lv_obj_t *b = lv_obj_create(root);\n}\nlv_obj_set_pos(b, x, y);", []),
        ("components/folloup/a.cpp", "lv_obj_t *b = lv_obj_create(root);\nlv_obj_set_pos(other, x, y);\n}", []),
        ("components/folloup/a.cpp", "// lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);\nconst char *k = \"lv_obj_set_style_radius(\";", []),
        # the kit's spacing calls: an off-grid number is G4 anywhere; on a screen any number is G7, a token is neither
        ("bp.cpp", "widgets::SpaceAbove(x, 6);", ["G4"]),
        ("bq.cpp", "widgets::MakeStack(root, {.row = true, .gap = 10});", ["G4"]),
        ("br.cpp", "widgets::SpaceBelow(x, 8);", []),
        ("components/folloup/a.cpp", "widgets::SpaceAbove(x, 6);", ["G4"]),
        ("components/folloup/a.cpp", "widgets::SpaceBelow(x, 8);", ["G7"]),
        ("components/folloup/a.cpp", "widgets::MakeStack(root, {.top = 16, .gap = dt::kSpacingSm});", ["G7"]),
        ("tests/host/kit_page.cpp", "widgets::SpaceAbove(x, dt::kSpacingGroup - dt::kSpacingItem);", []),
        ("components/folloup/a.cpp", "widgets::MakeStack(root, {.side = widgets::SideMargin::kPort, .top = 0, .gap = dt::kSpacingMd});", []),
        ("components/folloup/a.cpp", "widgets::SpaceAbove(x, 8);  // kit-exception: a test", []),
    ]
    bad = 0
    for name, text, want in cases:
        got = sorted(msg.split()[0] for _, msg in scan_text(name, text))
        if got != sorted(want):
            bad += 1
            print(f"FAIL {name}: want {want}, got {got}")
    # A brief's 2 px base passes a 6 px gap that the default 4 flags.
    two = sorted(msg.split()[0] for _, msg in scan_text("t.c", "lv_obj_set_style_pad_all(o, 6, 0);", 2))
    if two:
        bad += 1
        print(f"FAIL base 2: want [], got {two}")
    # The brief's spacing scale gives the base.
    folloup = ("---\nname: FolloUp\nspacing:\n  xs: 4px\n  sm: 8px\n  md: 16px\n  lg: 24px\n  xl: 32px\n  2xl: 48px\n"
               "  edge: \"{spacing.lg}\"  # the side margins\n  status-mark: 85px\n  scroll-x: 467px\n"
               "  # the gaps by role\n  stroke:\n    hairline: 2px\n    default: 3px\nrounded:\n  sm: 6px\n---\n")
    base_cases = [(parse_base(folloup), 4),
                  (parse_base("---\nname: x\nspacing:\n  xs: 4px\n  sm: 8px\n  md: \"12px\"  # rows\n"
                              "  hairline: 2px\nrounded:\n  sm: 6px\n---\n"), 4),
                  (parse_base("---\nspacing:\n  xxs: 2px\n  xs: 6px\n  sm: 10px\n---\n"), 2),
                  (parse_base("---\nspacing:\n  row: 8px\n  gap: 16px\n  edge: 24px\n---\n"), 8),
                  (parse_base("---\nspacing:\n  a: 5px\n  b: 7px\n---\n"), None),
                  (parse_base("# No scale\n"), None),
                  (parse_base("---\ncolors:\n  md: 12px\n---\nspacing:\n  sm: 6px\n"), None)]
    for got, want in base_cases:
        if got != want:
            bad += 1
            print(f"FAIL parse_base: want {want}, got {got}")
    # UI_PATHS matching: a folder with a glob holds the files beneath it.
    globs = [("components/ui_toast/toast.cpp", ("components/ui_*/",), True),
             ("components/audio/a.cpp", ("components/ui_*/",), False),
             ("components/folloup/src/home.cpp", ("components/folloup/",), True),
             ("main/app.c", ("components/",), False)]
    for path, patterns, want in globs:
        if matches(path, patterns) != want:
            bad += 1
            print(f"FAIL matches({path!r}, {patterns}): want {want}")
    # The count is of UI files read: a missing or non-UI named file is said, never counted.
    with tempfile.TemporaryDirectory() as tmp:
        good = Path(tmp, "ok.c")
        good.write_text("lv_obj_set_style_pad_all(card, kSpacingMd, 0);\n")
        runs = [([str(Path(tmp, "missing.cpp"))], ["cannot be read", "in 0 UI files", "read no UI files"]),
                ([str(Path(tmp, "README.md"))], ["not a C or C++ file", "in 0 UI files", "read no UI files"]),
                ([str(Path(tmp, "a.css"))], ["not a C or C++ file", "in 0 UI files", "read no UI files"]),
                ([str(good)], ["in 1 UI files (1 C/C++)"])]
        for files, wants in runs:
            out = "\n".join(run(files, named=True)[0])
            for want in wants:
                if want not in out:
                    bad += 1
                    print(f"FAIL run({Path(files[0]).name}): no {want!r} in\n{out}")
            if len(wants) == 1 and "read no UI files" in out:
                bad += 1
                print(f"FAIL run({Path(files[0]).name}): said it read nothing")
    total = len(cases) + 1 + len(base_cases) + len(globs) + 4
    print(f"layout_check self-test: {total - bad}/{total} passed")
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
    base, source = project_base()
    out: list[str] = []
    hits: list[str] = []
    read: list[str] = []
    for f in files:
        if Path(f).suffix not in UI_EXT:
            out.append(f"{f}: not a C or C++ file — skipped")
            continue
        try:
            text = (ROOT / f).read_text(errors="replace")
        except OSError:
            out.append(f"{f}: cannot be read — not checked")
            continue
        read.append(f)
        hits += [f"{f}:{n}: {msg}" for n, msg in scan_text(f, text, base)]
    out += hits
    limit = 0 if named else BASELINE
    out.append(f"G4, G6, G7 layout patterns — {len(hits)} hits in {len(read)} UI files ({len(read)} C/C++); spacing base "
               f"{base} px from {source}" + ("" if named else f" (baseline {BASELINE})"))
    if not read:
        why = ("no named file is a readable C or C++ file" if named
               else "UI_PATHS in .agents/project.py is empty or matches no C or C++ file" if ui_patterns() is not None
               else "no tracked file is C or C++")
        out.append(f"read no UI files — nothing was checked: {why}")
    if len(hits) > limit:
        out.append("FAIL — fix each hit, or mark a sanctioned one `layout-exception` (G4, G6) or `kit-exception` (G7) with its reason")
        return out, 1
    return out, 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
