#include "app_hooks.h"

#include <array>
#include <cstring>

#include "esp_log.h"

namespace app_hooks {
namespace {

constexpr const char *kTag = "app_hooks";

struct BootStep {
    Phase phase;
    void (*step)();
};

std::array<BootStep, kMaxBootSteps> boot_steps{};
size_t boot_count = 0;
std::array<void (*)(lv_obj_t *), kMaxHomeBuilders> home_builders{};
size_t home_count = 0;
std::array<void (*)(), kMaxHomeEntered> home_entered{};
size_t entered_count = 0;
struct ConsoleWord {
    const char *word;
    void (*run)(const char *arg);
};
std::array<ConsoleWord, kMaxConsoleWords> console_words{};
size_t console_count = 0;
bool sealed = false;

// Whether a registration may still land: after Seal() the shell has read the tables.
bool Open(const char *what)
{
    if (sealed) {
        ESP_LOGE(kTag, "%s registered after Seal(): ignored — register from an Install()", what);
    }
    return !sealed;
}

}  // namespace

void OnBoot(Phase phase, void (*step)())
{
    if (step == nullptr || !Open("a boot step")) {
        return;
    }
    if (boot_count == boot_steps.size()) {
        ESP_LOGE(kTag, "boot steps full (%u): raise kMaxBootSteps", static_cast<unsigned>(boot_steps.size()));
        return;
    }
    boot_steps[boot_count++] = {phase, step};
}

void OnHomeBuilt(void (*build)(lv_obj_t *home))
{
    if (build == nullptr || !Open("a home builder")) {
        return;
    }
    if (home_count == home_builders.size()) {
        ESP_LOGE(kTag, "home builders full (%u): raise kMaxHomeBuilders",
                 static_cast<unsigned>(home_builders.size()));
        return;
    }
    home_builders[home_count++] = build;
}

void OnHomeEntered(void (*entered)())
{
    if (entered == nullptr || !Open("a home-entered step")) {
        return;
    }
    if (entered_count == home_entered.size()) {
        ESP_LOGE(kTag, "home-entered steps full (%u): raise kMaxHomeEntered", static_cast<unsigned>(home_entered.size()));
        return;
    }
    home_entered[entered_count++] = entered;
}

void OnConsoleWord(const char *word, void (*run)(const char *arg))
{
    if (word == nullptr || word[0] == '\0' || run == nullptr || !Open("a console word")) {
        return;
    }
    if (console_count == console_words.size()) {
        ESP_LOGE(kTag, "console words full (%u): raise kMaxConsoleWords", static_cast<unsigned>(console_words.size()));
        return;
    }
    console_words[console_count++] = {word, run};
}

void Seal()
{
    sealed = true;
}

void RunBoot(Phase phase)
{
    for (size_t i = 0; i < boot_count; ++i) {
        if (boot_steps[i].phase == phase) {
            boot_steps[i].step();
        }
    }
}

void BuildHome(lv_obj_t *home)
{
    for (size_t i = 0; i < home_count; ++i) {
        home_builders[i](home);
    }
}

void EnterHome()
{
    for (size_t i = 0; i < entered_count; ++i) {
        home_entered[i]();
    }
}

bool RunConsoleWord(const char *line)
{
    for (size_t i = 0; i < console_count; ++i) {
        const size_t n = std::strlen(console_words[i].word);
        if (std::strncmp(line, console_words[i].word, n) != 0) {
            continue;
        }
        if (line[n] == '\0') {
            console_words[i].run(nullptr);
            return true;
        }
        if (line[n] == ' ') {
            const char *arg = line + n + 1;
            console_words[i].run(arg[0] != '\0' ? arg : nullptr);
            return true;
        }
    }
    return false;
}

size_t ConsoleWordCount()
{
    return console_count;
}

const char *ConsoleWord(size_t index)
{
    return index < console_count ? console_words[index].word : nullptr;
}

}  // namespace app_hooks
