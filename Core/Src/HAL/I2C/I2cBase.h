#ifndef I2CBASE_H_
#define I2CBASE_H_

#include <stdint.h>

/**
 * Interface to group the controller's I2C modules.
 * Do not use this class directly. Use I2cMaster or I2cSlave instead.
 *
 * This class automatically enables the corresponding I2C clock, pins and
 * interrupts upon creation, and disables them upon destruction. Both the event
 * and the error interrupts are registered at the highest priority FreeRTOS
 * allows ISR API calls from, so the handlers may unblock tasks safely.
 *
 * Note: Be careful when creating I2C objects. There must not be more than one instance per I2cNumberEnum, even if one is master and the other is slave.
 * Creating a new instance with the same I2C number as other (master or slave) without deleting the previous one will overwrite it,
 * potentially causing a memory leak. Ensuring I2C instance uniqueness is the programmer's responsibility.
 */
class I2cBase
{
public:
  enum class I2cNumberEnum
  {
    I2c1,
    I2c2,
    I2c3
  };

  enum class SclEnum
  {
    I2c1PinB6,
    I2c1PinB8,
    FmpI2c1PinC6,
    FmpI2c1PinD12,
    FmpI2c1PinD14,
    FmpI2c1PinF14,
    I2c2PinB10,
    I2c2PinF1,
    I2c3PinA8
  };

  enum class SdaEnum
  {
    I2c1PinB7,
    I2c1PinB9,
    I2c2PinB3,
    FmpI2c1PinC7,
    FmpI2c1PinD13,
    FmpI2c1PinD15,
    FmpI2c1PinF15,
    I2c2PinB11,
    I2c2PinC12,
    I2c2PinF0,
    I2c3PinB4,
    I2c3PinC9
  };

  virtual ~I2cBase();

  /**
   * Handler to be called by the event interruption.
   * DO NOT call this method manually.
   */
  virtual void HandleEvent() = 0;

  /**
   * Handler to be called by the error interruption.
   * DO NOT call this method manually.
   */
  virtual void HandleError() = 0;

protected:
  I2cBase(SdaEnum sdaPin, SclEnum sclPin, I2cNumberEnum i2cNumber, uint32_t frequencyKhz);

  I2cNumberEnum i2cNumber;
  uint32_t frequencyKhz;
  uint16_t ownAddressRegister; /* OAR1 value, only meaningful in slave mode */

  /**
   * Programs the bus timing and re-enables the peripheral.
   * Also used to recover the bus after an aborted transfer, because a software
   * reset clears every configuration register.
   */
  void ApplyConfiguration();

  /**
   * Resets the peripheral to release a bus left busy by an interrupted transfer.
   */
  void ResetPeripheral();

private:
  SclEnum sclPin;
  SdaEnum sdaPin;

  void SetInterruptions(bool enabled);
};

#if defined(__cplusplus)
extern "C"
{
  void I2C1_EV_IRQHandler();
  void I2C2_EV_IRQHandler();
  void I2C3_EV_IRQHandler();
  void I2C1_ER_IRQHandler();
  void I2C2_ER_IRQHandler();
  void I2C3_ER_IRQHandler();
}
#endif

#endif /* I2CBASE_H_ */
