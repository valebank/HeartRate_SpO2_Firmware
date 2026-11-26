#include "Task.h"
#include "FreeRTOS.h"
#include <task.h>

Task *Task::tasks[Task::MaxTasks] = {};
uint8_t Task::taskCount = 0;
uint32_t Task::setupInterruptMask = 0;
uint32_t Task::setupCriticalNesting = 0;

Task::Task(const char *name, uint16_t stackDepth, uint32_t priority)
{
    this->handle = nullptr;
    this->name = name;
    this->stackDepth = stackDepth;
    this->priority = priority;

    // Only the registration happens here. The task itself is launched later,
    // from StartAll(), when the object is completely built: starting it from
    // the constructor would run SetupPeripherals() and Run() against a vtable
    // that does not include the derived overrides yet.
    EnterCritical();
    configASSERT(taskCount < MaxTasks);
    tasks[taskCount++] = this;
    ExitCritical();
}

Task::~Task()
{
    EnterCritical();
    for (uint8_t i = 0; i < taskCount; i++)
    {
        if (tasks[i] != this)
            continue;

        // Keep the remaining tasks in construction order.
        for (uint8_t j = i; j + 1 < taskCount; j++)
            tasks[j] = tasks[j + 1];

        tasks[--taskCount] = nullptr;
        break;
    }
    ExitCritical();

    if (handle != nullptr)
    {
        vTaskDelete(static_cast<TaskHandle_t>(handle));
        handle = nullptr;
    }
}

void Task::Start()
{
    // Idempotent, so StartAll() can be called again once more tasks are built.
    if (handle != nullptr)
        return;

    xTaskCreate(TaskEntry, name, stackDepth, this, priority, reinterpret_cast<TaskHandle_t *>(&handle));
}

void Task::StartAll()
{
    for (uint8_t i = 0; i < taskCount; i++)
        tasks[i]->Start();
}

void Task::Suspend()
{
    if (handle != nullptr)
        vTaskSuspend(static_cast<TaskHandle_t>(handle));
}

void Task::Resume()
{
    if (handle != nullptr)
        vTaskResume(static_cast<TaskHandle_t>(handle));
}

void Task::SuspendSelf()
{
    vTaskSuspend(nullptr);
}

void Task::SetPriority(uint32_t priority)
{
    this->priority = priority;
    if (handle != nullptr)
        vTaskPrioritySet(static_cast<TaskHandle_t>(handle), priority);
}

void Task::TaskEntry(void *param)
{
    Task *const self = static_cast<Task *>(param);
    self->Execute();
    self->handle = nullptr;
    vTaskDelete(nullptr);
}

void Task::Execute()
{
    SetupPeripherals();

    for (;;)
    {
        Run();
    }
}

void Task::Notify(uint32_t value)
{
    if (handle != nullptr)
        xTaskNotify(static_cast<TaskHandle_t>(handle), value, eSetValueWithOverwrite);
}

bool Task::WaitForNotification(uint32_t &value, uint32_t timeoutMs)
{
    TickType_t ticks = (timeoutMs == WaitForever) ? portMAX_DELAY : pdMS_TO_TICKS(timeoutMs);
    return xTaskNotifyWait(0xFFFFFFFFu, 0xFFFFFFFFu, &value, ticks) == pdTRUE;
}

void Task::Delay(uint32_t ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}

void Task::DelayUntil(uint32_t &lastWakeMs, uint32_t periodMs)
{
    TickType_t lastWakeTick = pdMS_TO_TICKS(lastWakeMs);
    vTaskDelayUntil(&lastWakeTick, pdMS_TO_TICKS(periodMs));
    lastWakeMs = lastWakeTick * portTICK_PERIOD_MS;
}

uint32_t Task::GetTickMs()
{
    return xTaskGetTickCount() * portTICK_PERIOD_MS;
}

uint32_t Task::GetDeadlineMs(uint32_t timeoutMs)
{
    return GetTickMs() + timeoutMs;
}

uint32_t Task::GetRemainingMs(uint32_t deadlineMs)
{
    // The signed difference keeps working across the wraparound of the tick
    // counter, which a plain comparison of the two values would not survive.
    int32_t remaining = static_cast<int32_t>(deadlineMs - GetTickMs());
    return (remaining > 0) ? static_cast<uint32_t>(remaining) : 0;
}

void Task::EnterCritical()
{
    if (xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED)
    {
        taskENTER_CRITICAL();
        return;
    }

    // The nesting counter of the port only starts counting from zero once the
    // scheduler runs, so the matching exit would not restore the interrupts and
    // everything built before that would run with them masked. Saving the mask
    // here and putting it back on the way out keeps the pair symmetric.
    uint32_t mask = taskENTER_CRITICAL_FROM_ISR();

    if (setupCriticalNesting == 0)
        setupInterruptMask = mask;

    setupCriticalNesting++;
}

void Task::ExitCritical()
{
    if (xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED)
    {
        taskEXIT_CRITICAL();
        return;
    }

    if (setupCriticalNesting > 0 && --setupCriticalNesting == 0)
        taskEXIT_CRITICAL_FROM_ISR(setupInterruptMask);
}
