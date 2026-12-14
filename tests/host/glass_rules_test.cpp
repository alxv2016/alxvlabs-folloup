// Host tests of the glass's rules (components/lvgl_display/include/glass_rules.h): the dither patterns, the fill
// codes, the back-to-back wait and the scans' budgets, run on the computer with no board (STICKY_DESIGN_TOKENS §4,
// §5; STICKY_EPAPER_WAVEFORMS §3.3). A dither is
// checked over a whole 4 x 4 cell of the panel's pixels, the period of the sparsest pattern.
// Build and run: bash tests/host/run.sh

#include <cstdio>
#include <initializer_list>

#include "glass_rules.h"

using namespace lvgl_display;

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const char *what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what);
    }
}

// How many of a 4 x 4 cell's sixteen pixels draw white for one L8 value.
int WhiteInCell(uint8_t value)
{
    int white = 0;
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            white += OneBitWhite(value, column, row) ? 1 : 0;
        }
    }
    return white;
}

void TestDither()
{
    Check(WhiteInCell(kDitherDark) == 4, "the dark dither draws one pixel in four white");
    Check(OneBitWhite(kDitherDark, 1, 1), "the dark dither's white pixel is at odd column, odd row");
    Check(WhiteInCell(kDitherLight) == 12, "the light dither draws three pixels in four white");
    Check(!OneBitWhite(kDitherLight, 0, 0), "the light dither's black pixel is at even column, even row");
    Check(kDitherDark == 0x55 + 1 && kDitherLight == 0xAA + 1, "each dither code is one step above its plain grey");
}

// The three sparse dithers: a disabled control's words, one black pixel in eight on the page and in sixteen on a face, and the chrome's
// fill, one in eight staggered.
void TestSparseDither()
{
    Check(WhiteInCell(kDitherEighth) == 14, "the eighth dither draws seven pixels in eight white");
    Check(WhiteInCell(kDitherSixteenth) == 15, "the sixteenth dither draws fifteen pixels in sixteen white");
    Check(!OneBitWhite(kDitherEighth, 0, 0) && !OneBitWhite(kDitherEighth, 4, 2) && OneBitWhite(kDitherEighth, 2, 0) &&
              OneBitWhite(kDitherEighth, 0, 1),
          "the eighth dither's black pixel is at every fourth column, every second row");
    Check(!OneBitWhite(kDitherSixteenth, 0, 0) && !OneBitWhite(kDitherSixteenth, 4, 4) && OneBitWhite(kDitherSixteenth, 0, 2) &&
              OneBitWhite(kDitherSixteenth, 2, 0),
          "the sixteenth dither's black pixel is at every fourth column and row");
    // Every black pixel of a sparse pattern is one of the light dither's: words in it are the face with dots taken out, never
    // a dot where the face has none.
    bool subset = true;
    for (int row = 0; row < 8; ++row) {
        for (int column = 0; column < 8; ++column) {
            for (uint8_t sparse : {kDitherEighth, kDitherSixteenth, kDitherEighthDiamond}) {
                if (!OneBitWhite(sparse, column, row) && OneBitWhite(kDitherLight, column, row)) {
                    subset = false;
                }
            }
        }
    }
    Check(subset, "every sparse black pixel is also a light-dither black pixel");
    Check(WhiteInCell(kDitherSixteenth) > WhiteInCell(kDitherEighth) && WhiteInCell(kDitherEighth) > WhiteInCell(kDitherLight),
          "the patterns run lighter: dark, light, eighth, sixteenth");
    Check(kDitherEighth >= 0xC0 && kDitherSixteenth >= 0xC0 && kDitherEighthDiamond >= 0xC0,
          "a greyscale refresh reads each as white (top two bits 3)");
    Check(kDitherEighth != kDitherSixteenth && kDitherEighth != kDitherEighthDiamond && kDitherSixteenth != kDitherEighthDiamond &&
              kDitherEighthDiamond != 0xFF && kDitherEighth != 0xFF && kDitherSixteenth != 0xFF,
          "each code is its own, and none is white");
}

// The chrome's staggered eighth: one black pixel in eight, every other dot of the light dither's lattice in a checker, so no black pixel
// shares a row or a column with its neighbour at 2 px and the pattern has no ruling (the plain eighth is black along every second row).
void TestEighthDiamond()
{
    Check(WhiteInCell(kDitherEighthDiamond) == 14, "the staggered eighth draws seven pixels in eight white");
    Check(!OneBitWhite(kDitherEighthDiamond, 0, 0) && !OneBitWhite(kDitherEighthDiamond, 2, 2) && !OneBitWhite(kDitherEighthDiamond, 4, 0) &&
              OneBitWhite(kDitherEighthDiamond, 2, 0) && OneBitWhite(kDitherEighthDiamond, 0, 2) && OneBitWhite(kDitherEighthDiamond, 1, 1),
          "its black pixels are at even column and row with column / 2 + row / 2 even");
    // Staggered: a black pixel's next black on its row is 4 columns on, and the rows between the lattice's own rows are white or hold the
    // other half of the checker — never a dot directly above or below at 2 px.
    bool staggered = true;
    for (int row = 0; row < 8; ++row) {
        for (int column = 0; column < 8; ++column) {
            if (!OneBitWhite(kDitherEighthDiamond, column, row) && !OneBitWhite(kDitherEighthDiamond, column, row + 2)) {
                staggered = false;
            }
        }
    }
    Check(staggered, "no black pixel has another 2 px straight below it: the dots are staggered");
    Check(kDitherEighthDiamond != kDitherEighth, "the staggered eighth is its own code, not the plain eighth's");
    // The same average as the plain eighth over any 4 x 4 cell, in either arrangement of the checker.
    int offset_white = 0;
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            offset_white += OneBitWhite(kDitherEighthDiamond, column + 2, row) ? 1 : 0;
        }
    }
    Check(offset_white == 14, "a cell moved by 2 px holds the same seven in eight");
}

void TestThreshold()
{
    Check(WhiteInCell(0x00) == 0, "black draws black");
    Check(WhiteInCell(0x55) == 0, "plain dark grey, a text or line, thresholds to black");
    Check(WhiteInCell(0xAA) == 16, "plain light grey, a text or line, thresholds to white");
    Check(WhiteInCell(0xFF) == 16, "white draws white");
    Check(WhiteInCell(0xC0) == 16 && WhiteInCell(0xC4) == 16, "the codes beside the sparse ones threshold to white");
    Check(!OneBitWhite(127, 0, 0) && OneBitWhite(128, 0, 0), "the threshold sits at 128");
}

void TestFillCode()
{
    Check(FillCode(0) == 0x00, "a level 0 fill is black");
    Check(FillCode(1) == kDitherDark, "a level 1 fill is the dark dither");
    Check(FillCode(2) == kDitherLight, "a level 2 fill is the light dither");
    Check(FillCode(3) == 0xFF, "a level 3 fill is white");
    Check(FillCode(kLevelSparseSixteenth) == kDitherSixteenth, "level 4 is the sixteenth dither");
    Check(FillCode(kLevelSparseEighth) == kDitherEighth, "level 5 is the eighth dither");
    Check(FillCode(kLevelSparseEighthDiamond) == kDitherEighthDiamond, "level 6 is the staggered eighth dither");
    Check(FillCode(9) == 0xFF, "a level past the sparse three is white");
}

void TestFlashWait()
{
    Check(FlashWaitMs(false, 0, 1600) == 0, "nothing waits before the first full refresh");
    Check(FlashWaitMs(true, 0, 1600) == 1600, "a full asked for as the last ends waits its whole time");
    Check(FlashWaitMs(true, 400, 1000) == 600, "a full waits the rest of the last one's time");
    Check(FlashWaitMs(true, 1000, 1000) == 0, "a full asked for once the time has passed runs at once");
    Check(FlashWaitMs(true, 5000, 1000) == 0, "a full long after the last runs at once");
    Check(FlashWaitMs(true, -3, 1000) == 1000, "a clock read before the end never waits longer than the last took");
}

// A run of frames on the partial counter the way display.cpp's Send keeps it: `partials` since the last full refresh, each
// frame typed or not, `needed` 1 (a V2.0 frame) or 2 (a V1.0 page change). Returns how many were drawn full.
struct Counter {
    uint32_t partials = 0;
    uint32_t uncounted = 0;  // the ceiling's count: the frames that did not count
    uint32_t fulls = 0;
    PartialCounting counting = PartialCounting::kEvery;
    void Frame(bool typed, uint32_t needed = 1)
    {
        const uint32_t counted = PartialsCounted(counting, typed, needed);
        const uint32_t not_counted = needed - counted;
        if (PartialsOverLimit(partials, counted, 20) || PartialsOverLimit(uncounted, not_counted, kUncountedPartialLimit)) {
            ++fulls;
            partials = 0;
            uncounted = 0;
        } else {
            partials += counted;
            uncounted += not_counted;
        }
    }
};

void TestPartialCounting()
{
    Check(PartialsCounted(PartialCounting::kEvery, false, 1) == 1 && PartialsCounted(PartialCounting::kEvery, true, 2) == 2,
          "every frame counts what it needed by default, typed or not");
    Check(PartialsCounted(PartialCounting::kTypingOnly, true, 1) == 1 && PartialsCounted(PartialCounting::kTypingOnly, true, 2) == 2,
          "a typing press's frame counts all it needed while only typing counts");
    Check(PartialsCounted(PartialCounting::kTypingOnly, false, 1) == 0 && PartialsCounted(PartialCounting::kTypingOnly, false, 2) == 0,
          "a ring move or a page switch counts nothing while only typing counts");
    Check(!PartialsOverLimit(19, 1, 20) && !PartialsOverLimit(20, 0, 20), "the 20th counts, and a frame counting none is never full");
    Check(PartialsOverLimit(20, 1, 20) && PartialsOverLimit(19, 2, 20) && !PartialsOverLimit(18, 2, 20),
          "the 21st partial is drawn full, and a V1.0 page change that would pass the limit with its two");

    Counter every;  // the rule as it stood: 20 partials, then the next is full
    for (int i = 0; i < 21; ++i) {
        every.Frame(false);
    }
    Check(every.fulls == 1 && every.partials == 0, "with every frame counting, the 21st frame is the first full");

    Counter typing;
    typing.counting = PartialCounting::kTypingOnly;
    for (int i = 0; i < static_cast<int>(kUncountedPartialLimit); ++i) {
        typing.Frame(false);  // sixty ring moves, rows entered and left
    }
    Check(typing.fulls == 0 && typing.partials == 0, "ring moves in the keyboard do not count toward the twenty, nor force a full up to the ceiling");
    typing.Frame(false);
    Check(typing.fulls == 1 && typing.uncounted == 0, "the 61st uncounted partial is drawn full, and the full resets both counts");
    for (int i = 0; i < static_cast<int>(kUncountedPartialLimit); ++i) {
        typing.Frame(false);
    }
    typing.Frame(true);
    Check(typing.fulls == 1 && typing.partials == 1 && typing.uncounted == 60, "a typing press counts as one and adds nothing to the ceiling");
    typing = Counter{};  // fresh for the walk below
    typing.counting = PartialCounting::kTypingOnly;
    for (int i = 0; i < 20; ++i) {
        typing.Frame(true);
        typing.Frame(false);  // each typed character is followed by a ring move
    }
    Check(typing.fulls == 0 && typing.partials == 20, "twenty typed characters, with their ring moves, are the twenty");
    typing.Frame(false);
    Check(typing.fulls == 0, "a ring move after the twentieth character is still a partial");
    typing.Frame(true);
    Check(typing.fulls == 1 && typing.partials == 0, "the 21st typed character is drawn full");

    Counter pages;  // a page switch (Shift, 123, ABC, #+=) counts as one partial, a typing press's: the 21st is drawn full
    pages.counting = PartialCounting::kTypingOnly;
    for (int i = 0; i < 20; ++i) {
        pages.Frame(true);  // the keyboard says NoteTyping for it; a switch redraws on the same screen, so needs one
    }
    Check(pages.fulls == 0 && pages.partials == 20, "twenty page switches count twenty, and no ceiling count");
    pages.Frame(true);
    Check(pages.fulls == 1 && pages.partials == 0, "the 21st page switch is drawn full");
}

// The pressed look's frame is a partial like any other and counts toward the twenty (DESIGN → Motion; STICKY_DESIGN_TOKENS §5): a tap that
// acts is the pressed frame and then the result — two partials on a V2.0 and three on a V1.0, whose change of screen is two — so a full
// refresh comes after ten such taps on a V2.0 and six on a V1.0, where it was twenty and ten. With the keyboard open the router notes the
// pressed frame as one that counts (lvgl_display::NoteTyping), so it counts there too.
void TestPressedFrameCounts()
{
    Counter v2;
    for (int tap = 0; tap < 10; ++tap) {
        v2.Frame(false);  // the pressed frame
        v2.Frame(false);  // the result: one partial on a V2.0
    }
    Check(v2.fulls == 0 && v2.partials == 20, "ten taps that act are twenty partials on a V2.0: the pressed frame counts");
    v2.Frame(false);
    Check(v2.fulls == 1 && v2.partials == 0, "the eleventh tap's pressed frame is the one drawn full");

    Counter v1;
    for (int tap = 0; tap < 6; ++tap) {
        v1.Frame(false);     // the pressed frame
        v1.Frame(false, 2);  // the result: a change of screen is two partials on a V1.0
    }
    Check(v1.fulls == 0 && v1.partials == 18, "six taps that act are eighteen partials on a V1.0");
    v1.Frame(false);
    v1.Frame(false, 2);
    Check(v1.fulls == 1 && v1.partials == 0, "the seventh tap's change of screen would pass the twenty, so it is drawn full");

    Counter keyboard;
    keyboard.counting = PartialCounting::kTypingOnly;
    keyboard.Frame(true);   // a pressed look on the keyboard's Cancel: the router notes it
    keyboard.Frame(false);  // its result, like any ring move, counts none
    Check(keyboard.partials == 1 && keyboard.uncounted == 1, "with the keyboard open the noted pressed frame counts one, its result none");

    Counter cancelled;
    cancelled.Frame(false);  // slid off: the pressed frame,
    cancelled.Frame(false);  // and the frame that undraws it
    Check(cancelled.partials == 2, "a cancelled press is two partials and acts on nothing");
}

static_assert(PartialsCounted(PartialCounting::kTypingOnly, false, 2) == 0 && !PartialsOverLimit(20, 0, 20),
              "the counting rules are constexpr");
static_assert(kUncountedPartialLimit == 60 && PartialsOverLimit(60, 1, kUncountedPartialLimit) && !PartialsOverLimit(59, 1, kUncountedPartialLimit),
              "the ceiling is 60 uncounted partials");
static_assert(OneBitWhite(kDitherDark, 1, 1) && !OneBitWhite(kDitherDark, 0, 0), "the rules are constexpr");

// The four budget planes of one word with `pixel`'s count set to `left`.
void SetLeft(uint32_t (&planes)[4], int pixel, int left)
{
    for (int p = 0; p < 4; ++p) {
        planes[p] = ((left >> p) & 1) ? (planes[p] | (1u << pixel)) : (planes[p] & ~(1u << pixel));
    }
}

void TestStartBudgets()
{
    // A fresh change takes the full budget on either preset.
    uint32_t a[4] = {};
    StartBudgets(a, 1u << 3, 12, true);
    Check(ScansLeft(a, 3) == 12, "a fresh change takes the full budget of 12");
    Check(ScansLeft(a, 4) == 0, "an unchanged pixel stays at 0");

    // A reversal with 5 scans left: the plain preset starts again at 12, the balanced one gives back the 7 received.
    uint32_t plain[4] = {};
    SetLeft(plain, 9, 5);
    StartBudgets(plain, 1u << 9, 12, false);
    Check(ScansLeft(plain, 9) == 12, "unbalanced: a reversal starts a fresh budget");
    uint32_t bal[4] = {};
    SetLeft(bal, 9, 5);
    StartBudgets(bal, 1u << 9, 12, true);
    Check(ScansLeft(bal, 9) == 7, "balanced: a reversal with 5 left takes 12 - 5 = 7");

    // Reversed before any scan ran: it received nothing, and takes nothing back.
    uint32_t none[4] = {};
    SetLeft(none, 0, 12);
    StartBudgets(none, 1u, 12, true);
    Check(ScansLeft(none, 0) == 0, "balanced: a reversal with the whole budget left takes 0");

    // One word with a fresh change, two reversals and a pending pixel that did not change.
    uint32_t mix[4] = {};
    SetLeft(mix, 1, 3);    // reverses: 9 back
    SetLeft(mix, 31, 11);  // reverses: 1 back
    SetLeft(mix, 20, 6);   // pending, unchanged: keeps 6
    StartBudgets(mix, (1u << 1) | (1u << 31) | (1u << 15), 12, true);
    Check(ScansLeft(mix, 1) == 9 && ScansLeft(mix, 31) == 1, "balanced: each reversal in a word takes its own drive back");
    Check(ScansLeft(mix, 15) == 12, "balanced: a fresh change beside reversals takes the full budget");
    Check(ScansLeft(mix, 20) == 6, "an unchanged pending pixel keeps its scans left");
}

static_assert([] {
    uint32_t p[4] = {0, 0, 1u, 0};  // pixel 0 has 4 left
    StartBudgets(p, 1u, 12, true);
    return ScansLeft(p, 0) == 8;
}(), "StartBudgets is constexpr");

}  // namespace

int main()
{
    TestDither();
    TestSparseDither();
    TestEighthDiamond();
    TestThreshold();
    TestFillCode();
    TestFlashWait();
    TestPartialCounting();
    TestPressedFrameCounts();
    TestStartBudgets();
    std::printf("glass_rules: %d of %d checks pass\n", s_checks - s_failures, s_checks);
    return s_failures == 0 ? 0 : 1;
}
