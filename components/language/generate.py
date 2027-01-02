#!/usr/bin/env python3
"""Every word FolloUp shows, from one table: strings.json becomes the firmware's strings and the setup page's
(APP_ARCHITECTURE §13).

    generate.py --cpp DIR          # DIR/language/strings.h and DIR/strings.cpp: the build and the host tests
    generate.py --ts FILE          # the page's dictionaries, before its build
    generate.py --characters       # the Chinese characters the glass's words use, for the 40 px font's cut
    generate.py --check            # the table, the fonts that draw it, and the code that should use it
    generate.py --test             # its own cases

The table has the shape Espressif's ESP-Brookesia gives its own: "default", "languages" and "texts". A text is named by
a key, not by its English, so a change of wording breaks no key, and says where it is shown ("on": glass, page or
both). A `{name}` is a value the code fills in, in whichever order a language puts it. A text with a language missing
or empty, or with a value one language has and the other lacks, writes nothing and exits 1.

Python 3.9+, standard library only.
"""
from __future__ import annotations

import argparse
import json
import re
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
TABLE = HERE / "strings.json"
# What the compiled fonts hold, a character each, as their scripts write it.
NOTO = ROOT / "components/ui/fonts/noto"
PLACES = ("glass", "page")
KEY = re.compile(r"^[a-z][a-z0-9_]*(\.[a-z][a-z0-9_]*)+$")
VALUE = re.compile(r"\{([a-z_]*)\}")
# Bitcount's range (components/ui/fonts/bitcount/make_fonts.sh, TEXT_RANGE).
BITCOUNT = {chr(c) for c in range(0x20, 0x7F)} | set("°·×–—’•…")
# On the glass a Chinese ellipsis stands at mid-height, U+22EF, which Noto draws; Bitcount's U+2026 stands on the
# baseline. The table keeps the one character, and a phone's Chinese font centres it itself.
GLASS_ZH = str.maketrans({"…": "⋯"})
# The sources that draw words: a literal in one of these that reads as words belongs in the table.
DRAWS = ("components/folloup", "components/widgets/src", "components/ui", "components/app_shell")
NOT_DRAWN = re.compile(r"_bench\.cpp$|/fonts/|/marks/")
# A control shown as a picture has a name for the code and the tests, in English, which the glass never draws.
NAMES = {
    "components/widgets/src/nav_footer.cpp": {"Ready to record", "Can’t record: no SD card", "Can’t record: mic is off"},
    "components/widgets/src/internal/keyboard_pages.h": {"Delete"},
    "components/folloup/footer.cpp": {"Settings", "Wi-Fi", "Time"},
    "components/folloup/sticky.cpp": {"Next"},
    "components/folloup/time_page.cpp": {"Save time", "Sync time", "May"},
    "components/folloup/vibe.cpp": {"Delete", "Another idea", "Follow up", "Transcribe"},
    "components/folloup/welcome.cpp": {"The OK button on the Sticky’s right edge, with a microphone",
                                       "The Sticky’s three buttons, from the top: OK, UP, DOWN", "The power button",
                                       "Card %d of %d", "Skip", "Back", "Next", "Done"},
}


class BadTable(Exception):
    """What is wrong with the table, a line each."""


def load(path=TABLE):
    table = json.loads(Path(path).read_text(encoding="utf-8"), object_pairs_hook=no_twins)["i18n"]
    wrong = problems(table)
    if wrong:
        raise BadTable("\n".join(wrong))
    return table


def no_twins(pairs):
    keys = [k for k, _ in pairs]
    twins = sorted({k for k in keys if keys.count(k) > 1}) if len(set(keys)) < len(keys) else []
    if twins:
        raise BadTable("given twice: " + ", ".join(twins))
    return dict(pairs)


def problems(table):
    out = []
    languages = table["languages"]
    if table["default"] != languages[0]:
        out.append("the default language stands first in \"languages\", as LVGL falls back to the first")
    for key, text in table["texts"].items():
        if not KEY.match(key):
            out.append(f"{key}: a key is lowercase words joined by dots")
        on = text.get("on")
        if not on or any(place not in PLACES for place in on):
            out.append(f"{key}: \"on\" is a list of {' and '.join(PLACES)}")
        extra = set(text) - set(languages) - {"on", "note"}
        if extra:
            out.append(f"{key}: unknown {', '.join(sorted(extra))}")
        for language in languages:
            words = text.get(language)
            if not words or words != words.strip():
                out.append(f"{key}: {language} is missing, empty or has a space at an end")
                continue
            if "{" in VALUE.sub("", words) or "}" in VALUE.sub("", words) or "{}" in words:
                out.append(f"{key}: {language} has a brace that is no {{name}}")
            if "%" in words:
                out.append(f"{key}: {language} has a %: a value is a {{name}}")
        if all(text.get(language) for language in languages):
            values = {language: sorted(VALUE.findall(text[language])) for language in languages}
            if any(values[language] != values[languages[0]] for language in languages):
                out.append(f"{key}: the languages do not hold the same values: {values}")
    return out


def name(key):
    """settings.scan_files → kSettingsScanFiles."""
    return "k" + "".join(part.capitalize() for part in re.split(r"[._]", key))


def on(table, place):
    return {k: t for k, t in table["texts"].items() if place in t["on"]}


def glass_words(table, key, language):
    words = table["texts"][key][language]
    return words.translate(GLASS_ZH) if language.startswith("zh") else words


def quoted(words):
    """A C string literal in UTF-8, whatever the compiler's source charset."""
    return json.dumps(words, ensure_ascii=False)


# --- What it writes --------------------------------------------------------------------------------------------------

def header(table):
    lines = ["// Generated by components/language/generate.py from strings.json: change that, never this.", "#pragma once",
             "", "#include \"language/text.h\"", "", "namespace tr {", ""]
    for key in on(table, "glass"):
        lines.append(f"inline constexpr language::Text {name(key)}{{{quoted(key)}}};")
    return "\n".join(lines + ["", "}  // namespace tr", ""])


def source(table):
    keys = list(on(table, "glass"))
    lines = ["// Generated by components/language/generate.py from strings.json: change that, never this.",
             "// The three tables lv_translation_add_static takes: the languages, the tags, and a row of words a tag.",
             "#include \"language/tables.h\"", "", "namespace language::tables {", "",
             "const char *const kLanguages[] = {" + ", ".join(quoted(x) for x in table["languages"]) + ", nullptr};", "",
             "const char *const kTags[] = {"]
    lines += [f"    {quoted(key)}," for key in keys] + ["    nullptr,", "};", "", "const char *const kWords[] = {"]
    for key in keys:
        lines.append("    " + " ".join(quoted(glass_words(table, key, x)) + "," for x in table["languages"]))
    return "\n".join(lines + ["    nullptr,", "};", "", "}  // namespace language::tables", ""])


def typescript(table):
    lines = ["// Generated by components/language/generate.py from strings.json: change that, never this.", ""]
    first, *others = table["languages"]
    for language in table["languages"]:
        kind = "" if language == first else ": Words"
        lines.append(f"export const {language.replace('_', '')}{kind} = {{")
        lines += [f"  {quoted(k)}: {quoted(t[language])}," for k, t in on(table, "page").items()]
        lines += ["}", ""]
        if language == first:
            lines += [f"export type Key = keyof typeof {first}", "export type Words = Record<Key, string>", ""]
    listed = ", ".join(f"{x}: {x}" if "_" not in x else f"{x}: {x.replace('_', '')}" for x in table["languages"])
    lines += [f"export const dictionaries = {{ {listed} }}", "export type Language = keyof typeof dictionaries", ""]
    return "\n".join(lines)


def write(path, text):
    """Only when it differs, so an unchanged table rebuilds nothing."""
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists() or path.read_text(encoding="utf-8") != text:
        path.write_text(text, encoding="utf-8")


def characters(table):
    """What the glass's words need of the Chinese font, in every language: a language is named in itself."""
    used = {c for key in on(table, "glass") for x in table["languages"] for c in glass_words(table, key, x)}
    return "".join(sorted(used - BITCOUNT - {"\n"}))


# --- The check -------------------------------------------------------------------------------------------------------

LITERAL = re.compile(r'"((?:\\.|[^"\\\n])*)"')
LOGS = re.compile(r"\b(?:ESP_LOG\w|ESP_RETURN_ON_\w+|ESP_GOTO_ON_\w+|ESP_ERROR_CHECK|LV_LOG_\w+|static_assert|printf)\s*\(")


def literals(text):
    """The string literals of a C++ source a person could read: no comment, include, log or assertion."""
    text = re.sub(r"//[^\n]*|/\*.*?\*/", "", text, flags=re.S)
    text = re.sub(r"#\s*(?:include|error|warning|pragma)[^\n]*", "", text)
    out, at = [], 0
    while True:
        log = LOGS.search(text, at)
        out += LITERAL.findall(text[at:log.start() if log else None])
        if log is None:
            return out
        depth, at = 1, log.end()
        while depth and at < len(text):  # to the call's own closing bracket, past those inside its words
            words = LITERAL.match(text, at)
            depth += {"(": 1, ")": -1}.get(text[at], 0)
            at = words.end() if words else at + 1


def decoded(literal):
    """The literal as it is read: a source writes an apostrophe as the bytes \\xE2\\x80\\x99."""
    return re.sub(r"(?:\\x[0-9A-Fa-f]{2})+",
                  lambda run: bytes.fromhex(run[0].replace("\\x", "")).decode("utf-8", "replace"), literal)


def reads_as_words(literal, known):
    plain = re.sub(r"\\x[0-9A-Fa-f]{2}|\\.", "", literal)
    if any(ord(c) >= 0x2E80 for c in literal):
        return True
    return plain in known or bool(re.match(r"[A-Z][a-z]+[’']?[a-z]* [A-Za-z%{]", plain))


def check(table, root=ROOT, fonts=NOTO):
    out = []
    need = characters(table)
    for listed in ("characters.txt", "characters_40.txt"):
        path = fonts / listed
        held = set(path.read_text(encoding="utf-8")) if path.exists() else set()
        lacking = [c for c in need if c not in held]
        if lacking:
            out.append(f"{path.relative_to(root)} lacks {''.join(lacking)}: run make_fonts.py there")
    names = {name(key): key for key in on(table, "glass")}
    if len(names) < len(on(table, "glass")):
        out.append("two keys give one C++ name")
    known = {t["en"] for t in on(table, "glass").values() if re.search(r"[A-Za-z]{2}", t["en"])}
    known -= {"AM", "PM", "OK"}
    used = set()
    for folder in DRAWS + ("components/web_portal",):
        for path in sorted((root / folder).rglob("*")):
            if path.suffix not in (".cpp", ".h"):
                continue
            text = path.read_text(encoding="utf-8")
            used.update(re.findall(r"\btr::(k\w+)", text))
            where = str(path.relative_to(root))
            if folder not in DRAWS or NOT_DRAWN.search(where):
                continue
            said = [decoded(literal) for literal in literals(text)]
            out += [f"{where}: \"{words}\" is words outside strings.json"
                    for words in said if reads_as_words(words, known) and words not in NAMES.get(where, ())]
            out += [f"{where}: \"{words}\" is in NAMES, and the file no longer says it"
                    for words in sorted(NAMES.get(where, set()) - set(said))]
    out += [f"{where}: in NAMES, and there is no such file" for where in NAMES if not (root / where).exists()]
    out += [f"{key}: on the glass in strings.json, and no code uses tr::{n}"
            for n, key in names.items() if n not in used]
    page = "".join(p.read_text(encoding="utf-8") for p in sorted((root / "web/portal/src").glob("*.ts"))
                   if p.name != "strings.gen.ts") + (root / "web/portal/index.html").read_text(encoding="utf-8")
    out += [f"{key}: on the page in strings.json, and the page never says it"
            for key in on(table, "page") if f'"{key}"' not in page and f"`{key.rsplit('.', 1)[0]}." not in page]
    return out


# --- Its own cases ---------------------------------------------------------------------------------------------------

def table_of(**texts):
    return {"default": "en", "languages": ["en", "zh_CN"], "texts": {k.replace("__", "."): v for k, v in texts.items()}}


def self_test():
    good = table_of(a__one={"en": "{at} of {all}…", "zh_CN": "{all}…{at}", "on": ["glass", "page"]},
                    a__two={"en": "English", "zh_CN": "中文", "on": ["page"]})
    cases = [("a good table", not problems(good))]

    def refused(label, **text):
        cases.append((label, bool(problems(table_of(a__one={"en": "Hi", "zh_CN": "你好", "on": ["glass"], **text})))))

    refused("a language missing", zh_CN=None)
    refused("an empty language", zh_CN="")
    refused("a space at an end", en="Hi ")
    refused("a value one language lacks", en="Hi {name}")
    refused("a value with another name", en="Hi {name}", zh_CN="你好{who}")
    refused("a printf value", en="Hi %s", zh_CN="你好 %s")
    refused("a lone brace", en="Hi {", zh_CN="你好 {")
    refused("a place that is none", on=["lid"])
    refused("no place", on=[])
    refused("a column nobody reads", fr="Salut")
    cases.append(("a key with a capital", bool(problems(table_of(A__one={"en": "a", "zh_CN": "b", "on": ["glass"]})))))
    try:
        json.loads('{"a": 1, "a": 2}', object_pairs_hook=no_twins)
        cases.append(("a key given twice", False))
    except BadTable:
        cases.append(("a key given twice", True))
    cases += [
        ("a name", name("settings.scan_files") == "kSettingsScanFiles"),
        ("the glass's ellipsis is centred in Chinese alone", '"{at} of {all}…", "{all}⋯{at}",' in source(good)),
        ("the page keeps the table's ellipsis", '"a.one": "{all}…{at}"' in typescript(good)),
        ("a page's text is not the glass's", "a.two" not in header(good) + source(good)),
        ("the glass's characters", characters(good) == "⋯"),
        ("a literal that is words", reads_as_words("Try again", set())),
        ("a literal that is a known word", reads_as_words("Open", {"Open"})),
        ("a literal in Chinese", reads_as_words("你好", set())),
        ("an apostrophe written in bytes", decoded(r"Can\xE2\x80\x99t record\n") == r"Can’t record\n"),
        ("a route is no words",not reads_as_words("settings.wifi", {"Open"})),
        ("a log's words are not drawn", literals('ESP_LOGE(kTag, "No memory (%s", F(G(H(x)))); Say("Hi there");') == ["Hi there"]),
        ("a comment's words are not drawn", literals('int a; // "Try again"\n') == []),
    ]
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder) / "a/b.h"
        write(path, "x")
        stamp = path.stat().st_mtime_ns
        write(path, "x")
        cases.append(("an unchanged file is not written again", path.stat().st_mtime_ns == stamp))
    failed = [label for label, passed in cases if not passed]
    for label in failed:
        print(f"FAIL {label}")
    print(f"generate.py --test: {len(cases) - len(failed)} of {len(cases)} cases pass")
    return 1 if failed else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--table", default=TABLE)
    parser.add_argument("--cpp", metavar="DIR")
    parser.add_argument("--ts", metavar="FILE")
    parser.add_argument("--characters", action="store_true")
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--test", action="store_true")
    args = parser.parse_args()
    if args.test:
        return self_test()
    try:
        table = load(args.table)
    except BadTable as wrong:
        print(f"strings.json:\n{wrong}", file=sys.stderr)
        return 1
    if args.cpp:
        write(Path(args.cpp) / "language/strings.h", header(table))
        write(Path(args.cpp) / "strings.cpp", source(table))
    if args.ts:
        write(Path(args.ts), typescript(table))
    if args.characters:
        sys.stdout.write(characters(table))
    if args.check:
        wrong = check(table)
        for line in wrong:
            print(line)
        print(f"strings.json: {len(table['texts'])} texts in {len(table['languages'])} languages, {len(wrong)} problem(s)")
        return 1 if wrong else 0
    return 0


if __name__ == "__main__":
    sys.exit(main())
