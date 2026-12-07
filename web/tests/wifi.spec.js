// Wi-Fi: how the clock is connected, a scan, the network list, and joining
// a network with or without a password.
import { expect, test } from '@playwright/test';
import { card, clockState, nextPost, sample } from './clock.js';

// The Wi-Fi answer, the sample changed by `change`.
async function wifiAnswer(page, change) {
  const now = sample('wifi');
  change?.(now);
  await page.route('**/api/wifi', (route) => (route.request().method() === 'GET' ? route.fulfill({ json: now }) : route.fallback()));
}

async function open(page, change) {
  await clockState(page);
  await wifiAnswer(page, change);
  await page.goto('/#wifi');
  await expect(card(page, 'Join a network')).toBeVisible();
}

test('the status: saved network, state, address, link by name and signal', async ({ page }) => {
  await open(page);
  const status = card(page, 'Wi-Fi');
  await expect(status).toContainText('HomeSaved network, online');
  await expect(status).toContainText('Address192.168.1.23');
  await expect(status).toContainText('Signal-61 dBm');
  await expect(status.getByRole('link', { name: 'http://gps-clock-1a2b.local' })).toHaveAttribute('href', 'http://gps-clock-1a2b.local');
  await expect(status.getByRole('img', { name: 'Signal 3 of 4 bars, -61 dBm' })).toBeVisible();
});

test('the networks found, with their signal and a lock on the ones with a password', async ({ page }) => {
  await open(page);
  const list = page.getByRole('list', { name: 'Networks' });
  await expect(list.getByRole('button')).toHaveText([/^Home/, /^Home-5G/, /^Cafe/]);
  const home = list.getByRole('button', { name: 'Home, needs a password, signal 4 of 4' });
  const cafe = list.getByRole('button', { name: 'Cafe, open, signal 1 of 4' });
  await expect(home.locator('svg[role="img"]')).toHaveAttribute('aria-label', 'Signal 4 of 4 bars, -58 dBm');
  await expect(home).not.toContainText('Open');
  await expect(cafe.locator('svg[role="img"]')).toHaveAttribute('aria-label', 'Signal 1 of 4 bars, -80 dBm');
  await expect(cafe).toContainText('Open');
});

test('Scan starts a scan and reads the list until it is done', async ({ page }) => {
  await clockState(page);
  let answer = sample('wifi');
  await page.route('**/api/wifi', (route) => route.fulfill({ json: answer }));
  await page.route('**/api/wifi/scan', (route) => {
    answer = { ...answer, scan: 'busy' };
    return route.fulfill({ contentType: 'text/plain', body: 'Scanning.' });
  });
  await page.goto('/#wifi');
  const sent = nextPost(page, '/api/wifi/scan');
  await page.getByRole('button', { name: 'Scan' }).click();
  await sent;
  await expect(page.getByText('Looking for networks...')).toBeVisible();
  answer = { ...answer, scan: 'done', nets: [{ ssid: 'Office', rssi: -50, lock: true }] };
  await expect(page.getByRole('list', { name: 'Networks' }).getByRole('button')).toHaveText(['Office']);
  await expect(page.getByText('Looking for networks...')).toHaveCount(0);
});

test('no scan yet', async ({ page }) => {
  await open(page, (w) => Object.assign(w, { scan: 'none', nets: [] }));
  await expect(page.getByText('Press Scan to look for networks.')).toBeVisible();
});

test('a scan that found nothing', async ({ page }) => {
  await open(page, (w) => Object.assign(w, { scan: 'done', nets: [] }));
  await expect(page.getByText('No networks found.')).toBeVisible();
});

test('the saved name with no password typed keeps the saved password: only the name is sent', async ({ page }) => {
  await open(page);
  const name = page.getByLabel('Network name');
  const pass = page.getByLabel('Password', { exact: true });
  await expect(name).toHaveValue('Home');
  // The saved password never comes to the page.
  await expect(pass).toHaveValue('');
  await expect(pass).toHaveAttribute('type', 'password');
  await expect(pass).toHaveAttribute('placeholder', 'Empty keeps the saved password');
  await page.route('**/api/wifi', (route) => (route.request().method() === 'POST' ? route.fulfill({ contentType: 'text/plain', body: 'Saved. The clock now joins Home.' }) : route.fallback()));
  const sent = nextPost(page, '/api/wifi');
  await page.getByRole('button', { name: 'Save and join' }).click();
  expect(await sent).toEqual({ ssid: 'Home' });
  await expect(page.getByRole('status').filter({ hasText: 'Saved. The clock now joins Home.' })).toBeVisible();
  await expect(page.getByText('This page may lose the clock when it does.')).toBeVisible();
});

test('a tap on a network takes its name, and a typed password is sent with it', async ({ page }) => {
  await open(page);
  await page.route('**/api/wifi', (route) => (route.request().method() === 'POST' ? route.fulfill({ contentType: 'text/plain', body: 'Saved. The clock now joins Cafe.' }) : route.fallback()));
  await page.getByRole('list', { name: 'Networks' }).getByRole('button', { name: /^Cafe/ }).click();
  await expect(page.getByLabel('Network name')).toHaveValue('Cafe');
  await expect(page.getByLabel('Password', { exact: true })).toBeFocused();
  await expect(page.getByLabel('Password', { exact: true })).toHaveAttribute('placeholder', 'Leave empty for an open network');
  let sent = nextPost(page, '/api/wifi');
  await page.getByRole('button', { name: 'Save and join' }).click();
  expect(await sent).toEqual({ ssid: 'Cafe' });
  await expect(page.getByRole('status').filter({ hasText: 'Saved. The clock now joins Cafe.' })).toBeVisible();
  await page.getByLabel('Network name').fill('Office');
  await page.getByLabel('Password', { exact: true }).fill('secret pass');
  sent = nextPost(page, '/api/wifi');
  await page.getByRole('button', { name: 'Save and join' }).click();
  expect(await sent).toEqual({ ssid: 'Office', pass: 'secret pass' });
  // The password goes once sent.
  await expect(page.getByLabel('Password', { exact: true })).toHaveValue('');
});

test("an empty name is not sent, and the clock's refusal shows", async ({ page }) => {
  await open(page);
  await page.getByLabel('Network name').fill('');
  await page.getByRole('button', { name: 'Save and join' }).click();
  await expect(page.getByText('Type the network name.')).toBeVisible();
  await page.route('**/api/wifi', (route) => (route.request().method() === 'POST' ? route.fulfill({ status: 400, contentType: 'text/plain', body: 'A password is 8 to 63 characters.' }) : route.fallback()));
  await page.getByLabel('Network name').fill('Office');
  await page.getByLabel('Password', { exact: true }).fill('short');
  await page.getByRole('button', { name: 'Save and join' }).click();
  await expect(page.getByRole('status').filter({ hasText: 'A password is 8 to 63 characters.' })).toBeVisible();
});

test('a clock with no network saved and its Wi-Fi joining', async ({ page }) => {
  await clockState(page, (s) => Object.assign(s, { wifi: 'joining', rssi: 0, ip: '' }));
  await wifiAnswer(page, (w) => Object.assign(w, { ssid: '', state: 'joining', ip: '', rssi: 0 }));
  await page.goto('/#wifi');
  const status = card(page, 'Wi-Fi');
  await expect(status).toContainText('No network saved');
  await expect(status).toContainText('No network savedJoining');
  await expect(status).toContainText('AddressNone');
  await expect(page.getByLabel('Network name')).toHaveValue('');
  await expect(page.getByLabel('Password', { exact: true })).toHaveAttribute('placeholder', 'Leave empty for an open network');
});

test('on a phone a long saved name with no spaces wraps inside the card', async ({ page }) => {
  await page.setViewportSize({ width: 360, height: 800 });
  const name = 'NETGEAR_LivingRoom_Extender_5G';
  await open(page, (w) => Object.assign(w, { ssid: name }));
  const title = card(page, 'Wi-Fi').getByText(name, { exact: true });
  await expect(title).toBeVisible();
  expect(await title.evaluate((e) => e.scrollWidth <= e.clientWidth)).toBe(true);
});
