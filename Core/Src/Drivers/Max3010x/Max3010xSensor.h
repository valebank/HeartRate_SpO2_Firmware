#ifndef MAX3010XSENSOR_H_
#define MAX3010XSENSOR_H_

#include "../../Interfaces/Communication/IMasterDeviceCommunication.h"
#include "../../Interfaces/Sensors/IPulseSensor.h"
#include <stdint.h>

class IMutex;

/**
 * Base of the drivers of the MAX3010x pulse oximetry and heart rate sensors,
 * connected through an I2C bus.
 *
 * Every sensor of the family is used the same way: it answers with its own
 * identity, it is reset before being configured, it samples on its own into a
 * circular buffer, it tells how much of that buffer is waiting through three
 * consecutive pointer registers, and it hands the samples over as repeated
 * reads of a single register. All of that lives here.
 *
 * What each sensor has to be told to start sampling, and how the bytes it
 * stores are laid out, is what changes between them, and it is what a driver
 * of the family has to provide.
 *
 * Every method blocks the calling task only while the bus transfer lasts,
 * waiting on the driver of the bus instead of polling it. The sensor keeps the
 * samples it takes in its own buffer, which holds about a second of them, so
 * the task reading them just has to come back often enough.
 *
 * Thread-safe: the sensor is serialised on itself, on top of the bus being
 * serialised on its own.
 */
class Max3010xSensor : public IPulseSensor
{
public:
  ~Max3010xSensor() override;

  bool Initialize() override;
  uint32_t GetSampleRate() const override;
  uint32_t GetFingerThreshold() const override;
  uint32_t ReadSamples(SampleStruct *samples, uint32_t maxSamples) override;
  bool HasError() const override;
  const char *GetErrorText() const override;

protected:
  /** What tells one sensor of the family from another, as far as this class cares. */
  struct DeviceStruct
  {
    /** Register holding the identity of the sensor. */
    uint8_t partIdRegister;

    /** Value that register answers with on the sensor a driver expects. */
    uint8_t expectedPartId;

    /** Register the operating mode, and the reset bit, live in. */
    uint8_t modeRegister;

    /**
     * First of the three consecutive registers describing the buffer: the
     * write pointer, the overflow counter and the read pointer, in that order.
     */
    uint8_t fifoPointerRegister;

    /** Register the stored samples are read from. */
    uint8_t fifoDataRegister;

    /** Amount of samples the buffer of the sensor holds. */
    uint32_t fifoDepth;

    /** Bytes a single sample takes. */
    uint32_t sampleLength;

    /** Where the samples are laid out while they are read, owned by the driver. */
    uint8_t *readBuffer;

    /** Bytes that buffer holds, which is what bounds a single transfer. */
    uint32_t readBufferSize;
  };

  /** Bit that asks for a reset, and stays on until the sensor is done with it. */
  static const uint8_t ResetMask = 0x40;

  /**
   * @param i2c The bus the sensor is connected to.
   * @param deviceAddress The address of the sensor on that bus.
   * @param sampleRate Samples per second the configuration of the driver delivers.
   * @param fingerThreshold Reading below which the sensor is taken as uncovered.
   * @param device What tells this sensor from the rest of the family.
   */
  Max3010xSensor(IMasterDeviceCommunication *i2c,
                 uint8_t deviceAddress,
                 uint32_t sampleRate,
                 uint32_t fingerThreshold,
                 const DeviceStruct &device);

  /**
   * Writes everything that makes the sensor start sampling: its interrupts,
   * its buffer, its sampling and its leds, and the mode that turns it on.
   *
   * Called on a sensor that already answered with the expected identity and
   * was just reset, and before its buffer is emptied, so a driver only has to
   * write its own registers. The step that failed is to be reported with
   * SetLastError().
   *
   * @returns True if the sensor took the whole configuration. False otherwise.
   */
  virtual bool ConfigureSampling() = 0;

  /**
   * Turns the bytes of a single stored sample into the readings it carries.
   *
   * @param raw The bytes of one sample, as many as the sensor stores per sample.
   * @param sample Where the readings of that sample are written.
   */
  virtual void DecodeSample(const uint8_t *raw, SampleStruct &sample) const = 0;

  /**
   * Writes a single register of the sensor, taking note of how it went.
   *
   * @returns True if the sensor acknowledged the transfer. False otherwise.
   */
  bool WriteRegister(uint8_t registerAddress, uint8_t value);

  /**
   * Reads consecutive registers of the sensor, taking note of how it went.
   *
   * @returns True if the sensor answered the whole transfer. False otherwise.
   */
  bool ReadRegister(uint8_t registerAddress, void *buffer, uint32_t size);

  /**
   * Takes note of the step the configuration could not get past, together with
   * the reason the last transfer gave.
   *
   * @param step What was being done, as in "encendiendo los leds".
   */
  void SetLastError(const char *step);

private:
  /** Room the reason of a failed configuration is laid out in. */
  static const uint32_t ErrorTextSize = 48;

  /**
   * Silence after which a sensor that still answers is taken as broken.
   *
   * The sensor samples on its own and never stops while it is configured, so
   * a buffer that stays empty for far longer than its own rate allows does not
   * mean there is nothing to read: it means the sensor is no longer sampling.
   */
  static const uint32_t SilenceTimeoutMs = 1000;

  IMasterDeviceCommunication *i2c;
  IMutex *mutex;
  uint8_t deviceAddress;
  DeviceStruct device;

  /** Samples a single transfer can hold, which is what the read buffer allows. */
  uint32_t maxSamplesPerRead;

  uint32_t sampleRate;
  uint32_t fingerThreshold;
  volatile uint32_t failures;
  volatile bool initialized;

  /** How the last transfer of this sensor ended. */
  IMasterDeviceCommunication::ResultEnum lastResult;

  /** When the sensor last had a sample waiting to be read. */
  uint32_t lastSampleMs;

  /** Why the last configuration attempt did not go through. Empty when it did. */
  char lastError[ErrorTextSize];

  /** Checks that the sensor is there, resets it and writes the configuration. */
  bool Configure();
  /** Checks that what answers on the bus is the sensor the driver expects. */
  bool CheckPartId();
  /** Restores the factory configuration of the sensor and waits for it. */
  bool Reset();
  /** Waits until the sensor finishes the reset it was asked for. */
  bool WaitForReset();
  /** Starts the sensor buffer over, leaving it empty. */
  bool ClearFifo();
  /** Reads the buffer pointers to know how many samples are waiting. */
  uint32_t GetAvailableSamples();
  /** Reports a sensor that answers but stopped delivering samples. */
  void CheckForSilence();
  /** Takes note of how the last transfer went, to tell an unplugged sensor. */
  void RegisterResult(bool succeeded);
};

#endif /* MAX3010XSENSOR_H_ */
