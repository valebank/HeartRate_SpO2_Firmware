#ifndef UART_H_
#define UART_H_

#include "../../Interfaces/Communication/ISerialCommunication.h"
#include "../Gpio/Gpio.h"

/**
 * Interface to easily access to the controller's UART.
 *
 * This class automatically enables the corresponding UART clock and interrupts upon creation,
 * and disables them upon destruction.
 *
 * Note: Be careful when creating UART objects. There must not be more than one instance per UartNumberEnum.
 * Creating a new instance with the same UART number without deleting the previous one will overwrite it,
 * potentially causing a memory leak. Ensuring UART instance uniqueness is the programmer's responsibility.
 */
class Uart : public ISerialCommunication
{
public:
  enum class ParityEnum
  {
    NoParity,
    Even = 2,
    Odd
  };

  enum class DataBitsEnum
  {
    Eight,
    Nine
  };

  enum class UartNumberEnum
  {
    Usart1,
    Usart2,
    Usart3,
    Uart4,
    Uart5,
    Usart6,
  };

  enum class TxEnum
  {
    Usart1PinA9,
    Usart1PinB6,
    Usart2PinA2,
    Usart2PinD5,
    Usart3PinB10,
    Usart3PinC10,
    Usart3PinD8,
    Uart4PinA0,
    Uart4PinC10,
    Uart5PinC12,
    Uart5PinE8,
    Usart6PinC6,
    Usart6PinG14
  };

  enum class RxEnum
  {
    Usart1PinA10,
    Usart1PinB7,
    Usart2PinA3,
    Usart2PinD6,
    Usart3PinB11,
    Usart3PinC5,
    Usart3PinC11,
    Usart3PinD9,
    Uart4PinA1,
    Uart4PinC11,
    Uart5PinD2,
    Uart5PinE7,
    Usart6PinC7,
    Usart6PinG9
  };

private:
  UartNumberEnum uartNumber;
  TxEnum txPin;
  RxEnum rxPin;

public:
  Uart(TxEnum txPin, RxEnum rxPin,
       UartNumberEnum uartNumber, uint32_t baudrate,
       DataBitsEnum dataBits, ParityEnum parity,
       uint32_t receiveBufferSize = 64, uint32_t transmitBufferSize = 64);
  virtual ~Uart();

  /**
   * Handler to be called by the interruptions on data receiving or transmiting.
   * DO NOT call this method manually.
   */
  void Handle() override;

private:
  void SetTransmitInterruption(InterruptionStatusEnum status) override;
  void SetReceiveInterruption(InterruptionStatusEnum status) override;
};

#if defined(__cplusplus)
extern "C"
{
  void USART1_IRQHandler();
  void USART2_IRQHandler();
  void USART3_IRQHandler();
  void UART4_IRQHandler();
  void UART5_IRQHandler();
  void USART6_IRQHandler();
}
#endif

#endif /* UART_H_ */
