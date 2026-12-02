// folloup — FolloUp's own screens. Install() registers what the feature does with app_hooks; the shell names no feature.

#include <cstring>

#include "app_hooks.h"
#include "esp_log.h"
#include "home.h"
#include "lvgl_display.h"
#include "mock_model.h"
#include "router/router.h"

namespace folloup {
namespace {

constexpr const char *kTag = "folloup";

// The bench word `mock p1|p2|p3|e|n`: shows Home in one of the mock model's variants, so the glass can be photographed in each. Goes with the
// mock model when the logic is ported (FOLLOUP_UI_PORT §4).
void ConsoleMock(const char *arg)
{
    struct Named {
        const char *word;
        Variant variant;
    };
    static constexpr Named kNamed[] = {{"p1", Variant::kP1}, {"p2", Variant::kP2}, {"p3", Variant::kP3},
                                       {"e", Variant::kE},   {"n", Variant::kN}};
    for (const Named &n : kNamed) {
        if (arg != nullptr && std::strcmp(arg, n.word) == 0) {
            if (!lvgl_display::Lock()) {
                ESP_LOGW(kTag, "mock: the display's lock was not taken; %s not shown", n.word);
                return;
            }
            Use(n.variant);
            router::PopToRoot();
            home::Apply(Home(), Status());
            lvgl_display::Unlock();
            return;
        }
    }
    ESP_LOGW(kTag, "mock: unknown variant \"%s\" (try: mock p1|p2|p3|e|n)", arg != nullptr ? arg : "");
}

}  // namespace

void Install()
{
    app_hooks::OnHomeBuilt(home::Build);
    app_hooks::OnHomeEntered(home::Enter);
    app_hooks::OnConsoleWord("mock", ConsoleMock);
}

}  // namespace folloup
