#pragma once

#include <Arduino.h>

#include "LowPowerConfig.h"

namespace low_power {

enum class sleep_mode_enum_t {
  noSleep,
  lightSleep,
  deepSleep,
  modemSleep,
};

enum class time_unit_t {
  sec,
  ms,
  us,
};

enum class pin_change_t {
  on_high,
  on_low,
};

/**
 * @brief Common API for power saving modes for different processor
 * architectures
 * @author Phil Schatzmann
 */

class ArduinoLowPowerCommon {
 public:
  /// Sets processor into sleep mode
  virtual bool sleep(void) = 0;

  /// Defines the sleep time
  virtual bool setSleepTime(uint32_t time, time_unit_t time_unit_type) = 0;

  /// Defines the wakup pin
  virtual bool addWakeupPin(int pin, pin_change_t change_type) = 0;

  /// Sets the processor into sleep mode for the indicated time. Returns false
  /// if the sleep time is not supported or if the processor could not sleep
  virtual bool sleepFor(uint32_t time, time_unit_t time_unit_type) {
    if (!setSleepTime(time, time_unit_type)) return false;
    return sleep();
  }

  /// Sets the flag to be active/inactive
  virtual void setActive(bool flag) { is_active = flag; }

  /// Defines the active time
  virtual void setActiveTime(uint32_t time, time_unit_t time_unit_type) {
    timeout_us = toUs(time, time_unit_type);
    char msg[80];
    sprintf(msg, "timeout %lu ms", (unsigned long)(timeout_us / 1000));
    LP_LOG(msg);
    updateTimeout();
  }

  /// Checks if we should be active (not sleeping) considering the defined setActiveTime()
  virtual bool isActive() {
    // unsigned difference: correct also when millis() wraps after ~49 days
    if (is_timeout_active &&
        (uint32_t)(millis() - timeout_start_ms) > (uint32_t)(timeout_us / 1000)) {
      LP_LOG("timed out");
      return false;
    }
    return is_active;
  }

  /// same as isActive()
  virtual operator bool() { return isActive(); }

  /// Defines the sleep mode
  virtual bool setSleepMode(sleep_mode_enum_t mode) {
    sleep_mode = mode;
    bool result = isModeSupported(mode);
    if (result && mode == sleep_mode_enum_t::modemSleep) sleep();
    return result;
  }

  /// Sets processor into sleep mode if active is false
  virtual void process() {
    // check if we need to be active
    if (isActive()) return;
    // sleep processor
    sleep();
    // after wakeup: recalculate next timeout (keeps is_active unchanged)
    updateTimeout();
  }

  /// Returns true if processing is possible in the current sleep mode
  virtual bool isProcessingOnSleep(sleep_mode_enum_t sleep_mode) = 0;

  /// Returns true if processing is possible in the current sleep mode
  virtual bool isProcessingOnSleep() {
    return isProcessingOnSleep(sleep_mode);
  };

  /// Provides information if the indicated mode is supported 
  virtual bool isModeSupported(sleep_mode_enum_t sleep_mode) {
    bool result = true;
    switch (sleep_mode) {
      case sleep_mode_enum_t::noSleep:
        result = false;
        break;
      case sleep_mode_enum_t::lightSleep:
        result = true;
        break;
      case sleep_mode_enum_t::deepSleep:
        result = true;
        break;
      case sleep_mode_enum_t::modemSleep:
        result = true;
        break;
    }
    return result;
  }

  /// reset the processing
  virtual void clear() {
    sleep_mode = sleep_mode_enum_t::deepSleep;
    time_unit = time_unit_t::ms;
    timeout_us = 0;
    timeout_start_ms = 0;
    is_timeout_active = false;
    is_active = true;
  }

 protected:
  bool is_active = true;
  uint32_t timeout_start_ms = 0;
  bool is_timeout_active = false;
  uint64_t timeout_us = 0;
  time_unit_t time_unit = time_unit_t::ms;
  sleep_mode_enum_t sleep_mode = sleep_mode_enum_t::deepSleep;

  /// Starts a new active period; no timeout if no active time is defined
  void updateTimeout() {
    timeout_start_ms = millis();
    is_timeout_active = timeout_us > 0;
  }

  /// Converts to microseconds (64 bit, so that long times do not overflow)
  uint64_t toUs(uint32_t time, time_unit_t time_unit) {
    switch (time_unit) {
      case time_unit_t::sec:
        return (uint64_t)time * 1000000ULL;
      case time_unit_t::ms:
        return (uint64_t)time * 1000ULL;
      case time_unit_t::us:
        return time;
    }
    LP_LOG("undefined error");
    return 0;
  }
};

}  // namespace low_power