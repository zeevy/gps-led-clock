# How the code fits together

This page is for a new contributor: where the code lives, which part may include which, and what runs when. The [README](../README.md) says what the clock does, and [web-api.md](web-api.md) lists the web routes.

## Folders

| Folder | What is in it | Built for |
|---|---|---|
| `src/` | The firmware: `main.cpp` and one file per job | Every board |
| `lib/ClockLogic/` | Logic that needs no hardware: dates, text, the moon, the sun, the light sensor steps, alarms, reminders, the button, the sounds, the rule table, and the matrix picture with its font | Every board, and the PC tests |
| `lib/WifiLogic/` | Logic that needs no hardware, for the Wi-Fi boards: settings, web replies and forms, the PIN and sessions, Wi-Fi rules, time zones, Home Assistant, Improv, the firmware file check and the pin rules | The Wi-Fi boards, and the PC tests |
| `include/core/` | `web_limits.h`: the POST body and read time limits. `web_read.h`: reads with limits for the D1 mini web server | The Wi-Fi boards, and `test_web_form` |
| `web/` | The web page, a Preact app, built into `src/web_page.h` | The Wi-Fi boards |
| `test/` | Unit tests of the two libraries | The PC |
| `tools/` | Build, CI and release scripts, see [Tools](#tools) | |
| `site/` | The install page, filled in by `tools/install_site.py` | |
| `boards.json` | The board list: the envs CI builds, the board names for the web page, the facts for the install page | |

## Files in src

| File | Job | Boards |
|---|---|---|
| `main.cpp` | `setup()`, `loop()`, `waitMs()` and `serviceEvents()` | All |
| `config.h` | The user settings. Only settings go here | All |
| `board.h`, `board_pins.h` | The pins and the board specific calls, one block per core. `board_pins.h` has the pins the Hardware screen can move | All (`board_pins.h`: Wi-Fi boards) |
| `ClockSetup.h` | The switches made from `config.h` (`USE_SUN`, `USE_LDR`) and the alarm and reminder tables | All |
| `Gps` | Reads the GPS: the time, the position and the satellites | All |
| `ClockTime` | The clock's own time, where it comes from, the time format and the serial commands | All |
| `Position` | The saved position and today's sunrise and sunset | All, when the sun times are on |
| `Display` | The matrix: the time, the brightness, the light sensor and the scroll, drawn into a `Frame` | All |
| `Max7219` | Sends the frame to the MAX7219 modules: the settings, the brightness and the rows that changed | All |
| `Scrolls` | What scrolls: the date and the info turns, the reminders, the snooze time, the Wi-Fi texts and the message | All |
| `Alerts` | The alarms, the reminders, the chime, the button and the buzzer | All |
| `Storage` | What is kept over a restart: a few EEPROM places on the Nano, one settings struct on the Wi-Fi boards | All |
| `ClockApi` | What the other files call: the debug line, the wait, and on the Wi-Fi boards the state and the changes | All |
| `WifiNet` | Joining the Wi-Fi, the setup hotspot and its page, the name on the network and NTP. It owns the web server | Wi-Fi |
| `WebUi` | The web page and the `/api` routes, the PIN, the live view and the firmware upload | Wi-Fi |
| `HaClient` | Home Assistant over MQTT | Wi-Fi |
| `ImprovSerial` | The Wi-Fi setup over USB from the install page (Improv) | Wi-Fi |
| `Firmware` | A new firmware from the web page, and its trial on the ESP32 | Wi-Fi |
| `board_info.cpp` | The chip facts of the System screen | Wi-Fi |
| `web_page.h` | The built web page, gzipped. Written by `tools/web_page.py`, never by hand | Wi-Fi |

Each file keeps its own state inside the file (`static`, or an unnamed namespace) and shares it only through its header.

## Include rules

| Code | May include | Must not include |
|---|---|---|
| `lib/ClockLogic` | Its own headers and the C library | `Arduino.h`, `lib/WifiLogic`, `src/` |
| `lib/WifiLogic` | Its own headers, `lib/ClockLogic` headers and the C library | `Arduino.h`, `src/` |
| `src/` | `Arduino.h`, `board.h`, `config.h`, other `src/` headers in quotes, library headers in `< >` | A `lib/WifiLogic` header outside `#if HAS_WIFI` |

- The Nano envs have `lib_ignore = WifiLogic` in `platformio.ini`. So a `lib/WifiLogic` header that is included outside `#if HAS_WIFI` fails the Nano build.
- `FlashTables.h` and `FlashText.h` take the flash helpers (`pgmspace.h`, `WString.h`) only in a board build. So the same library files build on the PC for the tests.
- Board differences go in `board.h`. Only the network files (`WifiNet`, `WebUi`, `HaClient`, `ImprovSerial`, `Firmware`) and `board_info.cpp` have their own ESP8266 and ESP32 code. `config.h` picks a few Nano defaults with `ARDUINO_ARCH_AVR`.
- The patched web server finds `core/web_limits.h` through `-I include` in `[wifi_base]`. `WEB_REQUIRE_BODY_CAP` makes the build fail when it does not.
- The web page has its own folder rules, see [web/README.md](../web/README.md).

## Start and main loop

```text
setup()                       main.cpp, once
  fwBegin()                   Wi-Fi boards: the trial timer of a new firmware
  loopWatchdogBegin()         ESP32: the 30 s loop watchdog
  storageBegin()
  loadSettings(), pinsStart() Wi-Fi boards: the settings and the pins from the Hardware screen
  gpsBegin(), buttonBegin(), buzzerBegin(), ldrBegin()
  displayBegin(), wifiBegin()
  showSparkle(), scrollWelcome()

loop()                        main.cpp, again and again
  readGps()                   Gps
  serviceEvents()             see below
  a Wi-Fi text, the message, a reminder or a button scroll
                              Scrolls
  drawClock() every 500 ms    Display
  the info scroll, when due   Scrolls

serviceEvents()               main.cpp, from loop() and from waitMs()
  syncClockFromGps()          ClockTime
  wifiUpdate()                ClockApi, Wi-Fi boards only:
                                netUpdate()            WifiNet, also runs the web server
                                webLoop()              WebUi
                                improvUpdate()         ImprovSerial
                                haUpdate()             HaClient
                                fwUpdate()             Firmware
                                syncClockFromNtp()     ClockTime
                                saveSettingsWhenDue()  Storage
  updateClock()               ClockTime
  updatePosition()            Position, when USE_SUN
  readLightSensor()           Display, when USE_LDR
  readSerial()                ClockTime: the test commands, and Improv on the Wi-Fi boards
  updateAlerts()              Alerts: the button, alarms, reminders, chime and buzzer

a scroll or a digit slide     Display
  draws a frame, then waitMs(frame time)
    waitMs()                  main.cpp: readGps(), serviceEvents(), loopAlive(), delay(1),
                              until the time is up or the scroll is stopped
```

`loop()` picks what the matrix shows:

- With the time: a reminder that is due scrolls, a button press scrolls the info or the snooze time, the clock is drawn every 500 ms, and the info scroll comes every 2 minutes 30 seconds by default.
- With no time: `WAITING FOR GPS TIME` while the GPS sends data, the hotspot name and password while the setup hotspot is open, or else `NO GPS DATA - CHECK WIRING`.
- On the Wi-Fi boards it also scrolls the Wi-Fi texts and the message from the web page. During a firmware upload it shows only the progress bar.

## The waitMs rule

A scroll takes seconds, but the GPS sends about one character every millisecond. The Nano's software serial keeps only 63 of them, about 65 ms. So no code waits with `delay()`.

- Wait with `waitMs(ms)`. It runs `readGps()` and `serviceEvents()` about every millisecond. It also feeds the ESP32 loop watchdog with `loopAlive()`, and calls `delay(1)` so the ESP32 idle task runs.
- `waitMs()` returns early when the scroll is stopped, for example for an alarm or a new message.
- The only other `delay()` is a `delay(1)` in the ESP32 firmware upload in `src/WebUi.cpp`, also for the idle task.
- Code that runs from `serviceEvents()` never scrolls and never calls `waitMs()`, because it would then run inside itself. It leaves the work for `loop()`, which picks up a button press with `takePendingAction()`, a reminder with `takeReminderBeep()`, and a message from the web page with `showMessage()`.
- Network code does not wait for the network either. A Wi-Fi join, a scan and NTP run in the background (`WifiNet.h`), and so does the Home Assistant name lookup (`HaClient.h`). The web page goes out a piece at a time from `webLoop()`.

## The Wi-Fi side

`ClockApi.h` is the line between the clock files and the Wi-Fi files.

- `wifiBegin()` starts the Wi-Fi files, and `wifiUpdate()` runs them from `serviceEvents()`. On the Nano both are empty.
- `WifiNet` owns the one web server on port 80. While the hotspot is open it serves the setup page. On the home network `WebUi` serves the page and the `/api` routes.
- The settings belong to `Storage`. The Wi-Fi files get them as a `const` pointer. They change them only with the `clock*` calls in `ClockApi.h` and `netSetLogin()`, and `clockSaveLater()` saves them a few seconds after the last change.
- The JSON replies and the form readers are in `lib/WifiLogic` (`WebJson`, `WebForm`), so they are tested on the PC. `tools/web_mock.py` uses the same writers to make the page's test replies.

## The web page

`npm --prefix web run build` makes one `web/dist/index.html`. `python3 tools/web_page.py` gzips it into `src/web_page.h`, at most 64 KB. `WebUi.cpp` sends it from flash with its ETag. In the page, `web/src/data/` makes every call to the clock, `web/src/screens/` has one file per screen, and `web/src/ui/` has the parts the screens use. [web/README.md](../web/README.md) has the details.

## Tools

| Script | When it runs | What it does |
|---|---|---|
| `patch_webserver.py` | Before each Wi-Fi board build | Patches the web server library with the limits in `include/core` |
| `build_info.py` | Before each Wi-Fi board build | Sets `FIRMWARE_NAME` and `FIRMWARE_BOARD` for every file, and `FIRMWARE_VERSION` for `src/Firmware.cpp` only |
| `web_page.py` | By hand after a page change. CI runs it with `--check` | Puts the built page into `src/web_page.h` |
| `web_mock.py` | By hand after a change to the JSON, the limits or `boards.json`. CI runs it with `--check` | Builds `web_mock.cpp` on the PC against `lib/WifiLogic`, and writes `web/mock/`, `limits.json` and `board-names.json` |
| `boards.py` | In CI and from the other scripts | Reads `boards.json`, checks it lists the same envs as `platformio.ini`, and gives the CI build list and the firmware name |
| `install_site.py` | After a release (`pages.yml`). CI runs it with `--selftest` | Builds the install page from the release files |

## Tests

- `test/`: one folder per library file, on the PC with `pio test -e native`. [test/README.md](../test/README.md) lists them.
- `web/tests/`: browser tests of the page against `web/mock/`, at phone and laptop size, with `npm --prefix web test`.
- Code in `src/` has no PC tests. So logic that needs no hardware goes into the two libraries.
