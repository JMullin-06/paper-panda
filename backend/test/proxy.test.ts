import { env, exports } from 'cloudflare:workers';
import { describe, expect, it } from 'vitest';
import { onRequest } from '../../functions/api/[[path]]';

const request = () => new Request('https://localhost:8788/api/health');

describe('Pages Function', () => {
  it('passes the request to the API unchanged', async () => {
    const response = await onRequest({ request: request(), env: { API: exports.default } });
    expect(response.status).toBe(200);
    expect(await response.json()).toEqual({ ok: true });
    expect(env.DB).toBeDefined();
  });

  it.each([
    ['no binding', {}],
    ['a failing binding', { API: { fetch: () => Promise.reject(new Error('down')) } }],
  ])('answers 503 with %s', async (_, bindings) => {
    const response = await onRequest({ request: request(), env: bindings });
    expect(response.status).toBe(503);
    expect(response.headers.get('Cache-Control')).toBe('no-store');
    expect(await response.json()).toMatchObject({ error: { code: 'unavailable' } });
  });
});
