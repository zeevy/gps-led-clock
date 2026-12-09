// Reminders: the list with when each falls in words and its countdown,
// adding, changing and deleting in the dialog, only the fields a repeat
// uses, the whole list sent each time with 0 for the rest and the version
// read, the checks, the limit of 8, and the clock's refusal.
import { expect, test } from '@playwright/test';
import { allPosts, card, clockReminders, clockState, nextGet, nextPost, sample } from './clock.js';

async function open(page, { change, state } = {}) {
  await clockState(page, state);
  const clock = await clockReminders(page, change);
  await page.goto('/#reminders');
  await expect(card(page, 'Reminders')).toBeVisible();
  return clock;
}

const rows = (page) => page.getByRole('list', { name: 'Reminders' }).getByRole('listitem');
const edit = (page, text) => rows(page).filter({ hasText: text }).getByRole('button').click();

// The sample's four, as the clock takes them.
const SAMPLE = {
  r0: 'yearly,0,0,25,12,9,0,10,CHRISTMAS',
  r1: 'monthly,0,0,1,0,10,0,0,PAY THE RENT',
  r2: 'once,0,2027,15,3,16,30,0,DENTIST AT 5',
  r3: 'days,18,0,0,0,18,0,0,GYM',
};
// The version of the sample list, and after each change the clock took.
const V = sample('reminders').version;
const v = (changes = 0) => String(V + changes);

test('the list from the sample answer: the text, when it falls in words, and the countdown', async ({ page }) => {
  await clockState(page);
  await page.goto('/#reminders');
  await expect(rows(page)).toHaveText([
    /^CHRISTMAS\s*10 day countdown\s*25 December every year at 09:00$/,
    /^PAY THE RENT\s*1st of every month at 10:00$/,
    /^DENTIST AT 5\s*15 March 2027 at 16:30$/,
    /^GYM\s*Mon, Thu at 18:00$/,
  ]);
  await expect(page.getByText('day countdown')).toHaveCount(1);
  await expect(card(page, 'Reminders')).toContainText('4 of 8 reminders.');
});

test('the times on a 12 hour clock face', async ({ page }) => {
  await open(page, { state: (s) => (s.h24 = false) });
  await expect(rows(page)).toHaveText([/at 9:00 AM$/, /at 10:00 AM$/, /at 4:30 PM$/, /at 6:00 PM$/]);
});

test('Add reminder: once, today at 09:00 to start, the text kept to what the clock can show, sent with every number', async ({ page }) => {
  await open(page);
  await card(page, 'Reminders').getByRole('button', { name: 'Add reminder' }).click();
  const dialog = page.getByRole('dialog');
  await expect(dialog.getByRole('heading', { name: 'New reminder' })).toBeVisible();
  await expect(dialog.getByRole('button', { name: 'Delete' })).toHaveCount(0);
  const repeats = dialog.getByRole('radiogroup', { name: 'Repeats' });
  await expect(repeats.getByRole('radio')).toHaveText(['Once', 'Weekdays', 'Monthly', 'Yearly']);
  await expect(repeats.getByRole('radio', { name: 'Once' })).toHaveAttribute('aria-checked', 'true');
  // The sample state's local date is 7 December 2025.
  await expect(dialog.getByLabel('Date')).toHaveValue('2025-12-07');
  await expect(dialog.getByLabel('Time')).toHaveValue('09:00');
  await expect(dialog.getByLabel('Countdown days')).toHaveValue('0');
  await expect(dialog.getByRole('group', { name: 'Days' })).toHaveCount(0);
  await expect(dialog.getByLabel('Day of the month')).toHaveCount(0);
  await expect(dialog.getByLabel('Month', { exact: true })).toHaveCount(0);
  const text = dialog.getByLabel('Text', { exact: true });
  await text.pressSequentially('\u201CTea\u201D \u2014 now\u2026 \u{1F600}');
  await expect(text).toHaveValue('"Tea" - now... ');
  await expect(dialog.getByLabel('Characters used')).toHaveText('15 / 32');
  await text.fill('x'.repeat(40));
  await expect(text).toHaveValue('x'.repeat(32));
  await text.fill('MUM, DAD VISIT');
  await dialog.getByLabel('Date').fill('2026-01-20');
  await dialog.getByLabel('Time').fill('18:45');
  await dialog.getByLabel('Countdown days').fill('3');
  const sent = nextPost(page, '/api/reminders');
  const read = nextGet(page, '/api/reminders');
  await dialog.getByRole('button', { name: 'Save' }).click();
  expect(await sent).toEqual({ v: v(), n: '5', ...SAMPLE, r4: 'once,0,2026,20,1,18,45,3,MUM, DAD VISIT' });
  await read;
  await expect(dialog).toHaveCount(0);
  await expect(rows(page).last()).toHaveText(/^MUM, DAD VISIT\s*3 day countdown\s*20 January 2026 at 18:45$/);
});

test('each repeat shows only the fields it uses, and sends 0 for the rest', async ({ page }) => {
  await open(page);
  await edit(page, 'CHRISTMAS');
  const dialog = page.getByRole('dialog');
  await expect(dialog.getByRole('heading', { name: 'Edit reminder' })).toBeVisible();
  const repeats = dialog.getByRole('radiogroup', { name: 'Repeats' });
  await expect(repeats.getByRole('radio', { name: 'Yearly' })).toHaveAttribute('aria-checked', 'true');
  await expect(dialog.getByLabel('Text', { exact: true })).toHaveValue('CHRISTMAS');
  await expect(dialog.getByLabel('Day', { exact: true })).toHaveValue('25');
  await expect(dialog.getByLabel('Month', { exact: true })).toHaveValue('12');
  await expect(dialog.getByLabel('Time')).toHaveValue('09:00');
  await expect(dialog.getByLabel('Countdown days')).toHaveValue('10');
  await expect(dialog.getByLabel('Date')).toHaveCount(0);

  await repeats.getByRole('radio', { name: 'Monthly' }).click();
  await expect(dialog.getByLabel('Day of the month')).toHaveValue('25');
  await expect(dialog.getByLabel('Day of the month').locator('option:checked')).toHaveText('25th');
  await expect(dialog.getByLabel('Month', { exact: true })).toHaveCount(0);

  await repeats.getByRole('radio', { name: 'Once' }).click();
  await expect(dialog.getByLabel('Date')).toHaveValue('2025-12-07');
  await expect(dialog.getByLabel('Day of the month')).toHaveCount(0);

  await repeats.getByRole('radio', { name: 'Weekdays' }).click();
  const days = dialog.getByRole('group', { name: 'Days' }).getByRole('button');
  await expect(days).toHaveText(['Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat', 'Sun']);
  await expect(dialog.getByLabel('Date')).toHaveCount(0);
  for (const d of ['Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat', 'Sun']) await dialog.getByRole('button', { name: d, exact: true }).click();
  const sent = nextPost(page, '/api/reminders');
  await dialog.getByRole('button', { name: 'Save' }).click();
  expect(await sent).toEqual({ v: v(), n: '4', ...SAMPLE, r0: 'days,65,0,0,0,9,0,10,CHRISTMAS' });
  await expect(rows(page).first()).toHaveText(/^CHRISTMAS\s*10 day countdown\s*Weekend at 09:00$/);
});

test('a monthly reminder on the 31st, and a yearly one on 29 February', async ({ page }) => {
  await open(page);
  await edit(page, 'PAY THE RENT');
  const dialog = page.getByRole('dialog');
  await expect(dialog.getByLabel('Day of the month')).toHaveValue('1');
  await expect(dialog.getByText('In a shorter month it falls on the last day.')).toHaveCount(0);
  await dialog.getByLabel('Day of the month').selectOption('31');
  await expect(dialog.getByText('In a shorter month it falls on the last day.')).toBeVisible();
  let sent = nextPost(page, '/api/reminders');
  await dialog.getByRole('button', { name: 'Save' }).click();
  expect(await sent).toEqual({ v: v(), n: '4', ...SAMPLE, r1: 'monthly,0,0,31,0,10,0,0,PAY THE RENT' });
  await expect(rows(page).nth(1)).toHaveText(/31st of every month at 10:00$/);

  await edit(page, 'DENTIST AT 5');
  await dialog.getByRole('radiogroup', { name: 'Repeats' }).getByRole('radio', { name: 'Yearly' }).click();
  await expect(dialog.getByLabel('Day', { exact: true })).toHaveValue('15');
  await expect(dialog.getByLabel('Month', { exact: true })).toHaveValue('3');
  await dialog.getByLabel('Day', { exact: true }).selectOption('29');
  await dialog.getByLabel('Month', { exact: true }).selectOption('2');
  sent = nextPost(page, '/api/reminders');
  await dialog.getByRole('button', { name: 'Save' }).click();
  expect((await sent).r2).toBe('yearly,0,0,29,2,16,30,0,DENTIST AT 5');
  expect((await sent).v).toBe(v(1));
  await expect(rows(page).nth(2)).toHaveText(/29 February every year at 16:30$/);
});

test('the form is checked before it is sent', async ({ page }) => {
  await open(page);
  const posts = allPosts(page, '/api/reminders');
  await card(page, 'Reminders').getByRole('button', { name: 'Add reminder' }).click();
  const dialog = page.getByRole('dialog');
  const save = dialog.getByRole('button', { name: 'Save' });
  await save.click();
  await expect(dialog.getByText('Type the text to scroll.')).toBeVisible();
  await dialog.getByLabel('Text', { exact: true }).fill('   ');
  await save.click();
  await expect(dialog.getByText('Type the text to scroll.')).toBeVisible();
  await dialog.getByLabel('Text', { exact: true }).fill('TRIP');
  await dialog.getByLabel('Date').fill('2140-05-01');
  await save.click();
  await expect(dialog.getByText('Pick a date from 2024 to 2135.')).toBeVisible();
  const repeats = dialog.getByRole('radiogroup', { name: 'Repeats' });
  await repeats.getByRole('radio', { name: 'Yearly' }).click();
  await dialog.getByLabel('Day', { exact: true }).selectOption('31');
  await dialog.getByLabel('Month', { exact: true }).selectOption('4');
  await save.click();
  await expect(dialog.getByText('April has 30 days.')).toBeVisible();
  await repeats.getByRole('radio', { name: 'Weekdays' }).click();
  for (const d of ['Mon', 'Tue', 'Wed', 'Thu', 'Fri']) await dialog.getByRole('button', { name: d, exact: true }).click();
  await save.click();
  await expect(dialog.getByText('Pick at least one day.')).toBeVisible();
  await dialog.getByRole('button', { name: 'Sun', exact: true }).click();
  // The countdown takes digits only, and up to 255.
  const countdown = dialog.getByLabel('Countdown days');
  await countdown.fill('');
  await countdown.pressSequentially('3a0-0');
  await expect(countdown).toHaveValue('300');
  await save.click();
  await expect(dialog.getByText('The countdown is 0 to 255 days.')).toBeVisible();
  expect(posts).toEqual([]);
  await countdown.fill('255');
  const sent = nextPost(page, '/api/reminders');
  await save.click();
  expect((await sent).r4).toBe('days,1,0,0,0,9,0,255,TRIP');
});

test('Delete sends the list without the reminder', async ({ page }) => {
  await open(page);
  await edit(page, 'PAY THE RENT');
  const sent = nextPost(page, '/api/reminders');
  await page.getByRole('dialog').getByRole('button', { name: 'Delete' }).click();
  expect(await sent).toEqual({ v: v(), n: '3', r0: SAMPLE.r0, r1: SAMPLE.r2, r2: SAMPLE.r3 });
  await expect(page.getByRole('dialog')).toHaveCount(0);
  await expect(rows(page)).toHaveText([/^CHRISTMAS/, /^DENTIST AT 5/, /^GYM/]);
});

test('Add reminder is off when the clock has 8', async ({ page }) => {
  await open(page, {
    change: (r) => (r.reminders = Array.from({ length: 8 }, (_, i) => ({ repeat: 'monthly', days: 0, year: 0, day: i + 1, month: 0, h: 9, m: 0, countdown: 0, text: `BILL ${i + 1}` }))),
  });
  await expect(rows(page)).toHaveCount(8);
  await expect(page.getByRole('button', { name: 'Add reminder' })).toBeDisabled();
  await expect(card(page, 'Reminders')).toContainText('The clock keeps 8 reminders at most. Delete one to add another.');
});

test("a refusal shows the clock's words in the dialog, and the list stays as it was", async ({ page }) => {
  await open(page);
  await page.route('**/api/reminders', (route) =>
    route.request().method() === 'POST' ? route.fulfill({ status: 400, contentType: 'text/plain', body: 'That reminder date does not exist.' }) : route.fallback(),
  );
  await edit(page, 'GYM');
  const dialog = page.getByRole('dialog');
  await dialog.getByLabel('Text', { exact: true }).fill('SWIM');
  await dialog.getByRole('button', { name: 'Save' }).click();
  await expect(dialog.getByText('That reminder date does not exist.')).toBeVisible();
  await dialog.getByRole('button', { name: 'Cancel' }).click();
  await expect(rows(page).last()).toHaveText(/^GYM/);
});

test('a list another page changed: the dialog says so, and the list is read again', async ({ page }) => {
  const clock = await open(page);
  clock.elsewhere((r) => (r.reminders = r.reminders.filter((x) => x.text !== 'PAY THE RENT')));
  await edit(page, 'GYM');
  const dialog = page.getByRole('dialog');
  await dialog.getByLabel('Text', { exact: true }).fill('SWIM');
  const sent = nextPost(page, '/api/reminders');
  await dialog.getByRole('button', { name: 'Save' }).click();
  expect((await sent).v).toBe(v());
  await expect(dialog.getByText('Another page changed this list. Check it and try again.')).toBeVisible();
  await dialog.getByRole('button', { name: 'Cancel' }).click();
  await expect(rows(page)).toHaveText([/^CHRISTMAS/, /^DENTIST AT 5/, /^GYM/]);
});

test('an empty list says so', async ({ page }) => {
  await open(page, { change: (r) => (r.reminders = []) });
  await expect(card(page, 'Reminders')).toContainText('No reminders yet.');
  await expect(card(page, 'Reminders')).toContainText('0 of 8 reminders.');
});
