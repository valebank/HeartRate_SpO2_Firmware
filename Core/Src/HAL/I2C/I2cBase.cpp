#include "../SystemConfiguration/ClockControl.h"
#include "../SystemConfiguration/Interruptions.h"
#include "FreeRTOSConfig.h"
#include "I2cRegisters.h"

I2cBase *availableI2Cs[3];

I2C_TypeDef *GetI2cPointer(I2cBase::I2cNumberEnum i2cNumber)
{
  switch (i2cNumber)
  {
  case I2cBase::I2cNumberEnum::I2c1:
    return I2C1;
  case I2cBase::I2cNumberEnum::I2c2:
    return I2C2;
  case I2cBase::I2cNumberEnum::I2c3:
    return I2C3;
  default:
    return nullptr; // Invalid I2C number.
  }
}

GPIO_TypeDef *GetGpioPointer(I2cBase::SclEnum sclPin)
{
  switch (sclPin)
  {
  case I2cBase::SclEnum::I2c1PinB6:
    return GPIOB;
  case I2cBase::SclEnum::I2c1PinB8:
    return GPIOB;
  case I2cBase::SclEnum::FmpI2c1PinC6:
    return GPIOC;
  case I2cBase::SclEnum::FmpI2c1PinD12:
    return GPIOD;
  case I2cBase::SclEnum::FmpI2c1PinD14:
    return GPIOD;
  case I2cBase::SclEnum::FmpI2c1PinF14:
    return GPIOF;
  case I2cBase::SclEnum::I2c2PinB10:
    return GPIOB;
  case I2cBase::SclEnum::I2c2PinF1:
    return GPIOF;
  case I2cBase::SclEnum::I2c3PinA8:
    return GPIOA;
  default:
    return nullptr; // Invalid I2C pin.
  }
}

GPIO_TypeDef *GetGpioPointer(I2cBase::SdaEnum sdaPin)
{
  switch (sdaPin)
  {
  case I2cBase::SdaEnum::I2c1PinB7:
    return GPIOB;
  case I2cBase::SdaEnum::I2c1PinB9:
    return GPIOB;
  case I2cBase::SdaEnum::I2c2PinB3:
    return GPIOB;
  case I2cBase::SdaEnum::FmpI2c1PinC7:
    return GPIOC;
  case I2cBase::SdaEnum::FmpI2c1PinD13:
    return GPIOD;
  case I2cBase::SdaEnum::FmpI2c1PinD15:
    return GPIOD;
  case I2cBase::SdaEnum::FmpI2c1PinF15:
    return GPIOF;
  case I2cBase::SdaEnum::I2c2PinB11:
    return GPIOB;
  case I2cBase::SdaEnum::I2c2PinC12:
    return GPIOC;
  case I2cBase::SdaEnum::I2c2PinF0:
    return GPIOF;
  case I2cBase::SdaEnum::I2c3PinB4:
    return GPIOB;
  case I2cBase::SdaEnum::I2c3PinC9:
    return GPIOC;
  default:
    return nullptr; // Invalid I2C pin.
  }
}

uint32_t GetGpioPin(I2cBase::SclEnum sclPin)
{
  switch (sclPin)
  {
  case I2cBase::SclEnum::I2c1PinB6:
    return 1 << 6;
  case I2cBase::SclEnum::I2c1PinB8:
    return 1 << 8;
  case I2cBase::SclEnum::FmpI2c1PinC6:
    return 1 << 6;
  case I2cBase::SclEnum::FmpI2c1PinD12:
    return 1 << 12;
  case I2cBase::SclEnum::FmpI2c1PinD14:
    return 1 << 14;
  case I2cBase::SclEnum::FmpI2c1PinF14:
    return 1 << 14;
  case I2cBase::SclEnum::I2c2PinB10:
    return 1 << 10;
  case I2cBase::SclEnum::I2c2PinF1:
    return 1 << 1;
  case I2cBase::SclEnum::I2c3PinA8:
    return 1 << 8;
  }

  return 0;
}

uint32_t GetGpioPin(I2cBase::SdaEnum sdaPin)
{
  switch (sdaPin)
  {
  case I2cBase::SdaEnum::I2c1PinB7:
    return 1 << 7;
  case I2cBase::SdaEnum::I2c1PinB9:
    return 1 << 9;
  case I2cBase::SdaEnum::I2c2PinB3:
    return 1 << 3;
  case I2cBase::SdaEnum::FmpI2c1PinC7:
    return 1 << 7;
  case I2cBase::SdaEnum::FmpI2c1PinD13:
    return 1 << 13;
  case I2cBase::SdaEnum::FmpI2c1PinD15:
    return 1 << 15;
  case I2cBase::SdaEnum::FmpI2c1PinF15:
    return 1 << 15;
  case I2cBase::SdaEnum::I2c2PinB11:
    return 1 << 11;
  case I2cBase::SdaEnum::I2c2PinC12:
    return 1 << 12;
  case I2cBase::SdaEnum::I2c2PinF0:
    return 1 << 0;
  case I2cBase::SdaEnum::I2c3PinB4:
    return 1 << 4;
  case I2cBase::SdaEnum::I2c3PinC9:
    return 1 << 9;
  }

  return 0;
}

uint32_t GetAlternateFunction(I2cBase::I2cNumberEnum i2cNumber)
{
  switch (i2cNumber)
  {
  case I2cBase::I2cNumberEnum::I2c1:
    return GPIO_AF4_I2C1;
  case I2cBase::I2cNumberEnum::I2c2:
    return GPIO_AF4_I2C2;
  case I2cBase::I2cNumberEnum::I2c3:
    return GPIO_AF4_I2C3;
  default:
    return 0; // Invalid I2C number.
  }
}

I2cBase::I2cBase(SdaEnum sdaPin, SclEnum sclPin, I2cNumberEnum i2cNumber, uint32_t frequencyKhz)
{
  this->i2cNumber = i2cNumber;
  this->sclPin = sclPin;
  this->sdaPin = sdaPin;
  this->frequencyKhz = frequencyKhz;
  this->ownAddressRegister = 0;

  // Initialize GPIOs for I2C. The bus is open drain, so the internal pull-ups
  // are enabled to keep the lines usable on boards without external ones.
  GPIO_InitTypeDef gpioInitializationStruct = {0};
  gpioInitializationStruct.Mode = GPIO_MODE_AF_OD;
  gpioInitializationStruct.Pull = GPIO_PULLUP;
  gpioInitializationStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  gpioInitializationStruct.Alternate = GetAlternateFunction(i2cNumber);

  gpioInitializationStruct.Pin = GetGpioPin(sdaPin);
  HAL_GPIO_Init(GetGpioPointer(sdaPin), &gpioInitializationStruct);

  gpioInitializationStruct.Pin = GetGpioPin(sclPin);
  HAL_GPIO_Init(GetGpioPointer(sclPin), &gpioInitializationStruct);

  // Initialize clocks and register the interrupt priorities. They must stay at
  // or below the maximum syscall priority, otherwise the handlers could not
  // unblock tasks through the FreeRTOS ISR API.
  switch (i2cNumber)
  {
  case I2cNumberEnum::I2c1:
    availableI2Cs[0] = this;
    ClockControl::SetI2c1Clock(ClockControl::StatusEnum::On);
    HAL_NVIC_SetPriority(I2C1_EV_IRQn, configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY, 0);
    HAL_NVIC_SetPriority(I2C1_ER_IRQn, configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY, 0);
    break;

  case I2cNumberEnum::I2c2:
    availableI2Cs[1] = this;
    ClockControl::SetI2c2Clock(ClockControl::StatusEnum::On);
    HAL_NVIC_SetPriority(I2C2_EV_IRQn, configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY, 0);
    HAL_NVIC_SetPriority(I2C2_ER_IRQn, configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY, 0);
    break;

  case I2cNumberEnum::I2c3:
    availableI2Cs[2] = this;
    ClockControl::SetI2c3Clock(ClockControl::StatusEnum::On);
    HAL_NVIC_SetPriority(I2C3_EV_IRQn, configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY, 0);
    HAL_NVIC_SetPriority(I2C3_ER_IRQn, configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY, 0);
    break;
  }

  SetInterruptions(true);
}

I2cBase::~I2cBase()
{
  I2C_TypeDef *i2c = GetI2cPointer(i2cNumber);
  i2c->CR2 &= ~(I2C_CR2_ITEVTEN | I2C_CR2_ITBUFEN | I2C_CR2_ITERREN);
  i2c->CR1 &= ~I2C_CR1_PE;

  SetInterruptions(false);

  HAL_GPIO_DeInit(GetGpioPointer(sdaPin), GetGpioPin(sdaPin));
  HAL_GPIO_DeInit(GetGpioPointer(sclPin), GetGpioPin(sclPin));

  switch (i2cNumber)
  {
  case I2cNumberEnum::I2c1:
    availableI2Cs[0] = nullptr;
    ClockControl::SetI2c1Clock(ClockControl::StatusEnum::Off);
    break;

  case I2cNumberEnum::I2c2:
    availableI2Cs[1] = nullptr;
    ClockControl::SetI2c2Clock(ClockControl::StatusEnum::Off);
    break;

  case I2cNumberEnum::I2c3:
    availableI2Cs[2] = nullptr;
    ClockControl::SetI2c3Clock(ClockControl::StatusEnum::Off);
    break;
  }
}

void I2cBase::SetInterruptions(bool enabled)
{
  Interruptions::StatusEnum status = enabled ? Interruptions::StatusEnum::On : Interruptions::StatusEnum::Off;

  switch (i2cNumber)
  {
  case I2cNumberEnum::I2c1:
    Interruptions::SetI2c1EventInterruption(status);
    Interruptions::SetI2c1ErrorInterruption(status);
    break;

  case I2cNumberEnum::I2c2:
    Interruptions::SetI2c2EventInterruption(status);
    Interruptions::SetI2c2ErrorInterruption(status);
    break;

  case I2cNumberEnum::I2c3:
    Interruptions::SetI2c3EventInterruption(status);
    Interruptions::SetI2c3ErrorInterruption(status);
    break;
  }
}

void I2cBase::ApplyConfiguration()
{
  I2C_TypeDef *i2c = GetI2cPointer(i2cNumber);

  uint32_t pclk1Hz = HAL_RCC_GetPCLK1Freq();
  uint32_t pclk1MHz = pclk1Hz / 1000000U;

  // The timing registers can only be written while the peripheral is disabled.
  i2c->CR1 &= ~I2C_CR1_PE;

  // FREQ must carry the APB1 clock frequency in MHz so the peripheral can
  // derive the bus timings.
  i2c->CR2 = (i2c->CR2 & ~I2C_CR2_FREQ) | pclk1MHz;

  if (frequencyKhz <= 100)
  {
    // Standard mode: CCR = PCLK1 / (2 * frequency), TRISE = PCLK1(MHz) + 1.
    uint32_t ccr = pclk1Hz / (2000U * frequencyKhz);
    if (ccr < 4)
      ccr = 4;
    i2c->CCR = (uint16_t)ccr;
    i2c->TRISE = (uint16_t)(pclk1MHz + 1);
  }
  else
  {
    // Fast mode with a 2:1 duty cycle: CCR = PCLK1 / (3 * frequency).
    uint32_t ccr = pclk1Hz / (3000U * frequencyKhz);
    if (ccr < 1)
      ccr = 1;
    i2c->CCR = (uint16_t)(I2C_CCR_FS | ccr);
    i2c->TRISE = (uint16_t)(((pclk1MHz * 300U) / 1000U) + 1U);
  }

  i2c->OAR1 = ownAddressRegister;

  i2c->CR1 |= I2C_CR1_PE | I2C_CR1_ACK;
}

void I2cBase::ResetPeripheral()
{
  I2C_TypeDef *i2c = GetI2cPointer(i2cNumber);

  i2c->CR2 &= ~(I2C_CR2_ITEVTEN | I2C_CR2_ITBUFEN | I2C_CR2_ITERREN);

  // A software reset is the only reliable way to release a bus left busy by a
  // transfer that never completed. It clears every configuration register, so
  // the peripheral has to be programmed again afterwards.
  i2c->CR1 |= I2C_CR1_SWRST;
  i2c->CR1 &= ~I2C_CR1_SWRST;

  ApplyConfiguration();
}

void I2C1_EV_IRQHandler()
{
  if (availableI2Cs[0] != nullptr)
    availableI2Cs[0]->HandleEvent();
}

void I2C2_EV_IRQHandler()
{
  if (availableI2Cs[1] != nullptr)
    availableI2Cs[1]->HandleEvent();
}

void I2C3_EV_IRQHandler()
{
  if (availableI2Cs[2] != nullptr)
    availableI2Cs[2]->HandleEvent();
}

void I2C1_ER_IRQHandler()
{
  if (availableI2Cs[0] != nullptr)
    availableI2Cs[0]->HandleError();
}

void I2C2_ER_IRQHandler()
{
  if (availableI2Cs[1] != nullptr)
    availableI2Cs[1]->HandleError();
}

void I2C3_ER_IRQHandler()
{
  if (availableI2Cs[2] != nullptr)
    availableI2Cs[2]->HandleError();
}
