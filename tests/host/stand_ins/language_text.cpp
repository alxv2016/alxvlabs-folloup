// The words with no LVGL, for the tests that link none: text.cpp's work, read straight from the generated tables. A key
// with no row answers with its tag, as LVGL does.

#include <cstring>

#include "language/language.h"
#include "language/tables.h"
#include "language/text.h"

namespace language {
namespace {
Language s_shown = Language::kEnglish;
}

Text::operator const char *() const
{
    for (int row = 0; tables::kTags[row] != nullptr; ++row) {
        if (std::strcmp(tables::kTags[row], tag_) == 0) {
            return tables::kWords[row * kLanguageCount + static_cast<int>(s_shown)];
        }
    }
    return tag_;
}

void Show(Language language) { s_shown = language; }

Language Shown() { return s_shown; }

}  // namespace language
