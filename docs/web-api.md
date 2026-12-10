# GPS clock web API

The clock serves the page and the API on port 80 while it is on the home Wi-Fi. While its setup hotspot is open it serves only the small setup page, and every `/api` route answers `404`. The page itself is in [`web/`](../web/).

JSON replies: `application/json`, `Cache-Control: no-store`. Refusals: `text/plain`, one short line, with the status code.

Only the clock's own page may use it, so another web page open in the house cannot (`lib/WifiLogic/WebOrigin.h`). Every route, the page and the WebSocket check two headers, else `403` `Open the page at the clock's own address.` (the firmware upload answers `404` then):

- `Host` must be an IPv4 address, an IPv6 address in `[ ]`, or the clock's own name (`gps-clock-1a2b`), alone or with a domain such as `.local` or the router's `.lan`, with or without a port.
- `Origin`, when the request has one, must be `http://` and the same `Host`. Browsers send it on a POST and on the WebSocket. Tools such as curl send none, and they still work.

Every GET needs no PIN. Every POST except `/api/auth` and `/api/logout` needs the session cookie (`gcsid`, `HttpOnly; SameSite=Strict; Path=/; Max-Age=1800`), else `403` with the text `Enter the PIN first.`. POST bodies are `application/x-www-form-urlencoded`. Plain and url-encoded bodies over 2048 bytes are refused with `413`, and so is a `POST /api/settings`, `/api/alarms`, `/api/reminders`, `/api/pins` or `/api/ha` with more than 16 fields.

Limits that keep one slow or large request from holding the clock (`include/core/web_limits.h`, `tools/patch_webserver.py`):

- ESP32 boards: a multipart body is refused with `415` on every route. A plain or url-encoded body must come within 5 s, else the connection closes.
- D1 mini: a request line, a header or a line of a form over 1024 bytes ends the request with `431`. The whole request must come within 8 s, else `408`. A url-encoded body or a query string has at most 32 fields. A multipart form has at most 4 fields that are not files, each at most 256 bytes. Over that is `413`.
- The firmware upload, signed in, has 2 minutes.

| Route | Answer |
|---|---|
| `GET /` | the page, gzipped, with an ETag (`304` when the browser has it). It goes out a piece at a time while the clock runs on. At most 2 at once, a third gets `503`. A browser that takes nothing for 10 s, or is not done after 60 s, is dropped |
| `GET /api/state` | the state, below |
| `GET /api/live` | WebSocket, ESP32 boards only (`"live": true` in the state). Sends the state as a text frame every 500 ms. At most 2 pages at once, a third gets `503`. The D1 mini answers `404`; there the page polls `/api/state` once a second |
| `GET /api/settings` | the settings, below |
| `GET /api/wifi` | the Wi-Fi status and the networks found, below |
| `GET /api/session` | `{"in":true}` when this browser is signed in, else `{"in":false}` |
| `GET /api/system` | the board: chip, memory, firmware and GPS counts, below |
| `GET /api/pins` | the pin of each part, the board's own and the ones it may move to, below |
| `GET /api/ha` | Home Assistant: on or off, the broker and how the connection goes, below |
| `POST /api/auth` | `pin=123456`. `200` `Signed in.` and the cookie. `400` `A PIN is 6 digits.` `403` `That PIN is not right.` `429` with `Retry-After: <seconds>` and `Too many wrong PINs. Try again later.` 5 wrong tries lock it for 1 minute. Each lock in a row is twice as long, up to 1 hour, until a right PIN |
| `POST /api/settings` | any of the settings fields below. `200` `Saved.` `400` with the reason; then nothing was changed |
| `POST /api/time` | `t=<Date.now()>` (ms since 1970, UTC). `200` `Time set.` It lasts until GPS or NTP time comes |
| `POST /api/wifi/scan` | starts a scan in the background. `200` `Scanning.` `GET /api/wifi` shows `"scan":"busy"` until it is done |
| `POST /api/wifi` | `ssid=<name>` and, only when typed, `pass=<password>`. No `pass` with the saved name keeps the saved password. A new name with no `pass` is an open network. `200` `Saved. The clock now joins <name>.` `400` with the reason |
| `POST /api/logout` | no fields, no PIN. `200` `Signed out.` Ends this browser's session and clears the cookie. Other browsers stay signed in |
| `POST /api/pin` | `old=<the PIN now>&pin=<6 digits>`. `200` `PIN changed. Sign in again with the new PIN.` Every browser is signed out. `400` `A PIN is 6 digits.` or `The old PIN is 6 digits.` `403` `The old PIN is not right.` `429` as for `/api/auth`: a wrong old PIN counts toward the same lock |
| `POST /api/pins` | any of `din`, `clk`, `cs`, `gps`, `button`, `buzzer` and `ldr`, each a GPIO number. A part not sent keeps its pin. `200` `Saved. The clock restarts with the new pins.` The clock restarts about 1 s later. `400` with the reason; then nothing was changed. `409` while a new firmware is on trial. See [Pins](#pins-get-apipins-and-post-apipins) |
| `POST /api/ha` | any of `on`, `host`, `port`, `user` and `password`. `200` `Saved.` `400` with the reason; then nothing was changed. See [Home Assistant](#home-assistant-get-apiha-and-post-apiha) |
| `POST /api/reboot` | `200` `Restarting.` The clock restarts about 1 s later. `409` while a new firmware is on trial: a restart then brings the old one back |
| `POST /api/firmware` | a new firmware, the app file of a release for this board (`gps-led-clock-<tag>-<env>.bin`, not the `.factory.bin`). ESP32 boards: the file as the body (`Content-Type: application/octet-stream`, with `Content-Length`). D1 mini: a `multipart/form-data` form with the file. `200` `Written. The clock restarts into the new firmware.` The clock restarts about 1 s later. See [Firmware update](#firmware-update) for the checks and the refusals |
| `GET /api/alarms` | the alarms, below |
| `POST /api/alarms` | the whole list, below. `200` `Saved.` `400` with the reason; then nothing was changed. `409` when another page changed the list since this one read it |
| `GET /api/reminders` | the reminders, below |
| `POST /api/reminders` | the whole list, below. `200` `Saved.` `400` with the reason; then nothing was changed. `409` when another page changed the list since this one read it |
| `POST /api/message` | `text=<1 to 32 characters>` and `minutes=<0 to 60>` (empty or missing is 0). `200` `Showing.` The clock beeps once and scrolls it once, or again and again for that many minutes with the time showing for 5 s between. A ringing alarm or a reminder goes first. A new message takes the place of the old one |
| `POST /api/message/stop` | `200` `Stopped.` A short press of the button also stops it |

## State (`GET /api/state` and each WebSocket frame)

```json
{
  "ver": "2.1.0",
  "board": "esp32dev",
  "up": 86400,
  "heap": 182340,
  "live": true,
  "utc": 1765101600,
  "off": 19800,
  "src": "gps",
  "ago": 3,
  "h24": true,
  "gps": { "data": true, "seen": 11, "used": 4, "fix": true },
  "alarm": { "h": 6, "m": 30, "days": 1 },
  "ring": "idle",
  "msg": null,
  "wifi": "online",
  "rssi": -61,
  "ip": "192.168.1.23",
  "host": "gps-clock-1a2b",
  "bri": 10,
  "frame": "0000000000000000000000000000000000000000000000000000000000000000"
}
```

- `ver`: firmware version. `board`: the PlatformIO env name (`esp32dev`, `lolin_s2_mini`, `esp32s3`, `esp32s3_usb`, `esp32c3`, `esp32c6`, `d1_mini`).
- `up`: seconds since the clock started. `heap`: free heap in bytes.
- `utc`: UTC seconds since 1970, `0` while the clock has no time. `off`: local time minus UTC now, in seconds (daylight saving included).
- `src`: where the time came from: `gps`, `ntp`, `phone`, `test` or `none`. `ago`: seconds since that source last set the clock, `-1` with `none`.
- `gps.data`: the GPS sends good sentences. `seen`: satellites in view. `used`: satellites in the fix. `fix`: a position fix.
- `alarm`: the next alarm, local `h` and `m`, `days` from today (0 today, 1 tomorrow, up to 7). `null` when no alarm is set.
- `ring`: `idle`, `ringing` or `snoozed`.
- `msg`: the message from `POST /api/message` while it shows or waits to, else `null`: `{"text": "TEA IS READY", "left": 240}`. `left` is how many seconds it still repeats, `0` when it scrolls once.
- `wifi`: `off`, `joining`, `online`, `hotspot` or `retrying`. `rssi`: dBm, `0` when not online. `ip`: `""` when not online.
- `bri`: matrix brightness now, 0 to 15.
- `frame`: what the matrix shows, 64 hex digits: 8 rows from the top, 4 bytes per row, the top bit of a row's first byte is its left pixel.

## Settings (`GET /api/settings`, and the `POST /api/settings` fields)

```json
{
  "zone": "Asia/Kolkata",
  "rule": "IST-5:30",
  "h24": true,
  "dayBri": 10,
  "nightBri": 5,
  "briMode": "sun",
  "nightFrom": 21,
  "nightTo": 7,
  "chime": false,
  "infoEvery": 150,
  "welcome": "Arduino 32x8 GPS Clock",
  "saving": false,
  "cpu": 0,
  "cpuOwn": 240,
  "cpuTop": 240,
  "ha": false,
  "lat": 17.39,
  "lon": 78.49
}
```

POST field rules (a POST may carry any subset; all fields are checked before any is saved):

| Field | Value |
|---|---|
| `zone` and `rule` | sent together. `zone` 1 to 31 characters (`A-Z a-z 0-9 / _ + -`), `rule` 1 to 47 printable ASCII characters. `zone` is `""` on a clock whose zone came from `config.h`: the page then picks the phone's zone (`Intl.DateTimeFormat().resolvedOptions().timeZone`) and asks to save it |
| `h24` | `1` or `0` |
| `dayBri`, `nightBri` | 0 to 15 |
| `briMode` | `sun` (dim from sunset to sunrise, needs a position), `hours` (dim from `nightFrom` to `nightTo`), `ldr` (light sensor) |
| `nightFrom`, `nightTo` | 0 to 23. Also the quiet hours of the chime |
| `chime` | `1` or `0` |
| `infoEvery` | seconds between info scrolls, 30 to 3600 |
| `welcome` | 0 to 32 characters, scrolled at start. Only printable ASCII is kept; the firmware turns curly quotes, dashes and the ellipsis into ASCII and drops the rest. The page does the same as the user types |
| `saving` | `1` or `0` (power saving). `1` is refused while Home Assistant is on (`"ha": true` in the JSON): `400` `Power saving stays off while Home Assistant is on.` |
| `cpu` | the CPU speed in MHz: `80`, `160` or `240`, up to `cpuTop` in the JSON, or `0` for the board's own speed. Else `400` `Pick a CPU speed from the list.` The board's own speed (`cpuOwn`) is kept as `0`, so the JSON shows `0` for it. `cpuTop` is 240 on the ESP32, S2 and S3, 160 on the C3 and C6, and 80 on the D1 mini, which has no choice. Power saving runs the CPU at 80 MHz while it is on, whatever this says |
| `lat` and `lon` | sent together: -90 to 90 and -180 to 180. Both `""` clears the position. In the JSON they are `null` when there is none. The clock keeps 2 decimals, about 1 km, which is enough for the sun times. So the JSON never shows the home closer than that. The GPS position is saved the same way |

## Wi-Fi (`GET /api/wifi`)

```json
{
  "ssid": "Home",
  "state": "online",
  "ip": "192.168.1.23",
  "host": "gps-clock-1a2b",
  "rssi": -61,
  "scan": "done",
  "nets": [
    { "ssid": "Home", "rssi": -58, "lock": true },
    { "ssid": "Cafe", "rssi": -80, "lock": false }
  ]
}
```

- `ssid`: the saved network, `""` for none. The saved password is never sent.
- `scan`: `none` (no scan yet), `busy` or `done`. `nets`: the last scan, strongest first, each name once, at most 20. Fewer when the names do not fit in the 2048 byte reply.

## System (`GET /api/system`)

```json
{
  "chip": "ESP32-S3",
  "rev": "0.2",
  "cores": 2,
  "mhz": 240,
  "temp": 41.5,
  "flash": 4194304,
  "flashMhz": 80,
  "psram": 2097152,
  "psramFree": 2090000,
  "heapSize": 327680,
  "heap": 182340,
  "heapMin": 150000,
  "heapBlock": 110000,
  "stackSize": 8192,
  "stackMin": 5376,
  "app": 1142228,
  "appSlot": 2031616,
  "slot": "app0",
  "trial": false,
  "rolledBack": false,
  "saveFailing": false,
  "saveFailures": 0,
  "updateMax": 2031616,
  "sdk": "v5.5.1",
  "core": "3.3.0",
  "mac": "AA:BB:CC:DD:EE:FF",
  "reset": "power on",
  "gpsBaud": 9600,
  "gpsChars": 123456,
  "gpsGood": 1000,
  "gpsBad": 2,
  "light": 512,
  "lightMax": 1023
}
```

- `chip`: the chip model, for example `ESP32-D0WD-V3`, `ESP32-S3`, `ESP32-C3` or `ESP8266EX`. `rev`: its revision as `major.minor`, `""` on the D1 mini. `cores`: CPU cores. `mhz`: CPU speed now: the `cpu` setting (`cpuOwn` when it is 0), or 80 with power saving on.
- `temp`: the chip's own temperature in C, 1 decimal. It runs warmer than the room. `null` when the chip has no sensor: the D1 mini, and classic ESP32 chips made without one.
- `flash`: flash size in bytes. `flashMhz`: flash speed. `psram` and `psramFree`: PSRAM in bytes, `0` when there is none.
- `heapSize`: heap in all, `heap`: free heap now (as in the state), `heapMin`: the least free heap since the start, `heapBlock`: the biggest free block. All in bytes. `heapSize` and `heapMin` are `null` on the D1 mini.
- `stackSize`: the loop's stack in bytes (8192 on the ESP32 boards, 4096 on the D1 mini). `stackMin`: the least of it that was free since the start.
- `app`: the firmware's size in bytes. `appSlot`: the most it can be: the app partition on the ESP32 boards, the 1 MB code area on the D1 mini (1044464 bytes).
- `slot`: the app slot the firmware runs from, `app0` or `app1`. `null` on the D1 mini. `trial`: a new firmware from the web page is on trial (ESP32). `rolledBack`: the last firmware from the web page did not pass its trial, so the clock went back to this one. It stays `true` until the next upload starts writing. `saveFailing`: the last write of the settings to the flash failed; the clock tries again every minute. `saveFailures`: writes that failed since the start. `updateMax`: the largest firmware file `POST /api/firmware` takes, in bytes: the other app slot on the ESP32 boards, the free space after the firmware on the D1 mini. `0` when the board has no room for an update.
- `sdk`: the Espressif SDK version. `core`: the Arduino core version. `mac`: the Wi-Fi MAC.
- `reset`: why the chip last started: `power on`, `restart` (the firmware restarted it, as after `POST /api/reboot`), `panic` (a crash), `watchdog`, `brownout` (the supply dropped too low), `deep sleep`, `external pin`, `reset over USB` (as after an upload on the S3, C3 and C6) or `unknown`.
- `gpsBaud`: the GPS serial speed. `gpsChars`: characters the GPS sent since the start. `gpsGood` and `gpsBad`: sentences with a good and a bad checksum.
- `light`: the light sensor reading, read at each request in any brightness mode, `0` (dark) to `lightMax` (`1023` on every board). `null` when the build has no sensor.

## Pins (`GET /api/pins`, and `POST /api/pins`)

```json
{
  "trial": false,
  "modules": 4,
  "pins": [
    { "key": "din", "name": "Matrix DIN", "pin": 23, "board": 23, "options": [4, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33] },
    { "key": "clk", "name": "Matrix CLK", "pin": 18, "board": 18, "options": [4, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33] },
    { "key": "cs", "name": "Matrix CS", "pin": 4, "board": 5, "options": [4, 5, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33] },
    { "key": "gps", "name": "GPS", "pin": 16, "board": 16, "options": [4, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33] },
    { "key": "button", "name": "Button", "pin": 27, "board": 27, "options": [0, 4, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33] },
    { "key": "buzzer", "name": "Buzzer", "pin": 25, "board": 25, "options": [4, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33] },
    { "key": "ldr", "name": "Light sensor", "pin": 34, "board": 34, "options": [32, 33, 34, 35, 36, 39] }
  ]
}
```

- `pins`: the 7 parts, always in this order: the matrix `din` (data, SPI MOSI), `clk` (clock, SPI SCK) and `cs`, the `gps` (the GPS module's TX goes here; the GPS only sends, so it has no TX pin), the `button`, the `buzzer` and the `ldr` (light sensor). `name`: the part in words. `pin`: the GPIO it runs with now. `board`: the board's own pin. `options`: the GPIO numbers it may move to, sorted, with the board's own pin always in it. One option means it cannot move: on the D1 mini `din` 13, `clk` 14 and `ldr` 17 (its only analog pin, A0).
- What `options` leaves out: the flash and PSRAM pins, the USB pins, the serial monitor pins, the strap pins and the LED pin. The light sensor gets ADC1 pins only, because ADC2 does not work with the Wi-Fi on. On the classic ESP32, GPIO 34 to 39 have no output and no pull-up, so only the light sensor gets them. The BOOT button pin (GPIO 0, or GPIO 9 on the C3 and C6) and GPIO 2 on the D1 mini are offered only for the button. On the D1 mini GPIO 15, a strap pin that the board holds low, is offered for the CS and the buzzer. `lib/WifiLogic/PinRules.cpp` has the lists.
- `trial`: a new firmware is on trial (ESP32), so `POST /api/pins` answers `409` until it is kept. `modules`: 8x8 modules in the matrix, set when the firmware is built.

`POST /api/pins` saves the pins and restarts the clock, because it starts its pins only at the start. A refusal says which part, for example `GPIO 11 cannot be the Light sensor pin on this board.` or `The GPS and the Buzzer are both on GPIO 6.`

At each start the clock checks the saved pins again. A saved pin this board does not allow gives that part its board pin. Two parts on one pin, for example after a new release moved a board pin onto a saved one, give every part its board pin. A wrong pin that passes, such as a pin with nothing wired to it, only blanks the matrix or stops that part. The Wi-Fi and the page keep working, so it can be put right from the page.

## Home Assistant (`GET /api/ha`, and `POST /api/ha`)

```json
{
  "on": true,
  "host": "192.168.1.20",
  "port": 1883,
  "user": "clock",
  "password": true,
  "state": "waiting",
  "retry": 45,
  "error": "The broker did not answer.",
  "device": "gps_clock_1a2b"
}
```

- `host`, `port`, `user`: the MQTT broker and its login. `password`: whether a password is saved. The password itself is never sent, and never printed on the serial monitor.
- `state`: `off`, `nowifi` (on, but the clock is not on the home Wi-Fi), `connecting`, `online`, or `waiting` after a failure. `retry`: the seconds to the next try while `waiting`. A try waits 30 s after the first failure, then twice as long each time, up to 5 minutes. A save tries again at once when the clock is not online.
- `error`: why the last try failed, `""` when there was none: `The broker's name was not found. Try its IP address.`, `Nothing listens on the broker's port.`, `The broker did not answer.`, `The broker refused the user or password.`, `The broker took the connection but did not answer MQTT.`, `The broker did not take the MQTT connection.` or `The connection to the broker dropped.`
- `device`: the device id in Home Assistant. Its entities start with `gps_clock_`, from the device name `GPS Clock`.

`POST /api/ha` fields, each only when it changes:

| Field | Value |
|---|---|
| `on` | `1` or `0`. `1` needs a broker: else `400` `Set the broker first.` It also turns power saving off |
| `host` | the broker: a name or an IPv4 address, 1 to 63 of `A-Z a-z 0-9 . - _`, not starting with `.` or `-` |
| `port` | 1 to 65535, 1883 by default |
| `user` | 0 to 63 printable ASCII characters. Empty: no login |
| `password` | 0 to 63 printable ASCII characters. Empty: no password. Not sent: the saved one stays. A new `host` with a password saved needs `password` too, typed again or empty, else `400` `Type the password again for the new broker, or tick No password.` So a changed address cannot carry the saved password off to another machine |

What the clock does on MQTT (`lib/WifiLogic/HomeAssistant.cpp` makes the messages, `src/HaClient.cpp` sends them):

- It finds the broker without making the clock wait. The name is looked up in the background (a `.local` name works on the ESP32 boards; on the D1 mini use the IP address or a name the router knows). A background TCP connect checks that the port answers. Only then the MQTT connect runs. The connect and its wait for the broker's answer are each capped at 1 s, and a message is sent only when the TCP buffer has room for all of it. So a broker that is off never stops the display or the GPS. A broker that stops taking data is dropped after 10 s; on the D1 mini that drop can pause the clock up to 0.3 s. A port that takes the TCP connect but does not answer MQTT (for example a TLS port) holds the clock for 1 s on each try.
- Last will: `gps_clock/<id>/status` `offline`, retained. After the connect it sends `online`, retained. Turning Home Assistant off on the page sends `offline` first.
- Discovery: one message per entity on `homeassistant/<platform>/gps_clock_<id>/<key>/config`, not retained, each at most 512 bytes with its topic. It is sent on each connect, and again 0 to 3 s after Home Assistant sends `online` on `homeassistant/status`. The states follow it. Later a state is sent when it changes, the satellites at most once a minute.
- Commands: one subscription, `gps_clock/<id>/+/set`. A value the clock does not take is ignored. A brightness, dim mode or chime change is saved 30 minutes after the first one that waits, so an automation that changes it often writes the flash at most 48 times a day. A power cut before that loses the change. A change on the web page in the meantime saves it 3 s later.

| Entity | Platform, key | State | Command |
|---|---|---|---|
| Scroll text | `text`, `txt` | the message on the matrix, `""` for none | 1 to 32 characters: beeps once and scrolls once, like `POST /api/message` with `minutes=0`. Font rules as for the welcome text |
| Day brightness | `number`, `day` | 0 to 15 | 0 to 15 |
| Night brightness | `number`, `night` | 0 to 15 | 0 to 15 |
| Dim by | `select`, `mode` | `Sun`, `Hours` or `Light sensor` | the same |
| Hourly chime | `switch`, `chime` | `ON` or `OFF` | the same |
| Stop alarm | `button`, `stop` | none | `PRESS`: stops a ringing or snoozed alarm for today, like a 2 s hold |
| Alarm ringing | `binary_sensor`, `ring` | `ON` or `OFF` | none |
| Time source | `sensor`, `src` | `GPS`, `NTP`, `Phone`, `Test` or `None` | none |
| Satellites | `sensor`, `sats` | satellites seen | none |

## Alarms (`GET /api/alarms`, and `POST /api/alarms`)

```json
{
  "version": 1234567890,
  "max": 8,
  "alarms": [
    { "h": 6, "m": 30, "days": 62, "on": true },
    { "h": 8, "m": 0, "days": 65, "on": false }
  ]
}
```

- `h` and `m`: local time, 24 hour. `days`: the days it rings, one bit each: Sunday 1, Monday 2, Tuesday 4, Wednesday 8, Thursday 16, Friday 32, Saturday 64. Monday to Friday is 62, the weekend 65, every day 127. `on`: false keeps the alarm but it does not ring.
- The clock rings them as `config.h` describes: snooze 9 minutes, stops by itself after 2 minutes, rings at start when up to 15 minutes late.

`POST /api/alarms` sends the whole list and replaces it: `n=<0 to 8>`, then `a0` to `a<n-1>`, each `hour,minute,days,on`, for example `n=2&a0=6,30,62,1&a1=8,0,65,0`. Every alarm needs a time from 00:00 to 23:59 and at least one day. An alarm sent with the same time, days and on as before keeps what it was doing: done for today, ringing or snoozed. A changed or new one starts fresh.

`version` changes with each save of the list. Send it back as `v` with the list. When another page saved the list since, the clock answers `409` `Another page changed this list. Check it and try again.` and changes nothing. Read the list again, then send the change again. A list sent without `v`, as from a tool, is taken as before. The version starts at a random number after each restart.

## Reminders (`GET /api/reminders`, and `POST /api/reminders`)

```json
{
  "version": 987654321,
  "max": 8,
  "reminders": [
    { "repeat": "yearly", "days": 0, "year": 0, "day": 25, "month": 12, "h": 9, "m": 0, "countdown": 10, "text": "CHRISTMAS" },
    { "repeat": "monthly", "days": 0, "year": 0, "day": 1, "month": 0, "h": 10, "m": 0, "countdown": 0, "text": "PAY THE RENT" },
    { "repeat": "once", "days": 0, "year": 2027, "day": 15, "month": 3, "h": 16, "m": 30, "countdown": 0, "text": "DENTIST AT 5" },
    { "repeat": "days", "days": 18, "year": 0, "day": 0, "month": 0, "h": 18, "m": 0, "countdown": 0, "text": "GYM" }
  ]
}
```

| `repeat` | Falls on | Uses |
|---|---|---|
| `once` | the date, in that year (2024 to 2135) | `year`, `month`, `day` |
| `yearly` | the date every year. 29 February falls on 28 February in other years | `month`, `day` |
| `monthly` | the day every month. 29 to 31 fall on the last day of a shorter month | `day` |
| `days` | those weekdays, the same bits as the alarms | `days` |

- The fields a repeat does not use are 0. `h` and `m`: local time. `countdown`: 0 to 255 days of "12 DAYS TO CHRISTMAS" before the date, 0 for none. `text`: 1 to 32 characters, cleaned like the welcome text.
- At its time a reminder beeps and scrolls, then scrolls with the date until a short press clears it or the day ends.

`POST /api/reminders` sends the whole list and replaces it: `n=<0 to 8>`, then `r0` to `r<n-1>`, each `repeat,days,year,day,month,hour,minute,countdown,text` with every number present (0 where unused). The text comes last, so it may hold commas. For example `n=1&r0=yearly,0,0,25,12,9,0,10,CHRISTMAS`. A date that does not exist (31 April, 29 February in a once reminder of a year that has none) is refused. A reminder sent the same as before keeps its "cleared today".

`version` and `v` work as for the alarms.

## Firmware update

`POST /api/firmware` takes the app file of a release. The clock checks it as it comes in, and refuses it at once when a check fails. Then it closes the connection, so a browser may see the connection drop instead of the answer. The page checks the same before it sends, so it can say why first.

| Status | Answer |
|---|---|
| `400` | `This is not a firmware file.` (the first byte is not 0xE9), `This is the factory file. Pick the file without .factory in its name.` (ESP32: the first byte is 0xFF, or there is no app description at byte 32), `This file is not firmware for this clock's board.` (no `GPSCLK-FW:<env>:` tag for this board in the file), `The file ended too soon.` or `No firmware file came.` |
| `403` | `Enter the PIN first.` The PIN is checked before the file is read |
| `408` | `The upload took too long.` The whole file must come within 2 minutes |
| `409` | `An alarm is ringing. Stop it, then send the file again.` While the file comes in the clock runs nothing else, so the alarm could not be stopped. ESP32 also: `The new firmware is still on trial. ...` A new file would go into the slot of the old firmware |
| `411` | ESP32: `Send the file with its length.` |
| `413` | `The file is too big for this clock.` (over `updateMax`) |
| `415` | ESP32: a multipart form. Send the file as the body |
| `500` | the update library's reason, as `Writing failed: ...` |

Each build has a tag, `GPSCLK-FW:<env>:<version>`, for example `GPSCLK-FW:esp32s3:v2.1.0`. A file is taken only with the tag of the clock's own env, so a file for another board, or from another project, is refused before the clock starts from it.

On the ESP32 boards the new firmware goes into the other app slot, and starts on trial. It is kept once it has been on the home Wi-Fi for 10 seconds. A crash, a hang, or no Wi-Fi for 10 minutes brings the old firmware back: the bootloader starts it at the next restart. While on trial, power saving keeps the Wi-Fi on, `POST /api/reboot`, `POST /api/pins` and `POST /api/firmware` answer `409`, and `GET /api/system` says `"trial": true`.

The D1 mini writes the new firmware after the running one, and copies it over at the next start. It has no rollback, so a firmware that does not start needs the USB cable.
