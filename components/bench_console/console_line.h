// The bench console's line, with no UART and no board in it, so tests/host checks it on the computer: bytes gather
// until a newline or a return; a line longer than the buffer holds is dropped whole, never cut, so a cut key is never
// stored as another, as BYTE-90's console does; and the line after a drop starts clean. The console task wipes the
// buffer after each line and each drop (SECRETS §5); the wipe stays there, beside mbedtls.

#pragma once

#include <cstddef>
#include <cstdint>

namespace bench_console::console_line {

// Room for the longest word a bench script sends, `gemini key` and a key of up to 128 characters (gemini_service's
// kApiKeyMax), with the terminating zero.
constexpr size_t kBytes = 160;

enum class Step {
    kMore,     // the byte was taken, or the line is already past its room; no line yet
    kLine,     // a line ended: `text` holds it, zero-terminated, and may be empty
    kDropped,  // a line past kBytes - 1 characters ended, and none of it is to be run
};

struct Line {
    char text[kBytes] = {};
    size_t len = 0;
    bool overflow = false;
};

inline Step Feed(Line &line, uint8_t c)
{
    if (c != '\n' && c != '\r') {
        if (line.len < kBytes - 1) {
            line.text[line.len++] = static_cast<char>(c);
        } else {
            line.overflow = true;
        }
        return Step::kMore;
    }
    line.text[line.len] = '\0';
    line.len = 0;
    if (line.overflow) {
        line.overflow = false;
        return Step::kDropped;
    }
    return Step::kLine;
}

}  // namespace bench_console::console_line
