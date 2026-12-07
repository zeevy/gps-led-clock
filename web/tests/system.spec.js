// System: the firmware and the board, signed in or not, a new PIN, and a
// restart asked first.
import { expect, test } from '@playwright/test';
import { card, clockState, nextPost } from './clock.js';

async function open(page, { signed = false, change } = {}) {
  const live = await clockState(page, change);
  await page.route('**/api/session', (route) => route.fulfill({ json: { in: signed } }));
  await page.goto('/#system');
  await expect(card(page, 'Firmware')).toBeVisible();
  return live;
}

test('the firmware version, the board, the up time and the free memory', async ({ page }) => {
  await open(page);
  const fw = card(page, 'Firmware');
  await expect(fw).toContainText('Version v2.1.0');
  await expect(fw).toContainText('ESP32 dev board');
  await expect(fw).toContainText('Boardesp32dev');
  await expect(fw).toContainText('Up for1 day 0 h');
  await expect(fw).toContainText('Free memory178 KB');
});

test('a D1 mini, up for an hour', async ({ page }) => {
  await open(page, { change: (s) => Object.assign(s, { board: 'd1_mini', up: 3725, heap: 21000 }) });
  const fw = card(page, 'Firmware');
  await expect(fw).toContainText('D1 mini (ESP8266)');
  await expect(fw).toContainText('Up for1 h 2 min');
  await expect(fw).toContainText('Free memory21 KB');
});

test('signed in', async ({ page }) => {
  await open(page, { signed: true });
  const access = card(page, 'Access');
  await expect(access.getByText('Signed in', { exact: true })).toBeVisible();
  await expect(access.getByRole('button', { name: 'Sign in' })).toHaveCount(0);
  await expect(page.getByRole('banner').getByRole('button', { name: 'Signed in' })).toBeVisible();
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

test('a new PIN is typed twice, sent, and the page asks for it', async ({ page }) => {
  await open(page, { signed: true });
  await page.route('**/api/pin', (route) => route.fulfill({ contentType: 'text/plain', body: 'PIN changed. Sign in again with the new PIN.' }));
  await page.getByRole('button', { name: 'Change PIN' }).click();
  const form = page.getByRole('dialog');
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
  expect(await sent).toEqual({ pin: '654321' });
  await expect(page.getByRole('status').filter({ hasText: 'PIN changed. Sign in again with the new PIN.' })).toBeVisible();
  await expect(page.getByRole('dialog').getByRole('heading', { name: 'Sign in' })).toBeVisible();
  await expect(page.getByRole('banner').getByRole('button', { name: 'Sign in' })).toBeVisible();
});

test('Restart is asked first, and the page says when the clock is back', async ({ page }) => {
  const live = await open(page, { signed: true });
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
