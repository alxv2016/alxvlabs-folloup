#include "widgets/wrap.h"

#include <cstdint>
#include <string>

#include "lvgl_private.h"  // lv_text_get_next_line, LVGL's own line breaking, so a break is judged where LVGL would put it

namespace widgets {
namespace {

// The character of `text` that starts at byte `at`.
uint32_t CharAt(const std::string &text, size_t at)
{
    uint32_t i = static_cast<uint32_t>(at);
    return lv_text_encoded_next(text.c_str(), &i);
}

// Where the character before byte `at` starts.
size_t Before(const std::string &text, size_t at)
{
    do {
        --at;
    } while (at > 0 && (static_cast<unsigned char>(text[at]) & 0xC0) == 0x80);
    return at;
}

// Punctuation that closes what is before it: a line never starts with one.
bool Closes(uint32_t c)
{
    switch (c) {
    case 0xFF0C:  // ，
    case 0x3002:  // 。
    case 0x3001:  // 、
    case 0xFF01:  // ！
    case 0xFF1F:  // ？
    case 0xFF1A:  // ：
    case 0xFF1B:  // ；
    case 0xFF09:  // ）
    case 0x201D:  // ”
    case 0x2019:  // ’
    case 0x300B:  // 》
    case 0x300D:  // 」
    case 0x300F:  // 』
    case 0x3011:  // 】
    case 0x2026:  // …
    case 0x22EF:  // ⋯, the Chinese glass's ellipsis
        return true;
    default:
        return false;
    }
}

// Punctuation that opens what is after it: a line never ends with one.
bool Opens(uint32_t c)
{
    switch (c) {
    case 0x201C:  // “
    case 0x2018:  // ‘
    case 0xFF08:  // （
    case 0x300A:  // 《
    case 0x300C:  // 「
    case 0x300E:  // 『
    case 0x3010:  // 【
        return true;
    default:
        return false;
    }
}

bool Digit(uint32_t c)
{
    return c >= '0' && c <= '9';
}

bool Latin(uint32_t c)
{
    return Digit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.';
}

// A Chinese character, as a figure's unit is: 秒 个 条 分 年.
bool Han(uint32_t c)
{
    return c >= 0x3400 && c <= 0x9FFF;
}

// The figure before byte `at`, spaces between them aside, and a Chinese character at `at`: a figure and its unit.
bool PartsAFigure(const std::string &text, size_t at)
{
    if (!Han(CharAt(text, at))) {
        return false;
    }
    while (at > 0 && text[at - 1] == ' ') {
        --at;
    }
    return at > 0 && Digit(static_cast<unsigned char>(text[at - 1]));
}

// Whether the line ending before byte `at`, spaces aside, ends with an opening mark.
bool EndsOpen(const std::string &text, size_t at)
{
    while (at > 0 && text[at - 1] == ' ') {
        --at;
    }
    return at > 0 && Opens(CharAt(text, Before(text, at)));
}

// A line may not start at byte `at` when the break is moved back to it: closing punctuation, a space, the middle of a
// Latin word or a figure, a unit parted from its figure, or what an opening mark ending the line before belongs to.
bool MayNotStart(const std::string &text, size_t at)
{
    const uint32_t c = CharAt(text, at);
    return Closes(c) || c == ' ' || (Latin(c) && at > 0 && Latin(static_cast<unsigned char>(text[at - 1]))) ||
           PartsAFigure(text, at) || EndsOpen(text, at);
}

// Whether `text` holds Chinese or its punctuation. The rule is Chinese's: without it LVGL's own lines stand, and
// English is drawn as it always was.
bool HoldsChinese(const std::string &text)
{
    for (size_t at = 0; at < text.size();) {
        uint32_t i = static_cast<uint32_t>(at);
        if (lv_text_encoded_next(text.c_str(), &i) >= 0x2E80) {  // the CJK blocks and the full-width forms stand above it
            return true;
        }
        at = i;
    }
    return false;
}

}  // namespace

std::string WrappedWords(const char *words, const lv_font_t *font, int32_t letter_space, int32_t width)
{
    std::string text = words != nullptr ? words : "";
    if (width <= 0 || !HoldsChinese(text)) {
        return text;
    }
    lv_text_attributes_t attributes;
    lv_text_attributes_init(&attributes);
    attributes.letter_space = letter_space;
    attributes.max_width = width;
    size_t start = 0;
    while (start < text.size()) {
        const uint32_t length = lv_text_get_next_line(text.c_str() + start, static_cast<uint32_t>(text.size() - start),
                                                      font, nullptr, &attributes);
        if (length == 0) {
            break;
        }
        size_t next = start + length;  // where LVGL would start the next line
        if (next < text.size() && text[next - 1] != '\n' &&
            (Closes(CharAt(text, next)) || PartsAFigure(text, next) || EndsOpen(text, next))) {
            size_t at = Before(text, next);
            while (at > start && MayNotStart(text, at)) {
                at = Before(text, at);
            }
            if (at > start) {  // else the whole line would move down: LVGL's break stands
                text.insert(at, 1, '\n');
                next = at + 1;
            }
        }
        start = next;
    }
    return text;
}

void SetWrappedWords(lv_obj_t *label, const char *words)
{
    lv_obj_update_layout(label);
    const bool wraps = lv_obj_get_style_width(label, LV_PART_MAIN) != LV_SIZE_CONTENT;
    const std::string text =
        WrappedWords(words, lv_obj_get_style_text_font(label, LV_PART_MAIN),
                     lv_obj_get_style_text_letter_space(label, LV_PART_MAIN), wraps ? lv_obj_get_content_width(label) : 0);
    lv_label_set_text(label, text.c_str());
}

}  // namespace widgets
