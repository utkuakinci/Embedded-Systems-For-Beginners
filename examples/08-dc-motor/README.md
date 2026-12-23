# Motors: DC Motor with a TB6612FNG

Controls the speed and direction of a small DC motor through a **TB6612FNG** motor driver. A potentiometer sets the speed: the middle position stops the motor, turning it one way drives forward, the other way backward. Holding **B1** brakes.

It belongs to the lesson [Motors](../../08-sensors-and-actuators/motors.md).

## Wiring

TB6612FNG breakout boards are sold by several makers. The pin names below come from the chip's datasheet and are printed on most boards.

| TB6612FNG board | Connect to | Note |
|-----------------|------------|------|
| VCC | 3V3 (CN6) | Logic supply, 2.7 V to 5.5 V |
| GND | GND of the Nucleo **and** of the motor supply | Common ground |
| VM | + of the motor supply | 2.5 V to 13.5 V, for example 4 AA batteries |
| STBY | 3V3 | High = driver enabled. Low = standby |
| PWMA | D12 (PA6, CN5) | Speed |
| AIN1 | D7 (PA8, CN9) | Direction |
| AIN2 | D8 (PA9, CN5) | Direction |
| AO1, AO2 | The two motor wires | |

| Potentiometer pin | Nucleo |
|-------------------|--------|
| One outer pin | 3V3 |
| Middle pin | A0 (PA0, CN8) |
| Other outer pin | GND |

Values from the TB6612FNG datasheet, "Operating Range". One channel delivers up to 1.0 A continuously at VM ≥ 4.5 V: enough for small hobby motors, not for large ones.

> ⚠️ Never power the motor from the Nucleo's 3V3 or 5V pins. The motor's current goes from VM through the driver to the motor. Only the control signals and the common GND go to the Nucleo.

## Try It

| Potentiometer | `target` | Motor |
|---------------|----------|-------|
| Middle | 0 | Stops (coasts) |
| Towards 3V3 | Up to +800 | Forward, faster and faster |
| Towards GND | Down to −800 | Backward |
| Any, B1 held | — | Brakes hard |

Turn the potentiometer quickly from one end to the other: `speed` follows `target` within half a second, passing through 0 instead of reversing instantly. If the motor turns the wrong way, swap its two wires.

## Build and Flash

```bash
make          # build build/dc_motor.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
