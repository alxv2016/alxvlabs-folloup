// The live Gemini (live_gemini.h). The service's events arrive on the task that changed its state — the check's own,
// Wi-Fi's event task or the console's — and draw nothing there: each asks LVGL's next pass (lv_async_call), which
// reads the service's state as it is then, on LVGL's own stack under the display's lock, and hands the star to the bar
// when it changed. Two events built on two tasks may arrive in either order, so the pass never trusts an event's own
// snapshot. The same pass raises the key's news (model.h's KeyNews) from the state it reads, against what it last saw: a key stored or erased, or refused by Google.

#include "live_gemini.h"

#include <cstring>
#include <string>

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

// The key's news, under the display's lock: the record Settings reads, the hook that asks Settings to tell it, and
// what the last pass saw of the key (a key stored, the service's count of stores, a key refused).
bool (*s_news_hook)() = nullptr;
KeyNews s_news = {KeyNewsKind::kNone, 0, true};
bool s_configured = false;
uint32_t s_stores = 0;
bool s_refused = false;

// On LVGL's task, under the display's lock: the key as the service holds it now, against what the last pass saw. A refusal outranks a store that came with it, since it is the news of the key
// that stands; a refusal is news again for a key stored again or after Wi-Fi joined (the service clears it at each).
void ShowKeyNews()
{
    const gemini_service::Snapshot snapshot = gemini_service::GetSnapshot();
    const bool configured = snapshot.settings.configured;
    const bool refused = snapshot.runtime.key_refused;
    // A store since the last pass, the first or one over a key stored, that still stands.
    const bool stored = configured && snapshot.settings.stores != s_stores;
    s_stores = snapshot.settings.stores;
    if (stored) {
        s_refused = false;
    }
    KeyNewsKind kind = KeyNewsKind::kNone;
    if (refused && !s_refused) {
        kind = KeyNewsKind::kRefused;
    } else if (configured && (!s_configured || stored)) {
        kind = KeyNewsKind::kSaved;
    } else if (!configured && s_configured) {
        kind = KeyNewsKind::kDeleted;
    }
    // A refusal that stood and has cleared (Wi-Fi joined again, the key checked again): one still held is no longer true.
    const bool cleared = s_refused && !refused;
    s_configured = configured;
    s_refused = refused;
    if (kind == KeyNewsKind::kNone) {
        if (cleared && s_news.kind == KeyNewsKind::kRefused) {
            s_news.told = true;
        }
        return;
    }
    s_news = {kind, s_news.generation + 1, false};
    const bool held = s_news_hook != nullptr && s_news_hook();
    // Told only on Settings, on top: a saved or a deleted Settings neither told nor held there (behind a toast, the lock screen's news, the unlock
    // sound or a press still at work) is dropped here, and a refusal waits for it.
    if (kind != KeyNewsKind::kRefused && !held) {
        s_news.told = true;
    }
}

// On LVGL's task, under the display's lock. The flag is cleared before the read, so an event after the read asks for
// another pass.
void Draw(void *)
{
    s_draw_due = false;
    ShowStar();
    ShowKeyNews();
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

KeyNews News()
{
    return s_news;
}

void MarkNewsTold()
{
    s_news.told = true;
}

void CatchUp()
{
    ShowStar();
    ShowKeyNews();
}

void Start(void (*bar)(bool star), bool (*news)())
{
    if (lvgl_display::Lock()) {
        s_bar = bar;
        s_news_hook = news;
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
        // A key stored at the boot, or a refusal standing, is no news: what a pass sees from here on is measured against this.
        const gemini_service::Snapshot snapshot = gemini_service::GetSnapshot();
        s_configured = snapshot.settings.configured;
        s_stores = snapshot.settings.stores;
        s_refused = snapshot.runtime.key_refused;
        s_news = {KeyNewsKind::kNone, s_news.generation, true};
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
