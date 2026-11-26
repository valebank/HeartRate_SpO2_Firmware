#include "I2cSlave.h"
#include "I2cRegisters.h"

I2cSlave::I2cSlave(I2cBase::SdaEnum sdaPin, I2cBase::SclEnum sclPin,
                   I2cNumberEnum i2cNumber, uint8_t address, uint32_t frequencyKhz,
                   uint32_t receiveBufferSize, uint32_t transmitBufferSize)
    : ISlaveDeviceCommunication(address, receiveBufferSize, transmitBufferSize),
      I2cBase(sdaPin, sclPin, i2cNumber, frequencyKhz)
{
  // Bit 14 of OAR1 must be kept set by software; the addressing mode bit is
  // left clear to answer 7 bit addresses.
  ownAddressRegister = (uint16_t)((address << 1) | (1U << 14));

  ApplyConfiguration();

  // A slave has to listen permanently, so its interruptions stay enabled.
  I2C_TypeDef *i2c = GetI2cPointer(i2cNumber);
  i2c->CR2 |= I2C_CR2_ITEVTEN | I2C_CR2_ITBUFEN | I2C_CR2_ITERREN;
}

I2cSlave::~I2cSlave()
{
  I2C_TypeDef *i2c = GetI2cPointer(i2cNumber);
  i2c->CR1 &= ~I2C_CR1_PE;
  i2c->OAR1 = 0;
  ownAddressRegister = 0;
}

void I2cSlave::WriteDataRegister(uint8_t data)
{
  GetI2cPointer(i2cNumber)->DR = data;
}

uint8_t I2cSlave::ReadDataRegister()
{
  return (uint8_t)GetI2cPointer(i2cNumber)->DR;
}

void I2cSlave::HandleEvent()
{
  I2C_TypeDef *i2c = GetI2cPointer(i2cNumber);
  uint32_t statusRegister = i2c->SR1;

  // The master addressed this slave. Clearing the flag releases SCL and tells
  // the peripheral which direction the frame takes.
  if (statusRegister & I2C_SR1_ADDR)
  {
    ClearAddressFlag(i2c);
    return;
  }

  // The master released the bus: the received frame is complete.
  if (statusRegister & I2C_SR1_STOPF)
  {
    // STOPF is cleared by reading SR1 (already done) and writing CR1.
    i2c->CR1 |= I2C_CR1_PE;
    HandleStopFromISR();
    return;
  }

  if (statusRegister & I2C_SR1_TXE)
  {
    HandleWriteFromISR();
    return;
  }

  if (statusRegister & I2C_SR1_RXNE)
    HandleReadFromISR();
}

void I2cSlave::HandleError()
{
  I2C_TypeDef *i2c = GetI2cPointer(i2cNumber);
  uint32_t statusRegister = i2c->SR1;

  // A NACK on the last byte read by the master is the normal end of a read
  // frame, so it is treated as a regular stop.
  if (statusRegister & I2C_SR1_AF)
  {
    i2c->SR1 &= ~I2C_SR1_AF;
    HandleStopFromISR();
    return;
  }

  if (statusRegister & (I2C_SR1_BERR | I2C_SR1_ARLO | I2C_SR1_OVR))
  {
    i2c->SR1 &= ~(I2C_SR1_BERR | I2C_SR1_ARLO | I2C_SR1_OVR);
    HandleStopFromISR();
  }

  // Keep acknowledging so the next frame is answered.
  i2c->CR1 |= I2C_CR1_ACK;
}
