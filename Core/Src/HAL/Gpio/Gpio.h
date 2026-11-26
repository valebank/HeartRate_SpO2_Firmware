#ifndef GPIO_H_
#define GPIO_H_

#include "../../Interfaces/IPin.h"
#include <stdint.h>

class Gpio : public IPin
{
public:
  enum class PortEnum
  {
    PortA,
    PortB,
    PortC,
    PortD,
    PortE,
    PortF,
    PortG,
    PortH
  };

  enum class ModeEnum
  {
    Input,
    OutputPushPull,
    OutputOpenDrain,
    AlternateFunctionPushPull,
    AlternateFunctionOpenDrain,
    Analog,
    InterruptRising,
    InterruptFalling,
    InterruptRisingFalling,
    EventRising,
    EventFalling,
    EventRisingFalling
  };

  enum class ResistorEnum
  {
    Inactive,
    PullUp,
    PullDown
  };

  enum class SpeedEnum
  {
    Low,
    Medium,
    High,
    VeryHigh
  };

private:
  PortEnum port;
  uint8_t pin;
  ActivityEnum activity;

public:
  Gpio(PortEnum port,
       uint8_t pin,
       ModeEnum mode = ModeEnum::Input,
       ActivityEnum activity = ActivityEnum::High,
       ResistorEnum resistor = ResistorEnum::Inactive,
       SpeedEnum speed = SpeedEnum::Low,
       uint32_t alternate = 0);
  virtual ~Gpio();

  void Clear();
  bool Get() const;
  void Set();
  void Toggle();
};

#endif /* GPIO_H_ */
