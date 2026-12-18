# Interrupts

With polling, your program has to keep looking at the button, and it misses everything that happens while it is busy. An **interrupt** turns this around: the hardware notices the event and makes the CPU run a function of yours right away, then lets the program continue where it was. This lesson follows a button press from the pin to your function, and shows the rules for writing that function safely.

## Topics Covered

- Polling and interrupts
- What the CPU does when an interrupt arrives
- EXTI and the NVIC
- Writing an interrupt handler
- Priorities
- Sharing data with the main loop (`volatile`)

## In Simple Terms

An interrupt is a **doorbell**. Without one, you would have to walk to the door every minute to check whether someone is there (**polling**). With a doorbell, you get on with your work, and when it rings you pause, answer the door, and continue where you left off. Keep the visit short: while you chat at the door, your work is waiting.

**Example:** the main loop keeps blinking an LED. Pressing the button "rings the bell": the interrupt handler runs briefly, and then the blinking continues.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | Uses the on-board LED **LD2** (PA5) and the button **B1** (PC13) |

---

## Polling and Interrupts

Take a program that blinks an LED with a 500 ms delay and should switch speed when you press B1. With polling, the button is only read between two delays, so a quick press is often missed ([GPIO Input](gpio-input.md#polling)).

With an interrupt, the hardware watches the pin all the time. The moment it sees the press, it stops the main loop, even in the middle of the delay, runs the handler, and returns.

```mermaid
sequenceDiagram
    participant M as Main loop
    participant H as EXTI15_10_IRQHandler
    M->>M: toggle LED, delay...
    Note over M: B1 is pressed
    M->>H: CPU saves its place and jumps
    H->>H: clear the pending bit, change the speed flag
    H->>M: CPU returns
    M->>M: ...rest of the delay, toggle LED
```

The main loop doesn't need a single line of code for the button.

---

## What the CPU Does

When an interrupt arrives, the Cortex-M4 does this in hardware, without any code from you:

1. It finishes the current instruction.
2. It saves eight registers (R0 to R3, R12, LR, PC, and the status register xPSR) on the stack. This is what lets the main program continue later as if nothing happened.
3. It reads the handler's address from the [vector table](../03-toolchain-and-setup/startup-and-linker-script.md#the-vector-table).
4. It runs the handler.
5. When the handler returns, it restores the eight registers, and the main program continues.

Steps 1 to 3 take about 12 clock cycles: less than a microsecond at 16 MHz. Because the CPU saves the registers itself, a handler is a normal C function: `void name(void)`.

---

## The Path of a Button Press

Three blocks lie between the pin and your handler:

```mermaid
flowchart LR
    P["PC13"] --> S["SYSCFG<br/>EXTICR4:<br/>line 13 = port C"]
    S --> E["EXTI<br/>line 13:<br/>falling edge?<br/>unmasked?"]
    E --> N["NVIC<br/>interrupt 40<br/>enabled? priority?"]
    N --> C["CPU<br/>EXTI15_10_IRQHandler"]
```

| Block | Part of | Job |
|-------|---------|-----|
| **SYSCFG** | STM32 | Selects which port is connected to each EXTI line |
| **EXTI** (external interrupt controller) | STM32 | Detects edges on its lines and raises an interrupt request (RM0390, chapter 10) |
| **NVIC** (nested vectored interrupt controller) | Cortex-M4 core | Collects all interrupt requests, decides which one runs first, and starts the handler |

### EXTI lines

EXTI has 16 lines for GPIO pins, one per pin **number**. Line 13 can be connected to PA13, PB13, PC13, and so on, but only to one of them at a time. So PC13 and PA13 can't both trigger interrupts.

The lines share interrupt handlers:

| EXTI lines | NVIC position | Handler |
|------------|---------------|---------|
| 0, 1, 2, 3, 4 | 6, 7, 8, 9, 10 | `EXTI0_IRQHandler` ... `EXTI4_IRQHandler`, one each |
| 5 to 9 | 23 | `EXTI9_5_IRQHandler`, shared |
| 10 to 15 | 40 | `EXTI15_10_IRQHandler`, shared |

A shared handler must check which line triggered it, by reading the pending register `EXTI_PR`.

---

## Setting It Up with Registers

The [button interrupt example](../examples/04-button-interrupt/README.md) sets up the whole path in five steps. Every address and bit comes from RM0390.

```c
/* 1. Clocks: GPIOA, GPIOC, and SYSCFG (on APB2) */
RCC_AHB1ENR |= (1U << 0) | (1U << 2);       /* GPIOAEN, GPIOCEN */
RCC_APB2ENR |= (1U << 14);                  /* SYSCFGEN */

/* 2. Pins: PA5 output, PC13 input */
GPIOA_MODER &= ~(3U << (LD2_PIN * 2U));
GPIOA_MODER |=  (1U << (LD2_PIN * 2U));
GPIOC_MODER &= ~(3U << (B1_PIN * 2U));

/* 3. SYSCFG: connect EXTI line 13 to port C (EXTI13[3:0] = 0010, bits 7:4) */
SYSCFG_EXTICR4 &= ~(0xFU << 4);
SYSCFG_EXTICR4 |=  (0x2U << 4);

/* 4. EXTI: falling edge only (press = high to low), then unmask line 13 */
EXTI_RTSR &= ~(1U << B1_PIN);
EXTI_FTSR |=  (1U << B1_PIN);
EXTI_PR    =  (1U << B1_PIN);               /* clear anything pending from before */
EXTI_IMR  |=  (1U << B1_PIN);

/* 5. NVIC: priority, then enable interrupt 40 */
NVIC_IPR_BYTE(EXTI15_10_IRQn) = (uint8_t)(5U << 4);   /* only the upper 4 bits exist */
NVIC_ISER1 = (1U << (EXTI15_10_IRQn - 32U));
```

| Step | Register | Section in RM0390 |
|------|----------|-------------------|
| 1 | `RCC_APB2ENR` bit 14 `SYSCFGEN`: SYSCFG has its own clock | 6.3.14 |
| 3 | `SYSCFG_EXTICR4` field `EXTI13`: `0010` = port C. Lines 12 to 15 are in `EXTICR4` | 8.2.6 |
| 4 | `EXTI_FTSR` / `EXTI_RTSR`: falling / rising edge. Both may be set | 10.3.3, 10.3.4 |
| 4 | `EXTI_IMR`: 1 = the line may raise an interrupt (unmasked) | 10.3.1 |
| 5 | NVIC registers: the enable register `ISER1` covers interrupts 32 to 63, so interrupt 40 is bit 8 | Cortex-M4 core |

> 💡 The EXTI registers have no port in their names: line 13 means "pin 13 of the port that SYSCFG selected".

---

## Writing the Handler

```c
/* The name must match the vector table in common/startup.c exactly */
void EXTI15_10_IRQHandler(void)
{
    if ((EXTI_PR & (1U << B1_PIN)) != 0U)
    {
        EXTI_PR = (1U << B1_PIN);      /* clear the pending bit by writing 1 (rc_w1) */
        fast_mode ^= 1U;               /* keep the handler short: just change a flag */
        press_count++;
    }
}
```

Three things are essential:

- **The exact name.** The startup code defines `EXTI15_10_IRQHandler` as a weak alias of `Default_Handler` ([Startup Code & Linker Script](../03-toolchain-and-setup/startup-and-linker-script.md#the-startup-code-in-a-cubemx-project)). Your function replaces it only if the name matches letter for letter. A typo compiles without any warning, and the first press sends the CPU into the endless loop of `Default_Handler`.
- **Clearing the pending bit.** The EXTI keeps `PR13` set until you clear it, by writing **1** to it (access type `rc_w1`). If you forget, the handler runs again immediately after it returns, forever, and the main loop never runs again.
- **Checking the line.** This handler is shared by lines 10 to 15. The `if` makes sure it was line 13.

The main loop only reads the flag:

```c
while (1)
{
    GPIOA_ODR ^= (1U << LD2_PIN);
    delay(fast_mode ? 100000U : 500000U);
}
```

Press B1: the blinking changes speed at once.

---

## The Same with CubeMX and the HAL

1. In CubeMX, PC13 is already set to **GPIO_EXTI13** by the board selector. In *System Core → GPIO*, select PC13 and check that *GPIO mode* is **External Interrupt Mode with Falling edge trigger detection**.
2. In *System Core → NVIC*, enable **EXTI line[15:10] interrupts**.
3. Generate the code.

CubeMX writes the handler for you, in `stm32f4xx_it.c`:

```c
void EXTI15_10_IRQHandler(void)
{
  HAL_GPIO_EXTI_IRQHandler(B1_Pin);
}
```

`HAL_GPIO_EXTI_IRQHandler()` checks and clears the pending bit, then calls a **callback** function. The HAL defines it as a weak, empty function, and you write your own version in `main.c`:

```c
/* USER CODE BEGIN 0 */
volatile uint8_t fast_mode = 0;
/* USER CODE END 0 */

/* ... */

/* USER CODE BEGIN 4 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    if (GPIO_Pin == B1_Pin)
    {
        fast_mode ^= 1U;
    }
}
/* USER CODE END 4 */
```

```c
    /* USER CODE BEGIN 3 */
    HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);
    HAL_Delay(fast_mode ? 100 : 500);
  }
  /* USER CODE END 3 */
```

One callback serves all EXTI lines. The parameter tells you which pin triggered it.

---

## Priorities

Several interrupts can be pending at the same time, or arrive while another handler is running. The NVIC decides with a **priority number** for each interrupt. The STM32F446 uses 4 bits for it, so there are 16 levels, from 0 to 15 (RM0390, section 10.1). These 4 bits are the **upper** half of the priority byte, which is why the example writes `5U << 4`.

- **Lower number = more urgent.** 0 is the highest priority.
- A more urgent interrupt **interrupts a running handler** of a less urgent one. This is **nesting**, the "N" in NVIC.
- Interrupts with the same priority don't interrupt each other: the second one waits.
- When several are waiting, the most urgent runs first.

With the HAL: `HAL_NVIC_SetPriority(EXTI15_10_IRQn, 5, 0);`. CubeMX sets it in the *NVIC* table.

> ⚠️ `HAL_Delay()` and `HAL_GetTick()` depend on the **SysTick** interrupt. Inside a handler whose priority is the same as SysTick's or more urgent, SysTick can't run, the tick count stops, and `HAL_Delay()` waits forever. Never wait inside a handler.

---

## Sharing Data with the Main Loop

A handler and the main loop often share variables, like `fast_mode` above. Two rules keep this safe.

### Declare shared variables `volatile`

```c
volatile uint32_t fast_mode;
```

Without `volatile`, the compiler sees that the main loop never changes `fast_mode`, and may read it once and keep the value in a CPU register. The loop then never notices the change made by the handler. This typically works with `-O0` and breaks with optimization ([C Basics](../00-prerequisites/c-basics.md#volatile-look-every-time)).

### Watch out for half-finished updates

`volatile` doesn't make a sequence of operations safe. If the main loop does `counter = counter + 1;` and the handler changes `counter` between the read and the write, the handler's change is lost.

Reading or writing one aligned 32-bit variable is a single instruction on the Cortex-M4, so it can't be interrupted halfway. For anything longer, such as a read-modify-write or several related variables, switch interrupts off for those few lines:

```c
__disable_irq();          /* CMSIS: no interrupts from here */
uint32_t presses = press_count;
press_count = 0;
__enable_irq();           /* interrupts again */
```

Keep such sections as short as possible: interrupts arriving in the meantime are delayed, not lost.

### Keep handlers short

| Do in the handler | Leave to the main loop |
|-------------------|------------------------|
| Clear the pending bit | Delays and waiting |
| Read the data that would otherwise be lost | Printing and long calculations |
| Set a flag or store a value | Anything that calls `HAL_Delay()` |

While a handler runs, the main loop and every interrupt of the same or lower priority have to wait.

### Bounce and interrupts

An interrupt sees **every** edge, so a bouncing button can trigger the handler several times per press ([Debouncing](debouncing.md)). B1 bounces little thanks to its filter on the board, but an external button would toggle `fast_mode` several times. Two common solutions:

- In the handler, ignore edges that come less than 20 ms after the last accepted one (with `HAL_GetTick()`).
- Filter the button with an RC filter, so that the interrupt sees one clean edge.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| The program hangs in `Default_Handler` at the first press | The handler's name is misspelled, so the weak default is still in the vector table |
| The main loop stops after the first interrupt | The pending bit isn't cleared, so the handler runs again and again |
| The handler never runs | One step is missing: SYSCFG clock, `EXTICR`, edge selection, `IMR`, or the NVIC enable |
| The main loop doesn't notice the change | The shared variable isn't `volatile` |
| `HAL_Delay()` in a handler never returns | SysTick can't interrupt the handler |
| One press toggles twice, or not at all | Bounce: each edge triggers the handler |
| PA13 can't trigger an interrupt while PC13 does | Both use EXTI line 13. Only one port per line |

---

## Try It Yourself

1. Run the interrupt example and watch `press_count` in **Live Expressions**. Does it count one per press?
2. Set both `RTSR` and `FTSR` for line 13. What happens now on press and on release?
3. Remove the line that clears `EXTI_PR`, run the program, and pause it in the debugger. Where is the CPU?
4. Add the 20 ms debounce from the last section to the HAL callback.
5. Add a second interrupt from the external button on PA10 (EXTI line 10, same handler). Make B1 speed up the blinking and PA10 slow it down.

---

⬅️ [Previous: Debouncing](debouncing.md) | [⬆️ GPIO & Interrupts](README.md)
