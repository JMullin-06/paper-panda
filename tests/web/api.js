// Stands in for the account API, so the browser tests need no backend. A login is a cookie in
// the test's browser context, which lasts across reloads as the real one does.

const ACCOUNT = { accountId: '11111111-1111-4111-8111-111111111111', username: 'Panda_1', sessionTag: 'tag' };
const COOKIE = 'pp_test';

// The server's copy of the save, with its revision rule.
function answerSave(route, cloud) {
  const request = route.request();
  if (request.method() === 'GET') {
    return route.fulfill({ status: 200, json: { revision: cloud.revision, data: cloud.data } });
  }
  const body = request.postDataJSON();
  if (body.baseRevision !== cloud.revision) {
    return route.fulfill({ status: 409, json: { error: { code: 'revision_conflict' } } });
  }
  cloud.data = body.data;
  cloud.revision += 1;
  return route.fulfill({ status: 200, json: { revision: cloud.revision } });
}

const newCloud = () => ({ revision: 0, data: null, down: false });

// Everyone is logged in already: for the tests of the game itself.
async function signedIn(page) {
  const cloud = newCloud();
  await page.route('**/api/session', (route) => route.fulfill({ status: 200, json: ACCOUNT }));
  await page.route('**/api/save', (route) => answerSave(route, cloud));
  return cloud;
}

// Logged in only after logging in. `down` makes every call fail, as with no network. Pass the
// same `server` to a second context to stand for the same server.
async function accounts(context, server = newCloud()) {
  await context.route('**/api/**', async (route) => {
    if (server.down) return route.abort();
    const request = route.request();
    const path = new URL(request.url()).pathname;
    const loggedIn = (await context.cookies()).some((cookie) => cookie.name === COOKIE);
    if (path === '/api/save') {
      return loggedIn ? answerSave(route, server) : route.fulfill({ status: 401, json: {} });
    }
    if (path === '/api/logout') {
      await context.clearCookies();
      return route.fulfill({ status: 204 });
    }
    if (request.method() === 'POST') {
      await context.addCookies([{ name: COOKIE, value: '1', url: request.url(),
        expires: Math.floor(Date.now() / 1000) + 3600 }]);
      return route.fulfill({ status: 200, json: ACCOUNT });
    }
    return route.fulfill({ status: loggedIn ? 200 : 401, json: loggedIn ? ACCOUNT : {} });
  });
  return server;
}

module.exports = { ACCOUNT, signedIn, accounts };
