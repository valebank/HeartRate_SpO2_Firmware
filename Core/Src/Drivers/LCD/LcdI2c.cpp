#include "LcdI2c.h"
#include "../../Interfaces/FreeRTOS/IMutex.h"

// Pins of the expander, as the backpack wires them to the controller. The
// read/write one is never raised: the controller is only ever written to.
static const uint8_t RegisterSelectBit = 0x01;
static const uint8_t EnableBit = 0x04;
static const uint8_t BacklightBit = 0x08;

// Position the nibble takes in the byte, because the backpack wires D4 to D7
// to the four upper outputs.
static const uint8_t DataShift = 4;

// A transfer is three bytes long and the bus runs at 100 kHz, so it is over in
// well under a millisecond. The timeout is only there to bound how long a
// write takes when the module is not plugged in: a whole screen is made of
// dozens of them, and the default timeout would hold the task for seconds.
static const uint32_t TransferTimeoutMs = 10;

LcdI2c::LcdI2c(IMasterDeviceCommunication *bus, uint8_t deviceAddress, bool backlightOn)
    : Hd44780Display(ModeEnum::Mode4Bits)
{
  this->bus = bus;
  this->deviceAddress = deviceAddress;
  this->backlightOn = backlightOn;
  this->lastResult = IMasterDeviceCommunication::ResultEnum::Success;
}

LcdI2c::~LcdI2c() {}

void LcdI2c::SetBacklight(bool enabled)
{
  mutex->Lock();

  backlightOn = enabled;

  // The outputs only change when the expander is written to, so the new state
  // is pushed right away instead of waiting for the next character. Writing
  // the idle state is harmless at any time: it only lowers lines that are
  // already low between transfers.
  WriteIdleState();

  mutex->Unlock();
}

IMasterDeviceCommunication::ResultEnum LcdI2c::GetLastResult() const { return lastResult; }

void LcdI2c::ResetBus() { WriteIdleState(); }

void LcdI2c::WriteIdleState()
{
  uint8_t output = BuildOutput(0x00, true);
  lastResult = bus->Send(deviceAddress, &output, sizeof(output), TransferTimeoutMs);
}

void LcdI2c::WriteBits(uint8_t bits, bool isCommand)
{
  uint8_t output = BuildOutput(bits, isCommand);

  // The controller reads the bus on the falling edge of the enable line, so
  // the three states go out back to back: the expander latches each byte as it
  // arrives, and the whole pulse is a single transfer nothing can interrupt.
  const uint8_t pulse[] = {output, (uint8_t)(output | EnableBit), output};

  lastResult = bus->Send(deviceAddress, pulse, sizeof(pulse), TransferTimeoutMs);
}

uint8_t LcdI2c::BuildOutput(uint8_t bits, bool isCommand) const
{
  uint8_t output = (uint8_t)((bits & 0x0F) << DataShift);

  if (!isCommand)
    output |= RegisterSelectBit;

  if (backlightOn)
    output |= BacklightBit;

  return output;
}
