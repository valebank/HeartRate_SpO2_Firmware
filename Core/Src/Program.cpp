#include "Program.h"
#include "Drivers/MAX30100/MAX30100.h"
#include "Drivers/LCD/LcdI2c.h"
#include "Drivers/MAX30102/MAX30102.h"
#include "Drivers/Wifi/EspAtDriver.h"
#include "Drivers/Wifi/EspHttpClient.h"
#include "FreeRTOS/Task.h"
#include "HAL/Gpio/Gpio.h"
#include "HAL/I2C/I2cMaster.h"
#include "HAL/Input/Input.h"
#include "HAL/SystemConfiguration/ClockControl.h"
#include "HAL/Uart/Uart.h"
#include "Services/Api/ApiClient.h"
#include "Tasks/ButtonTask.h"
#include "Tasks/HttpRequestTask.h"
#include "Tasks/LcdDisplayTask.h"
#include "Tasks/PulseOximeterTask.h"
#include "cmsis_os.h"

// Network the WiFi module joins on startup.
static const char *WifiSsid = "YOUR_WIFI_SSID";
static const char *WifiPassword = "YOUR_WIFI_PASSWORD";

// API every finished measurement is posted to. The endpoints hang from this
// root, and the client is the only thing that knows which ones they are.
static const char *ApiBaseUrl = "https://dev-heart-rate-sensor-api.pickcup.com.ar";

// Account the session is opened with. These are placeholders: replace them
// with the credentials of the device before flashing it.
static const char *ApiEmail = "YOUR_API_EMAIL";
static const char *ApiPassword = "YOUR_API_PASSWORD!";

// Baudrate the AT firmware of the module is configured at.
static constexpr uint32_t EspBaudrate = 115200;

// A whole HTTP answer arrives back to back at 115200 baud, so the receive
// buffer has to hold far more than the default: what does not fit while the
// task is busy is overwritten and lost. The answers of the login and of the
// refresh are the largest ones, because each carries a pair of tokens.
static constexpr uint32_t EspReceiveBufferSize = 2048;

// The requests go out in pieces, waiting for room as the interrupt drains the
// buffer, so this one only has to be large enough to keep the port busy.
static constexpr uint32_t EspTransmitBufferSize = 256;

// Room the trace port keeps for the lines every measurement writes.
static constexpr uint32_t TraceTransmitBufferSize = 256;

IPin *Program::boardLed;
IInput *Program::boardButton;
ISerialCommunication *Program::uart;

IMasterDeviceCommunication *Program::i2c;
IPulseSensor *Program::pulseSensor;

ISerialCommunication *Program::espUart;
EspAtDriver *Program::espDriver;
IHttpClient *Program::httpClient;
ApiClient *Program::apiClient;

IMasterDeviceCommunication *Program::displayI2c;
ICharacterDisplay *Program::display;

ButtonTask *Program::buttonTask;
LcdDisplayTask *Program::lcdDisplayTask;
HttpRequestTask *Program::httpRequestTask;
PulseOximeterTask *Program::pulseOximeterTask;

void Program::SetupPeripherals()
{
	// Enable all the required clocks that will be used.
	ClockControl::SetGpioAClock(ClockControl::StatusEnum::On);
	ClockControl::SetGpioBClock(ClockControl::StatusEnum::On);
	ClockControl::SetGpioCClock(ClockControl::StatusEnum::On);

	// PA5 = LD2 on Nucleo-F446RE.
	boardLed = new Gpio(Gpio::PortEnum::PortA, 5,
						Gpio::ModeEnum::OutputPushPull,
						Gpio::ActivityEnum::High,
						Gpio::ResistorEnum::PullDown,
						Gpio::SpeedEnum::Low);

	// PC13 = B1 user button on Nucleo-F446RE. It is active low and pulled up,
	// and it is read through EXTI so no task has to poll it.
	boardButton = new Input(Gpio::PortEnum::PortC, 13,
							Gpio::ResistorEnum::PullUp,
							IPin::ActivityEnum::Low,
							IInput::ModeEnum::Interrupt);

	// PA2 and PA3 = USART2, wired to the ST-Link virtual COM port, where every measurement is traced.
	// 9600 baud moves about one character per millisecond, so the trace needs
	// room to be queued in one go: with the default buffer a single line would
	// leave the task waiting for the port instead of measuring.
	uart = new Uart(Uart::TxEnum::Usart2PinA2, Uart::RxEnum::Usart2PinA3,
					Uart::UartNumberEnum::Usart2, 9600,
					Uart::DataBitsEnum::Eight, Uart::ParityEnum::NoParity,
					64, TraceTransmitBufferSize);

	// PB8 and PB9 = I2C1, the bus of the pulse sensor.
	i2c = new I2cMaster(I2cBase::SdaEnum::I2c1PinB9, I2cBase::SclEnum::I2c1PinB8,
						I2cBase::I2cNumberEnum::I2c1, 100);

	// The sensor is only configured later, from the task that owns it, because resetting it needs timed waits.
	pulseSensor = new MAX30100(i2c);

	// PA9 and PA10 = USART1, wired to the AT firmware of the WiFi module. The
	// module is only brought up later, from the task that owns it, because
	// resetting it and joining a network takes seconds.
	espUart = new Uart(Uart::TxEnum::Usart1PinA9, Uart::RxEnum::Usart1PinA10,
					   Uart::UartNumberEnum::Usart1, EspBaudrate,
					   Uart::DataBitsEnum::Eight, Uart::ParityEnum::NoParity,
					   EspReceiveBufferSize, EspTransmitBufferSize);

	espDriver = new EspAtDriver(espUart);
	httpClient = new EspHttpClient(espDriver);

	// The session belongs to the client, not to the tasks: it opens it, renews
	// it when the server stops accepting it, and is the only thing here that
	// knows which endpoints the API is made of.
	apiClient = new ApiClient(httpClient, ApiBaseUrl, ApiEmail, ApiPassword);

	// PB10 and PB3 = I2C2, the bus of the display. It is kept apart from the one
	// of the sensor, so a redraw and a sample read never have to wait for each
	// other, and the display only costs two pins instead of the eleven the same
	// module needed when it was wired straight to the controller.
	displayI2c = new I2cMaster(I2cBase::SdaEnum::I2c2PinB3, I2cBase::SclEnum::I2c2PinB10,
							   I2cBase::I2cNumberEnum::I2c2, 100);

	// The PCF8574 of the backpack answers at 0x27 with its three address pins
	// left alone. A module built around a PCF8574A answers at 0x3F instead, and
	// soldering those pins moves the address within 0x20 to 0x27: pass the right
	// one as the second argument if the display stays blank. The power up
	// sequence runs later, from the task that owns the display, because it needs
	// timed waits.
	display = new LcdI2c(displayI2c);
}

void Program::SetupTasks()
{
	// Functionality:
	// - The MAX30100 sensor is read through the I2C1 bus, often enough that its
	//   buffer never fills up, and the samples become a heart rate and an
	//   oxygen saturation.
	// - While nothing covers the sensor, the LCD asks for a finger.
	// - While measuring, the LCD shows the progress and the led stays on.
	// - Once measured, the LCD shows the heart rate and the oxygen saturation,
	//   and both keep being refreshed while the finger stays on the sensor.
	//   Every new value is also traced through the USART2.
	// - When the finger leaves the sensor the measurement is finished, and it
	//   is posted to the API through the WiFi module, as long as both of its
	//   values came out plausible.
	// - The blue button throws the current measurement away and starts a new one.
	lcdDisplayTask = new LcdDisplayTask(display, "Iniciando...");

	// The display belongs to the measurement, so the uploads only announce the
	// network bring up and the login on it, and keep their own results to
	// themselves: those are traced through the serial port instead.
	httpRequestTask = new HttpRequestTask(apiClient, espDriver, WifiSsid, WifiPassword, lcdDisplayTask, false);

	pulseOximeterTask = new PulseOximeterTask(pulseSensor, boardLed, uart, lcdDisplayTask, httpRequestTask);
	buttonTask = new ButtonTask(boardButton, pulseOximeterTask);

	// Nothing is started here: every task registers itself when it is built and
	// Program::Start() launches all of them together.
}

void Program::Start()
{
	// Launches every task built during the setup, including the ones the
	// drivers create for themselves, such as the debounce task of each input.
	Task::StartAll();

	// Hands the CPU over to the scheduler. This call never returns, so there is
	// nothing to dispose of afterwards.
	osKernelStart();
}
