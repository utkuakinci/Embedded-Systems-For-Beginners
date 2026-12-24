// What C++ costs, version 1 of 2: a plain class.
//
// LD2 (PA5) and an external LED on PA6 (D12) blink one after the other. The
// LEDs are reached through an array of Led pointers, chosen at run time.
//
// 09-cost-virtual is the same program with a virtual function. Compare the
// two map files, or the sizes that GitHub Actions reports.
//
// Clocks: 16 MHz HSI.

#include <stdint.h>

#define REG(address) (*reinterpret_cast<volatile uint32_t*>(address))

static volatile uint32_t& RCC_AHB1ENR = REG(0x40023830U);
static volatile uint32_t& GPIOA_MODER = REG(0x40020000U);
static volatile uint32_t& GPIOA_BSRR  = REG(0x40020018U);
static volatile uint32_t& SYST_CSR    = REG(0xE000E010U);
static volatile uint32_t& SYST_RVR    = REG(0xE000E014U);
static volatile uint32_t& SYST_CVR    = REG(0xE000E018U);

class Led
{
public:
    explicit Led(uint32_t pin) : pin_(pin) {}

    void init()
    {
        GPIOA_MODER &= ~(3U << (pin_ * 2U));
        GPIOA_MODER |=  (1U << (pin_ * 2U));
    }

    void on()  { GPIOA_BSRR = (1U << pin_); }
    void off() { GPIOA_BSRR = (1U << (pin_ + 16U)); }

private:
    uint32_t pin_;
};

static Led ld2(5U);
static Led external(6U);
static Led* const leds[] = { &ld2, &external };

volatile uint32_t which;                         // the debugger can change it

static void delayMs(uint32_t ms)
{
    while (ms > 0U)
    {
        if ((SYST_CSR & (1U << 16)) != 0U)
        {
            ms--;
        }
    }
}

static void blink(Led& led)
{
    led.on();                                    // a direct call: the compiler knows the function
    delayMs(200U);
    led.off();
    delayMs(200U);
}

int main()
{
    RCC_AHB1ENR |= (1U << 0);                    // GPIOAEN
    SYST_RVR = 16000U - 1U;                      // 1 ms at 16 MHz
    SYST_CVR = 0U;
    SYST_CSR = (1U << 2) | (1U << 0);

    ld2.init();
    external.init();

    while (true)
    {
        blink(*leds[which % 2U]);
        which = which + 1U;
    }
}
