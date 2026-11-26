#include "Timer.h"
#include "FreeRTOS.h"
#include "timers.h"

static void timerCallbackImpl(TimerHandle_t xTimer)
{
    static_cast<Timer *>(pvTimerGetTimerID(xTimer))->Dispatch();
}

Timer::Timer(const char *name, uint32_t periodMs, Mode mode)
{
    handle = nullptr;
    UBaseType_t autoReload = (mode == Mode::Periodic) ? pdTRUE : pdFALSE;
    handle = xTimerCreate(name, pdMS_TO_TICKS(periodMs), autoReload, this, timerCallbackImpl);
}

Timer::~Timer()
{
    if (handle != nullptr)
        xTimerDelete(static_cast<TimerHandle_t>(handle), portMAX_DELAY);
}

bool Timer::Start(uint32_t commandTimeoutMs)
{
    return xTimerStart(static_cast<TimerHandle_t>(handle), pdMS_TO_TICKS(commandTimeoutMs)) == pdPASS;
}

bool Timer::Stop(uint32_t commandTimeoutMs)
{
    return xTimerStop(static_cast<TimerHandle_t>(handle), pdMS_TO_TICKS(commandTimeoutMs)) == pdPASS;
}

bool Timer::Reset(uint32_t commandTimeoutMs)
{
    return xTimerReset(static_cast<TimerHandle_t>(handle), pdMS_TO_TICKS(commandTimeoutMs)) == pdPASS;
}

bool Timer::ChangePeriod(uint32_t newPeriodMs, uint32_t commandTimeoutMs)
{
    return xTimerChangePeriod(static_cast<TimerHandle_t>(handle), pdMS_TO_TICKS(newPeriodMs), pdMS_TO_TICKS(commandTimeoutMs)) == pdPASS;
}

void Timer::Dispatch()
{
    OnExpired();
}
