// The firmware update on the System screen: the file checked before it is
// sent, sent as the body on the ESP32 and as a form on the D1 mini, the
// clock's refusals, the PIN, the trial and the wait for the new version.
import { expect, test } from '@playwright/test';
import { card, clockState, clockSystem } from './clock.js';

const WRITTEN = 'Written. The clock restarts into the new firmware.';

async function open(page, { signed = true, change, facts } = {}) {
  const live = await clockState(page, change);
  await clockSystem(page, facts);
  await page.route('**/api/session', (route) => route.fulfill({ json: { in: signed } }));
  await page.goto('/#system');
  await expect(card(page, 'Chip')).toBeVisible(); // the hardware facts are read
  return live;
}

// The clock's answer to each upload, and what was sent: { type, body }.
async function clockTakes(page, { status = 200, body = WRITTEN, hold } = {}) {
  const sent = [];
  await page.route('**/api/firmware', async (route) => {
    const r = route.request();
    sent.push({ type: r.headers()['content-type'], body: r.postDataBuffer() });
    if (hold) await hold;
    return route.fulfill({ status, contentType: 'text/plain', body });
  });
  return sent;
}

// A made up firmware file: first byte 0xE9, the ESP32 app description at
// byte 32 unless `factory`, the search text alone as in every build, and the
// tag of `board`.
function firmware({ board = 'esp32dev', version = 'v2.2.0', factory = false, first = 0xe9, bytes = 4096, name } = {}) {
  const b = Buffer.alloc(bytes, 0x11);
  if (bytes > 0) b[0] = first;
  if (bytes >= 36 && !factory) Buffer.from([0x32, 0x54, 0xcd, 0xab]).copy(b, 32);
  if (bytes >= 1100) {
    Buffer.from('GPSCLK-FW:\0').copy(b, 500);
    if (board) Buffer.from(`GPSCLK-FW:${board}:${version}\0`).copy(b, 1000);
  }
  return { name: name ?? `gps-led-clock-${version}-${board}.bin`, mimeType: 'application/octet-stream', buffer: b };
}

const choose = (page, file) => page.getByLabel('Firmware file').setInputFiles(file);
const dialog = (page) => page.getByRole('dialog').filter({ has: page.getByRole('heading', { name: 'Update firmware' }) });

test('an ESP32 file is checked, sent as the body, and the page waits for the new version', async ({ page }) => {
  const live = await open(page);
  const sent = await clockTakes(page);
  const fw = card(page, 'Firmware');
  await expect(fw).toContainText('App slotapp0');
  await expect(fw).toContainText('Send the .bin file of a release for this board.');
  const file = firmware();
  await choose(page, file);
  const form = dialog(page);
  await expect(form).toContainText('Filegps-led-clock-v2.2.0-esp32dev.bin');
  await expect(form).toContainText('Size4 KB of 1.94 MB');
  await expect(form).toContainText('Versionv2.2.0');
  await expect(form).toContainText('If it does not join your Wi-Fi within 10 minutes, the old firmware comes back by itself.');
  await form.getByRole('button', { name: 'Update' }).click();
  await expect(page.getByRole('status').filter({ hasText: WRITTEN })).toBeVisible();
  await expect(form).toHaveCount(0);
  expect(sent).toHaveLength(1);
  expect(sent[0].type).toBe('application/octet-stream');
  expect(Buffer.compare(sent[0].body, file.buffer)).toBe(0);
  await expect(fw).toContainText('Restarting. This page waits for the clock.');
  const reloaded = page.waitForEvent('load');
  live.set((s) => Object.assign(s, { up: 2, ver: 'v2.2.0' }));
  await expect(page.getByRole('status').filter({ hasText: 'The clock is back with version v2.2.0. Its page loads now.' })).toBeVisible();
  await reloaded;
});

test('a D1 mini file goes as a form, with no app description and no app slot', async ({ page }) => {
  await open(page, {
    change: (s) => Object.assign(s, { board: 'd1_mini' }),
    facts: (h) => Object.assign(h, { chip: 'ESP8266EX', slot: null, updateMax: 610304 }),
  });
  const sent = await clockTakes(page);
  await expect(card(page, 'Chip')).toContainText('ESP8266EX');
  await expect(card(page, 'Firmware')).not.toContainText('App slot');
  await choose(page, firmware({ board: 'd1_mini', factory: true }));
  const form = dialog(page);
  await expect(form).toContainText('Size4 KB of 596 KB');
  await expect(form).toContainText('The D1 mini cannot go back by itself');
  await form.getByRole('button', { name: 'Update' }).click();
  await expect(page.getByRole('status').filter({ hasText: WRITTEN })).toBeVisible();
  expect(sent[0].type).toMatch(/^multipart\/form-data; boundary=/);
  const body = sent[0].body.toString('latin1');
  expect(body).toContain('name="file"; filename="gps-led-clock-v2.2.0-d1_mini.bin"');
  expect(body).toContain('GPSCLK-FW:d1_mini:v2.2.0');
});

test('files the clock would refuse are named before they are sent', async ({ page }) => {
  await open(page, { facts: (h) => (h.updateMax = 8192) });
  const sent = await clockTakes(page);
  const cases = [
    [firmware({ factory: true, name: 'gps-led-clock-v2.2.0-esp32dev.factory.bin' }), 'This is the factory file. Pick the file without .factory in its name.'],
    [firmware({ first: 0xff, name: 'gps-led-clock-v2.2.0-esp32dev.factory.bin' }), 'This is the factory file. Pick the file without .factory in its name.'],
    [firmware({ first: 0x50 }), 'This is not a firmware file.'],
    [firmware({ board: 'esp32s3' }), 'This file is for the ESP32-S3, and this clock is the ESP32 dev board.'],
    [firmware({ board: null }), 'This file is not firmware for this clock.'],
    [firmware({ board: 'esp32dev_x' }), 'This file is for the esp32dev_x, and this clock is the ESP32 dev board.'],
    [firmware({ bytes: 9000 }), 'The file is 9 KB, and this clock takes at most 8 KB.'],
    [firmware({ bytes: 0, name: 'empty.bin' }), 'The file is empty.'],
  ];
  for (const [file, words] of cases) {
    await choose(page, file);
    const form = dialog(page);
    await expect(form.getByText(words)).toBeVisible();
    await expect(form.getByRole('button', { name: 'Update' })).toHaveCount(0);
    await expect(form.getByRole('button', { name: 'Choose another file' })).toBeEnabled();
    await form.getByRole('button', { name: 'Cancel' }).click();
    await expect(form).toHaveCount(0);
  }
  expect(sent).toHaveLength(0);
});

test('a long file name stays inside the dialog', async ({ page }) => {
  await open(page);
  const name = 'gps-led-clock-v2.10.0-rc12-345-gabcdef1-lolin_s2_mini.bin';
  await choose(page, firmware({ version: 'v2.10.0-rc12-345-gabcdef1', name }));
  const form = dialog(page);
  await expect(form.getByTitle(name)).toBeVisible();
  const box = await form.boundingBox();
  const update = await form.getByRole('button', { name: 'Update' }).boundingBox();
  expect(box.x + box.width).toBeLessThanOrEqual(page.viewportSize().width);
  expect(update.x + update.width).toBeLessThanOrEqual(box.x + box.width - 16);
  expect(await form.evaluate((d) => d.scrollWidth <= d.clientWidth)).toBe(true);
});

test('a refusal from the clock shows in the dialog, and the file can be sent again', async ({ page }) => {
  await open(page);
  let refuse = true;
  await page.route('**/api/firmware', (route) =>
    refuse
      ? route.fulfill({ status: 400, contentType: 'text/plain', body: "This file is not firmware for this clock's board." })
      : route.fulfill({ contentType: 'text/plain', body: WRITTEN }),
  );
  await choose(page, firmware());
  const form = dialog(page);
  await form.getByRole('button', { name: 'Update' }).click();
  await expect(form.getByText("This file is not firmware for this clock's board.")).toBeVisible();
  refuse = false;
  await form.getByRole('button', { name: 'Update' }).click();
  await expect(page.getByRole('status').filter({ hasText: WRITTEN })).toBeVisible();
  await expect(form).toHaveCount(0);
});

test('a connection the clock closed says the old firmware still runs', async ({ page }) => {
  await open(page);
  await page.route('**/api/firmware', (route) => route.abort('connectionreset'));
  await choose(page, firmware());
  const form = dialog(page);
  await form.getByRole('button', { name: 'Update' }).click();
  await expect(form.getByText('The upload stopped. The clock still runs its old firmware.')).toBeVisible();
});

test('not signed in: the PIN dialog opens and nothing is sent', async ({ page }) => {
  await open(page, { signed: false });
  const sent = await clockTakes(page);
  await choose(page, firmware());
  const form = dialog(page);
  await form.getByRole('button', { name: 'Update' }).click();
  await expect(page.getByRole('dialog').getByRole('heading', { name: 'Sign in' })).toBeVisible();
  await expect(form.getByText('Sign in with the PIN, then press Update again.')).toBeAttached();
  expect(sent).toHaveLength(0);
});

test('closed while the file is sent, the card shows the progress', async ({ page }) => {
  await open(page);
  let answer;
  const sent = await clockTakes(page, { hold: new Promise((go) => (answer = go)) });
  await choose(page, firmware());
  const form = dialog(page);
  await form.getByRole('button', { name: 'Update' }).click();
  await expect(form.getByRole('progressbar', { name: 'Sent' })).toBeVisible();
  await expect(form.getByText("Keep this page open. The clock's display shows a bar while it writes.")).toBeVisible();
  await form.getByRole('button', { name: 'Hide' }).click();
  const fw = card(page, 'Firmware');
  await expect(fw.getByRole('progressbar', { name: 'Sending the firmware' })).toBeVisible();
  await expect(fw.getByRole('button', { name: 'Choose file' })).toBeDisabled();
  await expect.poll(() => sent.length).toBe(1);
  answer();
  await expect(page.getByRole('status').filter({ hasText: WRITTEN })).toBeVisible();
  await expect(fw.getByRole('progressbar', { name: 'Sending the firmware' })).toHaveCount(0);
});

test('on trial: a note, and no new file until it is kept', async ({ page }) => {
  await open(page, { facts: (h) => Object.assign(h, { slot: 'app1', trial: true, rolledBack: true }) });
  const fw = card(page, 'Firmware');
  await expect(fw).toContainText('On trial. The clock keeps this firmware once it has been on the Wi-Fi for 10 seconds.');
  await expect(fw).not.toContainText('did not pass its trial');
  await expect(fw).toContainText('App slotapp1');
  await expect(fw).toContainText('Wait until the new firmware is kept.');
  await expect(fw.getByRole('button', { name: 'Choose file' })).toBeDisabled();
});

test('no new file while an alarm rings', async ({ page }) => {
  await open(page, { change: (s) => (s.ring = 'ringing') });
  const fw = card(page, 'Firmware');
  await expect(fw).toContainText('An alarm is ringing. Stop it first.');
  await expect(fw.getByRole('button', { name: 'Choose file' })).toBeDisabled();
});

test('an alarm that starts after the file is chosen holds the update', async ({ page }) => {
  const live = await open(page);
  const sent = await clockTakes(page);
  await choose(page, firmware());
  const form = dialog(page);
  live.set((s) => (s.ring = 'ringing'));
  await expect(card(page, 'Firmware')).toContainText('An alarm is ringing. Stop it first.');
  await form.getByRole('button', { name: 'Update' }).click();
  await expect(form).toContainText('An alarm is ringing. Stop it, then press Update again.');
  expect(sent).toHaveLength(0);
  live.set((s) => (s.ring = 'idle'));
  await expect(card(page, 'Firmware')).toContainText('Send the .bin file of a release for this board.');
  await form.getByRole('button', { name: 'Update' }).click();
  await expect(page.getByRole('status').filter({ hasText: WRITTEN })).toBeVisible();
  expect(sent).toHaveLength(1);
});

test('after a rollback the card says so', async ({ page }) => {
  await open(page, { facts: (h) => (h.rolledBack = true) });
  await expect(card(page, 'Firmware')).toContainText('The last update did not pass its trial, so the clock went back to this firmware.');
  await expect(card(page, 'Firmware').getByRole('button', { name: 'Choose file' })).toBeEnabled();
});
