// Message: the text kept to what the clock can show, sent to scroll once or
// to repeat for some minutes, the message showing and Stop, and the clock's
// refusal.
import { expect, test } from '@playwright/test';
import { card, clockState, nextPost } from './clock.js';

async function open(page, change) {
  const live = await clockState(page, change);
  await page.route('**/api/message', (route) => route.fulfill({ contentType: 'text/plain', body: 'Showing.' }));
  await page.goto('/#message');
  await expect(card(page, 'Send a message')).toBeVisible();
  return live;
}

test('sends a text to scroll once, says what the clock said, and clears the box', async ({ page }) => {
  await open(page);
  await expect(card(page, 'Showing now')).toHaveCount(0);
  const send = page.getByRole('button', { name: 'Send' });
  await expect(send).toBeDisabled();
  await expect(page.getByRole('radiogroup', { name: 'How long' }).getByRole('radio', { name: 'Scroll once' })).toHaveAttribute('aria-checked', 'true');
  await expect(page.getByRole('radiogroup', { name: 'Minutes' })).toHaveCount(0);
  const box = page.getByLabel('Message', { exact: true });
  await box.fill('TEA IS READY');
  await expect(page.getByLabel('Characters used')).toHaveText('12 / 32');
  const sent = nextPost(page, '/api/message');
  await send.click();
  expect(await sent).toEqual({ text: 'TEA IS READY', minutes: '0' });
  await expect(page.getByRole('status').filter({ hasText: 'Showing.' })).toBeVisible();
  await expect(box).toHaveValue('');
  await expect(send).toBeDisabled();
});

test('Repeat for sends the minutes picked', async ({ page }) => {
  await open(page);
  await page.getByRole('radiogroup', { name: 'How long' }).getByRole('radio', { name: 'Repeat for' }).click();
  const minutes = page.getByRole('radiogroup', { name: 'Minutes' });
  await expect(minutes.getByRole('radio')).toHaveText(['1 min', '5 min', '15 min', '30 min', '60 min']);
  await expect(minutes.getByRole('radio', { name: '5 min', exact: true })).toHaveAttribute('aria-checked', 'true');
  await minutes.getByRole('radio', { name: '15 min', exact: true }).click();
  await page.getByLabel('Message', { exact: true }).fill('DINNER, NOW');
  const sent = nextPost(page, '/api/message');
  await page.getByRole('button', { name: 'Send' }).click();
  expect(await sent).toEqual({ text: 'DINNER, NOW', minutes: '15' });
});

test('the text keeps only what the clock can show, as it is typed', async ({ page }) => {
  await open(page);
  const box = page.getByLabel('Message', { exact: true });
  await box.pressSequentially('\u2018Hi\u2019 \u2013 caf\u00E9\u2026');
  await expect(box).toHaveValue("'Hi' - caf...");
  await expect(page.getByLabel('Characters used')).toHaveText('13 / 32');
  await box.fill('y'.repeat(40));
  await expect(box).toHaveValue('y'.repeat(32));
  await box.fill('   ');
  await expect(page.getByRole('button', { name: 'Send' })).toBeDisabled();
});

test('the message showing: how long it still repeats, and Stop', async ({ page }) => {
  const live = await open(page, (s) => (s.msg = { text: 'TEA IS READY', left: 240 }));
  const showing = card(page, 'Showing now');
  await expect(showing.getByLabel('Message shown')).toHaveText('TEA IS READY');
  await expect(showing.getByLabel('How long')).toHaveText('Repeats for 4 min more');
  live.set((s) => (s.msg.left = 61));
  await expect(showing.getByLabel('How long')).toHaveText('Repeats for 2 min more');
  live.set((s) => (s.msg = { text: 'HELLO', left: 0 }));
  await expect(showing.getByLabel('Message shown')).toHaveText('HELLO');
  await expect(showing.getByLabel('How long')).toHaveText('Scrolls once');
  await page.route('**/api/message/stop', (route) => {
    live.set((s) => (s.msg = null));
    return route.fulfill({ contentType: 'text/plain', body: 'Stopped.' });
  });
  const sent = nextPost(page, '/api/message/stop');
  await showing.getByRole('button', { name: 'Stop' }).click();
  expect(await sent).toEqual({});
  await expect(showing).toHaveCount(0);
});

test("a refusal shows the clock's words and keeps the text", async ({ page }) => {
  await open(page);
  await page.route('**/api/message', (route) => route.fulfill({ status: 400, contentType: 'text/plain', body: 'Repeat it for 0 to 60 minutes.' }));
  const box = page.getByLabel('Message', { exact: true });
  await box.fill('HELLO');
  await page.getByRole('button', { name: 'Send' }).click();
  await expect(page.getByRole('status').filter({ hasText: 'Repeat it for 0 to 60 minutes.' })).toBeVisible();
  await expect(box).toHaveValue('HELLO');
});

test('a message refused for the PIN opens the PIN dialog', async ({ page }) => {
  await open(page);
  await page.route('**/api/message', (route) => route.fulfill({ status: 403, contentType: 'text/plain', body: 'Enter the PIN first.' }));
  await page.getByLabel('Message', { exact: true }).fill('HELLO');
  await page.getByRole('button', { name: 'Send' }).click();
  await expect(page.getByRole('dialog').getByRole('heading', { name: 'Sign in' })).toBeVisible();
});
