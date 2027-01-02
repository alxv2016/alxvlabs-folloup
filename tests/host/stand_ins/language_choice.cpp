#include "language_choice.h"

#include "language/language.h"

namespace host_language {
bool refuse = false;
}

namespace language {
namespace {
Language s_chosen = Language::kEnglish;
}

void Init() { Show(s_chosen); }

Language Chosen() { return s_chosen; }

bool Choose(Language language)
{
    if (host_language::refuse) {
        return false;
    }
    s_chosen = language;
    return true;
}

}  // namespace language
