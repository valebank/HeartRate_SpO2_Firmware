#ifndef IMASTERDEVICECOMMUNICATION_H_
#define IMASTERDEVICECOMMUNICATION_H_

#include <stdint.h>

class IMutex;
class ISemaphore;

/**
 * Interface to manage a bus communication module in master mode.
 *
 * Thread-safe and fully event driven: the calling task describes the transfer,
 * starts it and blocks on a semaphore until the driver's ISR reports the
 * outcome. No polling loop ever runs in task context, so the CPU stays
 * available to the rest of the system while the bus is busy.
 *
 * Concrete drivers only have to implement StartTransfer()/AbortTransfer() and
 * call CompleteTransferFromISR() once the transfer ends. A driver that
 * supports register based devices also turns the write phase of a register
 * read into its read phase through StartReceivePhaseFromISR().
 */
class IMasterDeviceCommunication
{
public:
  enum class ResultEnum
  {
    Success,
    Timeout,
    NackReceived,
    BusError
  };

  /** Default time a transfer is allowed to take before being aborted. */
  static constexpr uint32_t DefaultTimeoutMs = 100;

  virtual ~IMasterDeviceCommunication();

  /**
   * Sends the given null terminated message to the slave and waits for the
   * transfer to finish.
   *
   * @param deviceAddress The 7 bit address of the device to send the data to.
   * @param message The message to send.
   * @param timeoutMs Maximum time to wait for the whole transfer.
   *
   * @returns The result of the transfer.
   */
  ResultEnum Send(uint8_t deviceAddress, const char *message, uint32_t timeoutMs = DefaultTimeoutMs);

  /**
   * Sends the given data to the slave, using the given size, and waits for the
   * transfer to finish.
   *
   * @param deviceAddress The 7 bit address of the device to send the data to.
   * @param data The data to send.
   * @param size The size of the data to send.
   * @param timeoutMs Maximum time to wait for the whole transfer.
   *
   * @returns The result of the transfer.
   */
  ResultEnum Send(uint8_t deviceAddress, const void *data, uint32_t size, uint32_t timeoutMs = DefaultTimeoutMs);

  /**
   * Reads the requested amount of bytes from the slave, blocking the calling
   * task until the transfer finishes.
   *
   * @param deviceAddress The 7 bit address of the device to read the data from.
   * @param buffer Buffer where the read data will be written. Must have at least the requested size.
   * @param size The amount of bytes to read.
   * @param timeoutMs Maximum time to wait for the whole transfer.
   *
   * @returns The result of the transfer.
   */
  ResultEnum Read(uint8_t deviceAddress, void *buffer, uint32_t size, uint32_t timeoutMs = DefaultTimeoutMs);

  /**
   * Writes a single register of the slave and waits for the transfer to
   * finish. The register address is sent first, followed by the value, which
   * is what register based devices expect.
   *
   * @param deviceAddress The 7 bit address of the device to write to.
   * @param registerAddress The address of the register to write.
   * @param value The value to write in the register.
   * @param timeoutMs Maximum time to wait for the whole transfer.
   *
   * @returns The result of the transfer.
   */
  ResultEnum WriteRegister(uint8_t deviceAddress, uint8_t registerAddress, uint8_t value,
                           uint32_t timeoutMs = DefaultTimeoutMs);

  /**
   * Reads consecutive registers of the slave, blocking the calling task until
   * the transfer finishes.
   *
   * The register address is written first and the reception is started with a
   * repeated start condition, so the bus is never released and the slave keeps
   * its internal register pointer. That is the sequence most register based
   * devices (sensors, memories, expanders) require.
   *
   * The whole sequence is a single transfer, so no other task can take the bus
   * between the address and the data.
   *
   * @param deviceAddress The 7 bit address of the device to read the data from.
   * @param registerAddress The address of the register to start reading from.
   * @param buffer Buffer where the read data will be written. Must have at least the requested size.
   * @param size The amount of bytes to read.
   * @param timeoutMs Maximum time to wait for the whole transfer.
   *
   * @returns The result of the transfer.
   */
  ResultEnum ReadRegister(uint8_t deviceAddress, uint8_t registerAddress, void *buffer, uint32_t size,
                          uint32_t timeoutMs = DefaultTimeoutMs);

protected:
  enum class DirectionEnum
  {
    Transmit,
    Receive
  };

  IMasterDeviceCommunication();

  /* Transfer descriptor. Owned by the task holding the bus mutex and consumed
     by the driver's ISR, hence the volatile qualifiers. */
  DirectionEnum direction;
  uint8_t deviceAddress;
  const uint8_t *volatile transmitPointer;
  uint8_t *volatile receivePointer;
  volatile uint32_t bytesRemaining;

  /* Bytes still to be read once the transmitted ones are sent, which is what
     turns a transfer into a register read. Zero on a plain transfer. */
  volatile uint32_t bytesToReceive;

  /**
   * Starts the hardware transfer described by the transfer descriptor.
   * Called from task context with the bus mutex held.
   */
  virtual void StartTransfer() = 0;

  /**
   * Aborts a transfer that did not complete in time and leaves the bus in a
   * usable state. Called from task context with the bus mutex held.
   */
  virtual void AbortTransfer() = 0;

  /**
   * Turns the write phase of a register read into its read phase.
   * Meant to be called by the driver's ISR once the register address is
   * completely sent, to learn whether the transfer is over.
   *
   * @returns True when a read phase follows, and the descriptor now describes
   *          it, so the driver must issue a repeated start instead of a stop.
   *          False when there is nothing left to read.
   */
  bool StartReceivePhaseFromISR();

  /**
   * Reports the outcome of the current transfer and unblocks the waiting task.
   * DO NOT call this method from task context.
   */
  void CompleteTransferFromISR(ResultEnum result);

private:
  IMutex *busMutex;
  ISemaphore *transferDone;
  volatile ResultEnum result;

  /**
   * Runs a single transfer, from taking the bus to reporting its outcome.
   *
   * @param receiveAfterWrite Bytes to read with a repeated start once the
   *        transmitted ones are sent. Zero for a plain transfer.
   */
  ResultEnum RunTransfer(uint8_t deviceAddress, DirectionEnum direction,
                         const void *transmitData, void *receiveData,
                         uint32_t size, uint32_t timeoutMs,
                         uint32_t receiveAfterWrite = 0);
};

#endif /* IMASTERDEVICECOMMUNICATION_H_ */
