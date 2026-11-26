#include "EventQueue.h"
#include "FreeRTOS.h"
#include <queue.h>

EventQueue::EventQueue(uint32_t depth)
{
    handle = xQueueCreate(depth, sizeof(uint32_t));
}

EventQueue::~EventQueue()
{
    if (handle != nullptr)
        vQueueDelete(static_cast<QueueHandle_t>(handle));
}

bool EventQueue::Send(const uint32_t &item, uint32_t timeoutMs)
{
    return xQueueSend(static_cast<QueueHandle_t>(handle), &item, pdMS_TO_TICKS(timeoutMs)) == pdTRUE;
}

bool EventQueue::Receive(uint32_t &item, uint32_t timeoutMs)
{
    TickType_t ticks = (timeoutMs == IQueue<uint32_t>::WaitForever) ? portMAX_DELAY : pdMS_TO_TICKS(timeoutMs);
    return xQueueReceive(static_cast<QueueHandle_t>(handle), &item, ticks) == pdTRUE;
}
