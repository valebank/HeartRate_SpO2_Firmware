#ifndef LCDI2C_H_
#define LCDI2C_H_

#include "../../Interfaces/Communication/IMasterDeviceCommunication.h"
#include "Hd44780Display.h"
#include <stdint.h>

/**
 * Driver for HD44780 compatible character displays wired through a PCF8574
 * I2C port expander, which is what the usual backpack of the 1602 and 2004
 * modules carries.
 *
 * The expander gives eight outputs and no input, so the controller is always
 * driven in four bit mode and is never read back: its read/write line is kept
 * low and the waits of Hd44780Display are what the instructions are given time
 * with. The pins of the backpack are wired as:
 *
 *   bit 7..4 = D7..D4, bit 3 = backlight, bit 2 = E, bit 1 = RW, bit 0 = RS
 *
 * Every nibble travels as a single transfer carrying the three states of the
 * enable pulse, so no other task can take the bus in the middle of one. Each
 * byte of that transfer leaves the expander outputs latched while the next one
 * is sent, which makes the pulse far wider than the controller needs.
 *
 * Thread-safe, as every display built on Hd44780Display is, and on top of the
 * bus being serialised on its own.
 *
 * Typical usage:
 *   LcdI2c display(&i2c);
 *   display.Initialize();   // from a task: the sequence needs timed waits
 *   display.WriteString("Hello");
 */
class LcdI2c : public Hd44780Display
{
public:
  /**
   * Address the expander answers to with its three address pins left alone.
   * The PCF8574 covers 0x20 to 0x27 and the PCF8574A 0x38 to 0x3F, so a module
   * built around the second one usually answers at 0x3F instead.
   */
  static constexpr uint8_t DefaultDeviceAddress = 0x27;

  /**
   * @param bus The bus the expander is connected to.
   * @param deviceAddress The 7 bit address of the expander.
   * @param backlightOn Whether the backlight is lit from the start.
   */
  LcdI2c(IMasterDeviceCommunication *bus,
         uint8_t deviceAddress = DefaultDeviceAddress,
         bool backlightOn = true);

  virtual ~LcdI2c();

  /**
   * Turns the backlight on or off. It hangs from the expander instead of from
   * the controller, so it is independent of SetDisplay(): turning the display
   * off leaves a lit but empty screen unless the backlight is turned off too.
   *
   * Thread-safe: may be called from any task.
   */
  void SetBacklight(bool enabled);

  /** Returns the result of the last transfer, to tell a missing module apart. */
  IMasterDeviceCommunication::ResultEnum GetLastResult() const;

protected:
  void WriteBits(uint8_t bits, bool isCommand) override;
  void ResetBus() override;

private:
  IMasterDeviceCommunication *bus;
  uint8_t deviceAddress;
  bool backlightOn;
  IMasterDeviceCommunication::ResultEnum lastResult;

  /** Builds the byte the expander has to drive to write the given bits. */
  uint8_t BuildOutput(uint8_t bits, bool isCommand) const;

  /** Drives the state the expander keeps between transfers. */
  void WriteIdleState();
};

#endif /* LCDI2C_H_ */
