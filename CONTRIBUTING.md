# Contributing

Thanks for helping with the GPS clock. Bug reports, ideas and pull requests are all welcome.

## Report a bug or ask for a feature

Open an [issue](https://github.com/zeevy/gps-led-clock/issues/new/choose) and pick the bug or feature form. For a bug, add the serial monitor output (115200 baud) and say which GPS and LED modules you use.

For a security problem, do not open a public issue. See [SECURITY.md](SECURITY.md).

## Send a pull request

1. For a big change, open an issue first so we can agree on the approach.
2. Fork the repo and make a branch from `master`.
3. Build it and run the unit tests:

   ```bash
   pio run                  # Arduino Nano
   pio test -e native       # unit tests for lib/ClockLogic and lib/WifiLogic, on your PC
   pio run -e esp32dev      # if you changed code that other boards use
   pio run -e nano_full     # the Nano with every alarm and reminder; also nano_ldr and nano_sun
   ```

   CI fails on any compiler warning in `src/`, `lib/ClockLogic`, `lib/WifiLogic` and `test/`. To check that locally, run `PLATFORMIO_BUILD_SRC_FLAGS=-Werror pio run` and `PLATFORMIO_BUILD_FLAGS=-Werror pio test -e native`.

4. If you changed the display or GPS code, test it on a real board with the LED matrix and a GPS. Say in the pull request what you tested.
5. Open the pull request against `master`. The build check must pass. Pull requests are squash merged.

## Code style

- Match the style of the code around your change.
- Settings go in `src/config.h`. Pins and board specific calls go in `src/board.h`, and the chip facts of the System screen in `src/board_info.cpp`. Only the network files (`WifiNet`, `WebUi`, `HaClient`, `ImprovSerial`, `Firmware`) keep their own ESP8266 and ESP32 branches, because the two cores have different WiFi, web server and update classes.
- Logic that needs no hardware (date maths, text, the moon) goes in `lib/ClockLogic`. Logic only the Wi-Fi boards use (settings, web replies and forms, Wi-Fi rules, Home Assistant, Improv) goes in `lib/WifiLogic`. The Nano ignores that library, so include its headers only inside `#if HAS_WIFI`. Neither library may include `Arduino.h`. Each library file has its unit tests in its own folder, see [test/README.md](test/README.md).
- A new board needs its env in `platformio.ini` and in `boards.json`, which CI, the install page and the web page read. Then run `python3 tools/web_mock.py` and commit what it writes. CI fails when the two lists differ.
- Use clear names, for example `satsInView`, not `n` or `tmp`.
- Write short comments in plain English. Explain why, not only what.
- The Nano has only 2 KB of RAM. Keep text in flash with `F("...")` or `PROGMEM`, and check the RAM and Flash lines at the end of `pio run`.
- The D1 mini also keeps every constant in RAM unless it is in flash. There a flash text can only be read with the `_P` calls or the helpers in `lib/ClockLogic/FlashTables.h`. A plain string call on it crashes the board. In `lib/WifiLogic` a fixed text is a `FlashText` from `F("...")` (`FlashText.h`), so the compiler refuses such a call. JSON names are `F("name")` too.
- Never call `delay()` in the firmware. Use `waitMs()`, which keeps reading the GPS.

## Case changes

The case source is `case/gps_clock_case_v2.scad`. After a change, export the STL files with the commands in [case/README.md](case/README.md#change-the-design) and update the pictures if the look changed.

## License

By contributing you agree that your work is released under the [MIT License](LICENSE).
