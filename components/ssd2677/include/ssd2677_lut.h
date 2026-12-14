#pragma once

// The SSD2677's RAM waveform: the 535 bytes command 0x20 takes, built and read here with no hardware, so the host
// tests can prove the encoding before a byte reaches the glass (STICKY_EPAPER_WAVEFORMS §3.6). The driver does not
// send it yet.
//
// Layout: a 7-byte header, then six 88-byte tables — VCOM, the pixel codes 00, 01, 10 and 11, and a sixth all 0xFF in
// the stock tables — each eight 11-byte groups. A group is a repeat count, two level bytes (phases 0–3, then 4–7),
// and eight phase lengths in frames. A count is 6 bits, active-low, its value bits 0–5 on byte bits 4, 7, 6, 1, 0 and
// 3, byte bits 2 and 5 left set. A level byte, active-low: white drive on bits 5, 3 and 1 and black on bits 2, 0 and 6
// for its first three phases; bits 7 and 4 are the fourth phase's, never driven here.

#include <array>
#include <cstddef>
#include <cstdint>

namespace ssd2677::lut {

constexpr std::size_t kBytes = 535;
constexpr std::size_t kHeaderBytes = 7;
constexpr int kTables = 6;
constexpr int kGroups = 8;
constexpr std::size_t kGroupBytes = 11;
constexpr std::size_t kTableBytes = kGroups * kGroupBytes;
constexpr int kPhases = 8;
constexpr unsigned kMaxCount = 63;  // a count's 6 bits; a larger one is refused, never cut to its low bits
static_assert(kHeaderBytes + kTables * kTableBytes == kBytes);

// The tables, by the pixel code each serves: high bit the previous plane, low bit the target, 1 white.
enum Table : int { kVcom = 0, kBlackStays = 1, kToWhite = 2, kToBlack = 3, kWhiteStays = 4, kPowerMode = 5 };

using Waveform = std::array<uint8_t, kBytes>;

// The header as SolarOS and FreeInk send it; its fields are not understood, so it is copied as found. The sixth byte
// is 0x2C in the grey tables and SolarOS's pulse, 0x10 in FreeInk's black-and-white tables.
constexpr std::array<uint8_t, kHeaderBytes> kHeader = {0x00, 0x78, 0x78, 0x78, 0x78, 0x2C, 0x08};

constexpr int kCountBit[6] = {4, 7, 6, 1, 0, 3};

// `value` is 0–kMaxCount; WriteGroup refuses a group that holds more, so a drive is never silently cut short.
constexpr uint8_t EncodeCount(unsigned value)
{
    uint8_t byte = 0xFF;
    for (int i = 0; i < 6; ++i) {
        if (value & (1U << i)) {
            byte = static_cast<uint8_t>(byte & ~(1U << kCountBit[i]));
        }
    }
    return byte;
}

constexpr unsigned DecodeCount(uint8_t byte)
{
    unsigned value = 0;
    for (int i = 0; i < 6; ++i) {
        if (!(byte & (1U << kCountBit[i]))) {
            value |= 1U << i;
        }
    }
    return value;
}

// A count byte keeps bits 2 and 5 set; anything else is not a count this encoding writes.
constexpr bool IsCount(uint8_t byte) { return (byte & 0x24) == 0x24; }

enum class Drive : uint8_t { kNone, kWhite, kBlack };

constexpr int kWhiteBit[3] = {5, 3, 1};
constexpr int kBlackBit[3] = {2, 0, 6};

// One level byte: the drive of its first three phases; the fourth is never driven.
constexpr uint8_t EncodeLevels(Drive p0, Drive p1, Drive p2)
{
    const Drive phases[3] = {p0, p1, p2};
    uint8_t byte = 0xFF;
    for (int p = 0; p < 3; ++p) {
        if (phases[p] == Drive::kWhite) {
            byte = static_cast<uint8_t>(byte & ~(1U << kWhiteBit[p]));
        } else if (phases[p] == Drive::kBlack) {
            byte = static_cast<uint8_t>(byte & ~(1U << kBlackBit[p]));
        }
    }
    return byte;
}

// The drive of phase 0–2 in a level byte. Both bits clear is not a drive this encoding writes, and any other phase is
// not driven: kNone.
constexpr Drive DecodeLevel(uint8_t byte, int phase)
{
    if (phase < 0 || phase > 2) {
        return Drive::kNone;
    }
    const bool white = !(byte & (1U << kWhiteBit[phase]));
    const bool black = !(byte & (1U << kBlackBit[phase]));
    return white == black ? Drive::kNone : (white ? Drive::kWhite : Drive::kBlack);
}

constexpr bool IsGroup(int table, int group) { return table >= 0 && table < kTables && group >= 0 && group < kGroups; }

// The offset of a group's first byte; `table` and `group` are in range (IsGroup), which every caller here checks.
constexpr std::size_t GroupOffset(int table, int group)
{
    return kHeaderBytes + std::size_t(table) * kTableBytes + std::size_t(group) * kGroupBytes;
}

// A group's fields, its level bytes kept raw so that a stock table reads back byte for byte.
struct Group {
    unsigned repeat = 0;
    uint8_t levels[2] = {0xFF, 0xFF};
    unsigned frames[kPhases] = {};
};

// A group out of range reads as the empty group: no repeat, no drive.
constexpr Group ReadGroup(const Waveform &w, int table, int group)
{
    Group g;
    if (!IsGroup(table, group)) {
        return g;
    }
    const std::size_t o = GroupOffset(table, group);
    g.repeat = DecodeCount(w[o]);
    g.levels[0] = w[o + 1];
    g.levels[1] = w[o + 2];
    for (int p = 0; p < kPhases; ++p) {
        g.frames[p] = DecodeCount(w[o + 3 + p]);
    }
    return g;
}

// Writes a group; refuses, writing nothing, a group out of range or a count over kMaxCount, whose low bits alone would
// drive less than asked and could unbalance a there-and-back pair (STICKY_EPAPER_WAVEFORMS §2).
constexpr bool WriteGroup(Waveform &w, int table, int group, const Group &g)
{
    if (!IsGroup(table, group) || g.repeat > kMaxCount) {
        return false;
    }
    for (int p = 0; p < kPhases; ++p) {
        if (g.frames[p] > kMaxCount) {
            return false;
        }
    }
    const std::size_t o = GroupOffset(table, group);
    w[o] = EncodeCount(g.repeat);
    w[o + 1] = g.levels[0];
    w[o + 2] = g.levels[1];
    for (int p = 0; p < kPhases; ++p) {
        w[o + 3 + p] = EncodeCount(g.frames[p]);
    }
    return true;
}

// The drive of phase 0–7 of a group; phases 3 and 7 are never driven by this encoding.
constexpr Drive PhaseDrive(const Group &g, int phase)
{
    const int in_half = phase % 4;
    return in_half == 3 ? Drive::kNone : DecodeLevel(g.levels[phase / 4], in_half);
}

// The net drive a table gives a pixel, in frames: white counts +1 a frame, black −1, over every group's phases times
// its repeat. A there-and-back pair of tables nets zero when their drive is equal and opposite
// (STICKY_EPAPER_WAVEFORMS §2). A table out of range drives nothing.
constexpr long NetDrive(const Waveform &w, int table)
{
    long net = 0;
    if (table < 0 || table >= kTables) {
        return net;
    }
    for (int group = 0; group < kGroups; ++group) {
        const Group g = ReadGroup(w, table, group);
        long per_repeat = 0;
        for (int p = 0; p < kPhases; ++p) {
            const Drive d = PhaseDrive(g, p);
            per_repeat += d == Drive::kWhite ? long(g.frames[p]) : d == Drive::kBlack ? -long(g.frames[p]) : 0;
        }
        net += per_repeat * long(g.repeat);
    }
    return net;
}

// A short pulse, after SolarOS's on a Sticky V2.0 (STICKY_EPAPER_WAVEFORMS §3.6): the first group of every table,
// run `frames` times, of phases 6 and 7 one frame each — phase 6 drives, phase 7 never does. Codes 00 and 11 follow
// VCOM; 01 drives white and 10 black, or the reverse when `invert`. Every other group is disabled. `frames` is 1–32;
// outside it the waveform is left untouched and false returned.
constexpr bool BuildPulse(Waveform &w, unsigned frames, bool invert)
{
    if (frames < 1 || frames > 32) {
        return false;
    }
    for (auto &b : w) {
        b = 0xFF;
    }
    for (std::size_t i = 0; i < kHeaderBytes; ++i) {
        w[i] = kHeader[i];
    }
    for (int group = 0; group < kGroups; ++group) {
        w[GroupOffset(kVcom, group) + 1] = 0x7F;  // the VCOM table clears bit 7 of its first level byte in every group
    }
    const uint8_t white = EncodeLevels(Drive::kWhite, Drive::kWhite, Drive::kWhite);
    const uint8_t black = EncodeLevels(Drive::kBlack, Drive::kBlack, Drive::kBlack);
    for (int table = 0; table < kTables; ++table) {
        const std::size_t o = GroupOffset(table, 0);
        w[o] = EncodeCount(frames);
        if (table == kVcom || table == kBlackStays || table == kWhiteStays) {
            w[o + 1] = 0x7F;
        } else if (table == kToWhite || table == kToBlack) {
            const bool to_white = (table == kToWhite) != invert;
            w[o + 1] = w[o + 2] = to_white ? white : black;
        }
        w[o + 9] = w[o + 10] = EncodeCount(1);
    }
    return true;
}

}  // namespace ssd2677::lut
