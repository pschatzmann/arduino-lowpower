#pragma once

#include "LowPowerCommon.h"

namespace low_power {

/**
 * @brief Dummy low power implementation for the desktop (e.g. the
 * Arduino-Emulator), so that sketches compile and run unchanged on a PC.
 * Nothing is powered down: a sleep with a sleep time just waits (delay()),
 * so that the timing of a sketch stays similar. Wakeup pins are accepted
 * but ignored.
 * @author Phil Schatzmann
 */
class ArduinoLowPowerDesktop : public ArduinoLowPowerCommon {
 public:
  /// Processing goes on in every mode: nothing is powered down.
  bool isProcessingOnSleep(sleep_mode_enum_t sleep_mode) override {
    (void)sleep_mode;
    return true;
  }

  /// Waits for the sleep time (if one was defined)
  bool sleep(void) override {
    LP_LOG("sleep (desktop: delay)");
    if (sleep_mode == sleep_mode_enum_t::noSleep) return true;
    if (sleep_time_us == 0) return false;
    if (sleep_time_us >= 1000) {
      delay((unsigned long)(sleep_time_us / 1000));
    } else {
      delayMicroseconds((unsigned int)sleep_time_us);
    }
    return true;
  }

  bool setSleepTime(uint32_t time, time_unit_t time_unit_type) override {
    sleep_time_us = toUs(time, time_unit_type);
    return true;
  }

  /// Accepted, but there are no pins to wake up from
  bool addWakeupPin(int pin, pin_change_t change_type) override {
    (void)pin;
    (void)change_type;
    return true;
  }

  /// No modem sleep: it would not wait
  bool isModeSupported(sleep_mode_enum_t sleep_mode) override {
    return sleep_mode == sleep_mode_enum_t::lightSleep || sleep_mode == sleep_mode_enum_t::deepSleep;
  }

  void clear() override {
    ArduinoLowPowerCommon::clear();
    sleep_time_us = 0;
  }

 protected:
  uint64_t sleep_time_us = 0;
};

static ArduinoLowPowerDesktop LowPower;

}  // namespace low_power
