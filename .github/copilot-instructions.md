# GPS LED clock: notes for coding assistants

A clock that reads the time from a GPS module and shows it on a 32x8 LED matrix made of 4 MAX7219 modules. The main board is an Arduino Nano (ATmega328P). The same firmware also builds for the Wemos D1 mini and 5 ESP32 boards. The README explains what the clock shows and how to wire it.

## Build and test

```bash
pip install platformio
pio run                       # build for the Nano (default env)
pio run -t upload             # build and flash a Nano on USB
pio test -e native            # unit tests for lib/ClockLogic and lib/WifiLogic, on the PC
pio run -e esp32dev           # another board, see the envs in platformio.ini
pio device monitor            # serial monitor, 115200 baud
```

The first build downloads the toolchains and libraries, so it needs internet and can take a few minutes. CI (`.github/workflows/build.yml`) builds every env and runs the unit tests on each push and pull request to `master`. A `v*` tag builds a release with the Nano `.hex` file (`release.yml`).

## Files

- `src/config.h`: user settings (time zone, brightness, night hours, messages, debug). Only settings go here.
- `src/board.h`: pins and board specific calls, one block per core (AVR, ESP8266, ESP32): also the chip name, the MAC, the serial port setup and the button. Pins can be changed with `-D PIN_...` build flags. `src/board_info.cpp` reads the chip facts for the System screen.
- `src/main.cpp`: `setup()`, `loop()`, `waitMs()` and `serviceEvents()`. Each job has its own file next to it: `Storage` (EEPROM and saved settings), `Gps`, `ClockTime` (the own clock, time format, serial commands), `Position` (sun times), `Display` (matrix, brightness, scroll), `Scrolls` (what scrolls), `Alerts` (alarms, reminders, button, buzzer) and `ClockApi.cpp`. `ClockApi.h` declares what the Wi-Fi files call; each function sits in the file that owns its state, and `ClockApi.cpp` has the ones that use several files. The Wi-Fi files get the settings as a `const` pointer: they change them only with the `clock*` calls and `netSetLogin()`, and `clockSaveLater()` saves. `ClockSetup.h` holds the setup switches and the alarm and reminder tables. Each file keeps its own state `static`.
- `lib/ClockLogic`: logic that needs no hardware, for every board: date and time maths, date text, moon phase and picture, night hours, the power cycle counter, alarms, reminders, the button and the sounds. It must not include `Arduino.h`, so it runs as unit tests on the PC (one folder per file, see `test/README.md`).
- `lib/WifiLogic`: logic that needs no hardware, for the Wi-Fi boards only: settings, web replies and forms, Wi-Fi rules, time zones, Home Assistant, Improv, the firmware file check. The Nano envs have `lib_ignore = WifiLogic`, so its headers are included only inside `#if HAS_WIFI`. It must not include `Arduino.h` either.
- `lib/Max72xxPanel`: a changed copy of the Max72xxPanel library for the LED matrix. Call `ledMatrix.begin()` after `spiBegin()`.
- `case/`: the 3D printed case (OpenSCAD source, STL files, Bambu Studio project).
- `docs/images/`: README pictures.

## How the code works

- `loop()` reads the GPS all the time. With GPS time it redraws the clock every 500 ms and scrolls the date, moon phase and satellite count every `DATE_DISPLAY_INTERVAL_MS`. Without GPS time it scrolls "WAITING FOR GPS TIME". Without any GPS data it scrolls `NO_GPS_DATA_MESSAGE`.
- No position fix is needed, only the GPS time. The clock is used indoors.
- Times are counted in seconds from 2000-01-01 (`secondsSince2000()` and `dateTimeFromSeconds()` in ClockLogic). No RTC library is used.
- The 12/24 hour format and a start counter are kept in EEPROM. Cutting the power 5 times during the start up animation switches the format.

## Rules

- The Nano has 2 KB of RAM and 30 KB of flash for the program. Check the RAM and Flash lines after `pio run`.
- Keep text in flash: `F("...")` for printing, `PSTR` with `snprintf_P` for formatting. The D1 mini needs this too, and there a plain string call on a flash text crashes the board: use the `_P` calls or `FlashTables.h`. In `lib/WifiLogic` a fixed text is a `FlashText` from `F("...")` (`FlashText.h`), so the compiler refuses such a call. The AVR `snprintf` cannot print `float` and has no `*` width. Do not use `%S` either: it means something else on the ESP32.
- On the Nano the GPS uses NeoSWSerial, which keeps only 63 bytes, about 65 ms of data at 9600 baud. Never call `delay()`. Use `waitMs(ms)`, which keeps reading the GPS.
- Do not use pins D0 and D1 on the Nano. The USB upload and the serial monitor use them.
- Test display and GPS changes on a real board with the LED matrix and a GPS, and say what you tested in the pull request.
