#ifndef PROGRAM_H_
#define PROGRAM_H_

class IPin;
class IInput;
class ICharacterDisplay;
class IHttpClient;
class IMasterDeviceCommunication;
class IPulseSensor;
class ISerialCommunication;
class ApiClient;
class EspAtDriver;
class ButtonTask;
class HttpRequestTask;
class LcdDisplayTask;
class PulseOximeterTask;

/**
 * Composition root of the application.
 *
 * SetupPeripherals() builds the drivers, SetupTasks() builds and launches the
 * tasks that use them, and Start() hands the CPU over to the scheduler.
 */
class Program
{
public:
	static void SetupPeripherals();
	static void SetupTasks();
	static void Start();

private:
	Program() = delete;

	// Peripherals.
	static IPin *boardLed;
	static IInput *boardButton;
	static ISerialCommunication *uart;

	// Pulse sensor.
	static IMasterDeviceCommunication *i2c;
	static IPulseSensor *pulseSensor;

	// Http client and the API it talks to.
	static ISerialCommunication *espUart;
	static EspAtDriver *espDriver;
	static IHttpClient *httpClient;
	static ApiClient *apiClient;

	// Character display and the bus it hangs from.
	static IMasterDeviceCommunication *displayI2c;
	static ICharacterDisplay *display;

	// Tasks.
	static ButtonTask *buttonTask;
	static LcdDisplayTask *lcdDisplayTask;
	static HttpRequestTask *httpRequestTask;
	static PulseOximeterTask *pulseOximeterTask;
};

#endif /* PROGRAM_H_ */
