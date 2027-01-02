// The chosen language and NVS. What the glass shows is text.cpp's.

#include "language/language.h"

#include <atomic>

#include "esp_log.h"
#include "nvs.h"

namespace language {
namespace {

constexpr const char *kTag = "language";
constexpr const char *kNvsNamespace = "language";
constexpr const char *kCodeKey = "code";

std::atomic<Language> s_chosen = Language::kEnglish;

}  // namespace

void Init()
{
    char code[8] = {};
    size_t size = sizeof code;
    nvs_handle_t nvs = 0;
    Language kept = Language::kEnglish;
    if (nvs_open(kNvsNamespace, NVS_READONLY, &nvs) == ESP_OK) {
        if (nvs_get_str(nvs, kCodeKey, code, &size) == ESP_OK && !FromCode(code, &kept)) {
            ESP_LOGW(kTag, "NVS keeps a language this firmware does not have: English");
        }
        nvs_close(nvs);
    }
    s_chosen = kept;
    Show(kept);
    ESP_LOGI(kTag, "language %s", Code(kept));
}

Language Chosen()
{
    return s_chosen;
}

bool Choose(Language language)
{
    if (language == s_chosen) {
        return true;
    }
    nvs_handle_t nvs = 0;
    esp_err_t err = nvs_open(kNvsNamespace, NVS_READWRITE, &nvs);
    if (err == ESP_OK) {
        err = nvs_set_str(nvs, kCodeKey, Code(language));
        if (err == ESP_OK) {
            err = nvs_commit(nvs);
        }
        nvs_close(nvs);
    }
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "language not kept: %s", esp_err_to_name(err));
        return false;
    }
    s_chosen = language;
    ESP_LOGI(kTag, "language %s", Code(language));
    return true;
}

}  // namespace language
