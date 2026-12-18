# 🔌 Embedded-Systems-For-Beginners

Welcome to **Embedded-Systems-For-Beginners**! This repository is a hands-on, beginner-friendly roadmap to embedded systems: microcontrollers, C/C++, communication protocols, and basic hardware projects.

It starts with the basics of C and electronics and leads step by step to FreeRTOS, low-power design, and debugging real hardware. Every lesson opens with **In Simple Terms**, an everyday analogy that explains the idea before any technical detail appears.

> 🚧 **Work in progress:** lessons are being written module by module. Those marked **🚧 Draft** have only a topic list and an analogy so far; the others are complete.

---

## 🗺️ Learning Roadmap

The modules build on each other, so we recommend following them in order.

### [00. Prerequisites](00-prerequisites/README.md)
The C, number, and Git skills the rest of this guide builds on.

[Git Basics](00-prerequisites/git-basics.md) | [C Basics for Embedded](00-prerequisites/c-basics.md) | [Number Systems](00-prerequisites/number-systems.md) | [Bitwise Operations](00-prerequisites/bitwise-operations.md)

### [01. Electronics Basics](01-electronics-basics/README.md)
Just enough electronics to connect parts safely and understand why a circuit works.

[Voltage, Current & Resistance](01-electronics-basics/voltage-current-resistance.md) | [Resistors & LEDs](01-electronics-basics/resistors-and-leds.md) | [Pull-Up & Pull-Down Resistors](01-electronics-basics/pull-up-and-pull-down.md) | [Breadboards & Wiring](01-electronics-basics/breadboards.md) | [Reading Datasheets](01-electronics-basics/reading-datasheets.md)

### [02. Microcontroller Basics](02-microcontroller-basics/README.md)
What is inside the chip, and how software controls hardware.

[What Is a Microcontroller?](02-microcontroller-basics/what-is-a-microcontroller.md) | [Inside the STM32F446RE](02-microcontroller-basics/architecture.md) | [Memory: Flash & RAM](02-microcontroller-basics/memory.md) | [Clocks](02-microcontroller-basics/clocks.md) | [Registers](02-microcontroller-basics/registers.md)

### [03. Toolchain & Setup](03-toolchain-and-setup/README.md)
Install the tools, understand what they do, and get your first program onto the board.

[Installing the Tools](03-toolchain-and-setup/installation.md) | [The Build Process](03-toolchain-and-setup/build-process.md) | [Startup Code & Linker Script](03-toolchain-and-setup/startup-and-linker-script.md) | [Flashing the Board](03-toolchain-and-setup/flashing.md) | [Your First LED](03-toolchain-and-setup/first-led.md)

### [04. GPIO & Interrupts](04-gpio-and-interrupts/README.md)
Connect your program to the outside world and react to it.

[GPIO Output](04-gpio-and-interrupts/gpio-output.md) | [GPIO Input](04-gpio-and-interrupts/gpio-input.md) | [Debouncing](04-gpio-and-interrupts/debouncing.md) | [Interrupts](04-gpio-and-interrupts/interrupts.md)

### [05. Timers & PWM](05-timers-and-pwm/README.md)
Measure time, control brightness and speed, and recover from a frozen program.

[Timers](05-timers-and-pwm/timers.md) | [PWM](05-timers-and-pwm/pwm.md) | [Input Capture](05-timers-and-pwm/input-capture.md) | [Watchdog](05-timers-and-pwm/watchdog.md)

### [06. Analog Signals](06-analog/README.md)
Work with values between fully off and fully on.

[ADC](06-analog/adc.md) | [DAC](06-analog/dac.md) | [Filtering Noisy Signals](06-analog/filtering.md)

### [07. Communication Protocols](07-communication/README.md)
Let the microcontroller talk to computers, sensors, and other chips.

[UART](07-communication/uart.md) | [I2C](07-communication/i2c.md) | [SPI](07-communication/spi.md) | [CAN Bus](07-communication/can.md)

### [08. Sensors & Actuators](08-sensors-and-actuators/README.md)
Sense the world, move things, and wrap the hardware in clean drivers.

[Sensors](08-sensors-and-actuators/sensors.md) | [Motors](08-sensors-and-actuators/motors.md) | [Displays](08-sensors-and-actuators/displays.md) | [Writing a Driver](08-sensors-and-actuators/writing-a-driver.md)

### [09. Embedded C++](09-embedded-cpp/README.md)
Use C++ on a microcontroller where it helps, and know what it costs.

[Classes for Hardware](09-embedded-cpp/classes.md) | [RAII](09-embedded-cpp/raii.md) | [Templates](09-embedded-cpp/templates.md) | [What C++ Costs](09-embedded-cpp/cost-of-cpp.md)

### [10. FreeRTOS](10-rtos/README.md)
Run several jobs side by side and let them cooperate safely.

[What Is an RTOS?](10-rtos/rtos-basics.md) | [Tasks](10-rtos/tasks.md) | [Queues](10-rtos/queues.md) | [Semaphores](10-rtos/semaphores.md) | [Mutexes](10-rtos/mutexes.md)

### [11. Advanced Topics](11-advanced/README.md)
Move data without the CPU, save energy, and update firmware.

[DMA](11-advanced/dma.md) | [Low-Power Modes](11-advanced/low-power.md) | [Bootloaders](11-advanced/bootloader.md)

### [12. Debugging & Troubleshooting](12-debugging/README.md)
Find out why the hardware or the software isn't doing what you expect.

[Debugging with GDB](12-debugging/gdb.md) | [HardFaults](12-debugging/hardfault.md) | [Logic Analyzer](12-debugging/logic-analyzer.md) | [Common Errors](12-debugging/common-errors.md)

---

## 🚀 Hands-on Projects

1. [**Traffic Light**](projects/01-traffic-light/README.md): Run a traffic light with a pedestrian button.
2. [**Temperature Display**](projects/02-temperature-display/README.md): Read a temperature sensor and show the value on a small display.
3. [**Motor Control**](projects/03-motor-control/README.md): Control the speed and direction of a DC motor with a potentiometer.
4. [**Data Logger**](projects/04-data-logger/README.md): Record sensor values over time and send them to a computer.
5. [**Final Project: Environment Monitor**](projects/05-final-project/README.md): Combine sensors, a display, a motor-driven fan, and logging in one FreeRTOS application.

---

## 🛠️ What You Need

**Board:** ST **Nucleo-F446RE** (STM32F446RE, Arm Cortex-M4). It has a built-in ST-LINK for flashing and debugging, a user LED (PA5), and a user button (PC13), so the first lessons need only the board and a USB cable.

**Starter circuit:** the lessons keep returning to the same few parts, so you can leave them on the breadboard:

- Breadboard and jumper wires
- LEDs and 330 Ω resistors
- Push button
- 10 kΩ potentiometer
- I2C temperature sensor module that works at 3.3 V

**For later modules:** a small OLED display, a DC motor with a motor driver and its own power supply, a CAN transceiver, and an inexpensive logic analyzer. Each lesson will list exactly what it needs.

**Software:** STM32CubeIDE and STM32CubeMX (free, for Windows, Linux, and macOS) and a serial terminal. See [Installing the Tools](03-toolchain-and-setup/installation.md).

> ⚠️ The STM32F446RE works at **3.3 V**. Not every pin tolerates 5 V, so check the datasheet before connecting a 5 V module. Never power a motor directly from a GPIO pin.

---

## 🤝 Contributing

Contributions are welcome! Please read [CONTRIBUTING.md](CONTRIBUTING.md) for the lesson structure and workflow before opening a Pull Request.

---

## 📁 Repository Structure

```text
Embedded-Systems-For-Beginners/
├── README.md
├── CONTRIBUTING.md
├── LICENSE
├── 00-prerequisites/
├── 01-electronics-basics/
├── 02-microcontroller-basics/
├── 03-toolchain-and-setup/
├── 04-gpio-and-interrupts/
├── 05-timers-and-pwm/
├── 06-analog/
├── 07-communication/
├── 08-sensors-and-actuators/
├── 09-embedded-cpp/
├── 10-rtos/
├── 11-advanced/
├── 12-debugging/
├── examples/          # complete code examples, built by GitHub Actions
└── projects/
```

---

## 📜 License

Distributed under the MIT License. See [LICENSE](LICENSE) for more information.
