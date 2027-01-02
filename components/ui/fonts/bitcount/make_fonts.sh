#!/usr/bin/env bash
# Compiles Bitcount Single at one bit a pixel for LVGL: the type scale's ladder at weights 600 and 700, and 400 at 26 and 30 px
# (TYPOGRAPHY §18). The three TTFs are the upright Regular, SemiBold and Bold instances of Bitcount Single's variable
# font from petrvanblokland/TYPETR-Bitcount (OFL.txt), Version 1.001 — wght 400, 600 and 700, ELXP 0, ELSH 0, slnt 0,
# CRSV 0 — cut with fontTools' instancer. Bitcount draws on a 100-unit cell, a tenth of the em, so a size that is a multiple of
# 10 px puts every cell on whole panel pixels; the smallest, 26 px, is the one size off the tens, its cells 2 and 3 px wide
# (DESIGN → Typography → Face). Run from anywhere: bash components/ui/fonts/bitcount/make_fonts.sh
#
# Tools: Node with lv_font_conv 1.5.3 (npx, offline once fetched), and Python with fontTools (`pip install fonttools`, tested with
# 4.64.0 — the library that cut the instances). `PYTHON=/path/to/python bash make_fonts.sh` picks one that has it.
# Before lv_font_conv, deepen_descenders.py writes copies of the three TTFs into patched/, with "p" and "q" one cell deeper than
# "g", "y" and "j" (TYPOGRAPHY §18); the three TTFs here are only read, and patched/ is removed on exit.
set -euo pipefail
cd "$(dirname "$0")"

PYTHON="${PYTHON:-python3}"
if ! "$PYTHON" -c "import fontTools" 2>/dev/null; then
    echo "make_fonts.sh: $PYTHON has no fontTools — pip install fonttools, or PYTHON=<a python that has it>" >&2
    exit 1
fi
trap 'rm -rf patched' EXIT
"$PYTHON" deepen_descenders.py patched

# The compiled glyph ranges are no DESIGN.md token, by the person's choice (2026-12-28): they live here. TEXT_RANGE is
# ASCII and ° · × – — ’ • …, at 26 to 80 px; FIGURE_RANGE the space, the hyphen, the figures and the colon, at 100 px
# and up. Bitcount has no arrows, so no string uses one. A character outside them draws LVGL's placeholder box
# (LV_USE_FONT_PLACEHOLDER, on by LVGL's default); what that looks like on the glass, and the first string that needs
# more (an accent, a currency), is not yet seen.
TEXT_SIZES=(26 30 40 50 60 70 80)   # ASCII and the marks below; Bitcount has no arrows
FIGURE_SIZES=(100 120 160)          # figures only: a time or a count
TEXT_RANGE="0x20-0x7E,0xB0,0xB7,0xD7,0x2013,0x2014,0x2019,0x2022,0x2026"
FIGURE_RANGE="0x20,0x2D,0x30-0x3A"   # space, the hyphen (the lock screen's "--" before a time is set), digits, colon

# The Chinese a font falls back to, at the sizes words are set in (../noto/make_fonts.py); none from 50 px up, where only
# figures are.
chinese() {  # weight size
    case "$1_$2" in
        *_26) echo noto_600_26 ;;
        400_30) echo noto_500_30 ;;
        600_30) echo noto_600_30 ;;
        700_30) echo noto_700_30 ;;
        *_40) echo noto_700_40 ;;
    esac
}

conv() {  # weight-name file size range
    local name="bitcount_$1_$3" noto
    noto="$(chinese "$1" "$3")"
    npx --offline -y lv_font_conv@1.5.3 --no-compress --no-prefilter --bpp 1 --size "$3" --font "$2" -r "$4" \
        --format lvgl --force-fast-kern-format ${noto:+--lv-fallback "$noto"} --lv-font-name "$name" -o "$name.c"
}

for weight in 600 700; do
    file=patched/BitcountSingle-SemiBold.ttf
    [[ $weight == 700 ]] && file=patched/BitcountSingle-Bold.ttf
    for size in "${TEXT_SIZES[@]}"; do conv "$weight" "$file" "$size" "$TEXT_RANGE"; done
    for size in "${FIGURE_SIZES[@]}"; do conv "$weight" "$file" "$size" "$FIGURE_RANGE"; done
done
# The regular weight, at the two sizes a role takes it: body at 30 px, and `caption-regular` at 26 (DESIGN → Typography → Scale and
# roles). No FolloUp screen sets `caption-regular` yet; line_floor_lvgl_test checks its line.
conv 400 patched/BitcountSingle-Regular.ttf 26 "$TEXT_RANGE"
conv 400 patched/BitcountSingle-Regular.ttf 30 "$TEXT_RANGE"
