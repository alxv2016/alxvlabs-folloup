// Host test of the compiled Chinese (components/ui/fonts/noto; TYPOGRAPHY §18): through LVGL's own lookup, each Bitcount font
// words are set in draws every character of FolloUp's words in both languages, its own first and Noto's where it has none;
// the 26 and 30 px ones draw characters.txt whole, the rare ones past U+FFFF with it; a Chinese character keeps to the line
// box its text is set in; and a character neither has is LVGL's placeholder, not a wrong glyph.
// host-sources: components/ui/fonts/bitcount/*.c components/ui/fonts/noto/*.c
// Build and run: bash tests/host/run.sh chinese_fonts

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "design_tokens.h"
#include "language/tables.h"
#include "lvgl.h"
#include "src/misc/lv_text_private.h"

extern "C" {
LV_FONT_DECLARE(bitcount_400_26) LV_FONT_DECLARE(bitcount_400_30) LV_FONT_DECLARE(bitcount_600_26)
LV_FONT_DECLARE(bitcount_600_30) LV_FONT_DECLARE(bitcount_600_40) LV_FONT_DECLARE(bitcount_700_26)
LV_FONT_DECLARE(bitcount_700_30) LV_FONT_DECLARE(bitcount_700_40)
LV_FONT_DECLARE(noto_600_26) LV_FONT_DECLARE(noto_500_30) LV_FONT_DECLARE(noto_600_30)
LV_FONT_DECLARE(noto_700_30) LV_FONT_DECLARE(noto_700_40)
}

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

struct Set {
    const char *name;
    const lv_font_t *font;
    const lv_font_t *chinese;
    const design_tokens::TypeRole &scale;
    bool anything;  // what a person says is set in it, not only FolloUp's words
};
namespace dt = design_tokens;
const Set kSets[] = {
    {"400 at 26", &bitcount_400_26, &noto_600_26, dt::kTypographyScale26Regular, true},
    {"600 at 26", &bitcount_600_26, &noto_600_26, dt::kTypographyScale26Semibold, true},
    {"700 at 26", &bitcount_700_26, &noto_600_26, dt::kTypographyScale26Bold, true},
    {"400 at 30", &bitcount_400_30, &noto_500_30, dt::kTypographyScale30Regular, true},
    {"600 at 30", &bitcount_600_30, &noto_600_30, dt::kTypographyScale30Semibold, true},
    {"700 at 30", &bitcount_700_30, &noto_700_30, dt::kTypographyScale30Bold, true},
    {"600 at 40", &bitcount_600_40, &noto_700_40, dt::kTypographyScale40Semibold, false},
    {"700 at 40", &bitcount_700_40, &noto_700_40, dt::kTypographyScale40Bold, false},
};

std::vector<uint32_t> Letters(const std::string &words)
{
    std::vector<uint32_t> out;
    for (uint32_t at = 0; at < words.size();) {
        const uint32_t letter = lv_text_encoded_next(words.c_str(), &at);
        if (letter > '\n') {
            out.push_back(letter);
        }
    }
    return out;
}

void CheckDraws(const Set &set, const std::string &words, const std::string &what)
{
    std::string lacking;
    int above = 0;
    int below = 0;
    for (const uint32_t letter : Letters(words)) {
        lv_font_glyph_dsc_t glyph{};
        if (!lv_font_get_glyph_dsc(set.font, &glyph, letter, 0) || glyph.is_placeholder) {
            char code[16];
            std::snprintf(code, sizeof code, " U+%04X", static_cast<unsigned>(letter));
            lacking += code;
            continue;
        }
        if (letter >= 0x3400) {
            Check(glyph.resolved_font == set.chinese, std::string(set.name) + " takes its Chinese from its own cut");
        }
        above = LV_MAX(above, glyph.ofs_y + glyph.box_h);
        below = LV_MAX(below, -glyph.ofs_y);
    }
    Check(lacking.empty(), std::string(set.name) + " lacks for " + what + ":" + lacking);
    Check(above + below <= set.scale.line_px, std::string(set.name) + ", " + what + ": " + std::to_string(above + below) +
                                                  " px of ink in a line of " + std::to_string(set.scale.line_px));
}

std::string Read(const char *path)
{
    std::ifstream file(path);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

}  // namespace

int main()
{
    lv_init();
    std::string words;
    for (int i = 0; language::tables::kWords[i] != nullptr; ++i) {
        words += language::tables::kWords[i];
    }
    const std::string characters = Read("components/ui/fonts/noto/characters.txt");
    Check(Letters(characters).size() > 8105, "the list holds China's standard characters and the punctuation");
    for (const Set &set : kSets) {
        CheckDraws(set, words, "FolloUp's words");
        if (set.anything) {
            CheckDraws(set, characters, "what a person says");
        }
        lv_font_glyph_dsc_t glyph{};
        Check(lv_font_get_glyph_dsc(set.font, &glyph, 'a', 0) && glyph.resolved_font == set.font,
              std::string(set.name) + " draws its own Latin letters");
        Check(!lv_font_get_glyph_dsc(set.font, &glyph, 0xAC00, 0) || glyph.is_placeholder,
              std::string(set.name) + " has a placeholder for a letter neither font holds");
    }
    std::printf("Chinese fonts: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
