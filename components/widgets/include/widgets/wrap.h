// Words that wrap, and where a Chinese line may end (APP_ARCHITECTURE §13): LVGL breaks between any two Chinese characters,
// so a line could start with "。", end with "“" or part a figure from its unit ("约 30 / 秒"). This is the one place that
// says otherwise.

#pragma once

#include <cstdint>
#include <string>

#include "lvgl.h"

namespace widgets {

// Sets `words` on `label`, a wrapped label whose width is set and whose parents are laid out, with a line break put one
// character early wherever LVGL would start a line with closing punctuation (， 。 、 ！ ？ ： ； ） ” … and the like) or
// part a figure from the Chinese unit after it. A line never ends with an opening mark (“ （ 《 「 『 【 ‘) either: the
// break moves back before it. Words with none of these, every English one, are set as they are; so are a
// label as wide as its words. The label's own text then holds the breaks: a caller that compares words keeps its own
// copy, or asks the widget that holds them (ToastSays, TextViewWords). Call it again when the width or the font changes,
// with the words and not the label's text. Under LVGL's lock.
void SetWrappedWords(lv_obj_t *label, const char *words);
// The same words with the same breaks, for a caller that measures them before there is a label (ToastLinesFor): in `font`
// at `width`, where 0 is no wrapping.
std::string WrappedWords(const char *words, const lv_font_t *font, int32_t letter_space, int32_t width);

}  // namespace widgets
