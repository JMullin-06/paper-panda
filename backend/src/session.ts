// Sessions: a random token in a cookie that scripts can't read. Only its SHA-256 is stored.
export const COOKIE = '__Host-pp_session';
const DAY = 24 * 60 * 60;
export const IDLE_SECONDS = 30 * DAY;
export const ABSOLUTE_SECONDS = 90 * DAY;

export interface Session {
  accountId: string;
  username: string;
  tokenHash: Uint8Array;
  /** Echoed by writes, to show which session the game thinks it has. Cannot authenticate. */
  sessionTag: string;
  /** Set when the cookie's lifetime was just extended. */
  cookie?: string;
}

const base64Url = (bytes: Uint8Array) =>
  btoa(String.fromCharCode(...bytes)).replaceAll('+', '-').replaceAll('/', '_').replaceAll('=', '');

const sha256 = async (text: string) =>
  new Uint8Array(await crypto.subtle.digest('SHA-256', new TextEncoder().encode(text)));

const tagFor = async (token: string) => base64Url(await sha256('tag:' + token));

const cookieFor = (token: string, maxAge: number) =>
  `${COOKIE}=${token}; HttpOnly; Secure; SameSite=Strict; Path=/; Max-Age=${maxAge}`;

export const CLEARED_COOKIE = cookieFor('', 0);

export function readToken(request: Request): string | null {
  for (const part of (request.headers.get('Cookie') ?? '').split(';')) {
    const [name, value] = part.trim().split('=');
    if (name === COOKIE) return /^[A-Za-z0-9_-]{43}$/.test(value ?? '') ? value : null;
  }
  return null;
}

/** The statement that stores a new session, so it can share a batch with the account. */
export async function newSession(db: D1Database, accountId: string, now: number) {
  const token = base64Url(crypto.getRandomValues(new Uint8Array(32)));
  const insert = db
    .prepare('INSERT INTO sessions VALUES (?1, ?2, ?3, ?3, ?4)')
    .bind(await sha256(token), accountId, now, now + IDLE_SECONDS);
  return { insert, cookie: cookieFor(token, IDLE_SECONDS), sessionTag: await tagFor(token) };
}

/** Removes the session the request's cookie names, if any. */
export async function endSession(db: D1Database, request: Request): Promise<void> {
  const token = readToken(request);
  if (token) await db.prepare('DELETE FROM sessions WHERE token_hash = ?1').bind(await sha256(token)).run();
}

export async function findSession(db: D1Database, request: Request, now: number): Promise<Session | null> {
  const token = readToken(request);
  if (!token) return null;
  const tokenHash = await sha256(token);
  const row = await db
    .prepare(
      `SELECT s.account_id, s.created_at, s.last_seen_at, a.username
         FROM sessions s JOIN accounts a ON a.id = s.account_id
        WHERE s.token_hash = ?1 AND s.expires_at > ?2 AND s.created_at + ?3 > ?2`,
    )
    .bind(tokenHash, now, ABSOLUTE_SECONDS)
    .first<{ account_id: string; created_at: number; last_seen_at: number; username: string }>();
  if (!row) return null;

  const session: Session = {
    accountId: row.account_id,
    username: row.username,
    tokenHash,
    sessionTag: await tagFor(token),
  };
  // At most one write a day.
  if (now - row.last_seen_at >= DAY) {
    const expires = Math.min(now + IDLE_SECONDS, row.created_at + ABSOLUTE_SECONDS);
    await db
      .prepare('UPDATE sessions SET last_seen_at = ?1, expires_at = ?2 WHERE token_hash = ?3')
      .bind(now, expires, tokenHash)
      .run();
    session.cookie = cookieFor(token, expires - now);
  }
  return session;
}
