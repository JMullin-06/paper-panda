// The account's save: read it, or replace it if nobody else has written since it was read.
import { ApiError, json } from './http';
import type { Handler } from './router';
import { isSaveData } from './savedata';
import { CLEARED_COOKIE, findSession, readToken } from './session';
import { onlyFields } from './validate';

const UUID = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/i;

// The account comes from here and nowhere else.
async function requireSession({ env, request }: Parameters<Handler>[0]) {
  const session = await findSession(env.DB, request, Math.floor(Date.now() / 1000));
  if (!session) {
    throw new ApiError('unauthenticated', readToken(request) ? { 'Set-Cookie': CLEARED_COOKIE } : {});
  }
  return session;
}

const refreshed = (cookie: string | undefined): Record<string, string> =>
  cookie ? { 'Set-Cookie': cookie } : {};

export const getSave: Handler = async (context) => {
  const { accountId, cookie } = await requireSession(context);
  const row = await context.env.DB
    .prepare("SELECT revision, data FROM saves WHERE account_id = ?1 AND slot = 'main'")
    .bind(accountId)
    .first<{ revision: number; data: string }>();
  return json(
    200,
    { revision: row?.revision ?? 0, data: row ? JSON.parse(row.data) : null },
    refreshed(cookie),
  );
};

export const putSave: Handler = async (context) => {
  const { env, request, body } = context;
  const session = await requireSession(context);
  // The cookie may now belong to someone who logged in from another tab.
  if (request.headers.get('X-PP-Session-Tag') !== session.sessionTag) throw new ApiError('session_changed');

  const wait = await env.GUARD.get(env.GUARD.idFromName('save:' + session.accountId))
    .saveWrite(Math.floor(Date.now() / 1000));
  if (wait > 0) throw new ApiError('rate_limited', { 'Retry-After': String(wait) });

  onlyFields(body, ['baseRevision', 'mutationId', 'replace', 'data']);
  const { baseRevision, mutationId, replace = false, data } = body;
  if (
    !Number.isSafeInteger(baseRevision) || (baseRevision as number) < 0 ||
    typeof mutationId !== 'string' || !UUID.test(mutationId) ||
    typeof replace !== 'boolean' ||
    !isSaveData(data)
  ) {
    throw new ApiError('invalid_request');
  }

  const now = Math.floor(Date.now() / 1000);
  const text = JSON.stringify(data);
  // One conditional statement, so of two writers with the same base only one can win.
  const statement =
    baseRevision === 0
      ? env.DB
          .prepare(
            `INSERT INTO saves (account_id, revision, data, last_mutation_id, updated_at)
             VALUES (?1, 1, ?2, ?3, ?4)
             ON CONFLICT DO NOTHING RETURNING revision`,
          )
          .bind(session.accountId, text, mutationId, now)
      : env.DB
          .prepare(
            `UPDATE saves SET
               preserved_data = CASE WHEN ?1 THEN data ELSE preserved_data END,
               previous_data = data, data = ?2, revision = revision + 1,
               last_mutation_id = ?3, updated_at = ?4
             WHERE account_id = ?5 AND slot = 'main' AND revision = ?6 AND last_mutation_id <> ?3
             RETURNING revision`,
          )
          .bind(replace ? 1 : 0, text, mutationId, now, session.accountId, baseRevision);

  const written = await statement.first<{ revision: number }>();
  if (written) return json(200, { revision: written.revision }, refreshed(session.cookie));

  // Refused: either this is a retry of the write that was applied last, or it is out of date.
  const row = await env.DB
    .prepare("SELECT revision, last_mutation_id FROM saves WHERE account_id = ?1 AND slot = 'main'")
    .bind(session.accountId)
    .first<{ revision: number; last_mutation_id: string }>();
  if (row?.last_mutation_id === mutationId) {
    return json(200, { revision: row.revision }, refreshed(session.cookie));
  }
  throw new ApiError('revision_conflict', {}, { revision: row?.revision ?? 0 });
};
