#ifndef CLOCKCONTROL_H_
#define CLOCKCONTROL_H_

/**
 * Provides an interface to easily access all the controller clocks.
 */
class ClockControl
{
public:
  enum class StatusEnum
  {
    Off,
    On
  };

  /**
   * Enables clock for GPIOA port registers.
   */
  static void SetGpioAClock(StatusEnum status);

  /**
   * Enables clock for GPIOB port registers.
   */
  static void SetGpioBClock(StatusEnum status);

  /**
   * Enables clock for GPIOC port registers.
   */
  static void SetGpioCClock(StatusEnum status);

  /**
   * Enables clock for GPIOD port registers.
   */
  static void SetGpioDClock(StatusEnum status);

  /**
   * Enables clock for GPIOE port registers.
   */
  static void SetGpioEClock(StatusEnum status);

  /**
   * Enables clock for GPIOF port registers.
   */
  static void SetGpioFClock(StatusEnum status);

  /**
   * Enables clock for GPIOG port registers.
   */
  static void SetGpioGClock(StatusEnum status);

  /**
   * Enables clock for GPIOH port registers.
   */
  static void SetGpioHClock(StatusEnum status);

  /**
   * Enables clock for USART1 port registers.
   */
  static void SetUsart1Clock(StatusEnum status);

  /**
   * Enables clock for USART2 port registers.
   */
  static void SetUsart2Clock(StatusEnum status);

  /**
   * Enables clock for USART3 port registers.
   */
  static void SetUsart3Clock(StatusEnum status);

  /**
   * Enables clock for UART4 port registers.
   */
  static void SetUart4Clock(StatusEnum status);

  /**
   * Enables clock for UART5 port registers.
   */
  static void SetUart5Clock(StatusEnum status);

  /**
   * Enables clock for USART6 port registers.
   */
  static void SetUsart6Clock(StatusEnum status);

  /**
   * Enables clock for I2C1 port registers.
   */
  static void SetI2c1Clock(StatusEnum status);

  /**
   * Enables clock for I2C2 port registers.
   */
  static void SetI2c2Clock(StatusEnum status);

  /**
   * Enables clock for I2C3 port registers.
   */
  static void SetI2c3Clock(StatusEnum status);
};

#endif /* CLOCKCONTROL_H_ */
