// Stands in for the account API, so the browser tests need no backend. A login is a cookie in
// the test's browser context, which lasts across reloads as the real one does.

const ACCOUNT = { accountId: 'id', username: 'Panda_1' };
const COOKIE = 'pp_test';

// Everyone is logged in already: for the tests of the game itself.
async function signedIn(page) {
  await page.route('**/api/session', (route) => route.fulfill({ status: 200, json: ACCOUNT }));
}

// Logged in only after logging in. `down` makes every call fail, as with no network.
async function accounts(context) {
  const server = { down: false };
  await context.route('**/api/**', async (route) => {
    if (server.down) return route.abort();
    const request = route.request();
    if (request.method() === 'POST') {
      await context.addCookies([{ name: COOKIE, value: '1', url: request.url(),
        expires: Math.floor(Date.now() / 1000) + 3600 }]);
      return route.fulfill({ status: 200, json: ACCOUNT });
    }
    const loggedIn = (await context.cookies()).some((cookie) => cookie.name === COOKIE);
    return route.fulfill({ status: loggedIn ? 200 : 401, json: loggedIn ? ACCOUNT : {} });
  });
  return server;
}

module.exports = { signedIn, accounts };
