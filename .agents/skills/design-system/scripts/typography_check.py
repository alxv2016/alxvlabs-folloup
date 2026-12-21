#!/usr/bin/env python3
"""The design-system skill's typography check: patterns in FolloUp's C and C++ UI files that set type outside the
brief's roles on the reTerminal Sticky's glass, drawn by LVGL, from references/typography.md (cited `TYPOGRAPHY §n`).
It finds what a line of code shows; the token header's asserts, the host screen audit and reading the glass find the
rest.

    python3 .agents/skills/design-system/scripts/typography_check.py            # every UI file, against the baseline
    python3 .agents/skills/design-system/scripts/typography_check.py FILE …     # some files, no baseline
    python3 .agents/skills/design-system/scripts/typography_check.py --test     # the self-test

Which files: the C and C++ files UI_PATHS in `.agents/project.py` matches (empty there means none yet); in a repo
without the kit, every tracked C and C++ file outside vendored and generated folders. A line that carries
`typography-exception` is skipped — write the reason beside it.

  Y8  one of LVGL's built-in fonts (`lv_font_montserrat_…`, `_unscii_`, `_dejavu_`, `_simsun_`, `_source_han_sans_`)
      set on one object with `lv_obj_set_style_text_font`, not the role's Bitcount font through `ui::Font`
                                                                                                TYPOGRAPHY §13

  Y1 to Y7 are reserved numbers, never reused.

What it cannot see: a role used for the wrong job, two top levels, a Bitcount primitive named on a screen, a missing
glyph, text that truncates where it should wrap. Its limits: Y8 reads only the per-object setter, so the token header
and the ui theme's shared styles pass; it reads C and C++ files (`.c`, `.cc`, `.cpp`, `.cxx`, `.h`, `.hh`, `.hpp`,
`.hxx`) and skips their comments, never a `/*` inside a string. A pass is a floor, never a review.

Prints one line per hit — `file:line: Y<n> what — fix` — then a count and how many UI files it read; a named file that
cannot be read or is not C or C++ is said and not counted, and reading none is said plainly. A whole-tree run over
BASELINE exits 1; a run on named files exits 1 on any hit. Python 3.9+, standard library only.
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
C_EXT = {".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx"}  # LVGL screens and the token header
UI_EXT = C_EXT
SKIP_DIRS = ("node_modules/", "vendor/", "third_party/", "build/", "dist/", "out/", "coverage/", ".cache/", ".venv/",
             "managed_components/", ".agents/", ".claude/", ".codex/", ".github/")

# a built-in font set on one object; the role's font (`ui::Font`) and the theme's shared styles are the place for type
LV_FONT = re.compile(r"\blv_obj_set_style_text_font\s*\([^;]*?&\s*lv_font_(?:montserrat|unscii|dejavu|simsun"
                     r"|source_han_sans)_\w+")

C_TOKENS = re.compile(r"\"(?:\\.|[^\"\\\n])*\"|'(?:\\.|[^'\\\n])*'|/\*.*?(?:\*/|\Z)|//[^\n]*", re.S)


def blank_c_comments(text: str) -> str:
    """The text with C and C++ comments turned to spaces, newlines kept, so positions and line numbers still hold.
    Strings and character literals are read first and kept, so a `/*` or `//` inside one opens no comment."""
    def blank(m: re.Match) -> str:
        token = m.group(0)
        return token if token[0] in "\"'" else re.sub(r"[^\n]", " ", token)
    return C_TOKENS.sub(blank, text)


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


def lvgl_hits(text: str):
    """Y8 in one C or C++ file's text: (position, message)."""
    for m in LV_FONT.finditer(blank_c_comments(text)):
        yield (m.start(), "Y8 one of LVGL's built-in fonts named on a screen — the role's Bitcount font, "
                          "ui::NewLabel or ui::Font(role) (TYPOGRAPHY §13)")


def scan_text(name: str, text: str) -> list[tuple[int, str]]:
    """Every hit in one file's text: (line, message). A file that is not C or C++ has none."""
    if Path(name).suffix not in C_EXT:
        return []
    lines = text.split("\n")  # as line_of counts: splitlines would also break at a form feed and shift every line
    hits: list[tuple[int, str]] = []
    for pos, msg in lvgl_hits(text):
        n = line_of(text, pos)
        if not (0 < n <= len(lines) and "typography-exception" in lines[n - 1]):
            hits.append((n, msg))
    return sorted(set(hits))


def self_test() -> int:
    cases = [
        ("ba.c", "lv_obj_set_style_text_font(label, &lv_font_montserrat_14, 0);", ["Y8"]),
        ("bb.cpp", "lv_obj_set_style_text_font(label, ui::Font(ui::Type::kBody), 0);", []),
        ("bc.h", "#define DEBUG_FONT (&lv_font_montserrat_16)", []),
        ("bd.cpp", "// lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);\n"
                   "lv_obj_set_style_text_font(l, ui::Font(ui::Type::kCaption), 0);", []),
        ("be.c", "lv_obj_set_style_text_font(l, &lv_font_montserrat_28, 0);  // typography-exception: a debug print",
         []),
        ("bg.c", "lv_style_set_text_font(&style_title, &lv_font_montserrat_28);", []),
        ("bf.c", "const char *k = \"font 14 px\";", []),
        ("bh.cpp", "lv_obj_set_style_text_font(debug, &lv_font_unscii_8, LV_PART_MAIN);", ["Y8"]),
        ("bi.c", "const char *u = \"/*\";\nlv_obj_set_style_text_font(l, &lv_font_dejavu_16_persian_hebrew, 0);", ["Y8"]),
        ("bj.cpp", "lv_obj_set_style_text_font(l, &bitcount_700_30, 0);", []),
        # files that are not C or C++ are not read
        ("a.css", ".a { font-size: 14px; font-weight: 300; }", []),
        ("b.py", "lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0)", []),
    ]
    bad = 0
    for name, text, want in cases:
        got = sorted(msg.split()[0] for _, msg in scan_text(name, text))
        if got != sorted(want):
            bad += 1
            print(f"FAIL {name}: want {want}, got {got}")
    globs = [("components/ui_toast/toast.cpp", ("components/ui_*/",), True),
             ("components/audio/a.cpp", ("components/ui_*/",), False),
             ("components/folloup/src/home.cpp", ("components/folloup/",), True)]
    for path, patterns, want in globs:
        if matches(path, patterns) != want:
            bad += 1
            print(f"FAIL matches({path!r}, {patterns}): want {want}")
    with tempfile.TemporaryDirectory() as tmp:
        good = Path(tmp, "ok.cpp")
        good.write_text("lv_obj_set_style_text_font(label, ui::Font(ui::Type::kLabel), 0);\n")
        runs = [([str(Path(tmp, "missing.cpp"))], ["cannot be read", "in 0 UI files", "read no UI files"]),
                ([str(Path(tmp, "README.md"))], ["not a C or C++ file", "in 0 UI files", "read no UI files"]),
                ([str(Path(tmp, "a.tsx"))], ["not a C or C++ file", "in 0 UI files", "read no UI files"]),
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
    total = len(cases) + len(globs) + 4
    print(f"typography_check self-test: {total - bad}/{total} passed")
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
            out.append(f"{f}: not a C or C++ file — skipped")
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
    out.append(f"Y8 typography patterns — {len(hits)} hits in {len(read)} UI files ({len(read)} C/C++)"
               + ("" if named else f" (baseline {BASELINE})"))
    if not read:
        why = ("no named file is a readable C or C++ file" if named
               else "UI_PATHS in .agents/project.py is empty or matches no C or C++ file" if ui_patterns() is not None
               else "no tracked file is C or C++")
        out.append(f"read no UI files — nothing was checked: {why}")
    if len(hits) > limit:
        out.append("FAIL — fix each hit, or mark a sanctioned one `typography-exception` with its reason")
        return out, 1
    return out, 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
