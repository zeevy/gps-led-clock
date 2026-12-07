// The frame: the way between screens, the header, the theme, the PIN dialog
// from the lock, and the link to the clock.
import { expect, test } from '@playwright/test';
import { clockState, phone, stopClock } from './clock.js';

const SCREENS = ['Home', 'Settings', 'Wi-Fi', 'System'];

test('a phone has four tabs at the foot and no More; a laptop a menu across the top', async ({ page }, testInfo) => {
  await page.goto('/');
  await expect(page).toHaveTitle('GPS clock');
  const links = page.locator('nav:visible').getByRole('link');
  await expect(links).toHaveText(SCREENS);
  await expect(page.getByRole('button', { name: 'More', exact: true })).toHaveCount(0);
  const nav = await page.locator('nav:visible').boundingBox();
  if (phone(testInfo)) {
    // At the foot of the screen, the four side by side.
    expect(nav.y + nav.height).toBeGreaterThan(800);
    await expect(page.getByRole('heading', { level: 1 })).toHaveText('Home');
  } else {
    expect(nav.y).toBeLessThan(100);
    await expect(page.getByRole('banner')).toContainText('GPS clock');
  }
});

test('moves between screens without reloading the page, the open one marked', async ({ page }) => {
  await page.goto('/');
  await page.evaluate(() => (window.notReloaded = true));
  for (const name of ['Settings', 'Wi-Fi', 'System', 'Home']) {
    const link = page.locator('nav:visible').getByRole('link', { name, exact: true });
    await link.click();
    await expect(link).toHaveAttribute('aria-current', 'page');
    await expect(page.getByRole('heading', { level: 1 })).toHaveText(name);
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
