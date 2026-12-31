// A stand-in for FreeRTOS's queue.h, for the host tests: no queue is ever made, so the storage service's format worker
// never starts and Format SD is refused with ESP_ERR_NO_MEM — unless a test sets the hooks, which stand for
// xQueueCreate, xQueueSend, xQueueReceive and vQueueDelete (to queue a request and run the worker inline).
#pragma once
#include "freertos/FreeRTOS.h"
typedef void *QueueHandle_t;
namespace host_stub {
inline QueueHandle_t (*g_queue_create)(UBaseType_t length, UBaseType_t item_size) = nullptr;
inline BaseType_t (*g_queue_send)(QueueHandle_t queue, const void *item) = nullptr;
inline BaseType_t (*g_queue_receive)(QueueHandle_t queue, void *item) = nullptr;
inline void (*g_queue_delete)(QueueHandle_t queue) = nullptr;
// xQueueSendToFront, and a queue's free places and waiting items (input.cpp's).
inline BaseType_t (*g_queue_send_front)(QueueHandle_t queue, const void *item) = nullptr;
inline UBaseType_t (*g_queue_spaces)(QueueHandle_t queue) = nullptr;
inline UBaseType_t (*g_queue_waiting)(QueueHandle_t queue) = nullptr;
}  // namespace host_stub
inline BaseType_t xQueueSendToFront(QueueHandle_t queue, const void *item, TickType_t)
{
    return host_stub::g_queue_send_front != nullptr ? host_stub::g_queue_send_front(queue, item) : pdFALSE;
}
inline UBaseType_t uxQueueSpacesAvailable(QueueHandle_t queue)
{
    return host_stub::g_queue_spaces != nullptr ? host_stub::g_queue_spaces(queue) : 0;
}
inline UBaseType_t uxQueueMessagesWaiting(QueueHandle_t queue)
{
    return host_stub::g_queue_waiting != nullptr ? host_stub::g_queue_waiting(queue) : 0;
}
inline QueueHandle_t xQueueCreate(UBaseType_t length, UBaseType_t item_size)
{
    return host_stub::g_queue_create != nullptr ? host_stub::g_queue_create(length, item_size) : nullptr;
}
inline BaseType_t xQueueSend(QueueHandle_t queue, const void *item, TickType_t)
{
    return host_stub::g_queue_send != nullptr ? host_stub::g_queue_send(queue, item) : pdFALSE;
}
inline BaseType_t xQueueReceive(QueueHandle_t queue, void *item, TickType_t)
{
    return host_stub::g_queue_receive != nullptr ? host_stub::g_queue_receive(queue, item) : pdFALSE;
}
inline void vQueueDelete(QueueHandle_t queue)
{
    if (host_stub::g_queue_delete != nullptr) {
        host_stub::g_queue_delete(queue);
    }
}
