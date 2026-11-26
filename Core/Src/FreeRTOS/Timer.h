#ifndef FREERTOS_TIMER_H_
#define FREERTOS_TIMER_H_

#include <stdint.h>

// Subclass Timer and implement OnExpired() to handle the callback.
// Usage:
//   static MyTimer* pTimer = nullptr;
//   pTimer = new MyTimer("Name", 500, Timer::Mode::Periodic);
//   pTimer->Start();
class Timer
{
public:
    enum class Mode
    {
        OneShot,
        Periodic
    };

    Timer(const char *name, uint32_t periodMs, Mode mode = Mode::Periodic);
    virtual ~Timer();

    bool Start(uint32_t commandTimeoutMs = 0);
    bool Stop(uint32_t commandTimeoutMs = 0);
    bool Reset(uint32_t commandTimeoutMs = 0);
    bool ChangePeriod(uint32_t newPeriodMs, uint32_t commandTimeoutMs = 0);

    void Dispatch(); // Called by FreeRTOS timer infrastructure; do not call directly.

protected:
    virtual void OnExpired() = 0;

private:
    void *handle;
};

#endif /* FREERTOS_TIMER_H_ */
