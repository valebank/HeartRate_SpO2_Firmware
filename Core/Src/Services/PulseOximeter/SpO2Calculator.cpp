#include "SpO2Calculator.h"
#include <math.h>

// Shortest window that can hold a heart beat at the lowest expected heart rate.
#define SPO2_MINIMUM_WINDOW_SIZE 25
// Time, in milliseconds, the readings are averaged over to attenuate the noise
// of the sensor, and the fewest samples that are still an average.
#define SPO2_SMOOTHING_MS 50
#define SPO2_MINIMUM_SMOOTHING_LENGTH 3
// Time the readings are averaged over before the saturation is measured out of
// them. Longer than the one the beats are found with, because what is measured
// here is the shape of the whole window and not where each beat sits, and the
// noise left in it is what pulls the saturation away from where it is.
#define SPO2_RATIO_SMOOTHING_MS 150

// Part of a typical beat of the window that a peak has to reach to be taken
// as a beat as well.
#define SPO2_PULSE_THRESHOLD_FRACTION 0.5f
// Part of the steady light, in thousandths, that has to belong to the beat for
// the window to be taken as a finger. A finger takes about ten of them; a
// sensor with nothing on it only leaves the noise of its own converter, which
// is an order of magnitude smaller once the drift of the light is gone.
#define SPO2_MINIMUM_PULSATION 1.0f
// Times the beat has to be larger than the noise left in the pulse signal to
// be taken as a beat. The highest peak noise alone reaches along a whole
// window stays around three of them.
#define SPO2_MINIMUM_SIGNAL_TO_NOISE 4.0f
// Mean bend of three consecutive readings of pure noise, as a part of how far
// that noise strays from its mean.
#define SPO2_NOISE_MEAN_BEND 1.954f

// Values outside these limits are not physiologically plausible.
#define SPO2_MINIMUM_HEART_RATE 40
#define SPO2_MAXIMUM_HEART_RATE 180
#define SPO2_MINIMUM_SATURATION 70.0f
#define SPO2_MAXIMUM_SATURATION 100.0f

// Empirical relation between the red to infrared absorption ratio and the
// oxygen saturation, taken from the MAX30102 application note.
static const float spO2QuadraticTerm = -45.060f;
static const float spO2LinearTerm = 30.354f;
static const float spO2ConstantTerm = 94.845f;

SpO2Calculator::SpO2Calculator(uint32_t sampleRate)
{
  this->sampleRate = sampleRate;

  // Every beat is followed by a smaller bump, the one the blood makes on its
  // way back, and counting it as a beat of its own is what doubles the heart
  // rate. It arrives long before the next beat can, so the fastest heart rate
  // worth believing is what separates one from the other.
  //
  // How many samples away that is depends on how fast the sensor samples, so
  // a fixed amount of samples only works at the rate it was measured at: the
  // same distance is a fifth of a second at 25 Hz and a twentieth at 100 Hz.
  minimumPulseDistance = sampleRate > 0 ? (sampleRate * 60) / SPO2_MAXIMUM_HEART_RATE : 1;

  if (minimumPulseDistance < 1)
    minimumPulseDistance = 1;

  // The steady light is measured over a second, which holds a whole beat at
  // any rate worth measuring. Anything shorter would follow the beats instead
  // of the light they ride on, and taking it away would take the beats away
  // with it. Anything longer stops fitting inside the window.
  baselineLength = sampleRate > 0 ? sampleRate : SPO2_MAX_WINDOW_SIZE;

  // The noise is averaged over a fixed time as well. The MAX30102 averages
  // four readings of its own into every sample and delivers 25 of them per
  // second, where three samples are already more than a tenth of a second and
  // any more start rounding the beats off. The MAX30100 averages nothing and
  // delivers 100 per second, where the same three samples leave most of its
  // noise in, and that noise is what buries the beat of the red led.
  //
  // It is kept odd, so the average has a sample in its middle and a beat found
  // in it can be told which reading it belongs to.
  smoothingLength = GetSmoothingLength(SPO2_SMOOTHING_MS);
  ratioSmoothingLength = GetSmoothingLength(SPO2_RATIO_SMOOTHING_MS);
}

uint32_t SpO2Calculator::GetSmoothingLength(uint32_t milliseconds) const
{
  uint32_t samples = (sampleRate * milliseconds) / 1000;

  if (samples < SPO2_MINIMUM_SMOOTHING_LENGTH)
    samples = SPO2_MINIMUM_SMOOTHING_LENGTH;

  if (samples % 2 == 0)
    samples++;

  return samples;
}

SpO2Calculator::ResultStruct SpO2Calculator::Calculate(const uint32_t *red, const uint32_t *infrared, uint32_t length)
{
  ResultStruct result = {0, 0, false, false, false};

  if (red == nullptr || infrared == nullptr || sampleRate == 0 ||
      length < SPO2_MINIMUM_WINDOW_SIZE || length > SPO2_MAX_WINDOW_SIZE ||
      length <= smoothingLength || length <= ratioSmoothingLength)
    return result;

  uint32_t pulseLength = BuildPulseSignal(infrared, length, smoothingLength, pulseSignal);

  // Whether there is a beat at all is asked before anything is measured out of
  // it. A window that does not pulsate is not a finger, and looking for beats
  // in it only finds noise that happens to have peaks, which is exactly what
  // a heart rate must never be made of.
  float amplitude = GetPulseAmplitude(pulseLength);
  float minimumHeight = GetMinimumPulseHeight(infrared, length);

  result.pulseFound = minimumHeight > 0.0f && amplitude >= minimumHeight;

  if (!result.pulseFound)
    return result;

  // Every peak that stands out of the noise is a candidate, and only then is
  // it decided how large a beat has to be, out of the candidates themselves.
  uint32_t pulseCount = FindPulses(pulseLength, minimumHeight);
  pulseCount = KeepBeats(pulseCount, minimumHeight);

  // Heart rate: how often the located beats repeat.
  int32_t heartRate = CalculateHeartRate(pulseCount);

  if (heartRate >= SPO2_MINIMUM_HEART_RATE && heartRate <= SPO2_MAXIMUM_HEART_RATE)
  {
    result.heartRate = heartRate;
    result.heartRateValid = true;
  }

  // Oxygen saturation: how much light each led loses with the beats. It is
  // only asked of a window where beats were actually found.
  if (pulseCount < 2)
    return result;

  // The beats were already found, so the infrared signal is free to be built
  // again with the smoothing the saturation is measured with. Both leds go
  // through exactly the same filter, which leaves how much one moves against
  // the other untouched and only takes noise away.
  uint32_t ratioLength = BuildPulseSignal(infrared, length, ratioSmoothingLength, pulseSignal);
  BuildPulseSignal(red, length, ratioSmoothingLength, redSignal);

  float ratio = CalculateRatio(red, infrared, length, ratioLength);

  if (ratio > 0.0f)
  {
    float saturation = spO2QuadraticTerm * ratio * ratio + spO2LinearTerm * ratio + spO2ConstantTerm;

    if (saturation >= SPO2_MINIMUM_SATURATION && saturation <= SPO2_MAXIMUM_SATURATION)
    {
      result.spO2 = (int32_t)(saturation + 0.5f);
      result.spO2Valid = true;
    }
  }

  return result;
}

uint32_t SpO2Calculator::BuildPulseSignal(const uint32_t *signal, uint32_t length, uint32_t smoothing, float *output)
{
  // The steady light the finger reflects is far bigger than the part that
  // pulses, so it is removed. The signal is inverted as well, because a beat
  // pushes blood that absorbs light, and that shows up as a dip in the reading.
  //
  // That steady light is not steady, though: it drifts as the finger settles,
  // warms up and presses a little differently, and over a window long enough
  // to hold several beats it drifts by more than a beat is worth. Taking away
  // a single mean would leave the drift in place, and the beats would ride on
  // a ramp far taller than themselves, where nothing can find them. So what is
  // taken away is the level the light has around each sample.
  uint32_t span = baselineLength < length ? baselineLength : length;
  uint32_t half = span / 2;

  uint32_t runningSum = 0;
  uint32_t begin = 0;
  uint32_t end = 0;

  for (uint32_t i = 0; i < length; i++)
  {
    uint32_t wantedBegin = i > half ? i - half : 0;
    uint32_t wantedEnd = i + half + 1 < length ? i + half + 1 : length;

    // Both ends only move forward, so every reading is added once and taken
    // away once along the whole window.
    while (end < wantedEnd)
      runningSum += signal[end++];

    while (begin < wantedBegin)
      runningSum -= signal[begin++];

    float baseline = (float)runningSum / (float)(end - begin);

    output[i] = baseline - (float)signal[i];
  }

  // A moving average attenuates the noise of the sensor. The last samples are
  // left out, as there are not enough of them to complete the average.
  uint32_t pulseLength = length - (smoothing - 1);

  for (uint32_t i = 0; i < pulseLength; i++)
  {
    float sum = 0.0f;

    for (uint32_t j = 0; j < smoothing; j++)
      sum += output[i + j];

    output[i] = sum / (float)smoothing;
  }

  return pulseLength;
}

float SpO2Calculator::GetPulseAmplitude(uint32_t length) const
{
  // The drift and the steady light are already gone, so what is left swings
  // around zero and the beats are its highest peaks. The highest of them is
  // how far the light moves with a beat.
  float maximum = 0.0f;

  for (uint32_t i = 0; i < length; i++)
  {
    if (pulseSignal[i] > maximum)
      maximum = pulseSignal[i];
  }

  return maximum;
}

float SpO2Calculator::GetSteadyLevel(const uint32_t *signal, uint32_t length) const
{
  float sum = 0.0f;

  for (uint32_t i = 0; i < length; i++)
    sum += (float)signal[i];

  return sum / (float)length;
}

float SpO2Calculator::GetMinimumPulseHeight(const uint32_t *infrared, uint32_t length) const
{
  // A beat has to be a part of the light large enough to be a finger, which is
  // what tells one from a sensor whose converter barely moves with nothing on
  // it.
  float pulsation = GetSteadyLevel(infrared, length) * SPO2_MINIMUM_PULSATION / 1000.0f;

  // And it has to stand out of the noise of this very sensor, which is not the
  // same on every one of them nor at every rate. Noise has peaks of its own,
  // and a part of the light small enough to be a beat on a quiet sensor is
  // well inside the noise of a MAX30100 sampling at 100 Hz. Without this, a
  // sensor lying on a table fills window after window with those peaks, and
  // keeping them apart by the shortest distance two beats can have is exactly
  // what makes them look like a steady heart rate.
  float noise = GetNoiseLevel(infrared, length) * SPO2_MINIMUM_SIGNAL_TO_NOISE;

  return pulsation > noise ? pulsation : noise;
}

float SpO2Calculator::GetNoiseLevel(const uint32_t *signal, uint32_t length) const
{
  // The light a finger reflects bends slowly, over tens of readings, while the
  // noise of each reading has nothing to do with the ones next to it. So how
  // far a reading bends away from its two neighbours is almost entirely noise,
  // and its average says how large that noise is. The bend and not the step
  // between consecutive readings, because the rise of a beat is steep but
  // straight: measured by its steps, a strong and fast pulse reads as noise,
  // and the bar rises until every other beat stops reaching it.
  float sum = 0.0f;

  for (uint32_t i = 1; i + 1 < length; i++)
  {
    float bend = (float)signal[i - 1] + (float)signal[i + 1] - 2.0f * (float)signal[i];
    sum += bend > 0.0f ? bend : -bend;
  }

  float deviation = (sum / (float)(length - 2)) / SPO2_NOISE_MEAN_BEND;

  // What is left of it in the pulse signal, once it went through the average.
  return deviation / sqrtf((float)smoothingLength);
}

uint32_t SpO2Calculator::KeepBeats(uint32_t count, float minimumHeight)
{
  if (count == 0)
    return 0;

  // Half of a typical beat is the bar the rest have to reach, which leaves out
  // the ripple between beats without depending on how large a count is: the
  // same light read by a sensor that stores sixteen bits and by one that
  // stores eighteen is not the same number, and a fixed amount of counts only
  // fits one of them.
  //
  // Typical, and not the largest. A finger that presses a little harder, or
  // twitches, moves the light far more than a beat does, and that leaves one
  // peak in the window several times taller than the rest. Measured against
  // it, no real beat reached the bar, and every calculation the disturbance
  // stayed in the window, three seconds of them, came out without a heart
  // rate. So the largest peak is left out whenever there are enough of them
  // for the next one down to be a beat.
  float heights[SPO2_MAX_PULSES];

  for (uint32_t i = 0; i < count; i++)
    heights[i] = pulseSignal[pulseLocations[i]];

  for (uint32_t i = 1; i < count; i++)
  {
    float height = heights[i];
    uint32_t j = i;

    while (j > 0 && heights[j - 1] < height)
    {
      heights[j] = heights[j - 1];
      j--;
    }

    heights[j] = height;
  }

  uint32_t typicalIndex = 0;

  if (count >= 3)
    typicalIndex = count / 4 > 1 ? count / 4 : 1;

  float threshold = heights[typicalIndex] * SPO2_PULSE_THRESHOLD_FRACTION;

  // A finger that is barely perfused, or one that is not really touching the
  // sensor, leaves a window with no beat in it at all. Its noise still has
  // peaks, and this is what keeps them from being measured as a heart rate.
  //
  // That floor is the same bar that made the window count as pulsating, and
  // not a fixed amount of counts. Thirty counts were a small beat on the
  // eighteen bits of the MAX30102, and they can be a whole beat on the sixteen
  // bits of the MAX30100: its windows were taken as a finger and then no beat
  // in them ever reached the bar, which left the measurement running forever
  // without a single value to show for it.
  if (threshold < minimumHeight)
    threshold = minimumHeight;

  // The candidates are in the order they happened, and so are the beats kept.
  uint32_t kept = 0;

  for (uint32_t i = 0; i < count; i++)
  {
    if (pulseSignal[pulseLocations[i]] >= threshold)
      pulseLocations[kept++] = pulseLocations[i];
  }

  return kept;
}

uint32_t SpO2Calculator::FindPulses(uint32_t length, float threshold)
{
  uint32_t count = 0;
  uint32_t i = 1;

  while (i + 1 < length && count < SPO2_MAX_PULSES)
  {
    if (pulseSignal[i] <= threshold || pulseSignal[i] <= pulseSignal[i - 1])
    {
      i++;
      continue;
    }

    // The top of a peak can be flat, so it is walked completely before
    // comparing it against the sample that comes after it.
    uint32_t width = 1;

    while (i + width < length && pulseSignal[i + width] == pulseSignal[i])
      width++;

    if (i + width < length && pulseSignal[i] > pulseSignal[i + width])
      pulseLocations[count++] = i;

    i += width;
  }

  return RemoveClosePulses(count);
}

uint32_t SpO2Calculator::RemoveClosePulses(uint32_t count)
{
  if (count == 0)
    return 0;

  // Sort the peaks from the highest to the lowest one.
  for (uint32_t i = 1; i < count; i++)
  {
    uint32_t location = pulseLocations[i];
    uint32_t j = i;

    while (j > 0 && pulseSignal[pulseLocations[j - 1]] < pulseSignal[location])
    {
      pulseLocations[j] = pulseLocations[j - 1];
      j--;
    }

    pulseLocations[j] = location;
  }

  // A peak is kept only when no higher peak was already kept next to it, so
  // the ripple of a single beat is not counted as several ones.
  uint32_t kept = 1;

  for (uint32_t i = 1; i < count; i++)
  {
    bool tooClose = false;

    for (uint32_t j = 0; j < kept; j++)
    {
      uint32_t distance = pulseLocations[i] > pulseLocations[j]
                              ? pulseLocations[i] - pulseLocations[j]
                              : pulseLocations[j] - pulseLocations[i];

      if (distance <= minimumPulseDistance)
      {
        tooClose = true;
        break;
      }
    }

    if (!tooClose)
      pulseLocations[kept++] = pulseLocations[i];
  }

  // Sort the remaining peaks back into the order they happened.
  for (uint32_t i = 1; i < kept; i++)
  {
    uint32_t location = pulseLocations[i];
    uint32_t j = i;

    while (j > 0 && pulseLocations[j - 1] > location)
    {
      pulseLocations[j] = pulseLocations[j - 1];
      j--;
    }

    pulseLocations[j] = location;
  }

  return kept;
}

int32_t SpO2Calculator::CalculateHeartRate(uint32_t pulseCount) const
{
  if (pulseCount < 2)
    return 0;

  // The distance in the middle, and not the one from the first beat to the
  // last. A disturbance that slipped in as one more peak splits a single
  // distance in two, and measured from end to end that turns every distance
  // of the window shorter; the one in the middle stays where the beats are.
  uint32_t distances[SPO2_MAX_PULSES];
  uint32_t count = pulseCount - 1;

  for (uint32_t i = 0; i < count; i++)
  {
    uint32_t distance = pulseLocations[i + 1] - pulseLocations[i];
    uint32_t j = i;

    while (j > 0 && distances[j - 1] > distance)
    {
      distances[j] = distances[j - 1];
      j--;
    }

    distances[j] = distance;
  }

  uint32_t middle = count / 2;
  uint32_t distance = count % 2 == 0 ? (distances[middle - 1] + distances[middle]) / 2 : distances[middle];

  if (distance == 0)
    return 0;

  // A heart keeps its rhythm from one beat to the next: breathing moves it by
  // a tenth at most. Distances that do not agree with each other are a peak
  // that was missed or one that does not belong, and on a window that holds
  // three or four beats not even the one in the middle survives that. Such a
  // window is left without a heart rate, which only costs a calculation,
  // instead of with a wrong one, which can end up on the display.
  uint32_t regular = 0;

  for (uint32_t i = 0; i < count; i++)
  {
    if (distances[i] * 4 >= distance * 3 && distances[i] * 4 <= distance * 5)
      regular++;
  }

  if (regular * 3 < count * 2)
    return 0;

  return (int32_t)((sampleRate * 60) / distance);
}

float SpO2Calculator::CalculateRatio(const uint32_t *red, const uint32_t *infrared, uint32_t length, uint32_t pulseLength) const
{
  // The ratio is how much the red light moves for every bit the infrared one
  // moves along the beats, each of them taken as a part of its own steady
  // light. It used to be measured beat by beat, out of the highest reading of
  // each beat and the readings at both of its ends, and on a window holding
  // one or two beats that is a handful of readings. The beat of the red led is
  // small enough on the MAX30100 for the noise of those few readings to move
  // the saturation by five or ten points from one calculation to the next, and
  // calculations that never agree are a measurement that never finishes.
  //
  // Here it is the slope of the red signal against the infrared one, fitted
  // over every reading of the window. The beats are the only thing both leds
  // share, and the noise of the red one has nothing to do with the infrared
  // one, so it averages away instead of being taken for part of a beat.
  //
  // The noise of the infrared led does pull the slope down a little, which
  // reads as a saturation slightly higher than it is on a weak beat. Fitting
  // it as noisy as well was tried, and it takes that pull away at the cost of
  // a saturation that moves around far more: on a healthy finger, the kind
  // this is measured on, the plain fit is the one that settles.
  float redSteady = GetSteadyLevel(red, length);
  float infraredSteady = GetSteadyLevel(infrared, length);

  if (redSteady <= 0.0f || infraredSteady <= 0.0f || pulseLength < 2)
    return 0.0f;

  float redMean = 0.0f;
  float infraredMean = 0.0f;

  for (uint32_t i = 0; i < pulseLength; i++)
  {
    redMean += redSignal[i];
    infraredMean += pulseSignal[i];
  }

  redMean /= (float)pulseLength;
  infraredMean /= (float)pulseLength;

  float infraredVariance = 0.0f;
  float covariance = 0.0f;

  for (uint32_t i = 0; i < pulseLength; i++)
  {
    float infraredDeviation = pulseSignal[i] - infraredMean;

    infraredVariance += infraredDeviation * infraredDeviation;
    covariance += (redSignal[i] - redMean) * infraredDeviation;
  }

  // Both leds move the same way with a beat, so anything else is not a beat.
  if (covariance <= 0.0f || infraredVariance <= 0.0f)
    return 0.0f;

  return (covariance / infraredVariance) * (infraredSteady / redSteady);
}
