// Settings: the groups and their tiles, each control drawn from the clock's
// settings and sending its fields, the zone search, the welcome text filter,
// the place, power saving asked first, the CPU speed, and a refusal.
import { expect, test } from '@playwright/test';
import { clockSettings, clockState, nextPost } from './clock.js';

const tiles = (page) => page.getByRole('navigation', { name: 'Groups' });

async function open(page, change) {
  await clockState(page);
  await clockSettings(page, change);
  await page.goto('/#settings');
  await expect(tiles(page)).toBeVisible();
}

// Shows a group by its tile.
async function group(page, name) {
  await tiles(page).getByRole('button', { name, exact: true }).click();
  await expect(tiles(page).getByRole('button', { name, exact: true })).toHaveAttribute('aria-current', 'page');
}

test('the groups: Time first, one at a time, each tile shows its group', async ({ page }) => {
  await open(page);
  await expect(tiles(page).getByRole('button')).toHaveText(['Time', 'Brightness', 'Sound', 'Scroll', 'Place', 'Power', 'Home Assistant']);
  await expect(tiles(page).getByRole('button', { name: 'Time' })).toHaveAttribute('aria-current', 'page');
  await expect(page.getByRole('slider', { name: 'Day brightness' })).toHaveCount(0);
  // Each group: the line under its name, its first control, and how a change is sent.
  const GROUPS = [
    ['Time', '2 settings · Time zone, Clock face', page.getByRole('button', { name: 'Time zone' }), 'A change goes to the clock at once'],
    ['Brightness', '4 settings · Dim by, Day brightness, Night brightness, Night hours', page.getByRole('slider', { name: 'Day brightness' }), 'A change goes to the clock at once'],
    ['Sound', '1 setting · Hourly chime', page.getByRole('switch', { name: 'Hourly chime' }), 'A change goes to the clock at once'],
    ['Scroll', '2 settings · Info scroll, Welcome text', page.getByLabel('Welcome text'), 'Typed text goes with its Save button'],
    ['Place', '1 setting · Place for sun times', page.getByLabel('Latitude'), 'Typed text goes with its Save button'],
    ['Power', '2 settings · Power saving, CPU speed', page.getByRole('switch', { name: 'Power saving' }), 'A change goes to the clock at once'],
    ['Home Assistant', '3 settings · Home Assistant, Broker, Login', page.getByRole('switch', { name: 'Home Assistant' }), 'Typed text goes with its Save button'],
  ];
  for (const [name, sub, control, how] of GROUPS) {
    await group(page, name);
    await expect(page.getByText(sub, { exact: true })).toBeVisible();
    await expect(control).toBeVisible();
    await expect(page.getByText(how)).toBeVisible();
    // Only the group shown is marked on its tile.
    await expect(tiles(page).locator('[aria-current]')).toHaveText([name]);
  }
});

test('draws every setting from the clock', async ({ page }) => {
  await open(page);
  await expect(page.getByRole('button', { name: 'Time zone' })).toHaveText('Asia / Kolkata');
  await expect(page.getByRole('radiogroup', { name: 'Clock face' }).getByRole('radio', { name: '24 hour' })).toHaveAttribute('aria-checked', 'true');
  await group(page, 'Brightness');
  await expect(page.getByRole('radiogroup', { name: 'Dim by' }).getByRole('radio', { name: 'Sun' })).toHaveAttribute('aria-checked', 'true');
  await expect(page.getByRole('slider', { name: 'Day brightness' })).toHaveValue('10');
  await expect(page.getByRole('slider', { name: 'Night brightness' })).toHaveValue('5');
  await expect(page.getByLabel('Night from')).toHaveValue('21');
  await expect(page.getByLabel('Night to')).toHaveValue('7');
  await expect(page.getByLabel('Night from').locator('option:checked')).toHaveText('21:00');
  await group(page, 'Sound');
  await expect(page.getByRole('switch', { name: 'Hourly chime' })).toHaveAttribute('aria-checked', 'false');
  await expect(page.getByText('Quiet in the night hours, 21:00 to 07:00.')).toBeVisible();
  await group(page, 'Scroll');
  await expect(page.getByLabel('Info scroll').locator('option:checked')).toHaveText('Every 2 min 30 s');
  await expect(page.getByLabel('Welcome text')).toHaveValue('Arduino 32x8 GPS Clock');
  await expect(page.getByLabel('Characters used')).toHaveText('22 / 32');
  await group(page, 'Place');
  await expect(page.getByLabel('Latitude')).toHaveValue('17.39');
  await expect(page.getByLabel('Longitude')).toHaveValue('78.49');
  await group(page, 'Power');
  await expect(page.getByRole('switch', { name: 'Power saving' })).toHaveAttribute('aria-checked', 'false');
});

test('the zone search finds Asia/Kolkata and sends it with its rule', async ({ page }) => {
  await open(page, (s) => Object.assign(s, { zone: 'Europe/London', rule: 'GMT0BST,M3.5.0/1,M10.5.0' }));
  await page.getByRole('button', { name: 'Time zone' }).click();
  const dialog = page.getByRole('dialog');
  await expect(dialog.getByRole('option')).toHaveCount(461);
  await dialog.getByLabel('Search zones').fill('kolkata');
  await expect(dialog.getByRole('option')).toHaveText(['Asia / Kolkata']);
  const sent = nextPost(page, '/api/settings');
  await dialog.getByRole('option', { name: 'Asia / Kolkata' }).click();
  expect(await sent).toEqual({ zone: 'Asia/Kolkata', rule: 'IST-5:30' });
  await expect(dialog).toHaveCount(0);
  await expect(page.getByRole('button', { name: 'Time zone' })).toHaveText('Asia / Kolkata');
});

test('a zone name with a space finds the one with an underscore', async ({ page }) => {
  await open(page);
  await page.getByRole('button', { name: 'Time zone' }).click();
  const dialog = page.getByRole('dialog');
  await dialog.getByLabel('Search zones').fill('new york');
  const sent = nextPost(page, '/api/settings');
  await dialog.getByRole('option', { name: 'America / New York' }).click();
  expect(await sent).toEqual({ zone: 'America/New_York', rule: 'EST5EDT,M3.2.0,M11.1.0' });
});

test.describe('a clock whose zone came from its build', () => {
  test.use({ timezoneId: 'Asia/Kolkata' });

  test("shows the phone's zone and asks to save it", async ({ page }) => {
    await open(page, (s) => Object.assign(s, { zone: '', rule: 'IST-5:30' }));
    await expect(page.getByText('This phone is in Asia/Kolkata. Save it to the clock?')).toBeVisible();
    await expect(page.getByRole('button', { name: 'Time zone' })).toHaveText('Asia / Kolkata');
    const sent = nextPost(page, '/api/settings');
    await page.getByRole('button', { name: 'Save Asia/Kolkata' }).click();
    expect(await sent).toEqual({ zone: 'Asia/Kolkata', rule: 'IST-5:30' });
    await expect(page.getByText('This phone is in Asia/Kolkata.')).toHaveCount(0);
  });
});

test('the clock face, the dimming mode and the night hours each send their field', async ({ page }) => {
  await open(page);
  let sent = nextPost(page, '/api/settings');
  await page.getByRole('radiogroup', { name: 'Clock face' }).getByRole('radio', { name: '12 hour' }).click();
  expect(await sent).toEqual({ h24: '0' });
  // The hours lists follow the clock face.
  await group(page, 'Brightness');
  await expect(page.getByLabel('Night from').locator('option:checked')).toHaveText('9:00 PM');
  sent = nextPost(page, '/api/settings');
  await page.getByRole('radiogroup', { name: 'Dim by' }).getByRole('radio', { name: 'Light sensor' }).click();
  expect(await sent).toEqual({ briMode: 'ldr' });
  await expect(page.getByText('Follows the light sensor.')).toBeVisible();
  sent = nextPost(page, '/api/settings');
  await page.getByRole('radiogroup', { name: 'Dim by' }).getByRole('radio', { name: 'Hours' }).click();
  expect(await sent).toEqual({ briMode: 'hours' });
  sent = nextPost(page, '/api/settings');
  await page.getByLabel('Night from').selectOption('22');
  expect(await sent).toEqual({ nightFrom: '22' });
  sent = nextPost(page, '/api/settings');
  await page.getByLabel('Night to').selectOption('6');
  expect(await sent).toEqual({ nightTo: '6' });
  await group(page, 'Sound');
  await expect(page.getByText('Quiet in the night hours, 10:00 PM to 6:00 AM.')).toBeVisible();
});

test('Sun without a place says to set the place', async ({ page }) => {
  await open(page, (s) => Object.assign(s, { lat: null, lon: null }));
  await group(page, 'Brightness');
  await expect(page.getByText('Set the place under Place. Without it the clock cannot tell sunset.')).toBeVisible();
  await group(page, 'Place');
  await expect(page.getByLabel('Latitude')).toHaveValue('');
});

test('a brightness slider sends its value once it stops', async ({ page }) => {
  await open(page);
  await group(page, 'Brightness');
  const posts = [];
  page.on('request', (r) => r.method() === 'POST' && posts.push(r.postData()));
  const day = page.getByRole('slider', { name: 'Day brightness' });
  await day.focus();
  const sent = nextPost(page, '/api/settings');
  for (let i = 0; i < 3; i++) await page.keyboard.press('ArrowRight');
  expect(await sent).toEqual({ dayBri: '13' });
  expect(posts).toEqual(['dayBri=13']);
  await expect(day).toHaveValue('13');
  const night = page.getByRole('slider', { name: 'Night brightness' });
  await night.focus();
  const nightSent = nextPost(page, '/api/settings');
  await page.keyboard.press('Home');
  expect(await nightSent).toEqual({ nightBri: '0' });
});

test('the chime and the info scroll', async ({ page }) => {
  await open(page);
  await group(page, 'Sound');
  let sent = nextPost(page, '/api/settings');
  await page.getByRole('switch', { name: 'Hourly chime' }).click();
  expect(await sent).toEqual({ chime: '1' });
  await expect(page.getByRole('switch', { name: 'Hourly chime' })).toHaveAttribute('aria-checked', 'true');
  await group(page, 'Scroll');
  await expect(page.getByLabel('Info scroll').locator('option')).toHaveText(['Every 1 min', 'Every 2 min 30 s', 'Every 5 min', 'Every 10 min', 'Every 15 min', 'Every 30 min', 'Every 60 min']);
  sent = nextPost(page, '/api/settings');
  await page.getByLabel('Info scroll').selectOption('600');
  expect(await sent).toEqual({ infoEvery: '600' });
});

test('the welcome text keeps only what the clock can show, as it is typed', async ({ page }) => {
  await open(page);
  await group(page, 'Scroll');
  const box = page.getByLabel('Welcome text');
  await box.fill('');
  await expect(page.getByRole('button', { name: 'Save', exact: true })).toBeEnabled();
  await box.pressSequentially('\u201CHi\u201D \u2018you\u2019 \u2014 caf\u00E9\u2026 \u{1F600}okay');
  await expect(box).toHaveValue('"Hi" \'you\' - caf... okay');
  await expect(page.getByLabel('Characters used')).toHaveText('24 / 32');
  // A paste is cut to 32 characters.
  await box.fill('x'.repeat(40));
  await expect(box).toHaveValue('x'.repeat(32));
  await box.fill('Good morning \u2013 home');
  await expect(box).toHaveValue('Good morning - home');
  const sent = nextPost(page, '/api/settings');
  await page.getByRole('button', { name: 'Save', exact: true }).click();
  expect(await sent).toEqual({ welcome: 'Good morning - home' });
  await expect(page.getByRole('status').filter({ hasText: 'Welcome text saved.' })).toBeVisible();
});

test('the place: typed, checked, rounded to 2 decimals, and cleared', async ({ page }) => {
  await open(page);
  await group(page, 'Place');
  await expect(page.getByText('cannot share this phone\'s place with a page on plain http')).toBeVisible();
  const lat = page.getByLabel('Latitude');
  const lon = page.getByLabel('Longitude');
  await lat.fill('95');
  await page.getByRole('button', { name: 'Save place' }).click();
  await expect(page.getByText('Latitude is a number from -90 to 90.')).toBeVisible();
  await lat.fill('12.971598');
  await lon.fill('');
  await page.getByRole('button', { name: 'Save place' }).click();
  await expect(page.getByText('Type both, or clear both.')).toBeVisible();
  await lon.fill('-181');
  await page.getByRole('button', { name: 'Save place' }).click();
  await expect(page.getByText('Longitude is a number from -180 to 180.')).toBeVisible();
  await lon.fill('77.594566');
  let sent = nextPost(page, '/api/settings');
  await page.getByRole('button', { name: 'Save place' }).click();
  expect(await sent).toEqual({ lat: '12.97', lon: '77.59' });
  await expect(lat).toHaveValue('12.97');
  await expect(lon).toHaveValue('77.59');
  sent = nextPost(page, '/api/settings');
  await page.getByRole('button', { name: 'Clear' }).click();
  expect(await sent).toEqual({ lat: '', lon: '' });
  await expect(lat).toHaveValue('');
  await expect(lon).toHaveValue('');
});

test('power saving is asked first, and turns off at once', async ({ page }) => {
  await open(page);
  await group(page, 'Power');
  const power = page.getByRole('switch', { name: 'Power saving' });
  await expect(page.getByText('it wakes every 30 min to get the time. Hold the button for 5 s to wake it for 10 min.')).toBeVisible();
  await power.click();
  const ask = page.getByRole('dialog');
  await expect(ask).toContainText('this page loses it');
  await ask.getByRole('button', { name: 'Not now' }).click();
  await expect(power).toHaveAttribute('aria-checked', 'false');
  await power.click();
  let sent = nextPost(page, '/api/settings');
  await page.getByRole('dialog').getByRole('button', { name: 'Turn on' }).click();
  expect(await sent).toEqual({ saving: '1' });
  await expect(power).toHaveAttribute('aria-checked', 'true');
  sent = nextPost(page, '/api/settings');
  await power.click();
  expect(await sent).toEqual({ saving: '0' });
});

test('the CPU speed: the speeds the board has, each sent as picked', async ({ page }) => {
  await open(page);
  await group(page, 'Power');
  const speed = page.getByRole('radiogroup', { name: 'CPU speed' });
  await expect(speed.getByRole('radio')).toHaveText(['80 MHz', '160 MHz', '240 MHz']);
  await expect(speed.getByRole('radio', { name: '240 MHz' })).toHaveAttribute('aria-checked', 'true');
  await expect(page.getByText("240 MHz is the board's own speed.")).toBeVisible();
  let sent = nextPost(page, '/api/settings');
  await speed.getByRole('radio', { name: '80 MHz' }).click();
  expect(await sent).toEqual({ cpu: '80' });
  await expect(speed.getByRole('radio', { name: '80 MHz' })).toHaveAttribute('aria-checked', 'true');
  sent = nextPost(page, '/api/settings');
  await speed.getByRole('radio', { name: '240 MHz' }).click();
  expect(await sent).toEqual({ cpu: '240' });
  await expect(speed.getByRole('radio', { name: '240 MHz' })).toHaveAttribute('aria-checked', 'true');
});

test('the CPU speed on a C3 stops at 160 and says power saving wins', async ({ page }) => {
  await open(page, (s) => Object.assign(s, { cpu: 80, cpuOwn: 160, cpuTop: 160, saving: true }));
  await group(page, 'Power');
  const speed = page.getByRole('radiogroup', { name: 'CPU speed' });
  await expect(speed.getByRole('radio')).toHaveText(['80 MHz', '160 MHz']);
  await expect(speed.getByRole('radio', { name: '80 MHz' })).toHaveAttribute('aria-checked', 'true');
  await expect(page.getByText('Power saving runs it at 80 MHz while it is on.')).toBeVisible();
});

test('the D1 mini has no CPU speed row', async ({ page }) => {
  await open(page, (s) => Object.assign(s, { cpu: 0, cpuOwn: 80, cpuTop: 80 }));
  await group(page, 'Power');
  await expect(page.getByText('1 setting · Power saving')).toBeVisible();
  await expect(page.getByRole('radiogroup', { name: 'CPU speed' })).toHaveCount(0);
});

test("a refusal shows the clock's reason and puts the value back", async ({ page }) => {
  await open(page);
  await page.route('**/api/settings', (route) => (route.request().method() === 'POST' ? route.fulfill({ status: 400, contentType: 'text/plain', body: 'The chime needs a buzzer.' }) : route.fallback()));
  await group(page, 'Sound');
  const chime = page.getByRole('switch', { name: 'Hourly chime' });
  await chime.click();
  await expect(page.getByRole('status').filter({ hasText: 'The chime needs a buzzer.' })).toBeVisible();
  await expect(chime).toHaveAttribute('aria-checked', 'false');
});

test('a change refused for the PIN opens the PIN dialog, which signs in', async ({ page }) => {
  await open(page);
  await page.route('**/api/settings', (route) => (route.request().method() === 'POST' ? route.fulfill({ status: 403, contentType: 'text/plain', body: 'Enter the PIN first.' }) : route.fallback()));
  await page.route('**/api/auth', (route) => route.fulfill({ contentType: 'text/plain', body: 'Signed in.' }));
  await group(page, 'Sound');
  await page.getByRole('switch', { name: 'Hourly chime' }).click();
  const dialog = page.getByRole('dialog');
  await expect(dialog.getByRole('heading', { name: 'Sign in' })).toBeVisible();
  // The PIN refusal is not said as a note: the dialog says it.
  await expect(page.getByRole('status').filter({ hasText: 'Enter the PIN first.' })).toHaveCount(0);
  const sent = nextPost(page, '/api/auth');
  await dialog.getByLabel('PIN').fill('123456');
  await dialog.getByRole('button', { name: 'Sign in' }).click();
  expect(await sent).toEqual({ pin: '123456' });
  await expect(dialog).toHaveCount(0);
  await expect(page.getByRole('banner').getByRole('button', { name: 'Signed in' })).toBeVisible();
});
