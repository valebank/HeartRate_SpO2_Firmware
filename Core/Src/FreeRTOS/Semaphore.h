#ifndef FREERTOS_SEMAPHORE_H_
#define FREERTOS_SEMAPHORE_H_

#include "../Interfaces/FreeRTOS/ISemaphore.h"

class BinarySemaphore : public ISemaphore
{
public:
    BinarySemaphore();
    ~BinarySemaphore() override;

    bool Take(uint32_t timeoutMs = WaitForever) override;
    bool Give() override;
    bool GiveFromISR() override;

private:
    void *handle;
};

class CountingSemaphore : public ISemaphore
{
public:
    CountingSemaphore(uint32_t maxCount, uint32_t initialCount = 0);
    ~CountingSemaphore() override;

    bool Take(uint32_t timeoutMs = WaitForever) override;
    bool Give() override;
    bool GiveFromISR() override;

private:
    void *handle;
};

#endif /* FREERTOS_SEMAPHORE_H_ */
