#ifndef MAX30100_H_
#define MAX30100_H_

#include "../Max3010x/Max3010xSensor.h"
#include <stdint.h>

/**
 * Amount of samples taken from the sensor on a single transfer.
 * Each sample is four bytes long, and they are all read at once, so the value
 * sets both the size of the internal buffer and the length of the transfer.
 * The sensor only holds sixteen of them, so asking for more is pointless.
 */
#ifndef MAX30100_SAMPLES_PER_READ
#define MAX30100_SAMPLES_PER_READ 8
#endif

class IMasterDeviceCommunication;

/**
 * Driver for the MAX30100 pulse oximetry and heart rate sensor, connected
 * through an I2C bus.
 *
 * Only what is particular to this sensor lives here: the registers that make
 * it start sampling, and the way it stores the samples, which are sixteen bits
 * per led with the infrared one first. Reading them, and everything that is
 * shared with the rest of the family, belongs to Max3010xSensor.
 *
 * Two things separate it from its bigger brother, the MAX30102, and both are
 * worth knowing before choosing a configuration:
 *
 * - It does not average samples on its own, so the rate it is configured at is
 *   the rate it delivers, and the noise of every single sample comes with it.
 * - Its buffer holds sixteen samples and, once it is full, the samples that
 *   arrive are lost instead of replacing the oldest ones. At 100 Hz that is a
 *   buffer that fills up in about a sixth of a second, which is how often the
 *   task reading it has to come back at the very least.
 *
 * The sensor also refuses part of the combinations of sample rate and pulse
 * width, because both leds have to fit inside the time between samples. The
 * default configuration is one of the combinations it takes.
 *
 * Thread-safe: the sensor is serialised on itself, on top of the bus being
 * serialised on its own.
 *
 * Typical usage, from a task:
 *   MAX30100 sensor(&i2c);
 *   sensor.Initialize();
 *
 *   IPulseSensor::SampleStruct samples[MAX30100_SAMPLES_PER_READ];
 *   uint32_t count = sensor.ReadSamples(samples, MAX30100_SAMPLES_PER_READ);
 */
class MAX30100 : public Max3010xSensor
{
public:
  /** Rate at which the sensor takes samples, which is also the rate it delivers. */
  enum class SampleRateEnum
  {
    Rate50Hz,
    Rate100Hz,
    Rate167Hz,
    Rate200Hz,
    Rate400Hz,
    Rate600Hz,
    Rate800Hz,
    Rate1000Hz
  };

  /**
   * Time the leds stay on for each sample, which is what bounds the resolution
   * of the reading: 200 us give 13 bits and every step doubling it adds one,
   * up to the 16 bits of the longest pulse.
   */
  enum class PulseWidthEnum
  {
    Width200us,
    Width400us,
    Width800us,
    Width1600us
  };

  /**
   * Current a led is driven with. More current reaches deeper into the finger
   * and comes back as a larger reading, at the cost of the same current.
   */
  enum class LedCurrentEnum
  {
    Current0uA,
    Current4400uA,
    Current7600uA,
    Current11000uA,
    Current14200uA,
    Current17400uA,
    Current20800uA,
    Current24000uA,
    Current27100uA,
    Current30600uA,
    Current33800uA,
    Current37000uA,
    Current40200uA,
    Current43600uA,
    Current46800uA,
    Current50000uA
  };

  /** Address every MAX30100 answers to. It cannot be changed. */
  static const uint8_t DefaultDeviceAddress = 0x57;

  /** Samples taken on a single transfer, and room a read buffer should have. */
  static const uint32_t SamplesPerRead = MAX30100_SAMPLES_PER_READ;

  /**
   * Infrared reading below which the sensor is taken as uncovered.
   * The samples are sixteen bits wide, so this is about a fifth of what the
   * sensor can read at most, the same part of the scale the MAX30102 uses.
   */
  static const uint32_t DefaultFingerThreshold = 12500;

  /**
   * @param i2c The bus the sensor is connected to.
   * @param deviceAddress The address of the sensor on that bus.
   * @param redCurrent Current the red led is driven with.
   * @param infraredCurrent Current the infrared led is driven with.
   * @param sampleRate Rate at which the sensor takes samples.
   * @param pulseWidth Time the leds stay on for each sample.
   * @param highResolution True to store the whole reading, which needs the longest pulse.
   * @param fingerThreshold Infrared reading below which the sensor is considered uncovered.
   */
  MAX30100(IMasterDeviceCommunication *i2c,
           uint8_t deviceAddress = DefaultDeviceAddress,
           LedCurrentEnum redCurrent = LedCurrentEnum::Current11000uA,
           LedCurrentEnum infraredCurrent = LedCurrentEnum::Current11000uA,
           SampleRateEnum sampleRate = SampleRateEnum::Rate100Hz,
           PulseWidthEnum pulseWidth = PulseWidthEnum::Width1600us,
           bool highResolution = true,
           uint32_t fingerThreshold = DefaultFingerThreshold);

protected:
  bool ConfigureSampling() override;
  void DecodeSample(const uint8_t *raw, SampleStruct &sample) const override;

private:
  /** Bytes each sample takes: two for the infrared led and two for the red one. */
  static const uint32_t SampleLength = 4;

  LedCurrentEnum redCurrent;
  LedCurrentEnum infraredCurrent;
  SampleRateEnum sampleRateSetting;
  PulseWidthEnum pulseWidth;
  bool highResolution;

  uint8_t rawBuffer[SamplesPerRead * SampleLength];

  /** Describes this sensor to the shared part of the driver. */
  static DeviceStruct BuildDevice(uint8_t *readBuffer);

  /** Gets the rate the given configuration ends up delivering, in hertz. */
  static uint32_t GetDeliveredRate(SampleRateEnum sampleRate);
};

#endif /* MAX30100_H_ */
