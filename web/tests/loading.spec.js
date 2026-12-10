// While the clock is asked: the screen's own grey shapes in its place, and
// the streak under the header.
import { expect, test } from '@playwright/test';
import { card, clockState, phone } from './clock.js';

// Holds every read of `path` until the returned function is called.
async function hold(page, path) {
  let go;
  const gone = new Promise((done) => (go = done));
  await page.route(`**${path}`, async (route) => {
    await gone;
    await route.fallback();
  });
  return go;
}

const busy = (page) => page.locator('main [aria-busy="true"]');
const streak = (page) => page.locator('[data-loading]');

test('a screen whose read is on its way shows shapes like it and the streak, then the screen', async ({ page }) => {
  await clockState(page);
  const go = await hold(page, '/api/alarms');
  await page.goto('/#alarms');
  await expect(busy(page)).toContainText('Loading alarms');
  // The card's own title, with grey rows in place of the alarms.
  await expect(busy(page).getByRole('heading', { name: 'Alarms' })).toBeVisible();
  await expect(card(page, 'Alarms')).toHaveCount(0);
  expect(await busy(page).locator('.bg-bone').count()).toBeGreaterThan(6);
  await expect(streak(page)).toHaveCount(1);
  go();
  await expect(page.getByRole('list', { name: 'Alarms' })).toBeVisible();
  await expect(busy(page)).toHaveCount(0);
  await expect(streak(page)).toHaveCount(0);
});

test('every screen with a read of its own has shapes while it waits', async ({ page }, testInfo) => {
  await clockState(page);
  // Every read but the state never answers.
  await page.route(/\/api\/(alarms|reminders|settings|wifi|pins|system|ha)$/, () => {});
  const more = page.getByRole('button', { name: 'More', exact: true });
  const screens = [
    ['Alarms', 'Loading alarms'],
    ['Reminders', 'Loading reminders'],
    ['Settings', 'Loading settings'],
    ['Wi-Fi', 'Loading Wi-Fi details'],
    ['Hardware', 'Loading pins'],
    ['System', 'Loading hardware facts'],
  ];
  await page.goto('/');
  await expect(page.getByLabel('Time', { exact: true })).toBeVisible();
  for (const [name, label] of screens) {
    if (phone(testInfo) && !['Alarms', 'Reminders'].includes(name)) await more.click();
    await page.locator('nav:visible').getByRole('link', { name, exact: true }).click();
    await expect(page.getByRole('heading', { level: 1 })).toHaveText(name);
    await expect(busy(page)).toContainText(label);
  }
});

test('the Home Assistant group shows setting shapes while its details are read', async ({ page }) => {
  await clockState(page);
  const go = await hold(page, '/api/ha');
  await page.goto('/#settings');
  await page.getByRole('navigation', { name: 'Groups' }).getByRole('button', { name: 'Home Assistant' }).click();
  await expect(busy(page)).toContainText('Loading Home Assistant details');
  go();
  await expect(page.getByRole('switch', { name: 'Home Assistant' })).toBeVisible();
  await expect(busy(page)).toHaveCount(0);
});

test('while the clock is first asked, the open screen shows its own shapes', async ({ page }) => {
  const go = await hold(page, '/api/state');
  await page.goto('/#alarms');
  await expect(busy(page)).toContainText('Waiting for the clock...');
  await expect(busy(page).getByRole('heading', { name: 'Alarms' })).toBeVisible();
  await expect(streak(page)).toHaveCount(1);
  go();
  await expect(page.getByRole('list', { name: 'Alarms' })).toBeVisible();
  await expect(streak(page)).toHaveCount(0);
});

test('the streak keeps to the width of the page, not the window', async ({ page }, testInfo) => {
  test.skip(phone(testInfo), 'laptop only');
  await page.setViewportSize({ width: 1440, height: 800 });
  await clockState(page);
  await hold(page, '/api/alarms');
  await page.goto('/#alarms');
  const track = await streak(page).locator('.overflow-hidden').boundingBox();
  const cardBox = await busy(page).locator('section').boundingBox();
  expect(track.x).toBeCloseTo(cardBox.x, 0);
  expect(track.width).toBeCloseTo(cardBox.width, 0);
  expect(track.x).toBeGreaterThan(100);
});

test('the streak waits 150 ms out of sight before it shows, so a quick read shows nothing', async ({ page }) => {
  // The tests ask for less motion unless told otherwise.
  await page.emulateMedia({ reducedMotion: 'no-preference' });
  await clockState(page);
  await hold(page, '/api/alarms');
  await page.goto('/#alarms');
  // Where the streak is at a time from its start, against its track.
  const at = (ms) =>
    streak(page)
      .locator('.sweep')
      .evaluate((e, t) => {
        const a = e.getAnimations()[0];
        a.pause();
        a.currentTime = t;
        return { right: e.getBoundingClientRect().right, left: e.parentElement.getBoundingClientRect().left };
      }, ms);
  const early = await at(100);
  expect(early.right).toBeLessThanOrEqual(early.left + 0.5);
  const later = await at(600);
  expect(later.right).toBeGreaterThan(later.left + 10);
});

test('with less motion asked, the shapes and the streak stand still', async ({ page }) => {
  await page.emulateMedia({ reducedMotion: 'reduce' });
  await clockState(page);
  await hold(page, '/api/alarms');
  await page.goto('/#alarms');
  const shape = busy(page).locator('.bg-bone').first();
  expect(await shape.evaluate((e) => getComputedStyle(e).animationName)).toBe('none');
  const sweep = streak(page).locator('.sweep');
  expect(await sweep.evaluate((e) => getComputedStyle(e).animationName)).toBe('show');
  // A still line as wide as the page.
  const track = await streak(page).locator('.overflow-hidden').boundingBox();
  expect((await sweep.boundingBox()).width).toBeCloseTo(track.width, 0);
});

test('a read that fails shows the retry, not the shapes', async ({ page }) => {
  await clockState(page);
  await page.route('**/api/alarms', (route) => route.fulfill({ status: 500, body: 'no' }));
  await page.goto('/#alarms');
  await expect(page.getByText('The alarms could not be read.')).toBeVisible();
  await expect(busy(page)).toHaveCount(0);
  await expect(streak(page)).toHaveCount(0);
});
