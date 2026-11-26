#ifndef ICHARACTERDISPLAY_H_
#define ICHARACTERDISPLAY_H_

#include <stdint.h>

/**
 * Interface to manage a character based display.
 */
class ICharacterDisplay
{
public:
  virtual ~ICharacterDisplay() {}

  /**
   * Runs the power up sequence of the display.
   * Must be called from a task, because the sequence needs timed waits.
   */
  virtual void Initialize() = 0;

  /** Erases the whole display and moves the cursor back to the origin. */
  virtual void Clear() = 0;

  /** Moves the cursor back to the origin, keeping the displayed content. */
  virtual void CursorHome() = 0;

  /**
   * Moves the cursor to the given position.
   *
   * @param row The row, starting at zero.
   * @param column The column, starting at zero.
   */
  virtual void SetCursor(uint8_t row, uint8_t column) = 0;

  /** Writes a single character at the current cursor position. */
  virtual void WriteChar(char character) = 0;

  /** Writes a null terminated text starting at the current cursor position. */
  virtual void WriteString(const char *text) = 0;

  /** Turns the display on or off, keeping its content. */
  virtual void SetDisplay(bool enabled) = 0;

  /** Shows or hides the cursor. */
  virtual void SetCursorVisible(bool visible) = 0;

  /** Enables or disables the cursor blinking. */
  virtual void SetCursorBlink(bool blinking) = 0;
};

#endif /* ICHARACTERDISPLAY_H_ */
