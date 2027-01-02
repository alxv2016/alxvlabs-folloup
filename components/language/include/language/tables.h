// The tables generate.py writes from strings.json, as lv_translation_add_static takes them: the languages and the tags,
// each ended by nullptr, and the words, a row a tag and a column a language. For text.cpp, and for the host tests' stand-in
// where no LVGL is linked.

#pragma once

namespace language::tables {

extern const char *const kLanguages[];
extern const char *const kTags[];
extern const char *const kWords[];

}  // namespace language::tables
