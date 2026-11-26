#ifndef PULSEOXIMETER_H_
#define PULSEOXIMETER_H_

#include "../../Interfaces/Sensors/IPulseSensor.h"
#include "SpO2Calculator.h"
#include "StableAverage.h"
#include <stdint.h>

/**
 * Amount of samples every calculation is made over.
 *
 * It has to hold several beats, not one: the heart rate comes from the
 * distance between the beats found in the window, and a window that only
 * holds two of them turns a single beat that was missed, or a single bump
 * that was counted as one, into an error of half the measurement.
 *
 * The rate of a heart also changes with every breath, by several beats per
 * minute, and a window that holds only one or two beats measures that instead
 * of the heart rate: two seconds were short enough for consecutive
 * calculations to keep disagreeing, and the measurement went back and forth
 * without ever finishing. At 100 Hz this is three seconds, which holds three
 * or four beats at the rate of a resting adult.
 *
 * It also has to be short enough to be completed, because a finger that moves
 * starts it over. It cannot be larger than SPO2_MAX_WINDOW_SIZE.
 */
#ifndef PULSE_OXIMETER_WINDOW_SIZE
#define PULSE_OXIMETER_WINDOW_SIZE 300
#endif

/** Amount of new samples needed to calculate the values again. */
#ifndef PULSE_OXIMETER_REFRESH_SAMPLES
#define PULSE_OXIMETER_REFRESH_SAMPLES 25
#endif

/**
 * Amount of calculations that have to agree before a measurement is shown.
 *
 * The whole wait is what this costs: the first window plus one refresh for
 * each of the calculations that follow, which at 100 Hz is three seconds plus
 * a quarter of a second each. Asking for more of them buys a value that moved
 * around less, and pays for it with a measurement that takes longer to
 * appear and is cut short more often by a finger that could not stay still
 * for that long.
 */
#ifndef PULSE_OXIMETER_COHERENT_VALUES
#define PULSE_OXIMETER_COHERENT_VALUES 5
#endif

/**
 * Beats per minute a calculation may sit away from the ones already taken in
 * and still be taken as the same measurement.
 *
 * A heart does not change rate by this much in the quarter of a second between
 * two calculations, so anything further is the calculation and not the finger:
 * mostly a beat that was missed or a bump that was counted as one, which lands
 * at half or at twice the rate and is exactly what must never be averaged in.
 */
#ifndef PULSE_OXIMETER_HEART_RATE_TOLERANCE
#define PULSE_OXIMETER_HEART_RATE_TOLERANCE 10
#endif

/**
 * Saturation points a calculation may sit away from the ones already taken in.
 *
 * The saturation of a finger that is being measured barely moves, so this only
 * has to leave room for how differently each single beat comes out.
 */
#ifndef PULSE_OXIMETER_SATURATION_TOLERANCE
#define PULSE_OXIMETER_SATURATION_TOLERANCE 3
#endif

/**
 * Samples a measurement has to have taken before a jump in the light is read
 * as the finger having moved.
 *
 * The light of the last readings is what a jump is measured against, and right
 * after a measurement starts that light is still the one from before: the
 * sensor was uncovered, or the finger was somewhere else. It takes about ten
 * readings for it to reach where the finger is now, and every reading until
 * then sits far from it. Judging them would end the measurement on each one,
 * over and over, and no measurement would ever get past its first samples.
 *
 * Nothing is lost by waiting: a jump in the first samples has no measurement
 * to cut short anyway.
 */
#ifndef PULSE_OXIMETER_SETTLING_SAMPLES
#define PULSE_OXIMETER_SETTLING_SAMPLES 32
#endif

/**
 * Beats per minute the measurement has to move before it is announced again.
 *
 * The values are averaged again several times a second, and the average moves
 * by one on its own while the finger stays exactly where it is. Announcing
 * that fills a display and a serial port with a measurement that is not
 * really changing, so only a change bigger than that noise is worth telling.
 */
#ifndef PULSE_OXIMETER_HEART_RATE_REPORT_STEP
#define PULSE_OXIMETER_HEART_RATE_REPORT_STEP 3
#endif

/** Saturation points the measurement has to move before it is announced again. */
#ifndef PULSE_OXIMETER_SATURATION_REPORT_STEP
#define PULSE_OXIMETER_SATURATION_REPORT_STEP 2
#endif

/** Amount of samples taken from the sensor on a single read. */
#ifndef PULSE_OXIMETER_BATCH_SIZE
#define PULSE_OXIMETER_BATCH_SIZE 8
#endif

/** Reads a single update is allowed to take before handing the task back. */
#ifndef PULSE_OXIMETER_MAX_READS_PER_UPDATE
#define PULSE_OXIMETER_MAX_READS_PER_UPDATE 6
#endif

/** Consecutive dark samples that mean the finger really left the sensor. */
#ifndef PULSE_OXIMETER_FINGER_LOST_SAMPLES
#define PULSE_OXIMETER_FINGER_LOST_SAMPLES 5
#endif

/**
 * How far a reading may sit from the light of the last tenth of a second, in
 * hundredths, before it is taken as the finger having moved.
 *
 * A beat moves the light by about one hundredth of it, so five of them leave
 * room for the beat, for the noise of the sensor and for a sample that arrives
 * late, while a finger that arrives, shifts or leaves moves it much further.
 *
 * It is measured against the recent light and not against the sample before
 * it, because a single noisy reading is not a finger that moved, and starting
 * the measurement over on one of those is what keeps it from ever finishing.
 */
#ifndef PULSE_OXIMETER_MOVEMENT_STEP
#define PULSE_OXIMETER_MOVEMENT_STEP 5
#endif

/**
 * Consecutive calculations with no beat in them that mean the finger left the
 * sensor, on a sensor that keeps reading the same amount of light with nothing
 * on it. One of them is a finger that moved, which is common enough.
 */
#ifndef PULSE_OXIMETER_PULSELESS_WINDOWS
#define PULSE_OXIMETER_PULSELESS_WINDOWS 4
#endif

/**
 * Measures the heart rate and the oxygen saturation of a finger placed on a
 * pulse sensor.
 *
 * Whether there is a finger at all is decided in two ways, because one is not
 * enough. A reading that goes dark is a sensor nobody is touching, and that is
 * seen right away. But a sensor whose leds shine part of their light straight
 * into its own photodiode never goes dark: it reads about the same covered and
 * uncovered, and on one of those the light alone can never tell. What no
 * uncovered sensor has is a beat, so a measurement whose windows stop having
 * one is dropped, and so is one whose light jumps the way only a finger that
 * arrives, shifts or leaves can make it jump.
 *
 * The measurement is driven by Update, which takes whatever the sensor has
 * ready without waiting for new samples, keeps a moving window of them and
 * calculates the values again every time the window advances far enough.
 *
 * A single calculation is not a measurement yet, because it still carries the
 * noise of the finger moving, so several of them are averaged. Only the ones
 * that agree with each other take part in it: a beat that was missed or one
 * that was counted twice lands at half or at twice the rate, and averaging
 * that in is worse than leaving the calculation out altogether. Nothing is
 * announced until enough of them agreed, and from then on only when what they
 * agree on actually changed, so whoever is showing the measurement is given a
 * handful of values that mean something instead of one every quarter of a
 * second.
 *
 * Update only blocks while the sensor transfers, so the task calling it is
 * free to sleep until the next batch is worth reading.
 *
 * This class only delivers the values. Showing them, and deciding how often to
 * ask for them, is left to the task that owns it.
 *
 * Not thread-safe: it is meant to be owned by a single task, which is also the
 * one that restarts it.
 *
 * Typical usage, from a task:
 *   PulseOximeter oximeter(&sensor);
 *
 *   // every time the sensor is worth reading:
 *   oximeter.Update();
 *   if (oximeter.TryGetResult(result)) { ... }
 */
class PulseOximeter
{
public:
  enum class StatusEnum
  {
    /**
     * There is no finger on the sensor.
     *
     * Which is not the same as no light reaching it: a sensor whose leds shine
     * into its own photodiode reads about the same covered and uncovered, so
     * what says that a finger arrived is the light having a beat in it, and
     * that is only known once a whole window was looked at.
     */
    WaitingFinger,
    /** A beat was found, and the measurement is being taken. */
    Measuring,
    /** A measurement is available, and it keeps being refreshed. */
    Ready,
    /** The sensor stopped answering. */
    SensorError
  };

  typedef SpO2Calculator::ResultStruct ResultStruct;

  /** Why the measurement that was being taken was thrown away. */
  enum class DropEnum
  {
    /** Nothing was thrown away since the last time this was asked. */
    None,
    /** The sensor went dark, so there is nothing on it any more. */
    Dark,
    /** The light jumped, so the finger arrived, shifted or left. */
    Movement,
    /** The light stopped having a beat in it. */
    NoPulse
  };

  /**
   * @param sensor The sensor to take the samples from.
   * @param fingerThreshold Infrared reading below which the sensor is considered uncovered.
   */
  PulseOximeter(IPulseSensor *sensor, uint32_t fingerThreshold = 50000);

  ~PulseOximeter();

  /**
   * Advances the measurement with the samples the sensor has ready.
   * Must be called periodically, from a task.
   */
  void Update();

  /**
   * Gets what the oximeter is doing right now.
   */
  StatusEnum GetStatus() const;

  /**
   * Gets how much of the first measurement is already taken.
   *
   * @returns A value between 0 and 100.
   */
  uint8_t GetProgress() const;

  /**
   * Tries to take a measurement that was not delivered yet.
   *
   * @param result Where the measured values are written.
   *
   * @returns True if a new measurement was taken. False if there is none.
   */
  bool TryGetResult(ResultStruct &result);

  /**
   * Throws away the samples taken so far and starts a new measurement.
   */
  void Restart();

  /**
   * Takes why the last measurement was thrown away, if one was.
   *
   * Meant for whoever reports what is going on: a measurement that never
   * finishes and one that finishes and is dropped look the same from outside,
   * and they are not fixed the same way.
   *
   * @returns The reason, which is forgotten once it is taken.
   */
  DropEnum TakeLastDrop();

private:
  IPulseSensor *sensor;
  SpO2Calculator *calculator;
  uint32_t fingerThreshold;
  StatusEnum status;
  bool newResult;
  ResultStruct result;

  uint32_t redWindow[PULSE_OXIMETER_WINDOW_SIZE];
  uint32_t infraredWindow[PULSE_OXIMETER_WINDOW_SIZE];
  uint32_t sampleCount;

  /* Readings taken in a row with nothing covering the sensor. */
  uint32_t darkSamples;

  /* Calculations in a row that found no beat in the light. */
  uint32_t pulselessWindows;

  /* The light of the last readings, to tell a beat from a movement. It follows
     the light and not the measurement, so it outlives a restart. */
  uint32_t smoothedInfrared;

  /* Why the last measurement was thrown away, until somebody asks. */
  DropEnum lastDrop;

  /* What the calculations agreed on so far, each one leaving out the values
     that do not belong with the rest. */
  StableAverage heartRate;
  StableAverage saturation;

  /* Whether the measurement was already announced, which is what keeps a value
     that was good from going back to being unknown while the finger is still
     on the sensor. */
  bool announced;

  /** Gets the reading below which the sensor is taken as uncovered right now. */
  uint32_t GetFingerThreshold() const;
  /** Adds one sample to the window, or drops the measurement if it is not usable. */
  void PushSample(uint32_t red, uint32_t infrared);
  /** Throws the measurement away, taking note of what ended it. */
  void Drop(DropEnum reason);
  /** Calculates the values of the current window and starts filling the next one. */
  void CalculateWindow();
  /** Moves the newest samples to the beginning of the window. */
  void SlideWindow();
  /** Announces what the calculations agreed on, when that is something new. */
  void Publish();
};

#endif /* PULSEOXIMETER_H_ */
