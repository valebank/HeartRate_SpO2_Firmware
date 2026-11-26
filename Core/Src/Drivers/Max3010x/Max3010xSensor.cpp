#include "Max3010xSensor.h"
#include "../../FreeRTOS/Mutex.h"
#include "../../FreeRTOS/Task.h"
#include "../../Interfaces/Communication/IMasterDeviceCommunication.h"
#include <stdio.h>

// Time given to the sensor to complete its startup reset, and time waited
// between the reads that check whether it already did.
static const uint32_t ResetTimeoutMs = 100;
static const uint32_t ResetPollIntervalMs = 2;

// Consecutive failed transfers after which the sensor is considered unplugged.
static const uint32_t MaxFailures = 5;

// Attempts a single register access is given before it is taken as failed.
//
// A transfer nobody answers is not always a sensor that is not there: a bus
// with a weak pull-up, a long wire or a supply that dips loses one transfer
// and answers the next one. Giving up on the first of those is what throws
// away a configuration that was almost through, and leaves the sensor being
// reset over and over instead of measuring.
static const uint32_t TransferAttempts = 3;

// Time left between those attempts, so the bus is not asked again inside the
// same disturbance that made the previous one fail.
static const uint32_t TransferRetryMs = 1;

Max3010xSensor::Max3010xSensor(IMasterDeviceCommunication *i2c,
                               uint8_t deviceAddress,
                               uint32_t sampleRate,
                               uint32_t fingerThreshold,
                               const DeviceStruct &device)
{
  this->i2c = i2c;
  this->mutex = new Mutex();
  this->deviceAddress = deviceAddress;
  this->device = device;
  this->sampleRate = sampleRate;
  this->fingerThreshold = fingerThreshold;
  this->failures = 0;
  this->initialized = false;
  this->lastResult = IMasterDeviceCommunication::ResultEnum::Success;
  this->lastSampleMs = 0;

  // Whatever does not fit in a single transfer stays in the sensor buffer and
  // is taken on the next read, so the buffer of the driver is what bounds it.
  this->maxSamplesPerRead = device.sampleLength > 0
                                ? device.readBufferSize / device.sampleLength
                                : 0;

  snprintf(lastError, sizeof(lastError), "sin inicializar");
}

Max3010xSensor::~Max3010xSensor()
{
  delete mutex;
}

bool Max3010xSensor::Initialize()
{
  mutex->Lock();

  initialized = Configure();

  // A sensor that answered the whole configuration starts with a clean count,
  // whatever happened while it was being reset. One that did not keeps the
  // failures it collected, so it still reads as broken instead of looking
  // healthy again after every retry.
  if (initialized)
  {
    failures = 0;

    // The silence is counted from here, so a sensor that comes up and never
    // delivers anything is caught just like one that stops later on.
    lastSampleMs = Task::GetTickMs();
  }

  mutex->Unlock();
  return initialized;
}

uint32_t Max3010xSensor::GetSampleRate() const { return sampleRate; }

uint32_t Max3010xSensor::GetFingerThreshold() const { return fingerThreshold; }

bool Max3010xSensor::HasError() const { return !initialized || failures >= MaxFailures; }

const char *Max3010xSensor::GetErrorText() const { return lastError; }

uint32_t Max3010xSensor::ReadSamples(SampleStruct *samples, uint32_t maxSamples)
{
  if (samples == nullptr || maxSamples == 0)
    return 0;

  mutex->Lock();

  if (!initialized)
  {
    mutex->Unlock();
    return 0;
  }

  uint32_t count = GetAvailableSamples();

  if (count > maxSamples)
    count = maxSamples;

  // Whatever does not fit in a single transfer stays in the sensor buffer and
  // is taken on the next read.
  if (count > maxSamplesPerRead)
    count = maxSamplesPerRead;

  if (count == 0)
  {
    CheckForSilence();

    mutex->Unlock();
    return 0;
  }

  if (!ReadRegister(device.fifoDataRegister, device.readBuffer, count * device.sampleLength))
  {
    // The sensor may have already clocked out part of the samples before the
    // transfer broke, which leaves its buffer pointing at the middle of one.
    // Starting the buffer over is what keeps every later read from coming back
    // shifted by a few bytes, which reads as light that is always there and
    // leaves the measurement stuck on a finger that is not on the sensor.
    ClearFifo();

    mutex->Unlock();
    return 0;
  }

  lastSampleMs = Task::GetTickMs();

  // The bytes of every sample are laid out the way each sensor of the family
  // stores them, which is the only part of a read that is not shared.
  for (uint32_t i = 0; i < count; i++)
    DecodeSample(&device.readBuffer[i * device.sampleLength], samples[i]);

  mutex->Unlock();
  return count;
}

bool Max3010xSensor::Configure()
{
  // Check that the sensor is actually there before configuring it.
  if (!CheckPartId())
    return false;

  if (!Reset())
    return false;

  if (!ConfigureSampling())
    return false;

  // Start measuring with an empty buffer.
  if (!ClearFifo())
  {
    SetLastError("vaciando el buffer");
    return false;
  }

  lastError[0] = '\0';
  return true;
}

bool Max3010xSensor::CheckPartId()
{
  uint8_t partId = 0;

  if (!ReadRegister(device.partIdRegister, &partId, 1))
  {
    SetLastError("leyendo el ID");
    return false;
  }

  if (partId != device.expectedPartId)
  {
    // Something answered, but it is not this sensor: either the address is
    // shared with another device or the bus is picking up noise.
    snprintf(lastError, sizeof(lastError), "ID 0x%02X, se esperaba 0x%02X",
             (unsigned int)partId, (unsigned int)device.expectedPartId);
    return false;
  }

  return true;
}

bool Max3010xSensor::Reset()
{
  // Restore the factory configuration.
  if (!WriteRegister(device.modeRegister, ResetMask))
  {
    SetLastError("pidiendo el reset");
    return false;
  }

  if (!WaitForReset())
  {
    SetLastError("esperando el reset");
    return false;
  }

  return true;
}

bool Max3010xSensor::WaitForReset()
{
  uint32_t deadline = Task::GetDeadlineMs(ResetTimeoutMs);

  while (Task::GetRemainingMs(deadline) > 0)
  {
    // The sensor is busy while it resets, so it is given time to answer
    // instead of being asked again right away.
    Task::Delay(ResetPollIntervalMs);

    uint8_t mode = ResetMask;

    // A read left unanswered is not a failure by itself here: a sensor in the
    // middle of a reset is allowed not to answer. Only running out of time is.
    if (ReadRegister(device.modeRegister, &mode, 1) && (mode & ResetMask) == 0)
      return true;
  }

  return false;
}

bool Max3010xSensor::ClearFifo()
{
  // The write pointer, the overflow counter and the read pointer sit next to
  // each other in every sensor of the family, and zeroing the three of them is
  // what leaves the buffer empty and both pointers pointing at the same place.
  // Stopping at the first one that goes unanswered is what keeps the reason of
  // the failure being the one that failed: carrying on would leave the last
  // transfer, the one that worked, as the explanation of the whole thing.
  return WriteRegister(device.fifoPointerRegister, 0x00) &&
         WriteRegister((uint8_t)(device.fifoPointerRegister + 1), 0x00) &&
         WriteRegister((uint8_t)(device.fifoPointerRegister + 2), 0x00);
}

uint32_t Max3010xSensor::GetAvailableSamples()
{
  uint8_t pointers[3];

  if (!ReadRegister(device.fifoPointerRegister, pointers, sizeof(pointers)))
    return 0;

  uint32_t writePointer = pointers[0] % device.fifoDepth;
  uint32_t overflow = pointers[1];
  uint32_t readPointer = pointers[2] % device.fifoDepth;

  // The sensor buffer is circular, so the distance between both pointers is
  // the amount of samples waiting to be read.
  uint32_t available = (writePointer + device.fifoDepth - readPointer) % device.fifoDepth;

  // Both pointers also meet when the buffer filled completely and wrapped
  // around, which is what the overflow counter tells apart from an empty one.
  if (available == 0 && overflow > 0)
    available = device.fifoDepth;

  return available;
}

void Max3010xSensor::CheckForSilence()
{
  // The tick counter wraps, and the unsigned difference is what survives it.
  if (Task::GetTickMs() - lastSampleMs < SilenceTimeoutMs)
    return;

  // The sensor is still acknowledging every transfer, and its buffer is simply
  // always empty. That is not a sensor with nothing to say: a configured one
  // never stops sampling. It is a sensor that lost its configuration, which is
  // what a supply that dipped underneath it leaves behind, and reading the
  // mode back says whether it went home to the state it powers up in.
  uint8_t mode = 0;
  ReadRegister(device.modeRegister, &mode, 1);

  snprintf(lastError, sizeof(lastError), "sin muestras, modo 0x%02X", (unsigned int)mode);

  // Reported as broken, because being configured again is the only way back
  // and the owner of the sensor is the one that can do it.
  initialized = false;
}

void Max3010xSensor::SetLastError(const char *step)
{
  const char *reason;

  // How the transfer ended is what separates a sensor nobody powered from a
  // bus that cannot even be driven, and they are not fixed the same way.
  switch (lastResult)
  {
  case IMasterDeviceCommunication::ResultEnum::NackReceived:
    reason = "sin ACK";
    break;

  case IMasterDeviceCommunication::ResultEnum::BusError:
    reason = "error de bus";
    break;

  case IMasterDeviceCommunication::ResultEnum::Timeout:
    reason = "timeout";
    break;

  default:
    reason = "sin respuesta";
    break;
  }

  snprintf(lastError, sizeof(lastError), "%s: %s", step, reason);
}

void Max3010xSensor::RegisterResult(bool succeeded)
{
  if (succeeded)
  {
    failures = 0;
    return;
  }

  if (failures < MaxFailures)
    failures++;
}

bool Max3010xSensor::WriteRegister(uint8_t registerAddress, uint8_t value)
{
  for (uint32_t attempt = 0; attempt < TransferAttempts; attempt++)
  {
    if (attempt > 0)
      Task::Delay(TransferRetryMs);

    lastResult = i2c->WriteRegister(deviceAddress, registerAddress, value);

    if (lastResult == IMasterDeviceCommunication::ResultEnum::Success)
    {
      RegisterResult(true);
      return true;
    }
  }

  // Every attempt went unanswered, so this counts as a single failure: what is
  // being counted is the sensor going quiet, not how often it was asked.
  RegisterResult(false);
  return false;
}

bool Max3010xSensor::ReadRegister(uint8_t registerAddress, void *buffer, uint32_t size)
{
  for (uint32_t attempt = 0; attempt < TransferAttempts; attempt++)
  {
    if (attempt > 0)
      Task::Delay(TransferRetryMs);

    lastResult = i2c->ReadRegister(deviceAddress, registerAddress, buffer, size);

    if (lastResult == IMasterDeviceCommunication::ResultEnum::Success)
    {
      RegisterResult(true);
      return true;
    }
  }

  RegisterResult(false);
  return false;
}
