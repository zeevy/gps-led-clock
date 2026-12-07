// The clock the page's tests run against: the sample answers in mock/, the
// state over the live socket as an ESP32 board sends it, and the changes the
// page posts.
import fs from 'node:fs';

// A sample answer from mock/, such as sample('state').
export const sample = (name) => JSON.parse(fs.readFileSync(new URL(`../mock/${name}.json`, import.meta.url)));

// The body of the next POST to a route, as an object of its fields.
export function nextPost(page, path) {
  return page
    .waitForRequest((r) => r.method() === 'POST' && new URL(r.url()).pathname === path)
    .then((r) => Object.fromEntries(new URLSearchParams(r.postData() ?? '')));
}

// Every POST to a route, as objects of their fields, in the order sent.
export function allPosts(page, path) {
  const posts = [];
  page.on('request', (r) => {
    if (r.method() === 'POST' && new URL(r.url()).pathname === path) posts.push(Object.fromEntries(new URLSearchParams(r.postData() ?? '')));
  });
  return posts;
}

// The sample state, changed by `change`, for every read of /api/state, with
// the time held where it is. set(more) changes it again for the next reads.
export async function clockState(page, change) {
  let now = sample('state');
  change?.(now);
  await page.route('**/api/state', (route) => route.fulfill({ json: now }));
  return {
    set(more) {
      now = structuredClone(now);
      more(now);
    },
  };
}

// The settings the clock answers, the sample changed by `change`.
export async function clockSettings(page, change) {
  const now = sample('settings');
  change?.(now);
  await page.route('**/api/settings', (route) => (route.request().method() === 'GET' ? route.fulfill({ json: now }) : route.fallback()));
}

// An ESP32 clock: the state says "live": true, and each socket the page
// opens gets the state at once. push(more) changes it and sends it again.
// `sockets` holds each socket the page opened.
export async function liveClock(page, change) {
  let now = sample('state');
  now.live = true;
  change?.(now);
  const sockets = [];
  await page.route('**/api/state', (route) => route.fulfill({ json: now }));
  await page.routeWebSocket('**/api/live', (ws) => {
    sockets.push(ws);
    ws.send(JSON.stringify(now));
  });
  return {
    sockets,
    push(more) {
      now = structuredClone(now);
      more?.(now);
      for (const ws of sockets) ws.send(JSON.stringify(now));
    },
  };
}

// Counts the page's reads of a route, the sockets it opens and the ones that
// closed, in the page itself, so a count taken straight after the page's
// clock moves is exact. Gives a function that reads { reads, sockets,
// closed }.
export async function countCalls(page, path = '/api/state') {
  await page.addInitScript((path) => {
    window.calls = { reads: 0, sockets: 0, closed: 0 };
    const get = window.fetch;
    window.fetch = (url, ...rest) => {
      if (url === path) window.calls.reads++;
      return get(url, ...rest);
    };
    // Only the clock's socket. The dev server has one of its own.
    const Socket = window.WebSocket;
    window.WebSocket = class extends Socket {
      constructor(url, ...rest) {
        super(url, ...rest);
        if (!String(url).includes('/api/live')) return;
        window.calls.sockets++;
        this.addEventListener('close', () => window.calls.closed++);
      }
    };
  }, path);
  return () => page.evaluate(() => ({ ...window.calls }));
}

// Stops the page's clock before the page opens. Its timers, such as the
// 1 s read and the socket's waits, then run only as the test moves the
// clock on with page.clock.runFor, by exactly that much.
export async function stopClock(page) {
  await page.clock.install({ time: new Date('2025-12-07T10:00:00Z') });
  await page.clock.pauseAt(new Date('2025-12-07T10:00:01Z'));
}

// Moves the stopped clock on by `ms`, which is when the next read is due,
// and waits for its answer. The next read is timed from that answer, so
// moving the clock on by more at once would bring only one read.
export async function nextRead(page, ms = 1000) {
  const answered = page.waitForResponse((r) => new URL(r.url()).pathname === '/api/state');
  await page.clock.runFor(ms);
  await answered;
  // One more call into the page, so it has taken the answer.
  await page.evaluate(() => {});
}

export const phone = (testInfo) => testInfo.project.name === 'phone';

// A card on the screen, by its title.
export const card = (page, title) => page.locator('main section').filter({ has: page.getByRole('heading', { name: title, exact: true }) });
