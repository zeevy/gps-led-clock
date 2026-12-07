// Pictures of each screen, light and dark, at the size of the project they
// run in, into test-results/shots, for a person to look over. They check
// nothing themselves.
import { expect, test } from '@playwright/test';
import { card, clockState } from './clock.js';

const SHOTS = 'test-results/shots';

const SCREENS = [
  ['home', '/', (page) => page.getByLabel('Time', { exact: true })],
  ['settings', '/#settings', (page) => card(page, 'Time')],
  ['wifi', '/#wifi', (page) => card(page, 'Join a network')],
  ['system', '/#system', (page) => card(page, 'Firmware')],
];

// The whole page in one picture. The window is made as tall as the page,
// so the phone's tab bar is at the foot of the picture, not over the page.
async function wholePage(page, path) {
  const height = await page.evaluate(() => document.documentElement.scrollHeight);
  await page.setViewportSize({ width: page.viewportSize().width, height });
  await page.screenshot({ path });
}

for (const theme of ['light', 'dark']) {
  for (const [name, url, ready] of SCREENS) {
    test(`picture of ${name}, ${theme}`, async ({ page }, testInfo) => {
      await clockState(page);
      await page.emulateMedia({ colorScheme: theme });
      await page.goto(url);
      await expect(ready(page)).toBeVisible();
      await wholePage(page, `${SHOTS}/${testInfo.project.name}-${name}-${theme}.png`);
    });
  }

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
}
