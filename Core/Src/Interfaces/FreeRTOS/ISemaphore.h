#ifndef INTERFACES_ISEMAPHORE_H_
#define INTERFACES_ISEMAPHORE_H_

#include <stdint.h>

class ISemaphore
{
public:
    static constexpr uint32_t WaitForever = 0xFFFFFFFFU;

    virtual ~ISemaphore() = default;
    virtual bool Take(uint32_t timeoutMs = WaitForever) = 0;
    virtual bool Give() = 0;
    virtual bool GiveFromISR() = 0;
};

#endif /* INTERFACES_ISEMAPHORE_H_ */
