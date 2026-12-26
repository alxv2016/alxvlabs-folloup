#!/usr/bin/env python3
"""Deepens Bitcount Single's "p" and "q" by one cell, into copies of the three TTFs. Run by make_fonts.sh before lv_font_conv.

    deepen_descenders.py <out-dir>

Bitcount draws each letter as a composite of `px` cell glyphs on a 100-unit grid. Its "p" is a stem at x 0 from y -100 up to
400 and its "q" a stem at x 400 from y -100 up to 400, so each has one cell below the baseline, the same depth as "g", "y"
and "j", and that stub reads short on a thin "p". This adds one more `px` below each stem, at (0, -200) for "p" and
(400, -200) for "q", so they go one cell deeper than "g", "y" and "j": 3 px at 26 and 30 px (STICKY_DESIGN_TOKENS §3,
the person's yes of 2026-12-25). Nothing else in a glyph changes, so the grid stays whole. The source TTFs next to this file are
only read; the patched copies go to <out-dir>, under the same file names.

Needs fontTools (`pip install fonttools`), the library that cut the instances from the variable font. Tested with 4.64.0.
"""

import os
import sys

from fontTools.ttLib import TTFont
from fontTools.ttLib.tables._g_l_y_f import GlyphComponent

HERE = os.path.dirname(os.path.abspath(__file__))
FILES = ("BitcountSingle-Regular.ttf", "BitcountSingle-SemiBold.ttf", "BitcountSingle-Bold.ttf")
CELL = 100  # the grid, a tenth of the 1000-unit em
# letter -> x of its stem's column; the new cell goes one cell under the stem's lowest, at y -2 cells
STEMS = {"p": 0, "q": 4 * CELL}
FLAG_ROUND_XY_TO_GRID = 0x0004  # the flag every `px` after the first carries in the source glyphs


def deepen(font):
    glyf = font["glyf"]
    cmap = font.getBestCmap()
    for letter, x in STEMS.items():
        glyph = glyf[cmap[ord(letter)]]
        assert glyph.isComposite(), letter + " is not a composite of cells"
        lowest = min(c.y for c in glyph.components)
        assert lowest == -CELL, "%s: lowest cell at %d, expected %d" % (letter, lowest, -CELL)
        cell = GlyphComponent()
        cell.glyphName = "px"
        cell.x = x
        cell.y = -2 * CELL
        cell.flags = FLAG_ROUND_XY_TO_GRID
        glyph.components.append(cell)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    for name in FILES:
        font = TTFont(os.path.join(HERE, name))
        deepen(font)
        font.save(os.path.join(out, name))


if __name__ == "__main__":
    main()
