// The language FolloUp speaks, one setting for the glass, the setup page and the summaries (APP_ARCHITECTURE §13).
//
// CHOSEN AND SHOWN. The chosen language is the one NVS keeps, English when it keeps none; the shown one is the one the
// glass's words are read in. They differ only between a choice and the redraw that follows it, which waits while a
// recording, a sheet, a dialog or a wait (Format SD, Archive, Scan files) is up, or a toast's outcome stands.

#pragma once

#include <cstdint>
#include <string_view>

namespace language {

enum class Language : uint8_t { kEnglish, kChinese };
inline constexpr int kLanguageCount = 2;

// Each language as strings.json and NVS name it, in strings.json's order.
inline constexpr const char *kCodes[kLanguageCount] = {"en", "zh_CN"};

constexpr const char *Code(Language language)
{
    return kCodes[static_cast<int>(language)];
}

// Leaves `out` alone and returns false for a code that is none of them, nullptr included.
constexpr bool FromCode(const char *code, Language *out)
{
    for (int i = 0; code != nullptr && i < kLanguageCount; ++i) {
        if (std::string_view(code) == kCodes[i]) {
            *out = static_cast<Language>(i);
            return true;
        }
    }
    return false;
}

// Reads the chosen language from NVS and shows it. Once at boot, under LVGL's lock, after NVS is up and before anything
// is drawn.
void Init();

// From any task.
Language Chosen();
// Keeps `language` in NVS. False, and nothing changes, when NVS refuses the write; true with no write when it is already
// the chosen one. From a task whose stack is in internal RAM, as any flash write.
bool Choose(Language language);

// Reads the glass's words in `language` from now on. Under LVGL's lock; the caller then draws them again
// (router::Rebuild).
void Show(Language language);
Language Shown();

}  // namespace language
