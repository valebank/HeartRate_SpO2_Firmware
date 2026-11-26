#ifndef TASKS_BUTTONTASK_H_
#define TASKS_BUTTONTASK_H_

#include "../FreeRTOS/Task.h"
#include <stdint.h>

class IInput;
class PulseOximeterTask;

/**
 * Reacts to the user button.
 *
 * Every press throws the current measurement away and starts a new one, which
 * is the way out of a reading that was taken with a badly placed finger.
 *
 * The task blocks on the debounced input, so the button is never polled from
 * here, and asking for a new measurement returns right away, so a press is
 * never missed while the sensor is busy.
 */
class ButtonTask : public Task
{
public:
    ButtonTask(IInput *button, PulseOximeterTask *pulseOximeterTask);

protected:
    void Run() override;

private:
    IInput *button;
    PulseOximeterTask *pulseOximeterTask;
};

#endif /* TASKS_BUTTONTASK_H_ */
