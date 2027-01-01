// What happens between Play and the HUB in a build with accounts: the session check.
const { test, expect } = require('@playwright/test');
const game = require('./game');
const api = require('./api');

test.skip(process.env.PP_ACCOUNTS === '0', 'needs a build with PP_ACCOUNTS');

const form = (page) => page.locator('#account');
const message = (page) => page.locator('#account [role=status]');
const field = (page) => page.locator('#account-username');

async function start(page) {
  await game.open(page);
  await game.play(page);
}

async function logIn(page) {
  await start(page);
  await field(page).fill('Panda_1');
  await page.locator('#account-password').fill('correct horse battery');
  await page.getByRole('button', { name: 'Login', exact: true }).click();
  await expect(form(page)).toHaveCount(0);
}

// One press of Settings' first row, which writes the save.
async function lowerVolume(page) {
  await page.waitForTimeout(500);
  await game.openSettings(page);
  await game.press(page, 'ArrowLeft');
}

const volume = async (page) => (await game.readSave(page))?.settings.masterVolume;

test('stays logged in across a reload and in a new browser context', async ({ page, context, browser }) => {
  const server = await api.accounts(context);
  await logIn(page);
  await lowerVolume(page);
  await expect.poll(() => volume(page)).toBeCloseTo(0.7);
  await expect.poll(() => server.data?.settings.masterVolume, { timeout: 30_000 }).toBeCloseTo(0.7);

  await page.reload();
  await start(page);
  await expect(form(page)).toHaveCount(0);
  await lowerVolume(page); // the HUB, with the kept save
  await expect.poll(() => volume(page)).toBeCloseTo(0.6);

  // As after a browser restart: only what the browser stores comes back.
  const later = await browser.newContext({ storageState: await context.storageState() });
  await api.accounts(later, server);
  const next = await later.newPage();
  await start(next);
  await expect(form(next)).toHaveCount(0);
  await later.close();
});

test('returns to login when the session has ended, leaving the save alone', async ({ page, context }) => {
  await api.accounts(context);
  await logIn(page);
  await lowerVolume(page);
  await expect.poll(() => volume(page)).toBeCloseTo(0.7);

  await context.clearCookies();
  await page.reload();
  await start(page);
  await expect(field(page)).toBeFocused();
  await expect(message(page)).toHaveText('');
  // What a hidden or closing tab does must not write an unloaded, empty game.
  await page.evaluate(() => window.dispatchEvent(new Event('pagehide')));
  await page.waitForTimeout(1000);
  expect(await volume(page)).toBeCloseTo(0.7);
});

test('offers to try again when the server cannot be reached', async ({ page, context }) => {
  const server = await api.accounts(context);
  server.down = true;
  await start(page);
  await expect(message(page)).toContainText("Can't reach the server");
  await expect(field(page)).toHaveCount(0);
  const retry = page.getByRole('button', { name: 'Try again' });
  await expect(retry).toBeFocused();
  server.down = false;
  await page.keyboard.press('Enter');
  await expect(field(page)).toBeFocused();
});

test('keeps a second tab waiting until the first is closed', async ({ page, context }) => {
  await api.accounts(context);
  await logIn(page);
  const second = await context.newPage();
  await start(second);
  await expect(message(second)).toContainText('another tab');
  await expect(second.locator('#account input, #account button')).toHaveCount(0);

  await page.close();
  // It reloads, to read what the first tab saved.
  await expect(second.locator('#play')).toBeVisible({ timeout: 60_000 });
  await game.play(second);
  await expect(form(second)).toHaveCount(0);
});

test('brings the save to a browser that has never had it, and asks when two differ', async ({ page, context, browser }) => {
  const server = await api.accounts(context);
  await logIn(page);
  await lowerVolume(page);
  await expect.poll(() => server.data?.settings.masterVolume, { timeout: 30_000 }).toBeCloseTo(0.7);

  const other = await browser.newContext();
  await api.accounts(other, server);
  const second = await other.newPage();
  await logIn(second);
  await expect.poll(async () => (await game.readSave(second))?.settings.masterVolume).toBeCloseTo(0.7);
  await other.close();

  // Another device writes, then this one changes something: the cloud save is chosen.
  server.data = { ...server.data, settings: { ...server.data.settings, masterVolume: 0.2 } };
  server.revision += 1;
  await game.press(page, 'ArrowLeft');
  await page.waitForTimeout(18_000); // past the gap between uploads
  await game.press(page, 'Enter'); // "Use cloud save" is selected
  await expect.poll(() => volume(page)).toBeCloseTo(0.2);
  expect(server.data.settings.masterVolume).toBeCloseTo(0.2);
});

test('logs out from the pause menu and leaves nothing behind for the next player', async ({ page, context }) => {
  const server = await api.accounts(context);
  await logIn(page);
  await lowerVolume(page);
  await game.press(page, 'Escape', 'Escape'); // out of Settings and the pause menu
  // Pause, up to the last row, then confirm.
  await game.press(page, 'p', 'ArrowUp', 'Enter', 'ArrowDown', 'Enter');
  await expect(field(page)).toBeFocused({ timeout: 30_000 });
  await expect(field(page)).toHaveValue('');
  expect(server.data.settings.masterVolume).toBeCloseTo(0.7);
  await expect.poll(() => game.readSave(page)).toBeNull();

  await page.reload();
  await start(page);
  await expect(field(page)).toBeFocused();
});

// The login form takes the keyboard while Enter is still down, so the game never sees the key
// come back up. It must not go on thinking Enter is held.
test('hears Enter again after it was still down at logout', async ({ page, context }) => {
  await api.accounts(context);
  await logIn(page);
  await page.waitForTimeout(1500);
  await game.press(page, 'p', 'ArrowUp', 'Enter', 'ArrowDown');
  await page.keyboard.down('Enter');
  await expect(field(page)).toBeFocused({ timeout: 30_000 });
  await page.keyboard.up('Enter');

  await field(page).fill('Panda_1');
  await page.locator('#account-password').fill('correct horse battery');
  await page.getByRole('button', { name: 'Login', exact: true }).click();
  await expect(form(page)).toHaveCount(0);
  await page.waitForTimeout(1500);

  await game.press(page, 'p', 'ArrowUp', 'Enter', 'ArrowDown', 'Enter');
  await expect(field(page)).toBeFocused({ timeout: 30_000 });
});
