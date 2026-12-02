#!/usr/bin/env python3
"""Counts the pixels that differ between two frames, or two folders of frames — the proof that a build is "0 px
against the approved frames" at gate 2 (DESIGN_GATES §5), with no image library to install.

    python3 frame_diff.py <a> <b>                       # two images, or two folders: each file in both, by name
    python3 frame_diff.py <a> <b> --region bar=0,0,479,43 --region body=0,44,479,799
    python3 frame_diff.py <a> <b> --regions regions.json --json out.json
    python3 frame_diff.py <a> <b> --map <dir>           # a diff picture per file: the frame dimmed, each change red
    python3 frame_diff.py --selftest

Reads PNG (8-bit grey, grey and alpha, RGB, RGBA, or 1, 2, 4-bit grey or a palette; not interlaced) and binary PGM or
PPM (P5, P6), and compares any two by their grey value (RGB: the mean of the three), so a PGM the host tests write and
the PNG a sheet was drawn from compare directly. A region is `name=x1,y1,x2,y2`, inclusive pixel corners, or a JSON
file of `{name: [x1, y1, x2, y2]}`; every file is counted whole as well. In two folders, a file in one and not the
other is listed, never counted as 0. Files pair by their path under each folder without the extension; `--match A:B`
takes a prefix (or `prefix*suffix`) off each side's names first — `--match :built_` pairs the second folder's
`built_home.png` with the first's `home.pgm`.

Exit 0 when every compared file is 0 px in every region; 1 when any pixel differs, a size differs or a file is
missing from either side; 2 on a bad argument or an unreadable file.
"""

from __future__ import annotations

import argparse
import contextlib
import io
import json
import struct
import sys
import tempfile
import zlib
from pathlib import Path

FRAME_EXTS = (".png", ".pgm", ".ppm")


# --- reading and writing frames --------------------------------------------------------------------------------

def read_pnm(data: bytes, name: str) -> tuple[int, int, bytes]:
    """Binary PGM (P5) or PPM (P6), 8-bit, as grey: (width, height, one byte a pixel)."""
    magic = data[:2]
    if magic not in (b"P5", b"P6"):
        raise ValueError(f"{name}: not a binary PGM or PPM")
    fields, i = [], 2
    while len(fields) < 3:  # width, height, maxval — whitespace and # comments between
        while i < len(data) and data[i:i + 1].isspace():
            i += 1
        if data[i:i + 1] == b"#":
            while i < len(data) and data[i:i + 1] not in (b"\n", b"\r"):
                i += 1
            continue
        start = i
        while i < len(data) and data[i:i + 1].isdigit():
            i += 1
        if start == i:
            raise ValueError(f"{name}: a bad PGM or PPM header")
        fields.append(int(data[start:i]))
    w, h, maxval = fields
    if maxval > 255:
        raise ValueError(f"{name}: 16-bit PGM or PPM is not read")
    i += 1  # the one whitespace byte after maxval
    channels = 1 if magic == b"P5" else 3
    body = data[i:i + w * h * channels]
    if len(body) != w * h * channels:
        raise ValueError(f"{name}: the pixels stop short")
    return w, h, body if channels == 1 else to_grey(body, 3)


def to_grey(px: bytes, channels: int) -> bytes:
    """Grey from interleaved channels: grey as is, RGB as the mean of the three; alpha dropped."""
    if channels in (1, 2):
        return bytes(px[0::channels])
    return bytes((px[k] + px[k + 1] + px[k + 2]) // 3 for k in range(0, len(px), channels))


def unfilter(raw: bytes, w: int, h: int, bpp: int, stride: int) -> list[bytearray]:
    """PNG's five row filters undone."""
    rows, prev, at = [], bytearray(stride), 0
    for _ in range(h):
        f, line = raw[at], bytearray(raw[at + 1:at + 1 + stride])
        at += 1 + stride
        for x in range(stride):
            a = line[x - bpp] if x >= bpp else 0
            b = prev[x]
            c = prev[x - bpp] if x >= bpp else 0
            if f == 1:
                line[x] = (line[x] + a) & 255
            elif f == 2:
                line[x] = (line[x] + b) & 255
            elif f == 3:
                line[x] = (line[x] + (a + b) // 2) & 255
            elif f == 4:
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        rows.append(line)
        prev = line
    return rows


def read_png(data: bytes, name: str) -> tuple[int, int, bytes]:
    """A PNG as grey: (width, height, one byte a pixel)."""
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError(f"{name}: not a PNG")
    i, idat, palette = 8, bytearray(), b""
    w = h = depth = kind = 0
    while i + 8 <= len(data):
        (n,), tag = struct.unpack(">I", data[i:i + 4]), data[i + 4:i + 8]
        body = data[i + 8:i + 8 + n]
        i += 12 + n
        if tag == b"IHDR":
            w, h, depth, kind, _, _, interlace = struct.unpack(">IIBBBBB", body)
            if interlace:
                raise ValueError(f"{name}: an interlaced PNG is not read")
        elif tag == b"PLTE":
            palette = body
        elif tag == b"IDAT":
            idat += body
        elif tag == b"IEND":
            break
    channels = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}.get(kind)
    if channels is None or (depth != 8 and kind not in (0, 3)) or depth not in (1, 2, 4, 8):
        raise ValueError(f"{name}: PNG colour type {kind} at {depth} bits is not read")
    bits = depth * channels
    stride = (w * bits + 7) // 8
    rows = unfilter(zlib.decompress(bytes(idat)), w, h, max(1, bits // 8), stride)
    if depth < 8:  # unpack 1, 2 or 4-bit samples, high bits first
        per, mask = 8 // depth, (1 << depth) - 1
        rows = [bytearray((r[x // per] >> (8 - depth * (x % per + 1))) & mask for x in range(w)) for r in rows]
        if kind == 0:
            rows = [bytearray(v * 255 // mask for v in r) for r in rows]
    px = b"".join(bytes(r) for r in rows)
    if kind == 3:
        rgb = bytes(b for v in px for b in palette[v * 3:v * 3 + 3])
        return w, h, to_grey(rgb, 3)
    return w, h, to_grey(px, channels)


def read_frame(path: Path) -> tuple[int, int, bytes]:
    """Any frame this script reads, as grey."""
    data = path.read_bytes()
    if data[:8] == b"\x89PNG\r\n\x1a\n":
        return read_png(data, str(path))
    return read_pnm(data, str(path))


def write_png(path: Path, w: int, h: int, rgb: bytes) -> None:
    """An 8-bit RGB PNG, unfiltered."""
    def chunk(tag: bytes, body: bytes) -> bytes:
        return struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body))

    rows = b"".join(b"\0" + rgb[y * w * 3:(y + 1) * w * 3] for y in range(h))
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                     + chunk(b"IDAT", zlib.compress(rows, 6)) + chunk(b"IEND", b""))


def grey_rgb(g: bytes) -> bytearray:
    out = bytearray(len(g) * 3)
    out[0::3] = out[1::3] = out[2::3] = g
    return out


# --- counting --------------------------------------------------------------------------------------------------

def count(a: bytes, b: bytes, w: int, box: tuple[int, int, int, int] | None = None) -> int:
    """Pixels that differ between two grey frames of width `w`, inside the inclusive box, or all of them."""
    if box is None:
        return sum(1 for x, y in zip(a, b) if x != y)
    x1, y1, x2, y2 = box
    h = len(a) // w
    x1, y1, x2, y2 = max(0, x1), max(0, y1), min(w - 1, x2), min(h - 1, y2)
    n = 0
    for y in range(y1, y2 + 1):
        row = y * w
        n += sum(1 for x, z in zip(a[row + x1:row + x2 + 1], b[row + x1:row + x2 + 1]) if x != z)
    return n


def diff_map(a: bytes, b: bytes) -> tuple[bytearray, int]:
    """The second frame faded to a third of its ink, each pixel that differs red; and how many differ."""
    out, moved = bytearray(len(b) * 3), 0
    for k, (x, y) in enumerate(zip(a, b)):
        if x != y:
            out[k * 3] = 255
            moved += 1
        else:
            out[k * 3] = out[k * 3 + 1] = out[k * 3 + 2] = 255 - (255 - y) // 3
    return out, moved


def compare(a: Path, b: Path, regions: dict[str, tuple[int, int, int, int]], maps: Path | None = None) -> dict:
    """One pair: its size and its px, whole and per region. A size that differs is reported, not counted."""
    aw, ah, ag = read_frame(a)
    bw, bh, bg = read_frame(b)
    row = {"a": str(a), "b": str(b), "size": [bw, bh]}
    if (aw, ah) != (bw, bh):
        row.update({"error": f"size {aw}x{ah} against {bw}x{bh}", "px": None, "regions": {}})
        return row
    row["px"] = count(ag, bg, bw)
    row["regions"] = {name: count(ag, bg, bw, box) for name, box in regions.items()}
    if maps is not None and row["px"]:
        maps.mkdir(parents=True, exist_ok=True)
        rgb, _ = diff_map(ag, bg)
        out = maps / (b.stem + ".diff.png")
        write_png(out, bw, bh, bytes(rgb))
        row["map"] = str(out)
    return row


def key(path: Path, folder: Path, strip: str) -> str:
    """A file's name for pairing: its path under the folder without the extension, the side's prefix or suffix
    (`prefix*suffix`) taken off its stem."""
    stem = path.stem
    pre, _, suf = strip.partition("*")
    if pre and stem.startswith(pre):
        stem = stem[len(pre):]
    if suf and stem.endswith(suf):
        stem = stem[:-len(suf)]
    return (path.parent.relative_to(folder) / stem).as_posix()


def frames_in(folder: Path, strip: str) -> dict[str, Path]:
    return {key(p, folder, strip): p for p in sorted(folder.rglob("*"))
            if p.suffix.lower() in FRAME_EXTS and p.is_file()}


def parse_region(text: str) -> tuple[str, tuple[int, int, int, int]]:
    name, _, box = text.partition("=")
    parts = [int(v) for v in box.split(",")]
    if not name or len(parts) != 4 or parts[0] > parts[2] or parts[1] > parts[3]:
        raise ValueError(f"a region is name=x1,y1,x2,y2 with x1 <= x2 and y1 <= y2, not {text!r}")
    return name, tuple(parts)  # type: ignore[return-value]


def run(a: Path, b: Path, regions: dict, match: str = ":", maps: Path | None = None) -> dict:
    """Every pair, and the totals: files compared, files that differ, missing on either side."""
    pa, _, pb = match.partition(":")
    if a.is_dir() != b.is_dir():
        raise ValueError("compare two images or two folders, not one of each")
    if a.is_dir():
        left, right = frames_in(a, pa + "*"), frames_in(b, pb + "*")
        pairs = [(left[k], right[k]) for k in sorted(left) if k in right]
        missing = {"only_a": sorted(k for k in left if k not in right),
                   "only_b": sorted(k for k in right if k not in left)}
    else:
        pairs, missing = [(a, b)], {"only_a": [], "only_b": []}
    rows = [compare(x, y, regions, maps) for x, y in pairs]
    differ = [r for r in rows if r["px"] != 0 or any(r["regions"].values())]
    return {"a": str(a), "b": str(b), "regions": {k: list(v) for k, v in regions.items()}, "compared": len(rows),
            "differing": len(differ), "px": sum(r["px"] or 0 for r in rows), **missing, "files": rows}


def report(result: dict) -> str:
    lines = []
    for r in result["files"]:
        name = Path(r["b"]).name
        if r.get("error"):
            lines.append(f"  {name}: {r['error']}")
        elif r["px"] or any(r["regions"].values()):
            per = ", ".join(f"{k} {v}" for k, v in r["regions"].items())
            lines.append(f"  {name}: {r['px']} px" + (f" ({per})" if per else "") + (f" → {r['map']}" if "map" in r
                                                                                      else ""))
    for side in ("only_a", "only_b"):
        if result[side]:
            lines.append(f"  only in {side[-1]}: {', '.join(result[side][:12])}"
                         + (f" (+{len(result[side]) - 12} more)" if len(result[side]) > 12 else ""))
    zero = result["differing"] == 0 and not result["only_a"] and not result["only_b"]
    head = (f"frame_diff: {result['compared']} frame(s) compared, {result['differing']} differ, "
            f"{result['px']} px in all" + (" — 0 px against every frame" if zero and result["compared"] else ""))
    return "\n".join([head] + lines)


# --- the self-test ---------------------------------------------------------------------------------------------

def self_test() -> int:
    cases: list[tuple[str, bool]] = []

    def case(name: str, ok: bool) -> None:
        cases.append((name, bool(ok)))
        if not ok:
            print(f"FAIL {name}")

    w, h = 8, 6
    base = bytes([255] * (w * h))
    moved = bytearray(base)
    moved[1 * w + 2] = 0     # in the bar region
    moved[4 * w + 5] = 0     # in the body region
    with tempfile.TemporaryDirectory() as tmp:
        t = Path(tmp)
        (t / "a").mkdir()
        (t / "b").mkdir()
        (t / "a/home.pgm").write_bytes(b"P5\n# a comment\n%d %d\n255\n" % (w, h) + base)
        write_png(t / "b/home.png", w, h, bytes(grey_rgb(bytes(moved))))
        (t / "a/same.pgm").write_bytes(b"P5 %d %d 255\n" % (w, h) + base)
        (t / "b/same.ppm").write_bytes(b"P6\n%d %d\n255\n" % (w, h) + bytes(grey_rgb(base)))
        (t / "a/gone.pgm").write_bytes(b"P5\n%d %d\n255\n" % (w, h) + base)
        regions = dict([parse_region("bar=0,0,7,2"), parse_region("body=0,3,7,5")])
        r = run(t / "a", t / "b", regions, maps=t / "maps")
        home = next(x for x in r["files"] if Path(x["b"]).stem == "home")
        same = next(x for x in r["files"] if Path(x["b"]).stem == "same")
        case("a PGM against a PNG: 2 px, one in each region", home["px"] == 2 and home["regions"] == {"bar": 1,
                                                                                                      "body": 1})
        case("a PGM against a PPM of the same grey: 0 px", same["px"] == 0 and same["regions"] == {"bar": 0, "body": 0})
        case("a file on one side only is listed, never counted as 0", r["only_a"] == ["gone"] and r["compared"] == 2)
        case("the totals", r["differing"] == 1 and r["px"] == 2)
        case("a diff picture for a file that differs", Path(home.get("map", "")).is_file()
             and read_frame(Path(home["map"]))[:2] == (w, h))
        case("a picture with no change has no map", "map" not in same)
        # a size that differs is an error, not a count
        (t / "small.pgm").write_bytes(b"P5\n2 2\n255\n" + bytes(4))
        bad = compare(t / "small.pgm", t / "a/home.pgm", {})
        case("a size that differs is reported, not counted", bad["px"] is None and "size" in bad["error"])
        # pairing by a prefix: built_x.png against x.pgm
        (t / "c").mkdir()
        write_png(t / "c/built_home.png", w, h, bytes(grey_rgb(base)))
        r2 = run(t / "a", t / "c", {}, match=":built_")
        case("--match pairs a prefixed name", r2["compared"] == 1 and r2["px"] == 0 and r2["only_a"] == ["gone",
                                                                                                          "same"])
        # PNG kinds: 1-bit grey and a palette read as the same grey
        bits = bytes([0b10100000])
        png1 = (b"\x89PNG\r\n\x1a\n" + _chunk(b"IHDR", struct.pack(">IIBBBBB", 3, 1, 1, 0, 0, 0, 0))
                + _chunk(b"IDAT", zlib.compress(b"\0" + bits)) + _chunk(b"IEND", b""))
        case("a 1-bit grey PNG", read_png(png1, "1bit") == (3, 1, bytes([255, 0, 255])))
        pal = (b"\x89PNG\r\n\x1a\n" + _chunk(b"IHDR", struct.pack(">IIBBBBB", 2, 1, 8, 3, 0, 0, 0))
               + _chunk(b"PLTE", bytes([0, 0, 0, 255, 255, 255])) + _chunk(b"IDAT", zlib.compress(b"\0\x01\x00"))
               + _chunk(b"IEND", b""))
        case("a palette PNG", read_png(pal, "pal") == (2, 1, bytes([255, 0])))
        # every filter type decodes to the same row
        row = bytes([10, 200, 30, 40, 250, 60])
        for f in range(5):
            enc = _filter(f, row, 3)
            png = (b"\x89PNG\r\n\x1a\n" + _chunk(b"IHDR", struct.pack(">IIBBBBB", 2, 1, 8, 2, 0, 0, 0))
                   + _chunk(b"IDAT", zlib.compress(bytes([f]) + enc)) + _chunk(b"IEND", b""))
            case(f"PNG filter {f}", read_png(png, f"f{f}")[2] == bytes([80, 116]))
        # the command line and its JSON, its own printing kept out of the self-test's
        out = t / "r.json"
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            code = main([str(t / "a/same.pgm"), str(t / "b/same.ppm"), "--json", str(out)])
            differ = main([str(t / "a"), str(t / "b")])
            refused = main([str(t / "a"), str(t / "b"), "--region", "x=5,0,1,1"])
        case("two images at 0 px exit 0 and write the JSON", code == 0 and json.loads(out.read_text())["px"] == 0)
        case("folders that differ exit 1", differ == 1)
        rj = t / "regions.json"
        rj.write_text(json.dumps({"bar": [0, 0, 7, 2]}))
        case("--regions from a JSON file", run(t / "a", t / "b", load_regions([], str(rj)))["files"][0]["regions"]
             == {"bar": 1})
        case("a bad region is refused", refused == 2)
    passed = sum(ok for _, ok in cases)
    print(f"frame_diff self-test: {passed}/{len(cases)} cases pass")
    return 0 if passed == len(cases) else 1


def _chunk(tag: bytes, body: bytes) -> bytes:
    return struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body))


def _filter(f: int, row: bytes, bpp: int) -> bytes:
    """Encode one row with PNG filter f, its row above all zeros — for the self-test."""
    out = bytearray()
    for x, v in enumerate(row):
        a = row[x - bpp] if x >= bpp else 0
        pred = [0, a, 0, a // 2, a][f]  # b and c are 0: Paeth picks a
        out.append((v - pred) & 255)
    return bytes(out)


# --- the command line ------------------------------------------------------------------------------------------

def load_regions(pairs: list[str], file: str | None) -> dict:
    regions = dict(parse_region(p) for p in pairs)
    if file:
        for name, box in json.loads(Path(file).read_text()).items():
            regions.update([parse_region(f"{name}={','.join(str(int(v)) for v in box)}")])
    return regions


def main(argv: list[str] | None = None) -> int:
    argv = sys.argv[1:] if argv is None else argv
    if "--selftest" in argv or "--test" in argv:
        return self_test()
    p = argparse.ArgumentParser(description="Pixels that differ between two frames or two folders of frames.")
    p.add_argument("a", help="the approved frame or folder")
    p.add_argument("b", help="the built frame or folder")
    p.add_argument("--region", action="append", default=[], metavar="NAME=X1,Y1,X2,Y2",
                   help="an inclusive box to count apart; repeat for more")
    p.add_argument("--regions", metavar="FILE", help="a JSON file of {name: [x1, y1, x2, y2]}")
    p.add_argument("--match", default=":", metavar="A:B",
                   help="the prefix (or prefix*suffix) each side's names carry, taken off to pair them")
    p.add_argument("--map", metavar="DIR", help="write a diff picture for each file that differs here")
    p.add_argument("--json", metavar="FILE", help="write the result as JSON here; `-` prints it")
    try:
        args = p.parse_args(argv)
        regions = load_regions(args.region, args.regions)
        result = run(Path(args.a), Path(args.b), regions, args.match, Path(args.map) if args.map else None)
    except (OSError, ValueError) as e:
        print(f"frame_diff: {e}", file=sys.stderr)
        return 2
    if args.json == "-":
        print(json.dumps(result, indent=1))
    else:
        print(report(result))
        if args.json:
            Path(args.json).write_text(json.dumps(result, indent=1) + "\n")
    clean = result["differing"] == 0 and not result["only_a"] and not result["only_b"] \
        and all(r["px"] is not None for r in result["files"])
    return 0 if clean else 1


if __name__ == "__main__":
    sys.exit(main())
