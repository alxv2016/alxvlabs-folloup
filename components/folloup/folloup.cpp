// folloup — FolloUp's own screens. Install() registers what the feature does with app_hooks; the shell names no feature.

#include "app_hooks.h"
#include "details.h"
#include "esp_log.h"
#include "followups.h"
#include "home.h"
#include "network_details.h"
// The live model is installed wherever the ported services' headers are found: the device's, and on the host their
// stand-ins (tests/host/stubs/services), which folloup_lvgl_test builds this file over (FOLLOUP_UI_PORT §19).
#if __has_include("recording_archive_service.h")
#include "live_model.h"
#include "live_sleep.h"
#include "mic_bench.h"
#define FOLLOUP_LIVE_MODEL 1
#endif
#include "auto_sleep.h"
#include "lock_screen.h"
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

}  // namespace

void Install()
{
    app_hooks::OnBoot(app_hooks::Phase::kBoardUp, AddRoutes);
    app_hooks::OnHomeBuilt(home::Build);
    app_hooks::OnHomeEntered(home::Enter);
    // The first run shows Welcome instead of Home: Home's first entry is inside the shell's SetRoot, before the first refresh (FOLLOUP_UI_PORT §18).
    app_hooks::OnHomeEntered(welcome::OpenAtFirstEntry);
    record::Install();
    power_off::Install();
    auto_sleep::Install();
    lock_screen::Install();
#ifdef FOLLOUP_LIVE_MODEL
    live_model::Install();
    live_sleep::Install();  // slice 6: auto-sleep's board side (FOLLOUP_UI_PORT §19)
    mic_bench::Install();   // slice 3: the bench word `mic`, on the device with the live model (FOLLOUP_UI_PORT §19)
#endif
}

}  // namespace folloup
