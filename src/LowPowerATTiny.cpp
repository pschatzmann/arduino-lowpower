// The watchdog interrupt must be defined only once: so it is not in the header
#if defined(ARDUINO_attiny) || defined(ARDUINO_ARCH_AVR)

#include <avr/interrupt.h>
#include <avr/wdt.h>

namespace low_power {
volatile bool lp_watchdog_wakeup = false;
}

// watchdog interrupt: wakes up the processor
ISR(WDT_vect) { low_power::lp_watchdog_wakeup = true; }

#endif
