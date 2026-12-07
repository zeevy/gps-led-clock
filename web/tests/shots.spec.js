// Pictures of each screen, light and dark, at the size of the project they
// run in, into test-results/shots, for a person to look over. They check
// nothing themselves.
import { expect, test } from '@playwright/test';
import { card, clockState, sample } from './clock.js';

const SHOTS = 'test-results/shots';

// Each screen: its name, its address, what shows once it is drawn, and a
// change to the sample state, such as a message showing.
const SCREENS = [
  ['home', '/', (page) => page.getByLabel('Time', { exact: true })],
  ['alarms', '/#alarms', (page) => page.getByRole('list', { name: 'Alarms' })],
  ['reminders', '/#reminders', (page) => page.getByRole('list', { name: 'Reminders' })],
  ['message', '/#message', (page) => card(page, 'Showing now'), (s) => (s.msg = { text: 'TEA IS READY', left: 240 })],
  ['settings', '/#settings', (page) => page.getByRole('navigation', { name: 'Groups' })],
  ['wifi', '/#wifi', (page) => card(page, 'Join a network')],
  ['hardware', '/#hardware', (page) => page.getByRole('combobox', { name: 'Matrix CS' })],
  ['system', '/#system', (page) => card(page, 'Firmware')],
];

// The whole page in one picture. The window is made as tall as the page,
// so the phone's tab bar is at the foot of the picture, not over the page.
// A colour still fading after a tap is shown as it ends.
async function wholePage(page, path) {
  const height = await page.evaluate(() => document.documentElement.scrollHeight);
  await page.setViewportSize({ width: page.viewportSize().width, height });
  await page.screenshot({ path, animations: 'disabled' });
}

for (const theme of ['light', 'dark']) {
  for (const [name, url, ready, change] of SCREENS) {
    test(`picture of ${name}, ${theme}`, async ({ page }, testInfo) => {
      await clockState(page, change);
      await page.emulateMedia({ colorScheme: theme });
      await page.goto(url);
      await expect(ready(page)).toBeVisible();
      await wholePage(page, `${SHOTS}/${testInfo.project.name}-${name}-${theme}.png`);
    });
  }

  test(`picture of the Home Assistant group, waiting with an error, ${theme}`, async ({ page }, testInfo) => {
    await clockState(page);
    await page.route('**/api/ha', (route) => route.fulfill({ json: sample('ha-waiting') }));
    await page.emulateMedia({ colorScheme: theme });
    await page.goto('/#settings');
    await page.getByRole('navigation', { name: 'Groups' }).getByRole('button', { name: 'Home Assistant', exact: true }).click();
    await expect(page.getByRole('switch', { name: 'Home Assistant' })).toBeVisible();
    await wholePage(page, `${SHOTS}/${testInfo.project.name}-homeassistant-${theme}.png`);
  });

  test(`picture of the PIN dialog and the zone list, ${theme}`, async ({ page }, testInfo) => {
    await clockState(page);
    await page.emulateMedia({ colorScheme: theme });
    await page.goto('/#settings');
    await page.getByRole('button', { name: 'Time zone' }).click();
    await page.getByRole('dialog').getByLabel('Search zones').fill('asia');
    await page.screenshot({ path: `${SHOTS}/${testInfo.project.name}-zones-${theme}.png` });
    await page.getByRole('dialog').getByRole('button', { name: 'Close' }).click();
    await page.getByRole('banner').getByRole('button', { name: 'Sign in' }).click();
    await page.getByRole('dialog').getByLabel('PIN').fill('123');
    await page.screenshot({ path: `${SHOTS}/${testInfo.project.name}-pin-${theme}.png` });
  });

  test(`picture of the alarm and reminder dialogs, Message with Repeat for, and More on a phone, ${theme}`, async ({ page }, testInfo) => {
    // Once the dialog is open.
    const shot = async (name) => {
      await expect(page.getByRole('dialog')).toBeVisible();
      await page.screenshot({ path: `${SHOTS}/${testInfo.project.name}-${name}-${theme}.png`, animations: 'disabled' });
    };
    await clockState(page);
    await page.emulateMedia({ colorScheme: theme });
    await page.goto('/#alarms');
    await page.getByRole('button', { name: 'Edit alarm 06:30, Mon to Fri' }).click();
    await shot('alarm-dialog');
    await page.getByRole('dialog').getByRole('button', { name: 'Cancel' }).click();
    await page.goto('/#reminders');
    await page.getByRole('list', { name: 'Reminders' }).getByRole('button').first().click();
    await shot('reminder-dialog');
    await page.getByRole('dialog').getByRole('button', { name: 'Cancel' }).click();
    await page.goto('/#message');
    await page.getByLabel('Message', { exact: true }).fill('DINNER IS READY');
    await page.getByRole('radio', { name: 'Repeat for' }).click();
    await page.getByRole('radio', { name: '15 min', exact: true }).click();
    await wholePage(page, `${SHOTS}/${testInfo.project.name}-message-repeat-${theme}.png`);
    if (testInfo.project.name !== 'phone') return;
    await page.getByRole('button', { name: 'More', exact: true }).click();
    await shot('more');
  });
}
