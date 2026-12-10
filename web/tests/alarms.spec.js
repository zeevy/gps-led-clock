// Alarms: the list by time with the days in words, the on and off switch,
// adding, changing and deleting in the dialog, the whole list sent each
// time with the version read, the limit of 8, and the clock's refusal.
import { expect, test } from '@playwright/test';
import { allPosts, card, clockAlarms, clockState, nextGet, nextPost, sample } from './clock.js';

async function open(page, { change, state } = {}) {
  await clockState(page, state);
  const clock = await clockAlarms(page, change);
  await page.goto('/#alarms');
  await expect(card(page, 'Alarms')).toBeVisible();
  return clock;
}

// The version of the sample list, and after each change the clock took.
const V = sample('alarms').version;
const v = (changes = 0) => String(V + changes);

const rows = (page) => page.getByRole('list', { name: 'Alarms' }).getByRole('listitem');
const refuse = (page, status, body) => page.route('**/api/alarms', (route) => (route.request().method() === 'POST' ? route.fulfill({ status, contentType: 'text/plain', body }) : route.fallback()));

// The clock holds every change until answer() is called, so a tap or a
// dialog can come before its answer. Gives answer.
async function hold(page) {
  let answer;
  const held = new Promise((r) => (answer = r));
  await page.route('**/api/alarms', async (route) => {
    if (route.request().method() === 'POST') await held;
    return route.fallback();
  });
  return answer;
}

// The clock holds each change until its own answer is called. Gives the
// answers, in the order the changes came.
async function holdEach(page) {
  const answers = [];
  await page.route('**/api/alarms', async (route) => {
    if (route.request().method() === 'POST') await new Promise((r) => answers.push(r));
    return route.fallback();
  });
  return answers;
}

// The next answer to a read of the alarms.
const nextRead = (page) => page.waitForResponse((r) => r.request().method() === 'GET' && new URL(r.url()).pathname === '/api/alarms');

test('the list from the sample answer: the time, the days in words, and on or off', async ({ page }) => {
  await clockState(page);
  await page.goto('/#alarms');
  await expect(rows(page)).toHaveText([/^06:30\s*Mon to Fri\s*On$/, /^08:00\s*Weekend\s*Off$/]);
  await expect(page.getByRole('switch', { name: 'Alarm 06:30' })).toHaveAttribute('aria-checked', 'true');
  await expect(page.getByRole('switch', { name: 'Alarm 08:00' })).toHaveAttribute('aria-checked', 'false');
  await expect(card(page, 'Alarms')).toContainText('2 of 8 alarms.');
});

test('sorted by time, on a 12 hour clock face, and each way of writing the days', async ({ page }) => {
  await open(page, {
    state: (s) => (s.h24 = false),
    change: (a) =>
      (a.alarms = [
        { h: 18, m: 5, days: 18, on: true },
        { h: 6, m: 0, days: 127, on: true },
        { h: 12, m: 30, days: 126, on: false },
        { h: 0, m: 15, days: 28, on: true },
      ]),
  });
  await expect(rows(page)).toHaveText([/^12:15 AM\s*Tue to Thu/, /^6:00 AM\s*Every day/, /^12:30 PM\s*Mon to Sat/, /^6:05 PM\s*Mon, Thu/]);
});

test('the switch sends the whole list at once, then reads it again', async ({ page }) => {
  await open(page);
  const off = page.getByRole('switch', { name: 'Alarm 08:00' });
  const sent = nextPost(page, '/api/alarms');
  const read = nextGet(page, '/api/alarms');
  await off.click();
  expect(await sent).toEqual({ v: v(), n: '2', a0: '6,30,62,1', a1: '8,0,65,1' });
  await read;
  await expect(off).toHaveAttribute('aria-checked', 'true');
  await expect(off).toHaveText('On');
  const on = page.getByRole('switch', { name: 'Alarm 06:30' });
  const again = nextPost(page, '/api/alarms');
  await on.click();
  expect(await again).toEqual({ v: v(1), n: '2', a0: '6,30,62,0', a1: '8,0,65,1' });
  await expect(on).toHaveAttribute('aria-checked', 'false');
});

test('Add alarm: 07:00 Monday to Friday to start, the days Monday first, sent in time order', async ({ page }) => {
  await open(page);
  await card(page, 'Alarms').getByRole('button', { name: 'Add alarm' }).click();
  const dialog = page.getByRole('dialog');
  await expect(dialog.getByRole('heading', { name: 'New alarm' })).toBeVisible();
  await expect(dialog.getByRole('button', { name: 'Delete' })).toHaveCount(0);
  await expect(dialog.getByLabel('Time')).toHaveValue('07:00');
  const days = dialog.getByRole('group', { name: 'Days' }).getByRole('button');
  await expect(days).toHaveText(['Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat', 'Sun']);
  for (const [i, on] of [true, true, true, true, true, false, false].entries()) await expect(days.nth(i)).toHaveAttribute('aria-pressed', String(on));
  await dialog.getByLabel('Time').fill('05:15');
  for (const d of ['Tue', 'Wed', 'Thu', 'Fri', 'Sat']) await dialog.getByRole('button', { name: d, exact: true }).click();
  const sent = nextPost(page, '/api/alarms');
  await dialog.getByRole('button', { name: 'Save' }).click();
  expect(await sent).toEqual({ v: v(), n: '3', a0: '5,15,66,1', a1: '6,30,62,1', a2: '8,0,65,0' });
  await expect(dialog).toHaveCount(0);
  await expect(rows(page)).toHaveText([/^05:15\s*Mon, Sat\s*On$/, /^06:30/, /^08:00/]);
  await expect(card(page, 'Alarms')).toContainText('3 of 8 alarms.');
});

test('a tap on an alarm opens it, and Save sends it changed and turned on', async ({ page }) => {
  await open(page);
  await page.getByRole('button', { name: 'Edit alarm 08:00, Weekend' }).click();
  const dialog = page.getByRole('dialog');
  await expect(dialog.getByRole('heading', { name: 'Edit alarm' })).toBeVisible();
  await expect(dialog.getByLabel('Time')).toHaveValue('08:00');
  await expect(dialog.getByRole('button', { name: 'Sat', exact: true })).toHaveAttribute('aria-pressed', 'true');
  await expect(dialog.getByRole('button', { name: 'Sun', exact: true })).toHaveAttribute('aria-pressed', 'true');
  await expect(dialog.getByRole('button', { name: 'Mon', exact: true })).toHaveAttribute('aria-pressed', 'false');
  await dialog.getByLabel('Time').fill('09:45');
  await dialog.getByRole('button', { name: 'Sat', exact: true }).click();
  const sent = nextPost(page, '/api/alarms');
  await dialog.getByRole('button', { name: 'Save' }).click();
  expect(await sent).toEqual({ v: v(), n: '2', a0: '6,30,62,1', a1: '9,45,1,1' });
  await expect(dialog).toHaveCount(0);
  await expect(rows(page)).toHaveText([/^06:30/, /^09:45\s*Sun\s*On$/]);
});

test('Cancel sends nothing, and an alarm with no day is not sent', async ({ page }) => {
  await open(page);
  const posts = allPosts(page, '/api/alarms');
  await page.getByRole('button', { name: 'Edit alarm 06:30, Mon to Fri' }).click();
  const dialog = page.getByRole('dialog');
  await dialog.getByLabel('Time').fill('04:00');
  await dialog.getByRole('button', { name: 'Cancel' }).click();
  await expect(dialog).toHaveCount(0);
  await expect(rows(page).first()).toContainText('06:30');
  await page.getByRole('button', { name: 'Edit alarm 06:30, Mon to Fri' }).click();
  for (const d of ['Mon', 'Tue', 'Wed', 'Thu', 'Fri']) await dialog.getByRole('button', { name: d, exact: true }).click();
  await dialog.getByRole('button', { name: 'Save' }).click();
  await expect(dialog.getByText('Pick at least one day.')).toBeVisible();
  expect(posts).toEqual([]);
});

test('Delete sends the list without the alarm, down to none', async ({ page }) => {
  await open(page);
  await page.getByRole('button', { name: 'Edit alarm 06:30, Mon to Fri' }).click();
  let sent = nextPost(page, '/api/alarms');
  await page.getByRole('dialog').getByRole('button', { name: 'Delete' }).click();
  expect(await sent).toEqual({ v: v(), n: '1', a0: '8,0,65,0' });
  await expect(page.getByRole('dialog')).toHaveCount(0);
  await expect(rows(page)).toHaveText([/^08:00/]);
  await page.getByRole('button', { name: 'Edit alarm 08:00, Weekend' }).click();
  sent = nextPost(page, '/api/alarms');
  await page.getByRole('dialog').getByRole('button', { name: 'Delete' }).click();
  expect(await sent).toEqual({ v: v(1), n: '0' });
  await expect(card(page, 'Alarms')).toContainText('No alarms yet.');
  await expect(card(page, 'Alarms')).toContainText('0 of 8 alarms.');
});

test('Add alarm is off when the clock has 8, and on again after a delete', async ({ page }) => {
  await open(page, { change: (a) => (a.alarms = Array.from({ length: 8 }, (_, i) => ({ h: 6 + i, m: 0, days: 127, on: true }))) });
  await expect(rows(page)).toHaveCount(8);
  const add = page.getByRole('button', { name: 'Add alarm' });
  await expect(add).toBeDisabled();
  await expect(card(page, 'Alarms')).toContainText('The clock keeps 8 alarms at most. Delete one to add another.');
  await page.getByRole('button', { name: 'Edit alarm 13:00, Every day' }).click();
  await page.getByRole('dialog').getByRole('button', { name: 'Delete' }).click();
  await expect(rows(page)).toHaveCount(7);
  await expect(add).toBeEnabled();
});

test("a refusal shows the clock's words in the dialog, and the list stays as it was", async ({ page }) => {
  await open(page);
  await refuse(page, 400, 'An alarm time is 00:00 to 23:59.');
  await page.getByRole('button', { name: 'Edit alarm 06:30, Mon to Fri' }).click();
  const dialog = page.getByRole('dialog');
  await dialog.getByLabel('Time').fill('07:10');
  await dialog.getByRole('button', { name: 'Save' }).click();
  await expect(dialog.getByText('An alarm time is 00:00 to 23:59.')).toBeVisible();
  await expect(dialog.getByRole('button', { name: 'Save' })).toBeEnabled();
  await dialog.getByRole('button', { name: 'Cancel' }).click();
  await expect(rows(page)).toHaveText([/^06:30/, /^08:00/]);
});

test("a refused switch says the clock's words and goes back", async ({ page }) => {
  await open(page);
  await refuse(page, 400, 'Pick at least one day for each alarm.');
  const off = page.getByRole('switch', { name: 'Alarm 08:00' });
  await off.click();
  await expect(page.getByRole('status').filter({ hasText: 'Pick at least one day for each alarm.' })).toBeVisible();
  await expect(off).toHaveAttribute('aria-checked', 'false');
});

test('two quick taps: the second waits for the first, and sends the version it made', async ({ page }) => {
  await open(page);
  const posts = allPosts(page, '/api/alarms');
  // The clock holds the first change, so the second tap comes before its answer
  let answer;
  const held = new Promise((r) => (answer = r));
  await page.route('**/api/alarms', async (route) => {
    if (route.request().method() === 'POST') await held;
    return route.fallback();
  });
  await page.getByRole('switch', { name: 'Alarm 08:00' }).click();
  await page.getByRole('switch', { name: 'Alarm 06:30' }).click();
  await expect.poll(() => posts.length).toBe(1);
  answer();
  await expect.poll(() => posts.length).toBe(2);
  expect(posts).toEqual([
    { v: v(), n: '2', a0: '6,30,62,1', a1: '8,0,65,1' },
    { v: v(1), n: '2', a0: '6,30,62,0', a1: '8,0,65,1' },
  ]);
  await expect(page.getByRole('switch', { name: 'Alarm 06:30' })).toHaveAttribute('aria-checked', 'false');
  await expect(page.getByRole('switch', { name: 'Alarm 08:00' })).toHaveAttribute('aria-checked', 'true');
  await expect(page.getByRole('status')).toHaveCount(0);
});

test('a quick tap after a refused one is refused too, so the old list is not saved over the new one', async ({ page }) => {
  const clock = await open(page);
  clock.elsewhere((a) => a.alarms.push({ h: 21, m: 0, days: 127, on: true }));
  const posts = allPosts(page, '/api/alarms');
  let answer;
  const held = new Promise((r) => (answer = r));
  await page.route('**/api/alarms', async (route) => {
    if (route.request().method() === 'POST') await held;
    return route.fallback();
  });
  await page.getByRole('switch', { name: 'Alarm 08:00' }).click();
  await page.getByRole('switch', { name: 'Alarm 06:30' }).click();
  await expect.poll(() => posts.length).toBe(1);
  answer();
  await expect.poll(() => posts.length).toBe(2);
  // Both go with the version the page read before the other page's change
  expect(posts.map((p) => p.v)).toEqual([v(), v()]);
  await expect(rows(page)).toHaveText([/^06:30.*On$/, /^08:00\s*Weekend\s*Off$/, /^21:00\s*Every day\s*On$/]);
  await expect(page.getByRole('status').filter({ hasText: 'Another page changed this list. Check it and try again.' }).first()).toBeVisible();
});

test('three quick taps: each waits for the one before, and sends the version it made', async ({ page }) => {
  await open(page);
  const posts = allPosts(page, '/api/alarms');
  const answer = await hold(page);
  await page.getByRole('switch', { name: 'Alarm 08:00' }).click();
  await page.getByRole('switch', { name: 'Alarm 06:30' }).click();
  await page.getByRole('switch', { name: 'Alarm 08:00' }).click();
  await expect.poll(() => posts.length).toBe(1);
  answer();
  await expect.poll(() => posts.length).toBe(3);
  expect(posts).toEqual([
    { v: v(), n: '2', a0: '6,30,62,1', a1: '8,0,65,1' },
    { v: v(1), n: '2', a0: '6,30,62,0', a1: '8,0,65,1' },
    { v: v(2), n: '2', a0: '6,30,62,0', a1: '8,0,65,0' },
  ]);
  await expect(rows(page)).toHaveText([/^06:30.*Off$/, /^08:00.*Off$/]);
  await expect(page.getByRole('status')).toHaveCount(0);
});

test('a dialog opened before a tap is answered goes with the version that tap made', async ({ page }) => {
  await open(page);
  const posts = allPosts(page, '/api/alarms');
  const answer = await hold(page);
  await page.getByRole('switch', { name: 'Alarm 08:00' }).click();
  await expect.poll(() => posts.length).toBe(1);
  await page.getByRole('button', { name: 'Edit alarm 06:30, Mon to Fri' }).click();
  const dialog = page.getByRole('dialog');
  await dialog.getByLabel('Time').fill('07:10');
  const read = nextRead(page);
  answer();
  await read;
  await dialog.getByRole('button', { name: 'Save' }).click();
  await expect(dialog).toHaveCount(0);
  expect(posts).toEqual([
    { v: v(), n: '2', a0: '6,30,62,1', a1: '8,0,65,1' },
    { v: v(1), n: '2', a0: '7,10,62,1', a1: '8,0,65,1' },
  ]);
  await expect(rows(page)).toHaveText([/^07:10\s*Mon to Fri\s*On$/, /^08:00\s*Weekend\s*On$/]);
});

test("a dialog opened before a refused tap is answered goes with the old version and is refused too, and the list shown is the clock's", async ({ page }) => {
  const clock = await open(page);
  clock.elsewhere((a) => a.alarms.push({ h: 21, m: 0, days: 127, on: true }));
  const posts = allPosts(page, '/api/alarms');
  const answer = await hold(page);
  await page.getByRole('switch', { name: 'Alarm 08:00' }).click();
  await expect.poll(() => posts.length).toBe(1);
  // The dialog keeps the list drawn with the tap, from before the other page's change
  await page.getByRole('button', { name: 'Edit alarm 06:30, Mon to Fri' }).click();
  const dialog = page.getByRole('dialog');
  await dialog.getByLabel('Time').fill('07:10');
  // The clock refuses the tap, and the page reads the list again behind the dialog
  const read = nextRead(page);
  answer();
  await read;
  await dialog.getByRole('button', { name: 'Save' }).click();
  await expect(dialog.getByText('Another page changed this list. Check it and try again.')).toBeVisible();
  expect(posts).toEqual([
    { v: v(), n: '2', a0: '6,30,62,1', a1: '8,0,65,1' },
    { v: v(), n: '2', a0: '7,10,62,1', a1: '8,0,65,1' },
  ]);
  await dialog.getByRole('button', { name: 'Cancel' }).click();
  await expect(rows(page)).toHaveText([/^06:30\s*Mon to Fri\s*On$/, /^08:00\s*Weekend\s*Off$/, /^21:00\s*Every day\s*On$/]);
});

test('a refused tap does not put its old list back over a list read since', async ({ page }) => {
  const clock = await open(page);
  clock.elsewhere((a) => a.alarms.push({ h: 21, m: 0, days: 127, on: true }));
  const posts = allPosts(page, '/api/alarms');
  const answer = await hold(page);
  // The read after the second refusal waits, so the list shown before it can be checked
  let reading = false;
  let read;
  const held = new Promise((r) => (read = r));
  await page.route('**/api/alarms', async (route) => {
    if (route.request().method() === 'GET' && posts.length === 2) {
      reading = true;
      await held;
    }
    return route.fallback();
  });
  await page.getByRole('switch', { name: 'Alarm 08:00' }).click();
  await page.getByRole('switch', { name: 'Alarm 06:30' }).click();
  await expect.poll(() => posts.length).toBe(1);
  answer();
  await expect.poll(() => reading).toBe(true);
  // The list read after the first refusal, not the one the first tap drew
  await expect(rows(page)).toHaveText([/^06:30\s*Mon to Fri\s*On$/, /^08:00\s*Weekend\s*Off$/, /^21:00\s*Every day\s*On$/]);
  read();
  await expect(rows(page)).toHaveText([/^06:30\s*Mon to Fri\s*On$/, /^08:00\s*Weekend\s*Off$/, /^21:00\s*Every day\s*On$/]);
});

test('the read after a change does not take back the next one on its way, and a tap made then builds on it', async ({ page }) => {
  await open(page);
  const posts = allPosts(page, '/api/alarms');
  const answers = await holdEach(page);
  await page.getByRole('switch', { name: 'Alarm 08:00' }).click();
  await page.getByRole('switch', { name: 'Alarm 06:30' }).click();
  await expect.poll(() => answers.length).toBe(1);
  const read = nextRead(page);
  answers[0]();
  await read;
  await expect.poll(() => answers.length).toBe(2);
  await expect(rows(page)).toHaveText([/^06:30.*Off$/, /^08:00.*On$/]);
  await page.getByRole('switch', { name: 'Alarm 08:00' }).click();
  answers[1]();
  await expect.poll(() => answers.length).toBe(3);
  answers[2]();
  await expect(rows(page)).toHaveText([/^06:30.*Off$/, /^08:00.*Off$/]);
  expect(posts).toEqual([
    { v: v(), n: '2', a0: '6,30,62,1', a1: '8,0,65,1' },
    { v: v(1), n: '2', a0: '6,30,62,0', a1: '8,0,65,1' },
    { v: v(2), n: '2', a0: '6,30,62,0', a1: '8,0,65,0' },
  ]);
  await expect(page.getByRole('status')).toHaveCount(0);
});

test('a change refused after a taken one puts the old list back, also when the read after it fails', async ({ page }) => {
  await open(page);
  const read = nextRead(page);
  await page.getByRole('switch', { name: 'Alarm 08:00' }).click();
  await read;
  await expect(rows(page)).toHaveText([/^06:30.*On$/, /^08:00.*On$/]);
  await page.route('**/api/alarms', (route) =>
    route.request().method() === 'POST' ? route.fulfill({ status: 500, contentType: 'text/plain', body: 'Could not save.' }) : route.abort(),
  );
  await page.getByRole('switch', { name: 'Alarm 06:30' }).click();
  await expect(page.getByRole('status').filter({ hasText: 'Could not save.' }).first()).toBeVisible();
  await expect(rows(page)).toHaveText([/^06:30.*On$/, /^08:00.*On$/]);
});

test('three changes on their way: the read after the first keeps the third drawn, and a tap made then keeps it', async ({ page }) => {
  await open(page);
  const posts = allPosts(page, '/api/alarms');
  const answers = await holdEach(page);
  await page.getByRole('switch', { name: 'Alarm 08:00' }).click();
  await page.getByRole('switch', { name: 'Alarm 06:30' }).click();
  await page.getByRole('switch', { name: 'Alarm 08:00' }).click();
  await expect.poll(() => answers.length).toBe(1);
  const read = nextRead(page);
  answers[0]();
  await read;
  await expect.poll(() => answers.length).toBe(2);
  await expect(rows(page)).toHaveText([/^06:30.*Off$/, /^08:00.*Off$/]);
  await page.getByRole('switch', { name: 'Alarm 06:30' }).click();
  answers[1]();
  await expect.poll(() => answers.length).toBe(3);
  answers[2]();
  await expect.poll(() => answers.length).toBe(4);
  answers[3]();
  await expect(rows(page)).toHaveText([/^06:30.*On$/, /^08:00.*Off$/]);
  expect(posts).toEqual([
    { v: v(), n: '2', a0: '6,30,62,1', a1: '8,0,65,1' },
    { v: v(1), n: '2', a0: '6,30,62,0', a1: '8,0,65,1' },
    { v: v(2), n: '2', a0: '6,30,62,0', a1: '8,0,65,0' },
    { v: v(3), n: '2', a0: '6,30,62,1', a1: '8,0,65,0' },
  ]);
});

test('a dialog saved after a refused tap is not drawn, so a tap made while it is sent builds on the clock list', async ({ page }) => {
  const clock = await open(page);
  clock.elsewhere((a) => a.alarms.push({ h: 21, m: 0, days: 127, on: true }));
  const posts = allPosts(page, '/api/alarms');
  const answers = await holdEach(page);
  await page.getByRole('switch', { name: 'Alarm 08:00' }).click();
  await expect.poll(() => answers.length).toBe(1);
  await page.getByRole('button', { name: 'Edit alarm 06:30, Mon to Fri' }).click();
  const dialog = page.getByRole('dialog');
  await dialog.getByLabel('Time').fill('07:10');
  const read = nextRead(page);
  answers[0]();
  await read;
  await dialog.getByRole('button', { name: 'Save' }).click();
  await expect.poll(() => answers.length).toBe(2);
  // Closed while its change is sent: the list shown is the clock's
  await dialog.getByRole('button', { name: 'Cancel' }).click();
  await expect(rows(page)).toHaveText([/^06:30\s*Mon to Fri\s*On$/, /^08:00\s*Weekend\s*Off$/, /^21:00\s*Every day\s*On$/]);
  await page.getByRole('switch', { name: 'Alarm 08:00' }).click();
  answers[1]();
  await expect.poll(() => answers.length).toBe(3);
  answers[2]();
  await expect(rows(page)).toHaveText([/^06:30\s*Mon to Fri\s*On$/, /^08:00\s*Weekend\s*On$/, /^21:00\s*Every day\s*On$/]);
  expect(posts).toEqual([
    { v: v(), n: '2', a0: '6,30,62,1', a1: '8,0,65,1' },
    { v: v(), n: '2', a0: '7,10,62,1', a1: '8,0,65,1' },
    { v: v(1), n: '3', a0: '6,30,62,1', a1: '8,0,65,1', a2: '21,0,127,1' },
  ]);
});

test('a change the clock did not answer is not taken as a refusal: the next one stays drawn while it is sent', async ({ page }) => {
  await open(page);
  const posts = allPosts(page, '/api/alarms');
  const answers = [];
  await page.route('**/api/alarms', async (route) => {
    if (route.request().method() !== 'POST') return route.fallback();
    if (answers.length === 0) {
      await new Promise((r) => answers.push(r));
      return route.abort();
    }
    await new Promise((r) => answers.push(r));
    return route.fallback();
  });
  await page.getByRole('switch', { name: 'Alarm 08:00' }).click();
  await page.getByRole('switch', { name: 'Alarm 06:30' }).click();
  await expect.poll(() => answers.length).toBe(1);
  answers[0]();
  await expect(page.getByRole('status').filter({ hasText: 'The clock did not answer.' }).first()).toBeVisible();
  await expect.poll(() => answers.length).toBe(2);
  await expect(rows(page)).toHaveText([/^06:30.*Off$/, /^08:00.*On$/]);
  await page.getByRole('switch', { name: 'Alarm 06:30' }).click();
  answers[1]();
  await expect.poll(() => answers.length).toBe(3);
  answers[2]();
  await expect(rows(page)).toHaveText([/^06:30.*On$/, /^08:00.*On$/]);
  expect(posts).toEqual([
    { v: v(), n: '2', a0: '6,30,62,1', a1: '8,0,65,1' },
    { v: v(), n: '2', a0: '6,30,62,0', a1: '8,0,65,1' },
    { v: v(1), n: '2', a0: '6,30,62,1', a1: '8,0,65,1' },
  ]);
});

test('a read when the screen opens again keeps a change on its way drawn, and a tap made then builds on it', async ({ page }) => {
  await open(page);
  const posts = allPosts(page, '/api/alarms');
  const answers = await holdEach(page);
  await page.getByRole('switch', { name: 'Alarm 08:00' }).click();
  await expect.poll(() => answers.length).toBe(1);
  await page.evaluate(() => (location.hash = '#home'));
  // The read when the screen opens again says max 9, so the page shows when it is drawn
  await page.route('**/api/alarms', (route) => (route.request().method() === 'GET' ? route.fulfill({ json: { ...sample('alarms'), max: 9 } }) : route.fallback()), { times: 1 });
  await page.evaluate(() => (location.hash = '#alarms'));
  await expect(card(page, 'Alarms')).toContainText('2 of 9 alarms.');
  await expect(rows(page)).toHaveText([/^06:30.*On$/, /^08:00.*On$/]);
  await page.getByRole('switch', { name: 'Alarm 06:30' }).click();
  answers[0]();
  await expect.poll(() => answers.length).toBe(2);
  answers[1]();
  await expect(rows(page)).toHaveText([/^06:30.*Off$/, /^08:00.*On$/]);
  expect(posts).toEqual([
    { v: v(), n: '2', a0: '6,30,62,1', a1: '8,0,65,1' },
    { v: v(1), n: '2', a0: '6,30,62,0', a1: '8,0,65,1' },
  ]);
});

test('when the reads fail, a second refusal does not put back the list the first refused tap drew', async ({ page }) => {
  const clock = await open(page);
  clock.elsewhere((a) => a.alarms.push({ h: 21, m: 0, days: 127, on: true }));
  const posts = allPosts(page, '/api/alarms');
  const answer = await hold(page);
  await page.route('**/api/alarms', (route) => (route.request().method() === 'GET' && posts.length > 0 ? route.abort() : route.fallback()));
  await page.getByRole('switch', { name: 'Alarm 08:00' }).click();
  await page.getByRole('switch', { name: 'Alarm 06:30' }).click();
  await expect.poll(() => posts.length).toBe(1);
  answer();
  await expect.poll(() => posts.length).toBe(2);
  await expect(page.getByRole('status').filter({ hasText: 'Another page changed this list. Check it and try again.' })).toHaveCount(2);
  // Both refused and nothing read since: the list as it was read first
  await expect(rows(page)).toHaveText([/^06:30\s*Mon to Fri\s*On$/, /^08:00\s*Weekend\s*Off$/]);
});

test('a list another page changed: the clock refuses, the page says so and reads the list again', async ({ page }) => {
  const clock = await open(page);
  clock.elsewhere((a) => a.alarms.push({ h: 21, m: 0, days: 127, on: true }));
  const off = page.getByRole('switch', { name: 'Alarm 08:00' });
  const sent = nextPost(page, '/api/alarms');
  await off.click();
  expect((await sent).v).toBe(v());
  await expect(page.getByRole('status').filter({ hasText: 'Another page changed this list. Check it and try again.' })).toBeVisible();
  await expect(off).toHaveAttribute('aria-checked', 'false');
  await expect(rows(page)).toHaveText([/^06:30/, /^08:00\s*Weekend\s*Off$/, /^21:00\s*Every day\s*On$/]);
  // Tapped again, the change goes with the version read after
  const again = nextPost(page, '/api/alarms');
  await off.click();
  expect(await again).toEqual({ v: v(1), n: '3', a0: '6,30,62,1', a1: '8,0,65,1', a2: '21,0,127,1' });
  await expect(off).toHaveAttribute('aria-checked', 'true');
});

test('a clock that sends no version gets no v', async ({ page }) => {
  await open(page, { change: (a) => delete a.version });
  const sent = nextPost(page, '/api/alarms');
  await page.getByRole('switch', { name: 'Alarm 08:00' }).click();
  expect(await sent).toEqual({ n: '2', a0: '6,30,62,1', a1: '8,0,65,1' });
});

test('a change refused for the PIN opens the PIN dialog', async ({ page }) => {
  await open(page);
  await refuse(page, 403, 'Enter the PIN first.');
  await page.getByRole('switch', { name: 'Alarm 08:00' }).click();
  await expect(page.getByRole('dialog').getByRole('heading', { name: 'Sign in' })).toBeVisible();
});

test('alarms that could not be read, and Try again', async ({ page }) => {
  await clockState(page);
  let fail = true;
  await page.route('**/api/alarms', (route) => (fail ? route.fulfill({ status: 500, body: '' }) : route.fallback()));
  await page.goto('/#alarms');
  await expect(page.getByText('The alarms could not be read.')).toBeVisible();
  fail = false;
  await page.getByRole('button', { name: 'Try again' }).click();
  await expect(rows(page)).toHaveCount(2);
});
