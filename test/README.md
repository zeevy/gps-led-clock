# Unit tests

These tests run on the PC, no board needed. They cover the two libraries, `lib/ClockLogic` (every board) and `lib/WifiLogic` (Wi-Fi boards only).

```
pio test -e native                  # all folders
pio test -e native -f test_sun      # one folder
```

Each folder tests one file of a library and is named after it. `test_web_form` also tests the POST size limit in `include/core/web_limits.h`. Each folder builds as its own program, so a helper that two folders need is copied into both.

| Folder | Library file | What it covers |
|---|---|---|
| `test_button` | `ClockLogic/Button` | debounce, press length, the held events |
| `test_clock_logic` | `ClockLogic/ClockLogic` | dates, digits, status texts, the moon, the own clock, the serial commands |
| `test_events` | `ClockLogic/Events` | alarms, snooze, missed alarms, the chime, the next alarm, one whole day with the rule table |
| `test_frame` | `ClockLogic/Frame`, `ClockLogic/Font` | the clock's screens and every letter give the recorded frames, drawing off the matrix, the changed rows |
| `test_light_sensor` | `ClockLogic/LightSensor` | the brightness steps from the light sensor |
| `test_reminders` | `ClockLogic/Reminders` | reminders and countdowns |
| `test_rules` | `ClockLogic/Rules` | which sound and screen wins, what each button press does |
| `test_scroll_plan` | `ClockLogic/ScrollPlan` | where the moon picture goes and where its scroll pauses, the order of the info turns |
| `test_sound` | `ClockLogic/Sound` | the beep, chime and alarm patterns |
| `test_sun` | `ClockLogic/Sun` | sunrise and sunset, the saved position |
| `test_text_writer` | `ClockLogic/TextWriter` | the text writer |
| `test_access_pin` | `WifiLogic/AccessPin` | the web UI PIN, a typed PIN, and the lock after wrong tries |
| `test_firmware_file` | `WifiLogic/FirmwareFile` | the firmware file check, the trial of a new firmware |
| `test_firmware_upload` | `WifiLogic/FirmwareUpload` | the steps of an upload request: refusals, time limit, percent, the answer |
| `test_flash_text` | `WifiLogic/FlashText` | the fixed texts: compare, copy cut to fit, format |
| `test_home_assistant` | `WifiLogic/HomeAssistant` | discovery messages, commands, the wait between tries, which states go out and when |
| `test_improv` | `WifiLogic/Improv` | the Improv Wi-Fi frames |
| `test_json_out` | `WifiLogic/JsonOut` | the JSON writer |
| `test_log_mask` | `WifiLogic/LogMask` | the PIN and hotspot password as stars in the serial log |
| `test_message` | `WifiLogic/Message` | the message from the web UI, the text the font can show |
| `test_page_send` | `WifiLogic/PageSend` | the web page sent a piece at a time, a phone that stops taking it |
| `test_pin_rules` | `WifiLogic/PinRules` | the pins each chip offers, the checks on a new set |
| `test_save_timer` | `WifiLogic/SaveTimer` | when a page change, a Home Assistant change and a failed write are saved |
| `test_settings` | `WifiLogic/Settings` | the saved settings layout, older and newer copies, bad values, new alarm and reminder lists |
| `test_time_zone` | `WifiLogic/TimeZone` | the time zone rules, UTC from a local time, and every rule of the web page's zone list (`web/src/data/zones.json`) |
| `test_web_form` | `WifiLogic/WebForm`, `include/core/web_limits.h` | the web UI forms, the POST size limit |
| `test_web_json` | `WifiLogic/WebJson` | the web UI JSON replies |
| `test_web_origin` | `WifiLogic/WebOrigin` | the Host and Origin a request needs on the home network |
| `test_web_session` | `WifiLogic/WebSession` | who is signed in: the 30 minutes, the 4 slots, the cookie, sign out |
| `test_web_socket_text` | `WifiLogic/WebSocketText` | the WebSocket key and frames |
| `test_wifi_join` | `WifiLogic/WifiJoin` | joining Wi-Fi, the setup hotspot, power saving, names, the network list |

`test/data/frames.txt` holds the frames of the matrix drawn by the old display code (Adafruit GFX and Max72xxPanel), recorded on the ESP32-S3. `test_frame` draws the same screens with `Frame` and checks each frame against it (#58).

A new library file gets its own folder, `test_` plus the file name in lower case with `_` between the words, and a row here.
