// Host test of Home's greetings (components/folloup/greetings.h, greeting_rules.h) with LVGL's real wrap and the real `headline` face,
// Bitcount 40 px at weight 700, on the computer with no board: every greeting on the list takes at most two lines at the width the label has
// beside the star (the content's 448 less `sm` and the star's own 32, 408 px), so a second line is the most Home ever moves its rows down
// and the empty state never runs into the footer (the person's decision: the greeting keeps `headline` and is a list written to fit two
// lines). The fixture proves the measure can see a third line: a long greeting must measure three, or the test stops. The pick is the
// rule's own: random among those that fit, the first when none does.
// host-sources: components/ui/ui.cpp components/ui/line_box.cpp components/ui/keyline.cpp components/ui/fonts/bitcount/*.c components/widgets/marks/*.c
// Build and run: bash tests/host/run.sh greeting_wrap

#include <cstdio>
#include <cstring>
#include <string>

#include "design_tokens.h"
#include "../../components/folloup/greeting_rules.h"
#include "../../components/folloup/greetings.h"
#include "lvgl.h"
#include "ui.h"

extern "C" {
extern const lv_image_dsc_t widgets_mark_glyph_star;
}

namespace dt = design_tokens;

namespace {
int s_failures = 0, s_checks = 0;
uint32_t s_ms = 0;

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}
}  // namespace

int main()
{
    lv_init();
    lv_tick_set_cb([]() -> uint32_t { return s_ms; });
    if (ui::Start() != ESP_OK) {
        return 1;
    }
    const lv_font_t *font = ui::Font(ui::Type::kHeadline);
    const int32_t spare = ui::LineBox(ui::Type::kHeadline) - lv_font_get_line_height(font);
    const int32_t line_space = spare > 0 ? spare : 0;
    // The label's width: the content (the glass less `md` either side) less the gap and the star.
    const int32_t width = 480 - 2 * dt::kSpacingMd - dt::kSpacingSm - static_cast<int32_t>(widgets_mark_glyph_star.header.w);
    Check(width == 408, "the greeting's width beside the star is 408 px (" + std::to_string(width) + ")");

    // The fixture: the measure sees a third line, so a pass is not a measure that cannot.
    const char *kLong = "Good morning. What would you like to capture?";
    Check(folloup::Lines(font, line_space, kLong, width) == 3, "the 45-character fixture measures three lines");
    Check(folloup::Lines(font, line_space, "Got an idea?", width) == 1, "a short greeting measures one");

    for (size_t i = 0; i < folloup::kGreetingCount; ++i) {
        const char *greeting = *folloup::kGreetings[i];
        const int lines = folloup::Lines(font, line_space, greeting, width);
        Check(lines >= 1 && lines <= folloup::kMaxGreetingLines,
              std::string("\"") + greeting + "\" takes " + std::to_string(lines) + " lines, at most two");
    }
    // The list's shape, from the brief: seven greetings, three of them one line.
    int one_line = 0;
    for (size_t i = 0; i < folloup::kGreetingCount; ++i) {
        one_line += folloup::Lines(font, line_space, *folloup::kGreetings[i], width) == 1;
    }
    Check(folloup::kGreetingCount == 7 && one_line == 4, "seven greetings, four on one line (" + std::to_string(one_line) + ")");

    // The pick: random among the fitting, skipping any that measure more; the first when none fits.
    const auto fits = [&](const char *text) { return folloup::Lines(font, line_space, text, width) <= folloup::kMaxGreetingLines; };
    Check(folloup::PickGreeting(0, fits) == 0 && folloup::PickGreeting(3, fits) == 3, "with all fitting, the pick is the random number's");
    const auto only_third = [&](const char *text) { return std::strcmp(text, *folloup::kGreetings[2]) == 0; };
    Check(folloup::PickGreeting(41, only_third) == 2, "any random number lands on the one that fits");
    const auto none = [](const char *) { return false; };
    Check(folloup::PickGreeting(5, none) == 0, "with none fitting, the first");
    const auto skip_first = [&](const char *text) { return std::strcmp(text, *folloup::kGreetings[0]) != 0; };
    bool never_first = true;
    for (uint32_t r = 0; r < 20; ++r) {
        never_first = never_first && folloup::PickGreeting(r, skip_first) != 0;
    }
    Check(never_first, "a greeting that measures too long is never picked");

    std::printf("greeting wrap: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
