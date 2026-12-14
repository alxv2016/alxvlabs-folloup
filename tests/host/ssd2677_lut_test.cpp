// Host tests of the SSD2677's RAM waveform encoding (components/ssd2677/include/ssd2677_lut.h), run on the computer
// with no board: a stock table read back byte for byte, SolarOS's published bytes rebuilt, and the drive's balance
// counted (STICKY_EPAPER_WAVEFORMS §3.6). Nothing here reaches the glass.
// Build and run: bash tests/host/run.sh
//
// The stock table below is FreeInk's lut_picco_se0400_fast, copied from the Onyx Picco's firmware
// (github.com/Free-Ink/freeink-sdk at 9969055, libs/display/FreeInkDisplay/src/lut/Ssd2677Luts.h), given here as its
// bytes that are not 0xFF, under FreeInk's licence:
//
// MIT License
//
// Copyright (c) 2026 FreeInk
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#include <cstdio>
#include <utility>

#include "ssd2677_lut.h"

using namespace ssd2677::lut;

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const char *what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL: %s\n", what);
    }
}

constexpr std::pair<int, uint8_t> kPiccoFast[] = {
    {0, 0x00},   {1, 0x78},   {2, 0x78},   {3, 0x78},   {4, 0x78},   {5, 0x10},   {6, 0x08},   {7, 0xEF},
    {8, 0x7F},   {10, 0x3F},  {11, 0xEF},  {12, 0x3F},  {13, 0xEF},  {14, 0x3F},  {15, 0xBF},  {16, 0xEF},
    {17, 0xEF},  {19, 0x7F},  {30, 0x7F},  {41, 0x7F},  {52, 0x7F},  {63, 0x7F},  {74, 0x7F},  {85, 0x7F},
    {95, 0xEF},  {97, 0xBF},  {98, 0x3F},  {99, 0xEF},  {100, 0x3F}, {101, 0xEF}, {102, 0x3F}, {103, 0xBF},
    {104, 0xEF}, {105, 0xEF}, {183, 0xEF}, {184, 0xD5}, {185, 0xD5}, {186, 0x3F}, {187, 0xEF}, {188, 0x3F},
    {189, 0xEF}, {190, 0x3F}, {191, 0xBF}, {192, 0xEF}, {193, 0xEF}, {271, 0xEF}, {272, 0xBA}, {273, 0xBA},
    {274, 0x3F}, {275, 0xEF}, {276, 0x3F}, {277, 0xEF}, {278, 0x3F}, {279, 0xBF}, {280, 0xEF}, {281, 0xEF},
    {359, 0xEF}, {360, 0xF7}, {362, 0x3F}, {363, 0xEF}, {364, 0x3F}, {365, 0xEF}, {366, 0x3F}, {367, 0xBF},
    {368, 0xEF}, {369, 0xEF}, {447, 0xEF}, {450, 0x3F}, {451, 0xEF}, {452, 0x3F}, {453, 0xEF}, {454, 0x3F},
    {455, 0xBF}, {456, 0xEF}, {457, 0xEF},
};

constexpr Waveform PiccoFast()
{
    Waveform w{};
    for (auto &b : w) {
        b = 0xFF;
    }
    for (const auto &[at, value] : kPiccoFast) {
        w[at] = value;
    }
    return w;
}

// Every count value 0–63 encodes and decodes to itself, and keeps bits 2 and 5 set.
void TestCounts()
{
    bool round = true;
    bool marked = true;
    for (unsigned v = 0; v <= kMaxCount; ++v) {
        round = round && DecodeCount(EncodeCount(v)) == v;
        marked = marked && IsCount(EncodeCount(v));
    }
    Check(round, "every count 0-63 round-trips");
    Check(marked, "every count keeps bits 2 and 5 set");
    // SolarOS's calibrated bytes for 1, 2, 4, 8, 16 and 32 frames, measured against BUSY on a Sticky V2.0
    // (STICKY_EPAPER_WAVEFORMS §3.6).
    Check(EncodeCount(0) == 0xFF, "0 encodes as FF");
    Check(EncodeCount(1) == 0xEF, "1 encodes as EF");
    Check(EncodeCount(2) == 0x7F, "2 encodes as 7F");
    Check(EncodeCount(4) == 0xBF, "4 encodes as BF");
    Check(EncodeCount(8) == 0xFD, "8 encodes as FD");
    Check(EncodeCount(16) == 0xFE, "16 encodes as FE");
    Check(EncodeCount(32) == 0xF7, "32 encodes as F7");
}

// The level bytes the stock tables and SolarOS use: D5 all white, BA all black.
void TestLevels()
{
    Check(EncodeLevels(Drive::kWhite, Drive::kWhite, Drive::kWhite) == 0xD5, "white in three phases is D5");
    Check(EncodeLevels(Drive::kBlack, Drive::kBlack, Drive::kBlack) == 0xBA, "black in three phases is BA");
    Check(EncodeLevels(Drive::kNone, Drive::kNone, Drive::kNone) == 0xFF, "no drive is FF");
    Check(EncodeLevels(Drive::kNone, Drive::kWhite, Drive::kNone) == 0xF7, "white in phase 1 is F7");
    Check(EncodeLevels(Drive::kNone, Drive::kNone, Drive::kBlack) == 0xBF, "black in phase 2 is BF");
    bool round = true;
    constexpr Drive kAll[3] = {Drive::kNone, Drive::kWhite, Drive::kBlack};
    for (Drive a : kAll) {
        for (Drive b : kAll) {
            for (Drive c : kAll) {
                const uint8_t byte = EncodeLevels(a, b, c);
                round = round && DecodeLevel(byte, 0) == a && DecodeLevel(byte, 1) == b && DecodeLevel(byte, 2) == c;
            }
        }
    }
    Check(round, "every three-phase drive round-trips");
}

// The stock table read into groups and written back is the same 535 bytes.
void TestStockRoundTrip()
{
    const Waveform stock = PiccoFast();
    Waveform rebuilt{};
    for (size_t i = 0; i < kHeaderBytes; ++i) {
        rebuilt[i] = stock[i];
    }
    bool counts = true;
    for (int table = 0; table < kTables; ++table) {
        for (int group = 0; group < kGroups; ++group) {
            WriteGroup(rebuilt, table, group, ReadGroup(stock, table, group));
            const size_t o = GroupOffset(table, group);
            counts = counts && IsCount(stock[o]);
            for (int p = 0; p < kPhases; ++p) {
                counts = counts && IsCount(stock[o + 3 + p]);
            }
        }
    }
    Check(rebuilt == stock, "the Picco's fast table round-trips byte for byte");
    Check(counts, "every count byte of the stock table is a count");
}

// A count over 63, or a group out of range, is refused and writes nothing; reads out of range drive nothing.
void TestRefusals()
{
    const Waveform stock = PiccoFast();
    Waveform w = stock;
    Group g = ReadGroup(stock, kToWhite, 0);
    g.frames[0] = kMaxCount + 1;
    Check(!WriteGroup(w, kToWhite, 0, g) && w == stock, "a phase of 64 frames is refused, nothing written");
    g = ReadGroup(stock, kToWhite, 0);
    g.repeat = kMaxCount + 1;
    Check(!WriteGroup(w, kToWhite, 0, g) && w == stock, "a repeat of 64 is refused, nothing written");
    g = ReadGroup(stock, kToWhite, 0);
    g.frames[0] = kMaxCount;
    Check(WriteGroup(w, kToWhite, 0, g) && ReadGroup(w, kToWhite, 0).frames[0] == kMaxCount, "63 frames is written");
    w = stock;
    Check(!WriteGroup(w, kTables, 0, g) && !WriteGroup(w, 0, kGroups, g) && !WriteGroup(w, -1, 0, g) && w == stock,
          "a group out of range is refused, nothing written");
    Check(ReadGroup(stock, kTables, 0).repeat == 0 && NetDrive(stock, kTables) == 0 && NetDrive(stock, -1) == 0,
          "a table out of range reads empty");
    Check(DecodeLevel(0x00, 3) == Drive::kNone && DecodeLevel(0x00, -1) == Drive::kNone,
          "a phase out of 0-2 is not driven");
}

// The stock fast table is balanced: to-white and to-black drive 24 frames each, opposite; the two staying codes one.
void TestStockBalance()
{
    const Waveform stock = PiccoFast();
    Check(NetDrive(stock, kToWhite) == 24, "to-white drives 24 frames white");
    Check(NetDrive(stock, kToBlack) == -24, "to-black drives 24 frames black");
    Check(NetDrive(stock, kToWhite) + NetDrive(stock, kToBlack) == 0, "a there-and-back nets zero");
    Check(NetDrive(stock, kWhiteStays) == 1, "white-stays is nudged one frame white");
    Check(NetDrive(stock, kBlackStays) == -1, "black-stays is nudged one frame black");
    Check(NetDrive(stock, kPowerMode) == 0, "the sixth table drives nothing");
}

// The pulse SolarOS drives on a Sticky V2.0, rebuilt from its published bytes: the header, 7F for VCOM and the
// staying codes, D5 and BA for the moving ones, the repeat in byte 0 and EF in bytes 9 and 10.
void TestPulse()
{
    Waveform w{};
    Check(!BuildPulse(w, 0, false) && !BuildPulse(w, 33, false) && w == Waveform{},
          "a pulse of 0 or 33 frames is refused, the waveform left untouched");
    Check(BuildPulse(w, 4, false), "a pulse of 4 frames builds");
    bool header = true;
    for (size_t i = 0; i < kHeaderBytes; ++i) {
        header = header && w[i] == kHeader[i];
    }
    Check(header, "the header is SolarOS's");
    const size_t white = GroupOffset(kToWhite, 0);
    const size_t black = GroupOffset(kToBlack, 0);
    Check(w[white] == 0xBF && w[white + 1] == 0xD5 && w[white + 2] == 0xD5, "01 drives white, 4 repeats");
    Check(w[black] == 0xBF && w[black + 1] == 0xBA && w[black + 2] == 0xBA, "10 drives black, 4 repeats");
    Check(w[white + 9] == 0xEF && w[white + 10] == 0xEF && w[white + 3] == 0xFF,
          "phases 6 and 7 one frame, the rest 0");
    bool vcom = true;
    for (int group = 0; group < kGroups; ++group) {
        vcom = vcom && w[GroupOffset(kVcom, group) + 1] == 0x7F;
    }
    Check(vcom && w[GroupOffset(kBlackStays, 0) + 1] == 0x7F, "VCOM is 7F in every group, and 00 in its first");
    Check(w[GroupOffset(kToWhite, 1)] == 0xFF && w[GroupOffset(kToWhite, 1) + 1] == 0xFF, "group 1 is disabled");
    Check(NetDrive(w, kToWhite) == 4 && NetDrive(w, kToBlack) == -4, "the pulse drives 4 frames each way");
    Check(NetDrive(w, kBlackStays) == 0 && NetDrive(w, kWhiteStays) == 0, "the staying codes are not driven");
    Waveform inverted{};
    BuildPulse(inverted, 4, true);
    Check(inverted[white + 1] == 0xBA && inverted[black + 1] == 0xD5, "invert swaps the two drives");
}

constexpr bool kCompileTimeRoundTrip = [] {
    for (unsigned v = 0; v <= kMaxCount; ++v) {
        if (DecodeCount(EncodeCount(v)) != v) {
            return false;
        }
    }
    Waveform w{};
    return BuildPulse(w, 8, false) && NetDrive(w, kToWhite) == 8 && NetDrive(PiccoFast(), kToBlack) == -24;
}();
static_assert(kCompileTimeRoundTrip, "the encoding holds at compile time");

}  // namespace

int main()
{
    TestCounts();
    TestLevels();
    TestStockRoundTrip();
    TestStockBalance();
    TestRefusals();
    TestPulse();
    std::printf("ssd2677_lut: %d of %d checks pass\n", s_checks - s_failures, s_checks);
    return s_failures == 0 ? 0 : 1;
}
