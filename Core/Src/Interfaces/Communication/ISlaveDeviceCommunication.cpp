#include "ISlaveDeviceCommunication.h"
#include "../../FreeRTOS/Mutex.h"
#include "../../FreeRTOS/Semaphore.h"

ISlaveDeviceCommunication::ISlaveDeviceCommunication(uint8_t address, uint32_t receiveBufferSize, uint32_t transmitBufferSize)
    : IBufferedCommunication(receiveBufferSize, transmitBufferSize)
{
  this->address = address;
  receivedBytes = 0;
  frameComplete = false;
  readMutex = new Mutex();
  writeMutex = new Mutex();
  frameReceived = new BinarySemaphore();
}

ISlaveDeviceCommunication::~ISlaveDeviceCommunication()
{
  delete readMutex;
  delete writeMutex;
  delete frameReceived;
}

bool ISlaveDeviceCommunication::Send(const char *message)
{
  uint32_t size = 0;
  while (message[size])
    size++;

  return Send(message, size);
}

bool ISlaveDeviceCommunication::Send(const void *data, uint32_t size)
{
  if (size >= GetTransmitBufferSize())
    return false;

  const uint8_t *bytes = (const uint8_t *)data;

  writeMutex->Lock();
  for (uint32_t i = 0; i < size; i++)
    PushTransmit(bytes[i]);
  writeMutex->Unlock();

  return true;
}

uint32_t ISlaveDeviceCommunication::Read(void *buffer, uint32_t size, uint32_t timeoutMs)
{
  if (!readMutex->Lock(timeoutMs))
    return 0;

  if (!frameReceived->Take(timeoutMs))
  {
    readMutex->Unlock();
    return 0;
  }

  uint8_t *bytes = (uint8_t *)buffer;
  uint32_t readCounter = 0;
  uint8_t datum;

  while (readCounter < size && PopReceive(&datum))
    bytes[readCounter++] = datum;

  frameComplete = false;
  readMutex->Unlock();
  return readCounter;
}

bool ISlaveDeviceCommunication::HasReceivedData() const { return frameComplete; }

uint8_t ISlaveDeviceCommunication::GetAddress() const { return address; }

void ISlaveDeviceCommunication::HandleWriteFromISR()
{
  uint8_t datum;

  // Nothing queued: keep the bus moving by sending a filler byte, the master
  // decides when to stop reading.
  if (!PopTransmit(&datum))
    datum = 0xFF;

  WriteDataRegister(datum);
}

void ISlaveDeviceCommunication::HandleReadFromISR()
{
  PushReceive(ReadDataRegister());
  receivedBytes++;
}

void ISlaveDeviceCommunication::HandleStopFromISR()
{
  if (receivedBytes == 0)
    return;

  receivedBytes = 0;
  frameComplete = true;
  frameReceived->GiveFromISR();
}
