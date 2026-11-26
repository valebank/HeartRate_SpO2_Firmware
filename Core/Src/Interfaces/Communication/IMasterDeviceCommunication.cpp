#include "IMasterDeviceCommunication.h"
#include "../../FreeRTOS/Mutex.h"
#include "../../FreeRTOS/Semaphore.h"

IMasterDeviceCommunication::IMasterDeviceCommunication()
{
  direction = DirectionEnum::Transmit;
  deviceAddress = 0;
  transmitPointer = nullptr;
  receivePointer = nullptr;
  bytesRemaining = 0;
  bytesToReceive = 0;
  result = ResultEnum::Success;
  busMutex = new Mutex();
  transferDone = new BinarySemaphore();
}

IMasterDeviceCommunication::~IMasterDeviceCommunication()
{
  delete busMutex;
  delete transferDone;
}

IMasterDeviceCommunication::ResultEnum IMasterDeviceCommunication::Send(uint8_t deviceAddress, const char *message, uint32_t timeoutMs)
{
  uint32_t size = 0;
  while (message[size])
    size++;

  return Send(deviceAddress, message, size, timeoutMs);
}

IMasterDeviceCommunication::ResultEnum IMasterDeviceCommunication::Send(uint8_t deviceAddress, const void *data, uint32_t size, uint32_t timeoutMs)
{
  return RunTransfer(deviceAddress, DirectionEnum::Transmit, data, nullptr, size, timeoutMs);
}

IMasterDeviceCommunication::ResultEnum IMasterDeviceCommunication::Read(uint8_t deviceAddress, void *buffer, uint32_t size, uint32_t timeoutMs)
{
  return RunTransfer(deviceAddress, DirectionEnum::Receive, nullptr, buffer, size, timeoutMs);
}

IMasterDeviceCommunication::ResultEnum IMasterDeviceCommunication::WriteRegister(uint8_t deviceAddress, uint8_t registerAddress,
                                                                                 uint8_t value, uint32_t timeoutMs)
{
  // The buffer outlives the transfer, because Send() only returns once the
  // transfer finished or was aborted.
  const uint8_t data[2] = {registerAddress, value};

  return Send(deviceAddress, data, sizeof(data), timeoutMs);
}

IMasterDeviceCommunication::ResultEnum IMasterDeviceCommunication::ReadRegister(uint8_t deviceAddress, uint8_t registerAddress,
                                                                                void *buffer, uint32_t size, uint32_t timeoutMs)
{
  if (buffer == nullptr || size == 0)
    return ResultEnum::Success;

  // Same as above: the address byte is only needed while the transfer runs.
  const uint8_t addressByte = registerAddress;

  return RunTransfer(deviceAddress, DirectionEnum::Transmit, &addressByte, buffer, 1, timeoutMs, size);
}

IMasterDeviceCommunication::ResultEnum IMasterDeviceCommunication::RunTransfer(uint8_t deviceAddress, DirectionEnum direction,
                                                                               const void *transmitData, void *receiveData,
                                                                               uint32_t size, uint32_t timeoutMs,
                                                                               uint32_t receiveAfterWrite)
{
  if (size == 0)
    return ResultEnum::Success;

  // Serialise access to the bus: only one transfer may be in flight.
  if (!busMutex->Lock(timeoutMs))
    return ResultEnum::Timeout;

  this->direction = direction;
  this->deviceAddress = deviceAddress;
  this->transmitPointer = (const uint8_t *)transmitData;
  this->receivePointer = (uint8_t *)receiveData;
  this->bytesRemaining = size;
  this->bytesToReceive = receiveAfterWrite;
  this->result = ResultEnum::Timeout;

  // Drop any stale completion left behind by a previously aborted transfer.
  transferDone->Take(0);

  StartTransfer();

  ResultEnum transferResult;
  if (transferDone->Take(timeoutMs))
  {
    transferResult = result;
  }
  else
  {
    AbortTransfer();
    transferResult = ResultEnum::Timeout;
  }

  busMutex->Unlock();
  return transferResult;
}

bool IMasterDeviceCommunication::StartReceivePhaseFromISR()
{
  if (bytesToReceive == 0)
    return false;

  // The descriptor now describes the reception, which the driver starts with a
  // repeated start so the slave keeps the register pointer just written.
  direction = DirectionEnum::Receive;
  bytesRemaining = bytesToReceive;
  bytesToReceive = 0;
  return true;
}

void IMasterDeviceCommunication::CompleteTransferFromISR(ResultEnum result)
{
  this->result = result;
  transferDone->GiveFromISR();
}
