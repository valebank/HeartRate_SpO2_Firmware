#ifndef FREERTOS_TASK_H_
#define FREERTOS_TASK_H_

#include <stdint.h>

class Task
{
public:
    // Named priorities (map to FreeRTOS priority levels).
    static constexpr uint32_t PriorityIdle = 0;
    static constexpr uint32_t PriorityLow = 1;
    static constexpr uint32_t PriorityNormal = 2;
    static constexpr uint32_t PriorityHigh = 3;
    static constexpr uint32_t PriorityCritical = 4;

    // Default stack depth in words (512 words = 2 KB on ARM).
    static constexpr uint16_t DefaultStack = 512;

    // Maximum number of tasks that can be registered for automatic start. It
    // only costs one pointer each, so it is set well above what the FreeRTOS
    // heap can hold: that heap, not this number, is the real limit.
    static constexpr uint8_t MaxTasks = 32;

    Task(const char *name, uint16_t stackDepth = DefaultStack, uint32_t priority = PriorityNormal);
    virtual ~Task();

    // Starts this task. Doing it on an already running task has no effect.
    void Start();

    // Starts every task built so far that is not running yet. Call it once,
    // right before handing the CPU over to the scheduler, so no task can be
    // left behind by mistake. Tasks built after this call must be started on
    // their own, either with Start() or with another call to this method.
    static void StartAll();

    void Suspend();
    void Resume();
    void SetPriority(uint32_t priority);

    // Suspends the calling task. Use it when a task has nothing left to do,
    // instead of leaving it spinning in its loop.
    static void SuspendSelf();

    // Delay the calling task for the given number of milliseconds.
    static void Delay(uint32_t ms);

    // Precise periodic delay. Pass a reference to a variable initialised
    // once with GetTickMs(); the scheduler compensates for execution time.
    static void DelayUntil(uint32_t &lastWakeMs, uint32_t periodMs);

    // Returns the current tick count in milliseconds.
    static uint32_t GetTickMs();

    // Deadline, in ticks, for an operation starting now and lasting at most
    // timeoutMs. Meant to bound a sequence of waits with a single budget.
    static uint32_t GetDeadlineMs(uint32_t timeoutMs);

    // Milliseconds left before the given deadline, zero once it passed. Safe
    // across the wraparound of the tick counter, which a plain comparison of
    // the two values would not survive.
    static uint32_t GetRemainingMs(uint32_t deadlineMs);

    // Mask interrupts up to configMAX_SYSCALL_INTERRUPT_PRIORITY.
    // Use EnterCritical/ExitCritical in pairs from task context only.
    static void EnterCritical();
    static void ExitCritical();

    // Task notification with value passing.
    // Notify() sends a value to this task from any context.
    // WaitForNotification() blocks the calling task until a notification arrives.
    static constexpr uint32_t WaitForever = 0xFFFFFFFFu;
    void Notify(uint32_t value);
    bool WaitForNotification(uint32_t &value, uint32_t timeoutMs = WaitForever);

protected:
    // Called once before the loop starts. Override for one-time initialisation.
    virtual void SetupPeripherals() {}

    // Called repeatedly inside the task loop. Must be overridden.
    virtual void Run() = 0;

private:
    void *handle;
    const char *name;
    uint16_t stackDepth;
    uint32_t priority;

    // Every task registers itself here when it is built, in construction
    // order, so StartAll() can launch all of them at once.
    static Task *tasks[MaxTasks];
    static uint8_t taskCount;

    // Interrupt mask saved by the critical sections taken before the scheduler
    // runs, where the counter of the port cannot restore it on its own.
    static uint32_t setupInterruptMask;
    static uint32_t setupCriticalNesting;

    void Execute(); // runs SetupPeripherals() then for(;;) Run()
    static void TaskEntry(void *param);
};

#endif /* FREERTOS_TASK_H_ */
