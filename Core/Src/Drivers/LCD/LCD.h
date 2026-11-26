#ifndef LCD_H_
#define LCD_H_

#include "../../Interfaces/IPin.h"
#include "Hd44780Display.h"
#include <stdint.h>

/**
 * Driver for HD44780 compatible character displays wired through GPIOs.
 *
 * Every line of the controller hangs from a pin of its own, so writing a byte
 * is just setting the data pins and pulsing the enable one. The instruction
 * set, the power up sequence and the waits they need belong to Hd44780Display.
 *
 * Thread-safe, as every display built on that base is.
 */
class LCD : public Hd44780Display
{
public:
  /** Amount of data lines the display exposes (D0 to D7). */
  static constexpr uint8_t DataPinCount = 8;

  /**
   * @param registerSelect Register select pin (RS).
   * @param readWrite Read/write pin (RW). May be null when it is tied to ground.
   * @param enable Enable pin (E).
   * @param dataPins Array of DataPinCount pins, D0 first. In four bit mode only
   *                 D4 to D7 are used, so the first four entries may be null.
   * @param mode Bus width used to talk to the display.
   */
  LCD(IPin *registerSelect, IPin *readWrite, IPin *enable,
      IPin *const dataPins[DataPinCount], ModeEnum mode = ModeEnum::Mode8Bits);

  virtual ~LCD();

protected:
  void WriteBits(uint8_t bits, bool isCommand) override;
  void ResetBus() override;

private:
  IPin *registerSelect;
  IPin *readWrite;
  IPin *enable;
  IPin *dataPins[DataPinCount];

  void PulseEnable();
};

#endif /* LCD_H_ */
