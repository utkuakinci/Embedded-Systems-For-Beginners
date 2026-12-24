// GPIO classes for the STM32F446: an output pin (Led) and an input pin (Button).
//
// The GPIO registers of one port are described as a struct, in the order of the
// register map (RM0390, section 7.4.11). A port is then simply a reference to the
// struct at the port's base address.

#ifndef GPIO_HPP
#define GPIO_HPP

#include <stdint.h>

struct GpioPort
{
    volatile uint32_t MODER;     // 0x00 mode
    volatile uint32_t OTYPER;    // 0x04 output type
    volatile uint32_t OSPEEDR;   // 0x08 output speed
    volatile uint32_t PUPDR;     // 0x0C pull-up / pull-down
    volatile uint32_t IDR;       // 0x10 input data
    volatile uint32_t ODR;       // 0x14 output data
    volatile uint32_t BSRR;      // 0x18 bit set / reset
    volatile uint32_t LCKR;      // 0x1C lock
    volatile uint32_t AFRL;      // 0x20 alternate function, pins 0-7
    volatile uint32_t AFRH;      // 0x24 alternate function, pins 8-15
};

// Base addresses: GPIOA at 0x40020000, one port every 0x400 bytes (RM0390, section 2.2.2)
inline GpioPort& portA() { return *reinterpret_cast<GpioPort*>(0x40020000U); }
inline GpioPort& portB() { return *reinterpret_cast<GpioPort*>(0x40020400U); }
inline GpioPort& portC() { return *reinterpret_cast<GpioPort*>(0x40020800U); }

// Switches on the clock of a port: GPIOAEN is bit 0 of RCC_AHB1ENR, GPIOBEN bit 1, ...
inline void enableClock(const GpioPort& port)
{
    volatile uint32_t& rcc_ahb1enr = *reinterpret_cast<volatile uint32_t*>(0x40023830U);
    const uint32_t index = (reinterpret_cast<uintptr_t>(&port) - 0x40020000U) / 0x400U;
    rcc_ahb1enr |= (1U << index);
}

class Led
{
public:
    // The constructor does the whole setup: clock, then output mode.
    Led(GpioPort& port, uint32_t pin)
        : port_(port), pin_(pin)
    {
        enableClock(port_);
        port_.MODER &= ~(3U << (pin_ * 2U));
        port_.MODER |=  (1U << (pin_ * 2U));    // 01: general purpose output
        off();
    }

    void on()  { port_.BSRR = (1U << pin_); }
    void off() { port_.BSRR = (1U << (pin_ + 16U)); }

    void toggle()
    {
        if (isOn()) { off(); } else { on(); }
    }

    bool isOn() const { return (port_.ODR & (1U << pin_)) != 0U; }

private:
    GpioPort& port_;             // which port: only this object can use it
    uint32_t  pin_;              // which pin of the port
};

class Button
{
public:
    // activeLow: true if pressing the button pulls the pin to GND, like B1 on the Nucleo
    Button(GpioPort& port, uint32_t pin, bool activeLow)
        : port_(port), pin_(pin), activeLow_(activeLow)
    {
        enableClock(port_);
        port_.MODER &= ~(3U << (pin_ * 2U));    // 00: input
    }

    bool isPressed() const
    {
        const bool high = (port_.IDR & (1U << pin_)) != 0U;
        return activeLow_ ? !high : high;
    }

private:
    GpioPort& port_;
    uint32_t  pin_;
    bool      activeLow_;
};

#endif
