// Templates: one RingBuffer class template, used for two different types and sizes.
//
//   RingBuffer<uint8_t, 64>   received characters, filled by USART2_IRQHandler
//   RingBuffer<uint16_t, 16>  the newest 16 readings of the potentiometer on A0
//
// Type in a serial terminal at 115200 baud: the board echoes every character.
//   a  prints the average of the newest 16 A0 readings
//   s  prints how full both buffers are
//
// The USART2 baud rate register value is calculated by a constexpr function at
// compile time, and checked by static_assert.
//
// Clocks: 16 MHz HSI, APB1 = APB2 = 16 MHz.

#include <stdint.h>
#include <stddef.h>
#include "ring_buffer.hpp"

#define REG(address) (*reinterpret_cast<volatile uint32_t*>(address))

static volatile uint32_t& RCC_AHB1ENR = REG(0x40023830U);
static volatile uint32_t& RCC_APB1ENR = REG(0x40023840U);
static volatile uint32_t& RCC_APB2ENR = REG(0x40023844U);

static volatile uint32_t& GPIOA_MODER = REG(0x40020000U);
static volatile uint32_t& GPIOA_AFRL  = REG(0x40020020U);

static volatile uint32_t& USART2_SR   = REG(0x40004400U);
static volatile uint32_t& USART2_DR   = REG(0x40004404U);
static volatile uint32_t& USART2_BRR  = REG(0x40004408U);
static volatile uint32_t& USART2_CR1  = REG(0x4000440CU);

static volatile uint32_t& ADC1_SR     = REG(0x40012000U);
static volatile uint32_t& ADC1_CR2    = REG(0x40012008U);
static volatile uint32_t& ADC1_SMPR2  = REG(0x40012010U);
static volatile uint32_t& ADC1_SQR3   = REG(0x40012034U);
static volatile uint32_t& ADC1_DR     = REG(0x4001204CU);

static volatile uint32_t& NVIC_ISER1  = REG(0xE000E104U);
static volatile uint32_t& SYST_CSR    = REG(0xE000E010U);
static volatile uint32_t& SYST_RVR    = REG(0xE000E014U);
static volatile uint32_t& SYST_CVR    = REG(0xE000E018U);

// ---- Compile-time calculations ----

constexpr uint32_t APB1_CLOCK = 16000000U;

// BRR for 16x oversampling: USARTDIV x 16 = clock / baud, rounded (RM0390, section 25.4.4)
constexpr uint32_t usartBrr(uint32_t clock, uint32_t baud)
{
    return (clock + (baud / 2U)) / baud;
}

static_assert(usartBrr(APB1_CLOCK, 115200U) == 0x8BU, "matches RM0390, Table 152");
static_assert(usartBrr(APB1_CLOCK, 9600U) == 0x683U, "104.1875 x 16 = 1667");

// A function template: works for any type that has "<"
template <typename T>
constexpr T largerOf(T a, T b)
{
    return (a < b) ? b : a;
}

// ---- Buffers ----

static RingBuffer<uint8_t, 64>  received;       // 63 characters
static RingBuffer<uint16_t, 16> readings;       // 15 readings: one slot stays free

// Watch these in the debugger
volatile uint32_t droppedCharacters;
volatile uint32_t largestBacklog;               // most characters waiting at once

extern "C" void USART2_IRQHandler()
{
    const uint32_t status = USART2_SR;
    if ((status & ((1U << 5) | (1U << 3))) != 0U)          // RXNE or ORE
    {
        const uint8_t byte = static_cast<uint8_t>(USART2_DR);
        if (!received.push(byte))
        {
            droppedCharacters = droppedCharacters + 1U;
        }
    }
}

// ---- Output ----

static void putChar(char c)
{
    while ((USART2_SR & (1U << 7)) == 0U) { }  // TXE
    USART2_DR = static_cast<uint8_t>(c);
}

static void putText(const char* text)
{
    while (*text != '\0')
    {
        putChar(*text++);
    }
}

static void putNumber(uint32_t value)
{
    char digits[10];
    size_t n = 0U;
    do
    {
        digits[n++] = static_cast<char>('0' + (value % 10U));
        value /= 10U;
    } while (value != 0U);
    while (n > 0U)
    {
        putChar(digits[--n]);
    }
}

// ---- Setup ----

static void hardwareInit()
{
    RCC_AHB1ENR |= (1U << 0);                    // GPIOAEN
    RCC_APB1ENR |= (1U << 17);                   // USART2EN
    RCC_APB2ENR |= (1U << 8);                    // ADC1EN

    // PA2, PA3: USART2 (AF7). PA0: analog.
    GPIOA_MODER &= ~((3U << 4) | (3U << 6));
    GPIOA_MODER |=  (2U << 4) | (2U << 6) | (3U << 0);
    GPIOA_AFRL  &= ~((0xFU << 8) | (0xFU << 12));
    GPIOA_AFRL  |=  (7U << 8) | (7U << 12);

    USART2_BRR = usartBrr(APB1_CLOCK, 115200U);  // a constant: 0x8B
    USART2_CR1 = (1U << 13) | (1U << 5) | (1U << 3) | (1U << 2);   // UE, RXNEIE, TE, RE
    NVIC_ISER1 = (1U << (38U - 32U));            // USART2: interrupt position 38

    ADC1_SMPR2 |= (7U << 0);                     // channel 0: 480 cycles
    ADC1_SQR3   = 0U;
    ADC1_CR2   |= (1U << 0);                     // ADON

    SYST_RVR = 16000U - 1U;                      // 1 ms at 16 MHz, polled
    SYST_CVR = 0U;
    SYST_CSR = (1U << 2) | (1U << 0);
}

static uint16_t adcRead()
{
    ADC1_CR2 |= (1U << 30);                      // SWSTART
    while ((ADC1_SR & (1U << 1)) == 0U) { }      // EOC
    return static_cast<uint16_t>(ADC1_DR);
}

// Average of the readings: pops each one and pushes it back, so the buffer stays the same
static uint32_t averageOfReadings()
{
    const size_t count = readings.size();
    uint32_t sum = 0U;

    for (size_t i = 0U; i < count; i++)
    {
        uint16_t value = 0U;
        readings.pop(value);
        sum += value;
        readings.push(value);
    }
    return (count > 0U) ? (sum / count) : 0U;
}

int main()
{
    hardwareInit();
    putText("\r\nRingBuffer<uint8_t, 64> and RingBuffer<uint16_t, 16>\r\n");
    putText("a = average of A0, s = buffer status\r\n> ");

    uint32_t ms = 0U;

    while (true)
    {
        // Every 10 ms: a new A0 reading. When the buffer is full, the oldest one goes.
        if ((SYST_CSR & (1U << 16)) != 0U)
        {
            if (++ms >= 10U)
            {
                ms = 0U;
                if (!readings.push(adcRead()))
                {
                    uint16_t oldest = 0U;
                    readings.pop(oldest);
                    readings.push(adcRead());
                }
            }
        }

        largestBacklog = largerOf<uint32_t>(largestBacklog, static_cast<uint32_t>(received.size()));

        uint8_t c = 0U;
        if (received.pop(c))
        {
            if (c == '\r')
            {
                putText("\r\n> ");
            }
            else
            {
                putChar(static_cast<char>(c));
            }

            if (c == 'a')
            {
                putText("\r\naverage of A0: ");
                putNumber(averageOfReadings());
                putText("\r\n> ");
            }
            else if (c == 's')
            {
                putText("\r\ncharacters waiting: ");
                putNumber(static_cast<uint32_t>(received.size()));
                putText(" of ");
                putNumber(static_cast<uint32_t>(received.capacity()));
                putText(", A0 readings: ");
                putNumber(static_cast<uint32_t>(readings.size()));
                putText(" of ");
                putNumber(static_cast<uint32_t>(readings.capacity()));
                putText("\r\n> ");
            }
        }
    }
}
