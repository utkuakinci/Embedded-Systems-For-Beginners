# FreeRTOS: Queue

Two producers send messages into one queue: a task that watches the potentiometer, and the UART interrupt for every typed character. One consumer task takes them out in order and prints them. When nothing arrives for 3 seconds, its wait times out.

It belongs to the lesson [Queues](../../10-rtos/queues.md).

## Wiring

Optional: a potentiometer with its middle pin on **A0**, the outer pins on 3V3 and GND. Without it, A0 floats and sends random values.

## Try It

Open a serial terminal at **115200 baud** and press reset (B2):

```text
FreeRTOS queue example. Turn the potentiometer or type something.
A0 = 2051   (0 more waiting)
nothing new for 3 s
A0 = 2187   (0 more waiting)
A0 = 2390   (0 more waiting)
key 'h'   (0 more waiting)
key 'i'   (0 more waiting)
```

- Turn the potentiometer: a message for every change larger than 40 counts.
- Type: a message for every key. Paste a long text: "more waiting" shows how the queue fills up and empties again.
- Leave everything alone: every 3 seconds, `nothing new for 3 s`.

In the debugger, `sent_by_sensor`, `sent_by_interrupt`, `queue_full`, and `timeouts` count what happened.

## Build and Flash

The FreeRTOS kernel is a git submodule. Fetch it once after cloning:

```bash
git submodule update --init
```

```bash
make          # build build/rtos_queue.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md), the FreeRTOS configuration in [freertos/](../freertos/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
