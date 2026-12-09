// Home Assistant in Settings: the state the clock gives, read again while it
// waits, Save with only the boxes changed, the saved password never shown,
// turning it on with no broker and with power saving on, the Power row held
// off, the page's own checks, the saved password held back from a new
// broker, a refusal, and the layout on a phone.
import { expect, test } from '@playwright/test';
import { allPosts, card, clockSettings, clockState, nextGet, nextPost, phone, sample, stopClock } from './clock.js';

const tiles = (page) => page.getByRole('navigation', { name: 'Groups' });
const line = (page) => page.getByRole('status', { name: 'Home Assistant state' });
const toggle = (page) => page.getByRole('switch', { name: 'Home Assistant' });
const saveButton = (page) => page.getByRole('button', { name: 'Save', exact: true });
const said = (page, words) => page.getByRole('status').filter({ hasText: words });

// Opens Settings at the Home Assistant group. `ha` names the sample answer
// and `change` changes it. `settings` changes the sample settings. A POST to
// /api/ha answers "Saved.", as the clock does. Gives a function that reads
// how many times the page asked for Home Assistant, and set(more), which
// changes the answer for the next reads.
async function open(page, { ha = 'ha', change, settings, paused = false } = {}) {
  await clockState(page);
  await clockSettings(page, settings);
  let now = sample(ha);
  change?.(now);
  let reads = 0;
  await page.route('**/api/ha', (route) => {
    if (route.request().method() !== 'GET') return route.fulfill({ contentType: 'text/plain', body: 'Saved.' });
    reads++;
    return route.fulfill({ json: now });
  });
  await page.goto('/#settings');
  // Under a stopped clock Preact runs a screen's effects only at the next frame
  if (paused) await page.clock.runFor(100);
  await expect(tiles(page)).toBeVisible();
  await tiles(page).getByRole('button', { name: 'Home Assistant', exact: true }).click();
  if (paused) await page.clock.runFor(100);
  await expect(toggle(page)).toBeVisible();
  if (paused) await page.clock.runFor(100);
  return {
    reads: () => reads,
    set(more) {
      now = structuredClone(now);
      more(now);
    },
  };
}

test('off: the chip, the switch, the boxes, and how Home Assistant finds the clock', async ({ page }) => {
  await open(page);
  await expect(page.getByText('3 settings · Home Assistant, Broker, Login', { exact: true })).toBeVisible();
  await expect(line(page).getByText('Off', { exact: true })).toBeVisible();
  await expect(line(page)).toContainText('Home Assistant does not see the clock');
  await expect(toggle(page)).toHaveAttribute('aria-checked', 'false');
  await expect(page.getByText('Home Assistant finds the clock by itself (MQTT discovery). It shows as GPS Clock, device id gps_clock_1a2b.')).toBeVisible();
  await expect(page.getByLabel('Address')).toHaveValue('');
  await expect(page.getByLabel('Port')).toHaveValue('1883');
  await expect(page.getByLabel('User')).toHaveValue('');
  await expect(page.getByLabel('Password', { exact: true })).toHaveValue('');
  await expect(page.getByLabel('Password', { exact: true })).toHaveAttribute('placeholder', 'None saved');
  // No password is saved, so there is none to clear.
  await expect(page.getByRole('checkbox', { name: 'No password' })).toHaveCount(0);
  await expect(saveButton(page)).toBeDisabled();
});

test('online: the chip, the broker and the login from the clock', async ({ page }) => {
  await open(page, { ha: 'ha-online' });
  await expect(line(page).getByText('Online', { exact: true })).toBeVisible();
  await expect(line(page)).toContainText('Connected to the broker');
  await expect(toggle(page)).toHaveAttribute('aria-checked', 'true');
  await expect(page.getByLabel('Address')).toHaveValue('192.168.1.20');
  await expect(page.getByLabel('Port')).toHaveValue('1883');
  await expect(page.getByLabel('User')).toHaveValue('clock');
  await expect(page.getByRole('checkbox', { name: 'No password' })).not.toBeChecked();
  await expect(saveButton(page)).toBeDisabled();
});

test('waiting: the seconds to the next try and the error, read again every 5 s until online', async ({ page }) => {
  await stopClock(page);
  const { reads, set } = await open(page, { ha: 'ha-waiting', paused: true });
  await expect(line(page).getByText('Waiting', { exact: true })).toBeVisible();
  await expect(line(page)).toContainText('Next try in 45 s');
  await expect(page.getByText('The broker did not answer.')).toBeVisible();
  expect(reads()).toBe(1);
  set((h) => (h.retry = 40));
  await page.clock.runFor(5000);
  await expect.poll(reads).toBe(2);
  await expect(line(page)).toContainText('Next try in 40 s');
  set((h) => Object.assign(h, sample('ha-online')));
  await page.clock.runFor(5000);
  await expect.poll(reads).toBe(3);
  await expect(line(page).getByText('Online', { exact: true })).toBeVisible();
  await expect(page.getByText('The broker did not answer.')).toHaveCount(0);
  // Online: no more reads
  await page.clock.runFor(10000);
  expect(reads()).toBe(3);
});

test('leaving the group stops the reads', async ({ page }) => {
  await stopClock(page);
  const { reads } = await open(page, { ha: 'ha-waiting', paused: true });
  await tiles(page).getByRole('button', { name: 'Power', exact: true }).click();
  await expect(page.getByRole('switch', { name: 'Power saving' })).toBeVisible();
  await page.clock.runFor(10000);
  expect(reads()).toBe(1);
});

test("Save sends only the boxes changed, says the clock's answer and reads again", async ({ page }) => {
  await open(page, { ha: 'ha-online' });
  await page.getByLabel('Port').fill('8883');
  await page.getByLabel('User').fill('home');
  await expect(saveButton(page)).toBeEnabled();
  const sent = nextPost(page, '/api/ha');
  const again = nextGet(page, '/api/ha');
  await saveButton(page).click();
  expect(await sent).toEqual({ port: '8883', user: 'home' });
  await expect(said(page, 'Saved.')).toBeVisible();
  await again;
});

test('the saved password is never shown, a typed one is sent, and No password sends an empty one', async ({ page }) => {
  await open(page, { ha: 'ha-online' });
  const pass = page.getByLabel('Password', { exact: true });
  await expect(pass).toHaveValue('');
  await expect(pass).toHaveAttribute('placeholder', 'Saved. Empty keeps it.');
  await expect(pass).toHaveAttribute('type', 'password');
  await pass.fill('new secret');
  let sent = nextPost(page, '/api/ha');
  await saveButton(page).click();
  expect(await sent).toEqual({ password: 'new secret' });
  await expect(pass).toHaveValue('');
  await page.getByRole('checkbox', { name: 'No password' }).check();
  await expect(pass).toBeDisabled();
  await expect(pass).toHaveAttribute('placeholder', 'Save clears the password');
  sent = nextPost(page, '/api/ha');
  await saveButton(page).click();
  expect(await sent).toEqual({ password: '' });
  await expect(page.getByRole('checkbox', { name: 'No password' })).not.toBeChecked();
});

test('turning on with no broker says to set it first and sends nothing, then a typed broker goes with on', async ({ page }) => {
  await open(page);
  const posts = allPosts(page, '/api/ha');
  await toggle(page).click();
  await expect(page.getByText('Set the broker first.')).toBeVisible();
  await expect(page.getByLabel('Address')).toBeFocused();
  await expect(toggle(page)).toHaveAttribute('aria-checked', 'false');
  expect(posts).toEqual([]);
  await page.getByLabel('Address').fill('homeassistant.local');
  await expect(page.getByText('Set the broker first.')).toHaveCount(0);
  const sent = nextPost(page, '/api/ha');
  await toggle(page).click();
  expect(await sent).toEqual({ host: 'homeassistant.local', on: '1' });
});

test('turning on while power saving is on asks first, then sends on and reads the settings again', async ({ page }) => {
  await open(page, { ha: 'ha-online', change: (h) => Object.assign(h, { on: false, state: 'off' }), settings: (s) => (s.saving = true) });
  const posts = allPosts(page, '/api/ha');
  await toggle(page).click();
  const ask = page.getByRole('dialog');
  await expect(ask.getByRole('heading', { name: 'Turn on Home Assistant?' })).toBeVisible();
  await expect(ask).toContainText('Power saving goes off');
  await ask.getByRole('button', { name: 'Not now' }).click();
  await expect(ask).toHaveCount(0);
  await expect(toggle(page)).toHaveAttribute('aria-checked', 'false');
  expect(posts).toEqual([]);
  await toggle(page).click();
  const sent = nextPost(page, '/api/ha');
  const settings = nextGet(page, '/api/settings');
  await page.getByRole('dialog').getByRole('button', { name: 'Turn on' }).click();
  expect(await sent).toEqual({ on: '1' });
  await settings;
});

test('with Home Assistant on, the Power row is held off', async ({ page }) => {
  await open(page, { ha: 'ha-online', settings: (s) => Object.assign(s, sample('settings-ha')) });
  await tiles(page).getByRole('button', { name: 'Power', exact: true }).click();
  const power = page.getByRole('switch', { name: 'Power saving' });
  await expect(power).toBeDisabled();
  await expect(power).toHaveAttribute('aria-checked', 'false');
  await expect(page.getByText('Stays off while Home Assistant is on.')).toBeVisible();
});

test('the page checks the boxes before it sends them', async ({ page }) => {
  await open(page, { ha: 'ha-online' });
  const posts = allPosts(page, '/api/ha');
  await page.getByLabel('Address').fill('my broker');
  await page.getByLabel('Port').fill('70000');
  await page.getByLabel('User').fill('café');
  await saveButton(page).click();
  await expect(page.getByText('Use letters, digits, dots, dashes and underscores only.')).toBeVisible();
  await expect(page.getByText('The port is a number from 1 to 65535.')).toBeVisible();
  await expect(page.getByText('Use plain letters, digits and signs only.')).toBeVisible();
  expect(posts).toEqual([]);
});

test('a new broker needs the saved password typed again, or No password', async ({ page }) => {
  await open(page, { ha: 'ha-online', change: (h) => Object.assign(h, { on: false, state: 'off' }) });
  const posts = allPosts(page, '/api/ha');
  const pass = page.getByLabel('Password', { exact: true });
  const again = 'Type the password again for the new broker, or tick No password.';
  await page.getByLabel('Address').fill('192.168.1.30');
  await expect(pass).toHaveAttribute('placeholder', 'Type it again for the new broker');
  await saveButton(page).click();
  await expect(page.getByText(again)).toBeVisible();
  // Turning on takes the new broker with it, so it is held back too
  await toggle(page).click();
  await expect(toggle(page)).toHaveAttribute('aria-checked', 'false');
  expect(posts).toEqual([]);
  // The broker as saved keeps the saved password
  await page.getByLabel('Address').fill('192.168.1.20');
  await expect(pass).toHaveAttribute('placeholder', 'Saved. Empty keeps it.');
  await page.getByLabel('Address').fill('192.168.1.30');
  await pass.fill('secret');
  await expect(page.getByText(again)).toHaveCount(0);
  let sent = nextPost(page, '/api/ha');
  await saveButton(page).click();
  expect(await sent).toEqual({ host: '192.168.1.30', password: 'secret' });
  await page.getByRole('checkbox', { name: 'No password' }).check();
  sent = nextPost(page, '/api/ha');
  await saveButton(page).click();
  expect(await sent).toEqual({ host: '192.168.1.30', password: '' });
});

test("a refusal shows the clock's reason and puts the switch back", async ({ page }) => {
  await open(page, { ha: 'ha-online', change: (h) => Object.assign(h, { on: false, state: 'off' }) });
  await page.route('**/api/ha', (route) =>
    route.request().method() === 'POST' ? route.fulfill({ status: 400, contentType: 'text/plain', body: 'Set the broker first.' }) : route.fallback(),
  );
  await toggle(page).click();
  await expect(said(page, 'Set the broker first.')).toBeVisible();
  await expect(toggle(page)).toHaveAttribute('aria-checked', 'false');
});

test('on a phone the longest values stay inside the card', async ({ page }, testInfo) => {
  test.skip(!phone(testInfo), 'phone width only');
  const host = `broker-${'x'.repeat(56)}`;
  expect(host).toHaveLength(63);
  await open(page, {
    ha: 'ha-waiting',
    change: (h) => Object.assign(h, { host, user: 'u'.repeat(63), retry: 3600, error: 'The broker turned the login away. Check the user and the password on the broker.' }),
  });
  await expect(page.getByLabel('Address')).toHaveValue(host);
  const group = card(page, 'Home Assistant');
  const box = await group.boundingBox();
  expect(box.x + box.width).toBeLessThanOrEqual(page.viewportSize().width);
  for (const control of [toggle(page), page.getByLabel('Address'), page.getByLabel('Port'), page.getByLabel('User'), page.getByLabel('Password', { exact: true }), saveButton(page), line(page)]) {
    const b = await control.boundingBox();
    expect(b.x + b.width).toBeLessThanOrEqual(box.x + box.width - 16);
  }
  expect(await group.evaluate((c) => c.scrollWidth <= c.clientWidth)).toBe(true);
  // The tiles too, with the longest name among them.
  const top = page.locator('main section').first();
  expect(await top.evaluate((c) => c.scrollWidth <= c.clientWidth)).toBe(true);
});

test('on a phone with large text a whole IP address and the group name still show', async ({ page }, testInfo) => {
  test.skip(!phone(testInfo), 'phone width only');
  await open(page, { ha: 'ha-online', change: (h) => Object.assign(h, { host: '255.255.255.255', port: 65535 }) });
  const shows = (locator) => locator.evaluate((e) => e.scrollWidth <= e.clientWidth && e.scrollHeight <= e.clientHeight);
  for (const scale of ['100%', '130%']) {
    await page.evaluate((s) => (document.documentElement.style.fontSize = s), scale);
    expect(await shows(page.getByLabel('Address')), `address at ${scale}`).toBe(true);
    expect(await shows(page.getByLabel('Port')), `port at ${scale}`).toBe(true);
    expect(await shows(page.locator('main section').first().getByRole('paragraph').filter({ hasText: /^Home Assistant$/ })), `group name at ${scale}`).toBe(true);
  }
});
