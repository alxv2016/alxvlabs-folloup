#!/usr/bin/env python3
"""The WCAG 2 contrast ratio of colour pairs on the reTerminal Sticky's e-paper glass, against the floors in the
accessibility skill: 4.5:1 for text, 3:1 for non-text (control edges, the focus ring, glyphs that carry meaning) and
for large text (ACCESSIBILITY §2).

    python3 .agents/skills/accessibility/scripts/contrast.py "#000000" "#ffffff"                     # text on the glass
    python3 .agents/skills/accessibility/scripts/contrast.py --refresh partial "#555555" "#ffffff"   # as a partial paints it
    python3 .agents/skills/accessibility/scripts/contrast.py --refresh full "#555555" "#ffffff"      # as a greyscale full refresh paints it
    python3 .agents/skills/accessibility/scripts/contrast.py "#000000" dither-light                  # black words on the band
    python3 .agents/skills/accessibility/scripts/contrast.py --min 3 "#000000" "#ffffff"             # non-text
    python3 .agents/skills/accessibility/scripts/contrast.py fg1 bg1 fg2 bg2 …                       # several pairs
    python3 .agents/skills/accessibility/scripts/contrast.py --test

Colours are hex — #rgb, #rrggbb, or #rrggbbaa over the background (alpha is composited onto it first, as LVGL blends
it) — or a dither by name. Measure against what the glass paints under the words, not the token's name:

- **A solid colour is painted by the refresh that draws it** (STICKY_DESIGN_TOKENS §2.1). LVGL draws an 8-bit grey
  (L8); `--refresh full` keeps its top two bits, the panel's four levels `#000000`, `#555555`, `#AAAAAA` and `#FFFFFF`
  (`PackGray`); `--refresh partial` keeps one bit, a level under 2 black and 2 or more white (`PackMono`). Without
  `--refresh` the colour is measured as given.
- **A dither is its pattern's average in linear light, on every refresh** — locked to the glass's pixels, it is never
  thresholded (STICKY_DESIGN_TOKENS §2.2, §4): `dither-dark` (one white pixel in four, `scale.primary.1`'s fill),
  `dither-light` (three in four, `band`), `eighth` (seven in eight), `eighth-diamond` (seven in eight, staggered:
  `chrome`) and `sixteenth` (fifteen in sixteen). A translucent colour over a dither is refused: LVGL blends it into
  each black and white pixel, which only the glass shows.

The ratios are the levels', an upper bound on the glass's own paper white and black. Exit 0 when every pair meets the
floor, 1 when one does not, 2 on bad input.
"""

from __future__ import annotations

import sys

# A dither's share of white pixels — its luminance, since a white pixel is 1 and a black one 0 in linear light.
DITHERS = {"dither-dark": 0.25, "dither-light": 0.75, "eighth": 0.875, "eighth-diamond": 0.875, "sixteenth": 0.9375}
REFRESHES = ("full", "partial")


def from_linear(c: float) -> float:
    """The sRGB value whose linear light is `c` — the inverse of luminance's channel curve."""
    return c * 12.92 if c <= 0.0031308 else 1.055 * c ** (1 / 2.4) - 0.055


def is_dither(colour: str) -> bool:
    return colour.strip().lower() in DITHERS


def parse(hex_colour: str) -> tuple[float, float, float, float]:
    name = hex_colour.strip().lower()
    if name in DITHERS:
        v = from_linear(DITHERS[name])
        return v, v, v, 1.0
    h = name.lstrip("#")
    if len(h) in (3, 4):
        h = "".join(c * 2 for c in h)
    if len(h) not in (6, 8) or any(c not in "0123456789abcdef" for c in h):
        raise ValueError(f"not a hex colour or a dither ({', '.join(DITHERS)}): {hex_colour!r}")
    r, g, b = (int(h[i:i + 2], 16) / 255 for i in (0, 2, 4))
    a = int(h[6:8], 16) / 255 if len(h) == 8 else 1.0
    return r, g, b, a


def over(fg: tuple[float, ...], bg: tuple[float, ...]) -> tuple[float, float, float]:
    """The foreground composited over an opaque background."""
    a = fg[3]
    return tuple(fg[i] * a + bg[i] * (1 - a) for i in range(3))


def painted(rgb: tuple[float, ...], refresh: str | None) -> tuple[float, float, float]:
    """A solid colour as the refresh paints it: LVGL's 8-bit grey, then the panel's two bits (full) or one (partial)."""
    if refresh is None:
        return rgb[0], rgb[1], rgb[2]
    r, g, b = (int(round(c * 255)) for c in rgb[:3])
    l8 = (r * 77 + g * 151 + b * 28) >> 8  # LVGL's lv_color_luminance
    level = l8 >> 6 if refresh == "full" else (0 if l8 < 128 else 3)
    v = level * 0x55 / 255
    return v, v, v


def luminance(rgb: tuple[float, float, float]) -> float:
    def lin(c: float) -> float:
        return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4
    r, g, b = (lin(c) for c in rgb)
    return 0.2126 * r + 0.7152 * g + 0.0722 * b


def ratio(fg_hex: str, bg_hex: str, refresh: str | None = None) -> float:
    if refresh not in (None, *REFRESHES):
        raise ValueError(f"--refresh is full or partial: {refresh!r}")
    bg = parse(bg_hex)
    if bg[3] < 1:
        raise ValueError(f"the background must be opaque — composite it over what is behind it first: {bg_hex!r}")
    fg = parse(fg_hex)
    if fg[3] < 1 and is_dither(bg_hex):
        raise ValueError(f"a translucent colour over a dither blends into each pixel — judge it on the glass: {fg_hex!r}")
    bg_shown = bg[:3] if is_dither(bg_hex) else painted(bg, refresh)
    shown = fg[:3] if is_dither(fg_hex) else painted(over(fg, bg), refresh)
    l1, l2 = sorted((luminance(shown), luminance(bg_shown)), reverse=True)
    return (l1 + 0.05) / (l2 + 0.05)


def self_test() -> int:
    cases = [("#000000", "#ffffff", None, 21.0), ("#ffffff", "#ffffff", None, 1.0), ("#777777", "#ffffff", None, 4.48),
             ("#767676", "#ffffff", None, 4.54), ("#000", "#fff", None, 21.0), ("#00000080", "#ffffff", None, 4.0),
             # Each refresh (STICKY_DESIGN_TOKENS §2.2): dark grey is 7.46 on a greyscale frame and black on a partial;
             # on black it is 2.82, then nothing.
             ("#555555", "#ffffff", "full", 7.46), ("#555555", "#ffffff", "partial", 21.0),
             ("#555555", "#000000", "full", 2.82), ("#555555", "#000000", "partial", 1.0),
             # A grey between levels takes the level its top two bits name, and a partial thresholds it at half.
             ("#777777", "#ffffff", "full", 7.46), ("#777777", "#ffffff", "partial", 21.0),
             ("#808080", "#ffffff", "partial", 1.0), ("#808080", "#ffffff", "full", 2.32),
             # Half-black text over white blends to L8 127: level 1 on a greyscale frame, black on a partial.
             ("#00000080", "#ffffff", "full", 7.46), ("#00000080", "#ffffff", "partial", 21.0),
             # The dithers, by their white share: black words on the band 16; white on the dark dither 3.5; a disabled
             # control's words 1.23 on its face and 1.14 on the white; black on the chrome 18.5.
             ("#000000", "dither-light", None, 16.0), ("#ffffff", "dither-dark", None, 3.5),
             ("sixteenth", "dither-light", None, 1.23), ("eighth", "#ffffff", None, 1.14),
             ("#000000", "eighth-diamond", None, 18.5), ("#000000", "dither-light", "partial", 16.0),
             ("#000000", "#F0F0F0", None, 18.43)]
    bad = 0
    for fg, bg, refresh, want in cases:
        got = round(ratio(fg, bg, refresh), 2)
        if abs(got - want) > 0.01:
            bad += 1
            print(f"FAIL  {fg} on {bg}{f' ({refresh})' if refresh else ''}: want {want}, got {got}")
    refused = [("#00000080", "dither-light", None), ("#000000", "#ffffff80", None), ("#000000", "#ffffff", "grey"),
               ("ink", "#ffffff", None)]
    for fg, bg, refresh in refused:
        try:
            ratio(fg, bg, refresh)
        except ValueError:
            continue
        bad += 1
        print(f"FAIL  {fg} on {bg}{f' ({refresh})' if refresh else ''}: want refused")
    total = len(cases) + len(refused)
    print(f"contrast self-test: {total - bad}/{total} cases pass")
    return 1 if bad else 0


def main(argv: list[str]) -> int:
    if "--test" in argv:
        return self_test()
    floor, refresh = 4.5, None
    for flag in ("--min", "--refresh"):
        if flag in argv:
            i = argv.index(flag)
            if i + 1 >= len(argv):
                print(f"contrast: {flag} needs a value", file=sys.stderr)
                return 2
            value = argv[i + 1]
            argv = argv[:i] + argv[i + 2:]
            if flag == "--min":
                floor = float(value)
            elif value in REFRESHES:
                refresh = value
            else:
                print(f"contrast: --refresh is full or partial: {value!r}", file=sys.stderr)
                return 2
    if not argv or len(argv) % 2:
        print(__doc__, file=sys.stderr)
        return 2
    failed = 0
    try:
        for fg, bg in zip(argv[::2], argv[1::2]):
            r = ratio(fg, bg, refresh)
            ok = r >= floor
            failed += not ok
            print(f"{'PASS' if ok else 'FAIL'}  {fg} on {bg}{f' on a {refresh} refresh' if refresh else ''}: "
                  f"{r:.2f}:1 (floor {floor:g}:1)")
    except ValueError as e:
        print(f"contrast: {e}", file=sys.stderr)
        return 2
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
