// RAII: two guard classes that undo their work in the destructor.
//
//   ChipSelect       pulls CS low in its constructor, and high again in its
//                    destructor, after the SPI has finished. Used for an SPI
//                    loopback test, as in 07-spi-loopback: jumper D11 -> D12.
//   CriticalSection  disables interrupts in its constructor and restores the
//                    previous state in its destructor. Used to read a 64-bit
//                    millisecond counter that SysTick_Handler updates.
//
// Every 100 ms, the program sends a block of bytes and checks the echo. A
// mismatch leaves the function early, but CS still goes high: the counters
// csLowCount and csHighCount stay equal.
//
// Clocks: 16 MHz HSI, APB2 = 16 MHz.

#include <stdint.h>
#include <stddef.h>

#define REG(address) (*reinterpret_cast<volatile uint32_t*>(address))

static volatile uint32_t& RCC_AHB1ENR = REG(0x40023830U);
static volatile uint32_t& RCC_APB2ENR = REG(0x40023844U);

static volatile uint32_t& GPIOA_MODER = REG(0x40020000U);
static volatile uint32_t& GPIOA_PUPDR = REG(0x4002000CU);
static volatile uint32_t& GPIOA_AFRL  = REG(0x40020020U);
static volatile uint32_t& GPIOB_MODER = REG(0x40020400U);
static volatile uint32_t& GPIOB_BSRR  = REG(0x40020418U);

static volatile uint32_t& SPI1_CR1    = REG(0x40013000U);
static volatile uint32_t& SPI1_SR     = REG(0x40013008U);
static volatile uint32_t& SPI1_DR     = REG(0x4001300CU);

static volatile uint32_t& SYST_CSR    = REG(0xE000E010U);
static volatile uint32_t& SYST_RVR    = REG(0xE000E014U);
static volatile uint32_t& SYST_CVR    = REG(0xE000E018U);

constexpr uint32_t CS_PIN = 6U;                  // PB6 = D10

// Watch these in the debugger
volatile uint32_t csLowCount;                    // ChipSelect constructors
volatile uint32_t csHighCount;                   // ChipSelect destructors
volatile uint32_t goodBlocks;
volatile uint32_t badBlocks;
volatile uint32_t secondsSinceReset;

// ---- Interrupts on and off ----

class CriticalSection
{
public:
    CriticalSection()
    {
        __asm volatile ("mrs %0, primask" : "=r" (savedPrimask_));   // remember: were interrupts on?
        __asm volatile ("cpsid i" ::: "memory");                     // interrupts off
    }

    ~CriticalSection()
    {
        __asm volatile ("msr primask, %0" :: "r" (savedPrimask_) : "memory");   // back to how it was
    }

    // A guard must not be copied: two destructors would restore the state twice.
    CriticalSection(const CriticalSection&) = delete;
    CriticalSection& operator=(const CriticalSection&) = delete;

private:
    uint32_t savedPrimask_;
};

// 64 bits: the Cortex-M4 reads it with two 32-bit loads, which an interrupt can split.
static volatile uint64_t milliseconds;

// The vector table in startup.c is C code: the handler needs a C name.
extern "C" void SysTick_Handler()
{
    milliseconds = milliseconds + 1U;
}

static uint64_t millisecondsNow()
{
    CriticalSection guard;                       // no SysTick between the two halves
    return milliseconds;
}                                                // guard's destructor: interrupts back on

static void delayMs(uint32_t ms)
{
    const uint64_t start = millisecondsNow();
    while ((millisecondsNow() - start) < ms)
    {
    }
}

// ---- SPI and chip select ----

static uint8_t spiTransfer(uint8_t out)
{
    while ((SPI1_SR & (1U << 1)) == 0U) { }      // TXE
    SPI1_DR = out;
    while ((SPI1_SR & (1U << 0)) == 0U) { }      // RXNE
    return static_cast<uint8_t>(SPI1_DR);
}

class ChipSelect
{
public:
    ChipSelect()
    {
        GPIOB_BSRR = (1U << (CS_PIN + 16U));     // CS low: device selected
        csLowCount = csLowCount + 1U;
    }

    ~ChipSelect()
    {
        while ((SPI1_SR & (1U << 7)) != 0U) { }  // BSY: let the last bit leave first
        GPIOB_BSRR = (1U << CS_PIN);             // CS high: released
        csHighCount = csHighCount + 1U;
    }

    ChipSelect(const ChipSelect&) = delete;
    ChipSelect& operator=(const ChipSelect&) = delete;
};

// Sends `length` bytes and checks that each one comes back. Returns early on the first mismatch.
static bool transferAndCheck(const uint8_t* data, size_t length)
{
    ChipSelect select;                           // CS low from here...

    for (size_t i = 0U; i < length; i++)
    {
        if (spiTransfer(data[i]) != data[i])
        {
            return false;                        // ...and high again here,
        }
    }
    return true;                                 // ...or here.
}

static void spiInit()
{
    // PA5 = SCK, PA6 = MISO, PA7 = MOSI: alternate function AF5. MISO pulled up.
    GPIOA_MODER &= ~((3U << 10) | (3U << 12) | (3U << 14));
    GPIOA_MODER |=  (2U << 10) | (2U << 12) | (2U << 14);
    GPIOA_AFRL  &= ~((0xFU << 20) | (0xFU << 24) | (0xFU << 28));
    GPIOA_AFRL  |=  (5U << 20) | (5U << 24) | (5U << 28);
    GPIOA_PUPDR &= ~(3U << 12);
    GPIOA_PUPDR |=  (1U << 12);

    // PB6: chip select output, high
    GPIOB_BSRR   = (1U << CS_PIN);
    GPIOB_MODER &= ~(3U << (CS_PIN * 2U));
    GPIOB_MODER |=  (1U << (CS_PIN * 2U));

    SPI1_CR1 = (1U << 9) | (1U << 8) | (3U << 3) | (1U << 2);   // SSM, SSI, 1 MHz, controller, mode 0
    SPI1_CR1 |= (1U << 6);                                      // SPE
}

int main()
{
    RCC_AHB1ENR |= (1U << 0) | (1U << 1);        // GPIOAEN, GPIOBEN
    RCC_APB2ENR |= (1U << 12);                   // SPI1EN

    SYST_RVR = 16000U - 1U;                      // 1 ms at 16 MHz
    SYST_CVR = 0U;
    SYST_CSR = (1U << 2) | (1U << 1) | (1U << 0);

    spiInit();

    static uint8_t block[8] = { 0x55U, 0xAAU, 0x00U, 0xFFU, 0x12U, 0x34U, 0x56U, 0x00U };

    while (true)
    {
        block[7] = static_cast<uint8_t>(block[7] + 1U);         // a changing byte

        if (transferAndCheck(block, sizeof(block)))
        {
            goodBlocks = goodBlocks + 1U;
        }
        else
        {
            badBlocks = badBlocks + 1U;
        }

        secondsSinceReset = static_cast<uint32_t>(millisecondsNow() / 1000U);
        delayMs(100U);
    }
}
