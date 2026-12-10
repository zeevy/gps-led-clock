# GPS clock with a 32x8 LED matrix

A clock that takes the time from a GPS module and shows it on a 32x8 MAX7219 LED matrix. It runs on an Arduino Nano, a Wemos D1 mini or an ESP32 board, see [Boards](#boards). It works indoors, needs no internet, and you never have to set it.

[![Build](https://github.com/zeevy/gps-led-clock/actions/workflows/build.yml/badge.svg)](https://github.com/zeevy/gps-led-clock/actions/workflows/build.yml) [![Release](https://img.shields.io/github/v/release/zeevy/gps-led-clock)](https://github.com/zeevy/gps-led-clock/releases) [![License: MIT](https://img.shields.io/github/license/zeevy/gps-led-clock)](LICENSE)

<img src="https://github.com/user-attachments/assets/65b796b9-a7a7-471e-b6f8-0650e257d205" alt="The finished clock in a black 3D printed case, showing 10:29 in red LEDs" width="800">

## What it shows

### Time

Most of the day. Digits slide when they change, the colon blinks, and in 12 hour mode the bottom right dot means PM.

<img src="docs/images/screen-clock.svg" alt="LED display showing 05:19 with the colon and the PM dot" width="408">

### Date, moon, sun and satellites

Every 2 minutes 30 seconds the date scrolls by, then today's reminders. Then one of these, in turn: the moon phase with an 8x8 picture of the moon, today's [sunrise and sunset](#sunrise-and-sunset), the number of satellites the GPS can see, or the [countdowns](#reminders-and-countdowns). The moon scroll pauses for 2 seconds with only the percent and the moon on screen, centred together.

<img src="docs/images/scroll-date.svg" alt="Date scroll: SUN 6th DEC 2026" width="784">

<img src="docs/images/scroll-moon.svg" alt="Moon scroll: WAXING GIBBOUS 85% followed by a picture of the moon" width="800">

<img src="docs/images/screen-moon-pause.svg" alt="Moon pause: 85% and the moon picture in the middle of the display" width="408">

<img src="docs/images/scroll-sun.svg" alt="Sun scroll: SUNRISE 06:31 SUNSET 17:52" width="800">

<img src="docs/images/scroll-sats.svg" alt="Satellite scroll: 12 SATS SEEN" width="592">

### Alarm

While an alarm rings, the whole time blinks at day brightness and the buzzer beeps. A short press of the button snoozes it for 9 minutes, and a 2 second hold stops it for the day. It stops by itself after 2 minutes. See [Alarms and the button](#alarms-and-the-button).

### Reminder

At its time a reminder beeps and scrolls, for example `PAY THE RENT`. After that it scrolls with the date until a short press of the button clears it, or the day ends. See [Reminders and countdowns](#reminders-and-countdowns).

### Message

On the Wi-Fi boards, a message typed on the [web page](#web-page) beeps once and scrolls, for example `TEA IS READY`. It scrolls once, or again every 5 seconds for up to 60 minutes with the time in between. A short press of the button stops it. A ringing alarm and a reminder go first.

### Waiting for GPS time

When the GPS stops sending the time, the clock keeps counting on its own for 1 hour, and the colon keeps blinking. While the GPS has no time after that, for example after a long power cut, the clock scrolls how many satellites it sees. The Wi-Fi boards take the time from the internet meanwhile, see [Wi-Fi](#wi-fi-esp32-and-d1-mini).

<img src="docs/images/scroll-waiting.svg" alt="Scroll: WAITING FOR GPS TIME  11 SATS SEEN" width="800">

### No GPS data

When the GPS sends nothing and the clock has no time, it scrolls `NO GPS DATA - CHECK WIRING` again and again. A Wi-Fi board with the time from the internet shows the clock instead, so it also works with no GPS module.

<img src="docs/images/scroll-nodata.svg" alt="Scroll: NO GPS DATA - CHECK WIRING" width="800">

### Moon pictures

These are all the moon pictures the clock can draw. The phase is worked out from the date, so no sensor or internet is needed. It is right to within about a day.

<img src="docs/images/moon-phases.svg" alt="The 8 moon pictures: new moon, waxing crescent, first quarter, waxing gibbous, full moon, waning gibbous, last quarter and waning crescent" width="800">

## Features

- Time from GPS, shifted to your time zone (IST by default).
- Works indoors. The clock needs only the GPS time, not a position fix.
- Keeps the time on its own for 1 hour when the GPS time stops.
- Wi-Fi on the ESP32 boards and the D1 mini: set up from a phone, time from the internet when the GPS has none, and daylight saving from a time zone rule. A power saving mode, off by default.
- A web page on the Wi-Fi boards, behind a 6 digit PIN: see the clock face live, set the alarms and reminders, send a message to the matrix, and change the time zone, brightness, chime, info scroll and welcome text with no new upload.
- Home Assistant on the Wi-Fi boards: it finds the clock by itself over MQTT. Send a text to scroll, set the brightness and the chime, see a ringing alarm and stop it.
- Up to 4 alarms with weekdays, snooze and auto stop, with a buzzer and one button. 8 on the Wi-Fi boards.
- Up to 8 reminders: once, every day, on chosen weekdays, monthly or yearly, with a countdown like `12 DAYS TO CHRISTMAS`.
- An hourly chime, off by default and quiet at night.
- 12 or 24 hour format, switched by power cycling at start up, or on the setup page on the Wi-Fi boards.
- Dims at night, from sunset to sunrise or from 21:00 to 06:59. Or a light sensor sets the brightness.
- Date, moon phase, sunrise and sunset, and satellite count every 2 minutes 30 seconds.
- Clear screens when something is wrong: waiting for GPS time, or no GPS data at all.
- The GPS uses its own pins, so you can upload new firmware with everything connected.
- Builds for the Arduino Nano, the Wemos D1 mini and 6 ESP32 boards, see [Boards](#boards).
- Install on the ESP32 boards and the D1 mini from the browser, on the [install page](https://zeevy.github.io/gps-led-clock/). It also sets up the Wi-Fi over the same USB cable.
- A 3D printed case in the [case](case/README.md) folder.

## Boards

| Board | Env | Chip | Notes |
|---|---|---|---|
| Arduino Nano | `nanoatmega328` | ATmega328P | No Wi-Fi. Alarms and reminders are set in `src/config.h`. The [case](#case) is made for it |
| Wemos D1 mini | `d1_mini` | ESP8266 | No trial after a [firmware update](#firmware-update) |
| ESP32 DevKit V1 | `esp32dev` | ESP32 | |
| Lolin S2 mini | `lolin_s2_mini` | ESP32-S2 | After the install page, unplug it and plug it in again, then press Install once more to set up the Wi-Fi |
| ESP32-S3 DevKitC-1 | `esp32s3` | ESP32-S3 | For an S3 board with a USB to UART chip. Use the USB port marked UART or COM |
| ESP32-S3 super mini or zero | `esp32s3_usb` | ESP32-S3 | For an S3 with only the chip's own USB port. The serial monitor runs on it |
| ESP32-C3 super mini | `esp32c3` | ESP32-C3 | The button is the on-board BOOT button. If it does not connect, hold BOOT while you plug it in |
| ESP32-C6 DevKitC-1 | `esp32c6` | ESP32-C6 | The button is the on-board BOOT button. Use the USB port marked UART |

The Nano has no Wi-Fi. All the other boards have the [Wi-Fi](#wi-fi-esp32-and-d1-mini), the [web page](#web-page), [Home Assistant](#home-assistant) and the [install page](https://zeevy.github.io/gps-led-clock/). To add a board, see [Add a board](#add-a-board).

### Pins

| Board | GPS TX to | Matrix DIN | Matrix CLK | Matrix CS | Button | Buzzer | Light sensor |
|---|---|---|---|---|---|---|---|
| Arduino Nano | D8 | D11 | D13 | D10 | D2 | D3 | A1 |
| Wemos D1 mini | D2 | D7 | D5 | D8 | D3 | D1 | A0 |
| ESP32 DevKit V1 | GPIO16 | GPIO23 | GPIO18 | GPIO5 | GPIO27 | GPIO25 | GPIO34 |
| Lolin S2 mini | GPIO4 | GPIO11 | GPIO7 | GPIO12 | GPIO5 | GPIO9 | GPIO3 |
| ESP32-S3 DevKitC-1 | GPIO6 | GPIO11 | GPIO12 | GPIO10 | GPIO4 | GPIO5 | GPIO1 |
| ESP32-S3 super mini or zero | GPIO6 | GPIO11 | GPIO12 | GPIO10 | GPIO4 | GPIO5 | GPIO1 |
| ESP32-C3 super mini | GPIO3 | GPIO6 | GPIO4 | GPIO7 | GPIO9 (BOOT button) | GPIO5 | GPIO1 |
| ESP32-C6 DevKitC-1 | GPIO2 | GPIO19 | GPIO21 | GPIO18 | GPIO9 (BOOT button) | GPIO20 | GPIO1 |

These are the board's own pins. The matrix DIN and CLK are the board's hardware SPI pins. On the Wi-Fi boards the Hardware screen of the [web page](#web-page) can move the pins, so the clock fits a board that is already wired another way. On the D1 mini DIN, CLK and the light sensor stay where they are.

## Parts

| Part | Notes |
|---|---|
| A board from the [Boards](#boards) table | A headerless Arduino Nano fits the case best |
| GPS module, NEO-6M type (GY-GPS6MV2) | With its patch antenna. Must send at 9600 baud, see [GPS setup](#gps-setup) |
| 32x8 LED matrix | 4 MAX7219 modules in one row (FC-16 type) |
| 74AHCT125 or 74HCT125 | Only on the D1 mini and the ESP32 boards, see [Wiring on the 3.3 V boards](#wiring-on-the-33-v-boards) |
| 1k and 2k resistors | Only on the Nano, and only if you wire GPS RX, see the wiring below |
| Push button | Optional. Snoozes and stops alarms, see [Button and buzzer](#button-and-buzzer) |
| Passive buzzer, NPN transistor (S8050 or 2N2222), 1k resistor | Optional, for alarms and the chime. Add a 1N4148 diode for a magnetic buzzer |
| Light sensor (LDR, GL5528 type) and a 10k resistor | Optional, to set the brightness from the room light, see [Light sensor](#light-sensor) |
| USB cable for the board and a 5V USB charger, 1 A or more | Powers the whole clock |

## Wiring

This is the Nano. For the other boards, see [Wiring on the 3.3 V boards](#wiring-on-the-33-v-boards).

<img src="docs/images/wiring.svg" alt="Wiring diagram: Nano D11, D10 and D13 to the LED DIN, CS and CLK. 5V and GND to both the LED matrix and the GPS. GPS TX to D8. D9 to GPS RX through a 1k resistor, with a 2k resistor from GPS RX to GND, marked optional" width="800">

| From | To | Notes |
|---|---|---|
| GPS TX | Nano D8 | GPS data in, software serial at 9600 baud |
| GPS RX | Nano D9, through a 1k/2k divider | Optional. Only needed to send settings to the GPS. The divider drops 5V to 3.3V |
| GPS VCC, GND | Nano 5V, GND | |
| LED DIN | Nano D11 (MOSI) | |
| LED CS | Nano D10 | |
| LED CLK | Nano D13 (SCK) | |
| LED VCC, GND | Nano 5V, GND | |
| Button | Nano D2 and GND | Optional. No resistor, the pin uses its pull-up |
| Buzzer | Nano D3, through a transistor | Optional, see [Button and buzzer](#button-and-buzzer) |
| Light sensor | Nano 5V and A1, with 10k from A1 to GND | Optional, see [Light sensor](#light-sensor) |

Do not wire the GPS to D0 or D1. The USB upload and the serial monitor use those pins. To use other pins, see `PIN_GPS_RX` and `PIN_GPS_TX` under [Settings](#settings).

### Wiring on the 3.3 V boards

The D1 mini and the ESP32 boards use 3.3 V logic. The MAX7219 runs from 5 V and needs at least 3.5 V for a logic high, so put a 74AHCT125 (or 74HCT125) between the board and the matrix. Power the matrix and the 74AHCT125 from 5 V, not from 3.3 V. Use the pins from the [Pins](#pins) table.

| From | To | Notes |
|---|---|---|
| GPS TX | The board's GPS pin | Straight, no divider |
| GPS RX | Nothing | The GPS is receive only on these boards |
| GPS VCC, GND | 5V, GND | |
| LED DIN, CLK, CS | The board's DIN, CLK and CS pins, each through one buffer of the 74AHCT125 | |
| 74AHCT125 VCC, GND | 5V, GND | Tie the OE pin of each buffer you use to GND |
| LED VCC, GND | 5V, GND | |

5V is the board's 5 V pin, the power from the USB cable. Join all the GNDs.

### Button and buzzer

Both are optional. Without them the clock works as before. The pins are in the [Pins](#pins) table.

- Button: a push button from the button pin to GND. The pin uses its own pull-up, so it needs no resistor.
- Buzzer: a passive buzzer (not an active one, which has its own fixed tone) from 5 V to the collector of an NPN transistor, S8050 or 2N2222. Emitter to GND. A 1k resistor from the buzzer pin to the base. For a magnetic buzzer, the kind with a coil inside, put a 1N4148 diode across the buzzer with its stripe to 5 V. The transistor carries the buzzer current, so the buzzer is as loud on the 3.3 V boards.

On the Nano the buzzer must be on D3. The tone comes from the Nano's Timer2 hardware on that pin, so nothing extra runs next to the GPS serial.

On the D1 mini (D3), the ESP32-C3 and the ESP32-C6 (GPIO9, the BOOT button) the button pin is also a boot pin. Do not hold the button while the power comes on, or the board starts in flash mode instead of the clock. The same goes for GPIO0, and D4 on the D1 mini, when the Hardware screen puts the button there.

### Light sensor

Optional. With a light sensor the brightness follows the room light, from `LED_BRIGHTNESS_LOW` in the dark to `LED_BRIGHTNESS_HIGH` in daylight.

- Wiring: the LDR from the board's supply to the light sensor pin in the [Pins](#pins) table, and a 10k resistor from that pin to GND. The supply is 5V on the Nano and 3.3V on the other boards. More light gives a higher reading.
- Mount the LDR at the back of the case, facing away from the matrix. If it sees the matrix, the clock dims itself and then brightens again.
- Set `BRIGHTNESS_MODE` to `BRIGHTNESS_LDR` in `src/config.h`.
- With the debug on, the status line on the serial monitor ends with the reading, for example `ldr=412`. Note it in a dark room and in daylight, and put those values in `LDR_DARK` and `LDR_BRIGHT`.

The sensor is read every 200 ms and the readings are smoothed. A hand passing over it changes nothing. In the dark the matrix steps down one level at a time over about 10 seconds. A light near the middle between two levels does not make it flicker.

On the ESP32 boards the pin must be an ADC1 pin, because ADC2 does not work while the Wi-Fi is on. The D1 mini has only A0, and the board scales 3.3V on it to the full range.

## Build and upload

| Board | Ways to flash it |
|---|---|
| D1 mini and ESP32 boards | The install page, PlatformIO, or the release files with esptool. Over Wi-Fi from the [web page](#firmware-update) once the clock runs |
| Arduino Nano | PlatformIO, or the release `.hex` file with avrdude |

On the ESP32 boards and the D1 mini you can skip the build: open the [install page](https://zeevy.github.io/gps-led-clock/) in Chrome or Edge on a computer, plug in the board and press Install. It writes the latest release and keeps the saved settings. Then press Next and Connect to Wi-Fi: the page sends your Wi-Fi to the clock over the USB cable.

Each [release](https://github.com/zeevy/gps-led-clock/releases) has the files for every board. Its notes have the avrdude and esptool commands.

To build it yourself, install [PlatformIO](https://platformio.org/install) (the VS Code extension or the command line). PlatformIO installs the libraries listed in `platformio.ini` by itself. Pick the env of your board from the [Boards](#boards) table. The Nano is the default env.

```bash
git clone https://github.com/zeevy/gps-led-clock.git
cd gps-led-clock
pio run -t upload                 # Arduino Nano
pio run -e esp32dev -t upload     # another board, by its env
```

If an ESP32 board does not connect for the upload, hold BOOT, press and let go of RESET, then let go of BOOT. The S2 mini, S3, C3 and C6 often need this.

Then open the serial monitor to see what the clock is doing.

```bash
pio device monitor
```

Every 5 seconds it prints a GPS status line. Once the clock has the time it also prints the time every second.

```text
GPS chars=12127 ok=444 bad=0 sats=0
2026-12-06T17:08:01
```

`ok` should keep going up and `bad` should stay near 0. `sats` is the number of satellites in a position fix, so it is often 0 indoors, and that is fine.

To run the unit tests on your PC, no board needed: `pio test -e native`. [CONTRIBUTING.md](CONTRIBUTING.md) has the web page steps and the other checks.

To try an alarm without waiting for it, type a test time in the serial monitor. Set the line end to newline (in the Arduino IDE: Newline, or Both NL & CR).

| Command | What it does |
|---|---|
| `t 06:29:50` | Sets the local time to 06:29:50, today |
| `d 2026-12-07` | Sets the date |
| `g` | Goes back to the GPS time |

The GPS does not change a test time, but a restart goes back to the GPS time. A test does not save which alarms were stopped or which reminders were cleared, so the real ones still sound on that day. The commands work while `ENABLE_SERIAL_DEBUG` is true.

On the ESP32 boards and the D1 mini, `f` prints the picture on the matrix as 8 rows of `#` and `.`.

## GPS setup

The firmware reads the GPS at 9600 baud. Most NEO-6M boards send at 9600 out of the box. Some boards, and many clones, come set to another speed.

To check, watch the serial monitor. If `chars` goes up but `ok` stays at 0 and `bad` goes up, the GPS sends at another speed.

To change it, wire GPS RX to D9 of a Nano through the divider. The other boards only receive from the GPS. Then send the GPS its "set 9600 and save" command:

- Real u-blox chips: use u-center, or the UBX `CFG-PRT` and `CFG-CFG` messages.
- CASIC clones (they send `$GN` and `$BD` lines and times like `123519.000`): send `$PCAS01,1*1D` at the old speed, then `$PCAS00*01` at 9600 to save.

## Wi-Fi (ESP32 and D1 mini)

The Nano has no Wi-Fi. The [install page](https://zeevy.github.io/gps-led-clock/) sets up the Wi-Fi right after the install, over the USB cable. Without it, the other boards use a setup hotspot:

1. On the first start the clock opens its setup hotspot. The matrix scrolls its name and password, for example `WIFI SETUP gps-clock-setup-1A2B PASSWORD 04817265`, every minute.
2. Join that hotspot from a phone with that password. The setup page opens by itself. If it does not, open `http://192.168.4.1` in the browser.
3. Pick your Wi-Fi, type its password, pick 12 or 24 hour and tap Save.
4. The clock joins your Wi-Fi and closes the hotspot. The matrix scrolls its address and the PIN of its [web page](#web-page) once, for example `WIFI OK 192.168.1.42 PIN 482913`. On the network it is also `gps-clock-1a2b.local`.

If the password was wrong, the hotspot opens again after about 20 seconds. The hotspot password is new after each restart.

After a router restart the clock joins again by itself. Only when it cannot join for 3 minutes does the hotspot open, and then it tries your Wi-Fi every 5 minutes. While a phone is on the hotspot it waits, for up to 30 minutes. While the hotspot is open, the matrix scrolls its name and password every minute.

When a Wi-Fi is already saved, the setup page also asks for the web page PIN. So someone who reads the hotspot password off the matrix cannot move the clock to another network. The matrix scrolls the PIN once after each start, for example `WEB PIN 482913`, so it can be read even when the clock cannot join.

| Hold the button | What it does |
|---|---|
| 5 seconds (double beep) | Scrolls the name, the address and the web page PIN, or the hotspot and its password |
| 10 seconds | Opens the setup hotspot, to change the Wi-Fi or the time format |

### Time from the internet

While the GPS gives the time, the clock uses it and the internet time (NTP) is off. Without GPS time, for example with no GPS module or far from a window, the clock asks NTP every 30 minutes. The NTP time holds for 1 hour after the next try, so one failed try changes nothing. With the GPS plugged in again, it goes back to the GPS. The serial monitor shows where the time comes from, for example `wifi=online time=ntp`.

The Wi-Fi boards use a time zone rule, which also switches daylight saving on and off. Pick the zone on the [web page](#web-page). The first start uses the `TIME_ZONE` rule in `src/config.h`. The comments there have examples, and the [list of rules](https://github.com/nayarsystems/posix_tz_db/blob/master/zones.csv) has every city. India is `IST-5:30`, Sydney is `AEST-10AEDT,M10.1.0,M4.1.0/3`. Greenland's rule changes the clock at 23:00 the day before (`/-1`), which the C library cannot read, so the clock changes at 00:00 there, an hour late.

A clock with no GPS module works too. The GPS pin has its pull-up on, so an empty pin reads as a quiet line.

### Power saving

Turn on power saving on the [web page](#web-page), or set `ENABLE_POWER_SAVING` to true before the first start, to keep the Wi-Fi off. The web page then works only while the Wi-Fi is on. Without GPS time, the Wi-Fi comes on every 30 minutes to get the time, for at most 2 minutes. A 5 or 10 second hold turns it on for 10 minutes. The ESP32 boards also run at 80 MHz. Until a Wi-Fi is saved, the setup hotspot stays on.

### Web page

Open the address the matrix scrolled, for example `http://192.168.1.42` or `http://gps-clock-1a2b.local`, from a phone or PC on the same Wi-Fi. Type the PIN to sign in. A sign in lasts 30 minutes, and up to 4 browsers can be signed in at once. After 5 wrong PINs the clock refuses for 1 minute. Each lock after that is twice as long, up to 1 hour, until the right PIN is typed.

The clock makes the PIN once and keeps it after a restart. It scrolls once after each start, and a 5 second hold scrolls it again. To pick your own PIN, use the System screen. It asks for the old PIN first.

Use the address or the clock's own name, with `.local` or your router's domain such as `.lan`. The clock refuses other names, and requests sent by other web pages, so a page open in another tab cannot use it.

| Screen | What is on it |
|---|---|
| Home | The clock face as it is on the matrix, the time and where it comes from, the GPS, the next alarm and the Wi-Fi signal. A button sets the clock from the phone's time |
| Settings | In 7 groups, one at a time: Time (time zone, 12 or 24 hour), Brightness (day and night brightness, dim by sun, hours or light sensor, the night hours), Sound (the hourly chime), Scroll (how often the info scroll comes, the welcome text), Place (for the sun times), Power (power saving, and the CPU speed on the ESP32 boards) and Home Assistant (the MQTT broker and its login) |
| Wi-Fi | The networks nearby, and joining another one |
| Alarms | Up to 8 alarms: the time, the days, and a switch to turn one off without deleting it |
| Reminders | Up to 8 reminders: once, on weekdays, monthly or yearly, with the time, a countdown and the text |
| Message | A text of up to 32 characters to scroll on the matrix, once or for up to 60 minutes, and a button to stop it |
| Hardware | The pin of each part: the matrix DIN, CLK and CS, the GPS, the button, the buzzer and the light sensor. Each list offers only the pins that are safe for that part on this board. Save restarts the clock with the new pins. Board pins puts them all back. A wrong pin only blanks the matrix or stops that part, and the page keeps working, so you can fix it from here |
| System | Firmware version, board, uptime, why it last started, the core and SDK versions; the chip model, cores, CPU speed, flash, PSRAM and MAC; heap, PSRAM, loop stack and firmware space used; the chip temperature (ESP32-S2, S3, C3 and C6, and classic ESP32 chips that have the sensor) and the light sensor reading; the GPS serial speed and sentence counts; sign out, a new PIN, a restart, and a [firmware update](#firmware-update) |

On the ESP32 boards the clock face updates twice a second. The D1 mini updates it once a second.

The page is built into the firmware, so it works with no internet. It runs on plain HTTP inside your home network, so do not open the clock to the internet from your router.

The values on the Settings, Alarms, Reminders and Hardware screens are saved on the clock. After the first start they take the place of the same values in `src/config.h`, so a later upload with a new `config.h` does not change them. Going back to an older release resets them, and the Wi-Fi must be set up again. The [web API](docs/web-api.md) lists every request the page makes.

### Firmware update

On the System screen, Update takes the `.bin` file of a [release](https://github.com/zeevy/gps-led-clock/releases) for the clock's board: `gps-led-clock-<tag>-<board>.bin`, not the `.factory.bin`. The page checks the file before it sends it, and the clock checks it again as it comes in, so a file for another board is refused. The matrix shows a bar while the clock writes, then it restarts into the new firmware. The saved settings stay. An update waits while an alarm rings: stop the alarm first.

On the ESP32 boards the new firmware starts on trial. It is kept once it has been on your Wi-Fi for 10 seconds. If it crashes, hangs, or does not join the Wi-Fi within 10 minutes, the clock goes back to the old firmware, and the System screen says so. While on trial, power saving keeps the Wi-Fi on, and a restart, new pins or a second update have to wait.

The D1 mini has no trial. If a new firmware does not start, flash it again over USB.

After a web update an ESP32 may run from its second app slot. `pio run -e <env> -t upload` and the install page set it back to the first slot by themselves. A bare esptool write of the app file at 0x10000 does not. Then clear the slot choice first with `esptool --port <port> erase-region 0xe000 0x2000`, which keeps the saved settings. Or flash the factory file of a release, which clears them.

### Home Assistant

The clock talks to Home Assistant over MQTT, and Home Assistant finds it by itself (MQTT discovery). You need an MQTT broker, for example the Mosquitto broker add-on, and the MQTT integration in Home Assistant.

1. Make a user for the clock on the broker. For the Mosquitto add-on, a Home Assistant user works.
2. On the clock's web page, open Settings, Home Assistant. Type the broker's IP address or name, the port (1883) and the clock's user and password, then turn it on. After a change of the broker address, type the password again: the clock does not send the saved one to a new address.
3. In Home Assistant the device `GPS Clock` shows up under the MQTT integration.

What Home Assistant gets:

| Entity | What it does |
|---|---|
| Scroll text | Type up to 32 characters: the clock beeps once and scrolls it once |
| Day brightness, Night brightness | 0 to 15 |
| Dim by | Sun, Hours or Light sensor |
| Hourly chime | On or off |
| Stop alarm | Stops a ringing or snoozed alarm for today |
| Alarm ringing | On while an alarm rings, for your automations |
| Time source | GPS, NTP, Phone or None |
| Satellites | Satellites the GPS sees, updated at most once a minute |

A brightness, dim or chime change from Home Assistant is saved 30 minutes after the first one, so an automation that changes it often does not wear out the flash. A power cut before then loses the change.

If the broker is off, the clock keeps running as normal and tries again after 30 s, then less often, up to every 5 minutes. The Home Assistant group on the web page shows the state and why the last try failed. On the D1 mini, use the broker's IP address: it cannot look up `.local` names. Power saving stays off while Home Assistant is on, because the clock must stay on the Wi-Fi. The MQTT password is saved on the clock and never shown on the page. The [web API](docs/web-api.md#home-assistant-get-apiha-and-post-apiha) lists the topics.

## Settings

The settings are in [`src/config.h`](src/config.h). On the Wi-Fi boards, the time zone, brightness, night hours, chime, info scroll, welcome text, power saving, alarms and reminders are set on the [web page](#web-page), and `config.h` gives only their first values. The pins are in [`src/board.h`](src/board.h), and for the ESP32 boards in [`platformio.ini`](platformio.ini), see [Pins](#pins).

| Setting | Default | What it does |
|---|---|---|
| `TIMEZONE_OFFSET_HOURS`, `TIMEZONE_OFFSET_MINUTES` | 5, 30 | The Nano's time zone. West of UTC, make both values negative, for example -3, -30 |
| `TIME_ZONE` | `IST-5:30` | The time zone rule of the Wi-Fi boards, with daylight saving, see [Time from the internet](#time-from-the-internet) |
| `NTP_SERVER_1`, `NTP_SERVER_2` | `pool.ntp.org`, `time.google.com` | Where the Wi-Fi boards get the time when the GPS gives none |
| `ENABLE_POWER_SAVING` | false | Keeps the Wi-Fi off, see [Power saving](#power-saving) |
| `BRIGHTNESS_MODE` | `BRIGHTNESS_SUN`, `BRIGHTNESS_HOURS` on the Nano | `BRIGHTNESS_SUN`: night brightness from sunset to sunrise. `BRIGHTNESS_HOURS`: from `NIGHT_START_HOUR` to `NIGHT_END_HOUR`. `BRIGHTNESS_LDR`: a [light sensor](#light-sensor) sets it |
| `LED_BRIGHTNESS_HIGH`, `LED_BRIGHTNESS_LOW` | 10, 5 | Day and night brightness, 0 to 15 |
| `NIGHT_START_HOUR`, `NIGHT_END_HOUR` | 21, 7 | Night brightness from 21:00 until 06:59. In `BRIGHTNESS_SUN` mode these hours are used until the GPS has had a position fix |
| `LDR_DARK`, `LDR_BRIGHT` | 100, 700 | Light sensor readings for the lowest and the highest brightness, see [Light sensor](#light-sensor) |
| `DATE_DISPLAY_INTERVAL_MS` | 150000 | How often the info scroll comes: the date, today's reminders, then the moon, sunrise and sunset, the satellites or the countdowns (2 minutes 30 seconds) |
| `ENABLE_SUN_TIMES` | true, false on the Nano | Sunrise and sunset in the info scroll, see [Sunrise and sunset](#sunrise-and-sunset) |
| `WELCOME_MESSAGE` | `Arduino 32x8 GPS Clock` | Text that scrolls at start up |
| `ALARM_LIST` | none | Up to 4 alarms, 8 on the Wi-Fi boards, see [Alarms and the button](#alarms-and-the-button) |
| `ALARM_SNOOZE_MS`, `ALARM_AUTO_STOP_MS` | 9 minutes, 2 minutes | How long a snooze lasts, and when a ringing alarm stops by itself |
| `REMINDER_LIST` | none | Up to 8 reminders, see [Reminders and countdowns](#reminders-and-countdowns) |
| `ALARM_MISSED_MINUTES` | 15 | After a power cut, an alarm or reminder up to this many minutes late still sounds |
| `ENABLE_HOURLY_CHIME` | false | A ding dong at the start of each hour, quiet in the night hours |
| `CLOCK_HOLDOVER_MS` | 1 hour | How long the clock keeps its own time when the GPS time stops |
| `PIN_GPS_RX`, `PIN_GPS_TX`, `PIN_MATRIX_CS` | 8, 9, 10 on the Nano | Pins, in `src/board.h`. Set them at build time without editing the code, for example `PLATFORMIO_BUILD_FLAGS="-D PIN_GPS_RX=4 -D PIN_GPS_TX=2" pio run -t upload` |
| `PIN_BUTTON`, `PIN_BUZZER`, `PIN_LDR` | 2, 3, A1 on the Nano | Button, buzzer and light sensor pins, in `src/board.h`. For the ESP32 boards they are in `platformio.ini`. On the Wi-Fi boards these are the board's own pins, and the Hardware screen can move them without a new build, but for the light sensor on the D1 mini |
| `ENABLE_SERIAL_DEBUG` | true | Status lines on the serial monitor at 115200 baud. On the Nano it takes about 2.7 KB of flash |

### Alarms and the button

On the Wi-Fi boards, set the alarms on the Alarms screen of the [web page](#web-page). There `ALARM_LIST` gives only the first list.

On the Nano, set the alarms in `src/config.h`. Remove the `//` in front of `ALARM_LIST`, change the times and upload:

```cpp
#define ALARM_LIST  { 6, 30, MONDAY_TO_FRIDAY }, { 8, 0, WEEKEND }
```

Each alarm is `{ hour, minute, days }` in your local time, 24 hour. The days are `EVERY_DAY`, `MONDAY_TO_FRIDAY`, `WEEKEND`, or days joined with `|`, for example `MONDAY | THURSDAY`.

| Button | What it does |
|---|---|
| Short press, under 1 second | Alarm ringing: snooze for 9 minutes. Alarm snoozed: scroll when it rings again, for example `SNOOZE 06:39`. Message showing: stop it. Reminders showing: clear them for today. Nothing going on: scroll the date and the info now |
| Hold 2 seconds or longer | Stop the alarm for today, ringing or snoozed. A short beep at 2 seconds tells you to let go. On the Wi-Fi boards, let go before 5 seconds: the 5 and 10 second holds are for the [Wi-Fi](#wi-fi-esp32-and-d1-mini) |

A press counts when you let go. While you hold the button, the alarm sound pauses.

An alarm that was stopped is saved as done for the day, so a power cut does not ring it again. If the power was off at the alarm time, the alarm rings at start up when it is up to 15 minutes late.

### Reminders and countdowns

On the Wi-Fi boards, set the reminders on the Reminders screen of the [web page](#web-page). There `REMINDER_LIST` gives only the first list.

On the Nano, set the reminders in `src/config.h`, the same way as the alarms. A long list can go over several lines, with a `\` at the end of each line but the last:

```cpp
#define REMINDER_LIST \
  { YEARLY, 0, 25, 12, 9, 0, 10, "CHRISTMAS" }, \
  { MONTHLY, 0, 1, 0, 10, 0, 0, "PAY THE RENT" }, \
  { ONCE, 2027, 15, 3, 16, 30, 0, "DENTIST AT 5" }, \
  { MONDAY | THURSDAY, 0, 0, 0, 18, 0, 0, "GYM" }
```

Each reminder is `{ repeat, year, day, month, hour, minute, countdown days, "TEXT" }` in your local time, 24 hour. Write 0 for the parts the repeat does not use. The text is at most 32 characters: letters, digits and plain punctuation.

| Repeat | Falls on | Uses |
|---|---|---|
| `ONCE` | The date, in that year | year, day, month |
| `YEARLY` | The date every year. 29 February falls on 28 February in other years | day, month |
| `MONTHLY` | The day every month. 29 to 31 fall on the last day of a shorter month | day |
| `EVERY_DAY`, `MONDAY_TO_FRIDAY`, `MONDAY \| THURSDAY` | Those weekdays, like the alarms | |

At its time the reminder beeps and scrolls. After that it scrolls with the date until a short press clears it, or the day ends. A cleared reminder is saved, so a power cut does not bring it back that day.

With countdown days, `12 DAYS TO CHRISTMAS` scrolls in the days before, taking its turn with the moon, the sun times and the satellites. On the day, from its time, it scrolls as `TODAY: CHRISTMAS`.

### Sunrise and sunset

The clock works out today's sunrise and sunset from the GPS position, with the formulas of the [NOAA solar calculator](https://gml.noaa.gov/grad/solcalc/). They are within a minute of it, and within 2 minutes near the polar circles in the weeks the sun starts or stops setting. In 24 hour mode they scroll as `SUNRISE 06:31 SUNSET 17:52`, in 12 hour mode as `SUNRISE 06:31 SUNSET 05:52`, with the leading 0 like the clock. Far north in summer it scrolls `SUN UP ALL DAY`, and in winter `SUN DOWN ALL DAY`.

The GPS needs a position fix once, near a window. The clock saves the position, and saves it again only after a move of more than 1 km. After that the sun times also work indoors with no fix. Until the first fix, the sun times do not scroll and the clock dims by `NIGHT_START_HOUR` and `NIGHT_END_HOUR`.

On the Nano they are off by default. The sun maths takes about 4.3 KB of the Nano's 30 KB of flash. It still fits with the debug on and the most alarms and reminders. To use them on the Nano, set `ENABLE_SUN_TIMES` to true and `BRIGHTNESS_MODE` to `BRIGHTNESS_SUN`.

### Switch between 12 and 24 hour

On the Wi-Fi boards, pick it on the Settings screen of the [web page](#web-page), or on the setup page. On the Nano:

1. Power the clock on. Cut the power while the start up sparkle or the welcome message is still on screen, in about the first 7 seconds.
2. Do this 5 times in a row. The reset button on the Nano works too.
3. On the 6th start, let it run. It switches and scrolls `24H FORMAT` or `12H FORMAT`.

The format is saved, so it stays after a power cut. It starts in 12 hour mode.

## Case

The [case](case/README.md) folder has a two colour 3D printed case for a Bambu Lab printer with the AMS: the Bambu Studio project, the OpenSCAD source, STL files, print settings and assembly steps. It comes upright or tilted back 12 degrees. The Nano, the GPS and the antenna mount on the back panel, and the USB cable plugs straight into the Nano.

| Front | Back |
|:---:|:---:|
| <img src="case/images/v2_front.png" alt="Case v2 from the front, a thin black band round the grey LED window" width="400"> | <img src="case/images/v2_back.png" alt="Case v2 from the back, with vents, the cut for the USB cable and the antenna window" width="400"> |

The photo below is the first case (v1), open. The current case (v2) fixes its problems, see [what changed from v1](case/README.md#what-changed-from-v1).

<img src="https://github.com/user-attachments/assets/2859d131-e09c-44f3-abb6-3fb95c12ad07" alt="The first case opened: the LED module and the Nano inside the case, and the GPS board and its antenna on the back panel" width="700">

## See it running

https://github.com/user-attachments/assets/0466696c-467c-4d51-b680-a392c1aeb819

## Troubleshooting

| What you see | What to check |
|---|---|
| `NO GPS DATA - CHECK WIRING` | GPS TX goes to the board's GPS pin ([Pins](#pins), D8 on the Nano), the GPS has 5V and GND, and it sends at 9600 baud ([GPS setup](#gps-setup)) |
| `WAITING FOR GPS TIME` for a long time | The GPS sees satellites but has no time yet. Put the antenna near a window. After the first time, the GPS backup cell keeps the time over short power cuts |
| `0 SATS SEEN` | The antenna is not connected, or the clock is far from any window |
| Upload fails | On the Nano, nothing must be wired to D0 or D1. On an ESP32 board, hold BOOT while you press RESET ([Build and upload](#build-and-upload)) |
| Wrong hour | Set your time zone: `TIMEZONE_OFFSET_HOURS` in `src/config.h` on the Nano, the Settings screen of the [web page](#web-page) on the Wi-Fi boards |
| The setup hotspot opens again and again | The clock cannot join the saved Wi-Fi. Check that the router is on and the password has not changed. Hold the button for 10 seconds to set it again |
| No setup page on the phone | Open `http://192.168.4.1` while the phone is on the clock's hotspot. Turn off mobile data if the phone keeps leaving the hotspot |
| Reminder on the wrong date | The order is `{ repeat, year, day, month, ... }`: the day comes before the month |
| No alarm sound | Use a passive buzzer, wired through the transistor ([Button and buzzer](#button-and-buzzer)). On the Nano the buzzer must be on D3 |
| No sunrise and sunset | The GPS has not had a position fix yet. Put the antenna near a window for a few minutes. On the Nano they are off by default ([Sunrise and sunset](#sunrise-and-sunset)) |
| Nano build fails with `region text overflowed` | Too much is turned on for the Nano's flash. Set `ENABLE_SERIAL_DEBUG` to false first, then turn off the sun times, then the light sensor |
| The matrix goes dim and bright again with the light sensor | The LDR sees the matrix. Mount it at the back, facing away ([Light sensor](#light-sensor)) |
| The System screen says it last started from `watchdog` | The clock got stuck and restarted itself. If it happens again, keep the serial log and open an issue |

## Add a board

A board with a chip the firmware already knows needs no code change. These chips are the ATmega328P, the ESP8266, and the ESP32, S2, S3, C3 and C6.

1. Add an env to `platformio.ini`. Copy the env of a board with the same chip, change `board`, and set the pins with `-D PIN_...` flags. An ESP32 env must set `PIN_GPS_RX`, `PIN_BUTTON`, `PIN_BUZZER` and `PIN_LDR`, or the build stops. DIN and CLK are the board's SPI MOSI and SCK pins. CS is its SS pin, unless you set `PIN_MATRIX_CS`.
2. Add the env to `boards.json`: `name` for the web page and `install` for the install page. `tools/boards.py` says what each field means. CI fails when `boards.json` and `platformio.ini` list different envs.
3. Run `python3 tools/web_mock.py` and commit what it writes.
4. Add the board to the [Boards](#boards) and [Pins](#pins) tables, and to the release notes in `.github/workflows/release.yml`. A board that is not an ESP32 also needs its files in the "Collect firmware files" step of `.github/workflows/build.yml`.

Another ESP32 chip type also needs its line in the chip list of `src/board.h`, and its pin lists in `lib/WifiLogic/PinRules.h` and `PinRules.cpp`. Until then the build stops with `PinRules.h has no pin list for this chip yet`.

A new core, for example RP2040 or STM32, needs one `#elif` block in `src/board.h`, then an env as above. The block defines `HAS_WIFI`, `STORAGE_SIZE`, the pins, and every call in the list at the top of `board.h`: the GPS port (`gpsSerial()`, `gpsBegin()`), `spiBegin()`, the storage, the random seed, the buzzer, the light sensor and the button. It also defines `loopWatchdogBegin()` and `loopAlive()`, which that list leaves out. A core with no Wi-Fi sets `HAS_WIFI` to 0, and its env gets `lib_ignore = WifiLogic` like the Nano. A core with Wi-Fi is more work, because the network files and `tools/patch_webserver.py` have ESP8266 and ESP32 code only. See [docs/architecture.md](docs/architecture.md).

## Contributing

Ideas, bug reports and pull requests are welcome. See [CONTRIBUTING.md](CONTRIBUTING.md), and [docs/architecture.md](docs/architecture.md) for how the code fits together.

## License

MIT, see [LICENSE](LICENSE).
