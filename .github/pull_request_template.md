## Summary

<!-- What does this PR change and why? Keep it to a few sentences. -->

## Type of change

- [ ] Bug fix (non-breaking change that fixes an issue)
- [ ] New feature (non-breaking change that adds functionality)
- [ ] Breaking change (fix or feature that changes existing behavior)
- [ ] Refactor / cleanup (no functional change)
- [ ] Documentation / chore

## Hardware impact

<!-- Does this affect wiring, pin assignments, or supported hardware? -->

- [ ] No hardware impact
- [ ] Pin assignments changed (update platformio.ini or src/board.h, and the pin table in the README)
- [ ] New board, module, sensor or library added
- [ ] Memory footprint changed significantly (note RAM/Flash deltas below)

## Test plan

<!-- How was this verified? Check all that apply. -->

- [ ] The Nano builds clean with `pio run`
- [ ] The fullest Nano builds still fit with `pio run -e nano_full -e nano_ldr -e nano_sun` (if code the Nano uses changed)
- [ ] Unit tests pass with `pio test -e native`
- [ ] Other boards build with `pio run -e d1_mini -e esp32dev` (if shared code changed)
- [ ] Web page tests pass with `npm --prefix web test` (if `web/` changed)
- [ ] Page header matches the page with `python3 tools/web_page.py --check` (if `web/` changed)
- [ ] Test replies match the firmware with `python3 tools/web_mock.py --check` (if the JSON, the limits or `boards.json` changed)
- [ ] Tested on a real board + GPS (say which board)
- [ ] Web page tested on a real Wi-Fi board (if `web/` or the Wi-Fi code changed)
- [ ] Time display verified (12H and 24H formats)
- [ ] Date display verified
- [ ] Moon phase and satellite scroll verified
- [ ] "WAITING FOR GPS TIME" and "NO GPS DATA" screens verified
- [ ] Brightness day/night transition verified

## Memory footprint (if changed)

<!-- Paste the RAM and Flash lines of `pio run -e <env>` before and after, for the Nano, the D1 mini and one ESP32 env. The D1 mini keeps every constant text in RAM unless it is in flash, so watch its RAM line. CI fails when the Nano has less than 400 bytes of RAM left. -->

```
Nano (nanoatmega328)
Before: RAM:  ___ /2048 bytes   Flash: _____ /30720 bytes
After:  RAM:  ___ /2048 bytes   Flash: _____ /30720 bytes

D1 mini (d1_mini)
Before: RAM:  ___ bytes   Flash: _____ bytes
After:  RAM:  ___ bytes   Flash: _____ bytes

ESP32 (env: ________)
Before: RAM:  ___ bytes   Flash: _____ bytes
After:  RAM:  ___ bytes   Flash: _____ bytes
```

## Related issues

<!-- Link any related issues, e.g. "Closes #12" -->

## Screenshots / video (optional)

<!-- Drag and drop images or video showing the change on the matrix or the web page. -->
