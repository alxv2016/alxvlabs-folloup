// Host test of auto-sleep's board side (components/folloup/live_sleep.cpp), on the computer with no board: the
// accelerometer, USB, the card, the clock's sync, the display and the light sleep are stand-ins the test sets, and the
// device table live_sleep gives auto-sleep (FOLLOUP_UI_PORT §19, Auto-sleep) is called as the poll calls it. It checks
// that the accelerometer is read in mg and not read without one; that busy is a card write, a format, a time sync or
// the access point on;
// and that the chip's sleep runs in order — the buzzer silenced, LVGL's tick stopped, the touch bus held across the
// light sleep and let go after it, the tick started again and touch restarted — and that a tick not stopped or a light
// sleep refused returns false with the tick and the touch bus let go (STICKY_HARDWARE_SPECS §6.4, §6.5).
// host-sources: components/folloup/live_sleep.cpp
// Build and run: bash tests/host/run.sh live_sleep

#include <cmath>
#include <cstdio>
#include <string>

#include "../../components/folloup/auto_sleep.h"
#include "../../components/folloup/live_sleep.h"
#include "board.h"
#include "devices.h"
#include "lvgl_display.h"
#include "storage_service.h"
#include "timezone_service.h"
#include "wifi_service.h"

namespace {

int s_failures = 0, s_checks = 0;

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}

// The stand-ins' state, and the steps the chip's sleep took, in order.
bool s_imu = true;
esp_err_t s_motion_err = ESP_OK;
float s_accel_g[3] = {0.01f, -0.02f, 1.0f};
int s_motion_reads = 0;
bool s_usb = false;
bool s_write_busy = false;
storage_service::Mode s_mode = storage_service::Mode::kAppMounted;
bool s_syncing = false;
bool s_access_point = false;
esp_err_t s_tick_err = ESP_OK;
esp_err_t s_sleep_err = ESP_OK;
bool s_touch_held = false;
std::string s_steps;
const folloup::auto_sleep::Device *s_device = nullptr;

}  // namespace

namespace devices {
Present Found()
{
    Present present;
    present.imu = s_imu;
    return present;
}
esp_err_t ReadMotion(Motion *out)
{
    ++s_motion_reads;
    for (int i = 0; i < 3; ++i) {
        out->accel_g[i] = s_accel_g[i];
    }
    return s_motion_err;
}
void Silence() { s_steps += "silence "; }
}  // namespace devices

namespace board {
bool UsbPresent() { return s_usb; }
esp_err_t LightSleepUntilOk()
{
    s_steps += s_touch_held ? "sleep(touch held) " : "sleep(touch free) ";
    return s_sleep_err;
}
}  // namespace board

namespace recording_archive_service {
void InvalidateIndex() { s_steps += "forget-index "; }
}  // namespace recording_archive_service

namespace storage_service {
bool IsWriteBusy() { return s_write_busy; }
Snapshot GetSnapshot()
{
    Snapshot snapshot{};
    snapshot.mode = s_mode;
    return snapshot;
}
}  // namespace storage_service

namespace timezone_service {
bool IsSyncInProgress() { return s_syncing; }
}  // namespace timezone_service

namespace wifi_service {
bool IsAccessPointOn() { return s_access_point; }
}  // namespace wifi_service

namespace lvgl_display {
esp_err_t SuspendTick(bool suspended)
{
    s_steps += suspended ? "tick-off " : "tick-on ";
    return suspended ? s_tick_err : ESP_OK;
}
void HoldTouch(bool held)
{
    s_touch_held = held;
    s_steps += held ? "hold-touch " : "free-touch ";
}
esp_err_t RestartTouch()
{
    s_steps += "restart-touch ";
    return ESP_OK;
}
}  // namespace lvgl_display

namespace folloup::auto_sleep {
void SetDevice(const Device *device) { s_device = device; }
}  // namespace folloup::auto_sleep

namespace {

void TestInstall()
{
    folloup::live_sleep::Install();
    Check(s_device != nullptr && s_device->read_mg != nullptr && s_device->usb != nullptr &&
              s_device->busy != nullptr && s_device->sleep_chip != nullptr,
          "Install gives auto-sleep the whole device table");
}

void TestAccelerometer()
{
    float mg[3] = {};
    Check(s_device->read_mg(mg), "an accelerometer that answers is read");
    Check(std::fabs(mg[0] - 10.0f) < 0.01f && std::fabs(mg[1] + 20.0f) < 0.01f && std::fabs(mg[2] - 1000.0f) < 0.01f,
          "in mg, as the earlier firmware's classifier took it");
    s_motion_err = ESP_FAIL;
    Check(!s_device->read_mg(mg), "a read that fails is no sample");
    s_motion_err = ESP_OK;
    s_imu = false;
    const int reads = s_motion_reads;
    Check(!s_device->read_mg(mg) && s_motion_reads == reads, "with no accelerometer found, nothing is read");
    s_imu = true;
}

void TestUsbAndBusy()
{
    Check(!s_device->usb(), "USB as the board reads it: out");
    s_usb = true;
    Check(s_device->usb(), "and in");
    s_usb = false;
    Check(!s_device->busy(), "a card mounted and idle, no sync: not busy");
    s_write_busy = true;
    Check(s_device->busy(), "a card write holds sleep off");
    s_write_busy = false;
    s_mode = storage_service::Mode::kFormatting;
    Check(s_device->busy(), "so does a format");
    s_mode = storage_service::Mode::kAppMounted;
    s_syncing = true;
    Check(s_device->busy(), "and a time sync");
    s_syncing = false;
    s_access_point = true;
    Check(s_device->busy(), "and the access point on: a light sleep would take it off the air under a phone");
    s_access_point = false;
    Check(!s_device->busy(), "the access point off: not busy again");
}

void TestChipSleeps()
{
    s_steps.clear();
    Check(s_device->sleep_chip(), "a light sleep entered and woken returns true");
    Check(s_steps == "silence tick-off hold-touch sleep(touch held) free-touch tick-on forget-index restart-touch ",
          "in order: silence, the tick off, the touch bus held across the sleep, then let go, the tick on, the "
          "archive asked to check the card, which may be another since the sleep, touch restarted — got: " + s_steps);
    Check(!s_touch_held, "the touch bus is let go after the wake");
}

void TestChipRefused()
{
    s_steps.clear();
    s_sleep_err = ESP_ERR_TIMEOUT;
    Check(!s_device->sleep_chip(), "a light sleep the board refuses returns false");
    Check(s_steps == "silence tick-off hold-touch sleep(touch held) free-touch tick-on forget-index ",
          "the touch bus let go, the tick on again and a check of the card asked for, since a sleep given up may have "
          "slept, and touch not restarted — got: " + s_steps);
    Check(!s_touch_held, "the touch bus is never left held");
    s_sleep_err = ESP_OK;

    s_steps.clear();
    s_tick_err = ESP_FAIL;
    Check(!s_device->sleep_chip(), "a tick that would not stop: no light sleep");
    Check(s_steps == "silence tick-off ", "nothing held, nothing slept — got: " + s_steps);
    s_tick_err = ESP_OK;
}

}  // namespace

int main()
{
    TestInstall();
    if (s_device == nullptr) {
        std::printf("live sleep: no device table\n");
        return 1;
    }
    TestAccelerometer();
    TestUsbAndBusy();
    TestChipSleeps();
    TestChipRefused();
    std::printf("live sleep: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
