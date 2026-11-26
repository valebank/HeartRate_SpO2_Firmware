#include "PulseOximeterTask.h"
#include "../Interfaces/Communication/ISerialCommunication.h"
#include "../Interfaces/IPin.h"
#include "../Interfaces/Sensors/IPulseSensor.h"
#include "../Models/MeasurementRequest.h"
#include "HttpRequestTask.h"
#include <stdio.h>
#include <string.h>

/** Room the task needs, mostly taken by the lines and the body it lays out. */
static const uint16_t StackDepth = 768;

/** Samples every read aims at, as a part of what a single batch can hold. */
static const uint32_t TargetSamplesPerRead = PULSE_OXIMETER_BATCH_SIZE / 2;

/** Bounds of the time between reads, whatever the sample rate suggests. */
static const uint32_t MinimumReadPeriodMs = 20;
static const uint32_t MaximumReadPeriodMs = 200;

PulseOximeterTask::PulseOximeterTask(IPulseSensor *sensor, IPin *led,
                                     ISerialCommunication *trace,
                                     LcdDisplayTask *lcdDisplayTask,
                                     HttpRequestTask *httpRequestTask) : Task("PulseOximeter", StackDepth)
{
    this->sensor = sensor;
    this->led = led;
    this->trace = trace;
    this->lcdDisplayTask = lcdDisplayTask;
    this->httpRequestTask = httpRequestTask;

    // Which reading means that there is a finger on the sensor is something
    // only the sensor knows: the same light is a different number on each one.
    this->oximeter = new PulseOximeter(sensor, sensor->GetFingerThreshold());
    this->lastStatus = PulseOximeter::StatusEnum::WaitingFinger;
    this->hasResult = false;
    this->nextRetryMs = 0;
    this->lastProgressStep = NoProgressStep;

    this->lastResult.heartRate = 0;
    this->lastResult.spO2 = 0;
    this->lastResult.heartRateValid = false;
    this->lastResult.spO2Valid = false;

    // Reading often enough that the sensor buffer never fills up is what keeps
    // the measurement continuous, and the rate the sensor delivers at is what
    // says how often that is.
    uint32_t sampleRate = sensor->GetSampleRate();
    readPeriodMs = sampleRate > 0 ? (TargetSamplesPerRead * 1000) / sampleRate : MaximumReadPeriodMs;

    if (readPeriodMs < MinimumReadPeriodMs)
        readPeriodMs = MinimumReadPeriodMs;

    if (readPeriodMs > MaximumReadPeriodMs)
        readPeriodMs = MaximumReadPeriodMs;
}

PulseOximeterTask::~PulseOximeterTask()
{
    delete oximeter;
}

void PulseOximeterTask::RestartMeasurement()
{
    // The measurement belongs to this task, so the caller only asks for it and
    // goes on with its own work.
    Notify(RestartCommand);
}

void PulseOximeterTask::SetupPeripherals()
{
    if (led != nullptr)
        led->Clear();

    // Bringing the sensor up needs timed waits, which is why it happens here
    // and not before the scheduler started.
    sensor->Initialize();

    UpdateDisplay(oximeter->GetStatus());
}

void PulseOximeterTask::Run()
{
    uint32_t command = 0;

    // Sleeps until the sensor is worth reading again, and wakes up earlier
    // when someone asks for a new measurement.
    if (WaitForNotification(command, readPeriodMs) && command == RestartCommand)
    {
        oximeter->Restart();
        hasResult = false;
    }

    // A sensor that is not answering gets another chance every now and then:
    // it may have just been plugged in. Trying on every read instead would
    // spend the whole period on transfers nobody answers, because a bus that
    // went quiet only reports it once each of them times out, and the reset
    // that follows already takes longer than the period itself.
    if (sensor->HasError() && Task::GetRemainingMs(nextRetryMs) == 0)
    {
        // Every attempt that fails says why, which also doubles as a sign of
        // life: a task that stopped altogether writes nothing at all, and that
        // reads exactly the same as a sensor that is simply not there.
        if (!sensor->Initialize())
            TraceLine(sensor->GetErrorText());

        nextRetryMs = Task::GetDeadlineMs(SensorRetryPeriodMs);
    }

    oximeter->Update();

    PulseOximeter::StatusEnum status = oximeter->GetStatus();

    // What ended a measurement is written before what the measurement did, so
    // a reading that never finishes says why on its own.
    TraceDrop();

    // The finger left the sensor, so the measurement it gave is finished and
    // is the one worth sending away. It goes out before the new one is taken,
    // which is what keeps it from being sent with values it never had.
    if (lastStatus == PulseOximeter::StatusEnum::Ready && status != PulseOximeter::StatusEnum::Ready)
        PublishResult();

    // Every change is traced, so a serial port is enough to follow the whole
    // measurement on a board that has no display attached to it.
    if (status != lastStatus)
        TraceStatus(status);

    // How far the measurement got, which is what says that it is advancing and
    // not stuck waiting for a finger that is never still enough.
    TraceProgress(status);

    // Written after the state it belongs to, so a measurement never shows up
    // before the line that says it is ready.
    PulseOximeter::ResultStruct result;

    if (oximeter->TryGetResult(result))
    {
        lastResult = result;
        hasResult = true;
        Trace(result);
    }

    UpdateLed(status);
    lastStatus = status;
}

void PulseOximeterTask::UpdateLed(PulseOximeter::StatusEnum status)
{
    // The led tells whether the sensor is being used: it stays on from the
    // moment a finger covers it until it is taken away.
    if (status == PulseOximeter::StatusEnum::Measuring || status == PulseOximeter::StatusEnum::Ready)
        led->Set();
    else
        led->Clear();
}

void PulseOximeterTask::UpdateDisplay(PulseOximeter::StatusEnum status)
{
    char firstLine[LcdDisplayTask::ColumnCount + 1];
    char secondLine[LcdDisplayTask::ColumnCount + 1];

    switch (status)
    {
    case PulseOximeter::StatusEnum::WaitingFinger:
        strcpy(firstLine, "Coloque el dedo");
        strcpy(secondLine, "en el sensor");
        break;

    case PulseOximeter::StatusEnum::Measuring:
        strcpy(firstLine, "Midiendo...");
        snprintf(secondLine, sizeof(secondLine), "Espere: %u%%", (unsigned int)GetProgressStep());
        break;

    case PulseOximeter::StatusEnum::Ready:
        if (lastResult.heartRateValid)
            snprintf(firstLine, sizeof(firstLine), "Pulso: %d BPM", (int)lastResult.heartRate);
        else
            strcpy(firstLine, "Pulso: invalido");

        if (lastResult.spO2Valid)
            snprintf(secondLine, sizeof(secondLine), "SpO2:  %d %%", (int)lastResult.spO2);
        else
            strcpy(secondLine, "SpO2:  invalido");

        break;

    case PulseOximeter::StatusEnum::SensorError:
    default:
        strcpy(firstLine, "Error de sensor");
        strcpy(secondLine, "Revise conexion");
        break;
    }

    lcdDisplayTask->Show(firstLine, secondLine);
}

void PulseOximeterTask::ShowTrace(const char *text)
{
    if (lcdDisplayTask == nullptr || text == nullptr)
        return;

    char firstLine[LcdDisplayTask::ColumnCount + 1] = {0};
    char secondLine[LcdDisplayTask::ColumnCount + 1] = {0};
    uint8_t row = 0;
    uint8_t column = 0;

    while (*text != '\0' && *text != '\r' && *text != '\n')
    {
        if (column == LcdDisplayTask::ColumnCount)
        {
            row++;
            column = 0;
        }

        if (row >= LcdDisplayTask::RowCount)
            break;

        if (row == 0)
            firstLine[column++] = *text++;
        else
            secondLine[column++] = *text++;
    }

    lcdDisplayTask->Show(firstLine, secondLine);
}

void PulseOximeterTask::Trace(const PulseOximeter::ResultStruct &result)
{
    char heartRate[8];
    char saturation[8];
    char line[48];

    // A value that did not come out plausible is written as such, instead of
    // sending a zero that reads like a measurement.
    if (result.heartRateValid)
        snprintf(heartRate, sizeof(heartRate), "%d", (int)result.heartRate);
    else
        strcpy(heartRate, "--");

    if (result.spO2Valid)
        snprintf(saturation, sizeof(saturation), "%d", (int)result.spO2);
    else
        strcpy(saturation, "--");

    snprintf(line, sizeof(line), "Pulso: %s BPM | SpO2: %s %%\r\n", heartRate, saturation);
    trace->Send(line);
    ShowTrace(line);
}

void PulseOximeterTask::TraceStatus(PulseOximeter::StatusEnum status)
{
    switch (status)
    {
    case PulseOximeter::StatusEnum::WaitingFinger:
        TraceLine("Estado: esperando dedo");
        break;

    case PulseOximeter::StatusEnum::Measuring:
        TraceLine("Estado: midiendo");
        break;

    case PulseOximeter::StatusEnum::Ready:
        TraceLine("Estado: listo");
        break;

    default:
        // The reason is not repeated here: every retry writes it on its own.
        TraceLine("Estado: error de sensor");
        break;
    }
}

void PulseOximeterTask::TraceProgress(PulseOximeter::StatusEnum status)
{
    if (status != PulseOximeter::StatusEnum::Measuring)
    {
        // Anything else is a measurement that has not started or that already
        // ended, and the next one is counted from the beginning again.
        lastProgressStep = NoProgressStep;
        return;
    }

    uint8_t step = GetProgressStep();

    // Only what the count has not said yet is written. A measurement that goes
    // backwards is written as well, because it is worth knowing: it means
    // values that agreed were pushed out by ones that do not.
    if (step == lastProgressStep)
        return;

    char line[24];

    snprintf(line, sizeof(line), "Midiendo: %u%%", (unsigned int)step);
    TraceLine(line);

    lastProgressStep = step;
}

uint8_t PulseOximeterTask::GetProgressStep() const
{
    // Rounded down to tens. The measurement advances several times a second,
    // and a count that moves by one every time is a display being redrawn
    // constantly and a serial port full of lines that all say the same thing.
    return (uint8_t)((oximeter->GetProgress() / 10) * 10);
}

void PulseOximeterTask::TraceDrop()
{
    switch (oximeter->TakeLastDrop())
    {
    case PulseOximeter::DropEnum::Dark:
        TraceLine("Medicion cortada: sensor destapado");
        break;

    case PulseOximeter::DropEnum::Movement:
        TraceLine("Medicion cortada: se movio el dedo");
        break;

    case PulseOximeter::DropEnum::NoPulse:
        TraceLine("Medicion cortada: sin latido");
        break;

    default:
        break;
    }
}

void PulseOximeterTask::TraceLine(const char *text)
{
    trace->Send(text);
    trace->Send("\r\n");
    ShowTrace(text);
}

void PulseOximeterTask::PublishResult()
{
    if (httpRequestTask == nullptr)
        return;

    // The endpoint takes a heart rate and a saturation, with no way of saying
    // that one of them is not to be trusted. A value that did not come out
    // plausible would therefore travel as a number like any other, so a
    // measurement missing either of them is not reported at all.
    if (!hasResult || !lastResult.heartRateValid || !lastResult.spO2Valid)
    {
        TraceLine("Envio: medicion incompleta, no se envia");
        return;
    }

    MeasurementRequest measurement((double)lastResult.heartRate, (double)lastResult.spO2);

    // Queueing returns right away, whether the measurement is taken or the
    // queue was already full, so a slow network never holds the measuring back.
    if (httpRequestTask->Enqueue(measurement))
        TraceLine("Envio: medicion encolada");
    else
        TraceLine("Envio: cola llena, medicion descartada");
}
