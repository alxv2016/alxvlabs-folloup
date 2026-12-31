#include "live_sleep.h"

#include "auto_sleep.h"
#include "board.h"
#include "devices.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl_display.h"
#include "recording_archive_service.h"
#include "storage_service.h"
#include "timezone_service.h"
#include "wifi_service.h"

namespace folloup::live_sleep {
namespace {

constexpr const char *kTag = "folloup_sleep";
constexpr uint32_t kSilenceSettleMs = 10;  // the buzzer task's 1 ms steps: its duty 0 is out before the chip sleeps

// The LSM6DS3TR-C's acceleration in mg, as the earlier firmware's classifier took it.
bool ReadMg(float mg[3])
{
    devices::Motion motion;
    if (!devices::Found().imu || devices::ReadMotion(&motion) != ESP_OK) {
        return false;
    }
    for (int i = 0; i < 3; ++i) {
        mg[i] = motion.accel_g[i] * 1000.0f;
    }
    return true;
}

bool Usb()
{
    return board::UsbPresent();
}

// The earlier firmware's blockers that are the device's: a card write or format, SNTP setting the clock, and the
// access point on (its kWifiAccessPoint), which a light sleep would take off the air under a phone.
bool Busy()
{
    return storage_service::IsWriteBusy() ||
           storage_service::GetSnapshot().mode == storage_service::Mode::kFormatting ||
           timezone_service::IsSyncInProgress() || wifi_service::IsAccessPointOn();
}

// The panel is asleep and the glass held: the buzzer is stopped, LVGL's tick stops so the timer does not replay every
// period slept, the chip light-sleeps until OK, and touch, which the GT911 forgets in light sleep, is brought up again
// (STICKY_HARDWARE_SPECS §6.4, §6.5). The touch bus is held across the sleep; the sensor bus has no lock, and a gauge
// read cut by the sleep is an open item there. Wi-Fi drops in light sleep, and wifi_service's reconnect takes it up
// after the wake.
bool SleepChip()
{
    devices::Silence();
    vTaskDelay(pdMS_TO_TICKS(kSilenceSettleMs));
    if (lvgl_display::SuspendTick(true) != ESP_OK) {
        ESP_LOGE(kTag, "LVGL's tick not stopped: no light sleep");
        return false;
    }
    lvgl_display::HoldTouch(true);  // no GT911 read is cut by the sleep: board::LightSleepUntilOk's precondition
    const esp_err_t err = board::LightSleepUntilOk();
    lvgl_display::HoldTouch(false);
    if (lvgl_display::SuspendTick(false) != ESP_OK) {
        ESP_LOGE(kTag, "LVGL's tick not resumed");
    }
    // A card can be swapped while the chip sleeps, card detect reading in before and after: the archive's index is set
    // aside, so the next listing reads the card (APP_ARCHITECTURE §12). Also on a sleep given up after glitch wakes,
    // which slept too; on one never entered it costs one read of the card.
    recording_archive_service::InvalidateIndex();
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "light sleep not entered: %s", esp_err_to_name(err));
        return false;
    }
    if (lvgl_display::RestartTouch() != ESP_OK) {
        ESP_LOGE(kTag, "touch not restarted after light sleep: the keys still work");
    }
    return true;
}

constexpr auto_sleep::Device kDevice = {ReadMg, Usb, Busy, SleepChip};

}  // namespace

void Install()
{
    auto_sleep::SetDevice(&kDevice);
}

}  // namespace folloup::live_sleep
