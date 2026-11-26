#include "MAX30100.h"
#include "../../Interfaces/Communication/IMasterDeviceCommunication.h"

// Sensor registers.
static const uint8_t InterruptStatusRegister = 0x00;
static const uint8_t InterruptEnableRegister = 0x01;
static const uint8_t FifoWritePointerRegister = 0x02;
static const uint8_t FifoDataRegister = 0x05;
static const uint8_t ModeConfigurationRegister = 0x06;
static const uint8_t SpO2ConfigurationRegister = 0x07;
static const uint8_t LedConfigurationRegister = 0x09;
static const uint8_t PartIdRegister = 0xFF;

// Register values.
static const uint8_t SpO2Mode = 0x03;
static const uint8_t HighResolution = 0x40;
static const uint8_t ExpectedPartId = 0x11;

// Amount of entries of the sensor internal buffer.
static const uint32_t FifoDepth = 16;

// Rates the sensor can take samples at, in hertz. It does not average them, so
// it also delivers at these rates.
static const uint32_t sampleRates[] = {50, 100, 167, 200, 400, 600, 800, 1000};

MAX30100::MAX30100(IMasterDeviceCommunication *i2c,
                   uint8_t deviceAddress,
                   LedCurrentEnum redCurrent,
                   LedCurrentEnum infraredCurrent,
                   SampleRateEnum sampleRate,
                   PulseWidthEnum pulseWidth,
                   bool highResolution,
                   uint32_t fingerThreshold)
    // The delivered rate is known from the configuration alone, so whoever
    // needs it does not have to wait for the sensor to be initialized.
    : Max3010xSensor(i2c, deviceAddress,
                     GetDeliveredRate(sampleRate),
                     fingerThreshold,
                     BuildDevice(rawBuffer))
{
  this->redCurrent = redCurrent;
  this->infraredCurrent = infraredCurrent;
  this->sampleRateSetting = sampleRate;
  this->pulseWidth = pulseWidth;
  this->highResolution = highResolution;
}

bool MAX30100::ConfigureSampling()
{
  // The sensor has an output pin of its own that it pulls down when it has
  // something to say. That pin is not wired to the board, so it is told not to
  // use it: the samples are taken from its buffer instead. Nothing of the
  // microcontroller is turned off here.
  //
  // The reset also leaves the sensor announcing that it just powered up, and
  // that announcement is only taken back by reading it, which is what keeps
  // that pin of the module from staying down for good.
  uint8_t interruptStatus = 0;

  if (!WriteRegister(InterruptEnableRegister, 0x00) ||
      !ReadRegister(InterruptStatusRegister, &interruptStatus, 1))
  {
    SetLastError("apagando avisos del sensor");
    return false;
  }

  // The sensor cannot take every combination of rate and pulse width, because
  // both leds have to be pulsed inside the time between samples. A refused
  // combination is answered normally and simply not applied, so it does not
  // show up here: it shows up as readings that never move.
  if (!WriteRegister(SpO2ConfigurationRegister,
                     (uint8_t)((highResolution ? HighResolution : 0x00) |
                               ((uint32_t)sampleRateSetting << 2) |
                               (uint32_t)pulseWidth)))
  {
    SetLastError("configurando el muestreo");
    return false;
  }

  // Both leds are needed: the red one measures the oxygen saturation and the
  // infrared one measures the pulse. Unlike the MAX30102, this sensor keeps
  // both currents in a single register, four bits each.
  if (!WriteRegister(LedConfigurationRegister,
                     (uint8_t)(((uint32_t)redCurrent << 4) | (uint32_t)infraredCurrent)))
  {
    SetLastError("encendiendo los leds");
    return false;
  }

  if (!WriteRegister(ModeConfigurationRegister, SpO2Mode))
  {
    SetLastError("entrando en modo SpO2");
    return false;
  }

  return true;
}

void MAX30100::DecodeSample(const uint8_t *raw, SampleStruct &sample) const
{
  // Every sample carries the infrared reading first and the red one after it,
  // both as two bytes with the most significant one first. That is the reverse
  // of the order the MAX30102 uses, and reading it the wrong way around swaps
  // the pulse with the saturation instead of failing.
  sample.infrared = ((uint32_t)raw[0] << 8) | (uint32_t)raw[1];
  sample.red = ((uint32_t)raw[2] << 8) | (uint32_t)raw[3];
}

Max3010xSensor::DeviceStruct MAX30100::BuildDevice(uint8_t *readBuffer)
{
  DeviceStruct device;

  device.partIdRegister = PartIdRegister;
  device.expectedPartId = ExpectedPartId;
  device.modeRegister = ModeConfigurationRegister;
  device.fifoPointerRegister = FifoWritePointerRegister;
  device.fifoDataRegister = FifoDataRegister;
  device.fifoDepth = FifoDepth;
  device.sampleLength = SampleLength;
  device.readBuffer = readBuffer;
  device.readBufferSize = SamplesPerRead * SampleLength;

  return device;
}

uint32_t MAX30100::GetDeliveredRate(SampleRateEnum sampleRate)
{
  return sampleRates[(uint32_t)sampleRate];
}
