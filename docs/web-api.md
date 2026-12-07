# GPS clock web API

The clock serves the page and the API on port 80 while it is on the home Wi-Fi. While its setup hotspot is open it serves only the small setup page, and every `/api` route answers `404`. The page itself is in [`web/`](../web/).

JSON replies: `application/json`, `Cache-Control: no-store`. Refusals: `text/plain`, one short line, with the status code.

Every GET needs no PIN. Every POST except `/api/auth` needs the session cookie (`gcsid`, `HttpOnly; SameSite=Strict; Path=/; Max-Age=1800`), else `403` with the text `Enter the PIN first.`. POST bodies are `application/x-www-form-urlencoded`. Plain and url-encoded bodies over 2048 bytes are refused with `413`, and so is a `POST /api/settings` with more than 16 fields.

| Route | Answer |
|---|---|
| `GET /` | the page, gzipped, with an ETag (`304` when the browser has it) |
| `GET /api/state` | the state, below |
| `GET /api/live` | WebSocket, ESP32 boards only (`"live": true` in the state). Sends the state as a text frame every 500 ms. At most 2 pages at once, a third gets `503`. The D1 mini answers `404`; there the page polls `/api/state` once a second |
| `GET /api/settings` | the settings, below |
| `GET /api/wifi` | the Wi-Fi status and the networks found, below |
| `GET /api/session` | `{"in":true}` when this browser is signed in, else `{"in":false}` |
| `POST /api/auth` | `pin=123456`. `200` `Signed in.` and the cookie. `400` `A PIN is 6 digits.` `403` `That PIN is not right.` `429` with `Retry-After: <seconds>` and `Too many wrong PINs. Try again later.` 5 wrong tries lock it for 1 minute. Each lock in a row is twice as long, up to 1 hour, until a right PIN |
| `POST /api/settings` | any of the settings fields below. `200` `Saved.` `400` with the reason; then nothing was changed |
| `POST /api/time` | `t=<Date.now()>` (ms since 1970, UTC). `200` `Time set.` It lasts until GPS or NTP time comes |
| `POST /api/wifi/scan` | starts a scan in the background. `200` `Scanning.` `GET /api/wifi` shows `"scan":"busy"` until it is done |
| `POST /api/wifi` | `ssid=<name>` and, only when typed, `pass=<password>`. No `pass` with the saved name keeps the saved password. A new name with no `pass` is an open network. `200` `Saved. The clock now joins <name>.` `400` with the reason |
| `POST /api/pin` | `pin=<6 digits>`. `200` `PIN changed. Sign in again with the new PIN.` Every browser is signed out |
| `POST /api/reboot` | `200` `Restarting.` The clock restarts about 1 s later |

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
  "wifi": "online",
  "rssi": -61,
  "ip": "192.168.1.23",
  "host": "gps-clock-1a2b",
  "bri": 10,
  "frame": "0000000000000000000000000000000000000000000000000000000000000000"
}
```

- `ver`: firmware version. `board`: the PlatformIO env name (`esp32dev`, `lolin_s2_mini`, `esp32s3`, `esp32c3`, `esp32c6`, `d1_mini`).
- `up`: seconds since the clock started. `heap`: free heap in bytes.
- `utc`: UTC seconds since 1970, `0` while the clock has no time. `off`: local time minus UTC now, in seconds (daylight saving included).
- `src`: where the time came from: `gps`, `ntp`, `phone`, `test` or `none`. `ago`: seconds since that source last set the clock, `-1` with `none`.
- `gps.data`: the GPS sends good sentences. `seen`: satellites in view. `used`: satellites in the fix. `fix`: a position fix.
- `alarm`: the next alarm, local `h` and `m`, `days` from today (0 today, 1 tomorrow, up to 7). `null` when no alarm is set.
- `ring`: `idle`, `ringing` or `snoozed`.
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
  "lat": 17.385,
  "lon": 78.4867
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
| `saving` | `1` or `0` (power saving) |
| `lat` and `lon` | sent together: -90 to 90 and -180 to 180, up to 4 decimals. Both `""` clears the position. In the JSON they are `null` when there is none |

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
