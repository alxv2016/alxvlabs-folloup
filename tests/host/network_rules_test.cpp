// Host tests of the network line's rules (components/widgets/include/widgets/network_rules.h), on the computer with no board and no LVGL: a name that fits is one page with no mark; one that
// does not is cut by whole characters at rest and paged by whole words, each page but the first leading with the mark and each but the last trailing with it, no page wider than the room; a
// word wider than a page is split by characters; the last page takes what is left; and a name never takes more than the pages allowed (DESIGN → Exceptions → A long network name's pages).
// Build and run: bash tests/host/run.sh network_rules

#include <cstdio>
#include <cstring>
#include <string>

#include "../../components/widgets/include/widgets/network_rules.h"

using namespace widgets;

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

// A monospaced font of 18 px a character, the mark as wide as one, the "…" of three bytes counted as one character.
constexpr int32_t kChar = 18;
int32_t Width(const char *text, size_t length, void *)
{
    int32_t chars = 0;
    for (size_t i = 0; i < length; ++i) {
        chars += (static_cast<unsigned char>(text[i]) & 0xC0) != 0x80;
    }
    return chars * kChar;
}

std::string Page(const char *text, const NamePage &p)
{
    return std::string(p.lead ? "~" : "") + std::string(text + p.from, p.to - p.from) + (p.trail ? "~" : "");
}

void TestFit()
{
    Check(NameFit("Office-5G", 20 * kChar, Width, nullptr) == 9, "a name that fits is cut nowhere");
    Check(NameFit("Library Free WiFi Guest Network 5", 17 * kChar, Width, nullptr) == 17, "a name too long is cut at the whole characters that fit: 17");
    Check(NameFit("Library Free WiFi Guest Network 5", 0, Width, nullptr) == 0, "no room shows nothing");
    // A multibyte character is whole or not at all.
    Check(NameFit("Caf\xC3\xA9 Bar", 4 * kChar, Width, nullptr) == 5, "a two-byte character is kept whole: \"Caf\xC3\xA9\" is five bytes");
    Check(NameFit("Caf\xC3\xA9 Bar", 3 * kChar, Width, nullptr) == 3, "and is never cut in two");
}

void TestPages()
{
    NamePage pages[kMaxNamePages];
    int n = NamePages("Office-5G", 20 * kChar, kChar, Width, nullptr, pages, kMaxNamePages);
    Check(n == 1 && pages[0].from == 0 && pages[0].to == 9 && !pages[0].lead && !pages[0].trail, "a name that fits is one page with no mark");

    const char *name = "Library Free WiFi Guest Network 5";
    n = NamePages(name, 17 * kChar, kChar, Width, nullptr, pages, kMaxNamePages);
    Check(n == 3, "the long name takes three pages in a room of 17 (" + std::to_string(n) + ")");
    Check(Page(name, pages[0]) == "Library Free~" && !pages[0].lead && pages[0].trail, "the first page is whole words and trails the mark (" + Page(name, pages[0]) + ")");
    Check(pages[1].lead && pages[1].trail, "a middle page leads and trails the mark");
    Check(!pages[2].trail && pages[2].lead && Page(name, pages[2]).back() == '5', "the last page leads and takes what is left");
    for (int i = 0; i < n; ++i) {
        const NamePage &p = pages[i];
        const int32_t w = Width(name + p.from, p.to - p.from, nullptr) + (p.lead ? kChar : 0) + (p.trail ? kChar : 0);
        Check(w <= 17 * kChar, "page " + std::to_string(i) + " fits the room (" + std::to_string(w) + " px of " + std::to_string(17 * kChar) + ")");
        Check(i == 0 || pages[i].from >= pages[i - 1].to, "page " + std::to_string(i) + " begins after the one before it");
    }
    // Every word of the name shows on some page, in order.
    std::string joined;
    for (int i = 0; i < n; ++i) {
        joined += std::string(name + pages[i].from, pages[i].to - pages[i].from) + " ";
    }
    Check(joined.find("Library") != std::string::npos && joined.find("WiFi") != std::string::npos && joined.find("Network") != std::string::npos, "each word shows on a page");
}

void TestLongWord()
{
    NamePage pages[kMaxNamePages];
    const char *name = "ABCDEFGHIJKLMNOPQRSTUVWXYZABCDEF";
    const int n = NamePages(name, 12 * kChar, kChar, Width, nullptr, pages, kMaxNamePages);
    Check(n >= 2 && n <= kMaxNamePages, "a word with no space is split by characters across pages (" + std::to_string(n) + ")");
    for (int i = 0; i < n; ++i) {
        const NamePage &p = pages[i];
        Check(p.to > p.from, "page " + std::to_string(i) + " holds at least one character");
    }
    Check(pages[n - 1].to == std::strlen(name) && !pages[n - 1].trail, "the last page takes what is left");
}

void TestLimit()
{
    NamePage pages[2];
    const char *name = "one two three four five six seven eight nine ten eleven twelve";
    const int n = NamePages(name, 10 * kChar, kChar, Width, nullptr, pages, 2);
    Check(n == 2 && pages[1].to == std::strlen(name) && !pages[1].trail, "past the pages allowed the last takes the rest");
}

}  // namespace

int main()
{
    TestFit();
    TestPages();
    TestLongWord();
    TestLimit();
    std::printf("network rules test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
