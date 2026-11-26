#ifndef I2CSLAVE_H_
#define I2CSLAVE_H_

#include "../../Interfaces/Communication/ISlaveDeviceCommunication.h"
#include "I2cBase.h"

/**
 * Interface to easily access to the controller's I2C on slave mode.
 *
 * Frames are received entirely from the event and error interruptions; the
 * application task blocks on Read() until the master closes a frame.
 *
 * See I2cBase for the instance uniqueness rules.
 */
class I2cSlave : public ISlaveDeviceCommunication, public I2cBase
{
public:
  I2cSlave(I2cBase::SdaEnum sdaPin, I2cBase::SclEnum sclPin,
           I2cNumberEnum i2cNumber, uint8_t address, uint32_t frequencyKhz,
           uint32_t receiveBufferSize = 64, uint32_t transmitBufferSize = 64);
  virtual ~I2cSlave();

  void HandleEvent() override;
  void HandleError() override;

private:
  void WriteDataRegister(uint8_t data) override;
  uint8_t ReadDataRegister() override;
};

#endif /* I2CSLAVE_H_ */
