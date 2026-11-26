#include "Semaphore.h"
#include "FreeRTOS.h"
#include "semphr.h"

// ---------------------------------------------------------------------------
// BinarySemaphore
// ---------------------------------------------------------------------------

BinarySemaphore::BinarySemaphore()
{
    handle = xSemaphoreCreateBinary();
}

BinarySemaphore::~BinarySemaphore()
{
    if (handle != nullptr)
        vSemaphoreDelete(handle);
}

bool BinarySemaphore::Take(uint32_t timeoutMs)
{
    TickType_t ticks = (timeoutMs == WaitForever) ? portMAX_DELAY : pdMS_TO_TICKS(timeoutMs);
    return xSemaphoreTake(static_cast<SemaphoreHandle_t>(handle), ticks) == pdTRUE;
}

bool BinarySemaphore::Give()
{
    return xSemaphoreGive(handle) == pdTRUE;
}

bool BinarySemaphore::GiveFromISR()
{
    BaseType_t higherPriorityWoken = pdFALSE;
    bool result = xSemaphoreGiveFromISR(handle, &higherPriorityWoken) == pdTRUE;
    portYIELD_FROM_ISR(higherPriorityWoken);
    return result;
}

// ---------------------------------------------------------------------------
// CountingSemaphore
// ---------------------------------------------------------------------------

CountingSemaphore::CountingSemaphore(uint32_t maxCount, uint32_t initialCount)
{
    handle = xSemaphoreCreateCounting(maxCount, initialCount);
}

CountingSemaphore::~CountingSemaphore()
{
    if (handle != nullptr)
        vSemaphoreDelete(handle);
}

bool CountingSemaphore::Take(uint32_t timeoutMs)
{
    TickType_t ticks = (timeoutMs == WaitForever) ? portMAX_DELAY : pdMS_TO_TICKS(timeoutMs);
    return xSemaphoreTake(static_cast<SemaphoreHandle_t>(handle), ticks) == pdTRUE;
}

bool CountingSemaphore::Give()
{
    return xSemaphoreGive(handle) == pdTRUE;
}

bool CountingSemaphore::GiveFromISR()
{
    BaseType_t higherPriorityWoken = pdFALSE;
    bool result = xSemaphoreGiveFromISR(handle, &higherPriorityWoken) == pdTRUE;
    portYIELD_FROM_ISR(higherPriorityWoken);
    return result;
}
