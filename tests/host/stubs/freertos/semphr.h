// A stand-in for FreeRTOS's semphr.h, for the host tests: a binary semaphore is a flag. The host runs one thread, so a
// take never waits: it answers whether the semaphore was given, and empties it.
#pragma once
#include "freertos/FreeRTOS.h"
struct StaticSemaphore_t {
    bool given;
};
typedef StaticSemaphore_t *SemaphoreHandle_t;
inline SemaphoreHandle_t xSemaphoreCreateBinaryStatic(StaticSemaphore_t *buffer)
{
    buffer->given = false;
    return buffer;
}
inline BaseType_t xSemaphoreGive(SemaphoreHandle_t semaphore)
{
    semaphore->given = true;
    return pdPASS;
}
inline BaseType_t xSemaphoreTake(SemaphoreHandle_t semaphore, TickType_t)
{
    const bool given = semaphore->given;
    semaphore->given = false;
    return given ? pdPASS : pdFAIL;
}
