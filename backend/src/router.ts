import type { Env } from './env';
import { ApiError, errorResponse, json } from './http';
import { checkWriteRequest, readJsonObject, type JsonObject } from './validate';

interface Context {
  env: Env;
  request: Request;
  body: JsonObject; // {} for a GET
}

type Handler = (context: Context) => Promise<Response>;

const health: Handler = async ({ env }) => {
  // Reads a real table, so a missing migration shows up here.
  try {
    await env.DB.prepare('SELECT 1 FROM accounts LIMIT 1').first();
  } catch (error) {
    console.error('health: database check failed:', error instanceof Error ? error.message : error);
    throw new ApiError('unavailable');
  }
  return json(200, { ok: true });
};

// The endpoints of docs/accounts/API.md. Those not written yet answer 501, after the same
// checks they will have: Phase 3 brings accounts, Phase 6 saves.
const later: Handler = async () => errorResponse('not_implemented');

export const ROUTES: Readonly<Record<string, Readonly<Record<string, Handler>>>> = {
  '/api/health': { GET: health },
  '/api/register': { POST: later },
  '/api/login': { POST: later },
  '/api/session': { GET: later },
  '/api/logout': { POST: later },
  '/api/save': { GET: later, PUT: later },
};

export async function route(request: Request, env: Env): Promise<Response> {
  const { pathname } = new URL(request.url);
  if (!Object.hasOwn(ROUTES, pathname)) return errorResponse('not_found');
  const methods = ROUTES[pathname];
  if (!Object.hasOwn(methods, request.method)) {
    return errorResponse('method_not_allowed', { Allow: Object.keys(methods).join(', ') });
  }
  let body: JsonObject = {};
  if (request.method !== 'GET') {
    checkWriteRequest(request, env.ALLOWED_ORIGIN);
    body = await readJsonObject(request);
  }
  return methods[request.method]({ env, request, body });
}
