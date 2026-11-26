#include "Input.h"
#include "../SystemConfiguration/Interruptions.h"
#include "FreeRTOSConfig.h"
#include "stm32f4xx_hal.h"

/* ----------------------------------------------------------------------- */
/* Global registry – one slot per EXTI line (pin 0-15).                    */
/* Populated by Input constructor when mode == Interrupt.                  */
/* ----------------------------------------------------------------------- */
IInput *availableInputs[16] = {};

/* ----------------------------------------------------------------------- */
/* Helper: dispatch a pending EXTI line to the registered IInput instance. */
/* ----------------------------------------------------------------------- */
static void DispatchExti(uint8_t pin)
{
	uint32_t mask = 1U << pin;
	if (EXTI->PR & mask)
	{
		EXTI->PR = mask; /* clear pending bit */
		if (availableInputs[pin] != nullptr)
			availableInputs[pin]->HandleEdge();
	}
}

/* ----------------------------------------------------------------------- */
/* EXTI ISR handlers – same pattern as USART*_IRQHandler in Uart.cpp.      */
/* Must use extern "C" so the linker finds the unmangled symbol names that  */
/* the vector table in startup_stm32f446retx.s references.                 */
/* ----------------------------------------------------------------------- */
extern "C"
{
	void EXTI0_IRQHandler() { DispatchExti(0); }
	void EXTI1_IRQHandler() { DispatchExti(1); }
	void EXTI2_IRQHandler() { DispatchExti(2); }
	void EXTI3_IRQHandler() { DispatchExti(3); }
	void EXTI4_IRQHandler() { DispatchExti(4); }
	void EXTI9_5_IRQHandler()
	{
		for (uint8_t i = 5; i <= 9; i++)
			DispatchExti(i);
	}
	void EXTI15_10_IRQHandler()
	{
		for (uint8_t i = 10; i <= 15; i++)
			DispatchExti(i);
	}
}

/* ----------------------------------------------------------------------- */

Input::Input(Gpio::PortEnum port,
						 uint8_t pin,
						 Gpio::ResistorEnum resistor,
						 ActivityEnum activity,
						 IInput::ModeEnum mode,
						 uint8_t bounces,
						 uint32_t periodMs)
		: IInput(mode, bounces, periodMs),
			Gpio(port, pin,
					 mode == IInput::ModeEnum::Interrupt ? Gpio::ModeEnum::InterruptRisingFalling : Gpio::ModeEnum::Input,
					 activity, resistor, Gpio::SpeedEnum::Low)
{
	this->pinNumber = pin;

	if (mode == IInput::ModeEnum::Interrupt)
	{
		availableInputs[pin] = this;
		HAL_NVIC_SetPriority((IRQn_Type)Interruptions::GetExtiIrqn(pin), configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY, 0);
		Interruptions::SetExtiInterruption(pin, Interruptions::StatusEnum::On);
	}
}

Input::~Input()
{
	if (availableInputs[pinNumber] == this)
	{
		Interruptions::SetExtiInterruption(pinNumber, Interruptions::StatusEnum::Off);
		availableInputs[pinNumber] = nullptr;
	}
}

bool Input::PinGet() const { return Gpio::Get(); }
