#include "../SystemConfiguration/Interruptions.h"
#include "stm32f4xx_hal.h"

int Interruptions::GetExtiIrqn(uint8_t pin)
{
  switch (pin)
  {
  case 0:
    return EXTI0_IRQn;
  case 1:
    return EXTI1_IRQn;
  case 2:
    return EXTI2_IRQn;
  case 3:
    return EXTI3_IRQn;
  case 4:
    return EXTI4_IRQn;
  default:
    return (pin <= 9) ? (int)EXTI9_5_IRQn : (int)EXTI15_10_IRQn;
  }
}

void Interruptions::SetExtiInterruption(uint8_t pin, StatusEnum status)
{
  IRQn_Type irqn = (IRQn_Type)GetExtiIrqn(pin);
  if (status == StatusEnum::On)
    HAL_NVIC_EnableIRQ(irqn);
  else
    HAL_NVIC_DisableIRQ(irqn);
}

void Interruptions::SetUsart1Interruption(StatusEnum status)
{
  if (status == StatusEnum::On)
    HAL_NVIC_EnableIRQ(USART1_IRQn);
  else
    HAL_NVIC_DisableIRQ(USART1_IRQn);
}

void Interruptions::SetUsart2Interruption(StatusEnum status)
{
  if (status == StatusEnum::On)
    HAL_NVIC_EnableIRQ(USART2_IRQn);
  else
    HAL_NVIC_DisableIRQ(USART2_IRQn);
}

void Interruptions::SetUsart3Interruption(StatusEnum status)
{
  if (status == StatusEnum::On)
    HAL_NVIC_EnableIRQ(USART3_IRQn);
  else
    HAL_NVIC_DisableIRQ(USART3_IRQn);
}

void Interruptions::SetUart4Interruption(StatusEnum status)
{
  if (status == StatusEnum::On)
    HAL_NVIC_EnableIRQ(UART4_IRQn);
  else
    HAL_NVIC_DisableIRQ(UART4_IRQn);
}

void Interruptions::SetUart5Interruption(StatusEnum status)
{
  if (status == StatusEnum::On)
    HAL_NVIC_EnableIRQ(UART5_IRQn);
  else
    HAL_NVIC_DisableIRQ(UART5_IRQn);
}

void Interruptions::SetUsart6Interruption(StatusEnum status)
{
  if (status == StatusEnum::On)
    HAL_NVIC_EnableIRQ(USART6_IRQn);
  else
    HAL_NVIC_DisableIRQ(USART6_IRQn);
}

void Interruptions::SetI2c1EventInterruption(StatusEnum status)
{
  if (status == StatusEnum::On)
    HAL_NVIC_EnableIRQ(I2C1_EV_IRQn);
  else
    HAL_NVIC_DisableIRQ(I2C1_EV_IRQn);
}

void Interruptions::SetI2c2EventInterruption(StatusEnum status)
{
  if (status == StatusEnum::On)
    HAL_NVIC_EnableIRQ(I2C2_EV_IRQn);
  else
    HAL_NVIC_DisableIRQ(I2C2_EV_IRQn);
}

void Interruptions::SetI2c3EventInterruption(StatusEnum status)
{
  if (status == StatusEnum::On)
    HAL_NVIC_EnableIRQ(I2C3_EV_IRQn);
  else
    HAL_NVIC_DisableIRQ(I2C3_EV_IRQn);
}

void Interruptions::SetI2c1ErrorInterruption(StatusEnum status)
{
  if (status == StatusEnum::On)
    HAL_NVIC_EnableIRQ(I2C1_ER_IRQn);
  else
    HAL_NVIC_DisableIRQ(I2C1_ER_IRQn);
}

void Interruptions::SetI2c2ErrorInterruption(StatusEnum status)
{
  if (status == StatusEnum::On)
    HAL_NVIC_EnableIRQ(I2C2_ER_IRQn);
  else
    HAL_NVIC_DisableIRQ(I2C2_ER_IRQn);
}

void Interruptions::SetI2c3ErrorInterruption(StatusEnum status)
{
  if (status == StatusEnum::On)
    HAL_NVIC_EnableIRQ(I2C3_ER_IRQn);
  else
    HAL_NVIC_DisableIRQ(I2C3_ER_IRQn);
}
