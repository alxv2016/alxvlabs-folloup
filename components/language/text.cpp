// The words through LVGL's translation module: strings.json as one static pack (APP_ARCHITECTURE §13).

#include "language/language.h"
#include "language/tables.h"
#include "language/text.h"
#include "lvgl.h"

static_assert(LV_USE_TRANSLATION, "CONFIG_LV_USE_TRANSLATION is off in sdkconfig.defaults");

namespace language {
namespace {

// The pack is added on first use, so a widget drawn with no Init before it — a host test, the bench's hardware test —
// speaks English rather than showing its tags; and added again after an lv_deinit, which forgets it.
void EnsurePack()
{
    if (lv_translation_get_language() == nullptr) {
        lv_translation_add_static(tables::kLanguages, tables::kTags, tables::kWords);
        lv_translation_set_language(Code(Language::kEnglish));
    }
}

}  // namespace

Text::operator const char *() const
{
    EnsurePack();
    return lv_tr(tag_);
}

void Show(Language language)
{
    EnsurePack();
    if (language != Shown()) {
        lv_translation_set_language(Code(language));
    }
}

Language Shown()
{
    Language shown = Language::kEnglish;
    FromCode(lv_translation_get_language(), &shown);
    return shown;
}

}  // namespace language
