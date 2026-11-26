#ifndef IPULSESENSOR_H_
#define IPULSESENSOR_H_

#include <stdint.h>

/**
 * Interface to manage a photoplethysmography sensor, which measures how much
 * red and infrared light a finger reflects.
 *
 * The samples it delivers are raw light readings. Turning them into a heart
 * rate or an oxygen saturation is not part of the sensor responsibility.
 *
 * Implementations are blocking and thread-safe: ReadSamples() takes whatever
 * the sensor has ready in a single bus transfer and returns, so the task that
 * calls it is free to sleep until the next batch is worth reading.
 */
class IPulseSensor
{
public:
  /** A single reading of both leds, taken at the same instant. */
  struct SampleStruct
  {
    uint32_t red;
    uint32_t infrared;
  };

  virtual ~IPulseSensor() {}

  /**
   * Resets the sensor and applies its configuration.
   *
   * Must be called from a task, because the startup sequence needs timed
   * waits, and before any sample is read.
   *
   * @returns True if the sensor answered and was configured. False otherwise.
   */
  virtual bool Initialize() = 0;

  /**
   * Gets the amount of samples the sensor delivers per second.
   *
   * Known from the configuration, so it can be read before Initialize().
   *
   * @returns The sample rate in hertz.
   */
  virtual uint32_t GetSampleRate() const = 0;

  /**
   * Gets the infrared reading below which the sensor is taken as uncovered.
   *
   * Sensors do not share a scale: how large a reading of the same light is
   * depends on how many bits the sensor stores it in and how hard it drives
   * its leds, so the level that tells a finger from the air belongs to the
   * sensor and not to whoever measures with it.
   *
   * Known from the configuration, so it can be read before Initialize().
   *
   * @returns The infrared reading a covered sensor stays above.
   */
  virtual uint32_t GetFingerThreshold() const = 0;

  /**
   * Takes the samples the sensor has ready, without waiting for new ones.
   *
   * Blocks the calling task only while the transfer lasts.
   *
   * @param samples Where the read samples are written, oldest one first.
   * @param maxSamples Room available in the given buffer.
   *
   * @returns The amount of samples written, which is zero when the sensor has
   *          nothing ready or the transfer failed.
   */
  virtual uint32_t ReadSamples(SampleStruct *samples, uint32_t maxSamples) = 0;

  /**
   * Gets if the sensor stopped answering.
   *
   * @returns True if the sensor is not responding. False otherwise.
   */
  virtual bool HasError() const = 0;

  /**
   * Gets a short text saying why the sensor is not usable.
   *
   * Meant for diagnostics: a sensor that nobody acknowledges on the bus, one
   * answering with an identity that does not match, and one that refused part
   * of its configuration all read as an error, and they are not fixed the same
   * way.
   *
   * @returns The reason of the last failure, or an empty text when the sensor
   *          is working or the implementation does not report one.
   */
  virtual const char *GetErrorText() const { return ""; }
};

#endif /* IPULSESENSOR_H_ */
