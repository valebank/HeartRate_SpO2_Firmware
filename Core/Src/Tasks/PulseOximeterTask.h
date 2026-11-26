#ifndef TASKS_PULSEOXIMETERTASK_H_
#define TASKS_PULSEOXIMETERTASK_H_

#include "../FreeRTOS/Task.h"
#include "../Services/PulseOximeter/PulseOximeter.h"
#include "LcdDisplayTask.h"
#include <stdint.h>

class IPin;
class IPulseSensor;
class ISerialCommunication;
class HttpRequestTask;

/**
 * Owns the pulse sensor and turns what it reads into a measurement.
 *
 * The task sleeps between reads and wakes up only to take the samples the
 * sensor already has, so the bus is used just as often as it is worth it. The
 * period comes from the sample rate of the sensor, and is short enough that
 * its buffer never fills up.
 *
 * It is also the only place the measurement is reported from: the display
 * shows what is going on, the led says whether the sensor is being used, the
 * serial port traces every new value, and the measurement is sent away once
 * the finger leaves the sensor, which is when it is finally complete.
 *
 * The sensor is brought up inside the task, because its startup sequence needs
 * timed waits, and it is given another chance whenever it stops answering.
 */
class PulseOximeterTask : public Task
{
public:
    /**
     * @param sensor The sensor to measure with. It is initialized by this task.
     * @param led Turned on while a finger is being measured. May be null.
     * @param display Where the measurement is shown. May be null.
     * @param trace Serial port every new measurement is written to. May be null.
     * @param http Where the finished measurement is sent. May be null.
     */
    PulseOximeterTask(IPulseSensor *sensor, IPin *led,
                      ISerialCommunication *trace,
                      LcdDisplayTask *lcdDisplayTask,
                      HttpRequestTask *httpRequestTask);

    ~PulseOximeterTask() override;

    /**
     * Throws the current measurement away and starts a new one.
     * Thread-safe: may be called from any task, and returns without waiting.
     */
    void RestartMeasurement();

protected:
    void SetupPeripherals() override;
    void Run() override;

private:
    /** Value carried by the notification that asks for a new measurement. */
    static const uint32_t RestartCommand = 1;

    /** Time between the attempts at bringing a silent sensor back. */
    static const uint32_t SensorRetryPeriodMs = 1000;

    /** Stands for a measurement whose progress was not written yet. */
    static const uint8_t NoProgressStep = 255;

    IPulseSensor *sensor;
    IPin *led;
    ISerialCommunication *trace;
    LcdDisplayTask *lcdDisplayTask;
    HttpRequestTask *httpRequestTask;

    PulseOximeter *oximeter;
    PulseOximeter::ResultStruct lastResult;
    PulseOximeter::StatusEnum lastStatus;
    bool hasResult;
    uint32_t readPeriodMs;

    /* When a sensor that stopped answering is worth trying again. */
    uint32_t nextRetryMs;

    /* The last progress already written, so the same one is not written again
       on every read. */
    uint8_t lastProgressStep;

    /** Turns the led on while the sensor is covered by a finger. */
    void UpdateLed(PulseOximeter::StatusEnum status);
    /** Shows the initial sensor status before serial tracing starts. */
    void UpdateDisplay(PulseOximeter::StatusEnum status);
    /** Shows a serial trace line on the display, split across its two rows. */
    void ShowTrace(const char *text);
    /** Writes a measurement on the serial port. */
    void Trace(const PulseOximeter::ResultStruct &result);
    /** Writes what the oximeter is doing on the serial port. */
    void TraceStatus(PulseOximeter::StatusEnum status);
    /** Writes how far the measurement got, when it got further than said. */
    void TraceProgress(PulseOximeter::StatusEnum status);
    /** Gets how far the measurement got, rounded down to tens. */
    uint8_t GetProgressStep() const;
    /** Writes why a measurement was cut short, when one was. */
    void TraceDrop();
    /** Writes a single line on the serial port, when there is one. */
    void TraceLine(const char *text);
    /** Sends the last measurement away, once the finger left the sensor. */
    void PublishResult();
};

#endif /* TASKS_PULSEOXIMETERTASK_H_ */
