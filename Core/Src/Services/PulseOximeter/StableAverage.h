#ifndef STABLEAVERAGE_H_
#define STABLEAVERAGE_H_

#include <stdint.h>

/**
 * Amount of the latest values kept at a time.
 *
 * They are what agreement is looked for in and what the delivered value is
 * made of, so it has to hold enough of them for the one in the middle to mean
 * something, and few enough that a measurement that really changed is followed
 * instead of being averaged away.
 */
#ifndef STABLE_AVERAGE_CAPACITY
#define STABLE_AVERAGE_CAPACITY 8
#endif

/**
 * Averages the values of consecutive calculations, leaving out the ones that
 * do not agree with the rest, and says when what it holds is worth showing.
 *
 * A single calculation over a couple of seconds of light is not a measurement
 * yet: a beat that was missed, one that was counted twice or a finger that
 * pressed a little differently move it far more than the heart does. Averaging
 * several of them is what takes that noise away, but only as long as the ones
 * being averaged are measuring the same thing, and an average that includes a
 * calculation which came out at half the rate is worse than no average at all.
 *
 * So only the latest values are kept, all of them, and the ones that agree
 * are the ones near the value in the middle of them: that one does not move
 * when a stray value gets in. The ones that do not agree are left out of the
 * average, and what is delivered is the average of the rest.
 *
 * Agreement is counted among the latest values, and not as a run of them.
 * This used to take a few values in a row that did not agree as a sign that
 * the finger had moved, and threw away everything held to start over. But a
 * finger that moves stays in the window of every calculation for as long as
 * the window is long, a dozen calculations, so a single twitch threw away a
 * measurement that was about to finish, and the wait went from a few seconds
 * to several times that depending on how still the finger was. Here a twitch
 * only delays it: the values that agreed before it stay until newer ones push
 * them out. A measurement that really changed is still followed, once most of
 * the latest values moved with it.
 *
 * Nothing is delivered until enough of the latest values agree, which is what
 * tells a measurement that settled from one that is still moving around.
 *
 * Not thread-safe: it is meant to be owned by whoever is measuring.
 */
class StableAverage
{
public:
  /**
   * @param tolerance How far a value may sit from the one in the middle of
   *                  the latest ones and still be taken as agreeing with them.
   * @param requiredValues Values that have to agree before what is held is
   *                       worth showing. Bounded by the capacity.
   */
  StableAverage(int32_t tolerance, uint32_t requiredValues);

  /**
   * Offers a newly calculated value. It replaces the oldest one once the
   * capacity is reached.
   *
   * @param value The calculated value.
   *
   * @returns True if it agrees with the latest values. False if it sits too
   *          far from them, which leaves it out of the average.
   */
  bool Push(int32_t value);

  /**
   * Gets if enough of the latest values agree for the average to be worth
   * showing.
   */
  bool IsStable() const;

  /**
   * Gets the average of the latest values that agree, rounded to the nearest
   * unit.
   *
   * Only meaningful once it is stable.
   */
  int32_t GetValue() const;

  /**
   * Gets how many of the latest values agree.
   *
   * Meant for whoever is counting how much of the measurement is already done.
   */
  uint32_t GetCount() const;

  /**
   * Throws away every value held, as if nothing had been measured yet.
   */
  void Reset();

private:
  int32_t tolerance;
  uint32_t requiredValues;

  int32_t values[STABLE_AVERAGE_CAPACITY];
  uint32_t count;
  uint32_t index;

  /** Gets the value agreement is measured from: the one in the middle. */
  int32_t GetReference() const;
  /** Gets if a value sits close enough to the given reference to agree with it. */
  bool Agrees(int32_t value, int32_t reference) const;
};

#endif /* STABLEAVERAGE_H_ */
