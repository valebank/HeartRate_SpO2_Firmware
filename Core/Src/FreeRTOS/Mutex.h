#ifndef FREERTOS_MUTEX_H_
#define FREERTOS_MUTEX_H_

#include "../Interfaces/FreeRTOS/IMutex.h"

class Mutex : public IMutex
{
public:
    Mutex();
    ~Mutex() override;

    bool Lock(uint32_t timeoutMs = WaitForever) override;
    bool Unlock() override;

private:
    void *handle;
};

// RecursiveMutex allows the same task to lock multiple times without deadlocking.
class RecursiveMutex : public IMutex
{
public:
    RecursiveMutex();
    ~RecursiveMutex() override;

    bool Lock(uint32_t timeoutMs = WaitForever) override;
    bool Unlock() override;

private:
    void *handle;
};

#endif /* FREERTOS_MUTEX_H_ */
