#pragma once

#include "LowPowerCommon.h"
#include "drivers/rp2040/pico_sleep.h"
#include "drivers/rp2040/pico_rosc.h"
#include "hardware/vreg.h"
#include "hardware/clocks.h"
#include "hardware/structs/scb.h"
#include "pico/runtime_init.h"
#include "vector"

namespace low_power {

class ArduinoLowPowerRP2040;
static ArduinoLowPowerRP2040 *selfArduinoLowPowerRP2040 = nullptr;

/**
 * @brief Low Power Management for RP2040: In lightSleep we just reduce the
 * processor system clock and voltage. In deepSleep we actually set the
 * processor as dormant, but we must choose between the wakeup by a pin or a
 * timer based wakeup. Only one single wakeup gpio pin is supported!
 *
 * @author Phil Schatzmann
 * for details see
 * -
 * https://github.com/raspberrypi/pico-extras/tree/master/src/rp2_common/pico_sleep
 * - https://github.com/matthias-bs/arduino-pico-sleep/tree/main/src
 * - https://ghubcoder.github.io/posts/awaking-the-pico/
 *
 */

class ArduinoLowPowerRP2040 : public ArduinoLowPowerCommon {
 public:
  ArduinoLowPowerRP2040() { selfArduinoLowPowerRP2040 = this; }

  bool isProcessingOnSleep(sleep_mode_enum_t sleep_mode) {
    bool result = false;
    switch (sleep_mode) {
      case sleep_mode_enum_t::modemSleep:
        result = true;
        break;
      case sleep_mode_enum_t::noSleep:
        result = true;
        break;
      case sleep_mode_enum_t::lightSleep:
        result = true;
        break;
      case sleep_mode_enum_t::deepSleep:
        result = false;
        break;
    }
    return result;
  }

  /// sets processor into sleep mode
  bool sleep(void) override {
    bool rc = false;
    switch (sleep_mode) {
      case sleep_mode_enum_t::deepSleep: {
        if (wakeup_pins.size() > 1) {
          LP_LOG("Error: only 1 wakeup pin is supported");
          return false;
        }
        if (wakeup_pins.size() > 0 && sleep_time_us > 0) {
          LP_LOG("Error: deepSleep supports either a wakeup pin or a sleep time");
          return false;
        }
        if (wakeup_pins.size() > 0) {
          // use wakeup pin: dormant mode
          LP_LOG("sleep_goto_dormant_until_pin");
          ClockState state = save_clock_state();
          sleep_run_from_dormant_source(dormant_source);
          if (wakeup_pins[0].change_type == pin_change_t::on_high) {
            sleep_goto_dormant_until_edge_high(wakeup_pins[0].pin);
          } else {
            sleep_goto_dormant_until_edge_low(wakeup_pins[0].pin);
          }
          // back from dormant state
          restore_clock_state(state);
          LP_LOG("sleep_goto_dormant_until_pin: ended");
          if (is_restart) rp2040.reboot();
        } else if (sleep_time_us > 0) {
          // use time to sleep
          ClockState state = save_clock_state();
          sleep_run_from_xosc();
          sleep_goto_sleep_for(sleep_time_us / 1000, timer_cb);
          // back from sleep
          restore_clock_state(state);
          LP_LOG("sleep_goto_sleep_for: ended");
          if (is_restart) rp2040.reboot();
        } else {
          // no wakeup source: sleep until any interrupt
          LP_LOG("processor_deep_sleep");
          ClockState state = save_clock_state();
          processor_deep_sleep();
          __wfi();
          restore_clock_state(state);
          if (is_restart) rp2040.reboot();
        }
        return true;
      }

      case sleep_mode_enum_t::lightSleep: {
        int idx = 0;
        for (auto pin : wakeup_pins) {
          attachInterrupt(digitalPinToInterrupt(pin.pin), interrupt_cb,
                          toMode(pin.change_type));
          is_wait_for_pin = true;
        }
        if (is_wait_for_pin) {
          light_sleep_begin();
          while (is_wait_for_pin) delay(timer_update_delay);
          light_sleep_end();
        } else {
          light_sleep();
        }
        return true;
      }

      case sleep_mode_enum_t::modemSleep:
        delay(sleep_time_us / 1000);
        return true;

      case sleep_mode_enum_t::noSleep:
        delay(sleep_time_us / 1000);
        return true;
    }

    return false;
  }

  bool setSleepTime(uint32_t time, time_unit_t time_unit_type) override {
    sleep_time_us = toUs(time, time_unit_type);
    // deepSleep supports only one wakeup source: pin or timer
    if (sleep_mode == sleep_mode_enum_t::deepSleep && wakeup_pins.size() > 0 &&
        sleep_time_us > 0) {
      LP_LOG("Error: deepSleep supports either a wakeup pin or a sleep time");
      return false;
    }
    return true;
  }

  bool addWakeupPin(int pin, pin_change_t change_type) override {
    PinChangeDef pin_change_def{pin, change_type};
    wakeup_pins.push_back(pin_change_def);
    // deepSleep supports only one wakeup pin and no additional timer
    if (sleep_mode == sleep_mode_enum_t::deepSleep &&
        (wakeup_pins.size() > 1 || sleep_time_us > 0)) {
      LP_LOG("Error: deepSleep supports only one wakeup pin and no sleep time");
      return false;
    }
    return true;
  }

  void clear() {
    ArduinoLowPowerCommon::clear();
    sleep_time_us = 0;
    is_wait_for_pin = false;
    is_restart = false;
    wakeup_pins.clear();
  }

  /// We force a restart after we wake up from sleep
  void setRestart(bool flag) { is_restart = flag; }

 protected:
  struct PinChangeDef {
    int pin;
    pin_change_t change_type;
    PinChangeDef(int p, pin_change_t ct) {
      pin = p;
      change_type = ct;
    }
  };
  std::vector<PinChangeDef> wakeup_pins;
  uint64_t sleep_time_us = 0;
  bool is_wait_for_pin = false;
  bool is_restart = false;
  int timer_update_delay = 2;
  uint32_t saved_sys_clock_khz = 0;
  enum vreg_voltage saved_voltage = VREG_VOLTAGE_DEFAULT;
  bool is_clock_reduced = false;
  dormant_source_t dormant_source = DORMANT_SOURCE_ROSC; //DORMANT_SOURCE_XOSC;

  struct ClockState {
    uint32_t scr;
    uint32_t sleep_en0;
    uint32_t sleep_en1;
  };

  static void timer_cb(unsigned int) {}

  ClockState save_clock_state() {
    return ClockState{scb_hw->scr, clocks_hw->sleep_en0, clocks_hw->sleep_en1};
  }

  /// Restores the clocks after dormant / deep sleep (PLLs, USB, sys clock)
  void restore_clock_state(const ClockState &state) {
    rosc_enable();
    scb_hw->scr = state.scr;  // clears SLEEPDEEP
    clocks_hw->sleep_en0 = state.sleep_en0;
    clocks_hw->sleep_en1 = state.sleep_en1;
    clocks_init();  // restarts xosc, PLLs and the USB clock
    set_sys_clock_khz(F_CPU / 1000, false);
    delay(timer_update_delay);
  }

  static void interrupt_cb() {
    selfArduinoLowPowerRP2040->is_wait_for_pin = false;
    if (selfArduinoLowPowerRP2040->is_restart) rp2040.reboot();
  }

  PinStatus toMode(pin_change_t ct) {
    switch (ct) {
      case pin_change_t::on_high:
        return RISING;
      case pin_change_t::on_low:
        return FALLING;
      default:
        return CHANGE;
    }
  }

  void light_sleep() {
    light_sleep_begin();
    delay(sleep_time_us / 1000);
    light_sleep_end();
  }

  /// Lowest system clock (in kHz) the PLL can generate (>= 15.3 MHz with the
  /// SDK's 750 MHz minimum VCO frequency)
  static uint32_t lowest_sys_clock_khz() {
    uint vco, postdiv1, postdiv2;
    for (uint32_t khz = 10000; khz <= 48000; khz += 1000) {
      if (check_sys_clock_khz(khz, &vco, &postdiv1, &postdiv2)) return khz;
    }
    return 0;
  }

  void light_sleep_begin() {
    LP_LOG("light_sleep_begin");
    saved_sys_clock_khz = clock_get_hz(clk_sys) / 1000;
    saved_voltage = vreg_get_voltage();
    is_clock_reduced = false;
    delay(timer_update_delay);
    uint32_t khz = lowest_sys_clock_khz();
    if (khz > 0 && set_sys_clock_khz(khz, false)) {
      is_clock_reduced = true;
      delay(timer_update_delay);
      // only lower the voltage when we really run at the low clock
      vreg_set_voltage(VREG_VOLTAGE_0_95);  // 0.85V did not work
    } else {
      LP_LOG("light_sleep_begin: could not reduce sys clock");
    }
  }

  void light_sleep_end() {
    LP_LOG("light_sleep_end");
    if (is_restart) rp2040.reboot();
    if (!is_clock_reduced) return;
    // restore the voltage before increasing the clock again
    vreg_set_voltage(saved_voltage);
    delay(timer_update_delay);
    set_sys_clock_khz(saved_sys_clock_khz, true);
    is_clock_reduced = false;
    delay(timer_update_delay);
  }

  inline void sleep_goto_dormant_until_edge_high(uint gpio_pin) {
    sleep_goto_dormant_until_pin(gpio_pin, true, true);
  }
  inline void sleep_goto_dormant_until_edge_low(uint gpio_pin) {
    sleep_goto_dormant_until_pin(gpio_pin, true, false);
  }
};

static ArduinoLowPowerRP2040 LowPower;

}  // namespace low_power