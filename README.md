# GPS clock with a 32x8 LED matrix

An Arduino Nano clock that takes the time from a GPS module and shows it on a 32x8 MAX7219 LED matrix. It works indoors, needs no internet, and you never have to set it.

[![Build](https://github.com/zeevy/gps-led-clock/actions/workflows/build.yml/badge.svg)](https://github.com/zeevy/gps-led-clock/actions/workflows/build.yml) [![Release](https://img.shields.io/github/v/release/zeevy/gps-led-clock)](https://github.com/zeevy/gps-led-clock/releases) [![License: MIT](https://img.shields.io/github/license/zeevy/gps-led-clock)](LICENSE)

<img src="https://github.com/user-attachments/assets/65b796b9-a7a7-471e-b6f8-0650e257d205" alt="The finished clock in a black 3D printed case, showing 10:29 in red LEDs" width="800">

## What it shows

### Time

Most of the day. Digits slide when they change, the colon blinks, and in 12 hour mode the bottom right dot means PM.

<img src="docs/images/screen-clock.svg" alt="LED display showing 05:19 with the colon and the PM dot" width="408">

### Date, moon and satellites

Every 2 minutes 30 seconds the date scrolls by, then today's reminders. Then one of these, in turn: the moon phase with an 8x8 picture of the moon, the number of satellites the GPS can see, or the [countdowns](#reminders-and-countdowns). The moon scroll pauses for 2 seconds with only the percent and the moon on screen.

<img src="docs/images/scroll-date.svg" alt="Date scroll: SUN 6th DEC 2026" width="784">

<img src="docs/images/scroll-moon.svg" alt="Moon scroll: WAXING GIBBOUS 85% followed by a picture of the moon" width="800">

<img src="docs/images/screen-moon-pause.svg" alt="Moon pause: 85% and the moon picture fill the display" width="408">

<img src="docs/images/scroll-sats.svg" alt="Satellite scroll: 12 SATS SEEN" width="592">

### Alarm

While an alarm rings, the whole time blinks at day brightness and the buzzer beeps. A short press of the button snoozes it for 9 minutes, and a 2 second hold stops it for the day. It stops by itself after 2 minutes. See [Alarms and the button](#alarms-and-the-button).

### Reminder

At its time a reminder beeps and scrolls, for example `PAY THE RENT`. After that it scrolls with the date until a short press of the button clears it, or the day ends. See [Reminders and countdowns](#reminders-and-countdowns).

### Waiting for GPS time

When the GPS stops sending the time, the clock keeps counting on its own for 1 hour, and the colon keeps blinking. While the GPS has no time after that, for example after a long power cut, the clock scrolls how many satellites it sees.

<img src="docs/images/scroll-waiting.svg" alt="Scroll: WAITING FOR GPS TIME  11 SATS SEEN" width="800">

### No GPS data

When the GPS sends nothing, the clock scrolls `NO GPS DATA - CHECK WIRING` again and again.

<img src="docs/images/scroll-nodata.svg" alt="Scroll: NO GPS DATA - CHECK WIRING" width="800">

### Moon pictures

These are all the moon pictures the clock can draw. The phase is worked out from the date, so no sensor or internet is needed. It is right to within about a day.

<img src="docs/images/moon-phases.svg" alt="The 8 moon pictures: new moon, waxing crescent, first quarter, waxing gibbous, full moon, waning gibbous, last quarter and waning crescent" width="800">

## Features

- Time from GPS, shifted to your time zone (IST by default).
- Works indoors. The clock needs only the GPS time, not a position fix.
- Keeps the time on its own for 1 hour when the GPS time stops.
- Up to 4 alarms with weekdays, snooze and auto stop, with a buzzer and one button.
- Up to 8 reminders: once, every day, on chosen weekdays, monthly or yearly, with a countdown like `12 DAYS TO CHRISTMAS`.
- An hourly chime, off by default and quiet at night.
- 12 or 24 hour format, switched by power cycling at start up.
- Dims at night, from 21:00 to 06:59.
- Date, moon phase and satellite count every 2 minutes 30 seconds.
- Clear screens when something is wrong: waiting for GPS time, or no GPS data at all.
- The GPS uses its own pins, so you can upload new firmware with everything connected.
- Builds for the Arduino Nano, the Wemos D1 mini and 5 ESP32 boards, see [Other boards](#other-boards).
- A 3D printed case in the [case](case/README.md) folder.

## Parts

| Part | Notes |
|---|---|
| Arduino Nano (ATmega328P) | A headerless one fits the case best. Other boards work too, see [Other boards](#other-boards) |
| GPS module, NEO-6M type (GY-GPS6MV2) | With its patch antenna. Must send at 9600 baud, see [GPS setup](#gps-setup) |
| 32x8 LED matrix | 4 MAX7219 modules in one row (FC-16 type) |
| 1k and 2k resistors | Only if you wire GPS RX, see the wiring below |
| Push button | Optional. Snoozes and stops alarms, see [Button and buzzer](#button-and-buzzer) |
| Passive buzzer, NPN transistor (S8050 or 2N2222), 1k resistor | Optional, for alarms and the chime. Add a 1N4148 diode for a magnetic buzzer |
| Mini USB cable and a 5V USB charger, 1 A or more | Powers the whole clock |

## Wiring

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

Do not wire the GPS to D0 or D1. The USB upload and the serial monitor use those pins. To use other pins, see `PIN_GPS_RX` and `PIN_GPS_TX` under [Settings](#settings).

### Other boards

The same firmware builds for these boards. Pick the env with `pio run -e <env> -t upload`.

| Board | Env | GPS TX to | Matrix DIN | Matrix CLK | Matrix CS | Button | Buzzer |
|---|---|---|---|---|---|---|---|
| Arduino Nano | `nanoatmega328` | D8 | D11 | D13 | D10 | D2 | D3 |
| Wemos D1 mini | `d1_mini` | D2 | D7 | D5 | D8 | D3 | D1 |
| ESP32 DevKit V1 | `esp32dev` | GPIO16 | GPIO23 | GPIO18 | GPIO5 | GPIO27 | GPIO25 |
| Lolin S2 mini | `lolin_s2_mini` | GPIO4 | GPIO11 | GPIO7 | GPIO12 | GPIO5 | GPIO9 |
| ESP32-S3 DevKitC-1 | `esp32s3` | GPIO6 | GPIO11 | GPIO12 | GPIO10 | GPIO4 | GPIO5 |
| ESP32-C3 super mini | `esp32c3` | GPIO3 | GPIO6 | GPIO4 | GPIO7 | GPIO9 (BOOT button) | GPIO5 |
| ESP32-C6 DevKitC-1 | `esp32c6` | GPIO2 | GPIO19 | GPIO21 | GPIO18 | GPIO9 (BOOT button) | GPIO20 |

The D1 mini and ESP32 boards use 3.3 V logic, but the MAX7219 needs at least 3.5 V for a logic high at 5 V supply. Put a 74AHCT125 (or 74HCT125) powered from 5 V on DIN, CLK and CS, and power the matrix from 5 V. The GPS TX can go straight to the board. On these boards the GPS is receive only, so GPS RX stays unconnected.

### Button and buzzer

Both are optional. Without them the clock works as before. The pins are in the table above.

- Button: a push button from the button pin to GND. The pin uses its own pull-up, so it needs no resistor.
- Buzzer: a passive buzzer (not an active one, which has its own fixed tone) from 5 V to the collector of an NPN transistor, S8050 or 2N2222. Emitter to GND. A 1k resistor from the buzzer pin to the base. For a magnetic buzzer, the kind with a coil inside, put a 1N4148 diode across the buzzer with its stripe to 5 V. The transistor carries the buzzer current, so the buzzer is as loud on the 3.3 V boards.

On the Nano the buzzer must be on D3. The tone comes from the Nano's Timer2 hardware on that pin, so nothing extra runs next to the GPS serial.

On the D1 mini (D3), the ESP32-C3 and the ESP32-C6 (GPIO9, the BOOT button) the button pin is also a boot pin. Do not hold the button while the power comes on, or the board starts in flash mode instead of the clock.

## Build and upload

Install [PlatformIO](https://platformio.org/install) (the VS Code extension or the command line). PlatformIO installs the libraries listed in `platformio.ini` by itself.

```bash
git clone https://github.com/zeevy/gps-led-clock.git
cd gps-led-clock
pio run -t upload
```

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

To run the unit tests on your PC, no board needed: `pio test -e native`.

To try an alarm without waiting for it, type a test time in the serial monitor. Set the line end to newline (in the Arduino IDE: Newline, or Both NL & CR).

| Command | What it does |
|---|---|
| `t 06:29:50` | Sets the local time to 06:29:50, today |
| `d 2026-12-07` | Sets the date |
| `g` | Goes back to the GPS time |

The GPS does not change a test time, but a restart goes back to the GPS time. A test does not save which alarms were stopped or which reminders were cleared, so the real ones still sound on that day. The commands work while `ENABLE_SERIAL_DEBUG` is true.

## GPS setup

The firmware reads the GPS at 9600 baud. Most NEO-6M boards send at 9600 out of the box. Some boards, and many clones, come set to another speed.

To check, watch the serial monitor. If `chars` goes up but `ok` stays at 0 and `bad` goes up, the GPS sends at another speed.

To change it, wire GPS RX to D9 through the divider, then send the GPS its "set 9600 and save" command:

- Real u-blox chips: use u-center, or the UBX `CFG-PRT` and `CFG-CFG` messages.
- CASIC clones (they send `$GN` and `$BD` lines and times like `123519.000`): send `$PCAS01,1*1D` at the old speed, then `$PCAS00*01` at 9600 to save.

## Settings

The settings are in [`src/config.h`](src/config.h). The pins are in [`src/board.h`](src/board.h).

| Setting | Default | What it does |
|---|---|---|
| `TIMEZONE_OFFSET_HOURS`, `TIMEZONE_OFFSET_MINUTES` | 5, 30 | Your time zone. West of UTC, make both values negative, for example -3, -30 |
| `LED_BRIGHTNESS_HIGH`, `LED_BRIGHTNESS_LOW` | 10, 5 | Day and night brightness, 0 to 15 |
| `NIGHT_START_HOUR`, `NIGHT_END_HOUR` | 21, 7 | Night brightness from 21:00 until 06:59 |
| `DATE_DISPLAY_INTERVAL_MS` | 150000 | How often the info scroll comes: the date, today's reminders, then the moon, the satellites or the countdowns (2 minutes 30 seconds) |
| `WELCOME_MESSAGE` | `Arduino 32x8 GPS Clock` | Text that scrolls at start up |
| `ALARM_LIST` | none | Up to 4 alarms, see [Alarms and the button](#alarms-and-the-button) |
| `ALARM_SNOOZE_MS`, `ALARM_AUTO_STOP_MS` | 9 minutes, 2 minutes | How long a snooze lasts, and when a ringing alarm stops by itself |
| `REMINDER_LIST` | none | Up to 8 reminders, see [Reminders and countdowns](#reminders-and-countdowns) |
| `ALARM_MISSED_MINUTES` | 15 | After a power cut, an alarm or reminder up to this many minutes late still sounds |
| `ENABLE_HOURLY_CHIME` | false | A ding dong at the start of each hour, quiet in the night hours |
| `CLOCK_HOLDOVER_MS` | 1 hour | How long the clock keeps its own time when the GPS time stops |
| `PIN_GPS_RX`, `PIN_GPS_TX`, `PIN_MATRIX_CS` | 8, 9, 10 on the Nano | Pins, in `src/board.h`. Set them at build time without editing the code, for example `PLATFORMIO_BUILD_FLAGS="-D PIN_GPS_RX=4 -D PIN_GPS_TX=2" pio run -t upload` |
| `PIN_BUTTON`, `PIN_BUZZER` | 2, 3 on the Nano | Button and buzzer pins, in `src/board.h`. For the ESP32 boards they are in `platformio.ini` |
| `ENABLE_SERIAL_DEBUG` | true | Status lines on the serial monitor at 115200 baud |

### Alarms and the button

Set the alarms in `src/config.h`. Remove the `//` in front of `ALARM_LIST`, change the times and upload:

```cpp
#define ALARM_LIST  { 6, 30, MONDAY_TO_FRIDAY }, { 8, 0, WEEKEND }
```

Each alarm is `{ hour, minute, days }` in your local time, 24 hour. The days are `EVERY_DAY`, `MONDAY_TO_FRIDAY`, `WEEKEND`, or days joined with `|`, for example `MONDAY | THURSDAY`.

| Button | What it does |
|---|---|
| Short press, under 1 second | Alarm ringing: snooze for 9 minutes. Alarm snoozed: scroll when it rings again, for example `SNOOZE 06:39`. Reminders showing: clear them for today. Nothing going on: scroll the date and the info now |
| Hold 2 seconds or longer | Stop the alarm for today, ringing or snoozed. A short beep at 2 seconds tells you to let go |

A press counts when you let go. While you hold the button, the alarm sound pauses.

An alarm that was stopped is saved as done for the day, so a power cut does not ring it again. If the power was off at the alarm time, the alarm rings at start up when it is up to 15 minutes late.

### Reminders and countdowns

Set the reminders in `src/config.h`, the same way as the alarms. A long list can go over several lines, with a `\` at the end of each line but the last:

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

With countdown days, `12 DAYS TO CHRISTMAS` scrolls in the days before, taking its turn with the moon and the satellites. On the day, from its time, it scrolls as `TODAY: CHRISTMAS`.

### Switch between 12 and 24 hour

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
| `NO GPS DATA - CHECK WIRING` | GPS TX goes to D8 on the Nano, the GPS has 5V and GND, and it sends at 9600 baud ([GPS setup](#gps-setup)) |
| `WAITING FOR GPS TIME` for a long time | The GPS sees satellites but has no time yet. Put the antenna near a window. After the first time, the GPS backup cell keeps the time over short power cuts |
| `0 SATS SEEN` | The antenna is not connected, or the clock is far from any window |
| Upload fails | Nothing must be wired to D0 or D1 |
| Wrong hour | Set your time zone in `src/config.h` |
| Reminder on the wrong date | The order is `{ repeat, year, day, month, ... }`: the day comes before the month |
| No alarm sound | Use a passive buzzer, wired through the transistor ([Button and buzzer](#button-and-buzzer)). On the Nano the buzzer must be on D3 |

## Contributing

Ideas, bug reports and pull requests are welcome. See [CONTRIBUTING.md](CONTRIBUTING.md).

## License

MIT, see [LICENSE](LICENSE).
