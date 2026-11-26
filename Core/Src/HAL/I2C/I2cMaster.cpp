#include "I2cMaster.h"
#include "I2cRegisters.h"

I2cMaster::I2cMaster(I2cBase::SdaEnum sdaPin, I2cBase::SclEnum sclPin,
                     I2cNumberEnum i2cNumber, uint32_t frequencyKhz)
    : IMasterDeviceCommunication(),
      I2cBase(sdaPin, sclPin, i2cNumber, frequencyKhz)
{
  restartPending = false;
  ApplyConfiguration();
}

void I2cMaster::StartTransfer()
{
  I2C_TypeDef *i2c = GetI2cPointer(i2cNumber);

  restartPending = false;

  // POS only applies to the two byte reception case and is set there.
  i2c->CR1 &= ~I2C_CR1_POS;
  i2c->CR1 |= I2C_CR1_PE | I2C_CR1_ACK;

  // From here on everything is driven by the event and error interruptions.
  i2c->CR2 |= I2C_CR2_ITEVTEN | I2C_CR2_ITBUFEN | I2C_CR2_ITERREN;
  i2c->CR1 |= I2C_CR1_START;
}

void I2cMaster::AbortTransfer()
{
  I2C_TypeDef *i2c = GetI2cPointer(i2cNumber);

  restartPending = false;
  i2c->CR1 |= I2C_CR1_STOP;
  ResetPeripheral();
}

void I2cMaster::FinishFromISR(ResultEnum result)
{
  I2C_TypeDef *i2c = GetI2cPointer(i2cNumber);
  i2c->CR2 &= ~(I2C_CR2_ITEVTEN | I2C_CR2_ITBUFEN | I2C_CR2_ITERREN);

  restartPending = false;
  CompleteTransferFromISR(result);
}

void I2cMaster::HandleEvent()
{
  I2C_TypeDef *i2c = GetI2cPointer(i2cNumber);
  uint32_t statusRegister = i2c->SR1;

  // Start condition generated: send the addressed device and the direction.
  // Writing the data register is what clears SB.
  if (statusRegister & I2C_SR1_SB)
  {
    uint8_t addressByte = (uint8_t)(deviceAddress << 1);
    if (direction == DirectionEnum::Receive)
      addressByte |= 0x01;

    restartPending = false;
    i2c->DR = addressByte;
    return;
  }

  // Address acknowledged by the slave. The peripheral stretches SCL until the
  // flag is cleared, which is also the moment the reception mode has to be
  // armed for the last bytes.
  if (statusRegister & I2C_SR1_ADDR)
  {
    if (direction == DirectionEnum::Transmit)
    {
      ClearAddressFlag(i2c);
      return;
    }

    // A register read reaches the reception with the buffer interrupt turned
    // off, as it was disabled to send the register address.
    i2c->CR2 |= I2C_CR2_ITBUFEN;

    if (bytesRemaining == 1)
    {
      // The only byte must be answered with a NACK followed by a stop.
      i2c->CR1 &= ~I2C_CR1_ACK;
      ClearAddressFlag(i2c);
      i2c->CR1 |= I2C_CR1_STOP;
    }
    else if (bytesRemaining == 2)
    {
      // POS moves the NACK to the byte that follows the one being received, so
      // the last of the two gets it. Both bytes are then taken on BTF.
      i2c->CR1 &= ~I2C_CR1_ACK;
      i2c->CR1 |= I2C_CR1_POS;
      ClearAddressFlag(i2c);
      i2c->CR2 &= ~I2C_CR2_ITBUFEN;
    }
    else
    {
      ClearAddressFlag(i2c);

      // The last three bytes are always taken on BTF, otherwise the stop could
      // be issued too late and an extra byte would be clocked in.
      if (bytesRemaining == 3)
        i2c->CR2 &= ~I2C_CR2_ITBUFEN;
    }

    return;
  }

  // The repeated start of a register read was requested but has not happened
  // yet, so the flags still belong to the write phase that just ended.
  if (restartPending)
    return;

  if (direction == DirectionEnum::Transmit)
    HandleTransmit(statusRegister);
  else
    HandleReceive(statusRegister);
}

void I2cMaster::HandleTransmit(uint32_t statusRegister)
{
  I2C_TypeDef *i2c = GetI2cPointer(i2cNumber);

  // BTF is checked first: when it is set together with TXE the shift register
  // is empty too, which is the only safe moment to issue the stop condition.
  if (statusRegister & I2C_SR1_BTF)
  {
    if (bytesRemaining == 0)
    {
      // A register read turns around here: everything written was acknowledged,
      // so the reception starts with a repeated start and the bus is never
      // released, which keeps the register pointer of the slave.
      if (StartReceivePhaseFromISR())
      {
        restartPending = true;
        i2c->CR1 |= I2C_CR1_ACK;
        i2c->CR1 |= I2C_CR1_START;
        return;
      }

      i2c->CR1 |= I2C_CR1_STOP;
      FinishFromISR(ResultEnum::Success);
    }
    else
    {
      i2c->DR = *transmitPointer;
      transmitPointer++;
      bytesRemaining--;
    }

    return;
  }

  if (statusRegister & I2C_SR1_TXE)
  {
    if (bytesRemaining == 0)
      return;

    i2c->DR = *transmitPointer;
    transmitPointer++;
    bytesRemaining--;

    // Nothing left to feed: wait for BTF to close the transfer.
    if (bytesRemaining == 0)
      i2c->CR2 &= ~I2C_CR2_ITBUFEN;
  }
}

void I2cMaster::HandleReceive(uint32_t statusRegister)
{
  I2C_TypeDef *i2c = GetI2cPointer(i2cNumber);

  if (statusRegister & I2C_SR1_BTF)
  {
    if (bytesRemaining == 3)
    {
      // Data register and shift register hold bytes N-2 and N-1. Stop
      // acknowledging now so the last byte is answered with a NACK.
      i2c->CR1 &= ~I2C_CR1_ACK;
      *receivePointer = (uint8_t)i2c->DR;
      receivePointer++;
      bytesRemaining--;
    }
    else if (bytesRemaining == 2)
    {
      // The stop is requested before reading, so no further byte is clocked in.
      i2c->CR1 |= I2C_CR1_STOP;
      *receivePointer = (uint8_t)i2c->DR;
      receivePointer++;
      *receivePointer = (uint8_t)i2c->DR;
      receivePointer++;
      bytesRemaining = 0;
      FinishFromISR(ResultEnum::Success);
    }

    return;
  }

  if (statusRegister & I2C_SR1_RXNE)
  {
    *receivePointer = (uint8_t)i2c->DR;
    receivePointer++;
    bytesRemaining--;

    if (bytesRemaining == 0)
    {
      // Single byte transfer: the stop was already requested on ADDR.
      FinishFromISR(ResultEnum::Success);
    }
    else if (bytesRemaining == 3)
    {
      i2c->CR2 &= ~I2C_CR2_ITBUFEN;
    }
  }
}

void I2cMaster::HandleError()
{
  I2C_TypeDef *i2c = GetI2cPointer(i2cNumber);
  uint32_t statusRegister = i2c->SR1;

  if (statusRegister & I2C_SR1_AF)
  {
    // No device answered, or the slave ended the transfer early.
    i2c->SR1 &= ~I2C_SR1_AF;
    i2c->CR1 |= I2C_CR1_STOP;
    FinishFromISR(ResultEnum::NackReceived);
    return;
  }

  if (statusRegister & (I2C_SR1_BERR | I2C_SR1_ARLO | I2C_SR1_OVR))
  {
    i2c->SR1 &= ~(I2C_SR1_BERR | I2C_SR1_ARLO | I2C_SR1_OVR);
    i2c->CR1 |= I2C_CR1_STOP;
    FinishFromISR(ResultEnum::BusError);
  }
}
