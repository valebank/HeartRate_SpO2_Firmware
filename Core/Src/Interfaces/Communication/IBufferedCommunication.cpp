#include "IBufferedCommunication.h"

IBufferedCommunication::IBufferedCommunication(uint32_t receiveBufferSize, uint32_t transmitBufferSize)
{
  this->receiveBufferSize = receiveBufferSize;
  this->transmitBufferSize = transmitBufferSize;
  receiveBuffer = new uint8_t[receiveBufferSize];
  transmitBuffer = new uint8_t[transmitBufferSize];
  receiveInIndex = receiveOutIndex = 0;
  transmitInIndex = transmitOutIndex = 0;
}

IBufferedCommunication::~IBufferedCommunication()
{
  delete[] receiveBuffer;
  delete[] transmitBuffer;
}

bool IBufferedCommunication::PushReceive(uint8_t datum)
{
  uint32_t next = (receiveInIndex + 1) % receiveBufferSize;

  // A full buffer keeps what it already holds: overwriting it would slide the
  // whole stream and leave the reader with bytes that never belonged together.
  if (next == receiveOutIndex)
    return false;

  receiveBuffer[receiveInIndex] = datum;
  receiveInIndex = next;
  return true;
}

bool IBufferedCommunication::PopReceive(uint8_t *datum)
{
  if (receiveInIndex != receiveOutIndex)
  {
    *datum = receiveBuffer[receiveOutIndex];
    receiveOutIndex++;
    receiveOutIndex %= receiveBufferSize;
    return true;
  }

  return false;
}

bool IBufferedCommunication::PushTransmit(uint8_t datum)
{
  uint32_t next = (transmitInIndex + 1) % transmitBufferSize;

  // Wrapping over the byte the interrupt has not sent yet would not only lose
  // it: landing exactly on the read index makes the buffer look empty, and the
  // whole message stays behind without anyone noticing.
  if (next == transmitOutIndex)
    return false;

  transmitBuffer[transmitInIndex] = datum;
  transmitInIndex = next;
  return true;
}

bool IBufferedCommunication::PopTransmit(uint8_t *datum)
{
  if (transmitInIndex != transmitOutIndex)
  {
    *datum = transmitBuffer[transmitOutIndex];
    transmitOutIndex++;
    transmitOutIndex %= transmitBufferSize;
    return true;
  }

  return false;
}

uint32_t IBufferedCommunication::GetReceiveBufferSize() const { return receiveBufferSize; }

uint32_t IBufferedCommunication::GetTransmitBufferSize() const { return transmitBufferSize; }

void IBufferedCommunication::FlushTransmit() { transmitInIndex = transmitOutIndex = 0; }

void IBufferedCommunication::FlushReceive() { receiveInIndex = receiveOutIndex = 0; }
