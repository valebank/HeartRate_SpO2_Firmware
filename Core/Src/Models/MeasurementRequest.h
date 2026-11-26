#ifndef MODELS_MEASUREMENTREQUEST_H_
#define MODELS_MEASUREMENTREQUEST_H_

#include "../Services/Json/JsonWriter.h"
#include <stdint.h>

/**
 * Finished measurement posted to /measurement.
 *
 * Holds nothing but the two values, so it travels by copy through a queue,
 * which is how the task that measures hands it over to the one that has the
 * network without either of them waiting for the other.
 *
 * Example:
 *   MeasurementRequest measurement(72.0, 98.0);
 *   char body[MeasurementRequest::JsonMaxSize];
 *
 *   if (measurement.ToJson(body, sizeof(body))) { ... }
 */
class MeasurementRequest
{
public:
  /** Buffer size that holds any pair of values this measurement can carry. */
  static const uint32_t JsonMaxSize = 96;

  MeasurementRequest()
  {
    this->heartRate = 0.0;
    this->oxygenSaturation = 0.0;
  }

  /**
   * @param heartRate Beats per minute.
   * @param oxygenSaturation Saturation percentage.
   */
  MeasurementRequest(double heartRate, double oxygenSaturation)
  {
    this->heartRate = heartRate;
    this->oxygenSaturation = oxygenSaturation;
  }

  double GetHeartRate() const { return heartRate; }
  double GetOxygenSaturation() const { return oxygenSaturation; }

  /**
   * Lays the request out as JSON.
   *
   * @param buffer Where the body is written. Always null terminated.
   * @param bufferSize Capacity of the buffer, including the null terminator.
   *
   * @returns True when the whole body fitted.
   */
  bool ToJson(char *buffer, uint32_t bufferSize) const
  {
    JsonWriter writer(buffer, bufferSize);

    writer.BeginObject();
    writer.WriteNumber("heartRate", heartRate);
    writer.WriteNumber("oxygenSaturation", oxygenSaturation);
    writer.EndObject();

    return writer.IsValid();
  }

private:
  double heartRate;
  double oxygenSaturation;
};

#endif /* MODELS_MEASUREMENTREQUEST_H_ */
