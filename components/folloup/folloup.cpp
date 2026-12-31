// folloup — FolloUp's own screens. Install() registers what the feature does with app_hooks; the shell names no feature.

#include <cstdio>
#include <cstring>

#include "app_hooks.h"
#include "archive_news.h"
#include "details.h"
#include "esp_log.h"
#include "followups.h"
#include "home.h"
#include "network_details.h"
// The live model is installed wherever the ported services' headers are found: the device's, and on the host their
// stand-ins (tests/host/stubs/services), which folloup_lvgl_test builds this file over (FOLLOUP_UI_PORT §19).
#if __has_include("recording_archive_service.h")
#include "index_bench.h"
#include "live_model.h"
#include "live_sleep.h"
#include "live_voice.h"
#include "mic_bench.h"
#include "page_bench.h"
#include "wake_bench.h"
#define FOLLOUP_LIVE_MODEL 1
#endif
#include "auto_sleep.h"
#include "hands_free.h"
#include "lock_screen.h"
#include "lvgl_display.h"
#include "notes.h"
#include "power_off.h"
#include "record.h"
#include "router/router.h"
#include "settings.h"
#include "summary.h"
#include "time_page.h"
#include "todos.h"
#include "vibe.h"
#include "welcome.h"
#include "wifi.h"

namespace folloup {
namespace {

constexpr const char *kTag = "folloup";

// Follow-ups, Summary, Vibe check, Notes and To-dos are routes, `followups`, `summary`, `vibe-check`, `notes` and `todos`, which Home's five rows open once they are registered;
// `details` takes a recording's id, and the Open action of Follow-ups, Notes and To-dos pushes it; `settings`, `settings.wifi` and `settings.time` are the footer's Settings, Wi-Fi and Time tiles'; `settings.wifi.network` is the page the Wi-Fi list opens on the network in use; `welcome` is Settings' Setup guide's
// and the first run's (FOLLOUP_UI_PORT §2). A kBoardUp step, before anything is drawn: the routes are reachable by the time Home is (APP_ARCHITECTURE §3).
constexpr router::Route kRoutes[] = {{"followups", router::NoParam<followups::Make>},
                                     {"summary", router::NoParam<summary::Make>},
                                     {"vibe-check", router::NoParam<vibe::Make>},
                                     {"notes", router::NoParam<notes::Make>},
                                     {"todos", router::NoParam<todos::Make>},
                                     {"details", details::Make},
                                     {"settings", router::NoParam<settings::Make>},
                                     {"settings.wifi", router::NoParam<wifi::Make>},
                                     {"settings.wifi.network", router::NoParam<network_details::Make>},
                                     {"settings.time", router::NoParam<time_page::Make>},
                                     {"welcome", router::NoParam<welcome::Make>}};

void AddRoutes()
{
    if (router::AddRoutes({kRoutes, sizeof(kRoutes) / sizeof(kRoutes[0])}) != ESP_OK) {
        ESP_LOGE(kTag, "FolloUp's routes were refused: Home's rows open nothing");
    }
}

// The bench word `route <id> [param]` pushes one of the routes above, `route back` pops the screen on top and
// `route home` goes back to Home, so the stress walk opens every screen with no key map (RENDER_PERF §9). Each answers
// with the stack's depth after it.
struct RouteAsk {
    char id[48];
    char param[64];
};

// The words not yet run, oldest first, under LVGL's lock: LVGL runs its async calls newest first, so one call drains
// them in the order they came.
constexpr size_t kRouteQueue = 4;
RouteAsk s_route_queue[kRouteQueue];
size_t s_route_count = 0;

// On LVGL's task, as a key's press would run it: a screen is built on LVGL's 8 KB stack, never the console's 4 KB.
// While a format, an Archive or a Scan files runs it is dropped, `busy`: nothing leaves Settings until the outcome
// (FOLLOUP_UI_PORT §19).
void RunRoutes(void *)
{
    for (size_t i = 0; i < s_route_count; ++i) {
        const RouteAsk &ask = s_route_queue[i];
        esp_err_t err = ESP_OK;
        if (NothingResponds()) {
            std::printf("@route %s busy\n", ask.id);
            continue;
        }
        if (std::strcmp(ask.id, "back") == 0) {
            router::Pop();
        } else if (std::strcmp(ask.id, "home") == 0) {
            router::PopToRoot();
        } else {
            err = router::PushRoute(ask.id, ask.param[0] != '\0' ? ask.param : nullptr);
        }
        std::printf("@route %s %s depth=%u\n", ask.id, err == ESP_OK ? "ok" : esp_err_to_name(err),
                    static_cast<unsigned>(router::Depth()));
    }
    s_route_count = 0;
}

// Splits `<id> [param]`: false for no id, or a part too long for its buffer.
bool ParseRoute(const char *arg, RouteAsk *ask)
{
    if (arg == nullptr) {
        return false;
    }
    const char *space = std::strchr(arg, ' ');
    const size_t n = space != nullptr ? static_cast<size_t>(space - arg) : std::strlen(arg);
    if (n == 0 || n >= sizeof(ask->id)) {
        return false;
    }
    std::memcpy(ask->id, arg, n);
    ask->id[n] = '\0';
    const char *param = space != nullptr ? space + 1 : "";
    while (*param == ' ') {
        ++param;
    }
    if (std::strlen(param) >= sizeof(ask->param)) {
        return false;
    }
    std::strcpy(ask->param, param);
    return true;
}

void ConsoleRoute(const char *arg)
{
    RouteAsk ask = {};
    if (!ParseRoute(arg, &ask)) {
        std::printf("@route usage: route <id> [param] | back | home\n");
        return;
    }
    bool queued = false;
    if (lvgl_display::Lock()) {
        if (s_route_count < kRouteQueue &&
            (s_route_count > 0 || lv_async_call(RunRoutes, nullptr) == LV_RESULT_OK)) {
            s_route_queue[s_route_count++] = ask;
            queued = true;
        }
        lvgl_display::Unlock();
    }
    if (!queued) {
        std::printf("@route %s busy\n", ask.id);
    }
}

}  // namespace

void Install()
{
    app_hooks::OnBoot(app_hooks::Phase::kBoardUp, AddRoutes);
    app_hooks::OnConsoleWord("route", ConsoleRoute);
    app_hooks::OnHomeBuilt(home::Build);
    app_hooks::OnHomeEntered(home::Enter);
    // The first run shows Welcome instead of Home: Home's first entry is inside the shell's SetRoot, before the first refresh (FOLLOUP_UI_PORT §18).
    app_hooks::OnHomeEntered(welcome::OpenAtFirstEntry);
    record::Install();
    power_off::Install();
    auto_sleep::Install();
    lock_screen::Install();
    hands_free::Install();  // "Hey Sticky" starts a recording (FOLLOUP_UI_PORT §20)
    archive_news::Install();  // "Archive older recordings in Settings." (APP_ARCHITECTURE §12)
#ifdef FOLLOUP_LIVE_MODEL
    live_model::Install();
    live_sleep::Install();  // slice 6: auto-sleep's board side (FOLLOUP_UI_PORT §19)
    live_voice::Install();  // Mic and Wake word kept, the listener (FOLLOUP_UI_PORT §20)
    mic_bench::Install();   // slice 3: the bench word `mic`, on the device with the live model (FOLLOUP_UI_PORT §19)
    wake_bench::Install();  // the bench word `wake`, the wake word's trial (FOLLOUP_UI_PORT §20)
#ifdef CONFIG_FOLLOUP_BENCH_PAGE_WORD
    page_bench::Install();  // the bench build's word `page`, the setup page's time writes (FOLLOUP_UI_PORT §19)
#endif
#ifdef CONFIG_FOLLOUP_BENCH_INDEX_WORD
    index_bench::Install();  // the bench build's word `index`, the archive's checks and moves (APP_ARCHITECTURE §12)
#endif
#endif
}

}  // namespace folloup
