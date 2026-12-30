# PixMob wristband controller

Control a PixMob light-up wristband from a phone browser, using an Arduino and an
infrared emitter. Even a flip phone works.

<img src="docs/screenshot.png" width="360" alt="The control page: color buttons, a rainbow button, sliders for rainbow speed and brightness, effects, rainbows to save to the wristband, and other controls">

## About this project

This is a vibe coded hobby project. I made it to control a pair of wristbands I
received from Netflix House at the King of Prussia mall. The code was written by
AI (Claude Code), and I tested it on the real hardware.

It is built around my exact parts, so expect to adjust things for yours. It has
been tested with a PixMob X2 wristband, with a circuit board marked PALM V2.6.3.
Other infrared PixMob wristbands may work. The radio (RF) and Bluetooth ones will
not. There is no warranty or support, and the project is not affiliated with
PixMob or Netflix.

**Before you use it:** the "Save to wristband" buttons permanently replace the
effect your wristband came with, and this project cannot restore it. Other
commands may also stop that effect. See [Limits](#limits).

## What it does

- Six colors and a rainbow, each solid, flashing or slowly fading
- Color cycle and a demo of the effects
- Rainbow speed and brightness sliders
- Saves a slow, medium or fast rainbow to the wristband, which then plays by itself
- Shows its IP address on the Arduino's LED matrix
- Runs from any USB charger, with no computer, app or internet connection

## Dependencies

### Hardware

| Part | Used for |
|---|---|
| [Arduino Uno R4 WiFi](https://docs.arduino.cc/hardware/uno-r4-wifi/) | Runs everything. The code relies on its Wi-Fi and LED matrix. |
| [Seeed Grove - Infrared Emitter](https://wiki.seeedstudio.com/Grove-Infrared_Emitter/) | Sends the commands |
| Infrared PixMob wristband | Mine takes two CR2032 batteries |
| USB-C cable, plus a charger or computer | Power and uploading |

### Software to install

| Software | Version used | Used for |
|---|---|---|
| [Arduino IDE](https://www.arduino.cc/en/software) or [arduino-cli](https://arduino.github.io/arduino-cli/) | any recent | Building and uploading |
| Arduino UNO R4 Boards (`arduino:renesas_uno`) | 1.4.1 | Board support |
| [IRremote](https://github.com/Arduino-IRremote/Arduino-IRremote) | 4.7.1 | Sending the 38 kHz infrared signal |

These libraries come with the board package, so there is nothing extra to install:

- `WiFiS3`: Wi-Fi and the web server
- `Arduino_LED_Matrix`: the IP address display
- `EEPROM`: remembers which rainbow was saved last

The web page is plain HTML, CSS and JavaScript stored on the Arduino. It uses no
frameworks and loads nothing from the internet.

## What's in this repo

| Path | Contents |
|---|---|
| `pixmob_controller/` | The finished controller |
| `pixmob_controller/pixmob_controller.ino` | Wi-Fi, web server, and sending |
| `pixmob_controller/pixmob.h` | PixMob commands and effect timing |
| `pixmob_controller/web.h` | The web page |
| `pixmob_controller/display.h` | The IP address display |
| `pixmob_controller/arduino_secrets.example.h` | Template for your Wi-Fi details |
| `pixmob_poc/` | The first test sketch, which only cycles through colors |

## Wiring

| Emitter wire | Uno R4 pin |
|---|---|
| Red | 5V |
| Black | GND |
| Yellow | D3 |
| White, if present | not connected |

## Setup

1. Install the software listed under [Dependencies](#dependencies). With
   `arduino-cli`:

   ```sh
   arduino-cli core update-index
   arduino-cli core install arduino:renesas_uno@1.4.1
   arduino-cli lib install IRremote@4.7.1
   ```
2. Copy `pixmob_controller/arduino_secrets.example.h` to `arduino_secrets.h` in
   the same folder and fill it in. Git ignores that file.
3. Open `pixmob_controller.ino` in Arduino IDE, select Arduino UNO R4 WiFi, and
   upload. With `arduino-cli` instead:

   ```sh
   arduino-cli board list    # shows the port
   arduino-cli compile -b arduino:renesas_uno:unor4wifi pixmob_controller
   arduino-cli upload -b arduino:renesas_uno:unor4wifi -p PORT pixmob_controller
   ```
4. Read the address off the Arduino's LED matrix, then open it on a phone on the
   same Wi-Fi. It shows two characters at a time, and the bar along the bottom
   shows how far through the address you are. Once the page is opened, it shows
   the address one more time and goes blank.
   Press reset to see it again. Serial Monitor (115200 baud) prints it too.

If home Wi-Fi is not set or cannot be reached at startup, the Arduino starts its
own network, using the name and password in `arduino_secrets.h`. The page is then
at http://192.168.4.1.

## Limits

- The wristband must stay in the emitter's beam (about 17 degrees either side).
- Colors use a command that holds until the next one, repeated every 0.4 s.
  Shorter commands blinked. The Arduino sometimes pauses sending for over a second.
- Brightness works by sending dimmer colors, so mixed colors can shift at low settings.
- Brightness and rainbow speed return to their defaults when the Arduino restarts.
- While reconnecting to lost Wi-Fi, effects pause for several seconds at a time.
- There is no login: anyone on the same network can use the page.
- "Save to wristband" stores a slow, medium or fast 20% rainbow on every wristband
  in the beam, replacing its own effect. The original effect cannot be restored
  from here. The wristband then plays the rainbow without the Arduino.
- "Own effect" restarts that rainbow. It also saves the rainbow's timing again, so
  only use it with wristbands that have one of these rainbows saved.
- `FLAGS` in `pixmob.h` keeps this wristband's own power-on effect enabled. For a
  wristband without one, set it to `0x00`, because `0x11` would turn one on.

## Credits

The PixMob protocol was worked out by other people, and this project would not
exist without them:

- [jamesw343/PixMob_IR](https://github.com/jamesw343/PixMob_IR): the protocol
  documentation, and the encoding table copied into this code
- [danielweidman/pixmob-ir-reverse-engineering](https://github.com/danielweidman/pixmob-ir-reverse-engineering):
  the infrared timing and known working color codes

Both use the MIT license. See [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).
