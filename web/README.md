# The clock's web page

The page the clock serves in a browser on the home Wi-Fi, as one Preact app. It is built into one `index.html`, which the firmware stores gzipped and serves from flash. It shows the clock's display and time, sets its alarms and reminders, sends it a message to scroll, and changes its settings and its Wi-Fi.

## Run it

Needs Node 24.

```bash
npm ci               # once, and after package.json changes
npm run dev          # the page with the sample answers in mock/, no clock needed
npm run dev:clock    # the page on a real clock, nothing flashed
npm run build        # dist/index.html and its gzipped size
npm test             # the browser tests, at phone and laptop size, against the sample answers
```

The dev server prints a Network address. Open it on a phone on the same Wi-Fi to see the page at phone size.

`npm run dev:clock` forwards every API call to a real clock. Give it the address the matrix scrolls, for example `CLOCK=http://gps-clock-1a2b.local npm run dev:clock` or `CLOCK=http://192.168.1.23 npm run dev:clock`. It drops the browser's `Origin` header on the way, since the clock refuses requests from any page but its own.

In `npm run dev` a change is not sent anywhere and answers `ok (mock)`. The sample state says `"live": false`, as a D1 mini does, so the page reads `/api/state` once a second. The dev server also turns the `/api/live` socket away with 503.

## Into the firmware

The firmware serves the page from `src/web_page.h`. After a change here, run these from the repo root and commit `src/web_page.h` with the change:

```bash
npm --prefix web run build
python3 tools/web_page.py      # web/dist/index.html, gzipped, into src/web_page.h (64 KB at most)
```

The sample answers in `mock/` come from the firmware's own JSON code, and `src/data/limits.json` and `src/data/board-names.json` from the firmware's limits and `boards.json`. After a change to one of them, run `python3 tools/web_mock.py` and commit what it writes. CI fails when a file is out of date.

## Tests

The tests need their browser once: `npx playwright install chromium`. They also save pictures of each screen, light and dark, at both sizes, in `test-results/shots/`.

## Where things are

| | |
|---|---|
| `src/app.jsx` | The screens, one hash route each, in the order the menus show them |
| `src/frame.jsx` | The frame round every screen: the header, the tabs on a phone or the menu in the header on a wider screen, the loading streak under the header, the PIN dialog, the notes and the footer. A phone has Home, Alarms, Reminders and Message as tabs, and More for Settings, Wi-Fi, Hardware and System. On a wider screen the clock's name goes Home |
| `src/screens/` | One file a screen: Home, Alarms, Reminders, Message, Settings, Wi-Fi, Hardware and System. `homeassistant.jsx` is the Home Assistant group of Settings, and only `settings.jsx` uses it |
| `src/ui/` | The parts the screens are built from. `kit.jsx` has the buttons, cards and other small parts. `fields.jsx` has a control with its name over it, the PIN box, the day chips and the text box for what the clock scrolls. `list.jsx` has the card of a list the clock keeps and the dialog that saves or deletes one item. `matrix.jsx` draws the LED display. `bones.jsx` has the grey shapes a screen shows until the clock answers |
| `src/data/clock.js` | Every call to the clock. The state comes over the `/api/live` WebSocket on the ESP32 boards. On the D1 mini, and while the socket is not open, the page reads `/api/state` once a second. A hidden tab does neither |
| `src/data/act.js` | A change from a screen, and the notes over the screen. Also the changes that touch no list and no setting: the time, a restart, signing out and the message |
| `src/data/reads.js` | The settings, the Wi-Fi details, Home Assistant, the hardware facts and the pins, read when their screen opens, and the changes to them |
| `src/data/lists.js` | The alarms and the reminders, read when their screen opens. A change sends the whole list, which the clock takes in place of its own, with the version of the list it was built on. The clock refuses it when another page changed the list since |
| `src/data/firmware.js` | The checks on a firmware file before it is sent, and sending it |
| `src/data/format.js` | How the page writes times, spans, days, dates and the clock's words |
| `src/data/zones.json` | The 461 time zones and their rules, from posix_tz_db |
| `src/data/limits.json`, `board-names.json` | The clock's limits, such as the text length and the PIN digits, and the boards in words. Written by `tools/web_mock.py`, never by hand |
| `mock/` | Sample answers of the clock, one file a GET route, listed in `mock/index.json` |
| `tests/` | The browser tests, one file a screen |

Which folder may use which:

- `src/screens/` use `src/ui/` and `src/data/`.
- `src/ui/` uses `src/data/`.
- `src/data/` uses neither.
- Only `src/app.jsx` uses `src/frame.jsx` and `src/screens/`. No screen uses another screen.

The way the frame, the transport and the kit are built comes from the owner's tef668x-esp32 radio project, under the MIT licence.
