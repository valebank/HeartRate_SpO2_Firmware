#include "Uart.h"
#include "../SystemConfiguration/ClockControl.h"
#include "../SystemConfiguration/Interruptions.h"
#include "FreeRTOSConfig.h"
#include "stm32f4xx_hal.h"

ISerialCommunication *availableUsarts[6];

USART_TypeDef *GetUsartPointer(Uart::UartNumberEnum uartNumber)
{
  switch (uartNumber)
  {
  case Uart::UartNumberEnum::Usart1:
    return USART1;
  case Uart::UartNumberEnum::Usart2:
    return USART2;
  case Uart::UartNumberEnum::Usart3:
    return USART3;
  case Uart::UartNumberEnum::Uart4:
    return UART4;
  case Uart::UartNumberEnum::Uart5:
    return UART5;
  case Uart::UartNumberEnum::Usart6:
    return USART6;
  default:
    return nullptr; // Invalid USART number.
  }
}

GPIO_TypeDef *GetGpioPointer(Uart::TxEnum txPin)
{
  switch (txPin)
  {
  case Uart::TxEnum::Usart1PinA9:
    return GPIOA;
  case Uart::TxEnum::Usart1PinB6:
    return GPIOB;
  case Uart::TxEnum::Usart2PinA2:
    return GPIOA;
  case Uart::TxEnum::Usart2PinD5:
    return GPIOD;
  case Uart::TxEnum::Usart3PinB10:
    return GPIOB;
  case Uart::TxEnum::Usart3PinC10:
    return GPIOC;
  case Uart::TxEnum::Usart3PinD8:
    return GPIOD;
  case Uart::TxEnum::Uart4PinA0:
    return GPIOA;
  case Uart::TxEnum::Uart4PinC10:
    return GPIOC;
  case Uart::TxEnum::Uart5PinC12:
    return GPIOC;
  case Uart::TxEnum::Uart5PinE8:
    return GPIOE;
  case Uart::TxEnum::Usart6PinC6:
    return GPIOC;
  case Uart::TxEnum::Usart6PinG14:
    return GPIOG;
  default:
    return nullptr; // Invalid USART number.
  }
}

GPIO_TypeDef *GetGpioPointer(Uart::RxEnum rxPin)
{
  switch (rxPin)
  {
  case Uart::RxEnum::Usart1PinA10:
    return GPIOA;
  case Uart::RxEnum::Usart1PinB7:
    return GPIOB;
  case Uart::RxEnum::Usart2PinA3:
    return GPIOA;
  case Uart::RxEnum::Usart2PinD6:
    return GPIOD;
  case Uart::RxEnum::Usart3PinB11:
    return GPIOB;
  case Uart::RxEnum::Usart3PinC5:
    return GPIOC;
  case Uart::RxEnum::Usart3PinC11:
    return GPIOC;
  case Uart::RxEnum::Usart3PinD9:
    return GPIOD;
  case Uart::RxEnum::Uart4PinA1:
    return GPIOA;
  case Uart::RxEnum::Uart4PinC11:
    return GPIOC;
  case Uart::RxEnum::Uart5PinD2:
    return GPIOD;
  case Uart::RxEnum::Uart5PinE7:
    return GPIOE;
  case Uart::RxEnum::Usart6PinC7:
    return GPIOC;
  case Uart::RxEnum::Usart6PinG9:
    return GPIOG;
  default:
    return nullptr; // Invalid USART number.
  }
}

uint32_t GetGpioPin(Uart::TxEnum txPin)
{
  switch (txPin)
  {
  case Uart::TxEnum::Usart1PinA9:
    return 1 << 9;
  case Uart::TxEnum::Usart1PinB6:
    return 1 << 6;
  case Uart::TxEnum::Usart2PinA2:
    return 1 << 2;
  case Uart::TxEnum::Usart2PinD5:
    return 1 << 5;
  case Uart::TxEnum::Usart3PinB10:
    return 1 << 10;
  case Uart::TxEnum::Usart3PinC10:
    return 1 << 10;
  case Uart::TxEnum::Usart3PinD8:
    return 1 << 8;
  case Uart::TxEnum::Uart4PinA0:
    return 1 << 0;
  case Uart::TxEnum::Uart4PinC10:
    return 1 << 10;
  case Uart::TxEnum::Uart5PinC12:
    return 1 << 12;
  case Uart::TxEnum::Uart5PinE8:
    return 1 << 8;
  case Uart::TxEnum::Usart6PinC6:
    return 1 << 6;
  case Uart::TxEnum::Usart6PinG14:
    return 1 << 14;
  }

  return 0;
}

uint32_t GetGpioPin(Uart::RxEnum rxPin)
{
  switch (rxPin)
  {
  case Uart::RxEnum::Usart1PinA10:
    return 1 << 10;
  case Uart::RxEnum::Usart1PinB7:
    return 1 << 7;
  case Uart::RxEnum::Usart2PinA3:
    return 1 << 3;
  case Uart::RxEnum::Usart2PinD6:
    return 1 << 6;
  case Uart::RxEnum::Usart3PinB11:
    return 1 << 11;
  case Uart::RxEnum::Usart3PinC5:
    return 1 << 5;
  case Uart::RxEnum::Usart3PinC11:
    return 1 << 11;
  case Uart::RxEnum::Usart3PinD9:
    return 1 << 9;
  case Uart::RxEnum::Uart4PinA1:
    return 1 << 1;
  case Uart::RxEnum::Uart4PinC11:
    return 1 << 11;
  case Uart::RxEnum::Uart5PinD2:
    return 1 << 2;
  case Uart::RxEnum::Uart5PinE7:
    return 1 << 7;
  case Uart::RxEnum::Usart6PinC7:
    return 1 << 7;
  case Uart::RxEnum::Usart6PinG9:
    return 1 << 9;
  }

  return 0;
}

uint32_t GetAlternateFunction(Uart::UartNumberEnum uartNumber)
{
  switch (uartNumber)
  {
  case Uart::UartNumberEnum::Usart1:
    return GPIO_AF7_USART1;
  case Uart::UartNumberEnum::Usart2:
    return GPIO_AF7_USART2;
  case Uart::UartNumberEnum::Usart3:
    return GPIO_AF7_USART3;
  case Uart::UartNumberEnum::Uart4:
    return GPIO_AF8_UART4;
  case Uart::UartNumberEnum::Uart5:
    return GPIO_AF8_UART5;
  case Uart::UartNumberEnum::Usart6:
    return GPIO_AF8_USART6;
  default:
    return 0; // Invalid USART number.
  }
}

Uart::Uart(Uart::TxEnum txPin, Uart::RxEnum rxPin,
           UartNumberEnum uartNumber, uint32_t baudrate,
           DataBitsEnum dataBits, ParityEnum parity,
           uint32_t receiveBufferSize, uint32_t transmitBufferSize)
    : ISerialCommunication(receiveBufferSize, transmitBufferSize)
{
  this->uartNumber = uartNumber;
  this->txPin = txPin;
  this->rxPin = rxPin;

  // Initialize GPIOs for UART.
  GPIO_InitTypeDef gpioInitializationStruct = {0};
  gpioInitializationStruct.Mode = GPIO_MODE_AF_PP;
  gpioInitializationStruct.Pull = GPIO_NOPULL;
  gpioInitializationStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  gpioInitializationStruct.Alternate = GetAlternateFunction(uartNumber);

  gpioInitializationStruct.Pin = GetGpioPin(txPin);
  HAL_GPIO_Init(GetGpioPointer(txPin), &gpioInitializationStruct);

  gpioInitializationStruct.Pin = GetGpioPin(rxPin);
  HAL_GPIO_Init(GetGpioPointer(rxPin), &gpioInitializationStruct);

  // Initialize clocks and enable NVIC interrupts.
  switch (uartNumber)
  {
  case Uart::UartNumberEnum::Usart1:
    availableUsarts[0] = this;
    ClockControl::SetUsart1Clock(ClockControl::StatusEnum::On);
    HAL_NVIC_SetPriority(USART1_IRQn, configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY, 0);
    Interruptions::SetUsart1Interruption(Interruptions::StatusEnum::On);
    break;
  case Uart::UartNumberEnum::Usart2:
    availableUsarts[1] = this;
    ClockControl::SetUsart2Clock(ClockControl::StatusEnum::On);
    HAL_NVIC_SetPriority(USART2_IRQn, configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY, 0);
    Interruptions::SetUsart2Interruption(Interruptions::StatusEnum::On);
    break;
  case Uart::UartNumberEnum::Usart3:
    availableUsarts[2] = this;
    ClockControl::SetUsart3Clock(ClockControl::StatusEnum::On);
    HAL_NVIC_SetPriority(USART3_IRQn, configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY, 0);
    Interruptions::SetUsart3Interruption(Interruptions::StatusEnum::On);
    break;
  case Uart::UartNumberEnum::Uart4:
    availableUsarts[3] = this;
    ClockControl::SetUart4Clock(ClockControl::StatusEnum::On);
    HAL_NVIC_SetPriority(UART4_IRQn, configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY, 0);
    Interruptions::SetUart4Interruption(Interruptions::StatusEnum::On);
    break;
  case Uart::UartNumberEnum::Uart5:
    availableUsarts[4] = this;
    ClockControl::SetUart5Clock(ClockControl::StatusEnum::On);
    HAL_NVIC_SetPriority(UART5_IRQn, configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY, 0);
    Interruptions::SetUart5Interruption(Interruptions::StatusEnum::On);
    break;
  case Uart::UartNumberEnum::Usart6:
    availableUsarts[5] = this;
    ClockControl::SetUsart6Clock(ClockControl::StatusEnum::On);
    HAL_NVIC_SetPriority(USART6_IRQn, configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY, 0);
    Interruptions::SetUsart6Interruption(Interruptions::StatusEnum::On);
    break;
  }

  // Initialize UART.
  UART_HandleTypeDef uartHandle = {0};
  uartHandle.Instance = GetUsartPointer(uartNumber);
  uartHandle.Init.BaudRate = baudrate;
  uartHandle.Init.StopBits = UART_STOPBITS_1;
  uartHandle.Init.Mode = UART_MODE_TX_RX;
  uartHandle.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  uartHandle.Init.OverSampling = UART_OVERSAMPLING_16;

  switch (dataBits)
  {
  case DataBitsEnum::Eight:
    uartHandle.Init.WordLength = UART_WORDLENGTH_8B;
    break;
  case DataBitsEnum::Nine:
    uartHandle.Init.WordLength = UART_WORDLENGTH_9B;
    break;
  default:
    uartHandle.Init.WordLength = UART_WORDLENGTH_8B; // Default to 8 data bits if an invalid option is provided.
    break;
  }

  switch (parity)
  {
  case ParityEnum::NoParity:
    uartHandle.Init.Parity = UART_PARITY_NONE;
    break;
  case ParityEnum::Even:
    uartHandle.Init.Parity = UART_PARITY_EVEN;
    break;
  case ParityEnum::Odd:
    uartHandle.Init.Parity = UART_PARITY_ODD;
    break;
  default:
    uartHandle.Init.Parity = UART_PARITY_NONE; // Default to no parity if an invalid option is provided.
    break;
  }

  HAL_UART_Init(&uartHandle);

  SetReceiveInterruption(InterruptionStatusEnum::On);
}

Uart::~Uart()
{
  UART_HandleTypeDef uartHandle = {0};
  uartHandle.Instance = GetUsartPointer(uartNumber);
  HAL_UART_DeInit(&uartHandle);

  HAL_GPIO_DeInit(GetGpioPointer(txPin), GetGpioPin(txPin));
  HAL_GPIO_DeInit(GetGpioPointer(rxPin), GetGpioPin(rxPin));

  switch (uartNumber)
  {
  case UartNumberEnum::Usart1:
    availableUsarts[0] = nullptr;
    ClockControl::SetUsart1Clock(ClockControl::StatusEnum::Off);
    Interruptions::SetUsart1Interruption(Interruptions::StatusEnum::Off);
    break;

  case UartNumberEnum::Usart2:
    availableUsarts[1] = nullptr;
    ClockControl::SetUsart2Clock(ClockControl::StatusEnum::Off);
    Interruptions::SetUsart2Interruption(Interruptions::StatusEnum::Off);
    break;

  case UartNumberEnum::Usart3:
    availableUsarts[2] = nullptr;
    ClockControl::SetUsart3Clock(ClockControl::StatusEnum::Off);
    Interruptions::SetUsart3Interruption(Interruptions::StatusEnum::Off);
    break;

  case UartNumberEnum::Uart4:
    availableUsarts[3] = nullptr;
    ClockControl::SetUart4Clock(ClockControl::StatusEnum::Off);
    Interruptions::SetUart4Interruption(Interruptions::StatusEnum::Off);
    break;

  case UartNumberEnum::Uart5:
    availableUsarts[4] = nullptr;
    ClockControl::SetUart5Clock(ClockControl::StatusEnum::Off);
    Interruptions::SetUart5Interruption(Interruptions::StatusEnum::Off);
    break;

  case UartNumberEnum::Usart6:
    availableUsarts[5] = nullptr;
    ClockControl::SetUsart6Clock(ClockControl::StatusEnum::Off);
    Interruptions::SetUsart6Interruption(Interruptions::StatusEnum::Off);
    break;
  }

  SetTransmitInterruption(InterruptionStatusEnum::Off);
  SetReceiveInterruption(InterruptionStatusEnum::Off);
}

void Uart::Handle()
{
  USART_TypeDef *usartRegister = GetUsartPointer(uartNumber);

  // Both registers are read once, so every branch below decides on the same
  // picture of the port instead of on one that moved in between.
  const uint32_t status = usartRegister->SR;
  const uint32_t control = usartRegister->CR1;

  // Check receive interruption. An overrun raises it as well and stays raised
  // until the data register is read, which would otherwise leave the port deaf
  // for good: the byte it announces is lost either way, so it is read out.
  if ((status & (USART_SR_RXNE | USART_SR_ORE)) && (control & USART_CR1_RXNEIE))
  {
    uint8_t datum = (uint8_t)(usartRegister->DR & 0xFF);

    // A byte that no longer fits is dropped rather than signalled: a count
    // without a byte behind it would slide every read that comes after it.
    if ((status & USART_SR_RXNE) && PushReceive(datum))
      NotifyRxFromISR();
  }

  // Check transmit interruption. The flag is set whenever the data register is
  // empty, which is most of the time, so without looking at the enable bit a
  // receive interruption would drive the transmission and report it finished
  // while the sending task still believes it is under way.
  if ((status & USART_SR_TXE) && (control & USART_CR1_TXEIE))
  {
    uint8_t datum;
    bool hasTransmitData = PopTransmit(&datum);

    if (hasTransmitData)
    {
      usartRegister->DR = datum;
    }
    else
    {
      SetTransmitInterruption(InterruptionStatusEnum::Off);
      isTransmiting = false;
    }
  }
}

void Uart::SetTransmitInterruption(InterruptionStatusEnum status)
{
  UART_HandleTypeDef uartHandle = {0};
  uartHandle.Instance = GetUsartPointer(uartNumber);

  if (status == InterruptionStatusEnum::On)
    __HAL_UART_ENABLE_IT(&uartHandle, UART_IT_TXE);
  else
    __HAL_UART_DISABLE_IT(&uartHandle, UART_IT_TXE);
}

void Uart::SetReceiveInterruption(InterruptionStatusEnum status)
{
  UART_HandleTypeDef uartHandle = {0};
  uartHandle.Instance = GetUsartPointer(uartNumber);

  if (status == InterruptionStatusEnum::On)
    __HAL_UART_ENABLE_IT(&uartHandle, UART_IT_RXNE);
  else
    __HAL_UART_DISABLE_IT(&uartHandle, UART_IT_RXNE);
}

void USART1_IRQHandler() { availableUsarts[0]->Handle(); }
void USART2_IRQHandler() { availableUsarts[1]->Handle(); }
void USART3_IRQHandler() { availableUsarts[2]->Handle(); }
void UART4_IRQHandler() { availableUsarts[3]->Handle(); }
void UART5_IRQHandler() { availableUsarts[4]->Handle(); }
void USART6_IRQHandler() { availableUsarts[5]->Handle(); }
