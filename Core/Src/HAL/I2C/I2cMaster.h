#ifndef I2CMASTER_H_
#define I2CMASTER_H_

#include "../../Interfaces/Communication/IMasterDeviceCommunication.h"
#include "I2cBase.h"

/**
 * Interface to easily access to the controller's I2C on master mode.
 *
 * The whole transfer runs from the event and error interruptions: the calling
 * task only starts it and blocks until the ISR reports the outcome, so no
 * status flag is ever polled from task context.
 *
 * Register reads are run as a single transfer: the register address is sent
 * and the reception is started with a repeated start, without releasing the
 * bus in between.
 *
 * See I2cBase for the instance uniqueness rules.
 */
class I2cMaster : public IMasterDeviceCommunication, public I2cBase
{
public:
  I2cMaster(I2cBase::SdaEnum sdaPin, I2cBase::SclEnum sclPin,
            I2cNumberEnum i2cNumber, uint32_t frequencyKhz);

  void HandleEvent() override;
  void HandleError() override;

private:
  /* Set between the request of a repeated start and the start condition it
     generates. Until then the flags of the write phase are still raised, and
     they must not be taken as events of the reception about to begin. */
  volatile bool restartPending;

  void StartTransfer() override;
  void AbortTransfer() override;

  void HandleTransmit(uint32_t statusRegister);
  void HandleReceive(uint32_t statusRegister);
  void FinishFromISR(ResultEnum result);
};

#endif /* I2CMASTER_H_ */
