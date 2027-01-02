// Host test of the words and the chosen language (components/language; APP_ARCHITECTURE §13), on LVGL's real translation
// module with NVS stood in for here. It checks that a text reads in English before any Init, and in the shown language
// after a change; that every key of strings.json has its words in every language; that Format puts each `{name}` in
// whatever place a language gives it, pads a number, cuts at a character's edge and ends the words; that Init shows the
// kept language, and English for none or one it does not know; and that a choice NVS refuses changes nothing, and one
// already made writes nothing.
// host-sources: components/language/language.cpp components/language/text.cpp components/language/format.cpp
// Build and run: bash tests/host/run.sh language

#include <cstdio>
#include <cstring>
#include <string>

#include "language/language.h"
#include "language/strings.h"
#include "language/tables.h"
#include "lvgl.h"
#include "nvs.h"

using language::Language;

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

// --- NVS ------------------------------------------------------------------------------------------------------------------

std::string s_kept;  // empty: no language kept
std::string s_place;
esp_err_t s_set_err = ESP_OK;
int s_writes = 0;

}  // namespace

esp_err_t nvs_open(const char *name_space, nvs_open_mode_t mode, nvs_handle_t *out)
{
    s_place = name_space;
    *out = 1;
    return mode == NVS_READONLY && s_kept.empty() ? ESP_ERR_NVS_NOT_FOUND : ESP_OK;
}
esp_err_t nvs_get_str(nvs_handle_t, const char *key, char *out, size_t *length)
{
    if (s_kept.empty() || std::strcmp(key, "code") != 0 || s_kept.size() + 1 > *length) {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    std::memcpy(out, s_kept.c_str(), s_kept.size() + 1);
    *length = s_kept.size() + 1;
    return ESP_OK;
}
esp_err_t nvs_set_str(nvs_handle_t, const char *key, const char *value)
{
    ++s_writes;
    if (s_set_err == ESP_OK && std::strcmp(key, "code") == 0) {
        s_kept = value;
    }
    return s_set_err;
}
esp_err_t nvs_commit(nvs_handle_t) { return ESP_OK; }
void nvs_close(nvs_handle_t) {}

namespace {

// --- The tests ------------------------------------------------------------------------------------------------------------

void TestWords()
{
    const char *words = tr::kCommonCancel;
    Check(std::string(words) == "Cancel", "a text reads in English before any Init");
    language::Show(Language::kChinese);
    Check(language::Shown() == Language::kChinese, "Chinese is shown");
    Check(std::string(tr::kCommonCancel) == "取消", "the same text reads in Chinese after the change");
    Check(std::string(words) == "Cancel", "words taken before the change stay as they were");
    language::Show(Language::kEnglish);
    Check(std::string(tr::kCommonCancel) == "Cancel", "and in English again");
}

void TestEveryKey()
{
    using namespace language::tables;
    Check(std::string(kLanguages[0]) == language::Code(Language::kEnglish) &&
              std::string(kLanguages[1]) == language::Code(Language::kChinese) && kLanguages[2] == nullptr,
          "the table's languages are the code's, in its order");
    int row = 0;
    for (; kTags[row] != nullptr; ++row) {
        for (int i = 0; i < language::kLanguageCount; ++i) {
            const char *words = kWords[row * language::kLanguageCount + i];
            Check(words != nullptr && words[0] != '\0', std::string(kTags[row]) + " has words in " + kLanguages[i]);
        }
    }
    Check(row > 0 && kWords[row * language::kLanguageCount] == nullptr, "a row of words a tag, and no more");
}

std::string Filled(const char *text, std::initializer_list<language::Value> values, size_t size = 64)
{
    char out[64];
    std::memset(out, 'x', sizeof out);
    return language::Format(out, size, text, values);
}

void TestFormat()
{
    Check(Filled("{at} of {all}", {{"at", 1}, {"all", 6}}) == "1 of 6", "two numbers");
    Check(Filled("共 {all} 页，第 {at} 页", {{"at", 1}, {"all", 6}}) == "共 6 页，第 1 页", "in the other order");
    Check(Filled("{hour}:{minute}", {{"hour", 2}, {"minute", 5, 2}}) == "2:05", "a number padded to two digits");
    Check(Filled("{n}", {{"n", 0}}) == "0", "a zero is a number");
    Check(Filled("Forget {name}?", {{"name", "a {name} b"}}) == "Forget a {name} b?", "a value's own braces stay as they are");
    Check(Filled("{who} left", {{"name", "x"}}) == "{who} left", "a name with no value stays");
    Check(Filled("half {open", {{"open", 1}}) == "half {open", "a brace never closed stays");
    Check(Filled("plain", {}) == "plain" && Filled("", {}).empty(), "no values, and no words");
    Check(Filled("{n}", {{"n", "你好"}}, 7) == "你好", "words that fit to the byte");
    Check(Filled("{n}", {{"n", "你好"}}, 6) == "你", "cut at a character's edge");
    Check(Filled("你好{n}", {{"n", 5}}, 5) == "你", "the text itself cut there, and what follows left out");
    Check(Filled("abc", {}, 1).empty(), "room for the end alone");
}

void TestInit()
{
    language::Show(Language::kChinese);
    language::Init();
    Check(language::Chosen() == Language::kEnglish && language::Shown() == Language::kEnglish, "English when none is kept");
    s_kept = "zh_CN";
    language::Init();
    Check(language::Chosen() == Language::kChinese && language::Shown() == Language::kChinese, "the kept one is shown");
    Check(s_place == "language", "from its own namespace");
    for (const char *code : {"fr", "zh", "a code longer than it keeps"}) {
        s_kept = code;
        language::Init();
        Check(language::Chosen() == Language::kEnglish, std::string("English for a code it does not know: ") + code);
    }
    Check(s_writes == 0, "reading writes nothing");
}

void TestChoose()
{
    s_kept.clear();
    language::Init();
    Check(language::Choose(Language::kEnglish) && s_writes == 0, "the language already chosen is not written again");
    Check(language::Choose(Language::kChinese) && s_writes == 1 && s_kept == "zh_CN", "a choice is kept");
    Check(language::Chosen() == Language::kChinese && language::Shown() == Language::kEnglish,
          "chosen at once, and shown when its caller shows it");
    s_set_err = ESP_FAIL;
    Check(!language::Choose(Language::kEnglish) && language::Chosen() == Language::kChinese && s_kept == "zh_CN",
          "a write NVS refuses changes nothing");
    s_set_err = ESP_OK;
    Language out = Language::kChinese;
    Check(!language::FromCode(nullptr, &out) && !language::FromCode("", &out) && out == Language::kChinese,
          "no code leaves the language alone");
}

}  // namespace

int main()
{
    lv_init();
    TestWords();
    TestEveryKey();
    TestFormat();
    TestInit();
    TestChoose();
    std::printf("language: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
