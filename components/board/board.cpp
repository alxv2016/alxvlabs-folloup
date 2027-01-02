#include "board.h"

#include <cstdlib>
#include <initializer_list>

#include "board_config.h"
#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "driver/spi_master.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_check.h"
#include "esp_chip_info.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_psram.h"
#include "esp_rom_sys.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "psram_check.h"
#include "sdkconfig.h"

namespace board {
namespace {

namespace bc = board_config;
constexpr const char *kTag = "board";

i2c_master_bus_handle_t s_sensor_bus = nullptr;
i2c_master_bus_handle_t s_touch_bus = nullptr;
SemaphoreHandle_t s_shared_bus = nullptr;
bool s_charging_enabled = true;

adc_oneshot_unit_handle_t s_adc = nullptr;
adc_cali_handle_t s_adc_cali = nullptr;
adc_channel_t s_adc_channel = ADC_CHANNEL_0;

esp_err_t Output(gpio_num_t pin, int level)
{
    // Preload the level before the pin drives, so it never glitches through the other one.
    ESP_RETURN_ON_ERROR(gpio_set_level(pin, level), kTag, "preload GPIO%d", pin);
    gpio_config_t config = {};
    config.pin_bit_mask = 1ULL << pin;
    config.mode = GPIO_MODE_OUTPUT;
    ESP_RETURN_ON_ERROR(gpio_config(&config), kTag, "configure GPIO%d", pin);
    return gpio_set_level(pin, level);
}

esp_err_t Input(gpio_num_t pin, bool pull_up)
{
    gpio_config_t config = {};
    config.pin_bit_mask = 1ULL << pin;
    config.mode = GPIO_MODE_INPUT;
    config.pull_up_en = pull_up ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE;
    return gpio_config(&config);
}

// Seeed's hold: both latch lines high, held after the button is released (STICKY_HARDWARE_SPECS §5.2). Any hold left
// from a deep sleep is released first, so the pins can be driven again.
esp_err_t HoldPower()
{
    gpio_deep_sleep_hold_dis();
    for (gpio_num_t pin : {bc::kPwrHold, bc::kPwrLock, bc::kTpRst, bc::kTpPwrEn, bc::kPdmEn, bc::kSdPwrEn,
                           bc::kEpPwrEn, bc::kBuzzerPwm}) {
        gpio_hold_dis(pin);
    }
    ESP_RETURN_ON_ERROR(Output(bc::kPwrHold, 1), kTag, "power hold");
    return Output(bc::kPwrLock, 1);
}

// Seeed's release: HOLD low, then a 10 µs LOCK pulse (STICKY_HARDWARE_SPECS §5.3).
void ReleaseLatch()
{
    gpio_hold_dis(bc::kPwrHold);
    gpio_hold_dis(bc::kPwrLock);
    gpio_set_level(bc::kPwrHold, 0);
    gpio_set_level(bc::kPwrLock, 0);
    esp_rom_delay_us(10);
    gpio_set_level(bc::kPwrLock, 1);
    esp_rom_delay_us(10);
    gpio_set_level(bc::kPwrLock, 0);
}

// The PSRAM the test takes: what the heap hands out.
constexpr uint32_t kPsramCaps = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
// Taken in blocks, the largest free one and then the largest of what is left, because the heap states its largest free
// block rounded down, by up to 128 KB of 8 MB (ESP-IDF's tlsf_fit_size). It stops under 4 KB.
constexpr int kPsramCheckBlocks = 8;
constexpr size_t kPsramCheckSmallest = 4096;

// PSRAM through the data cache, as ESP-IDF's test reaches it: the blocks are far larger than the 32 KB cache, so the
// read pass fetches every word from the PSRAM again.
struct PsramWords {
    void Write(uintptr_t address, uint32_t value) { *reinterpret_cast<volatile uint32_t *>(address) = value; }
    uint32_t Read(uintptr_t address) const { return *reinterpret_cast<volatile uint32_t *>(address); }
};

// The boot's PSRAM test, over the PSRAM free as it runs, in place of ESP-IDF's, which ran before app_main and so held
// the latch back (sdkconfig.defaults; STICKY_HARDWARE_SPECS §7.1). It returns only on a pass. A failure lets the latch
// go first, so a Sticky on battery turns off once OK is released, then logs and aborts, as ESP-IDF's test aborts. The
// heap's records are in PSRAM, where the fault may have written over them, so nothing touches the heap before the
// release, and the blocks are freed only after a pass.
void TestPsramOrStop()
{
    const int64_t start_us = esp_timer_get_time();
    void *blocks[kPsramCheckBlocks] = {};
    MemorySpan spans[kPsramCheckBlocks];
    size_t count = 0;
    size_t held = 0;
    while (count < kPsramCheckBlocks) {
        const size_t bytes = heap_caps_get_largest_free_block(kPsramCaps);
        if (bytes < kPsramCheckSmallest) {
            break;
        }
        blocks[count] = heap_caps_malloc(bytes, kPsramCaps);
        if (blocks[count] == nullptr) {
            break;
        }
        spans[count] = {reinterpret_cast<uintptr_t>(blocks[count]), bytes};
        held += bytes;
        ++count;
    }
    PsramWords words;
    const MemoryCheck check = CheckMemory(words, spans, count);
    if (!check.Passed()) {
        ReleaseLatch();
        // The early log, as ESP-IDF's test uses: it writes through the ROM, where ESP_LOGE goes through stdio, whose
        // records the fault may have reached too.
        ESP_EARLY_LOGE(kTag, "PSRAM test failed: %u of %u words read back wrong, the first at 0x%08X",
                       static_cast<unsigned>(check.wrong), static_cast<unsigned>(check.tested),
                       static_cast<unsigned>(check.first_wrong));
        abort();
    }
    for (void *block : blocks) {
        heap_caps_free(block);  // a null one is ignored
    }
    const size_t size = esp_psram_get_size();
    ESP_LOGI(kTag, "PSRAM test OK: %u of %u KB in %d ms; %u KB in use, not tested", static_cast<unsigned>(held / 1024),
             static_cast<unsigned>(size / 1024), static_cast<int>((esp_timer_get_time() - start_us) / 1000),
             static_cast<unsigned>((size - held) / 1024));
}

// Both chip selects high, the card powered, the panel's lines idle — before the first SPI clock (Seeed's order).
esp_err_t IdleSharedBus()
{
    ESP_RETURN_ON_ERROR(Output(bc::kSdD3, 1), kTag, "SD CS");
    ESP_RETURN_ON_ERROR(Output(bc::kSdPwrEn, 1), kTag, "SD power");
    ESP_RETURN_ON_ERROR(Output(bc::kEpCs, 1), kTag, "EPD CS");
    ESP_RETURN_ON_ERROR(Output(bc::kEpDc, 1), kTag, "EPD DC");
    ESP_RETURN_ON_ERROR(Output(bc::kEpRst, 1), kTag, "EPD reset");
    // No pull-up is fitted on card detect (STICKY_HARDWARE_SPECS §3.3).
    return Input(bc::kSdDetect, true);
}

// Initialised once and never freed: the panel and the card each add their own device (STICKY_HARDWARE_SPECS §1.2).
esp_err_t InitSharedSpi()
{
    spi_bus_config_t bus = {};
    bus.mosi_io_num = bc::kEpSdi;
    bus.miso_io_num = bc::kSdD0;
    bus.sclk_io_num = bc::kEpSck;
    bus.quadwp_io_num = -1;  // every unused data pin -1: a 0 hands GPIO0, the sensor bus's SCL, to SPI
    bus.quadhd_io_num = -1;
    bus.data4_io_num = -1;
    bus.data5_io_num = -1;
    bus.data6_io_num = -1;
    bus.data7_io_num = -1;
    bus.max_transfer_sz = bc::kSharedSpiMaxTransfer;
    // Never ESP_INTR_FLAG_IRAM in intr_flags: the scan and card tasks keep their transactions on PSRAM stacks, and an
    // IRAM interrupt would read them with the cache off during a flash write (APP_ARCHITECTURE §11).
    return spi_bus_initialize(static_cast<spi_host_device_t>(bc::kSharedSpiHost), &bus, SPI_DMA_CH_AUTO);
}

esp_err_t InitI2c(int port, gpio_num_t sda, gpio_num_t scl, i2c_master_bus_handle_t *bus)
{
    i2c_master_bus_config_t config = {};
    config.i2c_port = static_cast<i2c_port_num_t>(port);
    config.sda_io_num = sda;
    config.scl_io_num = scl;
    config.clk_source = I2C_CLK_SRC_DEFAULT;
    config.glitch_ignore_cnt = 7;
    config.flags.enable_internal_pullup = true;
    return i2c_new_master_bus(&config, bus);
}

esp_err_t InitCharger()
{
    ESP_RETURN_ON_ERROR(Output(bc::kEnBatChg, 0), kTag, "charger enable");  // active low
    return Input(bc::kChargeState, true);
}

void InitPowerSense()
{
    adc_unit_t unit;
    if (adc_oneshot_io_to_channel(bc::kPwrInVolt, &unit, &s_adc_channel) != ESP_OK) {
        return;
    }
    adc_oneshot_unit_init_cfg_t unit_cfg = {};
    unit_cfg.unit_id = unit;
    if (adc_oneshot_new_unit(&unit_cfg, &s_adc) != ESP_OK) {
        s_adc = nullptr;
        return;
    }
    adc_oneshot_chan_cfg_t chan = {};
    chan.atten = ADC_ATTEN_DB_12;
    chan.bitwidth = ADC_BITWIDTH_DEFAULT;
    adc_oneshot_config_channel(s_adc, s_adc_channel, &chan);
    adc_cali_curve_fitting_config_t cali = {};
    cali.unit_id = unit;
    cali.chan = s_adc_channel;
    cali.atten = ADC_ATTEN_DB_12;
    cali.bitwidth = ADC_BITWIDTH_DEFAULT;
    if (adc_cali_create_scheme_curve_fitting(&cali, &s_adc_cali) != ESP_OK) {
        s_adc_cali = nullptr;
    }
}

// Every peripheral enable low, and the buttons released for 60 ms, before a power transition (Seeed's order).
void PrepareToLeave()
{
    for (gpio_num_t pin : {bc::kTpRst, bc::kTpPwrEn, bc::kPdmEn}) {
        gpio_set_level(pin, 0);
    }
    TickType_t released_since = xTaskGetTickCount();
    for (;;) {
        const bool any = gpio_get_level(bc::kPwrButton) == 0 || gpio_get_level(bc::kButtonUp) == 0 ||
                         gpio_get_level(bc::kButtonDown) == 0;
        if (any) {
            released_since = xTaskGetTickCount();
        } else if (xTaskGetTickCount() - released_since >= pdMS_TO_TICKS(60)) {
            return;
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

}  // namespace

esp_err_t Init()
{
    // The latch first, so the board stays on once the button is released (STICKY_HARDWARE_SPECS §7).
    ESP_RETURN_ON_ERROR(HoldPower(), kTag, "hold power");

    esp_chip_info_t chip;
    esp_chip_info(&chip);
    ESP_LOGI(kTag, "%s rev v%d.%d, %d core(s)", CONFIG_IDF_TARGET, chip.revision / 100, chip.revision % 100,
             chip.cores);

    // Next, before anything else takes PSRAM. A failed test does not return (STICKY_HARDWARE_SPECS §7.1).
    TestPsramOrStop();

    s_shared_bus = xSemaphoreCreateRecursiveMutex();
    ESP_RETURN_ON_FALSE(s_shared_bus != nullptr, ESP_ERR_NO_MEM, kTag, "shared bus lock");

    ESP_RETURN_ON_ERROR(IdleSharedBus(), kTag, "idle the shared bus");
    ESP_RETURN_ON_ERROR(Output(bc::kTpPwrEn, 0), kTag, "touch power off");
    ESP_RETURN_ON_ERROR(Output(bc::kPdmEn, 0), kTag, "mic power off");
    vTaskDelay(pdMS_TO_TICKS(100));

    const esp_err_t isr = gpio_install_isr_service(0);
    ESP_RETURN_ON_FALSE(isr == ESP_OK || isr == ESP_ERR_INVALID_STATE, isr, kTag, "GPIO ISR service");

    ESP_RETURN_ON_ERROR(InitSharedSpi(), kTag, "shared SPI2");
    // The sensor bus after boot: GPIO0 is its SCL and a boot strap (STICKY_HARDWARE_SPECS §1.1).
    ESP_RETURN_ON_ERROR(InitI2c(bc::kSensorI2cPort, bc::kMiscI2cSda, bc::kMiscI2cScl, &s_sensor_bus), kTag,
                        "sensor I2C");
    ESP_RETURN_ON_ERROR(InitI2c(bc::kTouchI2cPort, bc::kTpI2cSda, bc::kTpI2cScl, &s_touch_bus), kTag, "touch I2C");
    ESP_RETURN_ON_ERROR(InitCharger(), kTag, "charger");
    InitPowerSense();
    ESP_RETURN_ON_ERROR(Input(bc::kButtonUp, true), kTag, "UP");
    ESP_RETURN_ON_ERROR(Input(bc::kButtonDown, true), kTag, "DOWN");
    ESP_RETURN_ON_ERROR(Input(bc::kPwrButton, true), kTag, "AI/OK");
    vTaskDelay(pdMS_TO_TICKS(100));
    ESP_LOGI(kTag, "board up: SPI2, I2C0 (touch), I2C1 (sensors), charger %s, USB %s",
             s_charging_enabled ? "on" : "off", UsbPresent() ? "present" : "absent");
    return ESP_OK;
}

i2c_master_bus_handle_t SensorBus()
{
    return s_sensor_bus;
}

i2c_master_bus_handle_t TouchBus()
{
    return s_touch_bus;
}

void LockSharedBus()
{
    xSemaphoreTakeRecursive(s_shared_bus, portMAX_DELAY);
}

void UnlockSharedBus()
{
    xSemaphoreGiveRecursive(s_shared_bus);
}

esp_err_t PowerTouch(bool on)
{
    ESP_RETURN_ON_ERROR(gpio_set_level(bc::kTpPwrEn, on ? 1 : 0), kTag, "touch power");
    if (on) {
        vTaskDelay(pdMS_TO_TICKS(bc::kTouchPowerSettleMs));
    }
    return ESP_OK;
}

esp_err_t SetChargingEnabled(bool enabled)
{
    ESP_RETURN_ON_ERROR(gpio_set_level(bc::kEnBatChg, enabled ? 0 : 1), kTag, "charger enable");
    s_charging_enabled = enabled;
    return ESP_OK;
}

bool ChargingEnabled()
{
    return s_charging_enabled;
}

bool ChargeStatusLow()
{
    return gpio_get_level(bc::kChargeState) == 0;
}

int PowerInputMillivolts()
{
    if (s_adc == nullptr || s_adc_cali == nullptr) {
        return -1;
    }
    int sum = 0;
    for (int i = 0; i < 8; ++i) {
        int raw = 0;
        if (adc_oneshot_read(s_adc, s_adc_channel, &raw) != ESP_OK) {
            return -1;
        }
        sum += raw;
    }
    int mv = -1;
    return adc_cali_raw_to_voltage(s_adc_cali, sum / 8, &mv) == ESP_OK ? mv : -1;
}

bool UsbPresent()
{
    // 200 mV or more on the pin counts as USB; the pin reads VIN halved (STICKY_HARDWARE_SPECS §5.4).
    return PowerInputMillivolts() >= 200;
}

esp_err_t EnterDeepSleep(bool keep_panel_powered)
{
    PrepareToLeave();
    // The latch held high; the panel's power, touch, mic, card and buzzer low — the panel unpowered, as Seeed's
    // peripheral demo leaves it, since a wake restarts the chip and powers the panel up again (STICKY_HARDWARE_SPECS §6).
    // A panel that did not reach its own sleep keeps its power: cutting it mid-command is never safe.
    for (gpio_num_t pin : {bc::kPwrHold, bc::kPwrLock}) {
        gpio_set_level(pin, 1);
        gpio_hold_en(pin);
    }
    gpio_set_level(bc::kEpPwrEn, keep_panel_powered ? 1 : 0);
    gpio_hold_en(bc::kEpPwrEn);
    for (gpio_num_t pin : {bc::kTpPwrEn, bc::kTpRst, bc::kPdmEn, bc::kSdPwrEn, bc::kBuzzerPwm}) {
        gpio_set_level(pin, 0);
        gpio_hold_en(pin);
    }
    // Seeed's peripheral demo wakes on any of the three buttons, active low, with their RTC pull-ups on.
    const uint64_t mask = (1ULL << bc::kPwrButton) | (1ULL << bc::kButtonUp) | (1ULL << bc::kButtonDown);
    for (gpio_num_t pin : {bc::kPwrButton, bc::kButtonUp, bc::kButtonDown}) {
        rtc_gpio_pullup_en(pin);
    }
    ESP_RETURN_ON_ERROR(esp_sleep_enable_ext1_wakeup_io(mask, ESP_EXT1_WAKEUP_ANY_LOW), kTag, "wake source");
    gpio_deep_sleep_hold_en();
    ESP_LOGI(kTag, "deep sleep; press AI/OK, UP or DOWN to wake");
    vTaskDelay(pdMS_TO_TICKS(20));
    return esp_deep_sleep_try_to_start();
}

esp_err_t PowerOff()
{
    PrepareToLeave();
    ESP_LOGI(kTag, "power off: releasing the latch");
    ReleaseLatch();
    vTaskDelay(pdMS_TO_TICKS(250));
    if (UsbPresent()) {
        ESP_LOGI(kTag, "USB still powers the board: restarting");
        esp_restart();
    }
    // Still running on battery: hold power again and say so.
    gpio_set_level(bc::kPwrHold, 1);
    gpio_set_level(bc::kPwrLock, 1);
    ESP_LOGE(kTag, "Main power did not turn off");
    return ESP_ERR_TIMEOUT;
}

// --- Light sleep until OK (STICKY_HARDWARE_SPECS §6.4) ---------------------------------------------------------------

namespace {

// OK must read high this many samples running, this far apart, before the wake is armed on it, and for at most the
// samples' count (5 s): arming it under a finger wakes the chip at once. The earlier firmware's numbers
// (device_sleep_runtime.cpp: kPowerButtonReleaseStableSamples, kPowerButtonReleasePollDelay, kPowerButtonReleaseMaxSamples).
constexpr int kReleaseStableSamples = 10;
constexpr int kReleasePollMs = 20;
constexpr int kReleaseMaxSamples = 250;
// How long after the wake the function waits for OK to come up, so the input watcher sees the press (the earlier
// firmware's kWakeGestureTimeoutUs).
constexpr int64_t kWakeGestureTimeoutUs = 2 * 1000 * 1000;
constexpr int kBusWaitMs = 2000;      // the most the shared bus's lock is waited for
constexpr int kConsoleFlushMs = 50;   // the log lines before the sleep leave the UART first
constexpr int kMaxGlitchWakes = 8;    // wakes with OK up — a glitch on GPIO4 — slept through before giving up

// The latch's pins: driven high in sleep, which ESP-IDF's sleep GPIO handling otherwise lets go (STICKY_HARDWARE_SPECS §6.1).
constexpr gpio_num_t kSleepLatch[] = {bc::kPwrHold, bc::kPwrLock};
// The other outputs that keep their level: the rails' enables, the touch reset, the buzzer and charge enable, the panel's
// and the card's chip selects and the panel's DC and reset, and the shared bus's clock and data out, so the card sees the
// bus idle and not floating. The pins the sleep leaves isolated — UP, DOWN, TP_INT, BUSY — wake nothing.
constexpr gpio_num_t kSleepKept[] = {bc::kEpPwrEn, bc::kTpPwrEn, bc::kTpRst, bc::kSdPwrEn, bc::kPdmEn,
                                     bc::kBuzzerPwm, bc::kEnBatChg, bc::kEpCs, bc::kEpDc, bc::kEpRst,
                                     bc::kSdD3, bc::kEpSck, bc::kEpSdi};

void LogSleepPins(const char *phase)
{
    // The latch pins are output-only, so their level cannot be read back; only OK is a readable input.
    ESP_LOGI(kTag, "light sleep %s: OK (GPIO%d)=%d; latch PWR_HOLD (GPIO%d) and PWR_LOCK (GPIO%d) driven high", phase,
             static_cast<int>(bc::kPwrButton), gpio_get_level(bc::kPwrButton), static_cast<int>(bc::kPwrHold),
             static_cast<int>(bc::kPwrLock));
}

esp_err_t ConfigureSleepPins()
{
    for (gpio_num_t pin : kSleepLatch) {
        ESP_RETURN_ON_ERROR(gpio_set_level(pin, 1), kTag, "latch level GPIO%d", pin);
        ESP_RETURN_ON_ERROR(gpio_sleep_set_direction(pin, GPIO_MODE_OUTPUT), kTag, "latch sleep direction GPIO%d", pin);
        ESP_RETURN_ON_ERROR(gpio_sleep_set_pull_mode(pin, GPIO_FLOATING), kTag, "latch sleep pull GPIO%d", pin);
        ESP_RETURN_ON_ERROR(gpio_sleep_sel_en(pin), kTag, "latch sleep config GPIO%d", pin);
    }
    for (gpio_num_t pin : kSleepKept) {
        ESP_RETURN_ON_ERROR(gpio_sleep_sel_dis(pin), kTag, "keep GPIO%d", pin);
    }
    return ESP_OK;
}

// Back to what ESP-IDF sets every pin at start-up (sleep_gpio.c): the sleep configuration on, the direction disabled, no
// pull. Safe on a pin that was never changed.
void RestoreSleepPins()
{
    for (gpio_num_t pin : kSleepLatch) {
        gpio_sleep_set_direction(pin, GPIO_MODE_DISABLE);
        gpio_sleep_sel_en(pin);
    }
    for (gpio_num_t pin : kSleepKept) {
        gpio_sleep_sel_en(pin);
    }
}

esp_err_t WaitForOkReleased()
{
    int stable = 0;
    for (int sample = 0; sample < kReleaseMaxSamples; ++sample) {
        if (gpio_get_level(bc::kPwrButton) == 1) {
            if (++stable >= kReleaseStableSamples) {
                return ESP_OK;
            }
        } else {
            stable = 0;
        }
        vTaskDelay(pdMS_TO_TICKS(kReleasePollMs));
    }
    ESP_LOGW(kTag, "OK stayed pressed for %d ms; light sleep not armed", kReleaseMaxSamples * kReleasePollMs);
    return ESP_ERR_TIMEOUT;
}

esp_err_t ArmOkWake()
{
    ESP_RETURN_ON_ERROR(Input(bc::kPwrButton, true), kTag, "OK input");
    ESP_RETURN_ON_ERROR(gpio_wakeup_enable(bc::kPwrButton, GPIO_INTR_LOW_LEVEL), kTag, "OK wake pin");
    const esp_err_t err = esp_sleep_enable_gpio_wakeup();
    if (err != ESP_OK) {
        gpio_wakeup_disable(bc::kPwrButton);
        ESP_LOGW(kTag, "GPIO wake source refused: %s", esp_err_to_name(err));
    }
    return err;
}

// GPIO4 a digital input with its pull-up and no interrupt, as the input watcher reads it.
void DisarmOkWake()
{
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);
    gpio_wakeup_disable(bc::kPwrButton);
    Input(bc::kPwrButton, true);
}

// The light sleep, armed: sleeps until a wake finds OK pressed, sleeping again after a wake with OK up — a glitch — up
// to kMaxGlitchWakes times. `pressed` says whether OK was down at the wake.
esp_err_t SleepUntilPressed(bool &pressed)
{
    esp_err_t sleep_err = ESP_OK;
    pressed = false;
    int glitches = 0;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(kConsoleFlushMs));
        const int64_t before_us = esp_timer_get_time();
        sleep_err = esp_light_sleep_start();
        // Read before the slow logging: GPIO4 is a digital input here, so it reads the button as it is.
        pressed = gpio_get_level(bc::kPwrButton) == 0;
        const uint32_t causes = esp_sleep_get_wakeup_causes();
        const int64_t slept_ms = (esp_timer_get_time() - before_us) / 1000;  // esp_timer is advanced by the sleep
        ESP_LOGI(kTag, "light sleep returned: err=%s, wake causes 0x%lX%s, OK %s, %lld ms", esp_err_to_name(sleep_err),
                 static_cast<unsigned long>(causes), (causes & BIT(ESP_SLEEP_WAKEUP_GPIO)) != 0 ? " (gpio)" : "",
                 pressed ? "pressed" : "up", static_cast<long long>(slept_ms));
        if (sleep_err != ESP_OK || pressed) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(kReleasePollMs));  // a wake with OK up: a glitch, unless it is the press coming
        pressed = gpio_get_level(bc::kPwrButton) == 0;
        if (pressed) {
            break;
        }
        if (++glitches > kMaxGlitchWakes) {
            ESP_LOGW(kTag, "light sleep woken %d times with OK up: giving up", glitches);
            sleep_err = ESP_ERR_INVALID_RESPONSE;
            break;
        }
        ESP_LOGI(kTag, "light sleep: woken with OK up, sleeping again (%d)", glitches);
    }
    // A wake source already low when the sleep began refuses it (ESP_ERR_SLEEP_REJECT): that is OK pressed, a wake.
    if (pressed && sleep_err == ESP_ERR_INVALID_STATE) {
        sleep_err = ESP_OK;
    }
    return sleep_err;
}

// The press that woke the chip is still down: the input watcher reads it while the caller swallows it. Waits for OK up,
// or kWakeGestureTimeoutUs.
void WaitForWakePressUp()
{
    const int64_t until_us = esp_timer_get_time() + kWakeGestureTimeoutUs;
    while (gpio_get_level(bc::kPwrButton) == 0 && esp_timer_get_time() < until_us) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    if (gpio_get_level(bc::kPwrButton) == 0) {
        ESP_LOGI(kTag, "light sleep: OK still held %lld ms after the wake; returning",
                 static_cast<long long>(kWakeGestureTimeoutUs / 1000));
    }
}

// With the shared bus held: the sleep itself, then the wake's wait for OK to come up.
esp_err_t SleepHoldingBus()
{
    LogSleepPins("entry");
    esp_err_t err = ConfigureSleepPins();
    if (err == ESP_OK) {
        err = WaitForOkReleased();
    }
    if (err == ESP_OK) {
        err = ArmOkWake();
    }
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "light sleep not entered: %s", esp_err_to_name(err));
        RestoreSleepPins();
        return err;
    }
    ESP_LOGI(kTag, "light sleep: GPIO%d low wakes it, nothing else", static_cast<int>(bc::kPwrButton));
    bool pressed = false;
    err = SleepUntilPressed(pressed);
    DisarmOkWake();
    RestoreSleepPins();
    LogSleepPins("after the wake");
    if (err != ESP_OK) {
        return err;
    }
    WaitForWakePressUp();
    return ESP_OK;
}

}  // namespace

esp_err_t LightSleepUntilOk()
{
    ESP_RETURN_ON_FALSE(s_shared_bus != nullptr, ESP_ERR_INVALID_STATE, kTag, "the board is not up");
    // Nothing is on the shared bus as the chip stops, and a task that wants it waits for the wake.
    if (xSemaphoreTakeRecursive(s_shared_bus, pdMS_TO_TICKS(kBusWaitMs)) != pdTRUE) {
        ESP_LOGW(kTag, "light sleep not entered: the shared bus stayed busy for %d ms", kBusWaitMs);
        return ESP_ERR_TIMEOUT;
    }
    const esp_err_t err = SleepHoldingBus();
    xSemaphoreGiveRecursive(s_shared_bus);
    return err;
}

}  // namespace board
