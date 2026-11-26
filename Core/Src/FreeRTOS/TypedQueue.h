#ifndef FREERTOS_TYPEDQUEUE_H_
#define FREERTOS_TYPEDQUEUE_H_

#include "../Interfaces/FreeRTOS/IQueue.h"
#include "FreeRTOS.h"
#include <queue.h>

// Type-safe, fixed-length queue wrapping FreeRTOS xQueue.
// Usage example:
//   Queue<MyStruct, 8> *q = new Queue<MyStruct, 8>();
//   q->Send(value);         // blocks for timeoutMs (default: non-blocking)
//   q->Receive(value);      // blocks forever by default
template <typename T, UBaseType_t Length>
class Queue : public IQueue<T>
{
public:
    static constexpr uint32_t WaitForever = 0xFFFFFFFFU;

    Queue(const Queue &) = delete;
    Queue &operator=(const Queue &) = delete;

    Queue()
    {
        this->handle = xQueueCreate(Length, sizeof(T));
    }

    ~Queue()
    {
        if (handle != nullptr)
            vQueueDelete(handle);
    }

    bool Send(const T &item, uint32_t timeoutMs = 0) override
    {
        return xQueueSend(handle, &item, pdMS_TO_TICKS(timeoutMs)) == pdTRUE;
    }

    bool Receive(T &item, uint32_t timeoutMs = IQueue<T>::WaitForever) override
    {
        TickType_t ticks = (timeoutMs == WaitForever) ? portMAX_DELAY : pdMS_TO_TICKS(timeoutMs);
        return xQueueReceive(handle, &item, ticks) == pdTRUE;
    }

    bool SendFromISR(const T &item)
    {
        BaseType_t higherPriorityWoken = pdFALSE;
        bool result = xQueueSendFromISR(handle, &item, &higherPriorityWoken) == pdTRUE;
        portYIELD_FROM_ISR(higherPriorityWoken);
        return result;
    }

    bool ReceiveFromISR(T &item)
    {
        BaseType_t higherPriorityWoken = pdFALSE;
        bool result = xQueueReceiveFromISR(handle, &item, &higherPriorityWoken) == pdTRUE;
        portYIELD_FROM_ISR(higherPriorityWoken);
        return result;
    }

    UBaseType_t Available() const { return uxQueueMessagesWaiting(handle); }
    bool IsEmpty() const { return uxQueueMessagesWaiting(handle) == 0; }
    bool IsFull() const { return uxQueueSpacesAvailable(handle) == 0; }

private:
    QueueHandle_t handle;
};

#endif /* FREERTOS_TYPEDQUEUE_H_ */
