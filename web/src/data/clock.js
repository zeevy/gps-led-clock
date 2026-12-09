// Every call to the clock goes through this file, so the way the page gets
// its data can change in one place.
import { signal } from '@preact/signals';
import { duration } from './format.js';

// The last /api/state, or null before the first answer.
export const state = signal(null);
// 'ok', 'slow' (an answer is late), or 'lost' (the clock stopped answering).
export const link = signal('ok');
// Signed in with the PIN. null until /api/session answers. A change the
// clock refused for the PIN sets it false.
export const signedIn = signal(null);
// True while the PIN dialog should be open: the owner asked for it, or the
// clock refused a change for want of the PIN.
export const pinAsked = signal(false);

// The D1 mini has no socket, so the page reads the state once a second. The
// ESP32 boards send it over the socket twice a second. Reading it is the
// fallback while the socket is not open.
const POLL_MS = 1000;
// A new socket 5 s after one closed. After one that never opened, twice as
// long each time, up to 60 s.
const LIVE_RETRY_MS = 5000;
const LIVE_RETRY_MAX_MS = 60000;
// The clock sends a state every 500 ms. A socket quiet for longer than this
// has lost the clock: it restarted or left the Wi-Fi without closing it.
const SILENCE_MS = 5000;
const TIMEOUT_MS = 10000;

// Asks the clock and reads its whole answer, within TIMEOUT_MS. When it does
// not answer, says so in plain words. The browser's own, such as "Failed to
// fetch", mean nothing to a person.
async function call(path, init = {}) {
  const ctrl = new AbortController();
  const timer = setTimeout(() => ctrl.abort(), TIMEOUT_MS);
  try {
    const res = await fetch(path, { credentials: 'same-origin', ...init, signal: ctrl.signal });
    return { res, text: await res.text() };
  } catch {
    throw new Error('The clock did not answer.');
  } finally {
    clearTimeout(timer);
  }
}

// A refusal as an error: the clock's own words, or its status when it gave
// none.
const refusal = (res, words) => Object.assign(new Error(words || `The clock refused it (${res.status}).`), { status: res.status });

// GET a route and parse it as JSON. Throws on an answer that is not 2xx.
export async function getJson(path) {
  const { res, text } = await call(path);
  if (!res.ok) throw refusal(res, text.trim());
  return JSON.parse(text);
}

// POST form fields, as every change takes them. Resolves to the clock's
// plain text answer. Throws with that answer, and the status, when it
// refuses. A refusal for the PIN signs the page out and opens the PIN
// dialog.
export async function post(path, fields = {}) {
  const { res, text } = await call(path, { method: 'POST', body: new URLSearchParams(fields) });
  const words = text.trim();
  if (res.status === 403) {
    signedIn.value = false;
    pinAsked.value = true;
  }
  if (!res.ok) throw refusal(res, words);
  return words;
}

// Asks whether this browser is signed in. The session cookie is out of the
// page's reach, so the clock has a route for it. Resolves to the answer.
export async function checkSignIn() {
  try {
    signedIn.value = !!(await getJson('/api/session')).in;
  } catch {
    // Not known while the clock does not answer.
  }
  return signedIn.value;
}

// The firmware upload can take a minute on a slow Wi-Fi. The clock gives up
// after 2 minutes.
const UPLOAD_MS = 150000;

// Sends a firmware file, and tells its progress from 0 to 1. The ESP32
// boards take the file as the body. The D1 mini takes it as a form, the one
// way its server reads a file. Resolves to the clock's words. Throws as post
// does.
export function upload(path, file, asForm, progress) {
  return new Promise((resolve, reject) => {
    const xhr = new XMLHttpRequest();
    xhr.open('POST', path);
    xhr.timeout = UPLOAD_MS;
    xhr.upload.onprogress = (e) => e.lengthComputable && progress(e.loaded / e.total);
    xhr.onload = () => {
      const words = xhr.responseText.trim();
      if (xhr.status === 403) {
        signedIn.value = false;
        pinAsked.value = true;
      }
      if (xhr.status >= 200 && xhr.status < 300) resolve(words);
      else reject(Object.assign(new Error(words || `The clock refused it (${xhr.status}).`), { status: xhr.status }));
    };
    // The clock closes the connection when it refuses the file part way. It
    // still runs the old firmware then.
    xhr.onerror = xhr.ontimeout = () => reject(new Error('The upload stopped. The clock still runs its old firmware.'));
    if (asForm) {
      const form = new FormData();
      form.append('file', file, file.name);
      xhr.send(form);
    } else {
      xhr.setRequestHeader('Content-Type', 'application/octet-stream');
      xhr.send(file);
    }
  });
}

// After 5 wrong PINs the clock waits a while, longer each time, and says
// how long. The error for that answer.
function tooMany(res, text) {
  const wait = res.headers.get('Retry-After');
  // Up to whole minutes, so "Try again in 2 min" is not too early
  const sec = Number(wait);
  const shown = sec >= 60 ? Math.ceil(sec / 60) * 60 : sec;
  return new Error(wait ? `Too many wrong PINs. Try again in ${duration(shown)}.` : text.trim() || 'Too many wrong PINs. Try again later.');
}

// Signs in with the PIN. Resolves on success. Throws with the clock's
// reason.
export async function signIn(pin) {
  const { res, text } = await call('/api/auth', { method: 'POST', body: new URLSearchParams({ pin }) });
  if (res.status === 429) throw tooMany(res, text);
  if (!res.ok) throw refusal(res, text.trim());
  signedIn.value = true;
}

// Changes the PIN, with the old one. A new PIN signs every browser out.
// Resolves to the clock's words. Throws with the clock's reason. A wrong old
// PIN is a 403 too, and counts as a wrong PIN for signing in. So after a 403
// the page asks whether it is still signed in, and opens the PIN dialog only
// when it is not.
export async function changePin(old, pin) {
  const { res, text } = await call('/api/pin', { method: 'POST', body: new URLSearchParams({ old, pin }) });
  if (res.status === 429) throw tooMany(res, text);
  if (res.status === 403 && !(await checkSignIn())) pinAsked.value = true;
  if (!res.ok) throw refusal(res, text.trim());
  signedIn.value = false;
  return text.trim();
}

let running = false; // the page is in view
let open = false; // a read of the state is waiting for its answer
let again = false; // read again as soon as the open read ends
let timer = null;
let socket = null; // the live socket, while one is open or opening
let retry = null; // the wait before the next socket
let retryMs = LIVE_RETRY_MS;
let silence = null;
// When the state shown was had, as performance.now, which a clock set back
// does not move. A read that started before a state the socket brought
// answers with an older one, and is dropped.
let newest = -Infinity;

const now = () => performance.now();
const live = () => socket?.readyState === WebSocket.OPEN;

// Seconds since the state shown came, so the page can tick the time on
// between states.
export const sinceState = () => Math.max(0, (now() - newest) / 1000);

// A state from the clock, had at `at`. One with no time field, as from a
// firmware that changed its shape, is dropped: no screen can draw it. A
// state that says the board has the socket opens it.
function take(s, at) {
  if (typeof s?.utc !== 'number' || at < newest) return;
  newest = at;
  state.value = s;
  if (s.live && running && !socket && !retry) openLive();
}

// Reads the state now, as after a change, rather than at the next tick.
// While the socket is open nothing is read.
async function poll() {
  if (live()) return;
  if (open) {
    again = true;
    return;
  }
  open = true;
  clearTimeout(timer);
  const started = now();
  try {
    take(await getJson('/api/state'), started);
    link.value = now() - started > 3000 ? 'slow' : 'ok';
  } catch {
    link.value = 'lost';
  }
  open = false;
  if (running && !live()) timer = setTimeout(poll, again ? 0 : POLL_MS);
  again = false;
}

// The live state: while the socket is open the clock sends its state and
// nothing is read. Reading takes over when it closes or goes quiet.
function openLive() {
  clearTimeout(retry);
  retry = null;
  if (!running || socket || !state.peek()?.live) return;
  const ws = new WebSocket(`${location.protocol === 'https:' ? 'wss' : 'ws'}://${location.host}/api/live`);
  let opened = false;
  const heard = () => {
    clearTimeout(silence);
    silence = setTimeout(() => ended(ws, opened), SILENCE_MS);
  };
  socket = ws;
  // Timed from now, so a socket that hangs while it connects is closed too.
  heard();
  ws.onopen = () => {
    opened = true;
    retryMs = LIVE_RETRY_MS;
    clearTimeout(timer);
    link.value = 'ok';
    heard();
  };
  ws.onmessage = (e) => {
    heard();
    try {
      take(JSON.parse(e.data), now());
      link.value = 'ok';
    } catch {
      // Not a state: nothing else is sent on this socket.
    }
  };
  ws.onclose = () => ended(ws, opened);
}

function ended(ws, opened) {
  if (socket !== ws) return;
  socket = null;
  clearTimeout(silence);
  ws.close();
  if (!running) return;
  // Reading takes over at once after a socket that was open. While a socket
  // only tried to open, the reads went on all the time.
  if (opened) poll();
  if (!opened) retryMs = Math.min(retryMs * 2, LIVE_RETRY_MAX_MS);
  retry = setTimeout(openLive, opened ? LIVE_RETRY_MS : retryMs);
}

function closeLive() {
  clearTimeout(retry);
  retry = null;
  clearTimeout(silence);
  const ws = socket;
  socket = null;
  ws?.close();
}

let queue = Promise.resolve();

// Sends a change, after any sent before it, so taps reach the clock in the
// order they were made. The state is read again after it, unless the socket
// brings it anyway. Resolves to the clock's words. Throws as post does.
export function change(path, fields) {
  const sent = queue.then(async () => {
    try {
      return await post(path, fields);
    } finally {
      poll();
    }
  });
  queue = sent.catch(() => {});
  return sent;
}

// The page comes into view: the state is read at once, and a board with the
// socket opens it.
function resume() {
  retryMs = LIVE_RETRY_MS;
  poll();
  openLive();
}

// The state while the page is in view. A hidden tab asks nothing of the
// clock and holds no socket.
export function startLive() {
  if (running) return;
  running = true;
  resume();
  checkSignIn();
  document.addEventListener('visibilitychange', () => {
    running = !document.hidden;
    clearTimeout(timer);
    if (running) resume();
    else closeLive();
  });
}
