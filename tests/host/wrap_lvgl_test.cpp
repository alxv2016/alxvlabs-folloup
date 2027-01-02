// Host test of the line rule of wrapped words (components/widgets/src/wrap.cpp) on LVGL's real label code and the real
// fonts: no line starts with closing punctuation and no figure is parted from its Chinese unit, over every Chinese text
// of strings.json at the widths words wrap in; words that need no break stay as given.
// host-sources: components/widgets/src/wrap.cpp components/ui/fonts/bitcount/bitcount_600_26.c components/ui/fonts/bitcount/bitcount_600_30.c
// Build and run: bash tests/host/run.sh wrap_lvgl

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "language/tables.h"
#include "lvgl.h"
#include "lvgl_private.h"
#include "widgets/wrap.h"

extern "C" {
LV_FONT_DECLARE(bitcount_600_26)
LV_FONT_DECLARE(bitcount_600_30)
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

void Flush(lv_display_t *display, const lv_area_t *, uint8_t *)
{
    lv_display_flush_ready(display);
}

// The lines LVGL lays `text` on, at `width` in `font`.
std::vector<std::string> Lines(const std::string &text, const lv_font_t *font, int32_t width)
{
    lv_text_attributes_t attributes;
    lv_text_attributes_init(&attributes);
    attributes.max_width = width;
    std::vector<std::string> lines;
    for (size_t at = 0; at < text.size();) {
        const uint32_t length = lv_text_get_next_line(text.c_str() + at, static_cast<uint32_t>(text.size() - at), font, nullptr, &attributes);
        if (length == 0) {
            break;
        }
        lines.push_back(text.substr(at, length));
        at += length;
    }
    return lines;
}

// Whether a line before the last ends with an opening mark.
bool EndsOpen(const std::vector<std::string> &lines)
{
    static const char *const kOpening[] = {"“", "‘", "（", "《", "「", "『", "【"};
    for (size_t i = 0; i + 1 < lines.size(); ++i) {
        std::string line = lines[i];
        while (!line.empty() && (line.back() == ' ' || line.back() == '\n')) {
            line.pop_back();
        }
        for (const std::string mark : kOpening) {
            if (line.size() >= mark.size() && line.compare(line.size() - mark.size(), mark.size(), mark) == 0) {
                return true;
            }
        }
    }
    return false;
}

// Whether a line breaks as none may: a line before the last ends with an opening mark, or a line after the first starts
// with closing punctuation or with a Chinese unit whose figure ends the line before.
bool Breaks(const std::vector<std::string> &lines)
{
    if (EndsOpen(lines)) {
        return true;
    }
    static const uint32_t kClosing[] = {0xFF0C, 0x3002, 0x3001, 0xFF01, 0xFF1F, 0xFF1A, 0xFF1B, 0xFF09, 0x201D, 0x22EF};
    for (size_t i = 1; i < lines.size(); ++i) {
        uint32_t at = 0;
        const uint32_t first = lv_text_encoded_next(lines[i].c_str(), &at);
        for (const uint32_t closing : kClosing) {
            if (first == closing) {
                return true;
            }
        }
        std::string before = lines[i - 1];
        while (!before.empty() && (before.back() == ' ' || before.back() == '\n')) {
            before.pop_back();
        }
        if (first >= 0x3400 && first <= 0x9FFF && !before.empty() && before.back() >= '0' && before.back() <= '9') {
            return true;
        }
    }
    return false;
}

std::string Wrapped(lv_obj_t *label, const char *words)
{
    widgets::SetWrappedWords(label, words);
    return lv_label_get_text(label);
}

lv_obj_t *NewLabel(const lv_font_t *font, int32_t width)
{
    lv_obj_t *label = lv_label_create(lv_screen_active());
    lv_obj_set_style_text_font(label, font, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(label, width);
    return label;
}

void TestEveryText()
{
    using namespace language::tables;
    const lv_font_t *fonts[] = {&bitcount_600_26, &bitcount_600_30};
    int lv_broke = 0, still = 0, changed_english = 0;
    std::string worst;
    for (const lv_font_t *font : fonts) {
        for (int32_t width = 240; width <= 432; width += 8) {
            lv_obj_t *label = NewLabel(font, width);
            for (int row = 0; kTags[row] != nullptr; ++row) {
                const char *english = kWords[row * 2];
                const char *chinese = kWords[row * 2 + 1];
                changed_english += Wrapped(label, english) != english;
                if (Breaks(Lines(chinese, font, width))) {
                    ++lv_broke;
                }
                if (Breaks(Lines(Wrapped(label, chinese), font, width))) {
                    ++still;
                    worst = std::string(kTags[row]) + " at " + std::to_string(width);
                }
            }
            lv_obj_delete(label);
        }
    }
    Check(lv_broke > 0, "LVGL alone breaks some lines as no line may: the rule has work to do (" + std::to_string(lv_broke) + ")");
    Check(still == 0, "with the rule no Chinese line starts with closing punctuation, ends with an opening mark or parts a figure from its unit (" + std::to_string(still) + ", " + worst + ")");
    Check(changed_english == 0, "English words are set as given (" + std::to_string(changed_english) + " changed)");
}

// Welcome's sixth card, whose quoted words LVGL alone parts from their "“".
void TestOpeningMark()
{
    const char *words = "录音按天分组，可在“笔记”和“待办”中查看。对任一条选择“跟进”，即可随时关注。";
    int lv_ended = 0, still = 0;
    for (int32_t width = 200; width <= 432; width += 2) {
        lv_obj_t *label = NewLabel(&bitcount_600_26, width);
        lv_ended += EndsOpen(Lines(words, &bitcount_600_26, width));
        still += EndsOpen(Lines(Wrapped(label, words), &bitcount_600_26, width));
        lv_obj_delete(label);
    }
    Check(lv_ended > 0, "LVGL alone ends some lines with an opening mark (" + std::to_string(lv_ended) + " widths)");
    Check(still == 0, "with the rule none does: the break moves back before the mark (" + std::to_string(still) + " widths)");
}

void TestOneLabel()
{
    const char *words = "\xE6\xAD\xA3\xE5\x9C\xA8\xE6\xA0\xBC\xE5\xBC\x8F\xE5\x8C\x96 SD \xE5\x8D\xA1\xE2\x8B\xAF\xE7\xBA\xA6 30 \xE7\xA7\x92\xE3\x80\x82";  // 正在格式化 SD 卡⋯约 30 秒。
    lv_obj_t *label = NewLabel(&bitcount_600_26, 432);
    Check(Wrapped(label, words) == words, "words on one line are set as given");
    lv_obj_set_width(label, LV_SIZE_CONTENT);
    Check(Wrapped(label, words) == words, "a label as wide as its words is left alone");
    Check(Wrapped(label, nullptr).empty() && Wrapped(label, "").empty(), "no words, an empty label");
    lv_obj_delete(label);
}

}  // namespace

int main()
{
    lv_init();
    static uint8_t buffer[480 * 800];
    lv_display_t *display = lv_display_create(480, 800);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_L8);
    lv_display_set_buffers(display, buffer, nullptr, sizeof buffer, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(display, Flush);
    TestEveryText();
    TestOpeningMark();
    TestOneLabel();
    std::printf("wrap: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
