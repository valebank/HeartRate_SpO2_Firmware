#ifndef SPO2CALCULATOR_H_
#define SPO2CALCULATOR_H_

#include <stdint.h>

/** Largest window of samples the calculator accepts. */
#ifndef SPO2_MAX_WINDOW_SIZE
#define SPO2_MAX_WINDOW_SIZE 300
#endif

/**
 * Largest amount of peaks looked at inside a single window.
 *
 * Not the amount of beats: the search stops once it is reached, so it has to
 * leave room for the bump that follows every beat and for the noise that
 * reaches the threshold, or the end of the window is never looked at.
 */
#ifndef SPO2_MAX_PULSES
#define SPO2_MAX_PULSES 40
#endif

/**
 * Calculates the heart rate and the oxygen saturation out of a window of red
 * and infrared light readings.
 *
 * The heart rate comes from the distance between the pulses found in the
 * infrared signal. The oxygen saturation comes from how differently the blood
 * absorbs the red and the infrared light, measured as how much the red light
 * moves against the infrared one along the whole window, and turned into a
 * percentage by the empirical relation of the MAX30102 application note.
 *
 * This class only does math: it does not talk to any sensor and keeps no
 * history between calls.
 */
class SpO2Calculator
{
public:
  struct ResultStruct
  {
    /** Heart rate in beats per minute. Only meaningful when it is valid. */
    int32_t heartRate;
    /** Oxygen saturation percentage. Only meaningful when it is valid. */
    int32_t spO2;
    bool heartRateValid;
    bool spO2Valid;

    /**
     * Whether the light of the window pulsated at all.
     *
     * Measured once its drift is taken away, against the steady light it
     * rides on and against the noise of the sensor, so it does not depend on
     * how large a count is on a given sensor. It is what tells a finger from a sensor with nothing on it,
     * which is not something the amount of light can answer on a sensor whose
     * leds shine part of it straight into its own photodiode.
     */
    bool pulseFound;
  };

private:
  uint32_t sampleRate;

  /** Samples two beats have to be apart to be two beats and not one. */
  uint32_t minimumPulseDistance;

  /** Samples the steady light level is measured over, to take it away. */
  uint32_t baselineLength;

  /** Samples averaged together to attenuate the noise of the sensor. Always odd. */
  uint32_t smoothingLength;

  /** Samples averaged together before the saturation is measured. Always odd. */
  uint32_t ratioSmoothingLength;

  /** Pulsating part of the infrared light, the one the beats are found in. */
  float pulseSignal[SPO2_MAX_WINDOW_SIZE];
  /** Pulsating part of the red light, built the same way. */
  float redSignal[SPO2_MAX_WINDOW_SIZE];
  uint32_t pulseLocations[SPO2_MAX_PULSES];

public:
  /**
   * @param sampleRate Amount of samples per second of the windows to be calculated.
   */
  SpO2Calculator(uint32_t sampleRate);

  /**
   * Calculates the heart rate and the oxygen saturation of the given window.
   *
   * @param red The red light readings.
   * @param infrared The infrared light readings, taken at the same instants.
   * @param length The amount of samples of both windows.
   *
   * @returns The calculated values, each one with its own validity flag.
   */
  ResultStruct Calculate(const uint32_t *red, const uint32_t *infrared, uint32_t length);

private:
  /** Gets how many samples an average over the given time takes, always odd. */
  uint32_t GetSmoothingLength(uint32_t milliseconds) const;
  /** Isolates the pulsating part of a led signal and smooths it into the given output. Returns its usable length. */
  uint32_t BuildPulseSignal(const uint32_t *signal, uint32_t length, uint32_t smoothing, float *output);
  /** Gets how far the pulsating part swings, which is the size of a beat. */
  float GetPulseAmplitude(uint32_t length) const;
  /** Gets the average reading of the given window, the light the beat rides on. */
  float GetSteadyLevel(const uint32_t *signal, uint32_t length) const;
  /** Gets how large a beat has to be to be told apart from what a sensor with nothing on it reads. */
  float GetMinimumPulseHeight(const uint32_t *infrared, uint32_t length) const;
  /** Gets how large the noise left in the pulse signal is. */
  float GetNoiseLevel(const uint32_t *signal, uint32_t length) const;
  /** Keeps the candidates as large as a typical one of them, never below the given height. Returns how many were kept. */
  uint32_t KeepBeats(uint32_t count, float minimumHeight);
  /** Locates the peaks of the pulse signal above the given height, the candidates to a beat. Returns how many were found. */
  uint32_t FindPulses(uint32_t length, float threshold);
  /** Discards the peaks that are too close to a bigger one, keeping the rest in order. */
  uint32_t RemoveClosePulses(uint32_t count);
  /** Gets the heart rate out of the distance between the located pulses. */
  int32_t CalculateHeartRate(uint32_t pulseCount) const;

  /** Gets how much the red light absorption differs from the infrared one, over the whole window. */
  float CalculateRatio(const uint32_t *red, const uint32_t *infrared, uint32_t length, uint32_t pulseLength) const;
};

#endif /* SPO2CALCULATOR_H_ */
