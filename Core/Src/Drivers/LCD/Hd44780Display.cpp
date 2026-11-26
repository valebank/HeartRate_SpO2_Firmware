#include "Hd44780Display.h"
#include "../../FreeRTOS/Mutex.h"
#include "../../FreeRTOS/Task.h"
#include "stm32f4xx_hal.h"

// HD44780 commands.
#define LCD_CLEAR_DISPLAY 0x01
#define LCD_CURSOR_HOME 0x02
#define LCD_ENTRY_MODE_SET 0x04
#define LCD_DISPLAY_CONTROL 0x08
#define LCD_CURSOR_SHIFT 0x10
#define LCD_FUNCTION_SET 0x20
#define LCD_SET_DDRAM_ADDR 0x80

// HD44780 flags.
#define LCD_ENTRY_INCREMENT 0x02
#define LCD_ENTRY_SHIFT_DISPLAY 0x01
#define LCD_DISPLAY_ON 0x04
#define LCD_CURSOR_DISPLAY_ON 0x02
#define LCD_CURSOR_BLINK_ON 0x01
#define LCD_8BIT_MODE 0x10
#define LCD_4BIT_MODE 0x00
#define LCD_2_LINE_MODE 0x08
#define LCD_1_LINE_MODE 0x00
#define LCD_5x8_DOT_MATRIX 0x00

// Time the controller needs to run each kind of instruction.
#define LCD_POWER_ON_DELAY_MS 50
#define LCD_RESET_DELAY_MS 5
#define LCD_LONG_COMMAND_DELAY_MS 2
#define LCD_COMMAND_DELAY_US 45

// Value the reset sequence writes to leave the controller in a known bus
// width, and the one that switches it to four bits afterwards.
#define LCD_RESET_NIBBLE 0x03
#define LCD_4BIT_NIBBLE 0x02

// First DDRAM address of each row, covering the usual one to four row modules.
static const uint8_t rowAddresses[4] = {0x00, 0x40, 0x14, 0x54};

Hd44780Display::Hd44780Display(ModeEnum mode)
{
  this->mode = mode;
  this->displayControl = LCD_DISPLAY_ON;
  this->mutex = new RecursiveMutex();
}

Hd44780Display::~Hd44780Display()
{
  delete mutex;
}

void Hd44780Display::Initialize()
{
  mutex->Lock();

  ResetBus();

  // The controller needs its supply to settle before accepting instructions.
  Task::Delay(LCD_POWER_ON_DELAY_MS);

  if (mode == ModeEnum::Mode8Bits)
  {
    // Three function sets guarantee the controller ends up in eight bit mode
    // regardless of the state it powered up in.
    SendCommand(LCD_FUNCTION_SET | LCD_8BIT_MODE | LCD_2_LINE_MODE | LCD_5x8_DOT_MATRIX);
    Task::Delay(LCD_RESET_DELAY_MS);
    SendCommand(LCD_FUNCTION_SET | LCD_8BIT_MODE | LCD_2_LINE_MODE | LCD_5x8_DOT_MATRIX);
    DelayMicroseconds(150);
    SendCommand(LCD_FUNCTION_SET | LCD_8BIT_MODE | LCD_2_LINE_MODE | LCD_5x8_DOT_MATRIX);
  }
  else
  {
    // The reset sequence is always issued in eight bit mode, one nibble at a
    // time, and only then the controller is switched to four bit mode.
    WriteBits(LCD_RESET_NIBBLE, true);
    Task::Delay(LCD_RESET_DELAY_MS);
    WriteBits(LCD_RESET_NIBBLE, true);
    DelayMicroseconds(150);
    WriteBits(LCD_RESET_NIBBLE, true);
    DelayMicroseconds(150);
    WriteBits(LCD_4BIT_NIBBLE, true);
    DelayMicroseconds(150);
    SendCommand(LCD_FUNCTION_SET | LCD_4BIT_MODE | LCD_2_LINE_MODE | LCD_5x8_DOT_MATRIX);
  }

  displayControl = LCD_DISPLAY_ON;
  ApplyDisplayControl();

  Clear();

  SendCommand(LCD_ENTRY_MODE_SET | LCD_ENTRY_INCREMENT);

  mutex->Unlock();
}

void Hd44780Display::Clear()
{
  mutex->Lock();
  SendCommand(LCD_CLEAR_DISPLAY);
  Task::Delay(LCD_LONG_COMMAND_DELAY_MS);
  mutex->Unlock();
}

void Hd44780Display::CursorHome()
{
  mutex->Lock();
  SendCommand(LCD_CURSOR_HOME);
  Task::Delay(LCD_LONG_COMMAND_DELAY_MS);
  mutex->Unlock();
}

void Hd44780Display::SetCursor(uint8_t row, uint8_t column)
{
  if (row >= (sizeof(rowAddresses) / sizeof(rowAddresses[0])))
    row = 0;

  mutex->Lock();
  SendCommand(LCD_SET_DDRAM_ADDR | (uint8_t)(rowAddresses[row] + column));
  mutex->Unlock();
}

void Hd44780Display::WriteChar(char character)
{
  mutex->Lock();
  SendData((uint8_t)character);
  mutex->Unlock();
}

void Hd44780Display::WriteString(const char *text)
{
  mutex->Lock();
  while (*text)
    SendData((uint8_t)*text++);
  mutex->Unlock();
}

void Hd44780Display::SetDisplay(bool enabled)
{
  mutex->Lock();

  if (enabled)
    displayControl |= LCD_DISPLAY_ON;
  else
    displayControl &= ~LCD_DISPLAY_ON;

  ApplyDisplayControl();
  mutex->Unlock();
}

void Hd44780Display::SetCursorVisible(bool visible)
{
  mutex->Lock();

  if (visible)
    displayControl |= LCD_CURSOR_DISPLAY_ON;
  else
    displayControl &= ~LCD_CURSOR_DISPLAY_ON;

  ApplyDisplayControl();
  mutex->Unlock();
}

void Hd44780Display::SetCursorBlink(bool blinking)
{
  mutex->Lock();

  if (blinking)
    displayControl |= LCD_CURSOR_BLINK_ON;
  else
    displayControl &= ~LCD_CURSOR_BLINK_ON;

  ApplyDisplayControl();
  mutex->Unlock();
}

void Hd44780Display::ApplyDisplayControl()
{
  SendCommand(LCD_DISPLAY_CONTROL | displayControl);
}

void Hd44780Display::SendCommand(uint8_t command) { WriteByte(command, true); }

void Hd44780Display::SendData(uint8_t data) { WriteByte(data, false); }

void Hd44780Display::WriteByte(uint8_t data, bool isCommand)
{
  if (mode == ModeEnum::Mode8Bits)
  {
    WriteBits(data, isCommand);
  }
  else
  {
    // Four bit mode sends the high nibble first.
    WriteBits((uint8_t)((data >> 4) & 0x0F), isCommand);
    WriteBits((uint8_t)(data & 0x0F), isCommand);
  }

  DelayMicroseconds(LCD_COMMAND_DELAY_US);
}

void Hd44780Display::DelayMicroseconds(uint32_t microseconds)
{
  // The controller only needs a guaranteed minimum, so a short busy loop is
  // enough here and costs less than a context switch. Every wait in the
  // millisecond range goes through Task::Delay instead, which releases the CPU.
  volatile uint32_t cycles = ((SystemCoreClock / 1000000U) * microseconds) / 3U;

  while (cycles > 0)
    cycles--;
}
