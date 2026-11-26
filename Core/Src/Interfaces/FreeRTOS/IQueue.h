#ifndef INTERFACES_IQUEUE_H_
#define INTERFACES_IQUEUE_H_

#include <stdint.h>

template <typename T>
class IQueue
{
public:
    static constexpr uint32_t WaitForever = 0xFFFFFFFFU;

    virtual ~IQueue() = default;
    virtual bool Send(const T &item, uint32_t timeoutMs = 0) = 0;
    virtual bool Receive(T &item, uint32_t timeoutMs = WaitForever) = 0;
};

#endif /* INTERFACES_IQUEUE_H_ */
