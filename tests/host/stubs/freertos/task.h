// A stand-in for FreeRTOS's task.h, for the host tests: a task is never created, and a delay returns at once — unless
// a test sets a hook. host_stub::g_task_create stands for xTaskCreate (to run a worker inline, or to note its name);
// host_stub::g_task_handle, when set, gives the handle a created task's caller keeps (none otherwise, as before);
// host_stub::g_task_delay runs at each vTaskDelay (a test may throw from it to end a task's endless loop);
// host_stub::g_task_delete hears vTaskDelete; host_stub::g_task_notify and g_task_notify_take stand for a task's
// notification, given and taken (a test may throw from the take to end a task's endless loop).
#pragma once
#include <cstdint>
#include "freertos/FreeRTOS.h"
typedef void *TaskHandle_t;
namespace host_stub {
inline BaseType_t (*g_task_create)(void (*task)(void *), const char *name, void *arg) = nullptr;
inline TaskHandle_t (*g_task_handle)(const char *name) = nullptr;
inline void (*g_task_delay)(TickType_t ticks) = nullptr;
inline void (*g_task_delete)(TaskHandle_t task) = nullptr;
inline void (*g_task_notify)(TaskHandle_t task) = nullptr;
inline uint32_t (*g_task_notify_take)() = nullptr;
}  // namespace host_stub
inline BaseType_t xTaskCreate(void (*task)(void *), const char *name, uint32_t, void *arg, unsigned, TaskHandle_t *handle)
{
    const BaseType_t made = host_stub::g_task_create != nullptr ? host_stub::g_task_create(task, name, arg) : pdFAIL;
    if (made == pdPASS && handle != nullptr && host_stub::g_task_handle != nullptr) {
        *handle = host_stub::g_task_handle(name);
    }
    return made;
}
// A task with its stack in PSRAM (APP_ARCHITECTURE §11): the same hooks as xTaskCreate and vTaskDelete, the caps unread.
inline BaseType_t xTaskCreateWithCaps(void (*task)(void *), const char *name, uint32_t depth, void *arg, unsigned priority,
                                      TaskHandle_t *handle, uint32_t)
{
    return xTaskCreate(task, name, depth, arg, priority, handle);
}
// A task pinned to a core with its stack in PSRAM (the wake word's listener and trial): the same hooks, core and caps unread.
inline BaseType_t xTaskCreatePinnedToCoreWithCaps(void (*task)(void *), const char *name, uint32_t depth, void *arg,
                                                  unsigned priority, TaskHandle_t *handle, BaseType_t, uint32_t)
{
    return xTaskCreate(task, name, depth, arg, priority, handle);
}
inline void vTaskDelay(TickType_t ticks)
{
    if (host_stub::g_task_delay != nullptr) {
        host_stub::g_task_delay(ticks);
    }
}
inline void vTaskDelete(TaskHandle_t task)
{
    if (host_stub::g_task_delete != nullptr) {
        host_stub::g_task_delete(task);
    }
}
inline void vTaskDeleteWithCaps(TaskHandle_t task) { vTaskDelete(task); }
inline UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t) { return 0; }
inline TaskHandle_t xTaskGetHandle(const char *) { return nullptr; }
inline BaseType_t xTaskNotifyGive(TaskHandle_t task)
{
    if (host_stub::g_task_notify != nullptr) {
        host_stub::g_task_notify(task);
    }
    return pdPASS;
}
inline uint32_t ulTaskNotifyTake(BaseType_t, TickType_t)
{
    return host_stub::g_task_notify_take != nullptr ? host_stub::g_task_notify_take() : 0;
}
