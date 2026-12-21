#!/usr/bin/env python3
"""The accessibility skill's check: patterns in FolloUp's LVGL C and C++ that break a floor in references/criteria.md
(cited `ACCESSIBILITY §n`) whatever the screen looks like on the Sticky's glass. It finds what a pattern can show; the
walks on a V1.0 and a V2.0 find the rest.

    python3 .agents/skills/accessibility/scripts/a11y_check.py            # every UI file, against the baseline
    python3 .agents/skills/accessibility/scripts/a11y_check.py FILE …     # some files, no baseline
    python3 .agents/skills/accessibility/scripts/a11y_check.py --test     # the self-test

Which files: UI_PATHS from `.agents/project.py` (the screens, `components/ui`, `components/widgets`,
`components/lvgl_display`, the features), C and C++ only; in a repo with no `.agents/project.py`, every tracked C and C++
file outside vendored and generated folders. A line that carries `a11y-exception` is skipped — write the reason beside
it, and in DESIGN → Exceptions when the look is the person's to accept.

  A1–A9 reserved numbers, never reused (the web, iOS and Android rules this repo has no files for)
  A10 an outline or border set to width 0 or transparent on              WCAG 2.4.7   ACCESSIBILITY §5
      LV_STATE_FOCUSED or LV_STATE_FOCUS_KEY, in a file that styles focus
      nowhere else
  A11 text dimmed with text_opa between transparent and cover            WCAG 1.4.3   ACCESSIBILITY §2
      (LV_STATE_DISABLED, a style named for it, and a value held in a
      variable are not caught)
  A12 an encoder or keypad input and no lv_indev_set_group anywhere —    WCAG 2.1.1   ACCESSIBILITY §5
      the keys reach nothing (a whole-tree run only; LVGL 9's
      lv_indev_set_type, LVGL 8's .type field, esp_lvgl_port's encoder,
      navigation buttons and USB keyboard)
  A13 reserved, never reused — nothing animates is the motion skill's check (motion_check.py M11, M12)
  A14 an action on LV_EVENT_LONG_PRESSED or LV_EVENT_LONG_PRESSED_REPEAT  WCAG 2.1.1   ACCESSIBILITY §6, §8
      — a touch hold is a timed press with no key path, and holding is
      OK's alone, to record (DESIGN → Focus and input)

What it cannot see: A10 is file-level (one focus style anywhere in the file clears it) and A12 tree-level (one group
bound anywhere clears it); A10 and A11 read only direct lv_obj_set_style_*, lv_obj_add_style and lv_style_set_text_opa
calls with literal values, so a style built in one place (FolloUp's ring is `ui::RingOutside`'s `lv_style_t`) and added
for a focus state in another passes; A10–A12 scan comments and strings like code, and A14 skips them. A14 reads
lv_obj_add_event_cb only, never an event code compared inside a callback. An action bound to LVGL's LV_EVENT_PRESSED is
not flagged — the same event rightly carries the pressed look and the tick — so the walks find it, with holding OK, key
repeat, focus order and contrast as drawn. Anything that animates is the motion skill's check. A pass is a floor, never
a review.

Prints one line per hit — `file:line: A<n> what — fix` — then a count with how many UI files it read; a run that read
none says so. A named file that is not C or C++ is skipped, and one that does not exist is reported as unreadable.
A whole-tree run over BASELINE exits 1; a run on named files exits 1 on any hit. Reading no UI file is reported, not
failed. Python 3.9+, standard library only.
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
C_EXT = {".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx"}  # the firmware, drawn with LVGL
UI_EXT = C_EXT
SKIP_DIRS = ("build/", "dist/", "managed_components/", "vendor/", "third_party/", ".cache/", ".venv/", ".agents/",
             ".claude/", ".codex/", ".github/")
# LVGL (ACCESSIBILITY §2, §5): direct style calls, read argument by argument.
LV_FOCUS_OFF = re.compile(r"\blv_obj_set_style_(?:outline|border)_(?:width|opa)\s*\(")
LV_FOCUS_STYLE = re.compile(r"\blv_obj_(?:set_style_\w+|add_style)\s*\(")
LV_TEXT_OPA = re.compile(r"\blv_(?:obj_set_style|style_set)_text_opa\s*\(")
# An encoder or keypad: LVGL 9's setter, LVGL 8's lv_indev_drv_t field, esp_lvgl_port's knob, buttons and USB keyboard.
LV_KEY_INPUT = re.compile(r"\blv_indev_set_type\s*\([^;]*?\bLV_INDEV_TYPE_(?:ENCODER|KEYPAD)\b|"
                          r"\.\s*type\s*=\s*LV_INDEV_TYPE_(?:ENCODER|KEYPAD)\b|"
                          r"\blvgl_port_add_(?:encoder|navigation_buttons|usb_hid_keyboard_input)\s*\(")
LV_GROUP_BOUND = re.compile(r"\blv_indev_set_group\s*\(")
FOCUS_STATE = re.compile(r"\bLV_STATE_FOCUS(?:ED|_KEY)\b")
OPA = {"LV_OPA_TRANSP": 0, "LV_OPA_COVER": 255, "LV_OPA_MIN": 2, "LV_OPA_MAX": 253,
       **{f"LV_OPA_{n}": n * 255 // 100 for n in range(0, 101, 10)}}
# A touch hold (ACCESSIBILITY §6, §8): an event callback bound to LVGL's long-press events.
LV_LONG_PRESS = re.compile(r"\bLV_EVENT_LONG_PRESSED(?:_REPEAT)?\b")
LV_EVENT_CB = re.compile(r"\blv_obj_add_event_cb\s*\(")


def call_args(text: str, open_paren: int) -> list[str]:
    """The top-level arguments of the C call whose `(` is at `open_paren`, stripped; nested parentheses and string
    literals stay inside their argument."""
    args, depth, quote, start, i = [], 0, "", open_paren + 1, open_paren + 1
    while i < len(text):
        c = text[i]
        if quote:
            if c == "\\":
                i += 1
            elif c == quote:
                quote = ""
        elif c in "\"'":
            quote = c
        elif c in "([{":
            depth += 1
        elif c in ")]}":
            if depth == 0:
                args.append(text[start:i].strip())
                return args
            depth -= 1
        elif c == "," and depth == 0:
            args.append(text[start:i].strip())
            start = i + 1
        i += 1
    return args


def blank_comments(text: str) -> str:
    """The text with C and C++ comments and the insides of string and character literals turned to spaces, every
    newline kept, so positions and line numbers still match the file."""
    out, i, n = list(text), 0, len(text)
    while i < n:
        c = text[i]
        if text.startswith("//", i):
            while i < n and text[i] != "\n":
                out[i] = " "
                i += 1
        elif text.startswith("/*", i):
            end = text.find("*/", i + 2)
            end = n if end < 0 else end + 2
            for j in range(i, end):
                if text[j] != "\n":
                    out[j] = " "
            i = end
        elif c in "\"'":
            i += 1
            while i < n and text[i] != c and text[i] != "\n":
                if text[i] == "\\" and i + 1 < n:
                    out[i] = " "
                    i += 1
                out[i] = " "
                i += 1
            i += 1
        else:
            i += 1
    return "".join(out)


def opa_value(arg: str) -> int | None:
    """A literal opacity — an LV_OPA_* name or a number — or None for anything computed."""
    if arg in OPA:
        return OPA[arg]
    try:
        return int(arg.rstrip("uU"), 0)
    except ValueError:
        return None


def ui_patterns() -> tuple | None:
    """UI_PATHS from the kit's settings, or None when the repo has no kit."""
    settings = ROOT / ".agents/project.py"
    if not settings.is_file():
        return None
    sys.path.insert(0, str(settings.parent))
    import project  # noqa: E402 — the kit's settings
    return tuple(getattr(project, "UI_PATHS", ()))


def matches(path: str, patterns) -> bool:
    """A path in UI_PATHS: a folder ending in `/` (a glob one like `components/app_shell/screen_*` too), a glob, or the
    path."""
    def one(p: str) -> bool:
        glob = any(c in p for c in "*?[")
        if p.endswith("/"):
            return path.startswith(p) or (glob and fnmatch.fnmatch(path, p + "*"))
        return (glob and fnmatch.fnmatch(path, p)) or path == p
    return any(one(p) for p in patterns)


def sort_named(names: list[str], root: Path) -> tuple[list[str], list[str], list[str]]:
    """Named files split into those to scan, those that are not C or C++, and those that cannot be read."""
    ui, other, missing = [], [], []
    for f in names:
        (missing if not (root / f).is_file() else ui if Path(f).suffix in UI_EXT else other).append(f)
    return ui, other, missing


def ui_files() -> list[str]:
    tracked = subprocess.run(["git", "ls-files", "--cached", "--others", "--exclude-standard"], cwd=ROOT,
                             capture_output=True, text=True).stdout.splitlines()
    patterns = ui_patterns()
    keep = (lambda f: matches(f, patterns)) if patterns is not None else (lambda f: not f.startswith(SKIP_DIRS))
    return [f for f in tracked if Path(f).suffix in UI_EXT and keep(f) and (ROOT / f).is_file()]


def line_of(text: str, pos: int) -> int:
    return text.count("\n", 0, pos) + 1


def scan_text(name: str, text: str) -> list[tuple[int, str]]:
    """Every hit in one file's text: (line, message)."""
    lines = text.split("\n")  # the same breaks line_of counts; splitlines also breaks on \f, \v and \x1c–\x1e
    hits: list[tuple[int, str]] = []

    def add(n: int, msg: str) -> None:
        if not (0 < n <= len(lines) and "a11y-exception" in lines[n - 1]):
            hits.append((n, msg))

    if Path(name).suffix in C_EXT:
        scan_lvgl(text, add)
        scan_hold(blank_comments(text), add)
    return hits


def scan_lvgl(text: str, add) -> None:
    """A10 and A11 in one C or C++ file: LVGL style calls, each read argument by argument."""
    removed, replaced = [], False
    for m in LV_FOCUS_STYLE.finditer(text):
        args = call_args(text, m.end() - 1)
        if len(args) < 3 or not FOCUS_STATE.search(args[-1]):
            continue
        value = opa_value(args[1])
        off = value is not None and (value == 0 or ("_opa" in m.group(0) and value <= OPA["LV_OPA_MIN"]))
        if LV_FOCUS_OFF.match(text, m.start()) and off:
            removed.append(line_of(text, m.start()))
        else:
            replaced = True
    if not replaced:
        for n in removed:
            add(n, "A10 the focus outline or border removed and focus styled nowhere else in this file — give "
                   "LV_STATE_FOCUS_KEY the ring, ui::RingOutside (WCAG 2.4.7, ACCESSIBILITY §5)")
    for m in LV_TEXT_OPA.finditer(text):
        args = call_args(text, m.end() - 1)
        if len(args) < 2:  # a call cut off by the end of the file
            continue
        value = opa_value(args[1])
        disabled = ("LV_STATE_DISABLED" in (args[2] if len(args) > 2 else "")
                    or bool(re.search(r"disab|_dis\b", args[0], re.I)))  # a style named for the disabled state
        if value is not None and OPA["LV_OPA_MIN"] < value < OPA["LV_OPA_MAX"] and not disabled:
            add(line_of(text, m.start()), "A11 text dimmed with text_opa — the blend thresholds on the glass; paint "
                                          "a role whose value passes 4.5:1 on both refreshes, text-secondary for "
                                          "supporting words (WCAG 1.4.3, ACCESSIBILITY §2)")


def scan_hold(code: str, add) -> None:
    """A14 in one C or C++ file, read with comments and strings blanked."""
    for m in LV_EVENT_CB.finditer(code):
        args = call_args(code, m.end() - 1)
        if len(args) >= 3 and LV_LONG_PRESS.search(args[2]):
            add(line_of(code, m.start()), "A14 an action on a long press — a touch hold is a timed press with no key "
                                          "path, and holding is OK's alone; act on LV_EVENT_CLICKED (WCAG 2.1.1, "
                                          "ACCESSIBILITY §6, §8)")


def tree_scan(texts: list[tuple[str, str]]) -> list[str]:
    """The whole-tree rule, A12: it needs the absence of something anywhere in the UI, so it runs only on a
    whole-tree pass, where the clearing line may sit in a file a change did not touch."""
    found, cleared = "", False
    for f, text in texts:
        m = None if found else LV_KEY_INPUT.search(text)
        if m and "a11y-exception" not in text.split("\n")[line_of(text, m.start()) - 1]:
            found = f"{f}:{line_of(text, m.start())}"
        cleared = cleared or bool(LV_GROUP_BOUND.search(text))
    if found and not cleared:
        return [f"{found}: A12 a keypad or encoder input and no lv_indev_set_group anywhere — the keys reach no "
                f"control; bind each screen's group to them (WCAG 2.1.1, ACCESSIBILITY §5)"]
    return []


def scan(files: list[str], whole: bool = True) -> list[str]:
    """The hits in these files; A12 only on a whole-tree run."""
    out, texts = [], []
    for f in files:
        try:
            text = (ROOT / f).read_text(errors="replace")
        except OSError:
            continue
        out += [f"{f}:{n}: {msg}" for n, msg in sorted(scan_text(f, text))]
        texts.append((f, text))
    return out + (tree_scan(texts) if whole else [])


def self_test() -> int:
    cases = [
        # Only the LVGL rules; a CSS-looking comment is not read as CSS.
        ("ae.c", "/* outline: none; maximum-scale=1 */", []),
        ("af.c", "lv_obj_set_style_outline_width(btn, 0, LV_PART_MAIN | LV_STATE_FOCUS_KEY);", ["A10"]),
        ("ag.cpp", "lv_obj_set_style_border_opa(row,\n    LV_OPA_TRANSP, LV_STATE_FOCUSED);", ["A10"]),
        ("ah.c", "lv_obj_set_style_outline_width(btn, 0, LV_STATE_FOCUS_KEY);\n"
                 "lv_obj_set_style_bg_color(btn, color_focus(), LV_STATE_FOCUS_KEY);", []),
        ("ah2.cpp", "lv_obj_set_style_outline_width(btn, 0, LV_STATE_FOCUSED);\n"
                    "lv_obj_add_style(btn, &s_focus, LV_STATE_FOCUS_KEY);", []),  # FolloUp's ring, ui::RingOutside
        ("ai.c", "lv_obj_set_style_border_width(card, 0, LV_PART_MAIN);", []),
        ("ai2.c", "lv_obj_set_style_outline_width(btn, 2, LV_STATE_FOCUS_KEY);", []),  # a ring drawn, not removed
        ("aj.c", "lv_obj_set_style_outline_width(btn, 0, LV_STATE_FOCUSED); /* a11y-exception: ring is a child */",
         []),
        ("ak.c", "lv_obj_set_style_text_opa(hint, LV_OPA_60, 0);\nlv_style_set_text_opa(&st_caption, 150);",
         ["A11", "A11"]),
        ("al.cpp", "lv_obj_set_style_text_opa(label, LV_OPA_COVER, 0);\n"
                   "lv_obj_set_style_text_opa(btn, LV_OPA_50, LV_PART_MAIN | LV_STATE_DISABLED);\n"
                   "lv_style_set_text_opa(&st_disabled, LV_OPA_40);\n"
                   "lv_style_set_text_opa(&style_button_dis, LV_OPA_40);\n"
                   "lv_obj_set_style_text_opa(label, (lv_opa_t)v, 0);\n"
                   "lv_obj_set_style_text_opa(label, LV_OPA_TRANSP, 0);", []),
        # A call cut off by the end of the file reads as nothing, not a crash.
        ("am.c", "/* see lv_obj_set_style_text_opa(", []),
        ("am2.c", "lv_style_set_text_opa(&s", []),
        ("am3.c", "lv_obj_set_style_outline_width(btn, 0", []),
        ("am4.cpp", "lv_obj_add_event_cb(row, OnHold, ", []),
        # A form feed is not a line break for line numbers, so the marker on the hit's line is still found.
        ("an.c", "/* \f */\nlv_obj_set_style_text_opa(l, LV_OPA_50, 0); /* a11y-exception: decorative */", []),
        ("an2.c", "/* \f */\nlv_obj_set_style_text_opa(l, LV_OPA_50, 0);", ["A11"]),
        # A14: a touch hold that acts; the press's own feedback on LV_EVENT_PRESSED is left alone, and so is a hold
        # named in a comment or a string.
        ("aw.cpp", "lv_obj_add_event_cb(row, OnHold, LV_EVENT_LONG_PRESSED, nullptr);\n"
                   "lv_obj_add_event_cb(key, OnRepeat,\n    LV_EVENT_LONG_PRESSED_REPEAT, nullptr);", ["A14", "A14"]),
        ("ax.cpp", "lv_obj_add_event_cb(row, OnPressed, LV_EVENT_PRESSED, nullptr);\n"
                   "lv_obj_add_event_cb(row, OnClicked, LV_EVENT_CLICKED, nullptr);\n"
                   "/* lv_obj_add_event_cb(row, OnHold, LV_EVENT_LONG_PRESSED, nullptr); */\n"
                   "// holding OK records; no LV_EVENT_LONG_PRESSED here\n"
                   "ESP_LOGI(kTag, \"lv_obj_add_event_cb(x, y, LV_EVENT_LONG_PRESSED, z)\");", []),
        ("az.cpp", "lv_obj_add_event_cb(pad, OnHold, LV_EVENT_LONG_PRESSED, nullptr);  // a11y-exception: the "
                   "hardware test shows a hold itself", []),
    ]
    bad = 0
    for name, text, want in cases:
        got = sorted(msg.split()[0] for _, msg in scan_text(name, text))
        if got != sorted(want):
            bad += 1
            print(f"FAIL {name}: want {want}, got {got}")
    # Line numbers survive the blanking: a hit after a block comment and a string is reported on its own line.
    got_lines = [n for n, _ in scan_text("ay.cpp", "/* a\n b */\nconst char *s = \"x\\\"y\";\n"
                                                   "lv_obj_add_event_cb(r, f, LV_EVENT_LONG_PRESSED, 0);")]
    if got_lines != [4]:
        bad += 1
        print(f"FAIL ay.cpp: want the hit on line 4, got {got_lines}")
    # A12 is whole-tree: what clears it may sit in any file.
    tree = [([("input.cpp", "lv_indev_set_type(s_keys, LV_INDEV_TYPE_KEYPAD);")], ["A12"]),
            ([("input.c", "lv_indev_t *knob = lvgl_port_add_encoder(&cfg);")], ["A12"]),
            ([("input.cpp", "lv_indev_set_type(s_keys, LV_INDEV_TYPE_KEYPAD);"),
              ("router.cpp", "lv_indev_set_group(s_keys, group);")], []),
            ([("touch.cpp", "lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);")], []),
            # A12 knows LVGL 8's driver field and esp_lvgl_port's USB keyboard.
            ([("in8.c", "indev_drv.type = LV_INDEV_TYPE_ENCODER;")], ["A12"]),
            ([("in8.c", "indev_drv.type = LV_INDEV_TYPE_POINTER;")], []),
            ([("hid.c", "lv_indev_t *kb = lvgl_port_add_usb_hid_keyboard_input(&cfg);")], ["A12"]),
            ([("hid.c", "lv_indev_t *m = lvgl_port_add_usb_hid_mouse_input(&cfg);")], [])]
    for texts, want in tree:
        got = sorted(line.split()[1] for line in tree_scan(texts))
        if got != sorted(want):
            bad += 1
            print(f"FAIL {[f for f, _ in texts]}: want {want}, got {got}")
    # UI_PATHS: FolloUp's own patterns, a folder and a glob.
    paths = [("components/app_shell/screen_home.cpp", ("components/app_shell/screen_*",), True),
             ("components/app_shell/app_shell.cpp", ("components/app_shell/screen_*",), False),
             ("components/widgets/src/list_view.cpp", ("components/widgets/",), True),
             ("components/folloup/welcome.cpp", ("components/folloup/",), True),
             ("components/ui_theme/sub/x.c", ("components/ui_*/",), True),
             ("components/epaper/epaper_bus.cpp", ("components/ui/", "components/widgets/"), False)]
    for path, patterns, want in paths:
        if matches(path, patterns) != want:
            bad += 1
            print(f"FAIL matches({path!r}, {patterns}): want {want}")
    # Named files: a file that is not C or C++ is skipped, a missing one cannot be read, a C++ file is scanned.
    with tempfile.TemporaryDirectory() as tmp:
        (Path(tmp) / "README.md").write_text("# x")
        (Path(tmp) / "CMakeLists.txt").write_text("idf_component_register()")
        (Path(tmp) / "ui.cpp").write_text("")
        got = sort_named(["README.md", "CMakeLists.txt", "ui.cpp", "gone.cpp"], Path(tmp))
        if got != (["ui.cpp"], ["README.md", "CMakeLists.txt"], ["gone.cpp"]):
            bad += 1
            print(f"FAIL sort_named: got {got}")
    total = len(cases) + 1 + len(tree) + len(paths) + 1
    print(f"a11y_check self-test: {total - bad}/{total} passed")
    return 1 if bad else 0


def main(argv: list[str]) -> int:
    if argv[:1] == ["--test"]:
        return self_test()
    named = bool(argv)
    files, other, missing = sort_named(argv, ROOT) if named else (ui_files(), [], [])
    for f in other:
        print(f"{f}: skipped — not a C or C++ file")
    for f in missing:
        print(f"{f}: cannot be read")
    hits = scan(files, whole=not named)
    for h in hits:
        print(h)
    limit = 0 if named else BASELINE
    read = len(files)
    print(f"A10–A12, A14 accessibility patterns — {len(hits)} hits in {read} UI files read"
          + ("" if named else f" (baseline {BASELINE})"))
    if not read:
        why = ("none of the named files is a C or C++ file that can be read" if named
               else "UI_PATHS in .agents/project.py matches no C or C++ file" if ui_patterns() is not None
               else "no tracked file is C or C++")
        print(f"NOTHING CHECKED — read no UI file: {why}. A pass here says nothing about the UI.")
    if len(hits) > limit:
        print("FAIL — fix each hit, or mark a sanctioned one `a11y-exception` with its reason")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
