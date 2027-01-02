import { runDurableObjectAlarm, runInDurableObject } from 'cloudflare:test';
import { env, exports } from 'cloudflare:workers';
import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
import { addressKey } from '../src/guard';
import { HASH_PARAMS, hashPassword, verifyPassword } from '../src/password';
import { ABSOLUTE_SECONDS, COOKIE, IDLE_SECONDS } from '../src/session';

const ORIGIN = 'https://localhost:8788';
const PASSWORD = 'correct horse battery';
// Far ahead of the real clock: a Durable Object alarm set for a past time fires on its own.
const START = Date.UTC(2100, 0, 1);
const DAY = 86_400;

let address = 0;
let ip = '';
let elapsed = 0;
const wait = (seconds: number) => vi.setSystemTime(START + (elapsed += seconds) * 1000);

interface Options {
  body?: unknown;
  cookie?: string;
  headers?: Record<string, string>;
  from?: string;
}

function send(method: string, path: string, { body, cookie, headers, from }: Options = {}) {
  return exports.default.fetch(ORIGIN + path, {
    method,
    headers: {
      'CF-Connecting-IP': from ?? ip,
      ...(method === 'GET' ? {} : { Origin: ORIGIN, 'X-PP-Request': '1', 'Content-Type': 'application/json' }),
      ...(cookie ? { Cookie: cookie } : {}),
      ...headers,
    },
    body: method === 'GET' ? undefined : JSON.stringify(body ?? {}),
  });
}

const register = (username = 'Panda_1', password = PASSWORD, options: Options = {}) =>
  send('POST', '/api/register', { ...options, body: { username, password } });
const login = (username = 'Panda_1', password = PASSWORD, options: Options = {}) =>
  send('POST', '/api/login', { ...options, body: { username, password } });
const cookieOf = (response: Response) => response.headers.get('Set-Cookie')!.split(';')[0];
const check = (cookie: string) => send('GET', '/api/session', { cookie });
const logout = (cookie: string, sessionTag: string) =>
  send('POST', '/api/logout', { cookie, headers: { 'X-PP-Session-Tag': sessionTag } });
const count = async (table: string) =>
  (await env.DB.prepare(`SELECT count(*) AS n FROM ${table}`).first<{ n: number }>())!.n;

async function signUp(username = 'Panda_1') {
  const response = await register(username);
  expect(response.status).toBe(201);
  const body = await response.json<{ accountId: string; username: string; sessionTag: string }>();
  return { ...body, cookie: cookieOf(response) };
}

async function expectError(response: Response, status: number, code: string) {
  expect(response.status).toBe(status);
  expect(await response.json()).toMatchObject({ error: { code } });
}

beforeEach(async () => {
  vi.useFakeTimers({ toFake: ['Date'] });
  elapsed = 0;
  wait(0);
  ip = `203.0.113.${++address}`; // a fresh guard for every test
  await env.DB.prepare('DELETE FROM accounts').run();
});
afterEach(() => vi.useRealTimers());

describe('passwords', () => {
  it('are salted, and verify only when right', () => {
    const first = hashPassword(PASSWORD);
    const second = hashPassword(PASSWORD);
    expect(first.params).toBe(HASH_PARAMS);
    expect(first.hash).not.toEqual(second.hash);
    expect(verifyPassword(PASSWORD, first)).toBe(true);
    expect(verifyPassword(PASSWORD + '!', first)).toBe(false);
    expect(verifyPassword(PASSWORD, null)).toBe(false);
  });
});

describe('register', () => {
  it('creates the account and a locked-down cookie, storing no secrets', async () => {
    const response = await register();
    expect(response.status).toBe(201);
    const cookie = response.headers.get('Set-Cookie')!;
    for (const part of [`${COOKIE}=`, 'HttpOnly', 'Secure', 'SameSite=Strict', 'Path=/', `Max-Age=${IDLE_SECONDS}`]) {
      expect(cookie).toContain(part);
    }
    expect(cookie).not.toContain('Domain');
    const body = await response.json<Record<string, string>>();
    expect(Object.keys(body).sort()).toEqual(['accountId', 'sessionTag', 'username']);
    const token = cookieOf(response).split('=')[1];
    expect(body.sessionTag).not.toBe(token);
    const stored = JSON.stringify((await env.DB.prepare('SELECT * FROM accounts, sessions').all()).results);
    expect(stored).not.toContain(PASSWORD);
    expect(stored).not.toContain(token);
  });

  it('refuses a username taken in any case', async () => {
    await signUp('Panda_1');
    await expectError(await register('pANDA_1'), 409, 'username_taken');
    expect(await count('accounts')).toBe(1);
    expect(await count('sessions')).toBe(1);
  });

  it('lets only one of two simultaneous signups win', async () => {
    const responses = await Promise.all([
      register('Racer', PASSWORD),
      register('racer', PASSWORD, { from: '198.51.100.9' }),
    ]);
    expect(responses.map((response) => response.status).sort()).toEqual([201, 409]);
    expect(await count('accounts')).toBe(1);
    expect(await count('sessions')).toBe(1);
  });

  it.each([
    ['a short name', 'ab', PASSWORD],
    ['a long name', 'a'.repeat(17), PASSWORD],
    ['an injection string', "x' OR '1'='1", PASSWORD],
    ['a space', ' Panda', PASSWORD],
    ['a short password', 'Panda', 'a'.repeat(9)],
    ['a long password', 'Panda', 'a'.repeat(129)],
    ['half a character', 'Panda', 'abcdefghij\ud800'],
    ['a number', 'Panda', 1234567890],
  ])('refuses %s', async (_, username, password) => {
    await expectError(await register(username, password as string), 400, 'invalid_request');
    expect(await count('accounts')).toBe(0);
  });

  it('counts password length in characters, at both limits', async () => {
    expect((await register('Lowest', '🐼'.repeat(10))).status).toBe(201);
    expect((await register('Highest', '🐼'.repeat(128))).status).toBe(201);
  });

  it('refuses extra fields, such as a chosen account ID', async () => {
    const body = { username: 'Panda', password: PASSWORD, accountId: 'mine' };
    await expectError(await send('POST', '/api/register', { body }), 400, 'invalid_request');
  });

  it('still works on a guard that has just cleared its storage', async () => {
    expect((await register('Panda_1')).status).toBe(201);
    wait(3600);
    const guard = env.GUARD.get(env.GUARD.idFromName(addressKey(ip)));
    await runDurableObjectAlarm(guard); // nothing left to keep, so everything is deleted
    expect((await login('Panda_1')).status).toBe(200);
    expect((await register('Panda_2')).status).toBe(201);
  });

  it('allows five attempts an hour from one address', async () => {
    for (let i = 0; i < 5; i++) expect((await register(`player${i}`)).status).toBe(201);
    const refused = await register('player5');
    expect(refused.headers.get('Retry-After')).toBe('3600');
    await expectError(refused, 429, 'rate_limited');
    expect((await register('player6', PASSWORD, { from: '198.51.100.1' })).status).toBe(201);
    wait(3600);
    expect((await register('player5')).status).toBe(201);
  });
});

describe('login', () => {
  it('accepts any case of the name and issues a new session', async () => {
    const first = await signUp();
    const response = await login('PANDA_1');
    expect(response.status).toBe(200);
    expect(await response.json()).toMatchObject({ accountId: first.accountId, username: 'Panda_1' });
    expect(cookieOf(response)).not.toBe(first.cookie);
    expect((await check(cookieOf(response))).status).toBe(200);
    expect((await check(first.cookie)).status).toBe(200); // another device stays logged in
  });

  it('matches passwords typed in either Unicode form', async () => {
    await register('Panda_1', 'cafe\u0301 au lait');
    expect((await login('Panda_1', 'caf\u00e9 au lait')).status).toBe(200);
  });

  it('revokes the session that the new cookie replaces', async () => {
    const first = await signUp();
    await login('Panda_1', PASSWORD, { cookie: first.cookie });
    await expectError(await check(first.cookie), 401, 'unauthenticated');
  });

  it('answers the same for a wrong password, an unknown name and an impossible one', async () => {
    await signUp();
    const answers = [];
    for (const [username, password] of [['Panda_1', 'wrong password'], ['Nobody', PASSWORD], ["' OR 1=1 --", PASSWORD]]) {
      const response = await login(username, password);
      expect(response.status).toBe(401);
      expect(response.headers.has('Set-Cookie')).toBe(false);
      answers.push(await response.text());
    }
    expect(new Set(answers).size).toBe(1);
  });

  it('slows, then blocks, guesses at one name from one address', async () => {
    await signUp();
    const guess = () => login('Panda_1', 'wrong password');
    for (let i = 0; i < 3; i++) await expectError(await guess(), 401, 'invalid_credentials');
    expect((await guess()).headers.get('Retry-After')).toBe('2');
    wait(2);
    await expectError(await guess(), 401, 'invalid_credentials');
    expect((await guess()).headers.get('Retry-After')).toBe('4');
    wait(4);
    await expectError(await guess(), 401, 'invalid_credentials');
    await expectError(await login(), 429, 'rate_limited'); // even the right password
    // Never a lock on the account: its owner elsewhere is not affected.
    expect((await login('Panda_1', PASSWORD, { from: '198.51.100.2' })).status).toBe(200);
    wait(15 * 60);
    expect((await login()).status).toBe(200);
  });

  it('counts guesses that arrive together', async () => {
    const statuses = await Promise.all(
      Array.from({ length: 8 }, async () => (await login('Nobody', 'wrong password')).status),
    );
    expect(statuses.filter((status) => status === 401)).toHaveLength(3);
    expect(statuses.filter((status) => status === 429)).toHaveLength(5);
  });

  it('forgets the failures for a name after a success', async () => {
    await signUp();
    for (let round = 0; round < 2; round++) {
      for (let i = 0; i < 3; i++) await login('Panda_1', 'wrong password');
      wait(2);
      expect((await login()).status).toBe(200);
    }
  });

  it('limits one address across many names', async () => {
    for (let i = 0; i < 30; i++) await expectError(await login(`name${i}`), 401, 'invalid_credentials');
    await expectError(await login('name30'), 429, 'rate_limited');
  }, 30_000); // thirty scrypt runs

  it('deletes its counters when they are no longer needed', async () => {
    await login('Nobody', 'wrong password');
    const guard = env.GUARD.get(env.GUARD.idFromName(ip));
    wait(3600);
    expect(await runDurableObjectAlarm(guard)).toBe(true);
    const tables = await runInDurableObject(guard, (_, state) =>
      state.storage.sql.exec("SELECT name FROM sqlite_master WHERE name = 'hits'").toArray(),
    );
    expect(tables).toEqual([]);
  });
});

describe('sessions', () => {
  it('need a cookie that names a live one', async () => {
    await expectError(await send('GET', '/api/session'), 401, 'unauthenticated');
    for (const cookie of [`${COOKIE}=junk`, `${COOKIE}=${'A'.repeat(43)}`]) {
      await expectError(await check(cookie), 401, 'unauthenticated');
    }
  });

  it('expire after 30 idle days', async () => {
    const { cookie } = await signUp();
    wait(IDLE_SECONDS);
    const response = await check(cookie);
    expect(response.headers.get('Set-Cookie')).toContain('Max-Age=0');
    await expectError(response, 401, 'unauthenticated');
  });

  it('are extended at most daily, and never past 90 days', async () => {
    const { cookie } = await signUp();
    wait(DAY - 1);
    expect((await check(cookie)).headers.has('Set-Cookie')).toBe(false);
    wait(1);
    expect((await check(cookie)).headers.get('Set-Cookie')).toContain(`Max-Age=${IDLE_SECONDS}`);
    for (let day = 21; day < 90; day += 20) {
      wait(20 * DAY);
      expect((await check(cookie)).status).toBe(200);
    }
    wait(ABSOLUTE_SECONDS - elapsed);
    await expectError(await check(cookie), 401, 'unauthenticated');
  });
});

describe('logout', () => {
  it('revokes the token on the server and clears the cookie', async () => {
    const { cookie, sessionTag } = await signUp();
    const response = await logout(cookie, sessionTag);
    expect(response.status).toBe(204);
    expect(response.headers.get('Set-Cookie')).toContain('Max-Age=0');
    await expectError(await check(cookie), 401, 'unauthenticated');
    expect((await logout(cookie, sessionTag)).status).toBe(204);
    expect(await count('accounts')).toBe(1);
  });

  it("will not end someone else's session", async () => {
    const first = await signUp('First');
    const second = await signUp('Second');
    await expectError(await logout(second.cookie, first.sessionTag), 409, 'session_changed');
    await expectError(await send('POST', '/api/logout', { cookie: second.cookie }), 409, 'session_changed');
    expect((await check(second.cookie)).status).toBe(200);
  });

  it('refuses another origin', async () => {
    const { cookie, sessionTag } = await signUp();
    const headers = { Origin: 'https://evil.example', 'X-PP-Session-Tag': sessionTag };
    await expectError(await send('POST', '/api/logout', { cookie, headers }), 403, 'forbidden');
    expect((await check(cookie)).status).toBe(200);
  });
});

describe('address keys', () => {
  it('group IPv6 addresses by /64', () => {
    expect(addressKey('2001:db8:0:1::5')).toBe(addressKey('2001:0db8:0000:0001:ffff:1:2:3'));
    expect(addressKey('2001:db8:0:2::5')).not.toBe(addressKey('2001:db8:0:1::5'));
    expect(addressKey('::ffff:192.0.2.1')).toBe('192.0.2.1');
    expect(addressKey(null)).toBe('unknown');
  });
});
