#include "LCD.h"

// Time the enable line has to stay in each state for the controller to read
// the bus.
#define LCD_ENABLE_PULSE_US 2

LCD::LCD(IPin *registerSelect, IPin *readWrite, IPin *enable,
         IPin *const dataPins[DataPinCount], ModeEnum mode)
    : Hd44780Display(mode)
{
  this->registerSelect = registerSelect;
  this->readWrite = readWrite;
  this->enable = enable;

  for (uint8_t i = 0; i < DataPinCount; i++)
    this->dataPins[i] = dataPins[i];
}

LCD::~LCD() {}

void LCD::ResetBus()
{
  registerSelect->Clear();

  if (readWrite != nullptr)
    readWrite->Clear();

  enable->Clear();

  for (uint8_t i = 0; i < DataPinCount; i++)
  {
    if (dataPins[i] != nullptr)
      dataPins[i]->Clear();
  }
}

void LCD::WriteBits(uint8_t bits, bool isCommand)
{
  if (isCommand)
    registerSelect->Clear();
  else
    registerSelect->Set();

  if (readWrite != nullptr)
    readWrite->Clear();

  // Four bit mode only carries data on D4 to D7, so its nibbles start at the
  // fifth pin. Eight bit mode uses every line, D0 first.
  uint8_t count = (mode == ModeEnum::Mode8Bits) ? DataPinCount : 4;
  uint8_t firstPin = (mode == ModeEnum::Mode8Bits) ? 0 : 4;

  for (uint8_t i = 0; i < count; i++)
  {
    if (bits & (1 << i))
      dataPins[firstPin + i]->Set();
    else
      dataPins[firstPin + i]->Clear();
  }

  PulseEnable();
}

void LCD::PulseEnable()
{
  enable->Clear();
  DelayMicroseconds(LCD_ENABLE_PULSE_US);
  enable->Set();
  DelayMicroseconds(LCD_ENABLE_PULSE_US);
  enable->Clear();
  DelayMicroseconds(LCD_ENABLE_PULSE_US);
}
