#include "ClockControl.h"
#include "stm32f4xx_hal.h"

void ClockControl::SetGpioAClock(StatusEnum status)
{
  if (status == StatusEnum::On)
    __HAL_RCC_GPIOA_CLK_ENABLE();
  else
    __HAL_RCC_GPIOA_CLK_DISABLE();
}

void ClockControl::SetGpioBClock(StatusEnum status)
{
  if (status == StatusEnum::On)
    __HAL_RCC_GPIOB_CLK_ENABLE();
  else
    __HAL_RCC_GPIOB_CLK_DISABLE();
}

void ClockControl::SetGpioCClock(StatusEnum status)
{
  if (status == StatusEnum::On)
    __HAL_RCC_GPIOC_CLK_ENABLE();
  else
    __HAL_RCC_GPIOC_CLK_DISABLE();
}

void ClockControl::SetGpioDClock(StatusEnum status)
{
  if (status == StatusEnum::On)
    __HAL_RCC_GPIOD_CLK_ENABLE();
  else
    __HAL_RCC_GPIOD_CLK_DISABLE();
}

void ClockControl::SetGpioEClock(StatusEnum status)
{
  if (status == StatusEnum::On)
    __HAL_RCC_GPIOE_CLK_ENABLE();
  else
    __HAL_RCC_GPIOE_CLK_DISABLE();
}

void ClockControl::SetGpioFClock(StatusEnum status)
{
  if (status == StatusEnum::On)
    __HAL_RCC_GPIOF_CLK_ENABLE();
  else
    __HAL_RCC_GPIOF_CLK_DISABLE();
}

void ClockControl::SetGpioGClock(StatusEnum status)
{
  if (status == StatusEnum::On)
    __HAL_RCC_GPIOG_CLK_ENABLE();
  else
    __HAL_RCC_GPIOG_CLK_DISABLE();
}

void ClockControl::SetGpioHClock(StatusEnum status)
{
  if (status == StatusEnum::On)
    __HAL_RCC_GPIOH_CLK_ENABLE();
  else
    __HAL_RCC_GPIOH_CLK_DISABLE();
}

void ClockControl::SetUsart1Clock(StatusEnum status)
{
  if (status == StatusEnum::On)
    __HAL_RCC_USART1_CLK_ENABLE();
  else
    __HAL_RCC_USART1_CLK_DISABLE();
}

void ClockControl::SetUsart2Clock(StatusEnum status)
{
  if (status == StatusEnum::On)
    __HAL_RCC_USART2_CLK_ENABLE();
  else
    __HAL_RCC_USART2_CLK_DISABLE();
}

void ClockControl::SetUsart3Clock(StatusEnum status)
{
  if (status == StatusEnum::On)
    __HAL_RCC_USART3_CLK_ENABLE();
  else
    __HAL_RCC_USART3_CLK_DISABLE();
}

void ClockControl::SetUart4Clock(StatusEnum status)
{
  if (status == StatusEnum::On)
    __HAL_RCC_UART4_CLK_ENABLE();
  else
    __HAL_RCC_UART4_CLK_DISABLE();
}

void ClockControl::SetUart5Clock(StatusEnum status)
{
  if (status == StatusEnum::On)
    __HAL_RCC_UART5_CLK_ENABLE();
  else
    __HAL_RCC_UART5_CLK_DISABLE();
}

void ClockControl::SetUsart6Clock(StatusEnum status)
{
  if (status == StatusEnum::On)
    __HAL_RCC_USART6_CLK_ENABLE();
  else
    __HAL_RCC_USART6_CLK_DISABLE();
}

void ClockControl::SetI2c1Clock(StatusEnum status)
{
  if (status == StatusEnum::On)
    __HAL_RCC_I2C1_CLK_ENABLE();
  else
    __HAL_RCC_I2C1_CLK_DISABLE();
}

void ClockControl::SetI2c2Clock(StatusEnum status)
{
  if (status == StatusEnum::On)
    __HAL_RCC_I2C2_CLK_ENABLE();
  else
    __HAL_RCC_I2C2_CLK_DISABLE();
}

void ClockControl::SetI2c3Clock(StatusEnum status)
{
  if (status == StatusEnum::On)
    __HAL_RCC_I2C3_CLK_ENABLE();
  else
    __HAL_RCC_I2C3_CLK_DISABLE();
}
