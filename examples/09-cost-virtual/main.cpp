// What C++ costs, version 2 of 2: the same program with a virtual function.
//
// Led now implements an abstract interface, Output. blink() only knows Output,
// so every call to on() and off() goes through the object's vtable pointer.
//
// Compare with 09-cost-plain: look for "_ZTV" (vtables) in the map file.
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

// Anything that can be switched on and off
class Output
{
public:
    virtual void on()  = 0;                      // "= 0": pure virtual, every Output must provide it
    virtual void off() = 0;

protected:
    ~Output() = default;                         // protected: an Output is never deleted through this type
};

class Led : public Output
{
public:
    explicit Led(uint32_t pin) : pin_(pin) {}

    void init()
    {
        GPIOA_MODER &= ~(3U << (pin_ * 2U));
        GPIOA_MODER |=  (1U << (pin_ * 2U));
    }

    void on()  override { GPIOA_BSRR = (1U << pin_); }
    void off() override { GPIOA_BSRR = (1U << (pin_ + 16U)); }

private:
    uint32_t pin_;
};

// Called if a pure virtual function is ever called, for example from a constructor.
// Normally the C++ library provides it, but these examples are linked without it.
extern "C" void __cxa_pure_virtual()
{
    while (true)
    {
    }
}

static Led ld2(5U);
static Led external(6U);
static Output* const outputs[] = { &ld2, &external };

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

static void blink(Output& output)
{
    output.on();                                 // a virtual call: looked up in the vtable at run time
    delayMs(200U);
    output.off();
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
        blink(*outputs[which % 2U]);
        which = which + 1U;
    }
}
