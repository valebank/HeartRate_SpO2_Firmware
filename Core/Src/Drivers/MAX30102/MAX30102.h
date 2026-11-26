#ifndef MAX30102_H_
#define MAX30102_H_

#include "../Max3010x/Max3010xSensor.h"
#include <stdint.h>

/**
 * Amount of samples taken from the sensor on a single transfer.
 * Each sample is six bytes long, and they are all read at once, so the value
 * sets both the size of the internal buffer and the length of the transfer.
 */
#ifndef MAX30102_SAMPLES_PER_READ
#define MAX30102_SAMPLES_PER_READ 8
#endif

class IMasterDeviceCommunication;

/**
 * Driver for the MAX30102 pulse oximetry and heart rate sensor, connected
 * through an I2C bus.
 *
 * Only what is particular to this sensor lives here: the registers that make
 * it start sampling, and the way it stores the samples, which are eighteen
 * bits per led with the red one first. Reading them, and everything that is
 * shared with the rest of the family, belongs to Max3010xSensor.
 *
 * Thread-safe: the sensor is serialised on itself, on top of the bus being
 * serialised on its own.
 *
 * Typical usage, from a task:
 *   MAX30102 sensor(&i2c);
 *   sensor.Initialize();
 *
 *   IPulseSensor::SampleStruct samples[MAX30102_SAMPLES_PER_READ];
 *   uint32_t count = sensor.ReadSamples(samples, MAX30102_SAMPLES_PER_READ);
 */
class MAX30102 : public Max3010xSensor
{
public:
  /** Amount of consecutive samples the sensor averages before storing one. */
  enum class SampleAverageEnum
  {
    Average1,
    Average2,
    Average4,
    Average8,
    Average16,
    Average32
  };

  /** Rate at which the sensor takes samples, before averaging them. */
  enum class SampleRateEnum
  {
    Rate50Hz,
    Rate100Hz,
    Rate200Hz,
    Rate400Hz,
    Rate800Hz,
    Rate1000Hz,
    Rate1600Hz,
    Rate3200Hz
  };

  /** Time the leds stay on for each sample. Longer pulses give more resolution. */
  enum class PulseWidthEnum
  {
    Width69us,
    Width118us,
    Width215us,
    Width411us
  };

  /** Full scale of the light to current converter. */
  enum class AdcRangeEnum
  {
    Range2048nA,
    Range4096nA,
    Range8192nA,
    Range16384nA
  };

  /** Address every MAX30102 answers to. It cannot be changed. */
  static const uint8_t DefaultDeviceAddress = 0x57;

  /** Samples taken on a single transfer, and room a read buffer should have. */
  static const uint32_t SamplesPerRead = MAX30102_SAMPLES_PER_READ;

  /**
   * Infrared reading below which the sensor is taken as uncovered.
   * The samples are eighteen bits wide, so this is about a fifth of what the
   * sensor can read at most.
   */
  static const uint32_t DefaultFingerThreshold = 50000;

  /**
   * @param i2c The bus the sensor is connected to.
   * @param deviceAddress The address of the sensor on that bus.
   * @param ledCurrent Current of both leds, where 0 is off and 255 is about 50 mA.
   * @param sampleAverage Amount of samples averaged by the sensor into a single one.
   * @param sampleRate Rate at which the sensor takes samples, before averaging them.
   * @param pulseWidth Time the leds stay on for each sample.
   * @param adcRange Full scale of the light to current converter.
   * @param fingerThreshold Infrared reading below which the sensor is considered uncovered.
   */
  MAX30102(IMasterDeviceCommunication *i2c,
           uint8_t deviceAddress = DefaultDeviceAddress,
           uint8_t ledCurrent = 60,
           SampleAverageEnum sampleAverage = SampleAverageEnum::Average4,
           SampleRateEnum sampleRate = SampleRateEnum::Rate100Hz,
           PulseWidthEnum pulseWidth = PulseWidthEnum::Width411us,
           AdcRangeEnum adcRange = AdcRangeEnum::Range4096nA,
           uint32_t fingerThreshold = DefaultFingerThreshold);

protected:
  bool ConfigureSampling() override;
  void DecodeSample(const uint8_t *raw, SampleStruct &sample) const override;

private:
  /** Bytes each sample takes: three for the red led and three for the infrared one. */
  static const uint32_t SampleLength = 6;

  uint8_t ledCurrent;
  SampleAverageEnum sampleAverage;
  SampleRateEnum sampleRateSetting;
  PulseWidthEnum pulseWidth;
  AdcRangeEnum adcRange;

  uint8_t rawBuffer[SamplesPerRead * SampleLength];

  /** Describes this sensor to the shared part of the driver. */
  static DeviceStruct BuildDevice(uint8_t *readBuffer);

  /** Gets the rate the given configuration ends up delivering, in hertz. */
  static uint32_t GetDeliveredRate(SampleAverageEnum sampleAverage, SampleRateEnum sampleRate);
};

#endif /* MAX30102_H_ */
