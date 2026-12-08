// How the page writes the clock's numbers and words.

const two = (n) => String(n).padStart(2, '0');

// A time of day: 06:30 on a 24 hour clock, 6:30 AM on a 12 hour one.
export function hm(h, m, h24) {
  if (h24) return `${two(h)}:${two(m)}`;
  return `${h % 12 || 12}:${two(m)} ${h < 12 ? 'AM' : 'PM'}`;
}

// An hour of the day, as the night hours' lists show it.
export const hour = (h, h24) => hm(h, 0, h24);

// The local time as a Date whose UTC fields are the local ones: UTC seconds
// and the offset from UTC, in seconds.
export const localDate = (utc, off) => new Date((utc + off) * 1000);

const DATE = new Intl.DateTimeFormat('en-GB', { weekday: 'long', day: 'numeric', month: 'long', year: 'numeric', timeZone: 'UTC' });
const WEEKDAY = new Intl.DateTimeFormat('en-GB', { weekday: 'long', timeZone: 'UTC' });

// Monday 7 December 2026.
export const dateText = (d) => DATE.format(d);

// The time with seconds, as the clock face on Home shows it.
export function timeText(d, h24) {
  const [h, m, s] = [d.getUTCHours(), d.getUTCMinutes(), d.getUTCSeconds()];
  return h24 ? `${two(h)}:${two(m)}:${two(s)}` : `${h % 12 || 12}:${two(m)}:${two(s)} ${h < 12 ? 'AM' : 'PM'}`;
}

// A short time span: 3 s, 5 min, 2 h, 3 days.
export function ago(sec) {
  if (sec < 60) return `${Math.floor(sec)} s`;
  if (sec < 3600) return `${Math.floor(sec / 60)} min`;
  if (sec < 86400) return `${Math.floor(sec / 3600)} h`;
  const days = Math.floor(sec / 86400);
  return `${days} ${days === 1 ? 'day' : 'days'}`;
}

// How long the clock has run: 2 days 3 h, 3 h 4 min, 5 min, 40 s.
export function duration(sec) {
  if (sec == null) return '---';
  const d = Math.floor(sec / 86400);
  const h = Math.floor((sec % 86400) / 3600);
  const m = Math.floor((sec % 3600) / 60);
  if (d) return `${d} ${d === 1 ? 'day' : 'days'} ${h} h`;
  if (h) return `${h} h ${m} min`;
  if (m) return `${m} min`;
  return `${sec} s`;
}

// Where the time came from, in plain words.
export const SOURCES = { gps: 'GPS', ntp: 'Internet (NTP)', phone: 'This phone', test: 'Test time' };

// The source with how long ago it set the clock: "GPS, 3 s ago".
export function sourceText(src, sec) {
  if (!SOURCES[src]) return 'No time yet';
  return sec >= 0 ? `${SOURCES[src]}, ${ago(sec)} ago` : SOURCES[src];
}

// The next alarm: "06:30 tomorrow", "06:30 Friday", or None.
export function alarmText(alarm, h24, today) {
  if (!alarm) return 'None';
  const at = hm(alarm.h, alarm.m, h24);
  if (alarm.days === 0) return `${at} today`;
  if (alarm.days === 1) return `${at} tomorrow`;
  const day = WEEKDAY.format(new Date(today.getTime() + alarm.days * 86400000));
  return `${at} ${alarm.days >= 7 ? 'next ' : ''}${day}`;
}

// The days of the week, Monday first, as the page shows them. The clock
// keeps them as bits, Sunday first: Sunday 1, Monday 2 ... Saturday 64.
export const DAYS = ['Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat', 'Sun'];
export const dayBit = (i) => (i < 6 ? 2 << i : 1);
export const EVERY_DAY = 127;

// The days an alarm rings, in words: Every day, Weekend, Mon to Fri, or
// Mon, Thu. Three or more days in a row are written as "from to".
export function daysText(bits) {
  if (bits === EVERY_DAY) return 'Every day';
  if (bits === 65) return 'Weekend';
  const parts = [];
  for (let i = 0; i < 7; i++) {
    if (!(bits & dayBit(i))) continue;
    let j = i;
    while (j < 6 && bits & dayBit(j + 1)) j++;
    if (j - i >= 2) parts.push(`${DAYS[i]} to ${DAYS[j]}`);
    else for (let k = i; k <= j; k++) parts.push(DAYS[k]);
    i = j;
  }
  return parts.join(', ') || 'No days';
}

export const MONTHS = ['January', 'February', 'March', 'April', 'May', 'June', 'July', 'August', 'September', 'October', 'November', 'December'];

// 1st, 2nd, 3rd, 4th ... 11th, 12th, 13th ... 21st.
export function nth(n) {
  const end = n % 10;
  const teen = n % 100 >= 11 && n % 100 <= 13;
  return `${n}${teen || end > 3 || end === 0 ? 'th' : ['st', 'nd', 'rd'][end - 1]}`;
}

// When a reminder falls, in words: "25 December every year at 09:00",
// "1st of every month at 10:00", "15 March 2027 at 16:30" or
// "Mon, Thu at 18:00".
export function whenText(r, h24) {
  const at = `at ${hm(r.h, r.m, h24)}`;
  const date = `${r.day} ${MONTHS[r.month - 1]}`;
  if (r.repeat === 'yearly') return `${date} every year ${at}`;
  if (r.repeat === 'monthly') return `${nth(r.day)} of every month ${at}`;
  if (r.repeat === 'once') return `${date} ${r.year} ${at}`;
  return `${daysText(r.days)} ${at}`;
}

// The offset from UTC: UTC +5:30, UTC -4, UTC.
export function offsetText(off) {
  if (!off) return 'UTC';
  const m = Math.round(Math.abs(off) / 60);
  return `UTC ${off < 0 ? '-' : '+'}${Math.floor(m / 60)}${m % 60 ? `:${two(m % 60)}` : ''}`;
}

// Free memory in KB.
export const kb = (bytes) => (bytes == null ? '---' : `${Math.round(bytes / 1024)} KB`);

// A size in KB under 1 MB, else in MB with up to 2 decimals: 4 MB, 1.09 MB.
export const size = (bytes) => (bytes == null ? '---' : bytes < 1048576 ? kb(bytes) : `${+(bytes / 1048576).toFixed(2)} MB`);

// A count with commas: 123,456.
export const count = (n) => (n == null ? '---' : n.toLocaleString('en-US'));

// The D1 mini's pin names, by GPIO number. A0 is 17.
const D1_PINS = { 16: 'D0', 5: 'D1', 4: 'D2', 0: 'D3', 2: 'D4', 14: 'D5', 12: 'D6', 13: 'D7', 15: 'D8', 3: 'RX', 1: 'TX', 17: 'A0' };

// A pin as GPIO 4, with its name on the D1 mini: GPIO 4 (D2). -1 is a pin
// the build does not use.
export function pinText(gpio, board) {
  if (gpio == null || gpio < 0) return 'Not used';
  const name = board === 'd1_mini' && D1_PINS[gpio];
  return name ? `GPIO ${gpio} (${name})` : `GPIO ${gpio}`;
}

// The PlatformIO board names, in words.
export const BOARDS = {
  esp32dev: 'ESP32 dev board',
  lolin_s2_mini: 'LOLIN S2 mini',
  esp32s3: 'ESP32-S3',
  esp32s3_usb: 'ESP32-S3 super mini or zero',
  esp32c3: 'ESP32-C3',
  esp32c6: 'ESP32-C6',
  d1_mini: 'D1 mini (ESP8266)',
};

// What the Wi-Fi is doing, in words.
export const WIFI = {
  off: 'Off',
  joining: 'Joining',
  online: 'Online',
  hotspot: 'Setup hotspot open',
  retrying: 'Trying again',
};

// The Wi-Fi signal as 1 to 4 bars: one more above -80, -70 and -60 dBm.
export const bars = (rssi) => 1 + [-80, -70, -60].filter((dbm) => rssi > dbm).length;

// The welcome text as the clock keeps it: printable ASCII only. Curly
// quotes, primes, dashes, the minus sign, the no-break space and the ellipsis
// become their ASCII forms, and any other character is dropped. At most 32
// characters. The firmware keeps the same list in Message.cpp.
export const WELCOME_MAX = 32;
const ASCII = [
  [/\u00A0/g, ' '],
  [/[\u2018\u2019\u201A\u201B\u2032]/g, "'"],
  [/[\u201C\u201D\u201E\u201F\u2033]/g, '"'],
  [/[\u2010-\u2015\u2212]/g, '-'],
  [/\u2026/g, '...'],
];
export function welcomeText(text) {
  let t = text;
  for (const [from, to] of ASCII) t = t.replace(from, to);
  return t.replace(/[^\x20-\x7E]/g, '').slice(0, WELCOME_MAX);
}
