#include "MAX30102.h"
#include "../../Interfaces/Communication/IMasterDeviceCommunication.h"

// Sensor registers.
static const uint8_t InterruptEnable1Register = 0x02;
static const uint8_t InterruptEnable2Register = 0x03;
static const uint8_t FifoWritePointerRegister = 0x04;
static const uint8_t FifoDataRegister = 0x07;
static const uint8_t FifoConfigurationRegister = 0x08;
static const uint8_t ModeConfigurationRegister = 0x09;
static const uint8_t SpO2ConfigurationRegister = 0x0A;
static const uint8_t Led1PulseAmplitudeRegister = 0x0C;
static const uint8_t Led2PulseAmplitudeRegister = 0x0D;
static const uint8_t PartIdRegister = 0xFF;

// Register values.
static const uint8_t SpO2Mode = 0x03;
static const uint8_t FifoRollover = 0x10;
static const uint8_t ExpectedPartId = 0x15;

// Amount of entries of the sensor internal buffer.
static const uint32_t FifoDepth = 32;

// Samples are 18 bits wide.
static const uint32_t SampleMask = 0x0003FFFF;

// Rates the sensor can take samples at, in hertz.
static const uint32_t sampleRates[] = {50, 100, 200, 400, 800, 1000, 1600, 3200};

// Amount of samples the sensor averages into a single one.
static const uint32_t sampleAverages[] = {1, 2, 4, 8, 16, 32};

MAX30102::MAX30102(IMasterDeviceCommunication *i2c,
                   uint8_t deviceAddress,
                   uint8_t ledCurrent,
                   SampleAverageEnum sampleAverage,
                   SampleRateEnum sampleRate,
                   PulseWidthEnum pulseWidth,
                   AdcRangeEnum adcRange,
                   uint32_t fingerThreshold)
    // The delivered rate is known from the configuration alone, so whoever
    // needs it does not have to wait for the sensor to be initialized.
    : Max3010xSensor(i2c, deviceAddress,
                     GetDeliveredRate(sampleAverage, sampleRate),
                     fingerThreshold,
                     BuildDevice(rawBuffer))
{
  this->ledCurrent = ledCurrent;
  this->sampleAverage = sampleAverage;
  this->sampleRateSetting = sampleRate;
  this->pulseWidth = pulseWidth;
  this->adcRange = adcRange;
}

bool MAX30102::ConfigureSampling()
{
  // The sensor has an output pin of its own that it pulls down when it has
  // something to say. That pin is not wired to the board, so it is told not to
  // use it: the samples are taken from its buffer instead, which holds over a
  // second of them. Nothing of the microcontroller is turned off here.
  if (!WriteRegister(InterruptEnable1Register, 0x00) ||
      !WriteRegister(InterruptEnable2Register, 0x00))
  {
    SetLastError("apagando avisos del sensor");
    return false;
  }

  // Averaging several samples into one lowers both the noise and the data rate.
  // The buffer keeps the newest samples when nobody reads it fast enough.
  if (!WriteRegister(FifoConfigurationRegister,
                     (uint8_t)(((uint32_t)sampleAverage << 5) | FifoRollover)))
  {
    SetLastError("configurando el buffer");
    return false;
  }

  if (!WriteRegister(SpO2ConfigurationRegister,
                     (uint8_t)(((uint32_t)adcRange << 5) |
                               ((uint32_t)sampleRateSetting << 2) |
                               (uint32_t)pulseWidth)))
  {
    SetLastError("configurando el muestreo");
    return false;
  }

  // Both leds are needed: the red one measures the oxygen saturation and the
  // infrared one measures the pulse.
  if (!WriteRegister(Led1PulseAmplitudeRegister, ledCurrent) ||
      !WriteRegister(Led2PulseAmplitudeRegister, ledCurrent))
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

void MAX30102::DecodeSample(const uint8_t *raw, SampleStruct &sample) const
{
  // Every sample carries the red reading first and the infrared one after it,
  // both as three bytes with the most significant one first.
  sample.red = (((uint32_t)raw[0] << 16) | ((uint32_t)raw[1] << 8) | (uint32_t)raw[2]) & SampleMask;
  sample.infrared = (((uint32_t)raw[3] << 16) | ((uint32_t)raw[4] << 8) | (uint32_t)raw[5]) & SampleMask;
}

Max3010xSensor::DeviceStruct MAX30102::BuildDevice(uint8_t *readBuffer)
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

uint32_t MAX30102::GetDeliveredRate(SampleAverageEnum sampleAverage, SampleRateEnum sampleRate)
{
  return sampleRates[(uint32_t)sampleRate] / sampleAverages[(uint32_t)sampleAverage];
}
