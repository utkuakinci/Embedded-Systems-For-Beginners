# What Is a Microcontroller?

A microcontroller is a complete small computer on a single chip. It hides inside washing machines, cars, keyboards, and thermostats, quietly doing one job. This lesson explains what makes it different from the computer on your desk, and introduces the board you will use throughout this guide.

## Topics Covered

- Microcontroller and microprocessor
- What "embedded" means
- Where microcontrollers are used
- Meet the Nucleo-F446RE

## In Simple Terms

A desktop computer is a **large restaurant** that can cook anything, with a lot of staff and a long opening routine. A microcontroller is a **small food truck**: one cook, a tiny kitchen, a fixed menu, and ready to serve moments after the power comes on. Everything it needs is inside the truck.

**Example:** a washing machine doesn't need to browse the web. It needs a small kitchen that reads buttons and runs a motor, every time, for years.

---

## Microcontroller and Microprocessor

The processor in a laptop is a **microprocessor** (MPU). It is very fast, but it can't do anything alone: memory, storage, and connections to the outside world are separate chips on the motherboard.

A **microcontroller** (MCU) puts all of this into one chip:

```mermaid
flowchart LR
    subgraph MCU["Microcontroller: one chip"]
        CPU["CPU"]
        F["Flash<br/>(program)"]
        R["RAM<br/>(variables)"]
        P["Peripherals<br/>(GPIO, timers, UART, ADC, ...)"]
    end
    P <--> W["LEDs, buttons,<br/>sensors, motors"]
```

| | Laptop processor (MPU) | STM32F446RE (MCU) |
|---|------------------------|-------------------|
| Clock speed | Several GHz | Up to 180 MHz |
| RAM | Many gigabytes, separate chips | 128 KB, inside the chip |
| Program storage | SSD, separate | 512 KB of flash, inside the chip |
| Operating system | Windows, Linux, macOS | Usually none |
| Start-up time | Seconds to minutes | A few milliseconds |
| Power | Tens of watts | Well under one watt |
| Price | Expensive | A few dollars |

The microcontroller is weaker in every number except the last three, and those are exactly what a washing machine needs.

### Programs without an operating system

On a laptop, the operating system starts your program, gives it memory, and talks to the hardware for it. On most microcontrollers, there is no operating system. Your program is the only software on the chip: it starts at power-on, runs forever, and controls the hardware directly. This is called **bare-metal** programming.

Later in this guide you will add **FreeRTOS**, a very small operating system for microcontrollers, when one program loop is no longer enough ([Module 10](../10-rtos/README.md)).

---

## What "Embedded" Means

An **embedded system** is a computer built into a device to do a specific job. Its user usually doesn't think of it as a computer at all.

Typical properties:

- **One job.** A thermostat measures and controls temperature, and nothing else.
- **Direct contact with the physical world.** It reads sensors and switches motors, valves, and lights.
- **Limited resources.** Memory, speed, and energy are tight, because every cent and every milliamp counts in a product made a million times.
- **It must not stop.** There is often no screen and nobody to press "restart".
- **Timing matters.** An airbag that fires half a second late is useless. A system that must react within a fixed time is called **real-time**.

---

## Where Microcontrollers Are Used

| Area | Examples |
|------|----------|
| Home | Washing machine, microwave, TV remote, smart plug |
| Cars | Engine control, airbags, ABS brakes, window motors. A modern car has dozens of microcontrollers |
| Computers | Keyboard, mouse, battery charger in a laptop |
| Industry | Motor drives, sensors, programmable controllers |
| Health | Blood glucose meter, infusion pump, hearing aid |
| Hobby | Drones, 3D printers, robots |

---

## Meet the Nucleo-F446RE

The **Nucleo-F446RE** is a development board made by ST. It carries an **STM32F446RE** microcontroller and everything you need to program it from a computer.

The chip's name tells you a lot about it:

| Part | Meaning |
|------|---------|
| STM32 | ST's family of 32-bit Arm microcontrollers |
| F4 | High-performance series with a Cortex-M4 core |
| 46 | The exact model in the F4 series |
| R | 64 pins |
| E | 512 KB of flash |

### What is on the board

| Part | What it does |
|------|--------------|
| STM32F446RE | Your microcontroller: Cortex-M4 core with FPU, up to 180 MHz, 512 KB flash, 128 KB RAM |
| ST-LINK/V2-1 | A second small chip at the top of the board. It flashes and debugs your STM32 over USB, and passes serial text from USART2 (pins PA2 and PA3) to your computer |
| LD1 (COM) | Shows the state of the ST-LINK: red, green, or blinking |
| LD2 (USER) | Green LED that **your program** controls, connected to pin PA5 |
| LD3 (PWR) | Red LED: the STM32 has power |
| B1 (USER) | Blue button that **your program** can read, connected to pin PC13 |
| B2 (RESET) | Black button: restarts the STM32 |
| Arduino connectors | Female headers on the top, compatible with Arduino Uno shields |
| ST morpho connectors | The two long rows of pins on both sides. They give access to almost every pin of the STM32 |

The **ST-LINK** part is the most important for you right now. Without it, you would need a separate programmer to load code into the chip. Thanks to it, one USB cable is enough for power, programming, debugging, and serial output.

> 💡 Look at the bottom of your board for a sticker such as **MB1136 C-02**. It shows the board's hardware version, which you will need in [Clocks](clocks.md).

---

## Common Mistakes

| Mistake | Better |
|---------|--------|
| "A microcontroller is a slow PC" | It is a different tool for a different job: small, cheap, reliable, and quick to start |
| Expecting `printf` to show up on a screen | There is no screen. You will send text over the ST-LINK's serial connection ([UART](../07-communication/uart.md)) |
| Expecting the program to end | Firmware runs in an endless loop. There is nothing to return to |
| Confusing B1 and B2 | B1 (blue) is for your program; B2 (black) resets the chip |

---

## Try It Yourself

1. Find three devices at home that probably contain a microcontroller. For each one, describe its "one job".
2. Look at your Nucleo board and find LD1, LD2, LD3, B1, and B2.
3. Plug the board into your computer. Which LEDs light up? Compare with the descriptions above.
4. The chip on a similar board is called STM32F446**ZE**. Guess what is different, then check your guess in the datasheet's ordering information.
5. Why does a TV remote not need an operating system? Name one device where you think one would be useful.

---

[⬆️ Microcontroller Basics](README.md) | [Next: Inside the STM32F446RE](architecture.md) ➡️
