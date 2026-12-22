// Host test of the microphone bench words' pure parts (components/folloup/mic_dump.h), slice 3 of the port, on the
// computer with no board and no LVGL: how a capture is framed for the serial console, which a walk reads back from
// another machine (FOLLOUP_UI_PORT §19). It checks base64 against RFC 4648's vectors; that the dump opens with
// "@mic begin <samples> 16000 #<run>", closes with "@mic end <crc32, 8 lowercase hex>", and holds the samples between
// as little-endian int16 in lines of 57 bytes, 76 characters, each prefixed "@mic "; that the lines decode back to the
// samples and their CRC-32 is the trailer's, the CRC chained across the lines the way the ROM's esp_rom_crc32_le is; the
// line that says what a run heard, with its number; the peak; `mic record`'s argument, a whole number of 500 to
// 10000 ms; and `mic hold`'s, 1100 to 12000 ms.
// Build and run: bash tests/host/run.sh mic_dump

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../../components/folloup/mic_dump.h"

namespace dump = folloup::mic_dump;

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}

// The zlib CRC-32, bit by bit, chained as esp_rom_crc32_le is: the register is inverted on the way in and out.
uint32_t ReferenceCrc(uint32_t crc, const uint8_t *bytes, uint32_t length)
{
    crc = ~crc;
    for (uint32_t i = 0; i < length; ++i) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 1) != 0 ? (crc >> 1) ^ 0xEDB88320u : crc >> 1;
        }
    }
    return ~crc;
}

std::string Encode(const std::string &text)
{
    std::vector<char> out(text.size() * 2 + 8);
    const size_t n = dump::Base64(reinterpret_cast<const uint8_t *>(text.data()), text.size(), out.data());
    return std::string(out.data(), n);
}

int Value(char c)
{
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    return c == '+' ? 62 : (c == '/' ? 63 : -1);
}

// The test's own decoder, to read a dump back as the Mac's script does.
std::vector<uint8_t> Decode(const std::string &text)
{
    std::vector<uint8_t> out;
    for (size_t i = 0; i + 3 < text.size(); i += 4) {
        const int a = Value(text[i]), b = Value(text[i + 1]);
        const int c = text[i + 2] == '=' ? -2 : Value(text[i + 2]);
        const int d = text[i + 3] == '=' ? -2 : Value(text[i + 3]);
        out.push_back(static_cast<uint8_t>((a << 2) | (b >> 4)));
        if (c >= 0) out.push_back(static_cast<uint8_t>(((b & 15) << 4) | (c >> 2)));
        if (d >= 0) out.push_back(static_cast<uint8_t>(((c & 3) << 6) | d));
    }
    return out;
}

std::vector<std::string> DumpLines(const std::vector<int16_t> &samples, uint32_t *crc_out = nullptr, uint32_t run = 1)
{
    std::vector<std::string> lines;
    const uint32_t crc = dump::Dump(samples.data(), samples.size(), 16000, run, ReferenceCrc,
                                    [&lines](const char *line) { lines.push_back(line); });
    if (crc_out != nullptr) {
        *crc_out = crc;
    }
    return lines;
}

std::string EndLine(const uint8_t *raw, uint32_t length)
{
    char want[24];
    std::snprintf(want, sizeof want, "@mic end %08x", ReferenceCrc(0, raw, length));
    return want;
}

void TestBase64()
{
    Check(Encode("") == "", "base64 of nothing");
    Check(Encode("f") == "Zg==", "base64 of f");
    Check(Encode("fo") == "Zm8=", "base64 of fo");
    Check(Encode("foo") == "Zm9v", "base64 of foo");
    Check(Encode("foob") == "Zm9vYg==", "base64 of foob");
    Check(Encode("fooba") == "Zm9vYmE=", "base64 of fooba");
    Check(Encode("foobar") == "Zm9vYmFy", "base64 of foobar");
    const uint8_t all[3] = {0xFB, 0xFF, 0xBE};
    char out[8];
    dump::Base64(all, 3, out);
    Check(std::string(out) == "+/++", "base64 uses + and / for 62 and 63");
}

void TestReferenceCrc()
{
    const uint8_t nine[9] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    Check(ReferenceCrc(0, nine, 9) == 0xCBF43926u, "CRC-32 of 123456789 is cbf43926");
    Check(ReferenceCrc(ReferenceCrc(0, nine, 4), nine + 4, 5) == 0xCBF43926u, "...chained across two calls");
    Check(ReferenceCrc(0, nine, 0) == 0, "...and of nothing 0");
    Check(dump::kBytesPerLine == 57 && dump::kLineChars == 76, "a line holds 57 bytes, 76 characters");
}

void TestSmallDumps()
{
    uint32_t crc = 1;
    const auto none = DumpLines({}, &crc, 3);
    Check(none.size() == 2 && none[0] == "@mic begin 0 16000 #3" && none[1] == "@mic end 00000000" && crc == 0,
          "no samples: begin 0 16000 #3, end 00000000");

    const std::vector<int16_t> samples = {1, -2, 0x1234};  // little-endian bytes 01 00 FE FF 34 12
    const auto lines = DumpLines(samples, &crc, 12);
    Check(lines.size() == 3, "three samples are one line between the header and the trailer");
    Check(lines[0] == "@mic begin 3 16000 #12", "the header names the count, 16000 and the run: " + lines[0]);
    Check(lines[1] == "@mic AQD+/zQS", "the bytes are 01 00 fe ff 34 12, low byte first: " + lines[1]);
    const uint8_t raw[6] = {0x01, 0x00, 0xFE, 0xFF, 0x34, 0x12};
    Check(lines[2] == EndLine(raw, 6) && crc == ReferenceCrc(0, raw, 6), "the trailer is the CRC-32 of those six bytes");
}

void TestLineLengths()
{
    const std::vector<int16_t> s28(28, 7), s29(29, 7), s57(57, 7);
    Check(DumpLines(s28).size() == 3, "56 bytes are one line");
    const auto lines = DumpLines(s29);
    Check(lines.size() == 4, "58 bytes are two lines");
    Check(lines[1].size() == 5 + 76 && lines[2].size() == 5 + 4, "...a full 76 characters, then 4 for the odd byte");
    const auto two = DumpLines(s57);  // 114 bytes: exactly two full lines
    Check(two.size() == 4 && two[1].size() == 5 + 76 && two[2].size() == 5 + 76, "114 bytes are two full lines");
}

// A second of a signal: every line is at most 76 characters after "@mic ", base64 only, and decodes to the samples,
// whose CRC is the trailer's.
void TestSecondRoundTrip()
{
    std::vector<int16_t> samples(16000);
    uint32_t seed = 12345;
    for (int16_t &s : samples) {
        seed = seed * 1664525u + 1013904223u;
        s = static_cast<int16_t>(seed >> 16);
    }
    samples[0] = -32768;
    samples[1] = 32767;
    uint32_t crc = 0;
    const auto lines = DumpLines(samples, &crc, 5);
    Check(lines.size() == 2 + (32000 + 56) / 57, "a second is 562 lines of data, " + std::to_string(lines.size() - 2));
    bool framed = true;
    std::vector<uint8_t> raw;
    for (size_t i = 1; i + 1 < lines.size(); ++i) {
        const std::string &l = lines[i];
        framed = framed && l.compare(0, 5, "@mic ") == 0 && l.size() - 5 <= 76;
        for (size_t k = 5; k < l.size(); ++k) {
            framed = framed && (Value(l[k]) >= 0 || l[k] == '=');
        }
        const auto bytes = Decode(l.substr(5));
        raw.insert(raw.end(), bytes.begin(), bytes.end());
    }
    Check(framed, "every line is prefixed @mic and at most 76 base64 characters");
    bool same = raw.size() == 32000;
    for (size_t i = 0; same && i < samples.size(); ++i) {
        same = static_cast<int16_t>(raw[2 * i] | (raw[2 * i + 1] << 8)) == samples[i];
    }
    Check(same, "the lines decode to the samples, little-endian int16");
    Check(lines.back() == EndLine(raw.data(), static_cast<uint32_t>(raw.size())) && crc == ReferenceCrc(0, raw.data(), 32000),
          "the trailer is the CRC-32 of the decoded bytes, chained across the lines: " + lines.back());
    bool lower = lines.back().size() == 9 + 8;
    for (size_t k = 9; k < lines.back().size(); ++k) {
        const char c = lines.back()[k];
        lower = lower && ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'));
    }
    Check(lower, "...as 8 lowercase hex digits");
    Check(lines.front() == "@mic begin 16000 16000 #5", "a second's header: 16000 samples at 16000, run 5");
}

void TestRecordedLineAndPeak()
{
    char line[112];
    dump::RecordedLine(line, sizeof line, 4, 32000, 2000, 7, 1234);
    Check(std::string(line) == "mic: recorded #4 32000 samples in 2000 ms, level 7%, peak 1234",
          std::string("the recorded line carries its run: ") + line);
    const int16_t quiet[3] = {5, -20, 3};
    Check(dump::Peak(quiet, 3) == 20, "the peak is the largest absolute value");
    const int16_t floor[2] = {-32768, 100};
    Check(dump::Peak(floor, 2) == 32768, "...-32768's is 32768");
    Check(dump::Peak(quiet, 0) == 0 && dump::Peak(nullptr, 0) == 0, "...and nothing's 0");
}

void TestParseRecordMs()
{
    Check(dump::ParseRecordMs("500") == 500 && dump::ParseRecordMs("2000") == 2000 &&
              dump::ParseRecordMs("10000") == 10000,
          "500, 2000 and 10000 ms are accepted");
    Check(dump::ParseRecordMs("499") == 0 && dump::ParseRecordMs("10001") == 0, "499 and 10001 are not");
    Check(dump::ParseRecordMs("") == 0 && dump::ParseRecordMs(nullptr) == 0, "nothing is not");
    Check(dump::ParseRecordMs("20x0") == 0 && dump::ParseRecordMs("-500") == 0 && dump::ParseRecordMs("2.5") == 0 &&
              dump::ParseRecordMs(" 2000") == 0 && dump::ParseRecordMs("2000 ") == 0 && dump::ParseRecordMs("0x7D0") == 0,
          "a sign, a fraction, a space or a letter is not");
    Check(dump::ParseRecordMs("99999999999999") == 0 && dump::ParseRecordMs("4294967796") == 0,
          "a number that would wrap is not");
    Check(dump::ParseRecordMs("0500") == 500, "leading zeros are the same number");
}

void TestParseHoldMs()
{
    Check(dump::ParseHoldMs("1100") == 1100 && dump::ParseHoldMs("5000") == 5000 && dump::ParseHoldMs("12000") == 12000,
          "a hold of 1100, 5000 and 12000 ms is accepted");
    Check(dump::ParseHoldMs("1099") == 0 && dump::ParseHoldMs("12001") == 0 && dump::ParseHoldMs("500") == 0,
          "1099, 12001 and a record's 500 are not");
    Check(dump::ParseHoldMs("5s") == 0 && dump::ParseHoldMs("") == 0 && dump::ParseHoldMs(nullptr) == 0,
          "a unit or nothing is not");
}

}  // namespace

int main()
{
    TestBase64();
    TestReferenceCrc();
    TestSmallDumps();
    TestLineLengths();
    TestSecondRoundTrip();
    TestRecordedLineAndPeak();
    TestParseRecordMs();
    TestParseHoldMs();
    std::printf("mic_dump: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
