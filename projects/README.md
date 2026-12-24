# Projects

Apply what you've learned by building something complete. Each project says which module to finish first.

## Project List

1. [Traffic Light](01-traffic-light/README.md) — Run a traffic light with a pedestrian button.
2. [Temperature Display](02-temperature-display/README.md) — Read a temperature sensor and show the value on a small display.
3. [Motor Control](03-motor-control/README.md) — Control the speed and direction of a DC motor with a potentiometer.
4. [Data Logger](04-data-logger/README.md) — Record sensor values over time and send them to a computer.
5. [Final Project: Environment Monitor](05-final-project/README.md) — Combine sensors, a display, a motor-driven fan, and logging in one FreeRTOS application.

## How the Projects Are Built

Each project folder holds the code, a `Makefile`, and a guide (`README.md`). Build and flash from inside the folder:

```bash
cd projects/01-traffic-light
make          # build
make flash    # flash with STM32CubeProgrammer
```

The Makefiles use the shared startup code, linker script, and build rules in [examples/common/](../examples/common/README.md). Some projects also build drivers straight from a module example, instead of copying them: the [Temperature Display](02-temperature-display/README.md) reuses the I2C, TMP102, and UART drivers from module 08 without changing a line.

GitHub Actions builds every project after each change and checks its interrupt vectors. That proves that the code compiles and links, not that it works: test it on your board.

---

⬅️ [Previous: Debugging & Troubleshooting](../12-debugging/README.md) | [🏠 Home](../README.md)
