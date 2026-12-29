#!/usr/bin/env python3
"""Regenerates marks.c: the 1-bit marks of the widgets component — a checkbox card's check and the status block's check, clock
and link-off from the agent deck's 128 x 128 art (widgets.h says what the deck is), the glyphs of the buttons, the
checkbox, the radio, the password field, the dropdown and the Wi-Fi network row from BYTE-90's icon PNGs, and, from the earlier
FolloUp firmware's icons (GPL-3.0, this repo's licence), the footer's five glyphs, the banner's and the greeting's, and the
status bar's set, and the follow-up row's and the Sticky's: the transcript, audio and pin glyphs, the previous and next chevrons, and the
checkbox mark's 16 x 12 check, Vibe check's bin and empty bulb, To-dos' empty mark, and Settings' SD card, and, from BYTE-90's art, the Wi-Fi network line's signal, padlock and check
(DESIGN → Components → Icons; FOLLOUP_UI_PORT §3, §8, §10, §15, §16).

    python3 make_marks.py <the agent deck's components/icons/source folder> <BYTE-90's assets/icons folder> <the earlier firmware's assets/icons folder>

The sources: the agent deck is the separate `claude-agent-deck-3` repository and BYTE-90 the separate `byte90-series3`
repository, neither held by this repo (widgets.h says what each is); the earlier firmware's folder is outside it too. So
a clone cannot run this script; marks.c is committed, and a change to a mark needs those folders. The toast's three
marks need none (item 10).

What it makes, in ink px:
  - The agent deck's four, box-averaged from its 128 x 128 art, thresholded at half: the choice card's check 26 x 18,
    and the status block's check, clock and link-off 57 x 41, 73 x 73 and 73 x 68. FolloUp has no icon set; these four
    are the widgets component's alone, each beside its word.
  - BYTE-90's ten on the 44 px box (BYTE90_GLYPHS): an arrow 31 x 30, a cross 30 x 30, play 21 x 26, pause 26 x 30, stop
    24 x 24, the speaker 36 x 32 and with a slash 38 x 38, a check 30 x 22, the microphone 28 x 37 and a refresh
    32 x 30. Every ink pixel but a few diagonal join pixels is in a 2 x 2 block, so no stroke is under
    `spacing.stroke.hairline`.
  - BYTE-90's others, each on a box of its own (BYTE90_ALONE, BYTE90_EYES, the signal): the signal in three strengths,
    42 x 32 each, cut on their shared ink box so they register over one another; the padlock 32 x 40 at the 44 px box,
    and its 23 x 28 variant at LOCK_SMALL for the network row's 32 px facts line, where it stands whole with 2 px above
    and below, `spacing.sm` from "Locked"'s box, 10 px ink to ink (tests/host/network_row_lvgl_test.cpp holds it on the
    frame); the facts line's check 30 x 22; the dropdown's chevron 18 x 34; and the two eyes, 34 x 30 on one box at EYE
    (tests/host/text_input_lvgl_test.cpp holds the fit: a larger box clips them, a smaller one is too small to read).
  - Close is cut from its ink box, not an art box, because a cut at an art box leaves a one-pixel tick at each arm end;
    the cut from the ink box is square on all four ends.

Packed as LVGL's LV_COLOR_FORMAT_A1 (one bit a pixel, the most significant bit first), so a mark draws solid on the glass whatever
its tint. Python's standard library only.

THE RULE every glyph is cut by — one stroke weight, 4 px, and no stroke under `spacing.stroke.hairline`, 2 px (DESIGN → Components →
Icons):

  1. A glyph's art box is `spacing.icon`, 44 px, and the footer's glyphs are drawn 1:1 from the earlier firmware's 44 px art. BYTE-90's
     128 px art is area-averaged to the same 44 px box; the status bar's star and Wi-Fi glyphs, to
     `spacing.status-glyph`, 32 px.
     The other art boxes are the network row's padlock, `LOCK_SMALL`, 31 px, so the padlock stands whole in the 32 px facts line; the follow-up
     row's and the Sticky's transcript, audio and pin glyphs, at `STATUS`, 32 px, so they stand whole on the 32 px header line; the
     password field's two eyes, `EYE`, 36 px (the person's D, 2026-12-22; not a token), so an eye stands whole in the field's 34 px button; and the
     empty pages' pin, `PIN_EMPTY`, 64 px (DESIGN → Exceptions → The empty-state pin), which Summary's empty view's star, Vibe check's
     empty panel's bulb and To-dos' empty page's task mark share.
  2. A pixel is ink where the art's alpha, averaged over the pixel's area, is at least 16 of 255 — the earlier firmware's own threshold
     (generate_epaper_assets_common.py), so an edge keeps its pixel. At that threshold a stroke the art draws 4 px keeps 4 (the old art's
     weight), and BYTE-90's lands on 4 to 5. Close and Refresh come out at 6, so they are cut at 112 of 255, about half coverage, which
     takes them back to 4.
  3. The glyph is trimmed to its ink. A group that must register over one another — the password field's two eyes, the three signal
     glyphs — is cut on one box, the union of the group's ink.
  4. The Wi-Fi glyphs are cut like the rest, never redrawn: the status bar's four from the earlier firmware's 44 px Wi-Fi art
     area-averaged to the 32 px box, and the network row's three signal glyphs from BYTE-90's art at 44 px, on one box.
  5. A fill — the star, the stop square, the play triangle, the pause bars, the dot of a Wi-Fi glyph — is a shape, not a stroke, and is
     not held to the weight.
  6. The agent deck's status marks keep the weight they have (about 8 px of an 85 px art box, the same 9 % of the box) and are box-averaged to half, as before.
  7. The Wi-Fi network line's three marks are cut at their own art box, `ROW_ART`, 28 px
     (wifi_marks_mock1, option A; DESIGN → Components → Icons), by the same rule. The
     signals share one box, 28 x 21, and the padlock is 20 x 26, trimmed, with ink at 16 of
     255, so the arcs run 4 px, the padlock's walls 3 to 4, and none is under the 2 px floor. The line's check is the
     one exception to the 16 of 255: BYTE-90's check, cropped to its ink and scaled to the
     signal's width, 28 x 20, at about half coverage (112 of 255), as Close and Refresh are.
  8. The Sticky's foot cuts three glyphs to one weight, about 4.9 px across
     (sticky_close_mock1, option C). The Previous and Next chevrons come from the
     earlier firmware's art at the art box
     `CHEVRON`, 38 px, at about half coverage (19 x 32). Close, `glyph_close`, comes from
     BYTE-90's close at its ink box scaled to `CLOSE`, 30 px, at about half (30 x 30). It is the
     one cross in the product: the foot's, the bench screen's and a text field's clear button
     draw it (the person, 2026-12-21: "Use new X everywhere"); the toast's error mark is the
     warning triangle of item 10 since 2026-12-25.
  9. The status bar's sleep mark, the earlier firmware's `sleep.png` (a leaf), is cut at its own art box `SLEEP`, 34 px
     (sleep_mock1, option B; not a token), by the same rule: 24 x 24 of ink, its walls 4 px.
 10. The toast's three marks are the person's own art, three PNGs kept in this folder's `source/` and cut BY NAME —
     `info.png`, `task_alt.png`, `warning.png` — each at the `TOAST` art box, 32 px (`spacing.xl`, the toast's mark slot), ink where the
     area-averaged alpha is at least `TOAST_COVER`, 16 of 255 (the kit's own threshold, the person's "Heavier cut", 2026-12-25), trimmed to its ink. Swapping the art is replacing those files
     and running the script again; nothing else changes. The cut, not the source, fixes each mark's size.
"""
import math
import re
import struct
import sys
import zlib
from pathlib import Path

ICON = 44    # spacing.icon: the art box of a glyph
STATUS = 32  # spacing.status-glyph: the status bar's art box
LOCK_SMALL = 31  # the network row's padlock's art box: it cuts 28 high, even like the words' ink, so 2 px stand above and below it in the 32 px line
SD_CARD = 40  # Settings' SD card glyph's art box: 26 x 34 of ink, as the approved mock cut it
PIN_EMPTY = 64  # the empty pages' pin's art box (Follow-ups and the Sticky): 42 x 56 of ink, its strokes about 6 px — an exception to the 4 px weight
ROW_ART = 28  # the network line's signal and padlock art box: 28 x 21 and 20 x 26 (wifi_marks_mock1, option A)
CHEVRON = 38  # the Sticky's chevrons' art box: 19 x 32 of ink at about half coverage (sticky_close_mock1, option C)
SLEEP = 34  # the status bar's sleep mark's art box (the person's B, 2026-12-23; not a token): 24 x 24 of ink, its walls the bar's 4 px. At STATUS, 32, it cuts 22 x 22 with 3 px walls
CLOSE = 30  # Close, the one cross: BYTE-90's cross scaled from its ink box to 30 x 30, the chevrons' weight
CHECK_CROP = (21, 33, 107, 95)  # the box of BYTE-90's 128 px check that holds its ink: the 24 px checkbox's check is this scaled to 16 x 12
EYE = 36     # the person's D (2026-12-22), not a token: the password field's eyes' art box, 34 x 30 of ink, so an eye stands whole in the field's 34 px button
TOAST = 32   # the toast's marks' art box: spacing.xl, the slot the toast gives its mark (the person's own art, 32 px)
TOAST_COVER = 16  # ink where the averaged alpha is at least 16 of 255, the kit's threshold: the person's "Heavier cut" of the weight-600 art (2026-12-25)
TOAST_SOURCE = Path(__file__).parent / "source"  # the toast marks' source art, kept in the repo: no folder to pass
COVER = 16   # the earlier firmware's threshold: ink where the averaged alpha is at least 16 of 255
HALF = 112   # about half coverage, for the two glyphs the old threshold leaves at 6 px

# The agent deck's marks, cut as they were: box-averaged to the size and thresholded at half. (C name, art file, size, what)
DECK_MARKS = [("check", "check", 38, "the checkbox card's check, about 25 px of ink"),
              ("status_check", "check", 85, "the status block's check (spacing.status-mark 85 px of art)"),
              ("status_clock", "clock", 85, "the status block's clock"),
              ("status_link_off", "link_off", 85, "the status block's link-off")]

# BYTE-90's glyphs at the 44 px art box, trimmed: (C name, art file, threshold, what)
BYTE90_GLYPHS = [("glyph_arrow_back", "arrow_back", COVER, "Back: an arrow pointing left"),
                 ("glyph_close", "close", HALF, "Close: a cross, 30 x 30 from its ink box (CLOSE)"),
                 ("glyph_play", "play", COVER, "Play"),
                 ("glyph_pause", "pause", COVER, "Pause"),
                 ("glyph_stop", "stop", COVER, "Stop"),
                 ("glyph_speaker_on", "speaker-on", COVER, "sound on: the speaker with waves"),
                 ("glyph_speaker_off", "speaker-off", COVER, "sound off: the speaker with a slash"),
                 ("glyph_check", "check", COVER, "Save, and a checkbox's check"),
                 ("glyph_mic", "mic-on", COVER, "Record: the microphone"),
                 ("glyph_refresh", "refresh", HALF, "Retry: the refresh arrow")]
# Cut like the rest but each on a box of its own, trimmed: (C name, art file, art box, what). The padlock is cut at the 44 px art box like every
# glyph (32 x 40, 4 px in its stroke), as the approved mock 6 cut it; the 32 px facts line of a network row is shorter than that, so its padlock
# is the same art through the same rule at the 31 px art box, LOCK_SMALL: 23 x 28, which stands whole in the line with 2 px above and below
# (DESIGN → Components → Icons; the approved network_row_lock_mock1.png).
BYTE90_ALONE = [("glyph_lock", "lock", ICON, "a secured network's padlock, on the facts line"),
                ("glyph_lock_small", "lock", LOCK_SMALL, "a secured network's padlock on the 32 px facts line, mock 6's padlock at the 31 px art box"),
                ("glyph_fact_check", "check", ICON, "the connected network's check on its facts line"),
                ("glyph_chevron", "select-chevron", ICON, "a dropdown's up-and-down chevron")]
# The password field's two eyes, one shared box so the face swaps with no shift, cut at their own art box EYE, 36 px (the person's D, not a token): the
# box is 34 x 30 of ink, so the eye stands whole in the field's 34 px button, touching its sides and 2 px clear above and below. At the 44 px art
# box it ran 42 x 37, wider than the button, and the button clipped it; at 24 px it was 24 x 21, too small. (C name, art file, what)
BYTE90_EYES = [("glyph_eye_on", "visible-on", "a password field's show: the open eye, the action while the text is hidden"),
               ("glyph_eye_off", "visible-off", "a password field's hide: the slashed eye, the action while the text shows")]

# The earlier firmware's art, 1:1 from its 44 px PNGs: (C name, PNG, what it is for)
OLD_GLYPHS = [("glyph_settings", "settings", "Settings: the cog, the footer's"),
              ("glyph_wifi_setup", "wifi_config", "Wi-Fi: the footer's, the signal with a gear"),
              ("glyph_time", "time", "Time: the clock, the footer's"),
              ("glyph_sticky", "sticky", "Sticky: the note, the footer's"),
              ("glyph_home", "home", "Home: the house, the footer's"),
              ("glyph_mic_slashed", "mic-off", "the mic indicator when recording cannot happen: the slashed microphone"),
              ("glyph_task_start", "task-start", "the first-capture banner's icon"),
              ("glyph_chevron_left", "chevron-left", "Previous: the Sticky's, a chevron pointing left"),
              ("glyph_chevron_right", "chevron-right", "Next: the Sticky's, a chevron pointing right"),
              ("glyph_delete", "delete", "Delete: Vibe check's foot, the bin")]
# The glyphs above that are not cut at the 44 px box and the 16 of 255 threshold: (art box, threshold).
OLD_CUTS = {"glyph_chevron_left": (CHEVRON, HALF), "glyph_chevron_right": (CHEVRON, HALF)}
# The earlier firmware's art for a follow-up, each cut like the rest on a box of its own: (C name, PNG, art box, what)
OLD_ROW_GLYPHS = [("glyph_transcript", "transcribe", STATUS, "a follow-up with a transcript, on the 32 px header line"),
                  ("glyph_audio", "audio", STATUS, "a follow-up with audio only, on the 32 px header line"),
                  ("glyph_pin", "pin", STATUS, "a follow-up's pin, on the 32 px header line"),
                  ("glyph_pin_empty", "pin", PIN_EMPTY, "the empty pages' pin at a 64 px art box"),
                  ("glyph_star_empty", "star", PIN_EMPTY, "Summary's empty view's star at a 64 px art box"),
                  ("glyph_idea_empty", "idea", PIN_EMPTY, "Vibe check's empty panel's bulb at a 64 px art box"),
                  ("glyph_task_empty", "task-start", PIN_EMPTY, "To-dos' empty page's mark at a 64 px art box")]
# The earlier firmware's SD card art, cut like Close and Refresh, whose art strokes run 6 px: at about half coverage, so Settings' storage status has the approved
# mock's 26 x 34 of ink in a 40 px art box (FOLLOUP_UI_PORT §15).
OLD_HALF_GLYPHS = [("glyph_sd_card", "sd_card", SD_CARD, "Settings' storage status: the SD card, at the 40 px art box")]

# The Wi-Fi screen's one-line network row: BYTE-90's signal and padlock, cut by the kit's rule at
# the 28 px art box ROW_ART. The signals share one box (the union of their ink, so the unlit
# bars register under the lit ones) and the padlock is trimmed. The check is BYTE-90's check,
# cropped to its ink and scaled to the signal's width at about half coverage
# (FOLLOUP_UI_PORT §16; wifi_marks_mock1, option A). (C name, art file, what)
ROW_SIGNALS = [("glyph_row_signal_weak", "wifi-1bar", "a network line's signal, weak: the dot"),
               ("glyph_row_signal_fair", "wifi-2bar", "a network line's signal, fair: the dot and one arc"),
               ("glyph_row_signal_strong", "wifi-3bar", "a network line's signal, strong; the unlit bars too")]
# The toast's three marks, cut by name from TOAST_SOURCE (item 10): (C name, source file, what)
TOAST_MARKS = [("glyph_toast_info", "info", "the toast's info mark: a wait, and an info outcome"),
               ("glyph_toast_done", "task_alt", "the toast's success mark"),
               ("glyph_toast_warning", "warning", "the toast's error mark: a warning")]
ROW_LOCK = ("glyph_row_lock", "lock", "a secured network line's padlock")
ROW_CHECK = ("glyph_row_check", "check", "the network line in use's check")


def read_alpha(path):
    data = Path(path).read_bytes()
    i, idat = 8, bytearray()
    while i < len(data):
        n = struct.unpack(">I", data[i:i + 4])[0]
        tag, body = data[i + 4:i + 8], data[i + 8:i + 8 + n]
        i += 12 + n
        if tag == b"IHDR":
            w, h, depth, kind = struct.unpack(">IIBB", body[:10])
            assert depth == 8 and kind == 6, "8-bit RGBA only"
        elif tag == b"IDAT":
            idat += body
    raw, stride, bpp = zlib.decompress(bytes(idat)), w * 4, 4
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
        rows.append(bytes(line[3::4]))
        prev = line
    return w, h, rows


def one_bit(path, size):
    """The deck's marks: box-averaged to size x size, thresholded at half, trimmed."""
    w, h, rows = read_alpha(path)
    out = []
    for j in range(size):
        y0, y1 = j * h / size, (j + 1) * h / size
        row = []
        for i in range(size):
            x0, x1 = i * w / size, (i + 1) * w / size
            s = n = 0
            for yy in range(int(y0), max(int(y0) + 1, int(y1 + 0.999))):
                for xx in range(int(x0), max(int(x0) + 1, int(x1 + 0.999))):
                    if yy < h and xx < w:
                        s += rows[yy][xx]
                        n += 1
            row.append(1 if n and s / n / 255 >= 0.5 else 0)
        out.append(row)
    return trim(out)


def cut(path, size, thr):
    """The art area-averaged to size x size (an exact area weighting), ink where the mean alpha is at least `thr` of 255; not trimmed."""
    w, h, _ = read_alpha(path)
    return cut_crop(path, (0, 0, w, h), size, size, thr)


def cut_crop(path, crop, width, height, thr):
    """The `crop` box of the art area-averaged to width x height (an exact area weighting), ink where the mean alpha
    is at least `thr` of 255; not trimmed."""
    w, h, a = read_alpha(path)
    x0c, y0c, x1c, y1c = crop
    cw, ch = x1c - x0c, y1c - y0c
    out = []
    for j in range(height):
        ya, yb = y0c + j * ch / height, y0c + (j + 1) * ch / height
        row = []
        for i in range(width):
            xa, xb = x0c + i * cw / width, x0c + (i + 1) * cw / width
            s = area = 0.0
            for yy in range(int(ya), min(h, int(math.ceil(yb)))):
                oy = min(yy + 1, yb) - max(yy, ya)
                if oy <= 0:
                    continue
                for xx in range(int(xa), min(w, int(math.ceil(xb)))):
                    ox = min(xx + 1, xb) - max(xx, xa)
                    if ox <= 0:
                        continue
                    s += a[yy][xx] * ox * oy
                    area += ox * oy
            row.append(1 if area and s / area >= thr else 0)
        out.append(row)
    return out


def one_bit_cut(path, crop, width, height):
    """The `crop` box of the art scaled to width x height by box average and thresholded at half, with no trim: the 24 px checkbox's check."""
    w, h, rows = read_alpha(path)
    x0c, y0c, x1c, y1c = crop
    cw, ch = x1c - x0c, y1c - y0c
    out = []
    for j in range(height):
        y0, y1 = y0c + j * ch / height, y0c + (j + 1) * ch / height
        row = []
        for i in range(width):
            x0, x1 = x0c + i * cw / width, x0c + (i + 1) * cw / width
            s = n = 0
            for yy in range(int(y0), max(int(y0) + 1, int(y1 + 0.999))):
                for xx in range(int(x0), max(int(x0) + 1, int(x1 + 0.999))):
                    if yy < h and xx < w:
                        s += rows[yy][xx]
                        n += 1
            row.append(1 if n and s / n / 255 >= 0.5 else 0)
        out.append(row)
    return out


def art_ink_box(path):
    """The box of the art's ink, in the art's own pixels: where the alpha is at least COVER of 255."""
    w, h, a = read_alpha(path)
    ys = [j for j in range(h) if any(v >= COVER for v in a[j])]
    xs = [i for i in range(w) if any(a[j][i] >= COVER for j in range(h))]
    return xs[0], ys[0], xs[-1] + 1, ys[-1] + 1


def ink_box(g):
    ys = [j for j, r in enumerate(g) if any(r)]
    xs = [i for i in range(len(g[0])) if any(r[i] for r in g)]
    return xs[0], ys[0], xs[-1] + 1, ys[-1] + 1


def crop(g, box):
    x0, y0, x1, y1 = box
    return [r[x0:x1] for r in g[y0:y1]]


def trim(g):
    return crop(g, ink_box(g))


def union_box(grids):
    boxes = [ink_box(g) for g in grids]
    return min(b[0] for b in boxes), min(b[1] for b in boxes), max(b[2] for b in boxes), max(b[3] for b in boxes)


# --- The earlier firmware's compiled star ---------------------------------------------------------------------------------------------


def old_compiled(folder, symbol):
    """The grid of `symbol`'s bitmap in the earlier firmware's generated_epaper_icons.cpp, beside its assets folder."""
    text = (folder.parent.parent / "components/project_assets/generated_epaper_icons.cpp").read_text()
    m = re.search(rf"const uint8_t {symbol}_data\[\] = \{{(.*?)\}};\s*const EmbeddedImageAsset {symbol} = \{{\s*{symbol}_data,\s*(\d+),\s*(\d+),\s*(\d+)",
                  text, re.S)
    data = [int(x, 16) for x in re.findall(r"0x[0-9A-Fa-f]{2}", m.group(1))]
    w, h, stride = int(m.group(2)), int(m.group(3)), int(m.group(4))
    return [[(data[r * stride + x // 8] >> (7 - x % 8)) & 1 for x in range(w)] for r in range(h)]


# --- The set ----------------------------------------------------------------------------------------------------------------------------


def all_marks(sources):
    """Every mark in the order marks.c holds them: (C name, grid, what)."""
    deck, byte90, old = sources["deck"], sources["byte90"], sources["old"]
    marks = [(name, one_bit(deck / (art + ".png"), size), what) for name, art, size, what in DECK_MARKS]
    for name, art, thr, what in BYTE90_GLYPHS:
        if name == "glyph_close":
            # The cross is cut from its ink box to a square, at about half coverage. A cut at an art box leaves a stray
            # one-pixel tick at each end of an arm, where a partly covered pixel passes the threshold; the cut from the
            # ink box is square on its four ends and symmetric, 30 x 30 at a run of 7.
            path = byte90 / (art + ".png")
            marks.append((name, cut_crop(path, art_ink_box(path), CLOSE, CLOSE, thr), what))
            continue
        marks.append((name, trim(cut(byte90 / (art + ".png"), ICON, thr)), what))
    # The three signal glyphs share one canvas so the unlit bars register under the lit ones.
    signals = [cut(byte90 / f"wifi-{n}bar.png", ICON, COVER) for n in (1, 2, 3)]
    box = union_box(signals)
    for (name, what), g in zip((("glyph_signal_weak", "a network's signal, weak: the dot"),
                                ("glyph_signal_fair", "a network's signal, fair: the dot and one arc"),
                                ("glyph_signal_strong", "a network's signal, strong: the dot and two arcs; also the unlit bars")), signals):
        marks.append((name, crop(g, box), what))
    for name, art, box_size, what in BYTE90_ALONE:
        marks.append((name, trim(cut(byte90 / (art + ".png"), box_size, COVER)), what))
    eyes = [cut(byte90 / (art + ".png"), EYE, COVER) for _, art, _ in BYTE90_EYES]
    box = union_box(eyes)
    for (name, _, what), g in zip(BYTE90_EYES, eyes):
        marks.append((name, crop(g, box), what))
    for name, png, what in OLD_GLYPHS:
        box_size, thr = OLD_CUTS.get(name, (ICON, COVER))
        marks.append((name, trim(cut(old / (png + ".png"), box_size, thr)), what))
    for name, png, box_size, what in OLD_ROW_GLYPHS:
        marks.append((name, trim(cut(old / (png + ".png"), box_size, COVER)), what))
    for name, png, box_size, what in OLD_HALF_GLYPHS:
        marks.append((name, trim(cut(old / (png + ".png"), box_size, HALF)), what))
    marks.append(("glyph_check_s16", one_bit_cut(byte90 / "check.png", CHECK_CROP, 16, 12), "the 24 px checkbox's check, 16 x 12: BYTE-90's check, box-averaged"))
    marks.append(("glyph_star", trim(old_compiled(old, "kStar")), "Gemini ready, the greeting's star: the earlier firmware's own 36 px pixels"))
    marks.append(("glyph_status_star", trim(cut(old / "star.png", STATUS, COVER)), "Gemini ready in the status bar"))
    # The six batteries, 1:1 from the 44 px art on the rows of one shared crop, so a level never shifts up or down; each is trimmed to its own
    # columns, so the status bar can place every one by its ink and keep the gap to its neighbours 12 px in every state.
    batteries = [cut(old / f"bat_{i}.png", ICON, COVER) for i in range(1, 7)]
    y0, y1 = union_box(batteries)[1], union_box(batteries)[3]
    for i, g in enumerate(batteries, start=1):
        x0, _, x1, _ = ink_box(g)
        marks.append((f"glyph_status_battery_{i}", crop(g, (x0, y0, x1, y1)),
                      "the status bar's battery, " + ("charging" if i == 6 else f"level {i} of 5") + " (rows of one shared crop)"))
    for name, png, what in (("glyph_status_wifi_off", "wifi_1", "Wi-Fi off"), ("glyph_status_wifi_on", "wifi_2", "Wi-Fi connected"),
                            ("glyph_status_wifi_lost", "wifi_3", "Wi-Fi not connected"), ("glyph_status_wifi_phone", "wifi_4", "Wi-Fi: phone setup")):
        marks.append((name, trim(cut(old / (png + ".png"), STATUS, COVER)), "the status bar's " + what))
    # The one-line network row's glyphs, last so the marks before them stay where they were.
    signals = [cut(byte90 / f"{art}.png", ROW_ART, COVER) for _, art, _ in ROW_SIGNALS]
    box = union_box(signals)
    for (name, _, what), g in zip(ROW_SIGNALS, signals):
        marks.append((name, crop(g, box), what))
    name, art, what = ROW_LOCK
    marks.append((name, trim(cut(byte90 / f"{art}.png", ROW_ART, COVER)), what))
    # The check is scaled to the signal's width, its height in the art's own ink proportion (86:62),
    # and cut at about half coverage.
    name, art, what = ROW_CHECK
    ink = art_ink_box(byte90 / f"{art}.png")
    width = box[2] - box[0]
    height = round(width * (ink[3] - ink[1]) / (ink[2] - ink[0]))
    marks.append((name, cut_crop(byte90 / f"{art}.png", ink, width, height, HALF), what))
    # The status bar's power mark, last so the marks before it stay where they were: the earlier firmware's power.png cut as the star is.
    marks.append(("glyph_status_power", trim(cut(old / "power.png", STATUS, COVER)), "the status bar's power mark: power-off's Ok was chosen"))
    # The status bar's sleep mark, after the power mark so the marks before it stay where they were: the earlier firmware's sleep.png, a leaf,
    # cut by the same rule at its own art box SLEEP, 34 px, so its walls keep the 4 px weight (sleep_mock1, option B).
    marks.append(("glyph_status_sleep", trim(cut(old / "sleep.png", SLEEP, COVER)), "the status bar's sleep mark: auto-sleep has put the panel to sleep"))
    # The toast's marks, last so the marks before them stay where they were: the person's own PNGs, cut by name from `source/`.
    for name, art, what in TOAST_MARKS:
        marks.append((name, trim(cut(TOAST_SOURCE / (art + ".png"), TOAST, TOAST_COVER)), what))
    return marks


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
    text.append(f"// {name}: {what}; {w} x {h}, {len(data)} bytes.")
    text.append(f"static const uint8_t {name}_map[] = {{")
    for i in range(0, len(data), 16):
        text.append("    " + ", ".join(f"0x{v:02X}" for v in data[i:i + 16]) + ",")
    text.append("};")
    text.append(f"extern const lv_image_dsc_t widgets_mark_{name};")
    text.append(f"const lv_image_dsc_t widgets_mark_{name} = {{")
    text.append(f"    .header = {{.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_A1, .flags = 0, .w = {w}, .h = {h},")
    text.append(f"               .stride = {stride}, .reserved_2 = 0}},")
    text.append(f"    .data_size = sizeof({name}_map),")
    text.append(f"    .data = {name}_map,")
    text.append("    .reserved = NULL,")
    text.append("    .reserved_2 = NULL,")
    text.append("};")
    text.append("")
    print(f"{name}: {w} x {h}")


def main():
    sources = {"deck": Path(sys.argv[1]), "byte90": Path(sys.argv[2]), "old": Path(sys.argv[3])}
    text = ["// Generated by make_marks.py from the agent deck's, BYTE-90's and the earlier FolloUp firmware's art — see that script. Do not edit by hand.",
            "// LV_COLOR_FORMAT_A1: one bit a pixel, most significant first, a mark's ink trimmed to its box.", "",
            '#include "lvgl.h"', ""]
    for name, g, what in all_marks(sources):
        emit(text, name, g, what)
    (Path(__file__).parent / "marks.c").write_text("\n".join(text))


if __name__ == "__main__":
    main()
