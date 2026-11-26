# Heart Rate & SpO2 Monitor – Firmware

Firmware for a connected pulse oximeter built on an **STM32 Nucleo-F446RE** (ARM Cortex-M4). It reads a **MAX30100** optical sensor, calculates heart rate and blood oxygen saturation (SpO2), shows the results on an **I2C character LCD** and posts every finished measurement to a **REST API over Wi-Fi**.

Written in **C++ on top of FreeRTOS**, with its own object-oriented hardware abstraction layer instead of the auto-generated HAL code.

> Final project for *Técnicas Digitales II and Medidas Electronicas I*, Electronic Engineering, UTN.BA (2026). Group project.
> Hardware design: see [HeartRate_SpO2_PCB](https://github.com/valebank/HeartRate_SpO2_PCB).

---

## Features

- Heart rate (BPM) and SpO2 (%) measurement from the red and infrared signals of the MAX30100.
- Finger detection: the LCD asks for a finger, shows the progress while measuring and then the results, which keep updating while the finger stays on the sensor.
- Measurements are sent to a REST API when the finger is removed, only if both values are plausible.
- Session handling with access and refresh tokens (`/api/account/token`, `/api/account/refresh`, `/api/measurement`).
- Automatic Wi-Fi reconnection and sensor recovery if it stops answering.
- User button (interrupt-driven, with debounce) to discard the current measurement and start a new one.
- Every measurement is traced through the ST-Link virtual COM port for debugging.

## Hardware

| Component | Interface | Pins (Nucleo-F446RE) |
|---|---|---|
| MAX30100 pulse oximetry sensor | I2C1 @ 100 kHz | PB9 (SDA), PB8 (SCL) |
| 16x2 LCD (HD44780 + PCF8574 backpack, 0x27) | I2C2 @ 100 kHz | PB3 (SDA), PB10 (SCL) |
| ESP Wi-Fi module (AT firmware) | USART1 @ 115200 baud | PA9 (TX), PA10 (RX) |
| Debug trace (ST-Link VCP) | USART2 @ 9600 baud | PA2 (TX), PA3 (RX) |
| User button B1 | EXTI interrupt | PC13 |
| Status LED LD2 | GPIO | PA5 |

The sensor and the display use separate I2C buses, so a display refresh never delays a sensor read.

## Software architecture

The firmware is organized in layers, each one depending only on interfaces of the layer below:

```
Core/Src/
├── Tasks/            FreeRTOS tasks: PulseOximeter, LcdDisplay, HttpRequest, Button
├── Services/         Application logic
│   ├── PulseOximeter/   SpO2 and heart rate calculation, signal averaging
│   ├── Api/             REST API client with token handling
│   └── Json/            Lightweight JSON reader and writer
├── Drivers/          Device drivers: MAX30100, MAX30102, HD44780 LCD over I2C, ESP AT driver and HTTP client
├── Interfaces/       Abstract interfaces (serial, I2C, display, sensor, HTTP, RTOS primitives)
├── HAL/              Own C++ wrappers for GPIO, inputs, UART, I2C (master/slave), clocks and interrupts
├── FreeRTOS/         C++ wrappers for tasks, queues, mutexes, semaphores and timers
├── Models/           API request and response models
└── SysInit/          STM32CubeMX generated startup code
```

### Tasks

| Task | Responsibility |
|---|---|
| `PulseOximeterTask` | Reads the sensor often enough to keep its FIFO from overflowing, updates the measurement state and traces results. |
| `LcdDisplayTask` | Owns the display and redraws it when other tasks request it. |
| `HttpRequestTask` | Owns the Wi-Fi module: joins the network, opens the API session and posts measurements received through a queue, so the measuring task never blocks on the network. |
| `ButtonTask` | Restarts the measurement when the user button is pressed. |

Tasks communicate through queues and task notifications instead of shared variables.

### Signal processing

The heart rate is obtained from the time between pulses detected in the infrared signal. SpO2 is calculated from the ratio between the AC/DC components of the red and infrared signals over a sample window, converted to a percentage with the empirical relation from the MAX3010x application note. A pulse-presence check tells a real finger apart from ambient light reaching the photodiode.

## Build and flash

1. Open the project in **STM32CubeIDE** (File → Import → Existing Projects into Workspace).
2. Set the Wi-Fi network and the API credentials (see *Configuration*).
3. Build the project (Debug configuration).
4. Connect the Nucleo-F446RE over USB and run it with the included launch configuration.
5. Open a serial terminal at **9600 baud** on the ST-Link COM port to see the trace.

## Configuration

The Wi-Fi network, the API base URL and the device credentials are set in `Core/Src/Program.cpp` before flashing. They are not included in this repository.

## Tech stack

C, C++ · FreeRTOS (CMSIS-RTOS v2) · STM32F446RE (ARM Cortex-M4) · STM32CubeIDE · I2C · UART · EXTI interrupts · ESP AT commands · HTTP / REST · JSON · Altium Designer (PCB)

## Authors
 [Valeria Bank](https://www.linkedin.com/in/valeria-bank-324197200/)
 [Luca Rimondini](https://www.linkedin.com/in/luca-rimondini-0b70a01b7/)
 [Candelaria Binetti](https://www.linkedin.com/in/candelaria-binetti-8143a8213/)
 [Camila López](https://www.linkedin.com/in/camila-l%C3%B3pez-519ab7218/)
 [Milagros Belén Rojas](https://www.linkedin.com/in/milagrosbelenrojas/)
