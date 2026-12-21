// A stand-in for FreeRTOS's task.h, for the host tests: a task is never created, and a delay returns at once — unless
// a test sets a hook. host_stub::g_task_create stands for xTaskCreate (to run a worker inline, or to note its name);
// host_stub::g_task_delay runs at each vTaskDelay (a test may throw from it to end a task's endless loop).
#pragma once
#include <cstdint>
#include "freertos/FreeRTOS.h"
typedef void *TaskHandle_t;
namespace host_stub {
inline BaseType_t (*g_task_create)(void (*task)(void *), const char *name, void *arg) = nullptr;
inline void (*g_task_delay)(TickType_t ticks) = nullptr;
}  // namespace host_stub
inline BaseType_t xTaskCreate(void (*task)(void *), const char *name, uint32_t, void *arg, unsigned, TaskHandle_t *)
{
    return host_stub::g_task_create != nullptr ? host_stub::g_task_create(task, name, arg) : pdFAIL;
}
inline void vTaskDelay(TickType_t ticks)
{
    if (host_stub::g_task_delay != nullptr) {
        host_stub::g_task_delay(ticks);
    }
}
inline void vTaskDelete(TaskHandle_t) {}
inline UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t) { return 0; }
