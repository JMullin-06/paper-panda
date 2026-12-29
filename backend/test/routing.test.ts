import { env, exports } from 'cloudflare:workers';
import { describe, expect, it, vi } from 'vitest';
import worker from '../src/index';
import { SECURITY_HEADERS } from '../src/http';
import { MAX_BODY_BYTES } from '../src/validate';

const ORIGIN = 'https://localhost:8788';
const WRITE = { Origin: ORIGIN, 'X-PP-Request': '1', 'Content-Type': 'application/json' };

const call = (path: string, init?: RequestInit) => exports.default.fetch(ORIGIN + path, init);
// Saves are not written yet, so 501 shows that a request passed every check.
const put = (body: BodyInit, headers: Record<string, string> = WRITE) =>
  call('/api/save', { method: 'PUT', headers, body });

async function expectError(response: Response, status: number, code: string) {
  expect(response.status).toBe(status);
  expect(await response.json()).toMatchObject({ error: { code } });
  for (const [name, value] of Object.entries(SECURITY_HEADERS)) {
    expect(response.headers.get(name), name).toBe(value);
  }
}

describe('routing', () => {
  it('reports health, with the security headers', async () => {
    const response = await call('/api/health');
    expect(response.status).toBe(200);
    expect(await response.json()).toEqual({ ok: true });
    for (const [name, value] of Object.entries(SECURITY_HEADERS)) {
      expect(response.headers.get(name), name).toBe(value);
    }
    expect(response.headers.has('Access-Control-Allow-Origin')).toBe(false);
  });

  it('refuses unknown paths, including names every object has', async () => {
    for (const path of ['/api', '/api/nothing', '/api/health/', '/constructor', '/__proto__']) {
      await expectError(await call(path), 404, 'not_found');
    }
  });

  it('refuses wrong methods and says which are allowed', async () => {
    const response = await call('/api/save', { method: 'DELETE' });
    expect(response.headers.get('Allow')).toBe('GET, PUT');
    await expectError(response, 405, 'method_not_allowed');
    await expectError(await call('/api/login', { method: 'OPTIONS' }), 405, 'method_not_allowed');
  });

  it('answers 501 for endpoints that are not written yet', async () => {
    await expectError(await call('/api/save'), 501, 'not_implemented');
    await expectError(await put('{}'), 501, 'not_implemented');
  });
});

describe('write requests', () => {
  it.each([
    ['no Origin', { 'X-PP-Request': '1', 'Content-Type': 'application/json' }],
    ['another Origin', { ...WRITE, Origin: 'https://evil.example' }],
    ['a longer Origin', { ...WRITE, Origin: ORIGIN + '.evil.example' }],
    ['the null Origin', { ...WRITE, Origin: 'null' }],
    ['no X-PP-Request', { Origin: ORIGIN, 'Content-Type': 'application/json' }],
  ])('refuses %s', async (_, headers) => {
    await expectError(await put('{}', headers), 403, 'forbidden');
  });

  it('refuses every write when no origin is configured', async () => {
    const request = new Request(ORIGIN + '/api/login', { method: 'POST', headers: WRITE, body: '{}' });
    await expectError(await worker.fetch(request, { ...env, ALLOWED_ORIGIN: undefined }), 403, 'forbidden');
  });

  it('accepts only JSON', async () => {
    for (const type of ['text/plain', 'application/x-www-form-urlencoded', 'application/jsonp']) {
      await expectError(await put('{}', { ...WRITE, 'Content-Type': type }), 415, 'unsupported_type');
    }
    const withCharset = { ...WRITE, 'Content-Type': 'Application/JSON; charset=utf-8' };
    await expectError(await put('{}', withCharset), 501, 'not_implemented');
  });

  it('refuses a body that is not a JSON object', async () => {
    for (const body of ['', '{', 'null', '[]', '"text"', '7', new Uint8Array([0x7b, 0xff, 0x7d])]) {
      await expectError(await put(body), 400, 'invalid_request');
    }
  });

  it('allows a body of exactly the limit and no more', async () => {
    const body = (bytes: number) => JSON.stringify({ a: 'x'.repeat(bytes - 8) });
    expect(body(MAX_BODY_BYTES).length).toBe(MAX_BODY_BYTES);
    await expectError(await put(body(MAX_BODY_BYTES)), 501, 'not_implemented');
    await expectError(await put(body(MAX_BODY_BYTES + 1)), 413, 'too_large');
  });

  it('counts the bytes of a body sent without a length', async () => {
    let cancelled = false;
    const endless = new ReadableStream({
      pull: (controller) => controller.enqueue(new Uint8Array(8192).fill(32)),
      cancel: () => {
        cancelled = true;
      },
    });
    const request = new Request(ORIGIN + '/api/login', { method: 'POST', headers: WRITE, body: endless });
    expect(request.headers.has('Content-Length')).toBe(false);
    await expectError(await worker.fetch(request, env), 413, 'too_large');
    expect(cancelled).toBe(true);
  });
});

describe('failures', () => {
  it('says nothing about an unexpected error, and logs no request data', async () => {
    const log = vi.spyOn(console, 'error').mockImplementation(() => {});
    const broken = { ...env, get ALLOWED_ORIGIN(): string { throw new TypeError('secret detail'); } };
    const request = new Request(ORIGIN + '/api/login', { method: 'POST', headers: WRITE, body: '{}' });
    const response = await worker.fetch(request, broken);
    const text = await response.clone().text();
    await expectError(response, 500, 'internal');
    expect(text).not.toContain('secret');
    expect(JSON.stringify(log.mock.calls)).not.toContain('secret');
    log.mockRestore();
  });

  it('reports an unreachable database as unavailable', async () => {
    const log = vi.spyOn(console, 'error').mockImplementation(() => {});
    const DB = { prepare: () => { throw new Error('D1 is down'); } } as unknown as D1Database;
    const response = await worker.fetch(new Request(ORIGIN + '/api/health'), { ...env, DB });
    await expectError(response, 503, 'unavailable');
    log.mockRestore();
  });
});
