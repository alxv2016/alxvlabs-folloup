#!/usr/bin/env python3
"""Regenerates art.c: the FolloUp wordmark and the six Welcome illustrations of the earlier firmware, at one bit — the pictures
the kit shows beside its words, which are not glyphs (marks.c's) and are not drawn from primitives (DESIGN → Components → Icons).

    python3 make_art.py <the earlier firmware's folder, folloup-sticky>

The wordmark is `kFollowupLogo` of that firmware's components/project_assets/generated_epaper_logos.cpp, 260 x 93, one bit a pixel,
ink where a bit is set. It is kept whole, and halved too — 130 x 47, a pixel ink when at least two of its four source pixels are —
for a screen that cannot spare 260 px (Welcome's first card).

The illustrations are the person's own onboarding art, assets/images/slide1.png to slide6.png (431 x 362). Each has its baked-in
words erased, and nothing else touched (the words are drawn by the screen in `caption` from the compiled fonts, so every word on
the glass is LVGL's render of Bitcount); it is scaled by box average to the size of CARDS below and thresholded at half to one bit,
the kit's `one_bit` rule, and cut into four horizontal strips that stand flush — the host renderer drops one large A1 image, and a
strip draws the same on the board. The scale is the largest at which a card holds its words and its picture (Welcome mock 6).

Each picture is stored compressed, as LVGL's own LZ4 image (LV_IMAGE_FLAGS_COMPRESSED; the 12-byte header LVGL's LVGLImage.py writes:
method 2, the compressed and the plain sizes, then one LZ4 block), about a fourteenth of the plain bytes. LVGL's image decoder unpacks
it to the same one-bit rows as it opens the picture to draw it, which needs LV_USE_LZ4 and LV_BIN_DECODER_RAM_LOAD — sdkconfig.defaults
on the board, tests/host/run.sh on the computer; art.c fails to build without them. The block is checked against a decoder here
before it is written. Python's standard library only.

A clone cannot run this script: the earlier firmware's folder (`folloup-sticky`) is outside this repo, so art.c is
committed and a change to the art needs that folder. The art compiles into the widgets component alone, which already
holds the marks, so the layering rules stand as they are (APP_ARCHITECTURE §2).
"""
import re
import struct
import sys
import zlib
from pathlib import Path

# per card: scale, whether the picture is centred in its room (else it stands at the room's left), the boxes (x0, y0, x1, y1) in slide
# pixels whose words are erased, a band restored over the erased ones (x0, x1, y0, y1, copied from the row) or None, and where each
# re-lettered word stands (x, y in slide pixels; the screen draws it in `caption` at x * scale, y * scale from the picture's top left),
# which are for the Welcome screen and are not emitted. Card 4 stands 52 px in from its room's left edge so its one-line label fits.
CARDS = {
    1: (0.909, True, [], None, []),
    2: (0.80, False, [(256, 112, 431, 236)], None, [(262, 143, "Hold OK: record"), (262, 204, "Press OK twice\nto lock")]),
    3: (0.909, False, [(126, 110, 188, 302), (208, 110, 431, 302)], (126, 188, 110, 302, 104),
        [(215, 124, "OK: press"), (215, 150, "Hold OK: record"), (215, 200, "UP: move up"), (215, 265, "DOWN: move down")]),
    4: (0.866, False, [(262, 112, 431, 216)], None, [(270, 140, "On: hold OK"), (270, 204, "Off: hold OK + UP")]),
    5: (0.886, False, [(228, 205, 431, 292)], None, [(237, 237, "Transcribe"), (237, 263, "Sum up your day")]),
    6: (0.851, True, [], None, []),
}
STRIPS = 4


def read_red(path):
    """The red channel of an 8-bit RGB or RGBA PNG, as rows of ints."""
    data = Path(path).read_bytes()
    i, idat = 8, bytearray()
    w = h = kind = 0
    while i < len(data):
        n = struct.unpack(">I", data[i:i + 4])[0]
        tag, body = data[i + 4:i + 8], data[i + 8:i + 8 + n]
        i += 12 + n
        if tag == b"IHDR":
            w, h, depth, kind, _, _, interlace = struct.unpack(">IIBBBBB", body)
            assert depth == 8 and kind in (2, 6) and not interlace, "8-bit RGB or RGBA, not interlaced"
        elif tag == b"IDAT":
            idat += body
    bpp = 3 if kind == 2 else 4
    raw, stride = zlib.decompress(bytes(idat)), w * bpp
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
        rows.append([line[x * bpp] for x in range(w)])
        prev = line
    return w, h, rows


def logo_rows(cpp):
    """kFollowupLogo of generated_epaper_logos.cpp as rows of 0 and 1, ink 1."""
    text = Path(cpp).read_text()
    body = re.search(r"kFollowupLogo_data\[\]\s*=\s*\{(.*?)\};", text, re.S).group(1)
    data = [int(v, 16) for v in re.findall(r"0x([0-9A-Fa-f]{2})", body)]
    meta = re.search(r"const EmbeddedImageAsset kFollowupLogo = \{\s*kFollowupLogo_data,\s*(\d+),\s*(\d+),\s*(\d+),", text)
    w, h, stride = map(int, meta.groups())
    assert len(data) == stride * h, "the asset's size does not match its bytes"
    return [[(data[r * stride + x // 8] >> (7 - x % 8)) & 1 for x in range(w)] for r in range(h)]


def halve(g):
    h, w = len(g), len(g[0])
    out = []
    for j in range((h + 1) // 2):
        row = []
        for i in range((w + 1) // 2):
            n = [g[y][x] for y in (2 * j, 2 * j + 1) for x in (2 * i, 2 * i + 1) if y < h and x < w]
            row.append(1 if 2 * sum(n) >= 4 else 0)  # at least 2 of the 4 source pixels (an edge's missing pixels count as paper)
        out.append(row)
    return out


def scaled(path, k, erase, restore):
    w, h, lum = read_red(path)
    for x0, y0, x1, y1 in erase:
        for y in range(y0, min(y1, h)):
            for x in range(x0, min(x1, w)):
                lum[y][x] = 255
    if restore:
        x0, x1, y0, y1, row = restore
        for y in range(y0, y1):
            for x in range(x0, x1):
                lum[y][x] = lum[row][x]
    dw, dh = round(w * k), round(h * k)
    g = []
    for j in range(dh):
        ya, yb = int(j * h / dh), max(int(j * h / dh) + 1, int((j + 1) * h / dh))
        row = []
        for q in range(dw):
            xa, xb = int(q * w / dw), max(int(q * w / dw) + 1, int((q + 1) * w / dw))
            s = n = 0
            for yy in range(ya, yb):
                for xx in range(xa, xb):
                    s += lum[yy][xx]
                    n += 1
            row.append(1 if s / n < 128 else 0)
        g.append(row)
    return g


LZ4_MIN_MATCH, LZ4_LAST_LITERALS, LZ4_MATCH_LIMIT = 4, 5, 12  # the block format's own limits


def lz4_matches(data):
    """The longest earlier match at each position — its length and offset — from every earlier position sharing its first four
    bytes, within the block format's limits: no match starts in the last 12 bytes, and the last 5 are always literals."""
    n = len(data)
    best, offset, seen = [0] * n, [0] * n, {}
    for i in range(n - 3):
        key = data[i:i + 4]
        room = n - LZ4_LAST_LITERALS - i
        if i <= n - LZ4_MATCH_LIMIT:
            for j in reversed(seen.get(key, ())[-256:]):
                if i - j > 65535:
                    break
                if best[i] < room and data[j + best[i]] != data[i + best[i]]:
                    continue  # it differs within the best match so far: it cannot be longer
                lo, hi = LZ4_MIN_MATCH, room  # the longest k with data[j:j + k] == data[i:i + k], by halving
                while lo < hi:
                    mid = (lo + hi + 1) // 2
                    if data[j:j + mid] == data[i:i + mid]:
                        lo = mid
                    else:
                        hi = mid - 1
                if lo > best[i]:
                    best[i], offset[i] = lo, i - j
                    if lo == room:
                        break
        seen.setdefault(key, []).append(i)
    return best, offset


def lz4_block(data):
    """`data` as one LZ4 block, the format LZ4_decompress_safe reads, parsed for the fewest bytes: from the end back, each position
    takes a literal or the match length that leaves the cheapest rest."""
    n = len(data)
    best, offset = lz4_matches(data)

    def match_cost(length):  # the token, the offset and any length bytes
        extra = length - LZ4_MIN_MATCH
        return 3 + (0 if extra < 15 else 1 + (extra - 15) // 255)

    cost, take = [0] * (n + 1), [0] * (n + 1)  # take: 0 a literal, else the match length
    for i in range(n - 1, -1, -1):
        cost[i], take[i] = cost[i + 1] + 1, 0
        m = best[i]
        if m >= LZ4_MIN_MATCH:
            for length in set(range(LZ4_MIN_MATCH, min(m, 80) + 1)) | {max(LZ4_MIN_MATCH, m - k) for k in range(16)}:
                if match_cost(length) + cost[i + length] < cost[i]:
                    cost[i], take[i] = match_cost(length) + cost[i + length], length
    out = bytearray()

    def more(value):  # a length past the token's 15, in bytes of 255
        while value >= 255:
            out.append(255)
            value -= 255
        out.append(value)

    i = start = 0
    while i < n:
        if take[i] == 0:
            i += 1
            continue
        lit, length = i - start, take[i]
        out.append(min(lit, 15) << 4 | min(length - LZ4_MIN_MATCH, 15))
        if lit >= 15:
            more(lit - 15)
        out += data[start:i] + offset[i].to_bytes(2, "little")
        if length - LZ4_MIN_MATCH >= 15:
            more(length - LZ4_MIN_MATCH - 15)
        i = start = i + length
    out.append(min(n - start, 15) << 4)
    if n - start >= 15:
        more(n - start - 15)
    out += data[start:]
    return bytes(out)


def lz4_unblock(block):
    """An LZ4 block back to its bytes, as LVGL's decoder reads it: the check that lz4_block wrote what it read."""
    out, i = bytearray(), 0

    def length(value):
        nonlocal i
        if value == 15:
            while True:
                value, i = value + block[i], i + 1
                if block[i - 1] != 255:
                    break
        return value

    while True:
        token, i = block[i], i + 1
        lit = length(token >> 4)
        out += block[i:i + lit]
        i += lit
        if i == len(block):
            return bytes(out)
        back, i = block[i] | block[i + 1] << 8, i + 2
        for _ in range(length(token & 15) + LZ4_MIN_MATCH):
            out.append(out[-back])


def emit(text, name, g, what):
    h, w = len(g), len(g[0])
    stride = (w + 7) // 8
    data = bytearray()
    for r in g:
        for b in range(stride):
            byte = 0
            for k in range(8):
                x = b * 8 + k
                byte |= (r[x] if x < w else 0) << (7 - k)
            data.append(byte)
    block = lz4_block(bytes(data))
    assert lz4_unblock(block) == data, f"{name}: the LZ4 block does not give back its rows"
    packed = struct.pack("<III", 2, len(block), len(data)) + block  # LV_IMAGE_COMPRESS_LZ4, then the two sizes
    text.append(f"// {name}: {what}; {w} x {h}, {len(data)} bytes, {len(block)} in LZ4.")
    text.append(f"static const uint8_t {name}_map[] = {{")
    for i in range(0, len(packed), 24):
        text.append("    " + ", ".join(f"0x{v:02X}" for v in packed[i:i + 24]) + ",")
    text += ["};", f"static const lv_image_dsc_t {name} = {{",
             f"    .header = {{.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_A1, .flags = LV_IMAGE_FLAGS_COMPRESSED, .w = {w}, .h = {h}, .stride = {stride}, .reserved_2 = 0}},",
             f"    .data_size = sizeof({name}_map), .data = {name}_map, .reserved = NULL, .reserved_2 = NULL,", "};", ""]
    print(f"{name}: {w} x {h}, {len(data)} bytes, {len(block)} in LZ4")


def main():
    old = Path(sys.argv[1])
    text = ["// Generated by make_art.py from the earlier firmware's wordmark and onboarding art — see that script. Do not edit by hand.",
            "// LV_COLOR_FORMAT_A1: one bit a pixel, most significant first, ink where a bit is set; each stored as LVGL's LZ4 image.", "",
            '#include "lvgl.h"', "", "#if !LV_USE_LZ4 || !LV_BIN_DECODER_RAM_LOAD",
            "#error \"the art is LZ4-compressed: LVGL needs LV_USE_LZ4 and LV_BIN_DECODER_RAM_LOAD (sdkconfig.defaults, tests/host/run.sh)\"",
            "#endif", ""]
    whole = logo_rows(old / "components/project_assets/generated_epaper_logos.cpp")
    emit(text, "logo_followup", whole, "the FolloUp wordmark, whole")
    emit(text, "logo_followup_half", halve(whole), "the FolloUp wordmark, halved")
    rows = []
    for i, (k, _, erase, restore, _) in CARDS.items():
        g = scaled(old / f"assets/images/slide{i}.png", k, erase, restore)
        dh = len(g)
        cut = [dh * s // STRIPS for s in range(STRIPS + 1)]
        names = []
        for s in range(STRIPS):
            name = f"welcome{i}_{'abcd'[s]}"
            emit(text, name, g[cut[s]:cut[s + 1]], f"Welcome card {i}'s illustration, strip {s + 1} of {STRIPS}, at {k}")
            names.append(f"&{name}")
        rows.append("    {" + ", ".join(names) + "},")
    text += ["// The six illustrations' strips, top to bottom: [card - 1][strip].", "extern const lv_image_dsc_t *const widgets_art_welcome[6][4];",
             "const lv_image_dsc_t *const widgets_art_welcome[6][4] = {"] + rows + ["};", "",
             "extern const lv_image_dsc_t *const widgets_art_logo_followup;", "const lv_image_dsc_t *const widgets_art_logo_followup = &logo_followup;",
             "extern const lv_image_dsc_t *const widgets_art_logo_followup_half;",
             "const lv_image_dsc_t *const widgets_art_logo_followup_half = &logo_followup_half;", ""]
    (Path(__file__).parent / "art.c").write_text("\n".join(text))


if __name__ == "__main__":
    main()
