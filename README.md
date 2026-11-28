# TWANG32 - C64 compatibility

Fork of [bdring/TWANG32](https://github.com/bdring/TWANG32) that replaces the MPU6050 spring joystick with a Commodore 64 / Amiga DB9 digital joystick.

## Changes in this fork

- **DB9 joystick:** UP/DOWN move the player, FIRE attacks. The digital inputs are converted into the tilt/wobble values the original game expects, with a press-time acceleration curve. Comment out `USE_DB9_JOYSTICK` in `config.h` to go back to the MPU6050.
- **Sound:** ported to the timer API of ESP32 Arduino core 3.x, no more silence after game over.
- **LED strip:** WS2812B (NeoPixel) on GPIO18.
- **Build on Linux:** header file names now match the `#include` directives.

### Hardware

**No accelerometer needed.** With the default configuration the MPU6050 and the spring joystick are not used: the firmware never initializes I2C, so leave them out.

| Original TWANG32 | This fork |
|---|---|
| MPU6050 accelerometer | not needed |
| Spring doorstop and its printed parts (`spring_clamp`, `knob_*` in `parts/stl`) | not needed |
| - | Male DB9 connector + Commodore 64 / Amiga joystick |

Everything else is unchanged: ESP32, LED strip, PAM8403 amplifier and speaker.

In the settings page served by the game's WiFi access point (see `TWANG32/wifi_ap.h`), *Attack Threshold* has no effect (each FIRE press always triggers an attack), and *Joystick Deadzone* only delays the start of movement slightly, so keep it at its minimum.

### Wiring the C64 joystick port

Mount a **male DB9** connector on the enclosure: the joystick cable plugs into it, exactly like on a Commodore 64 or Amiga.

```
  Solder side (back)            Front (pins facing you)

   5   4   3   2   1             1   2   3   4   5
     9   8   7   6                 6   7   8   9
```

| DB9 pin | Signal | Connect to |
|---|---|---|
| 1 | UP | ESP32 GPIO 32 |
| 2 | DOWN | ESP32 GPIO 33 |
| 3 | LEFT | ESP32 GPIO 13 |
| 4 | RIGHT | ESP32 GPIO 14 |
| 5 | POTX | not connected |
| 6 | FIRE | ESP32 GPIO 27 |
| 7 | +5V | **not connected** |
| 8 | GND | ESP32 GND |
| 9 | POTY | not connected |

- Each direction and FIRE is a switch that closes to GND (pin 8). The firmware enables the ESP32 internal pull-ups, so no resistors are needed.
- Leave pin 7 unconnected: ESP32 GPIOs are 3.3 V and are not 5 V tolerant, and the joystick does not need power.
- LEFT and RIGHT are read but not used by the game yet.
- If two signals turn out swapped, change the numbers in `TWANG32/config.h` (`DB9_PIN_*`) instead of resoldering.

### Other connections

| ESP32 GPIO | Connect to |
|---|---|
| 18 | WS2812B strip DIN, through a 330-470 Ω resistor |
| 25 | Audio amplifier input (DAC output) |

Power the LED strip directly from the 5 V supply and join all grounds (supply, ESP32, strip, amplifier, DB9 pin 8).

### Build

Requires **ESP32 Arduino core 3.x** (the sound code does not compile on 2.x). Tested with:

- core `esp32:esp32` 3.3.12, board *ESP32 Dev Module*
- FastLED 3.10.5
- RunningMedian 0.3.11

```bash
arduino-cli compile --fqbn esp32:esp32:esp32 ./TWANG32
arduino-cli upload -p /dev/ttyUSB0 --fqbn esp32:esp32:esp32 ./TWANG32
```
