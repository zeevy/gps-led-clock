// How the page gets the state: a D1 mini is read once a second and has no
// socket, an ESP32 board sends it over the socket, a refused socket leaves
// the reads going, and a hidden tab asks nothing.
import { expect, test } from '@playwright/test';
import { clockState, countCalls, liveClock, nextRead, stopClock } from './clock.js';

const firstState = (page) => expect(page.getByLabel('Time', { exact: true })).toBeVisible();

test('a D1 mini: the state is read once a second, and no socket is opened', async ({ page }) => {
  await stopClock(page);
  const calls = await countCalls(page);
  await clockState(page, (s) => Object.assign(s, { board: 'd1_mini', live: false }));
  await page.goto('/');
  await firstState(page);
  expect((await calls()).reads).toBe(1);
  await page.clock.runFor(999);
  expect((await calls()).reads).toBe(1);
  await nextRead(page, 1);
  expect((await calls()).reads).toBe(2);
  for (let i = 0; i < 5; i++) await nextRead(page);
  expect(await calls()).toEqual({ reads: 7, sockets: 0, closed: 0 });
});

test('an ESP32 board: the socket opens once the state says live, and the reads stop while it is open', async ({ page }) => {
  await stopClock(page);
  const calls = await countCalls(page);
  const live = await liveClock(page);
  await page.goto('/');
  await firstState(page);
  await expect.poll(() => live.sockets.length).toBe(1);
  // The socket is open once the page has had the state the clock sent on it.
  live.push((s) => (s.bri = 3));
  await expect(page.getByRole('img', { name: /The clock's display/ })).toHaveAccessibleName("The clock's display, brightness 3 of 15");
  const before = (await calls()).reads;
  for (let i = 0; i < 4; i++) {
    await page.clock.runFor(1000);
    live.push();
  }
  expect((await calls()).reads).toBe(before);
  // The test's own socket stands in for the page's, so it counts them.
  expect(live.sockets).toHaveLength(1);
});

test('an ESP32 board whose socket is turned away: the state is read once a second all the same', async ({ page }) => {
  await stopClock(page);
  const calls = await countCalls(page);
  // The dev server turns the socket away with 503, as a busy clock does.
  await clockState(page, (s) => (s.live = true));
  await page.goto('/');
  await firstState(page);
  await expect.poll(async () => (await calls()).closed).toBe(1);
  const before = (await calls()).reads;
  for (let i = 0; i < 3; i++) await nextRead(page);
  expect((await calls()).reads).toBe(before + 3);
  // It tries the socket again 10 s after the refusal, and waits longer after
  // each one.
  expect((await calls()).sockets).toBe(1);
  await page.clock.runFor(7000);
  await expect.poll(async () => (await calls()).sockets).toBe(2);
});

test('the socket falls silent: the reads take over', async ({ page }) => {
  await stopClock(page);
  const calls = await countCalls(page);
  const live = await liveClock(page);
  await page.goto('/');
  await firstState(page);
  await expect.poll(() => live.sockets.length).toBe(1);
  live.push((s) => (s.bri = 4));
  await expect(page.getByRole('img', { name: /brightness 4 of 15/ })).toBeVisible();
  const before = (await calls()).reads;
  // Nothing for 5 s: the clock is taken as lost on that socket.
  await page.clock.runFor(5000);
  await expect.poll(async () => (await calls()).reads).toBeGreaterThan(before);
});

test('a hidden tab asks nothing of the clock, and reads at once when it is back', async ({ page }) => {
  await stopClock(page);
  const calls = await countCalls(page);
  await clockState(page);
  await page.goto('/');
  await firstState(page);
  const show = (hidden) =>
    page.evaluate((hidden) => {
      Object.defineProperty(document, 'hidden', { value: hidden, configurable: true });
      document.dispatchEvent(new Event('visibilitychange'));
    }, hidden);
  await show(true);
  const before = (await calls()).reads;
  await page.clock.runFor(5000);
  expect((await calls()).reads).toBe(before);
  await show(false);
  expect((await calls()).reads).toBe(before + 1);
});
