#!/usr/bin/env python3
"""The design-system skill's layout check: patterns in FolloUp's C and C++ UI files that break a layout on the
reTerminal Sticky's 480 × 800 glass, drawn by LVGL, from references/layout.md (cited `LAYOUT §n`). It finds what a
line of code shows; the host screen audit and the glass find the rest.

    python3 .agents/skills/design-system/scripts/layout_check.py            # every UI file, against the baseline
    python3 .agents/skills/design-system/scripts/layout_check.py FILE …     # some files, no baseline
    python3 .agents/skills/design-system/scripts/layout_check.py --test     # the self-test

Which files: the C and C++ files UI_PATHS in `.agents/project.py` matches (empty there means none yet); in a repo
without the kit, every tracked C and C++ file outside vendored and generated folders. A line that carries
`layout-exception` is skipped — write the reason beside it.

  G4  a spacing value off the base grid — a literal in LVGL's `pad_*` and `margin_*` style setters
      (`lv_obj_set_style_pad_all(obj, 10, 0)`, `lv_style_set_margin_top(&s, 6)`) that is not a multiple of the
      brief's base                                                                              LAYOUT §7
  G6  an object placed at literal coordinates — `lv_obj_set_pos(obj, 12, 40)`                  LAYOUT §12

  G1, G2, G3 and G5 are reserved numbers, never reused.

The base: the greatest common divisor of the spacing scale's steps in DESIGN.md's front matter — the `spacing` group's
t-shirt keys (`xs`, `sm`, `md`, `lg`, `xl`, `2xl` and their kin), or every whole-pixel value in the group when it has
none — when that gives 2 or more; 4 otherwise. FolloUp's `xs` to `2xl` give 4. 0, 1 and 2 px pass as hairlines.

What it cannot see: a gap on the base but off the brief's scale, or a literal where a token belongs; a focus ring
clipped at the glass's edge; a page that holds a part row; a screen with two purposes. Its limits: G4 passes any value
that names something (a token, `lv_dpx(…)`, an expression); both checks read C and C++ files (`.c`, `.cc`, `.cpp`,
`.cxx`, `.h`, `.hh`, `.hpp`, `.hxx`) and skip their comments, never a `/*` inside a string. A pass is a floor, never a
review.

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
# G6
SET_POS = re.compile(r"\blv_obj_set_pos\s*\(")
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


def lvgl_hits(text: str, base: int = DEFAULT_BASE):
    """G4 and G6 in one C or C++ file's text: (position, message)."""
    code = blank_c_comments(text)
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
    keep = (lambda f: matches(f, patterns)) if patterns is not None else (lambda f: not f.startswith(SKIP_DIRS)
                                                                         and "/managed_components/" not in f)
    return [f for f in tracked if Path(f).suffix in UI_EXT and keep(f) and (ROOT / f).is_file()]


def line_of(text: str, pos: int) -> int:
    return text.count("\n", 0, pos) + 1


def scan_text(name: str, text: str, base: int = DEFAULT_BASE) -> list[tuple[int, str]]:
    """Every hit in one file's text: (line, message). A file that is not C or C++ has none."""
    if Path(name).suffix not in C_EXT:
        return []
    lines = text.split("\n")  # as line_of counts: splitlines would also break at a form feed and shift every line
    hits: list[tuple[int, str]] = []
    for pos, msg in lvgl_hits(text, base):
        n = line_of(text, pos)
        if not (0 < n <= len(lines) and "layout-exception" in lines[n - 1]):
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
    out.append(f"G4, G6 layout patterns — {len(hits)} hits in {len(read)} UI files ({len(read)} C/C++); spacing base "
               f"{base} px from {source}" + ("" if named else f" (baseline {BASELINE})"))
    if not read:
        why = ("no named file is a readable C or C++ file" if named
               else "UI_PATHS in .agents/project.py is empty or matches no C or C++ file" if ui_patterns() is not None
               else "no tracked file is C or C++")
        out.append(f"read no UI files — nothing was checked: {why}")
    if len(hits) > limit:
        out.append("FAIL — fix each hit, or mark a sanctioned one `layout-exception` with its reason")
        return out, 1
    return out, 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
