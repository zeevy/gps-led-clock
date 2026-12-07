// Home: the LED display, the time and where it came from, the GPS, the next
// alarm, the Wi-Fi line, and setting the time from the phone.
import { expect, test } from '@playwright/test';
import { card, clockState, nextPost, phone, sample, stopClock } from './clock.js';

// How many LEDs a frame lights.
const litIn = (frame) => [...frame].reduce((n, h) => n + [...parseInt(h, 16).toString(2)].filter((b) => b === '1').length, 0);

test('draws the display from the frame, as round LEDs, dimmer when the brightness is low', async ({ page }) => {
  const live = await clockState(page);
  await page.goto('/');
  const display = page.getByRole('img', { name: /The clock's display/ });
  await expect(display).toHaveAccessibleName("The clock's display, brightness 10 of 15");
  await expect(display).toHaveAttribute('data-lit', String(litIn(sample('state').frame)));
  // 32 by 8, so four times as wide as tall.
  const box = await display.boundingBox();
  expect(box.width / box.height).toBeCloseTo(4, 1);
  const bright = await display.locator('g').getAttribute('opacity');
  live.set((s) => Object.assign(s, { bri: 1, frame: 'ffffffff' + '0'.repeat(56) }));
  await expect(display).toHaveAccessibleName("The clock's display, brightness 1 of 15");
  await expect(display).toHaveAttribute('data-lit', '32');
  expect(Number(await display.locator('g').getAttribute('opacity'))).toBeLessThan(Number(bright));
});

test('the display fills the card on a phone, and the time sits beside it on a laptop', async ({ page }, testInfo) => {
  await clockState(page);
  await page.goto('/');
  const display = page.getByRole('img', { name: /The clock's display/ });
  const cardBox = await page.locator('main section').first().boundingBox();
  const box = await display.boundingBox();
  const time = await page.getByLabel('Time', { exact: true }).boundingBox();
  if (phone(testInfo)) {
    expect(box.width).toBeGreaterThan(cardBox.width * 0.85);
    expect(time.y).toBeGreaterThan(box.y + box.height);
  } else {
    expect(box.width).toBeGreaterThan(cardBox.width * 0.5);
    expect(time.x).toBeGreaterThan(box.x + box.width);
  }
});

test('shows the local time and date from utc and off, where the time came from, and ticks between states', async ({ page }) => {
  await stopClock(page);
  // The first read answers, the next ones wait, so only the page's own
  // ticking moves the time.
  let reads = 0;
  await page.route('**/api/state', (route) => (reads++ === 0 ? route.fulfill({ json: sample('state') }) : undefined));
  await page.goto('/');
  await expect(page.getByLabel('Time', { exact: true })).toHaveText('15:30:00');
  await expect(page.getByLabel('Date')).toHaveText(/Sunday,? 7 December 2025/);
  await expect(page.getByLabel('Time from')).toHaveText('GPS, 3 s ago');
  await page.clock.runFor(1000);
  await expect(page.getByLabel('Time', { exact: true })).toHaveText('15:30:01');
  await expect(page.getByLabel('Time from')).toHaveText('GPS, 4 s ago');
  await page.clock.runFor(1000);
  await expect(page.getByLabel('Time', { exact: true })).toHaveText('15:30:02');
});

test('a 12 hour clock face, and each source in words', async ({ page }) => {
  const live = await clockState(page, (s) => Object.assign(s, { h24: false }));
  await page.goto('/');
  await expect(page.getByLabel('Time', { exact: true })).toHaveText(/^3:30:0\d PM$/);
  for (const [src, ago, words] of [
    ['ntp', 600, /^Internet \(NTP\), 10 min ago$/],
    ['phone', 7200, /^This phone, 2 h ago$/],
    ['test', 5, /^Test time, [56] s ago$/],
    ['none', -1, /^No time yet$/],
  ]) {
    live.set((s) => Object.assign(s, { src, ago }));
    await expect(page.getByLabel('Time from')).toHaveText(words);
  }
  live.set((s) => Object.assign(s, { utc: 0 }));
  await expect(page.getByLabel('Time', { exact: true })).toHaveText('--:--:--');
  await expect(page.getByLabel('Date')).toHaveText('Date not known yet');
});

test('Set from phone shows only while the time is from nowhere or from a phone, and sends the phone time', async ({ page }) => {
  const live = await clockState(page);
  await page.goto('/');
  const button = page.getByRole('button', { name: 'Set from phone' });
  for (const [src, words] of [
    ['gps', /^GPS/],
    ['ntp', /^Internet/],
    ['test', /^Test time/],
  ]) {
    live.set((s) => Object.assign(s, { src }));
    await expect(page.getByLabel('Time from')).toHaveText(words);
    await expect(button).toHaveCount(0);
  }
  for (const src of ['none', 'phone']) {
    live.set((s) => Object.assign(s, { src, ago: src === 'none' ? -1 : 2 }));
    await expect(button).toBeVisible();
  }
  await page.route('**/api/time', (route) => route.fulfill({ body: 'Time set.' }));
  const before = Date.now();
  const sent = nextPost(page, '/api/time');
  await button.click();
  const { t } = await sent;
  expect(Number(t)).toBeGreaterThanOrEqual(before - 5000);
  expect(Number(t)).toBeLessThanOrEqual(Date.now() + 5000);
  await expect(page.getByRole('status').filter({ hasText: 'Time set.' })).toBeVisible();
});

test('the GPS card: data, satellites seen and used, and the fix', async ({ page }) => {
  const live = await clockState(page);
  await page.goto('/');
  const gps = card(page, 'GPS');
  await expect(gps).toContainText('Sending data');
  await expect(gps).toContainText('Satellites seen11');
  await expect(gps).toContainText('Satellites used4');
  await expect(gps.getByText('Fix', { exact: true })).toBeVisible();
  live.set((s) => (s.gps = { data: false, seen: 0, used: 0, fix: false }));
  await expect(gps).toContainText('No data');
  await expect(gps.getByText('No fix', { exact: true })).toBeVisible();
  await expect(gps).toContainText('Position fixNo');
});

test('the next alarm, and ringing or snoozed', async ({ page }) => {
  const live = await clockState(page);
  await page.goto('/');
  const alarm = page.getByLabel('Next alarm');
  await expect(alarm).toHaveText('06:30 tomorrow');
  live.set((s) => (s.alarm = { h: 7, m: 5, days: 0 }));
  await expect(alarm).toHaveText('07:05 today');
  // 7 December 2025 is a Sunday.
  live.set((s) => (s.alarm = { h: 7, m: 5, days: 3 }));
  await expect(alarm).toHaveText('07:05 Wednesday');
  live.set((s) => (s.alarm = null));
  await expect(alarm).toHaveText('None');
  live.set((s) => Object.assign(s, { alarm: { h: 6, m: 30, days: 0 }, ring: 'ringing' }));
  await expect(card(page, 'Next alarm').getByText('Ringing')).toBeVisible();
  live.set((s) => (s.ring = 'snoozed'));
  await expect(card(page, 'Next alarm').getByText('Snoozed')).toBeVisible();
});

test('a tap on the next alarm opens Alarms', async ({ page }) => {
  await clockState(page);
  await page.goto('/');
  await card(page, 'Next alarm').getByRole('link').click();
  await expect(page).toHaveURL(/#alarms$/);
  await expect(page.getByRole('heading', { level: 1 })).toHaveText('Alarms');
  await expect(card(page, 'Alarms')).toBeVisible();
});

test('the Wi-Fi in one line: state, signal and address, and a tap opens Wi-Fi', async ({ page }) => {
  const live = await clockState(page);
  await page.goto('/');
  const line = page.getByRole('link', { name: 'Wi-Fi', exact: true }).filter({ hasText: 'Address' });
  await expect(line).toContainText('Wi-Fi: Online');
  await expect(line).toContainText('Signal -61 dBm');
  await expect(line).toContainText('Address 192.168.1.23');
  await expect(line.getByRole('img', { name: 'Signal 3 of 4 bars, -61 dBm' })).toBeVisible();
  live.set((s) => Object.assign(s, { wifi: 'off', rssi: 0, ip: '' }));
  const off = page.getByRole('link', { name: 'Wi-Fi', exact: true }).filter({ hasText: 'Wi-Fi: Off' });
  await expect(off).not.toContainText('Address');
  await expect(off).not.toContainText('Signal');
  await off.click();
  await expect(page).toHaveURL(/#wifi$/);
});
