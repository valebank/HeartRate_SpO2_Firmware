#ifndef IINPUT_H_
#define IINPUT_H_

#include "../../FreeRTOS/Task.h"
#include <stdint.h>

class ISemaphore;

/**
 * Interface to manage a debounced digital input.
 *
 * Debouncing runs on its own task, so the application never polls the pin:
 * one task interested in the input blocks on WaitForChange() and is woken only
 * when the debounced state actually changes. Only one task at a time may wait
 * on a given input: see WaitForChange() for why.
 *
 * The task is not started by the constructor: the input registers itself with
 * Task, and Task::StartAll() launches it together with the rest of the tasks
 * in the project. Only an input built after that call needs its own Start().
 */
class IInput : private Task
{
public:
  enum class ModeEnum
  {
    Polling,  /* A periodic task samples the pin.                       */
    Interrupt /* An ISR wakes the debounce task on each pin edge.       */
  };

  static constexpr uint32_t WaitForever = 0xFFFFFFFFU;

  IInput(ModeEnum mode = ModeEnum::Polling, uint8_t bounces = 5, uint32_t periodMs = 10);
  virtual ~IInput();

  /** Starts the debounce task. Only needed after Task::StartAll() has run. */
  void Start();

  /**
   * Gets the current debounced state of the input.
   *
   * @returns True when the input is active, according to its activity level.
   */
  bool Get() const;

  /**
   * Blocks the calling task until the debounced state changes.
   *
   * SINGLE CONSUMER ONLY. Exactly one task may wait on a given input. The
   * change is signalled with a binary semaphore, so each change wakes a
   * single waiting task, chosen by priority: a second waiter would silently
   * steal changes from the first. Two tasks that need the same input call
   * for a change queue per consumer, not for a second call to this method.
   *
   * The signal is latched and saturates at one, so a change is never counted
   * twice: a change that happens while nobody is waiting makes the next call
   * return at once, and a press and release closer together than the
   * consumer takes to react are reported as one change. Read Get() to learn
   * which state was actually reached.
   *
   * @param timeoutMs Maximum time to wait for a change.
   *
   * @returns True when the state changed. False on timeout.
   */
  bool WaitForChange(uint32_t timeoutMs = WaitForever);

  /**
   * Notifies a pin edge from the EXTI ISR.
   * DO NOT call this method from task context.
   */
  void HandleEdge();

protected:
  virtual bool PinGet() const = 0;

private:
  ModeEnum mode;
  ISemaphore *edgeSemaphore;   /* non-null only in Interrupt mode */
  ISemaphore *changeSemaphore; /* signals debounced state changes */
  uint8_t bounces;
  uint8_t counter;
  bool status;
  uint32_t periodMs;
  uint32_t lastWake;

  void SetupPeripherals() override;
  void Run() override;
  void Update();
};

#endif /* IINPUT_H_ */
