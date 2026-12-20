# CAN Bus

A modern car has dozens of microcontrollers: engine, brakes, doors, dashboard. They talk over **CAN** (controller area network), a bus built to survive noise, long cables, and broken nodes. Industrial machines, robots, e-bikes, and medical devices use it for the same reasons. This lesson explains how CAN works on the wire, why the most important message always wins, and sends and receives messages with CAN1 in loopback mode, without any extra hardware.

## Topics Covered

- Differential signaling and termination
- The CAN transceiver
- Message IDs and arbitration
- Filters
- Loopback mode for testing without a second node

## In Simple Terms

CAN is a **meeting where everyone hears everything**. Speakers don't address a person; they announce a subject ("engine temperature: 90"), and whoever cares takes notes. If two start at the same moment, the **more important subject** (the lower ID) continues, and the other politely waits and tries again.

**Example:** messages with ID `0x100` and `0x200` start together. `0x100` goes through undisturbed, and `0x200` tries again afterwards.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | Enough for the loopback example in this lesson |

For a real bus later, you need per node:

| Part | Notes |
|------|-------|
| A CAN transceiver module | One that works with **3.3 V** logic, for example with an SN65HVD230 chip |
| A 120 Ω resistor | Only at the two ends of the bus. Many modules have one on board, often switchable |
| Twisted pair cable | For CANH and CANL |

## Wiring

None for this lesson. In loopback + silent mode, CAN1 is connected to itself inside the chip, and its pins are not used.

---

## Two Wires, One Difference

CAN doesn't send a voltage against ground. It sends the **difference** between two wires, **CANH** and **CANL**:

```text
           recessive (1)    dominant (0)    recessive (1)
 CANH  ~3.5 V          ┌──────────────┐
       ~2.5 V ─────────┘              └─────────────
       ~2.5 V ─────────┐              ┌─────────────
 CANL  ~1.5 V          └──────────────┘

 difference:   ~0 V          ~2 V              ~0 V
```

| State | CANH − CANL | Logic value |
|-------|-------------|-------------|
| **Recessive** | About 0 V: both wires rest near 2.5 V | 1 |
| **Dominant** | About 2 V: CANH pulled up, CANL pulled down | 0 |

Noise from a motor or an ignition coil pushes **both** wires up or down by the same amount, so the difference stays the same. Twisting the wires together makes sure that both pick up the same noise. That is why CAN works over tens of meters in a noisy car.

### Termination

At high speed, a signal that reaches the open end of a cable reflects back and disturbs the next bits. A **120 Ω resistor between CANH and CANL at each end** of the bus absorbs it:

```text
  120 Ω                                                      120 Ω
 ┌─/\/\─┐                                                  ┌─/\/\─┐
 │      │ CANH ═══════╤══════════════╤══════════════╤═════ │      │
 │      │ CANL ═══════╪══════════════╪══════════════╪═════ │      │
 └──────┘           node 1         node 2         node 3   └──────┘
```

With the power off, a multimeter between CANH and CANL should show about **60 Ω**: two 120 Ω resistors in parallel. 120 Ω means one is missing, 40 Ω means one too many.

The two resistors also pull the wires back together after a dominant bit, which is what makes the recessive state recessive.

---

## The CAN Transceiver

The STM32 contains only the **CAN controller**, called **bxCAN**: it builds and checks the messages, but it speaks normal 3.3 V logic on a TX and an RX pin. A separate **transceiver** chip turns that into the CANH / CANL difference and back:

```mermaid
flowchart LR
    C["STM32<br/>bxCAN controller"] -- "CAN_TX (3.3 V logic)" --> T["Transceiver"]
    T -- "CAN_RX" --> C
    T <-- "CANH / CANL" --> B["CAN bus"]
```

| CAN1 pin | Alternate function | Note |
|----------|--------------------|------|
| PA11 = RX, PA12 = TX | AF9 | On the morpho header CN10. Also the USB pins |
| PB8 = RX, PB9 = TX | AF9 | D15 and D14, the same pins as I2C1 |

Never connect two STM32 CAN pins directly to each other for a "bus". Without transceivers, there is no dominant-wins behavior, and the bus doesn't work.

> 💡 Many cheap modules use the TJA1050 or MCP2551, which need 5 V. Check the logic levels before you connect one to the STM32, or choose a 3.3 V transceiver.

---

## Messages Instead of Addresses

A CAN node doesn't send to a node. It **broadcasts a message**, and the message's **ID** says what it contains, not who it is for. Every node receives every message and decides by the ID whether it cares.

A standard data frame, simplified:

```text
┌─────┬──────────────┬─────┬─────┬─────────────┬─────┬─────┬─────┐
│ SOF │ ID (11 bits) │ RTR │ DLC │ 0–8 data    │ CRC │ ACK │ EOF │
│  0  │  0x100       │  0  │  2  │ bytes       │     │     │     │
└─────┴──────────────┴─────┴─────┴─────────────┴─────┴─────┴─────┘
```

| Field | Meaning |
|-------|---------|
| SOF | Start of frame, one dominant bit |
| ID | 11 bits in a **standard** frame (`0x000`–`0x7FF`), 29 bits in an **extended** frame |
| RTR | 0 = data frame. 1 = remote frame, a request for data with this ID |
| DLC | Data length code: how many data bytes follow, 0 to 8 |
| CRC | A checksum. Every receiver checks it |
| ACK | Every receiver that got the frame correctly pulls this bit dominant |
| EOF | End of frame |

A message is short: at most 8 data bytes. CAN is made for many small, frequent messages like "speed = 87" or "door open", not for files. (CAN FD, a newer version, allows 64 bytes, but the bxCAN of the STM32F446 supports classic CAN 2.0A and 2.0B only: DS10693, section 3.32.)

### The ACK bit

The sender sends the ACK bit as recessive. Any node that received the frame correctly overwrites it with a dominant bit. If nobody does, the sender assumes that something is wrong and tries again, over and over.

So **one node alone on a bus can never send successfully**. That is why this lesson uses loopback mode: there, the bxCAN ignores missing acknowledgements (RM0390, section 30.5.2).

---

## Arbitration: the Lower ID Wins

Any node may start sending when the bus is free. What if two start at the same moment?

Each node **listens while it sends**. A dominant bit (0) always overwrites a recessive bit (1) on the wire. When a node sends a 1 but reads a 0, it knows that someone with a more important message is sending. It stops and becomes a receiver:

```text
ID bit:     10   9   8   7   6   5   4   3   2   1   0
0x100:       0   0   1   0   0   0   0   0   0   0   0     ← continues
0x200:       0   1  stops: it sent 1, but the bus showed 0
bus:         0   0   1   0   0   0   0   0   0   0   0
```

- The **lower ID wins**, because it has a 0 where the other has a 1.
- The winner doesn't even notice: its message continues undamaged. No time is lost.
- The loser tries again as soon as the bus is free.

This is called **non-destructive bitwise arbitration**. It means that IDs are also **priorities**: in a car, the brake messages get low IDs, the radio's get high ones.

> ⚠️ Two nodes must never send the same ID with different data. Arbitration can't separate them, and the result is an error.

### When things go wrong

Every node counts its transmit and receive errors. A node that makes too many errors first stops sending error frames that disturb everyone (**error passive**), and finally disconnects itself from the bus (**bus off**). A single broken node can't block the whole network forever.

---

## Bit Timing

All nodes must use the **same bit rate**. Common rates are 125, 250, 500 kbit/s, and 1 Mbit/s, the maximum (DS10693, section 3.32). Longer buses need lower rates, because the signal must reach the far end and come back within one bit for arbitration and the ACK to work.

The bxCAN divides every bit into small time units, **time quanta** (tq), and samples the bus near the end of the bit:

```text
┌──────┬─────────────────────────────────────┬─────────┐
│ SYNC │             BS1 = 13 tq             │ BS2 = 2 │
│ 1 tq │                                     │   tq    │
└──────┴─────────────────────────────────────┴─────────┘
                                             ↑
                                sample point: 14 / 16 = 87.5 %
```

For 500 kbit/s from the 16 MHz APB1 clock (RM0390, section 30.9.2, `CAN_BTR`):

```text
prescaler 2:     tq = 2 / 16 MHz = 125 ns
1 + 13 + 2 =     16 tq per bit = 2 µs
bit rate   =     1 / 2 µs = 500 kbit/s
```

---

## The bxCAN of the STM32F446

| Part | Count |
|------|-------|
| Controllers | 2, CAN1 and CAN2. CAN2 shares the filters with CAN1 |
| Transmit mailboxes | 3 per controller: up to three messages can wait to be sent |
| Receive FIFOs | 2 per controller, each holding 3 messages |
| Filter banks | 28, shared by both controllers |

Values from DS10693, section 3.32.

After reset, the bxCAN is in **sleep** mode. To configure it, you request **initialization** mode, set it up, then switch to **normal** mode:

```mermaid
stateDiagram-v2
    [*] --> Sleep: reset
    Sleep --> Initialization: INRQ = 1, SLEEP = 0
    Initialization --> Normal: INRQ = 0, then 11 recessive bits
    Normal --> Initialization: INRQ = 1
```

### Setting it up with registers

```c
RCC_APB1ENR |= (1U << 25);                 /* CAN1EN */

/* 1. Leave sleep mode, enter initialization mode, and wait for it */
CAN1_MCR = (CAN1_MCR & ~(1U << 1)) | (1U << 0);
while ((CAN1_MSR & 3U) != 1U) { }          /* INAK = 1, SLAK = 0 */

/* 2. Bit timing and test mode */
CAN1_BTR = (1U << 31)                      /* SILM: silent */
         | (1U << 30)                      /* LBKM: loopback */
         | (1U << 20)                      /* TS2 = 2 tq */
         | (12U << 16)                     /* TS1 = 13 tq */
         | (1U << 0);                      /* prescaler 2 */

/* 3. Filters (see below) */

/* 4. Normal mode */
CAN1_MCR &= ~(1U << 0);
while ((CAN1_MSR & 1U) != 0U) { }          /* INAK = 0 */
```

The register fields hold the values **minus one**: `TS1 = 12` means 13 tq, `BRP = 1` means a prescaler of 2.

| Register | Field | Meaning | RM0390 |
|----------|-------|---------|--------|
| `CAN_MCR` | bit 0 `INRQ`, bit 1 `SLEEP` | Request initialization or sleep mode | 30.9.2 |
| `CAN_MSR` | bit 0 `INAK`, bit 1 `SLAK` | The bxCAN *is* in initialization or sleep mode | 30.9.2 |
| `CAN_BTR` | bits 31, 30 `SILM`, `LBKM` | Silent and loopback test modes | 30.9.2 |
| `CAN_BTR` | bits 22:20, 19:16, 9:0 | `TS2`, `TS1`, `BRP`: bit timing | 30.9.2 |
| `CAN_TSR` | bit 26 `TME0` | Transmit mailbox 0 is empty | 30.9.2 |
| `CAN_RF0R` | bits 1:0 `FMP0`, bit 5 `RFOM0` | Messages waiting in FIFO 0, release the oldest | 30.9.2 |

### Test modes

| Mode | `SILM` | `LBKM` | What happens |
|------|--------|--------|--------------|
| Normal | 0 | 0 | Takes part in the bus |
| Silent | 1 | 0 | Only listens. Useful to watch a running bus without disturbing it |
| Loopback | 0 | 1 | Receives its own messages. They also appear on the TX pin |
| Loopback + silent | 1 | 1 | Receives its own messages. TX stays recessive, RX is ignored: a self-test with nothing connected |

Descriptions from RM0390, section 30.5.

---

## Filters

Without an active filter, the bxCAN **throws every message away**. A filter decides which IDs reach a receive FIFO, so that the CPU only sees the messages it needs.

In **mask mode**, a filter has two 32-bit values: an ID and a mask. For every bit where the mask is 1, the received ID must match. Where the mask is 0, anything goes. For a standard ID, the 11 ID bits sit in bits 31:21:

| Goal | `F0R1` (ID) | `F0R2` (mask) |
|------|-------------|---------------|
| Accept everything | `0` | `0` |
| Accept only `0x100` | `0x100 << 21` | `0x7FF << 21` |
| Accept `0x100` to `0x10F` | `0x100 << 21` | `0x7F0 << 21` |

```c
CAN1_FMR   |=  (1U << 0);                  /* FINIT: filters can be changed */
CAN1_FA1R  &= ~(1U << 0);                  /* bank 0 off while it is changed */
CAN1_FS1R  |=  (1U << 0);                  /* one 32-bit filter */
CAN1_FM1R  &= ~(1U << 0);                  /* mask mode */
CAN1_FFA1R &= ~(1U << 0);                  /* to FIFO 0 */
CAN1_F0R1   = 0U;                          /* ID */
CAN1_F0R2   = 0U;                          /* mask: accept everything */
CAN1_FA1R  |=  (1U << 0);                  /* bank 0 on */
CAN1_FMR   &= ~(1U << 0);                  /* filters active */
```

In **list mode**, the two values are both exact IDs instead: the filter accepts exactly those two.

---

## Sending and Receiving

To send, fill a free transmit mailbox and set `TXRQ`:

```c
if ((CAN1_TSR & (1U << 26)) != 0U)         /* TME0: mailbox 0 is free */
{
    CAN1_TI0R  = 0x100U << 21;             /* standard ID, data frame */
    CAN1_TDT0R = 2U;                       /* DLC: 2 bytes */
    CAN1_TDL0R = 0x0201U;                  /* byte 0 = 0x01, byte 1 = 0x02 */
    CAN1_TI0R |= (1U << 0);                /* TXRQ: send */
}
```

To receive, read the oldest message of FIFO 0, then release it:

```c
while ((CAN1_RF0R & 3U) != 0U)             /* FMP0: messages waiting */
{
    uint32_t id     = CAN1_RI0R >> 21;
    uint32_t length = CAN1_RDT0R & 0x0FU;
    uint32_t data   = CAN1_RDL0R;          /* bytes 0-3, byte 0 in bits 7:0 */
    CAN1_RF0R = (1U << 5);                 /* RFOM0: release it */
    /* ... */
}
```

A FIFO holds three messages. If the program doesn't read them in time, the next one is lost. For a busy bus, enable the FIFO interrupt (`CAN1_RX0_IRQHandler`) and read them there.

The [CAN loopback example](../examples/07-can-loopback/README.md) sends a message once per second, alternating between the IDs `0x100` and `0x200`, and prints what arrives to the serial terminal.

---

## The Same with CubeMX and the HAL

1. In *Connectivity → CAN1*, check **Activated**. CubeMX selects PA11 and PA12.
2. In *Parameter Settings*: *Prescaler* **2**, *Time Quanta in Bit Segment 1* **13 Times**, *Bit Segment 2* **2 Times**. CubeMX shows the resulting baud rate: 500000.
3. Set *Operating Mode* to **Loopback combined with Silent**.
4. Generate the code.

```c
  /* USER CODE BEGIN 2 */
  CAN_FilterTypeDef filter = {0};
  filter.FilterBank           = 0;
  filter.FilterMode           = CAN_FILTERMODE_IDMASK;
  filter.FilterScale          = CAN_FILTERSCALE_32BIT;
  filter.FilterIdHigh         = 0;
  filter.FilterMaskIdHigh     = 0;                 /* accept everything */
  filter.FilterFIFOAssignment = CAN_RX_FIFO0;
  filter.FilterActivation     = ENABLE;
  filter.SlaveStartFilterBank = 14;                /* banks 14-27 belong to CAN2 */
  HAL_CAN_ConfigFilter(&hcan1, &filter);

  HAL_CAN_Start(&hcan1);
  /* USER CODE END 2 */
```

```c
/* send */
CAN_TxHeaderTypeDef tx_header = {0};
uint8_t  tx_data[2] = { 0x01, 0x02 };
uint32_t mailbox;

tx_header.StdId = 0x100;
tx_header.IDE   = CAN_ID_STD;
tx_header.RTR   = CAN_RTR_DATA;
tx_header.DLC   = 2;
HAL_CAN_AddTxMessage(&hcan1, &tx_header, tx_data, &mailbox);

/* receive */
CAN_RxHeaderTypeDef rx_header;
uint8_t rx_data[8];

if (HAL_CAN_GetRxFifoFillLevel(&hcan1, CAN_RX_FIFO0) > 0)
{
    HAL_CAN_GetRxMessage(&hcan1, CAN_RX_FIFO0, &rx_header, rx_data);
    /* rx_header.StdId, rx_header.DLC, rx_data[0..] */
}
```

To switch to a real bus later, set *Operating Mode* to **Normal** and connect a transceiver. The rest of the code stays the same.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| The bxCAN never leaves initialization mode | In normal mode, RX never sees 11 recessive bits: no transceiver, or RX not connected |
| Messages are sent but never received | No active filter, or the filter doesn't match the ID |
| A single node keeps resending the same message | Nobody acknowledges it: it is alone on the bus. Use loopback mode for tests |
| Errors on a real bus | Different bit rates, missing or extra termination (check for 60 Ω), CANH and CANL swapped |
| Messages get lost on a busy bus | The receive FIFO overflows: read it in an interrupt, or filter out what you don't need |
| A transceiver module gets hot or does nothing | It is a 5 V module powered from 3.3 V, or the other way around |

---

## Try It Yourself

1. Run the [CAN loopback example](../examples/07-can-loopback/README.md). Then change the filter so that only `0x100` passes. Which lines disappear from the terminal?
2. Write down the bits of `0x123` and `0x124`. Which one wins the arbitration, and at which bit does the loser stop?
3. Send 8 data bytes instead of 2, using `TDH0R` for bytes 4 to 7, and print all of them.
4. Change the bit rate to 250 kbit/s. Which value in `CAN_BTR` changes?
5. Comment out the line that activates filter bank 0, and explain what you see.

---

⬅️ [Previous: SPI](spi.md) | [⬆️ Communication Protocols](README.md)
