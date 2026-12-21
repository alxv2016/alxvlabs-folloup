// A stand-in for FreeRTOS's queue.h, for the host tests: no queue is ever made, so the storage service's format worker
// never starts and Format SD is refused with ESP_ERR_NO_MEM.
#pragma once
#include "freertos/FreeRTOS.h"
typedef void *QueueHandle_t;
inline QueueHandle_t xQueueCreate(UBaseType_t, UBaseType_t) { return nullptr; }
inline BaseType_t xQueueSend(QueueHandle_t, const void *, TickType_t) { return pdFALSE; }
inline BaseType_t xQueueReceive(QueueHandle_t, void *, TickType_t) { return pdFALSE; }
