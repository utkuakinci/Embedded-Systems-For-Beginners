# UART

So far, the board could only show you something with an LED or in the debugger. With a **UART** (universal asynchronous receiver-transmitter), it can send text to your computer and receive commands from it. A UART is also how GPS receivers, Bluetooth and Wi-Fi modules, and many other devices talk. This lesson sends text to a serial terminal, explains what travels on the wire, and receives characters with an interrupt.

## Topics Covered

- TX, RX, and common ground
- Baud rate and frame format
- Printing to a serial terminal through the ST-LINK
- Receiving with interrupts

## In Simple Terms

UART is **two people talking on the phone**. Each one's mouth goes to the other's ear, so **TX connects to RX**. There is no shared clock, so both must agree on the speaking speed (**baud rate**) beforehand. If one speaks at double speed, the other hears gibberish.

**Example:** the board sends `Hello` at 115200 baud. Set the terminal to 9600 and you see strange characters instead.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | USART2 is connected to the ST-LINK on the board |
| USB cable | The same one you flash with |
| A serial terminal on the PC | See [Installation](../03-toolchain-and-setup/installation.md#step-4-a-serial-terminal) |

## Wiring

None. The ST-LINK on the Nucleo is also a **USB-to-serial adapter**. USART2 of the STM32 is connected to it on the board (UM1724, section 7.10), and the PC sees it as a serial port, the **virtual COM port**:

```mermaid
flowchart LR
    S["STM32<br/>USART2"] -- "PA2 (TX)" --> L["ST-LINK"]
    L -- "PA3 (RX)" --> S
    L <-- "USB" --> P["PC<br/>serial terminal"]
```

---

## TX, RX, and Ground

A UART connection needs three wires:

| Wire | Direction |
|------|-----------|
| **TX** (transmit) | Data going out |
| **RX** (receive) | Data coming in |
| **GND** | The common reference: a voltage only means something compared to a ground both sides share |

TX of one device goes to RX of the other, and the other way around:

```text
   Device A               Device B
   ┌──────┐               ┌──────┐
   │   TX ├──────┐ ┌──────┤ TX   │
   │      │       ╳       │      │
   │   RX ├──────┘ └──────┤ RX   │
   │  GND ├───────────────┤ GND  │
   └──────┘               └──────┘
```

Each direction has its own wire, so both sides can send at the same time (**full duplex**).

> ⚠️ The STM32 uses **3.3 V** levels: 1 is 3.3 V, 0 is 0 V. A real RS-232 port, the old 9-pin connector on PCs and industrial devices, uses about ±12 V and inverted logic. Never connect it directly: use a level converter. For USB-to-serial adapters, choose one with 3.3 V levels.

---

## Baud Rate and Frame Format

There is no clock wire. Both sides only agree on how long one bit lasts. The **baud rate** is the number of bits per second:

| Baud rate | Time per bit |
|-----------|--------------|
| 9600 | 104 µs |
| 115200 | 8.68 µs |

When nothing is sent, the line stays at 1 (**idle**). A byte travels in a **frame**:

```text
idle  start  b0  b1  b2  b3  b4  b5  b6  b7  stop  idle
 ───┐      ┌───┐                   ┌───┐   ┌──────────
    │      │   │                   │   │   │
    └──────┘   └───────────────────┘   └───┘
       0     1   0   0   0   0   0   1   0    1
              'A' = 0x41 = 0100 0001, least significant bit first
```

1. The **start bit** (0) tells the receiver "a byte begins now". From this edge, it times the following bits.
2. **8 data bits**, the least significant bit first.
3. The **stop bit** (1) brings the line back to idle, ready for the next start bit.

Optionally, a **parity bit** before the stop bit lets the receiver detect a single wrong bit. The most common setting has none and is written **8N1**: 8 data bits, no parity, 1 stop bit.

With 8N1, every byte takes 10 bits. At 115200 baud, that is at most **11 520 bytes per second**.

### How exact must the baud rate be?

The receiver re-synchronizes on every start bit, so small differences don't add up over many bytes, only over the 10 bits of one frame. With the settings in this lesson, the receiver of the STM32 tolerates a total difference of about **3.3 %** between both sides (RM0390, Table 161).

That is why the [HSI](../02-microcontroller-basics/clocks.md#is-1--accurate-enough), with its 1 % accuracy, is good enough for a UART.

---

## Setting Up USART2 with Registers

The STM32F446 has four USARTs and two UARTs. The extra "S" (synchronous) means that a USART can also send a clock. You won't need that here.

```c
RCC_APB1ENR |= (1U << 17);                 /* USART2EN */

/* PA2 = TX, PA3 = RX: alternate function 7 */
GPIOA_MODER |= (2U << (2U * 2U)) | (2U << (3U * 2U));
GPIOA_AFRL  |= (7U << (2U * 4U)) | (7U << (3U * 4U));

USART2_BRR = (8U << 4) | 11U;              /* 115200 baud at 16 MHz */
USART2_CR1 = (1U << 13)                    /* UE: USART on */
           | (1U << 3)                     /* TE: transmitter on */
           | (1U << 2);                    /* RE: receiver on */
```

| Register | Field | Meaning | RM0390 |
|----------|-------|---------|--------|
| `USART_SR` | bit 7 `TXE` | The data register is empty: you can write the next byte | 25.6.1 |
| `USART_SR` | bit 5 `RXNE` | A byte has arrived. Cleared by reading `DR` | 25.6.1 |
| `USART_SR` | bit 3 `ORE` | Overrun: a byte arrived before the previous one was read | 25.6.1 |
| `USART_DR` | bits 8:0 | Write: the byte to send. Read: the byte received | 25.6.2 |
| `USART_BRR` | bits 15:4, 3:0 | Baud rate divider: whole part and sixteenths | 25.6.3 |
| `USART_CR1` | bits 13, 5, 3, 2 | `UE` on, `RXNEIE` receive interrupt, `TE` transmit, `RE` receive | 25.6.4 |

With the reset settings (8 data bits, no parity, 1 stop bit), the frame is already 8N1.

### Calculating BRR

The UART divides its bus clock. With the default 16× oversampling (RM0390, section 25.4.4):

```text
                  f_PCLK           16 000 000
USARTDIV  =  ──────────────  =  ──────────────  =  8.68
              16 × baud         16 × 115 200

whole part:  8
fraction:    0.68 × 16 = 10.9  →  11

BRR = (8 << 4) | 11 = 0x8B
```

The real baud rate is 16 000 000 / (16 × 8.6875) = 115 108, only **0.08 %** off (RM0390, Table 152).

> ⚠️ `BRR` depends on the bus clock. If you change the [system clock](../02-microcontroller-basics/clocks.md) later, calculate `BRR` again, or the terminal shows garbage.

---

## Sending Text

To send a byte, wait until `TXE` says the data register is free, then write to it:

```c
static void uart_putc(char c)
{
    while ((USART2_SR & (1U << 7)) == 0U)  /* TXE */
    {
    }
    USART2_DR = (uint8_t)c;
}

static void uart_puts(const char *s)
{
    while (*s != '\0')
    {
        uart_putc(*s++);
    }
}
```

`uart_puts("Hello\r\n")` sends 7 bytes. Terminals expect two characters at the end of a line:

| Characters | Name | What the terminal does |
|------------|------|------------------------|
| `\r` (13) | Carriage return | Moves the cursor back to the start of the line |
| `\n` (10) | Line feed | Moves the cursor down one line |

Without `\r`, every line starts further to the right, like a staircase.

### Printing numbers

There is no `printf` in the bare-metal examples: they are linked without the C library to keep them small. A number is turned into digits by hand:

```c
static void uart_putdec(uint32_t value)
{
    char text[10];
    uint32_t n = 0U;

    do
    {
        text[n++] = (char)('0' + (value % 10U));   /* last digit first */
        value /= 10U;
    } while (value != 0U);

    while (n > 0U)
    {
        uart_putc(text[--n]);                      /* print them in reverse */
    }
}
```

A CubeIDE project includes the C library, so `printf` works there once its output goes to the UART. See [The Same with CubeMX and the HAL](#the-same-with-cubemx-and-the-hal).

---

## Receiving with an Interrupt

The simplest way to receive is to wait for `RXNE` in a loop. But while the program waits, it does nothing else. And while it does something else, it doesn't read `DR`.

At 115200 baud, a new byte can arrive every 87 µs. If the previous byte hasn't been read by then, the new one is lost and `ORE` is set. That is an **overrun**.

The [interrupt](../04-gpio-and-interrupts/interrupts.md) solution: set `RXNEIE`, and every received byte calls `USART2_IRQHandler`, interrupt position 38 (RM0390, Table 38). The handler only copies the byte into a **ring buffer**, and the main loop takes it out when it has time:

```mermaid
flowchart LR
    U["USART2<br/>byte received"] -- "RXNE interrupt" --> H["USART2_IRQHandler<br/>writes at head"]
    H --> B[("ring buffer<br/>64 bytes")]
    B --> M["main loop<br/>reads at tail"]
```

```c
#define RX_SIZE  64U                       /* a power of two */

static volatile uint8_t  rx_buffer[RX_SIZE];
static volatile uint32_t rx_head;          /* written only by the handler */
static volatile uint32_t rx_tail;          /* written only by the main loop */

void USART2_IRQHandler(void)
{
    uint32_t status = USART2_SR;

    if ((status & ((1U << 5) | (1U << 3))) != 0U)      /* RXNE or ORE */
    {
        uint8_t  byte = (uint8_t)USART2_DR;            /* clears both flags */
        uint32_t next = (rx_head + 1U) & (RX_SIZE - 1U);

        if (next != rx_tail)                           /* room left? */
        {
            rx_buffer[rx_head] = byte;
            rx_head = next;
        }
    }
}
```

A ring buffer is a normal array whose end is joined to its beginning. `head` is where the next byte goes in, `tail` is where the next byte comes out. When `head == tail`, the buffer is empty.

Each index is written by only one side, so the handler and the main loop never change the same variable. That avoids the [half-finished updates](../04-gpio-and-interrupts/interrupts.md#watch-out-for-half-finished-updates) of the interrupts lesson.

> 💡 Test `ORE` in the handler as well. An overrun also triggers this interrupt, and only reading `SR`, then `DR` clears it (RM0390, section 25.6.1). A handler that ignores it can be called again and again without ever clearing it.

The [UART echo example](../examples/07-uart-echo/README.md) sends back everything you type and switches LD2 with `1` and `0`.

---

## The Same with CubeMX and the HAL

For a Nucleo board, CubeMX already sets up USART2 on PA2 and PA3 at 115200 baud, 8N1. Only the interrupt has to be enabled: in *Connectivity → USART2 → NVIC Settings*, check the **USART2 global interrupt**.

Sending:

```c
  /* USER CODE BEGIN 2 */
  const char text[] = "Hello\r\n";
  HAL_UART_Transmit(&huart2, (uint8_t *)text, sizeof(text) - 1U, 100);   /* timeout 100 ms */
  /* USER CODE END 2 */
```

Receiving one byte at a time with an interrupt. The HAL calls the callback when the byte has arrived, and the callback starts the next reception:

```c
/* USER CODE BEGIN 0 */
static uint8_t rx_byte;
/* USER CODE END 0 */

  /* USER CODE BEGIN 2 */
  HAL_UART_Receive_IT(&huart2, &rx_byte, 1);
  /* USER CODE END 2 */

/* USER CODE BEGIN 4 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2)
    {
        /* use rx_byte here, or put it into a ring buffer */
        HAL_UART_Receive_IT(&huart2, &rx_byte, 1);   /* wait for the next byte */
    }
}
/* USER CODE END 4 */
```

### printf over the UART

In a CubeIDE project, `printf` hands every character to a function called `__io_putchar` (in the generated `syscalls.c`). Write that function, and `printf` prints to the terminal:

```c
/* USER CODE BEGIN 4 */
int __io_putchar(int ch)
{
    uint8_t c = (uint8_t)ch;
    HAL_UART_Transmit(&huart2, &c, 1, 10);
    return ch;
}
/* USER CODE END 4 */
```

```c
printf("raw = %lu\r\n", (unsigned long)raw);
```

> 💡 `printf` is convenient, but it adds several kilobytes of code and is slow. Don't call it in an interrupt handler.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| Nothing appears in the terminal | Wrong COM port, the port is open in another program, or `TE` / `UE` isn't set |
| Strange characters instead of text | The baud rate differs: in the terminal, or `BRR` was calculated for another clock |
| Lines form a staircase | `\n` without `\r` |
| Text appears, but typing does nothing | `RE` or `RXNEIE` isn't set, or the interrupt isn't enabled in the NVIC |
| Characters get lost when typing fast or pasting | The receive loop is too slow: use an interrupt and a ring buffer |
| Two boards don't understand each other | TX to TX instead of TX to RX, or no common GND |

---

## Try It Yourself

1. Change the greeting of the [UART echo example](../examples/07-uart-echo/README.md) to your name. Then set the terminal to 9600 baud and look at the result.
2. Add a command: when you type `s`, the board prints how many bytes it has received so far, using `uart_putdec`.
3. Read a whole line: collect characters until Enter, then react to words like `on` and `off` instead of single characters.
4. Combine this lesson with the [ADC](../06-analog/adc.md): print the potentiometer reading in millivolts ten times per second.
5. Comment out the line that reads `DR` in the handler. What happens, and why?

---

[⬆️ Communication Protocols](README.md) | [Next: I2C](i2c.md) ➡️
