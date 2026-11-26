#ifndef HD44780DISPLAY_H_
#define HD44780DISPLAY_H_

#include "../../Interfaces/Display/ICharacterDisplay.h"
#include <stdint.h>

class IMutex;

/**
 * Base driver for HD44780 compatible character displays.
 *
 * It owns the whole instruction set of the controller: the power up sequence,
 * the commands every operation is made of and the time each one of them needs.
 * What it does not know is how the bits reach the controller, which is what a
 * derived class provides by putting them on its own bus.
 *
 * Thread-safe: every operation is serialised with a recursive mutex, so the
 * display can be shared by several tasks. Waits longer than a millisecond are
 * done with Task::Delay so the CPU is released while the controller works;
 * only the sub-microsecond timings use a short busy loop.
 */
class Hd44780Display : public ICharacterDisplay
{
public:
  enum class ModeEnum
  {
    Mode4Bits,
    Mode8Bits
  };

  virtual ~Hd44780Display();

  void Initialize() override;
  void Clear() override;
  void CursorHome() override;
  void SetCursor(uint8_t row, uint8_t column) override;
  void WriteChar(char character) override;
  void WriteString(const char *text) override;
  void SetDisplay(bool enabled) override;
  void SetCursorVisible(bool visible) override;
  void SetCursorBlink(bool blinking) override;

protected:
  /**
   * @param mode Bus width the derived class talks to the controller with.
   */
  explicit Hd44780Display(ModeEnum mode);

  /** Bus width the controller is driven at. */
  ModeEnum mode;

  /** Serialises every operation. Also available to the derived drivers, so
      whatever they add on top of the display stays as thread-safe as it. */
  IMutex *mutex;

  /**
   * Puts the given bits on the bus and latches them into the controller.
   *
   * In eight bit mode the whole byte is written at once. In four bit mode only
   * the low nibble is, and this class sends the high one first, which is also
   * how the reset sequence talks to a controller that has not been switched to
   * four bit mode yet.
   *
   * @param bits The byte, or the nibble in its low four bits, to write.
   * @param isCommand True to write in the instruction register, false to write
   *                  in the data one.
   */
  virtual void WriteBits(uint8_t bits, bool isCommand) = 0;

  /** Leaves the bus in the idle state the power up sequence starts from. */
  virtual void ResetBus() = 0;

  /**
   * Busy waits for the given time. Meant for the sub-millisecond waits the
   * controller needs, which are shorter than a context switch.
   */
  static void DelayMicroseconds(uint32_t microseconds);

private:
  uint8_t displayControl; /* cached display, cursor and blink flags */

  void SendCommand(uint8_t command);
  void SendData(uint8_t data);
  void WriteByte(uint8_t data, bool isCommand);
  void ApplyDisplayControl();
};

#endif /* HD44780DISPLAY_H_ */
