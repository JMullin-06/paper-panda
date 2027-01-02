import { env, exports } from 'cloudflare:workers';
import { beforeEach, describe, expect, it } from 'vitest';
import { WRITE_LIMIT } from '../src/guard';
import { isSaveData } from '../src/savedata';
import { MAX_BODY_BYTES } from '../src/validate';
import fullSave from './fixtures/full-save.json';

const ORIGIN = 'https://localhost:8788';
let address = 0;

interface Player {
  cookie: string;
  sessionTag: string;
  accountId: string;
}

function send(method: string, path: string, player?: Player, body?: unknown, headers: Record<string, string> = {}) {
  return exports.default.fetch(ORIGIN + path, {
    method,
    headers: {
      'CF-Connecting-IP': `198.51.100.${address}`,
      ...(method === 'GET' ? {} : { Origin: ORIGIN, 'X-PP-Request': '1', 'Content-Type': 'application/json' }),
      ...(player ? { Cookie: player.cookie, 'X-PP-Session-Tag': player.sessionTag } : {}),
      ...headers,
    },
    body: body === undefined ? undefined : JSON.stringify(body),
  });
}

async function signIn(path: 'register' | 'login', username: string): Promise<Player> {
  ++address; // a fresh rate limit
  const response = await send('POST', `/api/${path}`, undefined, { username, password: 'correct horse battery' });
  expect(response.ok).toBe(true);
  const body = await response.json<Omit<Player, 'cookie'>>();
  return { ...body, cookie: response.headers.get('Set-Cookie')!.split(';')[0] };
}

const save = (coins: number) => ({ version: 3, progress: { coins, levels: {} } });
const write = (baseRevision: number, coins = 1, extra: Record<string, unknown> = {}) => ({
  baseRevision,
  mutationId: crypto.randomUUID(),
  data: save(coins),
  ...extra,
});
const put = (player: Player, body: unknown) => send('PUT', '/api/save', player, body);
const get = async (player: Player) => (await send('GET', '/api/save', player)).json();

async function expectRevision(response: Response, revision: number) {
  expect(response.status).toBe(200);
  expect(await response.json()).toEqual({ revision });
}

async function expectConflict(response: Response, revision: number) {
  expect(response.status).toBe(409);
  expect(await response.json()).toMatchObject({ error: { code: 'revision_conflict' }, revision });
}

const row = (player: Player) =>
  env.DB.prepare('SELECT * FROM saves WHERE account_id = ?1').bind(player.accountId).first<Record<string, unknown>>();

let panda: Player;
beforeEach(async () => {
  await env.DB.prepare('DELETE FROM accounts').run();
  panda = await signIn('register', 'Panda_1');
});

describe('reading and writing', () => {
  it('starts at revision 0 with no data', async () => {
    expect(await get(panda)).toEqual({ revision: 0, data: null });
  });

  it('stores a save the game wrote and returns it unchanged', async () => {
    await expectRevision(await put(panda, { ...write(0), data: fullSave }), 1);
    expect(await get(panda)).toEqual({ revision: 1, data: fullSave });
  });

  it('counts revisions and keeps the write before this one', async () => {
    await expectRevision(await put(panda, write(0, 1)), 1);
    await expectRevision(await put(panda, write(1, 2)), 2);
    expect(await row(panda)).toMatchObject({ previous_data: JSON.stringify(save(1)), preserved_data: null });
  });

  it('preserves the save that a replace overwrites, through later writes', async () => {
    await put(panda, write(0, 500));
    await expectRevision(await put(panda, write(1, 0, { replace: true })), 2);
    await expectRevision(await put(panda, write(2, 3)), 3);
    expect((await row(panda))!.preserved_data).toBe(JSON.stringify(save(500)));
  });
});

describe('conflicts', () => {
  it('refuses a stale or unknown base revision and changes nothing', async () => {
    await expectConflict(await put(panda, write(4)), 0);
    await put(panda, write(0, 1));
    await put(panda, write(1, 2));
    for (const base of [0, 1, 3]) await expectConflict(await put(panda, write(base, 99)), 2);
    expect(await get(panda)).toEqual({ revision: 2, data: save(2) });
  });

  it('answers a repeated write as before without applying it again', async () => {
    const first = write(0, 1);
    await expectRevision(await put(panda, first), 1);
    await expectRevision(await put(panda, first), 1);
    const second = write(1, 2);
    await expectRevision(await put(panda, second), 2);
    await expectRevision(await put(panda, second), 2);
    await expectRevision(await put(panda, { ...second, baseRevision: 2 }), 2);
    expect(await row(panda)).toMatchObject({ revision: 2, previous_data: JSON.stringify(save(1)) });
    await expectConflict(await put(panda, first), 2); // no longer the last one
  });

  it('lets only one of two simultaneous writers win', async () => {
    for (const base of [0, 1]) {
      const results = await Promise.all([put(panda, write(base, 10)), put(panda, write(base, 20))]);
      expect(results.map((r) => r.status).sort()).toEqual([200, 409]);
    }
    expect(await row(panda)).toMatchObject({ revision: 2 });
  });
});

describe('who may do it', () => {
  it('keeps accounts apart', async () => {
    await put(panda, write(0, 7));
    const other = await signIn('register', 'Panda_2');
    expect(await get(other)).toEqual({ revision: 0, data: null });
    await expectRevision(await put(other, write(0, 8)), 1);
    expect(await get(panda)).toEqual({ revision: 1, data: save(7) });
    const named = await put(other, { ...write(1), accountId: panda.accountId });
    expect(named.status).toBe(400);
  });

  it('refuses a write meant for another session, such as after a login in another tab', async () => {
    const other = await signIn('register', 'Panda_2');
    const stale = { ...panda, cookie: other.cookie }; // our tag, their cookie
    const response = await put(stale, write(0));
    expect(response.status).toBe(409);
    expect(await response.json()).toMatchObject({ error: { code: 'session_changed' } });
    expect((await put({ ...panda, sessionTag: '' }, write(0))).status).toBe(409);
    expect(await row(other)).toBeNull();
    expect(await row(panda)).toBeNull();
  });

  it('refuses a logged-out session', async () => {
    expect((await send('POST', '/api/logout', panda, {})).status).toBe(204);
    expect((await send('GET', '/api/save', panda)).status).toBe(401);
    expect((await put(panda, write(0))).status).toBe(401);
  });
});

describe('validation', () => {
  it('refuses a malformed request and stores nothing', async () => {
    const bad: Record<string, unknown>[] = [
      { baseRevision: -1 }, { baseRevision: 1.5 }, { baseRevision: '0' }, { baseRevision: undefined },
      { mutationId: 'x' }, { mutationId: undefined }, { replace: 1 }, { extra: true },
      { data: undefined }, { data: null }, { data: {} }, { data: { version: 3 } },
      { data: { version: 4, progress: {} } }, { data: { version: 3, progress: [] } },
    ];
    for (const change of bad) {
      const response = await put(panda, { ...write(0), ...change });
      expect(response.status, JSON.stringify(change)).toBe(400);
    }
    expect(await row(panda)).toBeNull();
  });

  it('accepts versions 1 to 3, mouse bindings and fields it does not know', () => {
    for (const version of [1, 2, 3]) expect(isSaveData({ version, progress: {} })).toBe(true);
    expect(isSaveData({ version: 1, progress: {}, bindings: { jump: [{ mouse: 1 }] } })).toBe(true);
    expect(isSaveData({ version: 3, progress: { newThing: [1] }, extra: 'x' })).toBe(true);
    expect(isSaveData(fullSave)).toBe(true);
  });

  it('refuses types the game could not read, and anything oversized', () => {
    const progress: unknown[] = [
      { coins: '5' }, { coins: 1.5 }, { coins: 2 ** 31 }, { lastPlayed: 1 }, { abilities: { sword: 1 } },
      { levels: [] }, { levels: { a: 1 } }, { levels: { a: { coins: ['1'] } } }, { relics: [1] },
      { upgrades: { x: null } }, { equipped: 'x'.repeat(65) }, { relics: Array(513).fill('r') },
      { unknown: { a: { b: { c: { d: {} } } } } },
    ];
    for (const value of progress) {
      expect(isSaveData({ version: 3, progress: value }), JSON.stringify(value).slice(0, 80)).toBe(false);
    }
    for (const extra of [{ settings: { vsync: 1 } }, { settings: [] }, { bindings: { jump: 'Space' } }]) {
      expect(isSaveData({ version: 3, progress: {}, ...extra })).toBe(false);
    }
  });

  it('refuses a body over the limit', async () => {
    const response = await put(panda, { ...write(0), data: { ...save(1), pad: 'x'.repeat(MAX_BODY_BYTES) } });
    expect(response.status).toBe(413);
  });
});

describe('rate limit', () => {
  it('stops one account writing without end, and no other', async () => {
    for (let i = 0; i < WRITE_LIMIT; i++) expect((await put(panda, write(i))).status).toBe(200);
    const refused = await put(panda, write(WRITE_LIMIT));
    expect(refused.status).toBe(429);
    expect(Number(refused.headers.get('Retry-After'))).toBeGreaterThan(0);
    expect(await row(panda)).toMatchObject({ revision: WRITE_LIMIT });
    const other = await signIn('register', 'Panda_2');
    expect((await put(other, write(0))).status).toBe(200);
  });
});
