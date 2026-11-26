#ifndef INTERRUPTIONS_H_
#define INTERRUPTIONS_H_

#include <stdint.h>

/**
 * Provides an interface to easily access all the controller interruptions.
 */
class Interruptions
{
public:
  enum StatusEnum
  {
    Off,
    On
  };

  /**
   * Returns the IRQn for a given EXTI pin number (0-15).
   */
  static int GetExtiIrqn(uint8_t pin);

  /**
   * Enables or disables the EXTI interrupt for a given pin number (0-15).
   */
  static void SetExtiInterruption(uint8_t pin, StatusEnum status);

  /**
   * Enables interruptions for USART1.
   */
  static void SetUsart1Interruption(StatusEnum status);

  /**
   * Enables interruptions for USART2.
   */
  static void SetUsart2Interruption(StatusEnum status);

  /**
   * Enables interruptions for USART3.
   */
  static void SetUsart3Interruption(StatusEnum status);

  /**
   * Enables interruptions for UART4.
   */
  static void SetUart4Interruption(StatusEnum status);

  /**
   * Enables interruptions for UART5.
   */
  static void SetUart5Interruption(StatusEnum status);

  /**
   * Enables interruptions for USART6.
   */
  static void SetUsart6Interruption(StatusEnum status);

  /**
   * Enables event interruptions for I2C1.
   */
  static void SetI2c1EventInterruption(StatusEnum status);

  /**
   * Enables event interruptions for I2C2.
   */
  static void SetI2c2EventInterruption(StatusEnum status);

  /**
   * Enables event interruptions for I2C3.
   */
  static void SetI2c3EventInterruption(StatusEnum status);

  /**
   * Enables error interruptions for I2C1.
   * Required to detect NACK, bus error and arbitration lost conditions.
   */
  static void SetI2c1ErrorInterruption(StatusEnum status);

  /**
   * Enables error interruptions for I2C2.
   * Required to detect NACK, bus error and arbitration lost conditions.
   */
  static void SetI2c2ErrorInterruption(StatusEnum status);

  /**
   * Enables error interruptions for I2C3.
   * Required to detect NACK, bus error and arbitration lost conditions.
   */
  static void SetI2c3ErrorInterruption(StatusEnum status);
};

#endif /* INTERRUPTIONS_H_ */
