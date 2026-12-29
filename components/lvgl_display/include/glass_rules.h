// The glass's rules that need no hardware: the codes a grey fill is drawn with, which pixel of the one-bit frame each
// draws white, and how long a full refresh waits after the last one. Pure and constexpr, so tests/host checks them on
// the computer with no board (tests/host/glass_rules_test.cpp). The dithers' patterns are told here; the counts and the
// wait are STICKY_EPAPER_WAVEFORMS §3.7's.

#pragma once

#include <cstdint>

namespace lvgl_display {

// A grey fill's code in LVGL's L8 frame: one step above the plain grey, so the one-bit frame draws it as a dither —
// a fixed black-and-white pattern locked to the glass's pixels — that every partial refresh keeps, while a grey text
// or line of the plain level still thresholds to solid black or white. A greyscale refresh reads both as the grey
// (DESIGN → Colors → The four levels). ui::Fill gives a fill its code; text and lines take ui::Level. An anti-aliased
// edge pixel thresholds too, unless its blend lands exactly on a code, when it draws as the dither — rare, and one
// reason words sit only on the light dither. Both patterns read as distinct greys, and alike, on a V1.0 and a V2.0
// (seen on the glass).
inline constexpr uint8_t kDitherDark = 0x56;   // #555555's fill: one pixel in four white
inline constexpr uint8_t kDitherLight = 0xAB;  // #AAAAAA's fill: three pixels in four white

// The three sparse dithers, lighter than the light dither: one black pixel in sixteen on a disabled control's face, one
// in eight on the white page under a disabled row's name (DESIGN → Components → States → Disabled), and one in eight
// staggered, the device's own chrome — the status bar's and the footer tiles' fill (DESIGN → Colors → Roles → chrome). They
// are no panel level — a greyscale refresh reads them, like any code, by its top two bits, as white. Their codes sit
// mid-range in that band, away from white and from the plain greys, so a rounded edge's blend rarely lands on one.
// The sixteenth is black at every fourth column on every fourth row, the eighth at every fourth column on every second
// row, and the staggered eighth on every other dot of the light dither's lattice. Each black pixel is one of the light
// dither's, so the keyline and the one-bit packing meet no new position. The one-bit font draws every stroke pixel as
// the text colour, so a glyph in a sparse dither keeps the pattern with no grey edge
// (tests/host/disabled_words_lvgl_test.cpp). Disabled words in both are legible on a V1.0 and a V2.0 (seen on the
// glass).
inline constexpr uint8_t kDitherSixteenth = 0xC1;       // one pixel in sixteen black: a disabled control's words on its face
inline constexpr uint8_t kDitherEighth = 0xC2;          // one pixel in eight black: a disabled row's name on the page
inline constexpr uint8_t kDitherEighthDiamond = 0xC3;   // one pixel in eight black, staggered: the chrome's fill

// The levels of the token header past the panel's four: the three sparse dithers, fills (and so text colours) only.
inline constexpr uint8_t kLevelSparseSixteenth = 4;
inline constexpr uint8_t kLevelSparseEighth = 5;
inline constexpr uint8_t kLevelSparseEighthDiamond = 6;

// The L8 code a fill of `level` (0 black … 3 white, then the three sparse dithers) is drawn with: levels 1 and 2 as their
// dithers.
constexpr uint8_t FillCode(uint8_t level)
{
    return level == 1                      ? kDitherDark
           : level == 2                    ? kDitherLight
           : level == kLevelSparseSixteenth ? kDitherSixteenth
           : level == kLevelSparseEighth    ? kDitherEighth
           : level == kLevelSparseEighthDiamond ? kDitherEighthDiamond
           : level > 3                     ? uint8_t{0xFF}
                                           : static_cast<uint8_t>(level * 0x55);
}

// Whether an L8 pixel draws white in the one-bit frame, given its column and row on the panel (the frame's own pixel,
// so a pattern never moves with what is drawn over it): a dither code by its pattern, anything else by a threshold at
// the middle. Every pattern's black pixels are among the light dither's, so words in a sparse dither are the face with
// most of its dots taken out.
constexpr bool OneBitWhite(uint8_t value, int column, int row)
{
    if (value == kDitherDark) {
        return (column & 1) == 1 && (row & 1) == 1;  // one in four
    }
    if (value == kDitherLight) {
        return !((column & 1) == 0 && (row & 1) == 0);  // three in four
    }
    if (value == kDitherEighth) {
        return !((column & 3) == 0 && (row & 1) == 0);  // seven in eight
    }
    if (value == kDitherSixteenth) {
        return !((column & 3) == 0 && (row & 3) == 0);  // fifteen in sixteen
    }
    if (value == kDitherEighthDiamond) {
        // Black where the column and row are both even and (column / 2 + row / 2) is even: every other dot of the light
        // dither's lattice, in a checker, so a staggered diamond with no horizontal ruling — seven in eight: the plain
        // eighth's lightness, #F0F0F0 in linear light, without its rows of dots.
        return !((column & 1) == 0 && (row & 1) == 0 && (((column >> 1) + (row >> 1)) & 1) == 0);
    }
    return value >= 128;
}

// Which partial refreshes count toward the limit that forces a full one (DESIGN → Motion;
// STICKY_EPAPER_WAVEFORMS §3.7): every one, or — while the keyboard is open — only the frames a typing press caused, so
// the ring moving between keys and rows draws partials that do not count — up to the ceiling below.
enum class PartialCounting : uint8_t { kEvery, kTypingOnly };

// How many partials a frame adds to the count: one — a new screen too, on either controller (STICKY_EPAPER_WAVEFORMS §3.4) —
// or none when only typing counts and the frame is not a typing press's.
constexpr uint32_t PartialsCounted(PartialCounting counting, bool typed)
{
    return counting == PartialCounting::kTypingOnly && !typed ? 0 : 1;
}

// Whether a frame that counts `counted` partials is drawn full, because they would take the count since the last full
// refresh past `limit`. A frame that counts none is never forced full.
constexpr bool PartialsOverLimit(uint32_t partials, uint32_t counted, uint32_t limit)
{
    return counted != 0 && partials + counted > limit;
}

// The ceiling on the partials that do not count: while only typing counts, a ring move's frame adds to a second
// count, and the frame that would take it past this many is drawn full, so the dither and the rings of a long walk never build up
// unseen. A page switch (Shift, 123, ABC, #+=) is not among them: it counts as one partial, like a typing press. The 60 is a start,
// to be tuned on the glass (STICKY_EPAPER_WAVEFORMS §3.7).
inline constexpr uint32_t kUncountedPartialLimit = 60;

// How long a full or grey refresh waits so two never run back to back: the rest of the last one's own time since it
// ended, or nothing when none has run (STICKY_EPAPER_WAVEFORMS §3.7).
constexpr uint32_t FlashWaitMs(bool flashed_before, int64_t since_ms, uint32_t flash_ms)
{
    if (!flashed_before || since_ms >= static_cast<int64_t>(flash_ms)) {
        return 0;
    }
    return since_ms <= 0 ? flash_ms : flash_ms - static_cast<uint32_t>(since_ms);
}

// A pixel's scans left in one 32-pixel word of the four budget bit-planes: bit p of the count is in planes[p].
constexpr int ScansLeft(const uint32_t (&planes)[4], int pixel)
{
    int left = 0;
    for (int p = 0; p < 4; ++p) {
        left |= ((planes[p] >> pixel) & 1u) ? (1 << p) : 0;
    }
    return left;
}

// A frame's start in one word (InkBoy's drive_counters_prepare): each changed pixel takes the full budget toward its new
// colour. Under a balanced preset a changed pixel with scans left — a reversal — takes the budget less those, the drive
// it already received, so it goes back no further than it came; one reversed before any scan takes none. Unchanged
// pixels keep theirs (STICKY_EPAPER_WAVEFORMS §3.3).
constexpr void StartBudgets(uint32_t (&planes)[4], uint32_t changed, uint8_t budget, bool balanced)
{
    const uint32_t pending = planes[0] | planes[1] | planes[2] | planes[3];
    uint32_t reversed = balanced ? changed & pending : 0;
    const uint32_t fresh = changed & ~reversed;
    while (reversed != 0) {
        int pixel = 0;
        while (((reversed >> pixel) & 1u) == 0) {
            ++pixel;
        }
        reversed &= reversed - 1;
        const int left = ScansLeft(planes, pixel);
        const int back = budget > left ? budget - left : 0;
        const uint32_t bit = 1u << pixel;
        for (int p = 0; p < 4; ++p) {
            planes[p] = ((back >> p) & 1) ? (planes[p] | bit) : (planes[p] & ~bit);
        }
    }
    for (int p = 0; p < 4; ++p) {
        planes[p] = (planes[p] & ~fresh) | (((budget >> p) & 1) ? fresh : 0);
    }
}

}  // namespace lvgl_display
