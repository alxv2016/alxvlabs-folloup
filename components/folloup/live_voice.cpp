#include "live_voice.h"

#include "app_hooks.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "microphone_service.h"
#include "model.h"
#include "nvs.h"
#include "wake_word.h"

namespace folloup::live_voice {
namespace {

constexpr const char *kTag = "folloup_voice";
// NVS, beside the time zone's and Wi-Fi's: one byte each, 1 on and 0 off; a key never written keeps a new Sticky's on.
constexpr const char *kNamespace = "voice";
constexpr const char *kMicKey = "mic";
constexpr const char *kWakeKey = "wake";

void ReadKey(nvs_handle_t handle, const char *key, bool *value)
{
    uint8_t stored = 0;
    if (nvs_get_u8(handle, key, &stored) == ESP_OK) {
        *value = stored != 0;
    }
}

void Load(VoiceData *data)
{
    nvs_handle_t handle;
    if (nvs_open(kNamespace, NVS_READONLY, &handle) == ESP_OK) {  // none yet: a new Sticky's
        ReadKey(handle, kMicKey, &data->mic);
        ReadKey(handle, kWakeKey, &data->wake_word);
        nvs_close(handle);
    }
    ESP_LOGI(kTag, "voice: mic %s, wake word %s (\"%s\"%s)", data->mic ? "on" : "off", data->wake_word ? "on" : "off",
             wake_word::Phrase(), wake_word::Available() ? "" : ", no model in this build");
}

// From Settings' toggle, on LVGL's task, whose stack is internal: NVS writes to flash (APP_ARCHITECTURE §11).
// Only the flipped setting's key is written, so a refused write leaves both kept values as they were.
bool Store(VoiceSetting which, bool on)
{
    nvs_handle_t handle;
    esp_err_t err = nvs_open(kNamespace, NVS_READWRITE, &handle);
    if (err == ESP_OK) {
        err = nvs_set_u8(handle, which == VoiceSetting::kMic ? kMicKey : kWakeKey, on ? 1 : 0);
        if (err == ESP_OK) {
            err = nvs_commit(handle);
        }
        nvs_close(handle);
    }
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "voice: not kept: %s", esp_err_to_name(err));
    }
    return err == ESP_OK;
}

// The longest a hold waits for the listener to let the microphone go, on LVGL's task. Listening, it lets go within one
// 20 ms block and microphone_service's Disable; just started, it first finishes Enable, the detector's start and the
// 200 ms settle, which it cannot leave early (FOLLOUP_UI_PORT §20).
constexpr uint32_t kReleaseWaitMs = 400;
constexpr uint32_t kReleasePollMs = 5;

bool Listen(bool want)
{
    if (!want) {
        wake_word::StopListening();  // the poll's stop: nobody waits for the microphone, so neither does it
        return true;
    }
    return wake_word::StartListening();
}

// A hold's stop returns once the microphone is free, so the recorder's Enable finds its one claim open. Past the cap
// the recorder is refused and the hold says it could not record; the log says why.
void Release()
{
    wake_word::StopListening();
    uint32_t waited = 0;
    for (; wake_word::MicHeld() && waited < kReleaseWaitMs; waited += kReleasePollMs) {
        vTaskDelay(pdMS_TO_TICKS(kReleasePollMs));
    }
    if (wake_word::MicHeld()) {
        ESP_LOGW(kTag, "the wake word kept the microphone past %u ms", static_cast<unsigned>(kReleaseWaitMs));
    } else {
        ESP_LOGI(kTag, "the wake word let the microphone go in about %u ms", static_cast<unsigned>(waited));  // the walk reads it
    }
}

bool Heard()
{
    return wake_word::TakeHeard();
}

uint16_t Swing()
{
    return microphone_service::LastInputSwing();
}

constexpr LiveVoice kLiveVoice = {Load, Store, Listen, Heard, Swing, Release};

// NVS is up by kBoardUp (main initialises it before the shell runs), and nothing is drawn yet: the footers' first draw
// already shows Mic as kept.
void Start()
{
    SetLiveVoice(&kLiveVoice);
}

}  // namespace

void Install()
{
    app_hooks::OnBoot(app_hooks::Phase::kBoardUp, Start);
}

}  // namespace folloup::live_voice
