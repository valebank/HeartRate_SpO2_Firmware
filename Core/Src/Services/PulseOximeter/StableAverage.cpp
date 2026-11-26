#include "StableAverage.h"

StableAverage::StableAverage(int32_t tolerance, uint32_t requiredValues)
{
  this->tolerance = tolerance;

  // Asking for more values than are kept would never be satisfied, so what is
  // asked for is at most what there is room for.
  this->requiredValues = requiredValues > 0 ? requiredValues : 1;

  if (this->requiredValues > STABLE_AVERAGE_CAPACITY)
    this->requiredValues = STABLE_AVERAGE_CAPACITY;

  Reset();
}

bool StableAverage::Push(int32_t value)
{
  // Every value is kept, the ones that do not agree as well: whether they do
  // is decided again among the latest ones every time it is asked, so a run of
  // stray values only takes the place of the oldest ones instead of throwing
  // away everything that agreed before it.
  values[index] = value;
  index = (index + 1) % STABLE_AVERAGE_CAPACITY;

  if (count < STABLE_AVERAGE_CAPACITY)
    count++;

  return Agrees(value, GetReference());
}

bool StableAverage::IsStable() const { return GetCount() >= requiredValues; }

int32_t StableAverage::GetValue() const
{
  if (count == 0)
    return 0;

  int32_t reference = GetReference();
  int32_t sum = 0;
  int32_t agreeing = 0;

  for (uint32_t i = 0; i < count; i++)
  {
    if (!Agrees(values[i], reference))
      continue;

    sum += values[i];
    agreeing++;
  }

  // The value in the middle always agrees with itself, so there is at least one.
  if (agreeing == 0)
    return reference;

  // Rounded and not truncated: these are whole beats and whole percent, and
  // always falling to the one below reads as a measurement that is low.
  return (sum + agreeing / 2) / agreeing;
}

uint32_t StableAverage::GetCount() const
{
  if (count == 0)
    return 0;

  int32_t reference = GetReference();
  uint32_t agreeing = 0;

  for (uint32_t i = 0; i < count; i++)
  {
    if (Agrees(values[i], reference))
      agreeing++;
  }

  return agreeing;
}

void StableAverage::Reset()
{
  count = 0;
  index = 0;
}

bool StableAverage::Agrees(int32_t value, int32_t reference) const
{
  int32_t distance = value > reference ? value - reference : reference - value;

  return distance <= tolerance;
}

int32_t StableAverage::GetReference() const
{
  // The value in the middle, and not the average: a single calculation that
  // came out at half the rate moves the average by enough to let the next one
  // like it in, and the two of them together are then what everything else is
  // compared against. The middle one does not move until most of what is held
  // moved with it, which is exactly when it should.
  int32_t sorted[STABLE_AVERAGE_CAPACITY];

  for (uint32_t i = 0; i < count; i++)
    sorted[i] = values[i];

  for (uint32_t i = 1; i < count; i++)
  {
    int32_t value = sorted[i];
    uint32_t j = i;

    while (j > 0 && sorted[j - 1] > value)
    {
      sorted[j] = sorted[j - 1];
      j--;
    }

    sorted[j] = value;
  }

  return sorted[count / 2];
}
