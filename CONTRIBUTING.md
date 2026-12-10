# Contributing

Thanks for helping with the GPS clock. Bug reports, ideas and pull requests are all welcome.

## Report a bug or ask for a feature

Open an [issue](https://github.com/zeevy/gps-led-clock/issues/new/choose) and pick the bug or feature form. For a bug, add the serial monitor output (115200 baud) and say which board, GPS and LED modules you use.

For a security problem, do not open a public issue. See [SECURITY.md](SECURITY.md).

## Send a pull request

1. For a big change, open an issue first so we can agree on the approach.
2. Fork the repo and make a branch from `master`.
3. Build it and run the unit tests:

   ```bash
   pio run                          # Arduino Nano
   pio test -e native               # unit tests for lib/ClockLogic and lib/WifiLogic, on your PC
   pio run -e d1_mini -e esp32dev   # if you changed code that other boards use
   pio run -e nano_full             # the Nano with every alarm and reminder; also nano_ldr and nano_sun
   ```

   CI fails on any compiler warning in `src/`, `lib/ClockLogic`, `lib/WifiLogic` and `test/`. To check that locally, run `PLATFORMIO_BUILD_SRC_FLAGS=-Werror pio run` and `PLATFORMIO_BUILD_FLAGS=-Werror pio test -e native`.

4. If you changed the web page, follow the steps in [Web page](#web-page) too.
5. If you changed the display or GPS code, test it on a real board with the LED matrix and a GPS. Say in the pull request what you tested.
6. Open the pull request against `master`. The checks in `.github/workflows/build.yml` must pass. Pull requests are squash merged.

[docs/architecture.md](docs/architecture.md) explains how the code fits together.

## Web page

The page is in `web/`, and [web/README.md](web/README.md) has the details. It needs Node 24. Run these from the repo root:

```bash
npm --prefix web ci          # once, and after package.json changes
npm --prefix web run dev     # the page with the sample answers in web/mock/, no clock needed
CLOCK=http://192.168.1.23 npm --prefix web run dev:clock   # the page on a real clock, nothing flashed
npm --prefix web test        # the browser tests, at phone and laptop size
npm --prefix web run build   # web/dist/index.html
python3 tools/web_page.py    # puts the built page into src/web_page.h
```

- Commit `src/web_page.h` with the page change. CI fails when it does not match the page (`python3 tools/web_page.py --check`).
- The sample answers in `web/mock/`, `web/src/data/limits.json` and `web/src/data/board-names.json` come from the firmware. After a change to the firmware's JSON, its limits or `boards.json`, run `python3 tools/web_mock.py` and commit what it writes. CI runs it with `--check`.
- The tests need their browser once: `cd web && npx playwright install chromium`.

## Tests

| Folder | What it tests | Run |
|---|---|---|
| `test/` | `lib/ClockLogic` and `lib/WifiLogic` on the PC, one folder per library file | `pio test -e native` |
| `web/tests/` | the web page in a browser against the sample answers, one file per screen | `npm --prefix web test` |

A new library file gets its own test folder, see [test/README.md](test/README.md).

## Code style

- Match the style of the code around your change.
- Settings go in `src/config.h`. Pins and board specific calls go in `src/board.h`, and the chip facts of the System screen in `src/board_info.cpp`. Only the network files (`WifiNet`, `WebUi`, `HaClient`, `ImprovSerial`, `Firmware`) keep their own ESP8266 and ESP32 branches, because the two cores have different WiFi, web server and update classes.
- Logic that needs no hardware (date maths, text, the moon) goes in `lib/ClockLogic`. Logic only the Wi-Fi boards use (settings, web replies and forms, Wi-Fi rules, Home Assistant, Improv) goes in `lib/WifiLogic`. The Nano ignores that library, so include its headers only inside `#if HAS_WIFI`. Neither library may include `Arduino.h`, and `lib/ClockLogic` never includes `lib/WifiLogic`. Each library file has its unit tests in its own folder, see [test/README.md](test/README.md).
- A new board: see [Add a board](README.md#add-a-board) in the README.
- Use clear names, for example `satsInView`, not `n` or `tmp`.
- Write short comments in plain English. Explain why, not only what.
- The Nano has only 2 KB of RAM. Keep text in flash with `F("...")` or `PROGMEM`, and check the RAM and Flash lines at the end of `pio run`. CI fails when the Nano has less than 400 bytes of RAM left.
- The D1 mini also keeps every constant in RAM unless it is in flash. There a flash text can only be read with the `_P` calls or the helpers in `lib/ClockLogic/FlashTables.h`. A plain string call on it crashes the board. In `lib/WifiLogic` a fixed text is a `FlashText` from `F("...")` (`FlashText.h`), so the compiler refuses such a call. JSON names are `F("name")` too.
- Wait with `waitMs(ms)`, never with `delay(ms)`. `waitMs()` keeps reading the GPS and runs the clock, the alarms, the button, the buzzer and the Wi-Fi. It also feeds the ESP32 loop watchdog, and it ends early when a scroll is stopped. The only `delay()` calls are the `delay(1)` inside `waitMs()` and the one in the ESP32 firmware upload (`src/WebUi.cpp`), so the idle task gets time.
- Code that runs from `serviceEvents()` never scrolls. That is the button, the alarms, the web page handlers and Home Assistant. It leaves a flag, and `loop()` does the scroll. See [the waitMs rule](docs/architecture.md#the-waitms-rule).

## Case changes

The case source is `case/gps_clock_case_v2.scad`. After a change, export the STL files with the commands in [case/README.md](case/README.md#change-the-design) and update the pictures if the look changed.

## License

By contributing you agree that your work is released under the [MIT License](LICENSE).
