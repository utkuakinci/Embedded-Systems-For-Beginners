# Motors: Servo

A hobby servo follows a potentiometer: turn the knob, and the servo arm turns with it. TIM3 makes the servo signal, a 50 Hz pulse between 1 and 2 ms long.

It belongs to the lesson [Motors](../../08-sensors-and-actuators/motors.md).

## Wiring

> ⚠️ Don't power the servo from the Nucleo. Its motor draws current spikes that can reset the board or overload its regulator. Use a separate 5 V supply, for example 4 AA batteries or a 5 V adapter, and connect its GND to the Nucleo's GND.

| Servo wire (usual colors) | Connect to |
|---------------------------|------------|
| Brown or black: GND | GND of the 5 V supply **and** GND of the Nucleo |
| Red: power | +5 V of the separate supply |
| Orange or yellow: signal | D12 (PA6, CN5) |

| Potentiometer pin | Nucleo |
|-------------------|--------|
| One outer pin | 3V3 |
| Middle pin | A0 (PA0, CN8) |
| Other outer pin | GND |

## Try It

Turn the potentiometer: the servo follows. In the debugger, add `raw`, `pulse_us`, and `angle` to **Live Expressions**:

| Potentiometer | `pulse_us` | Servo |
|---------------|------------|-------|
| GND side | 1000 | One end of the range |
| Middle | about 1500 | Center |
| 3V3 side | 2000 | Other end |

Most servos turn about 90° to 180° for 1 to 2 ms. Exactly how far depends on the model. If yours stops short of its full range, widen `PULSE_MIN_US` and `PULSE_MAX_US` in small steps, and stop as soon as the servo buzzes at an end.

## Build and Flash

```bash
make          # build build/servo.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
