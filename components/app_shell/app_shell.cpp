#include "app_shell.h"

#include "app_hooks.h"
#include "board.h"
#include "devices.h"
#include "language/language.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "ui.h"
#include "esp_app_desc.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "screen_home.h"

namespace app_shell {
namespace {

constexpr const char *kTag = "app_shell";

// Internal RAM after a boot phase, as Byte 90's heap line: internal RAM is the scarce one and one buffer needs one
// block, so the largest free block is logged beside the total, and the low since boot places a dip by phase
// (APP_ARCHITECTURE §11).
void LogMemory(const char *after)
{
    ESP_LOGI(kTag, "heap after %s: internal %u B free, largest block %u B, least %u B; PSRAM %u B free", after,
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)));
}

void LogIdentity()
{
    const esp_app_desc_t *app = esp_app_get_description();
    ESP_LOGI(kTag, "%s %s, ESP-IDF %s", app->project_name, app->version, app->idf_ver);
}

// The devices on the sensor bus, before the glass: the SHT40 gives the SSD2677 its waveform temperature.
void StartDevices()
{
    ESP_ERROR_CHECK(devices::Init());
}

// The first frame: the chosen language, ui's fonts and styles, the router, then home as its root — under lvgl_display's lock,
// once the display and the buttons are up, and drawn as one full refresh (APP_ARCHITECTURE §3, §7).
void FirstScreen()
{
    language::Init();
    ESP_ERROR_CHECK(ui::Start());
    ESP_ERROR_CHECK(router::Init());
    lvgl_display::SetOkKeyHook(router::OkKeyChanged);  // OK's key-down and key-up, which LVGL's own read shows only at the release (router.h)
    ESP_ERROR_CHECK(router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)));
}

// A widget's cue, as the buzzer's sound word: the glass's controls ask by event, and only the shell knows the buzzer plays
// them (FEEDBACK §10).
void PlayCue(lvgl_display::Cue cue)
{
    switch (cue) {
    case lvgl_display::Cue::kAtEnd: devices::Play(devices::sound::Word::kAtEnd); break;
    case lvgl_display::Cue::kSuccess: devices::Play(devices::sound::Word::kSuccess); break;
    case lvgl_display::Cue::kError: devices::Play(devices::sound::Word::kError); break;
    case lvgl_display::Cue::kRecordingStart: devices::Play(devices::sound::Word::kRecordingStart); break;
    case lvgl_display::Cue::kRecordingStop: devices::Play(devices::sound::Word::kRecordingStop); break;
    case lvgl_display::Cue::kLock: devices::Play(devices::sound::Word::kLock); break;
    case lvgl_display::Cue::kUnlock: devices::Play(devices::sound::Word::kUnlock); break;
    case lvgl_display::Cue::kComplete: devices::Play(devices::sound::Word::kComplete); break;
    }
}

bool ReadRoomTemperature(float *celsius)
{
    devices::Ambient ambient;
    if (devices::ReadAmbient(&ambient) != ESP_OK) {
        return false;
    }
    *celsius = ambient.temperature_c;
    return true;
}

// Brings the glass up on either controller, starts LVGL on it and shows home. A display that does not come up stops
// the boot: the product is its screen.
void StartUi()
{
    devices::Ambient ambient;
    const bool have_ambient = devices::ReadAmbient(&ambient) == ESP_OK;
    board::Display display{};
    ESP_ERROR_CHECK(board::InitDisplay(&display, have_ambient ? &ambient.temperature_c : nullptr));

    // Home is the first frame the glass shows, drawn full (STICKY_EPAPER_WAVEFORMS §3.7).
    bool touch_ok = false;
    ESP_ERROR_CHECK(lvgl_display::Start(display, &touch_ok, FirstScreen));
    lvgl_display::SetPressFeedback(devices::Tick);
    lvgl_display::SetCuePlayer(PlayCue);
    lvgl_display::SetTemperatureSource(ReadRoomTemperature);
}

}  // namespace

void Install()
{
    // The core's own boot steps register here, first, so they lead each phase.
    app_hooks::OnBoot(app_hooks::Phase::kBoardUp, StartDevices);
    app_hooks::OnBoot(app_hooks::Phase::kLate, LogIdentity);
}

void Run()
{
    app_hooks::Seal();

    // A board that does not come up stops the boot here, with the error in the log.
    ESP_ERROR_CHECK(board::Init());
    app_hooks::RunBoot(app_hooks::Phase::kBoardUp);
    LogMemory("the board");

    StartUi();
    LogMemory("the glass");

    app_hooks::RunBoot(app_hooks::Phase::kReady);
    LogMemory("the services");
    app_hooks::RunBoot(app_hooks::Phase::kLate);
    LogMemory("the boot");
    ESP_LOGI(kTag, "main task stack: %u B never used", static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
}

}  // namespace app_shell
