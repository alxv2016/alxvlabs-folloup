#!/usr/bin/env python3
"""The render checks of the render-perf skill, over FolloUp's render paths — the files that draw, pack, dither and
encode every frame for the reTerminal Sticky's e-paper glass (RENDER_PERF §4, §5):

  R1  a blend mode or layered opacity on a render surface (`lv_obj_set_style_blend_mode`, `…_opa_layered`, the
      `lv_style_set_…` forms)                                                               RENDER_PERF §4
  R2  a libm call (`sqrtf`, `cbrtf`, `hypotf`, `atan2f`, `atanf`, `powf`, `expf`, `exp2f`, `expm1f`, `logf`, `log2f`,
      `log10f`, `log1pf`, `acosf`, `asinf`, `sinf`, `cosf`, `tanf`, `sinhf`, `coshf`, `tanhf`, `fmodf`, the double
      forms) outside a comment, on a line not marked `render-exception: <reason>`            RENDER_PERF §5
  R3  with `--divide <regex>`, a divide the regex names — a per-pixel or per-byte divide by a value that could be
      hoisted, such as `/ width` — on a line not marked `render-exception: <reason>`        RENDER_PERF §5

    python3 .agents/skills/render-perf/scripts/render_checks.py                  # FolloUp's render paths
    python3 .agents/skills/render-perf/scripts/render_checks.py PATH …           # these files or folders
    python3 .agents/skills/render-perf/scripts/render_checks.py --divide '[/%] ?width\\b'
    python3 .agents/skills/render-perf/scripts/render_checks.py --test           # the self-test

Which files: the paths given; a folder is read for C and C++ sources (`.c`, `.cc`, `.cpp`, `.h`, `.hpp`, and `.inc`,
a source fragment another file includes). With none given, `RENDER_PATHS` below — FolloUp's render paths, kept in this
script because `.agents/project.py` sets no `RENDER_PATHS`; when it does, this list goes and the project's is read.
A libm call or a divide made once a frame, a pose or a table build — never per pixel — is sanctioned by
`render-exception: <when it runs>` on its line; a bare marker, or a colon with nothing after it, sanctions nothing.

What it cannot see: whether a marker's reason is true, whether a loop runs per pixel, a whole screen invalidated for a
small change, a timer left running on exit, a frame buffer in internal RAM. Those are read in review (the render-perf
skill's rules), or measured on the board by the stress walk (RENDER_PERF §9).

Prints each check, its hit count and its baseline (0), then one line per hit — `file:line: text`; exits 1 when a check
is over its baseline, or a named path does not exist. Python 3.9+, standard library only.
"""

from __future__ import annotations

import argparse
import contextlib
import io
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(subprocess.run(["git", "rev-parse", "--show-toplevel"], capture_output=True, text=True).stdout.strip()
            or ".")
# FolloUp's render paths: LVGL's frame path, its pack and dither, the panel bus, both controllers' encode, and the
# widgets and UI kit that draw into LVGL's layers (RENDER_PERF §1). `.agents/project.py` sets no RENDER_PATHS, so the
# list lives here.
RENDER_PATHS = (
    "components/lvgl_display",
    "components/epaper",
    "components/ssd1677",
    "components/ssd2677",
    "components/widgets",
    "components/ui",
)
EXTS = (".c", ".cc", ".cpp", ".h", ".hpp", ".inc")
# A comment line: `//`, `/*`, or a block comment's continuation — a `*` followed by a space, a `/` or nothing. A
# line that opens with a pointer write (`*pulse = cosf(a);`) is code, and is read.
COMMENT = re.compile(r"^\s*(//|/\*|\*(?=\s|/|$))")
INLINE_BLOCK = re.compile(r"/\*.*?\*/")
# The marker with its reason: `render-exception:` and some text after it. A bare `render-exception`, or the colon with
# nothing after it, does not sanction the line.
EXCEPTION = re.compile(r"render-exception:\s*\S")
BLEND = re.compile(r"\blv_(?:obj_set_style|style_set)_(?:blend_mode|opa_layered)\b")
LIBM = re.compile(r"\b(?:sqrt|cbrt|hypot|atan2|atan|pow|exp2|expm1|exp|log2|log10|log1p|log|acos|asin|sinh|cosh|tanh|"
                  r"sin|cos|tan|fmod)f?\s*\(")


def sources(paths: list[str], root: Path) -> tuple[list[Path], list[str]]:
    files, missing = [], []
    for raw in paths:
        p = Path(raw) if Path(raw).is_absolute() else root / raw
        if p.is_dir():
            files += sorted(f for f in p.rglob("*") if f.suffix in EXTS and f.is_file())
        elif p.is_file():
            files.append(p)
        else:
            missing.append(raw)
    return files, missing


def scan(files: list[Path], pattern: re.Pattern, root: Path, skip_comments: bool = False,
         allow_exception: bool = False) -> list[str]:
    hits = []
    for f in files:
        try:
            lines = f.read_text(encoding="utf-8", errors="replace").splitlines()
        except OSError:
            continue
        for n, line in enumerate(lines, 1):
            if skip_comments and COMMENT.match(line):
                continue
            if allow_exception and EXCEPTION.search(line):
                continue
            # The code before a trailing `//`, with any `/* … */` on the line taken out: a libm name in a comment is not
            # a call.
            code = INLINE_BLOCK.sub("", line).split("//", 1)[0] if skip_comments else line
            if pattern.search(code):
                try:
                    name = f.relative_to(root)
                except ValueError:
                    name = f
                hits.append(f"{name}:{n}: {line.strip()[:100]}")
    return hits


def report(name: str, hits: list[str]) -> int:
    print(f"{name} — {len(hits)} hits (baseline 0)")
    for h in hits:
        print(f"    {h}")
    if hits:
        print("    FAIL — over the baseline: fix the hit, or mark a once-a-frame line `render-exception: <when it runs>`")
        return 1
    return 0


def run(paths: list[str], divide: str | None, root: Path) -> int:
    files, missing = sources(paths, root)
    for m in missing:
        print(f"render checks — {m}: no such file or folder")
    print(f"render checks — {len(files)} C/C++ file(s) read from {', '.join(paths)}")
    failed = report("R1 No blend mode or layered opacity on a render surface", scan(files, BLEND, root))
    failed |= report("R2 No libm call in the render paths outside a `render-exception: <reason>` line",
                     scan(files, LIBM, root, skip_comments=True, allow_exception=True))
    if divide:
        failed |= report(f"R3 No per-pixel divide matching {divide!r}",
                         scan(files, re.compile(divide), root, skip_comments=True, allow_exception=True))
    return 1 if failed or missing else 0


def self_test() -> int:
    cases = [
        ("blend.cpp", "lv_obj_set_style_blend_mode(obj, LV_BLEND_MODE_ADDITIVE, 0);\n", None, 1),
        ("layered.c", "lv_style_set_opa_layered(&style, LV_OPA_50);\n", None, 1),
        ("layered_obj.cpp", "lv_obj_set_style_opa_layered(obj, LV_OPA_50, 0);\n", None, 1),
        ("libm.cpp", "float a = atan2f(y, x);\n", None, 1),
        ("libm_comment.cpp", "// atan2f(y, x) is too slow per pixel\n", None, 0),
        ("libm_exception.cpp", "float a = atan2f(y, x);  // render-exception: once a frame, not per pixel\n", None, 0),
        ("sqrt_double.c", "double d = sqrt(v);\n", None, 1),
        ("divide.cpp", "dst[k] = data[(row0 + o / width) * stride];\n", r"[/%] ?width\b", 1),
        ("modulo.cpp", "dst[k] = data[row * stride + o % width];\n", r"[/%] ?width\b", 1),
        ("divide_hoisted.cpp", "dst[k] = data[row * stride + col];\n", r"[/%] ?width\b", 0),
        ("clean.cpp", "lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);\nint v = a * b;\n", r"[/%] ?width\b", 0),
        # The pack's own idiom: shifts and masks are not a divide.
        ("pack_shift.cpp", "const size_t column = nx >> 3;\nconst uint8_t bit = 0x80U >> (nx & 7);\n",
         r"[/%] ?width\b", 0),
        # ESP-IDF's log macros are not libm's log.
        ("esp_log.cpp", "ESP_LOGI(kTag, \"partial refresh: %lu ms\", ms);\n", None, 0),
        ("name_suffix.cpp", "float a = my_sin(x);  // a name that ends in a libm name\n", None, 0),
        ("std_libm.cpp", "float b = std::sin(x);\n", None, 1),
        ("blend_prefix.cpp", "mylv_obj_set_style_blend_mode(obj, mode, 0);\n", None, 0),
        ("pointer_write.cpp", "    *pulse = 0.5f * cosf(phase);\n", None, 1),
        ("block_continuation.cpp", "/*\n * cosf(a) here is a table build\n */\n", None, 0),
        ("inline_block.cpp", "float c = k; /* cos(arc - half) */\n", None, 0),
        ("inline_block_call.cpp", "float c = /* the arc */ cosf(arc);\n", None, 1),
        # A marker sanctions a line only with its reason after the colon.
        ("bare_marker.cpp", "float a = atan2f(y, x);  // render-exception\n", None, 1),
        ("empty_marker.cpp", "float a = atan2f(y, x);  // render-exception:\n", None, 1),
        ("blank_marker.cpp", "float a = atan2f(y, x);  // render-exception:   \n", None, 1),
        ("divide_bare_marker.cpp", "size_t r = o / width;  // render-exception\n", r"[/%] ?width\b", 1),
        ("divide_marked.cpp", "size_t r = o / width;  // render-exception: once a box, before the loop\n",
         r"[/%] ?width\b", 0),
        # Every libm name the check knows, in its float and double forms.
        *[(f"libm_{name}{suffix}.cpp", f"double v = {name}{suffix}(a, b);\n", None, 1)
          for name in ("fmod", "hypot", "cbrt", "log2", "log10", "log1p", "expm1", "exp2", "tanh", "sinh", "cosh")
          for suffix in ("f", "")],
        ("libm_fmod_marked.cpp", "float h = fmodf(a, 6.0f);  // render-exception: once a frame\n", None, 0),
        ("name_prefix.cpp", "float c = coshape(x);  // a name that starts with a libm name\n", None, 0),
    ]
    failures = 0
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        for name, text, divide, want in cases:
            (root / name).write_text(text)
            with contextlib.redirect_stdout(io.StringIO()):
                code = run([name], divide, root)
            if code != (1 if want else 0):
                failures += 1
                print(f"SELF-TEST FAIL {name}: exit {code}, want {1 if want else 0}")
        with contextlib.redirect_stdout(io.StringIO()):
            missing = run(["missing.cpp"], None, root)
        if missing != 1:
            failures += 1
            print("SELF-TEST FAIL a missing path must exit 1")
    print(f"self-test: {len(cases) + 1 - failures} of {len(cases) + 1} cases pass")
    return 1 if failures else 0


def main() -> int:
    ap = argparse.ArgumentParser(description="The render-perf skill's render checks (RENDER_PERF §4, §5).")
    ap.add_argument("paths", nargs="*", help="the render files or folders; default FolloUp's RENDER_PATHS")
    ap.add_argument("--divide", help="a regex for the per-pixel divide to forbid, such as '[/%%] ?width\\b'")
    ap.add_argument("--test", action="store_true", help="run the self-test")
    args = ap.parse_args()
    if args.test:
        return self_test()
    return run(args.paths or list(RENDER_PATHS), args.divide, ROOT)


if __name__ == "__main__":
    sys.exit(main())
