// Hardware: the pins in use and the board's own, picking new ones, two jobs
// on one pin, Save asked first with the restart it brings, a refusal, a
// firmware on trial, a D1 mini's fixed pins, and the layout on a phone.
import { expect, test } from '@playwright/test';
import { card, clockState, nextPost, phone, sample, stopClock } from './clock.js';

// The sample pins: an ESP32 dev board with the matrix CS moved from GPIO 5 to
// GPIO 4. `pins` changes them. Gives a function that reads how many times the
// page asked for them.
async function open(page, { change, pins, signed = true, paused = false } = {}) {
  const live = await clockState(page, change);
  let now = pins ? pins(sample('pins')) : sample('pins');
  let reads = 0;
  await page.route('**/api/pins', (route) => {
    if (route.request().method() !== 'GET') return route.fallback();
    reads++;
    return route.fulfill({ json: now });
  });
  await page.route('**/api/session', (route) => route.fulfill({ json: { in: signed } }));
  await page.goto('/#hardware');
  // The card, or the grey one in its place until the pins are read.
  await expect(page.getByRole('heading', { name: 'Pins' })).toBeVisible();
  // Under a stopped clock Preact runs a screen's effects only at the next frame
  if (paused) await page.clock.runFor(100);
  await expect(page.getByRole('combobox', { name: 'Matrix CS' })).toBeVisible();
  if (paused) await page.clock.runFor(100);
  return { live, reads: () => reads, setPins: (more) => (now = more(structuredClone(now))) };
}

// A job's row, by its name.
const row = (page, name) => card(page, 'Pins').locator('.\\@container').filter({ has: page.getByText(name, { exact: true }) });

const save = (page) => page.getByRole('button', { name: 'Save and restart' });

test('the pins in use, the board pins and the matrix modules', async ({ page }) => {
  await open(page);
  await expect(page.getByRole('combobox', { name: 'Matrix CS' })).toHaveValue('4');
  await expect(row(page, 'Matrix CS')).toContainText("The board's own pin is GPIO 5");
  await expect(page.getByRole('combobox', { name: 'Matrix DIN' })).toHaveValue('23');
  await expect(row(page, 'Matrix DIN')).toContainText("The board's own pin");
  await expect(page.getByRole('combobox', { name: 'GPS' })).toHaveValue('16');
  // ADC1 pins only for the light sensor
  const ldr = page.getByRole('combobox', { name: 'Light sensor' });
  await expect(ldr.locator('option')).toHaveText(['GPIO 32', 'GPIO 33', 'GPIO 34, board pin', 'GPIO 35', 'GPIO 36', 'GPIO 39']);
  await expect(page.getByRole('combobox')).toHaveCount(7);
  await expect(row(page, 'Matrix modules')).toContainText('4');
  await expect(card(page, 'Pins')).toContainText('A wrong pin only blanks the matrix');
  // Nothing picked yet
  await expect(save(page)).toBeDisabled();
  await expect(page.getByRole('button', { name: 'Board pins' })).toBeEnabled();
  await expect(page.getByRole('button', { name: 'Undo' })).toHaveCount(0);
});

test('Board pins puts each job on its board pin, and Save is asked first, sends all 7 and waits for the restart', async ({ page }) => {
  const { live, reads } = await open(page);
  await page.getByRole('button', { name: 'Board pins' }).click();
  await expect(page.getByRole('combobox', { name: 'Matrix CS' })).toHaveValue('5');
  await expect(row(page, 'Matrix CS')).toContainText("The board's own pin");
  await expect(page.getByRole('button', { name: 'Board pins' })).toBeDisabled();
  await save(page).click();
  const ask = page.getByRole('dialog');
  await expect(ask.getByRole('heading', { name: 'Save and restart?' })).toBeVisible();
  await ask.getByRole('button', { name: 'Not now' }).click();
  await expect(ask).toHaveCount(0);

  await page.route('**/api/pins', (route) =>
    route.request().method() === 'POST' ? route.fulfill({ contentType: 'text/plain', body: 'Saved. The clock restarts with the new pins.' }) : route.fallback(),
  );
  await save(page).click();
  const sent = nextPost(page, '/api/pins');
  await page.getByRole('dialog').getByRole('button', { name: 'Save and restart' }).click();
  expect(await sent).toEqual({ din: '23', clk: '18', cs: '5', gps: '16', button: '27', buzzer: '25', ldr: '34' });
  await expect(page.getByRole('status').filter({ hasText: 'Saved. The clock restarts with the new pins.' })).toBeVisible();
  await expect(page.getByText('Restarting. This page waits for the clock.')).toBeVisible();
  await expect(save(page)).toBeDisabled();

  const before = reads();
  live.set((s) => (s.up = 2));
  await expect.poll(reads).toBe(before + 1);  // the pins the clock now runs with
  await expect(page.getByRole('status').filter({ hasText: 'The clock is back with the new pins.' })).toBeVisible();
  await expect(page.getByText('This page waits for the clock.')).toHaveCount(0);
});

test('two jobs on one pin are shown on both rows and cannot be saved, and Undo puts the picks back', async ({ page }) => {
  await open(page);
  await page.getByRole('combobox', { name: 'Buzzer' }).selectOption('16');
  await expect(row(page, 'GPS')).toContainText('Also used for Buzzer');
  await expect(row(page, 'Buzzer')).toContainText('Also used for GPS');
  await expect(save(page)).toBeDisabled();
  await page.getByRole('combobox', { name: 'Buzzer' }).selectOption('26');
  await expect(row(page, 'GPS')).not.toContainText('Also used for');
  await expect(row(page, 'Buzzer')).toContainText("The board's own pin is GPIO 25");
  await expect(save(page)).toBeEnabled();
  await page.getByRole('button', { name: 'Undo' }).click();
  await expect(page.getByRole('combobox', { name: 'Buzzer' })).toHaveValue('25');
  await expect(save(page)).toBeDisabled();
});

test("a refusal says the clock's words, and the page does not wait for a restart", async ({ page }) => {
  await open(page);
  await page.route('**/api/pins', (route) =>
    route.request().method() === 'POST' ? route.fulfill({ status: 400, contentType: 'text/plain', body: 'GPIO 26 cannot be the Buzzer pin on this board.' }) : route.fallback(),
  );
  await page.getByRole('combobox', { name: 'Buzzer' }).selectOption('26');
  await save(page).click();
  await page.getByRole('dialog').getByRole('button', { name: 'Save and restart' }).click();
  await expect(page.getByRole('status').filter({ hasText: 'GPIO 26 cannot be the Buzzer pin on this board.' })).toBeVisible();
  await expect(page.getByText('This page waits for the clock.')).toHaveCount(0);
  await expect(page.getByRole('combobox', { name: 'Buzzer' })).toHaveValue('26');
});

test('while a new firmware is on trial the pins cannot be saved', async ({ page }) => {
  await open(page, { pins: (p) => ({ ...p, trial: true }) });
  await expect(card(page, 'Pins')).toContainText('A new firmware is on trial. Change the pins once it is kept');
  await page.getByRole('combobox', { name: 'Buzzer' }).selectOption('26');
  await expect(save(page)).toBeDisabled();
});

test('on trial the pins are read again every 5 s, so Save turns on once the firmware is kept', async ({ page }) => {
  await stopClock(page);
  const { reads, setPins } = await open(page, { paused: true, pins: (p) => ({ ...p, trial: true }) });
  await page.getByRole('combobox', { name: 'Buzzer' }).selectOption('26');
  await expect(save(page)).toBeDisabled();
  expect(reads()).toBe(1);
  setPins((p) => ({ ...p, trial: false }));
  await page.clock.runFor(5000);
  await expect.poll(reads).toBe(2);
  await expect(save(page)).toBeEnabled();
  await expect(page.getByRole('combobox', { name: 'Buzzer' })).toHaveValue('26'); // the pick stays
  await page.clock.runFor(10000);
  expect(reads()).toBe(2); // kept: no more reads
});

test('a D1 mini: DIN, CLK and the light sensor are fixed, and pins have their D names', async ({ page }) => {
  await open(page, { change: (s) => (s.board = 'd1_mini'), pins: () => sample('pins-d1_mini') });
  await expect(page.getByRole('combobox')).toHaveCount(4);
  await expect(row(page, 'Matrix DIN')).toContainText('GPIO 13 (D7)');
  await expect(row(page, 'Matrix DIN')).toContainText('Fixed on this board');
  await expect(row(page, 'Matrix CLK')).toContainText('GPIO 14 (D5)');
  await expect(row(page, 'Light sensor')).toContainText('GPIO 17 (A0)');
  await expect(page.getByRole('combobox', { name: 'Matrix CS' }).locator('option')).toHaveText([
    'GPIO 4 (D2)',
    'GPIO 5 (D1)',
    'GPIO 15 (D8), board pin',
    'GPIO 16 (D0)',
  ]);
  await expect(page.getByRole('combobox', { name: 'GPS' }).locator('option')).toHaveText(['GPIO 4 (D2), board pin', 'GPIO 5 (D1)']);
  await expect(page.getByRole('button', { name: 'Board pins' })).toBeDisabled();
});

test('pins that could not be read say so with a retry', async ({ page }) => {
  await clockState(page);
  await page.route('**/api/pins', (route) => route.fulfill({ status: 404, contentType: 'text/plain', body: 'Not found' }));
  await page.goto('/#hardware');
  await expect(card(page, 'Pins')).toContainText('The pins could not be read.');
  await expect(page.getByRole('button', { name: 'Try again' })).toBeVisible();
});

test('on a phone every row and button stays inside the card', async ({ page }, testInfo) => {
  test.skip(!phone(testInfo), 'phone width only');
  await open(page, { change: (s) => (s.board = 'd1_mini'), pins: () => sample('pins-d1_mini') });
  await page.getByRole('combobox', { name: 'Matrix CS' }).selectOption('16');
  const pins = card(page, 'Pins');
  const box = await pins.boundingBox();
  expect(box.x + box.width).toBeLessThanOrEqual(page.viewportSize().width);
  for (const control of [page.getByRole('combobox', { name: 'Matrix CS' }), save(page), page.getByRole('button', { name: 'Board pins' })]) {
    const b = await control.boundingBox();
    expect(b.x + b.width).toBeLessThanOrEqual(box.x + box.width - 16);
  }
  expect(await pins.evaluate((c) => c.scrollWidth <= c.clientWidth)).toBe(true);
});
