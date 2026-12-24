# Bootloaders

So far, every new program went onto the board through the ST-LINK. A finished product has no ST-LINK: it sits in a machine, in a field, or at a customer's site, and still needs bug fixes. A **bootloader** is a small program that runs first after every reset and can replace the main program through an interface the product already has, such as UART, CAN, or USB. This lesson looks at how the STM32 starts, uses ST's built-in bootloader, and then builds its own: flash split into two parts, a jump to the application, and an update that survives a pulled cable.

## Topics Covered

- The boot sequence and the BOOT0 pin
- The built-in ST bootloader
- Splitting flash into bootloader and application
- Jumping to the application
- Surviving a failed update

## In Simple Terms

A bootloader is the **doorman who arrives first**. Every morning they check whether a new cookbook has been delivered. If so, they replace the old one; if not, they just open the door to the kitchen. The doorman's own instructions are kept separately, so a bad delivery doesn't lock everyone out.

**Example:** hold the button during reset and your bootloader waits for new firmware over UART. Otherwise it starts the application.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | |
| Python 3 with pyserial | For the upload script: `pip install pyserial` |
| USB-to-serial adapter, 3.3 V (optional) | Only to try ST's built-in bootloader |

The code in this lesson comes from two examples: the [bootloader](../examples/11-bootloader/README.md) and the [application](../examples/11-bootloader-app/README.md) it loads.

---

## The Boot Sequence

What happens between reset and `main()`? The [startup code lesson](../03-toolchain-and-setup/startup-and-linker-script.md) began at `Reset_Handler`. Here is what comes before:

```mermaid
flowchart TD
    R["Reset"] --> P["BOOT0 and BOOT1 pins are read<br/>(4th rising edge of SYSCLK)"]
    P --> M["The chosen memory appears at address 0x0000 0000"]
    M --> SP["CPU loads the stack pointer from 0x0000 0000"]
    SP --> PC["CPU loads the program counter from 0x0000 0004<br/>and starts there"]
```

The Cortex-M4 always starts at address 0. Which memory answers there depends on the boot pins (RM0390, 2.3, Table 2):

| BOOT1 | BOOT0 | Boot from | Normal use |
|-------|-------|-----------|------------|
| x | 0 | Main flash, 0x0800 0000 | Your program. The default |
| 0 | 1 | System memory, 0x1FFF 0000 | ST's built-in bootloader |
| 1 | 1 | SRAM, 0x2000 0000 | Special cases, for example testing code without flashing it |

- **BOOT0** is a dedicated pin. On the Nucleo, it is pin 7 of CN7, pulled low by default. A jumper between pins 5 (VDD) and 7 of CN7 sets it high (UM1724, Table 29).
- **BOOT1** shares a pin with PB2 (DS10693, Table 10). After it has been read at reset, PB2 is a normal GPIO again.

The first two words at the start address are the first two entries of the **vector table**: the initial stack pointer and the address of `Reset_Handler`. CI checks them for every example: `00000220 9d000008` in the [blink example](../examples/03-blink-bare-metal/README.md) means a stack top at 0x2002 0000 and `Reset_Handler` at 0x0800 009C (with the Thumb bit set).

---

## The Built-in ST Bootloader

Every STM32 has a bootloader that ST programmed into **system memory** at the factory: 30 KB at 0x1FFF 0000 to 0x1FFF 77FF (RM0390, Table 4). It can't be erased. Set BOOT0 high, reset the board, and it starts instead of your program.

On the STM32F446, it listens on these interfaces (AN2606, section 42.1, Table 94):

| Interface | Pins | Notes |
|-----------|------|-------|
| USART1 | PA9 (TX), PA10 (RX) | 8 data bits, **even parity**, 1 stop bit. It detects the baud rate itself |
| USART3 | PB10/PB11 or PC10/PC11 | The same |
| CAN2 | PB5, PB13 | Needs an external crystal (HSE) |
| I2C1, I2C2, I2C3 | | As a target at 7-bit address 0b0111100 |
| SPI1, SPI2, SPI4 | | As a slave |
| USB DFU | PA11, PA12 | Needs an HSE crystal |

> ⚠️ USART2, the one connected to the ST-LINK's COM port, is **not** on the list. To try the UART bootloader, connect a 3.3 V USB-to-serial adapter to **D8 (PA9)** and **D2 (PA10)** (UM1724, Table 19), plus GND.

To use it:

1. Put a jumper on CN7 pins 5 and 7 (BOOT0 high).
2. Connect the adapter: its RX to D8 (PA9), its TX to D2 (PA10), GND to GND.
3. Press reset.
4. In STM32CubeProgrammer, choose **UART** instead of ST-LINK, select the adapter's COM port, parity **Even**, and connect. You can now erase, program, and read the flash.
5. Remove the jumper and reset, and your program starts.

The built-in bootloader is a good emergency door: whatever you do to the main flash, it is always there. But it has limits. Someone must set BOOT0, it speaks only ST's protocol, and it checks nothing about what it writes. For a product, you usually write your own bootloader.

---

## Splitting the Flash

Your own bootloader and the application share the main flash, so you divide it. The division must follow the **sectors**, because flash can only be erased sector by sector. The STM32F446's 512 KB are not split evenly (RM0390, Table 4):

| Sector | Address | Size | In the examples |
|--------|---------|------|-----------------|
| 0 | 0x0800 0000 | 16 KB | Bootloader |
| 1 | 0x0800 4000 | 16 KB | Bootloader |
| 2 | 0x0800 8000 | 16 KB | Application |
| 3 | 0x0800 C000 | 16 KB | Application |
| 4 | 0x0801 0000 | 64 KB | Application |
| 5 | 0x0802 0000 | 128 KB | Application |
| 6 | 0x0804 0000 | 128 KB | Application |
| 7 | 0x0806 0000 | 128 KB | Application |

The small sectors at the start are handy for a bootloader: 32 KB is plenty (the example uses 2152 bytes), and the application gets the remaining 480 KB.

Each program gets its own linker script. They differ in one line:

```text
/* 11-bootloader/bootloader.ld */
FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 32K     /* sectors 0 and 1 only */

/* 11-bootloader-app/app.ld */
FLASH (rx) : ORIGIN = 0x08008000, LENGTH = 480K    /* sectors 2 to 7 */
```

`LENGTH = 32K` is a safety net: if the bootloader ever grows past its two sectors, the linker stops with "region `FLASH' overflowed", instead of producing a bootloader that would erase its own end.

The application's vector table now starts at 0x0800 8000. CI checks this for both examples.

---

## Jumping to the Application

After reset, the bootloader decides in a few microseconds:

```c
int button_held = ((GPIOC_IDR & (1U << B1_PIN)) == 0U);

if (!button_held && app_is_valid())
{
    start_app();
}
/* otherwise: wait for new firmware */
```

### Is there a valid application?

The bootloader can't run a test program, but it can check that the first two words look like a vector table:

```c
static int app_is_valid(void)
{
    uint32_t sp    = *(const volatile uint32_t *)APP_ADDRESS;
    uint32_t entry = *(const volatile uint32_t *)(APP_ADDRESS + 4U);

    return (sp > RAM_START) && (sp <= RAM_END) && ((sp & 3U) == 0U)       /* a stack in SRAM */
        && (entry > APP_ADDRESS) && (entry < (APP_ADDRESS + APP_MAX_SIZE))
        && ((entry & 1U) != 0U);                                           /* Thumb code */
}
```

Erased flash reads as 0xFFFF FFFF, which fails the first test. So does garbage.

### The jump

Starting the application means doing by hand what the CPU does at reset, plus two things the CPU doesn't know about:

```c
static void start_app(void)
{
    uint32_t sp    = *(const volatile uint32_t *)APP_ADDRESS;
    uint32_t entry = *(const volatile uint32_t *)(APP_ADDRESS + 4U);

    /* 1. Leave the hardware as a reset would */
    SYST_CSR = 0U;
    RCC_APB1RSTR |=  (1U << 17);             /* reset USART2 ... */
    RCC_APB1RSTR &= ~(1U << 17);
    ...

    /* 2. Interrupts must use the application's vector table */
    SCB_VTOR = APP_ADDRESS;

    /* 3. Stack pointer and program counter, like the CPU at reset */
    __asm volatile ("msr msp, %0\n"
                    "bx  %1\n"
                    :
                    : "r" (sp), "r" (entry)
                    : "memory");
}
```

1. **Clean up.** The application's startup code assumes reset values. A SysTick that is still running, or a UART interrupt that is still enabled, would fire into code that isn't ready for it. The example uses no interrupts at all and resets the peripherals it used.
2. **VTOR**, the vector table offset register at 0xE000 ED08 (PM0214, 4.4.4), tells the CPU where the vector table is. Without this line, the application's first interrupt would use the bootloader's table and land in the bootloader's `Default_Handler`. The application sets VTOR again at the start of `main()`, to be safe.
3. **MSP and branch.** `msr msp` loads the application's stack pointer, and `bx` jumps to its `Reset_Handler`. Both are in one `asm` block, because after `msr msp` the C code's stack is gone.

> 💡 Many bootloaders instead set a flag and reset the MCU, then jump right at the start of the next boot, before touching any peripheral. That guarantees reset values. A software reset is a write of 0x5FA to `VECTKEY` together with `SYSRESETREQ` in `SCB_AIRCR` (PM0214, 4.4.5).

---

## Writing the Flash

The bootloader erases and programs the flash with the flash interface registers (RM0390, 3.5 and 3.8). The full code is in [flash.c](../examples/11-bootloader/flash.c).

**Unlocking.** After reset, `FLASH_CR` is locked. Two keys written to `FLASH_KEYR` unlock it: 0x4567 0123, then 0xCDEF 89AB. A wrong sequence locks it until the next reset (RM0390, 3.5.1).

**Erasing a sector** (RM0390, 3.5.3):

```c
FLASH_CR = (FLASH_CR & ~(CR_SNB_MASK | CR_PSIZE_MASK | CR_PG))
         | CR_PSIZE_X32 | CR_SER | (sector << 3);   /* sector erase, which sector */
FLASH_CR |= CR_STRT;                                 /* start */
while ((FLASH_SR & SR_BSY) != 0U) {}                 /* wait */
```

**Programming a word:** set `PG`, write the word to its flash address like a normal variable, and wait for `BSY` to clear.

| Register | Offset | Bits used |
|----------|--------|-----------|
| `FLASH_KEYR` | 0x04 | The two keys |
| `FLASH_SR` | 0x0C | `BSY` (16), errors `PGSERR` (7), `PGPERR` (6), `PGAERR` (5), `WRPERR` (4), `OPERR` (1), `EOP` (0) |
| `FLASH_CR` | 0x10 | `LOCK` (31), `STRT` (16), `PSIZE` (9:8), `SNB` (6:3), `SER` (1), `PG` (0) |

Base address 0x4002 3C00. **PSIZE** sets how many bits are written at once. x32 is allowed from 2.7 V to 3.6 V (RM0390, Table 6), and the Nucleo runs the MCU at 3.3 V.

Three things make flash different from RAM:

- **Erasing sets all bits to 1. Programming can only change 1s to 0s.** To change a word, erase its whole sector.
- **It is slow.** A word takes about 16 µs, a 16 KB sector about 250 ms, and a 128 KB sector 1 to 2 s with x32 (DS10693, Table 48).
- **The CPU stalls.** While the flash is busy, the CPU can't fetch instructions from it, so a program running from flash simply stops, interrupts included (RM0390, 3.5.1). A byte arriving on the UART during an erase is lost. That is why the protocol waits for the board's answer before it sends the next block.

---

## The Update Protocol

The [upload script](../examples/11-bootloader/tools/upload.py) and the bootloader talk like this:

```mermaid
sequenceDiagram
    participant PC as upload.py
    participant B as Bootloader
    PC->>B: "BOOT", size, CRC-32
    Note over B: erase the needed sectors (up to several seconds)
    B->>PC: R
    loop every 256 bytes
        PC->>B: block
        Note over B: program the block
        B->>PC: K
    end
    Note over B: check the CRC, read the flash back
    B->>PC: D
    Note over B: start the application
```

- **The header** carries the size and a CRC-32 of the whole firmware. The bootloader rejects sizes that are zero, too large for sectors 2 to 7, or not a multiple of 4.
- **One answer per block** is the flow control. The PC never sends while the bootloader can't listen.
- **The CRC** is the same as Python's `zlib.crc32()`. It catches bytes that changed on the way.
- **The read-back** catches bytes that didn't end up in the flash correctly.

---

## Surviving a Failed Update

The dangerous moment is the middle of an update: the old application is erased, the new one is half written, and the power fails. A careless bootloader then finds a vector table that looks valid, jumps into half a program, and the device is a brick until someone connects a debugger.

The example's trick is the order:

```text
1. erase sectors 2 ...          first word = 0xFFFFFFFF  → app_is_valid() = no
2. program everything except the first word
3. CRC of the received data correct?       no → stop, still invalid
4. flash read back correct?                no → stop, still invalid
5. program the first word (the stack pointer)            → app_is_valid() = yes
```

Until step 5, the first word stays erased, so `app_is_valid()` fails, and after any reset the bootloader waits for firmware again. Try it: pull the USB cable in the middle of an upload.

More defences that real products add:

| Defence | What it protects against |
|---------|--------------------------|
| **Never update the bootloader** in the field, and write-protect its sectors with the `nWRP` option bits (RM0390, 3.6.4) | The bootloader itself being destroyed |
| **A watchdog** that the application must refresh ([watchdog lesson](../05-timers-and-pwm/watchdog.md)) | A new application that is valid but hangs |
| **Two application slots (A/B)**: write the new version into the empty slot, switch only after it is verified | Having no working application during the update |
| **A signature** instead of only a CRC | Someone loading their own firmware |
| **A version number** in the header | Loading an older version by mistake |

### Entering the bootloader from the application

Holding a button during reset is fine on a desk. A product updates on command: the application receives "update", writes a magic value into an RTC backup register, and resets. The bootloader finds the value, clears it, and waits for firmware. The backup registers survive the reset ([low-power lesson](low-power.md#what-survives)), and normal RAM is cleared by the startup code.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| The application starts, but crashes at its first interrupt | VTOR still points to the bootloader's vector table |
| The application behaves strangely after the jump | The bootloader left a peripheral, SysTick, or an interrupt running |
| The bootloader overwrote itself | The application's sectors were calculated wrong, or the bootloader is bigger than its region |
| Flash programming fails with `PGSERR` | The sector wasn't erased, or `FLASH_CR` was still locked |
| `FLASH_CR` stays locked until reset | The keys were written in the wrong order or with a wrong value |
| Bytes are lost during an update | The PC kept sending while the flash was being erased: wait for the answer |
| The application works from the debugger but not from the bootloader | It was linked to 0x0800 0000 instead of 0x0800 8000 |
| The built-in bootloader doesn't answer | Wrong UART (USART2 isn't supported), parity not set to Even, or BOOT0 not high during reset |

---

## Try It Yourself

1. Build and run the [bootloader](../examples/11-bootloader/README.md) and the [application](../examples/11-bootloader-app/README.md). Change the blink rate in the application and update it without the ST-LINK.
2. Pull the USB cable during an upload. What does the bootloader print after you plug it in again?
3. Change one byte of `bootloader_app.bin` with a hex editor but send the old CRC. Which answer does the bootloader give?
4. Add the "enter from the application" feature: the application resets into the bootloader when it receives `u` on the UART, using `RTC_BKP0R` as the flag.
5. Try ST's built-in bootloader with a USB-to-serial adapter and STM32CubeProgrammer, as described above.

---

⬅️ [Previous: Low-Power Modes](low-power.md) | [⬆️ Advanced Topics](README.md)
