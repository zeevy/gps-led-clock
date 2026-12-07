// The frame: the way between screens, the header, the theme, the PIN dialog
// from the lock, and the link to the clock.
import { expect, test } from '@playwright/test';
import { clockState, phone, stopClock } from './clock.js';

// The tabs at the foot of a phone, then the screens under More there. A
// laptop's menu shows them all in this order.
const TABS = ['Home', 'Alarms', 'Reminders', 'Message'];
const REST = ['Settings', 'Wi-Fi', 'Hardware', 'System'];

test('a phone has four tabs at the foot and More for the rest; a laptop a menu across the top with all', async ({ page }, testInfo) => {
  await page.goto('/');
  await expect(page).toHaveTitle('GPS clock');
  const links = page.locator('nav:visible').getByRole('link');
  const more = page.getByRole('button', { name: 'More', exact: true });
  const nav = await page.locator('nav:visible').boundingBox();
  if (phone(testInfo)) {
    await expect(links).toHaveText(TABS);
    // At the foot of the screen, the four and More side by side.
    expect(nav.y + nav.height).toBeGreaterThan(800);
    await expect(page.getByRole('heading', { level: 1 })).toHaveText('Home');
    await more.click();
    await expect(page.getByRole('dialog').getByRole('link')).toHaveText(REST);
  } else {
    await expect(links).toHaveText([...TABS, ...REST]);
    await expect(more).toBeHidden();
    expect(nav.y).toBeLessThan(100);
    await expect(page.getByRole('banner')).toContainText('GPS clock');
  }
});

test('at 768 px, the narrowest width with the top menu, every screen fits in it without scrolling', async ({ page }, testInfo) => {
  test.skip(phone(testInfo), 'laptop only');
  await page.setViewportSize({ width: 768, height: 600 });
  await page.goto('/');
  const row = page.locator('nav:visible > div');
  await expect(row.getByRole('link')).toHaveText([...TABS, ...REST]);
  expect(await row.evaluate((r) => r.scrollWidth <= r.clientWidth)).toBe(true);
});

test('moves between screens without reloading the page, the open one marked', async ({ page }, testInfo) => {
  await page.goto('/');
  await page.evaluate(() => (window.notReloaded = true));
  const more = page.getByRole('button', { name: 'More', exact: true });
  for (const name of [...TABS.slice(1), ...REST, 'Home']) {
    // On a phone the screens past the tabs are under More.
    const under = phone(testInfo) && REST.includes(name);
    if (under) await more.click();
    await page.locator('nav:visible').getByRole('link', { name, exact: true }).click();
    await expect(page.getByRole('heading', { level: 1 })).toHaveText(name);
    // More closes once a screen is picked. Opened again, it marks that one.
    if (under) {
      await expect(page.getByRole('dialog')).toHaveCount(0);
      await more.click();
    }
    await expect(page.locator('nav:visible').getByRole('link', { name, exact: true })).toHaveAttribute('aria-current', 'page');
    if (under) await page.keyboard.press('Escape');
  }
  expect(await page.evaluate(() => window.notReloaded)).toBe(true);
});

test('an unknown address shows Home', async ({ page }) => {
  await page.goto('/#nothing-here');
  await expect(page.getByRole('heading', { level: 1 })).toHaveText('Home');
});

test("the theme follows the device until the switch is pressed, and the choice is kept", async ({ page }) => {
  await page.emulateMedia({ colorScheme: 'dark' });
  await page.goto('/');
  const root = page.locator('html');
  await expect(root).toHaveAttribute('data-theme', 'dark');
  await page.getByRole('button', { name: 'Light theme' }).click();
  await expect(root).toHaveAttribute('data-theme', 'light');
  await page.reload();
  await expect(root).toHaveAttribute('data-theme', 'light');
  await page.getByRole('button', { name: 'Dark theme' }).click();
  await expect(root).toHaveAttribute('data-theme', 'dark');
});

test('the lock in the header opens the PIN dialog, which takes digits only', async ({ page }) => {
  await page.goto('/');
  await page.getByRole('banner').getByRole('button', { name: 'Sign in' }).click();
  const dialog = page.getByRole('dialog');
  await expect(dialog).toContainText("Changes need the clock's 6 digit PIN.");
  await dialog.getByLabel('PIN').pressSequentially('12a3456');
  await expect(dialog.getByLabel('PIN')).toHaveValue('123456');
  await dialog.getByRole('button', { name: 'Not now' }).click();
  await expect(dialog).toHaveCount(0);
});

test('says when the clock stops answering, and when it is back', async ({ page }) => {
  await stopClock(page);
  let down = false;
  await clockState(page);
  await page.route('**/api/state', (route) => (down ? route.abort() : route.fallback()));
  await page.goto('/');
  await expect(page.getByLabel('Time', { exact: true })).toBeVisible();
  await expect(page.getByTitle('No answer')).toHaveCount(0);
  down = true;
  await page.clock.runFor(1000);
  await expect(page.getByText('The clock is not answering. Trying again.')).toBeVisible();
  await expect(page.getByTitle('No answer')).toBeVisible();
  down = false;
  await page.clock.runFor(1000);
  await expect(page.getByText('The clock is not answering.')).toHaveCount(0);
  await expect(page.getByTitle('No answer')).toHaveCount(0);
});

test('says Slow when an answer takes over 3 seconds', async ({ page }) => {
  await stopClock(page);
  let hold = false;
  let answer;
  await clockState(page);
  await page.route('**/api/state', (route) => (hold ? (answer = () => route.fallback()) : route.fallback()));
  await page.goto('/');
  await expect(page.getByLabel('Time', { exact: true })).toBeVisible();
  hold = true;
  await page.clock.runFor(1000);
  await expect.poll(() => answer).toBeTruthy();
  await page.clock.runFor(3500);
  await answer();
  await expect(page.getByTitle('Slow')).toBeVisible();
});

test('waits for the first state before it draws a screen', async ({ page }) => {
  let go;
  const gone = new Promise((done) => (go = done));
  await clockState(page);
  await page.route('**/api/state', async (route) => {
    await gone;
    await route.fallback();
  });
  await page.goto('/');
  await expect(page.getByText('Waiting for the clock...')).toBeVisible();
  go();
  await expect(page.getByLabel('Time', { exact: true })).toBeVisible();
});
