#ifndef INTERFACES_IMUTEX_H_
#define INTERFACES_IMUTEX_H_

#include <stdint.h>

class IMutex
{
public:
    static constexpr uint32_t WaitForever = 0xFFFFFFFFU;

    virtual ~IMutex() = default;
    virtual bool Lock(uint32_t timeoutMs = WaitForever) = 0;
    virtual bool Unlock() = 0;
};

#endif /* INTERFACES_IMUTEX_H_ */
