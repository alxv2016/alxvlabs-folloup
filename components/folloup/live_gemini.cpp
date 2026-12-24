// The live Gemini (live_gemini.h). The service's events arrive on the task that changed its state — the check's own,
// Wi-Fi's event task or the console's — and draw nothing there: each asks LVGL's next pass (lv_async_call), which
// reads the service's state as it is then, on LVGL's own stack under the display's lock, and hands the star to the bar
// when it changed. Two events built on two tasks may arrive in either order, so the pass never trusts an event's own
// snapshot.

#include "live_gemini.h"

#include <cstring>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "gemini_service.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "sdkconfig.h"

namespace folloup::live_gemini {
namespace {

constexpr const char *kTag = "live_gemini";

// Under the display's lock: the bar's callback, the star it last took, and whether a pass is already asked for.
void (*s_bar)(bool) = nullptr;
bool s_star = false;
bool s_draw_due = false;

// The old status bar's rule: Gemini ready and Wi-Fi joined.
bool Star(const gemini_service::RuntimeSnapshot &runtime)
{
    return runtime.ready && runtime.network_connected;
}

// Under the display's lock: the service's state read as it is now, and the star handed to the bar when it changed.
void ShowStar()
{
    const bool star = Star(gemini_service::GetSnapshot().runtime);
    if (star != s_star) {
        s_star = star;
        if (s_bar != nullptr) {
            s_bar(star);
        }
    }
}

// On LVGL's task, under the display's lock. The flag is cleared before the read, so an event after the read asks for
// another pass.
void Draw(void *)
{
    s_draw_due = false;
    ShowStar();
}

// If LVGL refuses the call, the star waits for the service's next event.
void OnEvent(const gemini_service::Event &, void *)
{
    if (!lvgl_display::Lock()) {
        return;
    }
    if (!s_draw_due && lv_async_call(Draw, nullptr) == LV_RESULT_OK) {
        s_draw_due = true;
    }
    lvgl_display::Unlock();
}

const char *CheckName(const gemini_service::RuntimeSnapshot &runtime)
{
    if (runtime.request_in_flight) {
        return "running";
    }
    if (!runtime.auth_checked) {
        return "none";
    }
    return runtime.authenticated ? "accepted" : "failed";
}

#ifdef CONFIG_FOLLOUP_BENCH_GEMINI_KEY
constexpr const char *kWords = "gemini, gemini check, gemini key <key>, gemini forget";

// The bench words that take or erase the key: their answers name the outcome, never the key.
bool BenchWord(const char *arg)
{
    if (std::strncmp(arg, "key", 3) == 0 && (arg[3] == '\0' || arg[3] == ' ')) {
        switch (gemini_service::SetApiKey(arg[3] == ' ' ? arg + 4 : "")) {
        case gemini_service::KeyResult::kStored:
            ESP_LOGI(kTag, "gemini: key saved");
            break;
        case gemini_service::KeyResult::kRefused:
            ESP_LOGW(kTag, "gemini: key refused: not 1 to %u characters of printable ASCII with no space",
                     static_cast<unsigned>(gemini_service::kApiKeyMax));
            break;
        case gemini_service::KeyResult::kNotStored:
            ESP_LOGE(kTag, "gemini: key not saved: NVS refused it");
            break;
        }
        // The console's stack carries the save, its event and the check's start: its room left, for the bench.
        ESP_LOGI(kTag, "gemini: the console's stack has %u bytes never used",
                 static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
        return true;
    }
    if (std::strcmp(arg, "forget") == 0) {
        if (gemini_service::ClearStoredApiKey()) {
            ESP_LOGI(kTag, "gemini: key forgotten");
        } else {
            ESP_LOGE(kTag, "gemini: key not forgotten: NVS refused it");
        }
        return true;
    }
    return false;
}
#else
constexpr const char *kWords = "gemini, gemini check";

bool BenchWord(const char *)
{
    return false;
}
#endif

}  // namespace

void Start(void (*bar)(bool star))
{
    if (lvgl_display::Lock()) {
        s_bar = bar;
        s_star = false;
        if (s_bar != nullptr) {
            s_bar(false);
        }
        lvgl_display::Unlock();
    }
    gemini_service::SetEventHandler(OnEvent, nullptr);  // before Init, so its first event is heard
    if (const esp_err_t err = gemini_service::Init(); err != ESP_OK) {
        ESP_LOGE(kTag, "the Gemini service did not start: %s; the star stays off", esp_err_to_name(err));
        return;
    }
    // The state as it stands after Init, so a service already ready and joined shows the star without waiting for an
    // event; one sent meanwhile asks its own pass, which reads the same state. Its pending flag is left as it is.
    if (lvgl_display::Lock()) {
        ShowStar();
        lvgl_display::Unlock();
    }
}

void Console(const char *arg)
{
    if (arg == nullptr) {
        const gemini_service::Snapshot snapshot = gemini_service::GetSnapshot();
        const gemini_service::RuntimeSnapshot &runtime = snapshot.runtime;
        ESP_LOGI(kTag, "gemini: key=%s network=%d check=%s http=%d ready=%d star=%d model=%s error=%s",
                 snapshot.settings.configured ? "stored" : "none", runtime.network_connected ? 1 : 0,
                 CheckName(runtime), runtime.last_http_status, runtime.ready ? 1 : 0, Star(runtime) ? 1 : 0,
                 runtime.last_model_display_name.empty() ? "-" : runtime.last_model_display_name.c_str(),
                 runtime.last_error_code.empty() ? "-" : runtime.last_error_code.c_str());
        return;
    }
    if (std::strcmp(arg, "check") == 0) {
        ESP_LOGI(kTag, "gemini: check %s", gemini_service::BeginAuthentication() ? "started" : "not started");
        return;
    }
    if (BenchWord(arg)) {
        return;
    }
    // Never the line itself: in a build without the bench words, `gemini key …` lands here with the key in it.
    ESP_LOGW(kTag, "gemini: unknown word (try: %s)", kWords);
}

}  // namespace folloup::live_gemini
