// System: the firmware and the board, the hardware facts and how they are
// read, signed in or not, signing out, a new PIN with the old one, and a
// restart asked first.
import { expect, test } from '@playwright/test';
import { card, clockState, clockSystem, nextPost, stopClock } from './clock.js';

async function open(page, { signed = false, change, facts } = {}) {
  const live = await clockState(page, change);
  const reads = await clockSystem(page, facts);
  await page.route('**/api/session', (route) => route.fulfill({ json: { in: signed } }));
  await page.goto('/#system');
  await expect(card(page, 'Firmware')).toBeVisible();
  return { live, reads };
}

test('the firmware version, the board, the up time and the last start', async ({ page }) => {
  await open(page);
  const fw = card(page, 'Firmware');
  await expect(fw).toContainText('Version v2.1.0');
  await expect(fw).toContainText('ESP32 dev board');
  await expect(fw).toContainText('Boardesp32dev');
  await expect(fw).toContainText('Up for1 day 0 h');
  await expect(fw).toContainText('Last startPower on');
  await expect(fw).toContainText('Arduino core3.3.0');
  await expect(fw).toContainText('SDKv5.5.1');
});

test('the chip, its memory, its sensors and the GPS', async ({ page }) => {
  await open(page);
  const chip = card(page, 'Chip');
  await expect(chip).toContainText('ModelESP32-S3, revision 0.2');
  await expect(chip).toContainText('Processor2 cores at 240 MHz');
  await expect(chip).toContainText('Flash4 MB at 80 MHz');
  await expect(chip).toContainText('PSRAM2 MB');
  await expect(chip).toContainText('Wi-Fi MACAA:BB:CC:DD:EE:FF');
  const memory = card(page, 'Memory');
  await expect(memory.getByRole('progressbar', { name: 'Heap' })).toHaveAttribute('aria-valuenow', '44');
  await expect(memory).toContainText('178 KB free of 320 KB');
  await expect(memory).toContainText('1.99 MB free of 2 MB');
  await expect(memory.getByRole('progressbar', { name: 'Firmware space' })).toHaveAttribute('aria-valuenow', '56');
  await expect(memory).toContainText('1.09 MB of 1.94 MB');
  await expect(memory).toContainText('Lowest free heap146 KB');
  await expect(memory).toContainText('Largest free block107 KB');
  await expect(memory).toContainText('Lowest free loop stack5,376 of 8,192 bytes');
  await expect(memory).toContainText('Failed settings savesNone');
  await expect(memory).not.toContainText('The last settings save failed');
  const sensors = card(page, 'Sensors');
  await expect(sensors).toContainText('Chip temperature41.5 °C');
  await expect(sensors.getByRole('progressbar', { name: 'Light sensor' })).toHaveAttribute('aria-valuenow', '50');
  await expect(sensors).toContainText('512 of 1023');
  const gps = card(page, 'GPS');
  await expect(gps).toContainText('Serial speed9600 baud');
  await expect(gps).toContainText('Satellites4 used of 11 seen');
  await expect(gps).toContainText('Position fixYes');
  await expect(gps).toContainText('Characters read123,456');
  await expect(gps).toContainText('Good sentences1,000');
  await expect(gps).toContainText('Bad checksums2');
  // The pins are on the Hardware screen now
  await card(page, 'Wiring').getByRole('button', { name: 'Open Hardware' }).click();
  await expect(page).toHaveURL(/#hardware$/);
});

test('a D1 mini: no temperature sensor, no PSRAM and no heap size', async ({ page }) => {
  await open(page, {
    change: (s) => Object.assign(s, { board: 'd1_mini', up: 3725 }),
    facts: (h) =>
      Object.assign(h, {
        chip: 'ESP8266EX',
        rev: '',
        cores: 1,
        mhz: 80,
        temp: null,
        psram: 0,
        psramFree: 0,
        heapSize: null,
        heap: 21000,
        heapMin: null,
        light: 300,
      }),
  });
  const fw = card(page, 'Firmware');
  await expect(fw).toContainText('D1 mini (ESP8266)');
  await expect(fw).toContainText('Up for1 h 2 min');
  const chip = card(page, 'Chip');
  await expect(chip).toContainText('ModelESP8266EX');
  await expect(chip).toContainText('Processor1 core at 80 MHz');
  await expect(chip).toContainText('PSRAMNone');
  const memory = card(page, 'Memory');
  await expect(memory.getByRole('progressbar')).toHaveCount(1);
  await expect(memory).toContainText('Free heap21 KB');
  await expect(memory).not.toContainText('Lowest free heap');
  await expect(card(page, 'Sensors')).toContainText('Chip temperatureNo sensor on this chip');
});

test('a settings save that failed: a note while it fails, and the count after', async ({ page }) => {
  await stopClock(page);
  let facts;
  await open(page, { facts: (h) => (facts = Object.assign(h, { saveFailing: true, saveFailures: 1234 })) });
  const memory = card(page, 'Memory');
  await expect(memory).toContainText('The last settings save failed. The clock tries again every minute.');
  await expect(memory).toContainText('Failed settings saves1,234');
  facts.saveFailing = false;  // the next try worked
  await page.clock.runFor(5000);
  await expect(memory).not.toContainText('The last settings save failed');
  await expect(memory).toContainText('Failed settings saves1,234');
});

test('no light sensor, and the temperature to 1 decimal', async ({ page }) => {
  await open(page, { facts: (h) => Object.assign(h, { light: null, temp: 82.25 }) });
  await expect(card(page, 'Sensors')).toContainText('Light sensorNot fitted');
  await expect(card(page, 'Sensors')).toContainText('Chip temperature82.3 °C');
});

test('the facts are read again every 5 s, and a failed read says so with a retry', async ({ page }) => {
  await stopClock(page);
  const { reads } = await open(page);
  await expect(card(page, 'Chip')).toContainText('ESP32-S3');
  expect(reads()).toBe(1);
  await page.clock.runFor(5000);
  await expect.poll(reads).toBe(2);
  await page.unroute('**/api/system');
  await page.route('**/api/system', (route) => route.fulfill({ status: 404, contentType: 'text/plain', body: 'Not found' }));
  await page.reload();
  await expect(card(page, 'Firmware')).toBeVisible();
  // Under a stopped clock Preact runs a screen's effects only at the next frame
  await page.clock.runFor(100);
  const hardware = card(page, 'Hardware');
  await expect(hardware).toContainText('The hardware facts could not be read.');
  await expect(card(page, 'Chip')).toHaveCount(0);
  await expect(page.getByRole('button', { name: 'Try again' })).toHaveCount(1);
  await expect(card(page, 'Firmware')).toContainText('Last start---');
  await page.unroute('**/api/system');
  const again = await clockSystem(page);
  await hardware.getByRole('button', { name: 'Try again' }).click();
  await expect(card(page, 'Chip')).toContainText('ESP32-S3');
  expect(again()).toBe(1);
  await expect(card(page, 'Hardware')).toHaveCount(0);
});

test('signed in', async ({ page }) => {
  await open(page, { signed: true });
  const access = card(page, 'Access');
  await expect(access.getByText('Signed in', { exact: true })).toBeVisible();
  await expect(access).toContainText('This browser can change the clock.');
  await expect(access.getByRole('button', { name: 'Sign in' })).toHaveCount(0);
  await expect(access.getByRole('button', { name: 'Sign out' })).toBeVisible();
  await expect(page.getByRole('banner').getByRole('button', { name: 'Signed in' })).toBeVisible();
});

test('Sign out: the clock ends the session, and the PIN is not asked for at once', async ({ page }) => {
  await open(page, { signed: true });
  await page.route('**/api/logout', (route) => route.fulfill({ contentType: 'text/plain', body: 'Signed out.' }));
  const access = card(page, 'Access');
  const sent = nextPost(page, '/api/logout');
  await access.getByRole('button', { name: 'Sign out' }).click();
  expect(await sent).toEqual({});
  await expect(page.getByRole('status').filter({ hasText: 'Signed out.' })).toBeVisible();
  await expect(access.getByRole('button', { name: 'Sign in' })).toBeVisible();
  await expect(access.getByRole('button', { name: 'Sign out' })).toHaveCount(0);
  await expect(access).toContainText('Changes need the 6 digit PIN.');
  await expect(page.getByRole('banner').getByRole('button', { name: 'Sign in' })).toBeVisible();
  await expect(page.getByRole('dialog')).toHaveCount(0);
});

test('no Sign out while not signed in', async ({ page }) => {
  await open(page);
  await expect(card(page, 'Access').getByRole('button', { name: 'Sign out' })).toHaveCount(0);
});

test('not signed in, and Sign in opens the PIN dialog', async ({ page }) => {
  await open(page);
  const access = card(page, 'Access');
  await expect(access).toContainText('Changes need the 6 digit PIN.');
  await access.getByRole('button', { name: 'Sign in' }).click();
  await expect(page.getByRole('dialog').getByRole('heading', { name: 'Sign in' })).toBeVisible();
});

test('a wrong PIN, and too many, show what the clock says', async ({ page }) => {
  await open(page);
  let tries = 0;
  await page.route('**/api/auth', (route) =>
    ++tries === 1
      ? route.fulfill({ status: 403, contentType: 'text/plain', body: 'That PIN is not right.' })
      : route.fulfill({ status: 429, headers: { 'Retry-After': '42' }, contentType: 'text/plain', body: 'Too many wrong PINs. Try again later.' }),
  );
  await card(page, 'Access').getByRole('button', { name: 'Sign in' }).click();
  const dialog = page.getByRole('dialog');
  await expect(dialog.getByRole('button', { name: 'Sign in' })).toBeDisabled();
  await dialog.getByLabel('PIN').fill('12ab34');
  await expect(dialog.getByLabel('PIN')).toHaveValue('1234');
  await dialog.getByLabel('PIN').fill('111111');
  await dialog.getByRole('button', { name: 'Sign in' }).click();
  await expect(dialog.getByText('That PIN is not right.')).toBeVisible();
  await dialog.getByRole('button', { name: 'Sign in' }).click();
  await expect(dialog.getByText('Too many wrong PINs. Try again in 42 s.')).toBeVisible();
});

test('the old PIN and a new one typed twice are sent, and the page asks for the new one', async ({ page }) => {
  await open(page, { signed: true });
  await page.route('**/api/pin', (route) => route.fulfill({ contentType: 'text/plain', body: 'PIN changed. Sign in again with the new PIN.' }));
  await page.getByRole('button', { name: 'Change PIN' }).click();
  const form = page.getByRole('dialog');
  await expect(form.getByLabel('Old PIN')).toHaveAttribute('autocomplete', 'current-password');
  await expect(form.getByLabel('New PIN', { exact: true })).toHaveAttribute('autocomplete', 'new-password');
  await form.getByRole('button', { name: 'Change PIN' }).click();
  await expect(form.getByText('The old PIN is 6 digits.')).toBeVisible();
  await form.getByLabel('Old PIN').fill('12a345');
  await expect(form.getByLabel('Old PIN')).toHaveValue('12345');
  await form.getByLabel('Old PIN').fill('123456');
  await form.getByLabel('New PIN', { exact: true }).fill('65432');
  await form.getByRole('button', { name: 'Change PIN' }).click();
  await expect(form.getByText('A PIN is 6 digits.')).toBeVisible();
  await form.getByLabel('New PIN', { exact: true }).fill('654321');
  await form.getByLabel('New PIN again').fill('654320');
  await form.getByRole('button', { name: 'Change PIN' }).click();
  await expect(form.getByText('The two PINs are not the same.')).toBeVisible();
  await form.getByLabel('New PIN again').fill('654321');
  const sent = nextPost(page, '/api/pin');
  await form.getByRole('button', { name: 'Change PIN' }).click();
  expect(await sent).toEqual({ old: '123456', pin: '654321' });
  await expect(page.getByRole('status').filter({ hasText: 'PIN changed. Sign in again with the new PIN.' })).toBeVisible();
  await expect(page.getByRole('dialog').getByRole('heading', { name: 'Sign in' })).toBeVisible();
  await expect(page.getByRole('banner').getByRole('button', { name: 'Sign in' })).toBeVisible();
});

// Fills the PIN form with a right shape, and sends it
async function changePin(page) {
  await page.getByRole('button', { name: 'Change PIN' }).click();
  const form = page.getByRole('dialog');
  await form.getByLabel('Old PIN').fill('111111');
  await form.getByLabel('New PIN', { exact: true }).fill('654321');
  await form.getByLabel('New PIN again').fill('654321');
  await form.getByRole('button', { name: 'Change PIN' }).click();
  return form;
}

test('a wrong old PIN shows in the form, and the browser stays signed in', async ({ page }) => {
  await open(page, { signed: true });
  let tries = 0;
  await page.route('**/api/pin', (route) =>
    ++tries === 1
      ? route.fulfill({ status: 403, contentType: 'text/plain', body: 'The old PIN is not right.' })
      : route.fulfill({ status: 429, contentType: 'text/plain', body: 'Too many wrong PINs. Try again later.' }),
  );
  const form = await changePin(page);
  await expect(form.getByText('The old PIN is not right.')).toBeVisible();
  await expect(form.getByRole('heading', { name: 'Change PIN' })).toBeVisible();
  await expect(page.getByRole('heading', { name: 'Sign in' })).toHaveCount(0);
  await expect(page.getByRole('banner').getByRole('button', { name: 'Signed in' })).toBeVisible();
  await form.getByRole('button', { name: 'Change PIN' }).click();
  await expect(form.getByText('Too many wrong PINs. Try again later.')).toBeVisible();
  await expect(form.getByRole('button', { name: 'Change PIN' })).toBeEnabled();
});

test('a PIN change refused for a session that ended opens the PIN dialog', async ({ page }) => {
  await open(page, { signed: true });
  await page.route('**/api/pin', (route) => route.fulfill({ status: 403, contentType: 'text/plain', body: 'Enter the PIN first.' }));
  await page.unroute('**/api/session');
  await page.route('**/api/session', (route) => route.fulfill({ json: { in: false } }));
  const form = await changePin(page);
  await expect(form.getByText('Enter the PIN first.')).toBeVisible();
  await expect(page.getByRole('dialog').getByRole('heading', { name: 'Sign in' })).toBeVisible();
  await expect(page.getByRole('banner').getByRole('button', { name: 'Sign in' })).toBeVisible();
});

test('Restart is asked first, and the page says when the clock is back', async ({ page }) => {
  const { live } = await open(page, { signed: true });
  await page.route('**/api/reboot', (route) => route.fulfill({ contentType: 'text/plain', body: 'Restarting.' }));
  await page.getByRole('button', { name: 'Restart' }).click();
  const ask = page.getByRole('dialog');
  await expect(ask.getByRole('heading', { name: 'Restart the clock?' })).toBeVisible();
  await ask.getByRole('button', { name: 'Not now' }).click();
  await expect(ask).toHaveCount(0);
  await page.getByRole('button', { name: 'Restart' }).click();
  const sent = nextPost(page, '/api/reboot');
  await page.getByRole('dialog').getByRole('button', { name: 'Restart' }).click();
  await sent;
  await expect(page.getByRole('status').filter({ hasText: 'Restarting.' })).toBeVisible();
  await expect(page.getByText('Restarting. This page waits for the clock.')).toBeVisible();
  live.set((s) => (s.up = 2));
  await expect(page.getByRole('status').filter({ hasText: 'The clock is back.' })).toBeVisible();
  await expect(page.getByText('This page waits for the clock.')).toHaveCount(0);
});
