// Register, log in, check the session, log out.
import { readCredentials } from './credentials';
import { addressKey } from './guard';
import { ApiError, json, noContent } from './http';
import { onlyFields } from './validate';
import type { Handler } from './router';
import { CLEARED_COOKIE, endSession, findSession, newSession, readToken } from './session';

const seconds = () => Math.floor(Date.now() / 1000);

// CF-Connecting-IP is set by Cloudflare, over anything the client sent.
function guardFor({ env, request }: Parameters<Handler>[0]) {
  return env.GUARD.get(env.GUARD.idFromName(addressKey(request.headers.get('CF-Connecting-IP'))));
}

const rateLimited = (retryAfter: number) => new ApiError('rate_limited', { 'Retry-After': String(retryAfter) });

export const register: Handler = async (context) => {
  const { env, request, body } = context;
  const { username, password, valid } = readCredentials(body);
  if (!valid) throw new ApiError('invalid_request');

  const now = seconds();
  const result = await guardFor(context).register(password, now);
  if ('retryAfter' in result) throw rateLimited(result.retryAfter);
  const { hash, salt, params } = result.credential;

  const accountId = crypto.randomUUID();
  const session = await newSession(env.DB, accountId, now);
  try {
    // One transaction: no account without its session. The unique key settles races.
    await env.DB.batch([
      env.DB.prepare('INSERT INTO accounts VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)')
        .bind(accountId, username, username.toLowerCase(), hash, salt, params, now),
      session.insert,
    ]);
  } catch (error) {
    if (error instanceof Error && error.message.includes('accounts.username_key')) {
      throw new ApiError('username_taken');
    }
    throw error;
  }
  await endSession(env.DB, request);
  return json(201, { accountId, username, sessionTag: session.sessionTag }, { 'Set-Cookie': session.cookie });
};

export const login: Handler = async (context) => {
  const { env, request, body } = context;
  const { username, password, valid } = readCredentials(body);
  // No account can have these, so there is nothing to hash or to guess.
  if (!valid) throw new ApiError('invalid_credentials');

  const usernameKey = username.toLowerCase();
  const account = await env.DB
    .prepare('SELECT id, username, password_hash, password_salt, hash_params FROM accounts WHERE username_key = ?1')
    .bind(usernameKey)
    .first<{ id: string; username: string; password_hash: number[]; password_salt: number[]; hash_params: string }>();
  const credential = account && {
    hash: new Uint8Array(account.password_hash),
    salt: new Uint8Array(account.password_salt),
    params: account.hash_params,
  };

  const now = seconds();
  const result = await guardFor(context).login(usernameKey, password, credential, now);
  if ('retryAfter' in result) throw rateLimited(result.retryAfter);
  if (!result.ok || !account) throw new ApiError('invalid_credentials');

  const session = await newSession(env.DB, account.id, now);
  await env.DB.batch([
    env.DB.prepare('DELETE FROM sessions WHERE account_id = ?1 AND expires_at <= ?2').bind(account.id, now),
    session.insert,
  ]);
  await endSession(env.DB, request); // the one this cookie replaces
  return json(
    200,
    { accountId: account.id, username: account.username, sessionTag: session.sessionTag },
    { 'Set-Cookie': session.cookie },
  );
};

export const currentSession: Handler = async ({ env, request }) => {
  const session = await findSession(env.DB, request, seconds());
  if (!session) {
    throw new ApiError('unauthenticated', readToken(request) ? { 'Set-Cookie': CLEARED_COOKIE } : {});
  }
  const { accountId, username, sessionTag, cookie } = session;
  return json(200, { accountId, username, sessionTag }, cookie ? { 'Set-Cookie': cookie } : {});
};

export const logout: Handler = async ({ env, request, body }) => {
  onlyFields(body, []);
  const session = await findSession(env.DB, request, seconds());
  // The cookie may now belong to someone who logged in from another tab.
  if (session && request.headers.get('X-PP-Session-Tag') !== session.sessionTag) {
    throw new ApiError('session_changed');
  }
  await endSession(env.DB, request);
  return noContent({ 'Set-Cookie': CLEARED_COOKIE });
};
