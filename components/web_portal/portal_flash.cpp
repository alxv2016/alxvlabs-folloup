// A write that reaches flash, run off the server's task (SECRETS §6; APP_ARCHITECTURE §10). The server's stack is in
// PSRAM (portal_server.cpp), and a flash write turns the cache off, which leaves PSRAM unreachable; so a route that
// saves runs its save on a task of its own whose stack is internal RAM, created for the one job and gone after it. The
// stack costs internal RAM only while a save runs, and the route waits for it, so its answer says whether it worked.

#include <atomic>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "portal_internal.h"

namespace web_portal {
namespace {

constexpr const char *kTag = "web_portal";

// gemini_service::SetApiKey's trimmed copy of the key (129 B), NVS's write, its event to the glass (a snapshot and the
// display's lock) and the start of the key's check with Google. NoteJobStack logs what the walk measures.
constexpr uint32_t kJobStack = 4096;
// The server's own, so the job runs as soon as the server waits for it (portal_server.cpp's kServerPriority).
constexpr UBaseType_t kJobPriority = 3;

// The least stack a job has had free, as last logged; the walk reads it.
std::atomic<unsigned> g_job_stack_least{~0u};

// The done signal's storage, in internal RAM rather than on the server's PSRAM stack. One is enough: the server has one
// task, so one save runs at a time.
StaticSemaphore_t g_done_buffer;

struct Job {
    void (*run)(void *arg);
    void *arg;
    SemaphoreHandle_t done;
};

void JobTask(void *context)
{
    Job *job = static_cast<Job *>(context);
    job->run(job->arg);
    const unsigned left = static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr));
    if (left < g_job_stack_least.load()) {
        g_job_stack_least.store(left);
        ESP_LOGI(kTag, "portal_save: %u bytes of its stack never used", left);
    }
    xSemaphoreGive(job->done);  // the last touch of `job`, which lives on the waiting server's stack
    vTaskDelete(nullptr);
}

}  // namespace

bool RunOnInternalStack(void (*run)(void *arg), void *arg)
{
    Job job = {.run = run, .arg = arg, .done = xSemaphoreCreateBinaryStatic(&g_done_buffer)};
    // xTaskCreate takes its stack from internal RAM (SECRETS §6).
    if (xTaskCreate(JobTask, "portal_save", kJobStack, &job, kJobPriority, nullptr) != pdPASS) {
        ESP_LOGE(kTag, "portal_save: no task for the save");
        return false;
    }
    // Unbounded, and it must be: the job reads `job` and the caller's `arg` on this stack, so a wait that gave up would
    // leave it reading freed memory. It ends: NVS's write is bounded, and the display's lock is held a refresh at most.
    (void)xSemaphoreTake(job.done, portMAX_DELAY);
    return true;
}

}  // namespace web_portal
