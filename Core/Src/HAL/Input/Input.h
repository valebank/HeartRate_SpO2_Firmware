#ifndef INPUT_H_
#define INPUT_H_

#include "../../Interfaces/Input/IInput.h"
#include "../Gpio/Gpio.h"

class Input : public IInput, private Gpio
{
public:
	Input(Gpio::PortEnum port,
				uint8_t pin,
				Gpio::ResistorEnum resistor = Gpio::ResistorEnum::Inactive,
				ActivityEnum activity = ActivityEnum::High,
				IInput::ModeEnum mode = IInput::ModeEnum::Polling,
				uint8_t bounces = 5,
				uint32_t periodMs = 10);
	virtual ~Input();

private:
	uint8_t pinNumber; /* stored for ISR registration */
	bool PinGet() const override;
};

#endif /* INPUT_H_ */
