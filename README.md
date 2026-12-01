# Low Power Library

[![Arduino Library](https://img.shields.io/badge/Arduino-Library-blue.svg)](https://www.arduino.cc/reference/en/libraries/)
[![Documentation](https://img.shields.io/badge/API-Documentation-blue.svg)](https://pschatzmann.github.io/arduino-lowpower/)
[![License: MIT](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

If you want to process sensor readings powered by batteries it is critical that the power usage is minimized to extend the battery life. This can be achieved by different means (e.g. reducing the cpu speed, adjusting the voltage) or by sleeping the processor. 


This library allows the use of the low power features for the following architechtures:

- ESP32
- ESP8266
- RP2040
- SAMD
- AVR: ATTiny and ATmega (e.g. Arduino Nano, Uno)
- Desktop (e.g. [Arduino-Emulator](https://github.com/pschatzmann/Arduino-Emulator)): a dummy implementation, so that sketches compile unchanged; a sleep just waits for the sleep time

We support the sleep modes lightSleep and deepSleep: The difference between them is the power saving and wakeup time.

The [common API](https://pschatzmann.github.io/arduino-lowpower/classlow__power_1_1ArduinoLowPowerCommon.html) supports the definition of

- the sleep mode
- the active time
- the sleep period
- wakup pins

## Example

Here is an example that sets the processor into deep-sleep after 2 seconds of activity and let's it wake up by setting gpio pin 4 to active.

```C++
#include "LowPower.h"

void setup() {
  Serial.begin(115200);

  // setup low power definition
  LowPower.setActiveTime(4, time_unit_t::sec);
  LowPower.setSleepMode(sleep_mode_enum_t::deepSleep);
  LowPower.addWakeupPin(1, pin_change_t::on_high);
}

void loop() {
  Serial.print("loop running for 4 sec");
  LowPower.process();
}
```

Further examples can be found [here](examples).


## Documentaion

There is a [common API](https://pschatzmann.github.io/arduino-lowpower/classlow__power_1_1ArduinoLowPowerCommon.html): however each architecture might support some specific additional methods to fine tune the processing:

- [RP2040](https://pschatzmann.github.io/arduino-lowpower/classlow__power_1_1ArduinoLowPowerRP2040.html)
- [ESP32](https://pschatzmann.github.io/arduino-lowpower/classlow__power_1_1ArduinoLowPowerESP32.html)
- [ESP8266](https://pschatzmann.github.io/arduino-lowpower/classlow__power_1_1ArduinoLowPowerESP8266.html)
- [SAMD](https://pschatzmann.github.io/arduino-lowpower/classlow__power_1_1ArduinoLowPowerSAMD.html)
- [AVR (ATTiny, ATmega)](https://pschatzmann.github.io/arduino-lowpower/classlow__power_1_1ArduinoLowPowerATTiny.html)
- [Desktop (dummy)](https://pschatzmann.github.io/arduino-lowpower/classlow__power_1_1ArduinoLowPowerDesktop.html)

## Project Status

The project is compiling w/o errors, [but not all functionality has been tested](https://github.com/pschatzmann/arduino-lowpower/wiki/Testing-Status).
Any help and feedback is welcome!


## Installation in Arduino

You can download the library as zip and call include Library -> zip library. Or you can git clone this project into the Arduino libraries folder e.g. with

```
cd  ~/Documents/Arduino/libraries
git clone https://github.com/pschatzmann/arduino-lowpower.git
```

I recommend to use git because you can easily update to the latest version just by executing the ```git pull``` command in the project folder.
