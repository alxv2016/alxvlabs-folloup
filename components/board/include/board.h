// The board's bring-up: the power latch first, then idle levels, the buses and the devices on them, in the order the
// hardware spec gives (STICKY_HARDWARE_SPECS §7) and Seeed's drivers follow. app_shell calls Init() first in Run(); a
// feature never brings hardware up itself (APP_ARCHITECTURE §2).

#pragma once

#include "driver/i2c_master.h"
#include "epaper.h"
#include "esp_err.h"

namespace board {

// Holds power on, tests the free PSRAM, sets every shared-bus line idle, and brings up SPI2 (the panel and the card),
// both I2C buses, the charger and the power-input sense. Returns the first error; a failed PSRAM test lets the power
// go and aborts instead.
esp_err_t Init();

i2c_master_bus_handle_t SensorBus();  // BQ27220, PCF8563, LSM6DS3TR-C, SHT40 (STICKY_HARDWARE_SPECS §4.1)
i2c_master_bus_handle_t TouchBus();   // GT911

// SPI2 is shared by the panel and the card: hold this for a whole transaction on it (STICKY_HARDWARE_SPECS §1.2).
void LockSharedBus();
void UnlockSharedBus();

// --- The glass -------------------------------------------------------------------------------------------------

struct Display {
    epaper::Panel *panel = nullptr;  // owned by board, for the firmware's lifetime
    bool ssd2677 = false;            // V2.0; false is the SSD1677 of V1.0 (STICKY_HARDWARE_SPECS §4.5)
};

// Powers the panel, puts it on SPI2, reads the controller's ID and creates its driver — ssd2677 or ssd1677.
// `ambient_c`, when given, is the SSD2677's waveform temperature, so it never reads its own sensor.
esp_err_t InitDisplay(Display *out, const float *ambient_c);

// --- Touch power ----------------------------------------------------------------------------------------------

esp_err_t PowerTouch(bool on);

// --- Charging and power input (STICKY_HARDWARE_SPECS §5.4) -----------------------------------------------------

esp_err_t SetChargingEnabled(bool enabled);
bool ChargingEnabled();
bool ChargeStatusLow();     // the BQ25616's STAT, raw: low while charging
int PowerInputMillivolts(); // GPIO9, VIN halved; -1 when unread
bool UsbPresent();

// --- Leaving (STICKY_HARDWARE_SPECS §5.3, §6; Seeed's sequences) ---------------------------------------------------

// Deep sleep with every output held, woken by the AI/OK, UP or DOWN button; the panel unpowered unless
// `keep_panel_powered` — for a panel whose own sleep failed. Returns only on failure.
esp_err_t EnterDeepSleep(bool keep_panel_powered = false);

// Releases the power latch. On battery the rail falls and this never returns; on USB it restarts the chip, and
// anything else returns ESP_ERR_TIMEOUT with the board still powered.
esp_err_t PowerOff();

// Light sleep until OK (the AI/OK button, GPIO4) is pressed — and only OK: UP, DOWN and touch wake nothing
// (STICKY_HARDWARE_SPECS §6.4). Every output keeps its level through it, the latch high. Blocks the calling task for the
// whole sleep, so it is called from a task of its own whose stack is in internal RAM (xTaskCreate's), never one made with
// a PSRAM stack: esp_light_sleep_start() refuses that with ESP_ERR_NOT_ALLOWED.
//
// The caller has, before (STICKY_HARDWARE_SPECS §6.5): silenced the buzzer (devices::Silence(), then 10 ms); put the panel
// to sleep and held the glass (lvgl_display::SleepPanel, HoldGlass); taken LVGL's lock and stopped its tick
// (lvgl_display::SuspendTick), whose periodic esp_timer would replay every tick of the sleep on the wake; and held the
// touch bus (lvgl_display::HoldTouch). The sensor bus has no lock: a gauge or clock read the sleep cuts is an open item
// (STICKY_HARDWARE_SPECS §10). After, it restarts the GT911 (lvgl_display::RestartTouch) and releases the glass; Wi-Fi
// is down after the sleep and the station reconnects by its own loop.
//
// Takes the shared bus lock for the sleep (at most 2 s to get it). Returns once OK is up again, or 2 s after the wake, so
// the input watcher sees the waking press while the caller still swallows it. An error — the lock not got, OK held for
// 5 s, the wake source or the sleep refused — leaves the sleep configuration as it was and the chip awake; the caller
// does not retry in a loop.
esp_err_t LightSleepUntilOk();

}  // namespace board
