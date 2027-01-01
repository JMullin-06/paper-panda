// One whole life of two accounts, with nothing faked.
const { test, expect } = require('@playwright/test');
const game = require('../game');

const PASSWORD = 'correct horse battery';
const form = (page) => page.locator('#account');
const field = (page, name) => page.locator(`#account-${name}`);
const button = (page, name) => page.getByRole('button', { name, exact: true });

// The page's own requests, with its cookie.
const api = (page, path) => page.evaluate(async (url) => {
  const response = await fetch(url, { cache: 'no-store' });
  return { status: response.status, body: await response.json() };
}, path);
const cloudVolume = async (page) => (await api(page, '/api/save')).body.data?.settings.masterVolume;

async function start(page) {
  await game.open(page);
  await game.play(page);
}

async function signedIn(page) {
  await expect(form(page)).toHaveCount(0, { timeout: 30_000 });
  await page.waitForTimeout(1500); // the save loads and the HUB appears
}

async function register(page, name) {
  await button(page, 'Create Account').click();
  await expect(field(page, 'confirm')).toBeVisible();
  await field(page, 'username').fill(name);
  await field(page, 'password').fill(PASSWORD);
  await field(page, 'confirm').fill(PASSWORD);
  await button(page, 'Create Account').click();
  await signedIn(page);
}

async function logIn(page, name, password = PASSWORD) {
  await field(page, 'username').fill(name);
  await field(page, 'password').fill(password);
  await button(page, 'Login').click();
}

// Settings' first row, which writes the save; then back to the HUB.
async function lowerVolume(page) {
  await game.openSettings(page);
  await game.press(page, 'ArrowLeft', 'Escape', 'Escape');
}

async function logOut(page) {
  await game.press(page, 'p', 'ArrowUp', 'Enter', 'ArrowDown', 'Enter');
  await expect(field(page, 'username')).toBeVisible({ timeout: 30_000 });
}

test('register, play, return, move to another browser, log out and switch', async ({ page, context, browser }) => {
  const problems = [];
  await context.addInitScript(() => {
    document.addEventListener('securitypolicyviolation', (event) =>
      console.error(`CSP blocked ${event.violatedDirective} ${event.blockedURI}`));
  });
  page.on('pageerror', (error) => problems.push(error.message));
  page.on('console', (message) => {
    if (message.text().startsWith('CSP blocked')) problems.push(message.text());
  });
  const first = `A_${Date.now() % 1e8}`;
  const second = `B_${Date.now() % 1e8}`;

  const response = await page.goto('./');
  expect(response.headers()['content-security-policy']).toContain("frame-ancestors 'none'");
  expect(response.headers()['x-content-type-options']).toBe('nosniff');
  expect(response.headers()['strict-transport-security']).toContain('max-age=');
  await start(page);
  await register(page, first);

  const cookie = (await context.cookies()).find((c) => c.name === '__Host-pp_session');
  expect(cookie).toMatchObject({ httpOnly: true, secure: true, sameSite: 'Strict', path: '/' });
  expect(await page.evaluate(() => document.cookie)).not.toContain('pp_session');

  await lowerVolume(page);
  await expect.poll(() => cloudVolume(page), { timeout: 30_000 }).toBeCloseTo(0.7);

  await page.reload();
  await start(page);
  await signedIn(page);

  // A browser that has never seen this account gets the save from the server.
  const other = await browser.newContext({ ignoreHTTPSErrors: true, baseURL: page.url() });
  const elsewhere = await other.newPage();
  await start(elsewhere);
  await logIn(elsewhere, first, 'not the password');
  await expect(elsewhere.locator('#account [role=status]')).toContainText('Wrong username or password');
  await logIn(elsewhere, first);
  await signedIn(elsewhere);
  await expect.poll(async () => (await game.readSaveOf(elsewhere, (await api(elsewhere, '/api/session')).body.accountId))
    ?.settings.masterVolume).toBeCloseTo(0.7);
  await other.close();

  await logOut(page);
  expect((await api(page, '/api/save')).status).toBe(401);
  expect((await context.cookies()).filter((c) => c.name === '__Host-pp_session')).toEqual([]);

  await register(page, second);
  expect((await api(page, '/api/save')).body.revision).toBe(0);
  await logOut(page);

  await logIn(page, first);
  await signedIn(page);
  expect(await cloudVolume(page)).toBeCloseTo(0.7);
  expect(problems).toEqual([]);
});
