// folloup — FolloUp's own screens. Install() registers what the feature does with app_hooks; the shell names no feature.

#include <cstring>

#include "app_hooks.h"
#include "esp_log.h"
#include "followups.h"
#include "home.h"
#include "lvgl_display.h"
#include "mock_model.h"
#include "router/router.h"
#include "sticky.h"

namespace folloup {
namespace {

constexpr const char *kTag = "folloup";

// Follow-ups is a route, `followups`, which Home's first row opens once it is registered (FOLLOUP_UI_PORT §2). A kBoardUp step, before anything
// is drawn: the route is reachable by the time Home is (APP_ARCHITECTURE §3).
constexpr router::Route kRoutes[] = {{"followups", router::NoParam<followups::Make>}};

void AddRoutes()
{
    if (router::AddRoutes({kRoutes, sizeof(kRoutes) / sizeof(kRoutes[0])}) != ESP_OK) {
        ESP_LOGE(kTag, "FolloUp's routes were refused: Home's rows open nothing");
    }
}

struct HomeWord {
    const char *word;
    Variant variant;
};
constexpr HomeWord kHomeWords[] = {{"p1", Variant::kP1}, {"p2", Variant::kP2}, {"p3", Variant::kP3}, {"e", Variant::kE}, {"n", Variant::kN}};
struct FollowWord {
    const char *word;
    FollowupsVariant variant;
};
constexpr FollowWord kFollowWords[] = {{"f1", FollowupsVariant::kF1}, {"f2", FollowupsVariant::kF2}, {"f3", FollowupsVariant::kF3},
                                       {"f4", FollowupsVariant::kF4}};
struct NoteWord {
    const char *word;
    StickyVariant variant;
};
constexpr NoteWord kNoteWords[] = {{"s1", StickyVariant::kS1}, {"s2", StickyVariant::kS2}, {"s3", StickyVariant::kS3},
                                   {"s4", StickyVariant::kS4}, {"s5", StickyVariant::kS5}, {"s6", StickyVariant::kS6}};

bool Is(const char *arg, const char *word)
{
    return arg != nullptr && std::strcmp(arg, word) == 0;
}

// Runs `show` under the display's lock; when the lock is not taken it logs that and shows nothing.
template <typename Show>
void Locked(const char *word, Show show)
{
    if (!lvgl_display::Lock()) {
        ESP_LOGW(kTag, "mock: the display's lock was not taken; %s not shown", word);
        return;
    }
    show();
    lvgl_display::Unlock();
}

// The bench word `mock p1|p2|p3|e|n|f1|f2|f3|f4|s1|s2|s3|s4|s5|s6`: shows Home, Follow-ups or the Sticky in one of the mock model's variants, so the
// glass can be photographed in each. Goes with the mock model when the logic is ported (FOLLOUP_UI_PORT §4).
void ConsoleMock(const char *arg)
{
    for (const HomeWord &h : kHomeWords) {
        if (Is(arg, h.word)) {
            Locked(h.word, [&] {
                Use(h.variant);
                sticky::Close();  // a card up belongs to the screen it stands on
                router::PopToRoot();
                home::Apply(Home(), Status());
            });
            return;
        }
    }
    for (const FollowWord &f : kFollowWords) {
        if (Is(arg, f.word)) {
            Locked(f.word, [&] {
                Use(f.variant);
                sticky::Close();
                router::PopToRoot();  // Follow-ups is built afresh from the variant
                router::PushRoute("followups");
            });
            return;
        }
    }
    for (const NoteWord &n : kNoteWords) {
        if (Is(arg, n.word)) {
            Locked(n.word, [&] {
                sticky::Close();
                Use(n.variant);
                sticky::Open();
            });
            return;
        }
    }
    ESP_LOGW(kTag, "mock: unknown variant \"%s\" (try: mock p1|p2|p3|e|n|f1|f2|f3|f4|s1|s2|s3|s4|s5|s6)", arg != nullptr ? arg : "");
}

}  // namespace

void Install()
{
    app_hooks::OnBoot(app_hooks::Phase::kBoardUp, AddRoutes);
    app_hooks::OnHomeBuilt(home::Build);
    app_hooks::OnHomeEntered(home::Enter);
    app_hooks::OnConsoleWord("mock", ConsoleMock);
}

}  // namespace folloup
