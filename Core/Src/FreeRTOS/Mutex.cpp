#include "Mutex.h"
#include "FreeRTOS.h"
#include "semphr.h"

// ---------------------------------------------------------------------------
// Mutex
// ---------------------------------------------------------------------------

Mutex::Mutex()
{
    handle = xSemaphoreCreateMutex();
}

Mutex::~Mutex()
{
    if (handle != nullptr)
        vSemaphoreDelete(handle);
}

bool Mutex::Lock(uint32_t timeoutMs)
{
    TickType_t ticks = (timeoutMs == WaitForever) ? portMAX_DELAY : pdMS_TO_TICKS(timeoutMs);
    return xSemaphoreTake(static_cast<SemaphoreHandle_t>(handle), ticks) == pdTRUE;
}

bool Mutex::Unlock()
{
    return xSemaphoreGive(handle) == pdTRUE;
}

// ---------------------------------------------------------------------------
// RecursiveMutex
// ---------------------------------------------------------------------------

RecursiveMutex::RecursiveMutex()
{
    handle = xSemaphoreCreateRecursiveMutex();
}

RecursiveMutex::~RecursiveMutex()
{
    if (handle != nullptr)
        vSemaphoreDelete(handle);
}

bool RecursiveMutex::Lock(uint32_t timeoutMs)
{
    TickType_t ticks = (timeoutMs == WaitForever) ? portMAX_DELAY : pdMS_TO_TICKS(timeoutMs);
    return xSemaphoreTakeRecursive(static_cast<SemaphoreHandle_t>(handle), ticks) == pdTRUE;
}

bool RecursiveMutex::Unlock()
{
    return xSemaphoreGiveRecursive(static_cast<SemaphoreHandle_t>(handle)) == pdTRUE;
}
