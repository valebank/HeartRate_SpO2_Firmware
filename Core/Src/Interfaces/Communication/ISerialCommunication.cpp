#include "ISerialCommunication.h"
#include "../../FreeRTOS/Mutex.h"
#include "../../FreeRTOS/Semaphore.h"
#include "../../FreeRTOS/Task.h"

ISerialCommunication::ISerialCommunication(uint32_t rxBufferSize, uint32_t txBufferSize)
    : IBufferedCommunication(rxBufferSize, txBufferSize)
{
  isTransmiting = false;
  readerCounter = 0;
  txMutex = new Mutex();
  rxMutex = new Mutex();
  rxDataSemaphore = new CountingSemaphore(rxBufferSize, 0);
}

ISerialCommunication::~ISerialCommunication()
{
  delete txMutex;
  delete rxMutex;
  delete rxDataSemaphore;
}

bool ISerialCommunication::Send(const char *message, uint32_t timeoutMs)
{
  uint32_t size = 0;
  while (message[size])
    size++;

  return Send((const void *)message, size, timeoutMs);
}

bool ISerialCommunication::Send(const void *data, uint32_t size, uint32_t timeoutMs)
{
  // The whole call is bounded, the mutex included: a task already stuck on the
  // port must not be able to take every other writer down with it.
  uint32_t deadline = Task::GetDeadlineMs(timeoutMs);

  if (!txMutex->Lock(timeoutMs))
    return false;

  bool queued = true;

  for (uint32_t i = 0; i < size && queued; i++)
    queued = PushOrWaitForRoom(((const uint8_t *)data)[i], deadline);

  TriggerTransmit();
  txMutex->Unlock();
  return queued;
}

bool ISerialCommunication::Read(void *buffer, uint32_t size, uint32_t timeoutMs)
{
  uint8_t datum;
  char *newMessage = (char *)buffer;

  if (!rxMutex->Lock(timeoutMs))
    return false;

  while (readerCounter < size)
  {
    if (!rxDataSemaphore->Take(timeoutMs))
    {
      rxMutex->Unlock();
      return false;
    }

    // A count without a byte behind it means the buffer was flushed between
    // the push and this take. Dropping the count instead of storing whatever
    // datum holds keeps the stream aligned and never yields garbage.
    if (!PopReceive(&datum))
      continue;

    newMessage[readerCounter++] = datum;
  }

  readerCounter = 0;
  rxMutex->Unlock();
  return true;
}

bool ISerialCommunication::PushOrWaitForRoom(uint8_t datum, uint32_t deadlineMs)
{
  // Starting the transmission first is what frees the room being waited for:
  // the interrupt drains the buffer while this task is blocked, so a message
  // longer than the buffer no longer wraps over the bytes still to be sent.
  while (!PushTransmit(datum))
  {
    // A port whose interrupt is no longer draining anything never frees room
    // again, and waiting on it forever is what turns a line of trace into a
    // task that never comes back.
    if (Task::GetRemainingMs(deadlineMs) == 0)
      return false;

    TriggerTransmit();
    Task::Delay(1);
  }

  return true;
}

void ISerialCommunication::TriggerTransmit()
{
  Task::EnterCritical();
  if (!isTransmiting)
  {
    isTransmiting = true;
    SetTransmitInterruption(InterruptionStatusEnum::On);
  }
  Task::ExitCritical();
}

void ISerialCommunication::FlushReader() { readerCounter = 0; }

void ISerialCommunication::FlushReceive()
{
  // Taking the mutex keeps a reader from consuming half a flushed stream.
  rxMutex->Lock();

  // The counts go first: a byte arriving in between is then pushed into a
  // buffer that is about to be cleared, and Read() drops its count on its own.
  while (rxDataSemaphore->Take(0))
  {
  }

  IBufferedCommunication::FlushReceive();
  readerCounter = 0;

  rxMutex->Unlock();
}

void ISerialCommunication::NotifyRxFromISR()
{
  rxDataSemaphore->GiveFromISR();
}
