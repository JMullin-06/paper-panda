// The login screens in a build made with -DPP_ACCOUNTS=ON. The API is answered by the test,
// so no backend is needed. PP_ACCOUNTS=0 skips them, for a build without the screens.
const { test, expect } = require('@playwright/test');
const game = require('./game');

test.skip(process.env.PP_ACCOUNTS === '0', 'needs a build with PP_ACCOUNTS');

const PASSWORD = 'correct horse battery';

// Answers every API call with `replies` in turn (the last repeats) and records the requests.
// The session check before the form finds nobody, and is not counted.
async function api(page, ...replies) {
  const requests = [];
  await page.route('**/api/**', async (route) => {
    if (new URL(route.request().url()).pathname === '/api/save') {
      return route.fulfill({ status: 200, json: { revision: 0, data: null } });
    }
    if (route.request().method() === 'GET') return route.fulfill({ status: 401, json: {} });
    requests.push(route.request());
    const reply = replies[Math.min(requests.length, replies.length) - 1];
    if (reply.delay) await new Promise((resolve) => setTimeout(resolve, reply.delay));
    if (reply.abort) return route.abort();
    await route.fulfill({ status: reply.status, headers: reply.headers, json: reply.body || {} });
  });
  return requests;
}

async function start(page) {
  await game.open(page);
  await game.play(page);
  await expect(page.locator('#account-username')).toBeFocused();
}

async function fill(page, confirm) {
  await page.locator('#account-username').fill('Panda_1');
  await page.locator('#account-password').fill(PASSWORD);
  if (confirm !== undefined) await page.locator('#account-confirm').fill(confirm);
}

const button = (page, name) => page.getByRole('button', { name, exact: true });
const message = (page) => page.locator('#account [role=status]');
const signedIn = { status: 200, body: { accountId: '11111111-1111-4111-8111-111111111111', username: 'Panda_1' } };

test('logs in from the keyboard, sending one request however often Enter is pressed', async ({ page }) => {
  const requests = await api(page, { ...signedIn, delay: 1500 });
  await start(page);
  await page.keyboard.type('Panda_1'); // letters the game also binds: they must reach the field
  await page.keyboard.press('Tab');
  await page.keyboard.type('wasd e p 12345');
  await expect(page.locator('#account-password')).toHaveValue('wasd e p 12345');
  await page.keyboard.press('Enter');
  await expect(button(page, 'Please wait…')).toBeDisabled();
  await expect(message(page)).toContainText('Logging in');
  await page.keyboard.press('Enter');
  await page.keyboard.press('Enter');
  await expect(page.locator('#account')).toHaveCount(0);
  await expect(page.locator('#canvas')).toBeFocused();
  expect(requests).toHaveLength(1);
  expect(requests[0].headers()['x-pp-request']).toBe('1');
  expect(requests[0].postDataJSON()).toEqual({ username: 'Panda_1', password: 'wasd e p 12345' });
  // The game has the keyboard again.
  await game.openSettings(page);
  await game.press(page, 'ArrowLeft');
  await expect.poll(async () => (await game.readSave(page))?.settings.masterVolume).toBeCloseTo(0.7);
});

test('explains refusals and lets the player try again', async ({ page }) => {
  await api(page, { status: 401 }, { status: 429, headers: { 'Retry-After': '30' } }, { abort: true },
    { status: 200 }, signedIn);
  await start(page);
  const expected = ['Wrong username or password', 'Try again in 30 seconds', "Can't reach the server",
    'Something went wrong'];
  for (const text of expected) {
    await fill(page);
    await button(page, 'Login').click();
    await expect(message(page)).toContainText(text);
  }
  await fill(page);
  await button(page, 'Login').click();
  await expect(page.locator('#account')).toHaveCount(0);
});

test('creates an account, checking the fields first', async ({ page }) => {
  const requests = await api(page, { status: 409 }, { ...signedIn, status: 201 });
  await start(page);
  await button(page, 'Create Account').click();
  await expect(page.locator('#account-confirm')).toBeVisible();
  await fill(page, 'something else');
  await button(page, 'Create Account').click();
  await expect(message(page)).toContainText('do not match');
  expect(requests).toHaveLength(0);
  await fill(page, PASSWORD);
  await button(page, 'Create Account').click();
  await expect(message(page)).toContainText('taken');
  await button(page, 'Create Account').click();
  await expect(page.locator('#account')).toHaveCount(0);
  expect(new URL(requests[1].url()).pathname).toBe('/api/register');
});

test('goes back with Escape and clears the password', async ({ page }) => {
  await api(page, { status: 500 }); // nothing is submitted
  await start(page);
  await button(page, 'Create Account').click();
  await fill(page, PASSWORD);
  await page.keyboard.press('Escape');
  await expect(page.locator('#account-confirm')).toHaveCount(0);
  await expect(page.locator('#account-username')).toHaveValue('Panda_1');
  await expect(page.locator('#account-password')).toHaveValue('');
});

test('the form follows the picture when the window changes size', async ({ page }) => {
  await api(page, { status: 500 }); // nothing is submitted
  await start(page);
  for (const size of [{ width: 1280, height: 800 }, { width: 800, height: 700 }]) {
    await page.setViewportSize(size);
    await expect.poll(async () => {
      const canvas = await page.locator('#canvas').boundingBox();
      const field = await page.locator('#account-username').boundingBox();
      // 220 of the picture's 640 columns, whichever way it is letterboxed.
      const picture = Math.min(canvas.width, canvas.height * 16 / 9);
      return Math.abs(field.width - picture * 220 / 640);
    }).toBeLessThan(3);
  }
});
