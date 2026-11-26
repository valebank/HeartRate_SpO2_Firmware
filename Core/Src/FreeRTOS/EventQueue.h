#ifndef FREERTOS_EVENTQUEUE_H_
#define FREERTOS_EVENTQUEUE_H_

#include "../Interfaces/FreeRTOS/IQueue.h"

// Concrete uint32_t queue — implementation in EventQueue.cpp (FreeRTOS headers
// are kept out of this header to match the project's void* handle convention).
class EventQueue : public IQueue<uint32_t>
{
public:
    explicit EventQueue(uint32_t depth = 10);
    ~EventQueue() override;

    bool Send(const uint32_t &item, uint32_t timeoutMs = 0) override;
    bool Receive(uint32_t &item, uint32_t timeoutMs = IQueue<uint32_t>::WaitForever) override;

private:
    void *handle;
};

#endif /* FREERTOS_EVENTQUEUE_H_ */
