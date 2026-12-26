// The wake word's listener (wake_word.h; WAKE_WORD §2), ported from Byte 90's onto the Sticky's microphone: the
// microphone through the detector, on a task of its own. The task is made at the first StartListening() and lives for
// the firmware's life, asleep while nothing is wanted. It takes the microphone through microphone_service, its one
// owner at a time, and lets it go before it says the phrase was heard, so the recording that follows finds it free
// (STICKY_HARDWARE_SPECS §4.2).
//
// Memory: the task's stack and the model's arena are in PSRAM; the block it reads into is the task's own, on that stack
// (RENDER_PERF §6; APP_ARCHITECTURE §11). The microphone's DMA buffers are pdm_mic's.
#include <atomic>

#include "board_config.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "microphone_service.h"
#include "wake_logic.h"
#include "wake_word.h"

namespace wake_word {
namespace {

constexpr char kTag[] = "wake_listen";
constexpr size_t kBlockSamples = 320;  // 20 ms at 16 kHz: a stop is seen within a block
constexpr uint32_t kReadTimeoutMs = 100;
constexpr uint32_t kStackBytes = 8192;   // TFLite's kernels run on it, as on Byte 90's
// The recorder's capture's: above the refresh's scan task (3), whose long frames would otherwise outlast the
// microphone's 90 ms DMA ring and drop samples, and under the input watcher (5) and the buzzer (6).
constexpr UBaseType_t kPriority = 4;
constexpr BaseType_t kCore = 1;          // off core 0, the Wi-Fi's
constexpr uint32_t kRetryMs = 1000;      // after the microphone or memory refused a start

std::atomic<TaskHandle_t> g_task{nullptr};  // written once, on LVGL's task; read by Hold() and StopListening() from any
std::atomic<bool> g_want{false};
std::atomic<bool> g_listening{false};  // the detector runs on the open microphone
std::atomic<bool> g_mic_held{false};   // the microphone is the listener's, from Enable() to Disable()
std::atomic<bool> g_heard{false};
std::atomic<bool> g_held{false};

// What a detection was made of, for a trigger nobody said: the mean, the window's scores per mille oldest first, and
// the microphone's loudest 20 ms block of the last 8, in microphone_service's percent.
void LogHeard(uint8_t level_peak)
{
    char probs[96];  // the trigger's largest window, 16 values of up to 5 characters
    HeardWindowText(probs, sizeof(probs));
    ESP_LOGI(kTag, "heard \"%s\", mean %.2f, window %s, mic %u%%", Phrase(),
             static_cast<double>(GetStats().heard_mean_pm) / 1000.0, probs, static_cast<unsigned>(level_peak));
}

// The detector on the open microphone, from the settle until the phrase is heard, a stop or a hold; false when the
// settle or a read failed. `peak` is the loudest of the last 8 blocks, for the heard line.
bool HearOnOpenMic(bool *heard, uint8_t *peak)
{
    // The power-up and the PDM filter's start swing far louder than a room (STICKY_HARDWARE_SPECS §4.2).
    if (microphone_service::DiscardMs(board_config::kMicLevelSettleMs) != ESP_OK) {
        return false;
    }
    bool ok = true;
    uint8_t levels[8] = {};
    size_t level_next = 0;
    g_listening = true;
    int16_t block[kBlockSamples];
    while (g_want.load() && !g_held.load() && !*heard) {
        size_t got = 0;
        if (microphone_service::ReadSamples(block, kBlockSamples, &got, kReadTimeoutMs) != ESP_OK) {
            ok = false;
            break;
        }
        if (got > 0) {
            levels[level_next] = microphone_service::LastInputLevelPercent();
            level_next = (level_next + 1) % sizeof(levels);
            *heard = Feed(block, got);
        }
    }
    g_listening = false;
    for (uint8_t level : levels) {
        *peak = level > *peak ? level : *peak;
    }
    return ok;
}

// One listening, from the detector's start to the microphone let go; false when it could not start or the channel
// failed, so the next start waits a retry's time.
bool ListenOnce()
{
    // Raised before anything is taken, then the stop looked at again: a StopListening() then reads MicHeld() true
    // until the listener has let go, or the listener sees the stop and takes nothing.
    g_mic_held = true;
    if (!g_want.load() || g_held.load()) {
        g_mic_held = false;
        return true;
    }
    // A detector already running is the bench's trial's: never borrowed, so never stopped from here.
    if (Running()) {
        g_mic_held = false;
        return false;
    }
    // The claim before the detector: while a recording or a bench word holds the microphone, each second's retry costs
    // a refused Enable and no 30 KB arena built and freed.
    const esp_err_t enabled = microphone_service::Enable();
    if (enabled != ESP_OK) {
        g_mic_held = false;
        ESP_LOGD(kTag, "the microphone refused: %s", esp_err_to_name(enabled));  // a recording or a bench word holds it
        return false;
    }
    if (!Start()) {
        microphone_service::Disable();
        g_mic_held = false;
        return false;
    }
    bool heard = false;
    uint8_t peak = 0;
    // The channel failed: false is returned, so Run waits a retry's time before the next start.
    const bool ok = HearOnOpenMic(&heard, &peak);
    microphone_service::Disable();
    // The detector is one, shared with the bench's trial: it is torn down before MicHeld() falls, so an owner that
    // waited for the fall never builds it while this Stop() still frees it.
    Stop();
    g_mic_held = false;
    // Kept only while still asked for: a phrase heard as the glass was covered, the setting turned off or a hold began
    // is dropped, so no recording starts that nobody is there for.
    if (heard && !g_held.load() && g_want.exchange(false)) {
        g_heard = true;
        LogHeard(peak);
    }
    return ok;
}

void Run(void *)
{
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        while (g_want.load() && !g_held.load()) {
            if (!ListenOnce()) {
                ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(kRetryMs));  // a stop and a start inside the wait end it early
            }
        }
    }
}

bool MakeTask()
{
    if (g_task.load() != nullptr) {
        return true;
    }
    TaskHandle_t task = nullptr;
    if (xTaskCreatePinnedToCoreWithCaps(Run, "wake", kStackBytes, nullptr, kPriority, &task, kCore,
                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        return false;
    }
    g_task = task;
    return true;
}

}  // namespace

// Asked while held, the want is kept and the task, woken, finds the hold and waits for Hold(false): the poll that asked
// is told yes, and so asks nothing again, and the listening it asked for starts once the bench lets go.
bool StartListening()
{
    if (!Available() || !MakeTask()) {
        return false;
    }
    if (!g_want.exchange(true)) {
        xTaskNotifyGive(g_task.load());
    }
    return true;
}

void StopListening()
{
    TaskHandle_t task = g_task.load();
    if (g_want.exchange(false) && task != nullptr) {
        xTaskNotifyGive(task);  // ends a retry's wait
    }
}

// A pause, not a stop: the want stays as LVGL's poll left it, so a listener held while asked for listens again on
// Hold(false), and one stopped during the hold stays stopped. The task looks at the hold in its loop and each block.
void Hold(bool held)
{
    g_held = held;
    TaskHandle_t task = g_task.load();
    if (task != nullptr) {
        xTaskNotifyGive(task);  // held: ends a retry's wait; freed: wakes it to listen if still wanted
    }
}

bool Listening()
{
    return g_listening.load();
}

bool MicHeld()
{
    return g_mic_held.load();
}

bool TakeHeard()
{
    return g_heard.exchange(false);
}

}  // namespace wake_word
