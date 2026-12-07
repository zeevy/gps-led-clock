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

// The offset from UTC: UTC +5:30, UTC -4, UTC.
export function offsetText(off) {
  if (!off) return 'UTC';
  const m = Math.round(Math.abs(off) / 60);
  return `UTC ${off < 0 ? '-' : '+'}${Math.floor(m / 60)}${m % 60 ? `:${two(m % 60)}` : ''}`;
}

// Free memory in KB.
export const kb = (bytes) => (bytes == null ? '---' : `${Math.round(bytes / 1024)} KB`);

// The PlatformIO board names, in words.
export const BOARDS = {
  esp32dev: 'ESP32 dev board',
  lolin_s2_mini: 'LOLIN S2 mini',
  esp32s3: 'ESP32-S3',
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
// characters. The firmware keeps the same list in WebForm.cpp.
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
