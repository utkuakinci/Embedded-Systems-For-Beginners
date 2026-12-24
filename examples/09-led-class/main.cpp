// Classes for hardware: two Led objects and one Button object.
//
//   green    LD2 on PA5 blinks twice per second, all by itself
//   external the LED on PA6 (D12) is on while B1 is held
//
// The objects are global, so their constructors run before main(): startup.c
// calls them through the .init_array table. When main() starts, the pins are
// already set up.
//
// systick.c is plain C. main.cpp calls it through the extern "C" declarations
// in systick.h.
//
// Clocks: 16 MHz HSI.

#include "gpio.hpp"
#include "systick.h"

Led    green(portA(), 5U);                       // LD2
Led    external(portA(), 6U);                    // D12, with a 330 ohm resistor
Button userButton(portC(), 13U, true);           // B1 pulls PC13 low

// Watch these in the debugger
volatile uint32_t blinks;
volatile bool     buttonHeld;

int main()
{
    systick_init();

    uint32_t lastBlink = systick_ms();

    while (true)
    {
        buttonHeld = userButton.isPressed();
        if (buttonHeld)
        {
            external.on();
        }
        else
        {
            external.off();
        }

        if ((systick_ms() - lastBlink) >= 250U)  // two blinks per second = toggle every 250 ms
        {
            lastBlink += 250U;
            green.toggle();
            blinks++;
        }
    }
}
