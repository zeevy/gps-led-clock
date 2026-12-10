# GPS LED clock: notes for coding assistants

A clock that reads the time from a GPS module and shows it on a 32x8 LED matrix made of 4 MAX7219 modules. The same firmware builds for an Arduino Nano (ATmega328P, no Wi-Fi), a Wemos D1 mini (ESP8266) and 6 ESP32 envs: `esp32dev`, `lolin_s2_mini`, `esp32s3`, `esp32s3_usb`, `esp32c3` and `esp32c6`. The D1 mini and the ESP32 boards also have Wi-Fi, a web page, Home Assistant and the browser install page. The README explains what the clock shows and how to wire each board. `docs/architecture.md` explains how the code fits together.

## Build and test

```bash
pip install platformio
pio run                       # build for the Nano (default env)
pio run -t upload             # build and flash a Nano on USB
pio run -e esp32dev           # another board, see the envs in platformio.ini and boards.json
pio test -e native            # unit tests for lib/ClockLogic and lib/WifiLogic, on the PC
pio device monitor            # serial monitor, 115200 baud

npm --prefix web ci           # the web page's tools, once (Node 24)
npm --prefix web test         # the page's browser tests against web/mock/
npm --prefix web run build && python3 tools/web_page.py   # the page into src/web_page.h
python3 tools/web_mock.py     # web/mock/ and the page's limits, after a firmware JSON change
```

The first build downloads the toolchains and libraries, so it needs internet and can take a few minutes.

CI (`.github/workflows/build.yml`) runs on each push and pull request to `master`:

- Builds every env in `boards.json` with `-Werror` for `src/`. `tools/boards.py ci` fails first when `boards.json` and `platformio.ini` list different envs.
- Fails when a Nano env (`nanoatmega328`, `nano_full`, `nano_ldr`, `nano_sun`) has less than 400 bytes of RAM left.
- Runs `pio test -e native` with `-Werror`, and `python3 tools/install_site.py --selftest`.
- Builds the web page, then runs `python3 tools/web_page.py --check`, `python3 tools/web_mock.py --check` and `npm --prefix web test`.

A `v*` tag builds a release with the files of every board (`release.yml`). The install page is then built from them (`pages.yml`).

## Files

- `src/config.h`: user settings (time zone, brightness, night hours, messages, debug). Only settings go here.
- `src/board.h`: pins and board specific calls, one block per core (AVR, ESP8266, ESP32): also the chip name, the MAC, the serial port setup and the button. Pins can be changed with `-D PIN_...` build flags; the ESP32 envs must set theirs in `platformio.ini`. `src/board_pins.h` has the pins the web page's Hardware screen can move. `src/board_info.cpp` reads the chip facts for the System screen.
- `src/main.cpp`: `setup()`, `loop()`, `waitMs()` and `serviceEvents()`. Each job has its own file next to it: `Storage` (EEPROM and saved settings), `Gps`, `ClockTime` (the own clock, time format, serial commands), `Position` (sun times), `Display` (matrix, brightness, scroll), `Scrolls` (what scrolls), `Alerts` (alarms, reminders, button, buzzer) and `ClockApi.cpp`. `ClockApi.h` declares what the Wi-Fi files call; each function sits in the file that owns its state, and `ClockApi.cpp` has the ones that use several files. The Wi-Fi files get the settings as a `const` pointer: they change them only with the `clock*` calls and `netSetLogin()`, and `clockSaveLater()` saves. `ClockSetup.h` holds the setup switches and the alarm and reminder tables. Each file keeps its own state inside the file.
- The Wi-Fi files in `src/`: `WifiNet` (join, setup hotspot, NTP, the web server), `WebUi` (the page and the `/api` routes), `HaClient` (Home Assistant over MQTT), `ImprovSerial` (Wi-Fi setup from the install page) and `Firmware` (web firmware update and the ESP32 trial). `src/web_page.h` is written by `tools/web_page.py`, never by hand.
- `lib/ClockLogic`: logic that needs no hardware, for every board: date and time maths, date text, moon phase and picture, sun times, night hours, the power cycle counter, alarms, reminders, the button, the sounds, and the matrix picture (`Frame`) with its font. It must not include `Arduino.h` or `lib/WifiLogic`, so it runs as unit tests on the PC (one folder per file, see `test/README.md`).
- `lib/WifiLogic`: logic that needs no hardware, for the Wi-Fi boards only: settings, web replies and forms, the PIN and sessions, Wi-Fi rules, time zones, Home Assistant, Improv, the firmware file check and the pin rules. It may include `lib/ClockLogic` headers, but not `Arduino.h`. The Nano envs have `lib_ignore = WifiLogic`, so its headers are included only inside `#if HAS_WIFI`.
- The matrix: `src/Display.cpp` draws into a `Frame` and `src/Max7219.cpp` sends the rows that changed to the MAX7219 modules. Call `max7219Begin()` after `spiBegin()`.
- `include/core`: `web_limits.h` (POST body and read time limits) and `web_read.h` (reads with limits for the D1 mini). `tools/patch_webserver.py` patches the web server libraries to use them.
- `tools/`: `patch_webserver.py` and `build_info.py` (pre build scripts of the Wi-Fi envs), `web_page.py`, `web_mock.py`, `boards.py` and `install_site.py`.
- `web/`: the web page, a Preact app. `web/src/data/` makes every call to the clock, `web/src/screens/` has one file per screen, `web/src/ui/` the parts. Browser tests in `web/tests/`. See `web/README.md`.
- `boards.json`: one entry per env: the board name for the web page and the install page facts. `site/`: the install page.
- `docs/web-api.md`: every web route. `docs/architecture.md`: the parts, the include rules and the main loop.
- `case/`: the 3D printed case (OpenSCAD source, STL files, Bambu Studio project).
- `docs/images/`: README pictures.

## How the code works

- `loop()` reads the GPS and runs `serviceEvents()`. With the time it redraws the clock every 500 ms and scrolls the date and the info turns every `DATE_DISPLAY_INTERVAL_MS`. While the GPS sends data but has no time it scrolls "WAITING FOR GPS TIME". Without any GPS data it scrolls `NO_GPS_DATA_MESSAGE`.
- `serviceEvents()` runs the own clock, the Wi-Fi files (`wifiUpdate()`), the position, the light sensor, the serial port and the alarms. `loop()` and `waitMs()` both call it.
- The Wi-Fi boards also take the time from NTP or the phone while the GPS has none.
- No position fix is needed, only the GPS time. The clock is used indoors.
- Times are counted in seconds from 2000-01-01 (`secondsSince2000()` and `dateTimeFromSeconds()` in ClockLogic). No RTC library is used.
- The 12/24 hour format is kept at EEPROM address 0 on every board. The Nano also keeps a start counter: cutting the power 5 times during the start up animation switches the format. The Wi-Fi boards set it on the setup page or the web page.

## Rules

- The Nano has 2 KB of RAM and 30 KB of flash for the program. Check the RAM and Flash lines after `pio run`.
- Keep text in flash: `F("...")` for printing, `PSTR` with `snprintf_P` for formatting. The D1 mini needs this too, and there a plain string call on a flash text crashes the board: use the `_P` calls or `FlashTables.h`. In `lib/WifiLogic` a fixed text is a `FlashText` from `F("...")` (`FlashText.h`), so the compiler refuses such a call. The AVR `snprintf` cannot print `float` and has no `*` width. Do not use `%S` either: it means something else on the ESP32.
- On the Nano the GPS uses NeoSWSerial, which keeps only 63 bytes, about 65 ms of data at 9600 baud. Wait with `waitMs(ms)`, never `delay(ms)`: it keeps reading the GPS, runs `serviceEvents()`, feeds the ESP32 loop watchdog and ends early when a scroll is stopped. The only `delay()` calls are the `delay(1)` inside `waitMs()` and in the ESP32 firmware upload in `src/WebUi.cpp`.
- Code that runs from `serviceEvents()` (the button, the alarms, the web handlers, Home Assistant) never scrolls and never calls `waitMs()`. It leaves a flag, and `loop()` does the scroll.
- Network code does not wait for the network: joins, scans, NTP and the broker name lookup run in the background (`WifiNet.h`, `HaClient.h`).
- After a change in `web/`, build it, run `python3 tools/web_page.py` and commit `src/web_page.h`. After a change to the firmware JSON, its limits or `boards.json`, run `python3 tools/web_mock.py` and commit what it writes.
- A new board needs its env in `platformio.ini` and in `boards.json`. The README section "Add a board" has the steps.
- Do not use pins D0 and D1 on the Nano. The USB upload and the serial monitor use them.
- Test display and GPS changes on a real board with the LED matrix and a GPS, and say what you tested in the pull request.
