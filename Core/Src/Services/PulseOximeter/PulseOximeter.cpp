#include "PulseOximeter.h"

// How much of the light of the last readings a new one replaces. An eighth
// leaves it following the light over about a tenth of a second, which is long
// enough not to chase a single noisy reading and short enough to keep up with
// the finger.
static const uint32_t SmoothingShift = 3;

PulseOximeter::PulseOximeter(IPulseSensor *sensor, uint32_t fingerThreshold)
    : heartRate(PULSE_OXIMETER_HEART_RATE_TOLERANCE, PULSE_OXIMETER_COHERENT_VALUES),
      saturation(PULSE_OXIMETER_SATURATION_TOLERANCE, PULSE_OXIMETER_COHERENT_VALUES)
{
  this->sensor = sensor;
  this->fingerThreshold = fingerThreshold;

  // The calculator needs the rate of the sensor to turn a distance between
  // beats into a heart rate, so it is built once the sensor is known.
  this->calculator = new SpO2Calculator(sensor->GetSampleRate());

  this->smoothedInfrared = 0;
  this->lastDrop = DropEnum::None;

  Restart();
}

PulseOximeter::~PulseOximeter()
{
  delete calculator;
}

void PulseOximeter::Update()
{
  if (sensor->HasError())
  {
    if (status != StatusEnum::SensorError)
    {
      Restart();
      status = StatusEnum::SensorError;
    }

    return;
  }

  // The sensor answered again, so a new measurement can be started.
  if (status == StatusEnum::SensorError)
    Restart();

  IPulseSensor::SampleStruct batch[PULSE_OXIMETER_BATCH_SIZE];

  // The amount of reads is bounded on purpose. The buffer of the sensor keeps
  // reporting samples while it is being drained, and one that overflowed, or
  // one whose pointers came back inconsistent, would otherwise hold the task
  // inside this call for as long as the finger stays on the sensor.
  for (uint32_t read = 0; read < PULSE_OXIMETER_MAX_READS_PER_UPDATE; read++)
  {
    uint32_t count = sensor->ReadSamples(batch, PULSE_OXIMETER_BATCH_SIZE);

    // Nothing came back, so either the sensor has nothing else ready or it
    // stopped answering. Either way there is no point in asking again.
    if (count == 0)
      return;

    for (uint32_t i = 0; i < count; i++)
      PushSample(batch[i].red, batch[i].infrared);
  }
}

void PulseOximeter::PushSample(uint32_t red, uint32_t infrared)
{
  uint32_t recent = smoothedInfrared;

  // The light of the last readings, which every new one moves a little. The
  // first sample is taken as it is: there is nothing to compare it against.
  if (recent == 0)
    smoothedInfrared = infrared;
  else
    smoothedInfrared += ((int32_t)infrared - (int32_t)smoothedInfrared) >> SmoothingShift;

  // A reading this low means there is nothing covering the sensor.
  if (infrared < GetFingerThreshold())
  {
    // One dark sample is the finger moving far more often than the finger
    // leaving, and throwing the whole window away on it is what keeps a
    // measurement from ever being completed. Only a run of them is taken as
    // the finger being gone.
    darkSamples++;

    if (darkSamples >= PULSE_OXIMETER_FINGER_LOST_SAMPLES)
      Drop(DropEnum::Dark);

    return;
  }

  darkSamples = 0;

  // A reading this far from the light of the last readings is not a beat: it
  // is the finger arriving, shifting or leaving. Whichever it is, what was
  // being measured ended there, and it is finished right away instead of
  // waiting for the beats to stop. Keeping the jump would be worse than losing
  // it: it stays in the window for as long as the window is long, and every
  // calculation over it measures the jump instead of the beats.
  //
  // It is only asked once the measurement took enough samples for that light
  // to be the light of this finger. Before that it is still the one from
  // before the measurement started, every reading sits far from it, and every
  // one of them would end a measurement that had not begun.
  uint32_t step = infrared > recent ? infrared - recent : recent - infrared;

  if (recent > 0 && sampleCount >= PULSE_OXIMETER_SETTLING_SAMPLES &&
      step * 100 > recent * PULSE_OXIMETER_MOVEMENT_STEP)
    Drop(DropEnum::Movement);

  redWindow[sampleCount] = red;
  infraredWindow[sampleCount] = infrared;
  sampleCount++;

  if (sampleCount == PULSE_OXIMETER_WINDOW_SIZE)
    CalculateWindow();
}

void PulseOximeter::CalculateWindow()
{
  SpO2Calculator::ResultStruct calculated =
      calculator->Calculate(redWindow, infraredWindow, PULSE_OXIMETER_WINDOW_SIZE);

  if (calculated.pulseFound)
  {
    pulselessWindows = 0;

    // The light pulsates, so there is a finger. This is the only thing that
    // ever says so on a sensor that reads about the same amount of light with
    // nothing on it, which is why the measurement is not called started until
    // a whole window was looked at: saying it earlier, on a reading that is
    // merely bright, is calling a sensor lying on a table a finger.
    if (status == StatusEnum::WaitingFinger)
      status = StatusEnum::Measuring;
  }
  else
  {
    // A window with no beat in it is a finger that moved, and several of them
    // in a row are a finger that is not there any more. On a sensor that keeps
    // reading the same amount of light with nothing on it, this is the only
    // thing that ever says so.
    pulselessWindows++;

    if (pulselessWindows >= PULSE_OXIMETER_PULSELESS_WINDOWS)
    {
      Drop(DropEnum::NoPulse);
      return;
    }
  }

  // Only the plausible values are offered, so a single bad window does not
  // throw away a measurement that was already good. Whether they belong with
  // what was measured so far is decided by the average itself, and a value
  // that does not is left out instead of dragging it along.
  if (calculated.heartRateValid)
    heartRate.Push(calculated.heartRate);

  if (calculated.spO2Valid)
    saturation.Push(calculated.spO2);

  Publish();
  SlideWindow();
}

void PulseOximeter::Publish()
{
  // Nothing is announced until both values agreed, and they are announced
  // together. Half a measurement is not one: the endpoint takes both, the
  // display shows both, and a heart rate that arrives one second before the
  // saturation only means both of them are written twice.
  if (!announced)
  {
    if (!heartRate.IsStable() || !saturation.IsStable())
      return;

    result.heartRate = heartRate.GetValue();
    result.spO2 = saturation.GetValue();
    result.heartRateValid = true;
    result.spO2Valid = true;

    announced = true;
    status = StatusEnum::Ready;
    newResult = true;
    return;
  }

  // From here on there is a measurement, and it stays. A run of calculations
  // that do not agree leaves too few of the latest ones agreeing for a while,
  // and what is being measured is still the same finger: going back to saying
  // that the pulse is unknown, only to say the same number again a second
  // later, is not what whoever is reading this needs to see. A finger that
  // really left ends the measurement somewhere else, on light that went dark
  // or lost its beat.
  int32_t freshHeartRate = heartRate.IsStable() ? heartRate.GetValue() : result.heartRate;
  int32_t freshSpO2 = saturation.IsStable() ? saturation.GetValue() : result.spO2;

  int32_t heartRateChange = freshHeartRate > result.heartRate
                                ? freshHeartRate - result.heartRate
                                : result.heartRate - freshHeartRate;

  int32_t spO2Change = freshSpO2 > result.spO2 ? freshSpO2 - result.spO2 : result.spO2 - freshSpO2;

  // The average is taken again several times a second and moves by one on its
  // own, so only a change bigger than that is the finger and worth telling.
  if (heartRateChange < PULSE_OXIMETER_HEART_RATE_REPORT_STEP &&
      spO2Change < PULSE_OXIMETER_SATURATION_REPORT_STEP)
    return;

  result.heartRate = freshHeartRate;
  result.spO2 = freshSpO2;
  newResult = true;
}

void PulseOximeter::SlideWindow()
{
  // The oldest samples are dropped and the newest ones are kept, so the next
  // measurement only has to wait for the samples that are missing.
  for (uint32_t i = PULSE_OXIMETER_REFRESH_SAMPLES; i < PULSE_OXIMETER_WINDOW_SIZE; i++)
  {
    redWindow[i - PULSE_OXIMETER_REFRESH_SAMPLES] = redWindow[i];
    infraredWindow[i - PULSE_OXIMETER_REFRESH_SAMPLES] = infraredWindow[i];
  }

  sampleCount = PULSE_OXIMETER_WINDOW_SIZE - PULSE_OXIMETER_REFRESH_SAMPLES;
}

PulseOximeter::StatusEnum PulseOximeter::GetStatus() const { return status; }

uint8_t PulseOximeter::GetProgress() const
{
  if (status == StatusEnum::Ready)
    return 100;

  // Nothing is being measured until a beat was found, so there is nothing to
  // count either.
  if (status != StatusEnum::Measuring)
    return 0;

  // What is left to do is the calculations that still have to agree, and both
  // values have to, so the one further behind is the one that says how much is
  // done.
  //
  // Only the calculations that already agreed count. The samples of the one
  // being taken used to count as well, so the progress moved while they came
  // in, but a calculation that then did not agree took them back, and the
  // count went up and down every quarter of a second without the measurement
  // going anywhere. Now it only goes back when values that agreed are pushed
  // out by ones that do not.
  uint32_t agreed = heartRate.GetCount() < saturation.GetCount() ? heartRate.GetCount()
                                                                 : saturation.GetCount();

  // Being complete is what makes it a hundred, and that is decided by the
  // values being announced and not by the count adding up.
  if (agreed >= PULSE_OXIMETER_COHERENT_VALUES)
    return 99;

  return (uint8_t)((agreed * 100) / PULSE_OXIMETER_COHERENT_VALUES);
}

bool PulseOximeter::TryGetResult(ResultStruct &result)
{
  if (!newResult)
    return false;

  result = this->result;
  newResult = false;
  return true;
}

void PulseOximeter::Drop(DropEnum reason)
{
  // Only worth telling when a measurement was really under way, which is to
  // say once a beat was found. Before that there was no finger to lose: a
  // sensor lying on a table reads bright enough to be sampled, fills window
  // after window with nothing in them and throws each one away, and saying so
  // every time would bury the times a measurement was really cut short.
  if (status == StatusEnum::Measuring || status == StatusEnum::Ready)
    lastDrop = reason;

  Restart();
}

PulseOximeter::DropEnum PulseOximeter::TakeLastDrop()
{
  DropEnum drop = lastDrop;

  lastDrop = DropEnum::None;
  return drop;
}

uint32_t PulseOximeter::GetFingerThreshold() const
{
  // A finger that is already being measured is let go at a lower reading than
  // the one needed to start measuring it, so the light changing along a beat
  // cannot look like the finger coming and going.
  //
  // What says that it is already being measured is that samples are being
  // taken, and not the status: the status waits for a beat before it calls
  // anything a finger, and the samples that beat has to be found in are taken
  // long before that.
  if (sampleCount == 0)
    return fingerThreshold;

  return fingerThreshold - (fingerThreshold / 4);
}

void PulseOximeter::Restart()
{
  status = StatusEnum::WaitingFinger;
  sampleCount = 0;
  darkSamples = 0;
  pulselessWindows = 0;
  newResult = false;
  announced = false;

  // What was measured belonged to whatever was on the sensor before, so it is
  // not what the next measurement should be compared against.
  heartRate.Reset();
  saturation.Reset();

  result.heartRate = 0;
  result.spO2 = 0;
  result.heartRateValid = false;
  result.spO2Valid = false;
}
