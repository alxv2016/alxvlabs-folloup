// The microphone bench words' pure parts: how a capture's PCM is framed for the serial console, and the one line that
// says what a capture heard (FOLLOUP_APP §19, The microphone). A walk plays speech at the board from the Mac, records it,
// dumps it and reads it back, so the frame is exact: a header with the sample count and rate, the samples as
// little-endian int16 in base64 lines of 76 characters, and a trailer with the CRC-32 of the raw bytes. Pure, so
// tests/host checks it on the computer; mic_bench.cpp prints it.

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace folloup::mic_dump {

// A line of the dump holds 57 raw bytes, which base64 makes 76 characters with no padding; the last line is shorter.
inline constexpr size_t kBytesPerLine = 57;
inline constexpr size_t kLineChars = kBytesPerLine / 3 * 4;
// "@mic " and the line, and the terminating NUL.
inline constexpr size_t kFrameLineSize = 5 + kLineChars + 1;

// A CRC-32 as ESP-IDF's ROM gives it, `esp_rom_crc32_le(crc, buf, len)`: the zlib CRC-32 (polynomial 0xEDB88320, the
// register inverted at the start and the end), chained by passing the last result as `crc`, started from 0. Passed in
// so the host test checks the framing with a reference of its own and the board uses the ROM's.
using Crc32Fn = uint32_t (*)(uint32_t crc, const uint8_t *buf, uint32_t len);

// Base64 (RFC 4648, with padding) of `length` bytes into `out`, which holds 4 * ceil(length / 3) characters and a NUL;
// returns the characters written.
inline size_t Base64(const uint8_t *bytes, size_t length, char *out)
{
    static constexpr char kAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t n = 0;
    for (size_t i = 0; i < length; i += 3) {
        const uint32_t b0 = bytes[i];
        const uint32_t b1 = i + 1 < length ? bytes[i + 1] : 0;
        const uint32_t b2 = i + 2 < length ? bytes[i + 2] : 0;
        const uint32_t group = (b0 << 16) | (b1 << 8) | b2;
        out[n++] = kAlphabet[(group >> 18) & 63];
        out[n++] = kAlphabet[(group >> 12) & 63];
        out[n++] = i + 1 < length ? kAlphabet[(group >> 6) & 63] : '=';
        out[n++] = i + 2 < length ? kAlphabet[group & 63] : '=';
    }
    out[n] = '\0';
    return n;
}

// The dump of `count` samples at `rate_hz`, each line handed to `emit(const char *line)` with no newline:
//   @mic begin <count> <rate_hz> #<run>    (the run that filled the buffer, `mic record`'s number)
//   @mic <base64 of up to 57 bytes>        (as many as the samples need)
//   @mic end <crc32 of the raw bytes, 8 lowercase hex digits>
// The bytes are each sample's low byte then its high, whatever the processor's order. Returns the CRC.
template <typename Emit>
uint32_t Dump(const int16_t *samples, size_t count, uint32_t rate_hz, uint32_t run, Crc32Fn crc32, Emit emit)
{
    char line[kFrameLineSize + 24];
    std::snprintf(line, sizeof line, "@mic begin %u %u #%u", static_cast<unsigned>(count), static_cast<unsigned>(rate_hz),
                  static_cast<unsigned>(run));
    emit(line);

    const size_t total = count * 2;
    uint32_t crc = 0;
    uint8_t chunk[kBytesPerLine];
    for (size_t at = 0; at < total; at += kBytesPerLine) {
        const size_t n = total - at < kBytesPerLine ? total - at : kBytesPerLine;
        for (size_t i = 0; i < n; ++i) {
            const size_t byte = at + i;
            const uint16_t sample = static_cast<uint16_t>(samples[byte / 2]);
            chunk[i] = static_cast<uint8_t>((byte & 1) != 0 ? sample >> 8 : sample & 0xFF);
        }
        crc = crc32(crc, chunk, static_cast<uint32_t>(n));
        line[0] = '@';
        line[1] = 'm';
        line[2] = 'i';
        line[3] = 'c';
        line[4] = ' ';
        Base64(chunk, n, line + 5);
        emit(line);
    }

    std::snprintf(line, sizeof line, "@mic end %08x", static_cast<unsigned>(crc));
    emit(line);
    return crc;
}

// What run `run` heard: the samples it holds, how long it was asked for, the level the microphone service gives it
// (microphone_service::CalculateLevelPercent, the mean of the absolute values against full scale) and the largest
// absolute sample. Writes the line, with no newline, into `out` of `size` bytes.
inline void RecordedLine(char *out, size_t size, uint32_t run, size_t samples, uint32_t ms, unsigned level_percent,
                         int peak)
{
    std::snprintf(out, size, "mic: recorded #%u %u samples in %u ms, level %u%%, peak %d", static_cast<unsigned>(run),
                  static_cast<unsigned>(samples), static_cast<unsigned>(ms), level_percent, peak);
}

// The largest absolute value among the samples; -32768's is 32768.
inline int Peak(const int16_t *samples, size_t count)
{
    int peak = 0;
    for (size_t i = 0; i < count; ++i) {
        const int value = samples[i] < 0 ? -static_cast<int>(samples[i]) : samples[i];
        if (value > peak) {
            peak = value;
        }
    }
    return peak;
}

// `mic record <ms>`'s bounds: a capture is 500 to 10000 ms (a 10 s capture is 320 KB of PSRAM).
inline constexpr uint32_t kMinRecordMs = 500;
inline constexpr uint32_t kMaxRecordMs = 10000;

// `mic hold <ms>`'s bounds: OK held past the 1 s that makes a hold, up to 12 s, past the 10 s cap that a hold begun at
// 1 s reaches at 11 s.
inline constexpr uint32_t kMinHoldMs = 1100;
inline constexpr uint32_t kMaxHoldMs = 12000;

// The whole number of milliseconds `arg` gives, or 0 when it is not one in min..max: digits only, no sign, no
// fraction.
inline uint32_t ParseMs(const char *arg, uint32_t min, uint32_t max)
{
    if (arg == nullptr || arg[0] == '\0') {
        return 0;
    }
    uint32_t value = 0;
    for (const char *c = arg; *c != '\0'; ++c) {
        if (*c < '0' || *c > '9' || value > max) {
            return 0;
        }
        value = value * 10 + static_cast<uint32_t>(*c - '0');
    }
    return value >= min && value <= max ? value : 0;
}

// The milliseconds `mic record`'s argument asks for, or 0 when it is not a whole number in 500..10000. `arg` is what
// follows "record".
inline uint32_t ParseRecordMs(const char *arg) { return ParseMs(arg, kMinRecordMs, kMaxRecordMs); }

// The milliseconds `mic hold`'s argument asks for, or 0 when it is not a whole number in 1100..12000.
inline uint32_t ParseHoldMs(const char *arg) { return ParseMs(arg, kMinHoldMs, kMaxHoldMs); }

}  // namespace folloup::mic_dump
