#ifndef ISLAVEDEVICECOMMUNICATION_H_
#define ISLAVEDEVICECOMMUNICATION_H_

#include "IBufferedCommunication.h"
#include <stdint.h>

class IMutex;
class ISemaphore;

/**
 * Interface to manage a bus communication module in slave mode.
 *
 * Thread-safe and fully event driven: the bus ISR fills the receive buffer and
 * signals a semaphore when the master closes the frame, so Read() blocks the
 * calling task instead of polling for new data.
 */
class ISlaveDeviceCommunication : public IBufferedCommunication
{
public:
  static constexpr uint32_t WaitForever = 0xFFFFFFFFU;

  virtual ~ISlaveDeviceCommunication();

  /**
   * Queues the given null terminated message so the master can read it.
   *
   * @param message The message to send.
   *
   * @returns True if the message was queued. False if it does not fit in the transmit buffer.
   */
  bool Send(const char *message);

  /**
   * Queues the given data, using the given size, so the master can read it.
   *
   * @param data The data to send.
   * @param size The size of the data to send.
   *
   * @returns True if the data was queued. False if it does not fit in the transmit buffer.
   */
  bool Send(const void *data, uint32_t size);

  /**
   * Blocks the calling task until the master finishes writing a frame, then
   * copies the received bytes into the given buffer.
   *
   * @param buffer Buffer where the received data will be written.
   * @param size Maximum amount of bytes to copy.
   * @param timeoutMs Maximum time to wait for a frame.
   *
   * @returns The amount of bytes copied. Zero on timeout.
   */
  uint32_t Read(void *buffer, uint32_t size, uint32_t timeoutMs = WaitForever);

  /**
   * Gets if a complete frame is already waiting to be read.
   *
   * @returns True if there is data pending. False otherwise.
   */
  bool HasReceivedData() const;

  /**
   * Gets the address this slave answers to.
   */
  uint8_t GetAddress() const;

protected:
  ISlaveDeviceCommunication(uint8_t address, uint32_t receiveBufferSize, uint32_t transmitBufferSize);

  /** Writes a single byte into the peripheral's data register. */
  virtual void WriteDataRegister(uint8_t data) = 0;

  /** Reads a single byte from the peripheral's data register. */
  virtual uint8_t ReadDataRegister() = 0;

  /** Handles a byte requested by the master. Call from ISR context only. */
  void HandleWriteFromISR();

  /** Handles a byte sent by the master. Call from ISR context only. */
  void HandleReadFromISR();

  /** Handles the end of a frame (stop or error). Call from ISR context only. */
  void HandleStopFromISR();

private:
  uint8_t address;
  IMutex *readMutex;
  IMutex *writeMutex;
  ISemaphore *frameReceived;
  volatile uint32_t receivedBytes;
  volatile bool frameComplete;
};

#endif /* ISLAVEDEVICECOMMUNICATION_H_ */
