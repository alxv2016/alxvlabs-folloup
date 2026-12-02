#!/usr/bin/env python3
"""Draws the gate-2 sheet (DESIGN_GATES §5): the approved draft or frame beside the built one, at 1:1 and 2×, a diff
panel, and a table of the pixels that differ per region — so the person judges the build against what they said yes
to, and "0 px" is measured, not claimed.

    python3 side_by_side.py --draft mock1.png@24,150,480,800 --built build/host/home/rest_full.pgm \\
        --label "Home at rest" --region bar=0,0,479,43 --region menu=0,304,479,703 \\
        --zoom 0,296,480,190 --spacing home_spacing.json --out <scratch>/home_side1
    python3 side_by_side.py --selftest

Repeat `--draft`, `--built` and `--label` for each state; the n-th draft pairs with the n-th built. `path@x,y,w,h`
crops a picture first — a mock sheet's panel, a frame inside a screenshot — so both sides are the frame's size, and
every region is in the frame's own pixels. Frames are read as frame_diff.py reads them: PNG, PGM or PPM, compared by
grey value.

Writes `<out>.html` (one file, the pictures inside it), `<out>.json` (per pair: px, whole and per region) and, with a
headless Chrome or Chromium on the machine (`$CHROME`, else found on the PATH or in /Applications), `<out>.png` — the
sheet the person approves. `--spacing FILE` adds a copy of each built frame with spacing overlays on it, beside the
clean one: a JSON list of `{"kind": "margin" | "padding", "box": [x1, y1, x2, y2], "label": "16 md"}`, drawn orange
for a margin or a gap and green for padding; `--spacing-image FILE` shows an overlay copy drawn elsewhere instead.
Exit 0 once written; with `--expect-zero`, 1 when any pair differs; 2 on a bad argument.
"""

from __future__ import annotations

import argparse
import base64
import contextlib
import html
import io
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from frame_diff import count, diff_map, grey_rgb, parse_region, read_frame, write_png  # noqa: E402

GAP = 24          # the sheet's gutter, px
CHROMES = ("google-chrome", "google-chrome-stable", "chromium", "chromium-browser", "chrome")
MAC_CHROMES = ("/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
               "/Applications/Chromium.app/Contents/MacOS/Chromium")
CSS = """
html,body{margin:0;padding:0;background:#d4d4d4;font:13px/17px Helvetica,Arial,sans-serif;color:#111}
.a{position:absolute}
.h1{font-size:22px;line-height:26px;font-weight:700}
.cap{font-weight:700}
.frame{position:absolute;overflow:hidden;background:#fff;box-shadow:0 0 0 1px #777}
.frame img{position:absolute;image-rendering:pixelated;image-rendering:crisp-edges}
.mar{position:absolute;box-sizing:border-box;outline:1px solid #e08a00;
 background:repeating-linear-gradient(45deg,rgba(255,176,0,.9) 0 2px,rgba(255,176,0,.18) 2px 6px)}
.pad{position:absolute;box-sizing:border-box;outline:1px solid #008a2e;
 background:repeating-linear-gradient(135deg,rgba(0,170,60,.9) 0 2px,rgba(0,170,60,.18) 2px 6px)}
.lab{position:absolute;font-size:11px;line-height:13px;font-weight:700;white-space:nowrap;padding:0 2px;
 background:rgba(255,255,255,.94);border:1px solid #888}
table{border-collapse:collapse;background:#fff}
td,th{border:1px solid #999;padding:2px 8px;text-align:left}
th{background:#ececec}
.ok{color:#006a2e;font-weight:700}
.bad{color:#b00000;font-weight:700}
"""


# --- the pictures ---------------------------------------------------------------------------------------------

def parse_box(text: str, what: str) -> tuple[int, int, int, int]:
    parts = [int(v) for v in text.split(",")]
    if len(parts) != 4 or parts[2] <= 0 or parts[3] <= 0 or parts[0] < 0 or parts[1] < 0:
        raise ValueError(f"{what} is x,y,w,h with w and h above 0, not {text!r}")
    return parts[0], parts[1], parts[2], parts[3]


def load(spec: str) -> tuple[int, int, bytes, str]:
    """`path` or `path@x,y,w,h`: the picture as grey, cropped; and its name."""
    path, _, crop = spec.rpartition("@") if "@" in spec and not Path(spec).exists() else (spec, "", "")
    w, h, g = read_frame(Path(path))
    if not crop:
        return w, h, g, Path(path).name
    x, y, cw, ch = parse_box(crop, f"the crop of {path}")
    if x + cw > w or y + ch > h:
        raise ValueError(f"{path}: the crop {crop} reaches past its {w}x{h}")
    out = b"".join(g[(y + r) * w + x:(y + r) * w + x + cw] for r in range(ch))
    return cw, ch, out, f"{Path(path).name} at {crop}"


def png_uri(w: int, h: int, rgb: bytes) -> str:
    with tempfile.TemporaryDirectory() as tmp:
        p = Path(tmp) / "x.png"
        write_png(p, w, h, rgb)
        return "data:image/png;base64," + base64.b64encode(p.read_bytes()).decode()


def picture(uri: str, x: int, y: int, w: int, h: int, scale: int = 1, view: tuple | None = None,
            over: str = "") -> tuple[str, int, int]:
    """A frame on the sheet at `scale`, showing `view` (x, y, w, h of the frame) or all of it; its width and height."""
    vx, vy, vw, vh = view or (0, 0, w, h)
    pw, ph = vw * scale, vh * scale
    return (f"<div class=frame style='left:{x}px;top:{y}px;width:{pw}px;height:{ph}px'>"
            f"<img src='{uri}' style='left:{-vx * scale}px;top:{-vy * scale}px;width:{w * scale}px;"
            f"height:{h * scale}px'>{over}</div>"), pw, ph


def bands(spacing: list[dict], scale: int, view: tuple | None) -> str:
    """The spacing overlays, in the frame's pixels, moved and scaled with the view they sit on."""
    vx, vy = (view or (0, 0))[:2]
    out = []
    for b in spacing:
        x1, y1, x2, y2 = b["box"]
        cls = "pad" if b.get("kind") == "padding" else "mar"
        left, top = (x1 - vx) * scale, (y1 - vy) * scale
        w, h = (x2 - x1 + 1) * scale, (y2 - y1 + 1) * scale
        out.append(f"<div class={cls} style='left:{left}px;top:{top}px;width:{w}px;height:{h}px'></div>")
        if b.get("label"):
            out.append(f"<div class=lab style='left:{left + 3}px;top:{top + max(0, (h - 15) // 2)}px'>"
                       f"{html.escape(str(b['label']))}</div>")
    return "".join(out)


def text(x: int, y: int, words: str, cls: str = "", width: int | None = None) -> str:
    st = f"left:{x}px;top:{y}px" + (f";width:{width}px" if width else "")
    return f"<div class='a {cls}' style='{st}'>{words}</div>"


# --- the sheet --------------------------------------------------------------------------------------------------

def build(drafts: list[str], builts: list[str], labels: list[str], regions: dict, zoom: tuple | None,
          spacing: list[dict] | None, spacing_image: str | None, title: str, note: str) -> tuple[str, dict, int, int]:
    """The sheet's HTML, its result, and its size."""
    if not drafts or len(drafts) != len(builts):
        raise ValueError("give one --built for each --draft")
    labels = labels + [f"pair {i + 1}" for i in range(len(labels), len(drafts))]
    body, pairs = [], []
    y = GAP
    body.append(text(GAP, y, html.escape(title), "h1"))
    y += 34
    if note:
        body.append(text(GAP, y, html.escape(note), "", 1400))
        y += 40
    width = 0
    overlay = None
    if spacing_image:  # shown as drawn, in its own colours
        ow, oh, _ = read_frame(Path(spacing_image))
        overlay = ("data:image/png;base64," + base64.b64encode(Path(spacing_image).read_bytes()).decode(), ow, oh)
    for label, d, b in zip(labels, drafts, builts):
        dw, dh, dg, dname = load(d)
        bw, bh, bg, bname = load(b)
        row = {"label": label, "draft": dname, "built": bname, "size": [bw, bh]}
        if (dw, dh) != (bw, bh):
            row.update({"error": f"size {dw}x{dh} against {bw}x{bh} — crop the draft to the frame", "px": None,
                        "regions": {}})
            pairs.append(row)
            body.append(text(GAP, y, f"<span class=bad>{html.escape(label)}: {row['error']}</span>"))
            y += 30
            continue
        row["px"] = count(dg, bg, bw)
        row["regions"] = {n: count(dg, bg, bw, box) for n, box in regions.items()}
        pairs.append(row)
        draft_uri, built_uri = png_uri(dw, dh, bytes(grey_rgb(dg))), png_uri(bw, bh, bytes(grey_rgb(bg)))
        dmap, moved = diff_map(dg, bg)
        diff_uri = png_uri(bw, bh, bytes(dmap))
        body.append(text(GAP, y, f"{html.escape(label)} — draft {html.escape(dname)}, built {html.escape(bname)}",
                         "cap"))
        y += 24
        x = GAP
        panels = [("Draft, 1:1", draft_uri, ""), ("Built, 1:1", built_uri, ""),
                  (f"Differ: {moved} px (red)", diff_uri, "")]
        if spacing is not None:
            panels.append(("Built, spacing overlays", built_uri, bands(spacing, 1, None)))
        if overlay:
            panels.append(("Built, spacing overlays", overlay[0], ""))
        tallest = 0
        for cap, uri, over in panels:
            body.append(text(x, y, cap, "cap"))
            w, h = (overlay[1], overlay[2]) if overlay and uri == overlay[0] else (bw, bh)
            tag, pw, ph = picture(uri, x, y + 20, w, h, 1, None, over)
            body.append(tag)
            x += pw + GAP
            tallest = max(tallest, ph)
        width = max(width, x)
        y += 20 + tallest + GAP
        x = GAP
        view = zoom or (0, 0, bw, bh)
        for cap, uri, over in (("Draft, 2×", draft_uri, ""), ("Built, 2×", built_uri, ""))\
                + ((("Built, 2×, spacing overlays", built_uri, bands(spacing, 2, view)),) if spacing is not None
                   else ()):
            body.append(text(x, y, cap + (f" — x {view[0]}, y {view[1]}, {view[2]} × {view[3]}" if zoom else ""),
                             "cap"))
            tag, pw, ph = picture(uri, x, y + 20, bw, bh, 2, view, over)
            body.append(tag)
            x += pw + GAP
        width = max(width, x)
        y += 20 + view[3] * 2 + GAP
    # the table: one row per region and the whole frame, one column per pair
    head = "".join(f"<th>{html.escape(p['label'])}</th>" for p in pairs)
    names = list(regions) + ["Whole frame"]
    rows = []
    for n in names:
        cells = []
        for p in pairs:
            v = p["px"] if n == "Whole frame" else p["regions"].get(n)
            cells.append("<td>–</td>" if v is None else f"<td class={'ok' if v == 0 else 'bad'}>{v:,} px</td>")
        box = regions.get(n)
        where = f" <span style='color:#555'>({', '.join(map(str, box))})</span>" if box else ""
        rows.append(f"<tr><td>{html.escape(n)}{where}</td>{''.join(cells)}</tr>")
    body.append(text(GAP, y, "Pixels that differ, built against draft", "cap"))
    body.append(f"<table class=a style='left:{GAP}px;top:{y + 20}px'><tr><th>Region (x1, y1, x2, y2)</th>{head}</tr>"
                + "".join(rows) + "</table>")
    y += 20 + 21 * (len(names) + 1) + GAP
    width = max(width, 900)
    page = (f"<!doctype html><meta charset=utf-8><title>{html.escape(title)}</title><style>{CSS}</style>"
            f"<body style='width:{width}px;height:{y}px;position:relative;overflow:hidden'>{''.join(body)}</body>")
    result = {"title": title, "regions": {k: list(v) for k, v in regions.items()}, "pairs": pairs,
              "differing": sum(1 for p in pairs if p["px"] != 0)}
    return page, result, width, y


def find_chrome() -> str | None:
    if os.environ.get("CHROME"):
        return os.environ["CHROME"]
    for name in CHROMES:
        if found := shutil.which(name):
            return found
    return next((p for p in MAC_CHROMES if Path(p).is_file()), None)


def render(page: Path, out: Path, w: int, h: int, chrome: str) -> bool:
    """The sheet's PNG, by a headless browser at 1 device pixel a CSS pixel."""
    r = subprocess.run([chrome, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--force-device-scale-factor=1",
                        f"--window-size={w},{h}", f"--screenshot={out}", page.resolve().as_uri()],
                       capture_output=True, timeout=120)
    return r.returncode == 0 and out.is_file()


# --- the self-test ---------------------------------------------------------------------------------------------

def self_test() -> int:
    cases: list[tuple[str, bool]] = []

    def case(name: str, ok: bool) -> None:
        cases.append((name, bool(ok)))
        if not ok:
            print(f"FAIL {name}")

    w, h = 10, 8
    frame = bytearray([255] * (w * h))
    with tempfile.TemporaryDirectory() as tmp:
        t = Path(tmp)
        (t / "built.pgm").write_bytes(b"P5\n%d %d\n255\n" % (w, h) + bytes(frame))
        # the draft: a 14 x 10 mock sheet with the frame at 2, 1 and one pixel changed in the body
        sheet = bytearray([128] * (14 * 10))
        for r in range(h):
            sheet[(1 + r) * 14 + 2:(1 + r) * 14 + 2 + w] = frame[r * w:(r + 1) * w]
        sheet[(1 + 6) * 14 + 2 + 4] = 0
        write_png(t / "mock.png", 14, 10, bytes(grey_rgb(bytes(sheet))))
        regions = dict([parse_region("bar=0,0,9,1"), parse_region("body=0,2,9,7")])
        spacing = [{"kind": "margin", "box": [0, 0, 9, 1], "label": "16 md"},
                   {"kind": "padding", "box": [0, 2, 1, 7], "label": "4 xs"}]
        page, result, pw, ph = build([f"{t}/mock.png@2,1,{w},{h}", f"{t}/built.pgm"],
                                     [f"{t}/built.pgm", f"{t}/built.pgm"], ["at rest"], regions, (0, 2, 10, 6),
                                     spacing, None, "Self-test sheet", "a note")
        one, two = result["pairs"]
        case("a cropped draft against its build: 1 px, in the body", one["px"] == 1 and one["regions"] == {"bar": 0,
                                                                                                         "body": 1})
        case("the second pair, unlabelled, takes a name", two["label"] == "pair 2" and two["px"] == 0)
        case("the count of pairs that differ", result["differing"] == 1)
        case("the table shows each region's px", "1 px</td>" in page and "16 md" in page and "4 xs" in page)
        case("2× panels at twice the zoom's size", f"width:{10 * 2}px;height:{6 * 2}px" in page)
        case("a page as wide as its panels", pw >= 900 and ph > 0)
        # a draft of the wrong size is reported, never counted
        _, bad, _, _ = build([f"{t}/mock.png"], [f"{t}/built.pgm"], [], {}, None, None, None, "x", "")
        case("a draft not cropped to the frame is an error", bad["pairs"][0]["px"] is None
             and "crop" in bad["pairs"][0]["error"])
        # the command line, with no browser: the HTML and the JSON
        out = t / "sheet"
        env_chrome = os.environ.pop("CHROME", None)
        try:
            with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
                code = main(["--draft", f"{t}/mock.png@2,1,{w},{h}", "--built", f"{t}/built.pgm", "--region",
                             "body=0,2,9,7", "--out", str(out), "--no-png"])
                strict = main(["--draft", f"{t}/mock.png@2,1,{w},{h}", "--built", f"{t}/built.pgm", "--out",
                               str(out), "--no-png", "--expect-zero"])
                refused = main(["--draft", f"{t}/mock.png@2,1,99,99", "--built", f"{t}/built.pgm", "--out",
                                str(out), "--no-png"])
        finally:
            if env_chrome is not None:
                os.environ["CHROME"] = env_chrome
        data = json.loads((t / "sheet.json").read_text())
        case("the command line writes the HTML and the JSON", code == 0 and (t / "sheet.html").is_file()
             and data["pairs"][0]["px"] == 1)
        case("--expect-zero exits 1 when a pair differs", strict == 1)
        case("a crop past the picture is refused", refused == 2)
    passed = sum(ok for _, ok in cases)
    print(f"side_by_side self-test: {passed}/{len(cases)} cases pass")
    return 0 if passed == len(cases) else 1


# --- the command line ------------------------------------------------------------------------------------------

def main(argv: list[str] | None = None) -> int:
    argv = sys.argv[1:] if argv is None else argv
    if "--selftest" in argv or "--test" in argv:
        return self_test()
    p = argparse.ArgumentParser(description="The gate-2 sheet: the approved draft beside the built frame.")
    p.add_argument("--draft", action="append", default=[], required=True, metavar="IMG[@X,Y,W,H]",
                   help="the approved draft or frame; repeat for each state")
    p.add_argument("--built", action="append", default=[], required=True, metavar="IMG[@X,Y,W,H]",
                   help="the built frame; one for each --draft")
    p.add_argument("--label", action="append", default=[], help="each pair's name, in order")
    p.add_argument("--region", action="append", default=[], metavar="NAME=X1,Y1,X2,Y2",
                   help="an inclusive box, in the frame's pixels, counted apart in the table")
    p.add_argument("--regions", metavar="FILE", help="a JSON file of {name: [x1, y1, x2, y2]}")
    p.add_argument("--zoom", metavar="X,Y,W,H", help="the part of the frame the 2× panels show (default: all)")
    p.add_argument("--spacing", metavar="FILE", help="spacing bands to draw on a copy of each built frame")
    p.add_argument("--spacing-image", metavar="IMG", help="an overlay copy drawn elsewhere, shown beside the frames")
    p.add_argument("--title", default="Built beside the approved draft")
    p.add_argument("--note", default="", help="a line under the title: what was built from which draft")
    p.add_argument("--out", required=True, help="the sheet's path without an extension")
    p.add_argument("--no-png", action="store_true", help="write the HTML and the JSON only")
    p.add_argument("--expect-zero", action="store_true", help="exit 1 when any pair differs")
    try:
        args = p.parse_args(argv)
        regions = dict(parse_region(r) for r in args.region)
        if args.regions:
            for n, box in json.loads(Path(args.regions).read_text()).items():
                regions.update([parse_region(f"{n}={','.join(str(int(v)) for v in box)}")])
        zoom = parse_box(args.zoom, "--zoom") if args.zoom else None
        spacing = json.loads(Path(args.spacing).read_text()) if args.spacing else None
        page, result, w, h = build(args.draft, args.built, args.label, regions, zoom, spacing, args.spacing_image,
                                   args.title, args.note)
    except (OSError, ValueError, KeyError, TypeError) as e:
        print(f"side_by_side: {e}", file=sys.stderr)
        return 2
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.with_suffix(".html").write_text(page)
    out.with_suffix(".json").write_text(json.dumps(result, indent=1) + "\n")
    for pr in result["pairs"]:
        per = ", ".join(f"{k} {v}" for k, v in pr["regions"].items())
        print(f"  {pr['label']}: " + (pr["error"] if pr.get("error") else f"{pr['px']} px" + (f" ({per})" if per
                                                                                            else "")))
    print(f"side_by_side: {out.with_suffix('.html')}, {out.with_suffix('.json')}")
    if not args.no_png:
        chrome = find_chrome()
        if chrome and render(out.with_suffix(".html"), out.with_suffix(".png"), w, h, chrome):
            print(f"side_by_side: {out.with_suffix('.png')} ({w} × {h})")
        else:
            print("side_by_side: no PNG — no headless Chrome or Chromium found (set $CHROME), or it failed; the HTML "
                  "is the sheet")
    bad = any(pr["px"] is None for pr in result["pairs"])
    return 1 if args.expect_zero and (result["differing"] or bad) else 0


if __name__ == "__main__":
    sys.exit(main())
