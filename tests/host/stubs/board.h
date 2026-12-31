// A stand-in for the board component's board.h, for the host tests: lvgl_display.h names its Display type, and the
// storage service holds the shared SPI bus — a test that compiles storage_service.cpp defines the two lock calls; the
// live model reads whether USB is plugged in and turns the board off — live_model_test defines UsbPresent, PowerOff and
// EnterDeepSleep; live_sleep_test defines UsbPresent and LightSleepUntilOk.
#pragma once
#include "esp_err.h"
namespace board {
struct Display {};
void LockSharedBus();
void UnlockSharedBus();
bool UsbPresent();
esp_err_t PowerTouch(bool on);  // input_lvgl_test defines it and TouchBus
void *TouchBus();
esp_err_t PowerOff();
esp_err_t EnterDeepSleep(bool keep_panel_powered = false);
esp_err_t LightSleepUntilOk();
}  // namespace board
