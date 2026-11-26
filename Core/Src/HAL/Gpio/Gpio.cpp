#include "Gpio.h"
#include "stm32f4xx_hal.h"

GPIO_TypeDef *GetGpioPointer(Gpio::PortEnum port)
{
  switch (port)
  {
  case Gpio::PortEnum::PortA:
    return GPIOA;
  case Gpio::PortEnum::PortB:
    return GPIOB;
  case Gpio::PortEnum::PortC:
    return GPIOC;
  case Gpio::PortEnum::PortD:
    return GPIOD;
  case Gpio::PortEnum::PortE:
    return GPIOE;
  case Gpio::PortEnum::PortF:
    return GPIOF;
  case Gpio::PortEnum::PortG:
    return GPIOG;
  case Gpio::PortEnum::PortH:
    return GPIOH;
  default:
    return nullptr; // Invalid port
  }
}

Gpio::Gpio(PortEnum port, uint8_t pin, ModeEnum mode, ActivityEnum activity, ResistorEnum resistor, SpeedEnum speed, uint32_t alternate)
{
  this->port = port;
  this->pin = pin;
  this->activity = activity;

  GPIO_InitTypeDef initializationStruct = {0};

  initializationStruct.Pin = 1 << pin;

  switch (mode)
  {
  case ModeEnum::Input:
    initializationStruct.Mode = GPIO_MODE_INPUT;
    break;
  case ModeEnum::OutputPushPull:
    initializationStruct.Mode = GPIO_MODE_OUTPUT_PP;
    break;
  case ModeEnum::OutputOpenDrain:
    initializationStruct.Mode = GPIO_MODE_OUTPUT_OD;
    break;
  case ModeEnum::AlternateFunctionPushPull:
    initializationStruct.Mode = GPIO_MODE_AF_PP;
    break;
  case ModeEnum::AlternateFunctionOpenDrain:
    initializationStruct.Mode = GPIO_MODE_AF_OD;
    break;
  case ModeEnum::Analog:
    initializationStruct.Mode = GPIO_MODE_ANALOG;
    break;
  case ModeEnum::InterruptRising:
    initializationStruct.Mode = GPIO_MODE_IT_RISING;
    break;
  case ModeEnum::InterruptFalling:
    initializationStruct.Mode = GPIO_MODE_IT_FALLING;
    break;
  case ModeEnum::InterruptRisingFalling:
    initializationStruct.Mode = GPIO_MODE_IT_RISING_FALLING;
    break;
  case ModeEnum::EventRising:
    initializationStruct.Mode = GPIO_MODE_EVT_RISING;
    break;
  case ModeEnum::EventFalling:
    initializationStruct.Mode = GPIO_MODE_EVT_FALLING;
    break;
  case ModeEnum::EventRisingFalling:
    initializationStruct.Mode = GPIO_MODE_EVT_RISING_FALLING;
    break;
  default:
    initializationStruct.Mode = GPIO_MODE_INPUT; // Default to input mode if invalid mode is provided.
    break;
  }

  switch (resistor)
  {
  case ResistorEnum::Inactive:
    initializationStruct.Pull = GPIO_NOPULL;
    break;
  case ResistorEnum::PullUp:
    initializationStruct.Pull = GPIO_PULLUP;
    break;
  case ResistorEnum::PullDown:
    initializationStruct.Pull = GPIO_PULLDOWN;
    break;
  default:
    initializationStruct.Pull = GPIO_NOPULL; // Default to no pull-up/pull-down if invalid resistor configuration is provided.
    break;
  }

  switch (speed)
  {
  case SpeedEnum::Low:
    initializationStruct.Speed = GPIO_SPEED_FREQ_LOW;
    break;
  case SpeedEnum::Medium:
    initializationStruct.Speed = GPIO_SPEED_FREQ_MEDIUM;
    break;
  case SpeedEnum::High:
    initializationStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    break;
  case SpeedEnum::VeryHigh:
    initializationStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    break;
  default:
    initializationStruct.Speed = GPIO_SPEED_FREQ_LOW; // Default to low speed if invalid speed is provided.
    break;
  }

  initializationStruct.Pin = 1 << pin;
  initializationStruct.Alternate = alternate;

  HAL_GPIO_Init(GetGpioPointer(port), &initializationStruct);
}

Gpio::~Gpio() {}

void Gpio::Clear()
{
  HAL_GPIO_WritePin(GetGpioPointer(port), 1 << pin, activity == ActivityEnum::High ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

bool Gpio::Get() const
{
  return HAL_GPIO_ReadPin(GetGpioPointer(port), 1 << pin) == (activity == ActivityEnum::High ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void Gpio::Set()
{
  HAL_GPIO_WritePin(GetGpioPointer(port), 1 << pin, activity == ActivityEnum::High ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void Gpio::Toggle()
{
  HAL_GPIO_TogglePin(GetGpioPointer(port), 1 << pin);
}
