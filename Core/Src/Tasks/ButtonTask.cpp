#include "ButtonTask.h"
#include "../Interfaces/Input/IInput.h"
#include "PulseOximeterTask.h"

ButtonTask::ButtonTask(IInput *button, PulseOximeterTask *pulseOximeterTask) : Task("Button")
{
    this->button = button;
    this->pulseOximeterTask = pulseOximeterTask;
}

void ButtonTask::Run()
{
    // Blocks until the debounced input changes state.
    if (!button->WaitForChange())
        return;

    // Only the press is meaningful; the release is ignored.
    if (!button->Get())
        return;

    pulseOximeterTask->RestartMeasurement();
}
