#pragma once

#include <avr/interrupt.h>
#include <avr/power.h>  // Power management
#include <avr/sleep.h>  // Sleep Modes
#include <avr/wdt.h>

#include "LowPowerCommon.h"

//#include <SoftwareSerial.h>
//SoftwareSerial Serial(2, 3);  // RX and TX

// ATtiny uses WDTCR, ATmega uses WDTCSR
#if defined(WDTCSR)
#  define LP_WDT_REG WDTCSR
#else
#  define LP_WDT_REG WDTCR
#endif

/// Maximum number of wakeup pins
#ifndef LP_ATTINY_MAX_WAKEUP_PINS
#  define LP_ATTINY_MAX_WAKEUP_PINS 2
#endif

namespace low_power {

/// Set by the watchdog interrupt (defined in LowPowerATTiny.cpp)
extern volatile bool lp_watchdog_wakeup;

class ArduinoLowPowerATTiny;
static ArduinoLowPowerATTiny *selfArduinoLowPowerATTiny = nullptr;

/**
 * @brief Low Power Management for ATTiny:
 * - deep sleep: can be woken up by pins or time based. Internally
 * we use the watchdog in interrupt mode.
 * - In power down only a LOW level on an external interrupt pin (INT0) can
 * wake up the processor, so only pin_change_t::on_low is supported for
 * wakeup pins.
 *
 * @author Phil Schatzmann
 * see https://www.re-innovation.co.uk/docs/sleep-modes-on-attiny85/
 */

class ArduinoLowPowerATTiny : public ArduinoLowPowerCommon {
 public:
  ArduinoLowPowerATTiny() { selfArduinoLowPowerATTiny = this; }

  /// you cant do any processing which we sleep
  bool isProcessingOnSleep(sleep_mode_enum_t sleep_mode) { return false; }

  /// sets processor into sleep mode
  bool sleep(void) override {
    if (sleep_mode == sleep_mode_enum_t::deepSleep) {
      is_pin_wakeup = false;
      attachWakeupPins();
      set_sleep_mode(SLEEP_MODE_PWR_DOWN);
      if (sleep_time_us == 0) {
        // no timer: sleep until a wakeup pin fires
        doDeepSleep();
      } else {
        // fill the time with the largest watchdog periods which fit
        uint32_t open_ms = sleep_time_us / 1000;
        if (open_ms < timings_ms[0]) open_ms = timings_ms[0];
        while (open_ms >= timings_ms[0] && !is_pin_wakeup) {
          int idx = getTimeIdx(open_ms);
          lp_watchdog_wakeup = false;
          startWatchdog(idx);
          doDeepSleep();
          if (lp_watchdog_wakeup) open_ms -= timings_ms[idx];
        }
        stopWatchdog();
      }
      sleep_disable();
      detachWakeupPins();
      set_sleep_mode(SLEEP_MODE_IDLE);
    } else {
      // disable all except the timer 1
      set_sleep_mode(SLEEP_MODE_IDLE);
      power_all_disable();
      power_timer0_enable();
      delay(sleep_time_us / 1000);
      power_all_enable();
    }
    return true;
  }

  bool setSleepTime(uint32_t time, time_unit_t time_unit_type) override {
    sleep_time_us = toUs(time, time_unit_type);
    return true;
  }

  /// Only pin_change_t::on_low on external interrupt pins is supported
  bool addWakeupPin(int pin, pin_change_t change_type) override {
    if (change_type != pin_change_t::on_low) {
      LP_LOG("Error: only on_low is supported");
      return false;
    }
    if (digitalPinToInterrupt(pin) == NOT_AN_INTERRUPT) {
      LP_LOG("Error: not an interrupt pin");
      return false;
    }
    if (pin_count >= LP_ATTINY_MAX_WAKEUP_PINS) {
      LP_LOG("Error: too many wakeup pins");
      return false;
    }
    wakeup_pins[pin_count++] = pin;
    return true;
  }

  bool isModeSupported(sleep_mode_enum_t sleep_mode) override { return true; }

  void clear() {
    LP_LOG("clear");
    ArduinoLowPowerCommon::clear();
    sleep_time_us = 0;
    pin_count = 0;
    is_pin_wakeup = false;
    set_sleep_mode(SLEEP_MODE_IDLE);
  }

 protected:
  volatile bool is_pin_wakeup = false;
  uint64_t sleep_time_us = 0;
  int wakeup_pins[LP_ATTINY_MAX_WAKEUP_PINS];
  uint8_t pin_count = 0;
  // watchdog timeouts for the prescaler values 0 - 9
  const uint16_t timings_ms[10] = {16,  32,   64,   125,  250,
                                   500, 1000, 2000, 4000, 8000};

  /// Starts the watchdog in interrupt mode with the indicated prescaler
  /// index. wdt_enable() takes care of the timed sequence; we add WDIE, so
  /// the first timeout triggers the interrupt (which wakes us up) and not a
  /// reset. The watchdog is restarted for each period.
  void startWatchdog(int idx) {
    cli();
    wdt_reset();
    wdt_enable(idx);
    LP_WDT_REG |= _BV(WDIE);
    sei();
  }

  void stopWatchdog() {
    cli();
    wdt_reset();
    MCUSR &= ~_BV(WDRF);
    wdt_disable();
    sei();
  }

  /// get the largest watchdog period which is not longer then the
  /// requested time
  int getTimeIdx(uint32_t ms) {
    int result = 0;
    for (int j = 0; j < 10; j++) {
      if (timings_ms[j] <= ms) result = j;
    }
    return result;
  }

  // LOW level interrupt keeps firing: so we only attach it while sleeping
  void attachWakeupPins() {
    for (int j = 0; j < pin_count; j++) {
      attachInterrupt(digitalPinToInterrupt(wakeup_pins[j]), pinWakupCB, LOW);
    }
  }

  void detachWakeupPins() {
    for (int j = 0; j < pin_count; j++) {
      detachInterrupt(digitalPinToInterrupt(wakeup_pins[j]));
    }
  }

  static void pinWakupCB() {
    if (selfArduinoLowPowerATTiny == nullptr) return;
    selfArduinoLowPowerATTiny->is_pin_wakeup = true;
    // avoid an interrupt storm while the pin stays low
    selfArduinoLowPowerATTiny->detachWakeupPins();
  }

  // set processor into deep sleep
  void doDeepSleep() {
    cli();
    sleep_enable();
#if defined(sleep_bod_disable)
    sleep_bod_disable();
#endif
    sei();
    sleep_cpu();
    sei();
  }
};

static ArduinoLowPowerATTiny LowPower;

}  // namespace low_power
