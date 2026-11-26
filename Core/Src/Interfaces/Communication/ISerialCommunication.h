#ifndef ISERIALCOMMUNICATION_H_
#define ISERIALCOMMUNICATION_H_

#include "../FreeRTOS/IMutex.h"
#include "../FreeRTOS/ISemaphore.h"
#include "IBufferedCommunication.h"

/**
 * Interface to manage a serial communication module.
 *
 * Thread-safe: Send() and Read() are protected by mutexes. Read() blocks the
 * calling task until the requested number of bytes arrives (or a timeout
 * elapses), using a counting semaphore signalled from the ISR.
 */
class ISerialCommunication : public IBufferedCommunication
{
protected:
  enum class InterruptionStatusEnum
  {
    Off,
    On
  };

  uint32_t readerCounter;

  // Written by the interrupt and read by the tasks, so it is never cached.
  volatile bool isTransmiting;

  virtual void SetTransmitInterruption(InterruptionStatusEnum status) = 0;
  virtual void SetReceiveInterruption(InterruptionStatusEnum status) = 0;

  /**
   * Enables the TX interrupt if not already transmitting.
   * Protected by a critical section to avoid the race between the
   * isTransmiting flag and the ISR disabling the interrupt.
   */
  void TriggerTransmit();

  /**
   * Queues one byte to transmit, waiting for room when the buffer is full.
   *
   * The transmission is started before waiting, so the interrupt drains what
   * is already queued while the calling task waits: a message longer than the
   * buffer goes out in pieces instead of overrunning it.
   */
  bool PushOrWaitForRoom(uint8_t datum, uint32_t deadlineMs);

  /**
   * Signals the RX semaphore from ISR context after a byte is pushed.
   * Call this from Handle() only when PushReceive() stored the byte.
   */
  void NotifyRxFromISR();

public:
  /**
   * Longest a send is allowed to wait for the port before giving up.
   *
   * A port that stopped draining must not be able to stop the task writing to
   * it: a trace that cannot get out is worth far less than the work it would
   * otherwise freeze. The value is orders of magnitude above what any message
   * this system sends actually takes, so it only ever ends a wait that was
   * never going to finish.
   */
  static const uint32_t DefaultSendTimeoutMs = 1000;

  ISerialCommunication(uint32_t rxBufferSize, uint32_t txBufferSize);
  virtual ~ISerialCommunication();

  /**
   * Sends the given message through the serial port.
   * Thread-safe: serialised with a mutex.
   *
   * @param message The message to send.
   * @param timeoutMs Longest the whole message may take to be queued.
   *
   * @returns True when the whole message was queued. False when the port did
   *          not take it in time, in which case it was sent only in part.
   */
  bool Send(const char *message, uint32_t timeoutMs = DefaultSendTimeoutMs);

  /**
   * Sends the given data through the serial port, using the given size.
   * Thread-safe: serialised with a mutex.
   *
   * @param data The data to send.
   * @param size The size of the data to send.
   * @param timeoutMs Longest the whole message may take to be queued.
   *
   * @returns True when the whole message was queued. False when the port did
   *          not take it in time, in which case it was sent only in part.
   */
  bool Send(const void *data, uint32_t size, uint32_t timeoutMs = DefaultSendTimeoutMs);

  /**
   * Blocks the calling task until the requested number of bytes has been
   * received or the timeout elapses.
   *
   * @param buffer Buffer where the received data will be written.
   * @param size   Number of bytes to read.
   * @param timeoutMs Maximum time (ms) to wait for each byte.
   *                  Use ISemaphore::WaitForever (default) to block indefinitely.
   *
   * @returns True when all bytes were read; false on timeout.
   */
  bool Read(void *buffer, uint32_t size, uint32_t timeoutMs = ISemaphore::WaitForever);

  /**
   * Resets the internal read counter. Call before starting a new read
   * sequence if the previous one was abandoned mid-way.
   */
  void FlushReader();

  /**
   * Discards every byte pending in the receive buffer, together with the
   * pending counts of the semaphore that tracks them and the read counter.
   * Flushing only the buffer would leave the semaphore holding counts for
   * bytes that no longer exist, and the next Read() would consume those
   * counts and return uninitialised data.
   */
  void FlushReceive() override;

  /**
   * Handler to be used by the interruptions on data receiving.
   * DO NOT call this function manually.
   */
  virtual void Handle() = 0;

private:
  IMutex *txMutex;
  IMutex *rxMutex;
  ISemaphore *rxDataSemaphore;
};

#endif /* ISERIALCOMMUNICATION_H_ */
