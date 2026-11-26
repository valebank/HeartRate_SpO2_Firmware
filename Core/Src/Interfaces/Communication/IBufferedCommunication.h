#ifndef IBUFFEREDCOMMUNICATION_H_
#define IBUFFEREDCOMMUNICATION_H_

#include <stdint.h>

/**
 * Interface to manage a buffered communication.
 */
class IBufferedCommunication
{
private:
  uint8_t *receiveBuffer;
  uint32_t receiveBufferSize;
  volatile uint32_t receiveInIndex;
  volatile uint32_t receiveOutIndex;
  uint8_t *transmitBuffer;
  uint32_t transmitBufferSize;
  volatile uint32_t transmitInIndex;
  volatile uint32_t transmitOutIndex;

protected:
  /** Stores a received byte. Returns false when the buffer is full, so the
   *  caller can drop it instead of overwriting one that was not read yet. */
  bool PushReceive(uint8_t datum);
  bool PopReceive(uint8_t *datum);

  /** Queues a byte to transmit. Returns false when the buffer is full. */
  bool PushTransmit(uint8_t datum);
  bool PopTransmit(uint8_t *datum);

  uint32_t GetReceiveBufferSize() const;
  uint32_t GetTransmitBufferSize() const;

public:
  IBufferedCommunication(uint32_t receiveBufferSize, uint32_t transmitBufferSize);
  virtual ~IBufferedCommunication();

  void FlushTransmit();

  /**
   * Discards every byte pending in the receive buffer.
   * Virtual so the drivers that keep state coupled to that buffer can reset
   * the whole receive side in a single place.
   */
  virtual void FlushReceive();
};

#endif /* IBUFFEREDCOMMUNICATION_H_ */
